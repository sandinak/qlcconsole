/*
  Q Light Controller Plus
  monitor.cpp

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

#include <QPointer>
#include <QMenuBar>
#include <QScrollBar>
#include <QEventLoop>
#include <QRegularExpression>
#include <QCoreApplication>
#include <QLocale>
#include <QGraphicsScene>
#include <QDateTime>
#include <QApplication>
#include <QActionGroup>
#include <QTabWidget>
#include <QMainWindow>
#include <QStatusBar>
#include <QScopedValueRollback>
#include <QColorDialog>
#include <QSet>
#include <QStyleOptionComboBox>
#include <QStyle>
#include <algorithm>
#include <QFileDialog>
#include <QFileInfo>
#include <QCursor>
#include <QDialog>
#include <QRandomGenerator>
#include <QDockWidget>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <QtMath>
#include <cmath>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QMenu>
#include <QContextMenuEvent>
#include <functional>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFontDialog>
#include <QFormLayout>
#include <QWidgetAction>
#include <QInputDialog>
#include <QXmlStreamWriter>
#include <QXmlStreamReader>
#include "showfeatures.h"
#include "showstatus.h"
#include "studiotemplate.h"
#include "showsettingsdialog.h"
#include "mainbar.h"
#include "menubutton.h"
#include <QLineEdit>
#include <QListWidget>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QShortcut>
#include <QScopeGuard>
#include <QSharedPointer>
#include <QMimeData>
#include <QDataStream>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QToolButton>
#include <QtMath>
#include <QSpacerItem>
#include <QByteArray>
#include <QCheckBox>
#include <QTableWidget>
#include <QHeaderView>
#include <QComboBox>
#include <QSplitter>
#include <QSettings>
#include <QToolBar>
#include <QSpinBox>
#include <QVBoxLayout>
#include <QAction>
#include <QScreen>
#include <QLabel>
#include <QDebug>
#include <QFont>
#include <QIcon>

#include <QMutex>
#include <QMutexLocker>
#include <memory>
#include "monitorfixtureitem.h"
#include "focuscallsdialog.h"
#include "focusmodepanel.h"
#include "focusmenu.h"
#include "aimsolver.h"
#include "panturn.h"
#include "focusobservation.h"
#include "powerdistribution.h"
#include "networktopology.h"
#include "networkgearcatalog.h"
#include "networktopologydialog.h"
#include "networkreportdialog.h"
#include "patchlistdialog.h"
#include "plotprintdialog.h"
#include "fixturecreator.h"
#include "firststeps.h"
#include "monitorinventorypanel.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "qlcphysical.h"
#include "righeads.h"
#include "lightcontrols.h"
#include "fixturefields.h"
#include "scenevalue.h"
#include "scene.h"
#include "mastertimer.h"
#include "dmxsource.h"
#include "genericfader.h"
#include "fadechannel.h"
#include "fixture.h"
#include "monitorbackgroundselection.h"
#include "monitorgraphicsview.h"
#include "monitorlayerspanel.h"
#include "monitorruler.h"
#include "riserfaceeditor.h"
#include "trussitem.h"
#include "platformitem.h"
#include "pipeitem.h"
#include "standitem.h"
#include "toweritem.h"
#include "sceneryitem.h"
#include "monitorimageitem.h"
#include "feetinchesspinbox.h"
#include "measurementunits.h"
#include "lengthspinbox.h"
#include "lightmap.h"
#include "lengthinputdialog.h"
#include "rigeditsession.h"
#include "deletedrig.h"
#include "nolightzone.h"
#include "performersdialog.h"
#include "stagepiecedialog.h"
#include "colourswatchbutton.h"
#include "targetitem.h"
#include "truss.h"
#include "pipe.h"
#include "stand.h"
#include "liveinputspanel.h"
#include "liveinputs.h"
#include "tower.h"
#include "structurestudioview.h"
#include "rhiraster.h"
#include "powerdistributiondialog.h"
#include "fixturegroupeditor.h"
#include "studiogroupeditor.h"
#include "stageplatform.h"
#include "stagetarget.h"
#include "statecolours.h"
#include "qlcpalette.h"
#include "fixturegroup.h"
#include "fixtureselection.h"
#include "monitorfixture.h"
#include "monitorlayout.h"
#include "universe.h"
#include "wledfixture.h"
#include "fixturerest.h"
#include "inputoutputmap.h"
#include "outputpatch.h"
#include "qlccapability.h"
#include "monitor.h"
#include "steadyclock.h"
#include "plotnumbering.h"
#include "showreview.h"
#include "showlevel.h"
#include "masklenswidget.h"
#include "planmapwidget.h"
#include "mountinsituview.h"
#include "outputrulekeeper.h"
#include "wledfixture.h"
#include "contextmenus.h"
#include "rigmenus.h"
#include "selectionmenu.h"
#include "selectionhintchip.h"
#include "whyonpanel.h"
#include "edithold.h"
#include "itemlock.h"
#include "rigowner.h"
#include "shrinkablebar.h"
#include "patchplanner.h"
#include "ledlayouteditor.h"
#include "beamocclusion.h"
#include "fountaindiagram.h"
#include "fountain.h"
#include "pixelpath.h"
#include "fixturemanager.h"
#include "treefold.h"
#include "patchinventorydialog.h"
#include "createfixturegroup.h"
#include "creategroupsdialog.h"
#include "app.h"
#include "apputil.h"
#include "blockingwindowbanner.h"
#include "doc.h"
#include "programmercontroller.h"
#include "venuecorrections.h"
#include "focussession.h"

static QList<quint32> studioMenuFixtures(const StructureStudioView *view, quint32 fidUnder);

#include <QTimer>
#include "qlcfile.h"
#include "qlceventpos.h"
#include "itemicons.h"
#include "collection.h"
#include "showtreecontroller.h"
#include "blockingview.h"
#include "monitorproperties.h"
#include "floorfollow.h"

#define SETTINGS_VSPLITTER "monitor/vsplitter2"
#define SETTINGS_LAYERS_PANEL "monitor/layerspanel3"
#define SETTINGS_RULERS "monitor/rulers"
#define SETTINGS_GRID   "monitor/grid"
#define SETTINGS_CENTERLINES "monitor/centerlines"
#define SETTINGS_ALLTARGETS "monitor/allTargets"
#define SETTINGS_LINEOFSIGHT "monitor/lineOfSightBeams"
#define SETTINGS_LINESTHROUGH "monitor/rig/stageLinesThrough"
#define SETTINGS_MOVESPEED "monitor/moveSpeed"
#define SETTINGS_MOUNTEDFIXTURES "monitor/mountedfixtures"
#define SETTINGS_STUDIOROTATION "monitor/studiorotation"
#define SETTINGS_PLOTROTATION "monitor/plotrotation"
#define SETTINGS_STUDIOANGLE "monitor/studioangle"

Monitor* Monitor::s_instance = NULL;

/*****************************************************************************
 * Initialization
 *****************************************************************************/

namespace {
/* A turn changed on a live head moves its beam now, the whole way round to
   the same place: said first, as Show Review's MOV-14 fix says it, and
   only on a yes (review 0.4.10, M3). True when nothing is live or the
   person says go. */
bool confirmLiveTurn(Doc *doc, QWidget *parent, const QList<quint32> &fids, const QString &goText)
{
    QStringList live;
    for (quint32 fid : fids)
        if (PanTurn::isLive(doc, fid))
            if (const Fixture *fx = doc->fixture(fid))
                live << fx->name();
    if (live.isEmpty())
        return true;
    QMessageBox box(parent);
    box.setObjectName(QStringLiteral("panTurnLiveConfirm"));
    box.setIcon(QMessageBox::Warning);
    box.setWindowTitle(goText);
    box.setText(live.size() > 1
                ? QCoreApplication::translate("Monitor", "%1 are live: their beams move now, each a whole "
                                                         "turn round to the same place.")
                      .arg(live.join(QStringLiteral(", ")))
                : QCoreApplication::translate("Monitor", "%1 is live: its beam moves now, a whole turn "
                                                         "round to the same place.").arg(live.first()));
    box.setInformativeText(QCoreApplication::translate("Monitor", "Cancel puts nothing in motion."));
    QPushButton *go = box.addButton(goText, QMessageBox::AcceptRole);
    box.addButton(QMessageBox::Cancel);
    box.setDefaultButton(go);
    box.exec();
    return box.clickedButton() == go;
}

/* The structure views, in the order they read: the plan, the front plane from
   the audience and from behind, the side, the angled look. Each item carries
   its StructureStudioView::Plane, so the list order is free to read well --
   Back sits beside Front although its enum value came last. @p withKeys adds
   the Ctrl+1.. numbers the editors bind (see makeStudioPane()). */
/* The Rig Overview's follow-spot operator views (its View list), past the planes. */
const int kOperatorView = 100;
const int kOperatorPlan = 101;

void fillStudioPlanes(QComboBox *cb, bool withKeys)
{
    typedef StructureStudioView SSV;
    const struct { QString name; SSV::Plane plane; QString tip; } views[] = {
        { Monitor::tr("Top"),   SSV::Top,   Monitor::tr("From above: the plan.") },
        { Monitor::tr("Front"), SSV::Front, Monitor::tr("From the audience, looking upstage.") },
        { Monitor::tr("Back"),  SSV::Back,
          Monitor::tr("From behind, looking downstage: stage left is on the left, and "
                      "whatever is rigged on the upstage face is in front.") },
        { Monitor::tr("Side"),  SSV::Side,  Monitor::tr("From stage right.") },
        { Monitor::tr("45°"),   SSV::Angled,
          Monitor::tr("An angled look from above and to the side. For viewing only "
                      "— drag in Top / Front / Back / Side to move things.") },
    };
    int i = 0;
    for (const auto &v : views)
    {
        cb->addItem(v.name, int(v.plane));
        const QString key = withKeys
            ? QStringLiteral(" (%1)").arg(QKeySequence(Qt::CTRL | Qt::Key(Qt::Key_1 + i))
                                              .toString(QKeySequence::NativeText))
            : QString();
        cb->setItemData(i, v.tip + key, Qt::ToolTipRole);
        ++i;
    }
}
} // namespace

Monitor::Monitor(QWidget* parent, Doc* doc, Qt::WindowFlags f)
    : QWidget(parent, f)
    , m_doc(doc)
    , m_props(NULL)
    , m_DMXToolBar(NULL)
    , m_scrollArea(NULL)
    , m_monitorWidget(NULL)
    , m_monitorLayout(NULL)
    , m_dmxViewPopulated(false)
    , m_currentUniverse(Universe::invalid())
    , m_graphicsToolBar(NULL)
    , m_splitter(NULL)
    , m_graphicsView(NULL)
    , m_layersPanel(NULL)
    , m_inventoryPanel(NULL)
    , m_gridWSpin(NULL)
    , m_gridHSpin(NULL)
    , m_unitsLabel(NULL)
    , m_povCombo(NULL)
    , m_labelsAction(NULL)
    , m_layersAction(NULL)
    , m_inventoryAction(NULL)
    , m_groupAction(NULL)
    , m_ungroupAction(NULL)
    , m_pasteAction(NULL)
{
    Q_ASSERT(doc != NULL);
    Q_ASSERT(s_instance == NULL);
    s_instance = this;

    m_props = m_doc->monitorProperties();

    /* Master layout for toolbar and scroll area */
    new QVBoxLayout(this);

    initView();

    /* Listen to fixture additions and changes from Doc */
    connect(m_doc, SIGNAL(fixtureAdded(quint32)),
            this, SLOT(slotFixtureAdded(quint32)));
    connect(m_doc, SIGNAL(fixtureChanged(quint32)),
            this, SLOT(slotFixtureChanged(quint32)));
    connect(m_doc, SIGNAL(fixtureRemoved(quint32)),
            this, SLOT(slotFixtureRemoved(quint32)));
    // Patched: a clear moment to look at each head's pan turn (PanTurn).
    /* A first patch (Doc::fixturesPatched names only those): a clear moment
       to look at each head's pan turn (PanTurn). Never an undo, a Cancel or
       a rig being put back: those are not the person patching it. */
    connect(m_doc, &Doc::fixturesPatched, this, [this](const QList<quint32> &ids) {
        if (m_doc->loadStatus() != Doc::Loading && !m_restoringRig
            && (m_graphicsView == nullptr || !m_graphicsView->quietMoves()))
            schedulePanTurns(ids);
    });
    /* A venue keeps its own pan turns: switching to one that turns a head
       says so, as any change of turn does. */
    if (m_doc->programmer() != nullptr && m_doc->programmer()->venueCorrections() != nullptr)
    {
        VenueCorrections *vc = m_doc->programmer()->venueCorrections();
        connect(vc, &VenueCorrections::activeVenueChanged, this, [this, vc](const QString &name) {
            QStringList changes;
            for (const VenueCorrections::TurnChange &c : vc->lastTurnChanges())
                changes << PanTurn::changeText(m_doc, c.fixtureId, c.from, c.to);
            if (changes.isEmpty())
                return;
            const QString what = changes.size() == 1 ? changes.first()
                                                     : tr("%n heads' pan turns changed", "", int(changes.size()));
            const QString text = name.isEmpty() ? tr("The show as built: %1.").arg(what)
                                                : tr("Venue %1: %2.").arg(name, what);
            showNotice(text);
            if (QMainWindow *mw = qobject_cast<QMainWindow *>(window()))
                if (mw->statusBar() != nullptr)
                    mw->statusBar()->showMessage(text, 8000);
        });
    }
    connect(m_doc->masterTimer(), SIGNAL(functionStarted(quint32)),
            this, SLOT(slotFunctionStarted(quint32)));
    // Repaint fixture ghost outlines when the mark set changes (add/remove or an
    // auto-release on reveal). The fixture item's paint() reads isFixtureMarked().
    if (m_doc->programmer() != NULL)
        connect(m_doc->programmer(), &ProgrammerController::markChanged, this, [this]() {
            if (m_graphicsView != NULL && m_graphicsView->scene() != NULL)
                m_graphicsView->scene()->update();
        });
    // One selection (Q201), marked on the plot where it was picked on it or
    // in the Rig Overview (ProgrammerController::markedSelection()).
    connect(m_doc, &Doc::programmerSelectionChanged, this, &Monitor::followPicks);
    followPicks();
    // Show only: the plot still draws what a held laser or relay would do,
    // with a "held" badge on it while its output is kept safe.
    if (m_doc->outputRuleKeeper() != nullptr)
        connect(m_doc->outputRuleKeeper(), &OutputRuleKeeper::showOnlyChanged,
                this, &Monitor::refreshShowOnlyHeld);
    // Re-render targets on Design/Operate switch so their drag-ability tracks the
    // mode (editable while designing, frozen in a show).
    connect(m_doc, &Doc::modeChanged, this, [this](Doc::Mode) {
        if (m_graphicsView != NULL)
        {
            m_graphicsView->updateTargets();
            m_graphicsView->refreshItemLayerState();  // a locked light is aimed in Design only
            m_graphicsView->refreshShapeHandles();    // stretched and turned in Design only
            if (m_marksFollow)                        // Design marks fewer
                followPicks();
            m_graphicsView->refreshPickMarks();       // drawn in Design only
        }
    });

    /* Item 10: the targets in scope follow what plays (a list's GO, a
       preview, Build's loaded scene), its looks being edited and the
       Show Tree's cue in edit -- once per burst. */
    m_allTargets = QSettings().value(SETTINGS_ALLTARGETS, false).toBool();
    m_scopeTimer = new QTimer(this);
    m_scopeTimer->setSingleShot(true);
    m_scopeTimer->setInterval(0);
    connect(m_scopeTimer, &QTimer::timeout, this, &Monitor::refreshTargetScope);
    const auto kick = QOverload<>::of(&QTimer::start);
    connect(m_doc->masterTimer(), &MasterTimer::functionListChanged, m_scopeTimer, kick);
    connect(m_doc, &Doc::functionChanged, m_scopeTimer, kick);
    // The rig's history is the show's: a new or opened show starts clean
    // (an undo would put back, or delete by id, another show's fixtures).
    // A light still flashing (Locate) goes with its show.
    connect(m_doc, &Doc::clearing, this, &Monitor::cancelAllLocateSessions);
    connect(m_doc, &Doc::cleared, this, [this]() {
        if (m_graphicsView != NULL)
            m_graphicsView->clearUndoHistory();
    });
    connect(m_doc, &Doc::loaded, this, [this]() {
        if (m_graphicsView != NULL)
            m_graphicsView->forgetPlacedTargets();
        m_blindCue = 0xFFFFFFFF;
        m_scopeTimer->start();
    });
    if (ShowTreeController *st = m_doc->showTree())
        connect(st, &ShowTreeController::changed, m_scopeTimer, kick);
    m_scopeTimer->start();
}

QSet<quint32> Monitor::targetsUsedBy(Doc *doc, quint32 sceneId)
{
    QSet<quint32> out;
    const Scene *scene = qobject_cast<const Scene *>(doc->function(sceneId));
    if (scene == nullptr)
        return out;
    for (quint32 pid : scene->runtimePalettes())
    {
        const QLCPalette *p = doc->palette(pid);
        if (p == nullptr)
            continue;
        if (p->type() == QLCPalette::Aim && p->stageTargetId() != UINT_MAX)
            out.insert(p->stageTargetId());           // an aim, a line aim
        else if (p->type() == QLCPalette::Effect)
            for (quint32 tid : p->effectTargetBindings())
                out.insert(tid);                    // an effect centred on one
    }
    return out;
}

void Monitor::setBlindCue(quint32 cueId)
{
    if (m_blindCue == cueId)
        return;
    m_blindCue = cueId;
    refreshTargetScope();
}

void Monitor::setAllTargets(bool on)
{
    m_allTargets = on;
    QSettings().setValue(SETTINGS_ALLTARGETS, on);
    refreshTargetScope();
}

void Monitor::refreshTargetScope()
{
    // What is on show: the cue in edit (Blind), else what plays and what
    // Build has loaded.
    QList<quint32> scenes;
    ShowTreeController *st = m_doc->showTree();
    const ShowTree::Cue *blind = (st != nullptr && m_blindCue != 0xFFFFFFFF) ? st->cue(m_blindCue) : nullptr;
    if (blind != nullptr)
    {
        if (const Collection *c = qobject_cast<const Collection *>(m_doc->function(blind->collection)))
            scenes = c->functions();
    }
    else
    {
        if (m_activeSceneId != 0xFFFFFFFF)
            scenes << m_activeSceneId;
        for (Function *f : m_doc->functions())
            if (f->type() == Function::SceneType && f->isRunning() && !scenes.contains(f->id()))
                scenes << f->id();
    }
    QSet<quint32> ids;
    bool any = false;
    for (quint32 sid : scenes)
        if (m_doc->function(sid) != nullptr && m_doc->function(sid)->type() == Function::SceneType)
        {
            any = true;
            ids.unite(targetsUsedBy(m_doc, sid));
        }
    // Nothing on show (or asked for): every target.
    const bool all = m_allTargets || !any;
    if (m_graphicsView != NULL)
        m_graphicsView->setTargetScope(all, ids);
    if (m_overviewView != NULL)
        m_overviewView->setTargetScope(all, ids);
}

void Monitor::refreshStageLooks()
{
    /* Classified again only here, on the toggle: each item re-reads its
       look (a no-op where it did not change), its size and its heads. */
    if (m_graphicsView == nullptr)
        return;
    foreach (Fixture *fx, m_doc->fixtures())
        m_graphicsView->updateFixture(fx->id());
    if (m_graphicsView->scene() != nullptr)
        m_graphicsView->scene()->update();
}

void Monitor::slotFunctionStarted(quint32 id)
{
    if (m_props->displayMode() == MonitorProperties::Graphics)
    {
        QString bgImage = m_props->customBackground(id);
        if (m_graphicsView != NULL && bgImage.isEmpty() == false)
            m_graphicsView->setBackgroundImage(bgImage);
    }
}

Monitor::~Monitor()
{
    cancelAllLocateSessions();

    while (m_monitorFixtures.isEmpty() == false)
        delete m_monitorFixtures.takeFirst();

    saveSettings();

    // The Rig Overview is the main window's child, but asks here: gone first.
    delete m_overviewDlg;

    /* Reset the singleton instance */
    Monitor::s_instance = NULL;
}

void Monitor::initView()
{
    qDebug() << Q_FUNC_INFO;

    /* Both views' toolbars live in one holder, the layout's menu bar, and a
       view switch only shows one and hides the other. The holder is what
       the main window's top bar borrows while this is the current tab
       (MainBar), so it must stay put: setMenuBar() on each switch would
       pull whichever bar it named back out of the top bar. */
    m_toolsHolder = new QWidget(this);
    m_toolsHolder->setObjectName(QStringLiteral("monitorToolbars"));
    QVBoxLayout *holder = new QVBoxLayout(m_toolsHolder);
    holder->setContentsMargins(0, 0, 0, 0);
    holder->setSpacing(0);
    layout()->setMenuBar(m_toolsHolder);
    MainBar::registerTabTools(this, m_toolsHolder);

    initDMXToolbar();
    initDMXView();
    initGraphicsToolbar();
    initGraphicsView();

    showCurrentView();
}

void Monitor::initDMXView()
{
    /* Scroll area that contains the monitor widget */
    m_scrollArea = new QScrollArea(this);
    m_scrollArea->setWidgetResizable(true);
    layout()->addWidget(m_scrollArea);

    /* Monitor widget that contains all MonitorFixtures */
    m_monitorWidget = new QWidget(m_scrollArea);
    m_monitorWidget->setBackgroundRole(QPalette::Dark);
    m_monitorLayout = new MonitorLayout(m_monitorWidget);
    m_monitorLayout->setSpacing(1);
    m_monitorLayout->setContentsMargins(1, 1, 1, 1);

    m_scrollArea->setWidget(m_monitorWidget);

    fillDMXView();
}

void Monitor::fillDMXView()
{
    while (m_monitorFixtures.isEmpty() == false)
        delete m_monitorFixtures.takeFirst();

    m_monitorWidget->setFont(m_props->font());
    m_dmxViewPopulated = false;

    /* Building the fixture widgets is deferred until the DMX view is actually
       shown. Each MonitorFixture creates three stylesheet'd QLabels per DMX
       channel, so a large workspace means tens of thousands of widgets -- and
       every one of them also subscribes to its Fixture's valuesChanged(), so
       an unseen DMX view keeps costing during live output too. If the view is
       on screen right now, rebuild it immediately. */
    if (m_scrollArea != NULL && m_scrollArea->isVisible() == true)
        populateDMXView();
}

void Monitor::populateDMXView()
{
    if (m_dmxViewPopulated == true)
        return;

    m_dmxViewPopulated = true;

    /* Create a bunch of MonitorFixtures for each fixture */
    foreach (Fixture* fxi, m_doc->fixtures())
    {
        Q_ASSERT(fxi != NULL);
        // A staged fixture has no place in a universe grid.
        if (!fxi->isPatched())
            continue;
        if (m_currentUniverse == Universe::invalid() ||
            m_currentUniverse == fxi->universe())
                createMonitorFixture(fxi);
    }

    m_monitorLayout->sort();
    m_monitorWidget->updateGeometry();
}

void Monitor::showDMXView()
{
    qDebug() << Q_FUNC_INFO;

    /* Deferred from fillDMXView(): build the widgets now that they'll be seen */
    populateDMXView();

    hideFixtureItemEditor();

    m_graphicsView->hide();
    m_graphicsToolBar->hide();

    m_DMXToolBar->show();
    m_scrollArea->show();

    if (m_dmxViewCombo != NULL)
    {
        m_dmxViewCombo->blockSignals(true);
        m_dmxViewCombo->setCurrentIndex(0);   // "DMX"
        m_dmxViewCombo->blockSignals(false);
    }

    for (quint32 i = 0; i < m_doc->inputOutputMap()->universesCount(); i++)
    {
        quint32 uniID = m_doc->inputOutputMap()->getUniverseID(i);
        if (m_currentUniverse == Universe::invalid() || uniID == m_currentUniverse)
            m_doc->inputOutputMap()->setUniverseMonitor(i, true);
        else
            m_doc->inputOutputMap()->setUniverseMonitor(i, false);
    }

    /* No local Quit action here any more. There used to be one, so Cmd+Q would
       reach App::close() from this window -- but the main window's Quit has the
       same shortcut, and two actions claiming one sequence in the same scope is
       an ambiguous overload: Qt fires NEITHER and just warns. That is why Cmd+Q
       did nothing here, and Cmd+S nothing at all, since it had no local action
       to be ambiguous with in the first place.

       Both are application-level operations on the one shared document, so
       they are Qt::ApplicationShortcut on the App's own actions now (see
       App::initActions) and fire from whichever window has focus, with the
       save-before-quit gutcheck intact. */
}

void Monitor::initGraphicsView()
{
    m_splitter = new QSplitter(Qt::Horizontal, this);
    layout()->addWidget(m_splitter);
    QWidget* gcontainer = new QWidget(this);
    m_splitter->addWidget(gcontainer);
    QVBoxLayout *gcLayout = new QVBoxLayout(gcontainer);
    gcLayout->setContentsMargins(0, 0, 0, 0);
    gcLayout->setSpacing(0);

    // The canvas sits in a 2x2 grid: rulers along the top and left edges frame
    // the graphics view; the top-left corner is a small filler. The footer bar
    // is added below by initGraphicsFooter().
    QWidget *viewArea = new QWidget(gcontainer);
    QGridLayout *viewGrid = new QGridLayout(viewArea);
    viewGrid->setContentsMargins(0, 0, 0, 0);
    viewGrid->setSpacing(0);

    m_graphicsView = new MonitorGraphicsView(m_doc, this);
    buildFirstSteps(m_graphicsView->viewport());
    if (m_targetsAdjustableAction != NULL)
        m_graphicsView->setTargetsAdjustableWhenLocked(m_targetsAdjustableAction->isChecked());
    // Lights buried in the stage (FIX-15): ringed whenever the footer's entry changes.
    connect(ShowStatus::instance(), &ShowStatus::changed, this, &Monitor::refreshBuried);
    // Lights whose venue correction was skipped: badged on the plot (Q133).
    if (ProgrammerController *pc = m_doc->programmer())
    {
        connect(pc->venueCorrections(), &VenueCorrections::correctionsChanged, this, &Monitor::refreshNeedsFocus);
        connect(pc->venueCorrections(), &VenueCorrections::activeVenueChanged, this, &Monitor::refreshNeedsFocus);
        /* Another venue's house rig came in (docs/design/VENUES.md): its fixtures on the
           plot where that venue has them, the overlay redone. */
        connect(pc->venueCorrections(), &VenueCorrections::activeVenueChanged, this, [this]() {
            if (m_graphicsView == NULL)
                return;
            foreach (quint32 fid, m_props->fixtureItemsID())
            {
                if (m_doc->fixture(fid) == NULL || m_graphicsView->fixtureItemForId(fid) != NULL)
                    continue;
                const PreviewItem item = m_props->fixtureItem(fid, 0, 0);
                m_graphicsView->addFixture(fid, QPointF(item.m_position.x(), item.m_position.y()));
                m_graphicsView->setFixtureGelColor(fid, item.m_color);
                m_graphicsView->setFixtureRotation(fid, item.m_rotation.y());
            }
            applyMapView(m_mapView);
        });
        connect(pc->venueCorrections(), &VenueCorrections::houseRigChanged, this, [this, pc]() {
            if (m_graphicsView == NULL)
                return;
            /* The room lined up again, or the show's upstage line moved
               (docs/design/VENUE_ROLES_DATUM.md): the house rig where it is now. */
            foreach (quint32 fid, pc->venueCorrections()->rig()->venueFixtures())
            {
                if (m_graphicsView->fixtureItemForId(fid) == NULL || !m_props->containsFixture(fid))
                    continue;
                const QVector3D at = m_props->fixtureProperties(fid).m_baseItem.m_position;
                m_graphicsView->moveFixtureTo(fid, QPointF(at.x(), at.y()));
            }
            if (m_mapView == ViewOwner)
                applyMapView(m_mapView);
        });
    }
    m_graphicsView->setRigRestorer([this](const QByteArray &snap) { restoreRig(snap); });
    m_graphicsView->setRigSnapshotter([this]() { return rigSnapshot(); });
    if (m_undoAction != nullptr)
    {
        connect(m_undoAction, &QAction::triggered, m_graphicsView, &MonitorGraphicsView::undoLastMove);
        connect(m_graphicsView, &MonitorGraphicsView::undoChanged, m_undoAction,
                [this]() { m_undoAction->setEnabled(m_graphicsView->canUndo()); });
    }
    // A drag on something held still says why on the status line (Q178).
    connect(m_graphicsView, &MonitorGraphicsView::dragRefused, this, &Monitor::showNotice);
    // A plot edit that would change a cue asks first.
    if (m_doc->showTree() != nullptr)
        m_doc->showTree()->setStageAsker(
            [view = QPointer<MonitorGraphicsView>(m_graphicsView)](const QList<ShowTreeController::StageChange> &changes) {
                return view.isNull() ? ShowTreeController::FollowThem : view->askStageChange(changes);
            });
    connect(m_graphicsView, &MonitorGraphicsView::notice, this, &Monitor::showNotice);
    m_graphicsView->setRenderHint(QPainter::Antialiasing);
    m_graphicsView->setAcceptDrops(true);
    // No frame border so the rulers (aligned to the widget edge) line up
    // exactly with the viewport pixels the tick math produces.
    m_graphicsView->setFrameShape(QFrame::NoFrame);
    m_graphicsView->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    m_graphicsView->setBackgroundBrush(QBrush(QColor(11, 11, 11, 255), Qt::SolidPattern));
    viewGrid->addWidget(m_graphicsView, 1, 1);
    viewGrid->setRowStretch(1, 1);
    viewGrid->setColumnStretch(1, 1);
    /* Over the plot, when a drag edits a blocking set and not Default
       (BLOCKING.md): nobody moves the Default marks by accident. */
    m_blockingBar = new QWidget(gcontainer);
    m_blockingBar->setObjectName(QStringLiteral("blockingBar"));
    m_blockingBar->setAttribute(Qt::WA_StyledBackground);
    {
        QHBoxLayout *bl = new QHBoxLayout(m_blockingBar);
        bl->setContentsMargins(8, 3, 8, 3);
        m_blockingBanner = new QLabel(m_blockingBar);
        m_blockingBanner->setObjectName(QStringLiteral("blockingBanner"));
        m_blockingBanner->setAlignment(Qt::AlignCenter);
        m_blockingBanner->setWordWrap(true);
        bl->addWidget(m_blockingBanner, 1);
        QPushButton *done = new QPushButton(tr("Done"), m_blockingBar);
        done->setObjectName(QStringLiteral("blockingDone"));
        done->setToolTip(tr("Back to dragging targets' homes"));
        done->setFocusPolicy(Qt::NoFocus);
        connect(done, &QPushButton::clicked, this, [this]() { BlockingView::of(m_doc)->done(); });
        bl->addWidget(done);
    }
    m_blockingBar->setVisible(false);
    gcLayout->addWidget(m_blockingBar);
    /* The plot takes what is left and asks for nothing: a graphics view's
       preferred height is its whole scene, and beside that the layout squeezed
       every other row to its least -- the footer's controls under their own
       scroll bar. */
    viewArea->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Ignored);
    gcLayout->addWidget(viewArea, 1);

    // Layers side panel, docked on the LEFT (first splitter pane) as most apps
    // put their layers/objects panel. Hideable via the toolbar toggle.
    m_layersPanel = new MonitorLayersPanel(m_doc, m_graphicsView, this);
    m_splitter->insertWidget(0, m_layersPanel);
    m_splitter->setStretchFactor(0, 0);   // panel: fixed-ish width
    m_splitter->setStretchFactor(1, 1);   // canvas: takes the slack
    // Never let a pane collapse to zero width — otherwise a splitter state saved
    // when the panel was hidden restores it at 0px and the tree stays invisible.
    m_splitter->setChildrenCollapsible(false);
    // The panel's in-panel × hides it by un-checking the toolbar toggle.
    connect(m_layersPanel, &MonitorLayersPanel::closeRequested, this, [this]() {
        if (m_layersAction != NULL)
            m_layersAction->setChecked(false);
    });
    // Inventory panel, docked on the RIGHT: fixtures staged but not yet placed,
    // to drag onto the plot. Hidden until asked for (toolbar "Inventory").
    m_inventoryPanel = new MonitorInventoryPanel(m_doc, m_graphicsView, this);
    m_splitter->addWidget(m_inventoryPanel);
    m_splitter->setStretchFactor(m_splitter->indexOf(m_inventoryPanel), 0);
    m_inventoryPanel->setMinimumWidth(180);
    {
        const bool show = QSettings().value(QStringLiteral("monitor/showInventory"), false).toBool();
        m_inventoryPanel->setVisible(show);
        if (m_inventoryAction != NULL)
        {
            m_inventoryAction->blockSignals(true);
            m_inventoryAction->setChecked(show);
            m_inventoryAction->blockSignals(false);
        }
    }
    connect(m_inventoryPanel, &MonitorInventoryPanel::closeRequested, this, [this]() {
        if (m_inventoryAction != NULL)
            m_inventoryAction->setChecked(false);
    });
    connect(m_inventoryPanel, &MonitorInventoryPanel::addRequested, this, &Monitor::slotAddToInventory);
    // Fixture groups across layers are listed there, not in Plot layers.
    m_inventoryPanel->setLayersPanel(m_layersPanel);
    connect(m_inventoryPanel, &MonitorInventoryPanel::editFixtureGroupRequested, this, [this](quint32 fgId) {
        openGroupLayout(fgId);
        m_layersPanel->reload();
        m_inventoryPanel->reload();
    });
    connect(m_layersPanel, &MonitorLayersPanel::showInInventoryRequested, this, [this](const QString &text) {
        if (m_inventoryAction != NULL)
            m_inventoryAction->setChecked(true);
        m_inventoryPanel->setVisible(true);
        m_inventoryPanel->setFilter(text);
    });
    /* Fixtures waiting to be placed: the panel opens by itself when the first
       one comes (a × on it stays closed until none wait again). Not saved as
       the person's choice. */
    connect(m_inventoryPanel, &MonitorInventoryPanel::waitingChanged, this, [this](int waiting) {
        if (m_placingNew)       // Add Fixture places what it makes: nothing waits for long
            return;
        m_inventoryWaitingNow = waiting;
        if (m_inventoryChecking || m_inventoryCheckQueued)
            return;
        /* Decided at the next idle moment, from a fresh count: what is added
           and placed in one go (a show being read, a fixture made and put on
           the plot) never waits, so it never opens the panel. */
        m_inventoryCheckQueued = true;
        QTimer::singleShot(0, this, [this]() {
            m_inventoryCheckQueued = false;
            if (m_inventoryPanel == NULL)
                return;
            m_inventoryChecking = true;
            m_inventoryPanel->reload();
            m_inventoryChecking = false;
            applyInventoryAuto(m_inventoryWaitingNow);
        });
    });
    setupFirstSteps();
    connect(m_graphicsView, &MonitorGraphicsView::fixturesDropped, this, &Monitor::slotFixturesDropped);
    // The panel keeps itself true to the show (fixtures come and go, get
    // patched, change their look): MonitorInventoryPanel's constructor.
    // A repatch changes which port a fixture is on, so the cable runs follow.
    connect(m_doc, &Doc::fixtureChanged, m_graphicsView, [this](quint32) { m_graphicsView->scheduleNetworkRuns(); });

    // Double-clicking a Fixture Group node in the panel opens its head-layout editor.
    /* "Show in Layers" from the plot's menu: open the list if it is hidden,
       then bring the row into view. */
    connect(m_graphicsView, &MonitorGraphicsView::selectInLayersRequested, this,
            [this](const QList<QPair<QString, quint32> > &objects) {
        if (m_layersPanel != nullptr)
            m_layersPanel->followMapSelection(objects);
    });
    connect(m_graphicsView, &MonitorGraphicsView::groupCreated, this, [this](quint32 gid) {
        showNotice(tr("Made “%1”, a Stage Group: it moves together. %2 undoes it")
                       .arg(m_doc->monitorProperties()->group(gid).name,
                            QKeySequence(QKeySequence::Undo).toString(QKeySequence::NativeText)));
        if (m_layersPanel == nullptr || !m_layersPanel->isVisible())
            return;
        m_layersPanel->reload();
        m_layersPanel->editGroupName(gid);
    });
    connect(m_graphicsView, &MonitorGraphicsView::revealInLayersRequested, this,
            [this](const QString &kind, quint32 id) {
        if (m_layersPanel == nullptr)
            return;
        if (!m_layersPanel->isVisible())
            m_layersPanel->setVisible(true);
        m_layersPanel->reload();
        m_layersPanel->revealItem(kind, id);
    });
    connect(m_layersPanel, &MonitorLayersPanel::editFixtureGroupRequested,
            this, [this](quint32 fgId) { openGroupLayout(fgId); if (m_layersPanel) m_layersPanel->reload(); });

    connect(m_graphicsView, SIGNAL(fixtureMoved(quint32,QPointF)),
            this, SLOT(slotFixtureMoved(quint32,QPointF)));
    connect(m_graphicsView, &MonitorGraphicsView::centrePanRequested, this,
            [this](const QList<quint32> &ids) { centrePanOnStage(ids); });
    connect(m_graphicsView, &MonitorGraphicsView::takeFitRequested, this,
            [this](quint32 fid) { takeFittedOffsets(fid); });
    connect(m_graphicsView, SIGNAL(viewClicked(QMouseEvent*)),
            this, SLOT(slotViewClicked()));
    connect(m_graphicsView, &MonitorGraphicsView::fixtureDoubleClicked,
            this, &Monitor::slotFixtureDoubleClicked);
    connect(m_graphicsView, &MonitorGraphicsView::trussDoubleClicked,
            this, &Monitor::slotTrussDoubleClicked);
    connect(m_graphicsView, &MonitorGraphicsView::trussRemoveRequested,
            this, &Monitor::slotTrussRemoveRequested);
    connect(m_graphicsView, &MonitorGraphicsView::addBarToTrussRequested,
            this, &Monitor::slotAddBarToTruss);
    connect(m_graphicsView, &MonitorGraphicsView::addBarToPipeRequested,
            this, &Monitor::slotAddBarToPipe);
    connect(m_graphicsView, &MonitorGraphicsView::platformRemoveRequested,
            this, &Monitor::slotPlatformRemoveRequested);
    connect(m_graphicsView, &MonitorGraphicsView::pipeRemoveRequested,
            this, &Monitor::slotPipeRemoveRequested);
    connect(m_graphicsView, &MonitorGraphicsView::hangerRemoveRequested,
            this, &Monitor::slotHangerRemoveRequested);
    connect(m_graphicsView, &MonitorGraphicsView::hangerDoubleClicked,
            this, &Monitor::slotEditHanger);
    connect(m_graphicsView, &MonitorGraphicsView::zoneDoubleClicked,
            this, &Monitor::slotEditNoLightZone);
    connect(m_graphicsView, &MonitorGraphicsView::zoneRemoveRequested,
            this, &Monitor::slotRemoveNoLightZone);
    connect(m_graphicsView, &MonitorGraphicsView::zoneMoved,
            this, &Monitor::slotMoveNoLightZone);
    connect(m_graphicsView, &MonitorGraphicsView::houseAreaDoubleClicked,
            this, &Monitor::slotEditHouseArea);
    connect(m_graphicsView, &MonitorGraphicsView::houseAreaRemoveRequested,
            this, &Monitor::slotRemoveHouseArea);
    connect(m_graphicsView, &MonitorGraphicsView::houseAreaMoved,
            this, &Monitor::slotMoveHouseArea);
    connect(m_graphicsView, &MonitorGraphicsView::standRemoveRequested,
            this, &Monitor::slotStandRemoveRequested);
    connect(m_graphicsView, &MonitorGraphicsView::sceneryRemoveRequested,
            this, &Monitor::slotSceneryRemoveRequested);
    connect(m_graphicsView, &MonitorGraphicsView::sceneryDoubleClicked,
            this, &Monitor::slotEditScenery);
    connect(m_graphicsView, &MonitorGraphicsView::towerRemoveRequested,
            this, &Monitor::slotTowerRemoveRequested);
    connect(m_graphicsView, &MonitorGraphicsView::imageDoubleClicked,
            this, &Monitor::slotEditImage);
    connect(m_graphicsView, &MonitorGraphicsView::imageRemoveRequested,
            this, &Monitor::slotImageRemoveRequested);
    connect(m_graphicsView, &MonitorGraphicsView::platformDoubleClicked,
            this, &Monitor::slotPlatformDoubleClicked);
    connect(m_graphicsView, &MonitorGraphicsView::stagePieceDoubleClicked,
            this, &Monitor::editStagePiece);
    // A stage piece dragged or shown from its menu: what reads from it follows.
    connect(m_graphicsView, &MonitorGraphicsView::stagePiecesChanged, this, [this]() {
        m_graphicsView->updateTargets();
        foreach (StructureStudioView *v, findChildren<StructureStudioView *>())
            v->update();
        if (m_overviewView != NULL)
            m_overviewView->update();
    });
    connect(m_graphicsView, &MonitorGraphicsView::pipeDoubleClicked,
            this, &Monitor::slotEditPipe);
    connect(m_graphicsView, &MonitorGraphicsView::standDoubleClicked,
            this, &Monitor::slotEditStand);
    connect(m_graphicsView, &MonitorGraphicsView::towerDoubleClicked,
            this, &Monitor::slotEditTower);
    connect(m_graphicsView, &MonitorGraphicsView::studioGroupEditRequested,
            this, &Monitor::openGroupStudio);
    connect(m_graphicsView, &MonitorGraphicsView::powerDoubleClicked,
            this, [this](quint32) {
        PowerDistributionDialog dlg(m_doc, this);
        dlg.exec();
        m_graphicsView->updatePowerSources();
        if (m_layersPanel) m_layersPanel->reload();
    });
    connect(m_graphicsView, &MonitorGraphicsView::networkDoubleClicked,
            this, &Monitor::slotEditNetworkNode);
    connect(m_graphicsView, &MonitorGraphicsView::networkRemoveRequested,
            this, &Monitor::slotNetworkNodeRemoveRequested);
    connect(m_graphicsView, &MonitorGraphicsView::targetDoubleClicked,
            this, &Monitor::slotTargetDoubleClicked);
    connect(m_graphicsView, &MonitorGraphicsView::addItemRequested, this,
            [this](const QString &what, QPointF scenePos) {
        /* The menus ask, this places: one path for "add one of these here",
           whether the click was on bare deck or on a platform. */
        m_pendingAddScenePos = scenePos;
        if (what == QLatin1String("fixture"))     slotAddFixture();
        else if (what == QLatin1String("target")) slotAddTarget();
        else if (what == QLatin1String("targetline")) slotAddTargetLine();
        else if (what == QLatin1String("person")) slotAddPerson();
        else if (what == QLatin1String("people"))
        {
            /* On a riser: that riser, with any others selected. */
            QList<quint32> ids = selectedPlatformIds();
            const QPointF mm = m_graphicsView->pixelsToRealPosition(scenePos.x(), scenePos.y());
            const quint32 at = m_props->platformIdAt(float(mm.x() / 1000.0), float(mm.y() / 1000.0));
            if (m_props->platform(at) != nullptr && !ids.contains(at))
                ids.prepend(at);
            slotFillWithPeople(ids);
        }
    });
    connect(m_graphicsView, &MonitorGraphicsView::contextMenuRequested,
            this, &Monitor::slotCanvasContextMenu);
    connect(m_graphicsView, &MonitorGraphicsView::addFixtureToTrussRequested,
            this, &Monitor::slotAddFixtureToTruss);
    connect(m_graphicsView, &MonitorGraphicsView::mapSelectionChanged,
            this, &Monitor::slotMapSelectionChanged);
    // QUEUED: a structure change can originate mid-drag-drop; rebuilding the
    // tree synchronously would free rows Qt's drag machinery still holds. Queued
    // delivery defers the reload until the drop event has fully unwound.
    connect(m_graphicsView, &MonitorGraphicsView::mapStructureChanged,
            this, [this]() { if (m_layersPanel) m_layersPanel->reload(); },
            Qt::QueuedConnection);

    QSettings settings;
    QVariant var2 = settings.value(SETTINGS_VSPLITTER);
    if (var2.isValid() == true)
        m_splitter->restoreState(var2.toByteArray());

    // Restore the layers-panel visibility (visible by default so it's
    // discoverable). The matching toolbar action is synced in initGraphicsToolbar().
    const bool showLayers = settings.value(SETTINGS_LAYERS_PANEL, true).toBool();
    m_layersPanel->setVisible(showLayers);
    if (showLayers)
    {
        // Guarantee the panel gets real width even if the restored splitter
        // state (saved with one pane) would otherwise give it zero. Panel is the
        // left pane (index 0).
        const int total = qMax(600, m_splitter->width());
        m_splitter->setSizes(QList<int>() << 260 << (total - 260));
    }
    if (m_layersAction != NULL)
    {
        m_layersAction->blockSignals(true);
        m_layersAction->setChecked(showLayers);
        m_layersAction->blockSignals(false);
    }

    initGraphicsFooter(gcontainer, viewArea);

    fillGraphicsView();
}

void Monitor::initGraphicsFooter(QWidget *gcontainer, QWidget *viewArea)
{
    QGridLayout *viewGrid = qobject_cast<QGridLayout *>(viewArea->layout());

    /* ---- Ruler strips framing the canvas (top + left edges) ---- */
    m_rulerCorner = new QWidget(viewArea);
    m_rulerCorner->setFixedSize(MonitorRuler::thickness(), MonitorRuler::thickness());
    m_rulerCorner->setAutoFillBackground(true);
    {
        QPalette pal = m_rulerCorner->palette();
        pal.setColor(QPalette::Window, QColor(26, 26, 26));
        m_rulerCorner->setPalette(pal);
    }
    // The Layers popout handle lives IN the ruler corner (top-left, at the
    // rulers' intersection), not floating over the grid.
    if (m_layersAction != NULL)
    {
        QToolButton *layersHandle = new QToolButton(m_rulerCorner);
        layersHandle->setDefaultAction(m_layersAction);
        layersHandle->setAutoRaise(true);
        layersHandle->setIconSize(QSize(14, 14));
        layersHandle->setToolTip(tr("Show or hide the Plot layers sidebar"));
        QVBoxLayout *cl = new QVBoxLayout(m_rulerCorner);
        cl->setContentsMargins(1, 1, 1, 1);
        cl->addWidget(layersHandle);
    }

    m_hRuler = new MonitorRuler(m_graphicsView, MonitorRuler::Horizontal, viewArea);
    m_vRuler = new MonitorRuler(m_graphicsView, MonitorRuler::Vertical, viewArea);
    if (viewGrid != NULL)
    {
        viewGrid->addWidget(m_rulerCorner, 0, 0);
        viewGrid->addWidget(m_hRuler, 0, 1);
        viewGrid->addWidget(m_vRuler, 1, 0);
    }

    // Live readout: mouse-move over the canvas updates the footer label and the
    // ruler cursor markers.
    connect(m_graphicsView, &MonitorGraphicsView::cursorReadout,
            this, [this](QPointF hv) {
        if (m_readoutLabel == NULL)
            return;
        /* Along the stage's width the rulers count from the centre line:
           read it the same way, SR or SL of it (stage right is -X). */
        /* The readout comes in grid units; it reads in Settings > Units,
           to the millimetre (feet: the hundredth of an inch). */
        const double mmPerUnit = double(m_props->gridUnitMetres()) * 1000.0;
        auto part = [this, mmPerUnit](bool horizontal, qreal v) {
            const double mm = std::round(double(v) * mmPerUnit);
            if (!m_graphicsView->rulerFromCentreLine(horizontal))
                return tr("%1: %2").arg(m_graphicsView->axisName(horizontal), MeasurementUnits::formatLength(mm));
            if (qAbs(mm) < 0.5)
                return tr("CL");
            return tr("%1 %2").arg(v < 0 ? tr("SR") : tr("SL"), MeasurementUnits::formatLength(qAbs(mm)));
        };
        m_readoutLabel->setText(tr("%1   %2").arg(part(true, hv.x()), part(false, hv.y())));
    });
    // Move the ruler cursor markers in sync (needs the viewport pixel, which we
    // recompute from the readout is awkward — instead track the raw mouse via an
    // event filter on the viewport).
    m_graphicsView->viewport()->installEventFilter(this);

    /* The band follows the view and the selection, not only the mouse: it
       was recomputed on a mouse move over the canvas alone, so a zoom from
       the keyboard, a scroll, a quarter turn, a selection made in the Layers
       panel or a nudge left it where the item USED to be on screen. Queued:
       the scene says its selection changed while items are being rebuilt. */
    connect(m_graphicsView, &MonitorGraphicsView::rulersChanged,
            this, [this]() { refreshRulerBand(); }, Qt::QueuedConnection);
    connect(m_graphicsView->scene(), &QGraphicsScene::selectionChanged,
            this, [this]() { refreshRulerBand(); }, Qt::QueuedConnection);
    connect(m_graphicsView->scene(), &QGraphicsScene::changed,
            this, [this]() { refreshRulerBand(); }, Qt::QueuedConnection);

    // After an origin pick completes, un-arm any UI affordance and refresh.
    connect(m_graphicsView, &MonitorGraphicsView::originPicked,
            this, [this]() { m_graphicsView->refreshRulers(); });

    /* ---- Footer measurement bar ---- */
    QWidget *footer = new QWidget(gcontainer);
    footer->setAutoFillBackground(true);
    {
        QPalette pal = footer->palette();
        pal.setColor(QPalette::Window, QColor(34, 34, 34));
        footer->setPalette(pal);
    }
    // Its labels, readable on the dark bar: a light theme's own text is black.
    const QString onDark = QStringLiteral("QLabel { color: #dcdcdc; }");  // colour-ok: the bar is dark in every theme
    auto label = [footer, onDark](const QString &text) {
        QLabel *l = new QLabel(text, footer);
        l->setStyleSheet(onDark);
        return l;
    };
    QHBoxLayout *fl = new QHBoxLayout(footer);
    fl->setContentsMargins(6, 2, 6, 2);
    fl->setSpacing(6);

    auto addSep = [&]() {
        QFrame *sep = new QFrame();
        sep->setFrameShape(QFrame::VLine);
        sep->setFrameShadow(QFrame::Sunken);
        fl->addWidget(sep);
    };

    // ---- Size: [x] [y] [units] ----  (Overlay + View live on the RIGHT below)
    QVector3D gridSize = m_props->gridSize();
    /* One "Grid" control instead of six widgets. The button itself is the
       show/hide toggle -- the thing actually reached for during a session --
       and the SETUP behind it (stage size, units, subdivisions) lives in its
       drop-down, because those are set once when a show is built and then left
       alone. MenuButtonPopup keeps the toggle a single click; only the arrow
       opens the menu. The widgets and their connections are unchanged, just
       re-homed, so nothing about their behaviour moves with them. */
    m_gridWSpin = new QSpinBox();
    m_gridWSpin->setMinimum(1);
    m_gridWSpin->setValue(gridSize.x());
    connect(m_gridWSpin, SIGNAL(valueChanged(int)), this, SLOT(slotGridWidthChanged(int)));

    m_gridHSpin = new QSpinBox();
    m_gridHSpin->setMinimum(1);
    m_gridHSpin->setValue(gridSize.z());
    connect(m_gridHSpin, SIGNAL(valueChanged(int)), this, SLOT(slotGridHeightChanged(int)));

    // The unit is the person's, set in Settings -> Units (App applies it to
    // the show); shown here, not chosen here.
    m_unitsLabel = new QLabel();
    m_unitsLabel->setObjectName(QStringLiteral("monitorGridUnitsLabel"));
    updateUnitsLabel();

    m_gridSubdivSpin = new QSpinBox();
    m_gridSubdivSpin->setMinimum(1);
    m_gridSubdivSpin->setMaximum(8);
    m_gridSubdivSpin->setValue(m_props->gridSubdivisions());
    m_gridSubdivSpin->setToolTip(tr("Number of sub-divisions drawn inside each grid cell"));
    connect(m_gridSubdivSpin, SIGNAL(valueChanged(int)), this, SLOT(slotGridSubdivisionsChanged(int)));

    QToolButton *gridBtn = new QToolButton(footer);
    gridBtn->setText(tr("Grid"));
    gridBtn->setCheckable(true);
    gridBtn->setChecked(true);
    gridBtn->setToolTip(tr("Show or hide the grid lines — the arrow sets the "
                           "stage size, units and subdivisions"));
    gridBtn->setPopupMode(QToolButton::MenuButtonPopup);
    {
        QWidget *gw = new QWidget(footer);
        QFormLayout *gfl = new QFormLayout(gw);
        gfl->setContentsMargins(10, 8, 10, 8);
        QWidget *sizeRow = new QWidget(gw);
        QHBoxLayout *srl = new QHBoxLayout(sizeRow);
        srl->setContentsMargins(0, 0, 0, 0);
        srl->addWidget(m_gridWSpin);
        srl->addWidget(new QLabel("x", sizeRow));
        srl->addWidget(m_gridHSpin);
        gfl->addRow(tr("Stage size:"), sizeRow);
        gfl->addRow(tr("Units:"), m_unitsLabel);
        gfl->addRow(tr("Subdivisions:"), m_gridSubdivSpin);

        QMenu *gm = new QMenu(gridBtn);
        QWidgetAction *wa = new QWidgetAction(gm);
        wa->setDefaultWidget(gw);
        gm->addAction(wa);
        gridBtn->setMenu(gm);
    }
    fl->addWidget(gridBtn);
    connect(gridBtn, &QToolButton::toggled, this, [this](bool on) {
        m_graphicsView->setGridVisible(on);
        QSettings().setValue(SETTINGS_GRID, on);
    });

    // Snap: a dedicated on/off toggle, plus the division to snap to.
    m_snapToggle = new QToolButton(footer);
    m_snapToggle->setText(tr("Snap"));
    m_snapToggle->setCheckable(true);
    m_snapToggle->setChecked(m_props->snapDivisions() > 0);
    m_snapToggle->setToolTip(tr("Snap what you move to the grid: fixtures, trusses, towers, pipes, decks, "
                                "scenery and power and network gear; the arrow picks the division"));
    m_snapToggle->setPopupMode(QToolButton::MenuButtonPopup);
    fl->addWidget(m_snapToggle);

    m_snapCombo = new QComboBox();
    m_snapCombo->addItem(tr("Full"), 1);
    m_snapCombo->addItem(tr("1/2"), 2);
    m_snapCombo->addItem(tr("1/4"), 4);
    {
        const int d = m_props->snapDivisions();
        int snapIdx = m_snapCombo->findData(d > 0 ? d : 1);
        if (snapIdx >= 0)
            m_snapCombo->setCurrentIndex(snapIdx);
    }
    m_snapCombo->setEnabled(m_snapToggle->isChecked());
    m_snapCombo->setToolTip(tr("Grid subdivision to snap to"));
    {
        QWidget *sw = new QWidget(footer);
        QFormLayout *sfl = new QFormLayout(sw);
        sfl->setContentsMargins(10, 8, 10, 8);
        sfl->addRow(tr("Snap to:"), m_snapCombo);
        QMenu *sm = new QMenu(m_snapToggle);
        QWidgetAction *wa = new QWidgetAction(sm);
        wa->setDefaultWidget(sw);
        sm->addAction(wa);
        m_snapToggle->setMenu(sm);
    }

    auto applySnap = [this]() {
        const int div = m_snapToggle->isChecked() ? m_snapCombo->currentData().toInt() : 0;
        m_snapCombo->setEnabled(m_snapToggle->isChecked());
        m_graphicsView->setSnapDivisions(div);
        m_props->setSnapDivisions(div);
        m_doc->setModified();
    };
    connect(m_snapToggle, &QToolButton::toggled, this, [applySnap](bool) { applySnap(); });
    connect(m_snapCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [applySnap](int) { applySnap(); });

    /* separator */
    {
        QFrame *sep = new QFrame();
        sep->setFrameShape(QFrame::VLine);
        sep->setFrameShadow(QFrame::Sunken);
        fl->addWidget(sep);
    }

    /* One "Show" menu instead of four separate toggles. They are all the same
       kind of thing -- what gets DRAWN on the plot -- so they read better as a
       checklist than as four competing buttons, and the row gets three slots
       back. QActions rather than QToolButtons: the restore code below sets them
       with the same blockSignals()/setChecked() calls either way. */
    QToolButton *showBtn = new QToolButton(footer);
    showBtn->setText(tr("Show"));
    showBtn->setPopupMode(QToolButton::InstantPopup);
    showBtn->setToolTip(tr("Choose what is drawn on the plot"));
    QMenu *showMenu = new QMenu(showBtn);
    showBtn->setMenu(showMenu);
    fl->addWidget(showBtn);

    QAction *rulerBtn = showMenu->addAction(tr("Rulers"));
    rulerBtn->setCheckable(true);
    rulerBtn->setToolTip(tr("Show or hide the measurement rulers"));
    connect(rulerBtn, &QAction::toggled, this, [this](bool on) { setRulersVisible(on); });

    QAction *labelsBtn = showMenu->addAction(tr("Fixture Labels"));
    labelsBtn->setCheckable(true);
    labelsBtn->setChecked(m_props->labelsVisible());
    connect(labelsBtn, &QAction::toggled, this, [this](bool on) { slotShowLabels(on); });

    /* What the labels say: any of the fields, per show. A submenu of Show, so
       the menu count is the same. */
    {
        QMenu *fieldsMenu = showMenu->addMenu(tr("Label Fields"));
        fieldsMenu->setObjectName(QStringLiteral("labelFieldsMenu"));
        fieldsMenu->setToolTip(tr("What each fixture's label says on the plot. Saved with the show."));
        const struct { int bit; const char *name; const char *obj; } fields[] = {
            { MonitorProperties::LabelName, "Name", "labelFieldName" },
            { MonitorProperties::LabelUnit, "Unit #", "labelFieldUnit" },
            { MonitorProperties::LabelChannel, "Channel / ID", "labelFieldChannel" },
            { MonitorProperties::LabelAddress, "Address (U.ch)", "labelFieldAddress" },
            { MonitorProperties::LabelGel, "Colour / gel", "labelFieldGel" },
            { MonitorProperties::LabelMode, "Mode", "labelFieldMode" },
            { MonitorProperties::LabelOwner, "Owner", "labelFieldOwner" } };
        for (const auto &f : fields)
        {
            QAction *a = fieldsMenu->addAction(tr(f.name));
            a->setObjectName(QString::fromLatin1(f.obj));
            a->setCheckable(true);
            a->setChecked((m_props->labelFields() & f.bit) != 0);
            const int bit = f.bit;
            connect(a, &QAction::toggled, this, [this, bit](bool on) {
                RigEditSession edit(this);
                int mask = m_props->labelFields();
                mask = on ? (mask | bit) : (mask & ~bit);
                m_props->setLabelFields(mask);
                if (m_graphicsView != nullptr)
                    m_graphicsView->refreshFixtureLabels();
            });
        }
    }

    /* Fixtures left on Auto drawn as their closest stage look (an LED PAR,
       a moving head spot...) instead of by their definition's type. Per
       show, saved with it; one Ctrl+Z, like any change to the plot. */
    QAction *autoLooksBtn = showMenu->addAction(tr("Show Auto Fixtures as Their Closest Plot Symbol"));
    autoLooksBtn->setObjectName(QStringLiteral("autoStageLooksAction"));
    autoLooksBtn->setCheckable(true);
    autoLooksBtn->setChecked(m_props->autoStageLooks());
    autoLooksBtn->setToolTip(tr("Show every fixture whose Plot symbol is Auto as the symbol its type is "
                                "closest to -- its icon in the lists, and its shape on the plot and in the studio. Saved with the show."));
    connect(autoLooksBtn, &QAction::toggled, this, [this](bool on) {
        if (on == m_props->autoStageLooks())
            return;
        RigEditSession edit(this);
        m_props->setAutoStageLooks(on);     // autoStageLooksChanged(): redrawn below
        m_doc->setModified();
    });
    connect(m_props, &MonitorProperties::autoStageLooksChanged, this, [this, autoLooksBtn](bool on) {
        autoLooksBtn->blockSignals(true);
        autoLooksBtn->setChecked(on);
        autoLooksBtn->blockSignals(false);
        refreshStageLooks();
    });

    /* Fixtures-on-structures. A truss or riser covered by its own fixtures is
       hard to click in the top view; hiding them clears the plot while
       structures are being placed. Free-standing fixtures are never hidden --
       there is nothing under them to reach. */
    QAction *mountedBtn = showMenu->addAction(tr("Fixtures on the Rig"));
    mountedBtn->setCheckable(true);
    mountedBtn->setToolTip(tr("Show or hide the fixtures mounted on trusses, "
                              "pipes, towers and platforms, so the structure "
                              "underneath can be clicked"));
    connect(mountedBtn, &QAction::toggled, this, [this](bool on) {
        m_graphicsView->setMountedFixturesVisible(on);
        QSettings().setValue(SETTINGS_MOUNTEDFIXTURES, on);
    });

    /* Where the selected moving heads cannot aim: a design aid for deciding
       how to rig them (on top of a tower, or hung under a bar) before the
       load-in, so not remembered between sessions. */
    QAction *reachBtn = showMenu->addAction(tr("Where Selected Heads CANNOT Reach"));
    reachBtn->setCheckable(true);
    reachBtn->setToolTip(tr("Shade, in the top view, where the selected moving "
                            "heads cannot point at subject height"));
    connect(reachBtn, &QAction::toggled, this, [this](bool on) {
        m_graphicsView->setReachOverlayVisible(on);
    });

    /* Where the selected heads' light lands: the answer to "what is this
       fixture covering", and what a count bubble shows when you double-click
       it. Top view, and not remembered -- it is a question you ask, not a way
       you leave the plot. */
    QAction *projectionBtn = showMenu->addAction(tr("Light Footprint: Everywhere Selected Heads CAN Light"));
    projectionBtn->setCheckable(true);
    projectionBtn->setToolTip(tr("Shade every part of the deck the selected heads "
                                 "can put light on, with where each is pointed "
                                 "now drawn on top"));
    connect(projectionBtn, &QAction::toggled, this, [this](bool on) {
        m_graphicsView->setProjectionOverlayVisible(on);
    });
    /* Asking for one head's footprint from its own menu switches the overlay
       on; the tick here has to say so, or the next click on it turns them OFF
       by "turning them on". */
    connect(m_graphicsView, &MonitorGraphicsView::projectionOverlayChanged,
            projectionBtn, [projectionBtn](bool on) {
        QSignalBlocker block(projectionBtn);
        projectionBtn->setChecked(on);
    });

    /* RC8: what lit lasers and star lasers throw, on the Top plot -- every
       lit one, in its live colour. A view choice, remembered; on. */
    QAction *laserBtn = showMenu->addAction(tr("Laser && Star Output"));
    laserBtn->setObjectName(QStringLiteral("showLaserOutput"));
    laserBtn->setCheckable(true);
    laserBtn->setChecked(m_graphicsView->emissionOverlayVisible());
    laserBtn->setToolTip(tr("In the top view, where each lit laser's beams and each star laser's "
                            "stars land -- the floor, a deck, the cyc -- in its live colour"));
    connect(laserBtn, &QAction::toggled, this, [this](bool on) {
        m_graphicsView->setEmissionOverlayVisible(on);
    });

    /* Line of sight: what stands in a beam's way. The kinds are the
       stage's own (saved with the show) and are what a follow spot's Fade
       When Blocked, an Aim look's "Dim lights that can't see the target" and
       the blocked aim traces go by; whether the rig views stop beams at
       them too is a view choice, remembered here. */
    QMenu *sightMenu = showMenu->addMenu(tr("Line of Sight"));
    sightMenu->setObjectName("lineOfSightMenu");
    sightMenu->setToolTipsVisible(true);
    QAction *sightBeams = sightMenu->addAction(tr("Beams Stop at What Is in Their Way"));
    sightBeams->setObjectName("lineOfSightBeams");
    sightBeams->setCheckable(true);
    sightBeams->setToolTip(tr("In the 3D views, a beam stops at a tower, a truss or a riser's "
                              "side in its way, as it already does at decks, drapes and walls"));
    {
        const bool on = QSettings().value(SETTINGS_LINEOFSIGHT, false).toBool();
        sightBeams->setChecked(on);
        StructureStudioView::setLineOfSightBeams(on);
    }
    StructureStudioView::setStageLinesThrough(QSettings().value(SETTINGS_LINESTHROUGH, false).toBool());
    connect(sightBeams, &QAction::toggled, this, [this](bool on) {
        StructureStudioView::setLineOfSightBeams(on);
        QSettings().setValue(SETTINGS_LINEOFSIGHT, on);
        foreach (StructureStudioView *v, findChildren<StructureStudioView *>())
            v->update();
    });
    sightMenu->addSection(tr("What blocks a beam"));
    foreach (int kind, BeamOcclusion::kinds())
    {
        QAction *k = sightMenu->addAction(BeamOcclusion::kindName(kind));
        k->setObjectName(QStringLiteral("lineOfSightKind%1").arg(kind));
        k->setCheckable(true);
        k->setChecked((m_props->occlusionKinds() & kind) != 0);
        if (kind == BeamOcclusion::Trusses || kind == BeamOcclusion::Pipes
            || kind == BeamOcclusion::Stands)
            k->setToolTip(tr("Only when at least %1 thick: a beam lights round a thin pipe")
                              .arg(MeasurementUnits::formatMetres(double(m_props->occlusionMinSize()))));
        connect(k, &QAction::toggled, this, [this, kind](bool on) {
            const int kinds = m_props->occlusionKinds();
            m_props->setOcclusionKinds(on ? (kinds | kind) : (kinds & ~kind));
            m_doc->setModified();
            m_graphicsView->updateAimLines();
            foreach (StructureStudioView *v, findChildren<StructureStudioView *>())
                v->update();
        });
    }
    // A show loaded later brings its own kinds: tick them to match on opening.
    connect(sightMenu, &QMenu::aboutToShow, this, [this, sightMenu]() {
        foreach (QAction *a, sightMenu->actions())
        {
            const QString name = a->objectName();
            if (!name.startsWith(QLatin1String("lineOfSightKind")))
                continue;
            const int kind = name.mid(15).toInt();
            QSignalBlocker block(a);
            a->setChecked((m_props->occlusionKinds() & kind) != 0);
        }
    });

    /* Item 10: the targets the cue on show uses, or All targets. */
    {
        QAction *allAct = showMenu->addAction(tr("All Targets"));
        allAct->setObjectName(QStringLiteral("showAllTargets"));
        allAct->setCheckable(true);
        allAct->setChecked(m_allTargets);
        allAct->setToolTip(tr("Every stage target. Off: only the targets the cue on show aims at "
                              "(all of them when nothing plays)"));
        connect(allAct, &QAction::toggled, this, [this](bool on) { setAllTargets(on); });
        connect(showMenu, &QMenu::aboutToShow, allAct, [this, allAct]() {
            QSignalBlocker block(allAct);
            allAct->setChecked(m_allTargets);
        });
    }

    /* The lines any stage has: on no layer, as nobody added them. The teal
       cross is this computer's way of looking; the rest are the show's. */
    QMenu *linesMenu = showMenu->addMenu(tr("Stage Lines"));
    linesMenu->setObjectName(QStringLiteral("stageLinesMenu"));
    linesMenu->setToolTipsVisible(true);
    QAction *centerBtn = linesMenu->addAction(tr("Centre Cross"));
    centerBtn->setObjectName(QStringLiteral("showCentreCross"));
    centerBtn->setToolTip(tr("The teal cross through the middle of the grid. Remembered on this "
                             "computer; the lines below are saved with the show."));
    centerBtn->setCheckable(true);
    m_graphicsView->addStageLineActions(linesMenu);
    connect(centerBtn, &QAction::toggled, this, [this](bool on) {
        m_graphicsView->setCenterLinesVisible(on);
        QSettings().setValue(SETTINGS_CENTERLINES, on);
    });

    /* Where each target is ("SL 2.4 · US 3.1 m"), written beside it on the
       plot and the Rig Overview: a way of looking, so it is here with the
       other view toggles. The lines it measures from are in Stage Lines,
       above, and are set and dragged on the plot. On unless turned off; the
       show's, but no undo step. */
    {
        QAction *positionsAct = showMenu->addAction(tr("Target Positions"));
        positionsAct->setObjectName(QStringLiteral("showTargetPositions"));
        positionsAct->setCheckable(true);
        positionsAct->setChecked(m_props->targetPositionsVisible());
        positionsAct->setToolTip(tr("Write where each target is beside it, measured from the "
                                    "centre line and the number line"));
        connect(positionsAct, &QAction::toggled, this, [this](bool on) {
            if (m_props->targetPositionsVisible() == on)
                return;
            m_props->setTargetPositionsVisible(on);
            stageMarksChanged();
        });
        // A show loaded later brings its own: tick it to match on opening.
        connect(showMenu, &QMenu::aboutToShow, positionsAct, [this, positionsAct]() {
            QSignalBlocker block(positionsAct);
            positionsAct->setChecked(m_props->targetPositionsVisible());
        });
    }

    // Origin / centering control: click-to-place or a preset. The ⌖ glyph
    // marks it as the "set the 0,0 origin / centre" control.
    QToolButton *originBtn = new QToolButton(footer);
    originBtn->setText(QString::fromUtf8("\xE2\x8C\x96") + tr(" 0,0"));
    originBtn->setPopupMode(QToolButton::InstantPopup);
    originBtn->setToolTip(tr("Set where the rulers read 0,0 (origin / centre)"));
    {
        QMenu *om = new QMenu(originBtn);
        om->addAction(tr("Click to Place 0,0…"), this, [this]() {
            m_graphicsView->beginPickOrigin();
        });
        om->addSeparator();
        om->addAction(tr("Stage Centre"), this, [this]() {
            const double mpu = double(m_props->gridUnitMetres());   // grid cells to metres
            m_graphicsView->setStageOriginMetres(
                QPointF(m_props->gridSize().x() * mpu / 2.0,
                        m_props->gridSize().z() * mpu / 2.0));
        });
        om->addAction(tr("Downstage Centre"), this, [this]() {
            const double mpu = double(m_props->gridUnitMetres());   // grid cells to metres
            m_graphicsView->setStageOriginMetres(
                QPointF(m_props->gridSize().x() * mpu / 2.0,
                        m_props->gridSize().z() * mpu));
        });
        om->addAction(tr("Top-left (0,0)"), this, [this]() {
            m_graphicsView->setStageOriginMetres(QPointF(0, 0));
        });
        originBtn->setMenu(om);
    }
    fl->addWidget(originBtn);

    fl->addStretch(1);

    // Blocking (BLOCKING.md): the picker is the toolbar's Blocking button;
    // its state, and the banner's, as they are now (no redraw: the plot drew
    // its targets in it).
    connect(BlockingView::of(m_doc), &BlockingView::changed, this, &Monitor::refreshBlocking);
    connect(m_doc->showTree(), &ShowTreeController::previewTargetMovesChanged, this, [this]() {
        if (m_graphicsView != nullptr)
            m_graphicsView->targetsPreviewed();
    });
    m_shownBlocking = BlockingView::of(m_doc)->blocking();
    refreshBlockingBar();
    fillBlockingCombo();
    if (ShowTreeController *st = m_doc->showTree())
    {
        connect(st, &ShowTreeController::editedCueChanged, this, &Monitor::refreshRecordMoves);
        connect(st, &ShowTreeController::recordingMovesChanged, this, &Monitor::refreshRecordMoves);
        connect(st, &ShowTreeController::changed, this, &Monitor::refreshRecordMoves);
    }
    connect(m_doc, &Doc::modeChanged, this, &Monitor::refreshRecordMoves);
    refreshRecordMoves();

    // ---- Overlay + View, RIGHT-justified ----  the single source of state.
    fl->addWidget(label(tr("Overlay:")));
    m_overlayCombo = new QComboBox(footer);
    m_overlayCombo->setObjectName(QStringLiteral("studioOverlay"));
    m_overlayCombo->addItem(tr("Normal"),     ViewNormal);
    m_overlayCombo->addItem(tr("Power"),      ViewPower);
    m_overlayCombo->addItem(tr("DMX"),        ViewDMX);
    m_overlayCombo->addItem(tr("Network"),    ViewNet);
    m_overlayCombo->addItem(tr("Owner"),      ViewOwner);
    m_overlayCombo->addItem(tr("Stage only"), ViewStage);
    m_overlayCombo->setCurrentIndex(qMax(0, m_overlayCombo->findData(m_mapView)));
    m_overlayCombo->setToolTip(tr("Recolour / filter the plot — click to cycle, "
                                  "arrow for the full list"));
    m_overlayCombo->setProperty("cycleOnClick", true);
    m_overlayCombo->installEventFilter(this);   // click the box to cycle
    fl->addWidget(m_overlayCombo);
    connect(m_overlayCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        m_mapView = m_overlayCombo->currentData().toInt();
        applyMapView(m_mapView);
    });
    // The Power overlay with the Power estimate on for the show (Q293).
    connect(ShowFeatures::instance(), &ShowFeatures::changed, m_overlayCombo,
            [this]() { applyShowFeatures(); });
    connect(ShowLevel::instance(), &ShowLevel::changed, m_overlayCombo,
            [this]() { applyShowFeatures(); });
    applyShowFeatures();
    addSep();
    // One piece, so a narrow plot can put it on the readout's line instead
    // (fitFooterReadout()).
    m_footerView = new QWidget(footer);
    m_footerView->setObjectName(QStringLiteral("plotFooterView"));
    m_footerView->setPalette(footer->palette());
    QHBoxLayout *vl = new QHBoxLayout(m_footerView);
    vl->setContentsMargins(0, 0, 0, 0);
    vl->setSpacing(6);
    m_footerViewAt = fl->count();
    fl->addWidget(m_footerView);
    vl->addWidget(label(tr("View:")));
    m_povCombo->setToolTip(tr("Point of view — click to cycle, arrow for the full list"));
    m_povCombo->setProperty("cycleOnClick", true);
    m_povCombo->installEventFilter(this);       // click the box to cycle
    vl->addWidget(m_povCombo);

    /* Turn the plot in quarter steps -- beside the point-of-view control,
       because it is the same kind of setting: how you are LOOKING at the rig,
       not anything about the rig. Some designers read a plan with downstage at
       the TOP; 180 degrees gives them that. Nothing in the workspace moves, and
       quarter turns keep stage left/right truthful, with the edge labels
       turning to match. */
    QToolButton *plotRotBtn = new QToolButton(footer);
    plotRotBtn->setObjectName(QStringLiteral("plotRotate"));
    plotRotBtn->setToolTip(tr("Turn the plot 90° clockwise. A view setting "
                              "only — nothing in the workspace moves."));
    vl->addWidget(plotRotBtn);
    vl->addStretch();       // on the readout's line: together at the left

    /* No overview button here: it lives in the main View menu (View > Rig
       Overview), because it is a window onto the whole show rather than a
       Lighting Studio tool. */
    m_plotRotBtn = plotRotBtn;
    plotRotBtn->setCheckable(true);     // lit while the plan is turned off 0
    plotRotBtn->setContextMenuPolicy(Qt::ActionsContextMenu);
    QAction *plotRotReset = new QAction(tr("Reset to 0°"), plotRotBtn);
    plotRotBtn->addAction(plotRotReset);
    auto applyPlotRotation = [this](int turns) {
        m_graphicsView->setViewRotation(turns);
        updatePlotRotButton();
    };
    connect(plotRotBtn, &QToolButton::clicked, this, [this, applyPlotRotation]() {
        const int next = (m_graphicsView->viewRotation() + 1) & 3;
        applyPlotRotation(next);
        QSettings().setValue(SETTINGS_PLOTROTATION, next);
    });
    connect(plotRotReset, &QAction::triggered, this, [this, applyPlotRotation]() {
        applyPlotRotation(0);
        QSettings().setValue(SETTINGS_PLOTROTATION, 0);
    });
    addSep();

    /* "N off stage" -- hidden unless it is true.
     *
       stage-structures-demo.qxw carries two fixtures stranded 13.8 m upstage,
       detached from a truss years ago and never seen since: absent from the
       plan, absent from the rig as anything you would notice, and quietly
       stretching the 3-D overview's framing around empty floor. Nothing in the
       app said so. Clicking selects them and scrolls them into view, which is
       only possible now the scene rect reaches that far. */
    m_offStageBtn = new QToolButton(footer);
    m_offStageBtn->setAutoRaise(true);
    m_offStageBtn->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_offStageBtn->setVisible(false);
    m_offStageBtn->setStyleSheet("QToolButton { color: #e0a030; }");
    connect(m_offStageBtn, &QToolButton::clicked, this, [this]() {
        if (m_graphicsView != NULL)
            m_graphicsView->selectFixtures(m_graphicsView->fixturesOffGrid());
    });
    fl->addWidget(m_offStageBtn);
    connect(m_graphicsView, &MonitorGraphicsView::offGridFixturesChanged,
            this, [this](int n) {
        if (m_offStageBtn == NULL)
            return;
        m_offStageBtn->setVisible(n > 0);
        m_offStageBtn->setText(tr("%n Fixture(s) Off Stage", "", n));
        m_offStageBtn->setToolTip(tr("%n fixture(s) sit outside the stage grid, so "
                                     "they are not where the plan normally shows "
                                     "anything and they stretch the rig view's "
                                     "framing. Click to select them.", "", n));
    });
    addSep();

    // The status line: what an edit did that the plot can't show.
    m_noticeLabel = new QLabel(footer);
    m_noticeLabel->setTextFormat(Qt::PlainText);
    m_noticeLabel->setObjectName(QStringLiteral("plotNotice"));
    m_noticeLabel->setStyleSheet(noticeStyle());
    m_noticeLabel->setVisible(false);
    m_noticeLabel->setAttribute(Qt::WA_TransparentForMouseEvents);  // over the plot: a click goes through
    fl->addWidget(m_noticeLabel);       // the row's last: placeNotice() puts it back there
    m_noticeTimer = new QTimer(this);
    m_noticeTimer->setSingleShot(true);
    m_noticeTimer->setInterval(12000);
    connect(m_noticeTimer, &QTimer::timeout, this, [this]() {
        m_noticeLabel->clear();
        m_noticeLabel->setVisible(false);
    });

    // Live coordinate readout, right-aligned.
    m_readoutLabel = label(tr("—"));
    m_readoutLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    QFont rf = m_readoutLabel->font();
    rf.setStyleHint(QFont::Monospace);
    m_readoutLabel->setFont(rf);
    /* A fixed width, as wide as the longest reading. Sized to its text, the
       label grew and shrank as the pointer moved; the bar's scroll bar came
       and went with it, the canvas above changed height by its thickness and
       the plot shifted back and forth under the mouse. */
    {
        const QFontMetrics fm(rf);
        int w = 160;
        /* About 270 m in whichever unit the readout is in, with the most
           digits it can show: 270968 mm reads "889'" in feet, far narrower
           than "888' 11 7/8"", so a few nearby lengths are tried and the
           widest kept (UX-36). */
        for (const double mm : { 270968.0, 270951.0, 270932.7, 270921.1, 270837.9 })
        {
            const QString farText = MeasurementUnits::formatLength(mm);
            foreach (const QString &widest, QStringList() << tr("%1   %2").arg(tr("%1 %2").arg(tr("SL"), farText),
                                                                           tr("%1 %2").arg(tr("DS"), farText))
                                                          << tr("%1   %2").arg(tr("%1: %2").arg("X", "-" + farText),
                                                                               tr("%1: %2").arg("Y", "-" + farText)))
                w = qMax(w, fm.horizontalAdvance(widest) + 8);
        }
        m_readoutLabel->setFixedWidth(w);
    }

    /* In a ShrinkableBar: the row is ~780 px of controls, and as a plain row
       it held the Lighting Studio (and the window) at least that wide, or
       was cut off on the right when the window was made narrower anyway. */
    /* The readout is pinned at the right, beside the bar rather than in it:
       inside it, a narrow window scrolled the readout half out of sight
       ("Y: 8' 3") (UX-36). Where the row has no room for it beside the
       bar's controls, it takes a line of its own under them, so it never
       squeezes the View combo or the turn button off the row (UX-34);
       fitFooterReadout() decides, on a resize only, so a hover never moves
       the plot. */
    QWidget *footRow = new QWidget(gcontainer);
    footRow->setObjectName(QStringLiteral("plotFooterRow"));
    footRow->setAutoFillBackground(true);
    footRow->setPalette(footer->palette());
    QGridLayout *frl = new QGridLayout(footRow);
    frl->setContentsMargins(0, 0, 6, 0);
    frl->setHorizontalSpacing(6);
    frl->setVerticalSpacing(0);
    m_footerBar = new ShrinkableBar(footer, footRow);
    frl->addWidget(m_footerBar, 0, 0);
    m_footerViewBar = new ShrinkableBar(nullptr, footRow);  // empty while View is in the row
    m_footerViewBar->setPalette(footer->palette());
    m_footerViewBar->hide();
    frl->setColumnStretch(0, 1);
    frl->addWidget(m_readoutLabel, 0, 1);
    m_footerRow = footRow;
    footRow->installEventFilter(this);
    m_footerBar->installEventFilter(this);
    qobject_cast<QVBoxLayout *>(gcontainer->layout())->addWidget(footRow);

    // Restore ruler visibility (default on).
    QSettings settings;
    const bool showRulers = settings.value(SETTINGS_RULERS, true).toBool();
    rulerBtn->blockSignals(true);
    rulerBtn->setChecked(showRulers);
    rulerBtn->blockSignals(false);
    setRulersVisible(showRulers);

    // Restore grid visibility (default on).
    const bool showGrid = settings.value(SETTINGS_GRID, true).toBool();
    gridBtn->blockSignals(true);
    gridBtn->setChecked(showGrid);
    gridBtn->blockSignals(false);
    m_graphicsView->setGridVisible(showGrid);

    // Restore centre-lines visibility (default on).
    const bool showCenterLines = settings.value(SETTINGS_CENTERLINES, true).toBool();
    centerBtn->blockSignals(true);
    centerBtn->setChecked(showCenterLines);
    centerBtn->blockSignals(false);
    m_graphicsView->setCenterLinesVisible(showCenterLines);

    // Restore the plot rotation (default upright).
    applyPlotRotation(settings.value(SETTINGS_PLOTROTATION, 0).toInt());

    // Restore fixtures-on-structures visibility (default on).
    const bool showMounted = settings.value(SETTINGS_MOUNTEDFIXTURES, true).toBool();
    mountedBtn->blockSignals(true);
    mountedBtn->setChecked(showMounted);
    mountedBtn->blockSignals(false);
    m_graphicsView->setMountedFixturesVisible(showMounted);

    updateModeIndicator();
}

void Monitor::fitFooterReadout()
{
    if (m_footerRow == nullptr || m_footerBar == nullptr || m_readoutLabel == nullptr
        || m_footerView == nullptr || m_footerBar->widget() == nullptr)
        return;
    QGridLayout *g = qobject_cast<QGridLayout *>(m_footerRow->layout());
    QHBoxLayout *row = qobject_cast<QHBoxLayout *>(m_footerBar->widget()->layout());
    if (g == nullptr || row == nullptr)
        return;
    const bool viewBelow = m_footerViewBar->widget() == m_footerView;
    const int room = m_footerRow->width() - g->contentsMargins().left() - g->contentsMargins().right();
    // The row's width with View in it. With View below that is a sum, and a
    // style may lay the real row out wider: m_footerViewMore, measured as View
    // went down. Without it View "fitted" again, came back and didn't, each
    // move changing the row's height and so asking again, without end.
    auto rest = [this, row]() {
        return m_footerBar->widget()->minimumSizeHint().width() + row->spacing()
               + m_footerView->minimumSizeHint().width()
               - row->contentsMargins().left() - row->contentsMargins().right();
    };
    // Without the notice, which comes and goes: placeNotice() finds it a place.
    const int whole = (viewBelow ? rest() + m_footerViewMore : m_footerBar->widget()->minimumSizeHint().width())
                      - noticeInRow();
    // Beside the controls when they all fit whole, else on its own line.
    const bool beside = room - g->horizontalSpacing() - whole >= m_readoutLabel->width();
    // The controls don't fit even so: View and the turn button go down
    // beside the readout, where scrolling hid them.
    const bool below = !beside && whole > room;
    if (below != viewBelow)
    {
        if (below)
        {
            row->removeWidget(m_footerView);
            m_footerView->layout()->setContentsMargins(row->contentsMargins());
            m_footerViewBar->setWidget(m_footerView);
            g->addWidget(m_footerViewBar, 1, 0);
            m_footerView->show();
            m_footerViewMore = qMax(0, whole - rest());
        }
        else
        {
            m_footerViewBar->takeWidget();
            g->removeWidget(m_footerViewBar);
            m_footerView->layout()->setContentsMargins(0, 0, 0, 0);
            row->insertWidget(m_footerViewAt, m_footerView);
        }
        m_footerView->show();
        m_footerViewBar->setVisible(below);
    }
    const int at = g->indexOf(m_readoutLabel);
    int atRow = 0, col = 0, rs = 0, cs = 0;
    if (at >= 0)
        g->getItemPosition(at, &atRow, &col, &rs, &cs);
    const int wantCol = beside || below ? 1 : 0;
    if (at >= 0 && beside == (atRow == 0) && col == wantCol)
        return;
    g->removeWidget(m_readoutLabel);
    // The whole width is the controls' when the readout isn't beside them.
    g->removeWidget(m_footerBar);
    g->addWidget(m_footerBar, 0, 0, 1, beside ? 1 : 2);
    if (beside)
        g->addWidget(m_readoutLabel, 0, 1);
    else if (below)
        g->addWidget(m_readoutLabel, 1, 1);
    else
        g->addWidget(m_readoutLabel, 1, 0, 1, 2, Qt::AlignRight);
}

QString Monitor::noticeStyle(const QColor &backing)
{
    return QStringLiteral("QLabel { color: #e0a030; %1}")      // colour-ok: on the footer's dark bar in every theme
        .arg(backing.isValid() ? QStringLiteral("background: %1; border-radius: 4px; ").arg(backing.name())
                               : QString());
}

int Monitor::noticeInRow() const
{
    if (m_noticeLabel == nullptr || m_footerBar == nullptr || m_footerBar->widget() == nullptr
        || m_noticeLabel->isHidden() || m_noticeLabel->parentWidget() != m_footerBar->widget())
        return 0;
    return m_noticeLabel->minimumSizeHint().width() + m_footerBar->widget()->layout()->spacing();
}

/* In a row without the room it brought the row's scroll bar in, the plot
   above lost that bar's height and jumped under the mouse -- in the middle of
   the drag a locked plot refuses -- and again 12 s later; and the words
   themselves were off the end of the row. */
void Monitor::placeNotice()
{
    if (m_noticeLabel == nullptr || m_noticeLabel->text().isEmpty() || m_graphicsView == nullptr
        || m_footerBar == nullptr || m_footerBar->widget() == nullptr)
        return;
    QWidget *row = m_footerBar->widget();
    const int controls = row->minimumSizeHint().width() - noticeInRow();
    m_noticeLabel->setWordWrap(false);
    m_noticeLabel->setContentsMargins(0, 0, 0, 0);
    const QSize line = m_noticeLabel->sizeHint();
    if (controls + row->layout()->spacing() + line.width() <= m_footerBar->width())
    {
        if (m_noticeLabel->parentWidget() != row)
        {
            m_noticeLabel->setStyleSheet(noticeStyle());
            row->layout()->addWidget(m_noticeLabel);
        }
        m_noticeLabel->setVisible(true);
        return;
    }
    if (m_noticeLabel->parentWidget() == row)
    {
        row->layout()->removeWidget(m_noticeLabel);
        // The view's, not its viewport's: a scroll moves the viewport's children.
        m_noticeLabel->setParent(m_graphicsView);
        m_noticeLabel->setStyleSheet(noticeStyle(row->palette().color(QPalette::Window)));
    }
    // Above the camera tag, which stays readable, and in line with it.
    const QRect plot = m_graphicsView->viewport()->geometry()
                           .adjusted(8, 0, -8, -m_graphicsView->onViewTagRoom());
    m_noticeLabel->setContentsMargins(6, 3, 6, 3);
    m_noticeLabel->setWordWrap(true);
    const int wide = qMin(line.width() + 12, plot.width());
    const int high = m_noticeLabel->heightForWidth(wide);
    m_noticeLabel->setGeometry(plot.left(), plot.bottom() + 1 - high, wide, high);
    m_noticeLabel->raise();
    m_noticeLabel->setVisible(true);
}

bool Monitor::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_footerRow && event->type() == QEvent::Resize)
        fitFooterReadout();
    if (event->type() == QEvent::Resize
        && (watched == m_footerBar || (m_graphicsView != NULL && watched == m_graphicsView->viewport())))
        placeNotice();

    /* Clicking the BOX cycles to the next item; the drop-down ARROW still opens
       the full list. Opted into with a "cycleOnClick" property rather than by
       naming specific combos, so the feature editors and the rig overview get
       the same behaviour as the plot -- the whole point being that a View combo
       works the same wherever it appears. */
    if (watched->property("cycleOnClick").toBool()
        && event->type() == QEvent::MouseButtonPress)
    {
        QComboBox *cb = static_cast<QComboBox *>(watched);
        if (cb == m_overviewPlaneCombo.data())
            applyShowFeatures();        // the follow spot's views, as the show is now
        QMouseEvent *me = static_cast<QMouseEvent *>(event);
        QStyleOptionComboBox opt;
        opt.initFrom(cb);
        opt.subControls = QStyle::SC_All;
        const QRect arrow = cb->style()->subControlRect(
            QStyle::CC_ComboBox, &opt, QStyle::SC_ComboBoxArrow, cb);
        if (arrow.contains(me->pos()))
            return false;                       // arrow → open the list as usual
        if (cb->count() > 0)
            cb->setCurrentIndex((cb->currentIndex() + 1) % cb->count());
        return true;                            // box → cycle, no popup
    }

    if (m_graphicsView != NULL && watched == m_graphicsView->viewport())
    {
        if (event->type() == QEvent::MouseMove)
        {
            QMouseEvent *me = static_cast<QMouseEvent *>(event);
            if (m_hRuler != NULL) m_hRuler->setCursorPixel(me->pos().x());
            if (m_vRuler != NULL) m_vRuler->setCursorPixel(me->pos().y());
            // Band the rulers with the selection's extent, so while you drag a
            // fixture you can read exactly where it sits on the ruler.
            const QRectF sr = refreshRulerBand();
            /* Dragging it, the mark is its middle, not wherever it was
               grabbed ("when moving the drape .. the mark on the ruler
               should be the center of the drape"). */
            if (!sr.isNull() && (me->buttons() & Qt::LeftButton))
            {
                if (m_hRuler != NULL) m_hRuler->setCursorPixel(qRound(sr.center().x()));
                if (m_vRuler != NULL) m_vRuler->setCursorPixel(qRound(sr.center().y()));
            }
        }
        else if (event->type() == QEvent::Leave)
        {
            if (m_hRuler != NULL) m_hRuler->setCursorPixel(-1);
            if (m_vRuler != NULL) m_vRuler->setCursorPixel(-1);
            if (m_readoutLabel != NULL) m_readoutLabel->setText(tr("—"));
        }
    }
    return QWidget::eventFilter(watched, event);
}

QRectF Monitor::refreshRulerBand()
{
    const QRectF sr = (m_graphicsView != NULL) ? m_graphicsView->selectionViewportRect() : QRectF();
    if (!sr.isNull())
    {
        if (m_hRuler != NULL) m_hRuler->setItemRange(sr.left(), sr.right());
        if (m_vRuler != NULL) m_vRuler->setItemRange(sr.top(), sr.bottom());
    }
    else
    {
        if (m_hRuler != NULL) m_hRuler->setItemRange(-1, -1);
        if (m_vRuler != NULL) m_vRuler->setItemRange(-1, -1);
    }
    return sr;
}

void Monitor::updateModeIndicator()
{
    if (m_modeLabel == NULL)
        return;
    const QString pov = m_povCombo ? m_povCombo->currentText() : QString();
    const int overlay = m_mapView;

    QString text;
    QColor bg, fg(20, 20, 20);
    if (overlay == ViewStage)      { text = tr("STAGE ONLY"); bg = QColor(0, 150, 140); }
    else if (overlay == ViewPower) { text = tr("POWER");      bg = QColor(150, 90, 200); }
    else if (overlay == ViewDMX)   { text = tr("DMX");        bg = QColor(40, 130, 180); }
    else if (overlay == ViewNet)   { text = tr("NETWORK");    bg = QColor(60, 160, 120); }
    else { text = pov; bg = QColor(66, 66, 66); fg = QColor(210, 210, 210); }
    if (overlay != ViewNormal)
        text += QStringLiteral("   ·   ") + pov;   // keep the POV visible too

    QPalette pal = m_modeLabel->palette();
    pal.setColor(QPalette::Window, bg);
    pal.setColor(QPalette::WindowText, fg);
    m_modeLabel->setPalette(pal);
    QFont f = m_modeLabel->font(); f.setBold(true); m_modeLabel->setFont(f);
    m_modeLabel->setText(text);
}

void Monitor::setRulersVisible(bool on)
{
    if (m_hRuler != NULL)      m_hRuler->setVisible(on);
    if (m_vRuler != NULL)      m_vRuler->setVisible(on);
    if (m_rulerCorner != NULL) m_rulerCorner->setVisible(on);
    QSettings settings;
    settings.setValue(SETTINGS_RULERS, on);
}

void Monitor::fillGraphicsView(bool keepView)
{
    // Filled afresh (another show, perhaps): nothing carried over selected.
    // A resize or a new scale keeps the selection; this is not one.
    m_graphicsView->scene()->clearSelection();
    m_graphicsView->clearFixtures();

    m_gridWSpin->blockSignals(true);
    m_gridHSpin->blockSignals(true);
    m_gridSubdivSpin->blockSignals(true);
    m_snapCombo->blockSignals(true);

    if (m_props->gridUnits() == MonitorProperties::Meters)
        m_graphicsView->setGridMetrics(1000.0);
    else // m_props->gridUnits() == MonitorProperties::Feet
        m_graphicsView->setGridMetrics(304.8);
    updateUnitsLabel();

    m_gridWSpin->setValue(m_props->gridSize().x());
    m_gridHSpin->setValue(m_props->gridSize().z());
    m_gridSubdivSpin->setValue(m_props->gridSubdivisions());
    int snapIdx = m_snapCombo->findData(m_props->snapDivisions());
    m_snapCombo->setCurrentIndex(snapIdx >= 0 ? snapIdx : 0);
    m_gridWSpin->blockSignals(false);
    m_gridHSpin->blockSignals(false);
    m_gridSubdivSpin->blockSignals(false);
    m_snapCombo->blockSignals(false);

    m_graphicsView->setGridSubdivisions(m_props->gridSubdivisions());
    m_graphicsView->setSnapDivisions(m_props->snapDivisions());
    m_graphicsView->setGridSize(QSizeF(m_props->gridSize().x(), m_props->gridSize().z()));
    /* This runs when a workspace's monitor settings are applied, which is
       exactly the point a leftover zoom from the previous document stops
       making sense. */
    if (!keepView)
        m_graphicsView->resetViewZoom();
    m_graphicsView->setBackgroundImage(m_props->commonBackgroundImage());
    m_graphicsView->setBackgroundColor(m_props->commonBackgroundColor());

    foreach (quint32 fid, m_props->fixtureItemsID())
    {
        if (m_doc->fixture(fid) != NULL)
        {
            PreviewItem item = m_props->fixtureItem(fid, 0, 0);
            m_graphicsView->addFixture(fid, QPointF(item.m_position.x(), item.m_position.y()));
            qDebug() << "Gel color:" << item.m_color;
            m_graphicsView->setFixtureGelColor(fid, item.m_color);
            m_graphicsView->setFixtureRotation(fid, item.m_rotation.y());
        }
    }

    m_graphicsView->refreshFixtureLabels();   // render the loaded per-layer state

    // apply the persisted lock state once all fixtures are present
    m_lockAction->blockSignals(true);
    m_lockAction->setChecked(m_props->layoutLocked());
    updatePlotLockAppearance(m_props->layoutLocked());
    m_lockAction->blockSignals(false);
    m_graphicsView->setLayoutLocked(m_props->layoutLocked());

    // Migrate any anonymous first-cut groups into the registry, then rebuild
    // the Layers tree.
    m_graphicsView->ensureGroupRegistry();
    if (m_layersPanel != NULL)
        m_layersPanel->reload();
}

/* A generic dimmer: its "mode" is a channel count, not a named mode. */
static bool isGenericDimmer(const Fixture *fx)
{
    return fx->fixtureDef() == nullptr
           || (fx->fixtureDef()->manufacturer() == KXMLFixtureGeneric
               && fx->fixtureDef()->model() == KXMLFixtureGeneric);
}

QByteArray Monitor::rigSnapshot() const
{
    QHash<quint32, QString> names;
    QHash<quint32, QByteArray> power;     // what each draws, and its cap (undoable too)
    foreach (Fixture *fx, m_doc->fixtures())
    {
        names.insert(fx->id(), fx->name());
        QByteArray xml;
        QXmlStreamWriter w(&xml);
        fx->powerProfile().saveXML(&w);
        power.insert(fx->id(), xml);
    }
    // The network too: its nodes, ports and receivers are edited like the rig.
    QByteArray network;
    {
        QXmlStreamWriter w(&network);
        m_doc->networkTopology()->saveXML(&w);
    }
    // And where each fixture is patched, so a re-address can be undone.
    QHash<quint32, QList<quint32> > patch;
    foreach (Fixture *fx, m_doc->fixtures())
        patch.insert(fx->id(), { fx->isPatched() ? 1u : 0u, fx->universe(), fx->address() });
    // And each fixture's mode: the Patch dialog can change it to fit.
    QHash<quint32, QString> modes;
    QHash<quint32, quint32> dimmerChannels;
    foreach (Fixture *fx, m_doc->fixtures())
    {
        if (isGenericDimmer(fx))
            dimmerChannels.insert(fx->id(), fx->channels());
        else if (fx->fixtureMode() != nullptr)
            modes.insert(fx->id(), fx->fixtureMode()->name());
    }
    // And each one's stage look (Fixture Properties sets it), then each
    // fixture's output rules (Output Rules…).
    QHash<quint32, int> looks;
    QHash<quint32, int> rules;
    foreach (Fixture *fx, m_doc->fixtures())
    {
        if (fx->stageLook() != Fixture::AutoLook)
            looks.insert(fx->id(), int(fx->stageLook()));
        rules.insert(fx->id(), int(fx->outputRules()));
    }
    QByteArray out;
    QDataStream ds(&out, QIODevice::WriteOnly);
    ds << m_props->snapshot(m_doc) << names << power << network << patch << modes << dimmerChannels
       << looks << rules;
    return out;
}

void Monitor::restoreRig(const QByteArray &snap)
{
    // What it re-patches and moves is put back, not placed (pan turns).
    QScopedValueRollback<bool> restoring(m_restoringRig, true);
    QByteArray props;
    QHash<quint32, QString> names;
    QHash<quint32, QByteArray> power;
    QByteArray network;
    QDataStream ds(snap);
    ds >> props >> names;
    if (!ds.atEnd())
        ds >> power;
    if (!ds.atEnd())
        ds >> network;
    QHash<quint32, QList<quint32> > patch;
    if (!ds.atEnd())
        ds >> patch;
    QHash<quint32, QString> modes;
    QHash<quint32, quint32> dimmerChannels;
    if (!ds.atEnd())
        ds >> modes >> dimmerChannels;
    QHash<quint32, int> looks;
    const bool hasLooks = !ds.atEnd();
    if (hasLooks)
        ds >> looks;
    QHash<quint32, int> rules;
    const bool haveRules = !ds.atEnd();
    if (haveRules)
        ds >> rules;
    if (props.isEmpty())
        return;
    if (hasLooks)
    {
        foreach (Fixture *fx, m_doc->fixtures())
            fx->setStageLook(Fixture::StageLook(looks.value(fx->id(), int(Fixture::AutoLook))));
    }
    /* The patch: unpatch what wasn't, then put the rest back where it was --
       as one step, so fixtures can swap or shift onto each other's channels.
       Modes first: they decide the footprints being put back. */
    {
        QList<Doc::FixturePatch> back;
        QSet<quint32> remoded;
        for (auto it = modes.constBegin(); it != modes.constEnd(); ++it)
        {
            Fixture *fx = m_doc->fixture(it.key());
            if (fx == nullptr || fx->fixtureDef() == nullptr || fx->fixtureMode() == nullptr
                || fx->fixtureMode()->name() == it.value())
                continue;
            if (QLCFixtureMode *m = fx->fixtureDef()->mode(it.value()))
            {
                fx->blockSignals(true);
                fx->setFixtureDefinition(fx->fixtureDef(), m);
                fx->blockSignals(false);
                remoded.insert(fx->id());
            }
        }
        for (auto it = dimmerChannels.constBegin(); it != dimmerChannels.constEnd(); ++it)
        {
            Fixture *fx = m_doc->fixture(it.key());
            if (fx == nullptr || fx->channels() == it.value() || it.value() == 0 || !isGenericDimmer(fx))
                continue;
            QLCFixtureDef *def = fx->genericDimmerDef(int(it.value()));
            fx->blockSignals(true);
            fx->setFixtureDefinition(def, fx->genericDimmerMode(def, int(it.value())));
            fx->blockSignals(false);
            remoded.insert(fx->id());
        }
        for (auto it = patch.constBegin(); it != patch.constEnd(); ++it)
        {
            Fixture *fx = m_doc->fixture(it.key());
            if (fx == nullptr || it.value().size() < 3)
                continue;
            const bool wasPatched = it.value().at(0) != 0;
            if (!wasPatched && fx->isPatched())
                m_doc->unpatchFixture(fx->id());
            else if (wasPatched && (!fx->isPatched() || fx->universe() != it.value().at(1)
                                    || fx->address() != it.value().at(2) || remoded.contains(fx->id())))
                back << Doc::FixturePatch{ fx->id(), it.value().at(1), it.value().at(2) };
        }
        if (!back.isEmpty())
            m_doc->patchFixtures(back);
    }
    if (!network.isEmpty())
    {
        QXmlStreamReader r(network);
        if (r.readNextStartElement())
            m_doc->networkTopology()->loadXML(r, m_doc);
    }
    for (auto it = power.constBegin(); it != power.constEnd(); ++it)
    {
        Fixture *fx = m_doc->fixture(it.key());
        if (fx == nullptr)
            continue;
        PowerProfile pp;
        QXmlStreamReader r(it.value());
        if (r.readNextStartElement())
            pp.loadXML(r);
        fx->setPowerProfile(pp);
    }
    if (haveRules)
    {
        // N2: every fixture marked before a hardware output is held.
        InputOutputMap::ShowOnlyMarks marks(m_doc->inputOutputMap());
        foreach (Fixture *fx, m_doc->fixtures())
            fx->setOutputRules(Fixture::OutputRules(rules.value(fx->id(), 0)));
    }

    const QList<StageTarget *> targetsWere = m_props->stageTargets();
    m_props->restoreSnapshot(props, m_doc);
    for (auto it = names.constBegin(); it != names.constEnd(); ++it)
    {
        Fixture *fx = m_doc->fixture(it.key());
        if (fx != nullptr && fx->name() != it.value())
            fx->setName(it.value());
    }

    if (m_graphicsView != nullptr)
    {
        fillGraphicsView(true);
        m_graphicsView->updateNetworkNodes();
        m_graphicsView->refreshAllItems();
        m_graphicsView->refreshFixtureBindings();
        m_graphicsView->refreshFixtureCountBadges();
        // A target it changed (one it didn't is the same object): what is lit follows.
        for (const StageTarget *t : m_props->stageTargets())
            if (!targetsWere.contains(t))
                m_graphicsView->reaimScenesAimingAt(t->id());
    }
    m_doc->setModified();
}

void Monitor::undo()
{
    if (m_graphicsView != nullptr)
        m_graphicsView->undoLastMove();
}

bool Monitor::canUndo() const
{
    return m_graphicsView != nullptr && m_graphicsView->canUndo();
}

bool Monitor::numberInPlotOrder(const QList<quint32> &fids, QWidget *parent)
{
    if (fids.size() < 2)
        return false;
    NumberInPlotOrderDialog dlg(m_doc, fids, parent != nullptr ? parent : this);
    if (dlg.exec() != QDialog::Accepted)
        return false;
    // Unit numbers alone are not the patch; new addresses are.
    const QList<PlotNumbering::Row> rows = dlg.rows();
    const bool patches = std::any_of(rows.constBegin(), rows.constEnd(),
                                     [](const PlotNumbering::Row &r) { return r.patch; });
    if (patches && !ShowSettingsDialog::confirmPatchUnlock(m_doc, parent != nullptr ? parent : this,
                                                           tr("Patch fixtures in plot order")))
        return false;
    const QByteArray before = rigSnapshot();
    QString why;
    if (!PlotNumbering::apply(m_doc, dlg.rows(), &why))
    {
        QMessageBox::warning(parent != nullptr ? parent : this, tr("Number in Plot Order"),
                             why.isEmpty() ? tr("The patch would not fit.") : why);
        return false;
    }
    pushRigUndo(before);
    if (m_graphicsView != nullptr)
    {
        for (quint32 fid : fids)
            m_graphicsView->updateFixture(fid);
        m_graphicsView->refreshFixtureLabels();     // Unit # and Channel may be on them
    }
    return true;
}

void Monitor::redo()
{
    if (m_graphicsView != nullptr)
        m_graphicsView->redoLast();
}

bool Monitor::canRedo() const
{
    return m_graphicsView != nullptr && m_graphicsView->canRedo();
}

void Monitor::pushRigUndo(const QByteArray &before)
{
    if (m_graphicsView != nullptr && !before.isEmpty() && rigSnapshot() != before)
        m_graphicsView->pushRigUndo(before);
}

void Monitor::pushUndoCallback(const std::function<void()> &undo)
{
    if (m_graphicsView != nullptr)
        m_graphicsView->pushUndoCallback(undo);
}

void Monitor::pushUndoCallback(const std::function<void()> &undo, const std::function<void()> &redo)
{
    if (m_graphicsView != nullptr)
        m_graphicsView->pushUndoCallback(undo, redo);
}

void Monitor::pushUndoCallback(const std::function<void()> &undo, const std::function<void()> &redo,
                               const std::function<bool()> &done)
{
    if (m_graphicsView != nullptr)
        m_graphicsView->pushUndoCallback(undo, redo, done);
}

void Monitor::refreshFixturesOnPlot()
{
    if (m_graphicsView == nullptr)
        return;
    QScopedValueRollback<bool> restoring(m_restoringRig, true);
    fillGraphicsView(true);
    m_graphicsView->refreshAllItems();
    m_graphicsView->refreshFixtureBindings();
    m_graphicsView->refreshFixtureCountBadges();
}

/*****************************************************************************
 * Pan turns (PanTurn): changed only by the person, or proposed at a clear
 * moment and said
 *****************************************************************************/

void Monitor::sayTurnChanges(const QStringList &changes, bool proposed)
{
    if (changes.isEmpty())
        return;
    const QString what = changes.size() == 1 ? changes.first()
                                             : tr("%n heads' pan turns changed", "", int(changes.size()));
    const QString text = proposed
        ? tr("Its pan seam was on the stage there: %1. Undo puts it back.").arg(what)
        : tr("Centred the pan on the stage: %1. Undo puts it back.").arg(what);
    showNotice(text);
    if (QMainWindow *mw = qobject_cast<QMainWindow *>(window()))
        if (mw->statusBar() != nullptr)
            mw->statusBar()->showMessage(text, 8000);
}

QStringList Monitor::centrePanOnStage(const QList<quint32> &fids)
{
    QStringList changes;
    const QByteArray before = rigSnapshot();
    for (quint32 fid : fids)
    {
        const int was = m_props->fixtureRigProps(fid).panTurn;
        if (PanTurn::centre(m_doc, fid))
            changes << PanTurn::changeText(m_doc, fid, was, m_props->fixtureRigProps(fid).panTurn);
    }
    if (changes.isEmpty())
    {
        showNotice(tr("The pan is already centred on the stage: nothing to change."));
        return changes;
    }
    pushRigUndo(before);
    m_doc->setModified();
    sayTurnChanges(changes, false);
    return changes;
}

bool Monitor::takeFittedOffsets(quint32 fid)
{
    const FocusFit fit = FocusFit::fit(m_doc, fid);
    QString why;
    if (!fit.apply(m_doc, &why))
    {
        showNotice(why);
        return false;
    }
    /* Its own undo step, both ways through FocusFit::setHeadOffsets(), so
       a venue's correction follows the rig (a rig snapshot would not). */
    QPointer<Doc> doc(m_doc);
    const float wasPan = fit.nowPanOffsetDeg, wasTilt = fit.nowTiltOffsetDeg;
    const float pan = fit.panOffsetDeg, tilt = fit.tiltOffsetDeg;
    pushUndoCallback([doc, fid, wasPan, wasTilt]() {
        if (doc)
            FocusFit::setHeadOffsets(doc, fid, wasPan, wasTilt);
    }, [doc, fid, pan, tilt]() {
        if (doc)
            FocusFit::setHeadOffsets(doc, fid, pan, tilt);
    });
    const Fixture *fx = m_doc->fixture(fid);
    QString text = tr("%1 takes the offsets its %n points fit. Undo puts them back.", "", fit.points)
                   .arg(fx != nullptr ? fx->name() : QString());
    if (!fit.agrees())
        text += QLatin1Char(' ') + tr("They still miss by up to %1: check where it hangs.")
                                   .arg(MonitorProperties::formatStageDistance(fit.worstMissM));
    showNotice(text);
    return true;
}

QStringList Monitor::faceAndCentreOnStage(const QMap<quint32, float> &facings, const QList<quint32> &fids)
{
    QStringList changes;
    const QByteArray before = rigSnapshot();
    for (auto it = facings.constBegin(); it != facings.constEnd(); ++it)
    {
        /* A Facing is a physical re-hang: written to a live head it points
           every look somewhere else until someone turns the head on its pipe.
           Refused here as well as in the caller, so no path can do it
           (proposePanTurns keeps the same rule for a turn). */
        if (PanTurn::isLive(m_doc, it.key()))
            continue;
        FixtureRigProps rp = m_props->fixtureRigProps(it.key());
        if (qAbs(rp.panZeroDir - it.value()) < 0.01f)
            continue;
        rp.panZeroDir = it.value();
        m_props->setFixtureRigProps(it.key(), rp);
        if (const Fixture *fx = m_doc->fixture(it.key()))
            changes << tr("%1 faces %2\302\260 now.").arg(fx->name()).arg(qRound(it.value()) % 360);
    }
    for (quint32 fid : fids)
    {
        const int was = m_props->fixtureRigProps(fid).panTurn;
        if (PanTurn::centre(m_doc, fid))
            changes << PanTurn::changeText(m_doc, fid, was, m_props->fixtureRigProps(fid).panTurn);
    }
    if (changes.isEmpty())
        return changes;
    pushRigUndo(before);
    m_doc->setModified();
    if (m_graphicsView != nullptr && !facings.isEmpty())
        m_graphicsView->refreshAllItems();      // the facing arrows
    sayTurnChanges(changes, false);
    return changes;
}

QStringList Monitor::proposePanTurns(const QList<quint32> &fids, bool ownStep)
{
    QStringList changes;
    if (m_doc->mode() == Doc::Operate)
        return changes;             // never a live head's turn on its own
    const QByteArray before = ownStep ? rigSnapshot() : QByteArray();
    for (quint32 fid : fids)
    {
        const int was = m_props->fixtureRigProps(fid).panTurn;
        const int now = PanTurn::proposalAfterMove(m_doc, fid);
        if (now != was && PanTurn::setTurn(m_doc, fid, now))
            changes << PanTurn::changeText(m_doc, fid, was, now);
    }
    if (changes.isEmpty())
        return changes;
    if (ownStep)
        pushRigUndo(before);
    m_doc->setModified();
    sayTurnChanges(changes, true);
    return changes;
}

void Monitor::schedulePanTurns(const QList<quint32> &fids)
{
    /* Operate is running the show: a slip of the mouse on the plot must
       not swing a live head a whole turn. */
    if (m_doc->mode() == Doc::Operate)
        return;
    const bool first = m_pendingTurns.isEmpty();
    for (quint32 fid : fids)
        if (!m_pendingTurns.contains(fid))
            m_pendingTurns << fid;
    if (!first || m_pendingTurns.isEmpty())
        return;
    // Once the drag or drop is over and its own undo step is in.
    QTimer::singleShot(0, this, [this]() {
        const QList<quint32> fids = m_pendingTurns;
        m_pendingTurns.clear();
        proposePanTurns(fids);
    });
}

void Monitor::showGraphicsView()
{
    qDebug() << Q_FUNC_INFO;

    m_DMXToolBar->hide();
    m_scrollArea->hide();

    m_graphicsToolBar->show();
    m_graphicsView->show();

    // Entering the 2D view always lands in the editable Top POV; sync the combo
    // (which may still read "DMX" from the switch) without re-triggering it.
    if (m_povCombo != NULL)
    {
        m_graphicsView->setViewPOV(MonitorGraphicsView::PovTop);
        m_povCombo->blockSignals(true);
        m_povCombo->setCurrentIndex(0);   // 2D — Top
        m_povCombo->blockSignals(false);
        if (m_dmxViewCombo != NULL)
        {
            m_dmxViewCombo->blockSignals(true);
            m_dmxViewCombo->setCurrentIndex(0);
            m_dmxViewCombo->blockSignals(false);
        }
        if (m_lockAction != NULL) m_lockAction->setEnabled(true);
        if (m_snapCombo != NULL)  m_snapCombo->setEnabled(true);
    }

    // Graphics view needs to monitor all the universes
    for (quint32 i = 0; i < m_doc->inputOutputMap()->universesCount(); i++)
    {
        m_doc->inputOutputMap()->setUniverseMonitor(i, true);
    }
}

void Monitor::showCurrentView()
{
    // The DMX channel-grid view is retired — it never fit the studio map and
    // broke elevation/POV handling. The 2D studio map is now the only view.
    if (m_props->displayMode() != MonitorProperties::Graphics)
        m_props->setDisplayMode(MonitorProperties::Graphics);
    showGraphicsView();
}

void Monitor::updateView()
{
    fillDMXView();
    fillGraphicsView();
    showCurrentView();
    refreshNeedsFocus();
    refreshBuried();
    refreshShowOnlyHeld();
}

void Monitor::refreshShowOnlyHeld()
{
    if (m_graphicsView == NULL || m_doc->outputRuleKeeper() == nullptr)
        return;
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    m_graphicsView->markShowOnlyHeldFixtures(k->showOnlyHeldBy() != OutputRuleKeeper::NotHeld
                                                 ? k->showOnlyFixtures() : QList<quint32>());
}

void Monitor::refreshBuried()
{
    if (m_graphicsView == NULL)
        return;
    QList<quint32> marks, rowMarks;
    foreach (const ShowStatus::Entry &e, ShowStatus::instance()->allEntries())
    {
        if (e.key == QLatin1String("fixtures.buried"))
        {
            foreach (const QVariant &v, e.itemData)
                marks << v.toUInt();
        }
        else if (e.key == QLatin1String("fixtures.offrow"))
        {
            foreach (const QVariant &v, e.itemData)
                rowMarks << v.toUInt();
        }
    }
    m_graphicsView->markBuriedFixtures(marks);
    m_graphicsView->markOffRowFixtures(rowMarks);
}

void Monitor::refreshNeedsFocus()
{
    if (m_graphicsView != NULL && m_doc->programmer() != nullptr)
    {
        // Swapped lights (Q133) and the ones marked dead (Q140) alike.
        VenueCorrections *venues = m_doc->programmer()->venueCorrections();
        QList<quint32> marks = venues->needsFocus();
        for (quint32 fid : venues->deadLights())
            if (!marks.contains(fid))
                marks << fid;
        m_graphicsView->markNeedsFocusFixtures(marks);
    }
}

void Monitor::followPicks()
{
    highlightFixtures(m_doc->programmer()->markedSelection());
    m_marksFollow = true;
}

void Monitor::highlightFixtures(const QList<quint32> &ids)
{
    m_marksFollow = false;
    if (m_graphicsView != NULL)
        m_graphicsView->highlightFixtures(ids);
}

void Monitor::showFocusFixture(quint32 fid)
{
    QList<quint32> ids;
    if (fid != UINT_MAX)
        ids << fid;
    highlightFixtures(ids);
    if (m_overviewView != NULL)
        m_overviewView->setHighlight(ids);
}

void Monitor::showFocusGhost(quint32 fid, const QVector3D &point, const QString &label, bool on)
{
    Q_UNUSED(fid)
    if (m_graphicsView != NULL)
        m_graphicsView->setFocusGhost(on, point, label);
}

void Monitor::showFocusUnsaved(const QList<quint32> &ids)
{
    if (m_graphicsView != NULL)
        m_graphicsView->markUnsavedFixtures(ids);
    if (m_overviewView != NULL)
        m_overviewView->setUnsavedMarks(ids);
}

void Monitor::openFocusMode()
{
    // What is selected on the plot; else the programmer's selection. It is
    // that too when the plot's are among them: a lasso also picks lights
    // that can't be selected there (behind a count, on a locked layer).
    QList<quint32> selection;
    if (m_graphicsView != NULL)
    {
        foreach (MonitorFixtureItem *it, m_graphicsView->selectedFixtureItems())
            selection << it->fixtureID();
    }
    if (m_doc->programmer() != NULL
        && (selection.isEmpty() || m_doc->programmer()->allInProgrammerSelection(selection)))
        selection = m_doc->programmer()->programmerSelection();
    /* No stage target to aim at: Add a target places one here, mid-view,
       through the same dialog as Add > Target (with its Aim palette). */
    auto placeTarget = [this]() {
        if (m_graphicsView == NULL)
            return false;
        const int before = m_props->stageTargets().size();
        m_pendingAddScenePos = m_graphicsView->mapToScene(m_graphicsView->viewport()->rect().center());
        addTarget(false);
        m_pendingAddScenePos = QPointF();
        return m_props->stageTargets().size() > before;
    };
    FocusModePanel::open(m_doc, window(), m_activeSceneId, selection, placeTarget);
}

void Monitor::setActiveScene(quint32 sceneId)
{
    m_activeSceneId = sceneId;
    if (m_scopeTimer != nullptr)
        m_scopeTimer->start();
    if (m_graphicsView != NULL)
        m_graphicsView->setActiveScene(sceneId);
    /* The overview shows the same aim, so it needs the same scene. Without
       this you could set a target, watch the studio draw its dashed lines, and
       find the rig view's heads still pointing wherever they were left. */
    if (m_overviewView != NULL)
        m_overviewView->setActiveScene(sceneId);
}

void Monitor::setFollowSpotPin(bool visible, float xMeters, float yMeters)
{
    if (m_graphicsView != NULL)
        m_graphicsView->setFollowSpotPin(visible, xMeters, yMeters);
}

void Monitor::selectFixturesOnPlot(const QList<quint32> &ids)
{
    if (m_graphicsView != NULL)
        m_graphicsView->selectFixtures(ids);
}

Monitor* Monitor::instance()
{
    return s_instance;
}

void Monitor::saveSettings()
{
    QSettings settings;
    // No more standalone-window geometry to save — Monitor is a permanent
    // tab now; its DetachedContext (if detached) saves its own geometry
    // into the workspace file's AppState, same as any other tab.

    if (m_splitter != NULL)
    {
        QSettings settings;
        settings.setValue(SETTINGS_VSPLITTER, m_splitter->saveState());
    }

    // Persist the INTENDED visibility (the toolbar toggle), not isVisible():
    // at quit time the Monitor window is closing so the panel already reports
    // not-visible, which would wrongly save "hidden" on every exit.
    if (m_layersAction != NULL)
        settings.setValue(SETTINGS_LAYERS_PANEL, m_layersAction->isChecked());

    if (m_monitorWidget != NULL)
        m_props->setFont(m_monitorWidget->font());
}

void Monitor::createAndShow(QWidget* parent, Doc* doc)
{
    Q_UNUSED(parent)
    Q_UNUSED(doc)

    // Monitor is constructed once as a permanent tab (App::init()), not
    // lazily here — this now just makes sure it's what the user is looking
    // at: switch to its tab, or if it's currently detached into its own
    // window (same double-click mechanism as any other tab), bring that
    // window forward instead.
    Q_ASSERT(s_instance != NULL);
    if (s_instance == NULL)
        return;

    for (QWidget *p = s_instance->parentWidget(); p != NULL; p = p->parentWidget())
    {
        if (QTabWidget *tabs = qobject_cast<QTabWidget *>(p))
        {
            tabs->setCurrentWidget(s_instance);
            return;
        }
        if (QMainWindow *mw = qobject_cast<QMainWindow *>(p))
        {
            // Belt-and-suspenders recovery: a workspace opened on a different
            // machine/monitor layout than it was saved on can leave this
            // window off-screen or degenerate-tiny (see AppUtil::
            // ensureWindowOnScreen's own comment) despite the load-time fix in
            // App::loadXML(). Re-checking here means "View -> Lighting Studio"
            // (or its Ctrl+Shift+M shortcut) doubles as a manual "pop it back
            // onto this screen" recovery action any time it's invoked, with no
            // separate UI needed -- including for a window already broken
            // before this fix existed, on a workspace already loaded.
            AppUtil::ensureWindowOnScreen(mw);
            mw->show();
            mw->raise();
            mw->activateWindow();
            return;
        }
    }
}

/****************************************************************************
 * Menu
 ****************************************************************************/

void Monitor::initDMXToolbar()
{
    QActionGroup* group;
    QAction* action;
    m_DMXToolBar = new QToolBar(this);
    // The app-wide 20x20 toolbar icon (Fixtures, Shows, ...); unset, it
    // was the platform's 32 and a row half again as tall as the others.
    m_DMXToolBar->setIconSize(QSize(20, 20));
    m_toolsHolder->layout()->addWidget(m_DMXToolBar);

    action = m_DMXToolBar->addAction(tr("2D View"));
    m_DMXToolBar->addSeparator();
    action->setData(MonitorProperties::Graphics);
    connect(action, SIGNAL(triggered(bool)),
            this, SLOT(slotSwitchMode()));

    /* Font */
    m_DMXToolBar->addAction(QIcon(":/fonts.png"), tr("Font"),
                       this, SLOT(slotChooseFont()));

    m_DMXToolBar->addSeparator();

    /* Channel style */
    group = new QActionGroup(this);
    group->setExclusive(true);

    action = m_DMXToolBar->addAction(tr("DMX Channels"));
    action->setToolTip(tr("Show absolute DMX channel numbers"));
    action->setCheckable(true);
    action->setData(MonitorProperties::DMXChannels);
    connect(action, SIGNAL(triggered(bool)),
            this, SLOT(slotChannelStyleTriggered()));
    m_DMXToolBar->addAction(action);
    group->addAction(action);
    if (m_props->channelStyle() == MonitorProperties::DMXChannels)
        action->setChecked(true);

    action = m_DMXToolBar->addAction(tr("Relative Channels"));
    action->setToolTip(tr("Show channel numbers relative to fixture"));
    action->setCheckable(true);
    action->setData(MonitorProperties::RelativeChannels);
    connect(action, SIGNAL(triggered(bool)),
            this, SLOT(slotChannelStyleTriggered()));
    m_DMXToolBar->addAction(action);
    group->addAction(action);
    if (m_props->channelStyle() == MonitorProperties::RelativeChannels)
        action->setChecked(true);

    m_DMXToolBar->addSeparator();

    /* Value display style */
    group = new QActionGroup(this);
    group->setExclusive(true);

    action = m_DMXToolBar->addAction(tr("DMX Values"));
    action->setToolTip(tr("Show DMX values 0-255"));
    action->setCheckable(true);
    action->setData(MonitorProperties::DMXValues);
    connect(action, SIGNAL(triggered(bool)),
            this, SLOT(slotValueStyleTriggered()));
    m_DMXToolBar->addAction(action);
    group->addAction(action);
    action->setChecked(true);
    if (m_props->valueStyle() == MonitorProperties::DMXValues)
        action->setChecked(true);

    action = m_DMXToolBar->addAction(tr("Percent Values"));
    action->setToolTip(tr("Show percentage values 0-100%"));
    action->setCheckable(true);
    action->setData(MonitorProperties::PercentageValues);
    connect(action, SIGNAL(triggered(bool)),
            this, SLOT(slotValueStyleTriggered()));
    m_DMXToolBar->addAction(action);
    group->addAction(action);
    if (m_props->valueStyle() == MonitorProperties::PercentageValues)
        action->setChecked(true);

    /* View selector — so you can leave the DMX grid back to the 2D map. Mirrors
     *  the footer View combo; the Universe combo below sits to its right. */
    m_DMXToolBar->addSeparator();
    QLabel *dmxViewLabel = new QLabel(tr("View:"));
    dmxViewLabel->setMargin(5);
    m_DMXToolBar->addWidget(dmxViewLabel);
    m_dmxViewCombo = new QComboBox(this);
    m_dmxViewCombo->addItem(tr("2D \342\200\224 Top"),   int(MonitorGraphicsView::PovTop));
    m_dmxViewCombo->addItem(tr("2D \342\200\224 Front"), int(MonitorGraphicsView::PovFront));
    m_dmxViewCombo->addItem(tr("2D \342\200\224 Side"),  int(MonitorGraphicsView::PovSide));
    m_dmxViewCombo->setToolTip(tr("Switch to the 2D map view — click to cycle, "
                                  "arrow for the full list"));
    m_dmxViewCombo->setProperty("cycleOnClick", true);
    m_dmxViewCombo->installEventFilter(this);   // click the box to cycle
    m_DMXToolBar->addWidget(m_dmxViewCombo);
    connect(m_dmxViewCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int idx) {
        // Drive the footer combo, which owns the actual view-switch logic.
        if (m_povCombo != NULL && m_povCombo->currentIndex() != idx)
            m_povCombo->setCurrentIndex(idx);
    });

    /* Universe combo box */
    m_DMXToolBar->addSeparator();

    QLabel *uniLabel = new QLabel(tr("Universe"));
    uniLabel->setMargin(5);
    m_DMXToolBar->addWidget(uniLabel);

    QComboBox *uniCombo = new QComboBox(this);
    uniCombo->addItem(tr("All universes"), Universe::invalid());
    for (quint32 i = 0; i < m_doc->inputOutputMap()->universesCount(); i++)
    {
        quint32 uniID = m_doc->inputOutputMap()->getUniverseID(i);
        uniCombo->addItem(m_doc->inputOutputMap()->getUniverseNameByIndex(i), uniID);
    }
    connect(uniCombo, SIGNAL(currentIndexChanged(int)),
            this, SLOT(slotUniverseSelected(int)));
    m_DMXToolBar->addWidget(uniCombo);

    if (QLCFile::hasWindowManager() == false)
    {
        QWidget* widget = new QWidget(this);
        widget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        m_DMXToolBar->addWidget(widget);

        action = m_DMXToolBar->addAction(tr("Close"));
        action->setToolTip(tr("Close this window"));
        action->setIcon(QIcon(":/delete.png"));
        connect(action, SIGNAL(triggered(bool)),
                this, SLOT(close()));
        m_DMXToolBar->addAction(action);
        group->addAction(action);
    }

    // Match the main window's icon/text display preference.
    applyToolbarLabelMode();
}

void Monitor::initGraphicsToolbar()
{
    QAction* action;

    m_graphicsToolBar = new QToolBar(this);
    // The app-wide 20x20 toolbar icon (Fixtures, Shows, ...); unset, it
    // was the platform's 32 and a row half again as tall as the others.
    m_graphicsToolBar->setIconSize(QSize(20, 20));
    m_toolsHolder->layout()->addWidget(m_graphicsToolBar);

    // Unified view selector: the DMX channel grid, or the 2D map from a chosen
    // point of view. Front/Side are read-only elevation views.
    // The View (POV) selector is created here (so early references are safe) but
    // PLACED in the footer bar (initGraphicsFooter), alongside the Overlay/Size/
    // Grid/Snap controls, so all the view modifiers live on one row.
    m_povCombo = new QComboBox();
    m_povCombo->addItem(tr("2D \342\200\224 Top"),   int(MonitorGraphicsView::PovTop));
    m_povCombo->addItem(tr("2D \342\200\224 Front"), int(MonitorGraphicsView::PovFront));
    m_povCombo->addItem(tr("2D \342\200\224 Side"),  int(MonitorGraphicsView::PovSide));
    m_povCombo->setCurrentIndex(0);   // 2D Top (DMX grid retired)
    m_povCombo->setToolTip(tr("Choose the 2D map view: top / front / side. "
                              "Front & Side are read-only elevation views that show height."));
    connect(m_povCombo, SIGNAL(currentIndexChanged(int)), this, SLOT(slotPOVChanged(int)));

    // Grid Size / Units / Subdivisions / Snap have moved to the footer
    // measurement bar (initGraphicsFooter) to de-clutter the top toolbar.

    m_lockAction = m_graphicsToolBar->addAction(QIcon(":/lock.png"), tr("Edit Plot"));
    m_lockAction->setCheckable(true);
    m_lockAction->setChecked(m_props->layoutLocked());
    updatePlotLockAppearance(m_props->layoutLocked());
    connect(m_lockAction, SIGNAL(toggled(bool)), this, SLOT(slotLockToggled(bool)));

    /* "Always start with the plot locked" sits in the lock button's own menu:
       next to the control it is about, and there whenever the plot is shown
       (Preferences is a long way from the plot, and "Targets stay
       adjustable" beside the button is only there while it is locked).
       It is the user's, not the show's: QSettings. */
    {
        QMenu *lockMenu = new QMenu(this);
        m_startLockedAction = lockMenu->addAction(tr("Always Start with the Plot Locked"));
        m_startLockedAction->setObjectName(QStringLiteral("startPlotLockedAction"));
        m_startLockedAction->setCheckable(true);
        m_startLockedAction->setChecked(startPlotLocked());
        m_startLockedAction->setToolTip(tr("Every show you open starts with its whole plot locked.\n"
                                           "This is your setting, not the show's."));
        lockMenu->setToolTipsVisible(true);
        connect(m_startLockedAction, &QAction::toggled, this, [](bool on) {
            setStartPlotLocked(on);
        });
        m_lockAction->setMenu(lockMenu);
        if (QToolButton *lockBtn = qobject_cast<QToolButton *>(
                m_graphicsToolBar->widgetForAction(m_lockAction)))
            lockBtn->setPopupMode(QToolButton::MenuButtonPopup);
    }

    /* A locked plot moves nothing, aim targets included (Q183). Someone who
       re-aims during a show turns this on: it is theirs, not the show's, so
       it lives in their settings and a show file never changes it. */
    m_targetsAdjustableAction = m_graphicsToolBar->addAction(tr("Targets Stay Adjustable"));
    m_targetsAdjustableAction->setObjectName(QStringLiteral("targetsAdjustableAction"));
    m_targetsAdjustableAction->setCheckable(true);
    m_targetsAdjustableAction->setChecked(
        QSettings().value(QStringLiteral("monitor/targetsAdjustableWhenLocked"), false).toBool());
    m_targetsAdjustableAction->setToolTip(
        tr("While the plot is locked, still let aim targets be dragged.\n"
           "Off: a locked plot moves nothing. This is your setting, not the show's."));
    connect(m_targetsAdjustableAction, &QAction::toggled, this, [this](bool on) {
        QSettings().setValue(QStringLiteral("monitor/targetsAdjustableWhenLocked"), on);
        if (m_graphicsView != NULL)
            m_graphicsView->setTargetsAdjustableWhenLocked(on);
    });
    updatePlotLockAppearance(m_props->layoutLocked());

    m_inventoryAction = m_graphicsToolBar->addAction(QIcon(":/fixture.png"), tr("Inventory"));
    m_inventoryAction->setCheckable(true);
    m_inventoryAction->setToolTip(tr("Show the fixtures staged in the inventory, ready to drag onto the plot"));
    connect(m_inventoryAction, &QAction::toggled, this, [this](bool on) {
        m_inventoryAutoOpened = false;      // a choice by hand: it stays as chosen
        if (m_inventoryPanel != NULL)
            m_inventoryPanel->setVisible(on);
        QSettings().setValue(QStringLiteral("monitor/showInventory"), on);
    });

    // Staging fixtures is the patch's side of the rig: Standard's.
    ShowLevel::instance()->bind(m_inventoryAction, QStringLiteral("fixtures.inventory"));

    // One undo for the rig: moves, pastes, and every edit dialog's OK.
    // (Connected to the view in initGraphicsView(), which comes after.)
    m_undoAction = m_graphicsToolBar->addAction(QIcon(":/undo.png"), tr("Undo"));
    m_undoAction->setToolTip(tr("Undo the last move, paste or edit on the rig (%1)")
                             .arg(QKeySequence(QKeySequence::Undo).toString(QKeySequence::NativeText)));
    m_undoAction->setObjectName(QStringLiteral("plotUndo"));
    m_undoAction->setEnabled(false);

    m_graphicsToolBar->addSeparator();
    // Group/Ungroup, the Overlay selector, Copy/Paste, labels and background
    // live in the "More" popup (built after Add/Remove below), to keep this
    // toolbar lean. Grid/units/snap/rulers stay in the footer.

    // Consolidated Add button with popup menu
    m_addBtn = new QToolButton(this);
    QToolButton *addBtn = m_addBtn;
    addBtn->setIcon(QIcon(":/edit_add.png"));
    addBtn->setText(tr("Add"));
    addBtn->setToolTip(tr("Add…"));
    addBtn->setPopupMode(QToolButton::InstantPopup);
    {
        QMenu *addMenu = new QMenu(addBtn);
        addMenu->addAction(QIcon(":/fixture.png"), tr("Add Fixture"),
                           this, SLOT(slotAddFixture()));
        addMenu->addAction(QIcon(":/group.png"), tr("Add Truss"),
                           this, SLOT(slotAddTruss()));
        addMenu->addAction(tr("Add Platform/Riser"),
                           this, SLOT(slotAddPlatform()));
        addMenu->addAction(tr("Add Steps"),
                           this, SLOT(slotAddSteps()));
        addMenu->addAction(tr("Add Box"),
                           this, SLOT(slotAddBox()));
        QMenu *sceneryMenu = addMenu->addMenu(tr("Add Scenery"));
        foreach (int kind, Scenery::kinds())
            sceneryMenu->addAction(Scenery::kindName(kind), this, [this, kind]() { slotAddScenery(kind); });
        /* A floor area that must stay dark is one more thing to place, so it
           is a choice here, not an entry of its own on the Add menu. */
        sceneryMenu->addSeparator();
        QAction *zoneAct = sceneryMenu->addAction(tr("No-light Zone…"), this, [this]() { slotAddNoLightZone(); });
        zoneAct->setObjectName(QStringLiteral("addNoLightZoneAction"));
        /* The house's own floor, when it is not at the deck's height: one
           entry for all three (flat, rake, pit), picked in its dialog. */
        QAction *houseAct = sceneryMenu->addAction(tr("House Floor…"), this, [this]() { slotAddHouseArea(); });
        houseAct->setObjectName(QStringLiteral("addHouseAreaAction"));
        QAction *numberAct = sceneryMenu->addAction(tr("Number Line…"), this, [this]() { slotAddNumberLine(); });
        numberAct->setObjectName(QStringLiteral("addNumberLineAction"));
        addMenu->addAction(tr("Add Fountain…"), this, [this]() { slotAddFountain(); });
        addMenu->addAction(QIcon(":/image.png"), tr("Add Image"),
                           this, SLOT(slotAddImage()));
        addMenu->addAction(tr("Add Network Node"),
                           this, SLOT(slotAddNetworkNode()));
        addMenu->addSeparator();
        addMenu->addAction(tr("Add Target Position"),
                           this, SLOT(slotAddTarget()));
        addMenu->addAction(tr("Add Target Line"),
                           this, SLOT(slotAddTargetLine()));
        /* People: with risers selected, a performer line on every row of
           them; otherwise one performer line. (One Person on its own is in
           the right-click Add menus.) One entry, so the menu does not grow. */
        QAction *people = addMenu->addAction(tr("Add People…"), this, [this]() {
            if (selectedPlatformIds().isEmpty())
                slotAddPerformerLine();
            else
                slotFillWithPeople();
        });
        people->setObjectName(QStringLiteral("addPeopleAction"));
        connect(addMenu, &QMenu::aboutToShow, this, [this, people]() {
            const int n = selectedPlatformIds().size();
            people->setText(n == 0 ? tr("Add People…")
                                   : tr("Fill %n Selected Riser(s) with People…", "", n));
        });
        /* Student reads and selects on the plot (course 0.8, 2.1, 2.5); what
           it adds -- fixtures, structures, scenery, people, targets -- is
           Standard's, greyed with the level's words. */
        for (QAction *a : addMenu->actions())
            if (!a->isSeparator())
                ShowLevel::instance()->bind(a, QStringLiteral("studio.structures"));
        addBtn->setMenu(addMenu);
    }
    m_graphicsToolBar->addWidget(addBtn);

    // Single Remove button removes whatever is selected
    m_graphicsToolBar->addAction(QIcon(":/edit_remove.png"), tr("Remove Selected"),
                                 this, SLOT(slotRemoveSelected()));

    m_graphicsToolBar->addSeparator();

    // "More" popup — the secondary view/edit tools, folded off the toolbar to
    // keep it lean. (Most also have shortcuts and/or a right-click equivalent.)
    /* Focus ▾ (board Q148): every focus tool in one drop-down, like
       Add -- Quick focus (docs/design/FOCUS_MODE_DESIGN.md), Venue focus and its calls,
       the venues, practice and the report (docs/design/FOCUS_REFINE_DESIGN.md). Filled
       as it opens, so what cannot be used yet is greyed with the reason. */
    m_focusBtn = new QToolButton(this);
    m_focusBtn->setObjectName(QStringLiteral("focusMenuButton"));
    m_focusBtn->setIcon(QIcon(":/target.png"));
    m_focusBtn->setText(tr("Focus"));
    m_focusBtn->setToolTip(tr("Quick focus, Venue focus and its calls, venues, practice and the focus report"));
    m_focusBtn->setPopupMode(QToolButton::InstantPopup);
    {
        QMenu *focusMenu = new QMenu(m_focusBtn);
        focusMenu->setObjectName(QStringLiteral("focusMenu"));
        connect(focusMenu, &QMenu::aboutToShow, this, [this, focusMenu]() {
            FocusMenu::fill(focusMenu, m_doc, window(), [this]() { openFocusMode(); });
        });
        FocusMenu::fill(focusMenu, m_doc, window(), [this]() { openFocusMode(); });
        m_focusBtn->setMenu(focusMenu);
    }
    m_graphicsToolBar->addWidget(m_focusBtn);

    /* Blocking ▾ (BLOCKING.md): which blocking the plot shows and a drag
       moves -- the cue in edit's, Default or a set -- and Save Positions as
       Blocking... In the toolbar, not the footer: the footer is full, and
       widening it moved the plot under the pointer. */
    m_blockingBtn = new QToolButton(this);
    m_blockingBtn->setObjectName(QStringLiteral("blockingButton"));
    m_blockingBtn->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_blockingBtn->setPopupMode(QToolButton::InstantPopup);
    m_blockingBtn->setStyleSheet(QStringLiteral("QToolButton { padding-right: 14px; }"));   // room for the arrow
    m_blockingBtn->setToolTip(tr("Which positions the plot shows: where the cue in edit has the targets, "
                                 "their homes (Default), or a set. Pick a set to drag targets in it."));
    {
        QMenu *bm = new QMenu(m_blockingBtn);
        bm->setObjectName(QStringLiteral("blockingMenu"));
        connect(bm, &QMenu::aboutToShow, this, [this, bm]() { fillBlockingMenu(bm); });
        m_blockingBtn->setMenu(bm);
    }
    m_blockingAct = m_graphicsToolBar->addWidget(m_blockingBtn);
    m_blockingAct->setVisible(ShowFeatures::isOn(ShowFeatures::Blocking));
    fillBlockingCombo();

    /* What a drag of a target is for is never guessed: its home, unless this
       is on (BLOCKING.md, "Moves in a cue"). */
    m_recordMovesBtn = new QToolButton(this);
    m_recordMovesBtn->setObjectName(QStringLiteral("recordMovesButton"));
    m_recordMovesBtn->setText(tr("Record Moves in Cue"));
    m_recordMovesBtn->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_recordMovesBtn->setCheckable(true);
    auto dressRecordMoves = [this]() {
        m_recordMovesBtn->setStyleSheet(QStringLiteral("QToolButton { padding: 4px 8px; } QToolButton:checked { %1 }")
                                            .arg(StateColours::chipStyle(StateColours::Warn)));
    };
    dressRecordMoves();
    connect(StateColours::instance(), &StateColours::changed, m_recordMovesBtn, [this, dressRecordMoves]() {
        dressRecordMoves();
        refreshBlockingBar();
    });
    connect(m_recordMovesBtn, &QToolButton::toggled, this, [this](bool on) {
        if (on)
            BlockingView::of(m_doc)->setPick(BlockingView::followCue());
        m_doc->showTree()->setRecordingMoves(on);
        refreshRecordMoves();
    });
    m_graphicsToolBar->addWidget(m_recordMovesBtn);

    m_moreBtn = new QToolButton(this);
    QToolButton *moreBtn = m_moreBtn;
    moreBtn->setIcon(QIcon(":/configure.png"));
    moreBtn->setText(tr("More"));
    moreBtn->setToolTip(tr("More view and editing tools"));
    moreBtn->setPopupMode(QToolButton::InstantPopup);
    QMenu *moreMenu = new QMenu(moreBtn);

    // Overlay now lives as a dropdown on the footer bar (initGraphicsFooter),
    // so the current overlay is always visible instead of buried in this menu.


    // Group / ungroup the selection (also Cmd/Ctrl+G, Cmd/Ctrl+Shift+G, and the
    // right-click menu). Enabled state is driven by the current selection.
    m_groupAction = new QAction(ItemIcons::stageGroupIcon(), tr("Group the Selection"), this);
    m_groupAction->setToolTip(tr("A new Stage Group of what is selected, to move together (Ctrl+G). Lights that are in different "
                                 "places make a Fixture Group, to light together: nothing moves"));
    m_groupAction->setEnabled(false);
    connect(m_groupAction, SIGNAL(triggered()), this, SLOT(slotGroupItems()));
    moreMenu->addAction(m_groupAction);

    m_ungroupAction = new QAction(QIcon(":/ungroup.png"), ContextMenus::deleteStageGroupsText(1, false), this);
    m_ungroupAction->setToolTip(tr("The group the selection is in goes; what is in it stays where it is (Ctrl+Shift+G)"));
    m_ungroupAction->setEnabled(false);
    connect(m_ungroupAction, SIGNAL(triggered()), this, SLOT(slotUngroupItems()));
    moreMenu->addAction(m_ungroupAction);

    moreMenu->addSeparator();

    QAction *selectAll = moreMenu->addAction(tr("Select All"), this, [this]() {
        if (m_graphicsView != NULL)
            m_graphicsView->selectAllMapItems();
    });
    // The key is the plot's own (⌘A on the map); shown here in the menu's
    // key column, not typed into the label (the right-click canon). Widget
    // context: only the open menu could fire it, so ⌘A has one owner.
    selectAll->setShortcut(QKeySequence::SelectAll);
    selectAll->setShortcutContext(Qt::WidgetShortcut);

    // Copy / paste of stage features (trusses, platforms, targets). addAction()
    // keeps the Cmd/Ctrl+C/V shortcuts alive on the window even off the toolbar.
    QAction *copyAct = new QAction(QIcon(":/editcopy.png"), tr("Copy Selected Features"), this);
    copyAct->setShortcut(QKeySequence::Copy);
    copyAct->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    connect(copyAct, SIGNAL(triggered()), this, SLOT(slotCopySelected()));
    moreMenu->addAction(copyAct);
    addAction(copyAct);

    m_pasteAction = new QAction(QIcon(":/editpaste.png"), tr("Paste Features"), this);
    m_pasteAction->setShortcut(QKeySequence::Paste);
    m_pasteAction->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    m_pasteAction->setEnabled(false);
    connect(m_pasteAction, SIGNAL(triggered()), this, SLOT(slotPasteFeatures()));
    moreMenu->addAction(m_pasteAction);
    addAction(m_pasteAction);

    // (Show/hide labels moved to a footer button, beside Snap / Rulers.)

    // Background image is now a placeable object (Add ▸ Add Image) that lives in
    // a layer; flat background colour stays here.
    moreMenu->addAction(QIcon(":/color.png"), tr("Set Background Colour"),
                        this, SLOT(slotSetBackgroundColor()));
    moreMenu->addAction(tr("Network Topology…"), this, [this]() { slotEditNetworkNode(0); });
    /* The paperwork the plot makes, in one place (UX-44: the plot drawing
       joined the two reports as one submenu, so the More menu got shorter). */
    QMenu *printMenu = moreMenu->addMenu(tr("Print && Reports"));
    printMenu->setObjectName(QStringLiteral("plotPrintMenu"));
    QAction *plotAct = printMenu->addAction(tr("Print Plot / Save PDF…"), this, &Monitor::slotPlotPdf);
    plotAct->setObjectName(QStringLiteral("plotPdfAction"));
    plotAct->setToolTip(tr("Print the plot, or save it as a PDF, with a title block, a key of the "
                           "fixtures with counts, and a scale bar"));
    printMenu->addAction(tr("Patch List…"), this, [this]() {
        PatchListDialog::open(m_doc, this);
    });
    printMenu->addAction(tr("Network Report…"), this, &Monitor::slotNetworkReport);

    moreBtn->setMenu(moreMenu);
    m_graphicsToolBar->addWidget(moreBtn);

    // The Layers toggle is NOT on the toolbar — it lives as a small popout
    // handle at the top-left of the canvas (added in initGraphicsFooter).
    m_layersAction = new QAction(QIcon(":/frame.png"), tr("Plot Layers"), this);
    m_layersAction->setCheckable(true);
    m_layersAction->setToolTip(tr("Show or hide the Plot layers sidebar"));
    connect(m_layersAction, SIGNAL(toggled(bool)), this, SLOT(slotToggleLayersPanel(bool)));

    if (QLCFile::hasWindowManager() == false)
    {
        QWidget* widget = new QWidget(this);
        widget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        m_graphicsToolBar->addWidget(widget);

        action = m_graphicsToolBar->addAction(tr("Close"));
        action->setToolTip(tr("Close this window"));
        action->setIcon(QIcon(":/delete.png"));
        connect(action, SIGNAL(triggered(bool)),
                this, SLOT(close()));
        m_graphicsToolBar->addAction(action);
    }

    // Match the main window's icon/text display preference.
    applyToolbarLabelMode();
}

void Monitor::applyShowFeatures()
{
    if (m_blockingAct != nullptr)
        m_blockingAct->setVisible(ShowFeatures::isOn(ShowFeatures::Blocking));
    /* The Power overlay, with the Power estimate on for the show (Q293). */
    if (m_overlayCombo != nullptr)
    {
        /* Power (with the Power estimate on for the show, Q293), and DMX,
           Network and Owner (Standard level, WORKSPACE_LEVELS.md §2): the
           box keeps Normal and Stage only at Student, and its tooltip says
           where the rest are. */
        const bool power = ShowFeatures::isOn(ShowFeatures::Power);
        const bool more = ShowLevel::shown(QStringLiteral("studio.overlays"));
        struct Entry { QString text; int data; bool on; };
        const QList<Entry> want = {
            { tr("Normal"), ViewNormal, true },
            { tr("Power"), ViewPower, power && more },
            { tr("DMX"), ViewDMX, more },
            { tr("Network"), ViewNet, more },
            { tr("Owner"), ViewOwner, more },
            { tr("Stage only"), ViewStage, true },
        };
        QList<int> have;
        for (int i = 0; i < m_overlayCombo->count(); ++i)
            have << m_overlayCombo->itemData(i).toInt();
        QList<int> wanted;
        for (const Entry &e : want)
            if (e.on)
                wanted << e.data;
        if (have != wanted)
        {
            const int current = m_overlayCombo->currentData().toInt();
            const QSignalBlocker quiet(m_overlayCombo);
            m_overlayCombo->clear();
            for (const Entry &e : want)
                if (e.on)
                    m_overlayCombo->addItem(e.text, e.data);
            const int back = m_overlayCombo->findData(current);
            m_overlayCombo->setCurrentIndex(back >= 0 ? back : 0);
            if (m_overlayCombo->currentData().toInt() != m_mapView)
            {
                m_mapView = m_overlayCombo->currentData().toInt();
                applyMapView(m_mapView);
            }
        }
        if (!m_overlayCombo->property("levelBaseTip").isValid())
            m_overlayCombo->setProperty("levelBaseTip", m_overlayCombo->toolTip());
        const QString base = m_overlayCombo->property("levelBaseTip").toString();
        m_overlayCombo->setToolTip(more ? base : base + QStringLiteral("\n")
                                   + ShowLevel::whyHidden(QStringLiteral("studio.overlays")));
    }

    /* The follow-spot operator's own views (where they stand is set on the
       follow-spot look): the rig from their eye, looking the way they face,
       and the plan turned so they are at its bottom edge -- the stick pushed
       up then goes up the screen. Offered once the show has a follow spot,
       with no switch (Q293). */
    QComboBox *planes = m_overviewPlaneCombo.data();
    if (planes != nullptr)
    {
        const bool follow = m_doc->programmer() != nullptr && m_doc->programmer()->showHasFollowSpot();
        const int at = planes->findData(kOperatorView);
        if (follow && at < 0)
        {
            planes->addItem(tr("Operator"), kOperatorView);
            planes->setItemData(planes->count() - 1,
                                tr("From where the follow-spot operator stands, at their eye height, looking "
                                   "the way they face (set on the follow-spot look)."), Qt::ToolTipRole);
            planes->addItem(tr("Operator plan"), kOperatorPlan);
            planes->setItemData(planes->count() - 1,
                                tr("The plan turned so the follow-spot operator is at the bottom: the stick "
                                   "pushed up goes up the screen."), Qt::ToolTipRole);
        }
        else if (!follow && at >= 0)
        {
            const int d = planes->currentData().toInt();
            if (d == kOperatorView || d == kOperatorPlan)
                planes->setCurrentIndex(qMax(0, planes->findData(int(StructureStudioView::Angled))));
            planes->removeItem(planes->findData(kOperatorPlan));
            planes->removeItem(planes->findData(kOperatorView));
        }
    }
}

void Monitor::applyToolbarLabelMode()
{
    // Mirror App::TabLabelMode: 0 = Icon+Text (→ text under icon),
    // 1 = Icons only, 2 = Text only. Same "workspace/tabLabelMode" setting.
    Qt::ToolButtonStyle style = Qt::ToolButtonTextUnderIcon;
    const int mode = QSettings().value(QStringLiteral("workspace/tabLabelMode"), 0).toInt();
    if (mode == 1)
        style = Qt::ToolButtonIconOnly;
    else if (mode == 2)
        style = Qt::ToolButtonTextOnly;

    if (m_DMXToolBar)      m_DMXToolBar->setToolButtonStyle(style);
    if (m_graphicsToolBar) m_graphicsToolBar->setToolButtonStyle(style);
    // Custom buttons added via addWidget don't inherit the toolbar style.
    if (m_addBtn)          m_addBtn->setToolButtonStyle(style);
    if (m_moreBtn)         m_moreBtn->setToolButtonStyle(style);
    if (m_focusBtn)        m_focusBtn->setToolButtonStyle(style);
}

void Monitor::slotChooseFont()
{
    bool ok = false;
    QFont f = QFontDialog::getFont(&ok, m_monitorWidget->font(), this);
    if (ok == true)
    {
        m_monitorWidget->setFont(f);
        m_props->setFont(f);
    }
}

void Monitor::slotChannelStyleTriggered()
{
    QAction* action = qobject_cast<QAction*> (QObject::sender());
    Q_ASSERT(action != NULL);

    action->setChecked(true);
    m_props->setChannelStyle(MonitorProperties::ChannelStyle(action->data().toInt()));
    emit channelStyleChanged(m_props->channelStyle());
}

void Monitor::slotValueStyleTriggered()
{
    QAction* action = qobject_cast<QAction*> (QObject::sender());
    Q_ASSERT(action != NULL);

    action->setChecked(true);
    m_props->setValueStyle(MonitorProperties::ValueStyle(action->data().toInt()));
    emit valueStyleChanged(m_props->valueStyle());
}

void Monitor::slotSwitchMode()
{
    QAction* action = qobject_cast<QAction*> (QObject::sender());
    Q_ASSERT(action != NULL);

    m_props->setDisplayMode(MonitorProperties::DisplayMode(action->data().toInt()));
    showCurrentView();
}

/****************************************************************************
 * Fixture added/removed stuff
 ****************************************************************************/

void Monitor::updateFixtureLabelStyles()
{
    QListIterator <MonitorFixture*> it(m_monitorFixtures);
    while (it.hasNext() == true)
        it.next()->updateLabelStyles();
}

void Monitor::createMonitorFixture(Fixture* fxi)
{
    MonitorFixture* mof = new MonitorFixture(m_monitorWidget, m_doc);
    mof->setFixture(fxi->id());
    mof->slotChannelStyleChanged(m_props->channelStyle());
    mof->slotValueStyleChanged(m_props->valueStyle());
    mof->show();

    /* Make mof listen to value & channel style changes */
    connect(this, SIGNAL(valueStyleChanged(MonitorProperties::ValueStyle)),
            mof, SLOT(slotValueStyleChanged(MonitorProperties::ValueStyle)));
    connect(this, SIGNAL(channelStyleChanged(MonitorProperties::ChannelStyle)),
            mof, SLOT(slotChannelStyleChanged(MonitorProperties::ChannelStyle)));

    m_monitorLayout->addItem(new MonitorLayoutItem(mof));
    m_monitorFixtures.append(mof);
}

void Monitor::slotFixtureAdded(quint32 fxi_id)
{
    /* Nothing to keep in sync while the DMX view is unbuilt -- populateDMXView()
       will pick this fixture up from the Doc when the view is first shown.
       Adding it here would leave a list holding only the fixtures added since
       load, which the view would then treat as complete. */
    if (m_dmxViewPopulated == false)
        return;

    Fixture* fxi = m_doc->fixture(fxi_id);
    if (fxi != NULL)
        createMonitorFixture(fxi);
}

void Monitor::slotFixtureChanged(quint32 fxi_id)
{
    QListIterator <MonitorFixture*> it(m_monitorFixtures);
    while (it.hasNext() == true)
    {
        MonitorFixture* mof = it.next();
        if (mof->fixture() == fxi_id)
            mof->setFixture(fxi_id);
    }

    m_monitorLayout->sort();
    m_monitorWidget->updateGeometry();

    m_graphicsView->updateFixture(fxi_id);
}

void Monitor::slotFixtureRemoved(quint32 fxi_id)
{
    QMutableListIterator <MonitorFixture*> it(m_monitorFixtures);
    while (it.hasNext() == true)
    {
        MonitorFixture* mof = it.next();
        if (mof->fixture() == fxi_id)
        {
            it.remove();
            delete mof;
        }
    }

    m_graphicsView->removeFixture(fxi_id);
}

void Monitor::slotUniverseSelected(int index)
{
    QComboBox *combo = qobject_cast<QComboBox *>(sender());
    m_currentUniverse = combo->itemData(index).toUInt();

    for (quint32 i = 0; i < m_doc->inputOutputMap()->universesCount(); i++)
    {
        quint32 uniID = m_doc->inputOutputMap()->getUniverseID(i);
        if (m_currentUniverse == Universe::invalid() || uniID == m_currentUniverse)
            m_doc->inputOutputMap()->setUniverseMonitor(i, true);
        else
            m_doc->inputOutputMap()->setUniverseMonitor(i, false);
    }

    fillDMXView();
}

/********************************************************************
 * Graphics View
 ********************************************************************/

void Monitor::slotGridWidthChanged(int value)
{
    Q_ASSERT(m_graphicsView != NULL);

    /* The other side keeps its real size (15.24 shows as 15) unless its box was edited. */
    const float d = (qRound(m_props->gridSize().z()) == m_gridHSpin->value())
                        ? m_props->gridSize().z() : float(m_gridHSpin->value());
    m_graphicsView->setGridSize(QSizeF(value, d));
    m_props->setGridSize(QVector3D(value, m_props->gridSize().y(), d));
}

void Monitor::slotGridHeightChanged(int value)
{
    Q_ASSERT(m_graphicsView != NULL);

    const float w = (qRound(m_props->gridSize().x()) == m_gridWSpin->value())
                        ? m_props->gridSize().x() : float(m_gridWSpin->value());
    m_graphicsView->setGridSize(QSizeF(w, value));
    m_props->setGridSize(QVector3D(w, m_props->gridSize().y(), value));
}

void Monitor::updateUnitsLabel()
{
    if (m_unitsLabel == NULL)
        return;
    // Every length here follows Settings > Units; the grid counts whole
    // cells of a foot (inches, feet) or a metre (mm, cm, m).
    m_unitsLabel->setText(MeasurementUnits::name(MeasurementUnits::preferredLength()));
    m_unitsLabel->setToolTip(tr("Every length follows Settings, Units (change it there). "
                                "The stage size counts grid cells of %1.")
                             .arg(MeasurementUnits::formatLength(double(m_props->gridUnitMetres()) * 1000.0)));
}

void Monitor::unitsChanged()
{
    // App has converted the stage (MonitorProperties::convertGridUnits);
    // redraw everything that rules or labels it.
    updateView();
    for (QWidget *w : QApplication::topLevelWidgets())
        for (StructureStudioView *v : w->findChildren<StructureStudioView *>())
            v->update();
}

void Monitor::slotGridSubdivisionsChanged(int value)
{
    Q_ASSERT(m_graphicsView != NULL);

    m_graphicsView->setGridSubdivisions(value);
    m_props->setGridSubdivisions(value);
    m_doc->setModified();
}

void Monitor::slotSnapChanged(int index)
{
    Q_ASSERT(m_graphicsView != NULL);

    int divisions = 0;
    QVariant var = m_snapCombo->itemData(index);
    if (var.isValid())
        divisions = var.toInt();

    m_graphicsView->setSnapDivisions(divisions);
    m_props->setSnapDivisions(divisions);
    m_doc->setModified();
}

void Monitor::slotMapViewChanged(int)
{
    // The overlay is now chosen from the "More ▸ Overlay" submenu, which sets
    // m_mapView and calls applyMapView() directly. Kept for any external callers.
    applyMapView(m_mapView);
    updateModeIndicator();
}

QHash<quint32, QPair<QColor, QString> > Monitor::patchProblems() const
{
    QHash<quint32, QPair<QColor, QString> > out;
    if (m_doc->showReview() == nullptr)
        return out;
    ShowReview::Options opt;
    opt.checks = { QStringLiteral("PAT-01"), QStringLiteral("PAT-02"), QStringLiteral("PAT-03") };
    opt.record = false;
    const ShowReview::Result res = m_doc->showReview()->run(opt);
    for (const ReviewFinding &f : res.findings)
    {
        if (f.state == ReviewFinding::Accepted)
            continue;
        const QColor colour = f.severity == ReviewFinding::Blocker ? QColor(235, 40, 40)
                                                                   : QColor(240, 170, 30);
        for (const QString &t : f.targets)
        {
            if (!t.startsWith(QLatin1String("fx:")))
                continue;
            const quint32 fid = t.mid(3).toUInt();
            const auto have = out.constFind(fid);
            if (have != out.constEnd())
                out[fid].second += QStringLiteral("\n") + f.message;
            else
                out.insert(fid, qMakePair(colour, f.message));
        }
    }
    return out;
}

void Monitor::applyMapView(int view)
{
    if (m_graphicsView == NULL)
        return;

    // "Stage only" hides fixtures/targets/power (handled in the view). It clears
    // colour overlays too (falls through to the ViewNormal branch below).
    m_graphicsView->setStageFeaturesOnly(view == ViewStage);

    // The Network overlay also draws each port's cable run, node -> fixtures in
    // address order, with its stats on hover.
    m_graphicsView->setNetworkRunsVisible(view == ViewNet);
    if (view != ViewDMX)
    {
        foreach (Fixture *fx, m_doc->fixtures())
        {
            if (MonitorFixtureItem *it = m_graphicsView->fixtureItemForId(fx->id()))
                it->setPatchClash(QColor(), QString());
        }
    }

    if (view == ViewPower)
    {
        PowerDistribution *pd = m_doc->powerDistribution();

        // Give each circuit a distinct hue (flat index across all sources).
        int total = 0;
        foreach (const PowerSource &src, pd->sources())
            total += src.circuits.size();
        QHash<QString, QColor> circuitColor;
        int idx = 0;
        for (int s = 0; s < pd->sources().size(); s++)
            for (int c = 0; c < pd->sources().at(s).circuits.size(); c++)
            {
                const int hue = int(idx * 360.0 / qMax(1, total)) % 360;
                circuitColor.insert(QString("%1:%2").arg(s).arg(c),
                                    QColor::fromHsv(hue, 200, 235));
                idx++;
            }

        foreach (Fixture *fx, m_doc->fixtures())
        {
            MonitorFixtureItem *it = m_graphicsView->fixtureItemForId(fx->id());
            if (it == NULL)
                continue;
            int s = -1, c = -1;
            pd->circuitOf(fx->id(), s, c);
            if (s >= 0 && c >= 0)
            {
                it->setViewTint(circuitColor.value(QString("%1:%2").arg(s).arg(c),
                                                   QColor(120, 120, 120)));
                it->setToolTip(tr("Power: %1 / %2")
                               .arg(pd->sources().at(s).name)
                               .arg(pd->sources().at(s).circuits.at(c).name));
            }
            else
            {
                it->setViewTint(QColor(70, 70, 70));   // unassigned = dim grey
                it->setToolTip(tr("Power: unassigned to a circuit"));
            }
        }
        // Tint the source markers with their circuits' colours so a source and
        // the fixtures on its circuits read as the same colour.
        m_graphicsView->setPowerSourceColors(circuitColor);
    }
    else if (view == ViewDMX)
    {
        const QList<Fixture *> fixtures = m_doc->fixtures();

        // A distinct hue per DMX universe — fixtures sharing a colour share a
        // universe (a DMX output/run), so cabling reads at a glance.
        QList<quint32> universes;
        foreach (Fixture *fx, fixtures)
            if (fx != NULL && fx->isPatched() && !universes.contains(fx->universe()))
                universes.append(fx->universe());
        std::sort(universes.begin(), universes.end());
        QHash<quint32, QColor> uniColor;
        QHash<quint32, QString> uniXport;   // universe → transport (ArtNet/DMX/…)
        InputOutputMap *iom = m_doc->inputOutputMap();
        for (int i = 0; i < universes.size(); i++)
        {
            uniColor.insert(universes[i],
                QColor::fromHsv(int(i * 360.0 / qMax(1, universes.size())) % 360, 200, 235));
            OutputPatch *op = iom ? iom->outputPatch(universes[i], 0) : NULL;
            uniXport.insert(universes[i], op ? op->pluginName() : QString());
        }

        // Flag fixtures whose address ranges overlap on the SAME universe.
        QSet<quint32> conflicted;
        QHash<quint32, quint32> conflictWith;
        for (int i = 0; i < fixtures.size(); i++)
        {
            Fixture *a = fixtures.at(i);
            if (a == NULL || !a->isPatched()) continue;
            const quint32 aS = a->address(), aE = a->address() + a->channels();
            for (int j = i + 1; j < fixtures.size(); j++)
            {
                Fixture *b = fixtures.at(j);
                if (b == NULL || !b->isPatched() || a->universe() != b->universe()) continue;
                const quint32 bS = b->address(), bE = b->address() + b->channels();
                if (aS < bE && bS < aE)   // ranges overlap → address clash
                {
                    conflicted.insert(a->id()); conflicted.insert(b->id());
                    conflictWith.insert(a->id(), b->id());
                    conflictWith.insert(b->id(), a->id());
                }
            }
        }

        /* The problems, from Show Review's own patch checks (PAT-01 overlap,
           PAT-02 past channel 512, PAT-03 unpatched), so the plot and the
           review never disagree; a finding someone accepted stays quiet. */
        const QHash<quint32, QPair<QColor, QString> > problems = patchProblems();

        foreach (Fixture *fx, fixtures)
        {
            if (fx == NULL) continue;
            MonitorFixtureItem *it = m_graphicsView->fixtureItemForId(fx->id());
            if (it == NULL) continue;
            const auto prob = problems.constFind(fx->id());
            it->setPatchClash(prob != problems.constEnd() ? prob->first : QColor(),
                              prob != problems.constEnd() ? prob->second : QString());
            if (!fx->isPatched())
            {
                it->setViewTint(QColor(70, 70, 70));
                it->setToolTip(prob != problems.constEnd() ? tr("Unpatched: %1").arg(prob->second)
                                                           : tr("Unpatched (inventory)"));
                continue;
            }
            const quint32 uni = fx->universe() + 1;        // 1-based for display
            const quint32 a0 = fx->address() + 1;
            const quint32 a1 = fx->address() + fx->channels();
            const QString xport = uniXport.value(fx->universe());
            const QString via = xport.isEmpty() ? QString()
                                                : QStringLiteral(" [%1]").arg(xport);
            if (conflicted.contains(fx->id()))
            {
                it->setViewTint(QColor(210, 60, 60));       // clash = red
                Fixture *other = m_doc->fixture(conflictWith.value(fx->id()));
                it->setToolTip(tr("Universe %1%2 · A %3–%4 · ⚠ address clash with %5")
                               .arg(uni).arg(via).arg(a0).arg(a1)
                               .arg(other ? other->name() : tr("another fixture")));
            }
            else
            {
                it->setViewTint(uniColor.value(fx->universe(), QColor(120, 120, 120)));
                it->setToolTip(tr("Universe %1%2 · A %3–%4 (%5 ch)")
                               .arg(uni).arg(via).arg(a0).arg(a1).arg(fx->channels()));
            }
            if (prob != problems.constEnd())
                it->setToolTip(it->toolTip() + QStringLiteral("\n⚠ ") + prob->second);
        }
        m_graphicsView->setPowerSourceColors(QHash<QString, QColor>());
    }
    else if (view == ViewNet)
    {
        // Colour fixtures by their universe's TRANSPORT (ArtNet / sACN / a DMX
        // interface / unpatched), so you see which parts of the rig are on the
        // network vs a physical DMX line.
        InputOutputMap *iom = m_doc->inputOutputMap();
        auto transportOf = [iom](quint32 universe) -> QString {
            OutputPatch *op = iom ? iom->outputPatch(universe, 0) : NULL;
            const QString p = op ? op->pluginName() : QString();
            return p.isEmpty() ? tr("(unpatched)") : p;
        };

        // Distinct hue per distinct transport name.
        QStringList transports;
        foreach (Fixture *fx, m_doc->fixtures())
            if (fx != NULL && fx->isPatched())
            {
                const QString t = transportOf(fx->universe());
                if (!transports.contains(t)) transports.append(t);
            }
        transports.sort();
        QHash<QString, QColor> xportColor;
        for (int i = 0; i < transports.size(); i++)
            xportColor.insert(transports[i],
                QColor::fromHsv(int(i * 360.0 / qMax(1, transports.size())) % 360, 190, 235));

        // With a topology defined, a DMX fixture on a universe no port carries
        // has no physical path to the console -- say so. (With no nodes at all
        // every fixture would be flagged, which is noise, not information.)
        const NetworkTopology *nt = m_doc->networkTopology();
        const QList<quint32> unservedList = nt->nodes().isEmpty() ? QList<quint32>()
                                                                  : nt->unservedFixtures(m_doc);
        const QSet<quint32> unserved(unservedList.begin(), unservedList.end());

        foreach (Fixture *fx, m_doc->fixtures())
        {
            if (fx == NULL) continue;
            MonitorFixtureItem *it = m_graphicsView->fixtureItemForId(fx->id());
            if (it == NULL) continue;
            if (!fx->isPatched())
            {
                it->setViewTint(QColor(70, 70, 70));
                it->setToolTip(tr("Unpatched (inventory)"));
                continue;
            }
            const QString t = transportOf(fx->universe());
            it->setViewTint(xportColor.value(t, QColor(120, 120, 120)));
            it->setToolTip(tr("%1 · Universe %2").arg(t).arg(fx->universe() + 1));
            if (unserved.contains(fx->id()))
            {
                it->setViewTint(QColor(230, 110, 60));
                it->setToolTip(tr("%1 · Universe %2 · ⚠ no node port carries this universe -- "
                                  "no cable run reaches it").arg(t).arg(fx->universe() + 1));
            }
        }
        m_graphicsView->setPowerSourceColors(QHash<QString, QColor>());
    }
    else if (view == ViewOwner)
    {
        /* Who each fixture belongs to (board Q137, docs/design/VENUES.md): the tour
           package blue, the house rig amber, rentals violet. */
        const QHash<quint32, RigOwner::Owner> owners = RigOwner::effectiveAll(m_doc);
        foreach (Fixture *fx, m_doc->fixtures())
        {
            MonitorFixtureItem *it = m_graphicsView->fixtureItemForId(fx->id());
            if (it == NULL)
                continue;
            const RigOwner::Owner o = owners.value(fx->id(), RigOwner::Tour);
            const QColor c = o == RigOwner::House ? QColor(235, 170, 50)
                           : o == RigOwner::Rental ? QColor(170, 110, 230)
                                                   : QColor(70, 140, 230);
            it->setViewTint(c);
            quint32 from = UINT_MAX;
            RigOwner::effective(m_doc, fx->id(), &from);
            const FixtureGroup *grp = from != UINT_MAX ? m_doc->fixtureGroup(from) : NULL;
            QString tip = grp != NULL ? tr("%1 · %2 (from %3)").arg(fx->name(), RigOwner::displayName(o), grp->name())
                                      : tr("%1 · %2").arg(fx->name(), RigOwner::displayName(o));
            if (m_doc->isVenueFixture(fx->id()))
                tip += tr(" · in %1's file").arg(m_doc->programmer()->venueCorrections()->activeVenue());
            it->setToolTip(tip);
        }
        m_graphicsView->setPowerSourceColors(QHash<QString, QColor>());
    }
    else // ViewNormal: clear overlays
    {
        foreach (Fixture *fx, m_doc->fixtures())
        {
            MonitorFixtureItem *it = m_graphicsView->fixtureItemForId(fx->id());
            if (it != NULL)
            {
                it->setViewTint(QColor());
                it->restoreBaseToolTip();   // hover always shows name/manuf/model/addr
            }
        }
        m_graphicsView->setPowerSourceColors(QHash<QString, QColor>());
    }
}

void Monitor::slotLockToggled(bool locked)
{
    Q_ASSERT(m_graphicsView != NULL);

    m_graphicsView->setLayoutLocked(locked);
    updatePlotLockAppearance(locked);
    m_props->setLayoutLocked(locked);
    m_doc->setModified();
    // The Layers list shows each layer held by the plot, or free again.
    if (m_layersPanel != NULL)
        m_layersPanel->reload();
}

bool Monitor::startPlotLocked()
{
    return QSettings().value(QStringLiteral("monitor/startPlotLocked"), false).toBool();
}

void Monitor::setStartPlotLocked(bool on)
{
    QSettings().setValue(QStringLiteral("monitor/startPlotLocked"), on);
}

void Monitor::applyStartPlotLock(Doc *doc)
{
    if (doc == NULL || doc->monitorProperties() == NULL || !startPlotLocked())
        return;
    doc->monitorProperties()->setLayoutLocked(true);
}

void Monitor::slotToggleLayersPanel(bool show)
{
    if (m_layersPanel == NULL)
        return;
    if (show)
        m_layersPanel->reload();   // resync in case layers changed while hidden
    m_layersPanel->setVisible(show);
    if (show && m_splitter != NULL)
    {
        // Give the panel a real width when revealed (a splitter state saved
        // while it was hidden would otherwise leave it at zero px). Panel is the
        // left pane (index 0).
        const int total = qMax(600, m_splitter->width());
        m_splitter->setSizes(QList<int>() << 260 << (total - 260));
    }
}

void Monitor::editStagePiece(int piece)
{
    /* Its properties, live on the plot as they change: OK keeps them as one
       undo step, Cancel puts the stage back. In Settings > Units
       as it is now (Q147: the positions read "1.00 m" on a feet show). */
    if (m_props == NULL || piece < MonitorProperties::CentrePiece || piece > MonitorProperties::UpstagePiece)
        return;
    RigEditSession edit(this);
    StagePieceDialog dlg(m_props, piece, this);
    m_stagePieceDialog = &dlg;
    connect(&dlg, &StagePieceDialog::changed, this, &Monitor::stageMarksChanged);
    // Its own Locked box is in the dialog: ticked or cleared, the hold follows.
    if (QDialogButtonBox *bb = dlg.findChild<QDialogButtonBox *>(); bb != nullptr && !dlg.placeFields().isEmpty())
    {
        auto why = [this, piece]() {
            EditHold::Reason r;
            quint32 lid = 0;
            r.flags = editHolds(QStringLiteral("stage"), quint32(piece), &lid);
            r.name = MonitorProperties::stagePieceName(MonitorProperties::StagePiece(piece));
            r.layer = m_props->layer(lid).name;
            r.override = m_doc->mode() != Doc::Operate;
            return r;
        };
        EditHold *hold = new EditHold(&dlg, bb, why(), dlg.placeFields());
        connect(&dlg, &StagePieceDialog::changed, hold, [hold, why]() { hold->setReason(why()); });
    }
    const int result = dlg.exec();
    m_stagePieceDialog = NULL;
    if (result != QDialog::Accepted)
        edit.cancel();
    else
        edit.accept();
    stageMarksChanged();
}

void Monitor::stageMarksChanged()
{
    m_doc->setModified();
    m_graphicsView->updateStageMarks();
    if (m_layersPanel != NULL)
        m_layersPanel->reload();        // a piece's eye and lock
    m_graphicsView->updateTargets();     // their readouts count from the marks
    foreach (StructureStudioView *v, findChildren<StructureStudioView *>())
        v->update();
    if (m_overviewView != NULL)         // its own window: not one of ours
        m_overviewView->update();
}

void Monitor::saveCurrentView(StructureStudioView *view, const QString &name)
{
    if (view == nullptr || name.trimmed().isEmpty())
        return;
    const StructureStudioView::Camera c = view->camera();
    MonitorProperties::CameraView v;
    v.name = name.trimmed();
    v.plane = c.plane;
    v.rotation = c.rotation;
    v.azimuth = c.azimuth;
    v.elevation = c.elevation;
    v.zoomed = c.zoomed;
    v.scale = c.scale;
    v.originX = c.origin.x();
    v.originY = c.origin.y();
    v.width = c.width;
    v.height = c.height;
    m_doc->monitorProperties()->setCameraView(v);
    m_doc->setModified();
}

bool Monitor::applySavedView(StructureStudioView *view, const QString &name)
{
    if (view == nullptr)
        return false;
    const MonitorProperties *props = m_doc->monitorProperties();
    const int i = props->cameraViewIndex(name);
    if (i < 0)
        return false;
    const MonitorProperties::CameraView v = props->cameraViews().at(i);
    StructureStudioView::Camera c;
    c.plane = v.plane;
    c.rotation = v.rotation;
    c.azimuth = v.azimuth;
    c.elevation = v.elevation;
    c.zoomed = v.zoomed;
    c.scale = v.scale;
    c.origin = QPointF(v.originX, v.originY);
    c.width = v.width;
    c.height = v.height;
    view->setCamera(c);
    // The View box says where the eye now is.
    if (m_overviewPlaneCombo != nullptr && view == m_overviewView)
    {
        const int at = m_overviewPlaneCombo->findData(int(view->plane()));
        if (at >= 0)
        {
            QSignalBlocker block(m_overviewPlaneCombo);
            m_overviewPlaneCombo->setCurrentIndex(at);
        }
    }
    return true;
}

void Monitor::toggleStageOverview()
{
    if (m_overviewDlg != NULL && m_overviewDlg->isVisible() && m_overviewDlg->isActiveWindow())
    {
        m_overviewDlg->close();
        return;
    }
    showStageOverview();
}

const QWidget *Monitor::stageOverviewWindow() const
{
    return m_overviewDlg;
}

StructureStudioView *Monitor::stageOverviewView(bool open)
{
    if (m_overviewView == NULL && open)
        showStageOverview();
    return m_overviewView;
}

/* The Rig Overview's footer is a row of menu buttons, as its Show button is:
   a labelled combo there ("View: Angled" and the like) cost 150 px each and
   pushed the bar off a laptop's window. The combo stays as the control's model
   (hidden, same name, same signals); the button carries the short label, its
   menu lists the choices as exclusive ticked items, and its tooltip says what
   is chosen. The helpers are MenuButton's (menubutton.h), the same style the
   Shows timeline's transport uses. */
void Monitor::showStageOverview()
{
    /* A read-only angled look at the whole rig. StructureStudioView already
       knows how to project and paint a structure and the fixtures on it;
       StageKind points it at every structure instead of one, so there is a
       single renderer to keep correct rather than two that drift apart. */
    /* MODELESS, and remembered: it is a reference window you keep open beside
       the work, not a question to answer. exec() made it modal, which locked
       the rest of the app -- "when in the overview I can't go away from the
       studio". Reusing the one instance also means a second click raises the
       window you already have instead of stacking another. */
    if (m_overviewDlg != NULL)
    {
        if (m_overviewView != NULL)
            m_overviewView->setActiveScene(m_activeSceneId);
        m_overviewDlg->show();
        m_overviewDlg->raise();
        m_overviewDlg->activateWindow();
        return;
    }

    /* Its own window, always (Q79 as revised): a floating panel that can't
       dock -- docked, its toolbar made the main window 1700px wide at least,
       so shrinking the window clipped the tabs -- and that stays above the
       main window, so it can't fall behind it ("the Rig Overview is behind
       the main window", lesson 0.2). */
    QMainWindow *main = nullptr;
    foreach (QWidget *w, QApplication::topLevelWidgets())
        if (w->inherits("App"))
            main = qobject_cast<QMainWindow *>(w);
    QDockWidget *dock = new QDockWidget(tr("Rig Overview"), main != nullptr ? static_cast<QWidget *>(main) : this);
    dock->setObjectName(QStringLiteral("rigOverviewDock"));
    m_overviewDlg = dock;
    connect(dock, &QObject::destroyed, this, [this]() {
        m_overviewDlg = NULL;
        m_overviewView = NULL;
    });
    dock->setAttribute(Qt::WA_DeleteOnClose);
    /* A floating dock is a tool window, and on a Mac a tool window hides
       whenever the app is not the frontmost one: click into another app
       (a controller test page beside it) and the rig view vanished. It is
       a reference window you keep looking at; keep it on screen. */
    dock->setAttribute(Qt::WA_MacAlwaysShowToolWindow);
    /* Not DockWidgetFloatable: with it, the title bar's float button and a
       double-click on the title "docked" the panel -- into no dock area, so
       it stayed a plain child of the main window, painted over the tabs. A
       floating panel without the feature can still be moved and closed, and
       anything else that docks it is undone.
       Not DockWidgetMovable either (u9): a floating panel is moved by its
       window's own title bar all the same, but with the feature, Qt took
       that move for a drag towards the main window's dock areas. The panel
       was never in the main window's layout and may dock nowhere, so the
       drag ended without being put back, and the main window's layout kept
       the state it saved as the drag began -- in which it ignores every
       resize (QMainWindowLayout::setGeometry). The window grew, its
       contents stayed. Without the feature Qt moves it and nothing more. */
    dock->setFeatures(QDockWidget::DockWidgetClosable);
    dock->setAllowedAreas(Qt::NoDockWidgetArea);
    connect(dock, &QDockWidget::topLevelChanged, dock, [dock](bool floating) {
        if (!floating)
            dock->setFloating(true);
    }, Qt::QueuedConnection);
    dock->setProperty("helpTopic", QStringLiteral("lighting-studio.md#angled--the-free-3d-view"));
    QWidget *dlgPtr = new QWidget(dock);
    QWidget &dlg = *dlgPtr;
    dock->setWidget(dlgPtr);
    // ⌘W closes it like any other window; ⇧⌘R (toggleStageOverview()) too.
    QShortcut *closeKey = new QShortcut(QKeySequence::Close, dlgPtr);
    closeKey->setContext(Qt::WidgetWithChildrenShortcut);
    connect(closeKey, &QShortcut::activated, dock, &QDockWidget::close);
    dock->setFloating(true);
    dock->resize(1100, 760);
    if (main != nullptr)
        dock->move(main->geometry().center() - QPoint(550, 380));
    QVBoxLayout *vl = new QVBoxLayout(&dlg);

    StructureStudioView *view =
        new StructureStudioView(m_doc, StructureStudioView::StageKind, 0, &dlg);
    view->setPlane(StructureStudioView::Angled);
    // Stand on the floor at centre stage and turn about it.
    view->setStandOnCentreStage(true);
    view->setLocked(true);
    m_overviewView = view;
    refreshTargetScope();
    view->setActiveScene(m_activeSceneId);
    /* Opened in the middle of Focus mode: ring the head being focused, as the
       Studio already does -- it was only ever told when the head CHANGED. */
    if (m_doc->programmer() != NULL && m_doc->programmer()->focusSession() != NULL
        && m_doc->programmer()->focusSession()->isActive())
    {
        view->setHighlight({ m_doc->programmer()->focusSession()->currentFixture() });
        view->setUnsavedMarks(m_doc->programmer()->focusSession()->unsavedFixtures());
    }

    /* Read-only, but a fixture can still be looked into: its properties,
       and where each of its heads is (the LED layout). */
    connect(view, &StructureStudioView::canvasContextMenu, &dlg,
            [this, view, ovDlg = &dlg](const QPoint &globalPos, quint32 fidUnder) {
        if (m_doc->fixture(fidUnder) == nullptr)
            return;
        QMenu m(ovDlg);
        {
            // The fixture's own menu, as everywhere (ContextMenus::rig); the
            // overview edits nothing of the rig, so only what looks into it.
            ContextMenu cm(&m);
            ContextMenus::RigPlace rig;
            rig.parent = ovDlg;
            rig.editable = false;
            rig.selectFixtures = [this](const QList<quint32> &ids) {    // Select ▸
                m_doc->programmer()->setProgrammerSelection(ids, ProgrammerController::PickedInRigView);
            };
            rig.properties = [this](const QList<quint32> &ids) {
                if (ids.size() == 1)
                    editFixtureProperties(ids.first());
                else
                    editFixturesProperties(ids);
            };
            QList<quint32> ringed = studioMenuFixtures(view, fidUnder);
            ringed.removeAll(fidUnder);
            ringed.prepend(fidUnder);
            ContextMenus::rig(cm, m_doc, QList<quint32>(), ringed, rig);
        }
        m.exec(globalPos);
    });

    /* Its controls along the foot, as the Lighting Studio plot has them
       (Q145): Show and the layers on the left, View on the right, in a dark
       footer bar under the picture. The window's own title bar (move, close)
       stays as it is. */
    QWidget *footer = new QWidget(&dlg);
    footer->setObjectName(QStringLiteral("rigFooter"));
    footer->setAutoFillBackground(true);
    {
        QPalette pal = footer->palette();
        pal.setColor(QPalette::Window, QColor(34, 34, 34));
        footer->setPalette(pal);
    }
    QHBoxLayout *bar = new QHBoxLayout(footer);
    bar->setContentsMargins(6, 2, 6, 2);
    bar->setSpacing(6);
    auto addSep = [footer, bar]() {
        QFrame *sep = new QFrame(footer);
        sep->setFrameShape(QFrame::VLine);
        sep->setFrameShadow(QFrame::Sunken);
        bar->addWidget(sep);
    };

    /* Made first (the first combo in the window, then Room) and placed
       first, beside Show: the bar is wider than a laptop's window, and the
       point of view -- the operator's among them -- is what is reached for. */
    QComboBox *planeCombo = new QComboBox(footer);
    planeCombo->setObjectName(QStringLiteral("rigView"));
    fillStudioPlanes(planeCombo, false);
    /* The follow-spot operator's own views come at the end of the list once
       the show has a follow spot (applyShowFeatures()). */
    m_overviewPlaneCombo = planeCombo;
    planeCombo->setCurrentIndex(planeCombo->findData(int(StructureStudioView::Angled)));
    /* Going back from an Operator view puts back the angles and the turn
       it had before. */
    struct Before { bool operatorView = false; double az = 0.0, el = 0.0; int turns = 0; };
    QSharedPointer<Before> before(new Before);
    QPointer<StructureStudioView> viewPtr(view);
    auto applyOperatorView = [this, viewPtr](int which) {
        /* Also reached from the controller's signals, which may come while
           the window is being taken down (the show cleared at quit). */
        StructureStudioView *view = viewPtr.data();
        if (view == nullptr)
            return;
        ProgrammerController *pc = m_doc->programmer();
        const FollowSpotOperator op = pc != nullptr ? pc->followSpotOperator() : FollowSpotOperator();
        /* Drawn where they stand, and said whose they are: a view that only
           turned, with nothing to say why, read as nothing having happened
           (and the default, front of house, as a plain plan). */
        StructureStudioView::OperatorMark mark;
        mark.on = true;
        {
            const MonitorProperties *props = m_doc->monitorProperties();
            const QVector3D centre = props != nullptr ? props->stageCentre() : QVector3D();
            QPointF at = op.position(props);
            const double margin = 1.5;      // metres off the grid at most, as the plot draws it
            at.setX(qBound(-margin, at.x(), 2.0 * double(centre.x()) + margin));
            at.setY(qBound(-margin, at.y(), 2.0 * double(centre.y()) + margin));
            mark.floor = at;
        }
        mark.facing = op.facing;
        mark.label = tr("spot op · %1").arg(FollowSpotOperator::presetName(op.preset));
        const QString stick = pc != nullptr ? pc->followSpotOperatorStick() : QString();
        const QString venue = pc != nullptr && pc->venueCorrections() != nullptr
                              ? pc->venueCorrections()->activeVenue() : QString();
        QString whose = stick.isEmpty() ? tr("any controller") : stick;
        if (!venue.isEmpty())
            whose = tr("%1 in %2").arg(whose, venue);
        mark.caption = tr("Operator: %1, facing %2 · %3")
                           .arg(FollowSpotOperator::presetName(op.preset),
                                FollowSpotOperator::facingName(op.facing), whose);
        if (op == FollowSpotOperator())
            mark.caption += QStringLiteral("\n")
                            + tr("None set: set where they stand on the Followspot effect's Operator row.");
        view->setOperatorMark(mark);
        if (which == kOperatorView)
        {
            view->setRotation(0);
            view->setAngledView(FollowSpotOperator::viewAzimuth(op.facing),
                                op.viewElevation(m_doc->monitorProperties()));
            view->setPlane(StructureStudioView::Angled);
        }
        else
        {
            view->setPlane(StructureStudioView::Top);
            view->setRotation(FollowSpotOperator::planTurns(op.facing));
        }
    };
    if (m_doc->programmer() != nullptr)
    {
        QPointer<QComboBox> comboPtr(planeCombo);
        auto reapply = [comboPtr, applyOperatorView]() {
            if (comboPtr.isNull())
                return;
            const int d = comboPtr->currentData().toInt();
            if (d == kOperatorView || d == kOperatorPlan)
                applyOperatorView(d);
        };
        /* Gone with this window (the pointers) or with this Monitor (the
           context): the window is the main window's, and the show is
           cleared after the Monitor has gone at quit. */
        connect(m_doc->programmer(), &ProgrammerController::followSpotOperatorChanged, this, reapply);
        // Whose it is (the pad's name) said again when the pad comes or goes.
        connect(m_doc->programmer(), &ProgrammerController::axisBindingChanged, this, reapply);
    }
    connect(planeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg,
            [view, planeCombo, before, applyOperatorView](int i) {
        const int d = planeCombo->itemData(i).toInt();
        if (d == kOperatorView || d == kOperatorPlan)
        {
            if (!before->operatorView)
            {
                before->operatorView = true;
                before->az = view->angledAzimuth();
                before->el = view->angledElevation();
                before->turns = view->rotation();
            }
            applyOperatorView(d);
            return;
        }
        if (before->operatorView)
        {
            before->operatorView = false;
            view->setOperatorMark(StructureStudioView::OperatorMark());
            view->setAngledView(before->az, before->el);
            view->setRotation(before->turns);
        }
        view->setPlane(StructureStudioView::Plane(d));
    });
    /* The Operator views with the show's follow spot: a look added or taken
       away. Looked at once a burst of edits is over, not on each (a joystick
       bake changes a scene 50 times a second); and again whenever the list
       is pressed, which also catches a look's script changed in place. */
    if (m_featuresSoon == nullptr)
    {
        m_featuresSoon = new QTimer(this);
        m_featuresSoon->setSingleShot(true);
        m_featuresSoon->setInterval(250);
        connect(m_featuresSoon, &QTimer::timeout, this, &Monitor::applyShowFeatures);
    }
    /* One connect() per signal: a braced list of another DLL's signals
       connects none of them on Windows (dllsignals_test). */
    /* The timer, not `this`: the window is the main window's and outlives
       the Monitor at quit, when clearing the show still says functionRemoved
       (a crash at quit with the Rig Overview open, ui/test/showscale). */
    QPointer<QTimer> featuresSoon(m_featuresSoon);
    auto soon = [featuresSoon]() { if (featuresSoon) featuresSoon->start(); };
    connect(m_doc, &Doc::functionAdded, planeCombo, soon);
    connect(m_doc, &Doc::functionRemoved, planeCombo, soon);
    connect(m_doc, &Doc::functionChanged, planeCombo, soon);
    connect(m_doc, &Doc::paletteAdded, planeCombo, soon);
    connect(m_doc, &Doc::paletteRemoved, planeCombo, soon);
    connect(m_doc, &Doc::loaded, planeCombo, soon);
    applyShowFeatures();

    /* How much light is in the ROOM. Without it the rendered colours are as
       vivid as a test card whatever the rig is doing, and a blackout still
       shows bright scenery. */
    QComboBox *ambientCombo = new QComboBox(footer);
    ambientCombo->setObjectName(QStringLiteral("rigRoom"));
    ambientCombo->addItem(tr("Work light"), 1.00);
    ambientCombo->addItem(tr("House"),      0.62);
    ambientCombo->addItem(tr("Dim"),        0.30);
    ambientCombo->addItem(tr("Blackout"),   0.00);
    ambientCombo->setCurrentIndex(1);
    ambientCombo->setToolTip(tr("Ambient light in the room, separate from what "
                                "the rig is emitting"));
    connect(ambientCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg,
            [view, ambientCombo](int) {
        view->setAmbient(ambientCombo->currentData().toDouble());
    });
    view->setAmbient(ambientCombo->currentData().toDouble());

    /* Show: what is drawn -- the plot's own Show menu, where it applies
       here. Target positions is the show's, the same tick as the plot's. */
    QToolButton *showBtn = new QToolButton(footer);
    showBtn->setObjectName(QStringLiteral("rigShow"));
    showBtn->setText(tr("Show"));
    showBtn->setPopupMode(QToolButton::InstantPopup);
    showBtn->setToolTip(tr("Choose what is drawn on the rig"));
    QMenu *showMenu = new QMenu(showBtn);
    showBtn->setMenu(showMenu);
    QAction *positionsAct = showMenu->addAction(tr("Target Positions"));
    positionsAct->setObjectName(QStringLiteral("rigShowTargetPositions"));
    positionsAct->setCheckable(true);
    positionsAct->setToolTip(tr("Write where each target is beside it, measured from the "
                                "centre line and the number line"));
    connect(positionsAct, &QAction::toggled, &dlg, [this](bool on) {
        if (m_props->targetPositionsVisible() == on)
            return;
        m_props->setTargetPositionsVisible(on);
        stageMarksChanged();
    });
    connect(showMenu, &QMenu::aboutToShow, &dlg, [this, positionsAct]() {
        QSignalBlocker block(positionsAct);
        positionsAct->setChecked(m_props->targetPositionsVisible());
    });
    positionsAct->setChecked(m_props->targetPositionsVisible());
    {
        /* Every fixture's name beside it, as the plot's Fixture Labels do.
           Off by default (a whole rig's names are a wall of text); remembered
           for this view on this computer. */
        QAction *namesAct = showMenu->addAction(tr("Fixture Names"));
        namesAct->setObjectName(QStringLiteral("rigShowFixtureNames"));
        namesAct->setCheckable(true);
        namesAct->setToolTip(tr("Write each fixture's name beside it (otherwise only the selected ones)"));
        const bool on = QSettings().value(QStringLiteral("monitor/rig/overviewNames"), false).toBool();
        namesAct->setChecked(on);
        view->setShowNames(on);
        QPointer<StructureStudioView> nv(view);
        connect(namesAct, &QAction::toggled, &dlg, [nv](bool now) {
            QSettings().setValue(QStringLiteral("monitor/rig/overviewNames"), now);
            if (nv != nullptr)
                nv->setShowNames(now);
        });
    }
    {
        QAction *allAct = showMenu->addAction(tr("All Targets"));
        allAct->setObjectName(QStringLiteral("rigShowAllTargets"));
        allAct->setCheckable(true);
        allAct->setChecked(m_allTargets);
        allAct->setToolTip(tr("Every stage target. Off: only the targets the cue on show aims at "
                              "(all of them when nothing plays)"));
        connect(allAct, &QAction::toggled, &dlg, [this](bool on) { setAllTargets(on); });
        connect(showMenu, &QMenu::aboutToShow, &dlg, [this, allAct]() {
            QSignalBlocker block(allAct);
            allAct->setChecked(m_allTargets);
        });
    }
    if (m_graphicsView != NULL)
    {
        // The plot's own list (its centre cross is not drawn here).
        QMenu *linesMenu = showMenu->addMenu(tr("Stage Lines"));
        linesMenu->setObjectName(QStringLiteral("rigStageLinesMenu"));
        m_graphicsView->addStageLineActions(linesMenu);
        linesMenu->addSeparator();
        QAction *through = linesMenu->addAction(tr("Show Through Towers and Scenery"));
        through->setObjectName(QStringLiteral("rigStageLinesThrough"));
        through->setCheckable(true);
        through->setChecked(StructureStudioView::stageLinesThrough());
        through->setToolTip(tr("On: the stage lines are drawn over everything. Off: what stands in "
                               "front of a line covers it, and the covered part is faint"));
        linesMenu->setToolTipsVisible(true);
        connect(through, &QAction::toggled, &dlg, [](bool on) {
            QSettings().setValue(SETTINGS_LINESTHROUGH, on);
            StructureStudioView::setStageLinesThrough(on);
        });
    }
    bar->addWidget(showBtn);

    /* View: the point of view, and under it the named cameras (Capture's saved
       views, saved with the show; the Notes' "Snapshot the view" is the same
       Camera) -- one button, not a combo and a second button. */
    {
        QToolButton *viewBtn = MenuButton::create(footer, QStringLiteral("rigViewMenu"), tr("View"), QString());
        QPointer<StructureStudioView> cv(view);
        auto build = [this, planeCombo, cv](QMenu *camMenu) {
            MenuButton::addComboChoices(camMenu, planeCombo);
            camMenu->addSeparator();
            MonitorProperties *props = m_doc->monitorProperties();
            const QList<MonitorProperties::CameraView> views = props->cameraViews();
            for (const MonitorProperties::CameraView &v : views)
            {
                const QString name = v.name;
                camMenu->addAction(name, camMenu, [this, cv, name]() {
                    if (cv.isNull())
                        return;
                    applySavedView(cv.data(), name);
                });
            }
            if (!views.isEmpty())
                camMenu->addSeparator();
            camMenu->addAction(tr("Add View…"), camMenu, [this, cv]() {
                if (cv.isNull())
                    return;
                bool ok = false;
                const QString name = QInputDialog::getText(
                    m_overviewView, tr("Add View"), tr("Name this view:"),
                    QLineEdit::Normal, QString(), &ok).trimmed();
                if (ok && !name.isEmpty())
                    saveCurrentView(cv.data(), name);
            });
            QMenu *ren = camMenu->addMenu(tr("Rename View"));
            QMenu *del = camMenu->addMenu(tr("Delete View"));
            ren->setEnabled(!views.isEmpty());
            del->setEnabled(!views.isEmpty());
            for (const MonitorProperties::CameraView &v : views)
            {
                const QString name = v.name;
                ren->addAction(name, camMenu, [this, name]() {
                    bool ok = false;
                    const QString to = QInputDialog::getText(
                        m_overviewView, tr("Rename View"), tr("New name:"),
                        QLineEdit::Normal, name, &ok).trimmed();
                    if (ok && !to.isEmpty() && m_doc->monitorProperties()->renameCameraView(name, to))
                        m_doc->setModified();
                });
                del->addAction(name, camMenu, [this, name]() {
                    if (m_doc->monitorProperties()->removeCameraView(name))
                        m_doc->setModified();
                });
            }
        };
        // The follow spot's Operator views, as the show is now, when it opens.
        MenuButton::hideModel(planeCombo, viewBtn,
                              tr("Point of view, and your saved views (From FOH, Director's seat) to come back to"),
                              build, [this]() { applyShowFeatures(); });
        bar->addWidget(viewBtn);
    }

    /* Layers, from here: show or hide one without the Studio open. The same
       switch as the Studio's eye (saved with the show), so the two agree --
       and in any mode, since it is how you look at the rig, not a change to
       it. Rebuilt each time it opens, so it is the show's layers as they are;
       the apron is under its deck's layer, with its own tick. */
    QToolButton *layersBtn = new QToolButton(footer);
    layersBtn->setObjectName(QStringLiteral("rigLayers"));
    layersBtn->setText(tr("Plot Layers"));
    layersBtn->setToolTip(tr("Show or hide a plot layer (the same as its eye in the Studio)"));
    layersBtn->setPopupMode(QToolButton::InstantPopup);
    QMenu *layersMenu = new QMenu(layersBtn);
    layersBtn->setMenu(layersMenu);
    connect(layersMenu, &QMenu::aboutToShow, layersMenu, [this, layersMenu]() {
        layersMenu->clear();
        MonitorProperties *props = m_doc->monitorProperties();
        auto setShown = [this, props](quint32 id, bool on) {
            props->setLayerVisible(id, on);
            m_doc->setModified();
            if (m_graphicsView != NULL)
                m_graphicsView->refreshItemLayerState();   // -> this view, the Studio's list
        };
        const QList<MonitorProperties::MonitorLayer> layers = props->layers();
        for (const MonitorProperties::MonitorLayer &lyr : layers)
        {
            QAction *a = layersMenu->addAction(lyr.name);
            a->setCheckable(true);
            a->setChecked(lyr.visible);
            const quint32 id = lyr.id;
            connect(a, &QAction::toggled, layersMenu, [setShown, id](bool on) { setShown(id, on); });
            if (id != props->apronLayerId())
                continue;
            {
                const MonitorProperties::StagePiece piece = MonitorProperties::ApronPiece;
                QAction *pa = layersMenu->addAction(QStringLiteral("    ") + MonitorProperties::stagePieceName(piece));
                pa->setObjectName(QStringLiteral("rigStagePiece%1").arg(int(piece)));
                pa->setCheckable(true);
                pa->setChecked(props->stagePieceVisible(piece));
                connect(pa, &QAction::toggled, layersMenu, [this, props, piece](bool on) {
                    if (m_graphicsView != NULL)
                        m_graphicsView->showStagePiece(piece, on);
                    else
                        props->setStagePieceVisible(piece, on);
                    stageMarksChanged();
                });
            }
        }
        layersMenu->addSeparator();
        QAction *all = layersMenu->addAction(tr("Show All"));
        connect(all, &QAction::triggered, layersMenu, [setShown, layers]() {
            for (const MonitorProperties::MonitorLayer &lyr : layers)
                if (!lyr.visible)
                    setShown(lyr.id, true);
        });
    });
    bar->addWidget(layersBtn);
    addSep();

    /* Live output: the whole point of watching a rig rather than reading a
       plot. Default ON when the desk is running, so opening the window during a
       show shows the show. */
    /* Checked state has to be UNMISTAKABLE. A checkable QToolButton on macOS
       renders its on state as a barely-different grey, and "why can't I see the
       beams" turned out to be exactly that: beam brightness comes from DMX, so
       with Live off there is nothing to draw, and nothing on screen said Live
       was off. */
    const QString toggleStyle =
        "QToolButton { padding: 2px 8px; border: 1px solid #4a4f5a;"
        " border-radius: 3px; background: palette(button); color: palette(button-text); }"
        "QToolButton::menu-button { border: none; width: 14px; }"
        "QToolButton:checked { background: #2d6cdf; color: white;"
        " border: 1px solid #5b8ee8; }";

    QToolButton *liveBtn = new QToolButton(footer);
    liveBtn->setObjectName(QStringLiteral("rigLive"));
    liveBtn->setText(tr("Live"));
    liveBtn->setCheckable(true);
    liveBtn->setStyleSheet(toggleStyle);
    liveBtn->setToolTip(tr("Colour and brightness from the DMX being sent, "
                           "instead of the fixtures' gel colours. Beams need "
                           "this: how bright a beam is comes from the DMX."));
    bar->addWidget(liveBtn);
    connect(liveBtn, &QToolButton::toggled, view,
            [view](bool on) { view->setLiveValues(on); });
    /* On by default, not only in Operate. Opening the window while a scene is
       up and seeing nothing change is the wrong first impression -- and with
       the room level applied, an idle rig still reads perfectly well. */
    liveBtn->setChecked(true);

    /* Beams. Their own switch because they are the one thing here that draws
       over the rig rather than in it: unmissable when you want to see what a
       look is doing in the air, in the way when you are reading the plot. */
    QToolButton *beamBtn = new QToolButton(footer);
    beamBtn->setObjectName(QStringLiteral("rigBeams"));
    beamBtn->setText(tr("Beams"));
    beamBtn->setCheckable(true);
    beamBtn->setStyleSheet(toggleStyle);
    beamBtn->setToolTip(tr("Draw the light moving heads are throwing, out to "
                           "whatever it lands on"));
    bar->addWidget(beamBtn);
    connect(beamBtn, &QToolButton::toggled, view,
            [view](bool on) { view->setBeams(on); });
    beamBtn->setChecked(true);

    /* The light map (Capture-study gap 3): how much light reaches a person
       standing on the stage, as a heat map, the dark spots outlined. Off by
       default -- it is a question you ask of a look, not part of the
       picture -- and nothing is worked out while it is off. The arrow holds
       the two numbers it reads, saved with the show: how high a face is,
       and below what it is dark. */
    QToolButton *lightMapBtn = new QToolButton(footer);
    lightMapBtn->setObjectName(QStringLiteral("rigLightMap"));
    lightMapBtn->setText(tr("Light Map"));
    lightMapBtn->setCheckable(true);
    lightMapBtn->setStyleSheet(toggleStyle);
    lightMapBtn->setPopupMode(QToolButton::MenuButtonPopup);
    lightMapBtn->setToolTip(tr("How much light reaches a person standing on the stage, as a heat map "
                               "in the Top and Angled views, with the dark spots outlined; the arrow "
                               "sets the subject height and what counts as dark"));
    {
        MonitorProperties *mp = m_doc->monitorProperties();
        QWidget *lw = new QWidget(footer);
        QFormLayout *lfl = new QFormLayout(lw);
        lfl->setContentsMargins(10, 8, 10, 8);
        LengthSpinBox *heightSpin = new LengthSpinBox(1000.0, lw);
        heightSpin->setObjectName(QStringLiteral("rigLightMapHeight"));
        heightSpin->setRange(0.3, 3.0);
        heightSpin->setSingleStep(MeasurementUnits::isImperial(MeasurementUnits::preferredLength())
                                  ? 0.0254 : 0.05);
        heightSpin->setDecimals(4);
        heightSpin->setValue(double(mp->lightMapHeight()));
        heightSpin->setToolTip(tr("How high the light is measured above the deck: a face, %1 "
                                  "unless you change it. ")
                                   .arg(MeasurementUnits::formatMetres(LightMap::defaultHeight()))
                               + heightSpin->toolTip());
        lfl->addRow(tr("Subject height:"), heightSpin);
        const MeasurementUnits::LengthUnit unit = MeasurementUnits::preferredLength();
        QDoubleSpinBox *darkSpin = new QDoubleSpinBox(lw);
        darkSpin->setObjectName(QStringLiteral("rigLightMapDark"));
        darkSpin->setDecimals(MeasurementUnits::illuminanceInFootCandles(unit) ? 1 : 0);
        darkSpin->setRange(MeasurementUnits::illuminanceInFootCandles(unit) ? 0.1 : 1.0,
                           MeasurementUnits::illuminanceInFootCandles(unit) ? 500.0 : 5000.0);
        darkSpin->setSingleStep(MeasurementUnits::illuminanceInFootCandles(unit) ? 1.0 : 10.0);
        darkSpin->setSuffix(QStringLiteral(" ") + MeasurementUnits::illuminanceSymbol(unit));
        darkSpin->setValue(double(mp->lightMapDarkLux()) / MeasurementUnits::luxPer(unit));
        darkSpin->setToolTip(tr("Less light than this on a face reads as dark: outlined on the map, "
                                "and a Show Review warning (PWR-14) for an acting area a cue leaves "
                                "this dark"));
        lfl->addRow(tr("Dark under:"), darkSpin);
        // Another show opened: its own numbers.
        connect(m_doc, &Doc::loaded, heightSpin, [mp, heightSpin, darkSpin, unit]() {
            const QSignalBlocker hb(heightSpin), db(darkSpin);
            heightSpin->setValue(double(mp->lightMapHeight()));
            darkSpin->setValue(double(mp->lightMapDarkLux()) / MeasurementUnits::luxPer(unit));
        });
        QMenu *lm = new QMenu(lightMapBtn);
        QWidgetAction *wa = new QWidgetAction(lm);
        wa->setDefaultWidget(lw);
        lm->addAction(wa);
        lightMapBtn->setMenu(lm);
        connect(heightSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), view,
                [this, mp, view](double metres) {
            if (qAbs(double(mp->lightMapHeight()) - metres) < 1e-5)
                return;
            mp->setLightMapHeight(float(metres));
            m_doc->setModified();
            view->lightMapSettingsChanged();
        });
        connect(darkSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), view,
                [this, mp, view, unit](double v) {
            const double lux = v * MeasurementUnits::luxPer(unit);
            if (qAbs(double(mp->lightMapDarkLux()) - lux) < 1e-3)
                return;
            mp->setLightMapDarkLux(float(lux));
            m_doc->setModified();
            view->lightMapSettingsChanged();
        });
    }
    bar->addWidget(lightMapBtn);
    connect(lightMapBtn, &QToolButton::toggled, view,
            [view](bool on) { view->setLightMap(on); });

    /* Realistic move speed (0.5): a head travels at the speed its type can
       when the output jumps it, instead of snapping. Shared by every rig
       view, on by default, remembered. */
    QToolButton *moveBtn = new QToolButton(footer);
    moveBtn->setObjectName(QStringLiteral("rigMoveSpeed"));
    moveBtn->setText(tr("Real Move Speed"));
    moveBtn->setCheckable(true);
    moveBtn->setStyleSheet(toggleStyle);
    moveBtn->setToolTip(tr("Moving heads take the time they really need to get there (about "
                           "0.4 s per half turn for a spot) when the output jumps; off, they "
                           "snap"));
    bar->addWidget(moveBtn);
    {
        const bool on = QSettings().value(SETTINGS_MOVESPEED, true).toBool();
        StructureStudioView::setMoveSpeed(on);
        moveBtn->setChecked(on);
    }
    connect(moveBtn, &QToolButton::toggled, view, [view](bool on) {
        StructureStudioView::setMoveSpeed(on);
        QSettings().setValue(SETTINGS_MOVESPEED, on);
        view->update();
    });

    {
        QToolButton *b = MenuButton::create(footer, QStringLiteral("rigRoomMenu"), tr("Room"), QString());
        MenuButton::hideModel(ambientCombo, b, ambientCombo->toolTip(),
                              [ambientCombo](QMenu *m) { MenuButton::addComboChoices(m, ambientCombo); });
        bar->addWidget(b);
    }

    /* Haze: whether the beams show IN THE AIR. Only the shafts -- where the
       light lands and what it lights do not change with it. */
    QComboBox *hazeCombo = new QComboBox(footer);
    hazeCombo->setObjectName(QStringLiteral("rigHaze"));
    hazeCombo->addItem(tr("None"),   0.0);
    hazeCombo->addItem(tr("Light"),  0.4);
    hazeCombo->addItem(tr("Medium"), 1.0);
    hazeCombo->addItem(tr("Heavy"),  1.8);
    hazeCombo->setCurrentIndex(2);
    hazeCombo->setToolTip(tr("How much haze is in the air: how visible the "
                             "beams are between the fixture and where they "
                             "land"));
    {
        QToolButton *b = MenuButton::create(footer, QStringLiteral("rigHazeMenu"), tr("Haze"), QString());
        MenuButton::hideModel(hazeCombo, b, hazeCombo->toolTip(),
                              [hazeCombo](QMenu *m) { MenuButton::addComboChoices(m, hazeCombo); });
        bar->addWidget(b);
    }
    connect(hazeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg,
            [view, hazeCombo](int) {
        view->setHaze(hazeCombo->currentData().toDouble());
    });
    view->setHaze(hazeCombo->currentData().toDouble());

    /* Whose lights are drawn: the room's own rig against ours (the tour
       package), to see what the venue gives against what travels. */
    QComboBox *ownerCombo = new QComboBox(footer);
    ownerCombo->setObjectName(QStringLiteral("rigOwner"));
    ownerCombo->addItem(tr("All"),        int(StructureStudioView::OwnerAll));
    ownerCombo->addItem(tr("House only"), int(StructureStudioView::OwnerHouse));
    ownerCombo->addItem(tr("Ours only"),  int(StructureStudioView::OwnerOurs));
    ownerCombo->setToolTip(tr("Whose fixtures are drawn: all, only the house rig, or only ours "
                              "(tour and rental)"));
    {
        QToolButton *b = MenuButton::create(footer, QStringLiteral("rigOwnerMenu"), tr("Owner"), QString());
        MenuButton::hideModel(ownerCombo, b, ownerCombo->toolTip(),
                              [ownerCombo](QMenu *m) { MenuButton::addComboChoices(m, ownerCombo); });
        bar->addWidget(b);
    }
    connect(ownerCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg,
            [view, ownerCombo](int) {
        view->setOwnerFilter(StructureStudioView::OwnerFilter(ownerCombo->currentData().toInt()));
    });
    addSep();

    /* Fidelity against speed, for the machine this is running on: sharper
       edges cost fill, and the rate is only a ceiling -- a frame that takes
       longer than the rate allows still slows the view down on its own. Both
       are remembered. */
    QComboBox *qualityCombo = new QComboBox(footer);
    qualityCombo->setObjectName(QStringLiteral("rigQuality"));
    qualityCombo->addItem(tr("Fast"),     1);
    qualityCombo->addItem(tr("Smooth"),   2);
    qualityCombo->addItem(tr("Sharp"),    3);
    qualityCombo->addItem(tr("Sharpest"), 4);
    qualityCombo->setCurrentIndex(qMax(0, qualityCombo->findData(view->supersample())));
    qualityCombo->setToolTip(tr("Edge smoothing: Fast draws at screen resolution, "
                                "Sharpest at four times it in each direction"));
    connect(qualityCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg,
            [view, qualityCombo](int) {
        view->setSupersample(qualityCombo->currentData().toInt());
    });

    /* On the graphics card when there is one (RhiRaster): the same picture,
       drawn there instead of on the CPU. Off falls back to the CPU renderer,
       for comparing or for a driver that misbehaves. */
    QCheckBox *gpuCheck = new QCheckBox(tr("GPU"), footer);
    gpuCheck->setObjectName(QStringLiteral("rigGpu"));
    gpuCheck->setEnabled(RhiRaster::available());
    gpuCheck->setChecked(view->gpuActive());
    gpuCheck->setToolTip(RhiRaster::available()
        ? tr("Draw the rig on the graphics card. Off draws it on the CPU, "
             "the same picture, more slowly.")
        : tr("No graphics card this view can draw on: the rig is drawn on "
             "the CPU."));
    if (RhiRaster::available())
        gpuCheck->setText(tr("GPU · %1").arg(RhiRaster::availableBackend()));
    /* Which one is drawing now, said where the switch is: "is it on the
       GPU?" is a question the picture alone can't answer. */
    auto sayBackend = [gpuCheck, view]() {
        gpuCheck->setToolTip(gpuCheck->toolTip().section(QStringLiteral("\n"), 0, 0)
                             + QStringLiteral("\n") + tr("Drawing on: %1").arg(view->renderBackendLabel()));
    };
    sayBackend();
    gpuCheck->hide();
    connect(gpuCheck, &QCheckBox::toggled, &dlg, [view, sayBackend](bool on) {
        view->setGpu(on);
        sayBackend();
    });

    QComboBox *rateCombo = new QComboBox(footer);
    rateCombo->setObjectName(QStringLiteral("rigRate"));
    for (int fps : { 25, 30, 60, 120 })
        rateCombo->addItem(tr("%1 fps").arg(fps), fps);
    rateCombo->setCurrentIndex(qMax(0, rateCombo->findData(view->maxFrameRate())));
    rateCombo->setToolTip(tr("Most live repaints per second. A heavy frame "
                             "still slows the view below this on its own."));
    connect(rateCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg,
            [view, rateCombo](int) {
        view->setMaxFrameRate(rateCombo->currentData().toInt());
    });
    /* Drawing: edge quality, the graphics card and the frame ceiling, one
       menu (they are set once for a machine, not touched during a show). */
    {
        QToolButton *b = MenuButton::create(footer, QStringLiteral("rigRenderMenu"), tr("Drawing"), QString());
        const QString tip = tr("How the rig is drawn on this computer: edge smoothing, the graphics "
                               "card, the most repaints per second");
        QMenu *rm = b->menu();
        QPointer<QComboBox> qp(qualityCombo), rp(rateCombo);
        QPointer<QCheckBox> gp(gpuCheck);
        connect(rm, &QMenu::aboutToShow, rm, [rm, qp, rp, gp]() {
            if (qp == nullptr || rp == nullptr || gp == nullptr)
                return;
            rm->clear();
            rm->addSection(tr("Edge smoothing"));
            MenuButton::addComboChoices(rm, qp);
            rm->addSection(tr("Graphics card"));
            QAction *g = rm->addAction(gp->text());
            g->setCheckable(true);
            g->setChecked(gp->isChecked());
            g->setEnabled(gp->isEnabled());
            g->setToolTip(gp->toolTip());
            connect(g, &QAction::toggled, rm, [gp](bool on) { if (gp != nullptr) gp->setChecked(on); });
            rm->addSection(tr("Repaints per second"));
            MenuButton::addComboChoices(rm, rp);
        });
        auto say = [b, tip, qualityCombo, rateCombo]() {
            b->setToolTip(tip + QStringLiteral("\n")
                          + tr("Now: %1, %2").arg(qualityCombo->currentText(), rateCombo->currentText()));
        };
        connect(qualityCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), b, say);
        connect(rateCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), b, say);
        say();
        qualityCombo->hide();
        rateCombo->hide();
        bar->addWidget(b);
    }
    addSep();

    /* Quick focus from here too: the Overview is where you watch the beams
       land while you align them. Greyed, with why, with no light placed. */
    QToolButton *focusBtn = new QToolButton(footer);
    focusBtn->setObjectName(QStringLiteral("rigFocus"));
    focusBtn->setText(tr("Quick Focus"));
    FocusMenu::setAvailable(focusBtn, FocusMenu::quickFocusBlocked(m_doc),
                            tr("Quick focus: aim each light at its reference in turn and nudge its "
                               "calibration until it lands there"));
    bar->addWidget(focusBtn);
    connect(focusBtn, &QToolButton::clicked, this, &Monitor::openFocusMode);

    // Zoom: the wheel zooms, this puts the whole rig back in view.
    QToolButton *fitBtn = new QToolButton(footer);
    fitBtn->setObjectName(QStringLiteral("rigFit"));
    fitBtn->setText(tr("Fit"));
    fitBtn->setToolTip(tr("Zoom to the whole rig again, after a zoom or a pan"));
    bar->addWidget(fitBtn);
    connect(fitBtn, &QToolButton::clicked, view, [view]() { view->fitToRig(); });

    bar->addStretch(1);
    // How to move round it: on the picture itself, not a row of the bar.
    view->setToolTip(tr("Drag to swing · shift-drag to pan · wheel to zoom · read-only"));

    vl->setContentsMargins(0, 0, 0, 0);
    vl->setSpacing(0);
    vl->addWidget(view, 1);
    /* In a ShrinkableBar, as the plot's footer is: a row of controls this
       long must not hold the window wider than the person makes it. */
    vl->addWidget(new ShrinkableBar(footer, &dlg));

    /* Follow the rig while it is open: structures and fixtures move under it as
       the plot is edited, and a stale overview is worse than none. */
    /* ...without taking the person's framing with it: a reload re-frames, and
       a click on a light (or an editor closing) is a selection change, not a
       new rig to look at. */
    connect(m_graphicsView, &MonitorGraphicsView::mapSelectionChanged, view,
            [view]() {
        const StructureStudioView::Camera cam = view->camera();
        view->reload();
        view->setCamera(cam);
    });
    // A layer hidden in the Studio is hidden here too.
    connect(m_graphicsView, &MonitorGraphicsView::layerStateChanged, view,
            &StructureStudioView::layersChanged);

    dock->show();
    dock->raise();
}

void Monitor::slotPOVChanged(int index)
{
    if (m_graphicsView == NULL || m_povCombo == NULL)
        return;
    const int data = m_povCombo->itemData(index).toInt();

    if (data < 0)
    {
        // "DMX" entry: switch to the channel-grid view.
        m_props->setDisplayMode(MonitorProperties::DMX);
        showCurrentView();
        return;
    }

    m_props->setDisplayMode(MonitorProperties::Graphics);
    m_graphicsView->setViewPOV(MonitorGraphicsView::ViewPOV(data));
    updatePlotRotButton();

    // Elevation views are read-only: the plot-lock and snap controls don't apply.
    const bool elevation = (data != int(MonitorGraphicsView::PovTop));
    if (m_lockAction != NULL) m_lockAction->setEnabled(!elevation);
    if (m_snapCombo != NULL)  m_snapCombo->setEnabled(!elevation);
    updateModeIndicator();
}

/* The plot turn is for the plan only: off the plan the button is disabled and
 * says so, and while a turn is set it is lit (checked) so it never hides. */
void Monitor::updatePlotRotButton()
{
    if (m_plotRotBtn == nullptr || m_graphicsView == nullptr)
        return;
    static const char *names[] = { "0°", "90°", "180°", "270°" };
    const int turn = m_graphicsView->viewRotation() & 3;
    const bool plan = !m_graphicsView->isElevation();
    m_plotRotBtn->setText(QString("⟳ %1").arg(names[turn]));
    m_plotRotBtn->setChecked(turn != 0);
    m_plotRotBtn->setEnabled(plan);
    m_plotRotBtn->setToolTip(plan
        ? tr("Turn the plot 90° clockwise. A view setting only — nothing in "
             "the workspace moves. Right-click to reset to 0°.")
        : tr("The turn is for the plan (2D — Top) only; front and side "
             "views always draw upright."));
}

void Monitor::slotGroupItems()
{
    if (m_graphicsView != NULL)
        m_graphicsView->groupNow(m_graphicsView->selectedMapObjects());
}

void Monitor::slotRotateSelection()
{
    if (m_graphicsView == NULL || m_graphicsView->scene()->selectedItems().isEmpty())
        return;
    bool ok = false;
    // units-ok: degrees, not a length
    const double deg = QInputDialog::getDouble(this, tr("Rotate"),
                                               tr("Turn the selection clockwise (seen from above) by, degrees "
                                                  "-- less than 0 turns it the other way:"),
                                               15.0, -360.0, 360.0, 1, &ok);
    if (ok)
        m_graphicsView->rotateSelectedItems(deg);
}

void Monitor::slotUngroupItems()
{
    if (m_graphicsView != NULL)
        m_graphicsView->ungroupSelectedItems();
}

void Monitor::slotMapSelectionChanged()
{
    if (m_graphicsView == NULL)
        return;
    if (m_groupAction != NULL)
        m_groupAction->setEnabled(m_graphicsView->hasSelection());
    if (m_ungroupAction != NULL)
        m_ungroupAction->setEnabled(m_graphicsView->selectionHasGroup());
    /* Focus calls running (Q140): a light clicked on the plot is the one
       the controller works next -- its call, at fixture scope. */
    FocusSession *fs = m_doc->programmer() != nullptr ? m_doc->programmer()->focusSession() : nullptr;
    if (fs != nullptr && fs->isActive() && m_graphicsView->selectedFixtureCount() == 1)
        fs->jumpTo(m_graphicsView->selectedFixtureID());
}

void Monitor::updatePlotLockAppearance(bool locked)
{
    if (m_lockAction == NULL)
        return;

    m_lockAction->setIcon(QIcon(locked ? ":/lock.png" : ":/unlock.png"));
    // The toggle flips between editing the plot and freezing it for the show.
    m_lockAction->setText(locked ? tr("Plot Locked") : tr("Edit Plot"));
    if (m_targetsAdjustableAction != NULL)
        m_targetsAdjustableAction->setVisible(locked);
    const bool targetsFree = m_targetsAdjustableAction != NULL && m_targetsAdjustableAction->isChecked();
    m_lockAction->setToolTip(locked
        ? (targetsFree
            ? tr("Plot locked — the rig is frozen for the show.\n"
                 "Everything can be selected but not moved, and facing arrows are hidden;\n"
                 "aim targets stay adjustable. Click to edit the plot.")
            : tr("Plot locked — the rig is frozen for the show.\n"
                 "Everything can be selected but nothing moves, aim targets included,\n"
                 "and facing arrows are hidden. Click to edit the plot."))
        : tr("Editing the plot — arrange & aim the rig.\n"
             "Drag a fixture to move it; Alt-drag a moving head to rotate its facing.\n"
             "Click to lock the plot for the show."));
}

bool Monitor::askPlacementLayer(quint32 *layerId)
{
    const quint32 active = m_props->activeLayerId();
    if (!m_props->layer(active).locked)
    {
        *layerId = active;
        return true;
    }
    // Asked already in this placement: the same answer (if it still holds).
    if (m_placementAnswered && m_props->hasLayer(m_placementAnswer)
        && !m_props->layer(m_placementAnswer).locked)
    {
        *layerId = m_placementAnswer;
        return true;
    }

    QList<MonitorProperties::MonitorLayer> open;
    foreach (const MonitorProperties::MonitorLayer &l, m_props->layers())
    {
        if (!l.locked)
            open << l;
    }
    const QString activeName = m_props->layer(active).name;

    QDialog dlg(this);
    dlg.setObjectName(QStringLiteral("placementLayerChooser"));
    dlg.setWindowTitle(tr("Place on which layer?"));
    dlg.setProperty("helpTopic", QStringLiteral("lighting-studio.md#locks"));
    QVBoxLayout *vl = new QVBoxLayout(&dlg);
    QLabel *text = new QLabel(open.isEmpty()
        ? tr("The layer \u201c%1\u201d is locked, and so is every other: a new object there could "
             "not be selected or moved.").arg(activeName)
        : tr("The layer \u201c%1\u201d is locked: a new object there could not be selected or "
             "moved. Place it on another layer, or unlock \u201c%1\u201d.").arg(activeName), &dlg);
    text->setObjectName(QStringLiteral("placementLayerText"));
    text->setWordWrap(true);
    vl->addWidget(text);
    QComboBox *combo = new QComboBox(&dlg);
    combo->setObjectName(QStringLiteral("placementLayer"));
    foreach (const MonitorProperties::MonitorLayer &l, open)
    {
        combo->addItem(l.name, l.id);
    }
    combo->setVisible(!open.isEmpty());
    vl->addWidget(combo);
    QDialogButtonBox *bb = new QDialogButtonBox(&dlg);
    QPushButton *place = bb->addButton(tr("Place on this layer"), QDialogButtonBox::AcceptRole);
    place->setObjectName(QStringLiteral("placementPlace"));
    place->setVisible(!open.isEmpty());
    QPushButton *unlock = bb->addButton(tr("Unlock \u2018%1\u2019 and place here").arg(activeName),
                                        QDialogButtonBox::ActionRole);
    unlock->setObjectName(QStringLiteral("placementUnlock"));
    QPushButton *cancel = bb->addButton(QDialogButtonBox::Cancel);
    cancel->setObjectName(QStringLiteral("placementCancel"));
    (open.isEmpty() ? unlock : place)->setDefault(true);
    vl->addWidget(bb);
    enum { Cancelled, Placed, Unlocked };
    int answer = Cancelled;
    connect(place, &QPushButton::clicked, &dlg, [&dlg, &answer]() {
        answer = Placed;
        dlg.accept();
    });
    connect(unlock, &QPushButton::clicked, &dlg, [&dlg, &answer]() {
        answer = Unlocked;
        dlg.accept();
    });
    connect(cancel, &QPushButton::clicked, &dlg, &QDialog::reject);
    dlg.exec();

    if (answer == Cancelled)
    {
        return false;
    }
    if (answer == Unlocked)
    {
        m_props->setLayerLocked(active, false);
        if (m_graphicsView != nullptr)
        {
            m_graphicsView->refreshItemLayerState();
        }
        if (m_layersPanel != nullptr)
        {
            m_layersPanel->reload();
        }
        m_doc->setModified();
        *layerId = active;
    }
    else
    {
        *layerId = combo->currentData().toUInt();
    }
    // Kept for this placement only: the next one asks again.
    m_placementAnswered = true;
    m_placementAnswer = *layerId;
    QTimer::singleShot(0, this, [this]() { m_placementAnswered = false; });
    return true;
}

void Monitor::slotAddFixture()
{
    Q_ASSERT(m_graphicsView != NULL);

    if (m_props->layoutLocked())
    {
        QMessageBox::information(this, tr("Plot locked"),
            tr("Unlock the plot (Edit Plot) before adding fixtures — a fixture "
               "added to a locked plot can't be positioned."));
        m_pendingAddScenePos = QPointF();
        return;
    }

    /* Add Fixture adds: the same dialog as Fixtures ▸ Add to Inventory, and
       what it makes lands where you clicked (the middle of the view from the
       toolbar). A fixture the show already has but the plot doesn't is in the
       Inventory panel, which opens by itself while any wait. */
    const QPointF at = m_pendingAddScenePos.isNull()
        ? m_graphicsView->mapToScene(m_graphicsView->viewport()->rect().center())
        : m_pendingAddScenePos;
    m_pendingAddScenePos = QPointF();
    m_placingNew = true;
    const QList<quint32> made = FixtureCreator::addFromDialog(this, m_doc, true,
                                                              InputOutputMap::invalidUniverse(), NULL);
    if (!made.isEmpty())
        slotFixturesDropped(made, at);
    m_placingNew = false;
    if (m_inventoryPanel != NULL)
        m_inventoryPanel->reload();
    if (m_layersPanel) m_layersPanel->reload();
    m_graphicsView->refreshFixtureLabels();   // apply per-layer labels to the new item
}

void Monitor::slotRemoveFixture()
{
    Q_ASSERT(m_graphicsView != NULL);

    hideFixtureItemEditor();
    RigEditSession edit(this);
    if (m_graphicsView->removeFixture() == true)
        m_doc->setModified();
}

void Monitor::slotSetBackground()
{
    Q_ASSERT(m_graphicsView != NULL);

    RigEditSession edit(this);
    MonitorBackgroundSelection mbgs(this, m_doc);

    if (mbgs.exec() == QDialog::Accepted)
    {
        if (m_props->commonBackgroundImage().isEmpty() == false)
            m_graphicsView->setBackgroundImage(m_props->commonBackgroundImage());
        else
            m_graphicsView->setBackgroundImage(QString());

        m_doc->setModified();
    }
}

void Monitor::slotSetBackgroundColor()
{
    Q_ASSERT(m_graphicsView != NULL);

    QColor initial = m_props->commonBackgroundColor();
    if (!initial.isValid())
        initial = Qt::darkGray;

    QColor c = QColorDialog::getColor(initial, this, tr("Set background colour"),
                                      QColorDialog::ShowAlphaChannel);
    if (!c.isValid())
        return;

    RigEditSession edit(this);
    m_props->setCommonBackgroundColor(c);
    m_graphicsView->setBackgroundColor(c);
    m_doc->setModified();
}

void Monitor::slotRemoveSelected()
{
    removeSelection();
}

void Monitor::removeSelectedFeatures()
{
    Q_ASSERT(m_graphicsView != NULL);

    /* A layer-locked object can be selected from the Layers tree (to inspect
       it), but its layer still holds it: Delete leaves it alone. */
    bool heldBack = false;
    foreach (QGraphicsItem *gi, m_graphicsView->scene()->selectedItems())
        if (gi->data(ItemLock::LayerLockedKey).toBool())
        {
            gi->setSelected(false);
            heldBack = true;
        }
    if (heldBack)
        showNotice(tr("Layer locked \u2014 unlock it in Layers to delete"));
    if (m_graphicsView->scene()->selectedItems().isEmpty() && heldBack)
        return;

    // Gather EVERY selected structural feature, by type (was: truss/platform/
    // target only — booms, stands and towers fell through and silently no-op'd).
    QList<quint32> trussIds, platIds, pipeIds, standIds, towerIds, targetIds, imageIds, sceneryIds;
    foreach (QGraphicsItem *gi, m_graphicsView->scene()->selectedItems())
    {
        if (auto *ti  = dynamic_cast<TrussItem *>(gi))        trussIds  << ti->trussId();
        else if (auto *pi  = dynamic_cast<PlatformItem *>(gi)) platIds  << pi->platformId();
        else if (auto *bi  = dynamic_cast<PipeItem *>(gi))     pipeIds  << bi->pipeId();
        else if (auto *si  = dynamic_cast<StandItem *>(gi))    standIds << si->standId();
        else if (auto *twi = dynamic_cast<TowerItem *>(gi))    towerIds << twi->towerId();
        else if (auto *tgi = dynamic_cast<TargetItem *>(gi))   targetIds << tgi->targetId();
        else if (auto *ii  = dynamic_cast<MonitorImageItem *>(gi)) imageIds << ii->imageId();
        else if (auto *sc  = dynamic_cast<SceneryItem *>(gi))  sceneryIds << sc->sceneryId();
    }
    const int nFeat = trussIds.size() + platIds.size() + pipeIds.size()
                    + standIds.size() + towerIds.size() + targetIds.size() + imageIds.size()
                    + sceneryIds.size();

    if (nFeat == 0)
        return;

    // Exactly one feature → reuse the graceful per-feature slot (name + attached-
    // fixture handling). Targets/images have no attached fixtures.
    if (nFeat == 1)
    {
        if (!trussIds.isEmpty())       slotTrussRemoveRequested(trussIds.first());
        else if (!platIds.isEmpty())   slotPlatformRemoveRequested(platIds.first());
        else if (!pipeIds.isEmpty())   slotPipeRemoveRequested(pipeIds.first());
        else if (!standIds.isEmpty())  slotStandRemoveRequested(standIds.first());
        else if (!towerIds.isEmpty())  slotTowerRemoveRequested(towerIds.first());
        else if (!imageIds.isEmpty())  slotImageRemoveRequested(imageIds.first());
        else if (!sceneryIds.isEmpty()) slotSceneryRemoveRequested(sceneryIds.first());
        else if (!targetIds.isEmpty())      // it names the scenes aiming at it
            m_graphicsView->requestDeleteItem(QStringLiteral("target"), targetIds.first());
        return;
    }

    // Multiple features → one combined confirm summarising the attached fixtures.
    QList<quint32> fids;
    foreach (quint32 id, trussIds) fids += fixturesOnFeature(TrussFeature, id);
    foreach (quint32 id, pipeIds)  fids += fixturesOnFeature(PipeFeature, id);
    foreach (quint32 id, towerIds) fids += fixturesOnFeature(TowerFeature, id);
    foreach (quint32 id, platIds)  fids += fixturesOnFeature(PlatformFeature, id);
    fids = QSet<quint32>(fids.begin(), fids.end()).values();   // de-dup

    const FeatureDeleteChoice choice = confirmFeatureDelete(
        tr("%n selected feature(s)", "", nFeat), QString(), fids,
        TargetItem::usersText(m_doc, targetIds));
    if (choice == DeleteCancel)
        return;
    if (choice == DeleteWithFixtures)
    {
        foreach (quint32 fid, fids) m_graphicsView->removeFixture(fid);
    }

    foreach (quint32 id, trussIds)  m_props->removeTruss(id);
    foreach (quint32 id, platIds)   m_props->removePlatform(id);
    foreach (quint32 id, pipeIds)   m_props->removePipe(id);
    foreach (quint32 id, standIds)  m_props->removeStand(id);
    foreach (quint32 id, towerIds)  m_props->removeTower(id);
    foreach (quint32 id, targetIds) m_props->removeStageTarget(id);
    foreach (quint32 id, imageIds)  m_props->removeImage(id);
    foreach (quint32 id, sceneryIds) m_props->removeScenery(id);

    m_props->recomputeStandMounts();
    m_graphicsView->updateTrusses();
    m_graphicsView->updatePlatforms();
    m_graphicsView->updateImages();
    m_graphicsView->updateTargets();
    m_graphicsView->refreshFixtureBindings();
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();
}

bool Monitor::removeSelectionWithUndo()
{
    return m_doc->mode() == Doc::Design && removeSelection();
}

bool Monitor::removeSelection()
{
    if (m_graphicsView == nullptr)
        return false;
    const QList<QGraphicsItem *> sel = m_graphicsView->scene()->selectedItems();
    if (sel.isEmpty())
        return false;
    QList<quint32> fixtures;
    for (QGraphicsItem *gi : sel)
        if (auto *mfi = dynamic_cast<MonitorFixtureItem *>(gi))
            if (!gi->data(ItemLock::LayerLockedKey).toBool())
                fixtures << mfi->fixtureID();
    // A structure, or something a layer lock holds (it says so).
    const bool features = fixtures.size() < sel.size();
    const QByteArray before = rigSnapshot();
    {
        RigStep step(m_graphicsView);
        /* The structures first (it asks, naming the fixtures on them); then
           each fixture still on the plot. */
        if (features)
        {
            removeSelectedFeatures();
            if (rigSnapshot() == before)
                return false;       // cancelled (or all held by a layer lock)
        }
        hideFixtureItemEditor();
        for (quint32 fid : fixtures)
            if (m_graphicsView->fixtureItemForId(fid) != nullptr)
                m_graphicsView->removeFixture(fid);
        if (!fixtures.isEmpty())
        {
            m_props->recomputeStandMounts();
            m_graphicsView->refreshFixtureBindings();
            if (m_layersPanel) m_layersPanel->reload();
            m_doc->setModified();
            emit m_graphicsView->mapStructureChanged();
        }
    }
    return rigSnapshot() != before;
}

void Monitor::renameSelected()
{
    if (m_graphicsView == nullptr || m_layersPanel == nullptr || m_doc->mode() != Doc::Design)
        return;
    const QList<QPair<QString, quint32> > objects = m_graphicsView->selectedMapObjects();
    if (objects.isEmpty())
        return;
    if (!m_layersPanel->isVisible())
        m_layersPanel->setVisible(true);
    m_layersPanel->renameObject(objects.first().first, objects.first().second);
}

void Monitor::focusLayersSearch()
{
    if (m_layersPanel == nullptr)
        return;
    if (!m_layersPanel->isVisible())
        m_layersPanel->setVisible(true);
    m_layersPanel->focusSearch();
}

bool Monitor::duplicateSelected()
{
    /* The clipboard is the paste's source, so a duplicate leaves what was
       copied before where it was. */
    const QList<TrussClip> trusses = m_trussClipboard;
    const QList<FixtureClip> fixtures = m_fixtureClipboard;
    const QList<PlatformClip> platforms = m_platformClipboard;
    const QList<TargetClip> targets = m_targetClipboard;
    const QList<StructureClip> structures = m_structureClipboard;
    const QStringList assemblies = m_assemblyClipboard;
    const QList<QByteArray> groups = m_groupClipboard;
    const int pasted = m_pasteCount;
    m_trussClipboard.clear(); m_fixtureClipboard.clear(); m_platformClipboard.clear();
    m_targetClipboard.clear(); m_structureClipboard.clear();
    m_assemblyClipboard.clear(); m_groupClipboard.clear();
    slotCopySelected();
    const bool done = clipboardHasFeatures() && pasteClipboard(0.5f, 0.5f);
    m_trussClipboard = trusses; m_fixtureClipboard = fixtures; m_platformClipboard = platforms;
    m_targetClipboard = targets; m_structureClipboard = structures;
    m_assemblyClipboard = assemblies; m_groupClipboard = groups;
    m_pasteCount = pasted;
    if (m_pasteAction)
        m_pasteAction->setEnabled(clipboardHasFeatures());
    return done;
}

QString Monitor::nextTargetName(const QString &name) const
{
    static const QRegularExpression numbered(QStringLiteral("^(.*\\S)\\s+(\\d+)$"));
    QString base = name.trimmed();
    const QRegularExpressionMatch m = numbered.match(base);
    if (m.hasMatch())
        base = m.captured(1);
    if (base.isEmpty())
        base = tr("Target");
    int highest = 1;
    foreach (StageTarget *t, m_props->stageTargets())
    {
        if (t == nullptr)
            continue;
        const QString n = t->name().trimmed();
        if (n == base)
            continue;
        const QRegularExpressionMatch tm = numbered.match(n);
        if (tm.hasMatch() && tm.captured(1) == base)
            highest = qMax(highest, tm.captured(2).toInt());
    }
    return QStringLiteral("%1 %2").arg(base).arg(highest + 1);
}

bool Monitor::clipboardHasFeatures() const
{
    return !m_trussClipboard.isEmpty()
        || !m_platformClipboard.isEmpty()
        || !m_targetClipboard.isEmpty()
        || !m_structureClipboard.isEmpty();
}

void Monitor::slotCopySelected()
{
    QList<TrussClip>    trusses;
    QList<CopiedFeature> hosts;     // what lights can come along on
    /* A fountain is copied as the one object it is: its parts go into an
       assembly of their own. */
    QList<quint32>      assemblyIds;
    QStringList         assemblies;
    auto assemblyIndex = [&](quint32 groupId) -> int {
        const quint32 gid = m_props->assemblyOf(groupId);
        if (gid == 0)
            return -1;
        if (!assemblyIds.contains(gid))
        {
            assemblyIds << gid;
            assemblies << m_props->group(gid).name;
        }
        return int(assemblyIds.indexOf(gid));
    };
    QList<PlatformClip> platforms;
    QList<TargetClip>   targets;
    QList<StructureClip> structures;
    /* Their own XML, minus the id (the paste gets a new one) and the group
       (a copy is its own object). */
    auto clipOf = [](StructureClip::Kind kind, const std::function<void(QXmlStreamWriter *)> &save) {
        StructureClip c;
        c.kind = kind;
        QXmlStreamWriter w(&c.xml);
        save(&w);
        static const QRegularExpression drop(QStringLiteral(" (ID|GroupId)=\"[^\"]*\""));
        const int end = c.xml.indexOf('>');
        QString head = QString::fromUtf8(c.xml.left(end));
        head.remove(drop);
        c.xml = head.toUtf8() + c.xml.mid(end);
        return c;
    };

    foreach (QGraphicsItem *gi, m_graphicsView->scene()->selectedItems())
    {
        if (SceneryItem *si = dynamic_cast<SceneryItem *>(gi))
        {
            if (Scenery *sc = m_props->scenery(si->sceneryId()))
            {
                structures << clipOf(StructureClip::SceneryKind, [sc](QXmlStreamWriter *w) { sc->saveXML(w); });
                structures.last().assembly = assemblyIndex(sc->groupId());
                structures.last().origin = QPointF(sc->originX(), sc->originY());
            }
            continue;
        }
        if (TowerItem *twi = dynamic_cast<TowerItem *>(gi))
        {
            if (Tower *tw = m_props->tower(twi->towerId()))
            {
                structures << clipOf(StructureClip::TowerKind, [tw](QXmlStreamWriter *w) { tw->saveXML(w); });
                structures.last().assembly = assemblyIndex(tw->groupId());
                structures.last().origin = QPointF(tw->originX(), tw->originY());
                hosts << CopiedFeature{ QStringLiteral("tower"), tw->id(), int(structures.size()) - 1 };
            }
            continue;
        }
        if (PipeItem *pii = dynamic_cast<PipeItem *>(gi))
        {
            if (Pipe *pp = m_props->pipe(pii->pipeId()))
            {
                structures << clipOf(StructureClip::PipeKind, [pp](QXmlStreamWriter *w) { pp->saveXML(w); });
                structures.last().assembly = assemblyIndex(pp->groupId());
                structures.last().origin = QPointF(pp->originX(), pp->originY());
                hosts << CopiedFeature{ QStringLiteral("pipe"), pp->id(), int(structures.size()) - 1 };
            }
            continue;
        }
        if (StandItem *sti = dynamic_cast<StandItem *>(gi))
        {
            if (Stand *st = m_props->stand(sti->standId()))
            {
                structures << clipOf(StructureClip::StandKind, [st](QXmlStreamWriter *w) { st->saveXML(w); });
                structures.last().assembly = assemblyIndex(st->groupId());
                structures.last().origin = QPointF(st->originX(), st->originY());
            }
            continue;
        }
        if (TrussItem *ti = dynamic_cast<TrussItem *>(gi))
        {
            Truss *t = ti->truss();
            hosts << CopiedFeature{ QStringLiteral("truss"), t->id(), int(trusses.size()) };
            TrussClip c;
            c.name = t->name();   c.type = int(t->type());
            c.origin = t->origin(); c.direction = t->direction();
            c.length = t->length(); c.width = t->width();
            c.profile = int(t->profile()); c.locked = t->locked();
            trusses.append(c);
        }
        else if (PlatformItem *pi = dynamic_cast<PlatformItem *>(gi))
        {
            StagePlatform *p = pi->platform();
            PlatformClip c;
            hosts << CopiedFeature{ QStringLiteral("platform"), p->id(), int(platforms.size()) };
            c.assembly = assemblyIndex(p->groupId());
            c.name = p->name();
            c.originX = p->originX(); c.originY = p->originY();
            c.width = p->width(); c.depth = p->depth(); c.height = p->height();
            c.rotation = p->rotation(); c.frontCurve = p->frontCurve();
            c.color = p->color();
            c.finish = p->hasFinish() ? p->finish() : QColor();
            c.shape = int(p->shape());
            c.stepCount = p->stepCount();
            c.stepRise = p->stepRise(); c.stepRun = p->stepRun(); c.stepWidth = p->stepWidth();
            c.climb = int(p->stepsClimb());
            c.propBox = p->isPropBox();
            c.topMaterial = int(p->topMaterial());
            c.solid = p->solid(); c.stackable = p->stackable();
            platforms.append(c);
        }
        else if (TargetItem *tg = dynamic_cast<TargetItem *>(gi))
        {
            StageTarget *t = tg->target();
            TargetClip c;
            c.name = t->name();
            c.x = t->x(); c.y = t->y(); c.z = t->z();
            c.color = t->color();
            c.kind = int(t->kind());
            c.linePoints = t->linePoints();
            // All of it, as saved: what kind, how big, how tall, its line.
            c.xml = clipOf(StructureClip::SceneryKind,
                           [t](QXmlStreamWriter *w) { t->saveXML(w); }).xml;
            targets.append(c);
        }
    }

    if (trusses.isEmpty() && platforms.isEmpty() && targets.isEmpty() && structures.isEmpty())
        return;   // nothing copyable selected: keep any previous clipboard

    /* A feature comes with the lights on it, each kept by value: the
       original may be edited or deleted before the paste. */
    QList<FixtureClip> fixtures;
    QList<quint32> copied;
    foreach (const CopiedFeature &host, hosts)
        foreach (Fixture *fx, m_doc->fixtures())
        {
            const FixtureRigProps rp = m_props->fixtureRigProps(fx->id());
            const bool on = host.kind == QLatin1String("truss") ? rp.trussId == host.id
                          : host.kind == QLatin1String("pipe") ? rp.onPipe() && rp.pipeId == host.id
                          : host.kind == QLatin1String("tower") ? rp.onTower() && rp.towerId == host.id
                          : (rp.onRiser() && rp.riserPlatformId == host.id)
                            || (rp.onDeck() && rp.deckPlatformId == host.id);
            if (!on || rp.onHanger() || !m_props->containsFixture(fx->id()) || copied.contains(fx->id()))
                continue;
            copied << fx->id();
            FixtureClip c;
            c.source = fx->id();
            c.kind = host.kind;
            c.feature = host.index;
            c.assembly = assemblyIndex(m_props->fixtureGroup(fx->id()));
            QXmlStreamWriter w(&c.xml);
            w.writeStartDocument();
            fx->saveXML(&w);
            w.writeEndDocument();
            c.item = m_props->fixtureProperties(fx->id());
            c.rig = rp;
            c.patched = fx->isPatched();
            c.universe = fx->universe();
            c.address = fx->address();
            c.channels = fx->channels();
            fixtures.append(c);
        }
    /* A fixture group that is all on what was copied is copied too: the
       copies are lit as a group of their own, never as part of the
       original's. One that spans other features stays as it is. */
    QList<QByteArray> groups;
    foreach (FixtureGroup *fg, m_doc->fixtureGroups())
    {
        const QList<quint32> in = fg->fixtureList();
        bool whole = !in.isEmpty();
        foreach (quint32 fid, in)
            whole = whole && copied.contains(fid);
        if (!whole)
            continue;
        QByteArray xml;
        QXmlStreamWriter w(&xml);
        fg->saveXML(&w);
        groups << xml;
    }

    m_trussClipboard    = trusses;
    m_fixtureClipboard  = fixtures;
    m_platformClipboard = platforms;
    m_targetClipboard   = targets;
    m_structureClipboard = structures;
    m_assemblyClipboard = assemblies;
    m_groupClipboard    = groups;
    m_pasteCount        = 0;

    if (m_pasteAction)
        m_pasteAction->setEnabled(true);
}

bool Monitor::pasteClipboard(float dxM, float dyM)
{
    if (!clipboardHasFeatures())
        return false;

    /* Features that bring lights: ask what their copies get before
       anything is made -- Cancel pastes nothing. */
    PasteFixtures withFixtures = PasteUnpatched;
    const int bringing = int(m_fixtureClipboard.size());
    bool trussesOnly = true;
    foreach (const FixtureClip &c, m_fixtureClipboard)
        trussesOnly = trussesOnly && c.kind == QLatin1String("truss");
    if (bringing > 0)
    {
        if (m_pasteFixturesAsk)
            withFixtures = m_pasteFixturesAsk(bringing);
        else
        {
            QMessageBox box(QMessageBox::Question, trussesOnly ? tr("Paste truss") : tr("Paste"),
                            trussesOnly ? (bringing == 1 ? tr("Paste 1 fixture with the truss")
                                                         : tr("Paste %1 fixtures with the truss").arg(bringing))
                                        : bringing == 1 ? tr("The copy brings 1 fixture with it")
                                                        : tr("The copy brings %1 fixtures with it").arg(bringing),
                            QMessageBox::NoButton, this);
            box.setInformativeText(tr("Patch the copies at the next free addresses after the "
                                      "originals, or leave them unpatched to address later "
                                      "(Patch Others Like This)."));
            QPushButton *patchBtn = box.addButton(tr("Patch at next free addresses"),
                                                  QMessageBox::AcceptRole);
            QPushButton *leaveBtn = box.addButton(tr("Leave unpatched"), QMessageBox::AcceptRole);
            QPushButton *bareBtn = box.addButton(trussesOnly ? tr("Truss only") : tr("Without fixtures"),
                                                 QMessageBox::AcceptRole);
            bareBtn->setToolTip(tr("The copy without its fixtures"));
            box.addButton(QMessageBox::Cancel);
            box.setDefaultButton(patchBtn);
            box.exec();
            withFixtures = box.clickedButton() == patchBtn ? PastePatched
                         : box.clickedButton() == leaveBtn ? PasteUnpatched
                         : box.clickedButton() == bareBtn  ? PasteTrussOnly
                                                           : PasteCancelled;
        }
        if (withFixtures == PasteCancelled)
            return false;
        // The copies are new fixtures, patched or not: a locked show asks.
        if (withFixtures == PasteUnpatched
            && !ShowSettingsDialog::confirmPatchUnlock(m_doc, this, tr("Paste fixtures")))
            return false;
        // Patching the copies changes the patch: a Teaching show asks first.
        if (withFixtures == PastePatched
            && !ShowSettingsDialog::confirmPatchChange(m_doc, this, tr("Patch the pasted fixtures")))
            return false;
    }
    quint32 layer = 0;
    if (!askPlacementLayer(&layer))
    {
        return false;
    }

    QList<quint32> newTrussIds, newPlatformIds, newTargetIds, newPaletteIds, newFixtureIds, newGroupIds;
    QList<quint32> newStructureIds;             // parallel to m_structureClipboard

    // The rig before anything is made: what the structures' undo puts back.
    const QByteArray structuresBefore = m_structureClipboard.isEmpty() && m_assemblyClipboard.isEmpty()
        ? QByteArray() : rigSnapshot();

    QList<quint32> newAssemblyIds;
    foreach (const QString &name, m_assemblyClipboard)
    {
        const quint32 gid = m_props->nextGroupId();
        m_props->createGroup(gid, name + tr(" copy"), layer, 0);
        m_props->setGroupAssembly(gid, true);
        newAssemblyIds << gid;
    }

    foreach (const TrussClip &c, m_trussClipboard)
    {
        Truss *t = m_props->addTruss();
        t->setName(c.name + tr(" copy"));
        t->setType(Truss::TrussType(c.type));
        t->setOrigin(c.origin + QVector3D(dxM, dyM, 0.0f));
        t->setDirection(c.direction);
        t->setLength(c.length);
        t->setWidth(c.width);
        t->setProfile(Truss::Profile(c.profile));
        t->setLocked(false);   // a duplicate must be movable, even if the source was locked
        t->setLayerId(layer);
        newTrussIds.append(t->id());
    }

    foreach (const PlatformClip &c, m_platformClipboard)
    {
        StagePlatform *p = m_props->addPlatform();
        p->setName(c.name + tr(" copy"));
        p->setOriginX(c.originX + dxM);
        p->setOriginY(c.originY + dyM);
        p->setWidth(c.width);
        p->setDepth(c.depth);
        p->setHeight(c.height);
        p->setRotation(c.rotation);
        p->setFrontCurve(c.frontCurve);
        p->setColor(c.color);
        p->setFinish(c.finish);
        p->setTopMaterial(StagePlatform::TopMaterial(c.topMaterial));
        p->setSolid(c.solid);
        p->setStackable(c.stackable);
        if (c.shape == int(StagePlatform::StepsShape))
            p->setSteps(c.stepCount, c.stepRise, c.stepRun, c.stepWidth,
                        StagePlatform::Climb(c.climb));
        p->setPropBox(c.propBox);
        p->setLayerId(layer);
        p->setGroupId(newAssemblyIds.value(c.assembly, 0));
        newPlatformIds.append(p->id());
    }

    foreach (const TargetClip &c, m_targetClipboard)
    {
        StageTarget *t = m_props->addStageTarget();
        QXmlStreamReader r(c.xml);
        if (!c.xml.isEmpty() && r.readNextStartElement())
        {
            /* The same target -- kind, colour, footprint, aim and person
               heights, a line's points and its people -- as a new one,
               out of any group (a copy is its own object). */
            t->loadXML(r);           // no ID in the clip: it keeps its new one
            t->setGroupId(0);
        }
        else
        {
            t->setZ(c.z);
            t->setColor(c.color);
            // A pasted line is the same line, not a point at its centre.
            if (StageTarget::Kind(c.kind) == StageTarget::Kind::Line)
            {
                t->setLinePoints(c.linePoints);
                t->makeLine();
            }
        }
        t->setName(nextTargetName(c.name));
        t->setX(c.x + dxM);
        t->setY(c.y + dyM);
        newTargetIds.append(t->id());
        m_props->notifyStageTargetsChanged();   // named and placed now: the lists were told too early

        // Mirror slotAddTarget: give the copy its own linked PanTilt palette so
        // it is immediately usable rather than a dangling position.
        QLCPalette *pal = new QLCPalette(QLCPalette::PanTilt);
        pal->setName(t->name());
        pal->setValue(0, 0);
        pal->setStageTargetId(t->id());
        m_doc->addPalette(pal);
        newPaletteIds.append(pal->id());
    }

    m_graphicsView->updateTrusses();
    /* Scenery, towers, booms and stands: each a new object loaded from the
       copy, offset and named like the rest, on the active layer. */
    foreach (const StructureClip &c, m_structureClipboard)
    {
        QXmlStreamReader r(c.xml);
        if (!r.readNextStartElement())
        {
            newStructureIds << UINT_MAX;
            continue;
        }
        auto place = [&](auto *obj) {
            obj->loadXML(r);
            obj->setName(obj->name() + tr(" copy"));
            obj->setOriginX(obj->originX() + dxM);
            obj->setOriginY(obj->originY() + dyM);
            obj->setLayerId(layer);
            obj->setLocked(false);
            obj->setGroupId(newAssemblyIds.value(c.assembly, 0));
            newStructureIds << obj->id();
        };
        switch (c.kind)
        {
            case StructureClip::SceneryKind: place(m_props->addScenery()); break;
            case StructureClip::TowerKind:   place(m_props->addTower());   break;
            case StructureClip::PipeKind:    place(m_props->addPipe());    break;
            case StructureClip::StandKind:   place(m_props->addStand());   break;
        }
    }

    /* The lights on the copied features: new fixtures, same definition, mode
       and settings, a name of their own, hung at the same place on the copy.
       Made unpatched; the LD's answer above decides whether they are then
       patched after their originals (patchPastedFixtures()) or left for
       Patch Others Like This / the Patch dialog. */
    QHash<quint32, quint32> copyOf;             // original -> copy
    QList<int> newFixtureClips;                 // parallel to newFixtureIds
    for (int ci = 0; ci < m_fixtureClipboard.size(); ++ci)
    {
        const FixtureClip &c = m_fixtureClipboard.at(ci);
        const QList<quint32> &made = c.kind == QLatin1String("truss") ? newTrussIds
                                   : c.kind == QLatin1String("platform") ? newPlatformIds : newStructureIds;
        if (c.feature < 0 || c.feature >= made.size() || withFixtures == PasteTrussOnly)
            continue;
        const quint32 host = made.at(c.feature);
        QXmlStreamReader r(c.xml);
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
        fx->setName(m_doc->uniqueFixtureName(fx->name()));
        if (!m_doc->addFixture(fx))
        {
            delete fx;
            continue;
        }
        const quint32 fid = fx->id();
        FixtureRigProps rp = c.rig;
        rp.locked = false;
        if (c.kind == QLatin1String("truss"))
            rp.trussId = host;
        else if (c.kind == QLatin1String("pipe"))
            rp.pipeId = host;
        else if (c.kind == QLatin1String("tower"))
            rp.towerId = host;
        else if (rp.onRiser())
            rp.riserPlatformId = host;
        else
            rp.deckPlatformId = host;
        m_props->setFixtureRigProps(fid, rp);
        FixturePreviewItem item = c.item;
        item.m_baseItem.m_position += QVector3D(dxM * 1000.0f, dyM * 1000.0f, 0.0f);
        item.m_baseItem.m_layerId = layer;
        // Never the original's Stage Group: the copy's own fountain, or none.
        item.m_baseItem.m_groupId = newAssemblyIds.value(c.assembly, 0);
        m_props->setFixtureProperties(fid, item);
        const QVector3D at = item.m_baseItem.m_position;
        m_graphicsView->addFixture(fid, QPointF(at.x(), at.y()));
        newFixtureIds.append(fid);
        newFixtureClips.append(ci);
        copyOf.insert(c.source, fid);
    }

    // Their fixture groups: the same grid, holding the copies.
    foreach (const QByteArray &xml, m_groupClipboard)
    {
        if (copyOf.isEmpty())
            break;
        QXmlStreamReader r(xml);
        FixtureGroup *fg = new FixtureGroup(m_doc);
        if (!r.readNextStartElement() || !fg->loadXML(r))
        {
            delete fg;
            continue;
        }
        fg->setName(fg->name() + tr(" copy"));
        const QMap<QLCPoint, GroupHead> heads = fg->headsMap();
        fg->reset();
        for (auto it = heads.constBegin(); it != heads.constEnd(); ++it)
            if (copyOf.contains(it.value().fxi))
                fg->assignHead(it.key(), GroupHead(copyOf.value(it.value().fxi), it.value().head));
        if (fg->fixtureList().isEmpty() || !m_doc->addFixtureGroup(fg))
        {
            delete fg;
            continue;
        }
        newGroupIds << fg->id();
    }

    m_graphicsView->updatePlatforms();
    m_graphicsView->updateTargets();
    if (m_layersPanel) m_layersPanel->reload();   // show the copies in the tree
    m_doc->setModified();
    /* Patched before the undo entry is made: the entry deletes the pasted
       fixtures, patch and all, so one Ctrl+Z still takes the whole paste. */
    QString patchedNotice;
    if (withFixtures == PastePatched && !newFixtureIds.isEmpty())
        patchedNotice = patchPastedFixtures(newFixtureIds, newFixtureClips);

    // Register the paste on the canvas undo stack so Ctrl+Z removes the copies.
    m_graphicsView->recordFeaturePaste(newTrussIds, newPlatformIds, newTargetIds,
                                       newPaletteIds, newFixtureIds, newGroupIds, structuresBefore);
    m_graphicsView->refreshItemLayerState();
    if (!newFixtureIds.isEmpty())
    {
        m_graphicsView->refreshFixtureLabels();
        const int n = int(newFixtureIds.size());
        if (!patchedNotice.isEmpty())
            showNotice(patchedNotice);
        else
            showNotice(n == 1 ? tr("Pasted 1 fixture unpatched: Patch Others Like This (or Patch…) "
                                   "gives it an address.")
                              : tr("Pasted %1 fixtures unpatched: Patch Others Like This (or Patch…) "
                                   "gives them addresses.").arg(n));
    }
    return true;
}

QString Monitor::patchPastedFixtures(const QList<quint32> &fids, const QList<int> &clips)
{
    /* Where the originals are: the copies follow on after the last of them,
       in the universe the first of them is in (in address order). Nothing
       patched among them: the first free addresses from universe 1. */
    QList<int> order;
    for (int i = 0; i < fids.size() && i < clips.size(); ++i)
        order << i;
    auto clipAt = [this, &clips](int i) -> const FixtureClip & {
        return m_fixtureClipboard.at(clips.at(i));
    };
    std::stable_sort(order.begin(), order.end(), [&clipAt](int a, int b) {
        const FixtureClip &ca = clipAt(a), &cb = clipAt(b);
        if (ca.patched != cb.patched)
            return ca.patched;
        if (ca.universe != cb.universe)
            return ca.universe < cb.universe;
        return ca.address < cb.address;
    });
    quint32 universe = 0, from = 0;
    const bool afterOriginals = !order.isEmpty() && clipAt(order.first()).patched;
    if (afterOriginals)
    {
        universe = clipAt(order.first()).universe;
        foreach (int i, order)
        {
            const FixtureClip &c = clipAt(i);
            if (c.patched && c.universe == universe)
                from = qMax(from, c.address + c.channels);
        }
    }
    QList<quint32> ids;
    foreach (int i, order)
        ids << fids.at(i);

    // The same first-fit the Patch dialog uses: in order, spilling on.
    PatchPlanner planner(m_doc);
    const QList<PatchPlanner::Assignment> plan = planner.fit(ids, universe, from, true);
    QList<PatchPlanner::Assignment> fitted;
    int spilled = 0;
    quint32 lastUni = universe;
    foreach (const PatchPlanner::Assignment &a, plan)
    {
        if (a.unfitted)
            continue;
        fitted << a;
        if (a.universe != universe)
        {
            ++spilled;
            lastUni = qMax(lastUni, a.universe);
        }
    }
    QStringList problems;
    const int done = fitted.isEmpty() ? 0 : planner.apply(fitted, &problems);
    foreach (quint32 fid, ids)
        m_graphicsView->updateFixture(fid);

    const int n = int(ids.size());
    if (done == 0)
        return n == 1 ? tr("Pasted 1 fixture unpatched: no free addresses for it. "
                           "Patch Others Like This (or Patch…) gives it one.")
                      : tr("Pasted %1 fixtures unpatched: no free addresses for them. "
                           "Patch Others Like This (or Patch…) gives them addresses.").arg(n);
    QString text;
    if (spilled == 0 && !afterOriginals)
        text = done == 1 ? tr("Pasted 1 fixture, patched at the first free address in universe %1.")
                               .arg(universe + 1)
                         : tr("Pasted %1 fixtures, patched at the first free addresses in universe %2.")
                               .arg(done).arg(universe + 1);
    else if (spilled == 0)
        text = done == 1 ? tr("Pasted 1 fixture, patched in universe %1 after the originals.")
                               .arg(universe + 1)
                         : tr("Pasted %1 fixtures, patched in universe %2 after the originals.")
                               .arg(done).arg(universe + 1);
    else if (spilled == done)
        text = tr("No room in universe %1 after the originals: pasted %2 patched in universe %3.")
                   .arg(universe + 1).arg(done).arg(lastUni + 1);
    else
        text = tr("Pasted %1 fixtures patched: no room for %2 of them in universe %3, "
                  "they went on into universe %4.")
                   .arg(done).arg(spilled).arg(universe + 1).arg(lastUni + 1);
    if (done < n)
        text += QLatin1Char(' ') + tr("%1 left unpatched.").arg(n - done);
    return text;
}

void Monitor::showNotice(const QString &text)
{
    if (m_noticeLabel == nullptr)
        return;
    m_noticeLabel->setText(text);
    placeNotice();
    m_noticeTimer->start();
}

void Monitor::slotPasteFeatures()
{
    if (!clipboardHasFeatures())
    {
        showNotice(tr("Nothing to paste: copy stage features on the plot first (%1)")
                   .arg(QKeySequence(QKeySequence::Copy).toString(QKeySequence::NativeText)));
        return;
    }

    // Cascade each successive paste so repeated Ctrl+V copies don't stack
    // exactly on top of one another.
    ++m_pasteCount;
    const float step = 0.5f * float(m_pasteCount);   // metres
    if (!pasteClipboard(step, step))
        --m_pasteCount;                              // cancelled: no cascade step taken
}

void Monitor::slotFixtureDoubleClicked(quint32 fid)
{
    // Map double-click: edit whatever is selected (single OR the multi-selection
    // the map restored) — keeps multi-edit on the 2D plot.
    /* ...unless that selection does not hold THIS fixture. "Edit Fixture…" on
       a Layers row asks for one the plot cannot select at all -- a washer
       inside a step, under its deck -- and with nothing selected the editor
       quietly did nothing ("right click on US1t1 to edit fixture I get
       nothing"). */
    if (fid != Fixture::invalidId())
    {
        bool inSelection = false;
        foreach (MonitorFixtureItem *it, m_graphicsView->selectedFixtureItems())
            if (it != nullptr && it->fixtureID() == fid)
                inSelection = true;
        if (!inSelection)
        {
            editFixtureProperties(fid);
            return;
        }
    }
    showFixtureItemEditor();
}

QString Monitor::centredPoseName(quint32 fid) const
{
    switch (m_props->fixtureRigProps(fid).mountingType)
    {
        case Truss::FloorMounted: return tr("Straight up");
        case Truss::SideArm:      return tr("Straight out");
        default:                  return tr("Straight down");
    }
}

void Monitor::fillOrientationCombo(QComboBox *cb, const FixtureRigProps &rp) const
{
    cb->blockSignals(true);
    cb->clear();
    auto addOpt = [cb](const QString &lbl, int mt, int side) {
        cb->addItem(lbl);
        const int i = cb->count() - 1;
        cb->setItemData(i, mt, Qt::UserRole);
        cb->setItemData(i, side, Qt::UserRole + 1);
    };
    Pipe  *mp = (rp.pipeId  != Pipe::invalidId())  ? m_props->pipe(rp.pipeId)   : nullptr;
    Truss *mt = (rp.trussId != Truss::invalidId()) ? m_props->truss(rp.trussId) : nullptr;
    const bool onTower    = (rp.towerId != Tower::invalidId());
    const bool vertical   = (mp && mp->isVertical()) || (mt && mt->type() == Truss::Vertical);
    const bool horizontal = (mp && !mp->isVertical()) || (mt && mt->type() != Truss::Vertical);
    if (onTower)
    { addOpt(tr("On shelf (upright)"), Truss::FloorMounted, -1);
      addOpt(tr("Under shelf (hung)"), Truss::TopHung, -1); }
    else if (vertical)
    { addOpt(tr("Sideways (clamped)"), Truss::SideArm,      FixtureRigProps::Centered);
      // Exception: a fixture can sit UPRIGHT on the top cap of a tower/vertical
      // truss (a followspot, a base-down mover) — not everything on a vertical
      // is side-clamped.
      addOpt(tr("Upright (on top)"),   Truss::FloorMounted, FixtureRigProps::TopMounted); }
    else if (horizontal)
    { addOpt(tr("On top"),    Truss::FloorMounted, FixtureRigProps::TopMounted);
      addOpt(tr("Underhung"), Truss::TopHung,      FixtureRigProps::UnderHung);
      addOpt(tr("Side arm"),  Truss::SideArm,      FixtureRigProps::Centered); }
    else
    { addOpt(tr("Upright (base down)"),     Truss::FloorMounted, -1);
      addOpt(tr("Sideways (base on side)"), Truss::SideArm,      -1);
      addOpt(tr("Hung (base on top)"),      Truss::TopHung,      -1); }
    int sel = 0;
    for (int i = 0; i < cb->count(); ++i)
        if (cb->itemData(i, Qt::UserRole).toInt() == int(rp.mountingType)) { sel = i; break; }
    cb->setCurrentIndex(sel);
    cb->blockSignals(false);
}

bool Monitor::fixtureIsMounted(quint32 fid) const
{
    const FixtureRigProps &rp = m_props->fixtureRigProps(fid);
    return rp.trussId != Truss::invalidId() || rp.pipeId != Pipe::invalidId()
        || rp.towerId != Tower::invalidId()
        || rp.riserPlatformId != FixtureRigProps::invalidPlatformId()
        || rp.deckPlatformId != FixtureRigProps::invalidPlatformId()
        || m_props->fixtureFrameGroup(fid) != 0;
}

bool Monitor::isLinearFixture(Fixture *fx) const
{
    // One rule, shared with the engine (Focus, the 2D drop onto a chord).
    return RigHeads::isLinear(fx);
}

/* A studio tree row's fixture id. Folder rows never set Qt::UserRole, so a
   plain toUInt() yields 0 -- which is a REAL fixture id (the first fixture in
   any workspace), not a "no fixture" marker. Read it as Fixture::invalidId()
   when the role is unset so fixture 0 behaves like every other fixture. */
static quint32 studioRowFid(const QTreeWidgetItem *it)
{
    const QVariant v = it->data(0, Qt::UserRole);
    return v.isValid() ? v.toUInt() : Fixture::invalidId();
}

/* A studio tree row's BAR (child truss) id, for a truss editor's "Fixtures
   and bars on this object" tree -- see studioRowFid()'s note above for why
   an unset role has to read back as invalid rather than 0. */
static quint32 studioRowBarId(const QTreeWidgetItem *it)
{
    const QVariant v = it->data(0, Qt::UserRole + 2);
    return v.isValid() ? v.toUInt() : Truss::invalidId();
}

void Monitor::editFixtureProperties(quint32 fid)
{
    // The studio's single-fixture path (inspector 'Fixture Properties…', canvas
    // double-click, tree double-click): ALWAYS edit just this one fixture,
    // bypassing the map selection (and its group select-together).
    if (fid != Fixture::invalidId())
        showFixtureItemEditor(fid);
}

void Monitor::slotTrussDoubleClicked(quint32 tid)
{
    slotEditTruss(tid);
}

// A QTreeWidget that hands out fixture ids on drag (for the studio source tree →
// canvas drop). Qt5 passes the item list by value; Qt6 by const-ref.
namespace {
class FixtureSourceTree : public QTreeWidget
{
public:
    explicit FixtureSourceTree(QWidget *parent = nullptr) : QTreeWidget(parent) {}
protected:
    QMimeData *mimeData(const QList<QTreeWidgetItem *> &items) const override
    {
        QMimeData *m = new QMimeData;
        QByteArray b; QDataStream s(&b, QIODevice::WriteOnly);
        foreach (QTreeWidgetItem *it, items)
        {
            const quint32 fid = studioRowFid(it);
            if (fid != Fixture::invalidId()) s << fid;
        }
        m->setData(QStringLiteral("application/x-qlc-fid"), b);
        return m;
    }
};
} // namespace

/* What a Studio view's right-click is about (Q201): what is ringed when
   the fixture under the pointer is one of them, else that fixture. */
static QList<quint32> studioMenuFixtures(const StructureStudioView *view, quint32 fidUnder)
{
    const QList<quint32> ringed = view->highlighted();
    return ringed.contains(fidUnder) ? ringed : QList<quint32>{ fidUnder };
}

QWidget *Monitor::makeStudioPane(QDialog *dlg, int kind, quint32 id,
                                 QWidget *geometryForm, StructureStudioView **outView)
{
    // Cmd-W / Ctrl-W closes the editor window (standard, was missing).
    QShortcut *closeSc = new QShortcut(QKeySequence::Close, dlg);
    connect(closeSc, &QShortcut::activated, dlg, &QDialog::reject);

    // The canvas-centric object editor: a splitter of
    //   [ Geometry (collapsible) + fixtures-by-group tree | canvas | inspector ].
    QSplitter *body = new QSplitter(Qt::Horizontal, dlg);

    // ---- LEFT: geometry (collapsible) + the fixture tree -------------------
    QWidget *left = new QWidget(body);
    QVBoxLayout *lv = new QVBoxLayout(left);
    lv->setContentsMargins(0, 0, 0, 0);
    if (geometryForm != nullptr)
    {
        QGroupBox *geoBox = new QGroupBox(tr("Geometry"), left);
        geoBox->setCheckable(true);
        geoBox->setChecked(true);
        QVBoxLayout *gv = new QVBoxLayout(geoBox);
        gv->setContentsMargins(6, 4, 6, 6);
        gv->addWidget(geometryForm);
        connect(geoBox, &QGroupBox::toggled, geometryForm, &QWidget::setVisible);
        lv->addWidget(geoBox);
        /* A choice as wide as its longest item ("(none — its own length and
           direction)") made the column wider than a laptop has room for;
           shown shorter, it ends in "…" and the list shows it whole. */
        for (QComboBox *cb : geometryForm->findChildren<QComboBox *>())
        {
            cb->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
            cb->setMinimumContentsLength(14);
        }
    }
    lv->addWidget(new QLabel(kind == 2 ? tr("Fixtures and bars on this object:")
                                       : tr("Fixtures on this object:"), left));
    QTreeWidget *tree = new QTreeWidget(left);
    tree->setHeaderHidden(true);
    // Sharing the column with the (often ten-plus-row) Geometry form above it,
    // this tree had no floor: on a modestly sized window it could be squeezed
    // down to one or two visible rows, silently scrolling anything past the
    // first few fixtures -- including a truss's own "Bars" section -- out of
    // view with no visual hint that there was more below the fold ("still no
    // truss .. this time iterate until you can prove its on that screen": it
    // was there, just scrolled off). A floor forces the SPLITTER/dialog to
    // give up space instead of the list quietly disappearing.
    tree->setMinimumHeight(160);
    tree->setSelectionMode(QAbstractItemView::ExtendedSelection);
    tree->setContextMenuPolicy(Qt::CustomContextMenu);
    // F2 renames a group folder (double-click is taken by open-head-layout).
    tree->setEditTriggers(QAbstractItemView::EditKeyPressed);
    // Enter/Return also renames the current editable row (consistent with the
    // other trees); scoped to the tree so it doesn't shadow dialog defaults.
    for (int k : {int(Qt::Key_Return), int(Qt::Key_Enter)})
    {
        QShortcut *sc = new QShortcut(QKeySequence(k), tree);
        sc->setContext(Qt::WidgetShortcut);
        connect(sc, &QShortcut::activated, tree, [tree]() {
            QTreeWidgetItem *it = tree->currentItem();
            if (it != NULL && (it->flags() & Qt::ItemIsEditable)
                && tree->selectedItems().size() <= 1)
                tree->editItem(it, 0);
        });
    }
    lv->addWidget(tree, 1);
    TreeFoldButtons::above(tree);
    left->setObjectName(QStringLiteral("studioLeft"));
    // (The drag-source panel was retired — adding fixtures is a right-click on the
    //  tree OR the canvas: "Add Fixtures…" opens a multi-select picker.)

    // ---- CENTER: toolbar + graphical canvas --------------------------------
    QWidget *center = new QWidget(body);
    QVBoxLayout *cv = new QVBoxLayout(center);
    cv->setContentsMargins(0, 0, 0, 0);
    QHBoxLayout *bar = new QHBoxLayout;
    bar->addWidget(new QLabel(tr("View:"), center));
    QComboBox *planeCombo = new QComboBox(center);
    fillStudioPlanes(planeCombo, true);
    /* A key for each, in list order: Ctrl+3 is Back, beside Front. Scoped to
       this editor's window, so the main window's Ctrl+number keys are not
       touched. */
    for (int i = 0; i < planeCombo->count(); ++i)
    {
        QShortcut *sc = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key(Qt::Key_1 + i)), dlg);
        sc->setObjectName(QStringLiteral("studioViewKey%1").arg(i + 1));
        connect(sc, &QShortcut::activated, planeCombo, [planeCombo, i]() {
            planeCombo->setCurrentIndex(i);
        });
    }
    // Click-to-cycle, exactly as the plot's View combo behaves.
    planeCombo->setProperty("cycleOnClick", true);
    planeCombo->installEventFilter(this);
    planeCombo->setToolTip(tr("Click to cycle, arrow for the full list"));
    bar->addWidget(planeCombo);
    /* Turn the view in quarter steps. Some designers read a plan with downstage
       at the TOP; 180 degrees gives them that. It is a view transform only --
       nothing in the workspace moves -- and quarter turns keep the handedness
       honest, so stage left/right stay truthful (the edge labels turn with it).
       Remembered across sessions, since it is a personal reading preference. */
    /* Camera angles for the 45-degree view, in the same drop-down shape as the
       plot's Grid button: the numbers are there when wanted, and out of the way
       otherwise. Only meaningful in the angled view, so it enables with it.
       Dragging the empty canvas orbits too -- these are for setting an exact
       angle, or reading back the one a drag arrived at. */
    QToolButton *angleBtn = new QToolButton(center);
    angleBtn->setText(tr("Angle"));
    angleBtn->setPopupMode(QToolButton::InstantPopup);
    angleBtn->setToolTip(tr("Camera angles for the 45° view — or just drag the "
                            "empty canvas to swing it"));
    QDoubleSpinBox *azSpin = new QDoubleSpinBox(center);
    azSpin->setRange(0.0, 359.0); azSpin->setSuffix(QString::fromUtf8("°"));
    QDoubleSpinBox *elSpin = new QDoubleSpinBox(center);
    elSpin->setRange(0.0, 90.0); elSpin->setSuffix(QString::fromUtf8("°"));
    {
        QWidget *aw = new QWidget(center);
        QFormLayout *afl = new QFormLayout(aw);
        afl->setContentsMargins(10, 8, 10, 8);
        afl->addRow(tr("Around the stage:"), azSpin);
        afl->addRow(tr("Height of eye:"), elSpin);
        QMenu *am = new QMenu(angleBtn);
        QWidgetAction *wa = new QWidgetAction(am);
        wa->setDefaultWidget(aw);
        am->addAction(wa);
        angleBtn->setMenu(am);
    }
    bar->addWidget(angleBtn);

    QToolButton *rotBtn = new QToolButton(center);
    rotBtn->setToolTip(tr("Turn the view 90° clockwise. A view setting only — "
                          "nothing in the workspace moves."));
    bar->addWidget(rotBtn);

    QPushButton *lockBtn = new QPushButton(tr("🔒 Locked"), center);
    lockBtn->setCheckable(true); lockBtn->setChecked(true);
    lockBtn->setToolTip(tr("Locked: click to select fixtures. Unlock to drag them."));
    bar->addWidget(lockBtn);
    bar->addStretch();
    cv->addLayout(bar);
    /* The actions on a row of their own: sharing one with the view controls,
       they were squeezed below their text in an editor of ordinary width
       ("t on Fa", "stribu", "dd Ba"). */
    QHBoxLayout *actBar = new QHBoxLayout;
    QPushButton *faceBtn = new QPushButton(tr("Put on Face"), center);
    faceBtn->setToolTip(tr("Pin the selected fixtures (or all) to the current "
                           "view's face (Top / Front / Back / Side)."));
    actBar->addWidget(faceBtn);
    QPushButton *distBtn = new QPushButton(tr("Distribute"), center);
    distBtn->setToolTip(tr("Space the selected fixtures evenly, in a line: all of "
                           "them (or none picked) along the whole object, a few "
                           "of them between the outermost two. Their height and "
                           "offset across it come from the middle one."));
    actBar->addWidget(distBtn);
    QPushButton *addBarBtn = new QPushButton(tr("Add Bar"), center);
    addBarBtn->setVisible(kind == 0 || kind == 2 || kind == 4);
    actBar->addWidget(addBarBtn);
    const QList<QPushButton *> actBtns = { faceBtn, distBtn, addBarBtn };
    foreach (QPushButton *b, actBtns)
        b->setMinimumWidth(b->sizeHint().width());
    actBar->addStretch();
    cv->addLayout(actBar);

    StructureStudioView *view = new StructureStudioView(
        m_doc, StructureStudioView::Kind(kind), id, center);
    view->setMinimumSize(320, 300);
    planeCombo->setCurrentIndex(planeCombo->findData(int(view->plane())));

    auto pushAngle = [view, azSpin, elSpin]() {
        view->setAngledView(azSpin->value(), elSpin->value());
        QSettings().setValue(SETTINGS_STUDIOANGLE,
                             QString("%1,%2").arg(azSpin->value()).arg(elSpin->value()));
    };
    QObject::connect(azSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
                     view, [pushAngle](double) { pushAngle(); });
    QObject::connect(elSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
                     view, [pushAngle](double) { pushAngle(); });
    // An orbit drag has to write back, or the numbers would go stale the moment
    // the canvas is used.
    QObject::connect(view, &StructureStudioView::angledViewChanged, azSpin,
                     [azSpin, elSpin](double az, double el) {
        azSpin->blockSignals(true); azSpin->setValue(az); azSpin->blockSignals(false);
        elSpin->blockSignals(true); elSpin->setValue(el); elSpin->blockSignals(false);
        QSettings().setValue(SETTINGS_STUDIOANGLE, QString("%1,%2").arg(az).arg(el));
    });
    {
        const QStringList a = QSettings().value(SETTINGS_STUDIOANGLE).toString().split(',');
        if (a.size() == 2)
        {
            azSpin->setValue(a.at(0).toDouble());
            elSpin->setValue(a.at(1).toDouble());
        }
    }


    auto applyRotation = [view, rotBtn](int turns) {
        view->setRotation(turns);
        static const char *names[] = { "0°", "90°", "180°", "270°" };
        rotBtn->setText(QString("⟳ %1").arg(names[view->rotation() & 3]));
    };
    applyRotation(QSettings().value(SETTINGS_STUDIOROTATION, 0).toInt());
    QObject::connect(rotBtn, &QToolButton::clicked, view, [view, applyRotation]() {
        const int next = (view->rotation() + 1) & 3;
        applyRotation(next);
        QSettings().setValue(SETTINGS_STUDIOROTATION, next);
    });
    cv->addWidget(view, 1);
#if defined(Q_OS_MACOS)
    const QString addClick = tr("⌘- or ⇧-click to add more");
#else
    const QString addClick = tr("Ctrl- or Shift-click to add more");
#endif
    QLabel *hint = new QLabel(tr("click a fixture to select · %1 · "
                                 "double-click to edit · drag to reposition (all "
                                 "selected move together) · drag the background "
                                 "to pan · wheel to zoom").arg(addClick), center);
    hint->setWordWrap(true);
    hint->setStyleSheet("color:#8a8e99;");
    cv->addWidget(hint);

    // ---- RIGHT: inline fixture inspector -----------------------------------
    /* The quick subset of Fixture Properties: the same rows (FixtureFields),
       for every fixture selected -- what they differ on reads "mixed" -- each
       change applied at once, and one Ctrl+Z step. */
    QWidget *insp = new QWidget(body);
    insp->setObjectName("studioInspector");
    QVBoxLayout *iv = new QVBoxLayout(insp);
    QLabel *inspTitle = new QLabel(tr("(no fixture selected)"), insp);
    inspTitle->setTextFormat(Qt::PlainText);
    { QFont tf = inspTitle->font(); tf.setBold(true); inspTitle->setFont(tf); }
    inspTitle->setWordWrap(true);
    iv->addWidget(inspTitle);
    QFormLayout *inspForm = new QFormLayout;
    FixtureFields *fields = new FixtureFields(this, inspForm, insp, view);

    /* A bar's own rows: what it hangs from, and the one field worth editing
     * inline (its position along the parent); everything else it has is one
     * click away (Fixture Properties… opens the bar's editor). Range set once
     * real bar data arrives (populateBar()). */
    QLabel *barOnLbl = new QLabel(insp);
    barOnLbl->setStyleSheet("color:#b0b4c0;");
    inspForm->addRow(tr("Mounted on:"), barOnLbl);
    QDoubleSpinBox *barAlongSpin = new FeetInchesSpinBox(FeetInchesSpinBox::valuesInFeet(), insp);
    inspForm->addRow(tr("Along truss:"), barAlongSpin);

    iv->addLayout(inspForm);
    QPushButton *fullBtn = new QPushButton(tr("Fixture Properties…"), insp);
    fullBtn->setObjectName(QStringLiteral("inspectorFullProperties"));
    iv->addWidget(fullBtn);
    iv->addStretch();

    /* Ctrl+Z here: the fixtures' rig and colours as they were before each
       change -- a drag, an inspector field, a layout action. A run of steps
       on one field (a spin box held down) is one undo. Restoring values, not
       objects, so nothing the dialog around this holds is swapped out. */
    struct StudioUndo
    {
        QMap<quint32, FixtureRigProps> rig;
        QHash<quint32, QColor> gels;
        QString field;
        qint64 at = 0;
    };
    auto undoStack = QSharedPointer<QList<StudioUndo>>::create();
    auto pushUndoFor = [this, undoStack](const QString &field) {
        const qint64 now = SteadyClock::ms();
        if (!field.isEmpty() && !undoStack->isEmpty() && undoStack->last().field == field
            && now - undoStack->last().at < 1500)
        {
            undoStack->last().at = now;     // the same run of steps
            return;
        }
        StudioUndo u;
        u.rig = m_props->fixtureRigPropsMap();
        foreach (quint32 fid, m_props->fixtureItemsID())
            u.gels.insert(fid, m_props->fixtureGelColor(fid, 0, 0));
        u.field = field;
        u.at = now;
        undoStack->append(u);
        while (undoStack->size() > 50) undoStack->removeFirst();
    };
    auto pushUndo = [pushUndoFor]() { pushUndoFor(QString()); };
    connect(fields, &FixtureFields::aboutToEdit, insp, [pushUndoFor](const QString &field) {
        pushUndoFor(field);
    });

    // Fixture::invalidId(), NOT 0: fixture 0 is the first fixture in any
    // workspace, so a 0 "nothing selected" sentinel silently dropped every
    // inspector edit made to it.
    auto curFid = QSharedPointer<quint32>::create(Fixture::invalidId());
    /* Every fixture selected, in the list or on the canvas; curFid is the one
       whose kind decides the rows. An edit goes to all of them ("if I select
       all the fixtures .. apply tilt/angle changes to all of them at same
       time"). */
    auto curFids = QSharedPointer<QList<quint32>>::create();
    auto targets = [curFid, curFids]() {
        if (*curFid == Fixture::invalidId())
            return QList<quint32>();
        return curFids->contains(*curFid) ? *curFids : QList<quint32>{ *curFid };
    };
    // Truss::invalidId() (UINT_MAX) — a bar is a Truss, not a Fixture, so it
    // needs its own "nothing selected" slot alongside curFid, not to share it.
    auto curBarId = QSharedPointer<quint32>::create(UINT_MAX);
    auto row = [inspForm](QWidget *w, bool vis) {
        w->setVisible(vis);
        if (QWidget *l = inspForm->labelForField(w)) l->setVisible(vis);
    };
    auto populate = [this, curFid, curBarId, targets, inspTitle, fields, fullBtn]() {
        const quint32 fid = *curFid;
        Fixture *fx = (fid != Fixture::invalidId()) ? m_doc->fixture(fid) : nullptr;
        const int many = targets().size();
        inspTitle->setText(fx != nullptr ? (many > 1 ? tr("%1 fixtures selected").arg(many) : fx->name())
                           : (*curBarId != UINT_MAX) ? QString()   // populateBar() sets it
                           : tr("(no fixture selected)"));
        fullBtn->setEnabled(fx != nullptr);
        if (*curBarId != UINT_MAX || fx == nullptr)
        {
            fields->hideAll();
            return;
        }
        fields->setFixtures(targets(), fid);
    };
    // The heading is the fixture's name: a rename elsewhere shows here too.
    connect(m_doc, &Doc::fixtureChanged, inspTitle, [curFid, populate](quint32 fid) {
        if (*curFid == fid)
            populate();
    });
    populate();

    /* The bar half of the same panel: "when I select it .. it doesn't
       hilight nor does the right side change to the bar data." */
    auto populateBar = [this, curFid, curBarId, inspTitle, fullBtn, barOnLbl, barAlongSpin, row]() {
        const quint32 barId = *curBarId;
        Truss *bar = (barId != UINT_MAX) ? m_props->truss(barId) : nullptr;
        const bool have = (bar != nullptr);
        row(barAlongSpin, have);
        row(barOnLbl, have);
        if (!have)
        {
            // A FIXTURE is showing (or nothing is): its rows are FixtureFields'.
            if (*curFid == Fixture::invalidId())
            {
                inspTitle->setText(tr("(no fixture selected)"));
                fullBtn->setEnabled(false);
            }
            return;
        }
        fullBtn->setEnabled(true);
        inspTitle->setText(bar->name());
        Truss *parent = m_props->truss(bar->parentTrussId());
        const bool isFeet = FeetInchesSpinBox::valuesInFeet();   // the fields' numbers; shown in Settings > Units
        const double toDisp = isFeet ? 3.28084 : 1.0;
        barOnLbl->setText(parent ? tr("Truss %1").arg(parent->name()) : QString("—"));
        barAlongSpin->blockSignals(true);
        barAlongSpin->setRange(0.0, parent ? double(parent->length()) * toDisp : 100.0);
        barAlongSpin->setValue(double(bar->parentOffset()) * toDisp);
        // The bar's OWN lock only, same reasoning as dragBarTo() -- a bar is
        // its own structural object, not a fixture attached to one.
        barAlongSpin->setEnabled(!bar->locked());
        barAlongSpin->blockSignals(false);
    };
    populateBar();

    connect(view, &StructureStudioView::fixtureSelected, insp,
            [curFid, curFids, curBarId, populate, populateBar](quint32 fid){
                *curFid = fid; *curBarId = UINT_MAX;
                if (!curFids->contains(fid))
                    *curFids = (fid == Fixture::invalidId()) ? QList<quint32>() : QList<quint32>{ fid };
                populate(); populateBar();
            });
    connect(view, &StructureStudioView::fixturesSelected, insp,
            [curFid, curFids, populate](const QList<quint32> &fids){
                *curFids = fids;
                if (!fids.contains(*curFid))
                    *curFid = fids.isEmpty() ? Fixture::invalidId() : fids.first();
                populate();
            });
    connect(view, &StructureStudioView::barSelected, insp,
            [curFid, curBarId, populate, populateBar](quint32 barId){
                *curBarId = barId; *curFid = Fixture::invalidId(); populate(); populateBar();
            });
    connect(barAlongSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), insp,
            [this, curBarId, view, pushUndoFor](double v) {
        if (*curBarId == UINT_MAX) return;
        Truss *bar = m_props->truss(*curBarId);
        if (bar == nullptr) return;
        Truss *parent = m_props->truss(bar->parentTrussId());
        if (parent == nullptr || bar->locked()) return;
        const bool isFeet = FeetInchesSpinBox::valuesInFeet();   // the fields' numbers; shown in Settings > Units
        const double fromDisp = isFeet ? (1.0 / 3.28084) : 1.0;
        bar->setParentOffset(qBound(0.0f, float(v * fromDisp), parent->length()));
        m_props->recomputeChildTrusses();
        m_doc->setModified();
        if (view) view->reload();
        m_graphicsView->updateTrusses();
    });
    connect(fullBtn, &QPushButton::clicked, insp,
            [this, curFid, curBarId, targets]() {
        if (*curBarId != UINT_MAX)
            slotEditTruss(*curBarId);
        else if (targets().size() > 1)
            editFixturesProperties(targets());
        else if (*curFid != Fixture::invalidId())
            editFixtureProperties(*curFid);
    });

    /* The two side columns scroll up and down: on a laptop's screen
       (1024 x 640) the geometry form and the fixture list are taller than
       the editor, which ran off the bottom with OK and Cancel (UX-34).
       Each is as wide as its rows need, so none is cut at the side. */
    body->addWidget(AppUtil::verticalScroller(left, body));
    body->addWidget(center);
    body->addWidget(AppUtil::verticalScroller(insp, body));
    for (int i = 0; i < body->count(); ++i)
        body->setCollapsible(i, false);
    body->setStretchFactor(0, 0);
    body->setStretchFactor(1, 1);
    body->setStretchFactor(2, 0);

    // ---- Fixture tree: group folders → fixtures, with selection sync -------
    auto rebuildTree = [this, tree, view, kind, id]() {
        tree->blockSignals(true);
        const QSet<QString> shut = TreeFold::closed(tree);      // stay closed
        tree->clear();
        // The fixtures on THIS object — a fixture group counts as "local" only if
        // every one of its members is among them (not a cross-assembly / global
        // group). This matches the Layers tree so the two listings agree.
        const QList<quint32> mounted = view->mountedFixtures();
        const QSet<quint32> mountedSet(mounted.begin(), mounted.end());
        QMap<quint32, QTreeWidgetItem *> groupNodes;   // fixtureGroup id → node
        QTreeWidgetItem *ungrouped = nullptr;
        foreach (quint32 fid, mounted)
        {
            // Find the first LOCAL fixture group this fixture belongs to (all its
            // members are on this object); global groups don't organise the tree.
            quint32 gid = 0; QString gname;
            foreach (FixtureGroup *g, m_doc->fixtureGroups())
            {
                if (g == nullptr || !g->fixtureList().contains(fid))
                    continue;
                bool local = true;
                foreach (quint32 m, g->fixtureList())
                    if (!mountedSet.contains(m)) { local = false; break; }
                if (local) { gid = g->id(); gname = g->name(); break; }
            }
            QTreeWidgetItem *parent;
            if (gid == 0)
            {
                if (!ungrouped)
                {
                    ungrouped = new QTreeWidgetItem(tree, QStringList(tr("Ungrouped")));
                    ungrouped->setExpanded(true);
                }
                parent = ungrouped;
            }
            else
            {
                if (!groupNodes.contains(gid))
                {
                    QTreeWidgetItem *gn = new QTreeWidgetItem(tree, QStringList(gname));
                    gn->setExpanded(true);
                    gn->setData(0, Qt::UserRole + 1, gid);   // folder → fixture-group id
                    gn->setFlags(gn->flags() | Qt::ItemIsEditable);   // F2 / Rename
                    groupNodes.insert(gid, gn);
                }
                parent = groupNodes.value(gid);
            }
            Fixture *fx = m_doc->fixture(fid);
            QTreeWidgetItem *it = new QTreeWidgetItem(parent, QStringList(fx ? fx->name() : QString::number(fid)));
            it->setData(0, Qt::UserRole, fid);
            it->setFlags(it->flags() | Qt::ItemIsEditable);    // Return / F2 renames the fixture
        }
        /* A bar hung on THIS truss is a child Truss, not a fixture, so it never
           shows up above -- mountedFixtures() only walks m_doc->fixtures(). Left
           out entirely, a bar just added here had nowhere in this editor to
           appear or be positioned ("truss on T1 is STILL not part of T1 .. it
           should show up in the truss editor as something I can place"), even
           though the data model already has it correctly parented. List it here
           too, under its own heading, double-click opening its own editor
           (slotEditTruss) where its face/along-truss/lock fields actually live. */
        if (kind == 2)
        {
            QTreeWidgetItem *barsNode = nullptr;
            foreach (Truss *t, m_props->trusses())
            {
                if (t == nullptr || t->parentTrussId() != id)
                    continue;
                if (!barsNode)
                {
                    barsNode = new QTreeWidgetItem(tree, QStringList(tr("Bars")));
                    barsNode->setExpanded(true);
                }
                QTreeWidgetItem *it = new QTreeWidgetItem(barsNode, QStringList(t->name()));
                it->setData(0, Qt::UserRole + 2, t->id());
                it->setFlags(it->flags() | Qt::ItemIsEditable);   // ...and a bar
            }
        }
        TreeFold::closeAgain(tree, shut);
        tree->blockSignals(false);
    };
    rebuildTree();

    /* A fixture renamed anywhere (the edit dialog, Layers, the Fixture
       Manager) shows its new name in this list and on the canvas. Deferred:
       a rename made IN this list arrives mid-edit of its own row. */
    {
        auto pending = std::make_shared<bool>(false);
        connect(m_doc, &Doc::fixtureChanged, tree, [tree, view, rebuildTree, pending](quint32) {
            if (*pending)
                return;
            *pending = true;
            QTimer::singleShot(0, tree, [view, rebuildTree, pending]() {
                *pending = false;
                rebuildTree();
                view->update();
            });
        });
    }

    auto rebuildSource = []() {};   // drag-source panel retired (right-click adds)

    // Tree selection → highlight on the canvas + populate the inspector.
    connect(tree, &QTreeWidget::itemSelectionChanged, tree,
            [tree, view, curFid, curFids, curBarId, populate, populateBar]() {
        QList<quint32> ids;
        quint32 barId = UINT_MAX;
        foreach (QTreeWidgetItem *it, tree->selectedItems())
        {
            const quint32 fid = studioRowFid(it);
            if (fid != Fixture::invalidId()) { if (!ids.contains(fid)) ids << fid; continue; }
            /* A folder row -- a fixture group, or "Ungrouped" -- stands for
               the fixtures listed under it. Not keyed on the group id: 0 is a
               real fixture group id, and "Ungrouped" has none. */
            if (studioRowBarId(it) == Truss::invalidId() && it->childCount() > 0)
            {
                std::function<void(QTreeWidgetItem *)> addUnder = [&](QTreeWidgetItem *n) {
                    for (int c = 0; c < n->childCount(); ++c)
                    {
                        const quint32 cf = studioRowFid(n->child(c));
                        if (cf != Fixture::invalidId() && !ids.contains(cf)) ids << cf;
                        addUnder(n->child(c));
                    }
                };
                addUnder(it);
                continue;
            }
            if (barId == UINT_MAX)   // first bar row wins; a bar has no multi-select drag
                barId = studioRowBarId(it);
        }
        *curFids = ids;
        view->setHighlight(ids);
        view->setBarHighlight(ids.isEmpty() ? barId : UINT_MAX);
        *curFid = ids.isEmpty() ? Fixture::invalidId() : ids.first();
        *curBarId = ids.isEmpty() ? barId : UINT_MAX;
        populate();
        populateBar();
    });
    // Canvas click → select the matching tree row.
    connect(view, &StructureStudioView::fixtureSelected, tree, [tree](quint32 fid) {
        tree->blockSignals(true);
        tree->clearSelection();
        QTreeWidgetItemIterator it(tree);
        while (*it) { if (studioRowFid(*it) == fid) { (*it)->setSelected(true); } ++it; }
        tree->blockSignals(false);
    });
    // Cmd-click on the canvas: the tree selects all of them.
    connect(view, &StructureStudioView::fixturesSelected, tree, [tree](const QList<quint32> &fids) {
        tree->blockSignals(true);
        tree->clearSelection();
        QTreeWidgetItemIterator it(tree);
        while (*it) { if (fids.contains(studioRowFid(*it))) { (*it)->setSelected(true); } ++it; }
        tree->blockSignals(false);
    });
    // Same, for a bar clicked on the canvas.
    connect(view, &StructureStudioView::barSelected, tree, [tree](quint32 barId) {
        tree->blockSignals(true);
        tree->clearSelection();
        QTreeWidgetItemIterator it(tree);
        while (*it) { if (studioRowBarId(*it) == barId) { (*it)->setSelected(true); } ++it; }
        tree->blockSignals(false);
    });
    // Rename a group folder (F2 or right-click Rename) → update the fixture group.
    connect(tree, &QTreeWidget::itemChanged, tree, [this, tree, view, curFid, populate](QTreeWidgetItem *it, int col) {
        if (col != 0) return;
        const QString nm = it->text(0).trimmed();
        // Put the stored name back without re-entering this handler.
        auto restore = [tree, it](const QString &name) {
            tree->blockSignals(true);
            it->setText(0, name);
            tree->blockSignals(false);
        };

        // A fixture row: rename the fixture itself, everywhere it is shown.
        if (it->data(0, Qt::UserRole).isValid())
        {
            Fixture *fx = m_doc->fixture(it->data(0, Qt::UserRole).toUInt());
            if (fx == nullptr) return;
            if (nm.isEmpty()) { restore(fx->name()); return; }
            if (fx->name() != nm)
            {
                fx->setName(nm);
                m_doc->setModified();
                m_graphicsView->updateFixture(fx->id());
                if (m_layersPanel) m_layersPanel->reload();
                if (view) view->reload();
                if (*curFid == fx->id()) populate();         // the inspector's title
            }
            if (it->text(0) != nm) restore(nm);
            return;
        }
        // A bar row.
        if (studioRowBarId(it) != Truss::invalidId())
        {
            Truss *bar = m_props->truss(studioRowBarId(it));
            if (bar == nullptr) return;
            if (nm.isEmpty()) { restore(bar->name()); return; }
            if (bar->name() != nm)
            {
                bar->setName(nm);
                m_doc->setModified();
                m_graphicsView->updateTrusses();
                if (m_layersPanel) m_layersPanel->reload();
                if (view) view->reload();
            }
            return;
        }
        // A group folder.
        const quint32 gid = it->data(0, Qt::UserRole + 1).toUInt();
        if (gid == 0) return;
        FixtureGroup *g = m_doc->fixtureGroup(gid);
        if (g != nullptr && nm.isEmpty()) { restore(g->name()); return; }
        if (g != nullptr && g->name() != nm)
        {
            g->setName(nm);
            m_doc->setModified();
        }
    });
    // Double-click a tree fixture → edit it; a bar → its own truss editor
    // (face/along-truss/lock live there, not in this one); a GROUP folder →
    // its head-layout grid.
    connect(tree, &QTreeWidget::itemDoubleClicked, tree, [this, tree](QTreeWidgetItem *it, int) {
        const quint32 fid = studioRowFid(it);
        if (fid != Fixture::invalidId())
        {
            // Several fixture rows selected, this one among them: edit them all.
            QList<quint32> fids;
            for (QTreeWidgetItem *sel : tree->selectedItems())
            {
                const quint32 f = studioRowFid(sel);
                if (f != Fixture::invalidId() && !fids.contains(f))
                    fids << f;
            }
            if (fids.size() > 1 && fids.contains(fid))
                editFixturesProperties(fids);
            else
                editFixtureProperties(fid);
            return;
        }
        const quint32 barId = studioRowBarId(it);
        if (barId != Truss::invalidId()) { slotEditTruss(barId); return; }
        const quint32 gid = it->data(0, Qt::UserRole + 1).toUInt();
        if (gid != 0) openGroupLayout(gid);
    });
    // Gather the fixture ids currently selected in the tree.
    auto selectedFids = [tree]() {
        QList<quint32> ids;
        foreach (QTreeWidgetItem *it, tree->selectedItems())
        {
            const quint32 fid = studioRowFid(it);
            if (fid != Fixture::invalidId()) ids << fid;
        }
        return ids;
    };

    auto doUndo = [this, undoStack, view, rebuildTree, populate]() {
        if (undoStack->isEmpty()) return;
        const StudioUndo snap = undoStack->takeLast();
        for (auto it = snap.rig.constBegin(); it != snap.rig.constEnd(); ++it)
            m_props->setFixtureRigProps(it.key(), it.value());
        for (auto it = snap.gels.constBegin(); it != snap.gels.constEnd(); ++it)
        {
            m_props->setFixtureGelColor(it.key(), 0, 0, it.value());
            m_graphicsView->setFixtureGelColor(it.key(), it.value());
        }
        foreach (Fixture *fx, m_doc->fixtures())
            if (fx) m_graphicsView->updateFixture(fx->id());
        m_graphicsView->updatePlatforms();
        m_doc->setModified();
        if (view) view->reload();
        rebuildTree();
        populate();
    };
    QShortcut *undoSc = new QShortcut(QKeySequence::Undo, dlg);
    connect(undoSc, &QShortcut::activated, dlg, [doUndo]() { doUndo(); });

    /* Take fixtures off THIS object, from the list as well as the canvas ("no
       way to remove fixture from tower"). The full unmount for a stand, tower,
       truss or boom -- out of its group too, or it stays listed under a
       structure it is no longer on; a platform clears its riser/deck mount. */
    const QString objectNoun = (kind == 1) ? tr("Tower") : (kind == 2) ? tr("Truss")
                             : (kind == 3) ? tr("Platform") : (kind == 4) ? tr("Boom") : tr("Stand");
    auto removeText = [objectNoun](int n) {
        return n > 1 ? tr("Remove %1 from %2").arg(n).arg(objectNoun) : tr("Remove from %1").arg(objectNoun);
    };
    auto removeFromObject = [this, kind](const QList<quint32> &fids) {
        foreach (quint32 fid, fids)
        {
            if (kind == 3)
            {
                FixtureRigProps rp = m_props->fixtureRigProps(fid);
                rp.riserPlatformId = FixtureRigProps::invalidPlatformId();
                rp.deckPlatformId  = FixtureRigProps::invalidPlatformId();
                m_props->setFixtureRigProps(fid, rp);
                m_graphicsView->updateFixture(fid);
            }
            else
                m_graphicsView->unmountFixture(fid);
        }
        m_doc->setModified();
    };

    auto refreshPlot = [this]() {
        foreach (Fixture *fx, m_doc->fixtures())
            if (fx) m_graphicsView->updateFixture(fx->id());
    };
    // Right-click the tree → add fixtures / a group, or what is selected.
    connect(tree, &QTreeWidget::customContextMenuRequested, tree,
            [this, tree, kind, id, view, rebuildTree, rebuildSource, selectedFids, pushUndo,
             removeText, removeFromObject, refreshPlot](const QPoint &pos) {
        /* The canon (docs/design/CONTEXT_MENUS.md): adding to this structure
           on top, then the menu the lights or the group have everywhere
           (ContextMenus::rig), and off the structure at the bottom. */
        QMenu m;
        QAction *aFix = m.addAction(tr("Add Fixtures…"));
        QAction *aGrp = m.addAction(tr("Add Existing Fixture Group…"));
        ContextMenu::fileAsPlace(&m);
        QTreeWidgetItem *hit = tree->itemAt(pos);
        const quint32 group = hit != nullptr ? hit->data(0, Qt::UserRole + 1).toUInt() : 0;
        const bool bar = hit != nullptr && studioRowBarId(hit) != Truss::invalidId();
        const QList<quint32> selNow = selectedFids();
        QAction *aRemove = nullptr, *aRen = nullptr;
        {
            ContextMenu cm(&m);
            if (!selNow.isEmpty())
                aRemove = cm.addRemoval(removeText(selNow.size()));
            ContextMenus::RigPlace rig;
            rig.parent = view;
            rig.editLayout = [this](quint32 gid) { openGroupLayout(gid); };
            rig.renameInPlace = [tree, hit](quint32) { tree->editItem(hit, 0); };
            rig.renameFixtureInPlace = rig.renameInPlace;
            rig.changed = [view, rebuildTree, rebuildSource, refreshPlot]() {
                view->reload(); rebuildTree(); rebuildSource(); refreshPlot();
            };
            if (bar)
                aRen = cm.add(ContextMenu::Edit, tr("Rename Bar"));
            else if (group != 0)
                ContextMenus::rig(cm, m_doc, { group }, QList<quint32>(), rig);
            else if (!selNow.isEmpty())
                ContextMenus::rig(cm, m_doc, QList<quint32>(), selNow, rig);
        }
        QAction *chosen = m.exec(tree->viewport()->mapToGlobal(pos));
        if (chosen == nullptr)
            return;
        if (chosen == aFix) { pushUndo(); studioAddFixture(kind, id, view); rebuildTree(); rebuildSource(); }
        else if (chosen == aGrp) { pushUndo(); studioAddGroup(kind, id, view); rebuildTree(); rebuildSource(); }
        else if (chosen == aRemove)
        {
            pushUndo();
            removeFromObject(selNow);
            view->reload(); rebuildTree(); rebuildSource();
        }
        else if (chosen == aRen) { tree->editItem(hit, 0); }
    });
    const auto refreshMap = refreshPlot;

    connect(distBtn, &QPushButton::clicked, tree,
            [view, selectedFids, pushUndo, refreshMap]() {
        pushUndo(); view->distributeOnFace(selectedFids()); refreshMap();
    });
    connect(faceBtn, &QPushButton::clicked, tree,
            [view, selectedFids, pushUndo, refreshMap]() {
        pushUndo(); view->putOnFace(selectedFids()); refreshMap();
    });
    connect(view, &StructureStudioView::editAboutToStart, tree, [pushUndo]() { pushUndo(); });

    angleBtn->setEnabled(view->plane() == StructureStudioView::Angled);
    connect(planeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), body,
            [view, angleBtn, planeCombo](int i){
        view->setPlane(StructureStudioView::Plane(planeCombo->itemData(i).toInt()));
        angleBtn->setEnabled(view->plane() == StructureStudioView::Angled);
    });
    view->setLocked(true);
    connect(lockBtn, &QPushButton::toggled, view, [view, lockBtn](bool on) {
        view->setLocked(on);
        lockBtn->setText(on ? tr("🔒 Locked") : tr("🔓 Unlocked"));
    });
    connect(view, &StructureStudioView::fixtureActivated, body,
            [this](quint32 fid){ editFixtureProperties(fid); });
    connect(view, &StructureStudioView::fixtureMoved, body,
            [this](quint32 fid){ m_graphicsView->updateFixture(fid); });
    // Double-click a bar on the canvas → its own editor (Along truss/Face/Lock
    // live there, not in this one) — same target slotEditTruss() already
    // reaches from the sidebar tree's own double-click.
    connect(view, &StructureStudioView::barActivated, body,
            [this](quint32 barId){ slotEditTruss(barId); });
    // Double-click a hanger's bracket, arm or chain → the hanger editor.
    connect(view, &StructureStudioView::hangerActivated, body,
            [this, view](quint32 hid){ slotEditHanger(hid); view->reload(); });
    // Dragged a bar on the canvas → sync the main 2D plot's truss item.
    connect(view, &StructureStudioView::barMoved, body,
            [this](quint32){ m_graphicsView->updateTrusses(); });
    connect(addBarBtn, &QPushButton::clicked, body,
            [this, kind, id, view, rebuildSource]() { studioAddBar(kind, id, view); rebuildSource(); });
    // Keep the trees in sync after canvas-side edits.
    connect(view, &StructureStudioView::fixtureMoved, body, [rebuildTree](quint32){ rebuildTree(); });
    connect(view, &StructureStudioView::barMoved, body, [rebuildTree](quint32){ rebuildTree(); });
    // A boom resized on the canvas → redraw it (and its fixtures) on the 2D map.
    connect(view, &StructureStudioView::structureChanged, body,
            [this, refreshMap]() { m_graphicsView->updatePlatforms(); refreshMap(); });

    // Drop a fixture from the source tree onto a face → mount + land it there.
    connect(view, &StructureStudioView::fixturesDropped, body,
            [this, kind, id, view, rebuildTree, rebuildSource, pushUndo, refreshMap]
            (const QList<quint32> &fids, const QPointF &pos) {
        const quint32 boomId = structureBoomId(kind, id);
        if (kind == 0 && boomId == Pipe::invalidId())
        {
            QMessageBox::information(this, tr("Add Fixture"),
                tr("Add a bar to this stand first, then drop fixtures on it."));
            return;
        }
        if (!confirmMountOnStructure(fids, kind, id, boomId))
            return;
        pushUndo();
        foreach (quint32 fid, fids)
        {
            mountFixtureOnStructure(fid, kind, id, boomId);
            view->placeFixtureAt(fid, pos);   // land at the drop point
        }
        view->reload(); rebuildTree(); rebuildSource(); refreshMap();
    });

    // Right-click the canvas → the SAME add options as the tree (the preferred
    // multi-select workflow), or edit/remove the fixture under the cursor.
    connect(view, &StructureStudioView::canvasContextMenu, body,
            [this, kind, id, view, tree, selectedFids, rebuildTree, rebuildSource, pushUndo, refreshMap,
             removeText, removeFromObject]
            (const QPoint &globalPos, quint32 fidUnder) {
        QMenu m;
        /* "i can't add cross bar/truss on T2 .. that option is missing": the
           toolbar's Add Bar in both menus -- over a fixture too, since a
           fixture rigged inside a truss can cover most of it -- and on a
           truss, where you clicked. */
        float barAt = -1.0f;
        auto addBarAction = [&]() -> QAction * {
            if (kind == 2)
            {
                Truss *tr2 = m_props->truss(id);
                if (tr2 == nullptr || tr2->isChildBar())
                    return nullptr;             // a bar carries no bars
                barAt = view->offsetAlongTrussAt(id, view->mapFromGlobal(globalPos));
                m.addSeparator();
                return m.addAction(barAt >= 0.0f ? tr("Add Bar Here") : tr("Add Bar"));
            }
            if (kind == 0 || kind == 4)
            {
                m.addSeparator();
                return m.addAction(tr("Add Crossbar"));
            }
            return nullptr;
        };
        /* A hanger -- bracket, arm and chain, one fixture on its hook -- off a
           truss (a tower truss too) or a Tower, where you clicked. */
        auto addHangerAction = [&]() -> QAction * {
            if (kind == 2)
            {
                Truss *tr2 = m_props->truss(id);
                if (tr2 == nullptr)
                    return nullptr;
                if (barAt < 0.0f)
                    barAt = view->offsetAlongTrussAt(id, view->mapFromGlobal(globalPos));
                return m.addAction(barAt >= 0.0f ? tr("Add Hanger Here") : tr("Add Hanger"));
            }
            if (kind == 1)
                return m.addAction(tr("Add Hanger"));
            return nullptr;
        };
        /* Right-click a hanger (not the lantern on it): edit it, or take it off. */
        const quint32 hangerUnder = (fidUnder == Fixture::invalidId())
            ? view->hitTestHanger(view->mapFromGlobal(globalPos)) : UINT_MAX;
        if (hangerUnder != UINT_MAX)
        {
            // The canon (docs/design/CONTEXT_MENUS.md): its editor, deleting it last.
            QAction *aEditH = nullptr, *aRemH = nullptr;
            {
                ContextMenu cm(&m);
                aEditH = cm.add(ContextMenu::Open, tr("Edit Hanger…"));
                aRemH = cm.add(ContextMenu::Remove, tr("Delete Hanger…"));
            }
            QAction *ch = m.exec(globalPos);
            if (ch == aEditH)
                slotEditHanger(hangerUnder);
            else if (ch == aRemH)
                slotHangerRemoveRequested(hangerUnder);
            if (ch != nullptr)
            {
                view->reload(); rebuildTree(); rebuildSource();
            }
            return;
        }
        if (fidUnder != Fixture::invalidId())
        {
            /* The canon (docs/design/CONTEXT_MENUS.md): what only this
               structure offers on top -- off it, a bar or hanger here -- then
               the fixture's own menu, as everywhere (ContextMenus::rig). */
            // The ringed fixtures when this one is among them: Remove acts on
            // the same fixtures as the rest of the menu.
            const QList<quint32> menuFids = studioMenuFixtures(view, fidUnder);
            QAction *aRem = nullptr;
            QAction *aBarF = addBarAction();
            QAction *aHangF = addHangerAction();
            ContextMenu::fileAsPlace(&m);
            {
                ContextMenu cm(&m);
                aRem = cm.addRemoval(removeText(menuFids.size()));
                ContextMenus::RigPlace rig;
                rig.parent = view;
                rig.properties = [this](const QList<quint32> &ids) {
                    if (ids.size() == 1)
                        editFixtureProperties(ids.first());
                    else
                        editFixturesProperties(ids);
                };
                rig.changed = [view, rebuildTree, rebuildSource, refreshMap]() {
                    view->reload(); rebuildTree(); rebuildSource(); refreshMap();
                };
                ContextMenus::rig(cm, m_doc, QList<quint32>(), menuFids, rig);
            }
            QAction *ch = m.exec(globalPos);
            if (aHangF && ch == aHangF) { studioAddHanger(kind, id, view, barAt); rebuildTree(); rebuildSource(); }
            else if (aBarF && ch == aBarF) { studioAddBar(kind, id, view, barAt); rebuildTree(); rebuildSource(); }
            else if (ch == aRem)
            {
                pushUndo();
                removeFromObject(menuFids);
                view->reload(); rebuildTree(); rebuildSource(); refreshMap();
            }
            return;
        }
        QAction *aFix = m.addAction(tr("Add Fixtures…"));
        QAction *aGrp = m.addAction(tr("Add Existing Fixture Group…"));
        QAction *aBar = addBarAction();
        QAction *aHang = addHangerAction();
        const QList<quint32> selNow = selectedFids();
        QAction *aNew = selNow.isEmpty() ? nullptr
            : (m.addSeparator(), m.addAction(tr("New Fixture Group from Selection…")));
        /* Group ▸ for the structure this editor is of, as on the plot: a
           new group, one on its layer, or out of the one it is in. */
        const QString studioKind = kind == 0 ? QStringLiteral("stand")
                                 : kind == 1 ? QStringLiteral("tower")
                                 : kind == 2 ? QStringLiteral("truss")
                                 : kind == 3 ? QStringLiteral("platform")
                                 : kind == 4 ? QStringLiteral("pipe")
                                 : kind == 7 ? QStringLiteral("scenery") : QString();
        bool onPlot = false;
        if (!studioKind.isEmpty())
            m_graphicsView->objectLayerId(studioKind, id, &onPlot);
        if (onPlot && m_doc->mode() == Doc::Design)
        {
            m.addSeparator();
            QMenu *groupMenu = m.addMenu(ItemIcons::stageGroupIcon(), tr("Group"));
            groupMenu->setObjectName(QStringLiteral("studioGroupMenu"));
            groupMenu->menuAction()->setObjectName(QStringLiteral("studioGroup"));
            // Ctrl+G is the plot's: not offered where it does nothing.
            GroupMenu::Pick pick;
            pick.objects << qMakePair(studioKind, id);
            GroupMenu::fill(groupMenu, m_doc, pick, GroupMenu::Hooks(), view, m_graphicsView);
        }
        QAction *ch = m.exec(globalPos);
        if (ch == aFix) { pushUndo(); studioAddFixture(kind, id, view); rebuildTree(); rebuildSource(); }
        else if (ch == aGrp) { pushUndo(); studioAddGroup(kind, id, view); rebuildTree(); rebuildSource(); }
        else if (aBar && ch == aBar) { studioAddBar(kind, id, view, barAt); rebuildTree(); rebuildSource(); }
        else if (aHang && ch == aHang) { studioAddHanger(kind, id, view, barAt); rebuildTree(); rebuildSource(); }
        else if (aNew && ch == aNew) { studioCreateGroup(selNow, view); rebuildTree(); rebuildSource(); }
        Q_UNUSED(tree)
    });

    if (outView) *outView = view;
    return body;
}

quint32 Monitor::structureBoomId(int kind, quint32 id) const
{
    if (kind == 4) return id;
    if (kind == 0)
    {
        foreach (Pipe *p, m_props->pipes())
            if (p->standId() == id) return p->id();
    }
    return Pipe::invalidId();
}

bool Monitor::confirmMountOnStructure(const QList<quint32> &fids, int kind, quint32 id, quint32 boomId)
{
    switch (kind)
    {
        case 0:
        case 4: return m_graphicsView->confirmMountMove(fids, QStringLiteral("pipe"), boomId);
        case 1: return m_graphicsView->confirmMountMove(fids, QStringLiteral("tower"), id);
        case 2: return m_graphicsView->confirmMountMove(fids, QStringLiteral("truss"), id);
        case 3: return m_graphicsView->confirmMountMove(fids, QStringLiteral("platform"), id);
        default: return true;
    }
}

void Monitor::mountFixtureOnStructure(quint32 fid, int kind, quint32 id, quint32 boomId)
{
    if (kind == 5) return;   // studio groups add via 'Group settings…' (not a rig mount)
    if (kind == 0 || kind == 4)
    {
        m_graphicsView->attachFixtureToPipe(fid, boomId);   // clears other mounts
        return;
    }
    const FixtureRigProps was = m_props->fixtureRigProps(fid);
    if (!(kind == 1 && was.onTower() && was.towerId == id))
        m_graphicsView->leaveMountGroupsOf(fid);    // off its old tower/pipe
    FixtureRigProps rp = was;
    rp.trussId = Truss::invalidId();
    rp.pipeId  = Pipe::invalidId();
    rp.towerId = Tower::invalidId();
    rp.riserPlatformId = FixtureRigProps::invalidPlatformId();
    rp.deckPlatformId  = FixtureRigProps::invalidPlatformId();
    if (kind == 1) { if (Tower *tw = m_props->tower(id)) {
        rp.towerId = id; rp.towerMountSide = FixtureRigProps::TowerShelf; rp.towerShelf = 0;
        rp.towerU = tw->width() * 0.5f; rp.towerV = tw->depth() * 0.5f; } }
    else if (kind == 2) { if (Truss *t = m_props->truss(id)) {
        rp.trussId = id; rp.trussOffset = t->length() * 0.5f; } }
    else if (kind == 3) { if (StagePlatform *pl = m_props->platform(id)) {
        rp.riserPlatformId = id; rp.riserFace = FixtureRigProps::RiserTop;
        rp.riserU = pl->width() * 0.5f; rp.riserV = pl->depth() * 0.5f; } }
    m_props->setFixtureRigProps(fid, rp);

    /* Join the structure's auto-group as well as its mount.
     *
       The Layers tree nests a fixture under a structure by GROUP, not by mount,
       so a fixture attached here but left ungrouped is on the truss and absent
       from the tree underneath it -- "the added fixtures aren't showing up in
       the tree under the truss". The plot's own attachFixtureToTruss() has
       always done this; dropping onto the structure canvas did not, so which
       route you used decided whether the fixture appeared. */
    quint32 gid = 0;
    if (kind == 2)      { if (Truss *t = m_props->truss(id))          gid = t->groupId(); }
    else if (kind == 3) { if (StagePlatform *pl = m_props->platform(id)) gid = pl->groupId(); }
    if (gid != 0)
        m_props->setFixtureGroup(fid, gid);

    /* A fixture picked from the editor's list may never have been placed on
       the plot: give it an icon where its new mount puts it, or it is rigged
       and invisible -- and uncounted by the structure's bubble. */
    m_graphicsView->ensureFixtureOnPlot(fid);
    m_graphicsView->updateFixture(fid);

    // A tower gets its group formed on first mount (it has none until then).
    if (kind == 1)
        m_graphicsView->joinTowerGroup(fid, id);
}

void Monitor::studioCreateGroup(const QList<quint32> &fids, StructureStudioView *view)
{
    if (fids.isEmpty())
    {
        QMessageBox::information(this, tr("New Fixture Group"),
            tr("Select one or more fixtures in the tree first."));
        return;
    }
    // Shared creator: grid suggested from the fixtures' 2-D layout, name/size
    // prompt, and fixtures arranged into the grid IN PHYSICAL ORDER (so a wide
    // panel maps left→right instead of being transposed by fixture order).
    if (CreateGroupsDialog::createFrom(m_doc, fids, QList<quint32>(), QString(), this).isEmpty())
        return;
    if (view)
        view->reload();
}

void Monitor::studioDistribute(int kind, quint32 id, StructureStudioView *view,
                               const QList<quint32> &sel)
{
    QList<quint32> fids = sel.isEmpty() ? view->mountedFixtures() : sel;
    const int n = fids.size();
    if (n == 0) return;
    for (int i = 0; i < n; ++i)
    {
        const float t = (i + 0.5f) / float(n);   // even fractional position
        const quint32 fid = fids[i];
        FixtureRigProps rp = m_props->fixtureRigProps(fid);
        const quint32 fg = m_props->fixtureFrameGroup(fid);
        if (fg != 0 && kind == 3)
        {
            // Frame-group fixture on a platform → space along the width (X).
            StagePlatform *pl = m_props->platform(id);
            const QVector3D cur = m_props->fixtureRigPosition(fid);
            const float x = pl ? pl->originX() + t * pl->width() : cur.x();
            rp.groupLocal = m_props->worldToGroupLocal(fg, QVector3D(x, cur.y(), cur.z()));
        }
        else if (rp.riserPlatformId != FixtureRigProps::invalidPlatformId())
        {
            if (StagePlatform *pl = m_props->platform(rp.riserPlatformId))
                rp.riserU = t * pl->width();
        }
        else if (rp.pipeId != Pipe::invalidId())
        {
            if (Pipe *p = m_props->pipe(rp.pipeId)) rp.pipeOffset = t * p->length();
        }
        else if (rp.trussId != Truss::invalidId())
        {
            if (Truss *tt = m_props->truss(rp.trussId)) rp.trussOffset = t * tt->length();
        }
        else if (rp.towerId != Tower::invalidId())
        {
            if (Tower *tw = m_props->tower(rp.towerId)) rp.towerU = t * tw->width();
        }
        m_props->setFixtureRigProps(fid, rp);
        m_graphicsView->updateFixture(fid);
    }
    if (view) view->reload();
    m_doc->setModified();
}

void Monitor::openGroupStudio(quint32 gid)
{
    if (!m_props->hasGroup(gid)) return;
    RigEditSession edit(this);
    MonitorProperties::MonitorGroup g = m_props->group(gid);

    const bool isFeet = FeetInchesSpinBox::valuesInFeet();   // the fields' numbers; shown in Settings > Units
    const double toDisp = isFeet ? 3.28084 : 1.0;
    const double fromDisp = isFeet ? (1.0 / 3.28084) : 1.0;

    QDialog dlg(this);
    dlg.setWindowTitle(tr("Lighting Studio Editor — Group %1").arg(g.name));

    QWidget *geomW = new QWidget(&dlg);
    QVBoxLayout *vl = new QVBoxLayout(geomW);
    QFormLayout *form = new QFormLayout;
    QLineEdit *nameEdit = new QLineEdit(g.name, geomW);
    form->addRow(tr("Name:"), nameEdit);
    auto mk = [&](double v) { QDoubleSpinBox *s = new FeetInchesSpinBox(isFeet, geomW);
        s->setRange(-200, 200); s->setValue(v * toDisp); return s; };
    QDoubleSpinBox *ox = mk(g.origin.x()), *oy = mk(g.origin.y()), *oz = mk(g.origin.z());
    QDoubleSpinBox *rot = new QDoubleSpinBox(geomW);
    rot->setRange(-180, 180); rot->setDecimals(0); rot->setSuffix(QStringLiteral("°")); rot->setValue(double(g.rotation));
    form->addRow(tr("Frame origin X:"), ox);
    form->addRow(tr("Frame origin Y:"), oy);
    form->addRow(tr("Frame origin Z:"), oz);
    form->addRow(tr("Rotation:"), rot);
    vl->addLayout(form);
    /* Saving the arrangement you have just built is the POINT of laying one
       out -- lay a step out once, stamp it onto the other eleven -- and it was
       two levels down, behind a button whose label does not even fit. Direct,
       where the work happens. */
    QPushButton *saveCompBtn = new QPushButton(tr("Save as Component…"), geomW);
    saveCompBtn->setToolTip(tr("Store this arrangement in the component library, "
                               "then stamp it onto another set of fixtures from "
                               "the canvas (right-click → Studio Components)."));
    vl->addWidget(saveCompBtn);
    connect(saveCompBtn, &QPushButton::clicked, &dlg, [this, gid, nameEdit, &dlg]() {
        bool ok = false;
        const QString name = QInputDialog::getText(&dlg, tr("Save as Component"),
            tr("Component name:"), QLineEdit::Normal, nameEdit->text(), &ok);
        if (!ok || name.trimmed().isEmpty())
            return;
        QString err;
        const QString path = StudioTemplate::saveToLibrary(m_doc, gid, name.trimmed(), &err);
        if (path.isEmpty())
            QMessageBox::warning(&dlg, tr("Save as Component"),
                                 tr("Could not save component: %1").arg(err));
        else
            QMessageBox::information(&dlg, tr("Save as Component"),
                tr("Saved “%1”.\n\nSelect another set of fixtures on the canvas, "
                   "then right-click → Studio Components → Stamp Onto Selection.")
                    .arg(name.trimmed()));
    });

    QPushButton *setBtn = new QPushButton(tr("Group Settings… (bind · seed · component)"), geomW);
    vl->addWidget(setBtn);
    vl->addStretch();

    StructureStudioView *view = nullptr;
    QWidget *bodyPane = makeStudioPane(&dlg, 5 /*Group*/, gid, geomW, &view);

    auto refreshMembers = [this, gid]() {
        foreach (Fixture *fx, m_doc->fixtures())
            if (fx && m_props->fixtureFrameGroup(fx->id()) == gid) m_graphicsView->updateFixture(fx->id());
    };
    auto applyLive = [=]() {
        m_props->setGroupName(gid, nameEdit->text());
        m_props->setGroupOrigin(gid, QVector3D(float(ox->value() * fromDisp),
                                               float(oy->value() * fromDisp),
                                               float(oz->value() * fromDisp)));
        m_props->setGroupRotation(gid, float(rot->value()));
        m_props->recomputeAnchoredFrames();
        if (view) view->reload();
        refreshMembers();
    };
    for (QDoubleSpinBox *s : { ox, oy, oz, rot })
        connect(s, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &dlg, [applyLive](double){ applyLive(); });
    connect(nameEdit, &QLineEdit::textChanged, &dlg, [applyLive](const QString &){ applyLive(); });
    connect(setBtn, &QPushButton::clicked, &dlg, [this, gid, view, refreshMembers]() {
        // The old Studio Group window, tucked behind this button — bind/seed/
        // adopt/cell-pitch/save-as-component all still live there.
        StudioGroupEditor sg(m_doc, gid, this);
        connect(&sg, &StudioGroupEditor::changed, this, [refreshMembers]() { refreshMembers(); });
        sg.exec();
        if (view) view->reload();
        refreshMembers();
    });

    QDialogButtonBox *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    QVBoxLayout *dlgL = new QVBoxLayout(&dlg);
    dlgL->addWidget(bodyPane, 1);
    dlgL->addWidget(bb);
    dlg.resize(940, 560);
    if (dlg.exec() != QDialog::Accepted)
    {
        edit.cancel();
        return;
    }
    m_graphicsView->updatePlatforms();
    refreshMembers();
    m_doc->setModified();
    edit.accept();
}

void Monitor::openGroupLayout(quint32 groupId)
{
    FixtureGroup *g = m_doc->fixtureGroup(groupId);
    if (g == nullptr) return;
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Head Layout — %1").arg(g->name()));
    QVBoxLayout *vl = new QVBoxLayout(&dlg);
    // The same grid editor the Fixtures tab uses — it edits the group live.
    FixtureGroupEditor *ed = new FixtureGroupEditor(g, m_doc, &dlg);
    vl->addWidget(ed, 1);
    QDialogButtonBox *bb = new QDialogButtonBox(QDialogButtonBox::Close, &dlg);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::accept);
    vl->addWidget(bb);
    dlg.resize(720, 520);
    dlg.exec();
    m_doc->setModified();
}

void Monitor::studioAddGroup(int kind, quint32 id, StructureStudioView *view)
{
    const quint32 boomId = structureBoomId(kind, id);
    if ((kind == 0) && boomId == Pipe::invalidId())
    {
        QMessageBox::information(this, tr("Add Fixture Group"),
            tr("Add a bar to this stand first, then add a group to it."));
        return;
    }
    // Pick a fixture group.
    QStringList names; QList<quint32> ids;
    foreach (FixtureGroup *g, m_doc->fixtureGroupsByName())
        if (g) { names << g->name(); ids << g->id(); }
    if (names.isEmpty())
    {
        QMessageBox::information(this, tr("Add Fixture Group"),
            tr("There are no fixture groups yet. Create one from the Fixtures tab."));
        return;
    }
    bool ok = false;
    const QString pick = QInputDialog::getItem(this, tr("Add Fixture Group"),
        tr("Group:"), names, 0, false, &ok);
    if (!ok) return;
    FixtureGroup *g = m_doc->fixtureGroup(ids.value(names.indexOf(pick)));
    if (g == nullptr) return;
    if (!confirmMountOnStructure(g->fixtureList(), kind, id, boomId))
        return;
    foreach (quint32 fid, g->fixtureList())
        mountFixtureOnStructure(fid, kind, id, boomId);
    if (view) view->reload();
    m_doc->setModified();
}

void Monitor::studioAddFixture(int kind, quint32 id, StructureStudioView *view)
{
    if (kind == 5)   // studio group
    {
        QMessageBox::information(this, tr("Add Fixtures"),
            tr("Add fixtures to a Stage Group with 'Group settings… → Add fixtures'."));
        return;
    }
    // A stand needs a boom/bar to hang fixtures on; a pipe IS the boom.
    const quint32 boomId = structureBoomId(kind, id);
    if (kind == 0 && boomId == Pipe::invalidId())
    {
        QMessageBox::information(this, tr("Add Fixture"),
            tr("Add a bar to this stand first (Add Bar), then hang fixtures on it."));
        return;
    }

    // Which fixtures are already on this structure — offer only the rest.
    QDialog pick(this);
    pick.setWindowTitle(tr("Add Fixtures to Structure"));
    pick.setMinimumWidth(320);
    QVBoxLayout *pv = new QVBoxLayout(&pick);
    pv->addWidget(new QLabel(tr("Choose fixtures to mount here:"), &pick));
    QListWidget *list = new QListWidget(&pick);
    list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    foreach (Fixture *fx, m_doc->fixtures())
    {
        if (fx == nullptr) continue;
        const FixtureRigProps &rp = m_props->fixtureRigProps(fx->id());
        bool here = (kind == 1 && rp.towerId == id)
                 || (kind == 2 && rp.trussId == id)
                 || (kind == 3 && (rp.riserPlatformId == id || rp.deckPlatformId == id))
                 || (kind == 4 && rp.pipeId == id)
                 || (kind == 0 && rp.pipeId != Pipe::invalidId()
                        && m_props->pipe(rp.pipeId) && m_props->pipe(rp.pipeId)->standId() == id);
        if (here) continue;
        QListWidgetItem *it = new QListWidgetItem(fx->name(), list);
        it->setData(Qt::UserRole, fx->id());
    }
    pv->addWidget(list);
    QDialogButtonBox *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &pick);
    connect(bb, &QDialogButtonBox::accepted, &pick, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &pick, &QDialog::reject);
    pv->addWidget(bb);
    if (pick.exec() != QDialog::Accepted)
        return;

    QList<quint32> chosen;
    foreach (QListWidgetItem *it, list->selectedItems())
        chosen << it->data(Qt::UserRole).toUInt();

    // Some may already be on ANOTHER feature: said first.
    if (!confirmMountOnStructure(chosen, kind, id, boomId))
        return;

    foreach (quint32 fid, chosen)
        mountFixtureOnStructure(fid, kind, id, boomId);
    if (view) view->reload();
    m_doc->setModified();
}

QString Monitor::mountDescription(const FixtureRigProps &rp, quint32 fid) const
{
    return m_props->mountDescription(rp, fid);
}

void Monitor::studioAddBar(int kind, quint32 id, StructureStudioView *view, float offset)
{
    if (kind == 1)   // tower
    {
        QMessageBox::information(this, tr("Add Bar"),
            tr("Towers use shelves — use 'Add Shelf' in the tower fields."));
        return;
    }

    if (kind == 4)   // a pipe → a crossbar hung on it (vertical booms only)
    {
        Pipe *pipe = m_props->pipe(id);
        if (pipe == nullptr) return;
        if (!pipe->isVertical())
        {
            QMessageBox::information(this, tr("Add Bar"),
                tr("A crossbar hangs on a vertical boom. This pipe is horizontal."));
            return;
        }
        Pipe *bar = m_props->addPipe();
        bar->setName(tr("%1 Crossbar").arg(pipe->name()));
        bar->setOrientation(Pipe::Horizontal);
        bar->setParentPipeId(id);
        bar->setParentPipeOffset(pipe->length());
        bar->setLength(1.0f);
        bar->setRunAngle(0.0f);
        bar->setBaseRadius(0.0f);
        // Clear of the boom's own point in Top view -- see crossbarStandoff()'s
        // own doc comment and docs/dev/WORKFLOW-SUBTLETIES.md #14.
        bar->setCrossbarStandoff(0.15f);
        bar->setLayerId(pipe->layerId());
        m_props->recomputeChildTrusses();
        m_graphicsView->updatePlatforms();
        if (m_layersPanel) m_layersPanel->reload();
        m_doc->setModified();
        if (view) view->reload();
        return;
    }

    if (kind == 2)   // truss → a child bar at @p offset (mid-span when -1)
    {
        const quint32 barId = createBarOnTruss(id, offset);
        if (barId != Truss::invalidId())
        {
            m_graphicsView->updateTrusses();
            if (m_layersPanel) m_layersPanel->reload();
            m_doc->setModified();
            if (view) view->reload();
            /* A bar is a child Truss, not a fixture -- this Structure Studio
               editor's tree/canvas only knows about mounted fixtures
               (StructureStudioView::mountedFixtures() walks m_doc->fixtures(),
               never Truss::parentTrussId()), so a bar just added here has
               nowhere in THIS editor to appear or be positioned. Open the
               truss editor on it directly, exactly as slotAddBarToTruss()
               already does for the tree's own "Add bar" action. */
            slotEditTruss(barId);
        }
        return;
    }

    // kind 0 → stand. A vertical boom if it has none yet, else a crossbar on it.
    Stand *s = m_props->stand(id);
    if (s == nullptr) return;
    quint32 boomId = Pipe::invalidId();
    foreach (Pipe *p, m_props->pipes())
        if (p->standId() == id && p->isVertical()) { boomId = p->id(); break; }

    Pipe *bar = m_props->addPipe();
    bar->setLayerId(s->layerId());
    if (boomId == Pipe::invalidId())
    {
        // First bar → a vertical boom standing on the stand. Default its hangable
        // length to (most of) the stand height so there's real room to rig;
        // fully adjustable afterwards in the boom editor.
        bar->setName(tr("%1 Boom").arg(s->name()));
        bar->setOrientation(Pipe::Vertical);
        bar->setStandId(id);
        bar->setLength(qMax(s->height(), 1.5f));
        bar->setBaseRadius(0.0f);
    }
    else
    {
        // Otherwise a horizontal crossbar on the existing boom, at its top.
        Pipe *boom = m_props->pipe(boomId);
        bar->setName(tr("%1 Crossbar").arg(s->name()));
        bar->setOrientation(Pipe::Horizontal);
        bar->setParentPipeId(boomId);
        bar->setParentPipeOffset(boom ? boom->length() : 1.5f);
        bar->setLength(1.0f);
        bar->setRunAngle(0.0f);
        bar->setBaseRadius(0.0f);
        // Clear of the boom's own point in Top view -- see crossbarStandoff()'s
        // own doc comment and docs/dev/WORKFLOW-SUBTLETIES.md #14.
        bar->setCrossbarStandoff(0.15f);
    }
    m_props->recomputeChildTrusses();
    m_graphicsView->updatePlatforms();
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();
    if (view) view->reload();
}

QList<quint32> Monitor::fixturesOnFeature(FeatureKind kind, quint32 id) const
{
    QList<quint32> out;
    foreach (Fixture *fx, m_doc->fixtures())
    {
        if (fx == NULL)
            continue;
        const quint32 fid = fx->id();
        const FixtureRigProps &rp = m_props->fixtureRigProps(fid);
        bool hit = false;
        switch (kind)
        {
            case TrussFeature:  hit = (rp.trussId == id); break;
            case PipeFeature:   hit = (rp.pipeId  == id); break;
            case TowerFeature:  hit = (rp.towerId == id); break;
            case PlatformFeature:
                hit = (rp.riserPlatformId == id || rp.deckPlatformId == id);
                if (!hit)   // a studio frame group anchored to this platform
                {
                    const quint32 gid = m_props->fixtureFrameGroup(fid);
                    if (gid != 0)
                    {
                        const MonitorProperties::MonitorGroup g = m_props->group(gid);
                        hit = (g.anchorKind == QStringLiteral("platform") && g.anchorId == id);
                    }
                }
                break;
        }
        if (hit)
            out << fid;
    }
    return out;
}

Monitor::FeatureDeleteChoice Monitor::confirmFeatureDelete(
    const QString &kind, const QString &name, const QList<quint32> &fids, const QString &also)
{
    QMessageBox box(this);
    box.setIcon(QMessageBox::Question);
    box.setWindowTitle(tr("Delete"));
    // With a name it reads "Delete stand “SL Stand”?"; without one (a multi-select
    // summary) the kind already carries the count: "Delete 3 selected features?".
    QString msg = name.isEmpty() ? tr("Delete %1?").arg(kind)
                                 : tr("Delete %1 “%2”?").arg(kind.toLower(), name);

    QPushButton *goBtn   = nullptr;   // detach & keep, or plain delete
    QPushButton *withBtn = nullptr;   // also remove the fixtures from the plot
    if (!fids.isEmpty())
    {
        msg += QStringLiteral("\n\n");
        msg += tr("%n fixture(s) mounted on it will be DETACHED and left in place. "
                  "You can also remove them from the plot.", "", fids.count());
        goBtn   = box.addButton(tr("Detach && Keep"),      QMessageBox::AcceptRole);
        withBtn = box.addButton(tr("Remove Fixtures Too"), QMessageBox::DestructiveRole);
    }
    else
    {
        goBtn = box.addButton(tr("Delete"), QMessageBox::AcceptRole);
    }
    QPushButton *cancelBtn = box.addButton(QMessageBox::Cancel);
    msg += also + QStringLiteral("\n\n") + tr("Undo puts it back as it was.");
    box.setText(msg);
    box.setDefaultButton(goBtn);
    box.exec();

    if (box.clickedButton() == cancelBtn)          return DeleteCancel;
    if (withBtn && box.clickedButton() == withBtn) return DeleteWithFixtures;
    return DeleteDetach;
}

void Monitor::slotTrussRemoveRequested(quint32 tid)
{
    Truss *t = m_props->truss(tid);
    if (t == NULL)
        return;
    const QList<quint32> fids = fixturesOnFeature(TrussFeature, tid);
    const FeatureDeleteChoice choice = confirmFeatureDelete(tr("Truss"), t->name(), fids);
    if (choice == DeleteCancel)
        return;
    RigStep step(m_graphicsView);
    if (choice == DeleteWithFixtures)
    {
        foreach (quint32 fid, fids) m_graphicsView->removeFixture(fid);
    }
    m_props->removeTruss(tid);
    m_graphicsView->updateTrusses();
    m_graphicsView->refreshFixtureBindings();   // ex-fixtures are no longer bound
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();
}

quint32 Monitor::createBarOnTruss(quint32 parentId, float offset)
{
    Truss *parent = m_props->truss(parentId);
    if (parent == NULL)
        return Truss::invalidId();

    Truss *bar = m_props->addTruss();
    bar->setName(tr("Bar %1").arg(bar->id() + 1));
    bar->setLength(qMax(1.0f, parent->length() * 0.3f));
    // A bar/pipe is slimmer than the truss it hangs on (~50 mm pipe).
    bar->setWidth(0.05f);
    // Truss-LOCAL mount defaults, per parent orientation:
    //  • Vertical tower  → a horizontal crossbar ACROSS the Downstage face
    //    (the "bar across the front" case).
    //  • Overhead truss  → a bar running ALONG it, offset slightly
    //    downstage (not straight underneath -- see the comment below).
    bar->setParentTrussId(parentId);
    bar->setParentOffset(offset >= 0.0f ? offset : parent->length() / 2.0f);   // Along
    if (parent->type() == Truss::Vertical)
    {
        bar->setBarFace(Truss::FaceDownstage);
        bar->setBarRun(Truss::RunAcross);
        bar->setBarStandoff(0.0f);
    }
    else
    {
        /* NOT FaceBottom: barFaceVector(FaceBottom) is a pure Z vector, so
         * barStandoff -- "distance off that face" -- can never separate a
         * RunAlong bar from its parent in Top view no matter how large it
         * is set (recomputeChildTrusses()'s `base = attach + faceN *
         * (half + barStandoff)` gets zero X/Y contribution from a Z-only
         * faceN). The bar's line rendered EXACTLY on top of the truss's
         * own line, with no pixel a click could mean "the bar" rather
         * than "the truss" (docs/dev/WORKFLOW-SUBTLETIES.md #1). FaceDownstage
         * gives a real Y offset instead -- the same face the Vertical
         * case above already relies on for its own separation -- while
         * RunAlong keeps the bar parallel to/under the truss, same as
         * before. barStandoff on TOP of that is now meaningful, so it
         * gets an explicit nonzero default too, not just the bare
         * parent->width()/2 baseline every bar gets for free. */
        bar->setBarFace(Truss::FaceDownstage);
        bar->setBarRun(Truss::RunAlong);
        bar->setBarStandoff(0.15f);
    }
    bar->setBarCrossShift(0.0f);
    bar->setLayerId(parent->layerId());
    m_props->recomputeChildTrusses();                  // derive world geometry
    m_graphicsView->ensureTrussGroup(parentId);        // bar joins the parent's group
    if (parent->groupId() != 0)
        bar->setGroupId(parent->groupId());
    return bar->id();
}

void Monitor::slotAddBarToTruss(quint32 parentId, float offset)
{
    RigStep step(m_graphicsView);       // it and its editor: one undo step
    const quint32 barId = createBarOnTruss(parentId, offset);
    if (barId == Truss::invalidId())
        return;
    m_graphicsView->updateTrusses();
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();
    m_addingItem = qMakePair(QStringLiteral("truss"), barId);
    slotEditTruss(barId);   // open the editor so the run/drop can be tweaked
    m_addingItem = QPair<QString, quint32>();
}

void Monitor::slotAddBarToPipe(quint32 parentPipeId)
{
    Pipe *parent = m_props->pipe(parentPipeId);
    if (parent == NULL || !parent->isVertical())
        return;

    RigStep step(m_graphicsView);       // it and its editor: one undo step
    Pipe *bar = m_props->addPipe();
    bar->setName(tr("%1 Crossbar").arg(parent->name()));
    bar->setOrientation(Pipe::Horizontal);
    bar->setParentPipeId(parentPipeId);
    bar->setParentPipeOffset(parent->length());   // hang at the top of the boom
    bar->setLength(qMin(1.0f, parent->length()));  // a short T-bar by default
    bar->setRunAngle(0.0f);                        // runs stage-right
    bar->setBaseRadius(0.0f);
    // Clear of the boom's own point in Top view -- see crossbarStandoff()'s
    // own doc comment and docs/dev/WORKFLOW-SUBTLETIES.md #14.
    bar->setCrossbarStandoff(0.15f);
    bar->setColor(parent->color());
    bar->setLayerId(parent->layerId());

    m_props->recomputeChildTrusses();   // derive the bar's base from the boom
    m_graphicsView->updatePlatforms();
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();

    m_addingItem = qMakePair(QStringLiteral("pipe"), bar->id());
    slotEditPipe(bar->id());   // let the user set run length / offset up the boom
    m_addingItem = QPair<QString, quint32>();
}

void Monitor::slotPlatformRemoveRequested(quint32 pid)
{
    StagePlatform *p = m_props->platform(pid);
    if (p == NULL)
        return;
    const QList<quint32> fids = fixturesOnFeature(PlatformFeature, pid);
    const FeatureDeleteChoice choice = confirmFeatureDelete(tr("Platform"), p->name(), fids);
    if (choice == DeleteCancel)
        return;
    RigStep step(m_graphicsView);
    if (choice == DeleteWithFixtures)
    {
        foreach (quint32 fid, fids) m_graphicsView->removeFixture(fid);
    }
    m_props->removePlatform(pid);
    m_graphicsView->updatePlatforms();
    m_graphicsView->refreshRiserFixtures();
    m_graphicsView->refreshFixtureBindings();   // frame-group members detached
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();
}

void Monitor::slotPipeRemoveRequested(quint32 pid)
{
    Pipe *b = m_props->pipe(pid);
    if (b == NULL)
        return;
    const QList<quint32> fids = fixturesOnFeature(PipeFeature, pid);
    const FeatureDeleteChoice choice = confirmFeatureDelete(tr("Boom"), b->name(), fids);
    if (choice == DeleteCancel)
        return;
    RigStep step(m_graphicsView);
    if (choice == DeleteWithFixtures)
    {
        foreach (quint32 fid, fids) m_graphicsView->removeFixture(fid);
    }
    m_props->removePipe(pid);
    m_graphicsView->updatePlatforms();          // pipes/stands/towers live here
    m_graphicsView->refreshFixtureBindings();
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();
}

void Monitor::slotHangerRemoveRequested(quint32 hid)
{
    Hanger *h = m_props->hanger(hid);
    if (h == nullptr)
        return;
    const quint32 hung = m_props->fixtureOnHanger(hid);
    if (hung != UINT_MAX)
    {
        Fixture *fx = m_doc->fixture(hung);
        if (QMessageBox::question(this, tr("Remove Hanger"),
                tr("%1 hangs on %2. Remove the hanger? The fixture stays where it is, "
                   "unmounted.").arg(fx ? fx->name() : tr("A fixture"), h->name()),
                QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes)
            return;
    }
    RigStep step(m_graphicsView);
    if (hung != UINT_MAX)
        m_graphicsView->unmountFixture(hung);
    m_props->removeHanger(hid);
    m_graphicsView->updateHangers();
    m_graphicsView->refreshFixtureBindings();
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();
}

void Monitor::studioAddHanger(int kind, quint32 id, StructureStudioView *view, float offset)
{
    RigStep step(m_graphicsView);       // it and its editor: one undo step
    Hanger *h = nullptr;
    if (kind == 2 && m_props->truss(id) != nullptr)
    {
        Truss *t = m_props->truss(id);
        h = m_props->addHanger(Hanger::OnTruss, id);
        // Where it was clicked; else three quarters of the way up (along).
        h->setAlong(offset >= 0.0f ? offset : t->length() * 0.75f);
    }
    else if (kind == 1 && m_props->tower(id) != nullptr)
    {
        h = m_props->addHanger(Hanger::OnTower, id);
        h->setAlong(m_props->tower(id)->height() * 0.75f);
    }
    if (h == nullptr)
        return;
    m_props->recomputeHangers();
    m_graphicsView->updateHangers();
    m_doc->setModified();
    if (m_layersPanel) m_layersPanel->reload();
    m_addingItem = qMakePair(QStringLiteral("hanger"), h->id());
    slotEditHanger(h->id());
    m_addingItem = QPair<QString, quint32>();
    if (view != nullptr)
        view->reload();
}

int Monitor::copyHangerToEveryTower(quint32 hid)
{
    Hanger *src = m_props->hanger(hid);
    if (src == nullptr)
        return 0;
    /* "Every tower": the trusses that stand up (not bars hung off others)
       and the Tower structures -- each one that does not already carry the
       same hanger at the same height and the same way. */
    auto alreadyHas = [&](Hanger::ParentKind kind, quint32 pid) {
        foreach (Hanger *h, m_props->hangersOn(kind, pid))
            if (qAbs(h->along() - src->along()) < 0.01f && qAbs(h->angle() - src->angle()) < 0.5f)
                return true;
        return false;
    };
    auto copyOnto = [&](Hanger::ParentKind kind, quint32 pid) {
        Hanger *h = m_props->addHanger(kind, pid);
        h->setAlong(src->along());
        h->setAngle(src->angle());
        h->setArm(src->arm());
        h->setDrop(src->drop());
    };
    int added = 0;
    foreach (Truss *t, m_props->trusses())
        if (t->type() == Truss::Vertical && !t->isChildBar()
            && !alreadyHas(Hanger::OnTruss, t->id()))
        {
            copyOnto(Hanger::OnTruss, t->id());
            ++added;
        }
    foreach (Tower *tw, m_props->towers())
        if (!alreadyHas(Hanger::OnTower, tw->id()))
        {
            copyOnto(Hanger::OnTower, tw->id());
            ++added;
        }
    m_props->recomputeHangers();
    if (added > 0)
    {
        m_doc->setModified();
        if (m_layersPanel) m_layersPanel->reload();
    }
    return added;
}

void Monitor::slotEditHanger(quint32 hid)
{
    Hanger *h = m_props->hanger(hid);
    if (h == nullptr)
        return;
    RigEditSession edit(this);
    const bool isFeet = FeetInchesSpinBox::valuesInFeet();   // the fields' numbers; shown in Settings > Units
    const double toDisp   = isFeet ? 3.28084 : 1.0;
    const double fromDisp = isFeet ? (1.0 / 3.28084) : 1.0;

    QString on;
    bool vertical = true;
    float maxAlong = 20.0f;
    if (h->parentKind() == Hanger::OnTruss)
    {
        if (Truss *t = m_props->truss(h->parentId()))
        {
            on = t->name();
            vertical = (t->type() == Truss::Vertical);
            maxAlong = t->length();
        }
    }
    else if (Tower *tw = m_props->tower(h->parentId()))
    {
        on = tw->name();
        maxAlong = tw->height();
    }

    QDialog dlg(this);
    dlg.setWindowTitle(tr("Hanger — %1").arg(h->name()));
    QFormLayout *form = new QFormLayout(&dlg);
    QLineEdit *nameEdit = new QLineEdit(h->name(), &dlg);
    form->addRow(tr("Name:"), nameEdit);
    form->addRow(tr("On:"), new QLabel(on.isEmpty() ? tr("(nothing -- its structure is gone)") : on, &dlg));
    auto mkSpin = [&](double val, double hi) {
        QDoubleSpinBox *sp = new FeetInchesSpinBox(isFeet, &dlg);
        sp->setRange(0.0, hi * toDisp);
        sp->setValue(val * toDisp);
        return sp;
    };
    QDoubleSpinBox *alongSpin = mkSpin(h->along(), qMax(0.1f, maxAlong));
    form->addRow(vertical ? tr("Height:") : tr("Along:"), alongSpin);
    QComboBox *dirCb = new QComboBox(&dlg);
    const QList<QPair<QString, int> > dirs = {
        { tr("Downstage"), 0 }, { tr("Downstage left"), 45 }, { tr("Stage left"), 90 },
        { tr("Upstage left"), 135 }, { tr("Upstage"), 180 }, { tr("Upstage right"), 225 },
        { tr("Stage right"), 270 }, { tr("Downstage right"), 315 } };
    int best = 0;
    double bestD = 1e9;
    for (int i = 0; i < dirs.size(); ++i)
    {
        dirCb->addItem(dirs.at(i).first, dirs.at(i).second);
        const double d = qAbs(std::fmod(double(h->angle()) - dirs.at(i).second + 540.0, 360.0) - 180.0);
        if (d < bestD) { bestD = d; best = i; }
    }
    dirCb->setCurrentIndex(best);
    const int initialDir = best;
    dirCb->setToolTip(tr("Which way the arm reaches, seen from above"));
    form->addRow(tr("Points:"), dirCb);
    QDoubleSpinBox *armSpin = mkSpin(h->arm(), 5.0);
    armSpin->setToolTip(tr("How far the arm reaches out from the face of the structure"));
    form->addRow(tr("Arm:"), armSpin);
    QDoubleSpinBox *dropSpin = mkSpin(h->drop(), 10.0);
    dropSpin->setToolTip(tr("How far the hook hangs below the end of the arm"));
    form->addRow(tr("Drop:"), dropSpin);

    // What hangs on it: chosen here too, one hook.
    QComboBox *hangCb = new QComboBox(&dlg);
    hangCb->addItem(tr("(nothing)"), UINT_MAX);
    const quint32 hungNow = m_props->fixtureOnHanger(hid);
    foreach (Fixture *fx, m_doc->fixtures())
        hangCb->addItem(fx->name(), fx->id());
    hangCb->setCurrentIndex(qMax(0, hangCb->findData(hungNow)));
    form->addRow(tr("Hangs:"), hangCb);

    QDialogButtonBox *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    QPushButton *copyAll = bb->addButton(tr("Copy to Every Tower"), QDialogButtonBox::ActionRole);
    copyAll->setToolTip(tr("The same hanger -- height, direction, arm, drop -- on every tower "
                           "that does not already have one there"));
    form->addRow(bb);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    auto apply = [&]() {
        h->setName(nameEdit->text().trimmed().isEmpty() ? h->name() : nameEdit->text().trimmed());
        h->setAlong(float(alongSpin->value() * fromDisp));
        if (dirCb->currentIndex() != initialDir)
            h->setAngle(float(dirCb->currentData().toInt()));
        h->setArm(float(armSpin->value() * fromDisp));
        h->setDrop(float(dropSpin->value() * fromDisp));
        m_props->recomputeHangers();
        const quint32 hang = hangCb->currentData().toUInt();
        const quint32 hung = m_props->fixtureOnHanger(hid);
        if (hang != hung)
        {
            if (hang == UINT_MAX)
                m_graphicsView->unmountFixture(hung);
            else
                m_graphicsView->attachFixtureToHanger(hang, hid);
        }
        m_graphicsView->updateTrusses();
        m_graphicsView->updatePlatforms();
        m_graphicsView->refreshFixtureBindings();
    };
    // Live: the hanger moves as its fields change; Cancel puts it back.
    connect(nameEdit, &QLineEdit::textChanged, &dlg, [&](const QString &) { apply(); });
    for (QDoubleSpinBox *sp : { alongSpin, armSpin, dropSpin })
        connect(sp, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &dlg, [&](double) { apply(); });
    for (QComboBox *cb : { dirCb, hangCb })
        connect(cb, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, [&](int) { apply(); });
    connect(copyAll, &QPushButton::clicked, &dlg, [&]() {
        apply();
        const int n = copyHangerToEveryTower(hid);
        QMessageBox::information(&dlg, tr("Copy to Every Tower"),
            n == 0 ? tr("Every tower already has this hanger.")
                   : tr("Added this hanger to %n more tower(s).", "", n));
    });

    holdWhileLocked(&dlg, bb, QStringLiteral("hanger"), hid, h->name(),
                    { alongSpin, dirCb, armSpin, dropSpin, hangCb });
    if (dlg.exec() != QDialog::Accepted)
    {
        edit.cancel();
        return;
    }
    apply();
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();
    edit.accept();
}

void Monitor::slotStandRemoveRequested(quint32 sid)
{
    Stand *s = m_props->stand(sid);
    if (s == NULL)
        return;
    // A stand carries no fixtures directly — booms/trusses stand on it and are
    // detached (left in place) by removeStand. No fixtures list to offer.
    const FeatureDeleteChoice choice = confirmFeatureDelete(tr("Stand"), s->name(),
                                                            QList<quint32>());
    if (choice == DeleteCancel)
        return;
    RigStep step(m_graphicsView);
    m_props->removeStand(sid);
    m_props->recomputeStandMounts();
    m_graphicsView->updatePlatforms();
    m_graphicsView->refreshFixtureBindings();
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();
}

void Monitor::slotSceneryRemoveRequested(quint32 sid)
{
    Scenery *s = m_props->scenery(sid);
    if (s == NULL)
        return;
    // Nothing is mounted on scenery, so there are no fixtures to offer.
    const FeatureDeleteChoice choice = confirmFeatureDelete(Scenery::kindName(s->kind()), s->name(),
                                                            QList<quint32>());
    if (choice == DeleteCancel)
        return;
    RigStep step(m_graphicsView);
    m_props->removeScenery(sid);
    m_graphicsView->updatePlatforms();
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();
}

void Monitor::slotTowerRemoveRequested(quint32 tid)
{
    Tower *tw = m_props->tower(tid);
    if (tw == NULL)
        return;
    const QList<quint32> fids = fixturesOnFeature(TowerFeature, tid);
    const FeatureDeleteChoice choice = confirmFeatureDelete(tr("Tower"), tw->name(), fids);
    if (choice == DeleteCancel)
        return;
    RigStep step(m_graphicsView);
    if (choice == DeleteWithFixtures)
    {
        foreach (quint32 fid, fids) m_graphicsView->removeFixture(fid);
    }
    m_props->removeTower(tid);
    m_graphicsView->updatePlatforms();
    m_graphicsView->refreshFixtureBindings();
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();
}

void Monitor::slotAddImage()
{
    const QString file = QFileDialog::getOpenFileName(this, tr("Choose Image"),
        QString(), tr("Images (*.png *.jpg *.jpeg *.bmp *.gif *.svg)"));
    if (file.isEmpty())
        return;
    quint32 layer = 0;
    if (!askPlacementLayer(&layer))
    {
        return;
    }

    RigStep step(m_graphicsView);       // it and its editor: one undo step
    const quint32 id = m_props->addImage(file);
    MonitorProperties::MonitorImage img = m_props->image(id);
    img.layerId = layer;
    // Default a Floor decal at a sensible size.
    img.plane   = MonitorProperties::MonitorImage::Floor;
    img.width   = qMin(3.0f, float(m_props->gridSize().x()));
    img.height  = qMin(3.0f, float(m_props->gridSize().z()));
    // Centre it on the right-click point (m_pendingAddScenePos), like the other
    // "Add … here" actions; falls back to (0,0) from the toolbar Add menu.
    const QPointF mm = m_graphicsView->pixelsToRealPosition(
        m_pendingAddScenePos.x(), m_pendingAddScenePos.y());
    img.originX = qMax(0.0f, float(mm.x() / 1000.0) - img.width / 2.0f);
    img.originY = qMax(0.0f, float(mm.y() / 1000.0) - img.height / 2.0f);
    m_props->setImage(img);

    m_graphicsView->updateImages();
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();

    // Open the editor so the user can set plane / size straight away.
    m_addingItem = qMakePair(QStringLiteral("image"), id);
    slotEditImage(id);
    m_addingItem = QPair<QString, quint32>();
}

void Monitor::slotAddNumberLine()
{
    quint32 layer = 0;
    if (!askPlacementLayer(&layer))
        return;
    /* On the centre line, just upstage of the front edge, where a show
       choir lays it; the dialog moves it. */
    RigEditSession edit(this);
    const quint32 id = m_props->addNumberLine(m_props->numberLineY() - 0.3048f);
    MonitorProperties::MonitorImage line = m_props->image(id);
    line.layerId = layer;
    m_props->setImage(line);
    m_graphicsView->updateImages();
    m_addingItem = qMakePair(QStringLiteral("image"), id);
    const bool kept = editNumberLine(id);
    m_addingItem = QPair<QString, quint32>();
    if (!kept)
    {
        edit.cancel();                  // refused: the line it added goes with it
        m_graphicsView->updateImages();
    }
}

bool Monitor::editNumberLine(quint32 id)
{
    const MonitorProperties::MonitorImage was = m_props->image(id);
    const bool isFeet = FeetInchesSpinBox::valuesInFeet();   // the fields' numbers; shown in Settings > Units
    const double toD = isFeet ? 3.28084 : 1.0;
    const double frD = isFeet ? (1.0 / 3.28084) : 1.0;

    QDialog dlg(this);
    dlg.setObjectName(QStringLiteral("numberLineDialog"));
    dlg.setProperty("helpTopic", QStringLiteral("lighting-studio.md#a-number-line-on-the-floor"));
    dlg.setWindowTitle(tr("Number Line — %1").arg(was.name));
    QFormLayout *form = new QFormLayout(&dlg);
    QLineEdit *nameEdit = new QLineEdit(was.name, &dlg);
    nameEdit->setObjectName(QStringLiteral("numberLineName"));
    form->addRow(tr("Name:"), nameEdit);

    QComboBox *layerCb = new QComboBox(&dlg);
    layerCb->setObjectName(QStringLiteral("numberLineLayer"));
    foreach (const MonitorProperties::MonitorLayer &l, m_props->layers())
        if (!l.locked || l.id == was.layerId)
            layerCb->addItem(l.name, l.id);
    layerCb->setCurrentIndex(qMax(0, layerCb->findData(was.layerId)));
    // In a folder, it is on the folder's layer.
    layerCb->setEnabled(was.groupId == 0);
    if (was.groupId != 0)
        layerCb->setToolTip(tr("It is in a group, so it stays on the group's layer"));
    form->addRow(tr("Layer:"), layerCb);

    auto mk = [&](const QString &obj, double metres, double lo, double hi) {
        QDoubleSpinBox *s = new FeetInchesSpinBox(isFeet, &dlg);
        s->setObjectName(obj);
        s->setRange(lo * toD, hi * toD);
        s->setValue(metres * toD);
        return s;
    };
    const double cx = double(m_props->stageCentre().x()), curtain = double(m_props->curtainLineY());
    QDoubleSpinBox *length = mk(QStringLiteral("numberLineLength"), double(was.width), 0.3, 100.0);
    QDoubleSpinBox *every = mk(QStringLiteral("numberLineSpacing"), double(was.spacing), 0.1, 10.0);
    QDoubleSpinBox *deep = mk(QStringLiteral("numberLineDepth"), double(was.height), 0.05, 2.0);
    QDoubleSpinBox *across = mk(QStringLiteral("numberLineAcross"),
                                double(was.originX + was.width / 2.0f) - cx, -100.0, 100.0);
    QDoubleSpinBox *down = mk(QStringLiteral("numberLineDown"),
                              double(was.originY + was.height / 2.0f) - curtain, -100.0, 100.0);
    QDoubleSpinBox *turn = new QDoubleSpinBox(&dlg);
    turn->setObjectName(QStringLiteral("numberLineRotation"));
    turn->setRange(-360.0, 360.0);
    turn->setDecimals(1);
    turn->setSuffix(QString::fromUtf8("°"));
    turn->setValue(double(was.rotation));
    every->setToolTip(tr("How far apart the marks are. They are counted out from the middle: 1, 2, 3…"));
    across->setToolTip(tr("Where its middle is: 0 is on the centre line, negative is stage right"));
    down->setToolTip(tr("Negative is upstage of the curtain line"));
    form->addRow(tr("Length:"), length);
    form->addRow(tr("A mark every:"), every);
    form->addRow(tr("Strip depth:"), deep);
    form->addRow(tr("Stage left of centre:"), across);
    form->addRow(tr("Downstage of curtain line:"), down);
    form->addRow(tr("Rotation:"), turn);
    QDialogButtonBox *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    form->addRow(bb);

    // Live: the line follows its fields. A field left alone changes nothing.
    auto apply = [&]() {
        MonitorProperties::MonitorImage now = was;
        const QString name = nameEdit->text().trimmed();
        if (!name.isEmpty())
            now.name = name;
        now.layerId = layerCb->currentData().toUInt();
        auto value = [&](QDoubleSpinBox *s, float old, double base) {
            const double v = s->value() * frD + base;
            return qAbs(v - double(old)) < 0.0005 ? old : float(v);
        };
        const float mx = was.originX + was.width / 2.0f, my = was.originY + was.height / 2.0f;
        now.width = value(length, was.width, 0.0);
        now.height = value(deep, was.height, 0.0);
        now.spacing = value(every, was.spacing, 0.0);
        now.originX = value(across, mx, cx) - now.width / 2.0f;
        now.originY = value(down, my, curtain) - now.height / 2.0f;
        now.rotation = float(turn->value());
        m_props->setImage(now);
        m_graphicsView->updateImages();
        stageMarksChanged();
    };
    connect(nameEdit, &QLineEdit::textChanged, &dlg, apply);
    connect(layerCb, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, apply);
    for (QDoubleSpinBox *s : { length, every, deep, across, down, turn })
        connect(s, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &dlg, apply);

    holdWhileLocked(&dlg, bb, QStringLiteral("image"), id, was.name,
                    { layerCb, length, every, deep, across, down, turn });
    if (dlg.exec() != QDialog::Accepted)
    {
        m_props->setImage(was);
        m_graphicsView->updateImages();
        stageMarksChanged();
        return false;
    }
    apply();
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();
    return true;
}

void Monitor::buildFirstSteps(QWidget *over)
{
    /* A bar along the top of the plot while the show has nothing on it: the
       first steps as buttons. A child of the viewport with no layout, so it
       takes no room (the plot does not move when it goes) and the clicks
       that miss its buttons reach the plot. */
    m_firstSteps = new FirstSteps(tr("The plot is empty"),
                                  tr("Draw the stage, then the lights on it. What you add lands where you click."),
                                  over, Qt::Horizontal);
    m_firstSteps->setAutoFillBackground(true);
    QPushButton *inv = m_firstSteps->addStep(QStringLiteral("firstStepAddInventory"),
                                             tr("Add Fixtures…"),
                                             tr("Pick a fixture and how many; they land on the plot."));
    connect(inv, &QPushButton::clicked, this, &Monitor::slotAddFixture);
    QPushButton *truss = m_firstSteps->addStep(QStringLiteral("firstStepAddTruss"),
                                               tr("Add Truss…"), tr("A bar to hang fixtures on."));
    connect(truss, &QPushButton::clicked, this, &Monitor::slotAddTruss);
    QPushButton *riser = m_firstSteps->addStep(QStringLiteral("firstStepAddRiser"),
                                               tr("Add Platform/Riser…"), tr("A deck to stand fixtures or people on."));
    connect(riser, &QPushButton::clicked, this, &Monitor::slotAddPlatform);
    m_firstSteps->addTemplateStep(QStringLiteral("firstStepTemplate"));
    m_firstSteps->letClicksThrough();

    struct AlongTop : QObject
    {
        FirstSteps *bar;
        AlongTop(FirstSteps *b, QObject *parent) : QObject(parent), bar(b) {}
        bool eventFilter(QObject *w, QEvent *e) override
        {
            if (e->type() == QEvent::Resize || e->type() == QEvent::Show)
            {
                const int width = static_cast<QWidget *>(w)->width();
                bar->setGeometry(0, 0, width, bar->layout()->totalHeightForWidth(width));
                bar->raise();
            }
            return false;
        }
    };
    over->installEventFilter(new AlongTop(m_firstSteps, m_firstSteps));
}

void Monitor::applyInventoryAuto(int waiting)
{
    /* Fixtures waiting to be placed: the panel opens by itself when the first
       one comes (a × on it stays closed until none wait again), and goes
       when the last is placed. Not saved as the person's choice. */
    if (waiting > 0 && !m_inventoryWaiting && m_inventoryAction != NULL && !m_inventoryAction->isChecked())
    {
        const QSignalBlocker quiet(m_inventoryAction);
        m_inventoryAction->setChecked(true);
        m_inventoryPanel->setVisible(true);
        m_inventoryAutoOpened = true;
    }
    else if (waiting == 0 && m_inventoryAutoOpened && m_inventoryAction != NULL)
    {
        const QSignalBlocker quiet(m_inventoryAction);
        m_inventoryAction->setChecked(false);
        m_inventoryPanel->setVisible(false);
        m_inventoryAutoOpened = false;
    }
    m_inventoryWaiting = waiting > 0;
    refreshFirstSteps();
}

void Monitor::setupFirstSteps()
{
    // The scene says when something was drawn; the check is a few counts.
    if (m_graphicsView->scene() != NULL)
        connect(m_graphicsView->scene(), &QGraphicsScene::changed, this, [this]() { refreshFirstSteps(); });
    connect(m_doc, &Doc::fixtureAdded, this, [this](quint32) { refreshFirstSteps(); });
    connect(m_doc, &Doc::fixtureRemoved, this, [this](quint32) { refreshFirstSteps(); });
    connect(m_doc, &Doc::loaded, this, [this]() { refreshFirstSteps(); });
    /* Hidden until the first idle moment: what is put on the plot while the
       window is being built is not "empty". */
    m_firstSteps->hide();
    QTimer::singleShot(0, this, [this]() { refreshFirstSteps(); });
}

void Monitor::refreshFirstSteps()
{
    if (m_firstSteps == NULL || m_props == NULL)
        return;
    const bool empty = m_doc->fixtures().isEmpty() && m_props->trusses().isEmpty()
                       && m_props->platforms().isEmpty()
                       && (m_graphicsView == NULL || m_graphicsView->fixturesID().isEmpty());
    m_firstSteps->setVisible(empty);
}

void Monitor::slotAddToInventory()
{
    const QList<quint32> made = FixtureCreator::addFromDialog(this, m_doc, true,
                                                              InputOutputMap::invalidUniverse(), NULL);
    if (!made.isEmpty() && m_inventoryPanel != NULL)
    {
        if (m_inventoryAction != NULL)
            m_inventoryAction->setChecked(true);
        m_inventoryPanel->reload();
    }
}

void Monitor::slotFixturesDropped(const QList<quint32> &fixtureIds, QPointF scenePos)
{
    if (m_props->layoutLocked())
    {
        QMessageBox::information(this, tr("Plot locked"),
            tr("Unlock the plot (Edit Plot) before placing fixtures -- a fixture "
               "placed on a locked plot can't be positioned."));
        return;
    }

    // Same placement as Add > Fixture, but at the drop point. Several at once
    // fan out sideways so they don't land in a single stack; the release logic
    // below then mounts each one on whatever truss/riser/tower it landed on.
    RigStep step(m_graphicsView);       // however many, one undo step
    const QPointF base = m_graphicsView->pixelsToRealPosition(scenePos.x(), scenePos.y());
    int n = 0;
    bool asked = false;
    quint32 layer = 0;
    QList<quint32> placed;      // already on the plot: shown, not silently skipped
    QList<quint32> dropped;
    foreach (quint32 fid, fixtureIds)
    {
        Fixture *fx = m_doc->fixture(fid);
        if (fx != NULL && m_graphicsView->fixturesID().contains(fid))
            placed << fid;
        if (fx == NULL || m_graphicsView->fixturesID().contains(fid))
            continue;
        // Asked once, at the first one that lands (Q159-1); Cancel drops none.
        if (!asked)
        {
            asked = true;
            if (!askPlacementLayer(&layer))
            {
                break;
            }
        }
        const QPointF mm(base.x() + n * 400.0, base.y());
        m_graphicsView->addFixture(fid, mm);
        m_props->setFixturePosition(fid, 0, 0, QVector3D(mm.x(), mm.y(), 0));
        m_props->setFixtureFlags(fid, 0, 0, 0);
        m_props->setFixtureLayer(fid, layer);
        Fountain::mountIn(m_doc, m_props, fid, mm.x() / 1000.0, mm.y() / 1000.0);
        m_graphicsView->finishFixtureDrop(fid);
        dropped << fid;
        n++;
    }
    if (n > 0)
        m_doc->setModified();
    schedulePanTurns(dropped);      // placed: a clear moment for each one's pan turn
    if (m_layersPanel) m_layersPanel->reload();
    m_graphicsView->refreshFixtureLabels();
    if (m_inventoryPanel) m_inventoryPanel->reload();
    if (!placed.isEmpty())
    {
        // Selected where they are, and said: a drop never just does nothing.
        if (n == 0)
            m_graphicsView->selectFixtures(placed);
        const Fixture *one = m_doc->fixture(placed.first());
        showNotice(placed.count() == 1 && one != NULL
                   ? tr("%1 is already on the plot (selected): drag it there to move it").arg(one->name())
                   : tr("%1 fixtures are already on the plot%2: drag them there to move them")
                         .arg(placed.count()).arg(n == 0 ? tr(" (selected)") : QString()));
    }
}

void Monitor::slotEditImage(quint32 id)
{
    if (!m_props->hasImage(id))
        return;
    RigEditSession edit(this);
    MonitorProperties::MonitorImage img = m_props->image(id);
    if (img.numberLine)
    {
        if (!editNumberLine(id))
            edit.cancel();
        return;
    }

    const bool isFeet = FeetInchesSpinBox::valuesInFeet();   // the fields' numbers; shown in Settings > Units
    const double toD  = isFeet ? 3.28084 : 1.0;
    const double frD  = isFeet ? (1.0 / 3.28084) : 1.0;

    QDialog dlg(this);
    dlg.setWindowTitle(tr("Image — %1").arg(img.name));
    QFormLayout *form = new QFormLayout(&dlg);

    QLineEdit *nameEdit = new QLineEdit(img.name);
    form->addRow(tr("Name:"), nameEdit);

    QLabel *srcLabel = new QLabel(QFileInfo(img.source).fileName());
    srcLabel->setToolTip(img.source);
    QPushButton *srcBtn = new QPushButton(tr("Change…"));
    QString chosenSource = img.source;
    std::function<void()> applyImage;      // set below, once its fields exist
    connect(srcBtn, &QPushButton::clicked, this, [&]() {
        const QString f = QFileDialog::getOpenFileName(&dlg, tr("Choose Image"),
            QString(), tr("Images (*.png *.jpg *.jpeg *.bmp *.gif *.svg)"));
        if (!f.isEmpty())
        {
            chosenSource = f;
            srcLabel->setText(QFileInfo(f).fileName());
            if (applyImage) applyImage();
        }
    });
    {
        QWidget *row = new QWidget; QHBoxLayout *rl = new QHBoxLayout(row);
        rl->setContentsMargins(0, 0, 0, 0);
        rl->addWidget(srcLabel, 1); rl->addWidget(srcBtn);
        form->addRow(tr("Image:"), row);
    }

    QComboBox *planeCb = new QComboBox;
    planeCb->addItem(tr("Floor (2D Top)"),      int(MonitorProperties::MonitorImage::Floor));
    planeCb->addItem(tr("Front backdrop"),      int(MonitorProperties::MonitorImage::FrontBackdrop));
    planeCb->addItem(tr("Side backdrop"),       int(MonitorProperties::MonitorImage::SideBackdrop));
    planeCb->setCurrentIndex(planeCb->findData(img.plane));
    planeCb->setToolTip(tr("Which view this image belongs to: Floor shows in 2D Top, "
                           "Front/Side show in the matching elevation view."));
    form->addRow(tr("Plane:"), planeCb);

    auto mkSpin = [&](double val, double lo, double hi) {
        QDoubleSpinBox *s = new FeetInchesSpinBox(isFeet);
        s->setRange(lo, hi);
        s->setValue(val * toD); return s;
    };
    QDoubleSpinBox *wSpin = mkSpin(img.width,  0.05, 200);
    QDoubleSpinBox *hSpin = mkSpin(img.height, 0.05, 200);
    QDoubleSpinBox *xSpin = mkSpin(img.originX, -200, 200);
    QDoubleSpinBox *ySpin = mkSpin(img.originY, -200, 200);
    QDoubleSpinBox *zSpin = mkSpin(img.originZ, -50, 50);
    QDoubleSpinBox *rotSpin = new QDoubleSpinBox;
    rotSpin->setRange(-360, 360); rotSpin->setDecimals(1);
    rotSpin->setSuffix(QString::fromUtf8("°"));
    rotSpin->setValue(double(img.rotation));
    rotSpin->setToolTip(tr("Rotate the image clockwise about its centre"));
    form->addRow(tr("Width:"), wSpin);
    form->addRow(tr("Height:"), hSpin);
    form->addRow(tr("Rotation:"), rotSpin);
    form->addRow(tr("X (stage left):"), xSpin);
    form->addRow(tr("Y (downstage):"), ySpin);
    form->addRow(tr("Z (bottom, elevation):"), zSpin);

    QDialogButtonBox *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    form->addRow(bb);

    // Live: the image follows its fields; Cancel puts it back.
    applyImage = [&]() {
        MonitorProperties::MonitorImage now = img;
        now.name    = nameEdit->text().trimmed().isEmpty() ? img.name : nameEdit->text().trimmed();
        now.source  = chosenSource;
        now.plane   = planeCb->currentData().toInt();
        now.width   = float(wSpin->value() * frD);
        now.height  = float(hSpin->value() * frD);
        now.rotation = float(rotSpin->value());
        now.originX = float(xSpin->value() * frD);
        now.originY = float(ySpin->value() * frD);
        now.originZ = float(zSpin->value() * frD);
        m_props->setImage(now);
        m_graphicsView->updateImages();
    };
    connect(nameEdit, &QLineEdit::textChanged, &dlg, [&](const QString &) { applyImage(); });
    connect(planeCb, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, [&](int) { applyImage(); });
    for (QDoubleSpinBox *sp : { wSpin, hSpin, xSpin, ySpin, zSpin, rotSpin })
        connect(sp, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &dlg, [&](double) { applyImage(); });

    holdWhileLocked(&dlg, bb, QStringLiteral("image"), id, img.name,
                    { planeCb, wSpin, hSpin, xSpin, ySpin, zSpin, rotSpin });
    if (dlg.exec() != QDialog::Accepted)
    {
        edit.cancel();
        return;
    }
    applyImage();
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();
    edit.accept();
}

void Monitor::slotAddNoLightZone()
{
    /* Where it starts: just downstage of the stage's front edge, in the
       middle -- the audience's eyes, which is what a first zone is most
       often for; the dialog moves it. */
    RigEditSession edit(this);
    const QVector3D c = m_props->stageCentre();
    const quint32 id = m_props->addNoLightZone(c.x() - 1.0f, m_props->downstageEdgeY() + 1.0f);
    m_graphicsView->updateNoLightZones();
    if (!editNoLightZone(id))
    {
        edit.cancel();                  // refused: the zone it added goes with it
        m_graphicsView->updateNoLightZones();
    }
}

void Monitor::slotRemoveNoLightZone(quint32 zoneId)
{
    if (!m_props->hasNoLightZone(zoneId))
        return;
    RigEditSession edit(this);
    m_props->removeNoLightZone(zoneId);
    m_graphicsView->updateNoLightZones();
    m_doc->setModified();
}

void Monitor::slotMoveNoLightZone(quint32 zoneId, float dx, float dy, float dz)
{
    if (!m_props->hasNoLightZone(zoneId))
        return;
    RigEditSession edit(this);              // one drag, one undo step
    NoLightZone z = m_props->noLightZone(zoneId);
    z.x += dx;
    z.y += dy;
    z.floorZ += dz;
    m_props->setNoLightZone(z);
    m_graphicsView->updateNoLightZones();
    m_doc->setModified();
}

void Monitor::slotEditNoLightZone(quint32 zoneId)
{
    if (!m_props->hasNoLightZone(zoneId))
        return;
    RigEditSession edit(this);
    if (!editNoLightZone(zoneId))
        edit.cancel();
}

void Monitor::houseAreasChanged()
{
    /* A deck standing in the house stands on its floor, and the lights on
       it with it. */
    m_graphicsView->updateHouseAreas();
    m_graphicsView->updatePlatforms();
    m_graphicsView->refreshRiserFixtures();
}

void Monitor::slotAddHouseArea()
{
    /* Where it starts: across the stage's width, from the stage's front edge
       downstage -- the house in front of the stage. The dialog says which
       kind it is and moves it. */
    RigEditSession edit(this);
    const float width = qMax(4.0f, m_props->gridSize().x() * m_props->gridUnitMetres());
    const QVector3D c = m_props->stageCentre();
    const quint32 id = m_props->addHouseArea(HouseArea::Flat, c.x() - width / 2.0f, m_props->downstageEdgeY());
    HouseArea a = m_props->houseArea(id);
    a.width = width;
    a.depth = 8.0f;
    m_props->setHouseArea(a);
    m_graphicsView->updateHouseAreas();
    if (!editHouseArea(id))
    {
        edit.cancel();                  // refused: the area it added goes with it
        houseAreasChanged();
    }
}

void Monitor::slotRemoveHouseArea(quint32 areaId)
{
    if (!m_props->hasHouseArea(areaId))
        return;
    RigEditSession edit(this);
    m_props->removeHouseArea(areaId);
    houseAreasChanged();
    m_doc->setModified();
}

void Monitor::slotMoveHouseArea(quint32 areaId, float dx, float dy, float dz)
{
    if (!m_props->hasHouseArea(areaId))
        return;
    RigEditSession edit(this);              // one drag, one undo step
    HouseArea a = m_props->houseArea(areaId);
    a.x += dx;
    a.y += dy;
    a.height += dz;                         // a rake keeps its slope
    a.backHeight += dz;
    m_props->setHouseArea(a);
    houseAreasChanged();
    m_doc->setModified();
}

void Monitor::slotEditHouseArea(quint32 areaId)
{
    if (!m_props->hasHouseArea(areaId))
        return;
    RigEditSession edit(this);
    if (!editHouseArea(areaId))
        edit.cancel();
}

bool Monitor::editHouseArea(quint32 areaId)
{
    HouseArea a = m_props->houseArea(areaId);
    const bool isFeet = FeetInchesSpinBox::valuesInFeet();   // the fields' numbers; shown in Settings > Units
    const double toDisp   = isFeet ? 3.28084 : 1.0;
    const double fromDisp = isFeet ? (1.0 / 3.28084) : 1.0;

    QDialog dlg(this);
    dlg.setObjectName(QStringLiteral("houseAreaDialog"));
    dlg.setWindowTitle(tr("House Floor — %1").arg(a.name));
    QFormLayout *form = new QFormLayout(&dlg);
    QLineEdit *nameEdit = new QLineEdit(a.name, &dlg);
    nameEdit->setObjectName(QStringLiteral("houseName"));
    form->addRow(tr("Name:"), nameEdit);
    QComboBox *kindCb = new QComboBox(&dlg);
    kindCb->setObjectName(QStringLiteral("houseKind"));
    kindCb->addItem(tr("Flat floor — one height"), int(HouseArea::Flat));
    kindCb->addItem(tr("Raked floor — rising toward the back"), int(HouseArea::Rake));
    kindCb->addItem(tr("Pit — an orchestra pit"), int(HouseArea::Pit));
    kindCb->setCurrentIndex(qMax(0, kindCb->findData(a.kind)));
    form->addRow(tr("Kind:"), kindCb);
    auto mk = [&](const QString &obj, double v, double lo, double hi) {
        QDoubleSpinBox *s = new FeetInchesSpinBox(isFeet, &dlg);
        s->setObjectName(obj);
        s->setRange(lo * toDisp, hi * toDisp);
        s->setValue(v * toDisp);
        return s;
    };
    const double range = isFeet ? 164.0 : 50.0;
    QDoubleSpinBox *xs = mk(QStringLiteral("houseX"), double(a.x), -range, range);
    QDoubleSpinBox *ys = mk(QStringLiteral("houseY"), double(a.y), -range, range);
    QDoubleSpinBox *ws = mk(QStringLiteral("houseWidth"), double(a.width), 0.1, range);
    QDoubleSpinBox *ds = mk(QStringLiteral("houseDepth"), double(a.depth), 0.1, range);
    QDoubleSpinBox *hs = mk(QStringLiteral("houseHeight"), double(a.height), -20.0, 20.0);
    QDoubleSpinBox *bs = mk(QStringLiteral("houseBackHeight"), double(a.backHeight), -20.0, 20.0);
    form->addRow(tr("X (stage right edge):"), xs);
    form->addRow(tr("Y (edge nearest the stage):"), ys);
    form->addRow(tr("Width (across):"), ws);
    form->addRow(tr("Depth (away from the stage):"), ds);
    QLabel *hLabel = new QLabel(&dlg);
    form->addRow(hLabel, hs);
    QLabel *bLabel = new QLabel(tr("Floor height at the back:"), &dlg);
    form->addRow(bLabel, bs);
    auto kindChanged = [&]() {
        const bool rake = kindCb->currentData().toInt() == HouseArea::Rake;
        hLabel->setText(rake ? tr("Floor height at the front (nearest the stage):") : tr("Floor height:"));
        bLabel->setVisible(rake);
        bs->setVisible(rake);
    };
    kindChanged();
    connect(kindCb, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, kindChanged);
    QLabel *hint = new QLabel(tr("Heights are measured from the stage deck, which is 0, the way trims are "
                                 "measured. A floor below the deck is negative. Lights, people and risers "
                                 "in the house stand on this floor, and beams stop on it."), &dlg);
    hint->setWordWrap(true);
    form->addRow(hint);
    QDialogButtonBox *btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    form->addRow(btns);
    connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    if (dlg.exec() != QDialog::Accepted)
        return false;
    const int oldKind = a.kind;
    a.kind = kindCb->currentData().toInt();
    const QString typed = nameEdit->text().trimmed();
    if (!typed.isEmpty())
        a.name = typed;
    // A name it was given by its old kind follows the new kind.
    if (a.kind != oldKind && a.name == HouseArea::defaultName(oldKind))
        a.name = HouseArea::defaultName(a.kind);
    a.x = float(xs->value() * fromDisp);
    a.y = float(ys->value() * fromDisp);
    a.width = float(ws->value() * fromDisp);
    a.depth = float(ds->value() * fromDisp);
    a.height = float(hs->value() * fromDisp);
    a.backHeight = a.kind == HouseArea::Rake ? float(bs->value() * fromDisp) : a.height;
    m_props->setHouseArea(a);
    houseAreasChanged();
    m_doc->setModified();
    return true;
}

bool Monitor::editNoLightZone(quint32 zoneId)
{
    NoLightZone z = m_props->noLightZone(zoneId);
    const bool isFeet = FeetInchesSpinBox::valuesInFeet();   // the fields' numbers; shown in Settings > Units
    const double toDisp   = isFeet ? 3.28084 : 1.0;
    const double fromDisp = isFeet ? (1.0 / 3.28084) : 1.0;

    QDialog dlg(this);
    dlg.setObjectName(QStringLiteral("noLightZoneDialog"));
    dlg.setWindowTitle(tr("No-light Zone — %1").arg(z.name));
    QFormLayout *form = new QFormLayout(&dlg);
    QLineEdit *nameEdit = new QLineEdit(z.name, &dlg);
    nameEdit->setObjectName(QStringLiteral("zoneName"));
    form->addRow(tr("Name:"), nameEdit);
    QComboBox *kindCb = new QComboBox(&dlg);
    kindCb->setObjectName(QStringLiteral("zoneKind"));
    kindCb->addItem(tr("No light — every lit beam"), int(NoLightZone::NoLight));
    kindCb->addItem(tr("No beams — directional beams and lasers"), int(NoLightZone::NoBeams));
    kindCb->addItem(tr("No lasers — lasers and star projectors"), int(NoLightZone::NoLasers));
    kindCb->setCurrentIndex(qMax(0, kindCb->findData(z.kind)));
    form->addRow(tr("Keeps out:"), kindCb);
    auto mk = [&](const QString &obj, double v, double lo, double hi) {
        QDoubleSpinBox *s = new FeetInchesSpinBox(isFeet, &dlg);
        s->setObjectName(obj);
        s->setRange(lo * toDisp, hi * toDisp);
        s->setValue(v * toDisp);
        return s;
    };
    const double range = isFeet ? 164.0 : 50.0;
    QDoubleSpinBox *xs = mk(QStringLiteral("zoneX"), double(z.x), -range, range);
    QDoubleSpinBox *ys = mk(QStringLiteral("zoneY"), double(z.y), -range, range);
    QDoubleSpinBox *ws = mk(QStringLiteral("zoneWidth"), double(z.width), 0.1, range);
    QDoubleSpinBox *ds = mk(QStringLiteral("zoneDepth"), double(z.depth), 0.1, range);
    QDoubleSpinBox *fs = mk(QStringLiteral("zoneFloor"), double(z.floorZ), -20.0, 50.0);
    QDoubleSpinBox *hs = mk(QStringLiteral("zoneHeight"), double(z.height), 0.1, 50.0);
    form->addRow(tr("X (stage left edge):"), xs);
    form->addRow(tr("Y (upstage edge):"), ys);
    form->addRow(tr("Width (across):"), ws);
    form->addRow(tr("Depth (downstage):"), ds);
    form->addRow(tr("Bottom (a pit is below 0):"), fs);
    form->addRow(tr("Height above the bottom:"), hs);
    QLabel *hint = new QLabel(tr("A beam stops at the stage deck, so a pit's zone has to reach up to it "
                                 "(unless the pit is drawn as a house floor: then a beam goes down into it). "
                                 "Show Review checks every cue for lit beams crossing it."), &dlg);
    hint->setWordWrap(true);
    form->addRow(hint);
    QDialogButtonBox *btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    form->addRow(btns);
    connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    if (dlg.exec() != QDialog::Accepted)
        return false;
    z.name = nameEdit->text().trimmed().isEmpty() ? z.name : nameEdit->text().trimmed();
    z.kind = kindCb->currentData().toInt();
    z.x = float(xs->value() * fromDisp);
    z.y = float(ys->value() * fromDisp);
    z.width = float(ws->value() * fromDisp);
    z.depth = float(ds->value() * fromDisp);
    z.floorZ = float(fs->value() * fromDisp);
    z.height = float(hs->value() * fromDisp);
    m_props->setNoLightZone(z);
    m_graphicsView->updateNoLightZones();
    m_doc->setModified();
    return true;
}

void Monitor::slotAddNetworkNode()
{
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Add Network Node"));
    QFormLayout *form = new QFormLayout(&dlg);

    /* From a model: the gear's transport and ports filled in (the user's
       own models first, then the built-in list), or Custom to set it up by
       hand as before. */
    const QList<NetworkGearModel> gear = NetworkGearCatalog::all();
    QComboBox *modelCb = new QComboBox(&dlg);
    modelCb->setObjectName("networkGearModel");
    modelCb->addItem(tr("Custom — set up by hand"), -1);
    for (int i = 0; i < gear.size(); ++i)
    {
        const NetworkGearModel &m = gear.at(i);
        modelCb->addItem(tr("%1 — %2 %3, %4").arg(m.displayName())
                             .arg(m.ports)
                             .arg(m.transport == NetworkNode::WirelessDMX
                                      ? (m.ports == 1 ? tr("universe") : tr("universes"))
                                      : (m.ports == 1 ? tr("port") : tr("ports")))
                             .arg(NetworkNode::transportName(m.transport))
                             + (m.builtIn ? QString() : tr("  (yours)")),
                         i);
    }
    modelCb->setToolTip(tr("Your own models live in %1 as JSON files; "
                           "Save as Gear Model… on a node's menu adds one.")
                        .arg(NetworkGearCatalog::userDirectory().absolutePath()));
    form->addRow(tr("Model:"), modelCb);

    QLineEdit *nameEdit = new QLineEdit(&dlg);
    nameEdit->setPlaceholderText(tr("e.g. SR ArtNet Node"));
    form->addRow(tr("Name:"), nameEdit);

    QComboBox *transportCb = new QComboBox(&dlg);
    transportCb->setObjectName("networkTransport");
    transportCb->addItem(tr("ArtNet"), int(NetworkNode::ArtNet));
    transportCb->addItem(tr("sACN"), int(NetworkNode::sACN));
    transportCb->addItem(tr("Interface"), int(NetworkNode::Interface));
    transportCb->addItem(tr("Wireless DMX"), int(NetworkNode::WirelessDMX));
    form->addRow(tr("Transport:"), transportCb);

    auto modelChosen = [&gear, modelCb, nameEdit, transportCb]() {
        const int gi = modelCb->currentData().toInt();
        const bool custom = gi < 0 || gi >= gear.size();
        transportCb->setEnabled(custom);
        if (custom)
        {
            nameEdit->setPlaceholderText(tr("e.g. SR ArtNet Node"));
            return;
        }
        transportCb->setCurrentIndex(transportCb->findData(gear.at(gi).transport));
        nameEdit->setPlaceholderText(gear.at(gi).model);
    };
    connect(modelCb, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, modelChosen);

    // Pre-fill position from the right-click point, like Add Truss/Add Image.
    QPointF pendMm = m_pendingAddScenePos.isNull()
                     ? QPointF(0, 0)
                     : m_graphicsView->pixelsToRealPosition(
                           m_pendingAddScenePos.x(), m_pendingAddScenePos.y());
    m_pendingAddScenePos = QPointF();

    const bool isFeet = FeetInchesSpinBox::valuesInFeet();   // the fields' numbers; shown in Settings > Units
    const double toDisp   = isFeet ? 3.28084 : 1.0;
    const double fromDisp = isFeet ? (1.0 / 3.28084) : 1.0;
    const double posRange = isFeet ? 164.0 : 50.0;

    QDoubleSpinBox *xSpin = new FeetInchesSpinBox(isFeet, &dlg);
    xSpin->setRange(-posRange, posRange);
    xSpin->setValue(pendMm.x() / 1000.0 * toDisp);
    form->addRow(tr("X (stage left):"), xSpin);

    QDoubleSpinBox *ySpin = new FeetInchesSpinBox(isFeet, &dlg);
    ySpin->setRange(-posRange, posRange);
    ySpin->setValue(pendMm.y() / 1000.0 * toDisp);
    form->addRow(tr("Y (downstage):"), ySpin);

    QDialogButtonBox *btns = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    form->addRow(btns);
    connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    if (dlg.exec() != QDialog::Accepted)
        return;
    quint32 layer = 0;
    if (!askPlacementLayer(&layer))
    {
        return;
    }

    RigStep step(m_graphicsView);       // it and its editor: one undo step
    NetworkTopology *nt = m_doc->networkTopology();
    NetworkNode node;
    const int gi = modelCb->currentData().toInt();
    if (gi >= 0 && gi < gear.size())
    {
        // Named as typed, else after the model -- numbered when there are two.
        QString name = nameEdit->text().trimmed();
        if (name.isEmpty())
        {
            name = gear.at(gi).model;
            int n = 1;
            for (const NetworkNode &other : nt->nodes())
                if (other.name == name || other.name.startsWith(name + " #"))
                    ++n;
            if (n > 1)
                name = QString("%1 #%2").arg(gear.at(gi).model).arg(n);
        }
        node = NetworkGearCatalog::makeNode(gear.at(gi), name);
    }
    else
    {
        node.name = nameEdit->text().trimmed().isEmpty()
                    ? tr("Node %1").arg(nt->nodes().size() + 1) : nameEdit->text().trimmed();
        node.transport = transportCb->currentData().toInt();
    }
    node.placed = true;
    node.posX = xSpin->value() * fromDisp;
    node.posY = ySpin->value() * fromDisp;
    node.layerId = layer;   // land on the selected layer
    nt->nodes().append(node);

    m_graphicsView->updateNetworkNodes();
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();

    // Straight on to its ports: giving a hand-built node some, or a model's
    // their universes.
    slotEditNetworkNode(quint32(nt->nodes().size() - 1));
    // A wireless transmitter's receivers go where its fixtures are (or beside
    // it), even if the ports were left for later.
    m_graphicsView->placeWirelessReceivers();
}

void Monitor::slotEditNetworkNode(quint32 nodeIndex)
{
    /* Like every rig dialog: the plot follows the edits as they're made,
       Cancel puts the network back, OK is one undo step. */
    RigEditSession edit(this);
    NetworkTopologyDialog dlg(m_doc, int(nodeIndex), this);
    connect(&dlg, &NetworkTopologyDialog::changed, this, [this]() {
        m_graphicsView->updateNetworkNodes();
    });
    if (dlg.exec() != QDialog::Accepted)
    {
        edit.cancel();
        m_graphicsView->updateNetworkNodes();
        return;
    }
    // Nodes are keyed to map items by index and the dialog may have added,
    // removed or reordered them, so rebuild everything from the settled list.
    m_graphicsView->updateNetworkNodes();
    /* "If I add a wDMX transmitter .. shouldn't there be a wDMX receiver
       somewhere for the fixtures?" Every wireless port has one; it just had
       no place until someone typed it in. Now it is put near the fixtures
       on its universe, and can be dragged from there. */
    m_graphicsView->placeWirelessReceivers();
    if (m_layersPanel) m_layersPanel->reload();
}

void Monitor::slotNetworkReport()
{
    NetworkReportDialog dlg(m_doc, this);
    dlg.exec();
}

void Monitor::slotPlotPdf()
{
    PlotSheet::Context ctx;
    ctx.view = m_graphicsView;
    ctx.ownerColours = m_mapView == ViewOwner;
    if (m_overviewView != NULL)
    {
        ctx.camera = m_overviewView->camera();
        ctx.haveCamera = true;
    }
    PlotPrintDialog dlg(m_doc, ctx, this);
    dlg.exec();
}

void Monitor::slotNetworkNodeRemoveRequested(quint32 nodeIndex)
{
    NetworkTopology *nt = m_doc->networkTopology();
    if (int(nodeIndex) >= nt->nodes().size())
        return;
    if (QMessageBox::question(this, tr("Delete Network Node"),
            tr("Delete network node '%1'?").arg(nt->nodes().at(int(nodeIndex)).name),
            QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
        return;
    RigStep step(m_graphicsView);
    // Index-based, like PowerDistribution's sources() -- safe because every
    // mutation here is immediately followed by a full rebuild (updateNetworkNodes()),
    // so no later index reference outlives this removal.
    nt->nodes().removeAt(int(nodeIndex));
    m_graphicsView->updateNetworkNodes();
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();
}

void Monitor::slotImageRemoveRequested(quint32 id)
{
    if (!m_props->hasImage(id))
        return;
    const MonitorProperties::MonitorImage img = m_props->image(id);
    if (QMessageBox::question(this, img.numberLine ? tr("Remove Number Line") : tr("Remove Image"),
            (img.numberLine ? tr("Remove number line '%1'?") : tr("Remove image '%1'?")).arg(img.name),
            QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
        return;
    RigStep step(m_graphicsView);
    m_props->removeImage(id);
    m_graphicsView->updateImages();
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();
}

void Monitor::slotPlatformDoubleClicked(quint32 pid)
{
    slotEditPlatform(pid);
}

void Monitor::slotTargetDoubleClicked(quint32 tid)
{
    slotEditTarget(tid);
}

void Monitor::slotAddTarget()
{
    addTarget(false, true);
}

QString Monitor::newHereLabel() const
{
    if (m_graphicsView == nullptr || m_props == nullptr || m_doc->mode() != Doc::Design
        || m_props->layoutLocked() || m_props->layer(m_props->activeLayerId()).locked)
        return QString();
    return tr("New Target Position");
}

quint32 Monitor::newHere()
{
    if (newHereLabel().isEmpty())
        return StageTarget::invalidId();
    /* Where the pointer is on the plot, else the middle of the view. */
    QWidget *vp = m_graphicsView->viewport();
    const QPoint local = vp->mapFromGlobal(QCursor::pos());
    m_pendingAddScenePos = m_graphicsView->mapToScene(vp->rect().contains(local) ? local : vp->rect().center());
    const quint32 tid = addTarget(false, false);
    m_pendingAddScenePos = QPointF();
    if (tid == StageTarget::invalidId())
        return tid;
    // Selected, and its name open in Plot layers (as F2 does).
    m_graphicsView->selectMapItem(QStringLiteral("target"), tid);
    renameSelected();
    return tid;
}

void Monitor::slotAddTargetLine()
{
    addTarget(true);
}

quint32 Monitor::addTarget(bool line, bool edit)
{
    quint32 layer = 0;
    if (!askPlacementLayer(&layer))
    {
        return StageTarget::invalidId();
    }
    /* The target, what its editor made of it and its Aim palette: one step of
       their own (the rig's picture has no palettes), not the editor's too. */
    const QByteArray before = rigSnapshot();
    m_graphicsView->openRigStep();
    auto closeStep = qScopeGuard([this]() { m_graphicsView->closeRigStep(QByteArray()); });
    quint32 madePalette = QLCPalette::invalidId();
    StageTarget *t = m_props->addStageTarget();
    if (line)
    {
        t->makeLine();
        int n = 0;
        foreach (StageTarget *other, m_props->stageTargets())
            if (other != nullptr && other->isLine())
                n++;
        t->setName(tr("Line %1").arg(n));
    }
    else
    {
        t->setName(tr("Target %1").arg(t->id() + 1));
    }

    QPointF mm = m_graphicsView->pixelsToRealPosition(
        m_pendingAddScenePos.x(), m_pendingAddScenePos.y());
    t->setX(float(mm.x() / 1000.0));
    t->setY(float(mm.y() / 1000.0));
    // Sit on whatever solid platform it was dropped over, not at deck level --
    // same rule a drag follows, so placing and moving agree.
    t->setZ(m_graphicsView->floorHeightAt(t->x(), t->y()));
    t->setLayerId(layer);   // land on the selected layer
    m_props->notifyStageTargetsChanged();   // addStageTarget() told the lists before the name was set

    m_graphicsView->updateTargets();
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();

    // Open the edit dialog; if confirmed, auto-create a linked PanTilt palette.
    quint32 tid = t->id();
    if (edit)
    {
        m_addingItem = qMakePair(QStringLiteral("target"), tid);
        slotEditTarget(tid);
        m_addingItem = QPair<QString, quint32>();
    }

    // slotEditTarget returns after the dialog. Re-fetch in case cancelled/renamed.
    StageTarget *updated = m_props->stageTarget(tid);
    if (!updated)
        return StageTarget::invalidId();   // user may have removed it (shouldn't happen, but guard anyway)

    /* Auto-create an AIM palette linked to this target, unless one already
       exists. It was creating a PanTilt palette, which is the wrong thing in
       two ways: a PanTilt palette carries fixed pan/tilt values, so it does
       not follow the target when the target moves, and nothing that looks for
       "what aims at this target" -- the canvas glow, the light-path lines --
       recognises it. An Aim palette resolves per fixture from the rig geometry,
       which is the whole reason StageTarget exists. */
    bool alreadyLinked = false;
    foreach (QLCPalette *p, m_doc->palettes())
    {
        if (p && p->stageTargetId() == tid && p->type() == QLCPalette::Aim)
        { alreadyLinked = true; break; }
    }
    if (!alreadyLinked)
    {
        QLCPalette *pal = new QLCPalette(QLCPalette::Aim);
        pal->setName(updated->name());
        // Aim carries no values of its own: the target IS the value, and each
        // fixture solves its own pan/tilt from where it sits on the rig.
        pal->setStageTargetId(tid);
        if (m_doc->addPalette(pal))
            madePalette = pal->id();
        m_doc->setModified();
    }
    closeStep.dismiss();
    m_graphicsView->closeRigStep(QByteArray());
    struct Added
    {
        QByteArray after, palette;
    };
    QSharedPointer<Added> added(new Added);
    pushUndoCallback([this, before, madePalette, added]() {
        added->after = rigSnapshot();
        added->palette.clear();
        /* Its Aim palette goes with it, unless a scene or a cue took it up
           since: then only the target goes, and doing it again gives the
           palette its target back. */
        QLCPalette *pal = m_doc->palette(madePalette);
        if (pal != nullptr && m_doc->programmer()->paletteUsage(madePalette).isEmpty())
        {
            QXmlStreamWriter w(&added->palette);
            pal->saveXML(&w);
            m_doc->deletePalette(madePalette);
        }
        restoreRig(before);
    }, [this, madePalette, added]() {
        restoreRig(added->after);
        QXmlStreamReader r(added->palette);
        if (added->palette.isEmpty() || !r.readNextStartElement())
            return;
        QLCPalette *pal = new QLCPalette(QLCPalette::Aim);
        if (!pal->loadXML(r) || !m_doc->addPalette(pal, madePalette))
            delete pal;
    });
    return tid;
}

void Monitor::slotAddPerson()
{
    quint32 layer = 0;
    if (!askPlacementLayer(&layer))
    {
        return;
    }
    RigStep step(m_graphicsView);       // one undo step
    StageTarget *t = m_props->addStageTarget();
    t->setKind(StageTarget::Kind::Person);
    t->setPersonHeight(StageTarget::defaultPersonHeight());   // drawn this tall, aimed at its chest

    /* Numbered among the people, not among the targets: "Person 1" next to
       "Target 4" is how a choir ends up impossible to read. */
    int n = 0;
    foreach (StageTarget *other, m_props->stageTargets())
        if (other != nullptr && other->kind() == StageTarget::Kind::Person)
            n++;
    t->setName(tr("Person %1").arg(n));

    QPointF mm = m_graphicsView->pixelsToRealPosition(
        m_pendingAddScenePos.x(), m_pendingAddScenePos.y());
    t->setX(float(mm.x() / 1000.0));
    t->setY(float(mm.y() / 1000.0));
    t->setZ(m_graphicsView->floorHeightAt(t->x(), t->y()));   // stand on the deck
    t->setLayerId(layer);
    m_props->notifyStageTargetsChanged();   // addStageTarget() told the lists before the name was set

    m_graphicsView->updateTargets();
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();
}

QList<quint32> Monitor::selectedPlatformIds() const
{
    QList<quint32> ids;
    if (m_graphicsView == nullptr || m_graphicsView->scene() == nullptr)
        return ids;
    foreach (QGraphicsItem *gi, m_graphicsView->scene()->selectedItems())
        if (auto *pi = dynamic_cast<PlatformItem *>(gi))
            if (!ids.contains(pi->platformId()) && m_props->platform(pi->platformId()) != nullptr)
                ids << pi->platformId();
    return ids;
}

void Monitor::slotFillWithPeople(const QList<quint32> &platformIds)
{
    const QList<quint32> ids = platformIds.isEmpty() ? selectedPlatformIds() : platformIds;
    if (ids.isEmpty())
    {
        showNotice(tr("Select the risers to fill with people first"));
        return;
    }
    PerformersDialog dlg(m_props, ids, this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    fillWithPeople(ids, dlg.options());
}

PerformerFill::Result Monitor::fillWithPeople(const QList<quint32> &platformIds,
                                              const PerformerFill::Options &options)
{
    RigEditSession edit(this);
    /* One an aim palette points at stays: a refill must not quietly take
       the soloist out from under a scene. */
    auto inUse = [this](quint32 tid) {
        foreach (QLCPalette *pal, m_doc->palettes())
            if (pal != nullptr && pal->stageTargetId() == tid)
                return true;
        return false;
    };
    const PerformerFill::Result res = PerformerFill::fill(m_props, platformIds, options, inUse);
    m_graphicsView->updateTargets();
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();
    showNotice(tr("%n person(s) on the risers, in the Performers layer", "", res.people));
    return res;
}

void Monitor::slotAddPerformerLine()
{
    PerformersDialog dlg(m_props, QList<quint32>(), this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    QPointF mm = m_graphicsView->pixelsToRealPosition(m_pendingAddScenePos.x(), m_pendingAddScenePos.y());
    addPerformerLine(QPointF(mm.x() / 1000.0, mm.y() / 1000.0), dlg.lineCount(), dlg.options());
}

StageTarget *Monitor::addPerformerLine(const QPointF &centre, int count,
                                       const PerformerFill::Options &options)
{
    RigEditSession edit(this);
    /* Like a target line: straight across the stage, here 0.6 m a person
       (4 m at the least), centred where asked. Its ends drag like any
       line's. */
    const float half = qMax(2.0f, 0.6f * float(qMax(1, count - 1)) / 2.0f);
    const QVector3D c(float(centre.x()), float(centre.y()), 0.0f);
    const quint32 layer = PerformerFill::ensureLayer(m_props);
    StageTarget *t = PerformerFill::addLine(m_props, c - QVector3D(half, 0.0f, 0.0f),
                                            c + QVector3D(half, 0.0f, 0.0f), count, options, layer);
    if (t == nullptr)
        return nullptr;
    int n = 0;
    foreach (StageTarget *other, m_props->stageTargets())
        if (other != nullptr && other->isPerformerLine())
            n++;
    const QString base = options.setName.trimmed().isEmpty() ? tr("Performers") : options.setName.trimmed();
    t->setName(n > 1 ? tr("%1 %2").arg(base).arg(n) : base);
    m_props->notifyStageTargetsChanged();
    m_graphicsView->updateTargets();
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();
    return t;
}

void Monitor::slotEditTarget(quint32 tid)
{
    StageTarget *t = m_props->stageTarget(tid);
    if (!t) return;
    RigEditSession edit(this);
    // The fields move its home as they are typed; where cues moved it stays.
    const QVector3D homeWas = t->position();
    const QHash<quint32, StageTarget::Blocked> movesWere = t->allBlocked();

    QDialog dlg(this);
    dlg.setWindowTitle(tr("Edit Target — %1").arg(t->name()));
    dlg.setMinimumWidth(320);

    QVBoxLayout *vl   = new QVBoxLayout(&dlg);
    quint32 moveInSet = UINT_MAX;       // a set picked by the blocking note: the plot goes there
    vl->addWidget(targetBlockingNote(tid, &dlg, &moveInSet));
    QFormLayout *form = new QFormLayout;

    QLineEdit *nameEdit = new QLineEdit(t->name(), &dlg);
    form->addRow(tr("Name:"), nameEdit);

    const bool isFeet_t = FeetInchesSpinBox::valuesInFeet();   // the fields' numbers; shown in Settings > Units
    const double toDisp_t   = isFeet_t ? 3.28084 : 1.0;
    const double fromDisp_t = isFeet_t ? (1.0 / 3.28084) : 1.0;
    const double posRange_t = isFeet_t ? 164.0 : 50.0;   // ~50m in feet

    QDoubleSpinBox *xSpin = new FeetInchesSpinBox(isFeet_t, &dlg);
    xSpin->setRange(-posRange_t, posRange_t);
    xSpin->setValue(double(t->x()) * toDisp_t);
    form->addRow(tr("X (stage left):"), xSpin);

    QDoubleSpinBox *ySpin = new FeetInchesSpinBox(isFeet_t, &dlg);
    ySpin->setRange(-posRange_t, posRange_t);
    ySpin->setValue(double(t->y()) * toDisp_t);
    form->addRow(tr("Y (downstage):"), ySpin);

    QDoubleSpinBox *zSpin = new FeetInchesSpinBox(isFeet_t, &dlg);
    zSpin->setRange(double(m_props->lowestGround()) * toDisp_t, isFeet_t ? 65.6 : 20.0);
    zSpin->setValue(double(t->z()) * toDisp_t);
    zSpin->setToolTip(tr("ABSOLUTE aim height above the stage deck for this "
                         "target (used by Pan/Tilt aim palettes). 0 = the deck; "
                         "below it (negative) only over a lower house floor."));
    form->addRow(tr("Z (height):"), zSpin);

    // Follow-spot subject/user height — when a follow spot drives a fixture it
    // aims at this height above the platform the subject stands on, OVERRIDING
    // the target Z so the beam tracks the body across risers. Per-workspace.
    QDoubleSpinBox *subjSpin = new FeetInchesSpinBox(isFeet_t, &dlg);
    subjSpin->setRange(0, isFeet_t ? 32.8 : 10.0);
    subjSpin->setValue(double(m_props->aimSubjectHeight()) * toDisp_t);
    subjSpin->setToolTip(tr("Where a follow spot aims above the platform/deck -- a "
                            "chest, not how tall anyone is (overrides the target Z "
                            "when a follow spot drives the fixture). ~%1 hits the "
                            "chest. A Person is aimed at 80% of its own Height "
                            "instead.").arg(MonitorProperties::formatStageDistance(1.4f)));
    form->addRow(tr("Follow-spot aim height (chest):"), subjSpin);
    subjSpin->setObjectName(QStringLiteral("targetFollowHeight"));
    // Only once the show has a follow spot (Q293); the value is kept either way.
    form->setRowVisible(subjSpin, m_doc->programmer() != nullptr
                                  && m_doc->programmer()->showHasFollowSpot());

    /* WHAT this target is. A kind changes where light is aimed and what is
       drawn at the point -- a drum kit is not a vocalist, and neither is a
       mark on the deck. */
    QComboBox *kindCombo = new QComboBox(&dlg);
    kindCombo->addItem(tr("None — a mark on the deck"),
                       int(StageTarget::Kind::None));
    kindCombo->addItem(tr("Person"),        int(StageTarget::Kind::Person));
    kindCombo->addItem(tr("Drum kit"),      int(StageTarget::Kind::DrumKit));
    kindCombo->addItem(tr("Keyboard"),      int(StageTarget::Kind::Keyboard));
    kindCombo->addItem(tr("Grand piano"),   int(StageTarget::Kind::GrandPiano));
    kindCombo->addItem(tr("Upright piano"), int(StageTarget::Kind::UprightPiano));
    kindCombo->addItem(tr("Equipment rack"), int(StageTarget::Kind::Rack));
    kindCombo->addItem(tr("Speaker (on wheels)"), int(StageTarget::Kind::Speaker));
    kindCombo->addItem(tr("Staff (a person can hold it)"), int(StageTarget::Kind::Staff));
    kindCombo->addItem(tr("Candle (a person can hold it)"), int(StageTarget::Kind::Candle));
    kindCombo->addItem(tr("Bound to a structure"),
                       int(StageTarget::Kind::Structure));
    kindCombo->addItem(tr("Area"),          int(StageTarget::Kind::Area));
    kindCombo->addItem(tr("Line — lights spread along it"),
                       int(StageTarget::Kind::Line));
    kindCombo->setCurrentIndex(kindCombo->findData(int(t->kind())));
    kindCombo->setToolTip(tr("What is standing here. Decides the height light "
                             "is aimed at and what is drawn in the rig view."));
    form->addRow(tr("Subject:"), kindCombo);

    /* How tall a Person is: drawn this tall, and aimed at the chest (80% of
       it). */
    QDoubleSpinBox *personSpin = new FeetInchesSpinBox(isFeet_t, &dlg);
    personSpin->setObjectName(QStringLiteral("personHeight"));
    personSpin->setRange(0.5 * toDisp_t, 3.0 * toDisp_t);
    // A staff's Height is its length (a candle's is fixed).
    personSpin->setValue(double(t->kind() == StageTarget::Kind::Staff ? t->propLength()
                                                                      : t->effectivePersonHeight()) * toDisp_t);
    personSpin->setToolTip(tr("How tall this person is. They are drawn this tall, and "
                              "light is aimed at their chest -- 80% of it."));
    form->addRow(tr("Height:"), personSpin);

    /* Whose microphone: what Voices goes by (LIVE_INPUTS.md). Only once the
       show has live inputs, or this one has a mic. */
    QStringList chosenMics = t->mics();
    QPushButton *micsBtn = new QPushButton(LiveInputsPanel::micsText(chosenMics), &dlg);
    micsBtn->setObjectName(QStringLiteral("targetMics"));
    micsBtn->setToolTip(tr("Their microphone, from the show's live inputs (Connections ▸ Show control & sync ▸ "
                           "Live inputs). Voices lights them when they sing. One person can have more than one."));
    QMenu *micsMenu = new QMenu(micsBtn);
    micsBtn->setMenu(micsMenu);
    connect(micsMenu, &QMenu::aboutToShow, &dlg, [&, micsMenu, micsBtn]() {
        micsMenu->clear();
        LiveInputsPanel::fillMicsMenu(micsMenu, m_doc, chosenMics, [&, micsBtn](const QStringList &mics) {
            chosenMics = mics.mid(0, StageTarget::mostMics());
            micsBtn->setText(LiveInputsPanel::micsText(chosenMics));
        });
    });
    form->addRow(tr("Mic:"), micsBtn);
    form->setRowVisible(micsBtn, !m_doc->liveInputs()->isEmpty() || !chosenMics.isEmpty());

    /* What it FOLLOWS. A bound target takes its position from the structure
       every time it is read, so moving or restacking the step takes the target
       with it -- which is what actually happens between load-ins. */
    QComboBox *boundCombo = new QComboBox(&dlg);
    boundCombo->addItem(tr("(not bound)"), QString());
    foreach (StagePlatform *pl, m_props->platforms())
        if (pl != nullptr)
            boundCombo->addItem(tr("Platform — %1").arg(pl->name()),
                                QString("platform:%1").arg(pl->id()));
    foreach (Truss *tr_ , m_props->trusses())
        if (tr_ != nullptr)
            boundCombo->addItem(tr("Truss — %1").arg(tr_->name()),
                                QString("truss:%1").arg(tr_->id()));
    foreach (Tower *tw, m_props->towers())
        if (tw != nullptr)
            boundCombo->addItem(tr("Tower — %1").arg(tw->name()),
                                QString("tower:%1").arg(tw->id()));
    /* A light in the floor (an uplight, a step bar): a focus point on the
       measured plot (docs/design/FLOOR_FOLLOW.md). Only those, so the list
       stays short; one already followed stays listed whatever it is. */
    for (Fixture *fx : m_doc->fixtures())
        if (fx != nullptr && (FloorFollow::isFloorLight(m_doc, fx->id())
                              || (t->boundType() == QLatin1String("fixture") && t->boundId() == fx->id())))
            boundCombo->addItem(tr("Light — %1").arg(fx->name()),
                                QString("fixture:%1").arg(fx->id()));
    if (t->isBound())
    {
        const int ix = boundCombo->findData(QString("%1:%2")
                                            .arg(t->boundType()).arg(t->boundId()));
        if (ix >= 0)
            boundCombo->setCurrentIndex(ix);
    }
    form->addRow(tr("Follows:"), boundCombo);

    /* Per-target aim height. One override is what stops the Subject list
       needing a new entry for every one-off. */
    QCheckBox *ovrChk = new QCheckBox(tr("Override aim height"), &dlg);
    ovrChk->setChecked(t->hasAimHeightOverride());
    QDoubleSpinBox *ovrSpin = new FeetInchesSpinBox(isFeet_t, &dlg);
    ovrSpin->setRange(0, isFeet_t ? 32.8 : 10.0);
    ovrSpin->setValue(double(m_props->targetAimHeight(t, true)) * toDisp_t);
    ovrSpin->setEnabled(ovrChk->isChecked());
    connect(ovrChk, &QCheckBox::toggled, ovrSpin, &QWidget::setEnabled);
    ovrSpin->setToolTip(tr("How far above whatever it is standing on to aim. "
                           "Unticked, the Subject decides."));
    QHBoxLayout *ovrRow = new QHBoxLayout;
    ovrRow->addWidget(ovrChk);
    ovrRow->addWidget(ovrSpin);
    form->addRow(tr("Aim height:"), ovrRow);

    /* Footprint. A drum kit is not a point, and neither is an area: this is
       what lets the view show whether a beam actually COVERS the thing. */
    QDoubleSpinBox *wSpin = new FeetInchesSpinBox(isFeet_t, &dlg);
    wSpin->setRange(0, isFeet_t ? 98.0 : 30.0);
    wSpin->setValue(t->footprint().width() * toDisp_t);
    QDoubleSpinBox *dSpin = new FeetInchesSpinBox(isFeet_t, &dlg);
    dSpin->setRange(0, isFeet_t ? 98.0 : 30.0);
    dSpin->setValue(t->footprint().height() * toDisp_t);
    QHBoxLayout *sizeRow = new QHBoxLayout;
    sizeRow->addWidget(wSpin);
    sizeRow->addWidget(new QLabel(tr("x"), &dlg));
    sizeRow->addWidget(dSpin);
    form->addRow(tr("Size (W x D):"), sizeRow);

    /* Only the rows that mean something for the chosen Subject. */
    auto syncRows = [&]() {
        const StageTarget::Kind k =
            StageTarget::Kind(kindCombo->currentData().toInt());
        // A bare mark can stand on a light (a focus point); a structure follows one.
        boundCombo->setEnabled(k == StageTarget::Kind::Structure || k == StageTarget::Kind::None);
        const bool sized = StageTarget::hasFootprintKind(k);
        /* A band instrument has a size of its own: a footprint still empty, or
           still the last instrument's, becomes this one's. */
        if (StageTarget::isBandKind(k))
        {
            const QSizeF now(wSpin->value() * fromDisp_t, dSpin->value() * fromDisp_t);
            bool stock = now.isEmpty();
            for (StageTarget::Kind o : { StageTarget::Kind::Keyboard, StageTarget::Kind::GrandPiano,
                                         StageTarget::Kind::UprightPiano, StageTarget::Kind::Rack,
                                         StageTarget::Kind::Speaker })
                if (o != k && qAbs(now.width() - StageTarget::defaultFootprint(o).width()) < 0.006
                    && qAbs(now.height() - StageTarget::defaultFootprint(o).height()) < 0.006)
                    stock = true;
            if (stock)
            {
                const QSizeF d = StageTarget::defaultFootprint(k);
                QSignalBlocker bw(wSpin), bd(dSpin);
                wSpin->setValue(d.width() * toDisp_t);
                dSpin->setValue(d.height() * toDisp_t);
            }
        }
        wSpin->setEnabled(sized);
        dSpin->setEnabled(sized);
        personSpin->setEnabled(k == StageTarget::Kind::Person || k == StageTarget::Kind::Staff);
        // A line's points carry their own heights.
        ovrChk->setEnabled(k != StageTarget::Kind::Line);
        ovrSpin->setEnabled(k != StageTarget::Kind::Line && ovrChk->isChecked());
        /* Unticked, show what the Subject gives -- which for a Person is the
           chest of its height, or the follow-spot subject height above. */
        if (ovrChk->isChecked() == false)
            ovrSpin->setValue(k != StageTarget::Kind::Person
                              ? double(StageTarget::defaultAimHeight(k)) * toDisp_t
                              : personSpin->value() * double(StageTarget::chestShare()));
    };
    connect(kindCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            &dlg, [&](int) {
        syncRows();
    });
    connect(personSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            &dlg, [&](double) { syncRows(); });
    connect(subjSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            &dlg, [&](double) { syncRows(); });
    syncRows();

    QColor curColor = t->color().isValid() ? t->color() : QColor(255, 180, 0);
    ColourSwatchButton *colorBtn = new ColourSwatchButton(curColor, tr("Target colour"), &dlg);
    colorBtn->setResetColour(QColor(255, 180, 0));
    QColor chosenColor = curColor;
    connect(colorBtn, &ColourSwatchButton::colourChanged, &dlg, [&](const QColor &c) { chosenColor = c; });
    form->addRow(tr("Colour:"), colorBtn);

    // What a Person wears: the rig view lights the body in it. None = neutral.
    ColourSwatchButton *costumeBtn = new ColourSwatchButton(t->costumeColor(), tr("Costume colour"), &dlg);
    costumeBtn->setObjectName(QStringLiteral("personCostume"));
    costumeBtn->setResetColour(QColor());
    QColor chosenCostume = t->costumeColor();
    connect(costumeBtn, &ColourSwatchButton::colourChanged, &dlg, [&](const QColor &c) { chosenCostume = c; });
    form->addRow(tr("Costume:"), costumeBtn);

    /* A line with people on it (a performer line): how many, give or take
       how much of the Height each, and Shuffle for other heights. */
    QSpinBox *peopleSpin = new QSpinBox(&dlg);
    peopleSpin->setObjectName(QStringLiteral("linePeople"));
    peopleSpin->setRange(0, 100);
    peopleSpin->setSpecialValueText(tr("None (a plain line)"));
    peopleSpin->setValue(t->performerCount());
    peopleSpin->setToolTip(tr("People spread evenly along the line, each standing on the "
                              "highest stage surface under them"));
    form->addRow(tr("People on it:"), peopleSpin);
    QDoubleSpinBox *spreadSpin = new FeetInchesSpinBox(isFeet_t, &dlg);
    spreadSpin->setObjectName(QStringLiteral("lineHeightSpread"));
    spreadSpin->setRange(0.0, 0.3 * toDisp_t);
    spreadSpin->setValue(double(t->heightSpread()) * toDisp_t);
    quint32 chosenSeed = t->seed();
    QPushButton *shuffleBtn = new QPushButton(tr("Shuffle"), &dlg);
    shuffleBtn->setObjectName(QStringLiteral("lineShuffle"));
    shuffleBtn->setToolTip(tr("Pick everyone's height again"));
    connect(shuffleBtn, &QPushButton::clicked, &dlg, [&]() {
        chosenSeed = QRandomGenerator::global()->generate();
    });
    QHBoxLayout *spreadRow = new QHBoxLayout;
    spreadRow->addWidget(spreadSpin);
    spreadRow->addWidget(shuffleBtn);
    form->addRow(tr("Height give or take:"), spreadRow);

    /* A line in a set (a fill's rows): change its costume and heights for
       all of them in one place. */
    const int setMates = PerformerFill::setMates(m_props, t).size();
    QCheckBox *wholeSetChk = new QCheckBox(tr("Costume and height for the whole set (%n other line(s))", "", setMates), &dlg);
    wholeSetChk->setObjectName(QStringLiteral("lineWholeSet"));
    wholeSetChk->setToolTip(tr("Give every other line in this set the same costume, "
                               "height and give or take. Each keeps its own people and shuffle."));
    wholeSetChk->setVisible(setMates > 0);
    form->addRow(QString(), wholeSetChk);

    auto syncPeople = [&]() {
        const StageTarget::Kind k = StageTarget::Kind(kindCombo->currentData().toInt());
        const bool onLine = (k == StageTarget::Kind::Line);
        const bool people = k == StageTarget::Kind::Person || (onLine && peopleSpin->value() > 0);
        peopleSpin->setEnabled(onLine);
        spreadSpin->setEnabled(onLine && peopleSpin->value() > 0);
        shuffleBtn->setEnabled(onLine && peopleSpin->value() > 0);
        costumeBtn->setEnabled(people);
        personSpin->setEnabled(people);
    };
    connect(kindCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, [&](int) { syncPeople(); });
    connect(peopleSpin, QOverload<int>::of(&QSpinBox::valueChanged), &dlg, [&](int) { syncPeople(); });
    syncPeople();

    vl->addLayout(form);
    QDialogButtonBox *bb = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    vl->addWidget(bb);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    auto apply = [&]() {
        QString newName = nameEdit->text().trimmed();
        if (!newName.isEmpty()) t->setName(newName);
        t->setX(float(xSpin->value() * fromDisp_t));
        t->setY(float(ySpin->value() * fromDisp_t));
        t->setZ(float(zSpin->value() * fromDisp_t));
        t->setAllBlocked(movesWere);
        t->keepMovesFrom(homeWas);
        t->setColor(chosenColor);
        t->setCostumeColor(chosenCostume);
        t->setMics(chosenMics);
        m_props->setAimSubjectHeight(float(subjSpin->value() * fromDisp_t));
        // Position and subject height both change what a head can reach.
        m_props->notifyStageTargetsChanged();

        t->setKind(StageTarget::Kind(kindCombo->currentData().toInt()));
        if (t->isLine())
            t->makeLine();          // a point turned into a line gets a 4 m one
        if (t->isLine())
        {
            t->setPerformerCount(peopleSpin->value());
            t->setHeightSpread(float(spreadSpin->value() * fromDisp_t));
            if (t->performerCount() > 0 && chosenSeed == 0 && t->seed() == 0)
                chosenSeed = QRandomGenerator::global()->generate();
            t->setSeed(chosenSeed);
        }
        if (t->kind() == StageTarget::Kind::Person || t->isPerformerLine()
            || t->kind() == StageTarget::Kind::Staff)
            t->setPersonHeight(float(personSpin->value() * fromDisp_t));
        const QString bound = boundCombo->currentData().toString();
        /* A structure kind or a bare mark follows what Follows names (the
           list is offered to both: picking a riser for a mark and seeing it
           stay put was bench NF1); any target can stand on a light (a focus
           point). */
        if (bound.isEmpty() == false
            && (t->kind() == StageTarget::Kind::Structure || t->kind() == StageTarget::Kind::None
                || bound.startsWith(QLatin1String("fixture:"))))
        {
            const QStringList parts = bound.split(QLatin1Char(':'));
            if (parts.size() == 2)
                t->setBinding(parts.at(0), parts.at(1).toUInt());
        }
        else
        {
            t->clearBinding();
        }
        t->setAimHeightOverride(ovrChk->isChecked()
                                ? float(ovrSpin->value() * fromDisp_t) : -1.0f);
        t->setFootprint(QSizeF(wSpin->value() * fromDisp_t,
                               dSpin->value() * fromDisp_t));
        m_graphicsView->updateTargets();
    };
    // Live: the target follows its fields; Cancel puts it back.
    connect(nameEdit, &QLineEdit::textChanged, &dlg, [&](const QString &) { apply(); });
    for (QDoubleSpinBox *sp : { xSpin, ySpin, zSpin, subjSpin, personSpin, ovrSpin, wSpin, dSpin })
        connect(sp, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &dlg, [&](double) { apply(); });
    for (QComboBox *cb : { kindCombo, boundCombo })
        connect(cb, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, [&](int) { apply(); });
    connect(ovrChk, &QCheckBox::toggled, &dlg, [&](bool) { apply(); });
    connect(colorBtn, &ColourSwatchButton::colourChanged, &dlg, [&](const QColor &) { apply(); });

    holdWhileLocked(&dlg, bb, QStringLiteral("target"), tid, t->name(),
                    { xSpin, ySpin, zSpin, kindCombo, boundCombo, wSpin, dSpin });
    if (dlg.exec() != QDialog::Accepted)
    {
        edit.cancel();
        return;
    }
    apply();
    if (wholeSetChk->isChecked() && t->isPerformerLine())
    {
        PerformerFill::copyLookToSet(m_props, t);
        m_props->notifyStageTargetsChanged();
        m_graphicsView->updateTargets();
    }
    m_doc->setModified();
    edit.accept();
    if (moveInSet == BlockingView::followCue())
        recordTargetMove(tid);
    else if (moveInSet != UINT_MAX)
        m_graphicsView->moveTargetInBlocking(tid, moveInSet);
}

/* This dialog edits Default. Where a target stands in a blocking is moved by
   dragging it in the Studio with Blocking set to that blocking: say so, and
   do it (BLOCKING.md, "Off the stage"). */
QWidget *Monitor::targetBlockingNote(quint32 tid, QDialog *dlg, quint32 *moveInSet)
{
    QWidget *box = new QWidget(dlg);
    box->setObjectName(QStringLiteral("targetBlockingNote"));
    QVBoxLayout *bl = new QVBoxLayout(box);
    bl->setContentsMargins(0, 0, 0, 6);
    QLabel *text = new QLabel(box);
    text->setObjectName(QStringLiteral("targetBlockingNoteText"));
    text->setWordWrap(true);
    bl->addWidget(text);
    BlockingView *bv = BlockingView::of(m_doc);
    ShowTreeController *st = m_doc->showTree();
    quint32 cueSet = bv->blocking();        // the plot shows it: the cue in edit's, or the live cue's
    if (st != nullptr && m_doc->mode() == Doc::Design && st->editedCue() != ShowTree::invalidId())
        if (const quint32 c = st->cueBlocking(st->editedCue()); c != ShowTree::invalidId())
            cueSet = c;
    if (!m_props->hasBlockingSet(cueSet))
        cueSet = 0;
    const quint32 cueShown = m_graphicsView->shownCue();
    if (cueShown == ShowTree::invalidId() && !ShowFeatures::isOn(ShowFeatures::Blocking))
    {
        // Off for the show: no set to go to, so no button and no word of one.
        text->setText(tr("Sets its home, where it stands in every cue that doesn't move it."));
        return box;
    }
    QPushButton *go = new QPushButton(box);
    go->setObjectName(QStringLiteral("targetBlockingGo"));
    bl->addWidget(go, 0, Qt::AlignLeft);
    if (const quint32 cue = cueShown; cue != ShowTree::invalidId())
    {
        const QString title = st->cueTitle(cue);
        const StageTarget *t = m_props->stageTarget(tid);
        text->setText(t != nullptr && t->isMovedIn(cueSet)
            ? tr("Sets its home, where it stands in every cue that doesn't move it. %1 moves it, and keeps "
                 "its own place.").arg(title)
            : tr("Sets its home, where it stands in every cue that doesn't move it."));
        go->setText(tr("Record Its Move in %1").arg(title));
        connect(go, &QPushButton::clicked, dlg, [dlg, moveInSet]() {
            *moveInSet = BlockingView::followCue();
            dlg->accept();
        });
        return box;
    }
    if (cueSet != 0)
    {
        const QString name = m_props->blockingName(cueSet);
        text->setText(tr("Edits Default. This cue's blocking: %1; drag the target in the Studio with "
                         "Blocking \u25be = %1 to move it there.").arg(name));
        go->setText(tr("Move in %1").arg(name));
        connect(go, &QPushButton::clicked, dlg, [dlg, moveInSet, cueSet]() {
            *moveInSet = cueSet;
            dlg->accept();
        });
        return box;
    }
    text->setText(tr("Edits Default, where this target stands in every cue unless a blocking moves it. "
                     "To place it in a blocking, drag it in the Studio with Blocking \u25be set to that blocking."));
    go->setText(tr("Move in Blocking"));
    QMenu *menu = new QMenu(go);
    for (const MonitorProperties::BlockingSet &b : m_props->blockingSets())
    {
        const quint32 bid = b.id;
        QAction *a = menu->addAction(b.name, dlg, [dlg, moveInSet, bid]() {
            *moveInSet = bid;
            dlg->accept();
        });
        a->setObjectName(QStringLiteral("targetBlockingGo%1").arg(bid));
    }
    if (!menu->isEmpty())
        menu->addSeparator();
    QAction *fresh = menu->addAction(tr("New Blocking\u2026"), dlg, [this, dlg, moveInSet]() {
        bool ok = false;
        const QString name = QInputDialog::getText(dlg, tr("New Blocking"), tr("Name:"),
                                                   QLineEdit::Normal, QString(), &ok).trimmed();
        if (!ok || name.isEmpty())
            return;
        *moveInSet = BlockingView::savePositionsAs(m_doc, name, 0);
        dlg->accept();
    });
    fresh->setObjectName(QStringLiteral("targetBlockingGoNew"));
    go->setMenu(menu);
    Q_UNUSED(tid)
    return box;
}

void Monitor::slotAddPipe()
{
    quint32 layer = 0;
    if (!askPlacementLayer(&layer))
    {
        return;
    }
    RigStep step(m_graphicsView);       // it and its editor: one undo step
    Pipe *b = m_props->addPipe();
    b->setName(tr("Boom %1").arg(b->id() + 1));

    QPointF mm = m_graphicsView->pixelsToRealPosition(
        m_pendingAddScenePos.x(), m_pendingAddScenePos.y());
    b->setOriginX(float(mm.x() / 1000.0));
    b->setOriginY(float(mm.y() / 1000.0));
    b->setLayerId(layer);

    m_graphicsView->updatePlatforms();   // rebuilds platforms + pipes
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();

    m_addingItem = qMakePair(QStringLiteral("pipe"), b->id());
    slotEditPipe(b->id());
    m_addingItem = QPair<QString, quint32>();
}

void Monitor::slotAddStand()
{
    quint32 layer = 0;
    if (!askPlacementLayer(&layer))
    {
        return;
    }
    RigStep step(m_graphicsView);       // it and its editor: one undo step
    Stand *s = m_props->addStand();
    s->setName(tr("Stand %1").arg(s->id() + 1));
    QPointF mm = m_graphicsView->pixelsToRealPosition(
        m_pendingAddScenePos.x(), m_pendingAddScenePos.y());
    s->setOriginX(float(mm.x() / 1000.0));
    s->setOriginY(float(mm.y() / 1000.0));
    s->setLayerId(layer);
    m_graphicsView->updatePlatforms();
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();
    m_addingItem = qMakePair(QStringLiteral("stand"), s->id());
    slotEditStand(s->id());
    m_addingItem = QPair<QString, quint32>();
}

int Monitor::editHolds(const QString &kind, quint32 id, quint32 *layerId) const
{
    if (m_addingItem == qMakePair(kind, id))
        return ItemLock::NotHeld;
    quint32 lid = 0;
    if (kind == QLatin1String("fixture"))       lid = m_props->fixtureLayer(id);
    else if (kind == QLatin1String("truss"))    { if (const Truss *t = m_props->truss(id)) lid = t->layerId(); }
    else if (kind == QLatin1String("platform")) { if (const StagePlatform *p = m_props->platform(id)) lid = p->layerId(); }
    else if (kind == QLatin1String("pipe"))     { if (const Pipe *p = m_props->pipe(id)) lid = p->layerId(); }
    else if (kind == QLatin1String("stand"))    { if (const Stand *s = m_props->stand(id)) lid = s->layerId(); }
    else if (kind == QLatin1String("tower"))    { if (const Tower *t = m_props->tower(id)) lid = t->layerId(); }
    else if (kind == QLatin1String("scenery"))  { if (const Scenery *s = m_props->scenery(id)) lid = s->layerId(); }
    else if (kind == QLatin1String("target"))   { if (const StageTarget *t = m_props->stageTarget(id)) lid = t->layerId(); }
    else if (kind == QLatin1String("image"))    lid = m_props->image(id).layerId;
    else if (kind == QLatin1String("hanger"))
    {
        // On the layer of what it hangs off, as the plot shows it.
        if (const Hanger *h = m_props->hanger(id))
        {
            lid = h->layerId();
            if (h->parentKind() == Hanger::OnTruss)
            { if (const Truss *t = m_props->truss(h->parentId())) lid = t->layerId(); }
            else if (const Tower *t = m_props->tower(h->parentId()))
                lid = t->layerId();
        }
    }
    bool own = m_graphicsView->itemOwnLocked(kind, id);
    bool layer = m_props->layer(lid).locked;
    if (kind == QLatin1String("stage"))
    {
        // The stage's lines are on no layer; the apron is on its deck's.
        const MonitorProperties::StagePiece piece = MonitorProperties::StagePiece(id);
        own = m_props->stagePieceLocked(piece);
        lid = m_props->apronLayerId();
        layer = piece == MonitorProperties::ApronPiece && m_props->layer(lid).locked;
    }
    // "Targets Stay Adjustable": the plot's lock leaves those alone.
    const bool plot = m_props->layoutLocked()
        && !(kind == QLatin1String("target") && m_graphicsView->targetsAdjustableWhenLocked());
    if (layerId != nullptr)
        *layerId = lid;
    return ItemLock::holds(own, false, layer, plot);
}

/* A locked thing opens in its editor, says what holds it and keeps its place,
   turn and size until it is unlocked, or edited anyway. */
void Monitor::holdWhileLocked(QDialog *dlg, QDialogButtonBox *buttons, const QString &kind, quint32 id,
                              const QString &name, const QList<QWidget *> &fields, StructureStudioView *view)
{
    EditHold::Reason why;
    quint32 lid = 0;
    why.flags = editHolds(kind, id, &lid);
    if (why.flags == ItemLock::NotHeld)
        return;
    why.name = name;
    why.layer = m_props->layer(lid).name;
    why.override = m_doc->mode() != Doc::Operate;
    if (view != nullptr && why.flags == ItemLock::HeldOwn)
        why.also = tr("Lights on it can still be moved here.");
    EditHold *hold = new EditHold(dlg, buttons, why, fields);
    if (view != nullptr)
        hold->onFreed([view]() { view->setHoldsLifted(true); });
}

/* A light's lock holds where it hangs. How it sits and points (orientation,
   angle, tilt, front of device) stays free: "I think we'd then have to unlock
   to focus .. that's what i want to be flexible". */
void Monitor::holdFixturesWhileLocked(QDialog *dlg, QDialogButtonBox *buttons, const QList<quint32> &fids,
                                      const QList<QWidget *> &fields)
{
    /* One held is enough: a row here is set on all of them. */
    EditHold::Reason why;
    QStringList layers;
    int held = 0;
    foreach (quint32 fid, fids)
    {
        quint32 lid = 0;
        const int flags = editHolds(QStringLiteral("fixture"), fid, &lid);
        if (flags == ItemLock::NotHeld)
            continue;
        held++;
        why.flags |= flags;
        if ((flags & ItemLock::HeldLayer) && !layers.contains(m_props->layer(lid).name))
            layers << m_props->layer(lid).name;
        if (why.name.isEmpty() && m_doc->fixture(fid) != nullptr)
            why.name = m_doc->fixture(fid)->name();
    }
    if (held == 0)
        return;
    why.layer = layers.join(QStringLiteral(", "));
    why.what = tr("Where it hangs is locked for editing. Aiming and focusing it are not.");
    why.override = m_doc->mode() != Doc::Operate;
    if (fids.size() > 1)
    {
        why.name = tr("%1 of these %2 fixtures").arg(held).arg(fids.size());
        why.what = tr("Where they hang is locked for editing. Aiming and focusing them are not.");
        why.also = tr("That holds %1.").arg(why.name);
    }
    new EditHold(dlg, buttons, why, fields);
}

void Monitor::slotEditStand(quint32 sid)
{
    Stand *s = m_props->stand(sid);
    if (!s) return;
    RigEditSession edit(this);

    const bool isFeet = FeetInchesSpinBox::valuesInFeet();   // the fields' numbers; shown in Settings > Units
    const double toDisp   = isFeet ? 3.28084 : 1.0;
    const double fromDisp = isFeet ? (1.0 / 3.28084) : 1.0;
    const double posR = isFeet ? 164.0 : 50.0;
    const double hMax = isFeet ? 33.0 : 10.0;


    QDialog dlg(this);
    dlg.setWindowTitle(tr("Lighting Studio Editor — Stand %1").arg(s->name()));
    QWidget *geomW = new QWidget(&dlg);
    QVBoxLayout *vl = new QVBoxLayout(geomW);
    QFormLayout *form = new QFormLayout;

    QLineEdit *nameEdit = new QLineEdit(s->name(), &dlg);
    form->addRow(tr("Name:"), nameEdit);
    auto mkSpin = [&](double val, double lo, double hi) {
        QDoubleSpinBox *sp = new FeetInchesSpinBox(isFeet, &dlg);
        sp->setRange(lo, hi);
        sp->setValue(val * toDisp); return sp;
    };
    QDoubleSpinBox *oxSpin = mkSpin(s->originX(), -posR, posR);
    QDoubleSpinBox *oySpin = mkSpin(s->originY(), -posR, posR);
    QDoubleSpinBox *hSpin  = mkSpin(s->height(), 0.1, hMax);
    QDoubleSpinBox *brSpin = mkSpin(s->baseRadius(), 0.05, isFeet ? 6.6 : 2.0);
    QDoubleSpinBox *rotSpin = new QDoubleSpinBox(&dlg);
    rotSpin->setRange(-180, 180); rotSpin->setDecimals(0); rotSpin->setSuffix(QStringLiteral("°"));
    rotSpin->setValue(double(s->rotation()));
    rotSpin->setToolTip(tr("Orientation of the legs on the floor — spin so they "
                           "tuck under a riser. Doesn't re-aim what's mounted."));
    form->addRow(tr("Position X:"), oxSpin);
    form->addRow(tr("Position Y:"), oySpin);
    form->addRow(tr("Top height:"), hSpin);
    form->addRow(tr("Base radius:"), brSpin);
    form->addRow(tr("Leg rotation:"), rotSpin);
    vl->addLayout(form);
    vl->addStretch();

    // Canvas-centric object editor body (tree + canvas + inspector) with the
    // geometry form as its collapsible left section; live preview as fields change.
    StructureStudioView *view = nullptr;
    QWidget *bodyPane = makeStudioPane(&dlg, 0 /*Stand*/, sid, geomW, &view);
    auto applyLive = [&]() {
        s->setName(nameEdit->text());
        s->setOriginX(float(oxSpin->value() * fromDisp));
        s->setOriginY(float(oySpin->value() * fromDisp));
        s->setHeight(float(hSpin->value() * fromDisp));
        s->setBaseRadius(float(brSpin->value() * fromDisp));
        s->setRotation(float(rotSpin->value()));
        m_props->recomputeStandMounts();
        if (view) view->reload();
    };
    for (QDoubleSpinBox *sp : { oxSpin, oySpin, hSpin, brSpin, rotSpin })
        connect(sp, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &dlg,
                [applyLive](double){ applyLive(); });
    connect(nameEdit, &QLineEdit::textChanged, &dlg, [applyLive](const QString &){ applyLive(); });

    QDialogButtonBox *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    QVBoxLayout *dlgL = new QVBoxLayout(&dlg);
    dlgL->addWidget(bodyPane, 1);
    dlgL->addWidget(bb);
    dlg.resize(940, 560);
    holdWhileLocked(&dlg, bb, QStringLiteral("stand"), sid, s->name(),
                    { oxSpin, oySpin, rotSpin, hSpin, brSpin }, view);
    if (dlg.exec() != QDialog::Accepted)
    {
        edit.cancel();
        return;
    }

    s->setName(nameEdit->text());
    s->setOriginX(float(oxSpin->value() * fromDisp));
    s->setOriginY(float(oySpin->value() * fromDisp));
    s->setHeight(float(hSpin->value() * fromDisp));
    s->setBaseRadius(float(brSpin->value() * fromDisp));
    s->setRotation(float(rotSpin->value()));

    m_props->recomputeStandMounts();     // pipes/trusses on this stand follow
    m_graphicsView->updatePlatforms();
    m_graphicsView->updateTrusses();     // a truss standing on it moved
    foreach (Fixture *fx, m_doc->fixtures())
        if (m_props->fixtureRigProps(fx->id()).onPipe())
            m_graphicsView->updateFixture(fx->id());
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();
    edit.accept();
}

void Monitor::slotAddCyclorama()
{
    slotAddScenery(Scenery::Cyclorama);
}

void Monitor::slotAddScenery(int kind)
{
    quint32 layer = 0;
    if (!askPlacementLayer(&layer))
    {
        return;
    }
    RigStep step(m_graphicsView);       // it and its editor: one undo step
    const double mpu = double(m_props->gridUnitMetres());   // grid cells to metres
    const double stageW = double(m_props->gridSize().x()) * mpu;
    const double stageD = double(m_props->gridSize().z()) * mpu;
    const bool atClick = !m_pendingAddScenePos.isNull();
    QPointF click;
    if (atClick)
    {
        const QPointF mm = m_graphicsView->pixelsToRealPosition(
            m_pendingAddScenePos.x(), m_pendingAddScenePos.y());
        click = QPointF(mm.x() / 1000.0, mm.y() / 1000.0);
        m_pendingAddScenePos = QPointF();
    }
    const float fullW = float(qMax(2.0, stageW - 1.0));

    /* Where each usually goes: the cyc and back wall across the back, the
       main drape across the front, a traveler mid-stage, legs and a border
       two-thirds of the way down, a scrim just in front of the cyc. */
    auto make = [&](double x, double y) {
        Scenery *s = m_props->addScenery();
        s->setKind(kind);
        s->setColor(Scenery::defaultColor(kind));
        s->setName(tr("%1 %2").arg(Scenery::kindName(kind)).arg(s->id() + 1));
        s->setOriginX(float(atClick ? click.x() : x));
        s->setOriginY(float(atClick ? click.y() : y));
        s->setWidth(fullW);
        s->setHeight(6.0f);
        s->setLayerId(layer);
        return s;
    };
    Scenery *s = nullptr;
    switch (kind)
    {
        case Scenery::BackWall:
            s = make(stageW / 2.0, 0.1);
            s->setThickness(0.2f);
            break;
        case Scenery::MainDrape:
            s = make(stageW / 2.0, qMax(1.0, stageD - 0.5));
            break;
        case Scenery::Proscenium:
            // Framing the stage at its front: the opening the stage's width.
            s = make(stageW / 2.0, qMax(1.0, stageD - 0.2));
            s->setWidth(float(stageW + 2.0));
            s->setHeight(7.0f);
            s->setThickness(0.4f);
            s->setOpeningWidth(float(qMax(2.0, stageW - 0.5)));
            s->setOpeningHeight(5.5f);
            break;
        case Scenery::Traveler:
            s = make(stageW / 2.0, stageD / 2.0);
            break;
        case Scenery::Leg:
        {
            // A pair, one each side, unless it was put somewhere by hand.
            s = make(0.6, stageD * 0.66);
            s->setWidth(1.2f);
            if (!atClick)
            {
                Scenery *other = make(stageW - 0.6, stageD * 0.66);
                other->setWidth(1.2f);
            }
            break;
        }
        case Scenery::Border:
            s = make(stageW / 2.0, stageD * 0.66);
            s->setHeight(1.2f);
            s->setBottom(4.8f);
            break;
        case Scenery::Scrim:
            s = make(stageW / 2.0, 1.0);
            break;
        case Scenery::Wall:
            s = make(stageW / 2.0, stageD / 2.0);
            s->setWidth(1.0f);
            s->setHeight(0.5f);
            s->setThickness(0.1f);
            break;
        case Scenery::Cyclorama:
        default:
            // Across the back: centred, at the upstage edge of the stage.
            s = make(stageW / 2.0, 0.3);
            s->setName(tr("Cyclorama %1").arg(s->id() + 1));
            break;
    }
    m_graphicsView->updatePlatforms();
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();
    m_addingItem = qMakePair(QStringLiteral("scenery"), s->id());
    slotEditScenery(s->id());
    m_addingItem = QPair<QString, quint32>();
}

void Monitor::slotAddFountain()
{
    const bool isFeet = FeetInchesSpinBox::valuesInFeet();   // the fields' numbers; shown in Settings > Units
    const double toDisp = isFeet ? 3.28084 : 1.0;
    const double fromDisp = isFeet ? (1.0 / 3.28084) : 1.0;
    const double mpu = double(m_props->gridUnitMetres());   // grid cells to metres
    const double stageW = double(m_props->gridSize().x()) * mpu;
    const double stageD = double(m_props->gridSize().z()) * mpu;
    QPointF centre(stageW / 2.0, qMax(1.0, stageD - 1.5));
    if (!m_pendingAddScenePos.isNull())
    {
        const QPointF mm = m_graphicsView->pixelsToRealPosition(
            m_pendingAddScenePos.x(), m_pendingAddScenePos.y());
        centre = QPointF(mm.x() / 1000.0, mm.y() / 1000.0);
        m_pendingAddScenePos = QPointF();
    }

    /* The sizes, as built: 3 ft across, 4 ft deep with a round front; a 5"
       base; walls of 4" blocks, the outer 8" high and the inner 14". */
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Add Fountain"));
    QFormLayout *form = new QFormLayout;
    auto mkSpin = [&](double metres, const char *name, const QString &tip) {
        QDoubleSpinBox *sp = new FeetInchesSpinBox(isFeet, &dlg);
        sp->setRange(0.01, isFeet ? 33.0 : 10.0);
        sp->setValue(metres * toDisp);
        sp->setObjectName(QString::fromLatin1(name));
        sp->setToolTip(tip);
        return sp;
    };
    QDoubleSpinBox *wSpin = mkSpin(0.9144, "fountainWidth", tr("Across, outside to outside"));
    QDoubleSpinBox *dSpin = mkSpin(1.2192, "fountainDepth", tr("From the back to the front of the curve"));
    QDoubleSpinBox *baseSpin = mkSpin(0.127, "fountainBase", tr("The base it stands on"));
    QDoubleSpinBox *outerSpin = mkSpin(0.2032, "fountainOuter", tr("The outer wall, above the base"));
    QDoubleSpinBox *innerSpin = mkSpin(0.3556, "fountainInner", tr("The inner wall, above the base"));
    QDoubleSpinBox *thickSpin = mkSpin(0.1016, "fountainThickness", tr("How thick each wall is"));
    QDoubleSpinBox *gapSpin = mkSpin(0.1016, "fountainGap", tr("Between the outer wall and the inner one"));
    QDoubleSpinBox *fireSpin = mkSpin(double(Fountain::kDefaultFireHeight), "fountainFire",
                                      tr("How high the silk rises above the inner wall's top"));
    QCheckBox *flameChk = new QCheckBox(tr("A silk flame in the middle"), &dlg);
    flameChk->setChecked(true);
    flameChk->setObjectName("fountainFlame");
    flameChk->setToolTip(tr("A Generic Silk Flame (relay), staged: patch it to the relay's channel"));
    form->addRow(tr("Width:"), wSpin);
    form->addRow(tr("Depth:"), dSpin);
    form->addRow(tr("Base height:"), baseSpin);
    form->addRow(tr("Outer wall:"), outerSpin);
    form->addRow(tr("Inner wall:"), innerSpin);
    form->addRow(tr("Wall thickness:"), thickSpin);
    form->addRow(tr("Gap:"), gapSpin);
    form->addRow(QString(), flameChk);
    form->addRow(tr("Fire height:"), fireSpin);
    connect(flameChk, &QCheckBox::toggled, fireSpin, &QWidget::setEnabled);
    /* Beside the fields, what each one measures: the fountain from above and
       cut through its front, every value where it is taken, the field being
       edited picked out ("a side display showing what each measurement is"). */
    FountainDiagram *diagram = new FountainDiagram(&dlg);
    const QList<QPair<QString, QDoubleSpinBox *> > fields = {
        { QStringLiteral("width"), wSpin }, { QStringLiteral("depth"), dSpin },
        { QStringLiteral("base"), baseSpin }, { QStringLiteral("outer"), outerSpin },
        { QStringLiteral("inner"), innerSpin }, { QStringLiteral("thickness"), thickSpin },
        { QStringLiteral("gap"), gapSpin } };
    for (const auto &fd : fields)
    {
        const QString key = fd.first;
        QDoubleSpinBox *sp = fd.second;
        auto show = [diagram, key, sp, fromDisp]() {
            diagram->setValue(key, sp->value() * fromDisp, sp->text().trimmed());
        };
        show();
        connect(sp, QOverload<double>::of(&QDoubleSpinBox::valueChanged), diagram, [show](double) { show(); });
    }
    connect(flameChk, &QCheckBox::toggled, diagram, &FountainDiagram::setFlame);
    connect(qApp, &QApplication::focusChanged, diagram, [diagram, fields](QWidget *, QWidget *now) {
        QString key;
        for (const auto &fd : fields)
            if (now != nullptr && (now == fd.second || fd.second->isAncestorOf(now)))
                key = fd.first;
        diagram->setHighlight(key);
    });

    QDialogButtonBox *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    QHBoxLayout *hl = new QHBoxLayout;
    hl->addLayout(form);
    hl->addWidget(diagram, 1);
    QVBoxLayout *vl = new QVBoxLayout(&dlg);
    vl->addLayout(hl);
    vl->addWidget(bb);
    if (dlg.exec() != QDialog::Accepted)
        return;

    const float W = float(wSpin->value() * fromDisp), D = float(dSpin->value() * fromDisp);
    const float base = float(baseSpin->value() * fromDisp);
    const float t = float(thickSpin->value() * fromDisp), gap = float(gapSpin->value() * fromDisp);
    const float back = float(centre.y()) - D / 2.0f;
    quint32 layer = 0;
    if (!askPlacementLayer(&layer))
    {
        return;
    }
    const QByteArray before = rigSnapshot();
    quint32 flame = Fixture::invalidId();
    const quint32 gid = m_props->nextGroupId();
    const int n = gid;
    m_props->createGroup(gid, tr("Fountain %1").arg(n), layer, 0);
    m_props->setGroupAssembly(gid, true);    // built as one object

    // The base: as wide and deep as the fountain, its front a half circle.
    StagePlatform *pl = m_props->addPlatform();
    pl->setName(tr("Fountain %1 base").arg(n));
    pl->setOriginX(float(centre.x()) - W / 2.0f);
    pl->setOriginY(back);
    pl->setWidth(W);
    pl->setDepth(D);
    pl->setHeight(base);
    pl->setFrontCurve(W / 2.0f);
    pl->setColor(QColor(120, 116, 108));
    pl->setLayerId(layer);
    pl->setGroupId(gid);

    /* The walls: Us on the base, open at the back. A wall's line is its
       middle, so the outer one is half a block in from the edge and the
       inner one a block, the gap and half a block more. */
    auto wall = [&](const QString &name, float inset, float height) {
        Scenery *s = m_props->addScenery();
        s->setKind(Scenery::Wall);
        s->setName(name);
        s->setOutline(Scenery::RoundedU);
        s->setOriginX(float(centre.x()));
        s->setOriginY(back);
        s->setWidth(qMax(0.1f, W - 2.0f * inset));
        s->setDepth(qMax(0.05f, D - inset));
        s->setThickness(t);
        s->setHeight(height);
        s->setBottom(base);
        s->setColor(Scenery::defaultColor(Scenery::Wall));
        s->setLayerId(layer);
        s->setGroupId(gid);
        return s;
    };
    wall(tr("Fountain %1 outer wall").arg(n), t / 2.0f, float(outerSpin->value() * fromDisp));
    const float innerInset = t + gap + t / 2.0f;
    wall(tr("Fountain %1 inner wall").arg(n), innerInset, float(innerSpin->value() * fromDisp));

    // The flame, standing on the base in the middle of the inner wall.
    if (flameChk->isChecked())
    {
        QLCFixtureDef *def = m_doc->fixtureDefCache()->fixtureDef(QStringLiteral("Generic"),
                                                                   QStringLiteral("Silk Flame (relay)"));
        if (def != nullptr && !def->modes().isEmpty())
        {
            Fixture *fx = new Fixture(m_doc);
            fx->setFixtureDefinition(def, def->modes().first());
            fx->setName(tr("Fountain %1 flame").arg(n));
            fx->setPatched(false);
            if (m_doc->addFixture(fx))
            {
                flame = fx->id();
                const QPointF at(centre.x(), double(back) + double(D - innerInset) * 0.5);
                m_props->setFixturePosition(fx->id(), 0, 0,
                                            QVector3D(float(at.x() * 1000.0), float(at.y() * 1000.0), 0.0f));
                FixtureRigProps rp = m_props->fixtureRigProps(fx->id());
                rp.deckPlatformId = pl->id();
                rp.mountingType = Truss::FloorMounted;
                // The silk starts at the inner wall's top and rises this high.
                rp.flameHeight = float(fireSpin->value() * fromDisp);
                m_props->setFixtureRigProps(fx->id(), rp);
                m_props->setFixtureGroup(fx->id(), gid);
                /* On the fountain's layer, with the rest of it: on another,
                   that layer's lock held it while the fountain moved and
                   showed it locked where the fountain was not. */
                m_props->setFixtureLayer(fx->id(), layer);
                m_graphicsView->addFixture(fx->id(), QPointF(at.x() * 1000.0, at.y() * 1000.0));
            }
            else
                delete fx;
        }
    }

    m_graphicsView->updatePlatforms();
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();

    // One undo step; the flame is a fixture of its own, so not in the picture.
    if (flame == Fixture::invalidId())
    {
        pushRigUndo(before);
        return;
    }
    struct Added
    {
        QByteArray after;
        DeletedRig flame;
    };
    QSharedPointer<Added> added(new Added);
    pushUndoCallback([this, before, flame, added]() {
        added->after = rigSnapshot();
        added->flame = DeletedRig::take(m_doc, { flame }, QList<quint32>());
        restoreRig(before);
    }, [this, added]() {
        added->flame.putBack(m_doc);
        restoreRig(added->after);
    });
}

void Monitor::slotEditScenery(quint32 sid)
{
    Scenery *s = m_props->scenery(sid);
    if (s == NULL)
        return;
    RigEditSession edit(this);
    const QString oldName = s->name();

    const bool isFeet = FeetInchesSpinBox::valuesInFeet();   // the fields' numbers; shown in Settings > Units
    const double toDisp   = isFeet ? 3.28084 : 1.0;
    const double fromDisp = isFeet ? (1.0 / 3.28084) : 1.0;
    const double posR = isFeet ? 164.0 : 50.0;

    // Snapshot for reverting the live preview on Cancel.

    QDialog dlg(this);
    dlg.setWindowTitle(tr("%1 -- %2").arg(Scenery::kindName(s->kind()), s->name()));
    QFormLayout *form = new QFormLayout;
    QLineEdit *nameEdit = new QLineEdit(s->name(), &dlg);
    form->addRow(tr("Name:"), nameEdit);
    auto mkSpin = [&](double val, double lo, double hi) {
        QDoubleSpinBox *sp = new FeetInchesSpinBox(isFeet, &dlg);
        sp->setRange(lo, hi);
        sp->setValue(val * toDisp);
        return sp;
    };
    QDoubleSpinBox *xSpin   = mkSpin(s->originX(), -posR, posR);
    QDoubleSpinBox *ySpin   = mkSpin(s->originY(), -posR, posR);
    QDoubleSpinBox *wSpin   = mkSpin(s->width(), 0.1, posR * 2);
    QDoubleSpinBox *hSpin   = mkSpin(s->height(), 0.1, isFeet ? 100.0 : 30.0);
    QDoubleSpinBox *bSpin   = mkSpin(s->bottom(), 0.0, isFeet ? 100.0 : 30.0);
    QDoubleSpinBox *bowSpin = mkSpin(s->bow(), isFeet ? -33.0 : -10.0, isFeet ? 33.0 : 10.0);
    QDoubleSpinBox *depthSpin = mkSpin(s->depth(), 0.05, posR);
    QDoubleSpinBox *thickSpin = mkSpin(s->thickness(), 0.0, isFeet ? 10.0 : 3.0);
    thickSpin->setDecimals(3);
    thickSpin->setObjectName("sceneryThickness");
    // A curtain whose opening was never set shows the one it is drawn with.
    const float openNow = (s->hasState() && s->openingWidth() >= s->width()) ? 0.68f * s->width()
                                                                             : s->openingWidth();
    QDoubleSpinBox *openWSpin = mkSpin(openNow, 0.1, posR * 2);
    QDoubleSpinBox *openHSpin = mkSpin(s->openingHeight(), 0.1, isFeet ? 100.0 : 30.0);
    openWSpin->setObjectName("sceneryOpeningWidth");
    openHSpin->setObjectName("sceneryOpeningHeight");
    openWSpin->setToolTip(tr("How wide the opening is, centred: a proscenium's piers, or an open "
                             "curtain's halves gathered at its ends, are the rest of the width"));
    openHSpin->setToolTip(tr("How high the opening is; the header is the rest of the height"));
    // A door in a wall (Q99): width 0 is none.
    QDoubleSpinBox *doorWSpin = mkSpin(s->doorWidth(), 0.0, posR * 2);
    QDoubleSpinBox *doorHSpin = mkSpin(s->doorHeight(), 0.1, isFeet ? 100.0 : 30.0);
    QDoubleSpinBox *doorAtSpin = mkSpin(s->doorAt(), -posR, posR);
    doorWSpin->setObjectName("sceneryDoorWidth");
    doorHSpin->setObjectName("sceneryDoorHeight");
    doorAtSpin->setObjectName("sceneryDoorAt");
    doorWSpin->setSpecialValueText(tr("No door"));
    doorWSpin->setToolTip(tr("A door in the wall, from the floor up: light goes through it. "
                             "0 is no door"));
    doorHSpin->setToolTip(tr("How high the door is; the wall above it is the rest"));
    doorAtSpin->setToolTip(tr("Where the middle of the door is, from the middle of the wall "
                              "(+ toward its far end)"));
    QComboBox *kindCombo = new QComboBox(&dlg);
    foreach (int k, Scenery::kinds())
        kindCombo->addItem(Scenery::kindName(k), k);
    kindCombo->setCurrentIndex(qMax(0, kindCombo->findData(s->kind())));
    kindCombo->setObjectName("sceneryKind");
    QComboBox *outlineCombo = new QComboBox(&dlg);
    outlineCombo->addItem(tr("Straight or bowed"), int(Scenery::SheetOutline));
    outlineCombo->addItem(tr("U, rounded front"), int(Scenery::RoundedU));
    outlineCombo->setCurrentIndex(qMax(0, outlineCombo->findData(s->outline())));
    outlineCombo->setObjectName("sceneryOutline");
    outlineCombo->setToolTip(tr("A U has a half-round front as wide as it is, and straight sides "
                                "running back to its Depth -- a fountain's rim, a planter"));
    QComboBox *stateCombo = new QComboBox(&dlg);
    for (int st : { int(Scenery::Closed), int(Scenery::Open), int(Scenery::Flown) })
        stateCombo->addItem(Scenery::stateName(st), st);
    stateCombo->setCurrentIndex(qMax(0, stateCombo->findData(s->state())));
    stateCombo->setObjectName("sceneryState");
    stateCombo->setToolTip(tr("Open: split, each half gathered at its end. Flown out: taken up, "
                              "out of the way of the light"));
    /* Driven by a fixture: a curtain that opens as a channel moves. */
    QList<quint32> createdCurtains;
    QComboBox *driveCombo = new QComboBox(&dlg);
    driveCombo->setObjectName("sceneryDriver");
    driveCombo->setToolTip(tr("A curtain fixture that moves it: as its Open channel goes from 0 "
                              "to 255 the curtain opens, as its Fly channel does it flies out. "
                              "Not driven, it stays as Curtain says"));
    auto fillDrivers = [&](quint32 select) {
        const QSignalBlocker block(driveCombo);
        driveCombo->clear();
        driveCombo->addItem(tr("Nothing (stays as set)"), uint(Fixture::invalidId()));
        foreach (Fixture *fx, m_doc->fixtures())
            if (fx != nullptr && (Scenery::isCurtainFixture(fx) || fx->id() == select))
                driveCombo->addItem(ItemIcons::fixtureIcon(fx), fx->name(), uint(fx->id()));
        driveCombo->setCurrentIndex(qMax(0, driveCombo->findData(uint(select))));
    };
    fillDrivers(s->driverFixture());
    QPushButton *newCurtainBtn = new QPushButton(tr("Add Curtain Fixture"), &dlg);
    newCurtainBtn->setObjectName("sceneryAddCurtain");
    newCurtainBtn->setToolTip(tr("Add a Generic > Stage Curtain fixture for it and drive it by that: "
                                 "use it in scenes, chasers and cues like any fixture -- the fade "
                                 "time is how long the move takes. Patch it to the curtain's "
                                 "controller or relay box to move the real one"));
    QWidget *driveRow = new QWidget(&dlg);
    {
        QHBoxLayout *hl = new QHBoxLayout(driveRow);
        hl->setContentsMargins(0, 0, 0, 0);
        hl->addWidget(driveCombo, 1);
        hl->addWidget(newCurtainBtn);
    }
    depthSpin->setToolTip(tr("From the open back to the front of the curve"));
    thickSpin->setToolTip(tr("How thick it is; 0 for cloth"));
    QDoubleSpinBox *rotSpin = new QDoubleSpinBox(&dlg);
    rotSpin->setRange(-180, 180); rotSpin->setDecimals(0); rotSpin->setSuffix(QStringLiteral("°"));
    rotSpin->setValue(double(s->rotation()));
    xSpin->setToolTip(tr("The middle of the bottom edge, across the stage"));
    ySpin->setToolTip(tr("The middle of the bottom edge, up/down stage"));
    bSpin->setToolTip(tr("Height of the bottom edge above the floor (0 = to the deck)"));
    bowSpin->setToolTip(tr("How far the middle curves away from the audience; 0 is flat, "
                           "less than 0 curves toward them"));
    rotSpin->setToolTip(tr("0 runs across the stage facing the audience"));
    form->addRow(tr("Kind:"), kindCombo);
    form->addRow(tr("Centre X:"), xSpin);
    form->addRow(tr("Centre Y:"), ySpin);
    form->addRow(tr("Shape:"), outlineCombo);
    form->addRow(tr("Width:"), wSpin);
    form->addRow(tr("Thickness:"), thickSpin);
    form->addRow(tr("Depth:"), depthSpin);
    form->addRow(tr("Height:"), hSpin);
    form->addRow(tr("Bottom trim:"), bSpin);
    form->addRow(tr("Bow:"), bowSpin);
    form->addRow(tr("Facing:"), rotSpin);
    form->addRow(tr("Curtain:"), stateCombo);
    form->addRow(tr("Driven by:"), driveRow);
    form->addRow(tr("Opening width:"), openWSpin);
    form->addRow(tr("Opening height:"), openHSpin);
    form->addRow(tr("Door width:"), doorWSpin);
    form->addRow(tr("Door height:"), doorHSpin);
    form->addRow(tr("Door at:"), doorAtSpin);
    // Each row only where it means something for the kind.
    auto showRow = [form](QWidget *field, bool on) {
        field->setVisible(on);
        if (QWidget *label = form->labelForField(field))
            label->setVisible(on);
    };
    auto showRows = [&]() {
        const int k = kindCombo->currentData().toInt();
        const bool arch = (k == Scenery::Proscenium);
        const bool built = (k == Scenery::Wall || k == Scenery::BackWall || arch);
        const bool u = built && !arch && outlineCombo->currentData().toInt() == Scenery::RoundedU;
        showRow(outlineCombo, built && !arch);
        showRow(depthSpin, u);
        showRow(bowSpin, !u && !arch);
        showRow(thickSpin, built);
        /* A wall is long, wide and high ("wall should have length .. width
           and height"): its run is its length and its thickness its width.
           Cloth and the arch keep width and thickness. */
        const bool wall = built && !arch;
        if (QLabel *l = qobject_cast<QLabel *>(form->labelForField(wSpin)))
            l->setText(wall ? tr("Length:") : tr("Width:"));
        if (QLabel *l = qobject_cast<QLabel *>(form->labelForField(thickSpin)))
            l->setText(wall ? tr("Width:") : tr("Thickness:"));
        wSpin->setToolTip(wall ? tr("How long the wall runs, end to end") : QString());
        thickSpin->setToolTip(wall ? tr("How wide (thick) the wall is") : tr("How thick it is; 0 for cloth"));
        const bool curtain = (k == Scenery::MainDrape || k == Scenery::Traveler);
        const bool driven = curtain && driveCombo->currentData().toUInt() != Fixture::invalidId();
        showRow(openWSpin, arch || (curtain && (driven || stateCombo->currentData().toInt() == Scenery::Open)));
        showRow(openHSpin, arch);
        const bool door = built && !arch && !u;
        showRow(doorWSpin, door);
        showRow(doorHSpin, door && doorWSpin->value() > 0.0);
        showRow(doorAtSpin, door && doorWSpin->value() > 0.0);
        showRow(stateCombo, k == Scenery::MainDrape || k == Scenery::Traveler);
        showRow(driveRow, curtain);
        dlg.adjustSize();
    };
    QColor chosen = s->color();
    ColourSwatchButton *colorBtn = new ColourSwatchButton(chosen, tr("Cloth colour"), &dlg);
    colorBtn->setResetColour(Scenery::defaultColor(s->kind()));
    form->addRow(tr("Colour:"), colorBtn);
    showRows();
    // Backwash (Show Review PWR-12): light here only when it is meant.
    QCheckBox *onPurpose = new QCheckBox(tr("Light here only on purpose"), &dlg);
    onPurpose->setObjectName("sceneryOnPurpose");
    onPurpose->setChecked(s->lightOnPurposeOnly());
    onPurpose->setToolTip(tr("Show Review warns, cue by cue, when light lands here that nobody meant: "
                             "a front light carrying on past a performer. Meant is a cyc or uplight "
                             "fixture, a look aimed at a target on it, or I Meant It. On by default for "
                             "a cyc and a scrim"));
    form->addRow(QString(), onPurpose);
    bool onPurposeTouched = false;
    connect(onPurpose, &QCheckBox::toggled, &dlg, [&onPurposeTouched](bool) { onPurposeTouched = true; });

    auto apply = [&]() {
        s->setName(nameEdit->text().trimmed().isEmpty() ? oldName : nameEdit->text().trimmed());
        s->setOriginX(float(xSpin->value() * fromDisp));
        s->setOriginY(float(ySpin->value() * fromDisp));
        s->setWidth(float(wSpin->value() * fromDisp));
        s->setHeight(float(hSpin->value() * fromDisp));
        s->setBottom(float(bSpin->value() * fromDisp));
        s->setBow(float(bowSpin->value() * fromDisp));
        s->setRotation(float(rotSpin->value()));
        s->setKind(kindCombo->currentData().toInt());
        if (onPurposeTouched)
            s->setLightOnPurposeOnly(onPurpose->isChecked());
        else
        {
            // Untouched, it follows the kind's default as the kind changes.
            const QSignalBlocker block(onPurpose);
            onPurpose->setChecked(s->lightOnPurposeOnly());
        }
        const bool built = s->isBuilt();
        s->setOutline(built && s->kind() != Scenery::Proscenium ? outlineCombo->currentData().toInt()
                                                                : int(Scenery::SheetOutline));
        if (s->kind() == Scenery::Proscenium)
            s->setBow(0.0f);
        s->setOpeningWidth(float(openWSpin->value() * fromDisp));
        s->setOpeningHeight(float(openHSpin->value() * fromDisp));
        s->setDoorWidth(float(doorWSpin->value() * fromDisp));
        s->setDoorHeight(float(doorHSpin->value() * fromDisp));
        s->setDoorAt(float(doorAtSpin->value() * fromDisp));
        s->setDepth(float(depthSpin->value() * fromDisp));
        s->setThickness(built ? float(thickSpin->value() * fromDisp) : 0.0f);
        s->setState(stateCombo->currentData().toInt());
        s->setDriverFixture(driveCombo->currentData().toUInt());
        s->setColor(chosen);
        m_graphicsView->updatePlatforms();
    };
    for (QDoubleSpinBox *sp : { xSpin, ySpin, wSpin, hSpin, bSpin, bowSpin, rotSpin, depthSpin, thickSpin,
                                openWSpin, openHSpin, doorWSpin, doorHSpin, doorAtSpin })
        connect(sp, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &dlg, [&apply](double) { apply(); });
    connect(doorWSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &dlg, [&](double) { showRows(); });
    for (QComboBox *cb : { kindCombo, outlineCombo, stateCombo, driveCombo })
        connect(cb, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, [&](int) {
            showRows();
            apply();
        });
    connect(newCurtainBtn, &QPushButton::clicked, &dlg, [&]() {
        apply();                // the kind it is now decides the mode
        if (Fixture *fx = addCurtainFixture(sid))
        {
            createdCurtains << fx->id();
            fillDrivers(fx->id());
            showRows();
            apply();
        }
    });
    connect(nameEdit, &QLineEdit::textChanged, &dlg, [&apply](const QString &) { apply(); });
    connect(colorBtn, &ColourSwatchButton::colourChanged, &dlg, [&](const QColor &c) {
        chosen = c;
        apply();
    });

    QDialogButtonBox *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    QVBoxLayout *vl = new QVBoxLayout(&dlg);
    vl->addLayout(form);
    vl->addWidget(bb);

    // What it is made of and how it is driven stays free: a curtain opens where it hangs.
    holdWhileLocked(&dlg, bb, QStringLiteral("scenery"), sid, s->name(),
                    { kindCombo, xSpin, ySpin, outlineCombo, wSpin, thickSpin, depthSpin, hSpin, bSpin, bowSpin,
                      rotSpin, openWSpin, openHSpin, doorWSpin, doorHSpin, doorAtSpin });
    if (dlg.exec() != QDialog::Accepted)
    {
        edit.cancel();
        // A curtain fixture added for it goes too.
        foreach (quint32 fid, createdCurtains)
            m_doc->deleteFixture(fid);
        return;
    }
    apply();
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();
    edit.accept();
}

Fixture *Monitor::addCurtainFixture(quint32 sid)
{
    Scenery *s = m_props->scenery(sid);
    if (s == nullptr || !s->hasState())
        return nullptr;
    QLCFixtureDef *def = m_doc->fixtureDefCache()->fixtureDef(QStringLiteral("Generic"),
                                                               QStringLiteral("Stage Curtain"));
    if (def == nullptr || def->modes().isEmpty())
        return nullptr;
    // A main drape opens and flies; a traveler runs on its track only.
    QLCFixtureMode *mode = def->mode(s->kind() == Scenery::MainDrape ? QStringLiteral("Open + Fly")
                                                                     : QStringLiteral("Open"));
    if (mode == nullptr)
        mode = def->modes().first();
    Fixture *fx = new Fixture(m_doc);
    fx->setFixtureDefinition(def, mode);
    fx->setName(tr("%1 curtain").arg(s->name().isEmpty() ? Scenery::kindName(s->kind()) : s->name()));
    /* Unpatched: it moves in the plot from the looks that hold it; patched to
       the curtain's controller (or a relay box) it moves the real one. */
    fx->setPatched(false);
    if (!m_doc->addFixture(fx))
    {
        delete fx;
        return nullptr;
    }
    s->setDriverFixture(fx->id());
    m_graphicsView->updatePlatforms();
    m_doc->setModified();
    return fx;
}

void Monitor::slotAddTower()
{
    quint32 layer = 0;
    if (!askPlacementLayer(&layer))
    {
        return;
    }
    RigStep step(m_graphicsView);       // it and its editor: one undo step
    Tower *t = m_props->addTower();
    t->setName(tr("Tower %1").arg(t->id() + 1));
    t->addShelf(0.6f);   // a couple of default shelves
    t->addShelf(1.5f);
    QPointF mm = m_graphicsView->pixelsToRealPosition(
        m_pendingAddScenePos.x(), m_pendingAddScenePos.y());
    t->setOriginX(float(mm.x() / 1000.0));
    t->setOriginY(float(mm.y() / 1000.0));
    t->setLayerId(layer);
    m_graphicsView->updatePlatforms();
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();
    m_addingItem = qMakePair(QStringLiteral("tower"), t->id());
    slotEditTower(t->id());
    m_addingItem = QPair<QString, quint32>();
}

/* An image to print on a face or a sock: "Pattern…" picks one, "×" takes
   it off; the label says which. Calls @p changed after either. */
static QWidget *makePatternPicker(QWidget *parent, QString *path, float *opacity,
                                  const std::function<void()> &changed)
{
    QWidget *w = new QWidget(parent);
    QHBoxLayout *lay = new QHBoxLayout(w);
    lay->setContentsMargins(0, 0, 0, 0);
    QPushButton *choose = new QPushButton(QObject::tr("Pattern…"), w);
    choose->setToolTip(QObject::tr("An image printed over it, stretched to each face"));
    QToolButton *clear = new QToolButton(w);
    clear->setText(QStringLiteral("×"));
    clear->setToolTip(QObject::tr("No pattern: plain colour"));
    QLabel *name = new QLabel(w);
    name->setStyleSheet("color:#b0b4c0;");
    // How much of the print shows over the colour beneath it.
    QSpinBox *opacitySpin = new QSpinBox(w);
    opacitySpin->setRange(0, 100);
    opacitySpin->setSuffix(QStringLiteral("%"));
    opacitySpin->setValue(qRound(*opacity * 100.0f));
    opacitySpin->setToolTip(QObject::tr("Opacity of the print: 100% the print as it is, "
                                        "less and the colour beneath shows through"));
    auto show = [path, name, clear, opacitySpin]() {
        name->setText(path->isEmpty() ? QObject::tr("(plain)") : QFileInfo(*path).fileName());
        name->setToolTip(*path);
        clear->setEnabled(!path->isEmpty());
        opacitySpin->setEnabled(!path->isEmpty());
    };
    QObject::connect(opacitySpin, QOverload<int>::of(&QSpinBox::valueChanged), w,
                     [opacity, changed](int v) {
        *opacity = float(v) / 100.0f;
        changed();
    });
    show();
    QObject::connect(choose, &QPushButton::clicked, w, [w, path, show, changed]() {
        const QString f = QFileDialog::getOpenFileName(w, QObject::tr("Pattern image"),
            path->isEmpty() ? QString() : QFileInfo(*path).absolutePath(),
            QObject::tr("Images (*.png *.jpg *.jpeg *.bmp *.gif *.webp)"));
        if (f.isEmpty())
            return;
        *path = f;
        show();
        changed();
    });
    QObject::connect(clear, &QToolButton::clicked, w, [path, show, changed]() {
        path->clear();
        show();
        changed();
    });
    lay->addWidget(choose);
    lay->addWidget(clear);
    lay->addWidget(name, 1);
    lay->addWidget(opacitySpin);
    return w;
}

void Monitor::slotEditTower(quint32 tid)
{
    Tower *t = m_props->tower(tid);
    if (!t) return;
    RigEditSession edit(this);

    const bool isFeet = FeetInchesSpinBox::valuesInFeet();   // the fields' numbers; shown in Settings > Units
    const double toDisp   = isFeet ? 3.28084 : 1.0;
    const double fromDisp = isFeet ? (1.0 / 3.28084) : 1.0;
    const double posR = isFeet ? 164.0 : 50.0;
    const double hMax = isFeet ? 40.0 : 12.0;


    QDialog dlg(this);
    dlg.setWindowTitle(tr("Lighting Studio Editor — Tower %1").arg(t->name()));
    QWidget *geomW = new QWidget(&dlg);
    QVBoxLayout *vl = new QVBoxLayout(geomW);
    QFormLayout *form = new QFormLayout;

    QLineEdit *nameEdit = new QLineEdit(t->name(), &dlg);
    form->addRow(tr("Name:"), nameEdit);
    auto mkSpin = [&](double val, double lo, double hi) {
        QDoubleSpinBox *sp = new FeetInchesSpinBox(isFeet, &dlg);
        sp->setRange(lo, hi);
        sp->setValue(val * toDisp); return sp;
    };
    QDoubleSpinBox *oxSpin = mkSpin(t->originX(), -posR, posR);
    QDoubleSpinBox *oySpin = mkSpin(t->originY(), -posR, posR);
    QDoubleSpinBox *wSpin  = mkSpin(t->width(), 0.05, isFeet ? 33.0 : 10.0);
    QDoubleSpinBox *dSpin  = mkSpin(t->depth(), 0.05, isFeet ? 33.0 : 10.0);
    QDoubleSpinBox *hSpin  = mkSpin(t->height(), 0.1, hMax);
    form->addRow(tr("Position X:"), oxSpin);
    form->addRow(tr("Position Y:"), oySpin);
    form->addRow(tr("Width:"), wSpin);
    form->addRow(tr("Depth:"), dSpin);
    form->addRow(tr("Height:"), hSpin);
    QDoubleSpinBox *facingSpin = new QDoubleSpinBox(&dlg);
    facingSpin->setRange(-180.0, 180.0);
    facingSpin->setDecimals(1);
    facingSpin->setSuffix(QStringLiteral("°"));
    facingSpin->setValue(double(t->rotation()));
    facingSpin->setObjectName("towerFacing");
    facingSpin->setToolTip(tr("Turned about its middle; what is on its shelves turns with it"));
    form->addRow(tr("Facing:"), facingSpin);

    /* Faces: opaque panels on its sides -- a black facade, or a printed one --
       on the sides ticked, over the stretch of its height given. */
    /* Two lines: on one, the editor's left column was wider than a laptop
       has room for (UX-34). */
    QWidget *facesRow = new QWidget(&dlg);
    QVBoxLayout *facesCol = new QVBoxLayout(facesRow);
    facesCol->setContentsMargins(0, 0, 0, 0);
    QHBoxLayout *facesLay = new QHBoxLayout;
    QHBoxLayout *facesRangeLay = new QHBoxLayout;
    facesCol->addLayout(facesLay);
    facesCol->addLayout(facesRangeLay);
    QCheckBox *facesCb = new QCheckBox(tr("Faces"), facesRow);
    facesCb->setChecked(t->hasFaces());
    facesCb->setToolTip(tr("Opaque panels over the tower's sides"));
    QColor *facesColour = new QColor(t->facesColour());
    ColourSwatchButton *facesColourBtn = new ColourSwatchButton(*facesColour, tr("Faces colour"), facesRow);
    facesColourBtn->setResetColour(QColor(24, 24, 26));
    facesColourBtn->setToolTip(tr("The panels' colour"));
    QDoubleSpinBox *facesFromSpin = mkSpin(t->facesFrom(), 0.0, hMax);
    QDoubleSpinBox *facesToSpin = mkSpin(t->facesTo(), 0.0, hMax);
    facesFromSpin->setToolTip(tr("How high the panels start"));
    facesToSpin->setToolTip(tr("How high they go -- its top covers the whole tower"));
    facesLay->addWidget(facesCb);
    facesLay->addWidget(facesColourBtn);
    facesLay->addStretch(1);
    facesRangeLay->addWidget(new QLabel(tr("from"), facesRow));
    facesRangeLay->addWidget(facesFromSpin, 1);
    facesRangeLay->addWidget(new QLabel(tr("to"), facesRow));
    facesRangeLay->addWidget(facesToSpin, 1);
    form->addRow(tr("Faces:"), facesRow);
    // Two by two: four in a row were cut to "Fro Bac Sta Sta" (UX-36).
    QWidget *sidesRow = new QWidget(&dlg);
    QGridLayout *sidesLay = new QGridLayout(sidesRow);
    sidesLay->setContentsMargins(0, 0, 0, 0);
    QList<QPair<QCheckBox *, int> > sideCbs;
    for (const auto &sd : { qMakePair(tr("Front"), int(Tower::FrontSide)),
                            qMakePair(tr("Back"), int(Tower::BackSide)),
                            qMakePair(tr("Stage left"), int(Tower::LeftSide)),
                            qMakePair(tr("Stage right"), int(Tower::RightSide)) })
    {
        QCheckBox *cb = new QCheckBox(sd.first, sidesRow);
        cb->setChecked(t->facesSides() & sd.second);
        sidesLay->addWidget(cb, sideCbs.size() / 2, sideCbs.size() % 2);
        sideCbs << qMakePair(cb, sd.second);
    }
    sidesLay->setColumnStretch(2, 1);
    form->addRow(tr("On sides:"), sidesRow);
    QString *facesPattern = new QString(t->facesPattern());
    float *facesOpacity = new float(t->facesPatternOpacity());
    std::function<void()> applyFaces;               // set below, once the canvas exists
    QWidget *facesPatternRow = makePatternPicker(&dlg, facesPattern, facesOpacity, [&applyFaces]() {
        if (applyFaces) applyFaces();
    });
    form->addRow(tr("Printed:"), facesPatternRow);
    vl->addLayout(form);

    // Shelves — a list of heights the user can add / remove.
    vl->addWidget(new QLabel(tr("Shelves (height above floor):"), &dlg));
    QListWidget *shelfList = new QListWidget(&dlg);
    shelfList->setToolTip(tr("Double-click a shelf to edit its height."));
    auto reloadShelves = [&]() {
        shelfList->clear();
        for (int i = 0; i < t->shelfCount(); ++i)
            shelfList->addItem(tr("Shelf %1  —  %2").arg(i + 1)
                .arg(MeasurementUnits::formatMetres(double(t->shelfHeight(i)))));
    };
    reloadShelves();
    vl->addWidget(shelfList);

    QHBoxLayout *shelfBtns = new QHBoxLayout;
    QDoubleSpinBox *newShelf = new FeetInchesSpinBox(isFeet, &dlg);
    newShelf->setRange(0.0, hMax);
    newShelf->setValue(1.0 * toDisp);
    // Room for a height with a fraction ("3' 3 3/8\""): sized for its range's
    // ends ("40'"), it showed "3' 3 3/" (UX-36).
    newShelf->setMinimumWidth(newShelf->sizeHint().width()
                              + newShelf->fontMetrics().horizontalAdvance(QStringLiteral(" 11 15/16\"")));
    QPushButton *addShelfBtn = new QPushButton(tr("Add Shelf"), &dlg);
    QPushButton *delShelfBtn = new QPushButton(tr("Remove Selected"), &dlg);
    shelfBtns->addWidget(newShelf);
    shelfBtns->addWidget(addShelfBtn);
    shelfBtns->addWidget(delShelfBtn);
    shelfBtns->addStretch(1);
    vl->addLayout(shelfBtns);
    connect(addShelfBtn, &QPushButton::clicked, &dlg, [&]() {
        t->addShelf(float(newShelf->value() * fromDisp)); reloadShelves();
    });
    connect(delShelfBtn, &QPushButton::clicked, &dlg, [&]() {
        if (shelfList->currentRow() >= 0) { t->removeShelf(shelfList->currentRow()); reloadShelves(); }
    });

    vl->addStretch();

    // Canvas-centric object editor body; geometry form is its collapsible left.
    StructureStudioView *view = nullptr;
    QWidget *bodyPane = makeStudioPane(&dlg, 1 /*Tower*/, tid, geomW, &view);
    auto applyLive = [&]() {
        t->setName(nameEdit->text());
        t->setOriginX(float(oxSpin->value() * fromDisp));
        t->setOriginY(float(oySpin->value() * fromDisp));
        t->setWidth(float(wSpin->value() * fromDisp));
        t->setDepth(float(dSpin->value() * fromDisp));
        t->setHeight(float(hSpin->value() * fromDisp));
        m_props->turnTower(t->id(), float(facingSpin->value()));
        if (view) view->reload();
    };
    for (QDoubleSpinBox *sp : { oxSpin, oySpin, wSpin, dSpin, hSpin, facingSpin })
        connect(sp, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &dlg,
                [applyLive](double){ applyLive(); });
    connect(nameEdit, &QLineEdit::textChanged, &dlg, [applyLive](const QString &){ applyLive(); });
    // Shelf add/remove already mutate the tower live — also refresh the canvas.
    connect(addShelfBtn, &QPushButton::clicked, &dlg, [view]() { if (view) view->reload(); });
    connect(delShelfBtn, &QPushButton::clicked, &dlg, [view]() { if (view) view->reload(); });
    // Double-click a shelf row to edit its height in place (Tower::
    // setShelfHeight() -- doesn't reorder the list, so this can't reassign
    // which shelf any already-mounted fixture is on, unlike remove+re-add).
    connect(shelfList, &QListWidget::itemDoubleClicked, &dlg, [&, view](QListWidgetItem *) {
        const int row = shelfList->currentRow();
        if (row < 0) return;
        bool ok = false;
        const double z = LengthInputDialog::getMetres(&dlg, tr("Edit Shelf Height"),
            tr("Height above floor:"), double(t->shelfHeight(row)),
            0.0, hMax * fromDisp, &ok);
        if (!ok) return;
        t->setShelfHeight(row, float(z));
        reloadShelves();
        if (view) view->reload();
    });

    // The faces apply live, so the canvas shows them as they are set.
    applyFaces = [=]() {
        t->setFaces(facesCb->isChecked());
        int sides = 0;
        for (const auto &sc : sideCbs)
            if (sc.first->isChecked())
                sides |= sc.second;
        t->setFacesSides(sides);
        t->setFacesColour(*facesColour);
        const float to = float(facesToSpin->value() * fromDisp);
        t->setFacesRange(float(facesFromSpin->value() * fromDisp),
                         qAbs(to - t->height()) < 1e-3f ? -1.0f : to);     // its top: follows the height
        t->setFacesPattern(*facesPattern);
        t->setFacesPatternOpacity(*facesOpacity);
        const bool on = facesCb->isChecked();
        for (QWidget *w : { static_cast<QWidget *>(facesColourBtn), static_cast<QWidget *>(facesFromSpin),
                            static_cast<QWidget *>(facesToSpin), sidesRow, facesPatternRow })
            w->setEnabled(on);
        if (view) view->reload();
        m_graphicsView->updatePlatforms();
    };
    for (QWidget *w : { static_cast<QWidget *>(facesColourBtn), static_cast<QWidget *>(facesFromSpin),
                        static_cast<QWidget *>(facesToSpin), sidesRow, facesPatternRow })
        w->setEnabled(t->hasFaces());
    connect(facesCb, &QCheckBox::toggled, &dlg, [&applyFaces](bool) { applyFaces(); });
    for (QDoubleSpinBox *sp : { facesFromSpin, facesToSpin })
        connect(sp, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &dlg,
                [&applyFaces](double) { applyFaces(); });
    for (const auto &sc : sideCbs)
        connect(sc.first, &QCheckBox::toggled, &dlg, [&applyFaces](bool) { applyFaces(); });
    connect(facesColourBtn, &ColourSwatchButton::colourChanged, &dlg,
            [facesColour, &applyFaces](const QColor &c) {
        *facesColour = c;
        applyFaces();
    });

    QDialogButtonBox *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    QVBoxLayout *dlgL = new QVBoxLayout(&dlg);
    dlgL->addWidget(bodyPane, 1);
    dlgL->addWidget(bb);
    dlg.resize(940, 560);
    holdWhileLocked(&dlg, bb, QStringLiteral("tower"), tid, t->name(),
                    { oxSpin, oySpin, wSpin, dSpin, hSpin, facingSpin }, view);
    if (dlg.exec() != QDialog::Accepted)
    {
        edit.cancel();
        delete facesColour;
        delete facesPattern;
        delete facesOpacity;
        return;
    }
    delete facesColour;
    delete facesPattern;
    delete facesOpacity;

    t->setName(nameEdit->text());
    t->setOriginX(float(oxSpin->value() * fromDisp));
    t->setOriginY(float(oySpin->value() * fromDisp));
    t->setWidth(float(wSpin->value() * fromDisp));
    t->setDepth(float(dSpin->value() * fromDisp));
    t->setHeight(float(hSpin->value() * fromDisp));

    m_graphicsView->updatePlatforms();
    foreach (Fixture *fx, m_doc->fixtures())
        if (m_props->fixtureRigProps(fx->id()).towerId == tid)
            m_graphicsView->updateFixture(fx->id());
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();
    edit.accept();
}

void Monitor::slotAddElectric()
{
    quint32 layer = 0;
    if (!askPlacementLayer(&layer))
    {
        return;
    }
    RigStep step(m_graphicsView);       // it and its editor: one undo step
    Pipe *b = m_props->addPipe();
    b->setName(tr("Electric %1").arg(b->id() + 1));
    b->setOrientation(Pipe::Horizontal);
    b->setLength(2.0f);       // ~6-7 ft run
    b->setBaseZ(3.0f);        // overhead hang height
    b->setRunAngle(0.0f);     // runs stage left-right
    b->setBaseRadius(0.0f);   // no stand

    QPointF mm = m_graphicsView->pixelsToRealPosition(
        m_pendingAddScenePos.x(), m_pendingAddScenePos.y());
    b->setOriginX(float(mm.x() / 1000.0));
    b->setOriginY(float(mm.y() / 1000.0));
    b->setLayerId(layer);

    m_graphicsView->updatePlatforms();
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();

    m_addingItem = qMakePair(QStringLiteral("pipe"), b->id());
    slotEditPipe(b->id());
    m_addingItem = QPair<QString, quint32>();
}

void Monitor::slotAddPlatform()
{
    quint32 layer = 0;
    if (!askPlacementLayer(&layer))
    {
        return;
    }
    RigStep step(m_graphicsView);       // it and its editor: one undo step
    StagePlatform *p = m_props->addPlatform();
    p->setName(tr("Platform %1").arg(p->id() + 1));

    // Place new platform near the pending add position (from context-menu click),
    // or at stage centre if invoked from the toolbar.
    QPointF mm = m_graphicsView->pixelsToRealPosition(
        m_pendingAddScenePos.x(), m_pendingAddScenePos.y());
    p->setOriginX(float(mm.x() / 1000.0));
    p->setOriginY(float(mm.y() / 1000.0));
    p->setLayerId(layer);   // land on the selected layer

    m_graphicsView->updatePlatforms();
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();

    m_addingItem = qMakePair(QStringLiteral("platform"), p->id());
    slotEditPlatform(p->id());
    m_addingItem = QPair<QString, quint32>();
}

void Monitor::slotAddSteps()
{
    quint32 layer = 0;
    if (!askPlacementLayer(&layer))
    {
        return;
    }
    /* "Steps as a stage feature .. count, rise, run and width. Default 8"
       rise with 8" run and 2 steps for a total 16" high and 3' wide." A
       platform with a stepped shape, so it drags, locks, layers, carries
       fixtures and catches light like any other deck. */
    RigStep step(m_graphicsView);       // it and its editor: one undo step
    StagePlatform *p = m_props->addPlatform();
    p->setName(tr("Steps %1").arg(p->id() + 1));
    p->setSteps(2, 0.2032f, 0.2032f, 0.9144f, StagePlatform::ClimbUpstage);

    QPointF mm = m_graphicsView->pixelsToRealPosition(
        m_pendingAddScenePos.x(), m_pendingAddScenePos.y());
    p->setOriginX(float(mm.x() / 1000.0));
    p->setOriginY(float(mm.y() / 1000.0));
    p->setLayerId(layer);

    m_graphicsView->updatePlatforms();
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();

    m_addingItem = qMakePair(QStringLiteral("platform"), p->id());
    slotEditPlatform(p->id());
    m_addingItem = QPair<QString, quint32>();
}

void Monitor::slotAddBox()
{
    quint32 layer = 0;
    if (!askPlacementLayer(&layer))
    {
        return;
    }
    /* "A new prop like step .. called box. that we can put leds on the front
       and it will have a clear top." A platform that is a Box, so it drags,
       turns, locks, layers, stacks on a deck and carries fixtures like the
       steps beside it; 2' x 2' x 18" is a box a performer stands on or
       behind. Stackable, so it can be dragged onto a riser. */
    RigStep step(m_graphicsView);       // it and its editor: one undo step
    StagePlatform *p = m_props->addPlatform();
    p->setName(tr("Box %1").arg(p->id() + 1));
    p->setWidth(0.6096f);
    p->setDepth(0.6096f);
    p->setHeight(0.4572f);
    p->setPropBox(true);
    p->setStackable(true);

    QPointF mm = m_graphicsView->pixelsToRealPosition(
        m_pendingAddScenePos.x(), m_pendingAddScenePos.y());
    p->setOriginX(float(mm.x() / 1000.0));
    p->setOriginY(float(mm.y() / 1000.0));
    p->setLayerId(layer);

    m_graphicsView->updatePlatforms();
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();

    m_addingItem = qMakePair(QStringLiteral("platform"), p->id());
    slotEditPlatform(p->id());
    m_addingItem = QPair<QString, quint32>();
}

void Monitor::slotEditPipe(quint32 bid)
{
    Pipe *b = m_props->pipe(bid);
    if (!b) return;
    RigEditSession edit(this);

    const bool isFeet = FeetInchesSpinBox::valuesInFeet();   // the fields' numbers; shown in Settings > Units
    const double toDisp   = isFeet ? 3.28084 : 1.0;
    const double fromDisp = isFeet ? (1.0 / 3.28084) : 1.0;
    const double posR = isFeet ? 164.0 : 50.0;
    const double hMax = isFeet ? 66.0 : 20.0;


    QDialog dlg(this);
    const bool horiz = (b->orientation() == Pipe::Horizontal);
    dlg.setWindowTitle(tr("Lighting Studio Editor — Boom %1").arg(b->name()));
    QWidget *geomW = new QWidget(&dlg);
    QVBoxLayout *vl = new QVBoxLayout(geomW);
    QFormLayout *form = new QFormLayout;

    QLineEdit *nameEdit = new QLineEdit(b->name(), &dlg);
    form->addRow(tr("Name:"), nameEdit);

    auto mkSpin = [&](double val, double lo, double hi) {
        QDoubleSpinBox *s = new FeetInchesSpinBox(isFeet, &dlg);
        s->setRange(lo, hi);
        s->setValue(val * toDisp); return s;
    };
    QDoubleSpinBox *oxSpin = mkSpin(b->originX(), -posR, posR);
    QDoubleSpinBox *oySpin = mkSpin(b->originY(), -posR, posR);
    QDoubleSpinBox *hSpin  = mkSpin(b->height(), 0.1, hMax);
    QDoubleSpinBox *bzSpin = mkSpin(b->baseZ(), 0.0, hMax);
    form->addRow(tr("Position X:"), oxSpin);
    form->addRow(tr("Position Y:"), oySpin);
    form->addRow(horiz ? tr("Run length:") : tr("Pipe height:"), hSpin);

    // Horizontal run direction (electric) — degrees, 0 = stage left-right.
    QDoubleSpinBox *runSpin = new QDoubleSpinBox(&dlg);
    runSpin->setRange(-180, 180); runSpin->setDecimals(0); runSpin->setSuffix(QStringLiteral("°"));
    runSpin->setValue(double(b->runAngle()));
    if (horiz)
        form->addRow(tr("Run angle:"), runSpin);
    else
        runSpin->hide();            // not in the form: it sat over the Geometry box's title

    // Crossbar on a boom: how far up the parent boom it attaches. When set, the
    // base position/stand/truss controls below are derived and don't apply.
    const bool barOnPipe = b->isBarOnPipe();
    QDoubleSpinBox *upBoomSpin = nullptr;
    QDoubleSpinBox *crossbarStandoffSpin = nullptr;
    if (barOnPipe)
    {
        Pipe *pp = m_props->pipe(b->parentPipeId());
        const double maxUp = pp ? double(pp->length()) : hMax * fromDisp;
        upBoomSpin = mkSpin(b->parentPipeOffset(), 0.0, maxUp * toDisp);
        form->addRow(tr("Height up boom:"), upBoomSpin);

        // Sideways clearance from the boom's own point in Top view (the
        // Pipe analogue of a Truss bar's "standoff" field) -- without it, a
        // crossbar renders exactly on top of its own boom with no way to
        // tell them apart (docs/dev/WORKFLOW-SUBTLETIES.md #14).
        crossbarStandoffSpin = mkSpin(b->crossbarStandoff(), 0.0, isFeet ? 6.6 : 2.0);
        crossbarStandoffSpin->setToolTip(tr("How far this crossbar sits clear of its own "
                                            "boom in the plan view. 0 puts it exactly on "
                                            "the boom's own point, indistinguishable from it."));
        form->addRow(tr("Standoff from boom:"), crossbarStandoffSpin);
    }
    form->addRow(tr("Base height (Z):"), bzSpin);

    QCheckBox *standChk = new QCheckBox(tr("On a stand (base)"), &dlg);
    standChk->setChecked(b->hasStand());
    QDoubleSpinBox *brSpin = mkSpin(b->hasStand() ? b->baseRadius() : 0.4f, 0.05, isFeet ? 6.6 : 2.0);
    brSpin->setEnabled(b->hasStand());
    connect(standChk, &QCheckBox::toggled, brSpin, &QWidget::setEnabled);
    form->addRow(QString(), standChk);
    form->addRow(tr("Base radius:"), brSpin);

    // Hang from a truss (drop-arm): base is derived from the truss, pipe hangs
    // below the attach point; overrides position/stand.
    QComboBox *trussCombo = new QComboBox(&dlg);
    trussCombo->addItem(tr("(free-standing)"), quint32(Truss::invalidId()));
    foreach (Truss *t, m_props->trusses())
    {
        if (t == NULL || t->isChildBar())
            continue;
        trussCombo->addItem(t->name().isEmpty() ? tr("Truss %1").arg(t->id()) : t->name(), t->id());
        if (t->id() == b->parentTrussId())
            trussCombo->setCurrentIndex(trussCombo->count() - 1);
    }
    form->addRow(tr("Hang from truss:"), trussCombo);
    QDoubleSpinBox *trussOffSpin = mkSpin(b->trussOffset(), 0.0, isFeet ? 200.0 : 60.0);
    form->addRow(tr("Along truss:"), trussOffSpin);

    // Stand on a Stand object (base derived from the stand top).
    QComboBox *standCombo = new QComboBox(&dlg);
    standCombo->addItem(tr("(free / own base)"), quint32(Stand::invalidId()));
    foreach (Stand *st, m_props->stands())
    {
        standCombo->addItem(st->name().isEmpty() ? tr("Stand %1").arg(st->id()) : st->name(), st->id());
        if (st->id() == b->standId())
            standCombo->setCurrentIndex(standCombo->count() - 1);
    }
    form->addRow(tr("On stand:"), standCombo);

    // Where up the stand the pipe/bar clamps. Off = at the stand top; on = at an
    // explicit height along the post (a bar clamped part-way up a stand).
    QCheckBox *standHtChk = new QCheckBox(tr("Clamp part-way up the stand"), &dlg);
    standHtChk->setChecked(b->hasStandOffset());
    QDoubleSpinBox *standHtSpin = mkSpin(b->hasStandOffset() ? b->standOffset() : b->baseZ(),
                                         0.0, hMax);
    standHtSpin->setEnabled(b->hasStandOffset());
    connect(standHtChk, &QCheckBox::toggled, standHtSpin, &QWidget::setEnabled);
    form->addRow(QString(), standHtChk);
    form->addRow(tr("Height up stand:"), standHtSpin);
    vl->addLayout(form);

    // Fixtures mounted on this pipe — per-fixture height up the pipe + facing angle.
    QList<quint32> mounted;
    foreach (Fixture *fx, m_doc->fixtures())
        if (fx != NULL && m_props->fixtureRigProps(fx->id()).pipeId == bid)
            mounted << fx->id();

    QList<QDoubleSpinBox *> offSpins, angSpins;
    if (!mounted.isEmpty())
    {
        /* Up a boom, along a house electric: each fixture at its own place on
           it, no further than the pipe goes. */
        const bool across = !b->isVertical();
        vl->addWidget(new QLabel(across ? tr("Fixtures on this pipe (distance along the pipe · facing):")
                                        : tr("Fixtures on this pipe (height up the pipe · facing):"), &dlg));
        QTableWidget *tbl = new QTableWidget(mounted.size(), 3, &dlg);
        tbl->setObjectName(QStringLiteral("pipeFixtures"));
        tbl->setHorizontalHeaderLabels(QStringList() << tr("Fixture")
                                       << (across ? tr("Along") : tr("Height")) << tr("Angle"));
        tbl->verticalHeader()->setVisible(false);
        tbl->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
        for (int i = 0; i < mounted.size(); ++i)
        {
            Fixture *fx = m_doc->fixture(mounted[i]);
            FixtureRigProps rp = m_props->fixtureRigProps(mounted[i]);
            QTableWidgetItem *ni = new QTableWidgetItem(fx ? fx->name() : QString::number(mounted[i]));
            ni->setFlags(ni->flags() & ~Qt::ItemIsEditable);
            tbl->setItem(i, 0, ni);
            QDoubleSpinBox *os = new FeetInchesSpinBox(isFeet, tbl);
            os->setRange(0.0, qMax(0.1, double(b->length()) * toDisp));
            os->setValue(double(rp.pipeOffset) * toDisp);
            tbl->setCellWidget(i, 1, os); offSpins << os;
            QDoubleSpinBox *as = new QDoubleSpinBox(tbl);
            as->setRange(-180, 180); as->setDecimals(0); as->setSuffix(QStringLiteral("°"));
            as->setValue(double(rp.pipeAngle));
            tbl->setCellWidget(i, 2, as); angSpins << as;
        }
        vl->addWidget(tbl);
    }

    vl->addStretch();

    // Canvas-centric object editor body; geometry form is its collapsible left.
    StructureStudioView *view = nullptr;
    QWidget *bodyPane = makeStudioPane(&dlg, 4 /*Pipe*/, bid, geomW, &view);
    auto applyLive = [&]() {
        b->setName(nameEdit->text());
        b->setOriginX(float(oxSpin->value() * fromDisp));
        b->setOriginY(float(oySpin->value() * fromDisp));
        b->setHeight(float(hSpin->value() * fromDisp));
        b->setBaseZ(float(bzSpin->value() * fromDisp));
        b->setRunAngle(float(runSpin->value()));
        m_props->recomputeChildTrusses();
        if (view) view->reload();
    };
    for (QDoubleSpinBox *sp : { oxSpin, oySpin, hSpin, bzSpin, runSpin })
        connect(sp, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &dlg,
                [applyLive](double){ applyLive(); });
    connect(nameEdit, &QLineEdit::textChanged, &dlg, [applyLive](const QString &){ applyLive(); });

    QDialogButtonBox *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    QVBoxLayout *dlgL = new QVBoxLayout(&dlg);
    dlgL->addWidget(bodyPane, 1);
    dlgL->addWidget(bb);
    dlg.resize(940, 560);

    holdWhileLocked(&dlg, bb, QStringLiteral("pipe"), bid, b->name(),
                    { oxSpin, oySpin, hSpin, bzSpin, runSpin, upBoomSpin, crossbarStandoffSpin, standChk, brSpin, trussCombo, trussOffSpin, standCombo, standHtChk, standHtSpin }, view);
    if (dlg.exec() != QDialog::Accepted)
    {
        edit.cancel();
        return;
    }

    b->setName(nameEdit->text());
    b->setOriginX(float(oxSpin->value() * fromDisp));
    b->setOriginY(float(oySpin->value() * fromDisp));
    b->setHeight(float(hSpin->value() * fromDisp));
    b->setBaseZ(float(bzSpin->value() * fromDisp));
    b->setBaseRadius(standChk->isChecked() ? float(brSpin->value() * fromDisp) : 0.0f);
    b->setRunAngle(float(runSpin->value()));

    const quint32 tid = trussCombo->currentData().toUInt();
    if (tid != Truss::invalidId())
    {
        b->setParentTrussId(tid);
        b->setTrussOffset(float(trussOffSpin->value() * fromDisp));
    }
    else
    {
        b->setParentTrussId(Truss::invalidId());
    }
    b->setStandId(standCombo->currentData().toUInt());   // invalid = free
    // <0 sentinel = mount at the stand top; else an explicit height up the post.
    b->setStandOffset(standHtChk->isChecked()
                          ? float(standHtSpin->value() * fromDisp) : -1.0f);
    if (barOnPipe && upBoomSpin != nullptr)
        b->setParentPipeOffset(float(upBoomSpin->value() * fromDisp));
    if (barOnPipe && crossbarStandoffSpin != nullptr)
        b->setCrossbarStandoff(float(crossbarStandoffSpin->value() * fromDisp));
    // Stands first, then truss-hung + bars-on-pipes derive from their parents.
    m_props->recomputeChildTrusses();

    for (int i = 0; i < mounted.size(); ++i)
    {
        FixtureRigProps rp = m_props->fixtureRigProps(mounted[i]);
        rp.pipeOffset = float(offSpins[i]->value() * fromDisp);
        rp.pipeAngle  = float(angSpins[i]->value());
        m_props->setFixtureRigProps(mounted[i], rp);
    }

    m_graphicsView->updatePlatforms();   // refresh the pipe item
    foreach (quint32 fid, mounted)
        m_graphicsView->updateFixture(fid);
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();
    edit.accept();
}

void Monitor::slotEditPlatform(quint32 pid)
{
    StagePlatform *p = m_props->platform(pid);
    if (!p) return;
    RigEditSession edit(this);


    QDialog dlg(this);
    dlg.setWindowTitle(p->isPropBox() ? tr("Lighting Studio Editor — Box %1").arg(p->name())
                       : p->isSteps() ? tr("Lighting Studio Editor — Steps %1").arg(p->name())
                                      : tr("Lighting Studio Editor — Riser %1").arg(p->name()));
    // A fountain's base is the fountain's editor (FOUNTAIN_WAND.md).
    const Fountain::Parts fountain = Fountain::ofBase(m_props, pid);
    if (fountain.isValid())
        dlg.setWindowTitle(tr("Lighting Studio Editor — %1").arg(m_props->group(fountain.groupId).name));

    QWidget *geomW = new QWidget(&dlg);
    QVBoxLayout *vl   = new QVBoxLayout(geomW);
    QFormLayout *form = new QFormLayout;

    QLineEdit *nameEdit = new QLineEdit(p->name(), &dlg);
    form->addRow(tr("Name:"), nameEdit);

    const bool isFeet_p = FeetInchesSpinBox::valuesInFeet();   // the fields' numbers; shown in Settings > Units
    const double toDisp_p   = isFeet_p ? 3.28084 : 1.0;
    const double fromDisp_p = isFeet_p ? (1.0 / 3.28084) : 1.0;
    const double posRange_p = isFeet_p ? 164.0 : 50.0;
    const double sizeMax_p  = isFeet_p ? 328.0 : 100.0;
    const double hMax_p     = isFeet_p ? 32.8  : 10.0;

    QDoubleSpinBox *oxSpin = new FeetInchesSpinBox(isFeet_p, &dlg);
    oxSpin->setRange(-posRange_p, posRange_p);
    oxSpin->setValue(double(p->originX()) * toDisp_p);
    form->addRow(tr("Origin X:"), oxSpin);

    QDoubleSpinBox *oySpin = new FeetInchesSpinBox(isFeet_p, &dlg);
    oySpin->setRange(-posRange_p, posRange_p);
    oySpin->setValue(double(p->originY()) * toDisp_p);
    form->addRow(tr("Origin Y:"), oySpin);

    // In feet mode these accept feet-and-inches (5' 6") or decimal feet (5.5).
    FeetInchesSpinBox *wSpin = new FeetInchesSpinBox(isFeet_p, &dlg);
    wSpin->setRange(0.1, sizeMax_p);
    wSpin->setValue(double(p->width()) * toDisp_p);
    form->addRow(tr("Width (X):"), wSpin);

    FeetInchesSpinBox *dSpin = new FeetInchesSpinBox(isFeet_p, &dlg);
    dSpin->setRange(0.1, sizeMax_p);
    dSpin->setValue(double(p->depth()) * toDisp_p);
    form->addRow(tr("Depth (Y):"), dSpin);

    FeetInchesSpinBox *hSpin = new FeetInchesSpinBox(isFeet_p, &dlg);
    hSpin->setRange(0.0, hMax_p);
    hSpin->setValue(double(p->height()) * toDisp_p);
    form->addRow(tr("Height:"), hSpin);

    FeetInchesSpinBox *curveSpin = new FeetInchesSpinBox(isFeet_p, &dlg);
    curveSpin->setRange(0.0, sizeMax_p / 2.0);
    curveSpin->setValue(double(p->frontCurve()) * toDisp_p);
    curveSpin->setObjectName("platformFrontCurve");
    curveSpin->setToolTip(tr("A rounded front: how far the middle of the downstage edge reaches past "
                             "its corners (0 is square; half the width is a half circle). The depth "
                             "is measured at the middle."));
    form->addRow(tr("Front curve:"), curveSpin);

    QDoubleSpinBox *facingSpin = new QDoubleSpinBox(&dlg);
    facingSpin->setRange(-180.0, 180.0);
    facingSpin->setDecimals(1);
    facingSpin->setSuffix(QStringLiteral("°"));
    facingSpin->setValue(double(p->rotation()));
    facingSpin->setObjectName("platformFacing");
    facingSpin->setToolTip(tr("Turned about its middle; what stands on it and what is fixed "
                              "to its faces turn with it"));
    form->addRow(tr("Facing:"), facingSpin);

    /* A flight of steps: count, rise, run and width say it all, and the box
       above follows from them (read-only while it is steps). */
    /* A Box is a third shape: square, a clear top, LEDs across its front
       (a strip's Pixel path), which the Top and Front curve rows then are not. */
    QComboBox *shapeCombo = new QComboBox(&dlg);
    shapeCombo->setObjectName(QStringLiteral("platformShape"));
    shapeCombo->addItem(tr("Platform"), int(StagePlatform::BoxShape));
    shapeCombo->addItem(tr("Steps"), int(StagePlatform::StepsShape));
    shapeCombo->addItem(tr("Box"), 2);
    shapeCombo->setToolTip(tr("Platform: a deck. Steps: a flight of steps. Box: a prop with a clear "
                              "top and a front you can lay LEDs across (a strip's Pixel path)"));
    shapeCombo->setCurrentIndex(p->isPropBox() ? 2 : p->isSteps() ? 1 : 0);
    form->insertRow(1, tr("Shape:"), shapeCombo);
    QSpinBox *countSpin = new QSpinBox(&dlg);
    countSpin->setRange(1, 60);
    countSpin->setValue(p->stepCount());
    form->addRow(tr("Steps:"), countSpin);
    FeetInchesSpinBox *riseSpin = new FeetInchesSpinBox(isFeet_p, &dlg);
    riseSpin->setRange(0.01, hMax_p);
    riseSpin->setValue(double(p->stepRise()) * toDisp_p);
    riseSpin->setToolTip(tr("Height of each step"));
    form->addRow(tr("Rise:"), riseSpin);
    FeetInchesSpinBox *runSpin = new FeetInchesSpinBox(isFeet_p, &dlg);
    runSpin->setRange(0.01, sizeMax_p);
    runSpin->setValue(double(p->stepRun()) * toDisp_p);
    runSpin->setToolTip(tr("Depth of each tread"));
    form->addRow(tr("Run:"), runSpin);
    FeetInchesSpinBox *stepWSpin = new FeetInchesSpinBox(isFeet_p, &dlg);
    stepWSpin->setRange(0.1, sizeMax_p);
    stepWSpin->setValue(double(p->isSteps() ? p->stepWidth() : p->width()) * toDisp_p);
    stepWSpin->setToolTip(tr("Across the treads"));
    form->addRow(tr("Step width:"), stepWSpin);
    QComboBox *climbCombo = new QComboBox(&dlg);
    climbCombo->addItem(tr("Upstage (bottom step downstage)"), int(StagePlatform::ClimbUpstage));
    climbCombo->addItem(tr("Downstage"), int(StagePlatform::ClimbDownstage));
    climbCombo->addItem(tr("Stage left"), int(StagePlatform::ClimbStageLeft));
    climbCombo->addItem(tr("Stage right"), int(StagePlatform::ClimbStageRight));
    climbCombo->setCurrentIndex(climbCombo->findData(int(p->stepsClimb())));
    climbCombo->setToolTip(tr("Which way you walk going up"));
    form->addRow(tr("Climb toward:"), climbCombo);
    auto showShape = [form, shapeCombo, countSpin, riseSpin, runSpin, stepWSpin, climbCombo,
                      wSpin, dSpin, hSpin, curveSpin]() {
        const bool steps = shapeCombo->currentIndex() == 1;
        const bool box = shapeCombo->currentIndex() == 2;
        curveSpin->setVisible(!steps && !box);
        if (QWidget *l = form->labelForField(curveSpin)) l->setVisible(!steps && !box);
        for (QWidget *w : { (QWidget *)countSpin, (QWidget *)riseSpin, (QWidget *)runSpin,
                            (QWidget *)stepWSpin, (QWidget *)climbCombo })
        {
            w->setVisible(steps);
            if (QWidget *l = form->labelForField(w)) l->setVisible(steps);
        }
        for (QWidget *w : { (QWidget *)wSpin, (QWidget *)dSpin, (QWidget *)hSpin })
            w->setEnabled(!steps);
    };
    showShape();

    // Color picker row
    QColor curColor = p->color().isValid() ? p->color() : QColor(80, 120, 200);
    ColourSwatchButton *colorBtn = new ColourSwatchButton(curColor, tr("Platform colour"), &dlg);
    colorBtn->setResetColour(QColor(80, 120, 200));
    QColor chosenColor = curColor;
    connect(colorBtn, &ColourSwatchButton::colourChanged, &dlg, [&](const QColor &c) {
        chosenColor = c;
        /* Applied straight away, like the size spin boxes and the two
           checkboxes in this same dialog: the platform on the canvas shows it
           while it can still be compared against the stage. Cancel puts it
           back with the rest (RigEditSession). */
        p->setColor(c);
        m_graphicsView->updatePlatforms();
        m_doc->setModified();
    });
    form->addRow(tr("Colour:"), colorBtn);
    /* What it really looks like on the rig: the plot colour above tells
       decks apart on the plan; the rig views draw its paint (stage black
       unless set). */
    ColourSwatchButton *finishBtn = new ColourSwatchButton(p->finish(), tr("Finish on the rig"), &dlg);
    finishBtn->setObjectName(QStringLiteral("platformFinish"));
    finishBtn->setResetColour(StagePlatform::defaultFinish());
    finishBtn->setToolTip(tr("What it is painted: the Lighting Studio's planes and the Rig Overview draw it "
                             "in this, lit by the rig. Colour above is only the plot's, to tell decks apart. "
                             "Stage black unless set"));
    connect(finishBtn, &ColourSwatchButton::colourChanged, &dlg, [&](const QColor &c) {
        p->setFinish(c == StagePlatform::defaultFinish() ? QColor() : c);
        m_doc->setModified();
    });
    form->addRow(tr("Finish (rig):"), finishBtn);

    /* What the deck is made of. A clear top is why you would rig fixtures
       INSIDE a step at all: they show through it and their light goes up. */
    QComboBox *topCombo = new QComboBox(&dlg);
    topCombo->addItem(tr("Solid"), int(StagePlatform::SolidTop));
    topCombo->addItem(tr("Clear (lights inside show through)"), int(StagePlatform::ClearTop));
    topCombo->addItem(tr("Open frame (no top)"), int(StagePlatform::OpenTop));
    topCombo->setCurrentIndex(topCombo->findData(int(p->topMaterial())));
    topCombo->setToolTip(tr("A clear or open top lets fixtures rigged inside the "
                            "step be seen, and their light broadcast up. The "
                            "fixtures also need their Placement set to "
                            "\"Inside\" — otherwise they sit on the deck."));
    form->addRow(tr("Top:"), topCombo);
    connect(topCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg,
            [p, this, topCombo](int) {
        p->setTopMaterial(StagePlatform::TopMaterial(topCombo->currentData().toInt()));
        m_doc->setModified();
        m_graphicsView->updatePlatforms();
    });

    // No-overlap collision properties.
    // Short words, the rest in the tooltips: the long ones were cut (UX-34).
    QCheckBox *solidChk = new QCheckBox(tr("Solid (no overlap)"), &dlg);
    solidChk->setChecked(p->solid());
    /* Say what this is NOT: it reads like "is this thing solid or hollow", and
       it is only about whether two platforms may be dragged through each other.
       To rig a light inside a step you set the fixture's Placement, not this. */
    solidChk->setToolTip(tr("Solid: it can't overlap other solid platforms. "
                            "A layout rule only: it stops two solid platforms "
                            "being dragged through each other. It does not make "
                            "the step hollow — to rig a fixture inside one, set "
                            "that fixture's Placement to \"Inside\"."));
    form->addRow(tr("Collision:"), solidChk);
    QCheckBox *stackChk = new QCheckBox(tr("Stackable (sits on top)"), &dlg);
    stackChk->setChecked(p->stackable());
    stackChk->setToolTip(tr("Stackable: it may sit on top of another, a step or a riser. A stackable platform is exempt from the no-overlap rule, "
                            "so it can be placed on top of a solid deck."));
    form->addRow(QString(), stackChk);
    /* A fountain's flame: how high the silk rises above the inner wall's
       top, where it starts. Every flame in the fountain, live. */
    if (fountain.isValid())
    {
        QList<quint32> flames;
        foreach (quint32 fid, m_props->fixtureItemsID())
            if (m_props->fixtureGroup(fid) == fountain.groupId && Fountain::isFlame(m_doc->fixture(fid)))
                flames << fid;
        if (!flames.isEmpty())
        {
            FeetInchesSpinBox *fireSpin = new FeetInchesSpinBox(isFeet_p, &dlg);
            fireSpin->setObjectName(QStringLiteral("fountainFireHeight"));
            fireSpin->setRange(0.05 * toDisp_p, hMax_p);
            fireSpin->setValue(double(Fountain::flameHeight(m_doc, m_props, flames.first())) * toDisp_p);
            fireSpin->setToolTip(tr("How high the silk flame rises above the inner wall's top, "
                                    "where it starts"));
            form->addRow(tr("Fire height:"), fireSpin);
            connect(fireSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &dlg,
                    [this, flames, fromDisp_p](double v) {
                foreach (quint32 fid, flames)
                {
                    FixtureRigProps rp = m_props->fixtureRigProps(fid);
                    rp.flameHeight = float(v * fromDisp_p);
                    m_props->setFixtureRigProps(fid, rp);
                    m_graphicsView->updateFixture(fid);
                }
                m_doc->setModified();
            });
        }
    }
    connect(solidChk, &QCheckBox::toggled, &dlg, [p, this](bool on) {
        p->setSolid(on); m_doc->setModified();
    });
    connect(stackChk, &QCheckBox::toggled, &dlg, [p, this](bool on) {
        p->setStackable(on); m_doc->setModified();
    });

    vl->addLayout(form);
    vl->addStretch();
    // (The old "Edit fixtures in Studio…" button is gone — this editor IS the
    //  studio now: the fixture tree + canvas below handle layout in one window.)

    // Canvas-centric object editor body; geometry form is its collapsible left.
    StructureStudioView *view = nullptr;
    QWidget *bodyPane = makeStudioPane(&dlg, 3 /*Platform*/, pid, geomW, &view);
    bool applying = false;
    auto applyLive = [&]() {
        if (applying) return;
        applying = true;
        if (!nameEdit->text().trimmed().isEmpty()) p->setName(nameEdit->text().trimmed());
        p->setOriginX(float(oxSpin->value() * fromDisp_p));
        p->setOriginY(float(oySpin->value() * fromDisp_p));
        if (shapeCombo->currentIndex() == 1)
        {
            p->setSteps(countSpin->value(), float(riseSpin->value() * fromDisp_p),
                        float(runSpin->value() * fromDisp_p), float(stepWSpin->value() * fromDisp_p),
                        StagePlatform::Climb(climbCombo->currentData().toInt()));
            // The box follows the flight.
            for (QDoubleSpinBox *sp : { (QDoubleSpinBox *)wSpin, (QDoubleSpinBox *)dSpin,
                                        (QDoubleSpinBox *)hSpin })
                sp->blockSignals(true);
            wSpin->setValue(double(p->width()) * toDisp_p);
            dSpin->setValue(double(p->depth()) * toDisp_p);
            hSpin->setValue(double(p->height()) * toDisp_p);
            for (QDoubleSpinBox *sp : { (QDoubleSpinBox *)wSpin, (QDoubleSpinBox *)dSpin,
                                        (QDoubleSpinBox *)hSpin })
                sp->blockSignals(false);
        }
        else
        {
            p->setBoxShape();
            const bool box = shapeCombo->currentIndex() == 2;
            if (box != p->isPropBox())
            {
                p->setPropBox(box);
                const QSignalBlocker blockTop(topCombo);
                topCombo->setCurrentIndex(topCombo->findData(int(p->topMaterial())));
            }
            p->setWidth(float(wSpin->value() * fromDisp_p));
            p->setDepth(float(dSpin->value() * fromDisp_p));
            p->setHeight(float(hSpin->value() * fromDisp_p));
            p->setFrontCurve(float(curveSpin->value() * fromDisp_p));
        }
        m_props->turnPlatform(p->id(), float(facingSpin->value()));
        m_props->recomputeAnchoredFrames();
        m_graphicsView->updatePlatforms();
        m_graphicsView->refreshRiserFixtures();
        if (view) view->reload();
        applying = false;
    };
    for (QDoubleSpinBox *sp : { oxSpin, oySpin, (QDoubleSpinBox*)wSpin,
                                (QDoubleSpinBox*)dSpin, (QDoubleSpinBox*)hSpin,
                                (QDoubleSpinBox*)riseSpin, (QDoubleSpinBox*)runSpin,
                                (QDoubleSpinBox*)stepWSpin, (QDoubleSpinBox*)curveSpin, facingSpin })
        connect(sp, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &dlg,
                [applyLive](double){ applyLive(); });
    connect(countSpin, QOverload<int>::of(&QSpinBox::valueChanged), &dlg, [applyLive](int){ applyLive(); });
    connect(climbCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg,
            [applyLive](int){ applyLive(); });
    auto showTop = [form, topCombo, shapeCombo]() {
        const bool box = shapeCombo->currentIndex() == 2;   // a Box's top is clear
        topCombo->setVisible(!box);
        if (QWidget *l = form->labelForField(topCombo)) l->setVisible(!box);
    };
    showTop();
    connect(shapeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg,
            [applyLive, showShape, showTop](int){ showShape(); showTop(); applyLive(); });
    connect(nameEdit, &QLineEdit::textChanged, &dlg, [applyLive](const QString &){ applyLive(); });

    QDialogButtonBox *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    QVBoxLayout *dlgL = new QVBoxLayout(&dlg);
    dlgL->addWidget(bodyPane, 1);
    dlgL->addWidget(bb);
    dlg.resize(940, 560);

    holdWhileLocked(&dlg, bb, QStringLiteral("platform"), pid, p->name(),
                    { oxSpin, oySpin, wSpin, dSpin, hSpin, curveSpin, facingSpin, shapeCombo, countSpin, riseSpin, runSpin, stepWSpin, climbCombo }, view);
    if (dlg.exec() != QDialog::Accepted)
    {
        edit.cancel();
        return;
    }

    applyLive();      // shape, steps and box, as the dialog last showed them
    p->setColor(chosenColor);

    m_props->recomputeAnchoredFrames();           // slaved studio frames follow the move/resize
    m_graphicsView->updatePlatforms();
    m_graphicsView->refreshRiserFixtures();       // mounted + frame fixtures follow size/height
    if (m_layersPanel) m_layersPanel->reload();   // reflect the new name/colour in the tree
    m_doc->setModified();
    edit.accept();
}

void Monitor::slotCanvasContextMenu(QPointF scenePos)
{
    m_pendingAddScenePos = scenePos;
    QMenu menu(this);
    fillCanvasMenu(&menu, scenePos);
    menu.exec(QCursor::pos());
}

/* The empty plot's menu, laid out by the canon (ContextMenu): adding, then
   organising the selection, then the clipboard, deleting last. */
void Monitor::fillCanvasMenu(QMenu *out, QPointF scenePos)
{
    ContextMenu cm(out);
    /* Everything you can add, under one "Add here" -- the list had grown to
       ten entries at the top level and buried the things you do to what is
       already there. Grouped the way the plot is built: lights, then what
       holds them, then what they point at. */
    QMenu *addMenu = cm.addMenu(ContextMenu::Kind, tr("Add Here"));
    addMenu->addAction(QIcon(":/fixture.png"), tr("Fixture…"),
                       this, SLOT(slotAddFixture()));
    addMenu->addSeparator();
    addMenu->addAction(QIcon(":/group.png"), tr("Truss"),
                       this, SLOT(slotAddTruss()));
    addMenu->addAction(tr("Platform/Riser"),
                       this, SLOT(slotAddPlatform()));
    addMenu->addAction(tr("Steps"),
                       this, SLOT(slotAddSteps()));
    addMenu->addAction(tr("Box"),
                       this, SLOT(slotAddBox()));
    addMenu->addAction(tr("Boom"),
                       this, SLOT(slotAddPipe()));
    addMenu->addAction(tr("Electric"),
                       this, SLOT(slotAddElectric()));
    addMenu->addAction(tr("Stand"),
                       this, SLOT(slotAddStand()));
    addMenu->addAction(tr("Tower"),
                       this, SLOT(slotAddTower()));
    QMenu *sceneryMenu = addMenu->addMenu(tr("Scenery"));
    foreach (int kind, Scenery::kinds())
        sceneryMenu->addAction(Scenery::kindName(kind), this, [this, kind]() { slotAddScenery(kind); });
    sceneryMenu->addSeparator();
    sceneryMenu->addAction(tr("Number Line…"), this, [this]() { slotAddNumberLine(); });
    addMenu->addAction(tr("Fountain…"), this, [this]() { slotAddFountain(); });
    addMenu->addSeparator();
    addMenu->addAction(tr("Target Position"),
                       this, SLOT(slotAddTarget()));
    addMenu->addAction(tr("Target Line"),
                       this, SLOT(slotAddTargetLine()));
    addMenu->addAction(tr("Person"),
                       this, SLOT(slotAddPerson()));
    addMenu->addAction(tr("Performer Line…"),
                       this, SLOT(slotAddPerformerLine()));
    addMenu->addSeparator();
    addMenu->addAction(QIcon(":/image.png"), tr("Image"),
                       this, SLOT(slotAddImage()));
    addMenu->addAction(tr("Network Node"),
                       this, SLOT(slotAddNetworkNode()));

    /* Where the people stand now, kept as a blocking (BLOCKING.md): the
       crew's "store this formation". The plot then shows and moves it. */
    if (ShowFeatures::isOn(ShowFeatures::Blocking))
        cm.add(ContextMenu::Kind, BlockingView::saveActionText(), [this]() { saveBlockingFromPlot(); })
            ->setObjectName(QStringLiteral("plotSaveBlocking"));

    // Shortcuts are on the actions (Qt shows them), not typed into the names.
    /* Group ▸: a new group (Ctrl+G), a group already on the layer to add
       the selection to, or out of the one it is in. */
    if (m_graphicsView != NULL)
    {
        const QList<QPair<QString, quint32> > picked = m_graphicsView->selectedMapObjects();
        QMenu *groupMenu = cm.addMenu(ContextMenu::Organise, tr("Group"), QStringLiteral("plotGroup"));
        groupMenu->setObjectName(QStringLiteral("plotGroupMenu"));
        groupMenu->menuAction()->setObjectName(QStringLiteral("plotGroup"));
        groupMenu->setIcon(ItemIcons::stageGroupIcon());
        m_graphicsView->fillGroupMenu(groupMenu, picked);
        groupMenu->menuAction()->setEnabled(!picked.isEmpty());
    }
    // The words of a group's own row; what is in the group stays.
    const QList<quint32> inGroups = m_graphicsView != NULL ? m_graphicsView->selectedTopGroups() : QList<quint32>();
    QAction *ungroupAct = cm.add(ContextMenu::Remove, ContextMenus::deleteStageGroupsText(int(inGroups.size()), false),
                                 [this]() { slotUngroupItems(); }, QStringLiteral("plotDeleteStageGroup"));
    ungroupAct->setIcon(QIcon(":/ungroup.png"));
    ungroupAct->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_G));
    QString whyNot = inGroups.isEmpty() ? tr("Nothing selected is in a Stage Group") : QString();
    for (quint32 gid : inGroups)
        if (whyNot.isEmpty())
            whyNot = m_graphicsView->groupTargetBlocked(gid);
    FocusMenu::setAvailable(ungroupAct, whyNot, tr("What is in it stays where it is, one level up"));
    QAction *rotateAct = cm.add(ContextMenu::Organise, tr("Rotate…"), [this]() { slotRotateSelection(); });
    rotateAct->setToolTip(tr("Or [ and ] to turn the selection"));
    rotateAct->setEnabled(m_graphicsView != NULL && !m_graphicsView->scene()->selectedItems().isEmpty());

    // Fixture Studio component library — browse/stamp saved components. Stamps
    // onto the current fixture selection (the browser disables stamp if none).
    cm.add(ContextMenu::Kind, tr("Browse Studio Components…"), [this]() {
        if (m_graphicsView != NULL)
            m_graphicsView->browseStudioComponents();
    });

    // Align / distribute selected fixtures (Top view) — clean up a hand-placed
    // row/column so their X/Y match exactly.
    const int nFix = (m_graphicsView != NULL) ? m_graphicsView->selectedFixtureCount() : 0;
    if (nFix >= 2)
    {
        QMenu *alignMenu = cm.addMenu(ContextMenu::Organise, tr("Align Fixtures"));
        alignMenu->addAction(tr("Same Y (Straight Row)"), this, [this]() { m_graphicsView->alignSelectedFixtures(3); });
        alignMenu->addAction(tr("Same X (Straight Column)"), this, [this]() { m_graphicsView->alignSelectedFixtures(0); });
        alignMenu->addSeparator();
        alignMenu->addAction(tr("Upstage Edge"),   this, [this]() { m_graphicsView->alignSelectedFixtures(4); });
        alignMenu->addAction(tr("Downstage Edge"), this, [this]() { m_graphicsView->alignSelectedFixtures(5); });
        alignMenu->addAction(tr("Left Edge"),      this, [this]() { m_graphicsView->alignSelectedFixtures(1); });
        alignMenu->addAction(tr("Right Edge"),     this, [this]() { m_graphicsView->alignSelectedFixtures(2); });
        if (nFix >= 3)
        {
            QMenu *distMenu = cm.addMenu(ContextMenu::Organise, tr("Distribute Fixtures"));
            distMenu->addAction(tr("Evenly Left↔Right"), this, [this]() { m_graphicsView->distributeSelectedFixtures(true); });
            distMenu->addAction(tr("Evenly Up↔Down"),    this, [this]() { m_graphicsView->distributeSelectedFixtures(false); });
        }
    }

    // Delete whatever is selected (truss / platform / boom / stand / tower /
    // target / image / fixtures) — a reliable path when a right-click just misses
    // a small feature's hit-area. Detaches or removes attached fixtures gracefully.
    if (!m_graphicsView->scene()->selectedItems().isEmpty())
    {
        cm.add(ContextMenu::Remove, tr("Delete Selected"), [this]() { slotRemoveSelected(); })
            ->setIcon(QIcon(":/delete.png"));
    }
    cm.add(ContextMenu::Edit, tr("Copy Selected"), [this]() { slotCopySelected(); })
        ->setIcon(QIcon(":/editcopy.png"));
    if (clipboardHasFeatures())
    {
        QAction *pasteHere = cm.add(ContextMenu::Edit, tr("Paste Here"));
        pasteHere->setIcon(QIcon(":/editpaste.png"));
        connect(pasteHere, &QAction::triggered, this, [this, scenePos]() {
            // Anchor the paste so the first clipboard feature lands at the
            // cursor; the rest keep their relative offsets.
            QPointF refM;
            if (!m_trussClipboard.isEmpty())
                refM = QPointF(m_trussClipboard.first().origin.x(),
                               m_trussClipboard.first().origin.y());
            else if (!m_platformClipboard.isEmpty())
                refM = QPointF(m_platformClipboard.first().originX,
                               m_platformClipboard.first().originY);
            else if (!m_targetClipboard.isEmpty())
                refM = QPointF(m_targetClipboard.first().x,
                               m_targetClipboard.first().y);
            else if (!m_structureClipboard.isEmpty())
                refM = m_structureClipboard.first().origin;

            QPointF curMm = m_graphicsView->pixelsToRealPosition(scenePos.x(), scenePos.y());
            pasteClipboard(float(curMm.x() / 1000.0) - refM.x(),
                           float(curMm.y() / 1000.0) - refM.y());
        });
    }
    // Duplicate = copy the current selection and paste it offset by ~0.5 m, in
    // one step. Works for everything copy does (slotCopySelected()).
    if (!m_graphicsView->scene()->selectedItems().isEmpty())
    {
        cm.add(ContextMenu::Edit, tr("Duplicate Selected"), [this]() { duplicateSelected(); })
            ->setIcon(QIcon(":/editcopy.png"));
    }
}

void Monitor::slotAddFixtureToTruss(quint32 trussId, float offsetMetres)
{
    Q_ASSERT(m_graphicsView != NULL);

    if (m_props->layoutLocked())
    {
        QMessageBox::information(this, tr("Plot locked"),
            tr("Unlock the plot (Edit Plot) before adding fixtures."));
        return;
    }

    Truss *t = m_props->truss(trussId);
    if (!t) return;

    QList<quint32> disabled = m_graphicsView->fixturesID();
    FixtureSelection fs(this, m_doc);
    fs.setMultiSelection(true);
    fs.setDisabledFixtures(disabled);
    if (fs.exec() != QDialog::Accepted)
        return;

    // Compute world position at the requested offset (mm)
    QVector3D worldM = t->positionAt(offsetMetres);
    QPointF mm(worldM.x() * 1000.0, worldM.y() * 1000.0);

    RigStep step(m_graphicsView);       // however many, one undo step
    foreach (quint32 fid, fs.selection())
    {
        // Set rig props BEFORE addFixture so the item reads the correct trussId
        // and setBoundToTruss(true) is called during item creation.
        FixtureRigProps rp;
        rp.trussId     = trussId;
        rp.trussOffset = offsetMetres;
        m_props->setFixtureRigProps(fid, rp);

        m_graphicsView->addFixture(fid, mm);
        m_props->setFixturePosition(fid, 0, 0, QVector3D(mm.x(), mm.y(), 0));
        m_props->setFixtureFlags(fid, 0, 0, 0);
        m_doc->setModified();
    }
    schedulePanTurns(fs.selection());         // hung: its pan turn looked at
    m_graphicsView->refreshFixtureLabels();   // apply per-layer labels to the new item
}

// ---------------------------------------------------------------------------
// Draggable fixture-placement strip embedded in the truss edit dialog.
// No Q_OBJECT — callers read results via slots() on dialog accept.
// ---------------------------------------------------------------------------
// ---------------------------------------------------------------------------
// DMX helpers + Override-priority fixture test/locate classes.
// ---------------------------------------------------------------------------

/** Helper: find the first "shutter open" channel for a fixture.
 *  Returns QLCChannel::invalid() if not found; sets outValue to the midpoint. */
static quint32 fixtureShutterChannel(Fixture *fxi, uchar &outValue)
{
    if (!fxi->fixtureMode()) return QLCChannel::invalid();
    for (quint32 c = 0; c < fxi->channels(); ++c)
    {
        QLCChannel *ch = fxi->fixtureMode()->channel(c);
        if (!ch || ch->group() != QLCChannel::Shutter) continue;
        for (const QLCCapability *cap : ch->capabilities())
        {
            const QString n = cap->name().toLower();
            if (n.contains("open") && !n.contains("strobe") && !n.contains("close"))
            {
                outValue = cap->middle();
                return c;
            }
        }
    }
    return QLCChannel::invalid();
}

/** Append full-intensity + shutter-open SceneValues for fxi. */
static void appendFixtureOnValues(Fixture *fxi, QList<SceneValue> &svs)
{
    if (!fxi->fixtureMode()) return;

    // masterIntensityChannel() only finds channels where headForChannel(i)==-1
    // (i.e. not assigned to any head). On most moving heads the dimmer IS a
    // head channel, so we fall back to scanning all fixture channels directly.
    quint32 mi = fxi->masterIntensityChannel();
    if (mi == QLCChannel::invalid())
    {
        for (quint32 c = 0; c < fxi->channels(); ++c)
        {
            QLCChannel *ch = fxi->fixtureMode()->channel(c);
            if (ch && ch->group() == QLCChannel::Intensity
                && ch->controlByte() == QLCChannel::MSB
                && ch->colour() == QLCChannel::NoColour)
            {
                mi = c;
                break;
            }
        }
    }
    if (mi != QLCChannel::invalid())
        svs << SceneValue(fxi->id(), mi, fxi->levelCeiling(mi));

    // For RGB/RGBW/LED wash fixtures: set every Intensity-group colour channel
    // (Red, Green, Blue, White, Amber, UV …) to 255 so the fixture emits
    // white/full-on light during test and locate.  This covers both
    // Colour-group presets and IntensityRed/Green/Blue-style presets.
    for (quint32 c = 0; c < fxi->channels(); ++c)
    {
        QLCChannel *ch = fxi->fixtureMode()->channel(c);
        if (!ch || ch->controlByte() != QLCChannel::MSB) continue;
        const bool isColourGroup    = (ch->group() == QLCChannel::Colour);
        const bool isIntensityColour = (ch->group() == QLCChannel::Intensity
                                        && ch->colour() != QLCChannel::NoColour);
        if ((isColourGroup || isIntensityColour)
            && ch->colour() != QLCChannel::NoColour)
        {
            svs << SceneValue(fxi->id(), c, fxi->levelCeiling(c));
        }
    }

    uchar shutterVal = 0;
    quint32 shutterCh = fixtureShutterChannel(fxi, shutterVal);
    if (shutterCh != QLCChannel::invalid())
        svs << SceneValue(fxi->id(), shutterCh, shutterVal);
}

/** Test-orientation override for a single fixture.
 *
 *  The tested head is the only thing that moves while the test is on. It
 *  takes a fader on top of everything the show plays (Focus, the top one:
 *  only a park is over it) in every universe, with setZeroAll(true) so
 *  every other fixture is dark, and holds each other fixture's
 *  non-intensity channels (pan, tilt, colour, gobo, zoom...) at what they
 *  sent when the test began. A cue that was live underneath, a scene it
 *  restarts as the calibration is adjusted (flushSceneCaches), an effect,
 *  a highlight or a preview keeps running there but moves nothing until
 *  the test ends (his show, 2026-12-13: "more than that head is moving as
 *  I adjust" -- zeroAll had sent the other heads' pan and tilt to 0 and an
 *  Override fader started after the test's wrote over it). The test
 *  fixture's fader also writes pan/tilt + full intensity + open shutter so
 *  the fixture is visible on the rig. */
class FixtureOrientationTest
{
public:
    FixtureOrientationTest(Fixture *fxi, Doc *doc)
        : m_fxi(fxi), m_doc(doc)
    {
        quint32 fxUni = fxi->universe();
        QList<Universe*> ua = m_doc->inputOutputMap()->claimUniverses();
        for (int i = 0; i < ua.size(); ++i)
        {
            QSharedPointer<GenericFader> fader = ua[i]->requestTopFader(Universe::Focus);
            fader->setName(QStringLiteral("FixtureTest"));
            fader->setHoldsShowOnly(true);      // a test never fires a Show-only fixture
            fader->setZeroAll(true);
            m_faders[i] = fader;
            m_universes[i] = ua[i];
        }
        /* Every other fixture held where it is now: its intensity is left to
           zeroAll (dark), everything else at the value it sends this
           moment, so nothing under the test can move it. */
        for (Fixture *other : m_doc->fixtures())
        {
            if (other == nullptr || other == fxi || !other->isPatched()
                || other->fixtureMode() == nullptr)
                continue;
            const int idx = int(other->universe());
            if (idx < 0 || idx >= ua.size())
                continue;
            for (quint32 c = 0; c < other->channels(); ++c)
            {
                const QLCChannel *ch = other->fixtureMode()->channel(c);
                if (ch == nullptr || ch->group() == QLCChannel::Intensity)
                    continue;
                const uchar now = ua[idx]->preGMValue(int(other->address() + c));
                FadeChannel fc(m_doc, other->id(), c);
                fc.setTarget(now);
                fc.setCurrent(now);
                fc.setFadeTime(0);
                m_held[idx] << fc;
            }
        }
        for (auto it = m_held.constBegin(); it != m_held.constEnd(); ++it)
            if (!m_faders.value(it.key()).isNull())
                m_faders.value(it.key())->replaceAll(it.value());
        m_doc->inputOutputMap()->releaseUniverses(false);
        m_fixtureUniIdx = int(fxUni);
    }

    ~FixtureOrientationTest()
    {
        /* Dismissing a fader only unhooks it (Universe::dismissFader takes it
           out of the list and nothing else) -- it does not clear what the
           fader last wrote. While a scene is running something else overwrites
           those channels on the next tick and nobody notices. In Design mode
           with nothing running, nothing does: the fixture stayed at the test
           position with the lamp open until the app was restarted.

           So zero the channels this test drove, before letting go of the
           fader that is driving them. */
        QList<Universe*> ua = m_doc->inputOutputMap()->claimUniverses();
        for (auto it = m_faders.begin(); it != m_faders.end(); ++it)
        {
            int idx = it.key();
            if (it.value().isNull() || idx >= ua.size())
                continue;

            it.value()->removeAll();
            ua[idx]->dismissFader(it.value());
        }

        /* Reset only the fixture's own address range. Universe::reset() with
           no argument would blank the entire universe, which is a far bigger
           hammer than "stop testing one light" and would knock out anything
           else the operator had running. */
        if (m_fixtureUniIdx >= 0 && m_fixtureUniIdx < ua.size() && m_fxi != nullptr)
            ua[m_fixtureUniIdx]->reset(int(m_fxi->address()), int(m_fxi->channels()));

        m_doc->inputOutputMap()->releaseUniverses(true);
    }

    void setDegrees(float panDeg, float tiltDeg)
    {
        QSharedPointer<GenericFader> fader = m_faders.value(m_fixtureUniIdx);
        if (fader.isNull()) return;

        QList<SceneValue> svs;
        svs << m_fxi->positionToValues(QLCChannel::Pan,  panDeg);
        svs << m_fxi->positionToValues(QLCChannel::Tilt, tiltDeg);
        appendFixtureOnValues(m_fxi, svs);

        // Swapped in whole: an emptied fader caught by its universe's thread
        // went out as a blank frame -- the beam blinked while being dragged.
        // The other fixtures' held channels go with it.
        QList<FadeChannel> fcs = m_held.value(m_fixtureUniIdx);
        for (const SceneValue &sv : svs)
        {
            FadeChannel fc(m_doc, m_fxi->id(), sv.channel);
            fc.setTarget(sv.value);
            fc.setCurrent(sv.value);
            fc.setFadeTime(0);
            fcs << fc;
        }
        fader->replaceAll(fcs);
    }

private:
    Fixture *m_fxi;
    Doc     *m_doc;
    int      m_fixtureUniIdx = -1;
    QHash<int, QSharedPointer<GenericFader>> m_faders;
    QHash<int, Universe*>                    m_universes;
    /** Per universe: the other fixtures' non-intensity channels, held */
    QHash<int, QList<FadeChannel>>           m_held;
};

/* ---- Locate appearance, operator-configurable ----------------------------
 *
 * Locate used to be three full-intensity white flashes, which is a lot of
 * light for "which one is this" -- painful next to the fixture, and in a
 * blacked-out house it lights the room. Colour, level and count are settings
 * so it can be dialled down to something you can stand next to, or up when the
 * rig is in daylight. Read at flash time rather than cached, so a change in
 * Settings applies to the very next Locate without a restart.
 */
#define SETTINGS_LOCATE_COLOR     "monitor/locate/color"
#define SETTINGS_LOCATE_INTENSITY "monitor/locate/intensity"
#define SETTINGS_LOCATE_FLASHES   "monitor/locate/flashes"

QColor Monitor::locateColor()
{
    QSettings s;
    const QVariant v = s.value(SETTINGS_LOCATE_COLOR);
    QColor c = v.isValid() ? QColor(v.toString()) : QColor(Qt::white);
    return c.isValid() ? c : QColor(Qt::white);
}

int Monitor::locateIntensity()
{
    QSettings s;
    const int v = s.value(SETTINGS_LOCATE_INTENSITY, 255).toInt();
    return qBound(1, v, 255);
}

int Monitor::locateFlashes()
{
    QSettings s;
    const int v = s.value(SETTINGS_LOCATE_FLASHES, 3).toInt();
    return qBound(1, v, 10);
}

void Monitor::setLocateColor(const QColor &color)
{
    QSettings().setValue(SETTINGS_LOCATE_COLOR, color.name());
}

void Monitor::setLocateIntensity(int level)
{
    QSettings().setValue(SETTINGS_LOCATE_INTENSITY, qBound(1, level, 255));
}

void Monitor::setLocateFlashes(int count)
{
    QSettings().setValue(SETTINGS_LOCATE_FLASHES, qBound(1, count, 10));
}

/** Values that make a fixture visible for LOCATE, at the configured colour and
 *  level -- as opposed to appendFixtureOnValues(), which is the flat
 *  everything-to-255 the orientation TEST wants.
 *
 *  Colour is applied per emitter: an RGB(W/A/UV) fixture gets the picked
 *  colour's components, and the white/amber/UV emitters are driven only by
 *  how white the pick actually is, so choosing deep blue does not quietly come
 *  out pale because the white emitter stayed at full. */
static void appendFixtureLocateValues(Fixture *fxi, QList<SceneValue> &svs,
                                      const QColor &colour, int level)
{
    if (!fxi->fixtureMode()) return;
    // A hazer, fogger, fan or laser is never fired to find it (UX-72).
    if (!Monitor::locateRefusal(fxi).isEmpty()) return;
    /* A strobe light at full is a blinding burst a metre away: it is found
       at a quarter of the Locate level, steady (its strobe channels are
       left alone, as on every fixture). */
    if (fxi->fixtureDef() != nullptr && fxi->fixtureDef()->type() == QLCFixtureDef::Strobe)
        level = qMax(1, level / 4);

    quint32 mi = fxi->masterIntensityChannel();
    /* Every dimmer, not the first: a dimmer pack or a bar with a dimmer a
       head flashed only its first channel. A master and the heads' own
       dimmers all go to the level. Never one that runs fog or haze (a
       moving light with a fog channel in its Intensity group). */
    bool anyDimmer = false;
    for (quint32 c = 0; c < fxi->channels(); ++c)
    {
        QLCChannel *ch = fxi->fixtureMode()->channel(c);
        if (ch && ch->group() == QLCChannel::Intensity
            && ch->controlByte() == QLCChannel::MSB
            && ch->colour() == QLCChannel::NoColour
            && !FixtureRest::isAtmosphereChannel(ch))
        {
            svs << SceneValue(fxi->id(), c, fxi->levelToValue(c, uchar(level)));
            anyDimmer = true;
            if (mi == QLCChannel::invalid())
                mi = c;
        }
    }
    if (mi != QLCChannel::invalid() && !anyDimmer)
        svs << SceneValue(fxi->id(), mi, fxi->levelToValue(mi, uchar(level)));

    /* A fixture with no dimmer channel has to be dimmed through its emitters,
       or "50% locate" would be full brightness on exactly the LED washes most
       likely to be blinding. */
    const bool scaleByLevel = (mi == QLCChannel::invalid());
    const double k = scaleByLevel ? (level / 255.0) : 1.0;

    for (quint32 c = 0; c < fxi->channels(); ++c)
    {
        QLCChannel *ch = fxi->fixtureMode()->channel(c);
        if (!ch || ch->controlByte() != QLCChannel::MSB) continue;
        const bool isColourGroup     = (ch->group() == QLCChannel::Colour);
        const bool isIntensityColour = (ch->group() == QLCChannel::Intensity
                                        && ch->colour() != QLCChannel::NoColour);
        if (!(isColourGroup || isIntensityColour))
            continue;

        int v = 0;
        switch (ch->colour())
        {
        case QLCChannel::Red:   v = colour.red();   break;
        case QLCChannel::Green: v = colour.green(); break;
        case QLCChannel::Blue:  v = colour.blue();  break;
        // White/amber/UV follow the neutral part of the pick: full for white,
        // nothing for a saturated colour.
        case QLCChannel::White: v = qMin(qMin(colour.red(), colour.green()), colour.blue()); break;
        case QLCChannel::Amber: v = qMin(colour.red(), colour.green()) / 2;                  break;
        case QLCChannel::UV:    v = colour.blue() / 4;                                       break;
        default: continue;
        }
        const uchar emitted = uchar(qBound(0.0, v * k, 255.0));
        svs << SceneValue(fxi->id(), c, fxi->levelToValue(c, emitted));
    }

    uchar shutterVal = 0;
    quint32 shutterCh = fixtureShutterChannel(fxi, shutterVal);
    if (shutterCh != QLCChannel::invalid())
        svs << SceneValue(fxi->id(), shutterCh, shutterVal);
}

/** Locate flash — no blackout; just overrides the fixture's intensity + shutter
 *  so it pops up over any running scene.  Call setOn(false/true) to strobe,
 *  restore() when done.
 *
 *  At Universe::Flash ("a fixture flashed to identify it"), with Override:
 *  over everything that plays, the effect scripts' own fader included. A
 *  WLED look's device settings (EffectInstance::wledDeviceWrites) go out
 *  through that fader, on top of every Override one, and own their channels
 *  -- at plain Override a Locate on a WLED playing Fireworks Starburst only
 *  ever reached its dimmer, which the look already had at full: nothing
 *  showed on the device.
 *
 *  A WLED that runs effects on the device is told Solid (Effect 0) as well,
 *  dark between flashes rather than its effect: the colours alone would only
 *  tint whatever the effect draws. */
class FixtureLocate
{
public:
    FixtureLocate(Fixture *fxi, Doc *doc) : m_fxi(fxi), m_doc(doc)
    {
        appendFixtureLocateValues(m_fxi, m_onValues,
                                  Monitor::locateColor(), Monitor::locateIntensity());
        if (WledFixture::runsEffects(m_fxi))
        {
            const int effect = WledFixture::channel(m_fxi, QStringLiteral("Effect"));
            const int option = WledFixture::channel(m_fxi, QStringLiteral("Effect Option"));
            const int dimmer = WledFixture::channel(m_fxi, QStringLiteral("Master Dimmer"));
            if (effect >= 0)
                m_onValues << SceneValue(m_fxi->id(), quint32(effect), 0);     // Solid
            if (option >= 0)
                m_onValues << SceneValue(m_fxi->id(), quint32(option), 0);     // not mirrored
            // Off between flashes: still Solid, dark -- not the effect again.
            for (const SceneValue &sv : std::as_const(m_onValues))
                m_offValues << SceneValue(sv.fxi, sv.channel,
                                          uchar(int(sv.channel) == dimmer ? 0 : sv.value));
        }

        QList<Universe*> ua = m_doc->inputOutputMap()->claimUniverses();
        quint32 fxUni = fxi->universe();
        if (fxUni < quint32(ua.size()))
        {
            m_universe = ua[int(fxUni)];
            /* What the channels that hold their value (LTP: a WLED's Effect,
               a shutter) say now, for restore(): nothing writes them back
               when the fader goes, and with no look playing a WLED would be
               left on Solid. Intensity channels are worked out afresh every
               frame and need nothing. */
            const QList<int> forcedHTP = m_fxi->forcedHTPChannels();
            const QList<int> forcedLTP = m_fxi->forcedLTPChannels();
            for (const SceneValue &sv : std::as_const(m_onValues))
            {
                const QLCChannel *ch = m_fxi->channel(sv.channel);
                const bool htp = forcedHTP.contains(int(sv.channel))
                    || (ch != nullptr && ch->group() == QLCChannel::Intensity
                        && !forcedLTP.contains(int(sv.channel)));
                if (!htp)
                    m_heldValues << SceneValue(sv.fxi, sv.channel,
                        m_universe->preGMValue(int(m_fxi->address() + sv.channel)));
            }
            m_fader = m_universe->requestFader(Universe::Flash);
            m_fader->setName(QStringLiteral("FixtureLocate"));
            m_fader->setHoldsShowOnly(true);    // refused for one anyway (locateRefusal)
        }
        m_doc->inputOutputMap()->releaseUniverses(false);
        setOn(true);
    }

    ~FixtureLocate()
    {
        if (m_universe == nullptr || m_fader.isNull())
            return;
        // Only a universe that is still there: another show's take its place.
        if (m_doc->inputOutputMap()->claimUniverses().contains(m_universe))
            m_universe->dismissFader(m_fader);
        m_doc->inputOutputMap()->releaseUniverses(false);
    }

    void setOn(bool on)
    {
        write(on ? m_onValues : m_offValues);
    }

    /** The held channels as they were before the flashing; the rest to what
     *  plays under it. Kept a frame or two before the fader goes. */
    void restore()
    {
        write(m_heldValues);
    }

private:
    void write(const QList<SceneValue> &values)
    {
        if (m_fader.isNull()) return;
        // Swapped in whole, never emptied first (see setDegrees).
        QList<FadeChannel> fcs;
        for (const SceneValue &sv : values)
        {
            FadeChannel fc(m_doc, sv.fxi, sv.channel);
            fc.setTarget(sv.value);
            fc.setCurrent(sv.value);
            fc.setFadeTime(0);
            // Its own values, not merged (HTP) with the look's.
            fc.addFlag(FadeChannel::Override);
            fcs << fc;
        }
        m_fader->replaceAll(fcs);
    }

    Fixture      *m_fxi;
    Doc          *m_doc;
    Universe     *m_universe = nullptr;
    QSharedPointer<GenericFader> m_fader;
    QList<SceneValue>            m_onValues;
    /** Between flashes: nothing (what plays shows through), or a WLED's
     *  Solid at dimmer 0. */
    QList<SceneValue>            m_offValues;
    QList<SceneValue>            m_heldValues;
};

// ---------------------------------------------------------------------------

struct Monitor::LocateSession
{
    std::shared_ptr<FixtureLocate> src;
    QTimer *timer = nullptr;
    int step = 0;
    /** Flashing done: the held channels put back, the fader let go next. */
    bool restoring = false;

    ~LocateSession()
    {
        // Each one's own: left running, every finished Locate ticked on.
        if (timer != nullptr)
        {
            timer->stop();
            timer->deleteLater();
        }
    }

    /** Puts back what the flashing changed and ends a frame or two later. */
    void finish()
    {
        restoring = true;
        src->restore();
        timer->start(kLocateRestoreMs);
    }
    static constexpr int kLocateRestoreMs = 150;
};

void Monitor::cancelAllLocateSessions()
{
    qDeleteAll(m_locateSessions);
    m_locateSessions.clear();
}

void Monitor::locateFixture(quint32 fxId)
{
    // Re-triggering while already flashing cancels it early -- matches the
    // rig editor's own Locate button, which stops on a second click too.
    auto it = m_locateSessions.find(fxId);
    if (it != m_locateSessions.end())
    {
        if (!it.value()->restoring)
            it.value()->finish();
        return;
    }

    Fixture *fxi = m_doc->fixture(fxId);
    if (fxi == nullptr)
        return;
    // No address, nothing to flash: it would light whatever real fixture
    // happens to sit at the placeholder universe 1 / address 1.
    if (!fxi->isPatched())
        return;
    // Smoke and lasers are not flashed (locateRefusal()).
    if (!locateRefusal(fxi).isEmpty())
        return;

    LocateSession *session = new LocateSession;
    session->src = std::make_shared<FixtureLocate>(fxi, m_doc);
    session->src->setOn(true);
    session->step = 1;
    session->timer = new QTimer(this);
    session->timer->setInterval(300);
    connect(session->timer, &QTimer::timeout, this, [this, fxId]() {
        auto sit = m_locateSessions.find(fxId);
        if (sit == m_locateSessions.end())
            return;
        LocateSession *s = sit.value();
        if (s->restoring)
        {
            m_locateSessions.erase(sit);
            delete s;
            return;
        }
        ++s->step;
        /* Odd steps are on (300 ms), even are off (150 ms), so N flashes take
           2N steps and the run ends on the step after the last off. The count
           came from the rig editor's fixed three; it is a setting now, because
           three full-intensity flashes is a lot of light to stand next to. */
        if (s->step > 2 * Monitor::locateFlashes())
        {
            s->finish();
            return;
        }
        const bool isOn = (s->step % 2 == 1);
        s->src->setOn(isOn);
        s->timer->setInterval(isOn ? 300 : 150);
    });
    m_locateSessions.insert(fxId, session);
    session->timer->start();
}

QString Monitor::locateRefusal(const Fixture *fxi)
{
    /* Locate flashes light. A hazer or fogger's "intensity" is its output
       (an Entour Faze's Output Volume): flashing it filled the room. A
       laser's beam is not something to fire at someone to find it. */
    if (FixtureRest::makesAtmosphere(fxi))
        return tr("Locate doesn't flash a hazer, fogger or fan: it would fire its output");
    if (FixtureRest::isLaser(fxi))
        return tr("Locate doesn't fire a laser");
    // A curtain, a kabuki or a relay moves only on a command.
    if (fxi != nullptr && FixtureRest::freezesOnStop(fxi))
        return tr("Locate doesn't move a curtain, machinery or a relay: only a command does");
    if (fxi != nullptr && (fxi->outputRules() & Fixture::ShowOnly))
        return tr("Locate doesn't drive a Show-only fixture: only a GO in Operate does (Output Rules)");
    return QString();
}

void Monitor::locateFixtures(const QList<quint32> &ids)
{
    /* Sessions are keyed by fixture id, so a group Locate is just several of
       them running side by side -- each fixture keeps its own flash timing and
       its own fader, and re-triggering the group cancels exactly the ones that
       were already flashing. */
    foreach (quint32 id, ids)
        locateFixture(id);
}

void Monitor::resetFixture(quint32 fxId)
{
    Fixture *fxi = m_doc->fixture(fxId);
    if (fxi == nullptr || fxi->fixtureMode() == nullptr || !fxi->isPatched())
        return;

    // Same "reset" Maintenance-capability detection the Fixture Test
    // quick-dialog uses (see slotTestFixture()'s dialog further down) --
    // duplicated rather than shared since that dialog also handles Identify,
    // which this right-click action doesn't.
    int resetCh = -1;
    uchar resetVal = 0;
    for (int ci = 0; ci < fxi->fixtureMode()->channels().count(); ci++)
    {
        const QLCChannel *ch = fxi->fixtureMode()->channel(ci);
        if (!ch || ch->group() != QLCChannel::Maintenance)
            continue;
        for (const QLCCapability *cap : ch->capabilities())
        {
            if (cap->name().toLower().contains("reset"))
            {
                resetCh = ci;
                resetVal = uchar((cap->min() + cap->max()) / 2);
                break;
            }
        }
        if (resetCh >= 0)
            break;
    }
    if (resetCh < 0)
        return;

    sendMaintenance(fxId, resetCh, resetVal);
}

/* Held a few seconds (a reset or an identify needs the value there that
   long), then put back: written straight to the universe, nothing else
   ever wrote it back, and the fixture stayed in identify or kept resetting
   until a scene happened to set that channel (UX-70). */
int Monitor::s_maintenanceHoldMs = 3000;

int Monitor::maintenanceHoldMs()
{
    return s_maintenanceHoldMs;
}

void Monitor::setMaintenanceHoldMs(int ms)
{
    s_maintenanceHoldMs = qMax(1, ms);
}

QString Monitor::maintenanceRefusal(const Fixture *fxi)
{
    if (fxi == nullptr)
        return QString();
    const QString why = tr("Identify and Reset don't drive a Show-only fixture: only a GO in Operate does "
                           "(Output Rules)");
    if (fxi->outputRules() & Fixture::ShowOnly)
        return why;
    /* Nor one that shares its addresses: what Identify sends there would
       reach the laser or the flame patched on top. */
    const Doc *doc = qobject_cast<const Doc *>(fxi->parent());
    if (doc == nullptr || !fxi->isPatched())
        return QString();
    const quint32 from = fxi->universeAddress(), to = from + fxi->channels();
    for (const Fixture *other : doc->fixtures())
    {
        if (other == fxi || (other->outputRules() & Fixture::ShowOnly) == 0 || !other->isPatched())
            continue;
        const quint32 oFrom = other->universeAddress(), oTo = oFrom + other->channels();
        if (from < oTo && oFrom < to)
            return why;
    }
    return QString();
}

void Monitor::sendMaintenance(quint32 fxId, int channel, uchar value)
{
    Fixture *fxi = m_doc->fixture(fxId);
    if (fxi == nullptr || !fxi->isPatched() || channel < 0 || quint32(channel) >= fxi->channels())
        return;
    // A laser, a fogger, a flame -- or what shares their addresses: no
    // maintenance tool fires it.
    if (!maintenanceRefusal(fxi).isEmpty())
        return;
    const quint32 abs = fxi->universeAddress() + quint32(channel);
    const int u = int(abs >> 9);
    const int addr = int(abs & 511);

    bool sent = false;
    uchar before = 0;
    QList<Universe*> ua = m_doc->inputOutputMap()->claimUniverses();
    // The universe's own rule bits too: a Show-only channel is never sent.
    if (u < ua.size() && ua[u] != nullptr
        && (ua[u]->channelCapabilities(ushort(addr)) & Universe::ShowOnlyOutput) == 0)
    {
        Universe *uni = ua[u];
        before = uni->preGMValue(addr);
        uni->write(addr, value, true);
        uni->sendCurrent();         // under the frame lock; Show only through S0
        sent = true;
    }
    m_doc->inputOutputMap()->releaseUniverses(false);
    if (!sent)
        return;

    Doc *doc = m_doc;
    QTimer::singleShot(maintenanceHoldMs(), doc, [doc, u, addr, value, before]() {
        QList<Universe*> ua = doc->inputOutputMap()->claimUniverses();
        // Something that set it since (a cue) keeps its value.
        if (u < ua.size() && ua[u] != nullptr && ua[u]->preGMValue(addr) == value)
        {
            Universe *uni = ua[u];
            uni->write(addr, before, true);
            uni->sendCurrent();
        }
        doc->inputOutputMap()->releaseUniverses(false);
    });
}

/* Locate, Identify or Reset while it runs. Greyed with the keyboard on it,
   Qt hands the keyboard to the next button -- Reset, after Identify, or
   after Locate on a light with no Identify -- and Return or Space would
   press that one. The keyboard goes to the window itself first: Space does
   nothing, Return is OK, as before the click. */
static void greyMaintenanceButton(QPushButton *btn)
{
    if (btn->window()->focusWidget() == btn)
        btn->window()->setFocus(Qt::OtherFocusReason);
    btn->setEnabled(false);
}

class TrussStripWidget : public QWidget
{
public:
    struct Slot
    {
        quint32 fid;
        QString name;
        QColor  gelColor;
        float   offset;   // metres along truss (mutable by drag)
        // When set, this slot is a child BAR hung on the truss (offset = its
        // parentOffset) rather than a fixture — drawn as a relative-length
        // segment, and the edit dialog writes offset back to the bar's
        // parentOffset. barLength = the bar's own length (metres) for the segment.
        quint32 barTrussId = Truss::invalidId();
        float   barLength  = 0.0f;   ///< extent along the strip axis (segment size)
        int     barRun     = 0;      ///< Truss::BarRun (Along/Across/Drop)
        float   barTrueLen = 0.0f;   ///< the bar's real length (metres)
        float   barCross   = 0.0f;   ///< bar cross-shift (metres, 0 = centred)
    };

    // isVertical: true for tower/pipe trusses — draws a vertical elevation bar
    // (offset=0 at bottom, offset=length at top) instead of a horizontal strip.
    // Lengths are metres; every label is written in Settings > Units.
    TrussStripWidget(float trussLength, const QList<Slot> &slotList,
                     bool isVertical = false,
                     QWidget *parent = nullptr)
        : QWidget(parent)
        , m_len(trussLength > 0.0f ? trussLength : 1.0f)
        , m_slots(slotList)
        , m_vertical(isVertical)
    {
        if (m_vertical)
        {
            setMinimumWidth(150);
            setMinimumHeight(360);   // room for long pipes/drops
            setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
        }
        else
        {
            setMinimumHeight(90);
            setMinimumWidth(320);
            setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        }
        setMouseTracking(true);
    }

    const QList<Slot> &placements() const { return m_slots; }

    void setTrussLength(float len)
    {
        m_len = len > 0.0f ? len : 1.0f;
        for (Slot &s : m_slots)
            s.offset = qBound(0.0f, s.offset, m_len);
        update();
    }

    /** Called with the metre offset when the user right-clicks the strip and
     *  chooses "Add bar here". The dialog wires this to create a child bar. */
    void setAddBarCallback(const std::function<void(float)> &cb) { m_addBarCb = cb; }

    /** Add a bar marker to the strip (after it was created) and repaint. */
    void addBarSlot(quint32 barId, const QString &name, float offset,
                    float barLength, int barRun = 0, float trueLen = 0.0f)
    {
        Slot s;
        s.fid = Fixture::invalidId();
        s.barTrussId = barId;
        s.barLength = barLength;
        s.barRun = barRun;
        s.barTrueLen = trueLen;
        s.name = name;
        s.offset = qBound(0.0f, offset, m_len);
        m_slots.append(s);
        update();
    }

protected:
    // Metre offset along the truss for a widget-pixel position.
    float offsetAtPos(const QPoint &p) const
    {
        if (m_vertical)
        {
            const QRect bar = vBarRect();
            if (bar.height() <= 0) return 0.0f;
            return qBound(0.0f, float(bar.bottom() - p.y()) / bar.height() * m_len, m_len);
        }
        const QRect bar = hBarRect();
        if (bar.width() <= 0) return 0.0f;
        return qBound(0.0f, float(p.x() - bar.left()) / bar.width() * m_len, m_len);
    }

    void contextMenuEvent(QContextMenuEvent *ev) override
    {
        if (!m_addBarCb) return;
        const float off = offsetAtPos(ev->pos());
        QMenu m(this);
        QAction *add = m.addAction(tr("Add Bar Here"));
        if (m.exec(ev->globalPos()) == add)
            m_addBarCb(off);
    }

protected:
    enum { kPad = 14, kBarThick = 16, kHdW = 40, kHdH = 22 };

    // Horizontal mode: bar runs left-to-right, offset=0 on left
    QRect hBarRect() const
    {
        int margin = kPad + kHdW / 2;
        return QRect(margin, 26, width() - 2 * margin, kBarThick);
    }

    // Vertical mode: bar runs bottom-to-top, offset=0 at bottom
    QRect vBarRect() const
    {
        int margin = kPad + kHdH / 2;
        // Centre the bar in the space BETWEEN the tick-number gutter (left) and
        // the length/label gutter (right) so it reads centred in the container.
        const int leftGutter = 34, rightGutter = 66;
        int barX = leftGutter + (width() - leftGutter - rightGutter - kBarThick) / 2;
        barX = qMax(leftGutter, barX);
        return QRect(barX, margin, kBarThick, height() - 2 * margin);
    }

    // --- Front-elevation horizontal axis (vertical/tower strip only) ---
    // A tower is shown as a vertical line; an Across crossbar is a horizontal
    // segment placed by height (Along, vertical) and cross-shift (horizontal).
    int towerCenterX() const { return vBarRect().center().x(); }
    float hHalfRange() const
    {
        float h = 1.0f;
        for (const Slot &s : m_slots)
            if (s.barTrussId != Truss::invalidId() && s.barRun == 1 /*Across*/)
                h = qMax(h, s.barTrueLen * 0.5f + qAbs(s.barCross));
        return qMax(h, 0.5f);
    }
    qreal hScalePx() const
    {
        const int tx = towerCenterX();
        int half = qMin(tx - 38, width() - tx - 70);
        half = qMax(20, half);
        return qreal(half) / hHalfRange();
    }
    // True for a slot drawn as a horizontal crossbar on the tower elevation.
    bool isVerticalCrossbar(int i) const
    {
        return m_vertical && m_slots[i].barTrussId != Truss::invalidId()
            && m_slots[i].barRun == 1 /*Across*/;
    }

    // Centre pixel for slot i in the appropriate axis
    int slotCentre(int i) const
    {
        if (m_vertical)
        {
            const QRect bar = vBarRect();
            // offset=0 → bottom, offset=len → top
            int cy = bar.bottom() - int(m_slots[i].offset / m_len * bar.height());
            return qBound(bar.top(), cy, bar.bottom());
        }
        else
        {
            const QRect bar = hBarRect();
            int cx = bar.left() + int(m_slots[i].offset / m_len * bar.width());
            return qBound(bar.left(), cx, bar.right());
        }
    }

    QRect handleRect(int i) const
    {
        const bool isBar = (m_slots[i].barTrussId != Truss::invalidId());
        // Tower crossbar: a HORIZONTAL segment, placed by height + cross-shift.
        if (isVerticalCrossbar(i))
        {
            const int kPipe = 12;
            const QRect bar = vBarRect();
            int y = bar.bottom() - int(m_slots[i].offset / m_len * bar.height());
            y = qBound(bar.top(), y, bar.bottom());
            const qreal sc = hScalePx();
            int cx = towerCenterX() + int(m_slots[i].barCross * sc);
            int w  = qMax(kPipe, int(m_slots[i].barTrueLen * sc));
            return QRect(cx - w / 2, y - kPipe / 2, w, kPipe);
        }
        if (m_vertical)
        {
            const QRect bar = vBarRect();
            int startY = bar.bottom() - int(m_slots[i].offset / m_len * bar.height());
            if (isBar)
            {
                // A slim pipe of RELATIVE length running up from the attach point.
                const int kPipe = 12;
                int lenPx = qMax(kPipe, int(m_slots[i].barLength / m_len * bar.height()));
                int top = qBound(bar.top(), startY - lenPx, bar.bottom() - kPipe);
                return QRect(width() / 2 - kPipe / 2, top, kPipe,
                             qMin(lenPx, bar.bottom() - top));
            }
            int c = qBound(bar.top(), startY, bar.bottom());
            return QRect(width() / 2 - kHdW / 2, c - kHdH / 2, kHdW, kHdH);
        }
        else
        {
            const QRect bar = hBarRect();
            int startX = bar.left() + int(m_slots[i].offset / m_len * bar.width());
            if (isBar)
            {
                const int kPipe = 12;
                int lenPx = qMax(kPipe, int(m_slots[i].barLength / m_len * bar.width()));
                int left = qBound(bar.left(), startX, bar.right() - kPipe);
                return QRect(left, bar.top() + kBarThick / 2 - kPipe / 2,
                             qMin(lenPx, bar.right() - left), kPipe);
            }
            int c = qBound(bar.left(), startX, bar.right());
            return QRect(c - kHdW / 2, bar.top() + kBarThick / 2 - kHdH / 2, kHdW, kHdH);
        }
    }

    float tickStep() const
    {
        if (m_len > 20.0f) return 5.0f;
        if (m_len > 8.0f)  return 2.0f;
        if (m_len > 4.0f)  return 1.0f;
        return 0.5f;
    }

    void paintHorizontal(QPainter &p)
    {
        const QRect bar = hBarRect();
        QLinearGradient grad(bar.topLeft(), bar.bottomLeft());
        grad.setColorAt(0.0, QColor(90, 90, 90));
        grad.setColorAt(0.5, QColor(55, 55, 55));
        grad.setColorAt(1.0, QColor(75, 75, 75));
        p.fillRect(bar, grad);
        p.setPen(QColor(140, 140, 140));
        p.drawRect(bar);

        float step = tickStep();
        p.setFont(QFont("sans-serif", 7));
        for (float m = 0.0f; m <= m_len + 0.001f; m += step)
        {
            int x = bar.left() + int((m / m_len) * bar.width());
            bool major = (fmod(double(m), 1.0) < 0.01);
            p.setPen(QColor(130, 130, 130));
            p.drawLine(x, bar.bottom(), x, bar.bottom() + (major ? 7 : 4));
            if (major)
            {
                p.setPen(QColor(150, 150, 150));
                p.drawText(x - 20, bar.bottom() + 9, 40, 12,
                           Qt::AlignHCenter,
                           MonitorProperties::formatStageDistance(m));
            }
        }
    }

    void paintVertical(QPainter &p)
    {
        const QRect bar = vBarRect();
        QLinearGradient grad(bar.topLeft(), bar.topRight());
        grad.setColorAt(0.0, QColor(90, 90, 90));
        grad.setColorAt(0.5, QColor(55, 55, 55));
        grad.setColorAt(1.0, QColor(75, 75, 75));
        p.fillRect(bar, grad);
        p.setPen(QColor(140, 140, 140));
        p.drawRect(bar);

        // Label "Top" / "Base"
        p.setPen(QColor(150, 150, 150));
        p.setFont(QFont("sans-serif", 7));
        p.drawText(bar.right() + 4, bar.top() + 10, 40, 12, Qt::AlignLeft,
                   MonitorProperties::formatStageDistance(m_len));
        p.drawText(bar.right() + 4, bar.bottom() - 4, 40, 12, Qt::AlignLeft,
                   MonitorProperties::formatStageDistance(0.0f));

        float step = tickStep();
        for (float m = 0.0f; m <= m_len + 0.001f; m += step)
        {
            // offset=0 → bottom of bar
            int y = bar.bottom() - int((m / m_len) * bar.height());
            bool major = (fmod(double(m), 1.0) < 0.01);
            p.setPen(QColor(130, 130, 130));
            p.drawLine(bar.left() - (major ? 7 : 4), y, bar.left(), y);
            if (major)
            {
                p.setPen(QColor(150, 150, 150));
                p.drawText(bar.left() - 32, y - 6, 28, 12,
                           Qt::AlignRight, QString::number(int(m + 0.5f)));
            }
        }
    }

    void paintHandles(QPainter &p)
    {
        for (int pass = 0; pass < 2; ++pass)
        {
            for (int i = 0; i < m_slots.size(); ++i)
            {
                bool dragging = (m_dragIdx == i);
                if ((pass == 0) == dragging) continue;

                QRect r = handleRect(i);
                const bool isBar = (m_slots[i].barTrussId != Truss::invalidId());
                QColor fill = isBar ? QColor(220, 150, 40)   // bars = amber
                            : (m_slots[i].gelColor.isValid()
                              ? m_slots[i].gelColor : QColor(60, 120, 200));
                if (dragging) fill = fill.lighter(135);

                if (isBar)
                {
                    // Draw as a rounded PIPE with a light centreline highlight,
                    // and the label BESIDE it (the pipe is too slim for text).
                    p.setRenderHint(QPainter::Antialiasing, true);
                    p.setBrush(fill);
                    p.setPen(QPen(dragging ? Qt::white : QColor(150, 95, 15), 1));
                    const int rad = qMin(r.width(), r.height()) / 2;
                    p.drawRoundedRect(r, rad, rad);
                    p.setPen(QPen(QColor(255, 225, 160, 180), 1));
                    if (m_vertical)
                        p.drawLine(r.center().x(), r.top() + 2, r.center().x(), r.bottom() - 2);
                    else
                        p.drawLine(r.left() + 2, r.center().y(), r.right() - 2, r.center().y());
                    p.setRenderHint(QPainter::Antialiasing, false);

                    QString label = m_slots[i].name;
                    if (label.length() > 10) label = label.left(9) + QChar(0x2026);
                    p.setPen(QColor(230, 200, 140));
                    QFont f("sans-serif", 7); f.setBold(dragging); p.setFont(f);
                    if (m_vertical)
                        p.drawText(r.right() + 3, r.center().y() - 6, 60, 12,
                                   Qt::AlignLeft | Qt::AlignVCenter, label);
                    else
                        p.drawText(r.center().x() - 30, r.top() - 13, 60, 12,
                                   Qt::AlignHCenter | Qt::AlignBottom, label);
                    continue;
                }

                p.fillRect(r, fill);
                p.setPen(dragging ? Qt::white : QColor(200, 200, 200));
                p.drawRect(r);

                p.save();
                p.setClipRect(r.adjusted(1, 1, -1, -1));
                p.setPen(Qt::white);
                QFont f("sans-serif", 7);
                f.setBold(dragging);
                p.setFont(f);
                QString label = m_slots[i].name;
                if (label.length() > 10)
                    label = label.left(9) + QChar(0x2026);
                p.drawText(r, Qt::AlignCenter, label);
                p.restore();

                if (dragging)
                {
                    p.setPen(Qt::white);
                    p.setFont(QFont("sans-serif", 7));
                    const QString val = MeasurementUnits::formatMetres(double(m_slots[i].offset));
                    if (m_vertical)
                        p.drawText(r.left(), r.bottom() + 2, r.width(), 12,
                                   Qt::AlignHCenter, val);
                    else
                        p.drawText(r.left(), r.bottom() + 2, r.width(), 12,
                                   Qt::AlignHCenter, val);
                }
            }
        }
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, false);

        if (m_vertical)
            paintVertical(p);
        else
            paintHorizontal(p);

        paintHandles(p);

        if (m_slots.isEmpty())
        {
            p.setPen(QColor(120, 120, 120));
            p.setFont(QFont("sans-serif", 9));
            p.drawText(rect(), Qt::AlignCenter, "No fixtures on this truss");
        }
    }

    void mousePressEvent(QMouseEvent *ev) override
    {
        if (ev->button() != Qt::LeftButton) return;
        m_dragIdx = -1;
        for (int i = 0; i < m_slots.size(); ++i)
        {
            if (handleRect(i).contains(ev->pos()))
            {
                m_dragIdx   = i;
                m_anchorPx  = m_vertical ? qlcEventPos(ev).y() : qlcEventPos(ev).x();
                m_anchorPxX = qlcEventPos(ev).x();
                m_anchorOff = m_slots[i].offset;
                m_anchorCross = m_slots[i].barCross;
                setCursor(Qt::ClosedHandCursor);
                update();
                return;
            }
        }
    }

    void mouseMoveEvent(QMouseEvent *ev) override
    {
        if (m_dragIdx < 0)
        {
            bool overHandle = false;
            for (int i = 0; i < m_slots.size(); ++i)
                if (handleRect(i).contains(ev->pos())) { overHandle = true; break; }
            setCursor(overHandle ? Qt::OpenHandCursor : Qt::ArrowCursor);
            return;
        }
        if (isVerticalCrossbar(m_dragIdx))
        {
            // 2D placement: vertical = height (Along), horizontal = cross-shift.
            const QRect bar = vBarRect();
            if (bar.height() > 0)
            {
                float dOff = -float(qlcEventPos(ev).y() - m_anchorPx) / float(bar.height()) * m_len;
                m_slots[m_dragIdx].offset = qBound(0.0f, m_anchorOff + dOff, m_len);
            }
            const qreal sc = hScalePx();
            if (sc > 0.0)
            {
                float c = m_anchorCross + float(qlcEventPos(ev).x() - m_anchorPxX) / float(sc);
                if (qAbs(c * sc) < 9.0)   // bump-snap to centred on the truss
                    c = 0.0f;
                m_slots[m_dragIdx].barCross = c;
            }
            update();
            return;
        }
        if (m_vertical)
        {
            const QRect bar = vBarRect();
            if (bar.height() <= 0) return;
            // Moving up (smaller y) increases offset for a tower
            float delta = -float(qlcEventPos(ev).y() - m_anchorPx) / float(bar.height()) * m_len;
            m_slots[m_dragIdx].offset = qBound(0.0f, m_anchorOff + delta, m_len);
        }
        else
        {
            const QRect bar = hBarRect();
            if (bar.width() <= 0) return;
            float delta = float(qlcEventPos(ev).x() - m_anchorPx) / float(bar.width()) * m_len;
            m_slots[m_dragIdx].offset = qBound(0.0f, m_anchorOff + delta, m_len);
        }
        update();
    }

    void mouseReleaseEvent(QMouseEvent *) override
    {
        m_dragIdx = -1;
        setCursor(Qt::ArrowCursor);
        update();
    }

private:
    float       m_len;
    QList<Slot> m_slots;
    bool        m_vertical     = false;
    int         m_dragIdx   = -1;
    int         m_anchorPx  = 0;
    int         m_anchorPxX = 0;     ///< x anchor for 2D crossbar drag
    float       m_anchorOff = 0.0f;
    float       m_anchorCross = 0.0f;
    std::function<void(float)> m_addBarCb;
};

// ---------------------------------------------------------------------------

void Monitor::slotEditTruss(quint32 tid)
{
    Truss *t = m_props->truss(tid);
    if (!t) return;
    RigEditSession edit(this);


    QDialog editDlg(this);
    // Named by KIND: a truss and its auto-group share a name, and both used to
    // open a window titled identically, with no way to tell which you had.
    editDlg.setWindowTitle(tr("Lighting Studio Editor — Truss %1").arg(t->name()));
    editDlg.setMinimumWidth(420);

    QVBoxLayout *vl   = new QVBoxLayout(&editDlg);
    QFormLayout *form = new QFormLayout;

    QLineEdit *nameEdit = new QLineEdit(t->name(), &editDlg);
    form->addRow(tr("Name:"), nameEdit);

    QComboBox *typeCb = new QComboBox(&editDlg);
    typeCb->addItems({ tr("Horizontal (flat / in-plane)"),
                       tr("Vertical (tower / hanging drop)"),
                       tr("Ground (floor)") });
    typeCb->setCurrentIndex(static_cast<int>(t->type()));
    typeCb->setToolTip(tr("The PLANE, not the on-screen direction: a Horizontal "
                          "truss/bar lies flat and can run any way in the plane — "
                          "its screen orientation is the Direction angle below. "
                          "Vertical = a tower, or (as a bar) a drop that hangs down."));
    form->addRow(tr("Type:"), typeCb);

    const bool isFeet_e = FeetInchesSpinBox::valuesInFeet();   // the fields' numbers; shown in Settings > Units
    const double toDisp_e   = isFeet_e ? 3.28084 : 1.0;
    const double fromDisp_e = isFeet_e ? (1.0 / 3.28084) : 1.0;
    const double posRange_e = isFeet_e ? 164.0 : 50.0;
    const double lenMax_e   = isFeet_e ? 328.0 : 100.0;
    const double zMax_e     = isFeet_e ? 98.4  : 30.0;
    const double wMax_e     = isFeet_e ? 16.4  : 5.0;

    QDoubleSpinBox *originX = new FeetInchesSpinBox(isFeet_e, &editDlg);
    originX->setRange(-posRange_e, posRange_e);
    originX->setValue(t->origin().x() * toDisp_e);
    form->addRow(tr("Origin X:"), originX);

    QDoubleSpinBox *originY = new FeetInchesSpinBox(isFeet_e, &editDlg);
    originY->setRange(-posRange_e, posRange_e);
    originY->setValue(t->origin().y() * toDisp_e);
    form->addRow(tr("Origin Y:"), originY);

    QDoubleSpinBox *originZ = new FeetInchesSpinBox(isFeet_e, &editDlg);
    originZ->setRange(double(m_props->lowestGround()) * toDisp_e, zMax_e);   // from the deck
    originZ->setValue(t->origin().z() * toDisp_e);
    form->addRow(tr("Height Z:"), originZ);

    float existingAngle = float(qRadiansToDegrees(
        qAtan2(double(t->direction().y()), double(t->direction().x()))));
    if (existingAngle < 0) existingAngle += 360.0f;
    QDoubleSpinBox *dirAngle = new QDoubleSpinBox(&editDlg);
    dirAngle->setRange(0, 359); dirAngle->setSuffix(QString::fromUtf8("°"));
    dirAngle->setDecimals(1); dirAngle->setValue(existingAngle);
    dirAngle->setToolTip(tr("On-screen run of a flat truss/bar: 0° = points stage-"
                            "right, 90° = points upstage. This is what makes it look "
                            "horizontal or vertical on the 2D map."));
    form->addRow(tr("Direction (°):"), dirAngle);

    QDoubleSpinBox *lenSpin = new FeetInchesSpinBox(isFeet_e, &editDlg);
    lenSpin->setRange(0.1, lenMax_e);
    lenSpin->setValue(t->length() * toDisp_e);
    form->addRow(tr("Length:"), lenSpin);

    QDoubleSpinBox *widthSpin = new FeetInchesSpinBox(isFeet_e, &editDlg);
    widthSpin->setRange(0.05, wMax_e);
    widthSpin->setValue(t->width() * toDisp_e);
    form->addRow(tr("Width:"), widthSpin);

    QComboBox *profileCb = new QComboBox(&editDlg);
    profileCb->addItem(tr("Square (box)"), int(Truss::SquareTruss));
    profileCb->addItem(tr("Triangle"),     int(Truss::TriangleTruss));
    profileCb->setCurrentIndex(profileCb->findData(int(t->profile())));
    profileCb->setToolTip(tr("Cross-section shape — drawn distinctly on the map."));
    form->addRow(tr("Profile:"), profileCb);

    // --- Stand on a Stand: origin rides the stand top (Origin X/Y/Z ignored) ---
    QComboBox *standCb = new QComboBox(&editDlg);
    standCb->addItem(tr("(free — on the floor)"), quint32(Stand::invalidId()));
    for (Stand *st : m_props->stands())
    {
        standCb->addItem(st->name().isEmpty() ? tr("Stand %1").arg(st->id()) : st->name(), st->id());
        if (st->id() == t->standId())
            standCb->setCurrentIndex(standCb->count() - 1);
    }
    standCb->setToolTip(tr("Stand this truss ON a stand — its origin then rides "
                           "the stand top and follows it."));
    form->addRow(tr("On stand:"), standCb);

    /* Its other end on a second stand: a horizontal truss between two stands
       (a goal post), its run and length following them. */
    QComboBox *endStandCb = new QComboBox(&editDlg);
    endStandCb->setObjectName(QStringLiteral("trussEndStand"));
    endStandCb->addItem(tr("(none — own length)"), quint32(Stand::invalidId()));
    for (Stand *st : m_props->stands())
    {
        endStandCb->addItem(st->name().isEmpty() ? tr("Stand %1").arg(st->id()) : st->name(), st->id());
        if (st->id() == t->endStandId())
            endStandCb->setCurrentIndex(endStandCb->count() - 1);
    }
    endStandCb->setToolTip(tr("A horizontal truss between two stands: its other end rests on this "
                              "one, and its direction and length follow the two stands."));
    form->addRow(tr("Other end on stand:"), endStandCb);
    auto spanState = [=]() {
        const bool horizontal = typeCb->currentIndex() == int(Truss::Horizontal);
        const bool onStand = standCb->currentData().toUInt() != Stand::invalidId();
        endStandCb->setEnabled(horizontal && onStand);
        const bool spans = endStandCb->isEnabled()
                           && endStandCb->currentData().toUInt() != Stand::invalidId()
                           && endStandCb->currentData().toUInt() != standCb->currentData().toUInt();
        // The stands set them.
        lenSpin->setEnabled(!spans);
        dirAngle->setEnabled(!spans);
    };
    connect(typeCb, QOverload<int>::of(&QComboBox::currentIndexChanged), &editDlg, [=](int) { spanState(); });
    connect(standCb, QOverload<int>::of(&QComboBox::currentIndexChanged), &editDlg, [=](int) { spanState(); });
    connect(endStandCb, QOverload<int>::of(&QComboBox::currentIndexChanged), &editDlg, [=](int) { spanState(); });
    spanState();

    /* A sock: diffusing fabric over the truss, for LED bars rigged Inside it
       to glow through. Its colour (white unless told otherwise) and the
       stretch of the truss it covers. */
    /* Two lines, as a tower's faces: on one, the colour button was drawn
       over the box beside it (UX-34). */
    QWidget *sockRow = new QWidget(&editDlg);
    QVBoxLayout *sockCol = new QVBoxLayout(sockRow);
    sockCol->setContentsMargins(0, 0, 0, 0);
    QHBoxLayout *sockLay = new QHBoxLayout;
    QHBoxLayout *sockRangeLay = new QHBoxLayout;
    sockCol->addLayout(sockLay);
    sockCol->addLayout(sockRangeLay);
    QCheckBox *sockCb = new QCheckBox(tr("Sock"), sockRow);
    sockCb->setChecked(t->hasSock());
    sockCb->setToolTip(tr("A diffusing fabric sleeve over the truss: LED bars rigged "
                          "Inside it glow through it instead of throwing beams"));
    QColor *sockColour = new QColor(t->sockColour());
    ColourSwatchButton *sockColourBtn = new ColourSwatchButton(*sockColour, tr("Sock colour"), sockRow);
    sockColourBtn->setResetColour(Qt::white);
    sockColourBtn->setToolTip(tr("The sock's colour"));
    QDoubleSpinBox *sockFromSpin = new FeetInchesSpinBox(isFeet_e, sockRow);
    QDoubleSpinBox *sockToSpin = new FeetInchesSpinBox(isFeet_e, sockRow);
    for (QDoubleSpinBox *sp : { sockFromSpin, sockToSpin })
    {
        sp->setRange(0.0, lenMax_e);
        sp->setDecimals(2);
    }
    sockFromSpin->setValue(t->sockFrom() * toDisp_e);
    sockToSpin->setValue(t->sockTo() * toDisp_e);
    sockFromSpin->setToolTip(tr("Where along the truss the sock starts"));
    sockToSpin->setToolTip(tr("Where along the truss it ends -- its far end covers the whole truss"));
    sockLay->addWidget(sockCb);
    sockLay->addWidget(sockColourBtn);
    sockLay->addStretch(1);
    sockRangeLay->addWidget(new QLabel(tr("from"), sockRow));
    sockRangeLay->addWidget(sockFromSpin, 1);
    sockRangeLay->addWidget(new QLabel(tr("to"), sockRow));
    sockRangeLay->addWidget(sockToSpin, 1);
    form->addRow(tr("Sock:"), sockRow);
    QString *sockPattern = new QString(t->sockPattern());
    float *sockOpacity = new float(t->sockPatternOpacity());
    std::function<void()> applySockFn;               // set below, once the canvas exists
    QWidget *sockPatternRow = makePatternPicker(&editDlg, sockPattern, sockOpacity, [&applySockFn]() {
        if (applySockFn) applySockFn();
    });
    sockPatternRow->setEnabled(t->hasSock());
    form->addRow(tr("Sock printed:"), sockPatternRow);

    // --- Bar attachment: make this truss a "bar" hung on a parent truss ---
    QComboBox *parentCb = new QComboBox(&editDlg);
    parentCb->addItem(tr("(free — not a bar)"), Truss::invalidId());
    for (Truss *pt : m_props->trusses())
        if (pt->id() != tid)   // can't parent to self
            parentCb->addItem(pt->name().isEmpty() ? tr("Truss %1").arg(pt->id()) : pt->name(),
                              pt->id());
    { int pidx = parentCb->findData(t->parentTrussId()); parentCb->setCurrentIndex(pidx >= 0 ? pidx : 0); }
    parentCb->setToolTip(tr("Hang this truss as a BAR on a parent truss. Its origin "
                            "then follows the parent (Origin X/Y/Z are ignored)."));
    form->addRow(tr("Bar on truss:"), parentCb);

    // Along the parent truss (slides top↔bottom on a tower, left↔right overhead).
    QDoubleSpinBox *alongSpin = new FeetInchesSpinBox(isFeet_e, &editDlg);
    alongSpin->setRange(-lenMax_e, lenMax_e);
    alongSpin->setValue(t->parentOffset() * toDisp_e);
    alongSpin->setToolTip(tr("Position ALONG the parent truss"));
    QLabel *alongLbl = new QLabel(tr("Along truss:")); form->addRow(alongLbl, alongSpin);

    // Which face of the truss the bar rides (stage-relative).
    QComboBox *faceCb = new QComboBox(&editDlg);
    faceCb->addItem(tr("Bottom (under-hung)"), Truss::FaceBottom);
    faceCb->addItem(tr("Top"),                 Truss::FaceTop);
    faceCb->addItem(tr("Downstage (front)"),   Truss::FaceDownstage);
    faceCb->addItem(tr("Upstage (back)"),      Truss::FaceUpstage);
    faceCb->addItem(tr("Stage right"),         Truss::FaceStageRight);
    faceCb->addItem(tr("Stage left"),          Truss::FaceStageLeft);
    faceCb->setCurrentIndex(faceCb->findData(t->barFace()));
    faceCb->setToolTip(tr("Which side of the truss the bar mounts on — e.g. "
                          "Downstage to face the audience."));
    QLabel *faceLbl = new QLabel(tr("Face:")); form->addRow(faceLbl, faceCb);

    // Stand-off off that face (the drop / reach).
    QDoubleSpinBox *standoffSpin = new FeetInchesSpinBox(isFeet_e, &editDlg);
    standoffSpin->setRange(0, zMax_e);
    standoffSpin->setValue(t->barStandoff() * toDisp_e);
    standoffSpin->setToolTip(tr("Distance off that face (0 = on the truss)"));
    QLabel *standoffLbl = new QLabel(tr("Stand-off:")); form->addRow(standoffLbl, standoffSpin);

    // The bar's run.
    QComboBox *runCb = new QComboBox(&editDlg);
    runCb->addItem(tr("Along (parallel to truss)"),   Truss::RunAlong);
    runCb->addItem(tr("Across (pipe / cross-bar)"),   Truss::RunAcross);
    runCb->addItem(tr("Drop (hangs straight down)"),  Truss::RunDrop);
    runCb->setCurrentIndex(runCb->findData(t->barRun()));
    runCb->setToolTip(tr("How the bar runs: along the truss, out as a pipe, or "
                         "hanging straight down."));
    QLabel *runLbl = new QLabel(tr("Run:")); form->addRow(runLbl, runCb);

    // A bar's geometry is DERIVED — hide the raw Origin/Direction/Type rows when
    // this truss is a bar (and toggle live as the parent combo changes).
    auto setBarMode = [&](bool isBar) {
        alongLbl->setVisible(isBar); alongSpin->setVisible(isBar);
        faceLbl->setVisible(isBar);  faceCb->setVisible(isBar);
        standoffLbl->setVisible(isBar); standoffSpin->setVisible(isBar);
        runLbl->setVisible(isBar);   runCb->setVisible(isBar);
        // Raw geometry only for free trusses.
        typeCb->setEnabled(!isBar);
        originX->setEnabled(!isBar); originY->setEnabled(!isBar); originZ->setEnabled(!isBar);
        dirAngle->setEnabled(!isBar);
    };
    setBarMode(parentCb->currentData().toUInt() != Truss::invalidId());
    connect(parentCb, QOverload<int>::of(&QComboBox::currentIndexChanged), &editDlg,
            [=](int){ setBarMode(parentCb->currentData().toUInt() != Truss::invalidId()); });

    // LIVE PREVIEW: apply the bar's mount params to the canvas as they change
    // (only while it's already a bar), so the user sees it before committing.
    auto applyBarPreview = [=]() {
        if (!t->isChildBar())
            return;
        t->setParentOffset(float(alongSpin->value() * fromDisp_e));
        t->setBarFace(faceCb->currentData().toInt());
        t->setBarStandoff(float(standoffSpin->value() * fromDisp_e));
        t->setBarRun(runCb->currentData().toInt());
        t->setLength(lenSpin->value() * fromDisp_e);
        m_props->recomputeChildTrusses();
        m_graphicsView->followParentTrusses();
    };
    connect(alongSpin,    QOverload<double>::of(&QDoubleSpinBox::valueChanged), &editDlg, [=](double){ applyBarPreview(); });
    connect(standoffSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &editDlg, [=](double){ applyBarPreview(); });
    connect(lenSpin,      QOverload<double>::of(&QDoubleSpinBox::valueChanged), &editDlg, [=](double){ applyBarPreview(); });
    connect(faceCb,       QOverload<int>::of(&QComboBox::currentIndexChanged),  &editDlg, [=](int){ applyBarPreview(); });
    connect(runCb,        QOverload<int>::of(&QComboBox::currentIndexChanged),  &editDlg, [=](int){ applyBarPreview(); });

    // ------------------------------------------------------------------
    // Fixture placement strip
    // ------------------------------------------------------------------
    QList<TrussStripWidget::Slot> stripSlots;
    const QMap<quint32, FixtureRigProps> &allRig = m_props->fixtureRigPropsMap();
    for (auto it = allRig.cbegin(); it != allRig.cend(); ++it)
    {
        if (it.value().trussId != tid) continue;
        TrussStripWidget::Slot s;
        s.fid    = it.key();
        s.offset = it.value().trussOffset;
        Fixture *fxi = m_doc->fixture(s.fid);
        s.name = fxi ? fxi->name() : QString("Fixture %1").arg(s.fid);
        s.gelColor = m_graphicsView->fixtureGelColor(s.fid);
        stripSlots.append(s);
    }
    // Child BARS hung on this truss also ride the strip (draggable to reposition
    // their attach point — "place bar on truss" via the Fixture Placement strip,
    // which sits on the side for vertical trusses).
    for (Truss *bar : m_props->trusses())
    {
        if (bar->parentTrussId() != tid)
            continue;
        TrussStripWidget::Slot s;
        s.fid    = Fixture::invalidId();
        s.barTrussId = bar->id();
        // Segment length on the strip = the bar's extent along the PARENT'S strip
        // axis. A tower's strip runs in height, so only a DROP bar extends along
        // it; a flat truss's strip runs along it, so only an ALONG bar does.
        // Everything else is a point marker at its attach position.
        if (t->type() == Truss::Vertical)
            s.barLength = (bar->barRun() == Truss::RunDrop) ? bar->length() : 0.0f;
        else
            s.barLength = (bar->barRun() == Truss::RunAlong) ? bar->length() : 0.0f;
        s.barRun     = bar->barRun();
        s.barTrueLen = bar->length();
        s.barCross   = bar->barCrossShift();
        s.offset = bar->parentOffset();
        s.name   = bar->name().isEmpty() ? tr("Bar %1").arg(bar->id()) : bar->name();
        stripSlots.append(s);
    }
    // Sort by current offset so overlapping handles are predictable
    std::sort(stripSlots.begin(), stripSlots.end(),
              [](const TrussStripWidget::Slot &a, const TrussStripWidget::Slot &b){
                  return a.offset < b.offset; });

    bool isVertical = (t->type() == Truss::Vertical);
    TrussStripWidget *strip = new TrussStripWidget(t->length(), stripSlots, isVertical, &editDlg);
    connect(lenSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            [strip, fromDisp_e](double v){ strip->setTrussLength(float(v * fromDisp_e)); });

    // Right-click the strip → "Add bar here": create a child bar attached at the
    // clicked offset and show it as a draggable marker. The callback only fires
    // while the modal dialog is open, so a stack-local tracks the bars created
    // here — a Cancel removes them again.
    QList<quint32> barsCreatedHere;
    strip->setAddBarCallback([this, tid, t, strip, &barsCreatedHere](float offset) {
        const quint32 barId = createBarOnTruss(tid, offset);
        if (barId == Truss::invalidId())
            return;
        barsCreatedHere.append(barId);
        Truss *bar = m_props->truss(barId);
        // Extent along the PARENT'S strip axis (same rule as the pre-existing
        // bars): a horizontal pipe on a vertical tower is a point, not a pipe.
        float ext = 0.0f;
        if (bar != nullptr)
        {
            if (t->type() == Truss::Vertical)
                ext = (bar->barRun() == Truss::RunDrop) ? bar->length() : 0.0f;
            else
                ext = (bar->barRun() == Truss::RunAlong) ? bar->length() : 0.0f;
        }
        strip->addBarSlot(barId, bar ? bar->name() : tr("Bar"), offset, ext,
                          bar ? bar->barRun() : 0, bar ? bar->length() : 0.0f);
    });

    QLabel *stripLabel = new QLabel(tr("Fixture Placement  (drag to reposition; "
                                       "right-click to add a bar)"), &editDlg);
    QFont sf = stripLabel->font(); sf.setBold(true); stripLabel->setFont(sf);

    // Truss geometry pane = just the form; fixtures are placed directly in the
    // full graphical canvas (drag along the truss), like every other object — no
    // separate placement strip. The strip object stays alive only so any child-
    // bar writes on OK keep working; it is NOT shown.
    stripLabel->setVisible(false);
    strip->setVisible(false);
    StructureStudioView *studioView = nullptr;
    QWidget *geomW = new QWidget(&editDlg);
    QVBoxLayout *gvl = new QVBoxLayout(geomW);
    gvl->setContentsMargins(0, 0, 0, 0);
    gvl->addLayout(form);
    QWidget *bodyPane = makeStudioPane(&editDlg, 2 /*Truss*/, tid, geomW, &studioView);
    auto reloadStudio = [studioView]() { if (studioView) studioView->reload(); };
    // Free-truss geometry applies live so the canvas tracks the fields.
    auto applyGeomLive = [=]() {
        if (t->isChildBar()) { reloadStudio(); return; }
        t->setType(static_cast<Truss::TrussType>(typeCb->currentIndex()));
        t->setOrigin(QVector3D(originX->value() * fromDisp_e,
                               originY->value() * fromDisp_e,
                               originZ->value() * fromDisp_e));
        const float rad = float(qDegreesToRadians(dirAngle->value()));
        t->setDirection(QPointF(qCos(rad), qSin(rad)));
        t->setLength(lenSpin->value() * fromDisp_e);
        t->setWidth(widthSpin->value() * fromDisp_e);
        t->setProfile(static_cast<Truss::Profile>(profileCb->currentData().toInt()));
        reloadStudio();
    };
    for (QDoubleSpinBox *sp : { originX, originY, originZ, dirAngle, lenSpin, widthSpin })
        connect(sp, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &editDlg,
                [applyGeomLive](double){ applyGeomLive(); });
    connect(typeCb, QOverload<int>::of(&QComboBox::currentIndexChanged), &editDlg,
            [applyGeomLive](int){ applyGeomLive(); });
    connect(profileCb, QOverload<int>::of(&QComboBox::currentIndexChanged), &editDlg,
            [applyGeomLive](int){ applyGeomLive(); });
    // The sock applies live too: tick it and the canvas wraps the truss.
    auto applySock = [=]() {
        t->setSock(sockCb->isChecked());
        t->setSockColour(*sockColour);
        const float to = float(sockToSpin->value() * fromDisp_e);
        t->setSockRange(float(sockFromSpin->value() * fromDisp_e),
                        qAbs(to - t->length()) < 1e-3f ? -1.0f : to);   // its end: follows the length
        t->setSockPattern(*sockPattern);
        t->setSockPatternOpacity(*sockOpacity);
        sockColourBtn->setEnabled(sockCb->isChecked());
        sockFromSpin->setEnabled(sockCb->isChecked());
        sockToSpin->setEnabled(sockCb->isChecked());
        sockPatternRow->setEnabled(sockCb->isChecked());
        reloadStudio();
    };
    applySockFn = applySock;
    sockColourBtn->setEnabled(t->hasSock());
    sockFromSpin->setEnabled(t->hasSock());
    sockToSpin->setEnabled(t->hasSock());
    connect(sockCb, &QCheckBox::toggled, &editDlg, [applySock](bool) { applySock(); });
    connect(sockFromSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &editDlg,
            [applySock](double) { applySock(); });
    connect(sockToSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &editDlg,
            [applySock](double) { applySock(); });
    connect(sockColourBtn, &ColourSwatchButton::colourChanged, &editDlg,
            [sockColour, applySock](const QColor &c) {
        *sockColour = c;
        applySock();
    });
    QObject::connect(&editDlg, &QObject::destroyed, [sockColour, sockPattern, sockOpacity]() {
        delete sockColour;
        delete sockPattern;
        delete sockOpacity;
    });

    // The bar-preview hooks already recompute a child bar — mirror onto the canvas.
    connect(alongSpin,    QOverload<double>::of(&QDoubleSpinBox::valueChanged), &editDlg, [reloadStudio](double){ reloadStudio(); });
    connect(standoffSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &editDlg, [reloadStudio](double){ reloadStudio(); });

    Q_UNUSED(isVertical)
    vl->addWidget(bodyPane, 1);
    // Tall enough that the Geometry form's ten-plus rows and the fixtures/bars
    // list below it don't have to fight each other for space by default.
    editDlg.resize(960, 700);

    QDialogButtonBox *btns = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &editDlg);
    vl->addWidget(btns);
    connect(btns, &QDialogButtonBox::accepted, &editDlg, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, &editDlg, &QDialog::reject);

    holdWhileLocked(&editDlg, btns, QStringLiteral("truss"), tid, t->name(),
                    { typeCb, originX, originY, originZ, dirAngle, lenSpin, widthSpin, standCb, endStandCb, parentCb, alongSpin, faceCb, standoffSpin, runCb }, studioView);
    if (editDlg.exec() != QDialog::Accepted)
    {
        edit.cancel();
        return;
    }

    t->setName(nameEdit->text());
    t->setLength(lenSpin->value() * fromDisp_e);
    t->setWidth(widthSpin->value() * fromDisp_e);
    t->setProfile(static_cast<Truss::Profile>(profileCb->currentData().toInt()));

    const quint32 parentId = parentCb->currentData().toUInt();
    t->setParentTrussId(parentId);
    if (t->isChildBar())
    {
        // Truss-LOCAL bar: geometry (origin/direction/type) is DERIVED from these
        // — the raw Type/Origin/Direction fields are ignored for a bar.
        t->setParentOffset(float(alongSpin->value() * fromDisp_e));   // Along
        t->setBarFace(faceCb->currentData().toInt());
        t->setBarStandoff(float(standoffSpin->value() * fromDisp_e));
        t->setBarRun(runCb->currentData().toInt());
        m_props->recomputeChildTrusses();                // derive world geometry now
        m_graphicsView->ensureTrussGroup(parentId);      // bar joins the parent's group
        if (Truss *pt = m_props->truss(parentId))
            if (pt->groupId() != 0)
                t->setGroupId(pt->groupId());
    }
    else
    {
        // Free truss: apply the raw geometry fields.
        t->setType(static_cast<Truss::TrussType>(typeCb->currentIndex()));
        t->setOrigin(QVector3D(originX->value() * fromDisp_e,
                               originY->value() * fromDisp_e,
                               originZ->value() * fromDisp_e));
        const float radians = float(qDegreesToRadians(dirAngle->value()));
        t->setDirection(QPointF(qCos(radians), qSin(radians)));
        // Stand this truss on a Stand (its origin then rides the stand top),
        // and its other end on another (it then spans them).
        t->setStandId(standCb->currentData().toUInt());
        t->setEndStandId(endStandCb->isEnabled() ? endStandCb->currentData().toUInt()
                                                 : quint32(Stand::invalidId()));
        m_props->recomputeStandMounts();
    }

    /* Child-bar positions used to round-trip through the strip's slots on OK
       -- fine while the (now permanently hidden) strip was the only way to
       move one. It is not anymore: a bar dragged on the canvas
       (StructureStudioView::dragBarTo()) already writes straight to the live
       Truss the moment you drag it, same as a fixture always has. Reading
       strip->placements() here unconditionally OVERWROTE that with
       whatever offset the bar had when this dialog first opened -- so a
       canvas drag looked like it worked (it moved on screen immediately)
       right up until OK silently put it back ("moving the bar to the top of
       the truss didn't save its vertical position"). recomputeChildTrusses()
       still runs, in case this dialog's OWN fields (Length/Width/Origin —
       T-1's own geometry, which a bar's derived position depends on) changed. */
    m_props->recomputeChildTrusses();   // bars re-derive origin from THIS truss's own edits

    // followParentTrusses() redraws trusses AND re-derives/repositions any child
    // bars (and their fixtures) — needed when the edited truss is a bar's parent.
    m_graphicsView->followParentTrusses();
    if (m_layersPanel) m_layersPanel->reload();   // reflect the new truss name in the tree
    m_doc->setModified();
    edit.accept();
}

void Monitor::slotAddTruss()
{
    Q_ASSERT(m_graphicsView != NULL);

    QDialog dlg(this);
    dlg.setWindowTitle(tr("Add Truss"));
    QFormLayout *form = new QFormLayout(&dlg);

    QLineEdit *nameEdit = new QLineEdit(&dlg);
    nameEdit->setPlaceholderText(tr("e.g. Front Wash"));
    form->addRow(tr("Name:"), nameEdit);

    QComboBox *typeCb = new QComboBox(&dlg);
    typeCb->addItems({ tr("Horizontal"), tr("Vertical"), tr("Ground") });
    form->addRow(tr("Type:"), typeCb);

    // Pre-fill origin from the right-click position if invoked via context menu.
    QPointF pendMm = m_pendingAddScenePos.isNull()
                     ? QPointF(0, 0)
                     : m_graphicsView->pixelsToRealPosition(
                           m_pendingAddScenePos.x(), m_pendingAddScenePos.y());
    m_pendingAddScenePos = QPointF();

    const bool isFeet_a = FeetInchesSpinBox::valuesInFeet();   // the fields' numbers; shown in Settings > Units
    const double toDisp_a   = isFeet_a ? 3.28084 : 1.0;
    const double fromDisp_a = isFeet_a ? (1.0 / 3.28084) : 1.0;
    const double posRange_a = isFeet_a ? 164.0 : 50.0;
    const double lenMax_a   = isFeet_a ? 328.0 : 100.0;
    const double zMax_a     = isFeet_a ? 98.4  : 30.0;
    const double wMax_a     = isFeet_a ? 16.4  : 5.0;

    QDoubleSpinBox *originX = new FeetInchesSpinBox(isFeet_a, &dlg);
    originX->setRange(-posRange_a, posRange_a);
    originX->setValue(pendMm.x() / 1000.0 * toDisp_a);
    form->addRow(tr("Origin X (stage left):"), originX);

    QDoubleSpinBox *originY = new FeetInchesSpinBox(isFeet_a, &dlg);
    originY->setRange(-posRange_a, posRange_a);
    originY->setValue(pendMm.y() / 1000.0 * toDisp_a);
    form->addRow(tr("Origin Y (downstage):"), originY);

    QDoubleSpinBox *originZ = new FeetInchesSpinBox(isFeet_a, &dlg);
    originZ->setRange(double(m_props->lowestGround()) * toDisp_a, zMax_a);   // from the deck
    originZ->setValue(6.0 * toDisp_a);
    form->addRow(tr("Height Z:"), originZ);

    QDoubleSpinBox *dirAngle = new QDoubleSpinBox(&dlg);
    dirAngle->setRange(0, 359); dirAngle->setSuffix(QString::fromUtf8("°")); dirAngle->setDecimals(1);
    form->addRow(tr("Direction (° from stage-right):"), dirAngle);

    QDoubleSpinBox *length = new FeetInchesSpinBox(isFeet_a, &dlg);
    length->setRange(0.1, lenMax_a);
    length->setValue(6.0 * toDisp_a);
    form->addRow(tr("Length:"), length);

    QDoubleSpinBox *width = new FeetInchesSpinBox(isFeet_a, &dlg);
    width->setRange(0.05, wMax_a);
    width->setValue(0.29 * toDisp_a);
    form->addRow(tr("Width:"), width);

    QDialogButtonBox *btns = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    form->addRow(btns);
    connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    if (dlg.exec() != QDialog::Accepted)
        return;
    quint32 layer = 0;
    if (!askPlacementLayer(&layer))
    {
        return;
    }

    RigStep step(m_graphicsView);       // one undo step
    Truss *t = m_props->addTruss();
    t->setName(nameEdit->text().isEmpty()
               ? tr("Truss %1").arg(t->id() + 1) : nameEdit->text());
    t->setType(static_cast<Truss::TrussType>(typeCb->currentIndex()));
    t->setOrigin(QVector3D(originX->value() * fromDisp_a,
                           originY->value() * fromDisp_a,
                           originZ->value() * fromDisp_a));

    float radians = qDegreesToRadians(dirAngle->value());
    t->setDirection(QPointF(qCos(radians), qSin(radians)));
    t->setLength(length->value() * fromDisp_a);
    t->setWidth(width->value() * fromDisp_a);
    t->setLayerId(layer);   // land on the selected layer

    m_graphicsView->updateTrusses();
    if (m_layersPanel) m_layersPanel->reload();
    m_doc->setModified();
}

void Monitor::slotManageTrusses()
{
    Q_ASSERT(m_graphicsView != NULL);

    QDialog dlg(this);
    dlg.setWindowTitle(tr("Manage Trusses"));
    dlg.resize(400, 320);

    QVBoxLayout *vl = new QVBoxLayout(&dlg);
    QListWidget *list = new QListWidget(&dlg);
    vl->addWidget(list);

    auto repopulate = [&]() {
        list->clear();
        for (Truss *t : m_props->trusses())
        {
            QListWidgetItem *item = new QListWidgetItem(
                QString("[%1] %2  (%3)  Z=%4  L=%5")       // in Settings > Units
                    .arg(t->id()).arg(t->name())
                    .arg(Truss::typeToString(t->type()))
                    .arg(MeasurementUnits::formatMetres(double(t->origin().z())),
                         MeasurementUnits::formatMetres(double(t->length()))));
            item->setData(Qt::UserRole, t->id());
            list->addItem(item);
        }
    };
    repopulate();

    QHBoxLayout *btnRow = new QHBoxLayout();
    vl->addLayout(btnRow);

    QPushButton *editBtn   = new QPushButton(tr("Edit…"), &dlg);
    QPushButton *removeBtn = new QPushButton(tr("Remove"), &dlg);
    QPushButton *closeBtn  = new QPushButton(tr("Close"), &dlg);
    btnRow->addWidget(editBtn);
    btnRow->addWidget(removeBtn);
    btnRow->addStretch();
    btnRow->addWidget(closeBtn);

    connect(closeBtn, &QPushButton::clicked, &dlg, &QDialog::accept);

    connect(removeBtn, &QPushButton::clicked, &dlg, [&]() {
        QListWidgetItem *sel = list->currentItem();
        if (!sel) return;
        quint32 tid = sel->data(Qt::UserRole).toUInt();
        if (QMessageBox::question(&dlg, tr("Remove Truss"),
                tr("Remove truss '%1'?").arg(m_props->truss(tid)->name()),
                QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
            return;
        RigEditSession edit(this);
        m_props->removeTruss(tid);
        repopulate();
        m_graphicsView->updateTrusses();
        m_doc->setModified();
    });

    connect(editBtn, &QPushButton::clicked, &dlg, [&]() {
        QListWidgetItem *sel = list->currentItem();
        if (!sel) return;
        quint32 tid = sel->data(Qt::UserRole).toUInt();
        slotEditTruss(tid);
        repopulate();
    });

    dlg.exec();
}

void Monitor::slotShowLabels(bool visible)
{
    Q_ASSERT(m_graphicsView != NULL);

    // Master: bulk-set every layer's labels flag, then render (per-layer flags
    // are the source of truth, so the panel's per-layer toggles stay effective).
    m_graphicsView->showFixturesLabels(visible);
}

void Monitor::slotFixtureMoved(quint32 fid, QPointF pos)
{
    Q_ASSERT(m_graphicsView != NULL);
    // Preserve the mounting height (Z) — an XY move must not zero it, or the
    // fixture would drop to the floor in the elevation views.
    const float z = m_props->fixturePosition(fid, 0, 0).z();
    m_props->setFixturePosition(fid, 0, 0, QVector3D(pos.x(), pos.y(), z));
    m_doc->setModified();
    // The position is only now what the tally should be counting -- the view
    // emitted this before the store had it.
    m_graphicsView->refreshOffGridTally();
    /* The person put it there: a clear moment to look at its pan turn. Not
       an undo putting it back, nor a truss carrying it. */
    if (!m_graphicsView->quietMoves())
        schedulePanTurns({ fid });
}

void Monitor::slotViewClicked()
{
    Q_ASSERT(m_graphicsView != NULL);

    hideFixtureItemEditor();

    const QList<quint32> ids = m_graphicsView->pickAfterClick(m_doc->programmer()->markedSelection());
    pickFixtures(ids);
    offerSelectionHint(ids);
}

void Monitor::offerSelectionHint(const QList<quint32> &ids)
{
    if (m_graphicsView == NULL)
        return;
    if (m_selectionHint == NULL)
    {
        m_selectionHint = new SelectionHintChip(m_doc, m_graphicsView);
        connect(m_selectionHint, &SelectionHintChip::offerChanged, this, [this]() {
            const SelectionShape::Hint h = m_selectionHint->hint();
            m_graphicsView->setHintedFixtures(m_selectionHint->isOffering()
                                              && h.kind == SelectionShape::Hint::AddMissing
                                              ? h.fixtures : QList<quint32>());
        });
    }
    /* Q201: a group but for one or two (or one stray), or a member just
       outside the band dragged: offered, never applied. */
    const QHash<quint32, QPointF> centres = m_graphicsView->fixtureCentres();
    const SelectionShape::Hint h = SelectionShape::hint(m_doc, ids, centres, m_graphicsView->lastRubberBand());
    QRectF around;
    for (quint32 fid : ids)
        if (centres.contains(fid))
            around |= QRectF(centres.value(fid), QSizeF(1, 1));
    const QPoint anchor = around.isNull() ? QPoint()
                                          : m_graphicsView->mapFromScene(around.bottomRight());
    m_selectionHint->offer(h, anchor);
}

void Monitor::pickFixtures(const QList<quint32> &ids, bool inRigView)
{
    WhyOnPanel::noteSelection(ids);     // ⌘I opens on it
    // One selection (Q201): the programmer's target, the Workbench's too.
    m_doc->programmer()->setProgrammerSelection(ids, inRigView ? ProgrammerController::PickedInRigView
                                                               : ProgrammerController::PickedOnPlot);
    // The Show Tree's Workbench jumps to the fixture's layer.
    emit fixturesSelected(ids);
}

void Monitor::hideFixtureItemEditor()
{
    // No-op: fixture properties are now shown in a modal popup dialog.
}

void Monitor::showFixturePropertiesById(quint32 fxId)
{
    MonitorFixtureItem *item = m_graphicsView->fixtureItemForId(fxId);
    if (item)
    {
        // Select the item and use the full editor (includes position/rotation/gel)
        m_graphicsView->scene()->clearSelection();
        item->setSelected(true);
        // By id, not by what the selection kept: a fixture on a hidden or
        // locked layer is not selectable and the editor used to not open.
        showFixtureItemEditor(QList<quint32>() << fxId);
    }
    else
    {
        // Fixture not placed in 2D view — show the compact test-only dialog
        Fixture *fxi = m_doc->fixture(fxId);
        if (!fxi) return;

        QDialog dlg(this);
        dlg.setWindowTitle(tr("Fixture Test — %1").arg(fxi->name()));
        QVBoxLayout *vl = new QVBoxLayout(&dlg);

        // Header
        QLabel *nameLabel = new QLabel(QString("<b>%1</b>").arg(fxi->name()), &dlg);
        vl->addWidget(nameLabel);
        if (fxi->fixtureDef())
        {
            QLabel *typeLabel = new QLabel(
                fxi->fixtureDef()->manufacturer() + " " + fxi->fixtureDef()->model(), &dlg);
            typeLabel->setStyleSheet("color:#aaa; font-size:10px;");
            vl->addWidget(typeLabel);
        }

        // Address info
        QString addrStr = tr("Universe %1 • Ch %2")
            .arg(int(fxi->universe()) + 1).arg(int(fxi->address()) + 1);
        if (fxi->channels() > 1)
            addrStr += tr("–%1").arg(int(fxi->address()) + int(fxi->channels()));
        if (!fxi->isPatched())
            addrStr = tr("Unpatched (inventory)");
        QLabel *addrLabel = new QLabel(addrStr, &dlg);
        addrLabel->setStyleSheet("color:#aaa; font-size:10px;");
        vl->addWidget(addrLabel);

        QFrame *sep = new QFrame; sep->setFrameShape(QFrame::HLine); vl->addWidget(sep);

        // Identify / Reset buttons (same logic as full dialog)
        int resetCh = -1; uchar resetVal = 0;
        int identifyCh = -1; uchar identifyVal = 0;
        if (fxi->fixtureMode())
        {
            for (int ci = 0; ci < fxi->fixtureMode()->channels().count(); ci++)
            {
                const QLCChannel *ch = fxi->fixtureMode()->channel(ci);
                if (!ch || ch->group() != QLCChannel::Maintenance) continue;
                for (const QLCCapability *cap : ch->capabilities())
                {
                    const QString capName = cap->name().toLower();
                    if (resetCh < 0 && capName.contains("reset"))
                    { resetCh = ci; resetVal = uchar((cap->min() + cap->max()) / 2); }
                    if (identifyCh < 0 && capName.contains("identif"))
                    { identifyCh = ci; identifyVal = uchar((cap->min() + cap->max()) / 2); }
                }
            }
        }

        if (identifyCh >= 0 || resetCh >= 0)
        {
            QHBoxLayout *hl = new QHBoxLayout;
            auto makeMaintBtn = [&](const QString &label, const QString &sentLabel,
                                    const QString &tip, int ch, uchar val) {
                QPushButton *btn = new QPushButton(label, &dlg);
                btn->setToolTip(tip);
                hl->addWidget(btn);
                if (!fxi->isPatched())
                {
                    btn->setEnabled(false);
                    btn->setToolTip(tr("Patch this fixture first: it is in the inventory and has no DMX address"));
                }
                else if (!maintenanceRefusal(fxi).isEmpty())
                {
                    btn->setEnabled(false);
                    btn->setToolTip(maintenanceRefusal(fxi));
                }
                connect(btn, &QPushButton::clicked, [=]() {
                    if (!fxi->isPatched())
                        return;
                    sendMaintenance(fxi->id(), ch, val);
                    greyMaintenanceButton(btn); btn->setText(sentLabel);
                    QTimer::singleShot(maintenanceHoldMs(), btn, [btn, label]() {
                        btn->setEnabled(true); btn->setText(label);
                    });
                });
            };
            if (identifyCh >= 0)
                makeMaintBtn(tr("Identify"), tr("Identifying…"),
                             tr("Flash/beep to confirm DMX address"), identifyCh, identifyVal);
            if (resetCh >= 0)
                makeMaintBtn(tr("Reset"), tr("Resetting…"),
                             tr("Send fixture reset (hold ~3s)"), resetCh, resetVal);
            hl->addStretch();
            vl->addLayout(hl);
        }

        QDialogButtonBox *bb = new QDialogButtonBox(QDialogButtonBox::Close, &dlg);
        connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
        vl->addWidget(bb);
        dlg.exec();
    }
}

// Live preview of how a moving head's facing reads on the 2D stage layout:
// a body square + green facing arrow (panZeroDir) and a faint pan-range wedge
// over DS/US/SR/SL stage labels. Mirrors MonitorFixtureItem's look so the user
// can confirm orientation before saving without hunting for the icon behind the
// dialog. Plain QWidget (no Q_OBJECT) — same pattern as TrussStripWidget.
class FacingPreviewWidget : public QWidget
{
public:
    explicit FacingPreviewWidget(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setMinimumSize(132, 132);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        setToolTip(tr("Seen from above as the plot is (DS=downstage, US=upstage, SR/SL=stage "
                      "right/left).\nGREEN arrow = where it throws: a mover's Front of device "
                      "(where pan 0 points), a fixed light's face (Back = upstage) or its Pan/Tilt "
                      "aim; a dot when it points straight down (filled) or up (ring). Drag its head "
                      "round to point it: 15° steps, Shift for any angle.\nBLUE arrow and the box = "
                      "the plot symbol's turn -- the picture only, never the aim. Drag the box "
                      "round to turn it.\nPURPLE arc = the pan range, its small arrow the way DMX up "
                      "turns it (Invert pan flips it); RED ✕ = the pan seam."));
        setMouseTracking(true);           // the handles' cursor
        setProperty("panSense", 0);
        setProperty("seam", -1.0);
    }

    /** Let the green arrow's head be dragged round; @p onTurn gets each new
     *  angle (degrees from DS, 0..360) as it turns. */
    void setTurnable(const std::function<void(double)> &onTurn)
    {
        m_onTurn = onTurn;
        setProperty("turnable", bool(onTurn));
    }
    /** Let the symbol's box be dragged round; @p onTurn gets each new
     *  symbol turn (degrees, as the blue arrow points: 0 DS, 90 SR). */
    void setSymbolTurnable(const std::function<void(double)> &onTurn)
    {
        m_onSymbol = onTurn;
        setProperty("symbolTurnable", bool(onTurn));
    }
    /** The label under the dial that says, always, where the green arrow
     *  points ("270° · stage left"); "mixed" while @p mixed. */
    void setReadout(QLabel *label) { m_readout = label; tipChanged(); }
    void setMixed(bool mixed) { m_mixed = mixed; tipChanged(); }

private:
    /* Where the green arrow's head is from the centre: the "greenTip"
       property (tests; null when it is a dot). The readout follows. */
    void tipChanged()
    {
        bool dot = false;
        const QPointF t = greenArrow(&dot);
        setProperty("greenTip", dot ? QPointF() : t);
        if (m_readout != nullptr)
            m_readout->setText(readoutText());
        update();
    }
public:
    /** What the readout says: the angle and its words, or "straight down". */
    QString readoutText() const
    {
        if (m_mixed)
            return tr("mixed");
        if (!m_hasPan)
        {
            const float plan = std::hypot(m_throw.x(), m_throw.y());
            if (plan < kVerticalPlan)
                return m_throw.z() < 0.0f ? tr("straight down") : tr("straight up");
        }
        const double a = std::fmod(std::round(shownAngle() * 10.0) / 10.0 + 360.0, 360.0);
        const QString n = std::abs(a - std::round(a)) < 0.05 ? QString::number(qRound(a) % 360)
                                                             : QString::number(a, 'f', 1);
        return QString::fromUtf8("%1° · %2").arg(n, PanTurn::bearingName(float(a)));
    }

    void setHasPan(bool h)      { m_hasPan = h; tipChanged(); }
    void setFacing(double deg)  { m_facing = float(deg); tipChanged(); }
    void setIconRotation(double deg) { m_rotation = float(deg); setProperty("symbolTurn", deg); update(); }
    void setPanMax(double deg)  { m_panMax = deg > 0 ? float(deg) : 360.0f; update(); }
    /** Which way DMX up turns the head, seen from above: +1 the way the
     *  bearings run (DS -> SR -> US), -1 the other, 0 not drawn. The
     *  "panSense" property (tests). */
    void setPanSense(int sense) { m_panSense = sense; setProperty("panSense", sense); update(); }
    /** The pan seam's bearing, or < 0 for none: the "seam" property. */
    void setSeam(double bearing) { m_seam = bearing; setProperty("seam", bearing); update(); }
    /** A fixed light's throw, a world vector (+X stage left, +Y downstage,
     *  +Z up): drawn as a bearing arrow, or a dot when it is near vertical.
     *  Its bearing (degrees clockwise from downstage, 90 = stage right) and
     *  whether it is drawn as a dot are the "bearing", "vertical" and
     *  "pointsDown" properties (tests). */
    void setThrow(const QVector3D &d)
    {
        m_throw = d.lengthSquared() > 1e-8f ? d.normalized() : QVector3D(0.0f, 1.0f, 0.0f);
        const float plan = std::hypot(m_throw.x(), m_throw.y());
        float b = float(qRadiansToDegrees(qAtan2(-m_throw.x(), m_throw.y())));
        if (b < 0.0f)
            b += 360.0f;
        setProperty("vertical", plan < kVerticalPlan);
        setProperty("pointsDown", m_throw.z() < 0.0f);
        setProperty("bearing", double(b));
        tipChanged();
    }
    QVector3D throwDir() const { return m_throw; }

protected:
    double shownAngle() const
    {
        return m_hasPan ? double(m_facing)
                        : std::fmod(qRadiansToDegrees(qAtan2(-m_throw.x(), m_throw.y())) + 360.0, 360.0);
    }
    /* The green arrow from the centre: its tip (widget centre at 0, 0), and
       whether it is drawn as a dot instead. */
    QPointF greenArrow(bool *dot) const
    {
        *dot = false;
        if (m_hasPan)
            return dirOf(m_facing) * (kBodyHalf + 28.0);
        const float plan = std::hypot(m_throw.x(), m_throw.y());
        if (plan < kVerticalPlan)
        {
            *dot = true;
            return QPointF();
        }
        const float b = float(qRadiansToDegrees(qAtan2(-m_throw.x(), m_throw.y())));
        return dirOf(b) * (kBodyHalf + 10.0 + 18.0 * plan);
    }
    /* Seen from above as the plot draws the stage: DS at the bottom and stage
       right on the LEFT (+X, stage left, is drawn rightward). A bearing goes
       the aim solver's way, (-sin a, cos a): 90 is stage right. This drew
       (sin a, cos a) under SR on the right -- the plot's mirror image. */
    static QPointF dirOf(float angleDeg)
    {
        const qreal a = qDegreesToRadians(qreal(angleDeg));
        return QPointF(-qSin(a), qCos(a));
    }
    bool onGreenHead(const QPointF &pos) const
    {
        if (!m_onTurn)
            return false;
        bool dot = false;
        const QPointF t = greenArrow(&dot);
        if (dot)
            return false;
        // A generous grip round the head, but never the body in the middle.
        const QPointF c = QRectF(rect()).center();
        return QLineF(pos, c + t).length() <= 16.0 && QLineF(pos, c).length() > kBodyHalf + 3.0;
    }
    /* The symbol's box (and a little round it) is its handle. */
    bool onSymbolBox(const QPointF &pos) const
    {
        return m_onSymbol && QLineF(pos, QRectF(rect()).center()).length() <= kBodyHalf + 3.0;
    }
    static double angleAt(const QPointF &d, Qt::KeyboardModifiers mods)
    {
        double deg = qRadiansToDegrees(qAtan2(-d.x(), d.y()));
        // 15-degree steps, as the plot's turns; Shift for any angle.
        if (!(mods & Qt::ShiftModifier))
            deg = qRound(deg / 15.0) * 15.0;
        deg = std::fmod(deg + 720.0, 360.0);
        if (deg >= 359.95)
            deg = 0.0;
        return qRound(deg * 10.0) / 10.0;
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button() == Qt::LeftButton && onGreenHead(e->position()))
        {
            m_turning = true;
            e->accept();
            update();
            return;
        }
        if (e->button() == Qt::LeftButton && onSymbolBox(e->position()))
        {
            m_turningSymbol = true;
            e->accept();
            update();
            return;
        }
        QWidget::mousePressEvent(e);
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (!m_turning && !m_turningSymbol)
        {
            setCursor(onGreenHead(e->position()) || onSymbolBox(e->position()) ? Qt::PointingHandCursor
                                                                               : Qt::ArrowCursor);
            QWidget::mouseMoveEvent(e);
            return;
        }
        const QPointF d = e->position() - QRectF(rect()).center();
        /* The box is grabbed at the middle: it turns once the pointer is
           far enough out to say which way. */
        if (d.manhattanLength() < (m_turningSymbol ? 6.0 : 2.0))
            return;
        const double deg = angleAt(d, e->modifiers());
        if (m_turning && m_onTurn)
            m_onTurn(deg);        // the field, which sets the arrow back here
        else if (m_turningSymbol && m_onSymbol)
            m_onSymbol(deg);      // Symbol turn, which sets the box back here
        e->accept();
    }
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        if (m_turning || m_turningSymbol)
        {
            m_turning = m_turningSymbol = false;
            update();
            e->accept();
            return;
        }
        QWidget::mouseReleaseEvent(e);
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
        const QPointF c = r.center();

        p.fillRect(r, QColor(24, 24, 24));
        p.setPen(QPen(QColor(60, 60, 60), 1));
        p.drawRect(r);

        // Stage-reference labels, as the plot reads: DS bottom, US top, SR left, SL right.
        p.setPen(QColor(150, 150, 150));
        QFont f = p.font(); f.setPixelSize(9); p.setFont(f);
        p.drawText(QRectF(r.left(), r.bottom() - 13, r.width(), 12), Qt::AlignHCenter, tr("DS"));
        p.drawText(QRectF(r.left(), r.top() + 1,     r.width(), 12), Qt::AlignHCenter, tr("US"));
        p.drawText(QRectF(r.right() - 16, r.top(), 15, r.height()), Qt::AlignVCenter | Qt::AlignRight, tr("SL"));
        p.drawText(QRectF(r.left() + 1,   r.top(), 15, r.height()), Qt::AlignVCenter | Qt::AlignLeft,  tr("SR"));

        p.save();
        p.translate(c);
        const qreal bodyHalf = kBodyHalf;

        // Helper: draw an arrow from centre toward dirOf(a) — the 2D fixture
        // item's mapping (0°=DS, 90°=SR on the left, 180°=US, 270°=SL).
        auto drawArrow = [&](float angleDeg, qreal reach, qreal halfHead, const QColor &col) {
            const QPointF dir = dirOf(angleDeg);
            const QPointF tip  = dir * (bodyHalf + reach);
            const QPointF perp(-dir.y(), dir.x());
            const QPointF base = tip - dir * (halfHead * 1.8);
            p.setPen(QPen(col, 2));
            p.drawLine(QPointF(0, 0), tip);
            p.setBrush(col);
            p.setPen(QPen(col, 1));
            QPolygonF head; head << tip << (base + perp * halfHead) << (base - perp * halfHead);
            p.drawPolygon(head);
        };
        auto drawBody = [&](float rotDeg) {
            p.save(); p.rotate(rotDeg);
            p.setPen(QPen(m_turningSymbol ? QColor(90, 150, 230) : QColor(150, 150, 150), m_turningSymbol ? 1.6 : 1.0));
            p.setBrush(QColor(33, 33, 33));
            p.drawRect(QRectF(-bodyHalf, -bodyHalf, 2 * bodyHalf, 2 * bodyHalf));
            p.restore();
        };

        /* No pan: a FIXED fixture throws where its face points -- the side
           of the face included (Back = upstage, Bottom = down, Stage left =
           SL), tilt included -- or where it was aimed by Pan/Tilt (Q100):
           the 3D view's emitDirection() rule (setThrow()). */
        if (!m_hasPan)
        {
            drawBody(m_onSymbol ? m_rotation : 0.0f);
            if (m_onSymbol)
                drawArrow(m_rotation, 20.0, 4.5, QColor(90, 150, 230));   // BLUE = the symbol's turn
            const QVector3D d = m_throw;
            const float plan = std::hypot(d.x(), d.y());
            if (plan < kVerticalPlan)   // within ~15 degrees of vertical: seen end-on
            {
                const QColor g(80, 200, 120);
                p.setPen(QPen(g, 1.6));
                p.setBrush(d.z() < 0.0f ? QBrush(g) : QBrush(Qt::NoBrush));   // filled = down, ring = up
                p.drawEllipse(QPointF(0, 0), 4.5, 4.5);
                p.setBrush(Qt::NoBrush);
                p.drawEllipse(QPointF(0, 0), 9, 9);
            }
            else
            {
                // Bearing, the aim solver's convention: dir = (-sin b, cos b).
                const float b = float(qRadiansToDegrees(qAtan2(-d.x(), d.y())));
                // Shorter the steeper it points (a 45-degree-down unit reads as such).
                drawArrow(b, 10.0 + 18.0 * plan, 5.0, QColor(80, 200, 120));
            }
            p.restore();
            paintTurning(p, c);
            return;
        }

        // Pan-range wedge — centred on the FACING (Front of device).
        const qreal wedgeReach = bodyHalf + 30.0;
        QRectF arcR(-wedgeReach, -wedgeReach, 2 * wedgeReach, 2 * wedgeReach);
        const int startQt = qRound((270.0 - double(m_facing) - double(m_panMax) / 2.0) * 16.0);
        const int spanQt  = qRound(double(m_panMax) * 16.0);
        const QColor purple(160, 120, 210, 170);
        p.setPen(QPen(purple, 2));
        p.setBrush(Qt::NoBrush);
        p.drawArc(arcR, startQt, spanQt);

        /* Which way DMX up turns it: a short arc just outside the wedge,
           through the front, its head the way the pan goes (Invert pan
           flips it). Bearings run clockwise on screen (DS, SR, US). */
        if (m_panSense != 0)
        {
            const qreal rr = wedgeReach + 6.0;
            const double from = double(m_facing) - 28.0 * m_panSense;
            const double to = double(m_facing) + 28.0 * m_panSense;
            QPainterPath path;
            const int steps = 14;
            for (int i = 0; i <= steps; ++i)
            {
                const double a = from + (to - from) * i / steps;
                const QPointF pt = dirOf(float(a)) * rr;
                if (i == 0)
                    path.moveTo(pt);
                else
                    path.lineTo(pt);
            }
            p.setPen(QPen(purple.lighter(130), 1.6));
            p.drawPath(path);
            const QPointF tip = dirOf(float(to)) * rr;
            const qreal ar = qDegreesToRadians(to);
            const QPointF tangent = QPointF(-qCos(ar), -qSin(ar)) * double(m_panSense);   // d(dirOf)/da
            const QPointF perp(-tangent.y(), tangent.x());
            QPolygonF head;
            head << tip + tangent * 4.0 << tip - tangent * 3.0 + perp * 3.5 << tip - tangent * 3.0 - perp * 3.5;
            p.setBrush(purple.lighter(130));
            p.setPen(Qt::NoPen);
            p.drawPolygon(head);
            p.setBrush(Qt::NoBrush);
        }
        // The pan seam: where the head's answer jumps a whole turn.
        if (m_seam >= 0.0)
        {
            const QPointF s = dirOf(float(m_seam)) * wedgeReach;
            p.setPen(QPen(QColor(230, 80, 80), 2));
            p.drawLine(s + QPointF(-4, -4), s + QPointF(4, 4));
            p.drawLine(s + QPointF(-4, 4), s + QPointF(4, -4));
        }

        drawBody(m_rotation);                                  // body: the symbol's turn only
        drawArrow(m_rotation, 20.0, 4.5, QColor(90, 150, 230)); // BLUE = the symbol's turn
        drawArrow(m_facing, 28.0, 5.0, QColor(80, 200, 120));   // GREEN = facing (drives aim)
        p.restore();
        paintTurning(p, c);
    }

    /* Its head is a handle: a ring round it while it can be dragged; while
       it turns, the angle in the corner. */
    void paintTurning(QPainter &p, const QPointF &c)
    {
        bool dot = false;
        const QPointF t = greenArrow(&dot);
        if (!m_onTurn || dot)
            return;
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(80, 200, 120, m_turning ? 255 : 150), 1.2, m_turning ? Qt::SolidLine : Qt::DotLine));
        p.drawEllipse(c + t, 9.0, 9.0);
        if (m_turning || m_turningSymbol)
        {
            QFont f = p.font(); f.setPixelSize(11); f.setBold(true); p.setFont(f);
            p.setPen(m_turning ? QColor(235, 235, 235) : QColor(140, 185, 240));
            const double shown = m_turning ? shownAngle() : double(m_rotation);
            p.drawText(QRectF(4, 14, 50, 14), Qt::AlignLeft | Qt::AlignVCenter,
                       QString::fromUtf8("%1°").arg(shown, 0, 'f', 0));
        }
    }

private:
    static constexpr float kVerticalPlan = 0.26f;   ///< sin(~15 degrees)
    static constexpr qreal kBodyHalf = 12.0;
    std::function<void(double)> m_onTurn;
    std::function<void(double)> m_onSymbol;
    QLabel *m_readout = nullptr;
    bool  m_mixed    = false;
    bool  m_turning  = false;
    bool  m_turningSymbol = false;
    bool  m_hasPan   = true;
    QVector3D m_throw = QVector3D(0.0f, 1.0f, 0.0f);   ///< a fixed light's throw; default downstage
    float m_facing   = 0.0f;
    float m_rotation = 0.0f;
    float m_panMax   = 360.0f;
    int   m_panSense = 0;
    double m_seam    = -1.0;
};

/* Under the orientation dial: what each mark is, and where it points now
   (always, not only while it is dragged), then -- for a mover -- what
   Front of device is. @p mover: the pan range is in the legend, and with
   @p marks its DMX direction and seam; @p symbol: the symbol's box can be
   dragged. */
static QWidget *facingDialColumn(QWidget *parent, FacingPreviewWidget *dial, bool mover, bool symbol,
                                 bool marks = true)
{
    QWidget *col = new QWidget(parent);
    col->setObjectName(QStringLiteral("fixtureFacingColumn"));
    QVBoxLayout *l = new QVBoxLayout(col);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(2);
    l->addWidget(dial, 0, Qt::AlignHCenter);
    QLabel *readout = new QLabel(col);
    readout->setObjectName(QStringLiteral("fixtureAimReadout"));
    readout->setAlignment(Qt::AlignHCenter);
    readout->setTextInteractionFlags(Qt::TextSelectableByMouse);
    readout->setToolTip(QObject::tr("Where the green arrow points, seen from above"));
    QFont bf = readout->font();
    bf.setBold(true);
    readout->setFont(bf);
    l->addWidget(readout);
    dial->setReadout(readout);
    QLabel *legend = new QLabel(col);
    legend->setObjectName(QStringLiteral("fixtureFacingLegend"));
    legend->setTextFormat(Qt::RichText);
    QString text = QObject::tr("<span style=\"color:rgb(80,200,120)\">&#9644;</span> front (drag)");
    if (symbol)
        text += QObject::tr("<br><span style=\"color:rgb(90,150,230)\">&#9644;</span> symbol (drag box)");
    if (mover)
        text += marks ? QObject::tr("<br><span style=\"color:rgb(160,120,210)\">&#9644;</span> pan, &#8635; DMX up"
                                    "<br><span style=\"color:rgb(230,80,80)\">&#10005;</span> pan seam")
                      : QObject::tr("<br><span style=\"color:rgb(160,120,210)\">&#9644;</span> pan range");
    legend->setText(text);
    QFont sf = legend->font();
    sf.setPointSizeF(sf.pointSizeF() * 0.85);
    legend->setFont(sf);
    legend->setStyleSheet(QStringLiteral("color:#8a8e99;"));
    l->addWidget(legend, 0, Qt::AlignHCenter);
    return col;
}

/* Room kept for the pictures still to come (docs fp-relayout §5, 7-9),
   each a standalone widget put in its slot's layout: on Place, beside the
   rows, the mount view and the plan map ("fixturePlaceViewSlot"); on Aim &
   Beam, beside Beam and Masking, the mask lens ("fixtureMaskLensSlot").
   Empty, a slot takes no room. */
static QWidget *pictureSlot(QWidget *parent, const QString &name)
{
    QWidget *slot = new QWidget(parent);
    slot->setObjectName(name);
    QVBoxLayout *l = new QVBoxLayout(slot);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(4);
    return slot;
}
static QWidget *placeViewSlot(QWidget *parent)
{
    return pictureSlot(parent, QStringLiteral("fixturePlaceViewSlot"));
}
static QWidget *maskLensSlot(QWidget *parent)
{
    return pictureSlot(parent, QStringLiteral("fixtureMaskLensSlot"));
}

/* A fixed light's tilt in its yoke, said the way a crew says it: "45° down",
   "level", "10° up". The value is FixtureRigProps::aimDown (degrees down from
   level, as stored and as Focus and the solver read it), so nothing saved
   changes meaning; only the words and the arrows do -- the up arrow tips it
   up. Typed: "10 up", "10 down", or a number (up; minus is down). */
class YokeTiltSpinBox : public QDoubleSpinBox
{
public:
    explicit YokeTiltSpinBox(QWidget *parent = nullptr) : QDoubleSpinBox(parent)
    {
        setRange(-90, 90);
        setDecimals(1);
        setToolTip(QCoreApplication::translate("Monitor",
            "How far it is tipped in its yoke from level: \"45° down\" a typical front "
            "light, \"10° up\" a laser over the audience. Type 10 up or 10 down."));
    }

    QString textFromValue(double v) const override
    {
        const QString n = QLocale().toString(qAbs(v), 'f', qAbs(v - qRound(v)) < 0.05 ? 0 : 1);
        if (qAbs(v) < 0.05)
            return QCoreApplication::translate("Monitor", "level");
        return v > 0.0 ? QCoreApplication::translate("Monitor", "%1° down").arg(n)
                       : QCoreApplication::translate("Monitor", "%1° up").arg(n);
    }

    double valueFromText(const QString &text) const override
    {
        const QString t = text.trimmed().toLower();
        if (t.startsWith(QCoreApplication::translate("Monitor", "level").toLower()))
            return 0.0;
        static const QRegularExpression num(QStringLiteral("[-+−]?\\d+(?:[.,]\\d+)?"));
        const QRegularExpressionMatch m = num.match(t);
        if (!m.hasMatch())
            return value();
        QString digits = m.captured(0);
        digits.replace(QChar(0x2212), QLatin1Char('-')).replace(QLatin1Char(','), QLatin1Char('.'));
        const double n = digits.toDouble();
        if (t.contains(QCoreApplication::translate("Monitor", "down").toLower()))
            return qAbs(n);
        if (t.contains(QCoreApplication::translate("Monitor", "up").toLower()))
            return -qAbs(n);
        return -n;                      // a bare number: up (minus: down)
    }

    // Words as well as digits; anything it cannot read leaves the value as it was.
    QValidator::State validate(QString &, int &) const override { return QValidator::Acceptable; }

    // Up tips it up: the stored value (down from level) falls.
    void stepBy(int steps) override { QDoubleSpinBox::stepBy(-steps); }

protected:
    StepEnabled stepEnabled() const override
    {
        StepEnabled e = StepNone;
        if (value() > minimum()) e |= StepUpEnabled;
        if (value() < maximum()) e |= StepDownEnabled;
        return e;
    }
};

/* Where a fixed light throws: the one rule the 3D view, the 2D footprint and
   Focus use (RigHeads::fixedThrow) -- its Pan/Tilt aim, else its face, else
   out of its riser or deck, else down when hung. */
static QVector3D fixedPreviewThrow(Doc *doc, quint32 fid)
{
    QVector3D dir;
    if (RigHeads::fixedThrow(doc, fid, dir))
        return dir;
    const FixtureRigProps rp = doc->monitorProperties()->fixtureRigProps(fid);
    return rp.mountingType == Truss::TopHung ? QVector3D(0, 0, -1) : QVector3D(0, 0, 1);
}

void Monitor::showFixtureItemEditor(quint32 onlyFid)
{
    // A specific fixture (studio single-fixture path) bypasses the map selection
    // — the group "select-together" would otherwise re-select all members and
    // force the multi editor.
    QList<quint32> fids;
    if (onlyFid != Fixture::invalidId())
        fids << onlyFid;
    else
        foreach (MonitorFixtureItem *it, m_graphicsView->selectedFixtureItems())
            fids << it->fixtureID();
    showFixtureItemEditor(fids);
}

void Monitor::editFixturesProperties(const QList<quint32> &fids)
{
    showFixtureItemEditor(fids);
}

void Monitor::showFixtureItemEditor(const QList<quint32> &fidList)
{
    /* The editor is not modal: the rig views stay open to look at, and a click
       on another fixture in one closes this editor as OK (its own undo step)
       and opens that fixture's. */
    QList<quint32> now = fidList;
    for (int guard = 0; guard < 10000; ++guard)
    {
        quint32 next = Fixture::invalidId();
        fixtureEditorOnce(now, next);
        if (next == Fixture::invalidId() || m_doc->fixture(next) == nullptr)
            return;
        now = QList<quint32>() << next;
    }
}


/* What holds the rest of the app still while Fixture Properties is open (it
   is not modal, so the rig views stay usable). Looking is free: the wheel,
   scrolling, hovering, and in the Rig Overview, swinging and panning. A click
   on a fixture is reported, and nothing else reaches the rig: every other
   press, key, shortcut, menu, drag and drop outside the editor is dropped, so
   Cancel puts back exactly what the editor did. */
namespace {
class RigViewLock final : public QObject
{
public:
    RigViewLock(Monitor *mon, QDialog *editor, MonitorGraphicsView *plan,
                const std::function<void(quint32)> &picked)
        : QObject(mon)
        , m_editor(editor)
        , m_plan(plan)
        , m_picked(picked)
        , m_modalAtOpen(QApplication::activeModalWidget())
    {
        for (QWidget *w : QApplication::allWidgets())
            if (auto *v = qobject_cast<StructureStudioView *>(w))
            {
                m_views << v;
                v->setLookOnly(true);
                connect(v, &StructureStudioView::fixturePicked, this,
                        [this](quint32 fid) { m_picked(fid); });
            }
        for (QWidget *w : QApplication::allWidgets())
            if (auto *mb = qobject_cast<QMenuBar *>(w))
                for (QAction *a : mb->actions())
                    if (a->isEnabled())
                    {
                        m_menus << a;
                        a->setEnabled(false);
                    }
        qApp->installEventFilter(this);
    }

    ~RigViewLock() override
    {
        qApp->removeEventFilter(this);
        for (const QPointer<StructureStudioView> &v : m_views)
            if (v != nullptr)
                v->setLookOnly(false);
        for (const QPointer<QAction> &a : m_menus)
            if (a != nullptr)
                a->setEnabled(true);
    }

    bool eventFilter(QObject *obj, QEvent *e) override
    {
        const bool drop = drops(obj, e);
        /* Qt gives a click's focus (to a field of the main window, say)
           before any filter sees the press: a dropped press still moved the
           keyboard out of the editor, and what is typed by input method
           (dead keys, accents held down, emoji, an IME) would land there.
           The keyboard goes back to the editor. */
        if (drop && (e->type() == QEvent::MouseButtonPress || e->type() == QEvent::MouseButtonDblClick))
            QTimer::singleShot(0, this, [this]() { refocusEditor(); });
        return drop;
    }

private:
    void refocusEditor()
    {
        if (m_editor == nullptr || !m_editor->isVisible())
            return;
        m_editor->activateWindow();
        if (QWidget *f = m_editor->focusWidget())
            f->setFocus(Qt::OtherFocusReason);
        else
            m_editor->setFocus(Qt::OtherFocusReason);
    }

    bool drops(QObject *obj, QEvent *e)
    {
        switch (e->type())
        {
        case QEvent::InputMethod:          // typed text that is not a key press
        case QEvent::InputMethodQuery:
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonRelease:
        case QEvent::MouseButtonDblClick:
        case QEvent::KeyPress:
        case QEvent::KeyRelease:
        case QEvent::Shortcut:
        case QEvent::ContextMenu:
        case QEvent::DragEnter:
        case QEvent::DragMove:
        case QEvent::Drop:
        case QEvent::TabletPress:
        case QEvent::TabletRelease:
        case QEvent::Wheel:
        case QEvent::MouseMove:
            break;
        default:
            return false;
        }
        /* A real screen hands every click and key to a WINDOW first (a
           QWidgetWindow: a QWindow with no QObject parent, so never "in" the
           editor), and the window hands it on to the widget under the
           pointer or with focus -- where this filter sees it again and
           decides. Eaten at the window, it reached no widget at all:
           Fixture Properties took no click and no key (its title bar, drawn
           by macOS, still worked), and the release of the click that opened
           it never ended that press (builds 4365, 4367). */
        if (obj->isWindowType())
            return false;
        if (inEditor(obj))
            return false;
        // The editor's own children opened later (a colour picker, a message).
        QWidget *modal = QApplication::activeModalWidget();
        if (modal != nullptr && modal != m_modalAtOpen)
            for (const QObject *o = obj; o != nullptr; o = o->parent())
                if (o == modal)
                    return false;
        QWidget *w = qobject_cast<QWidget *>(obj);
        // The Rig Overview (and any structure view): its own look-only mode.
        if (w != nullptr)
            for (QWidget *p = w; p != nullptr; p = p->parentWidget())
                if (qobject_cast<StructureStudioView *>(p) != nullptr)
                    return false;
        if (w != nullptr && m_plan != nullptr && isUnder(w, m_plan))
            return planEvent(w, e);
        if (e->type() == QEvent::MouseMove)
            return false;                  // hovering anywhere is harmless
        return true;
    }

private:
    bool inEditor(const QObject *obj) const
    {
        for (const QObject *o = obj; o != nullptr; o = o->parent())
            if (o == m_editor)
                return true;
        return false;
    }
    static bool isUnder(const QWidget *w, const QWidget *top)
    {
        for (; w != nullptr; w = w->parentWidget())
            if (w == top)
                return true;
        return false;
    }

    /* The fixture under a plot position: its icon, or a part of it (a label,
       a beam) drawn above. */
    quint32 fixtureAt(const QPoint &pos) const
    {
        for (QGraphicsItem *gi : m_plan->items(pos))
            for (QGraphicsItem *p = gi; p != nullptr; p = p->parentItem())
                if (auto *mfi = dynamic_cast<MonitorFixtureItem *>(p))
                    return mfi->fixtureID();
        return Fixture::invalidId();
    }

    /* The 2D plot: wheel and scroll bars move the view; a click on a fixture
       is a pick; nothing is selected, dragged, dropped or opened. */
    bool planEvent(QWidget *w, QEvent *e)
    {
        if (e->type() == QEvent::Wheel)
            return false;
        if (qobject_cast<QScrollBar *>(w) != nullptr)
            return false;
        if (w != m_plan->viewport())
            return e->type() != QEvent::MouseMove;
        switch (e->type())
        {
        case QEvent::MouseMove:
            return static_cast<QMouseEvent *>(e)->buttons() != Qt::NoButton;
        case QEvent::MouseButtonPress:
        {
            auto *me = static_cast<QMouseEvent *>(e);
            m_pressSeen = true;
            m_pick = Fixture::invalidId();
            if (me->button() == Qt::LeftButton)
                m_pick = fixtureAt(me->position().toPoint());
            return true;
        }
        case QEvent::MouseButtonRelease:
        {
            /* The release of the press that opened the editor (a double
               click): the plot started that press, so it ends it. Kept from
               it, the plot held the press, and every move after it dragged
               a selection from where the editor was opened. */
            if (!m_pressSeen)
                return false;
            auto *me = static_cast<QMouseEvent *>(e);
            const quint32 pick = m_pick;
            m_pick = Fixture::invalidId();
            if (pick != Fixture::invalidId() && me->button() == Qt::LeftButton
                && fixtureAt(me->position().toPoint()) == pick)
                m_picked(pick);
            return true;
        }
        default:
            return true;
        }
    }

    QPointer<QDialog> m_editor;
    QPointer<MonitorGraphicsView> m_plan;
    std::function<void(quint32)> m_picked;
    QPointer<QWidget> m_modalAtOpen;
    QList<QPointer<StructureStudioView> > m_views;
    QList<QPointer<QAction> > m_menus;
    quint32 m_pick = Fixture::invalidId();
    bool m_pressSeen = false;   // a press on the plot since the lock began
};
} // namespace

namespace
{
const char *const kFixturePropertiesTab = "fixtureProperties/tab";
/* Aim & Beam's Calibrate fold, open or not. It was More's
   ("fixtureProperties/aimMoreOpen"): that is read while this is unset, and
   goes once the person folds or unfolds Calibrate. */
const char *const kFixturePropertiesCalibrate = "fixtureProperties/calibrateOpen";
const char *const kFixturePropertiesMoreWas = "fixtureProperties/aimMoreOpen";
bool g_revealing = false;      // Monitor::revealFixtureEditorRow(): not the person's choice

/* Fixture Properties' tabs (the owner's choice, 2026-11-23: "Tabs + shade";
   relaid 2026-11-24, docs fp-relayout): Fixture | Place | Aim & Beam between
   the header (name, type, pan/tilt) and OK / Cancel, which stay in view.
   Each page's rows are in a vertical scroller, a safety net only: at its
   default (Calibrate folded) every page fits a 1024x640 screen
   (windowsanity_test). It opens on the tab last used, else Fixture (a tab
   it no longer has, as DMX Controls, is Fixture); Ctrl+Tab and
   Ctrl+Shift+Tab go round the tabs it shows. */
class FixtureEditorTabs
{
public:
    FixtureEditorTabs(QDialog &dlg, QVBoxLayout *vl)
        : m_tabs(new QTabWidget(&dlg))
    {
        m_tabs->setObjectName(QStringLiteral("fixturePropertiesTabs"));
        vl->addWidget(m_tabs, 1);
        QTabWidget *tabs = m_tabs;
        auto step = [tabs](int by) {
            const int n = tabs->count();
            for (int i = 1; i <= n; ++i)
            {
                const int at = ((tabs->currentIndex() + by * i) % n + n) % n;
                if (tabs->isTabVisible(at))
                {
                    tabs->setCurrentIndex(at);
                    return;
                }
            }
        };
        /* Ctrl is Control on every platform: on a Mac that is Qt's Meta
           (Qt's Ctrl there is Command, and Command+Tab is the system's). */
        for (const QKeySequence &ks : { QKeySequence(Qt::CTRL | Qt::Key_Tab), QKeySequence(Qt::META | Qt::Key_Tab) })
        {
            QShortcut *sc = new QShortcut(ks, &dlg);
            QObject::connect(sc, &QShortcut::activated, tabs, [step]() { step(1); });
        }
        for (const QKeySequence &ks : { QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Backtab),
                                        QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Tab),
                                        QKeySequence(Qt::META | Qt::SHIFT | Qt::Key_Backtab),
                                        QKeySequence(Qt::META | Qt::SHIFT | Qt::Key_Tab) })
        {
            QShortcut *sc = new QShortcut(ks, &dlg);
            QObject::connect(sc, &QShortcut::activated, tabs, [step]() { step(-1); });
        }
    }

    /** A page, @p key naming it (fixture, place, aim): the rows go in
     *  its layout, inside its scroller. */
    QVBoxLayout *page(const QString &key, const QString &title)
    {
        QWidget *body = new QWidget(m_tabs);
        body->setObjectName(QStringLiteral("fixturePropertiesPage-") + key);
        QVBoxLayout *rows = new QVBoxLayout(body);
        QScrollArea *scroll = AppUtil::verticalScroller(body, m_tabs);
        scroll->setObjectName(QStringLiteral("fixturePropertiesScroll-") + key);
        m_tabs->addTab(scroll, title);
        m_keys << key;
        m_titles << title;
        m_bodies << body;
        return rows;
    }

    /** A page with nothing for this fixture (a WLED string's Aim & Beam)
     *  is not shown at all. */
    void setShown(const QString &key, bool shown)
    {
        const int i = int(m_keys.indexOf(key));
        if (i >= 0)
            m_tabs->setTabVisible(i, shown);
    }

    void setTitle(const QString &key, const QString &title)
    {
        const int i = int(m_keys.indexOf(key));
        if (i < 0)
            return;
        m_titles[i] = title;
        m_tabs->setTabText(i, title);
    }

    /** Built: each page's rows to its top, the remembered tab, and the tab
     *  the person goes to remembered (when @p dlg closes: not one a test or
     *  Monitor::revealFixtureEditorRow() showed, nor one Qt picks as the
     *  dialog is taken down). */
    void finish(QDialog &dlg)
    {
        for (QWidget *b : m_bodies)
            if (QVBoxLayout *l = qobject_cast<QVBoxLayout *>(b->layout()))
                l->addStretch(1);
        const QString was = QSettings().value(QLatin1String(kFixturePropertiesTab)).toString();
        const int at = int(m_keys.indexOf(was));
        m_tabs->setCurrentIndex(at >= 0 && m_tabs->isTabVisible(at) ? at : 0);
        auto chosen = std::make_shared<QString>();
        const QStringList keys = m_keys;
        QTabWidget *tabs = m_tabs;
        QObject::connect(m_tabs, &QTabWidget::currentChanged, m_tabs, [keys, chosen, tabs](int i) {
            if (!g_revealing && i >= 0 && i < keys.size() && tabs->window()->isVisible())
                *chosen = keys.at(i);
        });
        QObject::connect(&dlg, &QDialog::finished, m_tabs, [chosen]() {
            if (!chosen->isEmpty())
                QSettings().setValue(QLatin1String(kFixturePropertiesTab), *chosen);
        });
    }

    /** Several fixtures: a tab with a row they differ on (it reads "mixed")
     *  says so in its title. */
    void markDiffering()
    {
        for (int i = 0; i < m_bodies.size(); ++i)
        {
            bool mixed = false;
            for (QWidget *w : m_bodies.at(i)->findChildren<QWidget *>())
                if (w->isVisibleTo(m_bodies.at(i)) && FixtureFields::showsMixed(w))
                {
                    mixed = true;
                    break;
                }
            m_tabs->setTabText(i, mixed ? m_titles.at(i) + QStringLiteral(" •") : m_titles.at(i));
            m_tabs->setTabToolTip(i, mixed ? QObject::tr("These fixtures differ on a row here: it reads "
                                                         "“mixed” until it is set")
                                           : QString());
        }
    }

    QTabWidget *tabs() const { return m_tabs; }

private:
    QTabWidget *m_tabs;
    QStringList m_keys;
    QStringList m_titles;
    QList<QWidget *> m_bodies;
};

/* Aim & Beam's Calibrate: the rows set once at the focus call and rarely
   again (pan/tilt calibration, direction, the test pose -- test, see it go
   the wrong way, flip it, test again, in one place) fold under Calibrate,
   folded by default and remembered. Folded, it says in one line what is not
   at its default ("pan cal 5.0°"), so a calibration is never hidden without
   a word. */
struct AimShade
{
    QToolButton *toggle = nullptr;
    QLabel *summary = nullptr;
    QList<QWidget *> rows;              // the fields; their labels follow them
    QSet<QWidget *> notForThisOne;      // rows this fixture has none of
    QFormLayout *form = nullptr;
    std::function<QString()> changed;   // what is not at its default, "" for nothing
    QString inside;                     // what it holds, said when nothing is changed

    bool open() const { return toggle != nullptr && toggle->isChecked(); }

    void apply()
    {
        bool any = false;
        for (QWidget *w : rows)
        {
            const bool show = open() && !notForThisOne.contains(w);
            any = any || !notForThisOne.contains(w);
            w->setVisible(show);
            if (QWidget *l = form->labelForField(w))
                l->setVisible(show);
        }
        toggle->parentWidget()->setVisible(any);    // its row: no More for none
        toggle->setArrowType(open() ? Qt::DownArrow : Qt::RightArrow);
        const QString now = changed ? changed() : QString();
        summary->setText(now.isEmpty() ? inside : now);
        summary->setStyleSheet(now.isEmpty() ? QStringLiteral("color:#8a8e99;")
                                             : QStringLiteral("color:#e0a040;"));
        summary->setToolTip(now.isEmpty() ? QString() : QObject::tr("Not at its default: %1").arg(now));
        summary->setVisible(any && !open());
    }
};
} // namespace

namespace
{
/* Calibrate unfolded: the dialog grows to show it without a scroll, as far
   as its screen has room (it opened at its size with Calibrate folded). */
void growToShowPage(QDialog &dlg, QScrollArea *area)
{
    if (area == nullptr || area->widget() == nullptr || !dlg.isVisible())
        return;
    if (QLayout *l = area->widget()->layout())
        l->activate();
    const int need = area->widget()->sizeHint().height() - area->viewport()->height();
    const QScreen *screen = dlg.screen();
    if (need <= 0 || screen == nullptr)
        return;
    const QRect room = screen->availableGeometry();
    const int frameExtra = dlg.frameGeometry().height() - dlg.height();
    const int h = qMin(dlg.height() + need, room.height() - frameExtra);
    if (h <= dlg.height())
        return;
    dlg.resize(dlg.width(), h);
    const QRect fg = dlg.frameGeometry();
    if (fg.bottom() > room.bottom())
        dlg.move(dlg.x(), qMax(room.top(), dlg.y() - (fg.bottom() - room.bottom())));
}
} // namespace

bool Monitor::revealFixtureEditorRow(QWidget *row)
{
    if (row == nullptr)
        return false;
    QDialog *dlg = qobject_cast<QDialog *>(row->window());
    QTabWidget *tabs = dlg != nullptr ? dlg->findChild<QTabWidget *>(QStringLiteral("fixturePropertiesTabs"))
                                      : nullptr;
    if (tabs == nullptr)
        return false;
    g_revealing = true;
    for (int i = 0; i < tabs->count(); ++i)
        if (tabs->widget(i)->isAncestorOf(row))
            tabs->setCurrentIndex(i);
    // In Aim & Beam's Calibrate: unfolded for now, not remembered.
    if (QToolButton *more = dlg->findChild<QToolButton *>(QStringLiteral("fixtureAimMore")))
        if (!more->isChecked())
            for (QWidget *p = row; p != nullptr && p != dlg; p = p->parentWidget())
                if (p->property("fixtureAimShade").toBool())
                {
                    more->setChecked(true);
                    break;
                }
    g_revealing = false;
    return row->isVisible();
}

int Monitor::execFixtureEditor(QDialog &dlg, const QList<quint32> &fids, quint32 &next)
{
    /* Its natural size, no taller than the screen it opens on: the rows
       scroll. WindowPlacement (at show) then allows for the title bar. */
    {
        QWidget *anchor = dlg.parentWidget() != nullptr ? dlg.parentWidget()->window() : nullptr;
        const QScreen *screen = anchor != nullptr ? anchor->screen() : dlg.screen();
        QSize want = dlg.sizeHint();
        if (screen != nullptr)
            want = want.boundedTo(screen->availableGeometry().size());
        dlg.resize(want.expandedTo(dlg.minimumSizeHint()));
    }
    dlg.setModal(false);
    dlg.setProperty("ownLoop", true);   // App::openOnTop()
    QEventLoop loop;
    connect(&dlg, &QDialog::finished, &loop, &QEventLoop::quit);
    connect(this, &QObject::destroyed, &loop, &QEventLoop::quit);
    RigViewLock lock(this, &dlg, m_graphicsView, [&dlg, &fids, &next](quint32 fid) {
        if (fids.count() == 1 && fids.first() == fid)
            return;                       // the one it is editing: nothing to switch
        if (FixtureFields *fields = dlg.findChild<FixtureFields *>())
            if (!fields->commitDmx())
                return;                   // as OK: stays open, saying why
        next = fid;
        dlg.accept();                     // as OK: its edits are one undo step
    });
    dlg.show();
    dlg.raise();
    dlg.activateWindow();
    /* The plot says what holds it, and brings the editor back if it is lost.
       AFTER the lock, on purpose: the application's event filters run last
       installed first, so the banner sees a click on its Show It before the
       lock drops it (windowsanity_test::theBannerAnswersAheadOfTheLock fails
       if these two lines swap). */
    BlockingWindowBanner::whileOpen(m_graphicsView, &dlg);
    loop.exec();
    return dlg.result();
}

void Monitor::fixtureEditorOnce(const QList<quint32> &fidList, quint32 &next)
{
    /* Every fixture in the show, on the plot or not: a fixture not yet placed
       (a staged one, another venue's house light, one added from the Fixture
       Manager only) used to have no plot item, and Fixture Properties silently
       did not open for it. Its rows open; those that need a place on the plot
       (X, Y, icon rotation) are greyed. */
    QList<quint32> fids;
    foreach (quint32 fid, fidList)
    {
        if (m_doc->fixture(fid) != nullptr && !fids.contains(fid))
            fids << fid;
    }
    if (fids.isEmpty())
        return;
    // Live as it is edited; Cancel puts back whatever was tried; OK is one
    // undo step.
    RigEditSession edit(this);

    // ---- Several fixtures: the same rows, "mixed" where they differ ----
    if (fids.count() > 1)
    {
        QDialog dlg(QApplication::activeModalWidget() != nullptr ? QApplication::activeModalWidget() : static_cast<QWidget *>(this));
        dlg.setWindowTitle(tr("Fixture Properties — %n fixtures", "", fids.count()));
        dlg.setProperty("helpTopic", QStringLiteral("lighting-studio.md#mounting-a-fixture"));
        QVBoxLayout *vl = new QVBoxLayout(&dlg);
        QLabel *head = new QLabel(tr("<b>%1 fixtures.</b> A row they differ on reads "
                                     "“mixed”; set it, and it is set on all of them.")
                                  .arg(fids.count()), &dlg);
        head->setWordWrap(true);
        vl->addWidget(head);
        // The same tabs as for one (FixtureEditorTabs); no Find it row.
        FixtureEditorTabs tabs(dlg, vl);
        QVBoxLayout *fixturePage = tabs.page(QStringLiteral("fixture"), tr("Fixture"));
        QVBoxLayout *placePage = tabs.page(QStringLiteral("place"), tr("Place"));
        QVBoxLayout *aimPage = tabs.page(QStringLiteral("aim"), tr("Aim && Beam"));
        QWidget *box = fixturePage->parentWidget();
        QWidget *placeBox = placePage->parentWidget();
        QWidget *aimBox = aimPage->parentWidget();
        QFormLayout *form = new QFormLayout;
        fixturePage->addLayout(form);
        QHBoxLayout *placeRow = new QHBoxLayout;
        QFormLayout *placeForm = new QFormLayout;
        placeRow->addLayout(placeForm, 1);
        placeRow->addWidget(placeViewSlot(placeBox), 0, Qt::AlignTop);
        placePage->addLayout(placeRow);
        // The dial beside the rows it draws (Front of device, Symbol turn).
        QHBoxLayout *aimRow = new QHBoxLayout;
        QFormLayout *aimForm = new QFormLayout;
        aimPage->addLayout(aimRow);
        FixtureFields *fields = new FixtureFields(this, form, box);
        fields->movePlaceRows(placeForm);       // where it is and how it sits: Place
        fields->setPowerCompact();
        fields->setFixtures(fids, fids.first());

        QDoubleSpinBox *panZeroSpin = new QDoubleSpinBox(aimBox);
        panZeroSpin->setObjectName(QStringLiteral("fixtureAim"));
        panZeroSpin->setMaximum(359);
        panZeroSpin->setSuffix(QString::fromUtf8("°"));
        panZeroSpin->setDecimals(1);
        aimForm->addRow(tr("Front of device:"), panZeroSpin);
        /* The aim as a dial, seen from above as the plot is: drag the green
           arrow's head round and Front of device follows (and sets them
           all); the box turns the symbol. Beside those rows, as for one. */
        FacingPreviewWidget *aimDial = new FacingPreviewWidget(aimBox);
        aimDial->setObjectName(QStringLiteral("fixtureFacingPreview"));
        {
            float panMax = 0.0f;
            foreach (quint32 fid, fids)
                if (Fixture *f = m_doc->fixture(fid))
                    if (f->channelNumber(QLCChannel::Pan, QLCChannel::MSB, 0) != QLCChannel::invalid())
                    {
                        panMax = float(f->effectiveBeam().panMax);
                        break;
                    }
            aimDial->setPanMax(panMax);
        }
        aimDial->setTurnable([panZeroSpin](double deg) { panZeroSpin->setValue(deg); });
        QDoubleSpinBox *rotSpin = new QDoubleSpinBox(aimBox);
        rotSpin->setObjectName(QStringLiteral("fixtureIconRotation"));
        rotSpin->setMaximum(359);
        rotSpin->setDecimals(0);
        rotSpin->setSuffix(QString::fromUtf8("°"));
        rotSpin->setToolTip(tr("Turns the plot symbol only -- the picture, never the aim"));
        aimDial->setSymbolTurnable([rotSpin](double deg) { rotSpin->setValue(qRound(deg) % 360); });
        bool anyPan = false;
        foreach (quint32 fid, fids)
            if (Fixture *f = m_doc->fixture(fid))
                anyPan = anyPan || f->channelNumber(QLCChannel::Pan, QLCChannel::MSB, 0) != QLCChannel::invalid();
        aimRow->addWidget(facingDialColumn(aimBox, aimDial, anyPan, true, false), 0, Qt::AlignTop);
        {
            QVBoxLayout *aimRight = new QVBoxLayout;
            aimRight->addLayout(aimForm);
            if (anyPan)
            {
                QLabel *explain = new QLabel(tr("Front of device sets where pan 0 points on stage. The heads "
                                                "move only while a look or a Test runs."), aimBox);
                explain->setObjectName(QStringLiteral("fixtureAimExplainer"));
                explain->setWordWrap(true);
                explain->setStyleSheet(QStringLiteral("color:#8a8e99;"));
                aimRight->addWidget(explain);
            }
            aimRight->addStretch(1);
            aimRow->addLayout(aimRight, 1);
        }
        QPushButton *matchFront = new QPushButton(tr("Match Front"), aimBox);
        matchFront->setObjectName(QStringLiteral("fixtureSymbolMatchFront"));
        matchFront->setToolTip(tr("Turn the plot symbol to point where the front of the device does"));
        {
            QWidget *symRow = new QWidget(aimBox);
            symRow->setObjectName(QStringLiteral("fixtureSymbolTurnRow"));
            QHBoxLayout *sl = new QHBoxLayout(symRow);
            sl->setContentsMargins(0, 0, 0, 0);
            sl->addWidget(rotSpin, 1);
            sl->addWidget(matchFront);
            aimForm->addRow(tr("Symbol turn:"), symRow);
        }
        connect(matchFront, &QPushButton::clicked, &dlg, [panZeroSpin, rotSpin]() {
            if (!FixtureFields::spinIsMixed(panZeroSpin))
                rotSpin->setValue(qRound(panZeroSpin->value()) % 360);
        });
        /* Fixed lights (no pan or tilt channel) are aimed by Pan (the Aim
           row) and this elevation (Q100); a moving head ignores it. */
        auto isFixedLight = [this](quint32 fid) {
            return RigHeads::isFixedUnit(m_doc->fixture(fid));
        };
        QDoubleSpinBox *aimDownSpin = new YokeTiltSpinBox(aimBox);
        aimDownSpin->setObjectName(QStringLiteral("fixtureAimDown"));
        aimDownSpin->setToolTip(tr("For the fixed lights among them: how far they are tipped in "
                                   "their yokes, \"45° down\" to \"10° up\""));
        aimForm->addRow(tr("Tilt in yoke:"), aimDownSpin);
        bool anyFixed = false;
        float down0 = 0.0f;
        bool downDiffers = false, haveDown = false;
        foreach (quint32 fid, fids)
            if (isFixedLight(fid))
            {
                anyFixed = true;
                const FixtureRigProps r = m_props->fixtureRigProps(fid);
                FixtureRigProps seeded = r;
                RigHeads::startFixedAim(m_doc, fid, seeded);   // as it throws now
                const float d = seeded.aimDown;
                if (!haveDown) { down0 = d; haveDown = true; }
                else if (!qFuzzyCompare(1.0f + d, 1.0f + down0)) downDiffers = true;
            }
        FixtureFields::spinMixed(aimDownSpin, downDiffers, -90.0);   // up too, not just down
        if (!downDiffers)
            aimDownSpin->setValue(double(down0));
        aimDownSpin->setVisible(anyFixed);
        if (QWidget *l = aimForm->labelForField(aimDownSpin))
            l->setVisible(anyFixed);
        connect(aimDownSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &dlg,
                [this, fids, aimDownSpin, isFixedLight](double v) {
            if (FixtureFields::spinIsMixed(aimDownSpin))
                return;
            foreach (quint32 fid, fids)
                if (isFixedLight(fid))
                {
                    FixtureRigProps rp = m_props->fixtureRigProps(fid);
                    RigHeads::startFixedAim(m_doc, fid, rp);   // its bearing as it throws now
                    rp.aimDown = float(v);
                    m_props->setFixtureRigProps(fid, rp);
                    m_graphicsView->updateFixture(fid);
                }
        });
        /* The heads among them with more than a turn of pan: each to the
           turn that keeps its seam off the stage (PanTurn). In the dialog's
           undo step, like every row. */
        {
            QList<quint32> turners;
            foreach (quint32 fid, fids)
                if (PanTurn::info(m_doc, fid).hasTurns)
                    turners << fid;
            if (!turners.isEmpty())
            {
                QWidget *row = new QWidget(aimBox);
                row->setObjectName(QStringLiteral("fixturePanTurnRow"));
                QHBoxLayout *rl = new QHBoxLayout(row);
                rl->setContentsMargins(0, 0, 0, 0);
                QLabel *say = new QLabel(row);
                say->setObjectName(QStringLiteral("fixturePanTurn"));
                say->setWordWrap(true);
                QPushButton *centre = new QPushButton(tr("Centre on Stage"), row);
                centre->setObjectName(QStringLiteral("fixturePanTurnCentre"));
                centre->setToolTip(tr("Each head with more than a turn of pan takes the turn that keeps "
                                      "its seam off the stage; one over the stage keeps its pan zero's"));
                rl->addWidget(say, 1);
                rl->addWidget(centre);
                auto sayIt = [this, turners, say, centre]() {
                    int crossingNow = 0, toChange = 0;
                    for (quint32 fid : turners)
                    {
                        const PanTurn::Info in = PanTurn::info(m_doc, fid);
                        crossingNow += in.crossesSeam() ? 1 : 0;
                        toChange += in.proposal != in.turn ? 1 : 0;
                    }
                    say->setText(crossingNow == 0
                                 ? tr("The stage is clear of every head's pan seam.")
                                 : tr("%n of these heads has its pan seam on the stage.", "", crossingNow));
                    centre->setEnabled(toChange > 0);
                };
                sayIt();
                connect(centre, &QPushButton::clicked, &dlg, [this, turners, sayIt, centre, &dlg]() {
                    QList<quint32> moving;
                    for (quint32 fid : turners)
                        if (PanTurn::proposal(m_doc, fid) != m_props->fixtureRigProps(fid).panTurn)
                            moving << fid;
                    if (!confirmLiveTurn(m_doc, &dlg, moving, centre->text()))
                        return;
                    for (quint32 fid : turners)
                        PanTurn::centre(m_doc, fid);
                    sayIt();
                });
                aimForm->addRow(tr("Pan works around:"), row);
            }
        }

        auto loadExtras = [this, fids, panZeroSpin, rotSpin]() {
            const float aim = m_props->fixtureRigProps(fids.first()).panZeroDir;
            const float rot = m_props->fixtureItem(fids.first(), 0, 0).m_rotation.y();
            bool aimDiffers = false, rotDiffers = false;
            foreach (quint32 fid, fids)
            {
                aimDiffers = aimDiffers || !qFuzzyCompare(1.0f + m_props->fixtureRigProps(fid).panZeroDir, 1.0f + aim);
                rotDiffers = rotDiffers || !qFuzzyCompare(1.0f + m_props->fixtureItem(fid, 0, 0).m_rotation.y(), 1.0f + rot);
            }
            for (QDoubleSpinBox *sp : { panZeroSpin, rotSpin })
                sp->blockSignals(true);
            FixtureFields::spinMixed(panZeroSpin, aimDiffers, 0.0);
            if (!aimDiffers)
                panZeroSpin->setValue(double(aim));
            FixtureFields::spinMixed(rotSpin, rotDiffers, 0.0);
            if (!rotDiffers)
                rotSpin->setValue(double(rot));
            for (QDoubleSpinBox *sp : { panZeroSpin, rotSpin })
                sp->blockSignals(false);
        };
        loadExtras();
        // A tab with a row they differ on says so; set, the mark goes.
        tabs.markDiffering();
        connect(fields, &FixtureFields::edited, &dlg, [&tabs]() { tabs.markDiffering(); });
        aimDial->setMixed(FixtureFields::spinIsMixed(panZeroSpin));
        aimDial->setFacing(qMax(0.0, panZeroSpin->value()));
        aimDial->setIconRotation(qMax(0.0, rotSpin->value()));
        connect(panZeroSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), aimDial,
                [aimDial, panZeroSpin](double v) {
            aimDial->setMixed(FixtureFields::spinIsMixed(panZeroSpin));
            aimDial->setFacing(qMax(0.0, v));
        });
        connect(rotSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), aimDial,
                [aimDial](double v) { aimDial->setIconRotation(qMax(0.0, v)); });
        connect(panZeroSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &dlg,
                [this, fids, panZeroSpin, loadExtras, isFixedLight, &tabs](double v) {
            if (FixtureFields::spinIsMixed(panZeroSpin))
                return;
            foreach (quint32 fid, fids)
            {
                FixtureRigProps rp = m_props->fixtureRigProps(fid);
                // Aimed from now on: pointing as it did, turned to this bearing.
                if (isFixedLight(fid))
                    RigHeads::startFixedAim(m_doc, fid, rp);
                rp.panZeroDir = float(v);
                m_props->setFixtureRigProps(fid, rp);
                if (MonitorFixtureItem *fi = m_graphicsView->fixtureItemForId(fid))
                    fi->setFacing(rp.panZeroDir);
            }
            loadExtras();
            tabs.markDiffering();
        });
        connect(rotSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &dlg,
                [this, fids, rotSpin, loadExtras, &tabs](double v) {
            if (FixtureFields::spinIsMixed(rotSpin))
                return;
            foreach (quint32 fid, fids)
            {
                // Only for those on the plot: a rotation would place the rest at 0, 0.
                MonitorFixtureItem *fi = m_graphicsView->fixtureItemForId(fid);
                if (fi == nullptr)
                    continue;
                m_props->setFixtureRotation(fid, 0, 0, QVector3D(0, float(v), 0));
                fi->setRotation(int(v));
            }
            loadExtras();
            tabs.markDiffering();
        });
        connect(aimDownSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &dlg,
                [&tabs](double) { tabs.markDiffering(); });

        QDialogButtonBox *btns = new QDialogButtonBox(
            QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
        connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
        connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
        vl->addWidget(btns);
        tabs.finish(dlg);
        holdFixturesWhileLocked(&dlg, btns, fids, fields->placeFields());

        if (execFixtureEditor(dlg, fids, next) != QDialog::Accepted)
        {
            edit.cancel();
            return;
        }
        m_doc->setModified();
        edit.accept();
        return;
    }

    // ---- Single fixture ----
    const quint32 fxId = fids.first();
    // Null when the fixture is not on the plot: its position rows are greyed.
    MonitorFixtureItem *fxItem = m_graphicsView->fixtureItemForId(fxId);
    Fixture *fxi = m_doc->fixture(fxId);

    QDialog dlg(QApplication::activeModalWidget() != nullptr ? QApplication::activeModalWidget() : static_cast<QWidget *>(this));
    dlg.setWindowTitle(tr("Fixture Properties — %1").arg(fxi->name()));
    dlg.setProperty("helpTopic", QStringLiteral("lighting-studio.md#mounting-a-fixture"));
    QVBoxLayout *vl = new QVBoxLayout(&dlg);
    QLineEdit *nameEdit = nullptr;

    // Header: "Name  [right-aligned type]" on one line
    {
        QHBoxLayout *headerRow = new QHBoxLayout;
        // The name is editable here: "when I edit a fixture from studio I
        // should be able to change its name".
        nameEdit = new QLineEdit(fxi->name());
        nameEdit->setObjectName("fixtureNameEdit");
        nameEdit->setPlaceholderText(tr("Fixture name"));
        QFont nf = nameEdit->font();
        nf.setBold(true);
        nameEdit->setFont(nf);
        headerRow->addWidget(new QLabel(tr("Name:")));
        headerRow->addWidget(nameEdit, 2);

        if (fxi && fxi->fixtureDef())
        {
            QString typeName = fxi->fixtureDef()->manufacturer()
                               + QLatin1Char(' ') + fxi->fixtureDef()->model();
            QLabel *typeLabel = new QLabel(typeName);
            typeLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            typeLabel->setStyleSheet(QStringLiteral("color: #aaa; font-size: 10px;"));
            headerRow->addWidget(typeLabel, 1);
        }
        // Where each of its heads really is: the model's LED layout.
        if (fxi != nullptr && LedLayoutDialog::canEdit(m_doc, fxi->id()))
        {
            QPushButton *ledBtn = new QPushButton(tr("LED Layout…"));
            ledBtn->setObjectName(QStringLiteral("ledLayoutButton"));
            ledBtn->setToolTip(tr("Where each of this model's %n head(s) is in the fixture", "",
                                  fxi->heads()));
            const quint32 ledFid = fxi->id();
            connect(ledBtn, &QPushButton::clicked, &dlg, [this, ledFid, propsDlg = &dlg]() {
                LedLayoutDialog::edit(m_doc, ledFid, propsDlg);
            });
            headerRow->addWidget(ledBtn);
        }
        vl->addLayout(headerRow);
    }
    QFrame *sep = new QFrame;
    sep->setFrameShape(QFrame::HLine);
    sep->setFrameShadow(QFrame::Sunken);
    vl->addWidget(sep);

    // --- Fixture info (read-only, live-updating): Pan and Tilt on one line ---
    {
        QHBoxLayout *infoForm = new QHBoxLayout;
        infoForm->setContentsMargins(0, 2, 0, 2);

        // Live Pan/Tilt readout — only for fixtures that have P/T channels
        QLabel *panLabel  = nullptr;
        QLabel *tiltLabel = nullptr;
        bool hasPan  = fxi && fxi->channelNumber(QLCChannel::Pan,  QLCChannel::MSB, 0) != QLCChannel::invalid();
        bool hasTilt = fxi && fxi->channelNumber(QLCChannel::Tilt, QLCChannel::MSB, 0) != QLCChannel::invalid();

        if (hasPan)
        {
            panLabel = new QLabel("—", &dlg);
            panLabel->setObjectName(QStringLiteral("fixturePanReadout"));
            panLabel->setStyleSheet("color: #aaa; font-size: 10px;");
            infoForm->addWidget(new QLabel(tr("Pan:"), &dlg));
            infoForm->addWidget(panLabel);
            infoForm->addSpacing(16);
        }
        if (hasTilt)
        {
            tiltLabel = new QLabel("—", &dlg);
            tiltLabel->setObjectName(QStringLiteral("fixtureTiltReadout"));
            tiltLabel->setStyleSheet("color: #aaa; font-size: 10px;");
            infoForm->addWidget(new QLabel(tr("Tilt:"), &dlg));
            infoForm->addWidget(tiltLabel);
        }
        infoForm->addStretch(1);
        if (hasPan || hasTilt)
            vl->addLayout(infoForm);
        else
            delete infoForm;

        // Refresh the P/T labels every 150ms while the dialog is open
        if ((hasPan || hasTilt) && fxi)
        {
            auto readPTLabel = [fxi, this](int chType, QLabel *lbl) {
                if (!lbl) return;
                quint32 msbCh = fxi->channelNumber(chType, QLCChannel::MSB, 0);
                quint32 lsbCh = fxi->channelNumber(chType, QLCChannel::LSB, 0);
                if (msbCh == QLCChannel::invalid()) return;

                uchar msb = 0, lsb = 0;
                {
                    QList<Universe*> ua = m_doc->inputOutputMap()->claimUniverses();
                    quint32 u = fxi->universe();
                    if (u < quint32(ua.size()))
                    {
                        msb = ua[int(u)]->postGMValue(int(fxi->address() + msbCh));
                        if (lsbCh != QLCChannel::invalid())
                            lsb = ua[int(u)]->postGMValue(int(fxi->address() + lsbCh));
                    }
                    m_doc->inputOutputMap()->releaseUniverses(false);
                }

                const Fixture::EffectiveBeam ebm = fxi->effectiveBeam();
                float maxDeg = float((chType == QLCChannel::Pan) ? ebm.panMax : ebm.tiltMax);
                if (maxDeg <= 0) maxDeg = (chType == QLCChannel::Pan) ? 360.0f : 270.0f;

                bool hasFine = (lsbCh != QLCChannel::invalid());
                quint32 raw16 = hasFine ? (quint32(msb) << 8 | quint32(lsb)) : quint32(msb) << 8;
                float deg = (raw16 / 65535.0f) * maxDeg;
                // Over the indexed-position band when the channel has one.
                uchar bandLo = 0, bandHi = 255;
                if (Fixture::positionBand(fxi->channel(msbCh), bandLo, bandHi))
                    deg = float(Fixture::positionFraction(fxi->channel(msbCh), msb + lsb / 256.0, hasFine)) * maxDeg;

                QString txt;
                if (hasFine)
                    txt = tr("%1° • MSB %2 / Fine %3").arg(deg, 0, 'f', 1).arg(msb).arg(lsb);
                else
                    txt = tr("%1° • DMX %2").arg(deg, 0, 'f', 1).arg(msb);
                lbl->setText(txt);
            };

            QTimer *ptTimer = new QTimer(&dlg);
            ptTimer->setInterval(150);
            connect(ptTimer, &QTimer::timeout, [=]() {
                readPTLabel(QLCChannel::Pan,  panLabel);
                readPTLabel(QLCChannel::Tilt, tiltLabel);
            });
            ptTimer->start();
            // Populate immediately
            readPTLabel(QLCChannel::Pan,  panLabel);
            readPTLabel(QLCChannel::Tilt, tiltLabel);
        }
    }

    /* Its rows in tabs (FixtureEditorTabs), the header above and OK / Cancel
       below in view. Place holds where it is and how it sits on what holds
       it -- what a crew member reads off the plot for one light: X / Y,
       Mounted on, Orientation, Placement, Tilt. Fixture keeps what it is and
       how it is driven (symbol, owner, colour, laser class, DMX and finding it
       on the rig, draw); Aim & Beam where it points -- the dial beside the
       rows it draws --, what comes out, and its calibration. */
    FixtureEditorTabs tabs(dlg, vl);
    QVBoxLayout *fixturePage = tabs.page(QStringLiteral("fixture"), tr("Fixture"));
    QVBoxLayout *placePage = tabs.page(QStringLiteral("place"), tr("Place"));
    QVBoxLayout *aimPage = tabs.page(QStringLiteral("aim"), tr("Aim && Beam"));
    QWidget *fixtureBox = fixturePage->parentWidget();
    QWidget *posBox = placePage->parentWidget();
    QWidget *aimBox = aimPage->parentWidget();
    QHBoxLayout *posRow = new QHBoxLayout;
    QFormLayout *posForm = new QFormLayout;
    posRow->addLayout(posForm, 1);
    posRow->addWidget(placeViewSlot(posBox), 0, Qt::AlignTop);
    placePage->addLayout(posRow);

    /* What it is and how it sits: the studio inspector's rows (FixtureFields),
       live like the rest of this dialog. */
    QFormLayout *fixtureForm = new QFormLayout;
    fixturePage->addLayout(fixtureForm);
    FixtureFields *fields = new FixtureFields(this, fixtureForm, fixtureBox);
    fields->movePlaceRows(posForm);
    fields->setPowerCompact();
    fields->setFixtures({ fxId }, fxId);
    /* A WLED string: how it is reached, with its LEDs and pixel path (the
       Fixture rows). Changed in Definition & Mode. */
    if (WledFixture::isPixelString(fxi))
    {
        QLabel *conn = new QLabel(fxi->connection() == Fixture::Network
                                      ? (fxi->transport() == Fixture::WledTransport
                                             ? tr("WLED on the network, at %1").arg(fxi->ipAddress())
                                             : fxi->transport() == Fixture::DdpTransport
                                             ? tr("WLED pixels by DDP, at %1").arg(fxi->ipAddress())
                                             : tr("Art-Net / sACN, at %1").arg(fxi->ipAddress()))
                                      : tr("DMX"), fixtureBox);
        conn->setObjectName(QStringLiteral("fixtureConnection"));
        conn->setTextInteractionFlags(Qt::TextSelectableByMouse);
        conn->setToolTip(tr("Definition & Mode… changes how it is reached"));
        fixtureForm->insertRow(0, tr("Connection:"), conn);
    }

    /* Aim & Beam: the dial (added below, at the left) beside where it
       points; Beam and Masking beside the mask lens's room; Calibrate. */
    QHBoxLayout *aimTop = new QHBoxLayout;
    aimPage->addLayout(aimTop);
    QVBoxLayout *aimRight = new QVBoxLayout;
    aimTop->addLayout(aimRight, 1);
    QFormLayout *rigForm = new QFormLayout;
    aimRight->addLayout(rigForm);
    QLabel *aimExplainer = new QLabel(tr("Front of device sets where pan 0 points on stage. The head "
                                         "moves only while a look or Test (Calibrate) runs."), aimBox);
    aimExplainer->setObjectName(QStringLiteral("fixtureAimExplainer"));
    aimExplainer->setWordWrap(true);
    aimExplainer->setStyleSheet(QStringLiteral("color:#8a8e99;"));
    aimRight->addWidget(aimExplainer);
    aimRight->addStretch(1);
    QHBoxLayout *beamRow = new QHBoxLayout;
    aimPage->addLayout(beamRow);
    beamRow->addWidget(maskLensSlot(aimBox), 0, Qt::AlignTop);
    QFormLayout *beamForm = new QFormLayout;
    beamRow->addLayout(beamForm, 1);
    QFormLayout *calForm = new QFormLayout;
    aimPage->addLayout(calForm);

    const bool isFeet_fx = FeetInchesSpinBox::valuesInFeet();   // the fields' numbers; shown in Settings > Units
    const double toDisp_fx   = isFeet_fx ? 3.28084 : 1.0;
    const double fromDisp_fx = isFeet_fx ? (1.0 / 3.28084) : 1.0;

    // Fine height nudge above/below a structural mount (truss/bar/tower).
    QDoubleSpinBox *heightOffSpin = new FeetInchesSpinBox(isFeet_fx);
    heightOffSpin->setObjectName(QStringLiteral("fixtureHeightOffset"));
    heightOffSpin->setRange(-10 * toDisp_fx, 10 * toDisp_fx);
    /* Finer than the field's default, so the value it holds is the stored one
       to the thousandth of a millimetre: at 3 decimals of a foot a stored 154 mm
       was held as 153.9 and read -6" while the picture beside it, formatting
       the stored value, said 6 1/8". */
    heightOffSpin->setDecimals(isFeet_fx ? 6 : 7);
    heightOffSpin->setToolTip(tr("Raise (+) or lower (−) the fixture relative to its "
                                 "mount — e.g. lift a followspot above the truss."));
    {
        // On Place, under what holds it: a position, not an aim.
        int at = posForm->rowCount();
        QFormLayout::ItemRole role;
        if (QWidget *tp = dlg.findChild<QWidget *>(QStringLiteral("fixtureTowerPosition")))
        {
            posForm->getWidgetPosition(tp, &at, &role);
            at = at < 0 ? posForm->rowCount() : at + 1;
        }
        posForm->insertRow(at, tr("Height offset:"), heightOffSpin);
    }


    QDoubleSpinBox *panZeroSpin = new QDoubleSpinBox;
    panZeroSpin->setObjectName(QStringLiteral("fixtureAim"));
    panZeroSpin->setRange(0, 359);
    panZeroSpin->setSuffix(QString::fromUtf8("°"));
    panZeroSpin->setDecimals(1);
    panZeroSpin->setToolTip(tr("Where its pan 0 points on stage, seen from above: 0 downstage, "
                               "90 stage right, 180 upstage, 270 stage left. A setting of the rig, "
                               "not a DMX value: drag the green arrow, or type it"));
    rigForm->addRow(tr("Front of device:"), panZeroSpin);
    /* The plot symbol's turn: the picture only (the blue arrow). Under the
       front, with Match Front for the usual case: drawn pointing where the
       light points. Filled in with the Place rows below. */
    QWidget *symRow = new QWidget(aimBox);
    symRow->setObjectName(QStringLiteral("fixtureSymbolTurnRow"));
    QHBoxLayout *symLayout = new QHBoxLayout(symRow);
    symLayout->setContentsMargins(0, 0, 0, 0);
    QPushButton *matchFront = new QPushButton(tr("Match Front"), symRow);
    matchFront->setObjectName(QStringLiteral("fixtureSymbolMatchFront"));
    matchFront->setToolTip(tr("Turn the plot symbol to point where the front of the device does"));
    rigForm->addRow(tr("Symbol turn:"), symRow);
    // A fixed light's elevation (Q100): shown with Pan for one, below.
    QDoubleSpinBox *aimDownSpin = new YokeTiltSpinBox;
    aimDownSpin->setObjectName(QStringLiteral("fixtureAimDown"));
    rigForm->addRow(tr("Tilt in yoke:"), aimDownSpin);
    // A lens zoomed by hand (Q103): what it is set to, within its range.
    QDoubleSpinBox *lensSpin = new QDoubleSpinBox;
    lensSpin->setObjectName(QStringLiteral("fixtureLensSetTo"));
    lensSpin->setSuffix(QString::fromUtf8("°"));
    lensSpin->setDecimals(1);
    lensSpin->setToolTip(tr("The beam angle its lens is zoomed to by hand, within what the "
                            "definition gives. Quick focus sets it too."));
    beamForm->addRow(tr("Beam (lens set to):"), lensSpin);

    /* Masking: tape over the front of the light -- "tape off the bottom 15
       degrees". Cut from the beam (a laser's scan window) as seen from behind
       it; every view and Show Review reads it. A unit setting, kept with the
       show. */
    QDoubleSpinBox *maskSpin[4];
    QWidget *maskRow = nullptr;      // beside the mask lens's room
    {
        static const char *const names[4] = { QT_TR_NOOP("Top"), QT_TR_NOOP("Bottom"),
                                              QT_TR_NOOP("Left"), QT_TR_NOOP("Right") };
        QWidget *row = new QWidget;
        QHBoxLayout *rl = new QHBoxLayout(row);
        rl->setContentsMargins(0, 0, 0, 0);
        for (int i = 0; i < 4; ++i)
        {
            maskSpin[i] = new QDoubleSpinBox;
            maskSpin[i]->setObjectName(QStringLiteral("fixtureMask%1").arg(QLatin1String(names[i])));
            maskSpin[i]->setRange(0.0, 90.0);
            maskSpin[i]->setDecimals(1);
            maskSpin[i]->setSuffix(QString::fromUtf8("°"));
            maskSpin[i]->setToolTip(tr("Degrees of the beam taped off at the %1, seen from behind the "
                                       "light").arg(tr(names[i]).toLower()));
            rl->addWidget(new QLabel(tr(names[i])));
            rl->addWidget(maskSpin[i], 1);
        }
        maskRow = row;
        maskRow->setObjectName(QStringLiteral("fixtureMaskRow"));
        beamForm->addRow(tr("Masking (tape):"), maskRow);
    }
    QComboBox *laserClassCb = new QComboBox;
    laserClassCb->setObjectName(QStringLiteral("fixtureLaserClass"));
    laserClassCb->addItem(tr("Not set"), 0);
    laserClassCb->addItem(tr("Class 1"), 1);
    laserClassCb->addItem(tr("Class 2"), 2);
    laserClassCb->addItem(tr("Class 3R (3a, IIIa on older US labels)"), 3);
    laserClassCb->addItem(tr("Class 3B"), 4);
    laserClassCb->addItem(tr("Class 4"), 5);
    laserClassCb->setToolTip(tr("The laser's power class, as its label says (Not set: its definition's). "
                                "Show Review treats 1, 2 and 3R reaching the audience as a note, 3B and 4 "
                                "as a warning; 3R and up behave as a Hazard. A lower class here doesn't make "
                                "one its definition says is a hazard into a light: set that in the Fixture Editor."));
    fields->insertBeforeDmx(tr("Laser class:"), laserClassCb);    // what it is, not where it points

    QDoubleSpinBox *panOffsetSpin = new QDoubleSpinBox;
    panOffsetSpin->setObjectName(QStringLiteral("fixturePanOffset"));
    panOffsetSpin->setRange(-720, 720);   // 540° pan fixtures need up to ±270°; 720 gives headroom
    panOffsetSpin->setSuffix(QString::fromUtf8("°"));
    panOffsetSpin->setDecimals(1);
    panOffsetSpin->setToolTip(tr("Calibration offset added to every computed pan angle"));

    QDoubleSpinBox *tiltOffsetSpin = new QDoubleSpinBox;
    tiltOffsetSpin->setObjectName(QStringLiteral("fixtureTiltOffset"));
    tiltOffsetSpin->setRange(-360, 360);  // generous range for any tilt fixture
    tiltOffsetSpin->setSuffix(QString::fromUtf8("°"));
    tiltOffsetSpin->setDecimals(1);
    tiltOffsetSpin->setToolTip(tr("Calibration offset added to every computed tilt angle"));

    QCheckBox *panInvertCb = new QCheckBox(tr("Invert pan"));
    panInvertCb->setObjectName(QStringLiteral("fixturePanInvert"));
    panInvertCb->setToolTip(tr("Reverse pan direction: use when increasing DMX physically moves\n"
                               "the fixture the wrong way (mirrors the computed value around centre).\n"
                               "The dial's small purple arrow shows which way DMX up turns it."));
    QCheckBox *tiltInvertCb = new QCheckBox(tr("Invert tilt"));
    tiltInvertCb->setObjectName(QStringLiteral("fixtureTiltInvert"));
    tiltInvertCb->setToolTip(tr("Reverse tilt direction: use when increasing DMX physically tilts\n"
                                "the fixture the wrong way (mirrors the computed value around centre)"));
    QWidget *invertRow = new QWidget;
    QHBoxLayout *invertLayout = new QHBoxLayout(invertRow);
    invertLayout->setContentsMargins(0, 0, 0, 0);
    invertLayout->addWidget(panInvertCb);
    invertLayout->addSpacing(16);
    invertLayout->addWidget(tiltInvertCb);
    invertLayout->addStretch();

    /* Which turn of its pan a head with more than 360 degrees works in, and
       where that leaves the seam (PanTurn): stored with the head, changed
       only here, by Show Review's fix or when the person moves it. Live
       like every row; OK is one undo step, Cancel puts it back. */
    /* Two lines: the turn and, short, where its seam is ("seam 40° clear of
       the stage"), the whole of it on hover; then its buttons. */
    QWidget *turnRow = new QWidget;
    turnRow->setObjectName(QStringLiteral("fixturePanTurnRow"));
    QVBoxLayout *turnLayout = new QVBoxLayout(turnRow);
    turnLayout->setContentsMargins(0, 0, 0, 0);
    turnLayout->setSpacing(2);
    QHBoxLayout *turnSays = new QHBoxLayout;
    turnSays->setContentsMargins(0, 0, 0, 0);
    QLabel *turnLabel = new QLabel(turnRow);
    turnLabel->setObjectName(QStringLiteral("fixturePanTurn"));
    turnLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    QLabel *turnStage = new QLabel(turnRow);
    turnStage->setObjectName(QStringLiteral("fixturePanTurnStage"));
    turnStage->setTextInteractionFlags(Qt::TextSelectableByMouse);
    turnSays->addWidget(turnLabel);
    turnSays->addWidget(turnStage, 1);
    QHBoxLayout *turnBtns = new QHBoxLayout;
    turnBtns->setContentsMargins(0, 0, 0, 0);
    QPushButton *turnCentreBtn = new QPushButton(tr("Centre on Stage"), turnRow);
    turnCentreBtn->setObjectName(QStringLiteral("fixturePanTurnCentre"));
    turnCentreBtn->setToolTip(tr("Choose the turn that keeps the seam off the stage, with the most room. "
                                 "A head over the stage, or one the stage already clears, keeps its "
                                 "pan zero's turn."));
    QPushButton *turnEarlierBtn = new QPushButton(tr("Earlier Turn"), turnRow);
    turnEarlierBtn->setObjectName(QStringLiteral("fixturePanTurnEarlier"));
    QPushButton *turnLaterBtn = new QPushButton(tr("Later Turn"), turnRow);
    turnLaterBtn->setObjectName(QStringLiteral("fixturePanTurnLater"));
    turnBtns->addWidget(turnCentreBtn);
    turnBtns->addWidget(turnEarlierBtn);
    turnBtns->addWidget(turnLaterBtn);
    turnBtns->addStretch();
    turnLayout->addLayout(turnSays);
    turnLayout->addLayout(turnBtns);
    rigForm->addRow(tr("Pan works around:"), turnRow);
    auto refreshTurn = [this, fxId, turnLabel, turnStage, turnCentreBtn, turnEarlierBtn, turnLaterBtn]() {
        const PanTurn::Info in = PanTurn::info(m_doc, fxId);
        turnLabel->setText(PanTurn::worksAround(in));
        const QString whole = PanTurn::stageText(in);
        QString brief;
        if (in.hasTurns && in.span.valid)
        {
            if (in.span.overStage)
                brief = tr("over the stage");
            else if (in.margin >= PanTurn::kClearDeg)
                brief = tr("seam %1° clear of the stage").arg(qRound(in.margin));
            else if (in.margin >= 0.0f)
                brief = tr("seam only %1° clear of the stage").arg(qRound(in.margin));
            else
                brief = tr("seam on the stage");
        }
        turnStage->setText(brief.isEmpty() ? QString() : QStringLiteral("\u00b7 ") + brief);
        turnStage->setStyleSheet(in.crossesSeam() ? QStringLiteral("color:#e0a040;") : QString());
        turnStage->setToolTip(whole);
        turnLabel->setToolTip(whole);
        turnCentreBtn->setEnabled(in.hasTurns && in.proposal != in.turn);
        turnEarlierBtn->setEnabled(in.hasTurns && in.turn > in.lowest);
        turnLaterBtn->setEnabled(in.hasTurns && in.turn < in.highest);
        /* Said by where the seam goes, which is true for a head standing,
           hung or inverted alike ("lower on the channel" was not). */
        AimSolver::Frame tf;
        if (in.hasTurns && AimSolver::frameFor(m_doc, fxId, tf))
        {
            auto where = [&](int k) {
                const float b = PanTurn::seamBearing(tf, k);
                return tr("Turn %1: the seam goes to %2\302\260 %3").arg(k)
                    .arg(qRound(b) % 360).arg(PanTurn::bearingName(b));
            };
            turnEarlierBtn->setToolTip(in.turn > in.lowest ? where(in.turn - 1)
                                                           : tr("It is on its earliest turn"));
            turnLaterBtn->setToolTip(in.turn < in.highest ? where(in.turn + 1)
                                                          : tr("It is on its latest turn"));
        }
    };
    refreshTurn();
    // Pan zero, offsets, its place: the seam and the stage's room follow.
    connect(m_props, &MonitorProperties::rigPropsChanged, turnRow, [fxId, refreshTurn](quint32 f) {
        if (f == fxId)
            refreshTurn();
    });

    // Test Orientation controls — mode selector + target combo + toggle button
    QWidget *testRowWidget = new QWidget;
    QHBoxLayout *testRowLayout = new QHBoxLayout(testRowWidget);
    testRowLayout->setContentsMargins(0, 0, 0, 0);
    testRowLayout->setSpacing(4);
    QComboBox *testModeCb = new QComboBox;
    testModeCb->setObjectName(QStringLiteral("testOrientation"));
    testModeCb->addItem(centredPoseName(fxId), QVariant(0));
    testModeCb->addItem(tr("Aim at 0° (stage front)"),  QVariant(1));
    testModeCb->addItem(tr("Aim at centre stage (level)"), QVariant(3));
    testModeCb->addItem(tr("Aim at target:"),            QVariant(2));
    /* The centred pose is straight down only for a hung fixture: say what it
       is for this one, and follow its Orientation as it is changed here. */
    connect(m_props, &MonitorProperties::rigPropsChanged, testModeCb, [this, testFid = fxId, testModeCb](quint32 f) {
        if (f == testFid)
            testModeCb->setItemText(0, centredPoseName(testFid));
    });
    testModeCb->setToolTip(tr("Centred: pan and tilt at their middle -- straight down for a hung fixture,\n"
                              "straight up for an upright one -- confirms physical position.\n"
                              "Aim at 0° (stage front): pans the fixture to aim horizontally\n"
                              "toward downstage (0°) given the current panZeroDir setting.\n"
                              "Aim at centre stage (level): pans it to aim horizontally at the\n"
                              "middle of the stage, at its own height -- a second bearing to\n"
                              "check the facing and pan direction against, from any side.\n"
                              "Aim at target: aims at a stage target using rig geometry —\n"
                              "adjust offsets/panZero until it tracks the target correctly."));
    // Target picker — only visible when mode == 2
    QComboBox *testTargetCb = new QComboBox;
    testTargetCb->setObjectName(QStringLiteral("testTarget"));
    for (StageTarget *t : m_props->stageTargets())
        testTargetCb->addItem(t->name(), t->id());
    testTargetCb->setVisible(false);
    QPushButton *testBtn = new QPushButton(tr("Test"));
    testBtn->setObjectName(QStringLiteral("fixtureTest"));
    testBtn->setCheckable(true);
    testBtn->setToolTip(tr("While checked, overrides fixture DMX with the selected test pose.\n"
                           "Changes to panZeroDir and offsets take effect immediately.\n"
                           "Every other fixture goes dark and holds still while active,\n"
                           "whatever cue is running underneath."));
    QPushButton *locateBtn = new QPushButton(tr("Locate"));
    locateBtn->setObjectName(QStringLiteral("fixtureLocate"));
    locateBtn->setToolTip(tr("Flash this fixture at full intensity 3 times to identify it on the rig.\n"
                             "Works in any running scene without affecting other fixtures."));
    // Both drive real DMX at the fixture's address, which a staged fixture
    // does not have.
    if (fxi && !fxi->isPatched())
    {
        const QString why = tr("Patch this fixture first: it is in the inventory and has no DMX address");
        testBtn->setEnabled(false);
        testBtn->setToolTip(why);
        locateBtn->setEnabled(false);
        locateBtn->setToolTip(why);
    }
    testRowLayout->addWidget(testModeCb, 1);
    testRowLayout->addWidget(testTargetCb, 1);
    testRowLayout->addWidget(testBtn);

    /* Find it: Locate, and the device's own Identify and Reset (added
       below, when its definition has them), on one row under DMX on
       Fixture -- each talks to the device at that address, and all three
       need it patched. Locate is for ANY fixture, not just movers: an LED
       bar has no orientation to test but still needs finding on the rig. */
    QWidget *findRow = new QWidget(fixtureBox);
    findRow->setObjectName(QStringLiteral("fixtureFindItRow"));
    QHBoxLayout *findLayout = new QHBoxLayout(findRow);
    findLayout->setContentsMargins(0, 0, 0, 0);
    findLayout->addWidget(locateBtn);
    findLayout->addStretch();
    fields->insertAfterDmx(tr("Find it:"), findRow);

    /* Calibrate (AimShade): calibration, direction and the test pose,
       folded by default, the fold remembered; folded, a line says what in
       it is not at its default. */
    AimShade shade;
    shade.form = calForm;
    {
        QWidget *moreRow = new QWidget;
        moreRow->setObjectName(QStringLiteral("fixtureAimMoreRow"));
        QHBoxLayout *ml = new QHBoxLayout(moreRow);
        ml->setContentsMargins(0, 0, 0, 0);
        shade.toggle = new QToolButton(moreRow);
        shade.toggle->setObjectName(QStringLiteral("fixtureAimMore"));
        shade.toggle->setText(tr("Calibrate"));
        shade.toggle->setCheckable(true);
        shade.toggle->setAutoRaise(true);
        shade.toggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        shade.toggle->setToolTip(tr("Pan and tilt calibration, direction and the test pose: set once at "
                                    "the focus call. Test, see it go the wrong way, flip it, test again"));
        {
            QSettings st;
            const QVariant open = st.contains(QLatin1String(kFixturePropertiesCalibrate))
                ? st.value(QLatin1String(kFixturePropertiesCalibrate))
                : st.value(QLatin1String(kFixturePropertiesMoreWas), false);     // More's, before
            shade.toggle->setChecked(open.toBool());
        }
        shade.summary = new QLabel(moreRow);
        shade.summary->setObjectName(QStringLiteral("fixtureAimMoreSummary"));
        ml->addWidget(shade.toggle);
        ml->addWidget(shade.summary, 1);
        ml->addStretch(0);          // unfolded (no summary), Calibrate stays at the left
        ml->setAlignment(shade.toggle, Qt::AlignLeft);
        calForm->addRow(moreRow);
    }
    for (const auto &r : { std::make_pair(tr("Pan offset (cal):"), static_cast<QWidget *>(panOffsetSpin)),
                           std::make_pair(tr("Tilt offset (cal):"), static_cast<QWidget *>(tiltOffsetSpin)),
                           std::make_pair(tr("Direction:"), invertRow),
                           std::make_pair(tr("Test orientation:"), testRowWidget) })
    {
        r.second->setProperty("fixtureAimShade", true);    // Monitor::revealFixtureEditorRow()
        calForm->addRow(r.first, r.second);
        shade.rows << r.second;
    }

    connect(testModeCb, QOverload<int>::of(&QComboBox::currentIndexChanged), [&](int) {
        testTargetCb->setVisible(testModeCb->currentData().toInt() == 2);
    });

    const FixtureRigProps rp = m_props->fixtureRigProps(fxId);
    heightOffSpin->setValue(double(rp.mountZOffset) * toDisp_fx);
    maskSpin[0]->setValue(double(rp.maskTop));
    maskSpin[1]->setValue(double(rp.maskBottom));
    maskSpin[2]->setValue(double(rp.maskLeft));
    maskSpin[3]->setValue(double(rp.maskRight));
    {
        const bool isLaserUnit = fxi->fixtureMode() != nullptr
            && (fxi->fixtureMode()->physical().emission() == QLCPhysical::LaserEmission
                || (fxi->fixtureDef() != nullptr && fxi->fixtureDef()->type() == QLCFixtureDef::Laser));
        laserClassCb->setCurrentIndex(qMax(0, laserClassCb->findData(rp.laserClass)));
        laserClassCb->setVisible(isLaserUnit);
        if (QWidget *lbl = fixtureForm->labelForField(laserClassCb))
            lbl->setVisible(isLaserUnit);
    }
    panZeroSpin->setValue(double(rp.panZeroDir));
    double lensLo = 0.0, lensHi = 0.0;
    const bool lensByHand = RigHeads::lensRange(fxi, lensLo, lensHi) && !RigHeads::hasZoomChannel(fxi);
    if (lensByHand)
    {
        lensSpin->setRange(lensLo, lensHi);
        lensSpin->setValue(rp.lensDeg > 0.0f ? qBound(lensLo, double(rp.lensDeg), lensHi) : lensHi);
    }
    /* Not aimed yet: it points as its face or mount says (RigHeads::fixedThrow
       -- a laser faced Back reads 180, level; a hung par straight down), so
       touching only one row keeps the other where the light really points. */
    const bool fixedUnit = RigHeads::isFixedUnit(fxi);
    auto loadFixedAim = [this, fxId, fixedUnit, panZeroSpin, aimDownSpin]() {
        FixtureRigProps now = m_props->fixtureRigProps(fxId);
        if (fixedUnit)
            RigHeads::startFixedAim(m_doc, fxId, now);     // a copy: read, not stored
        else if (!now.fixedAim)
            now.aimDown = (now.mountingType == Truss::TopHung) ? 90.0f : -90.0f;
        const QSignalBlocker b1(panZeroSpin), b2(aimDownSpin);
        aimDownSpin->setValue(double(now.aimDown));
        if (fixedUnit)
            panZeroSpin->setValue(double(now.panZeroDir));
    };
    loadFixedAim();
    panOffsetSpin->setValue(double(rp.panOffsetDeg));
    tiltOffsetSpin->setValue(double(rp.tiltOffsetDeg));
    panInvertCb->setChecked(rp.panInvert);
    tiltInvertCb->setChecked(rp.tiltInvert);

    // ---- Per-type: show only fields that make sense for THIS fixture ----------
    // Placement is done in the Lighting Studio (drag/drop onto a truss/platform/
    // bar); "Mounted on" says where. Pan/tilt cal + test only for movers.
    const bool hasPanCh  = fxi && fxi->channelNumber(QLCChannel::Pan,  QLCChannel::MSB, 0) != QLCChannel::invalid();
    const bool hasTiltCh = fxi && fxi->channelNumber(QLCChannel::Tilt, QLCChannel::MSB, 0) != QLCChannel::invalid();
    const bool isMover = (hasPanCh || hasTiltCh);
    const bool isStrip = isLinearFixture(fxi);

    const QList<QFormLayout *> aimForms = { rigForm, beamForm, calForm, posForm };
    auto hideRow = [aimForms, &shade](QWidget *w) {
        if (!w) return;
        if (shade.rows.contains(w))
            shade.notForThisOne.insert(w);      // not unfolded by Calibrate
        w->setVisible(false);
        for (QFormLayout *f : aimForms)
            if (QWidget *l = f->labelForField(w))
                l->setVisible(false);
    };

    // Height offset only makes sense on a truss / bar / tower mount.
    const bool structMount = rp.trussId != Truss::invalidId()
        || rp.pipeId != Pipe::invalidId() || rp.towerId != Tower::invalidId();
    if (!structMount) hideRow(heightOffSpin);
    // Aim (pan-zero / front of device) applies to movers AND fixed beams (their
    // facing); a strip uses Face+Angle instead. Pan/tilt CAL + Test are movers-only.
    if (isStrip) hideRow(panZeroSpin);
    // What Front of device is, said where it is set: for a head with pan.
    if (!hasPanCh || isStrip) hideRow(aimExplainer);
    if (!isMover)
    { hideRow(panOffsetSpin); hideRow(tiltOffsetSpin);
      hideRow(invertRow); hideRow(testRowWidget); }
    // A turn to choose only with more than one turn of pan.
    if (!hasPanCh || !PanTurn::info(m_doc, fxId).hasTurns)
        hideRow(turnRow);
    /* A fixed light (a par on its yoke) is aimed by a bearing and an
       elevation (Q100); a moving head's Aim is its pan home instead. */
    const bool fixedLight = !isMover && !isStrip;
    if (fixedLight)
    {
        if (QLabel *l = qobject_cast<QLabel *>(rigForm->labelForField(panZeroSpin)))
            l->setText(tr("Points (° from DS):"));
        panZeroSpin->setToolTip(tr("Which way it points, seen from above: 0 downstage, 90 stage right, "
                                   "180 upstage, 270 stage left. Face sets it too."));
    }
    else
        hideRow(aimDownSpin);
    if (!lensByHand)
        hideRow(lensSpin);
    /* A string of LEDs run by a WLED is not hung and aimed: no aim, tilt,
       beam, masking or pan/tilt rows (their stored values are kept). What
       a string has -- connection, LEDs, length, pixel path -- is in the
       Fixture rows above. */
    const bool pixelString = WledFixture::isPixelString(fxi);
    if (pixelString)
    {
        // Nothing on Aim & Beam is a string's: no tab (its height offset is on Place).
        tabs.setShown(QStringLiteral("aim"), false);
        for (QWidget *w : std::initializer_list<QWidget *>{ panZeroSpin, aimDownSpin, lensSpin,
                                                           maskSpin[0]->parentWidget(), aimExplainer,
                                                           panOffsetSpin, tiltOffsetSpin, invertRow,
                                                           turnRow, testRowWidget })
            hideRow(w);
        laserClassCb->setVisible(false);
        if (QWidget *lbl = fixtureForm->labelForField(laserClassCb))
            lbl->setVisible(false);
    }
    bool aimTouched = rp.fixedAim;
    bool lensTouched = false;

    // Calibrate's summary: what in it is not at its default, for the rows it has.
    shade.changed = [&shade, panOffsetSpin, tiltOffsetSpin, panInvertCb, tiltInvertCb, testBtn,
                     invertRow, testRowWidget]() {
        auto has = [&shade](QWidget *w) { return !shade.notForThisOne.contains(w); };
        QStringList bits;
        if (has(panOffsetSpin) && !qFuzzyIsNull(panOffsetSpin->value()))
            bits << tr("pan cal %1°").arg(panOffsetSpin->value(), 0, 'f', 1);
        if (has(tiltOffsetSpin) && !qFuzzyIsNull(tiltOffsetSpin->value()))
            bits << tr("tilt cal %1°").arg(tiltOffsetSpin->value(), 0, 'f', 1);
        if (has(invertRow) && panInvertCb->isChecked())
            bits << tr("pan inverted");
        if (has(invertRow) && tiltInvertCb->isChecked())
            bits << tr("tilt inverted");
        if (has(testRowWidget) && testBtn->isChecked())
            bits << tr("testing");
        return bits.join(QStringLiteral(" \u00b7 "));
    };
    {
        QStringList inside;
        if (!shade.notForThisOne.contains(panOffsetSpin))
            inside << tr("calibration");
        if (!shade.notForThisOne.contains(invertRow))
            inside << tr("direction");
        if (!shade.notForThisOne.contains(testRowWidget))
            inside << tr("test pose");
        shade.inside = inside.join(QStringLiteral(", "));
    }
    shade.apply();
    connect(shade.toggle, &QToolButton::toggled, &dlg, [&shade, &dlg](bool open) {
        shade.apply();
        if (open)
            growToShowPage(dlg, dlg.findChild<QScrollArea *>(QStringLiteral("fixturePropertiesScroll-aim")));
    });
    connect(shade.toggle, &QToolButton::clicked, &dlg, [](bool open) {
        QSettings st;
        st.setValue(QLatin1String(kFixturePropertiesCalibrate), open);   // the person's fold
        st.remove(QLatin1String(kFixturePropertiesMoreWas));
    });
    for (QDoubleSpinBox *sp : { panOffsetSpin, tiltOffsetSpin })
        connect(sp, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &dlg, [&shade](double) { shade.apply(); });
    for (QAbstractButton *b : std::initializer_list<QAbstractButton *>{ panInvertCb, tiltInvertCb, testBtn })
        connect(b, &QAbstractButton::toggled, &dlg, [&shade](bool) { shade.apply(); });

    /* The Tab key in the order Aim & Beam's rows read: up front, then
       Calibrate's. */
    {
        QList<QWidget *> order = { panZeroSpin, matchFront, aimDownSpin,
                                   turnCentreBtn, turnEarlierBtn, turnLaterBtn, lensSpin };
        for (int i = 0; i < 4; ++i)
            order << maskSpin[i];
        order << shade.toggle << panOffsetSpin << tiltOffsetSpin << panInvertCb << tiltInvertCb
              << testModeCb << testTargetCb << testBtn;
        for (int i = 1; i < order.size(); ++i)
            QWidget::setTabOrder(order.at(i - 1), order.at(i));
    }

    // --- Test orientation DMX source (owned by shared_ptr; cleaned up when dialog closes) ---
    const quint32 fxId_dlg = fxId;
    auto makeTestDegrees = [&](float &outPan, float &outTilt) {
        float panMax = 360.0f, tiltMax = 270.0f;
        if (fxi && fxi->fixtureMode()) {
            const Fixture::EffectiveBeam ebt = fxi->effectiveBeam();
            float pm = float(ebt.panMax);
            float tm = float(ebt.tiltMax);
            if (pm > 0.0f) panMax  = pm;
            if (tm > 0.0f) tiltMax = tm;
        }
        const float panOffset  = float(panOffsetSpin->value());
        const float tiltOffset = float(tiltOffsetSpin->value());
        const float horizTilt  = qBound(0.0f, tiltMax / 2.0f + 90.0f + tiltOffset, tiltMax);
        const int   mode       = testModeCb->currentData().toInt();

        if (mode == 2) {
            /* "Aim at target": the solver every Aim look uses, so the test
               pose is the show's pose. This had a copy of its own that
               measured the bearing from upstage (180 degrees out) and solved a
               standing head as though it hung. */
            quint32 tgtId = testTargetCb->currentData().toUInt();
            StageTarget *tgt = m_props->stageTarget(tgtId);
            AimSolver::Solution sol;
            if (tgt != nullptr
                && AimSolver::reach(m_doc, fxId_dlg,
                                    AimSolver::aimPointFor(m_doc, fxId_dlg, tgt, false), sol))
            {
                outPan = sol.panDeg;
                outTilt = sol.tiltDeg;
            } else {
                // Fallback: straight down when no rig data
                outPan  = panMax / 2.0f + panOffset;
                outTilt = tiltMax / 2.0f + tiltOffset;
            }
        } else if (mode == 1 || mode == 3) {
            /* Level, straight downstage: a point far out front at the head's
               own height, through the same solver. Level at centre stage
               (mode 3): the middle of the stage at the head's own height --
               a second bearing, so a facing that is right for downstage by
               luck (pan inverted on a head hung square to the front) shows
               up. A head right over centre stage has no bearing to it: it
               aims downstage, as mode 1. */
            AimSolver::Frame frame;
            if (AimSolver::frameFor(m_doc, fxId_dlg, frame))
            {
                QVector3D toward(0.0f, 1000.0f, 0.0f);
                if (mode == 3)
                {
                    const QVector3D centre = m_props->stageCentre();
                    const QVector3D flat(centre.x() - frame.position.x(),
                                         centre.y() - frame.position.y(), 0.0f);
                    if (flat.length() > 0.05f)
                        toward = flat.normalized() * 1000.0f;
                }
                const AimSolver::Solution sol =
                    AimSolver::solve(frame, frame.position + toward);
                outPan = sol.panDeg;
                outTilt = sol.tiltDeg;
            }
            else
            {
                float relPan = -float(panZeroSpin->value());
                while (relPan >  180.0f) relPan -= 360.0f;
                while (relPan < -180.0f) relPan += 360.0f;
                outPan  = qBound(0.0f, panMax / 2.0f + relPan + panOffset, panMax);
                outTilt = horizTilt;
            }
        } else {
            outPan  = panMax / 2.0f + panOffset;
            outTilt = tiltMax / 2.0f + tiltOffset;
        }
    };

    // Shared pointer so it's deleted when the dialog closes regardless of path
    std::shared_ptr<FixtureOrientationTest> testSrc;

    auto refreshTest = [&]() {
        if (!testSrc) return;
        float pd, td;
        makeTestDegrees(pd, td);
        testSrc->setDegrees(pd, td);
    };

    connect(testBtn, &QPushButton::toggled, [&](bool on) {
        if (on && fxi) {
            testSrc = std::make_shared<FixtureOrientationTest>(fxi, m_doc);
            refreshTest();
        } else {
            testSrc.reset();
        }
    });

    // --- Locate: flash the fixture 3× at full intensity without blackout ---
    std::shared_ptr<FixtureLocate> locateSrc;
    QTimer *locateTimer = new QTimer(&dlg);
    locateTimer->setSingleShot(false);
    int locateStep = 0;

    connect(locateBtn, &QPushButton::clicked, [&]() {
        if (locateTimer->isActive())
        {
            // Stopped early: what it changed put back, then let go.
            if (locateStep <= 6 && locateSrc)
            {
                locateSrc->restore();
                locateStep = 7;
                locateTimer->setInterval(150);
            }
            return;
        }
        if (!fxi) return;
        locateStep = 1;  // step 1 = first "on" phase just started
        locateSrc = std::make_shared<FixtureLocate>(fxi, m_doc);
        locateSrc->setOn(true);
        greyMaintenanceButton(locateBtn);
        locateTimer->setInterval(300);
        locateTimer->start();
    });
    connect(locateTimer, &QTimer::timeout, [&]() {
        ++locateStep;
        // Steps 1,3,5 = on (300 ms); steps 2,4,6 = off (150 ms); step 7 =
        // what it changed put back (FixtureLocate::restore); step 8 = done
        if (locateStep == 7 && locateSrc)
        {
            locateSrc->restore();
            locateTimer->setInterval(150);
            return;
        }
        if (locateStep > 7)
        {
            locateTimer->stop();
            locateSrc.reset();
            locateBtn->setEnabled(true);
            return;
        }
        bool isOn = (locateStep % 2 == 1);
        locateSrc->setOn(isOn);
        locateTimer->setInterval(isOn ? 300 : 150);
    });

    // Helper: flush the scene fader cache for running scenes that contain fxId.
    // Called both when the user makes live edits and on Cancel (to restore).
    auto flushSceneCaches = [&]() {
        foreach (Function *fn, m_doc->functions())
        {
            Scene *sc = qobject_cast<Scene *>(fn);
            if (!sc || !sc->isRunning()) continue;
            for (const SceneValue &sv : sc->values())
                if (sv.fxi == fxId_dlg) { sc->resetRuntime(); goto nextScene_dlg; }
            if (sc->fixtures().contains(fxId_dlg)) { sc->resetRuntime(); goto nextScene_dlg; }
            {
            foreach (quint32 gid, sc->fixtureGroups())
            {
                FixtureGroup *grp = m_doc->fixtureGroup(gid);
                if (grp && grp->fixtureList().contains(fxId_dlg))
                { sc->resetRuntime(); goto nextScene_dlg; }
            }
            }
            nextScene_dlg:;
        }
    };

    // Live-update: when rig orientation params change, write to MonitorProperties
    // immediately so running scenes recompute geometry on the next tick.
    /* Declared ahead of liveRigUpdate so it can call it; the Position block that
       defines it is built further down. */
    std::function<void()> refreshStagePos;

    auto liveRigUpdate = [&]() {
        FixtureRigProps live = m_props->fixtureRigProps(fxId_dlg);
        live.panZeroDir    = float(panZeroSpin->value());
        live.panOffsetDeg  = float(panOffsetSpin->value());
        live.tiltOffsetDeg = float(tiltOffsetSpin->value());
        live.panInvert     = panInvertCb->isChecked();
        live.tiltInvert    = tiltInvertCb->isChecked();
        if (fixedLight && aimTouched)
        {
            live.fixedAim = true;
            live.aimDown  = float(aimDownSpin->value());
        }
        if (lensByHand && lensTouched)
            live.lensDeg = float(lensSpin->value());
        live.maskTop    = float(maskSpin[0]->value());
        live.maskBottom = float(maskSpin[1]->value());
        live.maskLeft   = float(maskSpin[2]->value());
        live.maskRight  = float(maskSpin[3]->value());
        live.laserClass = laserClassCb->currentData().toInt();
        m_props->setFixtureRigProps(fxId_dlg, live);
        // Keep the 2D facing arrow in sync with the spinbox live.
        if (MonitorFixtureItem *fi = m_graphicsView->fixtureItemForId(fxId_dlg))
            fi->setFacing(live.panZeroDir);
        flushSceneCaches();
        refreshTest();
        if (refreshStagePos) refreshStagePos();   // a mount change moves it
    };
    connect(testModeCb,   QOverload<int>::of(&QComboBox::currentIndexChanged),  [&](int)   { refreshTest(); });
    connect(testTargetCb, QOverload<int>::of(&QComboBox::currentIndexChanged),  [&](int)   { refreshTest(); });
    connect(panZeroSpin,  QOverload<double>::of(&QDoubleSpinBox::valueChanged), [&](double){
        aimTouched = true;
        liveRigUpdate();
    });
    connect(aimDownSpin,  QOverload<double>::of(&QDoubleSpinBox::valueChanged), [&](double){
        aimTouched = true;
        liveRigUpdate();
    });
    connect(lensSpin,     QOverload<double>::of(&QDoubleSpinBox::valueChanged), [&](double){
        lensTouched = true;
        liveRigUpdate();
    });
    for (int i = 0; i < 4; ++i)
        connect(maskSpin[i], QOverload<double>::of(&QDoubleSpinBox::valueChanged), [&](double){ liveRigUpdate(); });
    /* The mask lens: the beam seen from behind with the tape on it, in the
       room beside Beam and Masking. The four Masking boxes drive it, and
       dragging a band's edge sets them (applied live like a typed value;
       Cancel puts them back). A laser shows its scan window instead. */
    if (QWidget *lensSlot = aimBox->findChild<QWidget *>(QStringLiteral("fixtureMaskLensSlot")))
    {
        MaskLensWidget *maskLens = new MaskLensWidget(lensSlot);
        maskLens->setObjectName(QStringLiteral("fixtureMaskLens"));
        lensSlot->layout()->addWidget(maskLens);
        const bool laserLens = fxi != nullptr && fxi->fixtureMode() != nullptr
            && (fxi->fixtureMode()->physical().emission() == QLCPhysical::LaserEmission
                || (fxi->fixtureDef() != nullptr && fxi->fixtureDef()->type() == QLCFixtureDef::Laser));
        auto showLens = [lensSpin, lensByHand, laserLens, fxi, maskLens]() {
            if (laserLens && fxi != nullptr && fxi->fixtureMode() != nullptr)
            {
                double h = 40.0, v = 40.0;
                LightRays::laserWindow(fxi->fixtureMode()->physical(), h, v);
                maskLens->setScanWindow(h, v);
                return;
            }
            double angle = lensByHand ? lensSpin->value() : 0.0;
            if (angle <= 0.0 && fxi != nullptr)
                angle = fxi->effectiveLens().lensMax;       // the widest its definition gives
            maskLens->setLensAngle(angle > 0.0 ? angle : 30.0);
        };
        auto showMask = [maskSpin, maskLens]() {
            maskLens->setMask(float(maskSpin[0]->value()), float(maskSpin[1]->value()),
                              float(maskSpin[2]->value()), float(maskSpin[3]->value()));
        };
        showLens();
        showMask();
        connect(lensSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), maskLens,
                [showLens](double) { showLens(); });
        for (int i = 0; i < 4; ++i)
            connect(maskSpin[i], QOverload<double>::of(&QDoubleSpinBox::valueChanged), maskLens,
                    [showMask](double) { showMask(); });
        connect(maskLens, &MaskLensWidget::maskChanged, &dlg,
                [&, maskSpin](float t, float b, float l, float r) {
            const float v[4] = { t, b, l, r };
            for (int i = 0; i < 4; ++i)
            {
                const QSignalBlocker blocker(maskSpin[i]);
                maskSpin[i]->setValue(double(v[i]));
            }
            liveRigUpdate();
        });
        lensSlot->setVisible(!maskRow->isHidden());       // where the Masking row is
    }
    connect(laserClassCb, QOverload<int>::of(&QComboBox::currentIndexChanged), [&](int){
        liveRigUpdate();
        // Its class picks what it behaves as (a 3R+ laser: a Hazard).
        if (m_doc->outputRuleKeeper() != nullptr)
            m_doc->outputRuleKeeper()->rebuild();
        fields->reload();
    });
    connect(panOffsetSpin,  QOverload<double>::of(&QDoubleSpinBox::valueChanged), [&](double){ liveRigUpdate(); });
    connect(tiltOffsetSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), [&](double){ liveRigUpdate(); });
    connect(panInvertCb,    &QCheckBox::toggled, [&](bool) { liveRigUpdate(); });
    connect(tiltInvertCb,   &QCheckBox::toggled, [&](bool) { liveRigUpdate(); });
    // The turn: live (running looks re-solve), in the dialog's undo step.
    bool turnTouched = false, posTyped = false;
    auto turnTo = [&](int turn) {
        turnTouched = true;
        if (PanTurn::setTurn(m_doc, fxId_dlg, turn))
        {
            flushSceneCaches();
            refreshTest();
        }
    };
    // A live head (Operate, or a running look) moves now: said first (M3).
    connect(turnCentreBtn, &QPushButton::clicked, [&]() {
        if (confirmLiveTurn(m_doc, &dlg, { fxId_dlg }, turnCentreBtn->text()))
            turnTo(PanTurn::proposal(m_doc, fxId_dlg));
    });
    connect(turnEarlierBtn, &QPushButton::clicked, [&]() {
        if (confirmLiveTurn(m_doc, &dlg, { fxId_dlg }, turnEarlierBtn->text()))
            turnTo(m_props->fixtureRigProps(fxId_dlg).panTurn - 1);
    });
    connect(turnLaterBtn, &QPushButton::clicked, [&]() {
        if (confirmLiveTurn(m_doc, &dlg, { fxId_dlg }, turnLaterBtn->text()))
            turnTo(m_props->fixtureRigProps(fxId_dlg).panTurn + 1);
    });

    /* Place: X and Y on the plot, where that puts it on stage, then (from
       FixtureFields, already in posForm) what holds it and how it sits, and
       its height offset. Its symbol's turn and the live facing dial are on
       Aim & Beam, beside Front of device. */
    int placeAt = 0;
    // X / Y on the plot, as every length is entered (Settings > Units); the
    // grid's size is in its own cells.
    const double gridToDisp_fx = double(m_props->gridUnitMetres()) * toDisp_fx;
    FeetInchesSpinBox *xSpin = new FeetInchesSpinBox(isFeet_fx);
    xSpin->setFitsEveryValue(true);   // its whole value, as a Mac's form keeps it at its size
    xSpin->setObjectName(QStringLiteral("fixtureX"));
    xSpin->setMaximum(m_graphicsView->gridSize().width() * gridToDisp_fx);
    xSpin->setSingleStep(0.1);
    /* Not on the plot: its plot position and icon rotation read what the
       show has stored (0 for a light never placed) and are greyed. */
    const PreviewItem stored = m_props->fixtureItem(fxId, 0, 0);
    const QPointF plotPos = fxItem != nullptr ? fxItem->realPosition()
                                              : QPointF(stored.m_position.x(), stored.m_position.y());
    xSpin->setValue(plotPos.x() * toDisp_fx / 1000.0);
    posForm->insertRow(placeAt++, tr("X:"), xSpin);

    FeetInchesSpinBox *ySpin = new FeetInchesSpinBox(isFeet_fx);
    ySpin->setFitsEveryValue(true);   // its whole value, as a Mac's form keeps it at its size
    ySpin->setObjectName(QStringLiteral("fixtureY"));
    ySpin->setMaximum(m_graphicsView->gridSize().height() * gridToDisp_fx);
    ySpin->setSingleStep(0.1);
    ySpin->setValue(plotPos.y() * toDisp_fx / 1000.0);
    posForm->insertRow(placeAt++, tr("Y:"), ySpin);

    /* Where the fixture actually ENDS UP, in stage coordinates: one compact
       read-only line under X / Y.
     *
       X / Y above are the fixture's own plot XY, which for a
       MOUNTED fixture is not where it is: the position is derived from the
       structure, and the only hint of the height was "10.0 ft along" buried in
       the Rig Assignment text -- an offset along a tower, not a height you
       could read. Nothing in this dialog answered "so where is it?".

       Read-only on purpose: for a mounted fixture the answer belongs to the
       mount, and editing it here would just be overwritten. */
    QLabel *stagePosLbl = new QLabel(posBox);
    stagePosLbl->setObjectName(QStringLiteral("fixtureStagePosition"));
    stagePosLbl->setTextInteractionFlags(Qt::TextSelectableByMouse);
    stagePosLbl->setStyleSheet(QStringLiteral("color:#8a8e99;"));
    stagePosLbl->setToolTip(tr("Where it is on stage (X across, Y deep, Z up). Read-only: on a "
                               "truss, pipe or tower its mount decides it"));
    refreshStagePos = [this, stagePosLbl, fxId_dlg]() {
        const QVector3D w = fixtureWorldCentre(m_doc, fxId_dlg);    // metres
        stagePosLbl->setText(tr("On stage: X %1   Y %2   Z %3")
                             .arg(MeasurementUnits::formatMetres(double(w.x())),
                                  MeasurementUnits::formatMetres(double(w.y())),
                                  MeasurementUnits::formatMetres(double(w.z()))));
    };
    refreshStagePos();
    posForm->insertRow(placeAt++, QString(), stagePosLbl);

    QSpinBox *rotSpin = new QSpinBox(symRow);
    rotSpin->setObjectName(QStringLiteral("fixtureIconRotation"));
    rotSpin->setRange(0, 359);
    rotSpin->setSuffix(QString::fromUtf8("°"));
    rotSpin->setToolTip(tr("Turns the plot symbol only (the blue arrow) -- the picture, never the aim. "
                           "Drag the dial's box round, or Match Front"));
    rotSpin->setValue(fxItem != nullptr ? int(fxItem->rotation()) : int(stored.m_rotation.y()));
    symLayout->insertWidget(0, rotSpin, 1);
    symLayout->addWidget(matchFront);
    QWidget::setTabOrder(panZeroSpin, rotSpin);
    QWidget::setTabOrder(rotSpin, matchFront);
    connect(matchFront, &QPushButton::clicked, &dlg, [panZeroSpin, rotSpin]() {
        rotSpin->setValue(qRound(panZeroSpin->value()) % 360);
    });
    if (fxItem == nullptr)
    {
        const QString why = tr("Not on the plot: place it in the Lighting Studio to set this");
        for (QWidget *w : std::initializer_list<QWidget *>{ xSpin, ySpin, rotSpin, matchFront })
        {
            w->setEnabled(false);
            w->setToolTip(why);
        }
        QLabel *offPlot = new QLabel(tr("<i>Not on the plot.</i>"), posBox);
        offPlot->setObjectName(QStringLiteral("fixtureNotOnPlot"));
        offPlot->setToolTip(why);
        posForm->insertRow(placeAt++, QString(), offPlot);
    }

    // A linear fixture (strip / bar / tape) is oriented by its Face and Angle
    // (the Place rows) — not a symbol turn.
    if (isStrip)
        hideRow(symRow);

    // Live facing preview: how this fixture's orientation reads on the 2D stage
    // once saved, at the left of Aim & Beam beside the rows it draws. Follows
    // Front of device and Symbol turn as they change, and sets them.
    {
        const bool hasPanFx = fxi &&
            fxi->channelNumber(QLCChannel::Pan, QLCChannel::MSB, 0) != QLCChannel::invalid();
        float panMaxFx = 360.0f;
        if (fxi && fxi->fixtureMode() && fxi->effectiveBeam().panMax > 0)
            panMaxFx = float(fxi->effectiveBeam().panMax);

        FacingPreviewWidget *preview = new FacingPreviewWidget(aimBox);
        preview->setObjectName(QStringLiteral("fixtureFacingPreview"));
        preview->setHasPan(hasPanFx);
        preview->setPanMax(panMaxFx);
        // A fixed light: where it throws -- its face's side, tilt, or its Pan/Tilt aim.
        preview->setThrow(fixedPreviewThrow(m_doc, fxId_dlg));
        preview->setFacing(panZeroSpin->value());
        preview->setIconRotation(rotSpin->value());
        /* Following every change to it while the dialog is open: a Fixture
           row (face, side, angle, tilt) and the Pan/Tilt aim, which both
           reach the rig through setFixtureRigProps -> rigPropsChanged. */
        connect(m_props, &MonitorProperties::rigPropsChanged, preview,
                [this, preview, fxId_dlg](quint32 f) {
            if (f == fxId_dlg)
                preview->setThrow(fixedPreviewThrow(m_doc, fxId_dlg));
        });
        connect(fields, &FixtureFields::edited, preview, [this, preview, fxId_dlg]() {
            preview->setThrow(fixedPreviewThrow(m_doc, fxId_dlg));
        });
        // Keep the preview in lock-step with Front of device and Symbol turn.
        connect(panZeroSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
                preview, &FacingPreviewWidget::setFacing);
        /* Its green arrow's head drags round to point it: the field follows,
           and the rest as if it were typed (the dialog is one undo step). A
           strip or a string is aimed by its Face, not this. The symbol's
           box turns Symbol turn the same way, for one on the plot. */
        if (!isStrip && !pixelString)
            preview->setTurnable([panZeroSpin](double deg) { panZeroSpin->setValue(deg); });
        const bool symbolTurns = fxItem != nullptr && !isStrip && !pixelString;
        if (symbolTurns)
            preview->setSymbolTurnable([rotSpin](double deg) { rotSpin->setValue(qRound(deg) % 360); });
        connect(rotSpin, QOverload<int>::of(&QSpinBox::valueChanged),
                [preview](int v) { preview->setIconRotation(v); });
        /* A head with pan: its seam (the red cross) and which way DMX up
           turns it (Invert pan and hung/standing flip it), from the rig as
           it is now -- every row here writes it live. */
        if (hasPanFx)
        {
            auto marks = [this, preview, fxId_dlg]() {
                const PanTurn::Info in = PanTurn::info(m_doc, fxId_dlg);
                preview->setSeam(in.valid ? double(in.seam) : -1.0);
                AimSolver::Frame fr;
                if (AimSolver::frameFor(m_doc, fxId_dlg, fr))
                    preview->setPanSense(fr.panInvert != fr.floorMounted ? -1 : 1);
                else
                    preview->setPanSense(0);
            };
            marks();
            connect(m_props, &MonitorProperties::rigPropsChanged, preview, [marks, fxId_dlg](quint32 f) {
                if (f == fxId_dlg)
                    marks();
            });
        }
        QWidget *dialCol = facingDialColumn(aimBox, preview, hasPanFx, symbolTurns);
        aimTop->insertWidget(0, dialCol, 0, Qt::AlignTop);
        // A string: where it is, not which way it faces.
        if (pixelString)
            dialCol->setVisible(false);
    }

    // A string: where it is, not which way it faces.
    if (pixelString)
        hideRow(symRow);

    // A Fixture-row edit: running scenes recompute, the stage position and a
    // running test follow.
    connect(fields, &FixtureFields::edited, &dlg, [&]() {
        /* A Face picked for a fixed light aims it (RigHeads::aimAtFace): the
           Points and Tilt rows read that aim, or the next edit here would
           write the old one back. */
        if (fixedLight)
        {
            loadFixedAim();
            aimTouched = m_props->fixtureRigProps(fxId_dlg).fixedAim;
        }
        flushSceneCaches();
        refreshTest();
        refreshStagePos();
    });

    // Live, like every rig dialog: position, symbol turn, height offset.
    auto applyPosition = [&]() {
        if (fxItem == nullptr)
            return;
        const QPointF newPos(xSpin->value() * fromDisp_fx * 1000.0, ySpin->value() * fromDisp_fx * 1000.0);
        fxItem->setPos(m_graphicsView->realPositionToPixels(newPos.x(), newPos.y()));
        fxItem->setRealPosition(newPos);
        m_props->setFixturePosition(fxId_dlg, 0, 0, QVector3D(newPos.x(), newPos.y(), 0));
        posTyped = true;
        refreshStagePos();
    };
    for (QDoubleSpinBox *sp : { xSpin, ySpin })
        connect(sp, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &dlg, [&](double) { applyPosition(); });
    /* The plan map: the stage seen from above in the room beside the Place
       rows, with the fixture on it. X / Y here count from the plot's own
       corner (world 0, 0: what the plot stores), not from the ruler's
       origin, so the map counts from there too (PlanMapWidget::setOrigin).
       Dragging the dot sets X / Y (live; Cancel puts them back); typing in
       them moves the dot. On a truss, pipe or tower the mount decides where
       it is, so the map shows where it really is and says so rather than
       take a drag. Room is left in the slot for a mount view. */
    if (QWidget *viewSlot = posBox->findChild<QWidget *>(QStringLiteral("fixturePlaceViewSlot")))
    {
        PlanMapWidget *planMap = new PlanMapWidget(viewSlot);
        planMap->setObjectName(QStringLiteral("planMap"));
        planMap->setFromProperties(m_props);
        planMap->setOrigin(QPointF(0, 0));
        /* The mount view (MountInSituView: the fixture on its truss, pipe or
           tower, with its height offset) shares the slot's one picture area:
           the two together do not fit a laptop's Place tab. A fixture on a
           structure opens on its mount; "Plan | On Its Mount" switches. Not
           on a structure the view has nothing to say, so the switch is gone
           and the map has the room. */
        MountInSituView *mountView = new MountInSituView(m_doc, fxId_dlg, viewSlot);
        mountView->setObjectName(QStringLiteral("fixtureMountView"));
        QWidget *switchRow = new QWidget(viewSlot);
        switchRow->setObjectName(QStringLiteral("fixturePlaceViewSwitch"));
        QHBoxLayout *switchLay = new QHBoxLayout(switchRow);
        switchLay->setContentsMargins(0, 0, 0, 0);
        switchLay->setSpacing(0);
        QPushButton *planBtn = new QPushButton(tr("Plan"), switchRow);
        planBtn->setObjectName(QStringLiteral("fixtureViewPlan"));
        QPushButton *mountBtn = new QPushButton(tr("On Its Mount"), switchRow);
        mountBtn->setObjectName(QStringLiteral("fixtureViewMount"));
        for (QPushButton *b : { planBtn, mountBtn })
        {
            b->setCheckable(true);
            b->setAutoExclusive(true);
            switchLay->addWidget(b);
        }
        QVBoxLayout *slotLay = qobject_cast<QVBoxLayout *>(viewSlot->layout());
        slotLay->addWidget(switchRow);
        slotLay->addWidget(mountView);
        slotLay->addWidget(planMap);
        auto showPicture = [planMap, mountView, planBtn, mountBtn, switchRow]() {
            const bool mounted = mountView->isMounted();
            switchRow->setVisible(mounted);
            const bool wantMount = mounted && mountBtn->isChecked();
            mountView->setVisible(wantMount);
            planMap->setVisible(!wantMount);
            planBtn->setChecked(!wantMount);
        };
        mountBtn->setChecked(mountView->isMounted());
        planBtn->setChecked(!mountView->isMounted());
        connect(planBtn, &QPushButton::clicked, mountView, showPicture);
        connect(mountBtn, &QPushButton::clicked, mountView, showPicture);
        showPicture();
        // Whatever on Place changes (its rows, X / Y, a live rig update): redraw it.
        auto refreshMount = [mountView, showPicture, mountBtn, planBtn]() {
            const bool was = mountView->isMounted();
            mountView->refresh();
            if (mountView->isMounted() && !was)
                mountBtn->setChecked(true);         // just put on a structure: show it
            if (!mountView->isMounted())
                planBtn->setChecked(true);
            showPicture();
        };
        connect(m_props, &MonitorProperties::rigPropsChanged, mountView, [refreshMount, fxId_dlg](quint32 f) {
            if (f == fxId_dlg)
                refreshMount();
        });
        connect(fields, &FixtureFields::edited, mountView, [refreshMount]() { refreshMount(); });
        auto refreshMap = [=, this]() {
            const FixtureRigProps now = m_props->fixtureRigProps(fxId_dlg);
            const bool held = now.trussId != Truss::invalidId() || now.pipeId != Pipe::invalidId()
                || now.towerId != Tower::invalidId();
            if (fxItem == nullptr)
                planMap->setEditable(false, tr("Not on the plot: place it in the Lighting Studio"));
            else if (held)
                planMap->setEditable(false, tr("On its mount: its position follows what holds it"));
            else
                planMap->setEditable(true);
            if (held)
            {
                const QVector3D w = fixtureWorldCentre(m_doc, fxId_dlg);      // metres
                planMap->setPosition(double(w.x()) * 1000.0, double(w.y()) * 1000.0);
            }
            else
            {
                planMap->setPosition(xSpin->value() * fromDisp_fx * 1000.0,
                                     ySpin->value() * fromDisp_fx * 1000.0);
            }
        };
        refreshMap();
        for (QDoubleSpinBox *sp : { xSpin, ySpin })
            connect(sp, QOverload<double>::of(&QDoubleSpinBox::valueChanged), planMap,
                    [refreshMap, refreshMount](double) { refreshMap(); refreshMount(); });
        connect(fields, &FixtureFields::edited, planMap, [refreshMap]() { refreshMap(); });
        connect(planMap, &PlanMapWidget::positionChanged, &dlg, [=](double xMm, double yMm) {
            xSpin->setValue(xMm / 1000.0 * toDisp_fx);       // each applies live, like a typed value
            ySpin->setValue(yMm / 1000.0 * toDisp_fx);
        });
    }
    connect(rotSpin, QOverload<int>::of(&QSpinBox::valueChanged), &dlg, [&](int v) {
        if (fxItem == nullptr)
            return;
        fxItem->setRotation(v);
        m_props->setFixtureRotation(fxId_dlg, 0, 0, QVector3D(0, v, 0));
    });
    connect(heightOffSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &dlg, [&](double v) {
        FixtureRigProps live = m_props->fixtureRigProps(fxId_dlg);
        live.mountZOffset = float(v * fromDisp_fx);
        m_props->setFixtureRigProps(fxId_dlg, live);
        m_graphicsView->updateFixture(fxId_dlg);
        flushSceneCaches();
        refreshStagePos();
    });
    /* The name when it is left, not at every key: another fixture's name is
       refused, said once. */
    auto applyName = [&]() {
        if (fxi == nullptr || nameEdit == nullptr)
            return;
        const QString newName = nameEdit->text().trimmed();
        if (!newName.isEmpty() && newName != fxi->name()
            && !AppUtil::refuseTakenFixtureName(this, m_doc, fxi->id(), newName))
        {
            fxi->setName(newName);
            m_doc->setModified();
        }
    };
    connect(nameEdit, &QLineEdit::editingFinished, &dlg, [&]() { applyName(); });

    /* Find it's Identify and Reset: the device's own (its Maintenance
       channel's Identify / Reset values), beside Locate -- only when its
       definition has them (UX-23). */
    if (fxi && fxi->fixtureMode())
    {
        // Find the first Maintenance channel that has a Reset capability
        // Scan for Reset and Identify capabilities in Maintenance channels
        int resetCh = -1;    uchar resetVal = 0;
        int identifyCh = -1; uchar identifyVal = 0;
        for (int ci = 0; ci < fxi->fixtureMode()->channels().count(); ci++)
        {
            const QLCChannel *ch = fxi->fixtureMode()->channel(ci);
            if (!ch || ch->group() != QLCChannel::Maintenance) continue;
            for (const QLCCapability *cap : ch->capabilities())
            {
                const QString capName = cap->name().toLower();
                if (resetCh < 0 && capName.contains("reset"))
                {
                    resetCh  = ci;
                    resetVal = uchar((cap->min() + cap->max()) / 2);
                }
                if (identifyCh < 0 && capName.contains("identif"))
                {
                    identifyCh  = ci;
                    identifyVal = uchar((cap->min() + cap->max()) / 2);
                }
            }
        }

        /* Like Locate, they drive DMX at its address: none for a staged
           fixture, and said why in the same words. */
        const QString refusal = !fxi->isPatched()
            ? tr("Patch this fixture first: it is in the inventory and has no DMX address")
            : maintenanceRefusal(fxi);
        if (resetCh >= 0 || identifyCh >= 0)
        {
            QWidget *dmxBox = findRow;
            int at = findLayout->indexOf(locateBtn) + 1;

            if (identifyCh >= 0)
            {
                QPushButton *identBtn = new QPushButton(tr("Identify"), dmxBox);
                identBtn->setObjectName(QStringLiteral("fixtureIdentify"));
                identBtn->setToolTip(tr("Makes the fixture flash/beep to confirm its DMX address -- its own "
                                        "way of saying where it is.\nSends the Identify capability value "
                                        "(Maintenance channel)."));
                findLayout->insertWidget(at++, identBtn);
                if (!refusal.isEmpty())
                {
                    identBtn->setEnabled(false);
                    identBtn->setToolTip(refusal);
                }
                const int iCh = identifyCh; const uchar iVal = identifyVal;
                connect(identBtn, &QPushButton::clicked, &dlg, [this, identBtn, fxId_dlg, iCh, iVal]() {
                    sendMaintenance(fxId_dlg, iCh, iVal);
                    greyMaintenanceButton(identBtn);
                    identBtn->setText(tr("Identifying…"));
                    QTimer::singleShot(maintenanceHoldMs(), identBtn, [identBtn]() {
                        identBtn->setEnabled(true);
                        identBtn->setText(tr("Identify"));
                    });
                });
            }

            if (resetCh >= 0)
            {
                QPushButton *resetBtn = new QPushButton(tr("Reset"), dmxBox);
                resetBtn->setObjectName(QStringLiteral("fixtureReset"));
                resetBtn->setToolTip(tr("Sends the fixture's reset DMX value (Maintenance channel).\n"
                                        "Hold for ~3 seconds while the fixture resets."));
                findLayout->insertWidget(at++, resetBtn);
                if (!refusal.isEmpty())
                {
                    resetBtn->setEnabled(false);
                    resetBtn->setToolTip(refusal);
                }
                const int rCh = resetCh; const uchar rVal = resetVal;
                connect(resetBtn, &QPushButton::clicked, &dlg, [this, resetBtn, fxId_dlg, rCh, rVal]() {
                    sendMaintenance(fxId_dlg, rCh, rVal);
                    greyMaintenanceButton(resetBtn);
                    resetBtn->setText(tr("Resetting…"));
                    QTimer::singleShot(maintenanceHoldMs(), resetBtn, [resetBtn]() {
                        resetBtn->setEnabled(true);
                        resetBtn->setText(tr("Reset"));
                    });
                });
            }
        }
    }

    QDialogButtonBox *btns = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    // An address typed and not yet taken is taken, or OK says why it can't be.
    connect(btns, &QDialogButtonBox::accepted, &dlg, [fields, &dlg]() {
        if (fields->commitDmx())
            dlg.accept();
    });
    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    /* Its definition and mode -- the one thing this does not change -- in
       the stock dialog, from here: Fixture Properties is THE fixture dialog
       (CONSOLIDATION_REVIEW #3). The name it may change is shown again. */
    if (fxi != nullptr)
    {
        QPushButton *defBtn = btns->addButton(tr("Definition && Mode…"), QDialogButtonBox::ActionRole);
        defBtn->setObjectName(QStringLiteral("definitionAndModeButton"));
        defBtn->setToolTip(tr("Change this fixture's definition or mode (and its name, "
                              "connection and address) in the fixture dialog"));
        const quint32 defFid = fxi->id();
        connect(defBtn, &QPushButton::clicked, &dlg, [this, &dlg, defFid, nameEdit]() {
            if (FixtureManager::editDefinitionAndMode(&dlg, m_doc, defFid))
                if (Fixture *f = m_doc->fixture(defFid))
                    if (nameEdit != nullptr)
                        nameEdit->setText(f->name());
        });
    }
    vl->addWidget(btns);
    tabs.finish(dlg);
    holdFixturesWhileLocked(&dlg, btns, fids, QList<QWidget *>{ xSpin, ySpin, heightOffSpin } + fields->placeFields());

    if (execFixtureEditor(dlg, fids, next) != QDialog::Accepted)
    {
        testSrc.reset(); // ensure DMX source is stopped on cancel
        // Put back what live edits wrote (the plot items are rebuilt: fxItem
        // is not to be touched after this).
        edit.cancel();
        flushSceneCaches();
        return;
    }

    // Everything is applied already; the name may still be in its field.
    testSrc.reset();
    applyName();
    /* A typed position is the person placing it: its pan turn looked at,
       in this dialog's undo step -- unless they chose the turn here. */
    if (posTyped && !turnTouched)
        proposePanTurns({ fxId_dlg }, false);
    flushSceneCaches();
    m_doc->setModified();
    edit.accept();
}

/*********************************************************************
 * Blocking (docs/design/BLOCKING.md)
 *********************************************************************/

void Monitor::fillBlockingCombo()
{
    // The button says which blocking the plot shows.
    if (m_blockingBtn == nullptr)
        return;
    BlockingView *bv = BlockingView::of(m_doc);
    m_blockingBtn->setText(tr("Blocking: %1").arg(bv->blockingName()));
}

void Monitor::refreshBlockingBar()
{
    if (m_blockingBar == nullptr)
        return;
    const BlockingView *bv = BlockingView::of(m_doc);
    const bool recording = bv->movesCue() != ShowTree::invalidId();
    m_blockingBanner->setText(bv->bannerText());
    m_blockingBar->setStyleSheet(recording
        ? QStringLiteral("QWidget#blockingBar, QLabel { %1 }").arg(StateColours::chipStyle(StateColours::Warn))
        : QStringLiteral("QWidget#blockingBar { background: #2c5d8f; }"
                         "QLabel { color: white; font-weight: bold; }"));
    m_blockingBar->setVisible(!bv->bannerText().isEmpty());
}

void Monitor::refreshRecordMoves()
{
    if (m_recordMovesBtn == nullptr)
        return;
    const ShowTreeController *st = m_doc->showTree();
    const bool on = st != nullptr && st->isRecordingMoves();
    const ShowTree::CueList *list = st != nullptr ? st->listOfCue(st->editedCue()) : nullptr;
    const bool can = m_doc->mode() == Doc::Design && list != nullptr && !list->looks;
    const QSignalBlocker quiet(m_recordMovesBtn);
    m_recordMovesBtn->setChecked(on);
    m_recordMovesBtn->setEnabled(can);
    QString tip;
    if (on)
        tip = tr("Dragging a target records where it goes in %1. Click to stop.").arg(st->cueTitle(st->movesCue()));
    else if (can)
        tip = tr("Off: dragging a target moves its home. On: it records where the target goes in %1, "
                 "and the cues after it follow.").arg(st->cueTitle(st->editedCue()));
    else if (m_doc->mode() != Doc::Design)
        tip = tr("In Design only.");
    else
        tip = tr("Select a cue in the Show Tree first: the move is recorded in it.");
    m_recordMovesBtn->setToolTip(tip);
}

bool Monitor::recordTargetMove(quint32 targetId)
{
    return m_graphicsView != nullptr && m_graphicsView->startRecordingMoves({ targetId });
}

void Monitor::hideEvent(QHideEvent *event)
{
    // Another tab: nobody comes back to a plot that is still recording.
    if (!event->spontaneous())
        BlockingView::of(m_doc)->done();
    QWidget::hideEvent(event);
}

void Monitor::fillBlockingMenu(QMenu *menu)
{
    BlockingView *bv = BlockingView::of(m_doc);
    MonitorProperties *mp = m_doc->monitorProperties();
    menu->clear();
    QActionGroup *group = new QActionGroup(menu);
    auto pick = [this, menu, group, bv](const QString &text, quint32 id) {
        QAction *a = menu->addAction(text, this, [bv, id]() { bv->setPick(id); });
        a->setCheckable(true);
        a->setChecked(bv->pick() == id);
        a->setData(id);
        group->addAction(a);
    };
    const quint32 cue = bv->pick() == BlockingView::followCue() ? bv->blocking() : 0;
    pick(tr("Cue in Edit (%1)").arg(mp->blockingName(cue)), BlockingView::followCue());
    pick(mp->blockingName(MonitorProperties::defaultBlocking()), MonitorProperties::defaultBlocking());
    for (const MonitorProperties::BlockingSet &b : mp->blockingSets())
        pick(b.name, b.id);
    menu->addSeparator();
    menu->addAction(BlockingView::saveActionText(), this, [this]() { saveBlockingFromPlot(); })
        ->setObjectName(QStringLiteral("blockingSave"));
}

void Monitor::refreshBlocking()
{
    fillBlockingCombo();
    BlockingView *bv = BlockingView::of(m_doc);
    if (m_layersPanel != nullptr)
        m_layersPanel->reload();        // who is off stage in it, ghosted
    refreshBlockingBar();
    // Redrawn only when it is another blocking: a rebuild of the targets
    // mid-drag (or at start-up, in Default) has nothing to show.
    if (m_graphicsView != nullptr && bv->blocking() != m_shownBlocking)
    {
        m_shownBlocking = bv->blocking();
        m_graphicsView->blockingChanged();
    }
}

void Monitor::saveBlockingFromPlot()
{
    BlockingView *bv = BlockingView::of(m_doc);
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("Save Positions as Blocking"),
                                               tr("Name (where the people stand, e.g. \"Apron number\"):"),
                                               QLineEdit::Normal, QString(), &ok);
    if (ok && !name.trimmed().isEmpty())
        bv->setPick(BlockingView::savePositionsAs(m_doc, name, bv->blocking()));
    fillBlockingCombo();
}
