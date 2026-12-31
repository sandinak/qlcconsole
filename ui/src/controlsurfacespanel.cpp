/*
  Q Light Controller Plus - qlcconsole
  controlsurfacespanel.cpp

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

#include <QApplication>
#include <QCheckBox>
#include <QSettings>
#include <QGridLayout>
#include <QVBoxLayout>
#include <QPushButton>
#include <climits>
#include <QLabel>
#include <QShowEvent>
#include <QTabWidget>
#include <QHBoxLayout>
#include <QSettings>
#include <QFrame>

#include "controlsurfacespanel.h"
#include "boardlogdialog.h"
#include "desksetuppanel.h"
#include "controlsurfaceswindow.h"
#include "controlsurfaceboards.h"
#include "surfacemap.h"
#include "deskrecord.h"
#include "controlowners.h"
#include "virtualconsole.h"
#include "vcwidget.h"
#include "vcframe.h"
#include "vcproperties.h"
#include "qlcinputprofile.h"
#include "qlcinputsource.h"
#include "inputoutputmap.h"
#include "showwebaccess.h"
#include "speedmasters.h"
#include "showfeatures.h"
#include "encoderbank.h"
#include "controlmap.h"
#include "inputpatch.h"
#include "outputpatch.h"
#include "universe.h"
#include "qlcioplugin.h"
#include "ioplugincache.h"
#include "pmjoverlay.h"
#include "pmjlamplogdialog.h"
#include "surfacesetup.h"
#include "surfaceboardlog.h"
#include "showlevel.h"
#include "doc.h"

namespace
{
struct Row
{
    const char *key;
    const char *object;
};
const Row kRows[] = {
    { "map",     "surfaceMap" },
    { "estop",   "surfaceEmergencyStop" },
    { "encoder", "surfaceEncoderBank" },
    { "vc",      "surfaceVirtualConsole" },
    { "masters", "surfaceMasters" },
    { "gm",      "surfaceGrandMaster" },
    { "pmj",     "surfacePmj" },
    { "feedback", "surfaceFeedback" },
    { "setup",   "surfaceDeviceSetup" },
    { "web",     "surfaceCompanion" },
    { "pads",    "surfacePads" },
    { "devices", "surfaceDevices" },
    { "collisions", "surfaceCollisions" },
    { "places",  "surfacePlaces" },
};
}

ControlSurfacesPanel::ControlSurfacesPanel(Doc *doc, QWidget *parent, Layout layout, QTabWidget *host)
    : QWidget(parent)
    , m_doc(doc)
    , m_layout(layout)
{
    Q_ASSERT(doc != nullptr);
    setObjectName(QStringLiteral("controlSurfacesPanel"));
    setProperty("helpTopic", QStringLiteral("control-surfaces.md"));

    struct Text { QString name; QString what; QString button; QString tip; };
    const QMap<QString, Text> text = {
        { QStringLiteral("map"),
          { tr("Triggers (Control Map)"),
            tr("One button or pad fires one thing: a scene, an effect, a cue list, a cue or a hit."),
            tr("Set Up…"),
            tr("Open All Surfaces ▸ Control Map. To add a trigger, right-click a cue list, cue or hit (a "
               "scene or effect in the Classic QLC+ view) and choose Assign to Control…, then press "
               "the control.") } },
        { QStringLiteral("estop"),
          { tr("Emergency stop"),
            tr("One button that is ALL OFF, from Design or Operate, at any moment."),
            tr("Set Up…"),
            tr("Open Emergency Stop… in All Surfaces ▸ Control Map: press the button, release it, press it again.") } },
        { QStringLiteral("encoder"),
          { tr("Encoder bank"),
            tr("The endless encoders of a MIDI controller turn the Workbench selection in Design."),
            tr("Set Up…"),
            tr("Open the Encoder bank section of All Surfaces ▸ Control Map.") } },
        { QStringLiteral("vc"),
          { tr("Virtual Console widgets"),
            tr("A button, slider or cue list on the Virtual Console that a control drives (a fader that sets a level)."),
            tr("Set Up…"),
            tr("Open the Virtual Console. Right-click a widget, choose Properties, then External Input.") } },
        { QStringLiteral("masters"),
          { tr("Speed masters"),
            tr("A fader or button for a speed master: tap, rate or pause."),
            tr("Set Up…"),
            tr("Open Speed Masters: each master has an Inputs… button.") } },
        { QStringLiteral("gm"),
          { tr("Grand Master"),
            tr("One fader for the level of the whole show."),
            tr("Set Up…"),
            tr("Open the Virtual Console's Settings on the Grand Master page: press Choose or "
               "Auto Detect, then move the fader.") } },
        { QStringLiteral("pmj"),
          { tr("PMJ Blackout X1"),
            tr("Its faders, encoders and buttons work by themselves once it is patched with the PMJ Black 1 "
               "profile. Go and Back are the Run tab's GO and Back."),
            tr("Set Up…"),
            tr("Go to the patch: patch the PMJ as an input with the profile PMJ Black 1, and its "
               "output as the feedback line so its lamps light.") } },
        { QStringLiteral("feedback"),
          { tr("Boards without feedback"),
            tr("A patched controller (FaderPort, APC40, PMJ, MaizeDMX, any profiled surface) whose "
               "lamps and motor faders stay dark until its output is patched as feedback."),
            tr("Patch Feedback"),
            tr("Send each board's lamps and faders back to its own output. With no single match, "
               "opens Connections on that board's input to pick one.") } },
        { QStringLiteral("setup"),
          { tr("Controller setup"),
            tr("What a controller needs set on the device itself, such as its mode or its lamps. "
               "Rescan looks for a controller just plugged in or switched on."),
            tr("Set Up…"),
            tr("Check the patched controller's own settings, and set them: Align Lamps, Undo "
               "Align, or its mode sent again.") } },
        { QStringLiteral("web"),
          { tr("Companion and Stream Deck"),
            tr("A Stream Deck through Bitfocus Companion, over this show's web access."),
            tr("Set Up…"),
            tr("Open Web access: Web Pages in Settings… turns it on. Then add the qlcconsole module in "
               "Companion.") } },
        { QStringLiteral("pads"),
          { tr("Game pads"),
            tr("Pad Run and the focus tools from a game controller."),
            tr("Set Up…"),
            tr("Go to the patch: patch the pad to a universe's input, then right-click it for its "
               "test and jobs.") } },
        { QStringLiteral("devices"),
          { tr("Other connected devices"),
            tr("A MIDI or USB controller that is plugged in but no universe's input has. Nothing "
               "hears it until it is patched."),
            tr("Set Up…"),
            tr("Go to the patch: patch the device to a universe's input, with its profile.") } },
        { QStringLiteral("collisions"),
          { tr("Who has it now"),
            tr("A control that two of the above listen to does two jobs at once. One job per control: "
               "each line says where to fix it."),
            QString(), QString() } },
        { QStringLiteral("places"),
          { tr("Triggers by place"),
            tr("A control can fire one thing in a cue and another everywhere else: the narrowest "
               "live place has it. Each control with a trigger at a place, and which one has it now."),
            QString(), QString() } },
    };

    /* One tab each (2026-12-02): the board's Map first, then the Board
       Options and the Triggers and Jobs rows. The selected tab is
       remembered. The boards, this computer's desk and its hazard keys are
       Control ▸ Control Surfaces… (board Q417 A). */
    QVBoxLayout *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    if (m_layout != Window)
    {
        QHBoxLayout *head = new QHBoxLayout();
        QLabel *purpose = new QLabel(m_layout == Pointer
            ? tr("What a board does -- its layout, what each control does, its triggers and jobs, "
                 "its options -- is set up in Control ▸ Control Surfaces…. This page keeps the devices: "
                 "which ones are plugged in and not set up.")
            : tr("What each control of a control surface does: its jobs (GO, Back, GM…), "
                 "lamps and map. Set up in Control ▸ Control Surfaces…: the boards, this "
                 "computer's desk and its hazard keys."), this);
        purpose->setObjectName(QStringLiteral("surfacesPurpose"));
        purpose->setWordWrap(true);
        m_pointer = purpose;
        head->addWidget(purpose, 1);
        QPushButton *deskWindow = new QPushButton(tr("Control Surfaces…"), this);
        deskWindow->setObjectName(QStringLiteral("surfacesControlSurfaces"));
        deskWindow->setToolTip(tr("Control ▸ Control Surfaces…: the boards this computer has found and what each "
                                  "does (layout, controls, triggers, options), its desk (GO, Back, STOP, "
                                  "Grand Master) and the Hazard buttons, in a window of its own."));
        connect(deskWindow, &QPushButton::clicked, this, [this]() { openControlSurfaces(); });
        // Read at Student, set up at Standard (CONTROL_SCOPES §3).
        ShowLevel::instance()->bind(deskWindow, QStringLiteral("surfaces.setup"));
        head->addWidget(deskWindow, 0, Qt::AlignTop);
        outer->addLayout(head);
    }
    m_featureOff = new QLabel(tr("Control surfaces are off for this show: triggers and the encoder "
                                 "bank are put away. Turn them on in View ▸ Workspace ▸ "
                                 "Custom…. The emergency stop is always here."), this);
    m_featureOff->setObjectName(QStringLiteral("surfacesFeatureOff"));
    m_featureOff->setWordWrap(true);
    m_featureOff->setStyleSheet(QStringLiteral("color: gray;"));
    outer->addWidget(m_featureOff);

    if (m_layout == Window && host != nullptr)
        m_tabs = host;
    else
    {
        m_tabs = new QTabWidget(this);
        m_tabs->setObjectName(QStringLiteral("surfacesTabs"));
        // Pointer keeps the pages (the rows read the show) but shows none of them.
        if (m_layout == Pointer)
            m_tabs->hide();
        else
            outer->addWidget(m_tabs);
    }
    auto page = [this](const QString &name, const QString &title) {
        QWidget *w = new QWidget(m_tabs);
        w->setObjectName(name);
        m_tabs->addTab(w, title);
        return w;
    };
    // Map: each patched board drawn (Q311; surfacemap.h), and the press-any line.
    // Window hands it to a board's Keys tab; Pointer has no map.
    if (m_layout != Pointer)
    {
        QWidget *mapPage = m_layout == Window ? new QWidget(this) : page(QStringLiteral("surfacesMapPage"), tr("Map"));
        mapPage->setObjectName(QStringLiteral("surfacesMapPage"));
        m_mapPage = mapPage;
        QVBoxLayout *mapLay = new QVBoxLayout(mapPage);
        mapLay->setContentsMargins(0, 6, 0, 0);
        m_maps = new SurfaceMaps(m_doc, mapPage);
        mapLay->addWidget(m_maps);
        /* Press or move any control (phase A): the line names who has it, so a
           control is found by pressing it, not by reading the rows. */
        m_pressAny = new QLabel(mapPage);
        m_pressAny->setObjectName(QStringLiteral("surfacesPressAny"));
        m_pressAny->setWordWrap(true);
        m_pressAny->setTextInteractionFlags(Qt::TextSelectableByMouse);
        m_pressAny->setText(pressAnyIdleText());
        mapLay->addWidget(m_pressAny);
        mapLay->addStretch(1);
        connect(m_doc->inputOutputMap(), &InputOutputMap::inputValueChanged, this,
                [this](quint32 universe, quint32 channel, uchar) { pressedAny(universe, channel); });
    }

    /* This computer's desk and hazard keys are in Control ▸ Control Surfaces…;
       the map's Learn… opens it on the tab that has the control. */
    if (m_maps != nullptr)
    {
        connect(m_maps, &SurfaceMaps::deskLearnRequested, this, [this](int role) {
            const DeskRecord::Role r = DeskRecord::Role(role);
            const bool hazard = DeskRecord::isHazardRole(r);
            ControlSurfacesWindow *w = ControlSurfacesWindow::open(
                m_doc, this, hazard ? ControlSurfacesWindow::HazardsTab : ControlSurfacesWindow::DeskRolesTab);
            DeskSetupPanel *p = hazard ? w->hazardsPanel() : w->rolesPanel();
            if (QPushButton *learn = p->learnButton(r))
                learn->click();
        });
        connect(m_maps, &SurfaceMaps::controllerSetupRequested, this, [this]() { emit setUpRequested(QStringLiteral("setup")); });
        connect(m_maps, &SurfaceMaps::lampTestRequested, this, [this](quint32 universe) {
            InputPatch *ip = m_doc->inputOutputMap()->inputPatch(universe);
            if (ip != nullptr && ip->profileName() == QLatin1String("PMJ Black 1"))
            {
                openPmjLampLog();
                return;
            }
            BoardLogDialog *dlg = new BoardLogDialog(m_doc, universe, this);
            dlg->setAttribute(Qt::WA_DeleteOnClose);
            dlg->show();
            dlg->startLampTest();
        });
        connect(m_maps, &SurfaceMaps::boardLogRequested, this, [this](quint32 universe) {
            BoardLogDialog *dlg = new BoardLogDialog(m_doc, universe, this);
            dlg->setAttribute(Qt::WA_DeleteOnClose);
            dlg->show();
        });
    }

    QMap<QString, QGridLayout *> gridOf;
    QMap<QGridLayout *, int> rowOf;
    QWidget *optionsPage = page(QStringLiteral("surfacesOptionsPage"), tr("Board Options"));
    QWidget *jobsPage = page(QStringLiteral("surfacesJobsPage"), tr("Triggers and Jobs"));
    QGridLayout *optionsGrid = new QGridLayout(optionsPage);
    QGridLayout *jobsGrid = new QGridLayout(jobsPage);
    for (QGridLayout *g : { optionsGrid, jobsGrid })
    {
        g->setContentsMargins(0, 6, 0, 0);
        g->setColumnStretch(1, 1);
    }
    /* Pointer (Connections): the two device rows stay in sight, under the line
       that points at the window; every other row waits, hidden, in its page. */
    QGridLayout *deviceGrid = nullptr;
    if (m_layout == Pointer)
        outer->addStretch(1);       // the device rows are Board Options' (one place each); Connections lists the devices itself
    for (const char *k : { "pmj", "feedback", "setup", "pads", "devices" })
        gridOf.insert(QString::fromLatin1(k), (deviceGrid != nullptr && (QLatin1String(k) == QLatin1String("pads")
                                                || QLatin1String(k) == QLatin1String("devices"))) ? deviceGrid : optionsGrid);
    for (const char *k : { "map", "estop", "encoder", "vc", "masters", "gm", "web", "collisions", "places" })
        gridOf.insert(QString::fromLatin1(k), jobsGrid);

    for (const Row &row : kRows)
    {
        const QString key = QString::fromLatin1(row.key);
        QGridLayout *grid = gridOf.value(key);
        int &r = rowOf[grid];
        const Text &t = text.value(key);
        QLabel *what = new QLabel(QStringLiteral("<b>%1</b><br>%2").arg(t.name.toHtmlEscaped(), t.what.toHtmlEscaped()), this);
        what->setObjectName(QString::fromLatin1(row.object) + QStringLiteral("What"));
        what->setWordWrap(true);
        what->setTextFormat(Qt::RichText);
        QLabel *status = new QLabel(this);
        status->setObjectName(QString::fromLatin1(row.object) + QStringLiteral("Status"));
        status->setWordWrap(true);
        grid->addWidget(what, r, 0);
        m_status.insert(key, status);
        m_what.insert(key, what);
        // Who has it now is read only: each line says where its fix is.
        if (t.button.isEmpty())
        {
            grid->addWidget(status, r, 1, 1, 2);
            ++r;
            continue;
        }
        QPushButton *btn = new QPushButton(t.button, this);
        btn->setObjectName(QString::fromLatin1(row.object) + QStringLiteral("SetUp"));
        btn->setToolTip(t.tip);
        btn->setAccessibleName(tr("Set up %1").arg(t.name));
        if (key == QLatin1String("feedback"))
            connect(btn, &QPushButton::clicked, this, [this]() { patchFeedbackFor(noFeedbackUniverses()); });
        else
            connect(btn, &QPushButton::clicked, this, [this, key]() { emit setUpRequested(key); });
        grid->addWidget(status, r, 1);
        if (key == QLatin1String("pmj"))
        {
            /* What the app sent the board, byte for byte, and a lamp test:
               the truth at the next rig test (2026-11-25). */
            QWidget *box = new QWidget(this);
            QVBoxLayout *v = new QVBoxLayout(box);
            v->setContentsMargins(0, 0, 0, 0);
            v->addWidget(btn);
            QPushButton *log = new QPushButton(tr("Lamp Log…"), box);
            log->setObjectName(QStringLiteral("surfacePmjLampLog"));
            log->setToolTip(tr("The last lamps sent to the PMJ, and a lamp test for one button."));
            connect(log, &QPushButton::clicked, this, &ControlSurfacesPanel::openPmjLampLog);
            v->addWidget(log);
            m_pmjLampLog = log;
            m_pmjFeedback = new QPushButton(tr("Patch Feedback"), box);
            m_pmjFeedback->setObjectName(QStringLiteral("surfacePmjFeedback"));
            m_pmjFeedback->setToolTip(tr("Send the PMJ's lamps back to its own output. With no single "
                                         "match, opens Connections to pick one."));
            m_pmjFeedback->hide();
            ShowLevel::instance()->bind(m_pmjFeedback, QStringLiteral("surfaces.setup"));
            connect(m_pmjFeedback, &QPushButton::clicked, this, &ControlSurfacesPanel::patchPmjFeedback);
            v->addWidget(m_pmjFeedback);
            grid->addWidget(box, r, 2, Qt::AlignTop);
            m_beside.insert(key, box);
        }
        else if (key == QLatin1String("setup"))
        {
            /* Rescan, beside it: a controller switched on or plugged in is
               looked for now, and a rescan that finds none says why the
               computer may not see it (its power, its cable). */
            QWidget *both = new QWidget(this);
            QVBoxLayout *col = new QVBoxLayout(both);
            col->setContentsMargins(0, 0, 0, 0);
            col->addWidget(btn);
            m_rescan = new QPushButton(tr("Rescan"), both);
            m_rescan->setObjectName(QStringLiteral("surfaceRescan"));
            m_rescan->setToolTip(tr("Ask every MIDI and USB interface for its devices now."));
            col->addWidget(m_rescan);
            connect(m_rescan, &QPushButton::clicked, this, &ControlSurfacesPanel::rescan);
            grid->addWidget(both, r, 2, Qt::AlignTop);
            m_beside.insert(key, both);
        }
        else
            grid->addWidget(btn, r, 2, Qt::AlignTop);
        m_buttons.insert(key, btn);
        /* The rows are read at Student; each Set Up… is greyed, saying its
           level (CONTROL_SCOPES §3, WORKSPACE_LEVELS.md §2). Rescan and the
           Lamp Log stay: they look, and change nothing in the show. */
        ShowLevel::instance()->bind(btn, QStringLiteral("surfaces.setup"));
        ++r;
    }
    /* The Board Log also goes to a file a run (BoardLogWriter), so a bug
       report need not be copied out of the window. */
    QCheckBox *keepLogs = new QCheckBox(tr("Keep board logs on disk"), optionsPage);
    keepLogs->setObjectName(QStringLiteral("surfacesKeepBoardLogs"));
    keepLogs->setToolTip(tr("Write each board's Board Log to a file, one for each run, so it can be read "
                            "without the window (Board Log ▸ Show in Finder / Open Folder). The newest 20 "
                            "files of a board are kept."));
    keepLogs->setChecked(QSettings().value(SurfaceBoardLog::keepOnDiskSetting(), true).toBool());
    connect(keepLogs, &QCheckBox::toggled, this, [this](bool on) {
        QSettings().setValue(SurfaceBoardLog::keepOnDiskSetting(), on);
        if (SurfaceSetup *ss = m_doc->surfaceSetup())
            ss->boardLog()->setKeepOnDisk(on);
    });
    optionsGrid->addWidget(keepLogs, rowOf[optionsGrid]++, 0, 1, 3);
    optionsGrid->setRowStretch(rowOf[optionsGrid], 1);
    jobsGrid->setRowStretch(rowOf[jobsGrid], 1);
    if (m_layout == Full)
    {
        // By the page's name, not its place: the desk's and the hazards' tabs moved to Control ▸ Control Surfaces….
        showTab(QSettings().value(QStringLiteral("controlSurfaces/tabName")).toString());
        connect(m_tabs, &QTabWidget::currentChanged, this, [this](int index) {
            QSettings().setValue(QStringLiteral("controlSurfaces/tabName"), m_tabs->widget(index)->objectName());
        });
    }

    ControlMap *cm = m_doc->controlMap();
    connect(cm, &ControlMap::bindingsChanged, this, &ControlSurfacesPanel::refresh);
    connect(cm, &ControlMap::stopStateChanged, this, &ControlSurfacesPanel::refresh);
    /* Who has a control now follows the GO, the mode and the selection
       (Q296): only that row, and only while it is shown (a light pass comes
       with every GO and function start; showEvent() reads everything). */
    connect(cm, &ControlMap::lampsChanged, this, [this]() {
        if (isVisible())
            refreshPlaces();
    });
    connect(ShowFeatures::instance(), &ShowFeatures::changed, this, &ControlSurfacesPanel::refresh);
    // The desk's roles are owners: Who has it now follows them.
    connect(m_doc->deskRecord(), &DeskRecord::changed, this, &ControlSurfacesPanel::refresh);
    InputOutputMap *iom = m_doc->inputOutputMap();
    connect(iom, &InputOutputMap::inputPatchChanged, this, &ControlSurfacesPanel::refresh);
    connect(iom, &InputOutputMap::profileChanged, this, &ControlSurfacesPanel::refresh);
    connect(iom, &InputOutputMap::universeAdded, this, &ControlSurfacesPanel::refresh);
    connect(iom, &InputOutputMap::universeRemoved, this, &ControlSurfacesPanel::refresh);
    // A device plugged in or pulled out: what is connected and set up changed.
    connect(iom, &InputOutputMap::pluginConfigurationChanged, this, &ControlSurfacesPanel::refresh);
    connect(iom, &InputOutputMap::inputDeviceConnected, this, &ControlSurfacesPanel::refresh);
    connect(iom, &InputOutputMap::inputDeviceDisconnected, this, &ControlSurfacesPanel::refresh);
    connect(iom, &InputOutputMap::offlinePatchesChanged, this, &ControlSurfacesPanel::refresh);
    connect(iom, &InputOutputMap::inputSlotChanged, this, &ControlSurfacesPanel::refresh);
    /* The PMJ line says whether a feedback line is patched, and a device
       used as an output or feedback is not listed as one waiting to be set
       up: follow each universe's output and feedback patches. */
    auto watch = [this](Universe *u) {
        if (u == nullptr)
            return;
        connect(u, &Universe::hasFeedbackChanged, this, &ControlSurfacesPanel::refresh,
                Qt::UniqueConnection);
        connect(u, &Universe::outputPatchChanged, this, &ControlSurfacesPanel::refresh,
                Qt::UniqueConnection);
        connect(u, &Universe::outputPatchesCountChanged, this, &ControlSurfacesPanel::refresh,
                Qt::UniqueConnection);
    };
    for (quint32 u = 0; u < iom->universesCount(); ++u)
        watch(iom->universe(u));
    connect(iom, &InputOutputMap::universeAdded, this, [iom, watch](quint32 id) { watch(iom->universe(id)); });
    connect(m_doc->speedMasters(), &SpeedMasters::changed, this, &ControlSurfacesPanel::refresh);
    connect(cm->encoderBank(), &EncoderBank::deviceChanged, this, &ControlSurfacesPanel::refresh);
    connect(m_doc->webAccess(), &ShowWebAccess::settingsChanged, this, &ControlSurfacesPanel::refresh);
    connect(m_doc->webAccess(), &ShowWebAccess::statusChanged, this, &ControlSurfacesPanel::refresh);
    if (m_doc->surfaceSetup() != nullptr)
        connect(m_doc->surfaceSetup(), &SurfaceSetup::changed, this, &ControlSurfacesPanel::refresh);
    // A device found: what the last rescan said is old news.
    connect(iom, &InputOutputMap::inputDeviceConnected, this, [this]() { m_rescanNote.clear(); });
    if (m_layout == Pointer)
        setBoard(UINT_MAX);
    refresh();
}

void ControlSurfacesPanel::openControlSurfaces(int tab)
{
    ControlSurfacesWindow::open(m_doc, this, tab);
}

void ControlSurfacesPanel::setBoard(quint32 universe)
{
    m_board = universe;
    if (m_layout != Pointer || m_pointer == nullptr)
        return;
    QString name;
    if (universe != UINT_MAX)
        for (const ControlSurfaceBoards::Board &b : ControlSurfaceBoards::boardsOf(m_doc))
            if (b.universe == universe)
            {
                name = b.name;
                break;
            }
    m_pointer->setText(name.isEmpty()
        ? tr("Set up what a board does in Control ▸ Control Surfaces…: its layout, what each control does, "
             "its triggers and jobs, its options. This page keeps the devices: which ones are plugged in "
             "and not set up.")
        : tr("Set up what %1 does in Control ▸ Control Surfaces…: its layout, what each control does, "
             "its triggers and jobs, its options. This page keeps its device and the universe it is "
             "patched to.").arg(name));
}

void ControlSurfacesPanel::hideRow(const QString &key)
{
    if (!m_hiddenRows.contains(key))
        m_hiddenRows << key;
    for (QWidget *w : { static_cast<QWidget *>(m_what.value(key)), static_cast<QWidget *>(m_status.value(key)),
                        static_cast<QWidget *>(m_buttons.value(key)), m_beside.value(key) })
        if (w != nullptr)
            w->hide();
}

void ControlSurfacesPanel::showTab(const QString &name)
{
    for (int i = 0; i < m_tabs->count(); ++i)
        if (m_tabs->widget(i)->objectName() == name)
            m_tabs->setCurrentIndex(i);
}

void ControlSurfacesPanel::rescan()
{
    m_rescanNote = SurfaceSetup::rescanControllers(m_doc);
    refresh();
}

QString ControlSurfacesPanel::setupText() const
{
    QStringList lines;
    SurfaceSetup *setup = m_doc->surfaceSetup();
    if (setup != nullptr)
        for (quint32 u : setup->universes())
            lines << tr("%1: %2").arg(setup->title(u), setup->lastCheck(u).text);
    if (lines.isEmpty())
        lines << tr("All patched controllers are set up · Rescan to look for a new one");
    // A copy of a board's profile in the user's folder that is older than the built-in one.
    lines << m_doc->inputOutputMap()->shadowedProfileNotes(true);
    if (!m_rescanNote.isEmpty())
        lines << m_rescanNote;
    return lines.join(QStringLiteral("\n"));
}

QString ControlSurfacesPanel::pressAnyIdleText()
{
    return tr("Press or move any control on a connected device: this line names who has it.");
}

QString ControlSurfacesPanel::pressAnyText() const
{
    return m_pressAny != nullptr ? m_pressAny->text() : QString();
}

void ControlSurfacesPanel::pressedAny(quint32 universe, quint32 channel)
{
    // Only while it is shown; a fader's run of values is one control, said once.
    if (!isVisible() || (m_pressedKey == ((quint64(universe) << 32) | channel)))
        return;
    m_pressedKey = (quint64(universe) << 32) | channel;
    if (m_pressAny == nullptr)
        return;
    const QList<ControlOwners::Job> owners = ControlOwners::jobsFor(m_doc, universe, channel);
    const QString control = ControlOwners::controlName(m_doc, universe, channel);
    m_pressAny->setText(owners.isEmpty()
        ? tr("%1: free, nothing has it. Right-click a cue list, cue or hit ▸ Assign to Control… to "
             "give it a job.").arg(control)
        : tr("%1: %2.").arg(control, ControlOwners::jobsText(owners)));
}

QStringList ControlSurfacesPanel::keys()
{
    QStringList k;
    for (const Row &row : kRows)
        k << QString::fromLatin1(row.key);
    return k;
}

QString ControlSurfacesPanel::status(const QString &key) const
{
    return m_status.contains(key) ? m_status.value(key)->text() : QString();
}

bool ControlSurfacesPanel::statusWarns(const QString &key) const
{
    return m_status.contains(key) && m_status.value(key)->property("warns").toBool();
}

QString ControlSurfacesPanel::summary() const
{
    QString text = triggersText() + QStringLiteral(" · ") + stopText();
    const int n = ControlOwners::collisions(m_doc).count();
    if (n > 0)
        text += QStringLiteral(" · ") + (n == 1 ? tr("1 control with two jobs")
                                                : tr("%1 controls with two jobs").arg(n));
    return text;
}

QString ControlSurfacesPanel::placesText() const
{
    ControlMap *cm = m_doc->controlMap();
    // Each control with a trigger at a place, or with more than one trigger.
    QList<QPair<quint32, quint32>> controls;
    for (const ControlMap::Binding &b : cm->bindings())
    {
        if (b.target.type == ControlMap::EmergencyStopTarget)
            continue;
        const QPair<quint32, quint32> c(b.universe, b.channel);
        if (controls.contains(c))
            continue;
        const QList<ControlMap::Binding> on = cm->bindingsOn(b.universe, b.channel);
        bool placed = on.count() > 1;
        for (const ControlMap::Binding &o : on)
            placed |= o.place.scope != ControlMap::Everywhere;
        if (placed)
            controls << c;
    }
    QStringList lines;
    for (const QPair<quint32, quint32> &c : std::as_const(controls))
    {
        const QString line = tr("%1: %2.").arg(cm->controlName(c.first, c.second),
                                               cm->placesText(cm->bindingsOn(c.first, c.second)));
        const ControlMap::Binding *now = cm->bindingOn(c.first, c.second);
        lines << (now != nullptr ? tr("%1 Now: %2 (%3).").arg(line, cm->targetName(now->target),
                                                              cm->placeName(now->place))
                                 : tr("%1 Now: nothing (no place of it is live).").arg(line));
    }
    // A trigger whose place was deleted (widened) or is from a newer version: said.
    lines << cm->placeNotes();
    return lines.join(QStringLiteral("\n"));
}

void ControlSurfacesPanel::refreshPlaces()
{
    // Triggers by place: there only while a trigger has a place (or a control has two).
    const QString places = ShowFeatures::isOn(ShowFeatures::ControlSurfaces) ? placesText() : QString();
    m_status["places"]->setText(places);
    m_status["places"]->setVisible(!places.isEmpty());
    m_what["places"]->setVisible(!places.isEmpty());
}

QString ControlSurfacesPanel::collisionsText() const
{
    const QList<ControlOwners::Collision> all = ControlOwners::collisions(m_doc);
    if (all.isEmpty())
        return tr("Every control has one job");
    QStringList lines;
    for (const ControlOwners::Collision &c : all)
        lines << ControlOwners::collisionText(m_doc, c);
    return lines.join(QStringLiteral("\n"));
}

void ControlSurfacesPanel::showEvent(QShowEvent *event)
{
    // A Virtual Console input says nothing when it changes: read it again.
    refresh();
    QWidget::showEvent(event);
}

QString ControlSurfacesPanel::triggersText() const
{
    ControlMap *cm = m_doc->controlMap();
    const int n = cm->count() - (cm->binding(ControlMap::emergencyStop()) != nullptr ? 1 : 0);
    if (n <= 0)
        return tr("No triggers learned");
    return n == 1 ? tr("1 trigger learned") : tr("%1 triggers learned").arg(n);
}

QString ControlSurfacesPanel::stopText() const
{
    ControlMap *cm = m_doc->controlMap();
    const ControlMap::Binding *stop = cm->binding(ControlMap::emergencyStop());
    if (stop == nullptr)
        return tr("Emergency stop: not learned");
    const QString problem = cm->stopProblem();
    const QString on = cm->controlName(stop->universe, stop->channel);
    if (!problem.isEmpty())
        return tr("Emergency stop: %1 %2, learn it again on a button").arg(on, problem);
    // Its device gone (phase R): said here, not found out by pressing it.
    const QString missing = cm->stopDeviceMissing();
    if (!missing.isEmpty())
        return tr("Emergency stop: %1 — %2, so it stops nothing until it is back").arg(on, missing);
    return tr("Emergency stop: %1").arg(on);
}

QString ControlSurfacesPanel::encoderText() const
{
    return m_doc->controlMap()->encoderBank()->isEnabled() ? tr("Encoder bank: on")
                                                           : tr("Encoder bank: not set up");
}

QString ControlSurfacesPanel::vcText() const
{
    VirtualConsole *vc = VirtualConsole::instance();
    if (vc == nullptr || vc->contents() == nullptr)
        return tr("No widget has an input");
    int n = 0;
    const QList<VCWidget *> widgets = vc->contents()->findChildren<VCWidget *>();
    for (VCWidget *w : widgets)
    {
        const QSharedPointer<QLCInputSource> src = w->inputSource(0);
        if (!src.isNull() && src->isValid())
            ++n;
    }
    if (n == 0)
        return tr("No widget has an input");
    return n == 1 ? tr("1 widget has an input") : tr("%1 widgets have an input").arg(n);
}

QString ControlSurfacesPanel::mastersText() const
{
    SpeedMasters *sm = m_doc->speedMasters();
    int n = 0;
    for (int i = 0; i < SpeedMasters::MaxCount; ++i)
        for (int c = 0; c < SpeedMasters::ControlCount; ++c)
            n += sm->input(i, SpeedMasters::Control(c), nullptr, nullptr) ? 1 : 0;
    return n == 0 ? tr("Speed masters: no input") : tr("Speed masters: %1 inputs").arg(n);
}

QString ControlSurfacesPanel::grandMasterText() const
{
    VirtualConsole *vc = VirtualConsole::instance();
    const bool gm = vc != nullptr
            && vc->properties().grandMasterInputUniverse() != InputOutputMap::invalidUniverse();
    return gm ? tr("Grand Master: input set") : tr("Grand Master: no input");
}

quint32 ControlSurfacesPanel::pmjNoFeedbackUniverse() const
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    for (quint32 u : noFeedbackUniverses())
    {
        InputPatch *ip = iom->inputPatch(u);
        if (ip != nullptr && ip->profileName().compare(PMJOverlay::deviceId, Qt::CaseInsensitive) == 0)
            return u;
    }
    return UINT_MAX;
}

QList<quint32> ControlSurfacesPanel::noFeedbackUniverses() const
{
    /* Every universe with a hardware board on its input (a profile says it
       is a surface), on a plugin that can send feedback, and no feedback. */
    QList<quint32> out;
    InputOutputMap *iom = m_doc->inputOutputMap();
    for (quint32 u = 0; u < iom->universesCount(); ++u)
    {
        InputPatch *ip = iom->inputPatch(u);
        if (ip == nullptr || ip->plugin() == nullptr || ip->profile() == nullptr
            || !ip->plugin()->linesAreHardware()
            || (ip->plugin()->capabilities() & QLCIOPlugin::Feedback) == 0
            || iom->feedbackPatch(u) != nullptr)
            continue;
        out << u;
    }
    return out;
}

void ControlSurfacesPanel::patchFeedbackFor(const QList<quint32> &universes)
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    quint32 unpaired = UINT_MAX;
    for (quint32 u : universes)
    {
        if (iom->pairFeedback(u).isEmpty())
        {
            if (unpaired == UINT_MAX)
                unpaired = u;
        }
        else
            m_doc->setModified();
    }
    refresh();
    // No single match: Connections, on that board's input.
    if (unpaired != UINT_MAX)
        emit patchFeedbackRequested(unpaired);
}

void ControlSurfacesPanel::patchPmjFeedback()
{
    const quint32 u = pmjNoFeedbackUniverse();
    if (u != UINT_MAX)
        patchFeedbackFor(QList<quint32>() << u);
}

QString ControlSurfacesPanel::pmjText() const
{
    /* The overlay hears only a universe whose input has exactly the PMJ
       Black 1 profile (PMJOverlay::isPmjUniverse()): another profile with
       "PMJ" in its name is not the board, and is not said to be. */
    InputOutputMap *iom = m_doc->inputOutputMap();
    for (quint32 u = 0; u < iom->universesCount(); ++u)
    {
        InputPatch *ip = iom->inputPatch(u);
        if (ip == nullptr || ip->profileName().compare(PMJOverlay::deviceId, Qt::CaseInsensitive) != 0)
            continue;
        if (iom->feedbackPatch(u) == nullptr)
            return tr("Patched on universe %1, no feedback line: its lamps stay dark until its "
                      "output is patched as feedback").arg(u + 1);
        /* What each lamp means, where the board is set up (his 4612 test:
           a lit Effects and a lit 10-Load with nothing saying why). The
           help's "What the lamps mean" table says the same. */
        return tr("Patched on universe %1, with its feedback line").arg(u + 1) + QStringLiteral("\n")
               + pmjLampsText();
    }
    return tr("Not patched (no input has the PMJ Black 1 profile)");
}

QString ControlSurfacesPanel::pmjLampsText()
{
    // Board Q327 (2026-11-25): lit = a press does something now, blinking =
    // what is in use now, dim = nothing to do. The help says the same.
    return tr("Its lamps: lit = a press does something now (Go lit = a cue to GO, Back lit = the list is "
              "running, a mode button = a page to switch to, a 1-10 or Load button = a fixture of the scene "
              "open in Build). Blinking = what is in use now: the page in use (Effects, Groups, Looks, "
              "Macros, Fix Cont), a selected strip, a running hit, Blackout or Blind on. Dim = nothing to "
              "do now. A lamp that stays dark, or lights under another button, means the board's LEDs "
              "don't listen on its buttons' notes: run qlc-midi opendeck align (qlcplus-midi-profiler) on "
              "the board, then check with Lamp Log….");
}

void ControlSurfacesPanel::openPmjLampLog()
{
    PMJOverlay *overlay = nullptr;
    for (QWidget *w : QApplication::topLevelWidgets())
        if ((overlay = w->findChild<PMJOverlay *>()) != nullptr)
            break;
    PmjLampLogDialog *dlg = new PmjLampLogDialog(overlay, this);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->show();
}

QString ControlSurfacesPanel::webText() const
{
    const ShowWebAccess *web = m_doc->webAccess();
    switch (web->state())
    {
        case ShowWebAccess::Running:
        case ShowWebAccess::CommandLine:
            return tr("Web access on (port %1)").arg(web->port());
        case ShowWebAccess::Failed:
            return tr("Web access could not start (port %1)").arg(web->port());
        default:
            return web->isEnabled() ? tr("Web access starting (port %1)").arg(web->port())
                                    : tr("Companion: web access off");
    }
}

namespace
{
/** Whether line @p line of @p plugin is a game controller. */
bool isPad(QLCIOPlugin *plugin, quint32 line)
{
    return !plugin->inputDeviceKind(line).isEmpty()
        || !InputOutputMap::channelRoles(plugin, line).isEmpty();
}

/** Whether input line @p name of @p plugin is the input side of a DMX
    interface (an Enttec DMX USB Pro, a Peperoni, a uDMX, an FX5 on HID):
    an output dongle, not a control surface. */
bool isDmxInterface(QLCIOPlugin *plugin, const QString &name)
{
    const QString p = plugin->name();
    if (p == QLatin1String("DMX USB") || p == QLatin1String("Peperoni") || p == QLatin1String("uDMX"))
        return true;
    // HID: a joystick or pad is input only; a line that is also an output is a DMX interface.
    return p == QLatin1String("HID") && plugin->outputs().contains(name);
}

/** A software MIDI port, not a controller: the ALSA "Midi Through" loopback
    (every Linux box and the Pi), macOS IAC Driver buses, PipeWire and JACK
    bridges, and the RtMidi / loopMIDI virtual ports on Windows. One list. */
bool isVirtualPort(const QString &name)
{
    static const QStringList kVirtual = {
        QStringLiteral("Midi Through"), QStringLiteral("IAC Driver"),
        QStringLiteral("PipeWire"), QStringLiteral("JACK"),
        QStringLiteral("RtMidi"), QStringLiteral("loopMIDI"),
        QStringLiteral("RTP Session"), QStringLiteral("Network Session"),
    };
    for (const QString &v : kVirtual)
        if (name.contains(v, Qt::CaseInsensitive))
            return true;
    return false;
}

/** A network (RTP) MIDI session, a virtual port that can still be a surface. */
bool isNetworkSession(const QString &name)
{
    return name.contains(QLatin1String("RTP Session"), Qt::CaseInsensitive)
           || name.contains(QLatin1String("Network Session"), Qt::CaseInsensitive);
}

/** Whether a line named @p name of @p plugin is patched as some universe's
    output or feedback: a device in use (a MIDI box that only gets feedback). */
bool usedAsOutput(InputOutputMap *iom, QLCIOPlugin *plugin, const QString &name)
{
    for (quint32 u = 0; u < iom->universesCount(); ++u)
    {
        for (int i = 0; i < iom->outputPatchesCount(u); ++i)
        {
            const OutputPatch *op = iom->outputPatch(u, i);
            if (op != nullptr && op->plugin() == plugin && op->outputName() == name)
                return true;
        }
        const OutputPatch *fb = iom->feedbackPatch(u);
        if (fb != nullptr && fb->plugin() == plugin && fb->outputName() == name)
            return true;
    }
    return false;
}
}

QList<ControlSurfacesPanel::FreeDevice> ControlSurfacesPanel::freeDevices(Doc *doc, bool withNetwork)
{
    /* Every hardware input line plugged in now that no universe's input
       has (InputOutputMap::hasFreeInputDevice(): by device, so one of two
       pads of one name is told apart), once per free device. Not another
       port of a known board ("APC64 Notes (APC64)": not used), nor one a
       person said is not a control surface. */
    QList<FreeDevice> out;
    InputOutputMap *iom = doc->inputOutputMap();
    if (doc->ioPluginCache() == nullptr)
        return out;
    for (QLCIOPlugin *plugin : doc->ioPluginCache()->plugins())
    {
        if (plugin == nullptr || !plugin->linesAreHardware()
            || (plugin->capabilities() & QLCIOPlugin::Input) == 0)
            continue;
        const QStringList lines = plugin->inputs();
        QHash<QString, int> seen;
        for (int l = 0; l < lines.size(); ++l)
        {
            const QString &name = lines.at(l);
            const bool network = withNetwork && isNetworkSession(name);
            if (name.isEmpty() || (isVirtualPort(name) && !network))
                continue;
            // A DMX interface's input, or a device used as an output or
            // feedback line, is not a control surface waiting to be set up.
            const bool pad = isPad(plugin, quint32(l));
            if (!pad && (isDmxInterface(plugin, name) || usedAsOutput(iom, plugin, name)))
                continue;
            if (!pad && (InputOutputMap::isNotSurface(name) || !iom->profileOfOtherPort(name).isEmpty()))
                continue;
            // The n-th line of a name is free when n of that name are.
            int taken = 0;
            for (quint32 u = 0; u < iom->universesCount(); ++u)
            {
                InputPatch *ip = iom->inputPatch(u);
                if (ip != nullptr && ip->plugin() == plugin && ip->inputName() == name)
                    ++taken;
            }
            const int nth = seen.value(name) + 1;
            seen.insert(name, nth);
            if (nth > taken && iom->hasFreeInputDevice(plugin, name))
            {
                FreeDevice d;
                d.plugin = plugin;
                d.name = name;
                d.pad = pad;
                d.network = network;
                d.profile = iom->profileForDevice(name);
                d.maybe = d.profile.isEmpty() ? iom->profileToAskFor(name) : QString();
                out << d;
            }
        }
    }
    return out;
}

QList<QPair<QString, bool>> ControlSurfacesPanel::unpatchedDevices() const
{
    QList<QPair<QString, bool>> out;
    for (const FreeDevice &d : freeDevices(m_doc))
        out << qMakePair(d.name, d.pad);
    return out;
}

QString ControlSurfacesPanel::padsText() const
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    int n = 0;
    for (quint32 u = 0; u < iom->universesCount(); ++u)
    {
        InputPatch *ip = iom->inputPatch(u);
        if (ip != nullptr && ip->plugin() != nullptr && isPad(ip->plugin(), ip->input()))
            ++n;
    }
    QStringList lines;
    if (n > 0)
        lines << (n == 1 ? tr("1 pad connected and set up") : tr("%1 pads connected and set up").arg(n));
    // One plugged in that no universe has: connected, and said so.
    for (const QPair<QString, bool> &d : unpatchedDevices())
        if (d.second)
            lines << tr("%1: connected, not set up").arg(d.first);
    if (lines.isEmpty())
        return tr("No pad connected");
    return lines.join(QStringLiteral("\n"));
}

QString ControlSurfacesPanel::devicesText() const
{
    QStringList lines;
    for (const QPair<QString, bool> &d : unpatchedDevices())
        if (!d.second)
            lines << tr("%1: not set up").arg(d.first);
    if (lines.isEmpty())
        return tr("Every connected device is set up");
    return lines.join(QStringLiteral("\n"));
}

void ControlSurfacesPanel::refresh()
{
    if (m_detached)
        return;
    const bool on = ShowFeatures::isOn(ShowFeatures::ControlSurfaces);
    // Owners may have changed: the next press of the same control is read again.
    m_pressedKey = ~quint64(0);
    m_featureOff->setVisible(!on);
    const QString off = tr("Off for this show");
    m_status["map"]->setText(on ? triggersText() : off);
    m_status["estop"]->setText(stopText());
    {
        // A stop that stops nothing is an open warning: amber, as the footer
        // draws one, readable in every theme (UX-32, UX-37).
        ControlMap *cm = m_doc->controlMap();
        const bool warns = cm->binding(ControlMap::emergencyStop()) != nullptr
                && (!cm->stopProblem().isEmpty() || !cm->stopDeviceMissing().isEmpty());
        QLabel *estop = m_status["estop"];
        if (estop->property("warns").toBool() != warns)
        {
            estop->setProperty("warns", warns);
            estop->setStyleSheet(warns ? QStringLiteral("QLabel { color:#000000; background:#f5a623; "
                                                        "padding:1px 6px; border-radius:3px; }")
                                       : QString());
        }
    }
    m_status["encoder"]->setText(on ? encoderText() : off);
    m_status["vc"]->setText(vcText());
    m_status["masters"]->setText(mastersText());
    m_status["gm"]->setText(grandMasterText());
    m_status["pmj"]->setText(pmjText());
    {
        // The PMJ's row is there only with a PMJ (one not patched yet is in Other connected devices).
        bool pmj = false;
        InputOutputMap *iom = m_doc->inputOutputMap();
        for (quint32 u = 0; u < iom->universesCount(); ++u)
            pmj = pmj || (iom->inputPatch(u) != nullptr
                          && iom->inputPatch(u)->profileName().compare(PMJOverlay::deviceId, Qt::CaseInsensitive) == 0);
        m_status["pmj"]->setVisible(pmj);
        m_what["pmj"]->setVisible(pmj);
        m_buttons["pmj"]->parentWidget()->setVisible(pmj);
    }
    if (m_pmjFeedback != nullptr)
        m_pmjFeedback->setVisible(pmjNoFeedbackUniverse() != UINT_MAX);
    {
        QStringList lines;
        InputOutputMap *fiom = m_doc->inputOutputMap();
        for (quint32 u : noFeedbackUniverses())
            lines << tr("Universe %1: %2 has no feedback line, so its lamps stay dark")
                         .arg(u + 1).arg(fiom->inputPatch(u)->inputName());
        const bool any = !lines.isEmpty();
        m_status["feedback"]->setText(lines.join(QStringLiteral("\n")));
        m_status["feedback"]->setVisible(any);
        m_what["feedback"]->setVisible(any);
        m_buttons["feedback"]->setVisible(any);
    }
    m_status["setup"]->setText(setupText());
    m_status["web"]->setText(webText());
    m_status["pads"]->setText(padsText());
    m_status["devices"]->setText(devicesText());
    // Other connected devices is there only while one is waiting to be set up.
    bool waiting = false;
    for (const QPair<QString, bool> &d : unpatchedDevices())
        waiting = waiting || !d.second;
    m_status["devices"]->setVisible(waiting);
    m_what["devices"]->setVisible(waiting);
    m_buttons["devices"]->setVisible(waiting);
    m_status["collisions"]->setText(collisionsText());
    // Who has it now is there only while a control has two jobs.
    const bool clash = !ControlOwners::collisions(m_doc).isEmpty();
    m_status["collisions"]->setVisible(clash);
    m_what["collisions"]->setVisible(clash);
    refreshPlaces();
    // Triggers and the encoder bank are put away; the stop and the rest stay.
    m_buttons["map"]->setEnabled(on);
    m_buttons["encoder"]->setEnabled(on);
    // The lines above show and hide rows; the ones taken out stay out.
    const QStringList out = m_hiddenRows;
    for (const QString &key : out)
        hideRow(key);
    const QString now = summary();
    if (now != m_lastSummary)
    {
        m_lastSummary = now;
        emit summaryChanged();
    }
}
