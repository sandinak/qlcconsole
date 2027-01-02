/*

  Q Light Controller Plus
  app.cpp

  Copyright (c) Heikki Junnila,
                Christopher Staite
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

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractSlider>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QScopeGuard>
#include <QSizeGrip>
#include <QStatusBar>
#include <QStyleHints>
#include <QTranslator>
#include <QContextMenuEvent>
#include "operatelock.h"
#include "onview.h"
#include <QMenu>
#include <QActionGroup>
#include <QActionEvent>
#include <QToolButton>
#include <QTableWidget>
#include <QtWidgets>
#include <cstdio>
#include <unistd.h>
#include <QtCore>

#if defined(WIN32) || defined(Q_OS_WIN)
  #include <windows.h>
#else
  #include <unistd.h>
  #include <sys/stat.h>
#endif

#include "controlmap.h"
#include "blackoutkeyguard.h"
#include "messagelog.h"
#include "footerbar.h"
#include "tipchip.h"
#include "conversiontour.h"
#include "tips.h"
#include "encoderbank.h"
#include "controllearndialog.h"
#include "placementcheck.h"
#include "functionliveeditdialog.h"
#include "inputoutputmanager.h"
#include "deskchip.h"
#include "consolejobsoffer.h"
#include "crewcallswindow.h"
#include "surfacepages.h"
#include "surfacechips.h"
#include "controlsurfaceswindow.h"
#include "newboarddialog.h"
#include "surfacekeylabels.h"
#include "footericons.h"
#include "surfacesetup.h"
#include "surfaceboardlog.h"
#include "surfaceautopatch.h"
#include "surfacesetupdialog.h"
#include "boardlogdialog.h"
#include "pmjlamplogdialog.h"
#include "deskrecord.h"
#include "boardtransport.h"
#include "workbenchstack.h"
#include "editlivechip.h"
#include "surfacemap.h"
#include "functionselection.h"
#include "effectdesigner.h"
#include "itemicons.h"
#include "functionmanager.h"
#include "programmingmanager.h"
#include "workbenchcommand.h"
#include "commandclicks.h"
#include <QScreen>
#include "loadbreakdown.h"
#include "programmerstrip.h"
#include "showtreecontroller.h"
#include "unsavedchangesdialog.h"
#include "changejournal.h"
#include "cuerunner.h"
#include "cutlabel.h"
#include "showtreeview.h"
#include <optional>
#include "blindstyle.h"
#include "workbench.h"
#include "inputoutputmap.h"
#include "outputrulekeeper.h"
#include "outputrulesdialog.h"
#include "universe.h"
#include <climits>
#include "inputdevicenotices.h"
#include "groupedits.h"
#include "systemtuning.h"
#include "ioplugincache.h"
#include "patchundo.h"
#include "padpairinghelp.h"
#include "inputpatch.h"
#include "virtualconsole.h"
#include "fixturemanager.h"
#include "fixtureeditorlink.h"
#include "dmxdumpfactory.h"
#include "showmanager.h"
#include "show.h"
#include "track.h"
#include "timecodecalibrationdialog.h"
#include "chaser.h"
#include "mastertimer.h"
#include "timecodesource.h"
#include "addresstool.h"
#include "simpledesk.h"
#include "appsettings.h"
#include "capturemanager.h"
#include "livecapturedialog.h"
#include "aboutbox.h"
#include "monitor.h"
#include "gobowheelsdialog.h"
#include "monitorgraphicsview.h"
#include "studiogroupeditor.h"
#include "studioplaneview.h"
#include "structurestudioview.h"
#include "studiocomponentbrowser.h"
#include "studiotemplate.h"
#include "monitorproperties.h"
#include "vcframe.h"
#include "vcbutton.h"
#include "usedby.h"
#include "speedmastersfooter.h"
#include "updatemanager.h"
#include "app.h"
#include "steadyclock.h"
#include "recoverycopy.h"
#include "earliersaves.h"
#include "effectrowsboard.h"
#include "statecolours.h"
#include "hazardviz.h"
#include "readylight.h"
#include "patchlock.h"
#include "previewkeep.h"
#include "keytriggers.h"
#include "selectionshape.h"
#include "vcwidget.h"
#include "blindeffects.h"
#include "layoutdiagnostics.h"
#include <QClipboard>
#include <QGuiApplication>
#include <QFileInfo>
#include <QSaveFile>
#include <QTimer>
#include "measurementunits.h"
#include "effectscriptrunner.h"
#include <QPointer>
#include <QStatusTipEvent>
#include <thread>
#include <QRegularExpression>
#include <memory>
#include <atomic>
#include <QProgressDialog>
#include <QThread>
#include <QDialogButtonBox>
#include <QListWidget>
#include "deskrecord.h"
#include "doc.h"
#include "testchannels.h"
#include "fixturerest.h"
#include "showfeatures.h"
#include "showlevel.h"
#include "showconverter.h"
#include "levelregistry.h"
#include "speedmasters.h"
#include "shutterautoopen.h"
#include "fixture.h"
#include "qlcchannel.h"
#include "programmercontroller.h"
#include "boardcueedit.h"
#include "controllerkeepalive.h"
#include "padrun.h"
#include "refinepanel.h"
#include "qxwimporter.h"
#include "dmxmonitorwindow.h"
#include "stockqlccheck.h"
#include "importselectiondialog.h"
#include "configimportdialog.h"
#include "operationregistry.h"
#include "showtreecommand.h"
#include "eosimportwizard.h"
#include "eosimporter.h"
#include "lastlookeffect.h"
#include "focusmodepanel.h"
#include "venuecorrections.h"
#include "operatorvoice.h"
#include "focuscallcue.h"
#include "focuscallsdialog.h"
#include "venuemenu.h"

#include "qlcfixturedefcache.h"
#include "qlcfixturemode.h"
#include "patchinventorydialog.h"
#include "audioplugincache.h"
#include "rgbscriptscache.h"
#include "videoprovider.h"
#include "viewerdock.h"
#include "qlcconfig.h"
#include "helpbrowser.h"
#include "webpageshere.h"
#include "whyonpanel.h"
#include "showcontrollistener.h"
#include "liveinputlistener.h"
#include "showwebaccess.h"
#include "chaserstep.h"
#include "showcontrol.h"
#include "cueresume.h"
#include "hazardrecord.h"
#include "hazardsenttoday.h"
#include "fixturegroup.h"
#include "stagemachines.h"
#include "stagetarget.h"
#include "scene.h"
#include "qlcfile.h"
#include "legacysettings.h"
#include <QToolTip>
#include "apputil.h"
#include "windowspace.h"
#include "windowplacement.h"
#include "wledconfigcheck.h"
#include "olanodecheck.h"
#include "wleddiscovery.h"
#include "controlsurfaceengine.h"
#include "pmjoverlay.h"
#include "showstatus.h"
#include "outputcauses.h"
#include "networkpicture.h"
#include "outputpatch.h"
#include "showstatusdialog.h"
#include "showembedding.h"
#include "channelsselection.h"
#include "showdifferencesdialog.h"
#include "showsettingsdialog.h"
#include "fixturecreator.h"
#include "showoperate.h"
#include "teachingsettings.h"
#include "showreviewpanel.h"
#include "preshowcheck.h"
#include "showreviewmarker.h"
#include "contextmenus.h"
#include "showreview.h"
#include "panturn.h"
#include "qlcfixturedef.h"
#include "definitionupdatesdialog.h"
#include "qlcioplugin.h"
#include "startupwindow.h"
#include "bugreportdialog.h"
#include "mainbar.h"
#include <QFrame>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QTreeWidget>
#include <QDateTime>
#include <QSet>
#ifdef QLC_AI_ASSIST
#include "aiassist.h"
#include "mcpserver.h"
#endif

#if defined(WIN32) || defined(Q_OS_WIN)
#   include "hotplugmonitor.h"
#endif

#if defined(__APPLE__) || defined(Q_OS_MAC)
extern void qt_set_sequence_auto_mnemonic(bool b);
#endif

#if defined(WIN32) || defined(Q_OS_WIN)
// Defined in Windows 11 headers but not in earlier versions.
#ifndef PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION
#define PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION 0x4
#endif

typedef BOOL (WINAPI *SetProcessInformationType)(
    HANDLE hProcess,
    PROCESS_INFORMATION_CLASS ProcessInformationClass,
    LPVOID ProcessInformation,
    DWORD ProcessInformationSize
);
#endif

//#define DEBUG_SPEED

#ifdef DEBUG_SPEED
 #include <QTime>
 QTime speedTime;
#endif

#define SETTINGS_GEOMETRY      QStringLiteral("workspace/geometry")
#define SETTINGS_WORKINGPATH   QStringLiteral("workspace/workingpath")
#define SETTINGS_RECENTFILE    QStringLiteral("workspace/recent")
#define SETTINGS_AUTOSAVE_ENABLED  QStringLiteral("workspace/autosave/enabled")
#define SETTINGS_AUTOSAVE_INTERVAL QStringLiteral("workspace/autosave/interval")
#define SETTINGS_TAB_LABEL_MODE    QStringLiteral("workspace/tabLabelMode")
#define SETTINGS_THEME             QStringLiteral("workspace/theme")
#define SETTINGS_SCROLLBARS        QStringLiteral("workspace/alwaysShowScrollBars")
#define SETTINGS_FOOTER_HIDDEN     QStringLiteral("footer/hidden")
#define SETTINGS_SHOW_FOOTER_LOAD  QStringLiteral("workspace/showFooterLoad")
#define SETTINGS_SHOW_FOOTER_POWER QStringLiteral("workspace/showFooterPower")
#define SETTINGS_SHOW_FOOTER_GM    QStringLiteral("workspace/showFooterGM")
#define SETTINGS_SHOW_FOOTER_SPEED QStringLiteral("workspace/showFooterSpeedMasters")
#define KXMLQLCWorkspaceWindow QStringLiteral("CurrentWindow")
#define KXMLQLCWorkspaceView QStringLiteral("View")

#define MAX_RECENT_FILES    10
#define DEFAULT_AUTOSAVE_INTERVAL 5  // 5 minutes
#define DISK_LOOK_MS 30000          // how often the open show's date on disk is looked at

#define KModeTextOperate QObject::tr("Operate")
#define KModeTextDesign QObject::tr("Design")
#define KUniverseCount 4

// One beginStep() call per top-level phase in init()/initDoc() below --
// keep this in sync with the actual count so the StartupWindow's progress
// bar lands exactly on "full" when boot finishes, not short or wrapping.
#define STARTUP_STEP_COUNT 13

static QByteArray newCopyRun()
{
    return QUuid::createUuid().toByteArray(QUuid::Id128).left(12);
}

/*****************************************************************************
 * Initialization
 *****************************************************************************/

App::App()
    : QMainWindow()
    , m_tab(NULL)
    , m_overscan(false)
    , m_noGui(false)
    , m_loadProgressDialog(NULL)
    , m_startupWindow(NULL)
    , m_doc(NULL)

    , m_fileNewAction(NULL)
    , m_fileOpenAction(NULL)
    , m_fileImportAction(NULL)
    , m_fileSaveAction(NULL)
    , m_fileSaveAsAction(NULL)

    , m_modeToggleAction(NULL)
    , m_controlMonitorAction(NULL)
    , m_addressToolAction(NULL)
    , m_controlBlackoutAction(NULL)
    , m_controlBlindAction(NULL)
    , m_timelineSuspendAction(NULL)
    , m_followMtcAction(NULL)
    , m_lastLookAction(NULL)
    , m_controlPanicAction(NULL)
    , m_dumpDmxAction(NULL)
    , m_liveEditAction(NULL)
    , m_liveEditVirtualConsoleAction(NULL)
    , m_captureLiveEditsAction(NULL)
    , m_captureStoreAction(NULL)
    , m_captureUndoAction(NULL)

    , m_helpIndexAction(NULL)
    , m_helpAboutAction(NULL)
    , m_quitAction(NULL)
    , m_fileOpenMenu(NULL)
    , m_fadeAndStopMenu(NULL)

    , m_toolbar(NULL)

    , m_dumpProperties(NULL)
    , m_videoProvider(NULL)

    , m_recoveryAsking(false)
    , m_copyRun(newCopyRun())
    , m_autosaveTimer(NULL)
    , m_autosaveEnabled(true)
    , m_autosaveInterval(DEFAULT_AUTOSAVE_INTERVAL)

    , m_statusModeLabel(NULL)
    , m_statusDirtyLabel(NULL)
    , m_statusProgrammerLabel(NULL)
    , m_statusSelectionLabel(NULL)
    , m_statusPadModeLabel(NULL)
    , m_statusTimecodeLabel(NULL)
    , m_statusLoadLabel(NULL)
    , m_statusTimelineLabel(NULL)
    , m_healthTimer(NULL)
{
    QCoreApplication::setOrganizationName("qlcplus");
    QCoreApplication::setOrganizationDomain("qlcplus.org");
    // A bench build keeps its own settings (QLC_SETTINGS_NAME: docs/dev/BENCH_APP.md).
    QCoreApplication::setApplicationName(QStringLiteral(QLC_SETTINGS_NAME));
    installSettingsTitle();
    // A dialog stays on its main window's Space on a Cmd-Tab back (macOS).
    WindowSpace::install();
    // A dialog opens on its main window's screen, and fits on it.
    WindowPlacement::install();
#if defined(Q_OS_MACOS)
    /* macOS goes from Light to Dark (by itself at sunset, set to Auto): what
       the Default theme works out from the native palette is worked out again,
       once. A chosen theme has its own colours: nothing to do until Default is
       picked. Queued: after Qt has taken the new palette. */
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, [this]() {
        m_defaultPaletteStale = true;
        if (m_theme == ThemeDefault)
            applyTheme();
    }, Qt::QueuedConnection);
#endif
}

namespace
{
/* A tool button on the footer itself, not on the style's own button face
   (FooterChips): the Next cue chip and the Show Tree notice's x. */
const char *kPlainButtonSheet = "QToolButton { padding: 0 4px; border: none; }";

/* A footer chip is set only on a change: setStyleSheet() re-polishes the
   label (and can re-lay the footer) even when handed the same sheet, and
   setText() repaints it (UX-74). */
void setChipText(QLabel *chip, const QString &text)
{
    if (chip != nullptr && chip->text() != text)
        chip->setText(text);
}
}

namespace
{
/* Gives every action added to a guarded menu bar or menu (and to its
   submenus, as they come) NoRole while it still has Qt's TextHeuristicRole.
   ActionAdded reaches the filter before QMenu hands the item to the native
   menu, so the heuristic never sees it. */
class MenuRoleGuard final : public QObject
{
public:
    using QObject::QObject;

    static void guard(QWidget *menuOrBar)
    {
        static MenuRoleGuard *instance = nullptr;
        if (instance == nullptr)
            instance = new MenuRoleGuard(QCoreApplication::instance());
        instance->watch(menuOrBar);
    }

private:
    void watch(QWidget *w)
    {
        if (w == nullptr || w->property("menuRoleGuarded").toBool())
            return;
        w->setProperty("menuRoleGuarded", true);
        w->installEventFilter(this);
        for (QAction *a : w->actions())
            pin(a);
    }

    void pin(QAction *a)
    {
        if (a == nullptr)
            return;
        if (a->menuRole() == QAction::TextHeuristicRole)
            a->setMenuRole(QAction::NoRole);
        if (a->menu() != nullptr)
            watch(a->menu());
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::ActionAdded)
            pin(static_cast<QActionEvent *>(event)->action());
        return QObject::eventFilter(watched, event);
    }
};

/* macOS titles the application menu's PreferencesRole item itself, from
   Qt's "MAC_APPLICATION_MENU" strings: "Preferences…" (or "Settings…" on
   newer Qt), whatever the action says. Answer those with the name the help
   and every other platform use. */
class SettingsTitleTranslator final : public QTranslator
{
public:
    using QTranslator::QTranslator;
    bool isEmpty() const override { return false; }
    QString translate(const char *context, const char *sourceText,
                      const char *disambiguation, int n) const override
    {
        Q_UNUSED(disambiguation);
        Q_UNUSED(n);
        if (qstrcmp(context, "MAC_APPLICATION_MENU") == 0
            && (qstrcmp(sourceText, "Preferences...") == 0 || qstrcmp(sourceText, "Settings...") == 0))
            return App::tr("Settings…");
        return QString();
    }
};
}

void App::installSettingsTitle()
{
    static SettingsTitleTranslator *translator = nullptr;
    if (translator != nullptr)
        return;
    translator = new SettingsTitleTranslator(QCoreApplication::instance());
    QCoreApplication::installTranslator(translator);
}

App::~App()
{
    QSettings settings;
    disconnect(MessageLog::instance(), nullptr, this, nullptr);

    // The Hazards tab's opener points at this App: not once it is gone.
    ShowSettingsDialog::setOpener(nullptr);
    // What draws the output live is this App's: script effects stop asking.
    EffectScriptRunner::setWatchedProbe({});

    // The notice line back home from the Run tab's message row (keepViewNoticeRoom()).
    if (m_viewNotice != nullptr && centralWidget() != nullptr && m_viewNotice->parentWidget() != centralWidget())
    {
        if (QWidget *from = m_viewNotice->parentWidget())
            if (from->layout() != nullptr)
                from->layout()->removeWidget(m_viewNotice);
        m_viewNotice->hide();
        m_viewNotice->setParent(centralWidget());
    }

    // The Show Tree's Rehearse… points at this App's Run tab: not once it is gone.
    ShowTreeView::setListRehearser(ShowTreeView::ListRehearser());

    // The one GO path points at this App: not once it is gone.
    if (m_doc != NULL)
    {
        m_doc->showControl()->setRunHandler(nullptr);
        m_doc->showControl()->setHitFlashOf(nullptr);
        m_doc->controlMap()->setBlindHandler(nullptr, nullptr);
    }

    // Control ▸ Control Surfaces… reads the show: gone before the show is.
    for (ControlSurfacesWindow *w : findChildren<ControlSurfacesWindow *>())
        delete w;

    // Stop autosave timer
    if (m_autosaveTimer != NULL)
    {
        m_autosaveTimer->stop();
        delete m_autosaveTimer;
        m_autosaveTimer = NULL;
    }

    // Remove autosave file on clean exit (document was saved or discarded)
    if (m_doc != NULL && m_doc->isModified() == false)
        removeAutosaveFile();

    // A clean close: no cue to resume next time.
    if (m_cueResume != nullptr)
        m_cueResume->showClosed();

    // The hazards' last lines go to disk while the show is still whole.
    delete m_hazardRecord;
    m_hazardRecord = nullptr;

    // Don't save kiosk-mode window geometry because that will screw things up
    if (m_doc->isKiosk() == false && QLCFile::hasWindowManager())
        settings.setValue(SETTINGS_GEOMETRY, saveGeometry());
    else
        settings.setValue(SETTINGS_GEOMETRY, QVariant());

    // A tab's borrowed tools go home before the tabs go.
    if (m_mainBar != NULL)
        m_mainBar->setHosting(false);

    /* The Run tab, no singleton either: left to the tab widget it outlived the
       show, listening to it go, and let go of its hits with no show there. */
    delete findChild<CueRunner *>(QStringLiteral("runTab"));

    if (Monitor::instance() != NULL)
        delete Monitor::instance();

    if (FixtureManager::instance() != NULL)
        delete FixtureManager::instance();

    if (FunctionManager::instance() != NULL)
        delete FunctionManager::instance();

    if (ShowManager::instance() != NULL)
        delete ShowManager::instance();

    if (InputOutputManager::instance() != NULL)
        delete InputOutputManager::instance();

    if (VirtualConsole::instance() != NULL)
        delete VirtualConsole::instance();

    if (SimpleDesk::instance() != NULL)
        delete SimpleDesk::instance();

    // The Programming tab is NOT a singleton like the other managers, so it
    // isn't torn down above — it would otherwise be destroyed by the tab widget
    // AFTER m_doc below, and its embedded ChaserEditor's destructor touches
    // m_doc->functions() → use-after-free / segfault on exit. Delete it (and its
    // editors) while the Doc is still alive.
    if (ProgrammingManager *pm = findChild<ProgrammingManager *>())
        delete pm;

    // The Show Tree tab is the same trap: its hide event (the window still
    // showing when App goes) stops its preview through the Doc's
    // ShowTreeController, which is freed with m_doc below.
    if (ShowTreeView::instance() != NULL)
        delete ShowTreeView::instance();

    // Same ordering trap: the overlay and the engine are both children of App,
    // so QObject child deletion tears them down in construction order — engine
    // first — and ~PMJOverlay's unregisterDevice() then lands on freed memory.
    // Delete the overlay while its engine is still alive.
    if (m_pmjOverlay != NULL)
    {
        delete m_pmjOverlay;
        m_pmjOverlay = NULL;
    }

    if (m_controlSurfaceEngine != NULL)
    {
        delete m_controlSurfaceEngine;
        m_controlSurfaceEngine = NULL;
    }

    if (m_dumpProperties != NULL)
        delete m_dumpProperties;

    if (m_videoProvider != NULL)
        delete m_videoProvider;

    delete m_blindEffects;              // its effects read the Doc
    m_blindEffects = nullptr;

    if (m_doc != NULL)
    {
        stopShowingTheShow();
        delete m_doc;
    }

    m_doc = NULL;
}

void App::stopShowingTheShow()
{
    /* The windows opened over this one (DMX Monitor, Crew Calls, Unsaved
       Changes, a board's log…) read the show: gone before it is. The menus
       read it only when they open. */
    QList<QPointer<QWidget>> windows;
    for (QWidget *w : findChildren<QWidget *>(Qt::FindDirectChildrenOnly))
        if (w->isWindow() && qobject_cast<QMenu *>(w) == nullptr)
            windows << w;
    for (const QPointer<QWidget> &w : std::as_const(windows))
        delete w.data();
    m_dmxMonitor = nullptr;
    m_loadProgressDialog = nullptr;

    /* ~Doc empties the show with parts of it already freed (its timer, its
       output rules), and says so signal by signal. The footer still answered:
       the stage chip asked where the curtain was, and quitting crashed
       (2026-12-30). Nothing the show says from here on is for the window. */
    QList<QObject *> said = m_doc->findChildren<QObject *>();
    said << m_doc << m_doc->inputOutputMap() << ShowStatus::instance() << OutputCauses::instance();
    for (QObject *from : std::as_const(said))
        disconnect(from, nullptr, this, nullptr);
}

void App::startup(const QString &cliWorkspaceFile)
{
    // -o always wins; else the last show, if Settings ▸ qlcconsole asks for it
    // (never under the offscreen/minimal test platforms; Shift skips it).
    QString lastNotFound;
    const QString platform = QGuiApplication::platformName();
    const bool testPlatform = platform == QLatin1String("offscreen") || platform == QLatin1String("minimal");
    const QString workspaceFile = showToOpenAtStart(
        cliWorkspaceFile, QSettings(),
        testPlatform || QGuiApplication::queryKeyboardModifiers().testFlag(Qt::ShiftModifier),
        &lastNotFound);
    const QString openFile = workspaceFile;
    m_openingAtStart = workspaceFile;       // said with an unnamed show's recovery (init())

    // Applied here, before StartupWindow exists, rather than later in
    // init() (where this used to run) -- qApp->setPalette() inside
    // applyTheme() is application-wide, so doing it first means the
    // startup window itself opens already in the user's chosen theme
    // instead of flashing the native palette for the length of boot.
    QSettings settings;
    m_theme = settings.value(SETTINGS_THEME, ThemeDefault).toInt();
    // The style first: the theme's palette goes over it.
    AppUtil::setAlwaysShowScrollBars(settings.value(SETTINGS_SCROLLBARS, false).toBool());
    applyTheme();

    if (m_noGui == false)
    {
        const int steps = STARTUP_STEP_COUNT + (openFile.isEmpty() ? 0 : 1);
        m_startupWindow = new StartupWindow(steps);
        m_startupWindow->show();
    }

    /* This computer's console keys stay off while the app starts (the splash
       turns the event loop): live once the show is ready, or now if there is
       none to load (below). */
    DeskRecord::setHoldAtStart(true);
    init();
    DeskRecord::setHoldAtStart(false);

    if (m_startupWindow != NULL)
    {
        m_startupWindow->beginStep(tr("Checking output readiness"));
        const QList<InputOutputMap::DanglingPatch> dangling =
                m_doc->inputOutputMap()->danglingOutputPatches();
        m_startupWindow->logDetail(dangling.isEmpty()
                ? tr("All outputs ready")
                : tr("%n pending patch(es)", "", int(dangling.count())));
    }
    updateOutputReadiness();

    // Loaded here, still under the startup window, rather than by main()
    // after App::show() -- that used to pop a second, unbranded dialog
    // (createLoadProgressDialog) right after the main window appeared.
    // createLoadProgressDialog()/slotLoadProgress() detect m_startupWindow
    // is still alive and log into it instead of creating that dialog.
    // Fixtures, where a show begins; one opened here brings its own page (it
    // was put behind Fixtures again, a crash's Run too).
    if (!m_recoveredUnnamed)
        setActiveWindow(FixtureManager::staticMetaObject.className());
    openShowAtStart(workspaceFile);
    m_openingAtStart.clear();

    delete m_startupWindow;
    m_startupWindow = NULL;
    // No show to load (or it loaded: its own Doc::loaded did this already): the console keys go live.
    if (m_doc != NULL && m_doc->deskRecord() != nullptr)
        QTimer::singleShot(0, m_doc->deskRecord(), &DeskRecord::showReady);

    slotModeDesign();
    slotDocModified(m_doc->isModified());     // a recovered autosave is unsaved

    if (lastNotFound.isEmpty() == false)
    {
        const QString msg = tr("Last show not found: %1").arg(QFileInfo(lastNotFound).fileName());
        setStatusMessage(msg);
        // Cleared only if nothing has replaced it in the meantime.
        QTimer::singleShot(15000, this, [this, msg]() {
            if (m_statusMessage == msg)
                clearStatusMessage();
        });
    }
}

void App::enableOverscan()
{
    m_overscan = true;
}

void App::disableGUI()
{
    m_noGui = true;
}


void App::init()
{
    QSettings settings;

    // The app's style, as startup() puts it (an App made without startup(),
    // a test's, gets it too): a menu button's arrow beside its text.
    if (!AppUtil::hasAppStyle())
    {
        AppUtil::installAppStyle();
        applyTheme();
    }

    if (m_startupWindow != NULL)
        m_startupWindow->beginStep(tr("Restoring window state"));

    // The top bar (initToolBar()) and the tabs, one above the other. The
    // bar is a plain row here rather than a QMainWindow toolbar: it holds a
    // tab's own QToolBar, and a toolbar inside a toolbar pays both their
    // margins (8 px of the height this bar exists to save).
    /* If the platform resizes the window without Qt hearing of it, the
       contents stay at the old size (Q178 #11): re-sync and log it. */
    WindowSizeGuard::watch(this);

    QWidget *central = new QWidget(this);
    central->setObjectName("MainCentral");
    QVBoxLayout *centralLayout = new QVBoxLayout(central);
    centralLayout->setContentsMargins(0, 0, 0, 0);
    centralLayout->setSpacing(0);
    m_tab = new QTabWidget(central);
    m_tab->setObjectName("MainTabs");
    m_tab->setTabPosition(QTabWidget::South);
    m_tab->setTabsClosable(true);        // only Simple Desk, opened on demand, shows one
    connect(m_tab, &QTabWidget::tabCloseRequested, this, &App::closeOpenedTab);
    /* A quiet line above the tabs about the view (showViewNotice()). */
    {
        QFrame *notice = new QFrame(central);
        notice->setObjectName(QStringLiteral("viewNotice"));
        notice->setFrameShape(QFrame::StyledPanel);
        QHBoxLayout *row = new QHBoxLayout(notice);
        row->setContentsMargins(8, 2, 4, 2);
        m_viewNoticeText = new CutLabel(notice);     // on the Run tab it may be cut to fit
        m_viewNoticeText->setObjectName(QStringLiteral("viewNoticeText"));
        m_viewNoticeText->setWordWrap(true);
        row->addWidget(m_viewNoticeText, 1);
        m_viewNoticeButton = new QPushButton(notice);
        m_viewNoticeButton->setObjectName(QStringLiteral("viewNoticeButton"));
        row->addWidget(m_viewNoticeButton);
        m_viewNoticeButton2 = new QPushButton(notice);
        m_viewNoticeButton2->setObjectName(QStringLiteral("viewNoticeButton2"));
        m_viewNoticeButton2->hide();
        row->addWidget(m_viewNoticeButton2);
        QToolButton *close = new QToolButton(notice);
        close->setObjectName(QStringLiteral("viewNoticeClose"));
        close->setText(QStringLiteral("×"));
        close->setAutoRaise(true);
        close->setToolTip(tr("Dismiss"));
        row->addWidget(close);
        connect(m_viewNoticeButton, &QPushButton::clicked, this, [this]() {
            std::function<void()> act = m_viewNoticeAction;
            if (!m_viewNotice->property("staysOnClick").toBool())
                hideViewNotice();
            if (act)
                act();
        });
        connect(m_viewNoticeButton2, &QPushButton::clicked, this, [this]() {
            std::function<void()> act = m_viewNoticeAction2;
            hideViewNotice();
            if (act)
                act();
        });
        connect(close, &QToolButton::clicked, this, [this]() {
            MessageLog::instance()->markSeen(m_noticeProblem);
            hideViewNotice();
        });
        notice->hide();
        m_viewNotice = notice;
        centralLayout->addWidget(notice);
    }
    centralLayout->addWidget(m_tab, 1);
    connect(m_tab, &QTabWidget::currentChanged, this, &App::keepViewNoticeRoom);
    setCentralWidget(central);
    // A hit dragged from the Show Tree onto a VC button (Q154): hovering a
    // tab opens it.
    m_tab->tabBar()->setChangeCurrentOnDrag(true);
    m_tab->tabBar()->setAcceptDrops(true);

#if defined(__APPLE__) || defined(Q_OS_MAC)
    m_tab->setElideMode(Qt::TextElideMode::ElideNone);
    qt_set_sequence_auto_mnemonic(true);
#endif

    QVariant var = settings.value(SETTINGS_GEOMETRY);
    if (var.isValid() == true)
    {
        this->restoreGeometry(var.toByteArray());

        // Clamp the restored window to the current screen: a geometry saved on
        // a bigger/other display (or made too tall by an old minimum size) can
        // land partly off-screen and become impossible to grab/resize.
        AppUtil::ensureWindowOnScreen(this);
    }
    else
    {
        /* Application geometry and window state */
        QSize size = settings.value("/workspace/size").toSize();
        if (size.isValid() == true)
        {
            resize(size);
        }
        else
        {
            if (QLCFile::hasWindowManager() == false)
            {
                QScreen *screen = QGuiApplication::screens().first();
                QRect geometry = screen->geometry();
                if (m_noGui == true)
                {
                    setGeometry(geometry.width(), geometry.height(), 1, 1);
                }
                else
                {
                    int w = geometry.width();
                    int h = geometry.height();
                    if (m_overscan == true)
                    {
                        // if overscan is requested, introduce a 5% margin
                        w = (float)geometry.width() * 0.95;
                        h = (float)geometry.height() * 0.95;
                    }
                    setGeometry((geometry.width() - w) / 2, (geometry.height() - h) / 2, w, h);
                }
            }
            else
                resize(800, 600);
        }

        QVariant state = settings.value("/workspace/state", Qt::WindowNoState);
        if (state.isValid() == true)
            setWindowState(Qt::WindowState(state.toInt()));
    }

    QVariant dir = settings.value(SETTINGS_WORKINGPATH);
    if (dir.isValid() == true)
        m_workingDirectory = QDir(dir.toString());

    // The engine object
    initDoc();
    // The show it starts with has the stage grid File ▸ New gives one.
    applyUnitPreference(false);
    // Main view actions
    initActions();
    // Slim live-control toolbar (the native menu bar is built in initMenuBar()
    // below, after the workspace tabs exist so its "View" tab-jumps match them).
    initToolBar();

    m_dumpProperties = new DmxDumpFactoryProperties(KUniverseCount);

    // Create primary views.
    m_tab->setIconSize(QSize(24, 24));

    // Helper to add a tab and record the original label/icon for mode switching.
    auto addTab = [this](QWidget *w, const QIcon &icon, const QString &text) {
        // QTabWidget's internal QStackedWidget sizes itself to the LARGEST
        // of ALL its pages by default (documented Qt behavior), not just
        // the currently-visible one — so whichever of the 8 tabs happens to
        // need the most width sets the floor for the whole window
        // regardless of which tab is active. Confirmed empirically: the
        // window's minimum width stayed identical across different active
        // tabs and was unaffected by trimming the status bar. Ignored on
        // both axes excludes a page from that max-of-all-pages aggregation
        // (it still renders and lays out normally once it IS the current
        // page — this only stops it from being counted while hidden).
        w->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
        const int idx = m_tab->addTab(w, icon, text);
        m_tabOriginals.append(qMakePair(text, icon));
        // F1 on this view opens its guide (helpTopicFor()).
        static const QHash<QString, QString> guide = {
            { QStringLiteral("Connections"),     QStringLiteral("connections.md") },
            { QStringLiteral("Fixtures"),        QStringLiteral("fixture-manager.md") },
            { QStringLiteral("Lighting Studio"), QStringLiteral("lighting-studio.md") },
            { QStringLiteral("Functions"),       QStringLiteral("other-improvements.md#window-menu") },
            { QStringLiteral("Build"),           QStringLiteral("build.md") },
            { QStringLiteral("Show Tree"),       QStringLiteral("show-tree.md") },
            { QStringLiteral("Shows"),           QStringLiteral("shows.md") },
            { QStringLiteral("Virtual Console"), QStringLiteral("getting-started.md#running-the-show") },
            { QStringLiteral("Simple Desk"),     QStringLiteral("getting-started.md#running-the-show") },
            { QStringLiteral("Run"),             QStringLiteral("show-tree.md#the-run-tab") } };
        if (!w->property("helpTopic").isValid())
            w->setProperty("helpTopic", guide.value(text, QStringLiteral("getting-started.md")));
        // Stored as tab data (travels with the tab through detach/reattach's
        // removeTab()/insertTab(), unlike m_tabOriginals' fixed construction-
        // order indexing) so the window title can find the right label
        // regardless of what's been detached before it.
        m_tab->tabBar()->setTabData(idx, text);
        if (m_startupWindow != NULL)
            m_startupWindow->logDetail(text);
    };

    // Tab order follows the build workflow: rig/setup first (Connections, then
    // the fixtures patched onto it, then Lighting Studio's physical layout) →
    // build content (Functions, Programming) → run it (Shows, Virtual Console,
    // Simple Desk).
    //
    // Connections comes first because it is the precondition for everything
    // after it: a fixture patched to a universe with no output is just a row
    // in a table. Setting up the signal path is genuinely the first thing you
    // do on a new rig, and the first thing you check when a show is dark.
    //
    // "Hardware" used to name the Fixture Manager, which was confusing while
    // sitting next to an I/O tab, and becomes plainly wrong now that I/O shows
    // the actual hardware -- interfaces, nodes, dongles. The fixture tab is
    // "Fixtures" (what it manages, and what every other console calls it) and
    // the I/O tab is "Connections" (the signal path, covering network, USB and
    // MIDI without implying any one of them).
    if (m_startupWindow != NULL)
        m_startupWindow->beginStep(tr("Building workspace"));
    QWidget* w = new InputOutputManager(m_tab, m_doc);
    addTab(w, QIcon(":/input_output.png"), tr("Connections"));
    connectConnectionsTab();
    if (PatchLock *lock = PatchLock::of(w))
        connect(lock, &PatchLock::designRequested, this, &App::slotModeDesignAsked);
    w = new FixtureManager(m_tab, m_doc);
    addTab(w, QIcon(":/fixture.png"), tr("Fixtures"));
    if (PatchLock *lock = PatchLock::of(w))
        connect(lock, &PatchLock::designRequested, this, &App::slotModeDesignAsked);
    // Lighting Studio (Monitor) used to be a lazily-created standalone
    // window (Qt::Window flag), created on first use via createAndShow()
    // and destroyed on close (WA_DeleteOnClose) — inconsistent with every
    // other tab, which is why it never picked up the app-wide title-bar/
    // tab-label-mode/detach conventions. Now a permanent tab like the rest,
    // constructed once here; still detachable into its own window via the
    // same double-click mechanism as any other tab if you want it visible
    // alongside another tab or on a second monitor.
    w = new Monitor(m_tab, m_doc);
    addTab(w, QIcon(":/grid.png"), tr("Lighting Studio"));
    // Functions: shown or hidden by setFunctionsWindowShown() (below).
    w = new FunctionManager(m_tab, m_doc);
    addTab(w, QIcon(":/function.png"), tr("Functions"));
    QPointer<ProgrammingManager> buildTab;
    {
        ProgrammingManager *pm = new ProgrammingManager(m_tab, m_doc);
        buildTab = pm;
        connect(pm, &ProgrammingManager::requestSave, this, &App::slotFileSave);
        // Operate: the Workbench's Play Live is said in the footer (one status source).
        if (Workbench *bench = pm->workbench())
            connect(bench, &Workbench::playLiveChanged, this, [this]() { updateStageIndicator(); });
        /* A board's Build mode (XTOUCH_RUN_MODES.md, A.INST on the X-Touch):
           the strips are the Workbench's layers, SEL selects a row, UNDO is
           Build's, SHIFT + F1 / F2 add a scene / an EFX. */
        BoardTransport *bt = m_doc->controlMap() != nullptr ? m_doc->controlMap()->transport() : nullptr;
        if (bt != nullptr)
            bt->setOpenWindow([app = QPointer<App>(this)]() {
                if (app.isNull())
                    return QString();
                // Not a list a field drops down (the command line's, as one types).
                if (qobject_cast<QMenu *>(QApplication::activePopupWidget()) != nullptr)
                    return tr("the open menu");
                const QWidget *w = dialogOnTop();
                if (w == nullptr)
                    return QString();
                return w->windowTitle().isEmpty() ? tr("the question on screen") : w->windowTitle();
            });
        if (Workbench *bench = pm->workbench(); bench != nullptr && bt != nullptr)
        {
            QPointer<Workbench> b(bench);
            QPointer<ProgrammingManager> p(pm);
            BoardTransport::BuildHandler h;
            h.layers = [b]() {
                QList<BoardTransport::BuildLayer> out;
                if (b.isNull() || b->stack() == nullptr)
                    return out;
                const Doc *doc = b->stack()->doc();
                for (const WorkbenchStack::Layer &l : b->stack()->layers())
                {
                    BoardTransport::BuildLayer bl;
                    const Function *f = doc->function(l.functionId);
                    bl.name = !l.label.isEmpty() ? l.label : f != nullptr ? f->name() : QString();
                    if (l.kind == WorkbenchStack::Layer::CueLayer && !l.tracked)
                    {
                        bl.cueId = l.cueId;
                        bl.layerId = l.layerId;
                    }
                    out << bl;
                }
                return out;
            };
            h.title = [b]() { return b.isNull() || b->stack() == nullptr ? QString() : b->stack()->title(); };
            h.openLayer = [b](int index) {
                if (!b.isNull())
                    b->boardSelectLayer(index);
            };
            h.openLayerIndex = [b]() { return b.isNull() ? -1 : b->boardSelectedLayer(); };
            h.addNew = [b](bool efx, QString *why) { return !b.isNull() && b->boardAddNew(efx, why); };
            h.undoText = [p]() { return p.isNull() ? QString() : p->undoText(); };
            h.undo = [p]() {
                if (p.isNull())
                    return QString();
                const QString what = p->undoText();
                if (!what.isEmpty())
                    QMetaObject::invokeMethod(p.data(), "slotUndo");
                return what;
            };
            bt->setBuildHandler(h);
            connect(bench, &Workbench::boardStateChanged, bt, &BoardTransport::buildChanged);
        }
        connect(pm, &ProgrammingManager::powerEstimateChanged, this,
                [this](double amps, double kw, bool overload, const QString &detail) {
            if (m_statusPowerLabel == NULL)
                return;
            if (amps <= 0.0 && kw <= 0.0)   // cleared (Operate mode) → hide the chip
            {
                m_statusPowerLabel->hide();
                return;
            }
            if (!footerChipWanted(FooterPower) || m_classicChrome)   // chip or feature off, or Classic QLC+ (Q78)
            {
                m_statusPowerLabel->hide();
                return;
            }
            // Only for a show with its power set up (Q89): an estimate against
            // no supply is noise.
            if (m_doc->powerDistribution() == NULL || m_doc->powerDistribution()->sources().isEmpty())
            {
                m_statusPowerLabel->hide();
                return;
            }
            m_statusPowerLabel->setText(overload
                ? tr("%1 A · %2 kW  OVERLOAD").arg(amps, 0, 'f', 1).arg(kw, 0, 'f', 2)
                : tr("%1 A · %2 kW").arg(amps, 0, 'f', 1).arg(kw, 0, 'f', 2));
            const QString sheet = overload
                ? QStringLiteral("QLabel { color: #ff5555; font-weight: bold; }")
                : QString();
            FooterChips::setStyle(m_statusPowerLabel, sheet);
            if (!detail.isEmpty() && m_statusPowerLabel->toolTip() != detail)
                m_statusPowerLabel->setToolTip(detail);
            m_statusPowerLabel->show();
        });
        w = pm;
    }
    if (ProgrammerController *pc = m_doc->programmer())
    {
        // View + Menu tapped on the controller (Tools).
        connect(pc, &ProgrammerController::focusModeRequested, this, &App::slotFocusMode);
        /* Focus calls and Refine say where the controller is, from the
           laptop, to whoever holds it on stage (board Q107). */
        new OperatorAnnouncer(pc, OperatorVoice::create(this), this);
        // Feedback: Lights / Voice / Both, this computer's choice.
        pc->setOperatorFeedback(ControllerScheme::Feedback(OperatorFeedbackCombo::savedFeedback()));
        // Voice detail beside it (Terse / Standard / Verbose), kept the same way.
        pc->setVoiceDetail(ControllerScheme::VoiceDetail(VoiceDetailCombo::savedDetail()));
        connect(pc, &ProgrammerController::voiceDetailChanged, this, [](ControllerScheme::VoiceDetail d) {
            VoiceDetailCombo::saveDetail(int(d));
        });
        /* The pad's role (0.4 Pad Run): Tools or Run, this computer's.
           decided: Tools by default -- a pad picked up mid-show never
           moves it unasked (can change). */
        pc->padRun()->setEnabled(QSettings().value(QStringLiteral("controller/role")).toString()
                                 == QLatin1String("run"), false);
        connect(pc->padRun(), &PadRun::enabledChanged, this, [](bool on) {
            QSettings().setValue(QStringLiteral("controller/role"),
                                 on ? QStringLiteral("run") : QStringLiteral("tools"));
        });
        /* Walking the show from the pad (Q192): the laptop shows Focus
           This Cue as it does when the walk is started there. */
        connect(pc->padRun(), &PadRun::walkingChanged, this, [this](bool on) {
            if (on)
                RefinePanel::showRunning(m_doc, this);
        });
        // Who focuses on this computer, for the focus report (Q134).
        pc->venueCorrections()->setCheckedBy(QSettings().value(QStringLiteral("focusCalls/checkedBy")).toString());
        connect(pc, &ProgrammerController::operatorFeedbackChanged, this, [](ControllerScheme::Feedback f) {
            OperatorFeedbackCombo::saveFeedback(int(f));
        });
        /* A focus-call cue (docs/design/FOCUS_REFINE_DESIGN.md section 7): the panel when
           its calls begin; Cmd+Return begins them, as Start does (GO's
           own key: see m_cueGoAction); the footer says it waits. */
        connect(pc->focusCallCue(), &FocusCallCue::stateChanged, this, [this](FocusCallCue::State s) {
            if (s == FocusCallCue::Running)
                FocusModePanel::attach(m_doc, this);
            slotUpdateStandby();
        });
        // Refused, or a call made meanwhile: the footer says which.
        connect(pc->focusCallCue(), &FocusCallCue::refusalChanged, this, &App::slotUpdateStandby);
        connect(pc->focusCalls(), &FocusCalls::changed, this, &App::slotUpdateStandby);
        connect(pc->focusCallCue(), &FocusCallCue::venueNeeded, this,
                [this](const QString &fallback, int timeoutMs, const QString &current) {
            FocusCallsDialog::askVenue(m_doc, this, fallback, timeoutMs, current);
        });
        // The venue applied, in the footer (board Q129).
        connect(pc->venueCorrections(), &VenueCorrections::activeVenueChanged,
                this, &App::updateVenueFooter);
        // One picked after a damaged show opened: its hazards have no spotters either.
        // Quitting puts the venue away too, and the rules are gone before it.
        connect(pc->venueCorrections(), &VenueCorrections::activeVenueChanged, this, [this]() {
            OutputRuleKeeper *keeper = m_doc->outputRuleKeeper();
            if (keeper != nullptr && keeper->spottersLost())
                keeper->spottersNotRead();
        });
        // Another venue: its own boards are expected, the last one's are not.
        connect(pc->venueCorrections(), &VenueCorrections::activeVenueChanged,
                this, [this]() { updateOutputReadiness(); });
        // A board said not used on this computer (or used again): the same.
        if (m_doc->surfaceSetup() != nullptr && m_doc->surfaceSetup()->autoPatch() != nullptr)
            connect(m_doc->surfaceSetup()->autoPatch(), &SurfaceAutoPatch::devicesChanged,
                    this, [this]() { updateOutputReadiness(); });
        // Said once: an old venue file applied without fixture types (Q133).
        connect(pc->venueCorrections(), &VenueCorrections::note, this, [this](const QString &text) {
            showViewNotice(text);
        });
        connect(pc, &ProgrammerController::dangleFixturesChanged, this,
                [this](const QList<quint32> &fixtureIds) {
            if (m_statusDangleLabel == NULL)
                return;
            if (fixtureIds.isEmpty())
            {
                m_statusDangleLabel->hide();
                return;
            }
            m_statusDangleLabel->setText(tr("⚠︎ %n marked fixture(s) not in upcoming cue", "",
                                            int(fixtureIds.size())));
            QStringList names;
            for (quint32 fid : fixtureIds)
            {
                Fixture *fxi = m_doc->fixture(fid);
                names << (fxi != NULL ? fxi->name() : tr("Fixture %1").arg(fid));
            }
            m_statusDangleLabel->setToolTip(names.join(QStringLiteral("\n")));
            m_statusDangleLabel->show();
        });
    }
    // Build (docs/design/WORKFLOW_DESIGN.md §3.1; it was "Programming"): makes the
    // show's palettes, effects, scenes and collections.
    addTab(w, ItemIcons::buildIcon(), tr("Build"));   // a hard hat
    // The Show Tree beside Build (docs/design/SHOW_TREE_DESIGN.md D2): writing a show as
    // one tree of cue lists, cues and layers -- what Build made, in order.
    {
        ShowTreeView *tree = new ShowTreeView(m_tab, m_doc);
        // W3: a cue opens in Build's Workbench, docked in the tree.
        tree->setWorkbenchLender(
            [buildTab]() -> Workbench * { return buildTab.isNull() ? nullptr : buildTab->lendWorkbench(); },
            [buildTab](Workbench *wb) {
                if (!buildTab.isNull())
                    buildTab->returnWorkbench(wb);
            });
        // Its programmer strip's Save Positions saves, as Build's does.
        connect(tree->programmerStrip(), &ProgrammerStrip::requestSave, this, &App::slotFileSave);
        /* A board's Show Tree mode (XTOUCH_RUN_MODES.md phase 2): its jog moves
           the tree's selection, SEL opens a layer in the Workbench, SAVE saves. */
        if (BoardTransport *bt = m_doc->controlMap() != nullptr ? m_doc->controlMap()->transport() : nullptr)
        {
            QPointer<ShowTreeView> t(tree);
            BoardTransport::EditHandler h;
            h.showCue = [t](quint32 cueId) {
                if (!t.isNull())
                    t->selectNode(cueId);
            };
            // Own layers and layers carried in alike (bench walk XB14, 12-20).
            h.openLayer = [t](quint32 cueId, quint32 layerId) {
                if (!t.isNull())
                    t->openLayerForBoard(cueId, layerId);
            };
            h.openLayerId = [t]() -> quint32 {
                return t.isNull() ? ShowTree::invalidId() : t->boardOpenLayer();
            };
            QPointer<App> self(this);
            h.save = [self](QString *why) {
                if (self.isNull())
                    return false;
                const bool ok = self->slotFileSave() == QFile::NoError && !self->m_doc->isModified();
                if (!ok && why != nullptr)
                    *why = tr("the show was not saved (see the window)");
                return ok;
            };
            // ▼ past a layer's lights: its effect's settings on the faders, as its page lists them.
            Doc *doc = m_doc;
            h.effectSettings = [doc](quint32 cueId, quint32 layerId) {
                return EffectRowsBoard::settings(doc, cueId, layerId);
            };
            h.setEffectSetting = [doc](quint32 cueId, quint32 layerId, const QString &key, const QString &param,
                                       double value) {
                return EffectRowsBoard::set(doc, cueId, layerId, key, param, value);
            };
            h.effectChoices = [doc](quint32 cueId, quint32 layerId, int *current) {
                return EffectRowsBoard::choices(doc, cueId, layerId, current);
            };
            h.chooseEffect = [doc](quint32 cueId, quint32 layerId, int index) {
                return EffectRowsBoard::choose(doc, cueId, layerId, index);
            };
            h.effectName = [doc](quint32 cueId, quint32 layerId) {
                return EffectRowsBoard::effectName(doc, cueId, layerId);
            };
            bt->setEditHandler(h);
            /* A command half typed, in the tree or in Build: SEL and the jog
               go into its line (UX-92, CommandClicks). */
            auto typing = [t, buildTab]() -> CommandClicks * {
                if (!t.isNull() && t->commandClicks()->isActive())
                    return t->commandClicks();
                BuildCommandBar *bar = buildTab.isNull() ? nullptr : buildTab->commandBar();
                return bar != nullptr && bar->clicks()->isActive() ? bar->clicks() : nullptr;
            };
            auto ways = [buildTab](const CommandClicks *clicks, const BoardTransport::StripItem &item) {
                // A row of the Workbench that is no cue's: a scene, an effect.
                const Workbench *bench = item.row < 0 || buildTab.isNull() ? nullptr : buildTab->workbench();
                if (bench == nullptr || bench->stack() == nullptr)
                    return clicks->stripWays(item);
                return clicks->functionWays(bench->stack()->layers().value(item.row).functionId);
            };
            BoardTransport::TypingHandler typed;
            typed.active = [typing]() { return typing() != nullptr; };
            typed.fits = [typing, ways](const BoardTransport::StripItem &item) {
                const CommandClicks *clicks = typing();
                return clicks != nullptr && clicks->fits(ways(clicks, item));
            };
            typed.put = [typing, ways](const BoardTransport::StripItem &item) {
                CommandClicks *clicks = typing();
                if (clicks == nullptr)
                    return QString();
                clicks->put(ways(clicks, item));
                return clicks->said();
            };
            typed.step = [typing](int steps) {
                if (CommandClicks *clicks = typing())
                    clicks->step(steps);
            };
            bt->setTypingHandler(typed);
            connect(tree->commandClicks(), &CommandClicks::changed, bt, &BoardTransport::typingChanged);
            if (!buildTab.isNull() && buildTab->commandBar() != nullptr)
                connect(buildTab->commandBar()->clicks(), &CommandClicks::changed, bt, &BoardTransport::typingChanged);
        }
        w = tree;
    }
    addTab(w, ItemIcons::showTreeIcon(), tr("Show Tree"));
    w = new ShowManager(m_tab, m_doc);
    // Its viewer's own window shares this window's menu bar (Put Back).
    static_cast<ShowManager *>(w)->viewerDock()->setWindowParent(this);
    addTab(w, QIcon(":/show.png"), tr("Shows"));
    w = new VirtualConsole(m_tab, m_doc);
    // A show's Grand Master on a button is dropped as it loads (Q368): said in the footer.
    connect(static_cast<VirtualConsole *>(w), &VirtualConsole::grandMasterDropped, this,
            [this](const QString &why) { FooterBar::problem(this, why, 12000); });
    addTab(w, QIcon(":/virtualconsole.png"), tr("Virtual Console"));
    w = new SimpleDesk(m_tab, m_doc);
    addTab(w, QIcon(":/slidermatrix.png"), tr("Simple Desk"));
    /* The cue runner's full-screen home (docs/design/SHOW_TREE_DESIGN.md §6B, D26):
       the operator's view -- big targets, keyboard GO, nothing to bump. It
       follows the current production; the Cue Runner VC widget is its
       other home. */
    w = new CueRunner(m_doc, CueRunner::Full, m_tab);
    w->setObjectName(QStringLiteral("runTab"));
    connect(static_cast<CueRunner *>(w), &CueRunner::said, this, [this](const QString &text) {
        statusBar()->showMessage(text, 8000);
    });
    // The Show Tree's list ▸ Rehearse…: on the Run tab, which hosts it.
    ShowTreeView::setListRehearser([this, run = QPointer<CueRunner>(static_cast<CueRunner *>(w))](quint32 listId) {
        if (run.isNull())
            return false;
        showContext(tr("Run"));
        return run->rehearseList(listId);
    });
    addTab(w, ItemIcons::runIcon(), tr("Run"));
    /* The view (View ▸ Workspace): qlcconsole until a show says otherwise
       (Classic, for someone who said new shows start there). Functions has
       no tab in it (board Q32): Window → Functions switches to a view that
       has the stock Functions tab (Q73). */
    m_customTabs.clear();
    /* The show's features (Q293): all on for a new show, Blocking apart; a
       switch puts its chips, menu items and pages away or back at once. */
    ShowFeatures::instance()->restoreDefaults(nullptr);
    connect(ShowFeatures::instance(), &ShowFeatures::changed, this, &App::applyShowFeatures,
            Qt::UniqueConnection);
    /* The show's level (Q249): Standard for a new show; a change puts the
       tabs, menus and chip right at once, and a hidden item's switch path
       speaks in the notice line. */
    ShowLevel::instance()->resetForShow();
    m_classicAllowed = false;
    connect(ShowLevel::instance(), &ShowLevel::changed, this, &App::applyShowLevel,
            Qt::UniqueConnection);
    connect(ShowLevel::instance(), &ShowLevel::switchOffered, this, &App::offerLevelSwitch,
            Qt::UniqueConnection);
    connect(ShowLevel::instance(), &ShowLevel::switchRequested, this, &App::requestLevel,
            Qt::UniqueConnection);
    setWorkspaceView(newShowView(), false);
    // Load and apply the tab label mode preference.
    {
        QSettings settings;
        m_tabLabelMode = settings.value(SETTINGS_TAB_LABEL_MODE, TabAuto).toInt();
    }
    applyTabLabelMode();

    // Theme is loaded/applied earlier now, in App::startup() before this
    // window and the StartupWindow are constructed -- see the comment
    // there. Nothing to do here anymore.

    // Load the footer load/power/GM chip visibility preferences (View menu).
    {
        QSettings settings;
        // Engine Load is a diagnostic: off unless asked for (Q88).
        m_showFooterLoad = settings.value(SETTINGS_SHOW_FOOTER_LOAD, false).toBool();
        m_showFooterPower = settings.value(SETTINGS_SHOW_FOOTER_POWER, true).toBool();
        m_showFooterGM = settings.value(SETTINGS_SHOW_FOOTER_GM, true).toBool();
        m_showFooterSpeed = settings.value(SETTINGS_SHOW_FOOTER_SPEED, true).toBool();
        const QStringList hidden = settings.value(SETTINGS_FOOTER_HIDDEN).toStringList();
        for (const QString &id : hidden)
            if (const FooterIcons::Entry *e = FooterIcons::find(id))
                if (!e->locked && e->legacyChip < 0)
                    m_footerHidden.insert(id);
    }

    if (m_startupWindow != NULL)
        m_startupWindow->beginStep(tr("Finalizing UI"));

    // Build the native menu bar now that the workspace tabs exist, so the
    // View menu can offer accurate "jump to tab" entries.
    initMenuBar();
    initTips();

    /* Shift-click a tab: its view in a window of its own (eventFilter()). It
       was a double-click, which broke views out by accident. */
    m_tab->tabBar()->installEventFilter(this);
    m_tab->installEventFilter(this);    // Auto tab labels follow its width
    connect(m_tab, SIGNAL(currentChanged(int)), this, SLOT(slotTabChanged(int)));
    // The tab on show lends its own tools to the top bar.
    if (m_mainBar != NULL)
        m_mainBar->hostTabTools(m_tab->currentWidget());

    // Listen to blackout changes and toggle m_controlBlackoutAction
    connect(m_doc->inputOutputMap(), SIGNAL(blackoutChanged(bool)), this, SLOT(slotBlackoutChanged(bool)));
    connect(m_doc->inputOutputMap(), SIGNAL(outputInhibitedChanged(bool)), this, SLOT(slotOutputInhibitedChanged(bool)));
    /* A patch kept offline reconnected (its network appeared): the footer
       notice has to drop it without waiting for the next mode change. */
    connect(m_doc->inputOutputMap(), &InputOutputMap::offlinePatchesChanged,
            this, [this]() { updateOutputReadiness(); updateRigNetworkFooter(); });
    /* A controller (or MIDI surface) patched as an input coming and going:
       said in the notice line, and in the footer while it is away. */
    m_inputNotices = new InputDeviceNotices(m_doc, this);
    /* A controller whose stick rests off the middle (a worn stick): the
       notice line says so once, with Centre Sticks. (The plugins are
       loaded by now: initDoc().) */
    foreach (QLCIOPlugin *plugin, m_doc->ioPluginCache()->plugins())
        m_inputNotices->watchSticks(plugin);
    /* Settings ▸ Performance: full speed during Operate (no App Nap / power
       throttling), and a footer entry when this computer isn't set up for
       steady DMX timing then */
    new SystemTuning(m_doc, this);
    ShowStatus::instance()->setAction(SystemTuning::statusKey(), tr("Open Settings ▸ Performance"),
        [this](QWidget *, const QVariantList &) { openSettings(QStringLiteral("performance")); });
    connect(m_inputNotices, &InputDeviceNotices::notice,
            this, &App::showInputDeviceNotice);
    // It is all right again before anyone saw it: nothing left to see.
    connect(m_inputNotices, &InputDeviceNotices::resolved, this, [this](const QString &text) {
        const QList<MessageLog::Entry> said = MessageLog::instance()->entries();
        for (const MessageLog::Entry &e : said)
            if (e.problem && !e.seen && e.text == text)
            {
                const bool standing = e.id == m_noticeProblem;
                MessageLog::instance()->markSeen(e.id);
                if (standing)
                    hideViewNotice();
            }
    });
    // Lights added to a fixture group cues use: said, with Undo.
    GroupEdits::setNotice([app = QPointer<App>(this)](const QString &text, const std::function<void()> &undo,
                                                      const QString &other, const std::function<void()> &doOther) {
        if (app.isNull())
            return;
        if (!undo)
            app->showViewNotice(text, QString(), std::function<void()>());
        else
            app->showViewNotice(text, tr("Undo"), [app, undo]() {
                if (!app.isNull())
                    app->hideViewNotice();
                undo();
            }, other, doOther);
    });
    /* After a sleep: "Slept 40 s, finding devices…" while they come back
       (phase R); each one back, or not, is said as usual after it. */
    if (m_doc->programmer() != nullptr && m_doc->programmer()->controllerKeepAlive() != nullptr)
        connect(m_doc->programmer()->controllerKeepAlive(), &ControllerKeepAlive::woke,
                m_inputNotices, &InputDeviceNotices::noteWake);
    /* Another pad where the show's is missing: one click uses it here and
       remembers it with the show (controller slots). */
    connect(m_inputNotices, &InputDeviceNotices::stickOffer, this,
            [this](const QString &text, const QString &button, QLCIOPlugin *plugin, quint32 input) {
        QPointer<QLCIOPlugin> p(plugin);
        showViewNotice(text, button, [this, p, input]() {
            hideViewNotice();
            m_inputNotices->centreSticks(p.data(), input);
        });
    });
    /* A new board came online where the one that held this computer's GO,
       Back, STOP and Grand Master is gone: they moved to it, said once in
       the notice line, with Undo (nothing is blocked, nothing to unmap). */
    if (DeskRecord *desk = m_doc->deskRecord())
        connect(desk, &DeskRecord::cutOver, this, [this](const QString &text) {
            /* One Undo for the whole set-up: this notice replaced the board's
               "ready" one, so it hands the roles back and, when the board
               was set up by itself, undoes that set-up too. */
            const QString shownFor = m_doc->deskRecord() != nullptr ? m_doc->deskRecord()->cutOverIdentity() : QString();
            showViewNotice(text, tr("Undo"), [this, shownFor]() {
                hideViewNotice();
                DeskRecord *d = m_doc->deskRecord();
                // A notice gone stale (a newer board cut over since) undoes nothing.
                if (d == nullptr || shownFor.isEmpty() || d->cutOverIdentity() != shownFor)
                    return;
                quint32 setUp = UINT_MAX;
                SurfaceSetup *ss = m_doc->surfaceSetup();
                if (ss != nullptr)
                    for (quint32 u : ss->autoPatch()->patchedUniverses())
                        if (d->identityOfUniverse(u) == shownFor)
                            setUp = u;
                // Locked desk: nothing is undone, and the board stays as it is.
                if (d->undoCutOver() && setUp != UINT_MAX)
                    ss->autoPatch()->undo(setUp);
            });
        });
    /* A known board plugged in is set up by itself (SurfaceAutoPatch):
       "Akai APC40 mkII ready on universe 5", with Undo. A port many boxes
       share (the MaizeDMX's "USB2.0-MIDI") is asked about, once. */
    if (SurfaceSetup *ss = m_doc->surfaceSetup())
    {
        /* The Board Log on disk, a file a board a run (not in the tests'
           offscreen runs, which would fill the real folder). */
        if (QGuiApplication::platformName() != QLatin1String("offscreen") || qEnvironmentVariableIsSet("QLC_BOARDLOG_DIR"))
            ss->boardLog()->startFileLog();
        SurfaceAutoPatch *ap = ss->autoPatch();
        connect(ap, &SurfaceAutoPatch::autoPatched, this,
                [this, ap](quint32 universe, const QString &profile, const QString &) {
            showViewNotice(tr("%1 ready on universe %2").arg(SurfaceLayout::boardName(profile)).arg(universe + 1), tr("Undo"),
                           [this, ap, universe]() {
                hideViewNotice();
                ap->undo(universe);
            });
            /* Keys that do other jobs here than the names printed beside them
               (the X-Touch's F-keys): offer label strips, once a computer, after
               the board has settled (not in the tests' offscreen runs). */
            if (QGuiApplication::platformName() != QLatin1String("offscreen"))
                QTimer::singleShot(3000, this, [this, universe]() {
                    InputPatch *ip = m_doc->inputOutputMap()->inputPatch(universe);
                    if (ip != nullptr && ip->isPatched())
                        LabelStripOffer::offer(m_doc, universe, ip->profileName(), this);
                });
        });
        /* A show opened: a board whose printed label strips no longer say
           what its keys do here (the show gave a key another job) is offered
           new ones, the changed rows only (LabelStripOffer::changes()). */
        connect(m_doc, &Doc::loaded, this, [this]() {
            if (QGuiApplication::platformName() == QLatin1String("offscreen"))
                return;
            QTimer::singleShot(3000, this, [this]() {
                InputOutputMap *iom = m_doc->inputOutputMap();
                for (quint32 u = 0; u < iom->universesCount(); ++u)
                {
                    InputPatch *ip = iom->inputPatch(u);
                    if (ip != nullptr && ip->isPatched() && !LabelStripOffer::due(ip->profileName()))
                        LabelStripOffer::offer(m_doc, u, ip->profileName(), this);
                }
            });
        });
        // An unplugged board taken out of the show (the footer chip's list): Undo puts it back.
        connect(ap, &SurfaceAutoPatch::boardRemoved, this,
                [this, ap](quint32 universe, const QString &name) {
            showViewNotice(tr("%1 removed from this show").arg(name), tr("Undo"), [this, ap, universe]() {
                hideViewNotice();
                ap->undoRemove(universe);
            });
        });
        /* An older show that set a board's other port up as a board (the
           X-Touch's EXT, its DIN jacks): put right on load, said once. After
           the load's own lines, so it is not covered at once. */
        connect(ap, &SurfaceAutoPatch::otherPortMoved, this, [this](const QString &what) {
            QTimer::singleShot(0, this, [this, what]() { statusBar()->showMessage(what, 20000); });
        });
        // A board back with a wrong patch, put right: "PMJ Blackout X1: feedback
        // repaired to its own port", with Undo (it is then left as it is).
        connect(ap, &SurfaceAutoPatch::repaired, this,
                [this, ap](quint32 universe, const QString &profile, const QString &what) {
            showViewNotice(tr("%1: %2").arg(SurfaceLayout::boardName(profile), what), tr("Undo"), [this, ap, universe]() {
                hideViewNotice();
                ap->undoRepair(universe);
            });
        });
        // A game pad plugged in: the pad, no click. "DUALSHOCK 4 ready as the pad".
        connect(ap, &SurfaceAutoPatch::padPatched, this,
                [this, ap](quint32 universe, const QString &name, const QString &) {
            showViewNotice(tr("%1 ready as the pad").arg(name), tr("Undo"), [this, ap, universe]() {
                hideViewNotice();
                ap->undo(universe);
            });
        });
        connect(ap, &SurfaceAutoPatch::askToUse, this,
                [this, ap](const QString &plugin, const QString &device, const QString &profile) {
            showViewNotice(tr("%1: is this a %2?").arg(device, SurfaceLayout::boardName(profile)), tr("Use It"),
                           [this, ap, plugin, device, profile]() {
                hideViewNotice();
                ap->useAs(m_doc->ioPluginCache()->plugin(plugin), device, profile);
            });
        });
        // A board this computer has not seen: "Set up APC40 on this computer?" (board Q398 A).
        /* (Not in the tests' offscreen runs, whose boards are all new: a test turns it on to see the window.) */
        ap->setAskForNewBoards(QGuiApplication::platformName() != QLatin1String("offscreen"));
        connect(ap, &SurfaceAutoPatch::newBoard, this,
                [this](const QString &plugin, const QString &device, const QString &profile, const QStringList &layouts) {
            NewBoardDialog::ask(m_doc, this, plugin, device, profile, layouts);
        });
        // After the start-up show has loaded (Doc::loaded scans again then).
        QTimer::singleShot(1500, ap, [ap]() { ap->setEnabled(true); });
    }
    connect(m_inputNotices, &InputDeviceNotices::offer, this,
            [this](const QString &text, const QString &button, quint32 universe,
                   const QString &plugin, const QString &device) {
        showViewNotice(text, button, [this, universe, plugin, device]() {
            hideViewNotice();
            m_inputNotices->adopt(universe, plugin, device);
        });
    });

    // Listen to DMX value changes and update each Fixture values array
    connect(m_doc->inputOutputMap(), SIGNAL(universeWritten(quint32, const QByteArray&)),
            this, SLOT(slotUniverseWritten(quint32, const QByteArray&)));

    /* Stop All is never greyed (the e-stop always works): levels held with
       nothing running -- a Simple Desk level, a VC Level slider, a Show-only
       channel -- are what it is for too; each lets go on the stop
       (CONTROL_SURFACES_EVAL §2). */
    m_controlPanicAction->setEnabled(true);

    // Start up in non-modified state
    m_doc->resetModified();

#if defined(WIN32) || defined(Q_OS_WIN)
    HotPlugMonitor::setWinId(winId());
    
    // When on Windows 11, disable system timer resolution throttling when
    // app is minimised, occluded, etc.
    disableTimerResolutionThrottling();
#endif

    this->setStyleSheet(AppUtil::getStyleSheet("MAIN"));

    m_videoProvider = new VideoProvider(m_doc, this);

    // Which of its connections send DMX is this machine's choice: every one
    // unless turned off in Settings. (The networks come with the show.)
    m_doc->inputOutputMap()->setConnectionsOff(QSettings().value(connectionsOffSettingKey()).toStringList());

    // Initialize status bar
    initStatusBar();
    // The level again now the menus and the status bar are there (the one
    // setWorkspaceView() applied ran before them: no level ticked, the Grand
    // Master box not yet on the never-hidden list).
    applyShowLevel();

    // The show controls: top bar (default) or status bar. After the status
    // bar, which the second puts them in.
    m_showControlsPlacement = QSettings().value(showControlsPlacementKey(),
                                                ShowControlsInTopBar).toInt();
    applyShowControlsPlacement();

    // Initialize autosave
    initAutosave();

    // QLC_FSPOT_PROBE=1: the follow spot's stick, said once a second.
    if (qEnvironmentVariableIntValue("QLC_FSPOT_PROBE") == 1)
        startFollowSpotProbe();

    oneActionPerPress();
}

void App::oneActionPerPress()
{
    // Undo, Redo and a zoom go on while their keys are held.
    QList<QKeySequence> walk = QKeySequence::keyBindings(QKeySequence::Undo) + QKeySequence::keyBindings(QKeySequence::Redo)
            + QKeySequence::keyBindings(QKeySequence::ZoomIn) + QKeySequence::keyBindings(QKeySequence::ZoomOut);
    walk << QKeySequence(Qt::CTRL | Qt::Key_Left) << QKeySequence(Qt::CTRL | Qt::Key_Right);
    // Every other one is done once: ⌘1 held down made a scene for each repeat,
    // and a lock went on and off.
    for (QAction *action : findChildren<QAction *>())
        if (!walk.contains(action->shortcut()))
            action->setAutoRepeat(false);
}

void App::startFollowSpotProbe()
{
    /* For checking a real controller on a real machine (offscreen, a copy
       of the show): which controllers the input plugins list, which one is
       patched where, which the follow spot takes as its stick, what the
       footer says and where the follow spot's lights point -- to stderr,
       once a second. QLC_FSPOT_PROBE_GO=1.1.2 also GOes that cue a moment
       after the show is open, so a follow spot is on. */
    QTimer *probe = new QTimer(this);
    probe->setInterval(1000);
    const qint64 started = SteadyClock::ms();
    const QString goCue = qEnvironmentVariable("QLC_FSPOT_PROBE_GO");
    connect(probe, &QTimer::timeout, this, [this, started, goCue]() {
        const qint64 t = (SteadyClock::ms() - started) / 1000;
        if (!goCue.isEmpty() && t == 3)
        {
            ShowControl::Request go;
            go.command = ShowControl::Go;
            go.cue = goCue;
            const bool ok = runCommand(go, ShowControl::RouteRunTab);
            fprintf(stderr, "[fspot-probe] GO %s: %s\n", qPrintable(goCue), ok ? "ok" : "refused");
        }
        ProgrammerController *pc = m_doc->programmer();
        InputOutputMap *iom = m_doc->inputOutputMap();
        if (pc == nullptr || iom == nullptr)
            return;
        QString chip = m_statusFollowLabel != nullptr && m_statusFollowLabel->isVisible()
                       ? m_statusFollowLabel->text() : QStringLiteral("(hidden: no follow spot on)");
        chip.remove(QRegularExpression(QStringLiteral("<[^>]*>")));
        QStringList lines;
        lines << QStringLiteral("t=%1s chip=\"%2\"").arg(t).arg(chip.trimmed());
        lines << QStringLiteral("  status=\"%1\"").arg(pc->followSpotStatusText());
        lines << QStringLiteral("  stick=\"%1\" pan=%2 tilt=%3 fromProfile=%4")
                     .arg(pc->followSpotStickName(), pc->panAxisLabel(), pc->tiltAxisLabel())
                     .arg(pc->isBoundFromProfile() ? "yes" : "no");
        QStringList plugins;
        for (QLCIOPlugin *plugin : m_doc->ioPluginCache()->plugins())
            if (plugin->capabilities() & QLCIOPlugin::Input)
                plugins << QStringLiteral("%1 (%2 inputs)").arg(plugin->name()).arg(plugin->inputs().size());
        lines << QStringLiteral("  input plugins: %1").arg(plugins.isEmpty() ? QStringLiteral("none")
                                                                          : plugins.join(QStringLiteral(", ")));
        for (QLCIOPlugin *plugin : m_doc->ioPluginCache()->plugins())
        {
            if (!(plugin->capabilities() & QLCIOPlugin::Input) || plugin->name() != QLatin1String("HID"))
                continue;
            const QStringList ins = plugin->inputs();
            for (int i = 0; i < ins.size(); ++i)
                lines << QStringLiteral("  HID input %1: \"%2\" kind=%3 pan-slot=%4 tilt-slot=%5")
                             .arg(i).arg(ins.at(i), plugin->inputDeviceKind(quint32(i)))
                             .arg(plugin->inputAxisForSlot(quint32(i), QStringLiteral("pan")))
                             .arg(plugin->inputAxisForSlot(quint32(i), QStringLiteral("tilt")));
        }
        for (quint32 u = 0; u < iom->universesCount(); ++u)
        {
            InputPatch *ip = iom->inputPatch(u);
            if (ip == nullptr || !ip->isPatched())
                continue;
            lines << QStringLiteral("  universe %1 \"%2\": input %3 line %4 \"%5\" profile=%6")
                         .arg(u + 1).arg(iom->getUniverseNameByIndex(int(u)), ip->pluginName()).arg(ip->input())
                         .arg(ip->inputName(), ip->profileName());
        }
        // Where the follow spot's lights point.
        const ProgrammerController::FollowSpotStatus st = pc->followSpotStatus();
        if (const Scene *scene = qobject_cast<const Scene *>(m_doc->function(st.sceneId)))
        {
            QList<quint32> fixtures = scene->fixtures();
            for (quint32 gid : scene->fixtureGroups())
                if (const FixtureGroup *g = m_doc->fixtureGroup(gid))
                    fixtures += g->fixtureList();
            QStringList dmx;
            QList<Universe *> ua = iom->claimUniverses();
            for (quint32 fid : fixtures)
            {
                const Fixture *f = m_doc->fixture(fid);
                if (f == nullptr || int(f->universe()) >= ua.size())
                    continue;
                const QByteArray v = ua.at(int(f->universe()))->preGMValues();
                const quint32 p = f->channelNumber(QLCChannel::Pan, QLCChannel::MSB);
                const quint32 tl = f->channelNumber(QLCChannel::Tilt, QLCChannel::MSB);
                auto at = [&](quint32 ch) {
                    return ch == QLCChannel::invalid() || int(f->address() + ch) >= v.size()
                           ? -1 : int(uchar(v.at(int(f->address() + ch))));
                };
                dmx << QStringLiteral("%1 pan %2 tilt %3").arg(f->name()).arg(at(p)).arg(at(tl));
            }
            iom->releaseUniverses(false);
            lines << QStringLiteral("  %1: %2").arg(scene->name(), dmx.join(QStringLiteral(" | ")));
        }
        if (st.targetId != UINT_MAX && m_doc->monitorProperties() != nullptr)
            if (const StageTarget *tg = m_doc->monitorProperties()->stageTarget(st.targetId))
            {
                const QVector3D at = tg->positionIn(m_doc->monitorProperties()->liveBlocking());
                lines << QStringLiteral("  subject %1 at x=%2 y=%3 z=%4").arg(tg->name())
                             .arg(double(at.x()), 0, 'f', 2).arg(double(at.y()), 0, 'f', 2)
                             .arg(double(at.z()), 0, 'f', 2);
            }
        fprintf(stderr, "[fspot-probe] %s\n", qPrintable(lines.join(QStringLiteral("\n[fspot-probe] "))));
        fflush(stderr);
    });
    probe->start();
}

void App::setActiveWindow(const QString& name)
{
    if (name.isEmpty() == true)
        return;
    // A show saved with the Functions tab in front: there, when this view
    // has it; a view without it isn't switched just by opening a show.
    if (name == QLatin1String(FunctionManager::staticMetaObject.className()))
    {
        /* A level that hides it (Student) opens the show quietly: no notice,
           no Switch button, one line in the footer saying why. */
        if (levelHiddenTabs().contains(tr("Functions")))
        {
            const QStringList all = workspaceViewTabs(EverythingView), keys = tabKeys();
            const QString key = keys.value(all.indexOf(tr("Functions")));
            for (const LevelRegistry::Row &r : LevelRegistry::rows())
                if (r.treatment == ShowLevel::Tab && r.tab == key)
                {
                    statusBar()->showMessage(tr("This show was saved on Functions, which is at the %1 level.")
                                                 .arg(ShowLevel::name(r.level)), 8000);
                    break;
                }
            return;
        }
        if (m_functionsWindowShown)
            showContext(tr("Functions"));
        return;
    }

    for (int i = 0; i < m_tab->count(); i++)
    {
        QWidget* widget = m_tab->widget(i);
        if (widget != NULL && widget->metaObject()->className() == name)
        {
            m_tab->setCurrentIndex(i);
            break;
        }
    }
}

#if defined(WIN32) || defined(Q_OS_WIN)
/* Qt 6 takes the result as qintptr*. Declared with Qt 5's long* this never
   overrode anything, so WM_DEVICECHANGE never reached HotPlugMonitor and a
   USB device plugged in after launch went unnoticed on Windows. */
bool App::nativeEvent(const QByteArray &eventType, void *message, qintptr *result)
{
    Q_UNUSED(eventType)
    long res = 0;
    const bool handled = HotPlugMonitor::parseWinEvent(message, &res);
    if (handled && result != NULL)
        *result = res;
    return handled;
}

void App::disableTimerResolutionThrottling()
{
    // On Windows 11, we want it to always honour system timer resolution requests,
    // because otherwise by default when an application is minimised, or otherwise
    // non-visible or non-audible to the end-user, Windows may ignore timer
    // resolution requests and not give a higher resolution than the default system
    // timer resolution (typically 15.625 ms).
    
    // Note: we must resolve the SetProcessInformation API function at run-time
    // because it does not exist prior to Windows 8. On supported Windows versions
    // earlier than 11, the call to SetProcessInformation will just fail, which we
    // can ignore.
    
    HMODULE hKernel32 = LoadLibrary(L"kernel32.dll");
    Q_ASSERT(hKernel32 != NULL); // Shouldn't ever fail because kernel32 already loaded into every process

    // Extra void* cast to avoid -Wcast-function-type warning.
    SetProcessInformationType pfnSetProcessInformation = (SetProcessInformationType)(void *)GetProcAddress(hKernel32, "SetProcessInformation");

    if (pfnSetProcessInformation != NULL)
    {
        PROCESS_POWER_THROTTLING_STATE pwrState = {
                .Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION,
                .ControlMask = PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION,
                .StateMask = 0 // Disables timer resolution throttling
        };

        if (!pfnSetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &pwrState, sizeof(pwrState)))
        {
            qWarning() << Q_FUNC_INFO << "SetProcessInformation() failed with error" << GetLastError() << "(ignore if Windows version < 11)";
        }
    }
    else
    {
        qDebug() << Q_FUNC_INFO << "SetProcessInformation() API does not exist on this version of Windows";
    }
}
#endif

bool App::event(QEvent *event)
{
    // A menu item's hint: the footer's, and no message (FooterBar::showTip()).
    if (event->type() == QEvent::StatusTip)
        if (FooterBar *bar = qobject_cast<FooterBar *>(statusBar()))
        {
            bar->showTip(static_cast<QStatusTipEvent *>(event)->tip());
            return true;
        }
    const bool done = QMainWindow::event(event);
    // The first time in front, Qt gives the keyboard to whatever comes first.
    if (event->type() == QEvent::WindowActivate && !m_keyboardPlaced)
    {
        m_keyboardPlaced = true;
        keepKeyboardOnPageSoon();
    }
    return done;
}

/* The widget of @p page the keyboard starts in: where it was there last, or
   what the page says ("keyboardHome": the Show Tree's tree), else its first
   list. The Run tab keeps it itself: nothing there to bump, and Enter in its
   list puts a cue on standby. */
static QWidget *keyboardHome(QWidget *page, bool first)
{
    QWidget *last = page->focusWidget();
    if (!first && last != nullptr && last->isVisibleTo(page) && last->isEnabled())
        return last;
    QWidget *home = page->property("keyboardHome").value<QWidget *>();
    if (home != nullptr && home->isVisibleTo(page) && home->isEnabled())
        return home;
    if (qobject_cast<CueRunner *>(page) != nullptr)
        return page;
    const QList<QAbstractItemView *> lists = page->findChildren<QAbstractItemView *>();
    for (QAbstractItemView *list : lists)
        if (list->isVisibleTo(page) && list->isEnabled() && !list->isWindow()
            && (list->focusPolicy() & Qt::TabFocus) != 0)
            return list;
    return page;
}

/* What a key presses or changes: no place for the keyboard nobody put there. */
static bool isControl(const QWidget *w)
{
    return qobject_cast<const QAbstractButton *>(w) != nullptr || qobject_cast<const QComboBox *>(w) != nullptr
           || qobject_cast<const QAbstractSlider *>(w) != nullptr || qobject_cast<const QAbstractSpinBox *>(w) != nullptr;
}

void App::keepKeyboardOnPage()
{
    QWidget *page = m_tab == nullptr ? nullptr : m_tab->currentWidget();
    if (page == nullptr || !page->isVisible())
        return;
    /* This window's own, also while a dialog is in front: it comes back to
       it when that closes. */
    QWidget *has = focusWidget();
    // The first time a page shows, Qt gives it to the first control there
    // (on Run: the box that says what the list follows).
    const bool first = !page->property("keyboardPlaced").toBool();
    if (has != nullptr && has->isVisible())
    {
        QWidget *foot = statusBar();
        const bool aside = has == this || has == foot || foot->isAncestorOf(has)
                           || (m_mainBar != nullptr && (has == m_mainBar || m_mainBar->isAncestorOf(has)))
                           || (first && isControl(has) && page->isAncestorOf(has));
        if (!aside)
            return;     // on the page, in a panel beside it, or walking the tabs
    }
    page->setProperty("keyboardPlaced", true);
    keyboardHome(page, first)->setFocus(Qt::OtherFocusReason);
}

void App::keepKeyboardOnPageSoon()
{
    QTimer::singleShot(0, this, &App::keepKeyboardOnPage);
}

void App::closeEvent(QCloseEvent* e)
{
    // Saved already, and nobody there to answer (App::finishSignal()).
    const bool asks = !m_quitBySignal;
    if (asks && m_doc->mode() == Doc::Operate && m_doc->isKiosk() == false)
    {
        QMessageBox::warning(this,
                             tr("Cannot exit in Operate mode"),
                             tr("You must switch back to Design mode " \
                                "to close the application."));
        e->ignore();
        return;
    }

    if (m_doc->isKiosk() == false)
    {
        if (!asks || saveModifiedDoc(tr("Close")) == true)
        {
            e->accept();
            noteStuckControllersAtQuit();
            // A staged update goes in now that qlcconsole is quitting -- and
            // only if nothing is running (UpdateManager::aboutToQuit()). The
            // helper waits for this process to end: make sure it does, even
            // with a help or detached window still open.
            if (m_updateManager != nullptr
                && m_updateManager->aboutToQuit(m_restartForUpdate, fileName()))
            {
                QTimer::singleShot(0, qApp, &QCoreApplication::quit);
            }
        }
        else
        {
            e->ignore();
        }
    }
    else
    {
        if (asks && m_doc->isKiosk() == true)
        {
            const QMessageBox::StandardButton result =
                QMessageBox::warning(this, tr("Close"), tr("Close qlcconsole?"),
                                     QMessageBox::Close | QMessageBox::Cancel, QMessageBox::Close);
            if (result != QMessageBox::Close)
            {
                e->ignore();
                return;
            }
        }

        e->accept();
        noteStuckControllersAtQuit();
    }
}

bool App::noteStuckControllersAtQuit()
{
    /* A controller whose open is stuck in the system (dink, 0.4.10: a pad
       that switched USB mode): its call may never return, and then the
       process cannot finish exiting until the computer restarts. Nothing
       here waits for it -- it is only said. */
    QLCIOPlugin *hid = m_doc != NULL && m_doc->ioPluginCache() != NULL
                     ? m_doc->ioPluginCache()->plugin(QStringLiteral("HID")) : NULL;
    int stuck = 0;
    if (hid == NULL || QMetaObject::invokeMethod(hid, "openingCount", Qt::DirectConnection,
                                                 Q_RETURN_ARG(int, stuck)) == false
        || stuck <= 0)
        return false;
    qWarning() << Q_FUNC_INFO << stuck << "game controller(s) still stuck being opened:"
               << "the app may not finish quitting until the computer restarts";
#if defined(Q_OS_MACOS)
    FooterBar::problem(this, tr("A game controller is still stuck in macOS: qlcconsole may not "
                                "finish quitting until you restart this Mac."));
#else
    FooterBar::problem(this, tr("A game controller is still stuck in the system: qlcconsole may "
                                "not finish quitting until you restart this computer."));
#endif
    return true;
}

/*****************************************************************************
 * Progress dialog
 *****************************************************************************/

void App::createLoadProgressDialog(const QString& fileName)
{
    if (m_noGui == true)
        return;

    // Called during App::startup()'s own workspaceFile load too (loadXML()
    // doesn't know which case it's in) -- log into the still-open
    // StartupWindow instead of a second dialog, and let App::startup()
    // close that window itself once the load returns.
    if (m_startupWindow != NULL)
    {
        m_startupWindow->beginStep(tr("Loading workspace"));
        m_startupWindow->logDetail(QFileInfo(fileName).fileName());
        return;
    }

    if (m_loadProgressDialog != NULL)
        return;

    m_loadProgressDialog = new QProgressDialog(this);
    m_loadProgressDialog->setWindowModality(Qt::ApplicationModal);
    m_loadProgressDialog->setCancelButton(NULL);
    // Busy indicator, not a percentage: the number of fixtures/functions in a
    // workspace isn't known until the file has been parsed, and a made-up
    // percentage is worse than an honest spinner.
    m_loadProgressDialog->setRange(0, 0);
    m_loadProgressDialog->setMinimumDuration(0);
    m_loadProgressDialog->setLabelText(QString("<B>%1</B><BR/>%2")
                                       .arg(tr("Loading workspace"))
                                       .arg(QFileInfo(fileName).fileName()));
    m_loadProgressDialog->show();
    m_loadProgressDialog->raise();
    QApplication::processEvents();
}

void App::destroyLoadProgressDialog()
{
    // Nothing to close: this load ran under StartupWindow, which
    // App::startup() owns closing once loadXML() returns to it.
    if (m_startupWindow != NULL)
        return;

    delete m_loadProgressDialog;
    m_loadProgressDialog = NULL;
}

void App::slotLoadProgress(const QString& stage, int count)
{
    if (m_startupWindow != NULL)
    {
        m_startupWindow->logDetail(count > 0 ? QStringLiteral("%1 (%2)").arg(stage).arg(count)
                                              : stage);
        return;
    }

    if (m_loadProgressDialog == NULL)
        return;

    m_loadProgressDialog->setLabelText(QString("<B>%1</B><BR/>%2")
                                       .arg(stage)
                                       .arg(count));
    QApplication::processEvents();
}

/*****************************************************************************
 * Doc
 *****************************************************************************/

void App::clearDocument()
{
    m_showRootNew = false;      // a new show is on the usual root (Q419 C)
    m_preshowOffered = false;   // each show offers Before the House Opens (Q441)
    OutputCauses::instance()->forget();
    if (PreshowCheck *page = PreshowCheck::shared())
        page->offerOperate(nullptr);    // an offer made for the show closing goes with it
    // The show closes cleanly: nothing to resume of it.
    if (m_cueResume != nullptr)
        m_cueResume->showClosed();
    m_doc->masterTimer()->stop();
    if (m_blindEffects != nullptr)
        m_blindEffects->clear();
    VirtualConsole::instance()->resetContents();
    ShowManager::instance()->clearContents();
    m_doc->clearContents();
    applyUnitPreference(false);
    if (Monitor::instance() != NULL)
        Monitor::instance()->updateView();
    SimpleDesk::instance()->clearContents();
    m_doc->inputOutputMap()->resetUniverses();
    setFileName(QString());
    // What is beside the show closing is not the next one's to write over.
    m_copyRun = newCopyRun();
    m_recoveredCopy.clear();
    m_recoveredUnnamed = false;
    m_openedSave.clear();
    m_saveNotKeptSaid = false;
    m_damagedFile.clear();
    m_doc->setLoadedFromWeb(false);     // the next show says where it came from
    // A new show: the qlcconsole view, or Classic by the preference (a
    // loaded one sets its own, loadXML()).
    m_loadedCreator.clear();
    m_upgradeOfferMade = false;
    m_convertedFrom.clear();
    if (m_conversionTour != nullptr)
        m_conversionTour->withdraw();       // it counted the last show
    m_showTreeNoticeDismissed = false;
    m_webNoticePending.clear();         // of the show that is going
    hideViewNotice();
    if (m_inputNotices != nullptr)
        m_inputNotices->reset();
    m_filesNoticeOwed = false;
    m_customTabs.clear();
    m_putAwayCustom = PutAwayCustom();
    ShowFeatures::instance()->restoreDefaults(nullptr);
    // The level, and any PIN unlock with it, end with the show (Q342).
    ShowLevel::instance()->resetForShow();
    m_classicAllowed = false;
    setWorkspaceView(newShowView(), false);
    m_doc->resetModified();
    m_doc->inputOutputMap()->startUniverses();
    m_doc->masterTimer()->start();
    Tips::instance()->showOpened();     // the quiet start, for a new show
}

void App::applyUnitPreference(bool fromShow)
{
    MonitorProperties *mp = m_doc->monitorProperties();
    if (fromShow)
        MeasurementUnits::seedFromFirstShow(mp->gridUnits() == MonitorProperties::Feet);
    /* The show's own Units only said what its grid size was in; from here
       on it's the person's, and is saved that way. */
    mp->convertGridUnits(MonitorProperties::gridUnitsFor(MeasurementUnits::preferredLength()));
}

Doc *App::doc()
{
    return m_doc;
}

void App::connectConnectionsTab()
{
    InputOutputManager *io = InputOutputManager::instance();
    if (io == NULL)
        return;
    io->setShowControlListener(m_showControlListener);
    io->setLiveInputListener(m_liveInputListener);
    connect(io, &InputOutputManager::settingsRequested, this, [this](const QString &page) { openSettings(page); });
    connect(io, &InputOutputManager::virtualConsoleRequested, this, [this]() { showContext(tr("Virtual Console")); });
    // A Set Up… in Control ▸ Control Surfaces… whose place is in Connections (Web access, the patch).
    connect(io, &InputOutputManager::connectionsRequested, this, [this, io]() { switchToTabContaining(io); });
}

void App::initDoc()
{
    Q_ASSERT(m_doc == NULL);
    m_doc = new Doc(this);
    Tips::instance()->setDoc(m_doc);
    /* A board's first set-up leaves a key the show hears (a VC widget...) to
       the show: the lookup is there before any patch or show is read. */
    ConsoleJobsOffer::installTakenProvider(m_doc);

    connect(m_doc->testChannels(), &TestChannels::changed, this, &App::updateTestChip);
    connect(m_doc, SIGNAL(modified(bool)), this, SLOT(slotDocModified(bool)));
    connect(m_doc->showEmbedding(), &ShowEmbedding::changed, this,
            [this]() { AppUtil::updateShowEmbeddingStatus(m_doc); });
    connect(m_doc, SIGNAL(needAutosave()), this, SLOT(slotDocAutosave()));
    // Another computer changed the venues beside the show: said once the save's own notices are.
    connect(m_doc->programmer()->venueCorrections(), &VenueCorrections::otherVersionKept, this,
            [this](const QString &file) {
                QTimer::singleShot(0, this, [this, file]() {
                    showViewNotice(tr("Another computer changed this show's venues while it was open here. Its "
                                      "version is kept beside the show as %1.").arg(QFileInfo(file).fileName()),
                                   QString(), nullptr);
                });
            });
    connect(m_doc, SIGNAL(modeChanged(Doc::Mode)), this, SLOT(slotModeChanged(Doc::Mode)));
    connect(m_doc->operateSettings(), &ShowOperate::settingsChanged, this, &App::updateLiveEditActions);
    connect(m_doc->operateSettings(), &ShowOperate::settingsChanged, this, &App::applyTabLabelMode);
    connect(m_doc, SIGNAL(loadProgress(QString,int)), this, SLOT(slotLoadProgress(QString,int)));
    /* Which cue each list is on while the show runs, beside the autosave:
       after a crash the Run tab offers it back as standby (crash-resume-cue). */
    m_cueResume = new CueResume(m_doc, QString(), m_doc);
    /* What every hazard did, kept after the app closes (not in the tests'
       offscreen runs, which would fill the real folder). */
    if (QGuiApplication::platformName() != QLatin1String("offscreen") || qEnvironmentVariableIsSet("QLC_HAZARDLOG_DIR"))
        m_hazardRecord = new HazardRecord(m_doc, QString(), this);
    // Loaded, dismissed, or a GO took it away: its notice goes with it.
    connect(m_cueResume, &CueResume::offerChanged, this, &App::dropResumeNotice);
    connect(m_doc, &Doc::modeChanged, this, &App::dropResumeNotice);
    connect(m_doc, &Doc::modeChanged, this, &App::putAwayFilesNotice);
    // Computer keys bound in the Control Map (watching only while one is).
    new KeyTriggers(m_doc, this);
#ifdef QLC_AI_ASSIST
    // AI Assist (docs/design/AI_ASSIST.md): off by default, nothing made
    // until a question; torn down on entering Operate. Anything its audit
    // finds still alive there stays in the footer until back in Design.
    {
        AiAssist *ai = new AiAssist(m_doc, this);
        connect(ai, &AiAssist::resourceError, this, [](const QString &message) {
            ShowStatus::instance()->setStatus(QStringLiteral("ai.resources"), ShowStatus::Error,
                                              tr("AI Assist resources still active in Operate mode"), message);
        });
        connect(ai, &AiAssist::resourceErrorCleared, this, []() {
            ShowStatus::instance()->clearStatus(QStringLiteral("ai.resources"));
        });
        connect(ai, &AiAssist::settingsRequested, this, [this]() { openSettings(QStringLiteral("ai")); });
        // A change an MCP client proposed waits in the Show Tree's command
        // line: the footer says so wherever the operator is.
        connect(ai, &AiAssist::proposalChanged, this, [ai]() {
            if (ai->isExternalProposal())
                ShowStatus::instance()->setStatus(QStringLiteral("ai.mcp"), ShowStatus::Warning,
                                                  tr("An AI tool proposes %n change(s)", "", ai->proposal().count()),
                                                  tr("Nothing has changed yet. In the Show Tree's command line: Enter "
                                                     "applies them as one undo step, Esc discards them."));
            else
                ShowStatus::instance()->clearStatus(QStringLiteral("ai.mcp"));
        });
        // The MCP server (P3): off by default, this computer only, Design
        // only; it follows the settings and the mode itself.
        new McpServer(m_doc, this);
    }
#endif
    // Something the show asked for and was refused (a Script's
    // systemcommand, RC8): say so in the footer for a while. Queued: a
    // Script runs on the MasterTimer thread.
    connect(m_doc, &Doc::showActionRefused, this, [this](const QString &message) {
        qWarning().noquote() << message;
        setStatusMessage(message);
        QTimer::singleShot(15000, this, [this, message]() {
            if (m_statusMessage == message)
                clearStatusMessage();
        });
    }, Qt::QueuedConnection);

    /* Fixtures not patched, or whose definition says nothing about how much
       light they put out, go in the footer's "Not ready" list. Re-checked a
       moment after any fixture change -- a load or a bulk patch is hundreds
       of changes, and one check covers them all. */
    QTimer *fixtureReadiness = new QTimer(this);
    fixtureReadiness->setObjectName(QStringLiteral("fixtureReadinessTimer"));
    fixtureReadiness->setSingleShot(true);
    fixtureReadiness->setInterval(200);
    connect(fixtureReadiness, &QTimer::timeout, this, [this]() {
        AppUtil::updateFixtureReadiness(m_doc);
    });
    auto recheckFixtures = [fixtureReadiness]() { fixtureReadiness->start(); };
    connect(m_doc, &Doc::fixtureAdded, fixtureReadiness, recheckFixtures);
    // A modifier saved, or switched to this computer's: none missing now
    connect(m_doc->showEmbedding(), &ShowEmbedding::changed, fixtureReadiness, recheckFixtures);
    connect(m_doc, &Doc::fixtureRemoved, fixtureReadiness, recheckFixtures);
    connect(m_doc, &Doc::fixtureChanged, fixtureReadiness, recheckFixtures);
    connect(m_doc, &Doc::loaded, fixtureReadiness, recheckFixtures);
    /* And after a change to where a universe goes, made anywhere: an output
       given on Connections ▸ Devices left "1 universe with fixtures but no
       output" up until a fixture changed. */
    InputOutputMap *patch = m_doc->inputOutputMap();
    connect(patch, &InputOutputMap::outputPatchChanged, fixtureReadiness, recheckFixtures);
    connect(patch, &InputOutputMap::offlinePatchesChanged, fixtureReadiness, recheckFixtures);
    connect(patch, &InputOutputMap::universeAdded, fixtureReadiness, recheckFixtures);
    connect(patch, &InputOutputMap::universeRemoved, fixtureReadiness, recheckFixtures);

    /* A light buried in the stage (FIX-15): re-read a moment after any edit
       (a deck moved, a light dragged), never per frame. */
    QTimer *placementCheck = new QTimer(this);
    placementCheck->setObjectName(QStringLiteral("placementCheckTimer"));
    placementCheck->setSingleShot(true);
    placementCheck->setInterval(300);
    connect(placementCheck, &QTimer::timeout, this, [this]() {
        AppUtil::updatePlacementStatus(m_doc);
    });
    connect(m_doc, &Doc::modified, placementCheck, [placementCheck]() { placementCheck->start(); });
    connect(m_doc->monitorProperties(), &MonitorProperties::rigPropsChanged, placementCheck,
            [placementCheck]() { placementCheck->start(); });
    /* Definitions of the user's older than the current version of the same
       fixture: checked when a show has loaded (which of them it uses). */
    connect(m_doc, &Doc::loaded, this, [this]() {
        QTimer::singleShot(0, this, [this]() { AppUtil::updateDefinitionUpdatesStatus(m_doc); });
    });
    /* Script effects drop to 5 Hz in Design when no output reaches a
       device and nothing draws the output live (EffectScriptRunner::
       idleNow()): what draws it live is a rig view with Live on, or the
       plot, on screen. */
    EffectScriptRunner::setWatchedProbe([]() {
        if (StructureStudioView::anyLiveOnScreen())
            return true;
        const Monitor *plot = Monitor::instance();
        if (plot == nullptr || !plot->isVisible() || plot->visibleRegion().isEmpty())
            return false;
        const QWidget *top = plot->window();
        return top != nullptr && !top->isMinimized();
    });
    // An effect look that would not start: the footer, a moment later.
    if (m_doc->effectScriptRunner() != nullptr)
        connect(m_doc->effectScriptRunner(), &EffectScriptRunner::failuresChanged,
                fixtureReadiness, recheckFixtures);

    /* Each WLED read for whether it is set up the way this show drives it
       (WledConfigCheck): what does not match goes in the footer and on the
       fixture, with Fix on Device. Read again a moment after the show loads
       or a fixture changes (a patch, a mode), and every so often anyway. */
    WledConfigCheck *wledCheck = new WledConfigCheck(m_doc, this);

    /* WLEDs found on the network (mDNS): the Inventory's "found" rows, one
       right-click from patched, and a fixture whose WLED answers at a new
       IP. Not on the offscreen/minimal platforms (the tests, CI) unless
       QLC_WLED_DISCOVERY=1: nothing there to find, nobody to patch it. */
    WledDiscovery *wledDiscovery = new WledDiscovery(m_doc, this);
    {
        const QString platform = QGuiApplication::platformName();
        if ((platform != QLatin1String("offscreen") && platform != QLatin1String("minimal"))
            || qEnvironmentVariableIntValue("QLC_WLED_DISCOVERY") == 1)
            QTimer::singleShot(2000, wledDiscovery, &WledDiscovery::start);
        if (FixtureManager *fm = FixtureManager::instance())
            connect(wledDiscovery, &WledDiscovery::changed, fm, &FixtureManager::updateView,
                    Qt::UniqueConnection);
    }

    /* Cues fired from outside (QLab): OSC on a port of our own, MSC on a
       patched MIDI input (docs/design/SHOW_CONTROL_DESIGN.md). */
    m_showControlListener = new ShowControlListener(m_doc, this);

    /* Numbers other apps send while the show runs (a mixer's levels), on a
       port of their own (docs/design/LIVE_INPUTS.md). */
    m_liveInputListener = new LiveInputListener(m_doc, this);
    // Their page in Connections is given them once it is made: connectConnectionsTab().

    /* Web access the show asked for and couldn't have (its port in use):
       in the footer until it runs or is turned off ("webaccess.port", one of
       OutputCauses': with the show's network away, that is why). */
    connect(m_doc->webAccess(), &ShowWebAccess::statusChanged, this, &App::updateOutputReadiness);
    /* A crew network set (Settings ▸ Web Pages ▸ Phones join) that this computer is not on:
       the phones cannot reach their pages. In the footer until it is here, Automatic, or web
       access is off. */
    auto crewNetworkStatus = [this]() {
        const ShowWebAccess *web = m_doc->webAccess();
        if (web->isEnabled() && web->network() && web->crewNetworkUnusable())
            ShowStatus::instance()->setStatus("webaccess.crewnet", ShowStatus::Warning,
                web->crewNetworkMissing() ? tr("The crew network %1 is not on this computer").arg(web->crewNetwork())
                                          : tr("The crew network %1 overlaps the show network").arg(web->crewNetwork()),
                tr("Connect this computer's crew network interface, or pick another network in File ▸ "
                   "Settings ▸ Web Pages ▸ Phones join."),
                QStringList() << web->crewNetworkSentence());
        else
            ShowStatus::instance()->clearStatus("webaccess.crewnet");
    };
    connect(m_doc->webAccess(), &ShowWebAccess::statusChanged, this, crewNetworkStatus);
    /* Someone on the crew network guessing PINs (its lockout tripped): said
       until the lockout ends. */
    connect(m_doc->webAccess(), &ShowWebAccess::statusChanged, this, [this]() {
        const QString alert = m_doc->webAccess()->crewPinAlert();
        if (alert.isEmpty())
            ShowStatus::instance()->clearStatus("webaccess.crewpin");
        else
            ShowStatus::instance()->setStatus("webaccess.crewpin", ShowStatus::Warning,
                tr("Wrong PINs from the crew network"),
                tr("If it is not your crew, change the show's PIN in Settings ▸ Operate & PIN, or pick another phones' "
                   "network in Settings ▸ Web Pages."),
                QStringList() << alert);
    });
    connect(m_doc->webAccess(), &ShowWebAccess::settingsChanged, this, crewNetworkStatus);
    /* Phones on and no show network: reachable from every network, for testing
       (board Q437), said once each time it falls back; a show with phones on
       moved off All networks. In the footer. */
    connect(m_doc->webAccess(), &ShowWebAccess::notice, this,
            [this](const QString &text) { statusBar()->showMessage(text, 15000); });
    /* Web pages a show brought on, said once they run; no longer once they
       are off, or the show is closed. */
    connect(m_doc->webAccess(), &ShowWebAccess::statusChanged, this, &App::sayWebPagesStarted);
    connect(m_doc->webAccess(), &ShowWebAccess::settingsChanged, this, [this]() {
        m_webPagesUnsaid = false;       // whoever changed them knows of them
        if (!m_doc->webAccess()->isEnabled())
            MessageLog::instance()->markAnswered(m_webPagesSaid);
    });
    connect(m_doc, &Doc::clearing, this, [this]() {
        m_webPagesUnsaid = false;
        MessageLog::instance()->markAnswered(m_webPagesSaid);
        m_webPagesSaid.clear();
    });
    QTimer *wledRecheck = new QTimer(this);
    wledRecheck->setSingleShot(true);
    wledRecheck->setInterval(1500);
    connect(wledRecheck, &QTimer::timeout, wledCheck, &WledConfigCheck::checkNow);
    auto recheckWled = [wledRecheck]() { wledRecheck->start(); };
    connect(m_doc, &Doc::loaded, wledRecheck, recheckWled);
    connect(m_doc, &Doc::fixtureAdded, wledRecheck, recheckWled);
    connect(m_doc, &Doc::fixtureChanged, wledRecheck, recheckWled);
    connect(m_doc, &Doc::fixtureRemoved, wledRecheck, recheckWled);
    wledRecheck->start();

    /* Each OLA node a universe is sent to by address (unicast Art-Net or
       sACN) read for whether it takes what it is sent (OlaNodeCheck): what
       does not match goes in the footer, on the universe in Connections and
       in its settings. Read only: a node is patched on its own OLA page. */
    OlaNodeCheck *olaCheck = new OlaNodeCheck(m_doc, this);
    QTimer *olaRecheck = new QTimer(this);
    olaRecheck->setSingleShot(true);
    olaRecheck->setInterval(1500);
    connect(olaRecheck, &QTimer::timeout, olaCheck, &OlaNodeCheck::checkNow);
    connect(m_doc, &Doc::loaded, olaRecheck, [olaRecheck]() { olaRecheck->start(); });
    olaRecheck->start();
    ShowStatus::instance()->setAction("ola.config", tr("Open OLA Page"),
        [](QWidget *, const QVariantList &items) {
            OlaNodeCheck *check = OlaNodeCheck::instance();
            if (check == nullptr)
                return;
            QSet<QString> opened;
            foreach (const QVariant &v, items)
                if (opened.contains(v.toString()) == false)
                {
                    opened.insert(v.toString());
                    QDesktopServices::openUrl(QUrl(check->baseUrl(v.toString())));
                }
        });
    // Once at startup too: files skipped while the libraries loaded (in cloud
    // storage, not on this computer) are worth saying with no show open.
    fixtureReadiness->start();

    /* ...and each can be fixed from there: the unpatched selected and
       patched, a definition opened to say what it puts out. */
    ShowStatus::instance()->setAction("simpledesk.held", tr("Release"),
        [](QWidget *, const QVariantList &items) {
            if (SimpleDesk *desk = SimpleDesk::instance())
            {
                foreach (const QVariant &v, items)
                    desk->releaseUniverse(v.toInt());
            }
        });
    ShowStatus::instance()->setAction("wled.config", tr("Fix on Device…"),
        [](QWidget *parent, const QVariantList &items) {
            QList<quint32> ids;
            foreach (const QVariant &v, items)
                ids << v.toUInt();
            if (WledConfigCheck::instance() != nullptr)
                WledConfigCheck::instance()->confirmFix(parent, ids);
        });
    /* A WLED found at another IP than the show has: sent there (one undo). */
    ShowStatus::instance()->setAction("wled.moved", tr("Follow It"),
        [this](QWidget *parent, const QVariantList &items) {
            if (!ShowSettingsDialog::confirmPatchUnlock(m_doc, parent, tr("Send to the WLED's new IP")))
                return;
            if (WledDiscovery *found = WledDiscovery::instance())
            {
                foreach (const QVariant &v, items)
                    found->follow(parent, v.toUInt());
            }
        });
    /* A WLED by its own API on a universe that doesn't reach it: a
       universe of its own, sent to its IP (one undo). */
    ShowStatus::instance()->setAction("wled.route", tr("Give It Its Own Universe"),
        [this](QWidget *parent, const QVariantList &items) {
            QList<quint32> ids;
            foreach (const QVariant &v, items)
                ids << v.toUInt();
            if (!ShowSettingsDialog::confirmPatchChange(m_doc, parent, tr("Give WLEDs a universe of their own")))
                return;
            FixtureCreator::routeWled(parent, m_doc, ids, false);
            AppUtil::updateFixtureReadiness(m_doc);
        });
    /* An Art-Net/sACN network fixture on a universe that doesn't reach its
       IP: onto the universe sent there, or one of its own (one undo). */
    ShowStatus::instance()->setAction("network.route", tr("Send to Its IP"),
        [this](QWidget *parent, const QVariantList &items) {
            QList<quint32> ids;
            foreach (const QVariant &v, items)
                ids << v.toUInt();
            if (!ShowSettingsDialog::confirmPatchChange(m_doc, parent, tr("Send network fixtures to their IP")))
                return;
            FixtureCreator::routeNetwork(parent, m_doc, ids, false);
            AppUtil::updateFixtureReadiness(m_doc);
        });
    /* A universe sent to an Art-Net node on a Port-Address it doesn't
       listen to: send on a free one of its ports (one undo). */
    ShowStatus::instance()->setAction("artnet.ports", tr("Send on Its Port"),
        [this](QWidget *parent, const QVariantList &items) {
            if (!ShowSettingsDialog::confirmPatchChange(m_doc, parent, tr("Send on the node's port")))
                return;
            std::function<void()> undo;
            if (AppUtil::sendOnNodePorts(m_doc, items, &undo) > 0 && undo)
                if (Monitor *mon = Monitor::instance())
                    mon->pushUndoCallback(undo);
            AppUtil::updateFixtureReadiness(m_doc);
        });
    ShowStatus::instance()->setAction("fixtures.unpatched", tr("Patch…"),
        [this](QWidget *parent, const QVariantList &items) {
            QList<quint32> ids;
            foreach (const QVariant &v, items)
                ids << v.toUInt();
            PatchInventoryDialog dlg(m_doc, ids, parent);
            dlg.exec();
            AppUtil::updateFixtureReadiness(m_doc);
        });
    ShowStatus::instance()->setAction("fixtures.output", tr("Edit Definition…"),
        [this](QWidget *parent, const QVariantList &items) {
            QStringList files;
            foreach (const QVariant &v, items)
                if (!files.contains(v.toString()))
                    files << v.toString();
            foreach (const QString &file, files)
            {
                if (file.isEmpty())
                {
                    QMessageBox::information(parent, tr("No definition to edit"),
                        tr("A generic fixture has no definition file. Change it to "
                           "its real model on the Fixtures tab to give it one."));
                    continue;
                }
                watchDefinition(file);
                AppUtil::launchFixtureEditor(file, parent);
            }
        });
    ShowStatus::instance()->setAction("fixtures.clash", tr("Re-patch…"),
        [this](QWidget *parent, const QVariantList &items) {
            QList<quint32> ids;
            foreach (const QVariant &v, items)
                ids << v.toUInt();
            PatchInventoryDialog dlg(m_doc, ids, parent);
            dlg.exec();
            AppUtil::updateFixtureReadiness(m_doc);
        });
    ShowStatus::instance()->setAction("fixtures.duplicates", tr("Number Them"),
        [this](QWidget *, const QVariantList &items) {
            QStringList names;
            foreach (const QVariant &v, items)
                names << v.toString();
            m_doc->makeFixtureNamesUnique(names);
            AppUtil::updateFixtureReadiness(m_doc);
        });
    /* A light buried in the stage (FIX-15): sit it on the top, or look at it. */
    ShowStatus::instance()->setAction("fixtures.buried", tr("Sit on Top"),
        [this](QWidget *, const QVariantList &items) {
            foreach (const QVariant &v, items)
                PlacementCheck::fix(m_doc, PlacementCheck::check(m_doc, v.toUInt()));
            if (Monitor::instance() != NULL)
                Monitor::instance()->refreshBuried();
            AppUtil::updateFixtureReadiness(m_doc);
        });
    /* A light on the floor, its row on a deck (FIX-16): the same fix. */
    ShowStatus::instance()->setAction("fixtures.offrow", tr("Sit on Top"),
        [this](QWidget *, const QVariantList &items) {
            foreach (const QVariant &v, items)
                PlacementCheck::fix(m_doc, PlacementCheck::checkRow(m_doc, v.toUInt()));
            if (Monitor::instance() != NULL)
                Monitor::instance()->refreshBuried();
            AppUtil::updateFixtureReadiness(m_doc);
        });
    // Fixtures' "Place on the Plot" (nothing named: its Inventory holds them) and "Show on the Plot".
    ShowStatus::instance()->addAction("fixtures.onplot", tr("Show on the Plot"),
        [this](QWidget *, const QVariantList &items) {
            QList<quint32> ids;
            foreach (const QVariant &v, items)
                ids << v.toUInt();
            showContextKeepingPreview(tr("Lighting Studio"));
            if (Monitor::instance() != NULL && !ids.isEmpty())
                Monitor::instance()->highlightFixtures(ids);
        });
    ShowStatus::instance()->addAction("fixtures.offrow", tr("Show"),
        [this](QWidget *, const QVariantList &items) {
            QList<quint32> ids;
            foreach (const QVariant &v, items)
                ids << v.toUInt();
            showContextKeepingPreview(tr("Lighting Studio"));
            if (Monitor::instance() != NULL)
                Monitor::instance()->highlightFixtures(ids);
        });
    ShowStatus::instance()->addAction("fixtures.buried", tr("Show"),
        [this](QWidget *, const QVariantList &items) {
            QList<quint32> ids;
            foreach (const QVariant &v, items)
                ids << v.toUInt();
            showContextKeepingPreview(tr("Lighting Studio"));
            if (Monitor::instance() != NULL)
                Monitor::instance()->highlightFixtures(ids);
        });
    /* Opened in the fixture editor, which says where the file breaks and
       offers repairs; saved there, it is watched and loads. */
    ShowStatus::instance()->setAction("definitions.failed", tr("Repair in Fixture Editor…"),
        [this](QWidget *parent, const QVariantList &items) {
            foreach (const QVariant &v, items)
            {
                const QString file = v.toString();
                watchDefinition(file);
                AppUtil::launchFixtureEditor(file, parent);
            }
        });
    auto trashDefinitions = [this](QWidget *parent, const QVariantList &items) {
            QStringList files, names;
            foreach (const QVariant &v, items)
                if (!files.contains(v.toString()))
                {
                    files << v.toString();
                    names << QFileInfo(v.toString()).fileName();
                }
            if (files.isEmpty()
                || QMessageBox::question(parent, tr("Move to Trash"),
                       tr("Move %n definition file(s) to the Trash?\n\n%1", "", files.size())
                           .arg(names.join("\n")),
                       QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes)
                return;
            QStringList failed;
            foreach (const QString &file, files)
            {
                if (QFile::moveToTrash(file))
                    m_doc->fixtureDefCache()->forgetFailedDefinition(file);
                else
                    failed << QFileInfo(file).fileName();
            }
            if (!failed.isEmpty())
                QMessageBox::warning(parent, tr("Move to Trash"),
                    tr("Could not move these to the Trash:\n\n%1").arg(failed.join("\n")));
            AppUtil::updateFixtureReadiness(m_doc);
        };
    ShowStatus::instance()->addAction("definitions.failed", tr("Move to Trash…"), trashDefinitions);
    /* Online-only files: fetch them without holding anything up -- a thread
       of their own reads each one (which makes the cloud send it), however
       long that takes. Fixtures and effects then load at once; anything else
       loads next time qlcconsole starts. */
    /* What the show carries: keep the ones only it has; review the ones that
       differ from this computer's (docs/design/SHOW_EMBEDDING_DESIGN.md). */
    ShowStatus::instance()->setAction("embedded.showonly", tr("Install on This Computer"),
        [this](QWidget *parent, const QVariantList &items) {
            QStringList failed;
            foreach (const QVariant &v, items)
            {
                QString error;
                if (!m_doc->showEmbedding()->installShows(v.toString(), &error))
                    failed << error;
            }
            if (!failed.isEmpty())
                QMessageBox::warning(parent, tr("Install on This Computer"), failed.join("\n"));
        });
    ShowStatus::instance()->setAction("embedded.differ", tr("Review…"),
        [this](QWidget *parent, const QVariantList &) {
            ShowDifferencesDialog dlg(m_doc, parent);
            dlg.exec();
        });
    ShowStatus::instance()->setAction("definitions.outofdate", tr("Review…"),
        [this](QWidget *parent, const QVariantList &items) {
            DefinitionUpdatesDialog dlg(m_doc, parent);
            QStringList files;
            foreach (const QVariant &v, items)
                files << v.toString();
            dlg.select(files);
            dlg.exec();
            AppUtil::updateDefinitionUpdatesStatus(m_doc);
        });
    ShowStatus::instance()->setAction("fixtures.nodefinition", tr("Fetch Definitions"),
        [this](QWidget *parent, const QVariantList &) { recoverUnavailableDefinitions(parent); });
    ShowStatus::instance()->setAction("fixtures.nomodifier", tr("Choose Modifiers…"),
        [this](QWidget *parent, const QVariantList &items) {
            ChannelsSelection cfg(m_doc, parent, ChannelsSelection::ConfigurationMode);
            if (!items.isEmpty())
                cfg.expandFixture(items.first().toUInt());
            if (cfg.exec() == QDialog::Accepted)
                m_doc->setModified();
            AppUtil::updateFixtureReadiness(m_doc);
        });
    ShowStatus::instance()->setAction("storage.onlineonly", tr("Download Now"),
        [this](QWidget *parent, const QVariantList &items) {
            QStringList paths;
            foreach (const QVariant &v, items)
                paths << v.toString();
            if (paths.isEmpty())
                return;
            QPointer<App> self(this);
            QPointer<QWidget> where(parent);
            std::thread([self, where, paths]() {
                QStringList fetched;
                for (const QString &path : paths)
                {
                    QFile f(path);
                    if (f.open(QIODevice::ReadOnly))
                    {
                        f.readAll();
                        f.close();
                    }
                    if (!QLCFile::isOnlineOnly(path))
                        fetched << path;
                }
                QMetaObject::invokeMethod(qApp, [self, where, paths, fetched]() {
                    if (self.isNull())
                        return;
                    bool scripts = false;
                    QStringList later;
                    for (const QString &path : fetched)
                    {
                        QLCFile::forgetSkippedOnlineOnly(path);
                        if (path.endsWith(QLatin1String(".qxf"), Qt::CaseInsensitive))
                            self->m_doc->fixtureDefCache()->loadQXF(path, true);
                        else if (path.endsWith(QLatin1String(".js"), Qt::CaseInsensitive))
                            scripts = true;
                        else
                            later << QFileInfo(path).fileName();
                    }
                    if (scripts && self->m_doc->effectScriptRunner() != nullptr)
                        self->m_doc->effectScriptRunner()->cache()->rescan();
                    AppUtil::updateFixtureReadiness(self->m_doc);
                    QString text = tr("Downloaded %1 of %2.").arg(fetched.size()).arg(paths.size());
                    if (fetched.size() < paths.size())
                        text += QLatin1Char(' ') + tr("The rest did not come -- is the cloud storage "
                                                      "connected?");
                    if (!later.isEmpty())
                        text += QLatin1Char(' ') + tr("These load next time qlcconsole starts: %1")
                                                       .arg(later.join(QStringLiteral(", ")));
                    QMessageBox::information(where, tr("Cloud storage"), text);
                });
            }).detach();
        });
    ShowStatus::instance()->setAction("definitions.duplicates", tr("Move to Trash…"), trashDefinitions);
    auto openConnections = [this](QWidget *parent, const QVariantList &items) {
            InputOutputManager *io = InputOutputManager::instance();
            if (io == NULL || items.isEmpty())
                return;
            switchToTabContaining(io);
            io->selectUniverse(items.first().toUInt());
            if (QDialog *dlg = qobject_cast<QDialog *>(parent))
                dlg->accept();          // out of the way of the tab it opened
        };
    ShowStatus::instance()->setAction("universes.nooutput", tr("Open Connections"), openConnections);
    ShowStatus::instance()->setAction("outputs.problems", tr("Open Connections"), openConnections);
    /* The outputs' causes (OutputCauses): the setting that decides it first
       where there is one, else the universe that waits. */
    auto openNetwork = [this](QWidget *parent, const QVariantList &) {
        if (QDialog *dlg = qobject_cast<QDialog *>(parent))
            dlg->accept();
        openSettings(QStringLiteral("network"));
    };
    for (const char *key : { "output.offnetwork", "output.connection", "output.othernetwork" })
    {
        ShowStatus::instance()->setAction(key, tr("Network Settings…"), openNetwork);
        ShowStatus::instance()->addAction(key, tr("Open Connections"), openConnections);
    }
    ShowStatus::instance()->setAction("output.teaching", tr("Teaching Settings…"),
        [this](QWidget *parent, const QVariantList &) {
            if (QDialog *dlg = qobject_cast<QDialog *>(parent))
                dlg->accept();
            openSettings(QStringLiteral("teaching"));
        });
    for (const char *key : { "output.byname", "output.device", "output.noline", "output.plugin",
                             "output.reserved", "output.silent" })
        ShowStatus::instance()->setAction(key, tr("Open Connections"), openConnections);
    connect(OutputCauses::instance(), &OutputCauses::backAgain, this, [this](const QString &text) {
        statusBar()->showMessage(text, 15000);
    });
    ShowStatus::instance()->setAction("liveinputs.quiet", tr("Open Live Inputs"),
        [this](QWidget *parent, const QVariantList &) {
            InputOutputManager *io = InputOutputManager::instance();
            if (io == NULL)
                return;
            if (QDialog *dlg = qobject_cast<QDialog *>(parent))
                dlg->accept();
            switchToTabContaining(io);
            io->showSyncSection(QStringLiteral("live"));
        });
    // The Fixture Manager's universe rows: "Show in Connections".
    ShowStatus::instance()->setAction("connections.universe", tr("Show in Connections"), openConnections);
    /* The fixes that change what the level keeps for Standard (WORKSPACE_
       LEVELS.md §2, Show Status and Review): below it, the footer's list and
       Show Review say the level with the switch, and open nothing. Opening
       Connections stays: a student reads the wiring there. Release and
       Download Now stay: they put the rig back, or fetch a file. */
    {
        static const struct { const char *status; const char *level; } kFixLevels[] = {
            { "wled.config",            "connections.edit" },
            { "wled.moved",             "connections.edit" },
            { "wled.route",             "connections.edit" },
            { "network.route",          "connections.edit" },
            { "artnet.ports",           "connections.edit" },
            { "fixtures.unpatched",     "fixtures.inventory" },
            { "fixtures.clash",         "fixtures.inventory" },
            { "fixtures.duplicates",    "fixtures.inventory" },
            { "fixtures.output",        "fixtures.rules" },
            { "fixtures.buried",        "studio.structures" },
            { "fixtures.offrow",        "studio.structures" },
            { "definitions.failed",     "fixtures.tools" },
            { "definitions.outofdate",  "fixtures.tools" },
            { "definitions.duplicates", "fixtures.tools" },
            { "embedded.showonly",      "fixtures.tools" },
            { "embedded.differ",        "fixtures.tools" },
            { "fixtures.nodefinition",  "fixtures.tools" },
            { "fixtures.nomodifier",    "fixtures.tools" },
        };
        for (const auto &f : kFixLevels)
            ShowStatus::instance()->setActionLevel(QString::fromLatin1(f.status), QString::fromLatin1(f.level));
        ShowStatus::instance()->setActionLevel(SystemTuning::statusKey(), QStringLiteral("settings.performance"));
        ShowStatus::instance()->setActionLevel(QStringLiteral("input.devices"), QStringLiteral("surfaces.setup"));   // InputDeviceNotices
    }
#ifdef DEBUG_SPEED
    speedTime.start();
#endif
    /* Surface any user content left under the old QLC+-named data dir into
       the current (qlcconsole) one, so the rename doesn't orphan it */
    if (m_startupWindow != NULL)
        m_startupWindow->beginStep(tr("Merging legacy user data"));
    QLCFile::mergeLegacyUserData();
    /* And, once, QLC+ 4's settings: recent shows and preferences (asked) */
    offerQlcPlusSettings();

    /* Load user fixtures first so that they override system fixtures */
    if (m_startupWindow != NULL)
        m_startupWindow->beginStep(tr("Loading fixture definitions"));
    m_doc->fixtureDefCache()->load(QLCFixtureDefCache::userDefinitionDirectory());
    m_doc->fixtureDefCache()->loadMap(QLCFixtureDefCache::systemDefinitionDirectory());
    watchDefinitionFolder();
    if (m_startupWindow != NULL)
        m_startupWindow->logDetail(tr("%n manufacturer(s)", "",
                                      int(m_doc->fixtureDefCache()->manufacturers().count())));
    QTimer::singleShot(0, this, [this]() { AppUtil::updateDefinitionUpdatesStatus(m_doc); });

    /* Load channel modifiers templates */
    if (m_startupWindow != NULL)
        m_startupWindow->beginStep(tr("Loading channel modifiers"));
    m_doc->modifiersCache()->load(QLCModifiersCache::systemTemplateDirectory(), true);
    m_doc->modifiersCache()->load(QLCModifiersCache::userTemplateDirectory());
    if (m_startupWindow != NULL)
        m_startupWindow->logDetail(tr("%n template(s)", "",
                                      int(m_doc->modifiersCache()->templateNames().count())));

    /* Load RGB scripts */
    if (m_startupWindow != NULL)
        m_startupWindow->beginStep(tr("Loading RGB scripts"));
    m_doc->rgbScriptsCache()->load(RGBScriptsCache::systemScriptsDirectory());
    m_doc->rgbScriptsCache()->load(RGBScriptsCache::userScriptsDirectory());
    if (m_startupWindow != NULL)
        m_startupWindow->logDetail(tr("%n script(s)", "", int(m_doc->rgbScriptsCache()->names().count())));

    /* Load plugins */
    if (m_startupWindow != NULL)
        m_startupWindow->beginStep(tr("Loading I/O plugins"));
    connect(m_doc->ioPluginCache(), &IOPluginCache::pluginLoaded, this,
            [this](const QString &name) {
        if (m_startupWindow != NULL)
            m_startupWindow->logDetail(name);
    });
    /* QLC_IOPLUGIN_DIR: load the I/O plugins from there instead. The help
       pictures use it (tools/help-shots.sh) so they show generic Loopback lines,
       never this machine's network, nodes or MIDI ports. */
    const QString ioPluginDir = QString::fromLocal8Bit(qgetenv("QLC_IOPLUGIN_DIR"));
    m_doc->ioPluginCache()->load(ioPluginDir.isEmpty() ? IOPluginCache::systemPluginDirectory()
                                                       : QDir(ioPluginDir));
    /* Outputs in trouble -- WLED devices that stop answering or fade to a
       weak signal, Art-Net / E1.31 outputs that can't send, Art-Net nodes
       that stop answering: the footer, whichever plugin says so. */
    /* By name, not by member pointer: QLCIOPlugin is compiled into the engine
       and into every plugin, so on Windows its signal has no single exporting
       DLL, and a pointer-to-member connection there silently never fires. */
    if (QTimer *t = findChild<QTimer *>(QStringLiteral("fixtureReadinessTimer")))
    {
        foreach (QLCIOPlugin *plugin, m_doc->ioPluginCache()->plugins())
            connect(plugin, SIGNAL(targetProblemsChanged()), t, SLOT(start()));
    }

    /* Load audio decoder plugins
     * This doesn't use a AudioPluginCache::systemPluginDirectory() cause
     * otherwise the qlcconfig.h creation should have been moved into the
     * audio folder, which doesn't make much sense */
    if (m_startupWindow != NULL)
        m_startupWindow->beginStep(tr("Loading audio plugins"));
    m_doc->audioPluginCache()->load(QLCFile::systemDirectory(AUDIOPLUGINDIR, KExtPlugin));
    if (m_startupWindow != NULL)
        m_startupWindow->logDetail(tr("%n audio device(s)", "",
                                      int(m_doc->audioPluginCache()->audioDevicesList().count())));

    /* Restore outputmap settings */
    Q_ASSERT(m_doc->inputOutputMap() != NULL);

    /* Load input plugins & profiles */
    if (m_startupWindow != NULL)
        m_startupWindow->beginStep(tr("Loading input profiles"));
    m_doc->inputOutputMap()->loadProfiles(InputOutputMap::userProfileDirectory());
    m_doc->inputOutputMap()->loadProfiles(InputOutputMap::systemProfileDirectory());
    m_doc->inputOutputMap()->loadDefaults();
    if (m_startupWindow != NULL)
        m_startupWindow->logDetail(tr("%n profile(s)", "", int(m_doc->inputOutputMap()->profileNames().count())));

#ifdef DEBUG_SPEED
    qDebug() << "[App] Doc initialization took" << speedTime.elapsed() << "ms";
#endif

    if (m_startupWindow != NULL)
        m_startupWindow->beginStep(tr("Starting universes"));
    m_doc->inputOutputMap()->startUniverses();
    m_doc->masterTimer()->start();

    // Control-surface engine (docs/design/CONTROL_SURFACE_DESIGN.md): device-agnostic
    // core, plus the PMJ Black 1 overlay. Registering the PMJ here doesn't
    // require the board to actually be connected/patched — it just means
    // its role table + LED sink are ready the moment it is.
    if (m_startupWindow != NULL)
        m_startupWindow->beginStep(tr("Initializing control surfaces"));
    m_controlSurfaceEngine = new ControlSurfaceEngine(this);
    m_pmjOverlay = new PMJOverlay(m_doc, m_controlSurfaceEngine, this, this);
    // A MIDI/OSC press that was held back (CS1) says so on screen.
    connect(m_doc->controlMap(), &ControlMap::blocked, this,
            [this](const QString &why) { FooterBar::problem(this, why, 8000); });
    // This computer's desk: a press that did nothing says why ("FaderPort: Shift+Stop stops.").
    connect(m_doc->deskRecord(), &DeskRecord::refused, this,
            [this](const QString &why) { FooterBar::problem(this, why, 4000); });
    // ... until that is done ("STOP held. Press it again.", and everything stopped).
    connect(m_doc->deskRecord(), &DeskRecord::answered, MessageLog::instance(), &MessageLog::markAnswered);
    // ... and how a stop is let go ("P1-M: stopped. PLAY releases the stop.").
    connect(m_doc->deskRecord(), &DeskRecord::said, this,
            [this](const QString &what) { statusBar()->showMessage(what, 8000); });
    // A page set refused in Operate (a page key would take a console key mid-show).
    connect(m_doc->controlMap()->surfacePages(), &SurfacePages::refused, this,
            [this](const QString &why) { FooterBar::problem(this, why, 8000); });
    // A press on it that did nothing: kept until it is seen (its said() follows).
    connect(m_doc->controlMap()->transport(), &BoardTransport::refused, this,
            [this](const QString &why) { FooterBar::problem(this, why, 4000); });
    // A mixer board's mode, page or a refused key ("P1-M: Timeline · 1-8").
    connect(m_doc->controlMap()->transport(), &BoardTransport::said, this,
            [this](const QString &what) { statusBar()->showMessage(what, 4000); });
    /* A press that did its job says what it did, once per press (bench 060b
       R1.9, R10.4-6): a board key's job ("GO Act 1", "Blind on", "Sub GO: hit
       Stab", "ALL OFF"), this computer's desk roles ("ALL OFF", "Hazards
       killed"), and a Sub GO hit from the Run tab, ⌥⌘↩ or anywhere else. */
    connect(m_doc->controlMap(), &ControlMap::fired, this,
            [this](const QString &what) { statusBar()->showMessage(what, 8000); });
    connect(m_doc->deskRecord(), &DeskRecord::fired, this,
            [this](const QString &what) { statusBar()->showMessage(what, 8000); });
    connect(m_doc->showControl(), &ShowControl::subGoSaid, this,
            [this](const QString &what) { statusBar()->showMessage(what, 8000); });
    /* A board's Design / Operate key (bench XT25). Into Operate: the mode
       button's way, its checks and all. Back to Design: the board's SHIFT
       held with the key was the confirmation (bench 12-17: "the SHIFT is the
       gut check"), so a quiet show goes straight back; a running show or a
       PIN still asks (slotModeDesign()), as they protect the show. The
       screen's mode button keeps its question. Queued: never inside the
       board's key handling. */
    connect(m_doc->controlMap(), &ControlMap::modeSwitchAsked, this, [this](bool toOperate) {
        if (toOperate && m_doc->mode() == Doc::Design)
            slotModeOperate();
        else if (!toOperate && m_doc->mode() == Doc::Operate)
            slotModeDesign();
    }, Qt::QueuedConnection);
}

void App::watchDefinitionFolder()
{
    if (m_definitionFolderWatcher != nullptr)
        return;
    const QString dir = QLCFixtureDefCache::userDefinitionDirectory().absolutePath();
    if (!QFileInfo(dir).isDir())
        return;
    m_definitionFolderWatcher = new QFileSystemWatcher(this);
    m_definitionFolderWatcher->addPath(dir);
    connect(m_definitionFolderWatcher, &QFileSystemWatcher::directoryChanged, this, [this](const QString &) {
        // After the editor has finished writing; several changes, one read.
        if (m_definitionFolderRead)
            return;
        m_definitionFolderRead = true;
        QTimer::singleShot(500, this, [this]() {
            m_definitionFolderRead = false;
            if (m_doc == NULL)
                return;
            if (m_doc->fixtureDefCache()->loadNew(QLCFixtureDefCache::userDefinitionDirectory()) > 0)
                AppUtil::updateFixtureReadiness(m_doc);
        });
    });
}

void App::watchDefinition(const QString &file)
{
    if (m_definitionWatcher == nullptr)
    {
        m_definitionWatcher = new QFileSystemWatcher(this);
        connect(m_definitionWatcher, &QFileSystemWatcher::fileChanged, this, [this](const QString &path) {
            /* After the editor has finished writing -- and an editor that
               saves by replacing the file drops it from the watch, so it is
               put back. */
            QTimer::singleShot(300, this, [this, path]() {
                if (QFile::exists(path) && !m_definitionWatcher->files().contains(path))
                    m_definitionWatcher->addPath(path);
                // A file that would not load: try it again.
                if (m_doc->fixtureDefCache()->failedDefinitions().contains(path))
                    m_doc->fixtureDefCache()->loadQXF(path, true);
                QSet<QLCFixtureDef *> defs;
                foreach (Fixture *fx, m_doc->fixtures())
                    if (fx != NULL && fx->fixtureDef() != NULL
                        && fx->fixtureDef()->definitionSourceFile() == path)
                        defs.insert(fx->fixtureDef());
                foreach (QLCFixtureDef *def, defs)
                    m_doc->fixtureDefCache()->reloadPhysical(def);
                AppUtil::updateFixtureReadiness(m_doc);
            });
        });
    }
    if (!m_definitionWatcher->files().contains(file))
        m_definitionWatcher->addPath(file);
}

void App::updateOutputReadiness()
{
    OutputCauses::update(m_doc);
}

void App::slotDocModified(bool state)
{
    updateWindowTitle();
    if (state == false)
        m_autosaveFailure.clear();      // saved: the failed autosave is moot

    /* Saving changes what the programmer chip should SAY without changing what
       the programmer holds, so it has to be re-rendered here too -- otherwise
       it keeps its red "unsaved" styling until the next unrelated programmer
       event. */
    if (m_doc != NULL)
        slotProgrammerDirtyChanged(m_doc->hasProgrammerValues()
                                   || !m_doc->editedSceneIds().isEmpty());

    if (m_statusDirtyLabel != NULL)
    {
        /* Every edit says modified(true) again: only a change re-styles the
           chip (setStyleSheet() re-polishes it and the footer lays out). */
        const QString text = state ? tr("● Unsaved changes") : tr("✓ Saved");
        const QString sheet = state ? QStringLiteral("QLabel { color: #d08020; font-weight: bold; }")
                                    : QStringLiteral("QLabel { color: #808080; }");
        if (m_statusDirtyLabel->text() != text)
            m_statusDirtyLabel->setText(text);
        // Through setChipStyle, as slotAutosave's writer is: two writers
        // with different sheets restyled the chip on every autosave.
        FooterChips::setStyle(m_statusDirtyLabel, sheet);
        if (state == true)
        {
            m_statusDirtyLabel->setCursor(Qt::PointingHandCursor);
        }
        else
        {
            m_statusDirtyLabel->unsetCursor();
            m_statusDirtyLabel->setToolTip(QString());
        }
        /* One width for all it says: "✓ Saved" is a third of "● Unsaved
           changes", and the room a save freed went to the next chip the
           footer had squeezed (the Next cue), pushing the power chip out --
           and back on the next edit. */
        reserveStatusChipWidth(m_statusDirtyLabel,
            { tr("● Unsaved changes"), tr("✓ Saved"), tr("Autosaved %1").arg(QStringLiteral("00:00:00")),
              tr("⚠ Autosave failed") });
    }
}

void App::reserveStatusChipWidth(QLabel *chip, const QStringList &texts)
{
    if (chip == nullptr)
        return;
    QFont bold = chip->font();      // the widest state is bold
    bold.setBold(true);
    const QFontMetrics fm(bold);
    int widest = 0;
    for (const QString &t : texts)
        widest = qMax(widest, fm.horizontalAdvance(t));
    const QMargins m = chip->contentsMargins();
    const int px = widest + m.left() + m.right() + 2 * chip->margin() + 2;
    if (chip->property("statusSqueezed").toBool())
        chip->setProperty("statusMinWidth", px);    // fitStatusBar() puts it back
    else if (chip->minimumWidth() != px)
        chip->setMinimumWidth(px);
}

void App::slotShowUnsavedChanges()
{
    if (m_unsavedDialog != nullptr)
    {
        m_unsavedDialog->raise();
        m_unsavedDialog->activateWindow();
        return;
    }
    UnsavedChangesDialog *dlg = new UnsavedChangesDialog(m_doc, this);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    connect(dlg, &UnsavedChangesDialog::jumpRequested, this, &App::slotUnsavedJump);
    connect(dlg, &UnsavedChangesDialog::saveRequested, this, &App::slotFileSave);
    m_unsavedDialog = dlg;
    dlg->show();
}

/* A row of the unsaved-changes list: bring up the thing and select it. */
void App::slotUnsavedJump(const ChangeJournal::Subject &subject)
{
    ShowTreeView *tree = ShowTreeView::instance();
    switch (subject.jump)
    {
    case ChangeJournal::ToCue:
        showContext(tr("Show Tree"));
        if (tree != NULL)
            subject.id2 != ShowTree::invalidId() ? tree->selectNode(subject.id2, subject.id)
                                                 : tree->selectNode(subject.id);
        break;
    case ChangeJournal::ToPalette:
        showContext(tr("Show Tree"));
        if (tree != NULL)
            tree->showPalette(subject.id);
        break;
    case ChangeJournal::ToFunction:
        if (FunctionManager::instance() != NULL)
        {
            showContextKeepingPreview(tr("Functions"));
            FunctionManager::instance()->selectFunction(subject.id);
        }
        break;
    case ChangeJournal::ToFixture:
        showContextKeepingPreview(tr("Fixtures"));
        if (FixtureManager::instance() != NULL)
            FixtureManager::instance()->selectFixture(subject.id);
        break;
    default:
        break;
    }
}

QString App::appTitle()
{
    // A bench build says so in every title: "qlcconsole (X-Touch bench)".
    const QString bench = QLCFile::benchName();
    return bench.isEmpty() ? QStringLiteral(APPNAME) : QStringLiteral("%1 (%2)").arg(QStringLiteral(APPNAME), bench);
}

void App::updateWindowTitle()
{
    QString caption(appTitle());

    if (fileName().isEmpty() == false)
        caption += QString(" - ") + QDir::toNativeSeparators(fileName());
    else
        caption += tr(" - New Workspace");

    if (m_doc != NULL && m_doc->isModified())
        caption += QString(" *");

    if (m_doc != NULL && m_doc->teachingSettings() != nullptr && m_doc->teachingSettings()->enabled())
        caption += tr(" (Teaching)");

    // m_tab->tabText() is empty under Icons-Only tab-label mode; the tab's
    // own tabData (set once in addTab(), travels with the tab through
    // detach/reattach) keeps the real label regardless of display mode or
    // how many tabs before it have been detached.
    const int tabIdx = m_tab != NULL ? m_tab->currentIndex() : -1;
    if (tabIdx >= 0)
        caption += QString(" - ") + tabDisplayLabel(m_tab->tabBar()->tabData(tabIdx).toString());

    setWindowTitle(caption);
}

void App::slotTabChanged(int index)
{
    Q_UNUSED(index)
    // Also how a tab moved to its own window (or put away) gets its tools
    // back: it stops being current first.
    if (m_mainBar != NULL)
        m_mainBar->hostTabTools(m_tab->currentWidget());
    updateWindowTitle();
    noteTabSwitch(m_tab->currentWidget());
    dropResumeNotice();
    keepKeyboardOnPageSoon();
}

void App::slotDocAutosave()
{
    /* The one autosave, as the interval's. This one used saveXML(), which
       tells a .qlcc by its name: "Show.qlcc.autosave" is not one, so the
       copy went without the definitions and scripts the show carries (the
       next Save after a recovery dropped them for good), and a copy that
       could not be written was not said. */
    slotAutosave();
}

void App::slotUniverseWritten(quint32 idx, const QByteArray &ua)
{
    // Blind view: the rig views show the look in edit, not the stage.
    if (m_blindView)
        return;
    foreach (Fixture *fixture, m_doc->fixtures())
    {
        if (!fixture->isPatched())
            continue;
        if (fixture->universe() == idx)
            fixture->setChannelValues(ua);
        else if (fixture->crossUniverse() && fixture->universe() < idx)
            fixture->setUniverseChannelValues(idx, ua);   // its later universes
    }
}

/*****************************************************************************
 * Main application Mode
 *****************************************************************************/

void App::enableKioskMode()
{
    // Turn on operate mode
    m_doc->setKiosk(true);
    m_doc->setMode(Doc::Operate);

    // No need for these
    m_tab->removeTab(m_tab->indexOf(FixtureManager::instance()));
    m_tab->removeTab(m_tab->indexOf(FunctionManager::instance()));
    m_tab->removeTab(m_tab->indexOf(ShowManager::instance()));
    m_tab->removeTab(m_tab->indexOf(SimpleDesk::instance()));
    m_tab->removeTab(m_tab->indexOf(InputOutputManager::instance()));

    // Hide the tab bar to save some pixels
    m_tab->tabBar()->hide();

    // No need for the toolbar, nor the show controls (in it, or in the
    // status bar). The tab's tools go home first.
    if (m_mainBar != NULL)
        m_mainBar->setHosting(false);
    delete m_showControls;
    m_showControls = NULL;
    delete m_toolbar;
    m_toolbar = NULL;
    m_mainBar = NULL;   // was m_toolbar's
}

void App::createKioskCloseButton(const QRect& rect)
{
    QPushButton* btn = new QPushButton(VirtualConsole::instance()->contents());
    btn->setIcon(QIcon(":/exit.png"));
    btn->setToolTip(tr("Exit"));
    btn->setGeometry(rect);
    connect(btn, SIGNAL(clicked()), this, SLOT(close()));
    btn->show();
}

void App::startInOperate()
{
    m_unattendedOperate = true;
    slotModeOperate();
    m_unattendedOperate = false;
}

namespace
{
bool s_preshowOffer = true;
}

void App::setPreshowOfferEnabled(bool on)
{
    s_preshowOffer = on;
}

bool App::preshowOfferEnabled()
{
    return s_preshowOffer;
}

bool App::offerPreshowFirst()
{
    /* Not to a start nobody is there for (-p, Open in Operate, the web,
       kiosk), an empty show, or a show that said not to. */
    if (!s_preshowOffer || m_preshowGoing || m_unattendedOperate || m_doc->isKiosk() || m_preshowOffered
        || m_doc->isLocked()
        || m_doc->fixtures().isEmpty() || !m_doc->operateSettings()->preshowFirst())
        return false;
    PreshowCheck *page = PreshowCheck::openShared();
    if (page == nullptr)
        return false;
    noticeVideoTracksOffScreen();
    page->offerOperate([this]() {
        if (m_doc->isLocked())
            return;
        // Passed only once Operate is reached: a No to the questions after
        // it stays in Design, and the next switch offers the page again.
        m_preshowGoing = true;
        slotModeOperate();
        m_preshowGoing = false;
        m_preshowOffered = m_doc->isLocked();
    });
    return true;
}

void App::slotModeOperate()
{
    /* Before the House Opens first (board Q441, the 2026-12-05 walk: it
       used to be offered only once you were already in Operate). Its Go to
       Operate comes back here; Close stays in Design, or in Rehearsal. */
    if (offerPreshowFirst())
        return;
    // Rehearsal -> Operate: it already runs; the lock goes back on.
    if (m_doc->isRehearsalMode())
    {
        m_doc->setMode(Doc::Operate);
        return;
    }

    if (!askBeforeLive())
        return;
    m_doc->setMode(Doc::Operate);

    // The tab in front stays in front, whichever it is (his ask 2026-12-22;
    // Q441 used to go to Run).
    pointToCueResume();
}

bool App::askBeforeLive()
{
    // Mirror slotModeDesign()'s "there's something you might lose" checkpoint
    // in the other direction — but only when there's something genuinely
    // worth flagging: uncommitted programmer values (colors/positions/etc.
    // dragged in the pad/Programming tab but never saved into a scene) that
    // are about to start affecting live output the instant Operate engages.
    // Deliberately NOT gated on Doc::isModified() — that's true almost
    // continuously while actively building a show, so warning on it would
    // be exactly the "friction on every single toggle" this was meant to
    // avoid, not a real heads-up.
    if (m_doc->isProgrammerDirty())
    {
        int result = QMessageBox::warning(
                         this,
                         tr("Switch to Operate Mode"),
                         tr("There are unsaved programmer edits (colors, "
                            "positions, etc. not yet saved into a scene).\n"
                            "Go live anyway? They'll affect output immediately."),
                         QMessageBox::Yes,
                         QMessageBox::No);
        if (result == QMessageBox::No)
            return false;
    }

    /* A Teaching show that looks like a real one (real output let through
       and patched): ask once whether this is meant. A start nobody is there
       to answer (-p, Open in Operate, the web, kiosk) gets the quiet
       notice instead (slotModeChanged()), never a dialog. */
    TeachingSettings *teach = m_doc->teachingSettings();
    if (teach->enabled() && teach->allowOutput() && !m_unattendedOperate && !m_teachingOperateAnswered
        && m_doc->inputOutputMap()->transmitGateStatus().networkOutputs > 0)
    {
        QMessageBox box(QMessageBox::Question, tr("Run this show for real?"),
                        tr("This show is in Teaching mode: the practice features are on, and it "
                           "may be a student copy. Turn Teaching mode off for a real show."),
                        QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, this);
        box.setObjectName(QStringLiteral("teachingOperateBox"));
        box.button(QMessageBox::Yes)->setText(tr("Turn Off Teaching Mode…"));
        box.button(QMessageBox::No)->setText(tr("Operate in Teaching Mode"));
        box.setDefaultButton(QMessageBox::Cancel);
        const int answer = box.exec();
        if (answer == QMessageBox::Yes)
        {
            ShowOperate *lock = m_doc->operateSettings();
            if (lock->hasPin()
                && !ShowSettingsDialog::askForPin(this, lock->pinHash(),
                                                  tr("Enter the PIN to turn Teaching mode off.")))
                return false;
            teach->setEnabled(false);
        }
        else if (answer == QMessageBox::No)
            m_teachingOperateAnswered = true;
        else
            return false;
    }
    return true;
}

/* Why the PIN is asked and where to turn that off: the person at the desk
   may not be the one who ticked it (his report 2026-12-25). */
static QString designLockWords(const QString &ask)
{
    return App::tr("This show asks for its PIN to leave Operate. %1\n\n"
                   "To turn this off: once in Design, untick \"Going back to Design asks for the PIN\" "
                   "in Settings ▸ Operate & PIN.").arg(ask);
}

void App::slotModeRehearsal()
{
    if (m_doc->isRehearsalMode())
        return;
    if (m_doc->mode() == Doc::Operate)
    {
        // Operate -> Rehearsal opens the show to edits: the show's PIN, as
        // leaving Operate for Design asks.
        ShowOperate *lock = m_doc->operateSettings();
        if (lock != nullptr && lock->locksDesign()
            && !ShowSettingsDialog::askForPin(this, lock->pinHash(),
                    designLockWords(tr("Enter the PIN to go to Rehearsal."))))
            return;
        m_doc->setRehearsalMode(true);
        return;
    }
    // Design -> Rehearsal goes live: what going live asks, not the
    // pre-show page (it is not the house opening).
    if (!askBeforeLive())
        return;
    m_doc->setRehearsalMode(true);
    pointToCueResume();
}

void App::syncModeMenu()
{
    if (m_modeMenu == nullptr)
        return;
    m_modeDesignAction->setChecked(m_doc->mode() == Doc::Design);
    m_modeRehearsalAction->setChecked(m_doc->isRehearsalMode());
    m_modeOperateAction->setChecked(m_doc->isLocked());
}

void App::pointToCueResume()
{
    /* After a crash only the Run tab offers the cue the show was on
       (CueRunner::refreshResume()): with another tab in front, say so and
       offer the way there: never a jump from a tab somebody is on. */
    const QString run = tr("Run");
    if (m_doc->isKiosk() || m_cueResume == nullptr || !m_cueResume->hasOffer() || m_tab == nullptr
        || !tabInView(run) || levelHiddenTabs().contains(run))
        return;
    /* Opened again after the stop, in Design: where it was, straight away,
       with the way back. It was said only once somebody went to Operate.
       And on Run, where the show was being run: it opened on the page it was
       last saved on, Fixtures often (2026-12-30). Still in Design until they
       say go. */
    if (m_doc->mode() != Doc::Operate)
    {
        const QString stopped = m_cueResume->stoppedText();
        if (stopped.isEmpty())
            return;
        showContext(run);
        m_resumeNotice = (m_recovering ? tr("Your unsaved changes are back: Save keeps them.") + QLatin1Char(' ')
                                       : QString())
                         + stopped + QLatin1Char(' ') + tr("In Operate, Run offers to pick up there.");
        // What was being said comes back after it (noticeWebEditsRebuilt()'s line).
        if (!oweFilesNotice() && m_viewNotice != nullptr && m_viewNotice->property("wanted").toBool()
            && m_webNoticePending.isEmpty())
            m_webNoticePending = m_viewNoticeText->text();
        showViewNotice(m_resumeNotice, tr("Go to Operate"), [this, run]() {
            hideViewNotice();
            showContext(run);
            slotModeOperate();          // with everything it asks
        });
        m_viewNotice->setProperty("afterStop", m_resumeNotice);
        return;
    }
    const int at = m_tab->currentIndex();
    if (at >= 0 && m_tab->tabBar()->tabData(at).toString() == run)
        return;
    m_resumeNotice = m_cueResume->offerText();
    showViewNotice(m_resumeNotice, tr("Go to Run"), [this, run]() {
        hideViewNotice();
        showContext(run);
    });
}

void App::dropResumeNotice()
{
    if (m_resumeNotice.isEmpty() || m_viewNotice == nullptr)
        return;
    // The Run tab's own offer says it, with the buttons that load it.
    const int at = m_tab->currentIndex();
    const bool onRun = at >= 0 && m_tab->tabBar()->tabData(at).toString() == tr("Run");
    // (Design's line is not Operate's: pointToCueResume() says that one.)
    if (m_cueResume->offerShown() && !onRun && m_resumeNotice == m_cueResume->offerText())
        return;
    // Still in Design: the way back to the show stays, on every tab.
    if (m_doc->mode() != Doc::Operate && m_cueResume->hasOffer())
        return;
    const bool still = m_viewNotice->property("wanted").toBool() && m_viewNoticeText->text() == m_resumeNotice;
    m_resumeNotice.clear();
    if (still)
        hideViewNotice();
    putAwayFilesNotice();           // the line this one took the place of
}

AppSettings *App::openSettings(const QString &page, QWidget *parent)
{
    if (parent == nullptr)
        parent = this;
    /* Running the show: beside the console, to read and for what is this
       computer's -- never a modal window over the GO. */
    if (m_doc->mode() != Doc::Design)
    {
        AppSettings *open = findChild<AppSettings *>(QString(), Qt::FindDirectChildrenOnly);
        if (open == nullptr)
        {
            open = new AppSettings(this, parent);
            open->setAttribute(Qt::WA_DeleteOnClose);
        }
        open->showPage(page.isEmpty() ? m_settingsPage : page);
        open->show();
        open->raise();
        open->activateWindow();
        return open;
    }
    AppSettings settings(this, parent);
    settings.showPage(page.isEmpty() ? m_settingsPage : page);
    settings.exec();
    m_settingsPage = settings.lastPage();
    return nullptr;
}

void App::openShowSettings(int page, QWidget *parent)
{
    const ShowSettingsDialog::Page at = page == ShowSettingsDialog::StageManager ? ShowSettingsDialog::StageManager
                                        : page == ShowSettingsDialog::Crew       ? ShowSettingsDialog::Crew
                                                                                 : ShowSettingsDialog::Hazards;
    if (parent == nullptr)
        parent = this;
    /* Running the show: to read, beside the console -- never a modal window
       over the GO. */
    if (m_doc->mode() != Doc::Design)
    {
        ShowSettingsDialog *view = new ShowSettingsDialog(m_doc, parent, at);
        view->setAttribute(Qt::WA_DeleteOnClose);
        view->show();
        return;
    }
    ShowSettingsDialog dlg(m_doc, parent, at);
    dlg.exec();
}

void App::makeStudentHandout(QWidget *parent)
{
    HandoutOptions options;
    QString why;
    if (!ShowSettingsDialog::askHandoutOptions(m_doc, parent, &options))
        return;
    if (!writeStudentHandout(options, &why))
        QMessageBox::warning(parent, tr("Make Student Handout"), why);
    else if (!ShowSettingsDialog::testMode())
        QMessageBox::information(parent, tr("Make Student Handout"),
                                 tr("The handout is in %1. This show is as it was.")
                                 .arg(QDir::toNativeSeparators(options.path)));
}

void App::resetToHandout()
{
    TeachingSettings *teach = m_doc->teachingSettings();
    const QByteArray snapshot = teach->handoutSnapshot();
    const QByteArray xml = TeachingSettings::unpackSnapshot(snapshot);
    if (xml.isEmpty())
    {
        QMessageBox::warning(this, tr("Reset to Handout"),
                             tr("This show has no handout state to go back to."));
        return;
    }

    /* The handout is a show file: written out, then opened the way any show
       is (its definitions, venue and views included). */
    const QString tmp = QDir(QDir::tempPath()).filePath(
            QStringLiteral("qlcconsole-handout-%1").arg(QCoreApplication::applicationPid())
            + KExtWorkspaceConsole);
    QFile f(tmp);
    if (!f.open(QIODevice::WriteOnly) || f.write(xml) != xml.size())
    {
        QMessageBox::warning(this, tr("Reset to Handout"),
                             tr("Cannot write %1.").arg(QDir::toNativeSeparators(tmp)));
        return;
    }
    f.close();

    const QString file = fileName();
    const QString workspace = m_doc->workspacePath();
    const QString diskShow = m_diskShow;
    const QByteArray diskFingerprint = m_diskFingerprint;
    clearDocument();
    const QFile::FileError error = loadXML(tmp);
    QFile::remove(tmp);
    if (workspace.isEmpty() == false)
        m_doc->setWorkspacePath(workspace);
    setFileName(file);
    noteShowOnDisk(diskShow, diskFingerprint);
    if (m_doc->programmer() != nullptr && m_doc->programmer()->venueCorrections() != nullptr && !file.isEmpty())
        m_doc->programmer()->venueCorrections()->setShowFile(file, true);
    /* The state is kept inside the show, so it can be reset again */
    m_doc->teachingSettings()->setHandoutSnapshot(snapshot);
    if (handleFileError(error) == true)
        m_doc->setModified();
}

bool App::writeStudentHandout(const HandoutOptions &options, QString *why)
{
    QString path = options.path;
    if (!path.endsWith(KExtWorkspaceConsole))
        path += KExtWorkspaceConsole;

    /* The copy is written with its own Teaching and PIN settings
       (TeachingSettings::SaveOverride): the open show is not touched. */
    TeachingSettings::SaveOverride teach;
    teach.enabled = true;
    teach.allowOutput = !options.holdOutput;
    teach.lesson = options.lesson;
    teach.link = options.link;
    teach.handedOut = QDateTime::currentDateTime().toString(Qt::ISODate);
    ShowOperate::SaveOverride lock;
    lock.openInOperate = false;
    lock.pinHash = options.pinHash;
    lock.lockDesign = false;    // a student can still leave Operate
    m_doc->teachingSettings()->setSaveOverride(&teach);
    m_doc->operateSettings()->setSaveOverride(&lock);
    // The copy's level: Student unless the handout dialog says (Q341).
    m_levelSaveOverride = qBound(int(ShowLevel::Student), options.level, int(ShowLevel::Advanced));
    const bool wasModified = m_doc->isModified();
    /* The handout is another show: its own show id and spotter tokens, so
       the real show's printed cards never pair in it and the students are
       never handed the real ones (safety review S2). */
    OutputRuleKeeper *keeper = m_doc->outputRuleKeeper();
    if (keeper != nullptr)
        keeper->beginCopySave();
    const auto endCopy = qScopeGuard([keeper]() {
        if (keeper != nullptr)
            keeper->endCopySave();
    });
    QFile::FileError error = saveXML(path, true);
    /* The file as just written goes into itself, deflated, as the state
       Reset to Handout returns to (a second write, the same show). */
    if (error == QFile::NoError)
    {
        QFile written(path);
        if (written.open(QIODevice::ReadOnly))
        {
            teach.snapshot = TeachingSettings::packSnapshot(written.readAll());
            written.close();
            error = saveXML(path, true);
        }
    }
    m_doc->teachingSettings()->setSaveOverride(nullptr);
    m_doc->operateSettings()->setSaveOverride(nullptr);
    m_levelSaveOverride = -1;
    if (wasModified)
        m_doc->setModified();
    if (error != QFile::NoError)
    {
        if (why != nullptr)
            *why = tr("Cannot write %1.").arg(QDir::toNativeSeparators(path));
        return false;
    }

    VenueCorrections *venues = m_doc->programmer()->venueCorrections();
    QString venueWhy;
    if (!venues->venueNames().isEmpty()
        && !venues->writeHandoutSidecarFor(path, options.dropPractice, options.dropNames, &venueWhy)
        && !venueWhy.isEmpty())
    {
        if (why != nullptr)
            *why = venueWhy;
        return false;
    }
    return true;
}

void App::slotModeDesign()
{
    /* A show set to ask for its PIN here (Settings ▸ Operate & PIN, off by
       default) stays in Operate unless it is given. */
    ShowOperate *lock = m_doc->operateSettings();
    if (m_doc->isLocked() && lock != nullptr && lock->locksDesign()
        && !ShowSettingsDialog::askForPin(this, lock->pinHash(),
                designLockWords(tr("Enter the PIN to go back to Design."))))
        return;

    if (m_doc->masterTimer()->runningFunctions() > 0)
    {
        /* UX review M3: mid-show, this is one click from a dark stage. The
           safe answer is the default (Return and Esc both keep the show),
           and the words say what happens, not "running functions". */
        QMessageBox box(QMessageBox::Warning, tr("Switch to Design"),
                        tr("The show is running. Going to Design stops every cue and the stage goes dark."),
                        QMessageBox::NoButton, this);
        QPushButton *keep = box.addButton(tr("Keep Running"), QMessageBox::RejectRole);
        QPushButton *stopEdit = box.addButton(tr("Stop the Show and Edit"), QMessageBox::DestructiveRole);
        stopEdit->setObjectName(QStringLiteral("stopTheShowAndEdit"));
        keep->setObjectName(QStringLiteral("keepRunning"));
        box.setDefaultButton(keep);
        box.setEscapeButton(keep);
        box.exec();
        if (box.clickedButton() != stopEdit)
            return;
        m_doc->masterTimer()->stopAllFunctions();
    }

    m_liveEditVirtualConsoleAction->setChecked(false);
    m_doc->setMode(Doc::Design);
}

void App::slotModeDesignAsked()
{
    ShowOperate *lock = m_doc->operateSettings();
    const bool pinLocked = lock != nullptr && lock->locksDesign();
    /* Bench XT25 (0.7): a press on Operate took a quiet show back to Design
       with no word. Leaving Operate always asks now; a running show or a
       PIN asks in slotModeDesign() instead, so the person meets one
       question. Staying is the default (Return and Esc). Rehearsal is open
       to edits already: leaving it asks only over a running show. */
    if (m_doc->isLocked() && !pinLocked && m_doc->masterTimer()->runningFunctions() == 0)
    {
        QMessageBox box(QMessageBox::Question, tr("Leave Operate"),
                        tr("Go back to Design? The console keys, the boards and the Run tab stop running "
                           "the show and edit it instead."),
                        QMessageBox::NoButton, this);
        box.setObjectName(QStringLiteral("leaveOperateBox"));
        QPushButton *stay = box.addButton(tr("Stay in Operate"), QMessageBox::RejectRole);
        QPushButton *go = box.addButton(tr("Go to Design"), QMessageBox::AcceptRole);
        stay->setObjectName(QStringLiteral("stayInOperate"));
        go->setObjectName(QStringLiteral("goToDesign"));
        box.setDefaultButton(stay);
        box.setEscapeButton(stay);
        box.exec();
        if (box.clickedButton() != go)
            return;
    }
    slotModeDesign();
}

void App::updateLiveEditActions()
{
    /* Live Edit edits the show in Operate: not in Design, and not in a show
       that asks for its PIN to leave Operate (docs/features/getting-started.md, Show settings).
       Kept from here alone, on a mode change and on a change of the lock
       (a show loaded from web access in Operate brings its own). */
    if (m_liveEditAction == nullptr || m_doc == nullptr)
        return;
    // Rehearsal mode leaves the show open: no PIN stands in the way there.
    const bool locked = m_doc->operateSettings() != nullptr
                        && m_doc->operateSettings()->locksDesign() && !m_doc->isRehearsalMode();
    const bool on = m_doc->mode() == Doc::Operate && !locked;
    m_liveEditAction->setEnabled(on);
    m_liveEditVirtualConsoleAction->setEnabled(on);
    m_captureLiveEditsAction->setEnabled(on);
    if (!on && m_captureLiveEditsAction->isChecked())
        m_captureLiveEditsAction->setChecked(false);
}

void App::slotModeToggleFromWeb()
{
    /* Q204: nobody is at the console to answer Teaching's "Run this show
       for real?" -- the phone's toggle skips it. */

    /* A page may not take a show with a PIN out of Operate on its own,
       whether or not the way out at the computer asks for the PIN. */
    const ShowOperate *op = m_doc->operateSettings();
    if (m_doc->isLocked() && op != nullptr && op->hasPin() && !op->locksDesign())
    {
        if (!ShowSettingsDialog::askForPin(this, op->pinHash(),
                tr("A web page asks to take this show back to Design. Enter the show's PIN to allow it, "
                   "or Cancel to stay in Operate.")))
            return;
        // Somebody here may have left Operate while it was asked: never back into it.
        if (m_doc->mode() != Doc::Operate)
            return;
    }
    const bool was = m_unattendedOperate;
    m_unattendedOperate = true;
    slotModeToggle();
    m_unattendedOperate = was;
}

void App::slotModeToggle()
{
    if (m_doc->mode() == Doc::Design)
        slotModeOperate();
    else if (m_unattendedOperate)
        slotModeDesign();           // the phone's toggle: nobody at the console to answer
    else
        slotModeDesignAsked();
}

void App::sayUnguardedStops()
{
    /* A board whose own default guards its STOP with Shift, set off in this
       show (board Q392): said in the footer going into Operate (its chip
       blinks too, SurfaceChips). Operate is not held up. */
    if (m_doc->deskRecord() == nullptr)
        return;
    const QStringList open = m_doc->deskRecord()->unguardedStops();
    if (!open.isEmpty())
        FooterBar::problem(this, open.join(QStringLiteral("   ")), SurfaceChips::kStopWarnMs);
}

void App::slotRehearsalModeChanged(bool on)
{
    syncModeMenu();
    updateLiveEditActions();
    const QString words = tr("Rehearsal mode: the show runs for real and editing is open. "
                             "Stop takes one press; a double-click goes to a cue.");
    if (on)
        statusBar()->showMessage(words, 8000);
    else if (statusBar()->currentMessage() == words)
        statusBar()->clearMessage();
    if (on || !m_doc->isLocked())
        return;
    /* Rehearsal -> Operate: Doc::mode() was Operate all along, so
       slotModeChanged() heard nothing. What going to Operate does is done
       here: the screens show the stage, and what to know is said. */
    setBlindView(false);
    noticeVideoTracksOffScreen();
    sayUnguardedStops();
}

void App::slotModeChanged(Doc::Mode mode)
{
    // In a show the footer's chips are the show's: a problem folds sooner.
    if (FooterBar *bar = qobject_cast<FooterBar *>(statusBar()))
        bar->setProblemTime(mode == Doc::Operate ? FooterBar::kOperateMs : FooterBar::kDesignMs);
    // Re-check on every mode change: going to Operate is exactly when "can this
    // rig actually output?" matters, and it's the last moment before someone
    // starts running cues.
    updateOutputReadiness();
    applyTabLabelMode();       // the lock on the Connections and Fixtures tabs

    if (mode == Doc::Design)
        m_videoOffScreenWarned.clear();
    bool teachingSaid = false;
    if (mode == Doc::Operate && m_doc->teachingSettings()->enabled() && !m_teachingNoticeShown)
    {
        teachingSaid = true;
        /* Every way into Operate reaches here, kiosk and the web included:
           a quiet line, never a dialog. */
        m_teachingNoticeShown = true;
        showViewNotice(tr("This show is in Teaching mode. Practice features are on and real output "
                          "is %1. For a real show, turn Teaching mode off in Settings ▸ Teaching.")
                       .arg(m_doc->teachingSettings()->allowOutput() ? tr("allowed") : tr("held")),
                       tr("Teaching Settings…"), [this]() { openSettings(QStringLiteral("teaching")); });
    }
    updateTeachingStatus();
    // A video track still in Build or Train: said going into Operate.
    if (mode == Doc::Operate && !teachingSaid)
        noticeVideoTracksOffScreen();

    if (mode == Doc::Operate)
        sayUnguardedStops();

    if (mode == Doc::Operate)
    {
        /* Disable editing features */
        m_fileNewAction->setEnabled(false);
        m_fileOpenAction->setEnabled(false);
        if (m_fileTemplatesMenu != nullptr)
            m_fileTemplatesMenu->setEnabled(false);
        enableOpenRecent();
        updateEarlierSavesMenu();
        updateLiveEditActions();

        m_modeToggleAction->setIcon(QIcon(":/design.png"));
        m_modeToggleAction->setText(tr("Design"));
        m_modeToggleAction->setToolTip(tr("Switch to design mode"));


        // A muted rig never survives into a live show: Design's Blind goes
        // off. In Operate the same button is the Blind VIEW -- the screens
        // show the look in edit, the stage plays the run (LIVE_BLIND.md) --
        // and it starts Live.
        if (m_doc != NULL)
            m_doc->inputOutputMap()->setOutputInhibited(false);
        setBlindView(false);
        if (m_controlBlindAction != NULL)
        {
            m_controlBlindAction->setEnabled(true);
            m_controlBlindAction->setChecked(false);
            m_controlBlindAction->setToolTip(tr(
                "Blind view: the plot, the studio and every fixture picture show the cue "
                "you are editing in the Show Tree, not the stage. The stage keeps playing "
                "the run; nothing on the wire changes. Off: they show the stage (Live). "
                "Lit blue while on."));
        }
    }
    else if (mode == Doc::Design)
    {
        /* Enable editing features */
        m_fileNewAction->setEnabled(true);
        m_fileOpenAction->setEnabled(true);
        setBlindView(false);
        if (m_fileTemplatesMenu != nullptr)
            m_fileTemplatesMenu->setEnabled(true);
        enableOpenRecent();
        updateEarlierSavesMenu();
        if (m_controlBlindAction != NULL)
        {
            m_controlBlindAction->setEnabled(true);
            m_controlBlindAction->setChecked(m_doc != NULL && m_doc->inputOutputMap()->outputInhibited());
            m_controlBlindAction->setToolTip(blindDesignTip());
        }
        updateLiveEditActions();

        m_modeToggleAction->setIcon(QIcon(":/operate.png"));
        m_modeToggleAction->setText(tr("Operate"));
        m_modeToggleAction->setToolTip(tr("Switch to operate mode"));

    }

    // The "under timeline control" chip + exit button are Operate-only.
    slotTimelineControlChanged();
    updateBlindLook();      // the footer from the state, whichever way the mode changed
    keepKeyboardOnPageSoon();
}

/*****************************************************************************
 * Actions and toolbar
 *****************************************************************************/

void App::initActions()
{
    /* File actions */
    m_fileNewAction = new QAction(QIcon(":/filenew.png"), tr("&New"), this);
    // ⌘N is the tab's own New (Edit ▸ New, slotNewThing()).
    m_fileNewAction->setShortcut(newShowShortcut());
    m_fileNewAction->setShortcutContext(Qt::ApplicationShortcut);
    m_fileNewAction->setAutoRepeat(false);
    m_fileNewAction->setToolTip(tr("Close this show and start a new one (%1)")
                                    .arg(newShowShortcut().toString(QKeySequence::NativeText)));
    connect(m_fileNewAction, &QAction::triggered, this, &App::slotFileNewAsking);

    m_fileOpenAction = new QAction(QIcon(":/fileopen.png"), tr("&Open"), this);
    m_fileOpenAction->setShortcut(QKeySequence("CTRL+O"));
    connect(m_fileOpenAction, SIGNAL(triggered(bool)), this, SLOT(slotFileOpen()));

    // File ▸ Import ▸ Any Supported File…: the submenu's last entry, the
    // one Import there used to be (it picks the importer by extension). The
    // typed entries above it come from importSources().
    m_fileImportAction = new QAction(QIcon(":/fileimport.png"), tr("&Any Supported File…"), this);
    m_fileImportAction->setObjectName(QStringLiteral("fileImport_any"));
    m_fileImportAction->setToolTip(tr("Import any file the app can read, picking the importer "
                                       "by its extension, without replacing what's already open"));
    connect(m_fileImportAction, SIGNAL(triggered(bool)), this, SLOT(slotFileImport()));

    m_fileSaveAction = new QAction(QIcon(":/filesave.png"), tr("&Save"), this);
    m_fileSaveAction->setShortcut(QKeySequence("CTRL+S"));
    /* Application-wide, not window-wide. Saving the workspace is an operation
       on the DOCUMENT, and the document is the same one whichever window has
       focus -- so Cmd+S has to work from the Lighting Studio pulled off into
       its own window, which is exactly where somebody has been arranging a rig
       for an hour and most wants to save. */
    m_fileSaveAction->setShortcutContext(Qt::ApplicationShortcut);
    m_fileSaveAction->setShortcutContext(Qt::ApplicationShortcut);
    connect(m_fileSaveAction, SIGNAL(triggered(bool)), this, SLOT(slotFileSave()));

    m_fileSaveAsAction = new QAction(QIcon(":/filesaveas.png"), tr("Save &As…"), this);
    m_fileSaveAsAction->setObjectName(QStringLiteral("fileSaveAs"));
    m_fileSaveAsAction->setShortcut(saveAsShortcut());
    m_fileSaveAsAction->setShortcutContext(Qt::ApplicationShortcut);
    connect(m_fileSaveAsAction, SIGNAL(triggered(bool)), this, SLOT(slotFileSaveAs()));

    /* Control actions */
    m_modeToggleAction = new QAction(QIcon(":/operate.png"), tr("&Operate"), this);
    m_modeToggleAction->setToolTip(tr("Switch to operate mode"));
    m_modeToggleAction->setShortcut(OperateLock::modeShortcut());
    m_modeToggleAction->setAutoRepeat(false);   // held down: once, not to and fro
    connect(m_modeToggleAction, SIGNAL(triggered(bool)), this, SLOT(slotModeToggle()));

    /* The mode button's ▾ (REHEARSAL_MODE.md B): the three modes by name.
       Not in the Control menu (its item count stays flat): the button and
       Ctrl+Alt+F12 reach Rehearsal. */
    m_modeMenu = new QMenu(this);
    m_modeMenu->setObjectName(QStringLiteral("modeMenu"));
    QActionGroup *modes = new QActionGroup(m_modeMenu);
    m_modeDesignAction = m_modeMenu->addAction(tr("Design"), this, [this]() {
        if (m_doc->mode() != Doc::Design)
            slotModeDesignAsked();      // as the button itself: a slip of the mouse asks
        syncModeMenu();
    });
    m_modeRehearsalAction = m_modeMenu->addAction(tr("Rehearsal"), this, [this]() {
        slotModeRehearsal();
        syncModeMenu();
    });
    m_modeRehearsalAction->setObjectName(QStringLiteral("modeRehearsal"));
    m_modeRehearsalAction->setShortcut(QKeySequence(QStringLiteral("CTRL+ALT+F12")));
    m_modeRehearsalAction->setAutoRepeat(false);    // held down: once
    m_modeRehearsalAction->setToolTip(tr("Rehearsal mode: the show runs for real with editing open"));
    addAction(m_modeRehearsalAction);      // the shortcut works from anywhere
    m_modeOperateAction = m_modeMenu->addAction(tr("Operate"), this, [this]() {
        if (!m_doc->isLocked())
            slotModeOperate();
        syncModeMenu();
    });
    for (QAction *a : { m_modeDesignAction, m_modeRehearsalAction, m_modeOperateAction })
    {
        a->setCheckable(true);
        modes->addAction(a);
    }
    connect(m_doc, &Doc::modeChanged, this, [this]() { syncModeMenu(); });
    connect(m_doc, &Doc::rehearsalModeChanged, this, &App::slotRehearsalModeChanged);
    syncModeMenu();

    m_controlMonitorAction = new QAction(QIcon(":/grid.png"), tr("&Lighting Studio"), this);
    // NOT Cmd+M — macOS reserves that for Minimize, which swallowed it.
    m_controlMonitorAction->setShortcut(QKeySequence("CTRL+SHIFT+M"));
    m_controlMonitorAction->setToolTip(tr("Lighting Studio — 2D plot, rigging & fixture layout"));
    connect(m_controlMonitorAction, SIGNAL(triggered(bool)), this, SLOT(slotControlMonitor()));

    m_addressToolAction = new QAction(QIcon(":/diptool.png"), tr("Address Tool"), this);
    connect(m_addressToolAction, SIGNAL(triggered()), this, SLOT(slotAddressTool()));

    /* QLC+ 4's Full Screen, back (it went with the slim toolbar): Ctrl+F11
       as QLC+ had it, and on macOS the system's own ⌃⌘F (Ctrl+F11 there is
       ⌘F11, which QLC+ 4 used too and still works). The -f flag sets it. */
    m_controlFullScreenAction = new QAction(QIcon(":/fullscreen.png"), tr("Full Screen"), this);
    m_controlFullScreenAction->setObjectName(QStringLiteral("viewFullScreen"));
    m_controlFullScreenAction->setCheckable(true);
    m_controlFullScreenAction->setAutoRepeat(false);
#if defined(Q_OS_MACOS)
    m_controlFullScreenAction->setShortcuts({ QKeySequence(Qt::META | Qt::CTRL | Qt::Key_F),
                                              QKeySequence(Qt::CTRL | Qt::Key_F11) });
#else
    m_controlFullScreenAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_F11));
#endif
    m_controlFullScreenAction->setToolTip(tr("Fill the screen with the main window, or put it back"));
    connect(m_controlFullScreenAction, SIGNAL(triggered(bool)), this, SLOT(slotControlFullScreen()));

    /* QLC+ 4's Monitor: each fixture's channels and their values, a
       universe at a time, in a window of its own (Classic's toolbar has it). */
    m_dmxMonitorAction = new QAction(QIcon(":/monitor.png"), tr("DMX Monitor"), this);
    m_dmxMonitorAction->setObjectName(QStringLiteral("viewDmxMonitor"));
    m_dmxMonitorAction->setToolTip(tr("Every fixture's channels and their values, live, a universe at a time"));
    connect(m_dmxMonitorAction, &QAction::triggered, this, &App::slotDmxMonitor);

    m_controlBlackoutAction = new QAction(QIcon(":/blackout.png"), tr("Toggle &Blackout"), this);
    m_controlBlackoutAction->setCheckable(true);
    m_controlBlackoutAction->setIconText(tr("Blackout"));
    m_controlBlackoutAction->setToolTip(tr("Blackout: every light to zero, whatever is running. "
                                           "Fixtures set to ignore Blackout (house and work lights, "
                                           "power relays -- Output Rules…) stay as they are. "
                                           "Lit red while on."));
    connect(m_controlBlackoutAction, SIGNAL(triggered(bool)), this, SLOT(slotControlBlackout()));
    m_controlBlackoutAction->setChecked(m_doc->inputOutputMap()->blackout());

    // Blind — global output inhibit: mute the physical rig while the 2D preview
    // keeps updating, so looks can be built without hitting the stage. Design-mode
    // only (disabled in Operate; forced off on →Operate). Sibling of Blackout.
    m_controlBlindAction = new QAction(QIcon(":/blind.png"), tr("Blind"), this);
    m_controlBlindAction->setCheckable(true);
    m_controlBlindAction->setIconText(tr("Blind"));
    m_controlBlindAction->setToolTip(blindDesignTip());
    connect(m_controlBlindAction, SIGNAL(triggered(bool)), this, SLOT(slotControlBlind(bool)));
    m_controlBlindAction->setChecked(m_doc->inputOutputMap()->outputInhibited());


    // Follow MIDI Time Code — global toggle (moved out of the Show Manager
    // toolbar so it is reachable from anywhere and MIDI-mappable via a VC
    // FollowTimecode button). Arms/disarms MTC-follow on the current show.
    m_followMtcAction = new QAction(QIcon(":/clock.png"),
                                    tr("Follow MIDI Time &Code"), this);
    m_followMtcAction->setCheckable(true);
    m_followMtcAction->setToolTip(tr(
        "Follow incoming MIDI Time Code (e.g. from Logic) on the current show. "
        "The timeline chases the timecode; when it stops, the show holds for "
        "manual GO. Set the source/offset in the Show Manager toolbar."));
    connect(m_followMtcAction, SIGNAL(toggled(bool)),
            this, SLOT(slotFollowTimecodeToggled(bool)));

    // Last-look persistence: a stopped/finished show holds its final look instead
    // of blacking out (Operate). The toggle enables/disables the behaviour; the
    // clear action drops a currently-held look (also a MIDI-mappable VCButton).
    m_lastLookAction = new QAction(QIcon(":/star.png"), tr("Hold at &End"), this);
    m_lastLookAction->setCheckable(true);
    m_lastLookAction->setChecked(m_doc->lastLookEnabled());
    m_lastLookAction->setToolTip(tr(
        "Hold at end: when a show stops or ends (Operate), keep its final look "
        "on the rig instead of blacking out, until the next cue takes over. "
        "Unticking it drops the look being held now."));
    connect(m_lastLookAction, SIGNAL(toggled(bool)),
            this, SLOT(slotLastLookToggled(bool)));

    /* No Control ▸ Auto Move in Black (Q91): the Show Tree's MIB button is
       the show's one switch (Build's Move in black menu follows it). */

    // Exit / resume timeline control — an Operate-mode VC takeover. While a show
    // is driving the rig, checking this suspends the timeline's output (the
    // Virtual Console owns the rig) while the playhead keeps tracking timecode,
    // so unchecking resumes exactly where the timeline now is. Enabled only when
    // a show is actually running in Operate. Sibling of the transport controls.
    m_timelineSuspendAction = new QAction(QIcon(":/player_pause.png"),
                                          tr("Exit &Timeline Control"), this);
    m_timelineSuspendAction->setCheckable(true);
    m_timelineSuspendAction->setEnabled(false);
    m_timelineSuspendAction->setToolTip(tr(
        "Suspend the running timeline so the Virtual Console owns the rig. The "
        "playhead keeps tracking timecode; turn off to resume timeline control. "
        "Available while a show is running in Operate mode."));
    connect(m_timelineSuspendAction, SIGNAL(triggered(bool)),
            this, SLOT(slotControlTimelineSuspend(bool)));

    m_liveEditAction = new QAction(QIcon(":/liveedit.png"), tr("Live Edit a Function"), this);
    connect(m_liveEditAction, SIGNAL(triggered()), this, SLOT(slotFunctionLiveEdit()));
    m_liveEditAction->setEnabled(false);

    m_liveEditVirtualConsoleAction = new QAction(QIcon(":/liveedit_vc.png"), tr("Toggle Virtual Console Live Edit"), this);
    connect(m_liveEditVirtualConsoleAction, SIGNAL(triggered()), this, SLOT(slotLiveEditVirtualConsole()));
    m_liveEditVirtualConsoleAction->setCheckable(true);
    m_liveEditVirtualConsoleAction->setEnabled(false);

    m_captureLiveEditsAction = new QAction(QIcon(":/liveedit.png"), tr("Capture Live Edits"), this);
    m_captureLiveEditsAction->setToolTip(tr("Record VC fader/XYPad changes and fold them back into running scenes"));
    m_captureLiveEditsAction->setCheckable(true);
    m_captureLiveEditsAction->setEnabled(false);
    connect(m_captureLiveEditsAction, SIGNAL(toggled(bool)), this, SLOT(slotCaptureLiveEdits(bool)));

    m_captureStoreAction = new QAction(QIcon(":/filesave.png"), tr("Store"), this);
    m_captureStoreAction->setToolTip(tr("Open the diff dialog to commit captured edits to scenes"));
    m_captureStoreAction->setVisible(false);
    m_captureStoreAction->setEnabled(false);
    connect(m_captureStoreAction, SIGNAL(triggered()), this, SLOT(slotCaptureStore()));

    m_captureUndoAction = new QAction(QIcon(":/back.png"), tr("Undo Last Store"), this);
    m_captureUndoAction->setToolTip(tr("Revert the most recent capture commit"));
    m_captureUndoAction->setVisible(false);
    m_captureUndoAction->setEnabled(false);
    connect(m_captureUndoAction, SIGNAL(triggered()), this, SLOT(slotCaptureUndo()));

    m_dumpDmxAction = new QAction(QIcon(":/add_dump.png"), tr("Dump DMX Values to a Function"), this);
    /* Cmd/Ctrl+D is Duplicate in every list; Dump DMX is Opt/Alt+Cmd/Ctrl+D. */
    m_dumpDmxAction->setShortcut(QKeySequence("CTRL+ALT+D"));
    connect(m_dumpDmxAction, SIGNAL(triggered()), this, SLOT(slotDumpDmxIntoFunction()));

    m_controlPanicAction = new QAction(QIcon(":/panic.png"), tr("Stop ALL Functions!"), this);
    m_controlPanicAction->setShortcut(stopAllShortcut());
    // The show controls' button says the short form (iconText); the Control
    // menu keeps the full name.
    m_controlPanicAction->setIconText(tr("Stop All"));
    m_controlPanicAction->setToolTip(tr("Stop ALL functions (%1) and put every fixture at rest: "
                                        "fog and haze off, effects stopped. Its arrow: Fade and Stop.")
            .arg(m_controlPanicAction->shortcut().toString(QKeySequence::NativeText)));
    connect(m_controlPanicAction, SIGNAL(triggered(bool)), this, SLOT(slotControlPanic()));
    // The Run tab's own STOP ALL and Blackout (R1) trigger these.
    CueRunner::setSafetyActions(m_controlPanicAction, m_controlBlackoutAction);

    m_fadeAndStopMenu = new QMenu();
    QAction *fade1 = new QAction(tr("Fade 1 Second and Stop"), this);
    fade1->setData(QVariant(1000));
    connect(fade1, SIGNAL(triggered()), this, SLOT(slotFadeAndStopAll()));
    m_fadeAndStopMenu->addAction(fade1);

    QAction *fade5 = new QAction(tr("Fade 5 Seconds and Stop"), this);
    fade5->setData(QVariant(5000));
    connect(fade5, SIGNAL(triggered()), this, SLOT(slotFadeAndStopAll()));
    m_fadeAndStopMenu->addAction(fade5);

    QAction *fade10 = new QAction(tr("Fade 10 Seconds and Stop"), this);
    fade10->setData(QVariant(10000));
    connect(fade10, SIGNAL(triggered()), this, SLOT(slotFadeAndStopAll()));
    m_fadeAndStopMenu->addAction(fade10);

    QAction *fade30 = new QAction(tr("Fade 30 Seconds and Stop"), this);
    fade30->setData(QVariant(30000));
    connect(fade30, SIGNAL(triggered()), this, SLOT(slotFadeAndStopAll()));
    m_fadeAndStopMenu->addAction(fade30);

    m_controlPanicAction->setMenu(m_fadeAndStopMenu);

    /* Help actions. The app's own guides (HelpBrowser), opened on what is
       in front; the stock QLC+ reference, online, kept for what is unchanged
       from it. */
    m_helpContextAction = new QAction(QIcon(":/help.png"), tr("qlcconsole &Help"), this);
    /* F1, and the system's own help key where that is another one (⌘? on a
       Mac). On Windows and Linux it is F1: set twice, one key was two of the
       same item's, "ambiguous", and did nothing. */
    QList<QKeySequence> helpKeys { QKeySequence(Qt::Key_F1) };
    const QKeySequence systemHelp(QKeySequence::HelpContents);
    if (!systemHelp.isEmpty() && !helpKeys.contains(systemHelp))
        helpKeys << systemHelp;
    m_helpContextAction->setShortcuts(helpKeys);
    m_helpContextAction->setShortcutContext(Qt::ApplicationShortcut);
    m_helpContextAction->setToolTip(tr("Help on what you're looking at"));
    connect(m_helpContextAction, &QAction::triggered, this, &App::slotHelpContext);

    /* "Why is this on?" on the light selected last in any view (⌘I, "Get
       Info"): a shortcut, not a menu entry -- the right-click menus have it. */
    QAction *whyOn = new QAction(WhyOnPanel::actionText(), this);
    whyOn->setObjectName(QStringLiteral("whyOnShortcut"));
    whyOn->setShortcut(WhyOnPanel::shortcut());
    whyOn->setShortcutContext(Qt::ApplicationShortcut);
    connect(whyOn, &QAction::triggered, this, [this]() { WhyOnPanel::showForSelection(m_doc, this); });
    addAction(whyOn);

    /* The main cue list's GO and Back (docs/design/SHOW_CONTROL_DESIGN.md), from any
       window: what the footer's "Next:" says GO plays. */
    m_cueGoAction = new QAction(tr("GO (Main Cue List)"), this);
    m_cueGoAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Return));
    m_cueGoAction->setShortcutContext(Qt::ApplicationShortcut);
    m_cueGoAction->setAutoRepeat(false);   // held down: once, never a run of cues
    connect(m_cueGoAction, &QAction::triggered, this, [this]() {
        m_doc->showControl()->run({ ShowControl::Go, QString(), QString() }, ShowControl::RouteKey);
    });
    /* The one GO path (docs/design/RUN_COMMANDS.md): whatever asks for a
       GO, Back, Stop... -- the Run tab, a VC Cue Runner, the pad, the
       Control Map, OSC, MSC -- asks ShowControl::run(), which comes here. */
    /* Q203: what Teaching's instructor flags held back from a GO, and why. */
    connect(m_doc->showControl(), &ShowControl::outHeld, this, [this](const QString &what) {
        showViewNotice(tr("Show control %1").arg(what));
    });
    m_doc->showControl()->setRunHandler([this](const ShowControl::Request &r, ShowControl::Route route) {
        return runCommand(r, route);
    });
    /* Sub GO on a cue with no sub-cues fires its hits as their own buttons
       would: a Flash when a VC button holds the hit as Flash (the Run tab's
       hit strip reads it the same way). */
    m_doc->showControl()->setHitFlashOf([](quint32 hit) {
        for (const VCButton *b : UsedBy::allVcButtons())
            if (b->hits().contains(hit))
                return b->action() == VCButton::Flash;
        return false;
    });
    /* A board's Blind job (Q355) is the console's Blind button: one rule,
       a mute in Design and the Blind view in Operate. Its light follows it. */
    m_doc->controlMap()->setBlindHandler([this]() { toggleBlind(); },
                                         [this]() { return m_controlBlindAction != NULL && m_controlBlindAction->isChecked(); });
    connect(m_controlBlindAction, &QAction::toggled, m_doc->controlMap(), &ControlMap::refreshLamps);
    /* The double-GO guard (board Q233; its rules at ShowControl::run()):
       this computer's window, for a show that doesn't say its own. A
       hold shows on the footer's Next chip at once, not at the next poll. */
    m_doc->showControl()->setGoGuardMs(goGuardMs());
    /* The Blackout key guard (board Q369): every board key's Blackout held
       for a second where this computer's setting says; the footer shows it
       arming, and why it did nothing when let go too soon. */
    {
        BlackoutKeyGuard *guard = m_doc->controlMap()->blackoutGuard();
        guard->setMode(BlackoutKeyGuard::Mode(blackoutKeyGuard()));
        connect(guard, &BlackoutKeyGuard::arming, this,
                [this, guard](const QString &text) { statusBar()->showMessage(text, guard->holdMs() + 1500); });
        connect(guard, &BlackoutKeyGuard::said, this,
                [this](const QString &text) { statusBar()->showMessage(text, 8000); });
        /* The Virtual Console lost the keyboard to another widget: a VC
           Blackout button's key held there never sees its release (Q369
           review). The app losing it altogether: KeyTriggers. */
        connect(qApp, &QApplication::focusChanged, this, [guard](QWidget *old, QWidget *now) {
            VirtualConsole *vc = VirtualConsole::instance();
            if (vc == nullptr || old == nullptr || !(old == vc || vc->isAncestorOf(old)))
                return;
            if (now != nullptr && (now == vc || vc->isAncestorOf(now)))
                return;
            guard->releaseComputerKeys();
        });
        connect(guard, &BlackoutKeyGuard::toggled, this, [this, guard](bool on) {
            // The arming line is over: what it did, where the key was held.
            if (guard->isGuardedNow())
                statusBar()->showMessage(on ? tr("Blackout on") : tr("Blackout off"), 4000);
        });
    }
    connect(m_doc->showControl(), &ShowControl::commandHeld, this, [this]() { slotUpdateStandby(); });
    m_cueBackAction = new QAction(tr("Back (Main Cue List)"), this);
    m_cueBackAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Return));
    m_cueBackAction->setShortcutContext(Qt::ApplicationShortcut);
    m_cueBackAction->setAutoRepeat(false);   // held down: once, never a run of cues
    connect(m_cueBackAction, &QAction::triggered, this, [this]() {
        m_doc->showControl()->run({ ShowControl::Back, QString(), QString() }, ShowControl::RouteKey);
    });
    /* ...and its Sub GO / Sub Back (docs/design/SUBCUES_DESIGN.md): through the sub-cues
       of the cue playing, 4.S1, 4.S2..., while GO goes on to 5. ⌥⌘↩ / ⌥⌘⇧↩
       on macOS (Qt's CTRL is ⌘ there). */
    m_cueSubGoAction = new QAction(tr("Sub GO (Main Cue List)"), this);
    m_cueSubGoAction->setShortcut(cueSubGoShortcut());
    m_cueSubGoAction->setShortcutContext(Qt::ApplicationShortcut);
    m_cueSubGoAction->setAutoRepeat(false);   // held down: once, never a run of cues
    // Through show control, as GO is: what came of it is reported the
    // same way (Connections → Devices → Show control & sync, last command).
    connect(m_cueSubGoAction, &QAction::triggered, this, [this]() {
        m_doc->showControl()->run({ ShowControl::SubGo, QString(), QString() }, ShowControl::RouteKey);
    });
    m_cueSubBackAction = new QAction(tr("Sub Back (Main Cue List)"), this);
    m_cueSubBackAction->setShortcut(cueSubBackShortcut());
    m_cueSubBackAction->setShortcutContext(Qt::ApplicationShortcut);
    m_cueSubBackAction->setAutoRepeat(false);   // held down: once, never a run of cues
    connect(m_cueSubBackAction, &QAction::triggered, this, [this]() {
        m_doc->showControl()->run({ ShowControl::SubBack, QString(), QString() }, ShowControl::RouteKey);
    });

    m_helpIndexAction = new QAction(tr("QLC+ Reference (online)"), this);
    m_helpIndexAction->setShortcut(QKeySequence("SHIFT+F1"));
    connect(m_helpIndexAction, SIGNAL(triggered(bool)), this, SLOT(slotHelpIndex()));

    m_helpAboutAction = new QAction(QIcon(":/qlcconsole.png"), tr("&About qlcconsole"), this);
    // macOS relocates this to the application menu ("About QLC+").
    m_helpAboutAction->setObjectName(QStringLiteral("helpAbout"));
    m_helpAboutAction->setMenuRole(QAction::AboutRole);
    connect(m_helpAboutAction, SIGNAL(triggered(bool)), this, SLOT(slotHelpAbout()));

    /* Software Update (UpdateManager): GitHub Releases, never during a show.
       Gone entirely when IT has turned update checks off. */
    m_checkUpdatesAction = new QAction(tr("Check for Updates…"), this);
    m_checkUpdatesAction->setObjectName(QStringLiteral("checkForUpdates"));
    m_checkUpdatesAction->setMenuRole(QAction::NoRole);   // stays in Help on macOS
    m_checkUpdatesAction->setVisible(UpdateChecker::isDisabledByPolicy() == false);
    connect(m_checkUpdatesAction, &QAction::triggered, this, [this]() {
        if (m_updateManager != nullptr)
            m_updateManager->checkNow();
    });

    /* Settings action */
    // "Settings…" on every platform, as the help calls it; macOS moves it to
    // the application menu (PreferencesRole) and keeps the title.
    m_appSettingsAction = new QAction(QIcon(":/configure.png"), tr("&Settings…"), this);
    m_appSettingsAction->setObjectName(QStringLiteral("appSettings"));
    m_appSettingsAction->setShortcut(QKeySequence(tr("CTRL+,", "Settings")));
    m_appSettingsAction->setMenuRole(QAction::PreferencesRole);
    connect(m_appSettingsAction, &QAction::triggered, this, [this]() { openSettings(); });

    if (QLCFile::hasWindowManager() == false)
    {
        m_quitAction = new QAction(QIcon(":/exit.png"), tr("Quit qlcconsole"), this);
        m_quitAction->setShortcut(QKeySequence("CTRL+ALT+Backspace"));
        connect(m_quitAction, SIGNAL(triggered(bool)), this, SLOT(close()));
    }
}

void App::initToolBar()
{
    m_toolbar = new QWidget(this);
    m_toolbar->setObjectName("MainToolBar");
    // Its own height, never a share of the window's: the tabs take the rest.
    m_toolbar->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    QVBoxLayout *column = new QVBoxLayout(m_toolbar);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    QWidget *row = new QWidget(m_toolbar);
    QHBoxLayout *rowLayout = new QHBoxLayout(row);
    rowLayout->setContentsMargins(4, 0, 4, 0);
    column->addWidget(row);
    // A hairline under it, as under a QMainWindow toolbar area.
    QFrame *line = new QFrame(m_toolbar);
    line->setObjectName("MainToolBarLine");
    line->setFrameShape(QFrame::HLine);
    line->setFrameShadow(QFrame::Plain);
    line->setFixedHeight(1);
    line->setForegroundRole(QPalette::Mid);
    column->addWidget(line);
    if (QVBoxLayout *central = qobject_cast<QVBoxLayout *>(centralWidget()->layout()))
        central->insertWidget(0, m_toolbar);

    // A macOS-native "unified title bar" merge (icons sitting level with the
    // window title, like Safari/Mail) was attempted here and repeatedly
    // failed for months of iteration -- root-caused 2026-09-03: Qt's
    // setUnifiedTitleAndToolBarOnMac() on the Cocoa platform plugin never
    // actually creates a native NSToolbar object (confirmed both by a
    // documented Qt/Cocoa limitation and, directly, by instrumenting
    // AppKit's own NSWindow.toolbar and finding it nil at every check, on
    // two separate machines). Every native call this toolbar tried
    // (NSWindowToolbarStyleUnifiedCompact included) was therefore setting a
    // property on a toolbar that never existed -- structurally incapable of
    // doing anything, not a timing bug. A real fix needs an actual
    // NSToolbar built in Objective-C++; deliberately not pursued (Branson's
    // call) since it's macOS-only new surface area and Windows/Linux have no
    // equivalent "unified title bar" concept to begin with -- a toolbar as
    // its own row is already the normal, correct look there. This bar is
    // an ordinary row on every platform (since 2026-10 not even a
    // QMainWindow toolbar, see above), following the same "Toolbar Style"
    // preference as everything else (applyTabLabelMode()).

    // Native-first layout: the full command set lives in the menu bar (see
    // initMenuBar). This bar is the ONE row above the tabs (MainBar): the
    // current tab's own tools on the left, borrowed from the tab while it
    // is on show, and the live show controls pinned on the right. It used
    // to be two rows -- this bar's big icon-over-word show buttons (~58 px)
    // and then each tab's own toolbar (~36 px) -- about 94 px before any
    // content. Settings can move the show controls to the status bar
    // instead (applyShowControlsPlacement()).
    m_mainBar = new MainBar(row);
    rowLayout->addWidget(m_mainBar);

    m_showControls = new ShowControls(m_doc, m_controlPanicAction, m_controlBlackoutAction,
                                      m_controlBlindAction, m_modeToggleAction, m_mainBar);
    m_mainBar->setShowControls(m_showControls, m_showControls->modeSwitch());
    m_showControls->setModeMenu(m_modeMenu);
    // The Run tab's mode and BLIND chips click as these do, in its own window too.
    CueRunner::setShowActions(m_modeToggleAction, m_controlBlindAction);
}

QString App::showControlsPlacementKey()
{
    return QStringLiteral("workspace/showControlsPlacement");
}

void App::setShowControlsPlacement(int placement)
{
    if (placement != ShowControlsInStatusBar)
        placement = ShowControlsInTopBar;
    QSettings().setValue(showControlsPlacementKey(), placement);
    if (placement == m_showControlsPlacement)
        return;
    m_showControlsPlacement = placement;
    applyShowControlsPlacement();
}

void App::applyShowControlsPlacement()
{
    if (m_toolbar == NULL || m_mainBar == NULL || m_showControls == NULL)
        return;     // kiosk: neither

    if (m_showControlsPlacement == ShowControlsInStatusBar)
    {
        // The top is the tab's alone again: its tools go home to its own
        // top edge, and this bar has nothing left to show.
        m_mainBar->setHosting(false);
        m_toolbar->hide();
        m_showControls->setInStatusBar(true);
        statusBar()->addPermanentWidget(m_showControls);     // last: rightmost
        statusBar()->addPermanentWidget(m_showControls->modeSwitch());
        m_showControls->show();
        m_showControls->modeSwitch()->show();
    }
    else
    {
        statusBar()->removeWidget(m_showControls);
        statusBar()->removeWidget(m_showControls->modeSwitch());
        m_showControls->setInStatusBar(false);
        m_mainBar->setShowControls(m_showControls, m_showControls->modeSwitch());
        m_mainBar->setHosting(true);
        m_mainBar->hostTabTools(m_tab != NULL ? m_tab->currentWidget() : NULL);
        m_toolbar->show();
    }
}

void App::initMenuBar()
{
    QMenuBar* mb = menuBar();

    /* ---- File ---- */
    QMenu* fileMenu = mb->addMenu(tr("&File"));
    fileMenu->addAction(m_fileNewAction);
    {
        // New from Template (forum survey Q180): a show to start from.
        QMenu *templates = fileMenu->addMenu(tr("New from &Template"));
        m_fileTemplatesMenu = templates;
        templates->setObjectName(QStringLiteral("fileNewFromTemplate"));
        templates->setToolTipsVisible(true);
        foreach (const ShowTemplate &t, showTemplates())
        {
            QAction *a = templates->addAction(t.title);
            a->setToolTip(t.toolTip);
            a->setData(t.resource);
            const QString resource = t.resource;
            connect(a, &QAction::triggered, this, [this, resource]() {
                newFromTemplate(resource);
            });
        }
    }
    fileMenu->addAction(m_fileOpenAction);
    // Recent-files list becomes an "Open Recent" submenu (kept up to date by
    // updateFileOpenMenu(); no longer attached to the removed toolbar button).
    updateFileOpenMenu("");
    if (m_fileOpenMenu != NULL)
    {
        m_fileOpenMenu->setTitle(tr("Open &Recent"));
        fileMenu->addMenu(m_fileOpenMenu);
    }
    // The way back from a bad save: the last ten and one a day, kept beside the show.
    m_earlierSavesMenu = fileMenu->addMenu(tr("&Earlier Saves"));
    m_earlierSavesMenu->setObjectName(QStringLiteral("fileEarlierSaves"));
    m_earlierSavesMenu->setToolTipsVisible(true);
    connect(m_earlierSavesMenu, &QMenu::aboutToShow, this, &App::countEarlierSavesCues);
    // Another computer may have saved it since.
    connect(fileMenu, &QMenu::aboutToShow, this, &App::updateEarlierSavesMenu);
    updateEarlierSavesMenu();
    m_fileImportMenu = fileMenu->addMenu(QIcon(":/fileimport.png"), tr("&Import"));
    m_fileImportMenu->setObjectName(QStringLiteral("fileImportMenu"));
    populateImportMenu(m_fileImportMenu);
    fileMenu->setObjectName(QStringLiteral("fileMenu"));
    ShowLevel *level = ShowLevel::instance();
    level->bind(m_fileImportMenu->menuAction(), QStringLiteral("file.import"));
    /* The groups (2026-12-05): open a show | save it | this show's own
       settings and tools | the app's (Settings, Quit: the app menu on macOS). */
    fileMenu->addSeparator();
    fileMenu->addAction(m_fileSaveAction);
    fileMenu->addAction(m_fileSaveAsAction);
    {
        QAction *collect = new QAction(tr("Collect for &Transfer…"), this);
        collect->setObjectName(QStringLiteral("fileCollectForTransfer"));
        collect->setToolTip(tr("Write the show and every definition and script it uses "
                               "that is not part of the app into one folder, to take to "
                               "another computer"));
        connect(collect, &QAction::triggered, this, &App::slotFileCollectForTransfer);
        fileMenu->addAction(collect);
        level->bind(collect, QStringLiteral("file.collect"));
        fileMenu->addSeparator();

        // Settings at This Show: what is saved with the show (Q180). In
        // Operate too, to read.
        m_fileShowSettingsAction = new QAction(tr("Show Se&ttings…"), this);
        m_fileShowSettingsAction->setObjectName(QStringLiteral("fileShowSettings"));
        // The show's settings beside the app's: ⌘, and ⇧⌘, on every tab.
        m_fileShowSettingsAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Comma));
        m_fileShowSettingsAction->setShortcutContext(Qt::ApplicationShortcut);
        m_fileShowSettingsAction->setToolTip(tr("Settings, at the pages saved with this show: Operate and "
                                                "its PIN, output, its network, hazards, the crew, Teaching, "
                                                "tabs and features"));
        connect(m_fileShowSettingsAction, &QAction::triggered, this,
                [this]() { openSettings(QStringLiteral("operate")); });
        fileMenu->addAction(m_fileShowSettingsAction);

        // Upgrade this show (docs/design/WORKFLOW_DESIGN.md §3.7): the W5 converter
        // over every chaser and collection, Capture into palettes, one undo
        // step. Opened from here, the Show Tree's banner and the Run tab's
        // empty state; only while there is something to upgrade.
        QAction *upgrade = new QAction(tr("&Upgrade This Show…"), this);
        upgrade->setObjectName(QStringLiteral("fileUpgradeShow"));
        upgrade->setToolTip(tr("Make the show's cue-list chasers Show Tree cue lists, checked channel "
                               "for channel, and raw scenes palettes: every part optional, one undo step"));
        connect(upgrade, &QAction::triggered, this, [this]() {
            ShowTreeView *view = ShowTreeView::instance();
            if (view == nullptr)
                return;
            switchToTabContaining(view);
            view->openUpgrade();
            // A Classic QLC+ show now with a Show Tree: offer the view
            // that shows it (once).
            offerConsoleViewAfterUpgrade();
        });
        fileMenu->addAction(upgrade);
        level->bind(upgrade, QStringLiteral("file.upgrade"));
        // The Run tab's empty state offers it too (Q62), by the same rule.
        CueRunner::setUpgradeAction(upgrade);
        m_fileUpgradeAction = upgrade;
        m_upgradeCheck = new QTimer(this);
        m_upgradeCheck->setSingleShot(true);
        m_upgradeCheck->setInterval(1000);
        connect(m_upgradeCheck, &QTimer::timeout, this, &App::updateUpgradeAvailable);
        // An import, a chaser made or deleted, a show opened, the upgrade itself.
        auto recheck = [this]() {
            if (m_doc->loadStatus() != Doc::Loading)
                m_upgradeCheck->start();
        };
        connect(m_doc, &Doc::functionAdded, m_upgradeCheck, recheck);
        connect(m_doc, &Doc::functionRemoved, m_upgradeCheck, recheck);
        // A chaser given a note or a cue number, a scene changed: it may have something to upgrade now.
        connect(m_doc, &Doc::functionChanged, m_upgradeCheck, recheck);
        connect(m_doc, &Doc::loaded, m_upgradeCheck, recheck);
        if (m_doc->showTree() != nullptr)
            connect(m_doc->showTree(), &ShowTreeController::changed, m_upgradeCheck, recheck);
        connect(fileMenu, &QMenu::aboutToShow, this, [this]() {
            if (m_upgradeCheck->isActive())
            {
                m_upgradeCheck->stop();
                updateUpgradeAvailable();
            }
        });
        updateUpgradeAvailable();
    }
    fileMenu->addSeparator();
    fileMenu->addAction(m_appSettingsAction);      // → app menu on macOS
    // Quit: m_quitAction only exists when there's no window manager (kiosk/RPi).
    // On macOS it's NULL and, now that we own the menu bar, Qt no longer supplies
    // a working Quit — so provide one with QuitRole (→ app menu) + the standard
    // shortcut (⌘Q on macOS, Ctrl+Q elsewhere).
    {
        QAction *quitAction = m_quitAction;
        if (quitAction == NULL)
        {
            quitAction = new QAction(tr("Quit qlcconsole"), this);
            connect(quitAction, SIGNAL(triggered(bool)), this, SLOT(close()));
        }
        quitAction->setObjectName(QStringLiteral("fileQuit"));
        quitAction->setMenuRole(QAction::QuitRole);
        quitAction->setShortcut(quitShortcut());
        // Same reasoning as Save: quitting is an application-level act.
        quitAction->setShortcutContext(Qt::ApplicationShortcut);
        fileMenu->addAction(quitAction);
    }
    /* What the level folds out of File goes to its More line (Q249). */
    fileMenu->addSeparator();
    level->addMoreLine(fileMenu);

    /* ---- Edit: Undo / Redo, named (open 24) ---- */
    {
        // Each tab's own history (Q81): Build's, the Show Tree's (one shared
        // history with the palette operations), the Lighting Studio's rig
        // undo and Connections' patch undo (Q115). Other tabs have none yet, and the menu says so instead of
        // reaching into another tab's history. The menu names the step; ⌘Z /
        // ⇧⌘Z stay each tab's own shortcuts (a second binding here would
        // make them ambiguous, or fire twice), so the keys are in the text
        // (menuTextWithKeys()), not the action's shortcut.
        QMenu *editMenu = mb->addMenu(tr("&Edit"));
        QAction *undo = editMenu->addAction(menuTextWithKeys(tr("Undo"), QKeySequence::Undo));
        undo->setObjectName(QStringLiteral("editUndo"));
        QAction *redo = editMenu->addAction(menuTextWithKeys(tr("Redo"), QKeySequence::Redo));
        redo->setObjectName(QStringLiteral("editRedo"));
        auto current = [this]() -> QWidget * {
            return m_tab != nullptr ? m_tab->currentWidget() : nullptr;
        };
        auto programming = [current]() -> ProgrammingManager * {
            QWidget *w = current();
            ProgrammingManager *pm = qobject_cast<ProgrammingManager *>(w);
            return pm != nullptr ? pm : (w != nullptr ? w->findChild<ProgrammingManager *>() : nullptr);
        };
        auto treeView = [current]() -> ShowTreeView * {
            QWidget *w = current();
            ShowTreeView *v = qobject_cast<ShowTreeView *>(w);
            return v != nullptr ? v : (w != nullptr ? w->findChild<ShowTreeView *>() : nullptr);
        };
        // The rig's undo: the Lighting Studio's own, and the Fixtures tab's
        // (its ⌘Z is the same history -- patch, properties, renames).
        auto studio = [current]() -> Monitor * {
            QWidget *w = current();
            if (qobject_cast<FixtureManager *>(w) != nullptr)
                return Monitor::instance();
            Monitor *m = qobject_cast<Monitor *>(w);
            return m != nullptr ? m : (w != nullptr ? w->findChild<Monitor *>() : nullptr);
        };
        // Connections' ⌘Z: Undo Patch Change (one step, no redo).
        auto connections = [current]() -> InputOutputManager * {
            return qobject_cast<InputOutputManager *>(current());
        };
        connect(editMenu, &QMenu::aboutToShow, this,
                [this, undo, redo, programming, treeView, studio, connections]() {
            QString u, r;
            bool known = true;
            if (ProgrammingManager *pm = programming())
            {
                u = pm->undoText();
                r = pm->redoText();
            }
            else if (treeView() != nullptr && m_doc->showTree() != nullptr)
            {
                ShowTreeController *st = m_doc->showTree();
                u = st->canUndoShared() ? st->sharedUndoText() : QString();
                r = st->canRedoShared() ? st->sharedRedoText() : QString();
            }
            else if (Monitor *m = studio())
            {
                // The rig's undo has no names; its redo, only for what the
                // Fixtures tab makes and renames.
                u = m->canUndo() ? tr("rig change") : QString();
                r = m->canRedo() ? tr("rig change") : QString();
            }
            else if (connections() != nullptr)
            {
                const PatchUndo *pu = m_doc->inputOutputMap() != nullptr ? m_doc->inputOutputMap()->patchUndo()
                                                                         : nullptr;
                u = pu != nullptr && pu->canUndo() ? tr("Patch Change") : QString();
            }
            else
                known = false;
            if (!known)
            {
                undo->setText(menuTextWithKeys(tr("Nothing to undo on this tab"), QKeySequence::Undo));
                undo->setToolTip(tr("Undo works in Build, the Show Tree, Fixtures, the Lighting Studio and "
                                    "Connections so far"));
                undo->setEnabled(false);
                redo->setText(menuTextWithKeys(tr("Redo"), QKeySequence::Redo));
                redo->setEnabled(false);
                return;
            }
            undo->setToolTip(QString());
            undo->setText(menuTextWithKeys(u.isEmpty() ? tr("Undo") : tr("Undo %1").arg(u),
                                           QKeySequence::Undo));
            undo->setEnabled(!u.isEmpty());
            redo->setText(menuTextWithKeys(r.isEmpty() ? tr("Redo") : tr("Redo %1").arg(r),
                                           QKeySequence::Redo));
            redo->setEnabled(!r.isEmpty());
        });
        connect(undo, &QAction::triggered, this, [programming, treeView, studio, connections]() {
            if (ProgrammingManager *pm = programming())
                QMetaObject::invokeMethod(pm, "slotUndo");
            else if (ShowTreeView *v = treeView())
                QMetaObject::invokeMethod(v, "slotUndo");
            else if (Monitor *m = studio())
                m->undo();
            else if (InputOutputManager *io = connections())
                io->slotUndoPatch();
        });
        connect(redo, &QAction::triggered, this, [programming, treeView, studio]() {
            if (ProgrammingManager *pm = programming())
                QMetaObject::invokeMethod(pm, "slotRedo");
            else if (ShowTreeView *v = treeView())
                QMetaObject::invokeMethod(v, "slotRedo");
            else if (Monitor *m = studio())
                m->redo();
        });

        /* ⌘N: the tab's own New, named for what it would make where you are
           ("New Cue After 0.0.3"). One key for the whole app, its own
           windows too: no tab binds it itself (two on one key fire neither). */
        editMenu->addSeparator();
        QAction *newHere = editMenu->addAction(tr("New"));
        newHere->setObjectName(QStringLiteral("editNewHere"));
        newHere->setShortcut(newThingShortcut());
        newHere->setShortcutContext(Qt::ApplicationShortcut);
        newHere->setAutoRepeat(false);
        connect(editMenu, &QMenu::aboutToShow, this, [this, newHere]() {
            // Never greyed: a disabled item's key would do nothing and not say why.
            const NewThing thing = newThing();
            newHere->setText(thing.label.isEmpty() ? tr("New") : thing.label);
            newHere->setToolTip(thing.whyNot);
        });
        connect(newHere, &QAction::triggered, this, &App::slotNewThing);
    }

    /* ---- View: tools + jump to a workspace tab ---- */
    QMenu* viewMenu = mb->addMenu(tr("&View"));
    /* View ▸ Workspace (board Q35/Q36): which tabs show -- Classic QLC+,
       qlcconsole, Everything, or Custom… once the show has tabs or features
       of its own. Saved with the show; only the tabs change. */
    {
        QMenu *workspace = viewMenu->addMenu(tr("Workspace"));
        workspace->setObjectName(QStringLiteral("viewWorkspaceMenu"));
        QActionGroup *group = new QActionGroup(workspace);
        group->setExclusive(true);
        const struct { WorkspaceView view; const char *name; const char *tip; } views[] = {
            { ClassicView, "viewWorkspaceClassic",
              QT_TR_NOOP("The QLC+ tabs, in QLC+'s order: Fixtures, Functions, Shows, "
                         "Virtual Console, Simple Desk, Inputs/Outputs") },
            { ConsoleView, "viewWorkspaceConsole",
              QT_TR_NOOP("Connections, Fixtures, Lighting Studio, Show Tree, Timeline, Virtual "
                         "Console and Run; Simple Desk opens from the Window menu; Build and "
                         "Functions are in Everything") },
            { EverythingView, "viewWorkspaceEverything",
              QT_TR_NOOP("Every tab") } };
        for (const auto &v : views)
        {
            QAction *a = workspace->addAction(workspaceViewName(v.view));
            a->setObjectName(QString::fromLatin1(v.name));
            a->setToolTip(tr(v.tip));
            a->setStatusTip(tr(v.tip));
            a->setCheckable(true);
            a->setData(int(v.view));
            group->addAction(a);
            const WorkspaceView view = v.view;
            connect(a, &QAction::triggered, this, [this, view]() { chooseWorkspaceView(view); });
            m_workspaceViewActions << a;
        }
        /* The fourth of the choices, and the one ticked once anything was
           changed in its window (the owner, 2026-12-27: Everything stayed
           ticked over a set of tabs of their own). */
        m_chooseTabsAction = workspace->addAction(tr("Custom…"));
        m_chooseTabsAction->setObjectName(QStringLiteral("viewTabsAction"));
        m_chooseTabsAction->setCheckable(true);
        group->addAction(m_chooseTabsAction);
        connect(m_chooseTabsAction, &QAction::triggered, this, &App::chooseCustomWorkspace);
        /* The level beside the view (board Q249): how much each tab shows.
           Saved with the show; a Teaching show asks the PIN to go up. */
        workspace->addSeparator();
        QActionGroup *levels = new QActionGroup(workspace);
        levels->setExclusive(true);
        for (int l = ShowLevel::Student; l <= ShowLevel::Advanced; ++l)
        {
            QAction *a = workspace->addAction(ShowLevel::name(ShowLevel::Level(l)));
            a->setObjectName(QStringLiteral("viewLevel%1").arg(ShowLevel::name(ShowLevel::Level(l))));
            a->setCheckable(true);
            a->setData(l);
            levels->addAction(a);
            connect(a, &QAction::triggered, this, [this, l]() { requestLevel(l); });
            m_levelActions << a;
        }
        updateWorkspaceViewActions();
        viewMenu->addSeparator();
    }
    // m_controlMonitorAction (Ctrl+Shift+M) is deliberately NOT added to this
    // menu — Lighting Studio is a regular tab now, so it already gets a jump
    // entry from the loop below like every other tab; adding this too would
    // just duplicate it. The action itself (and its shortcut) still exists
    // and still works via slotControlMonitor().
    viewMenu->addAction(m_addressToolAction);
    viewMenu->addAction(m_dmxMonitorAction);
    level->bind(m_addressToolAction, QStringLiteral("view.addresstool"));
    level->bind(m_dmxMonitorAction, QStringLiteral("view.dmxmonitor"));

    /* The rig overview is a way of LOOKING at the show, so it belongs in the
       View menu next to the tab jumps rather than buried in the Lighting Studio
       footer -- it is not a studio tool, it is a window onto the whole rig. The
       footer button stays as the in-context way to reach it. */
    m_rigOverviewAction = viewMenu->addAction(tr("Rig Overview…"));
    m_rigOverviewAction->setShortcut(QKeySequence("CTRL+SHIFT+R"));
    m_rigOverviewAction->setToolTip(tr("An angled, read-only view of the whole rig"));
    connect(m_rigOverviewAction, &QAction::triggered, this, &App::slotRigOverview);

    /* Quick focus: aligning the rig before a show (docs/design/FOCUS_MODE_DESIGN.md). The
       Lighting Studio (Focus ▾) and the Rig Overview have it on their bars;
       this is the same thing from anywhere, and View + Menu on the controller
       asks too. */
    QAction *focusAct = viewMenu->addAction(tr("Quick Focus…"));
    focusAct->setObjectName(QStringLiteral("focusModeMenuAction"));
    focusAct->setShortcut(QKeySequence("CTRL+ALT+F"));
    focusAct->setToolTip(tr("Quick focus: aim each light at its reference and nudge its calibration until it lands there"));
    connect(focusAct, &QAction::triggered, this, &App::slotFocusMode);

    /* The venue menu (Q150), the one the footer's venue chip opens: from
       here too, in every view (Classic hides the chip until there is a
       venue). */
    QAction *venueAct = viewMenu->addAction(tr("Venue…"));
    venueAct->setObjectName(QStringLiteral("viewVenueAction"));
    venueAct->setToolTip(tr("Switch, make, rename or check the venue: the room the show is in"));
    venueAct->setVisible(ShowFeatures::isOn(ShowFeatures::Venues));
    connect(venueAct, &QAction::triggered, this, [this]() { openVenueMenu(); });
    m_venueAction = venueAct;

    /* View ▸ Footer: which chips the footer shows, each with its icon;
       saved for this computer. Safety chips stay (greyed, checked). Its items
       are made as it opens, so the menu bar's item count does not grow. */
    m_footerMenu = viewMenu->addMenu(tr("Footer"));
    m_footerMenu->setObjectName(QStringLiteral("viewFooterMenu"));
    m_footerMenu->menuAction()->setToolTip(tr("Choose which chips the footer shows (right-click one in the footer to hide it)"));
    connect(m_footerMenu, &QMenu::aboutToShow, this, &App::populateFooterMenu);
    /* View ▸ Tips (docs/design/TIPS.md): this computer's switch, the same
       one as Settings ▸ Appearance ▸ Tips (the owner chose both, 2026-12-18). */
    m_viewTipsAction = viewMenu->addAction(tr("Tips"));
    m_viewTipsAction->setObjectName(QStringLiteral("viewTips"));
    m_viewTipsAction->setCheckable(true);
    m_viewTipsAction->setChecked(Tips::enabled());
    m_viewTipsAction->setToolTip(tr("A tip in the footer, once, when there is a faster way to do what you just "
                                    "did. Never in Operate. Settings ▸ Appearance ▸ Tips brings back the ones "
                                    "you've seen."));
    connect(m_viewTipsAction, &QAction::toggled, this, [](bool on) { Tips::instance()->setEnabled(on); });

    viewMenu->addSeparator();
    // Blind: what the screens show against the stage -- Design mutes the
    // rig, Operate shows the look in edit (LIVE_BLIND.md). Moved here from
    // Control, so the menus keep their count.
    viewMenu->addAction(m_controlBlindAction);
    viewMenu->addAction(m_controlFullScreenAction);
    viewMenu->setObjectName(QStringLiteral("viewMenu"));
    viewMenu->addSeparator();
    level->addMoreLine(viewMenu);

    /* Appearance -- theme, toolbar style and the speed masters' beat -- is in Settings ▸ Appearance (Q65); View is
       only what you look at. */

    /* ---- Fixtures: document-wide fixture actions ----
     * Import/Export/Remap and Channels Fade Configuration used to live on
     * Fixture Manager's own toolbar, but none of them act on a specific
     * tree row (they're document-wide), so a right-click context menu
     * doesn't fit them the way it fits Properties/Remove — this menu is
     * their home instead (2026-09-03 modernization pass). */
    if (FixtureManager::instance() != NULL)
    {
        QMenu* fixturesMenu = mb->addMenu(tr("F&ixtures"));

        // Launches the standalone Fixture Editor (qlcconsole-fixtureeditor)
        // — editing fixture DEFINITIONS (channels/modes/capabilities), not
        // Fixture Manager's own patch/properties. Branson specifically asked
        // for the editor here, not a jump to the Fixture Manager tab (which
        // is already one click away via its own tab, and via View's jump
        // list) — this menu's whole reason to exist is actions that don't
        // live anywhere else yet.
        QAction* editorAction = fixturesMenu->addAction(tr("Fixture Editor…"));
        connect(editorAction, &QAction::triggered, this, [this]() {
            AppUtil::launchFixtureEditor(QString(), this);
        });
        QAction* updatesAction = fixturesMenu->addAction(tr("Definition Updates…"));
        updatesAction->setObjectName(QStringLiteral("fixturesDefinitionUpdates"));
        updatesAction->setToolTip(tr("Your fixture definitions that are older than the current "
                                     "version, and updating them"));
        connect(updatesAction, &QAction::triggered, this, [this]() {
            DefinitionUpdatesDialog dlg(m_doc, this);
            dlg.exec();
            AppUtil::updateDefinitionUpdatesStatus(m_doc);
        });
        fixturesMenu->addSeparator();

        FixtureManager::instance()->populateFixturesMenu(fixturesMenu);
        // Fixture tools are Standard: at Student the menu is its More line.
        fixturesMenu->setObjectName(QStringLiteral("fixturesMenu"));
        for (QAction *a : fixturesMenu->actions())
            if (!a->isSeparator())
                level->bind(a, QStringLiteral("fixtures.tools"));
        // Moved here from File (2026-12-06): the definitions the show carries.
        // Same level key as when it was in File, so Student still hides it.
        QAction *showDefs = new QAction(tr("Fixture &Definitions…"), this);
        showDefs->setObjectName(QStringLiteral("fileShowDefinitions"));
        showDefs->setToolTip(tr("The definitions and scripts this show carries, and how each "
                                "compares with this computer's"));
        connect(showDefs, &QAction::triggered, this, [this]() {
            ShowDifferencesDialog dlg(m_doc, this, true);
            dlg.exec();
        });
        fixturesMenu->addAction(showDefs);
        level->bind(showDefs, QStringLiteral("file.showdefinitions"));
        fixturesMenu->addSeparator();
        level->addMoreLine(fixturesMenu);
    }

    /* ---- Control: playback + live editing ---- */
    QMenu* ctrlMenu = mb->addMenu(tr("&Control"));
    {
        // This computer's boards, desk and hazard keys (board Q417 A): the one
        // window that replaced Desk Set-Up. First in Control (2026-12-05): what
        // controls the show, beside the controls themselves.
        QAction *surfaces = new QAction(tr("Control Sur&faces…"), this);
        surfaces->setObjectName(QStringLiteral("controlSurfaces"));
        surfaces->setToolTip(tr("The control surfaces this computer has found, its desk (GO, Back, STOP, "
                                "Grand Master) and its hazard keys"));
        connect(surfaces, &QAction::triggered, this, [this]() { ControlSurfacesWindow::open(m_doc, this); });
        ctrlMenu->addAction(surfaces);
        // Student keeps its quarter-smaller menu (levels_test): a board plugged in at
        // Student is still offered its set-up, and the footer chip opens the window.
        level->bind(surfaces, QStringLiteral("file.controlsurfaces"));
        ctrlMenu->addSeparator();
    }
    ctrlMenu->addAction(m_modeToggleAction);
    ctrlMenu->addSeparator();
    ctrlMenu->addAction(m_controlBlackoutAction);
    ctrlMenu->addSeparator();
    ctrlMenu->addAction(m_controlPanicAction);      // fade-and-stop options as submenu
    ctrlMenu->addAction(m_dumpDmxAction);
    ctrlMenu->addSeparator();
    ctrlMenu->addAction(m_cueGoAction);
    ctrlMenu->addAction(m_cueBackAction);
    ctrlMenu->addAction(m_cueSubGoAction);
    ctrlMenu->addAction(m_cueSubBackAction);
    ctrlMenu->addSeparator();
    QMenu* liveMenu = ctrlMenu->addMenu(tr("&Live Edit"));
    liveMenu->addAction(m_liveEditAction);
    liveMenu->addAction(m_liveEditVirtualConsoleAction);
    liveMenu->addAction(m_captureLiveEditsAction);
    liveMenu->addAction(m_captureStoreAction);
    liveMenu->addAction(m_captureUndoAction);
    ctrlMenu->addSeparator();
    ctrlMenu->addAction(m_followMtcAction);
    ctrlMenu->addAction(m_timelineSuspendAction);
    /* Hold at End is the one item (unticking it drops a held look); Clear
       Hold at End left the menu to pay for the levels (WORKSPACE_LEVELS
       §3), and stays a VC button's action. */
    ctrlMenu->addAction(m_lastLookAction);
    ctrlMenu->setObjectName(QStringLiteral("controlMenu"));
    level->bind(m_dumpDmxAction, QStringLiteral("control.dumpdmx"));
    level->bind(liveMenu->menuAction(), QStringLiteral("control.liveedit"));
    level->bind(m_followMtcAction, QStringLiteral("control.followmtc"));
    level->bind(m_timelineSuspendAction, QStringLiteral("control.timeline"));
    level->bind(m_lastLookAction, QStringLiteral("control.holdatend"));
    ctrlMenu->addSeparator();
    level->addMoreLine(ctrlMenu);

    /* ---- Window: every view, wherever it is ----
       "the menubar needs a windows thing so I can find them .. if I break out
       a tab it's hard to find". Each view is listed with its shortcut and
       brings it forward -- the tab, or its own window when it has been broken
       out (marked so). A broken-out view can be put back from here, one or
       all of them. */
    QMenu* windowMenu = mb->addMenu(tr("&Window"));
    windowMenu->setObjectName("windowMenu");
    m_windowMenu = windowMenu;
    for (int i = 0; i < m_tabOriginals.size(); i++)
    {
        QAction* jump = windowMenu->addAction(m_tabOriginals.at(i).second,
                                              m_tabOriginals.at(i).first);
        // Ctrl+Shift+<n> (⇧⌘n on macOS), numbered by the view's tabs
        // (updateWindowJumps()): the plain Ctrl+<n> row is taken by Build ▸
        // Scenes' "new function" shortcuts.
        /* Resolve by LABEL, not by construction order. Detaching a view calls
           removeTab(), so every index after it shifts and a raw
           setCurrentIndex(i) lands on the wrong page -- or on nothing at all
           for the detached view itself. */
        const QString label = m_tabOriginals.at(i).first;
        jump->setData(label);
        if (label == tr("Functions"))
        {
            jump->setObjectName(QStringLiteral("windowFunctions"));
            jump->setToolTip(tr("Every function by type: the QLC+ Function Manager"));
            connect(jump, &QAction::triggered, this, &App::showFunctions);
        }
        else
            connect(jump, &QAction::triggered, this, [this, label]() {
                showContext(label);
            });
        m_windowJumps << jump;
    }
    // Then the tabs the view hides (no shortcut), after this line.
    m_windowHiddenSeparator = windowMenu->addSeparator();
    m_windowHiddenSeparator->setObjectName(QStringLiteral("windowHiddenTabs"));
    /* The tabs the level hides, in one line (WORKSPACE_LEVELS §4): it says
       which, with the switch (updateWindowJumps()). */
    m_windowMoreTabs = windowMenu->addAction(QString());
    m_windowMoreTabs->setObjectName(QStringLiteral("windowMoreTabs"));
    connect(m_windowMoreTabs, &QAction::triggered, this, [this]() {
        offerLevelSwitch(m_windowMoreTabs->data().toInt(),
                         tr("At the %1 level the window also has: %2.")
                         .arg(ShowLevel::name(ShowLevel::Level(m_windowMoreTabs->data().toInt())),
                              m_windowMoreTabs->property("tabNames").toString()));
    });
    m_windowMoreTabs->setVisible(false);
    m_windowJumpsEnd = windowMenu->addSeparator();
    /* The Rig Overview is a window of its own, so it is offered here too, not
       only under View: the Window menu is where people go looking for one
       ("there's no option in Windows"). The same action, so one shortcut. */
    windowMenu->addAction(m_rigOverviewAction);
    /* Every cue's crew calls in one window ("we should have a window or menu
       item for calls if we're gonna manage them .. having that buried in the
       cue stack makes it really hard to find"): the cue page's Calls… opens
       the same one. */
    QAction *crewCalls = windowMenu->addAction(tr("Crew Calls…"));
    crewCalls->setObjectName(QStringLiteral("windowCrewCalls"));
    crewCalls->setToolTip(tr("Every cue's calls to the crew: the standby and GO words each station's phone shows"));
    connect(crewCalls, &QAction::triggered, this, [this]() { CrewCallsWindow::open(m_doc, this); });
    /* Effects live in Build ▸ Effects (Q68); no Window item for them, which
       only jumped to that tab (Q97). */
    EffectDesigner::plugIntoWorkbench();
    /* Then every other window that is open, between these two lines
       (listOpenWindows()): "when we open a sub window .. that should be
       listed under windows?" */
    m_windowOpenSeparator = windowMenu->addSeparator();
    m_windowOpenSeparator->setVisible(false);
    m_windowOpenEnd = windowMenu->addSeparator();
    m_windowDockMenu = windowMenu->addMenu(tr("Put Back in Main Window"));
    m_windowDockAll = windowMenu->addAction(tr("Put All Back in Main Window"));
    connect(m_windowDockAll, &QAction::triggered, this, &App::reattachAllContexts);
    m_windowBreakOut = windowMenu->addAction(tr("Move to Its Own Window"));
    m_windowBreakOut->setObjectName(QStringLiteral("windowBreakOut"));
    connect(m_windowBreakOut, &QAction::triggered, this, [this]() {
        /* The Shows viewer clicked last (it has the focus): it moves, not
           its tab -- the same item, no second one (Q442). */
        if (ViewerDock *pane = focusedPane())
            pane->breakOut();
        else if (m_tab != NULL && m_tab->currentIndex() >= 0)
            slotDetachContext(m_tab->currentIndex());
    });
    /* Shift-click a tab to open it in a window is a preference, not a
       window: Settings ▸ Appearance (WORKSPACE_LEVELS §3). */
    windowMenu->addSeparator();
    QAction *minimize = windowMenu->addAction(tr("Minimize"));
    minimize->setShortcut(QKeySequence(QStringLiteral("CTRL+M")));
    connect(minimize, &QAction::triggered, this, []() {
        if (QWidget *w = QApplication::activeWindow())
            w->showMinimized();
    });
    connect(windowMenu, &QMenu::aboutToShow, this, &App::updateWindowMenu);
    connect(windowMenu, &QMenu::aboutToShow, this, &App::listOpenWindows);
    updateWindowJumps();
    updateWindowMenu();

    /* ---- Help ---- */
    QMenu* helpMenu = mb->addMenu(tr("&Help"));
    helpMenu->setObjectName(QStringLiteral("helpMenu"));
    helpMenu->addAction(m_helpContextAction);
    helpMenu->addSeparator();
    const QList<QPair<QString, QString> > guides = {
        { tr("Getting Started"),    QStringLiteral("getting-started.md") },
        { tr("What's New"),         QStringLiteral("whats-new.md") },
        { tr("Keyboard and Mouse"), QStringLiteral("shortcuts.md") },
        { tr("Effects"),            QStringLiteral("effects.md") },
        { tr("What Wins"),          QStringLiteral("what-wins.md") },
        { tr("Troubleshooting"),    QStringLiteral("troubleshooting.md") },
        { tr("All Guides"),         QStringLiteral("README.md") } };
    for (const auto &g : guides)
    {
        const QString topic = g.second;
        if (topic == QStringLiteral("troubleshooting.md"))
        {
            /* The guide, and what to send when the window misbehaves: one
               click copies what every level of it measures (Q178 #11). */
            QMenu *trouble = helpMenu->addMenu(g.first);
            trouble->setObjectName(QStringLiteral("troubleshootingMenu"));
            trouble->addAction(tr("Troubleshooting Guide"), this, [topic]() { HelpBrowser::open(topic); });
            QAction *report = trouble->addAction(tr("Copy Layout Report"), this, &App::copyLayoutReport);
            report->setObjectName(QStringLiteral("copyLayoutReport"));
            /* A GitHub issue, prefilled and scrubbed: the browser files it. */
            QAction *bug = trouble->addAction(tr("Report a Bug…"), this, &App::reportBug);
            bug->setObjectName(QStringLiteral("reportBug"));
            continue;
        }
        helpMenu->addAction(g.first, this, [this, topic]() {
            HelpBrowser::open(topic);
            /* The third guide opened from the menu: F1 opens the one for
               what is in front (a tip, once). */
            if (topic == QStringLiteral("getting-started.md") || topic == QStringLiteral("README.md"))
            {
                if (++m_helpGuideOpens >= 3)
                    Tips::instance()->trigger(Tips::f1Help());
            }
        });
    }
    helpMenu->addSeparator();
    helpMenu->addAction(m_helpIndexAction);
    helpMenu->addAction(m_checkUpdatesAction);
    helpMenu->addAction(m_helpAboutAction);         // → app menu (About) on macOS

    /* Every item stays in its own menu unless it was given a role (Settings…,
       About, Quit). Qt's default role, TextHeuristicRole, moves an item by its
       words on a Mac -- one led by "Settings", "Options", "Config", "Setup" or
       "Preferences" to the application menu as Preferences, of which only one
       is kept, "About" and "Quit" likewise -- so an item could vanish from its
       menu or take Settings…' place. Every item of the bar, now and added
       later (Open Recent, the Window list, a submenu), is NoRole unless set. */
    MenuRoleGuard::guard(mb);
}

/*****************************************************************************
 * File action slots
 *****************************************************************************/

bool App::handleFileError(QFile::FileError error, const QString &fileName)
{
    QString msg;

    switch (error)
    {
        case QFile::NoError:
            return true;
        break;
        case QFile::ReadError:
            // A show this release is too old for says which it needs.
            msg = m_loadRefusal.isEmpty() ? tr("Unable to read from file") : m_loadRefusal;
            m_loadRefusal.clear();
        break;
        case QFile::WriteError:
            msg = tr("Unable to write to file");
        break;
        case QFile::FatalError:
            msg = tr("A fatal error occurred");
        break;
        case QFile::ResourceError:
            msg = tr("Unable to access resource");
        break;
        case QFile::OpenError:
            msg = tr("Unable to open file for reading or writing");
        break;
        case QFile::PermissionsError:
            msg = tr("The file or its folder is locked or read-only");
        break;
        case QFile::RenameError:
        case QFile::RemoveError:
            msg = tr("Unable to put the new file in place of the old one");
        break;
        case QFile::AbortError:
            msg = tr("Operation was aborted");
        break;
        case QFile::TimeOutError:
            msg = tr("Operation timed out");
        break;
        default:
        case QFile::UnspecifiedError:
            msg = tr("Something went wrong with the file");
        break;
    }

    // Which file, and what to do: never a bare "Unable to write to file".
    if (!fileName.isEmpty())
    {
        msg += QStringLiteral(":\n%1").arg(QDir::toNativeSeparators(fileName));
        // A name is given by a save only, and whatever it failed at, the old file is whole.
        if (error != QFile::ReadError)
            msg += QStringLiteral("\n\n") + tr("The copy already on disk was kept as it was. Check the disk has "
                                                "room and the folder can be written, then save again, or "
                                                "use Save As… to put it somewhere else.");
    }
    QMessageBox::warning(this, tr("File error"), msg);

    return false;
}

void App::commitTyping()
{
    QPointer<QWidget> field = QApplication::focusWidget();
    QComboBox *combo = qobject_cast<QComboBox *>(field);
    if (qobject_cast<QLineEdit *>(field) == nullptr && qobject_cast<QAbstractSpinBox *>(field) == nullptr
        && qobject_cast<QTextEdit *>(field) == nullptr && qobject_cast<QPlainTextEdit *>(field) == nullptr
        && (combo == nullptr || !combo->isEditable()))
        return;

    QPointer<QLineEdit> line = qobject_cast<QLineEdit *>(field);
    const QString text = line.isNull() ? QString() : line->text();
    const int at = line.isNull() ? 0 : line->cursorPosition();

    /* What the field hears when the window is left for another one: each
       takes what is in it, as it always does, and stays open for more. */
    QFocusEvent left(QEvent::FocusOut, Qt::ActiveWindowFocusReason);
    QCoreApplication::sendEvent(field, &left);
    if (field.isNull() || QApplication::focusWidget() != field)
        return;     // taking it moved the keyboard on

    // A name being typed in a list's own row is the list's: it takes it once
    // the keyboard has really gone, and closes the row.
    const QObject *viewport = field->property("noteViewport").value<QObject *>();   // NoteDelegate's
    if (viewport == nullptr)
        viewport = field->parentWidget();
    QPointer<QAbstractItemView> list =
        viewport == nullptr ? nullptr : qobject_cast<QAbstractItemView *>(viewport->parent());
    if (!list.isNull())
    {
        field->clearFocus();
        /* The list's page renames its thing a moment later, once the row is
           closed: now, or the save (and a quit after it) went without the
           name. Not in Operate, where the page may ask first: a save a
           signal asked for waits for nobody. */
        for (QPointer<QWidget> page = list.data(); !page.isNull() && page != this && m_doc->mode() != Doc::Operate;
             page = page->parentWidget())
            QCoreApplication::sendPostedEvents(page, QEvent::MetaCall);
        if (!field.isNull() && field->isVisible())
            field->setFocus(Qt::ActiveWindowFocusReason);
        else if (!list.isNull() && QApplication::focusWidget() == nullptr)
            list->setFocus(Qt::ActiveWindowFocusReason);
        return;
    }

    QFocusEvent back(QEvent::FocusIn, Qt::ActiveWindowFocusReason);
    QCoreApplication::sendEvent(field, &back);
    // The page shows the show again, which puts the cursor at the end.
    if (!line.isNull() && line->text() == text && line->cursorPosition() != at)
        line->setCursorPosition(at);
}

bool App::saveModifiedDoc(const QString &title)
{
    commitTyping();     // what is typed and not left yet is a change too

    // if it's not modified, there's nothing to save
    if (m_doc->isModified() == false)
        return true;

    /* Which show, and each button by what it does: "Do you wish to save the
       current workspace?" with Yes and No had No throw the work away. */
    const QString name = QFileInfo(fileName()).completeBaseName();
    QMessageBox box(QMessageBox::Warning, title,
                    name.isEmpty() ? tr("Save this new show?") : tr("Save the changes to %1?").arg(name),
                    QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, this);
    box.setObjectName(QStringLiteral("saveChangesQuestion"));
    box.setInformativeText(closePromptMessage(
        name.isEmpty() ? tr("It has no file yet. If you don't save it, it is gone.")
                       : tr("If you don't save, what you changed since the last save is gone.")));
    box.button(QMessageBox::Discard)->setText(tr("Don't Save"));
    box.setDefaultButton(QMessageBox::Save);
    const int result = box.exec();
    if (result == QMessageBox::Save)
    {
        slotFileSave();
        // we check whether m_doc is not modified anymore, rather than
        // result of slotFileSave() since the latter returns NoError
        // in cases like when the user pressed cancel in the save dialog
        if (m_doc->isModified() == false)
        {
            return true;
        }
        else
        {
            // Said why it stays open (H3: a venue copy's kept hazard protections not written).
            const QString owed = venuePinsOwedReason();
            if (!owed.isEmpty())
                QMessageBox::warning(this, title, owed);
            return false;
        }
    }
    else if (result == QMessageBox::Discard)
    {
        /* Discarded, on purpose: so is its recovery copy. Left behind (the
           document is still "modified", so closing doesn't remove it either),
           it was offered back at every start from then on. */
        removeAutosaveFile();
        // A venue copy's kept hazard protections go with it: said plainly, in the hazard log.
        if (!venuePinsOwedReason().isEmpty() && m_doc->outputRuleKeeper() != nullptr)
            m_doc->outputRuleKeeper()->noteHazard(tr("Closed without saving: a hazard's kept protections in a "
                                                    "venue's stored copy were never written and are lost."));
        return true;
    }
    else
    {
        return false;
    }
}

QString App::venuePinsOwedReason() const
{
    const VenueCorrections *v = m_doc != nullptr && m_doc->programmer() != nullptr
                                    ? m_doc->programmer()->venueCorrections() : nullptr;
    // Only when a write of the venues file failed (a show never saved owes it to its first save).
    if (v == nullptr || !v->venuesWriteFailed())
        return QString();
    return tr("The venues file beside the show could not be written, so a hazard's kept protections in a "
              "venue's stored copy are not saved. Fix the folder's permissions, or use File ▸ Save As to save the "
              "show somewhere it can be written. Closing without saving loses them.");
}

QString App::closePromptMessage(const QString &message) const
{
    const QString owed = venuePinsOwedReason();
    return owed.isEmpty() ? message : message + QStringLiteral("\n\n") + owed;
}

void App::updateFileOpenMenu(QString addRecent)
{
    QSettings settings;
    QStringList menuRecentList;

    if (m_fileOpenMenu == NULL)
    {
        m_fileOpenMenu = new QMenu(this);
        QPalette p = palette();
        QString style = QString("QMenu { background: %1;"
                        "border: 1px solid black; font:bold; }"
                        "QMenu::item { background-color: transparent; padding: 5px 10px 5px 10px; border: 1px solid black; }"
                        "QMenu::item:selected { background-color: #2D8CFF; }").arg(p.color(QPalette::Window).name());
        m_fileOpenMenu->setStyleSheet(style);
        connect(m_fileOpenMenu, SIGNAL(triggered(QAction*)),
                this, SLOT(slotRecentFileClicked(QAction*)));
    }

    foreach (QAction* a, m_fileOpenMenu->actions())
    {
        menuRecentList.append(a->text());
        m_fileOpenMenu->removeAction(a);
    }

    if (addRecent.isEmpty() == false)
    {
        menuRecentList.removeAll(addRecent); // in case the string is already present, remove it...
        menuRecentList.prepend(addRecent); // and add it to the top
        for (int i = 0; i < menuRecentList.count(); i++)
        {
            settings.setValue(QString("%1%2").arg(SETTINGS_RECENTFILE).arg(i), menuRecentList.at(i));
            m_fileOpenMenu->addAction(menuRecentList.at(i));
        }
    }
    else
    {
        for (int i = 0; i < MAX_RECENT_FILES; i++)
        {
            QVariant recent = settings.value(QString("%1%2").arg(SETTINGS_RECENTFILE).arg(i));
            if (recent.isValid() == true)
            {
                menuRecentList.append(recent.toString());
                m_fileOpenMenu->addAction(menuRecentList.at(i));
            }
        }
    }

    // The recent files live in the File ▸ Open Recent submenu (added in
    // initMenuBar).
    enableOpenRecent();
}

void App::enableOpenRecent()
{
    // Not while the show runs, as Open: one click there closed it.
    if (m_fileOpenMenu != nullptr)
        m_fileOpenMenu->setEnabled(!m_fileOpenMenu->isEmpty()
                                   && (m_doc == nullptr || m_doc->mode() == Doc::Design));
}

void App::reloadRecentFiles()
{
    if (m_fileOpenMenu != NULL)
    {
        foreach (QAction *a, m_fileOpenMenu->actions())
        {
            m_fileOpenMenu->removeAction(a);
            delete a;
        }
    }
    updateFileOpenMenu(QString());
}

void App::offerQlcPlusSettings()
{
    // A bench build takes nothing in from elsewhere (docs/dev/BENCH_APP.md).
    if (QLCFile::isBenchBuild())
        return;
    QSettings own;
    if (LegacySettings::wasOffered(own))
        return;
    /* Nobody to answer on the offscreen/minimal platforms (the tests, CI,
       headless runs): ask at a later start instead, as the recovery does */
    const QString platform = QGuiApplication::platformName();
    if (platform == QLatin1String("offscreen") || platform == QLatin1String("minimal")
        || qEnvironmentVariableIsSet("QLC_NO_RECOVERY_PROMPT"))
        return;

    std::unique_ptr<QSettings> qlcplus = LegacySettings::openQlcPlus();
    const LegacySettings::Plan plan = LegacySettings::plan(*qlcplus, own);
    if (plan.isEmpty())
        return;                 // no QLC+ 4 here (yet): nothing is recorded
    LegacySettings::markOffered(own);

    const QString question = tr("QLC+ 4's settings are on this computer:\n%1\n\n"
        "Bring them over to qlcconsole? QLC+ itself is not changed, and a setting "
        "qlcconsole already has is kept. You can do this later in Settings ▸ qlcconsole.")
        .arg(LegacySettings::describe(plan));
    const bool yes = (m_startupWindow != NULL)
            ? m_startupWindow->askYesNo(question)
            : QMessageBox::question(this, tr("QLC+ 4 settings"), question,
                                    QMessageBox::Yes | QMessageBox::No,
                                    QMessageBox::Yes) == QMessageBox::Yes;
    if (yes == false)
        return;
    LegacySettings::apply(*qlcplus, own, plan);
    reloadRecentFiles();
    statusBar()->showMessage(tr("Brought over from QLC+ 4: %1")
                             .arg(LegacySettings::describe(plan).simplified()), 15000);
}

QKeySequence App::newThingShortcut()
{
    return QKeySequence(Qt::CTRL | Qt::Key_N);
}

QKeySequence App::newShowShortcut()
{
    return QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_N);
}

App::NewThing App::newThing() const
{
    // The page with a New of its own that @a w is, or is in.
    auto pageOf = [this](QWidget *w) -> QWidget * {
        for (; w != nullptr; w = w->parentWidget())
        {
            if (qobject_cast<ShowTreeView *>(w) != nullptr || qobject_cast<ProgrammingManager *>(w) != nullptr
                || qobject_cast<FixtureManager *>(w) != nullptr || qobject_cast<Monitor *>(w) != nullptr
                || qobject_cast<InputOutputManager *>(w) != nullptr || qobject_cast<ShowManager *>(w) != nullptr
                || qobject_cast<FunctionManager *>(w) != nullptr || qobject_cast<VirtualConsole *>(w) != nullptr)
                return w;
            // Another tab (Run, Simple Desk): that one, with nothing to make.
            if (m_tab != nullptr && m_tab->indexOf(w) >= 0)
                return w;
        }
        return nullptr;
    };
    QWidget *page = pageOf(QApplication::focusWidget());
    if (page == nullptr)
    {
        // A tab in its own window with nothing focused in it; a window that
        // is no tab (the Rig Overview) makes nothing, rather than something
        // on a tab behind it.
        QWidget *active = QApplication::activeWindow();
        if (DetachedContext *own = qobject_cast<DetachedContext *>(active))
            page = pageOf(own->centralWidget());
        else if ((active == nullptr || active == this) && m_tab != nullptr)
            page = m_tab->currentWidget();
    }

    NewThing thing;
    const QString file = tr("New show is %1").arg(newShowShortcut().toString(QKeySequence::NativeText));
    auto action = [&thing](QAction *a, const QString &label) {
        if (a == nullptr || !a->isEnabled())
            return;
        thing.label = label;
        thing.make = [a]() { a->trigger(); };
    };
    // Why a page that has a New makes nothing now.
    QString off = m_doc->mode() == Doc::Operate ? tr("Nothing is added here in Operate: go to Design first.")
                                                : tr("Nothing can be added here now.");
    if (ShowTreeView *v = qobject_cast<ShowTreeView *>(page))
    {
        thing.label = v->newHereLabel();
        thing.make = [v]() { v->newHere(); };
    }
    else if (ProgrammingManager *pm = qobject_cast<ProgrammingManager *>(page))
    {
        thing.label = pm->newHereLabel();
        thing.make = [pm]() { pm->newHere(); };
    }
    else if (FixtureManager *fm = qobject_cast<FixtureManager *>(page))
    {
        thing.label = fm->newHereLabel();
        thing.make = [fm]() { fm->newHere(); };
    }
    else if (Monitor *m = qobject_cast<Monitor *>(page))
    {
        thing.label = m->newHereLabel();
        thing.make = [m]() { m->newHere(); };
        if (m_doc->mode() == Doc::Design)
            off = tr("The plot, or the layer you are on, is locked: unlock it to add a target position.");
    }
    else if (InputOutputManager *io = qobject_cast<InputOutputManager *>(page))
        action(io->findChild<QAction *>(QStringLiteral("uniAddUniverse")), tr("New Universe"));
    else if (ShowManager *sm = qobject_cast<ShowManager *>(page))
    {
        action(sm->findChild<QAction *>(QStringLiteral("addFunction")), tr("New Track or Function…"));
        if (m_doc->mode() == Doc::Design)
            off = tr("Make or choose a timeline first, then add tracks to it.");
    }
    else if (FunctionManager *fn = qobject_cast<FunctionManager *>(page))
        action(fn->findChild<QAction *>(QStringLiteral("functionNewScene")), tr("New Scene"));
    else if (VirtualConsole *vc = qobject_cast<VirtualConsole *>(page))
    {
        if (m_doc->mode() == Doc::Design)
            action(vc->findChild<QAction *>(QStringLiteral("vcAddButton")), tr("New Button"));
    }
    else
        off = tr("There is nothing to add here.");
    if (thing.label.isEmpty())
    {
        thing.make = nullptr;
        thing.whyNot = QStringLiteral("%1 %2.").arg(off, file);
    }
    return thing;
}

void App::slotNewThing()
{
    const NewThing thing = newThing();
    if (thing.make)
        thing.make();
    else
        statusBar()->showMessage(thing.whyNot, 8000);
}

void App::slotFileNewAsking()
{
    /* A show with unsaved changes is asked about by slotFileNew(). A saved
       one was closed without a word: this key made the next cue once. */
    const bool open = !fileName().isEmpty() || !m_doc->fixtures().isEmpty() || !m_doc->functions().isEmpty()
                      || (m_doc->showTree() != nullptr && !m_doc->showTree()->productions().isEmpty());
    if (open && !m_doc->isModified())
    {
        QMessageBox box(QMessageBox::Question, tr("New Show"),
                        tr("Close this show and start a new one?\nIt has no unsaved changes."),
                        QMessageBox::NoButton, this);
        box.setObjectName(QStringLiteral("newShowBox"));
        QPushButton *start = box.addButton(tr("New Show"), QMessageBox::AcceptRole);
        QPushButton *keep = box.addButton(tr("Keep This Show"), QMessageBox::RejectRole);
        start->setObjectName(QStringLiteral("newShowStart"));
        box.setDefaultButton(keep);
        box.setEscapeButton(keep);
        box.exec();
        if (box.clickedButton() != start)
            return;
    }
    slotFileNew();
}

bool App::slotFileNew()
{
    if (saveModifiedDoc(tr("New Show")) == false)
    {
        return false;
    }

    clearDocument();
    /* A new show starts at the first step of the workflow: the fixtures. The
       empty page there offers the next ones as buttons. */
    if (FixtureManager::instance() != NULL)
    {
        FixtureManager::instance()->updateView();
        switchToTabContaining(FixtureManager::instance());
    }
    return true;
}

QKeySequence App::saveAsShortcut()
{
    /* ⇧⌘S / Ctrl+Shift+S, spelled out: Windows has no standard Save As
       key, and the platform's table isn't the same everywhere. */
    return QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_S);
}

QKeySequence App::quitShortcut()
{
    /* ⌘Q / Ctrl+Q, spelled out: QKeySequence::Quit is empty on Windows,
       and some platforms' tables answer with a key no keyboard has. */
    return QKeySequence(Qt::CTRL | Qt::Key_Q);
}

QString App::menuTextWithKeys(const QString &text, QKeySequence::StandardKey key)
{
    QStringList keys;
    // The first two: Windows adds Alt+Backspace forms nobody looks for.
    for (const QKeySequence &k : QKeySequence::keyBindings(key))
        if (keys.size() < 2)
            keys << k.toString(QKeySequence::NativeText);
    if (keys.isEmpty())
        return text;
#if defined(Q_OS_MACOS)
    // The native menu has no column for text it doesn't bind: as New's.
    return QStringLiteral("%1 (%2)").arg(text, keys.join(QStringLiteral(" / ")));
#else
    // Qt's menu draws what follows a tab in the shortcut column.
    return QStringLiteral("%1\t%2").arg(text, keys.join(QStringLiteral(" / ")));
#endif
}

QList<App::ShowTemplate> App::showTemplates()
{
    return {
        { tr("Show-choir stage (classroom)"),
          QStringLiteral(":/templates/ShowChoir-Classroom.qlcc"),
          tr("The course's teaching stage: risers, trusses, audience towers and 68 lights, "
             "with groups, stage targets, colours and levels, and no show yet. "
             "Nothing is patched to an output.") },
        /* The rest are written by tools/make-show-templates.py. */
        { tr("Theatre stage"),
          QStringLiteral(":/templates/Theatre-Stage.qlcc"),
          tr("A proscenium stage with drapes and a cyc: front light in six areas, top light, "
             "cyc lights and four moving specials. No show yet; nothing is patched to an output.") },
        { tr("Rock band stage"),
          QStringLiteral(":/templates/Rock-Band-Stage.qlcc"),
          tr("Three trusses over a band: washes, spots and beams that move, blinders, strobes "
             "and a drum riser. No show yet; nothing is patched to an output.") },
        { tr("DJ stage"),
          QStringLiteral(":/templates/DJ-Stage.qlcc"),
          tr("A booth under one truss with two totems: moving spots and washes, pixel bars, "
             "dance floor pars and strobes. No show yet; nothing is patched to an output.") },
        { tr("Dance stage"),
          QStringLiteral(":/templates/Dance-Stage.qlcc"),
          tr("An open floor with a cyc and three wings: side light on booms at shin, waist and "
             "head height, top light and four movers. No show yet; nothing is patched to an output.") },
        { tr("Band and choir concert"),
          QStringLiteral(":/templates/Band-and-Choir-Concert.qlcc"),
          tr("Choir risers and room for a band: an even white wash, colour from above and on the "
             "back wall, and two solo spots. No show yet; nothing is patched to an output.") },
        { tr("Assembly or talk"),
          QStringLiteral(":/templates/Assembly-Stage.qlcc"),
          tr("A small hall with a lectern and a panel table: 20 lights, none of them moving. "
             "No show yet; nothing is patched to an output.") },
    };
}

bool App::newFromTemplate(const QString &resource)
{
    if (saveModifiedDoc(tr("New from Template")) == false)
        return false;

    /* Opened from a copy, as any show is opened from a file: the show's own
       definitions come with it (a .qlcc), and the template in the app is
       never the file Save writes. */
    const QString dir = QDir(QDir::tempPath()).filePath(QStringLiteral("qlcconsole-templates"));
    QDir().mkpath(dir);
    const QString copy = QDir(dir).filePath(QFileInfo(resource).fileName());
    QFile::remove(copy);
    if (QFile::copy(resource, copy) == false)
    {
        qWarning() << "[App] Cannot copy the template" << resource << "to" << copy;
        handleFileError(QFile::ReadError);
        return false;
    }
    QFile::setPermissions(copy, QFile::permissions(copy) | QFileDevice::WriteOwner);

    clearDocument();
    const QFile::FileError error = loadXML(copy);
    if (handleFileError(error) == false)
    {
        clearDocument();
        return false;
    }

    /* A stage saved at Student (as the classroom's was until 0.6.1): someone
       who starts from it for their own show gets Standard, with the Workbench
       and the rest; a Teaching show keeps its saved level (Q249: Teaching
       forces Student, the PIN unlocks). */
    if (ShowLevel::instance()->level() == ShowLevel::Student
        && (m_doc->teachingSettings() == nullptr || !m_doc->teachingSettings()->enabled()))
        ShowLevel::instance()->setLevel(ShowLevel::Standard);

    // A new show like any other: it keeps its own double-GO guard when saved.
    m_doc->showControl()->setGoGuardFromComputer(false);

    /* Untitled: Save asks where, and no venue file goes beside the copy. */
    setFileName(QString());
    m_doc->programmer()->venueCorrections()->setShowFile(QString(), false);
    if (m_workingDirectory.exists())
        m_doc->setWorkspacePath(m_workingDirectory.absolutePath());
    updateVenueFooter();
    if (FixtureManager::instance() != NULL)
        FixtureManager::instance()->updateView();
    if (InputOutputManager::instance() != NULL)
        InputOutputManager::instance()->updateList();
    m_doc->resetModified();

    /* Open on what was made: the stage, with one line of what it is and what
       to do next. It opened on an empty Show Tree, which showed none of it. */
    const QString studio = tr("Lighting Studio"), tree = tr("Show Tree");
    if (tabInView(studio) && !levelHiddenTabs().contains(studio))
    {
        showContext(studio);
        QString title;
        for (const ShowTemplate &t : showTemplates())
            if (t.resource == resource)
                title = t.title;
        const QString made = title.isEmpty()
            ? tr("A stage with %n light(s), sent to no output yet.", "", int(m_doc->fixtures().count()))
            : tr("%1: a stage with %n light(s), sent to no output yet.", "", int(m_doc->fixtures().count())).arg(title);
        const QString next = tr("Next: move, add and delete lights until it is your stage, then add your cues in the "
                                "Show Tree.");
        const bool toTree = tabInView(tree) && !levelHiddenTabs().contains(tree);
        showViewNotice(made + QLatin1Char(' ') + next, toTree ? tr("Go to the Show Tree") : QString(),
                       toTree ? std::function<void()>([this, tree]() { showContext(tree); }) : nullptr);
    }
    return true;
}

QFile::FileError App::slotFileOpen()
{
    QString fn;

    /* Check that the user is aware of losing previous changes */
    if (saveModifiedDoc(tr("Open Show")) == false)
    {
        /* Second thoughts... Cancel loading. */
        return QFile::NoError;
    }

    /* Create a file open dialog. An existing file only: a folder chosen in
       it is gone into, never handed back as the show (the Mac's own panel
       lets a folder be chosen in any other mode). A show is one file, not
       a package, so there is no folder that is a show. */
    QFileDialog dialog(this);
    dialog.setWindowTitle(tr("Open Workspace"));
    dialog.setAcceptMode(QFileDialog::AcceptOpen);
    dialog.setFileMode(QFileDialog::ExistingFile);
    const QString startIn = m_openStartsIn;
    m_openStartsIn.clear();
    if (startIn.isEmpty() == false)
    {
        dialog.setDirectory(startIn);
    }
    else
    {
        dialog.selectFile(fileName());
        if (m_workingDirectory.exists() == true)
            dialog.setDirectory(m_workingDirectory);
    }

    /* Append file filters to the dialog */
    QStringList filters;
    filters << tr("qlcconsole Workspaces (*%1)").arg(KExtWorkspaceConsole);
    filters << tr("QLC+ Workspaces (*%1)").arg(KExtWorkspace);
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
        return QFile::NoError;
    QSettings settings;
    m_workingDirectory = dialog.directory();
    settings.setValue(SETTINGS_WORKINGPATH, m_workingDirectory.absolutePath());

    fn = dialog.selectedFiles().first();
    if (fn.isEmpty() == true)
        return QFile::NoError;
    // Never a folder, whatever the dialog let through: said, nothing cleared.
    if (refuseShowPath(fn))
        return QFile::NoError;

    /* Recovery copies beside it: offered before anything is cleared */
    QString recover;
    if (askAboutAutosave(fn, &recover) == CancelOpen)
        return QFile::NoError;
    // A show for a newer release: refused before the open one is cleared.
    if (refuseNewerShow(recover.isEmpty() ? fn : recover))
        return QFile::NoError;

    const QFile::FileError error = replaceOpenShow(fn, recover);
    // An earlier save is opened as its show: that is the one to find again.
    updateFileOpenMenu(m_openedSave.isEmpty() ? fn : fileName());

    return error;
}

QFile::FileError App::replaceOpenShow(const QString &file, const QString &recover)
{
    /* Clear existing document data */
    removeAutosaveFile();       // saved or let go above; an autosave may have come since
    clearDocument();

#ifdef DEBUG_SPEED
    speedTime.restart();
#endif

    /* Load the file */
    QFile::FileError error = loadShowFile(file, recover);
    if (handleFileError(error) == true && recover.isEmpty() && m_openedSave.isEmpty())
        settleOpenedShow();

#ifdef DEBUG_SPEED
    qDebug() << "[App] Project loaded in" << speedTime.elapsed() << "ms.";
#endif

    /* Update these in any case, since they are at least emptied now as
       a result of calling clearDocument() a few lines ago. */
    //if (FunctionManager::instance() != NULL)
    //    FunctionManager::instance()->updateTree();
    if (FixtureManager::instance() != NULL)
        FixtureManager::instance()->updateView();
    if (InputOutputManager::instance() != NULL)
        InputOutputManager::instance()->updateList();
    if (Monitor::instance() != NULL)
        Monitor::instance()->updateView();

    return error;
}

Doc *App::loadScratchDoc(const QString &fileName, QString &error)
{
    // A show for a newer release is not read at all (review S2).
    error = QLCFile::showLoadRefusal(fileName);
    if (!error.isEmpty())
        return NULL;

    /* Load a workspace file into a throwaway Doc -- NOT m_doc. Doc::loadXML()
       reads IDs verbatim from the XML and silently drops anything that
       collides with what's already present, which is fine for a Doc that
       started empty (this one) but would be exactly wrong for merging into
       the live one. QxwImporter does the actual collision-aware merge,
       working from this scratch copy. Caller owns the returned Doc. */
    QXmlStreamReader *reader = QLCFile::getXMLReader(fileName);
    if (reader == NULL || reader->device() == NULL || reader->hasError())
    {
        error = tr("Unable to read %1").arg(fileName);
        return NULL;
    }
    while (!reader->atEnd())
    {
        if (reader->readNext() == QXmlStreamReader::DTD)
            break;
    }
    if (reader->hasError() || reader->dtdName() != KXMLQLCWorkspace)
    {
        QLCFile::releaseXMLReader(reader);
        error = tr("%1 is not a workspace file").arg(fileName);
        return NULL;
    }

    Doc *scratchDoc = new Doc(this);
    scratchDoc->fixtureDefCache()->load(QLCFixtureDefCache::userDefinitionDirectory());
    scratchDoc->fixtureDefCache()->loadMap(QLCFixtureDefCache::systemDefinitionDirectory());
    scratchDoc->modifiersCache()->load(QLCModifiersCache::systemTemplateDirectory(), true);
    scratchDoc->modifiersCache()->load(QLCModifiersCache::userTemplateDirectory());

    bool loaded = false;
    if (reader->readNextStartElement() == true && QLCFile::isWorkspaceRoot(reader->name()))
    {
        while (reader->readNextStartElement())
        {
            if (reader->name() == KXMLQLCEngine)
            {
                loaded = scratchDoc->loadXML(*reader);
                break;
            }
            else
            {
                reader->skipCurrentElement();
            }
        }
    }
    QLCFile::releaseXMLReader(reader);

    if (loaded == false)
    {
        const QString damage = QLCFile::damage(fileName);
        error = damage.isEmpty() ? tr("%1 could not be loaded").arg(fileName)
                                 : damage + QLatin1Char(' ') + tr("Nothing was imported.");
        delete scratchDoc;
        return NULL;
    }

    return scratchDoc;
}

/* File ▸ Import's table. One row per kind of file that can be brought into
   the open show; the submenu, its sections, each entry's file dialog and
   "Any Supported File…" all read it. Next expected: QLab (a workspace's cue
   lists into the Show Tree), on the EosImportWizard pattern
   (docs/design/EOS_IMPORT_DESIGN.md) -- one row here and its handler. Only importers
   that work go in: no disabled placeholders. */
QList<App::ImportSource> App::importSources() const
{
#if defined(WIN32) || defined(Q_OS_WIN)
    const QString all = tr("All Files (*.*)");
#else
    const QString all = tr("All Files (*)");
#endif
    const QString fromShow = tr("From a show file");
    const QString fixtures = tr("Fixtures && patch");

    QList<ImportSource> sources;
    sources << ImportSource{
        QStringLiteral("workspace"), fromShow,
        tr("QLC+ / qlcconsole &Workspace (.qxw, .qlcc)…"),
        tr("Import from a Workspace"),
        tr("Bring fixtures, groups, functions and palettes in from another workspace, "
           "without replacing what's already open"),
        QStringLiteral(":/qlcconsole.png"),
        QStringList{ tr("Workspaces (*%1 *%2)").arg(KExtWorkspaceConsole, KExtWorkspace),
                     tr("qlcconsole Workspaces (*%1)").arg(KExtWorkspaceConsole),
                     tr("QLC+ Workspaces (*%1)").arg(KExtWorkspace), all },
        QStringList{ KExtWorkspaceConsole, KExtWorkspace },
        &App::importWorkspaceFile };
    /* No extensions: "Any Supported File…" picks the Workspace importer for
       a .qxw; this one is chosen by its entry. */
    sources << ImportSource{
        QStringLiteral("config"), fromShow,
        tr("Universes and I/O &Setup (.qxw)…"),
        tr("Import universes and I/O setup"),
        tr("Take the universes and their Art-Net / sACN / MIDI / DMX patches from another "
           "show, with a mapping: previewed first, one undo step"),
        QString(),
        QStringList{ tr("Workspaces (*%1 *%2)").arg(KExtWorkspaceConsole, KExtWorkspace), all },
        QStringList(),
        &App::importConfigFile };
    sources << ImportSource{
        QStringLiteral("eos"), fromShow,
        tr("ETC &Eos Show (ASCII .asc)…"),
        tr("Import an Eos show"),
        tr("An ETC Eos-family show exported as USITT ASCII: patch, groups, palettes, "
           "presets, subs, and its cue lists into the Show Tree"),
        QString(),
        QStringList{ tr("ETC Eos shows, USITT ASCII export (*.asc *.ASC)"), all },
        QStringList{ QStringLiteral(".asc") },
        &App::importEosShow };
    sources << ImportSource{
        QStringLiteral("fixturelist"), fixtures,
        tr("QLC+ &Fixtures List (.qxfl)…"),
        tr("Import Fixtures List"),
        tr("Add the fixtures and groups of a Fixtures List (Fixtures ▸ Export fixtures) "
           "to this show"),
        QStringLiteral(":/fixture.png"),
        QStringList{ tr("Fixtures List (*%1)").arg(KExtFixtureList), all },
        QStringList{ KExtFixtureList },
        &App::importFixtureListFile };
    return sources;
}

void App::populateImportMenu(QMenu *menu)
{
    QString section;
    foreach (const ImportSource &src, importSources())
    {
        if (src.section != section)
        {
            section = src.section;
            menu->addSection(section);
        }
        QAction *a = menu->addAction(src.label);
        a->setObjectName(QStringLiteral("fileImport_") + src.key);
        a->setToolTip(src.tip);
        a->setStatusTip(src.tip);
        if (src.icon.isEmpty() == false)
            a->setIcon(QIcon(src.icon));
        const QString key = src.key;
        connect(a, &QAction::triggered, this, [this, key]() {
            foreach (const ImportSource &s, importSources())
            {
                if (s.key != key)
                    continue;
                const QString fn = pickImportFile(s.title, s.filters);
                if (fn.isEmpty() == false)
                    runImport(s, fn);
                return;
            }
        });
    }
    // The one Import there used to be, by extension, for muscle memory.
    menu->addSeparator();
    menu->addAction(m_fileImportAction);
}

QString App::pickImportFile(const QString &title, const QStringList &filters)
{
    if (m_importFilePicker)
        return m_importFilePicker(title, filters);

    /* Read-only: the current document is untouched until the user confirms
       a selection in the importer that follows. */
    QFileDialog dialog(this);
    dialog.setWindowTitle(title);
    dialog.setAcceptMode(QFileDialog::AcceptOpen);
    dialog.setFileMode(QFileDialog::ExistingFile);     // a folder is gone into, as Open's
    if (m_workingDirectory.exists() == true)
        dialog.setDirectory(m_workingDirectory);
    dialog.setNameFilters(filters);

    if (dialog.exec() != QDialog::Accepted || dialog.selectedFiles().isEmpty())
        return QString();
    return dialog.selectedFiles().first();
}

void App::runImport(const ImportSource &source, const QString &path)
{
    if (m_importRunHook)
    {
        m_importRunHook(source.key, path);
        return;
    }
    (this->*source.handler)(path);
}

void App::importFile(const QString &path)
{
    const QList<ImportSource> sources = importSources();
    Q_ASSERT(sources.isEmpty() == false);
    foreach (const ImportSource &src, sources)
    {
        foreach (const QString &ext, src.extensions)
        {
            if (path.endsWith(ext, Qt::CaseInsensitive))
            {
                runImport(src, path);
                return;
            }
        }
    }
    // Unknown: read as a workspace, which says so if it isn't one.
    runImport(sources.first(), path);
}

void App::slotFileImport()
{
    QStringList patterns;
    QStringList own;
    const QList<ImportSource> sources = importSources();
    foreach (const ImportSource &src, sources)
    {
        foreach (const QString &ext, src.extensions)
            patterns << QStringLiteral("*") + ext;
        // Each type's own filter, then All Files once at the end.
        for (int i = 0; i < src.filters.size() - 1; ++i)
            if (own.contains(src.filters.at(i)) == false)
                own << src.filters.at(i);
    }
    QStringList filters;
    filters << tr("All supported files (%1)").arg(patterns.join(QLatin1Char(' ')));
    filters << own;
    filters << sources.first().filters.last();

    const QString fn = pickImportFile(tr("Import"), filters);
    if (fn.isEmpty() == false)
        importFile(fn);
}

void App::importWorkspaceFile(const QString &fn)
{
    QString err;
    Doc *scratchDoc = loadScratchDoc(fn, err);
    if (scratchDoc == NULL)
    {
        QMessageBox::warning(this, tr("Import"), err);
        return;
    }

    ImportSelectionDialog picker(this, scratchDoc);
    if (picker.exec() != QDialog::Accepted)
    {
        delete scratchDoc;
        return;
    }

    QList<quint32> fixtures = picker.selectedFixtures();
    QList<quint32> groups = picker.selectedFixtureGroups();
    QList<quint32> functions = picker.selectedFunctions();
    QList<quint32> palettes = picker.selectedPalettes();
    if (fixtures.isEmpty() && groups.isEmpty() && functions.isEmpty() && palettes.isEmpty())
    {
        delete scratchDoc;
        return;
    }
    if (!fixtures.isEmpty()
        && !ShowSettingsDialog::confirmPatchUnlock(m_doc, this, tr("Import fixtures into the patch")))
    {
        delete scratchDoc;
        return;
    }

    QxwImportResult result = QxwImporter::import(scratchDoc, m_doc, fixtures, groups, functions, palettes);
    delete scratchDoc;
    showImportSummary(result);
}

void App::importConfigFile(const QString &path)
{
    if (!ShowSettingsDialog::confirmPatchUnlock(m_doc, this, tr("Import a configuration")))
        return;
    ConfigImportDialog dialog(this, m_doc, path);
    if (dialog.exec() != QDialog::Accepted)
        return;
    ShowTreeController *st = m_doc->showTree();
    if (st == NULL)
    {
        QMessageBox::warning(this, tr("Import"), tr("The show has no Show Tree to keep the undo step in."));
        return;
    }
    ShowTreeCommand commander(m_doc, st);
    OperationRegistry registry(m_doc, &commander);
    const OperationRegistry::Result r = registry.runPlan(
        { OperationRegistry::Call { QStringLiteral("import_config"), dialog.arguments() } },
        ShowTreeCommand::Context(),
        tr("Import configuration from %1").arg(QFileInfo(path).fileName()));
    if (FixtureManager::instance() != NULL)
        FixtureManager::instance()->updateView();
    if (InputOutputManager::instance() != NULL)
        InputOutputManager::instance()->updateList();
    if (Monitor::instance() != NULL)
        Monitor::instance()->updateView();
    if (!r.ok)
    {
        QMessageBox::warning(this, tr("Import"), r.message);
        return;
    }
    QMessageBox box(QMessageBox::Information, tr("Import complete"), r.message, QMessageBox::Ok, this);
    box.setDetailedText(r.text);
    box.exec();
}

void App::importFixtureListFile(const QString &path)
{
    if (!ShowSettingsDialog::confirmPatchUnlock(m_doc, this, tr("Import fixtures into the patch")))
        return;
    QString said;
    if (FixtureManager::importFixtureList(m_doc, path, &said) >= 0)
    {
        if (FixtureManager::instance() != NULL)
            FixtureManager::instance()->updateView();
        if (InputOutputManager::instance() != NULL)
            InputOutputManager::instance()->updateList();
        if (Monitor::instance() != NULL)
            Monitor::instance()->updateView();
    }
    if (!said.isEmpty())
        QMessageBox::warning(this, tr("Import"), said);
}

void App::showImportSummary(const QxwImportResult &result, const QStringList &before,
                            const QStringList &after)
{
    if (FixtureManager::instance() != NULL)
        FixtureManager::instance()->updateView();
    if (InputOutputManager::instance() != NULL)
        InputOutputManager::instance()->updateList();
    if (Monitor::instance() != NULL)
        Monitor::instance()->updateView();

    QString summary = tr("Imported %1, %2, %3.")
                        .arg(tr("%n fixture(s)", "", int(result.fixturesImported)),
                             tr("%n fixture group(s)", "", int(result.fixtureGroupsImported)),
                             tr("%n function(s)", "", int(result.functionsImported)));
    if (result.palettesImported > 0)
        summary += tr("\n%n palette(s) came along with the imported scenes.", "", int(result.palettesImported));
    if (result.fixturesPlaced > 0)
        summary += tr("\n%n fixture(s) kept their position on the 2D map (layer/group reset).", "",
                      int(result.fixturesPlaced));
    if (result.layersCreated > 0 || result.mapGroupsCreated > 0)
        summary += tr("\n2D map: %1 and %2 created (existing ones reused).")
                     .arg(tr("%n layer(s)", "", int(result.layersCreated)),
                          tr("%n group(s)", "", int(result.mapGroupsCreated)));
    if (result.fixturesPowerPatched > 0)
        summary += tr("\n%n fixture(s) were re-patched for power%1.", "", int(result.fixturesPowerPatched))
                     .arg(result.powerSourcesCreated > 0
                            ? tr(" (%n new source(s) created)", "", int(result.powerSourcesCreated))
                            : QString());
    if (result.idsRemapped > 0)
        summary += tr("\n%n ID(s) were remapped due to conflicts with this show.", "", int(result.idsRemapped));
    if (result.fixturesRelocated > 0)
        summary += tr("\n%n fixture(s) were moved to a free DMX address.", "", int(result.fixturesRelocated));
    if (result.warnings.isEmpty() == false)
        summary += tr("\n\n%n item(s) skipped:\n", "", int(result.warnings.size())) + result.warnings.join("\n");
    if (!after.isEmpty())
        summary += QStringLiteral("\n\n") + after.join(QStringLiteral("\n"));

    if (before.isEmpty())
    {
        QMessageBox::information(this, tr("Import complete"), summary);
        return;
    }
    // An Eos import's report runs long: what was read, then what landed.
    QMessageBox box(QMessageBox::Information, tr("Import complete"), summary, QMessageBox::Ok, this);
    box.setDetailedText(before.join(QStringLiteral("\n")));
    box.exec();
}

void App::importEosShow(const QString &asciiPath)
{
    EosImportWizard wizard(this, m_doc, asciiPath);
    if (wizard.exec() != QDialog::Accepted)
        return;

    EosImportResult eos;
    QApplication::setOverrideCursor(AppUtil::nativeCursorShape(Qt::WaitCursor));
    Doc *scratchDoc = EosImporter::load(wizard.bundle(), eos, wizard.mapper());
    QApplication::restoreOverrideCursor();
    if (scratchDoc == NULL)
    {
        QMessageBox::warning(this, tr("Import"), eos.warnings.join("\n"));
        return;
    }

    ImportSelectionDialog picker(this, scratchDoc);
    picker.setWindowTitle(tr("Import from the Eos show"));
    picker.selectAll();
    if (picker.exec() != QDialog::Accepted
        || (!picker.selectedFixtures().isEmpty()
            && !ShowSettingsDialog::confirmPatchUnlock(m_doc, this, tr("Import fixtures into the patch"))))
    {
        delete scratchDoc;
        return;
    }

    QApplication::setOverrideCursor(AppUtil::nativeCursorShape(Qt::WaitCursor));
    QxwImportResult result = QxwImporter::import(scratchDoc, m_doc, picker.selectedFixtures(),
                                                 picker.selectedFixtureGroups(), picker.selectedFunctions(),
                                                 picker.selectedPalettes());
    delete scratchDoc;

    QStringList treeLines;
    if (wizard.toShowTree())
    {
        QList<quint32> chasers;
        for (quint32 id : eos.chasers)
            if (result.functionMap.contains(id))
                chasers << result.functionMap.value(id);
        EosImporter::toShowTree(m_doc, chasers, &treeLines);
    }
    // Subs: a Playback fader each on the Virtual Console.
    QList<EosImportedSub> subs;
    for (EosImportedSub s : eos.subs)
        if (result.functionMap.contains(s.function))
        {
            s.function = result.functionMap.value(s.function);
            subs << s;
        }
    EosImportWizard::addSubFaders(m_doc, subs, &treeLines);
    QApplication::restoreOverrideCursor();

    QStringList read;
    read << tr("Read from %1: %2 channel(s) (%3 patched as a generic dimmer, %4 staged without an address), "
               "%5 group(s), %6 palette(s), %7 cue(s) in %8 list(s), %9 preset(s), %10 sub(s).")
            .arg(QFileInfo(wizard.bundle().asciiPath).fileName())
            .arg(eos.fixturesParsed).arg(eos.fixturesUnmapped).arg(eos.fixturesUnpatched)
            .arg(eos.fixtureGroupsParsed).arg(eos.palettesParsed).arg(eos.cuesParsed)
            .arg(eos.cueListsParsed).arg(eos.presetsParsed).arg(eos.submastersParsed);
    read << eos.warnings;
    if (!eos.warnings.isEmpty())
        treeLines.prepend(tr("%n note(s) on what the Eos file holds and what didn't come across: Show Details.",
                             "", int(eos.warnings.count())));
    showImportSummary(result, read, treeLines);
}

QFile::FileError App::slotFileSave()
{
    QFile::FileError error;
    commitTyping();

    /* Attempt to save with the existing name. Fall back to Save As (which
       asks about missing definitions itself) -- also for a show that opened
       damaged: only what could be read is here, and a plain Save would
       replace the original with it (F2). */
    if (fileName().isEmpty() == true || fileName() == m_damagedFile)
        error = slotFileSaveAs();
    else if (!confirmSaveWithoutDefinitions())
        return QFile::NoError;
    else
    {
        ChangedChoice choice = ReplaceKeepingOther;
        do
        {
            // Again when it came in while the file was being written.
            const bool changed = showChangedOnDisk();
            if (changed)
                choice = askAboutChangedShow();
            if (choice == DontSave)
                return QFile::NoError;
            if (choice == SaveUnderNewName)
                return slotFileSaveAs();
            m_replaceChanged = changed;
            error = saveXML(fileName());
            m_replaceChanged = false;
            if (changed)
                break;
        } while (error == QFile::WriteError && showChangedOnDisk());
    }

    // Remove autosave file on successful save -- not while something stays unsaved (a venue copy's pin):
    // that one is written again, as made from the show just saved.
    if (handleFileError(error, fileName()) && !m_doc->isModified())
        removeAutosaveFile();
    else if (error == QFile::NoError && QFile::exists(autosaveFilePath()))
        slotAutosave();
    return error;
}

bool App::showChangedOnDisk() const
{
    if (m_fileName.isEmpty() || m_fileName != m_diskShow || !QFile::exists(m_fileName))
        return false;
    return QLCFile::fingerprint(m_fileName) != m_diskFingerprint;
}

void App::noteShowOnDisk(const QString &path, const QByteArray &fingerprint)
{
    m_diskShow = path;
    m_diskFingerprint = fingerprint;
    m_diskSaid.clear();
    m_diskSeenSize = -1;
}

App::ChangedChoice App::askAboutChangedShow()
{
    const QFileInfo show(m_fileName);
    QMessageBox box(this);
    box.setObjectName(QStringLiteral("ShowChangedOnDisk"));
    box.setWindowTitle(tr("Save"));
    box.setIcon(QMessageBox::Warning);
    box.setText(tr("%1 was changed by another computer or app since you opened it.").arg(show.fileName()));
    box.setInformativeText(tr("The version on disk is from %1. Save As keeps both, yours under a new name. "
                              "Replace saves yours as %2 and keeps the other version beside it.")
                               .arg(QLocale().toString(show.lastModified(), QLocale::ShortFormat), show.fileName()));
    QPushButton *saveAs = box.addButton(tr("Save As…"), QMessageBox::AcceptRole);
    QPushButton *replace = box.addButton(tr("Replace"), QMessageBox::DestructiveRole);
    QPushButton *cancel = box.addButton(QMessageBox::Cancel);
    saveAs->setObjectName(QStringLiteral("SaveAs"));
    replace->setObjectName(QStringLiteral("Replace"));
    box.setDefaultButton(saveAs);
    box.setEscapeButton(cancel);
    box.exec();
    if (box.clickedButton() == saveAs)
        return SaveUnderNewName;
    return box.clickedButton() == replace ? ReplaceKeepingOther : DontSave;
}

void App::slotLookForOtherChanges()
{
    if (m_doc == nullptr || m_doc->mode() == Doc::Operate || m_fileName.isEmpty() || m_fileName != m_diskShow)
        return;
    const QFileInfo show(m_fileName);
    if (!show.exists())
        return;
    // Read only when its date or size moved.
    if (show.lastModified() != m_diskSeenWhen || show.size() != m_diskSeenSize)
    {
        m_diskSeenWhen = show.lastModified();
        m_diskSeenSize = show.size();
        const QByteArray there = QLCFile::fingerprint(m_fileName);
        if (there != m_diskFingerprint && there != m_diskSaid)
        {
            m_diskSaid = there;
            showViewNotice(m_doc->isModified()
                               ? tr("Another computer changed %1 while it is open here. Save will ask before "
                                    "replacing it.").arg(show.fileName())
                               : tr("Another computer changed %1 while it is open here. Open it again to see the "
                                    "changes.").arg(show.fileName()),
                           QString(), nullptr);
        }
    }
    // It is the show open here: a sync may have put another computer's save beside it.
    if (m_diskSaid.isEmpty())
        saySavedApart();
}

bool App::sameFileByIds(const QString &ca, const QString &cb, bool idsOk,
                        quint64 devA, quint64 inoA, quint64 devB, quint64 inoB)
{
    if (ca.isEmpty() || cb.isEmpty())
        return false;
    if (ca == cb)
        return true;
    // Only a difference of case is asked of the volume; anything else is two files.
    if (ca.compare(cb, Qt::CaseInsensitive) != 0 || !idsOk)
        return false;
    return inoA != 0 && inoB != 0 && devA == devB && inoA == inoB;
}

bool App::sameShowFile(const QString &a, const QString &b)
{
    if (a.isEmpty() || b.isEmpty())
        return false;
    const QString ca = QFileInfo(a).canonicalFilePath(), cb = QFileInfo(b).canonicalFilePath();
    if (ca.isEmpty() || cb.isEmpty())
    {
        // One there and one not: two files. Neither there: the same path or not.
        return ca.isEmpty() && cb.isEmpty()
               && QFileInfo(a).absoluteFilePath() == QFileInfo(b).absoluteFilePath();
    }
    bool idsOk = false;
    quint64 devA = 0, inoA = 0, devB = 0, inoB = 0;
#if !defined(WIN32) && !defined(Q_OS_WIN)
    struct stat sa, sb;
    if (ca != cb && ::stat(QFile::encodeName(ca).constData(), &sa) == 0
        && ::stat(QFile::encodeName(cb).constData(), &sb) == 0)
    {
        idsOk = true;
        devA = quint64(sa.st_dev);
        inoA = quint64(sa.st_ino);
        devB = quint64(sb.st_dev);
        inoB = quint64(sb.st_ino);
    }
#endif
    return sameFileByIds(ca, cb, idsOk, devA, inoA, devB, inoB);
}

App::SaveAsKind App::askVersionOrNewShow(const QString &name)
{
    QMessageBox box(this);
    box.setObjectName(QStringLiteral("VersionOrNewShow"));
    box.setWindowTitle(tr("Save Workspace As"));
    box.setIcon(QMessageBox::Question);
    box.setText(tr("Is %1 a new version of this show, or a new show?").arg(name));
    box.setInformativeText(tr("A new version keeps the spotters' QR codes: printed cards and paired phones go on "
                              "working.\n\n"
                              "A new show gets QR codes of its own. Once it is saved, every phone is let go, every "
                              "hazard is disarmed, and its cards must be printed."));
    QPushButton *version = box.addButton(tr("New Version of This Show"), QMessageBox::AcceptRole);
    version->setObjectName(QStringLiteral("NewVersion"));
    QPushButton *show = box.addButton(tr("New Show"), QMessageBox::ActionRole);
    show->setObjectName(QStringLiteral("NewShow"));
    QPushButton *cancel = box.addButton(QMessageBox::Cancel);
    box.setDefaultButton(version);
    box.setEscapeButton(cancel);
    box.exec();
    return box.clickedButton() == version ? NewVersion : box.clickedButton() == show ? NewShow : DontSaveAs;
}

QFile::FileError App::slotFileSaveAs()
{
    QString fn;
    commitTyping();

    if (!confirmSaveWithoutDefinitions())
        return QFile::NoError;

    /* Create a file save dialog */
    QFileDialog dialog(this);
    dialog.setWindowTitle(tr("Save Workspace As"));
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    if (!fileName().isEmpty() && fileName() == m_damagedFile)
    {
        /* Opened damaged: a name of its own, so the original stays. */
        const QFileInfo fi(fileName());
        dialog.selectFile(fi.dir().filePath(tr("%1 (recovered)").arg(fi.completeBaseName())
                                            + QStringLiteral(".") + fi.suffix()));
    }
    else if (showChangedOnDisk())
    {
        // Another computer's version has this name: a free one beside it.
        const QFileInfo fi(fileName());
        QString name;
        for (int n = 2; name.isEmpty() || QFile::exists(name); ++n)
            name = fi.dir().filePath(QStringLiteral("%1 (%2).%3").arg(fi.completeBaseName()).arg(n).arg(fi.suffix()));
        dialog.selectFile(name);
    }
    else
    {
        dialog.selectFile(fileName());
    }

    /* The file types: qlcconsole's .qlcc, and QLC+ 4's .qxw for a show
       that goes back to QLC+ (it starts on that one for a .qxw). */
    const QString startFilter = m_saveAsQlccOnce ? saveAsFilters().at(0) : saveAsDefaultFilter(fileName());
    m_saveAsQlccOnce = false;
    dialog.setNameFilters(saveAsFilters());
    dialog.selectNameFilter(startFilter);
    dialog.setDefaultSuffix(startFilter == saveAsFilters().at(1)
                            ? KExtWorkspace.mid(1) : KExtWorkspaceConsole.mid(1));
    connect(&dialog, &QFileDialog::filterSelected, &dialog, [&dialog](const QString &filter) {
        dialog.setDefaultSuffix(filter == saveAsFilters().at(1) ? KExtWorkspace.mid(1)
                                                                : KExtWorkspaceConsole.mid(1));
    });

    /* Append useful URLs to the dialog */
    QList <QUrl> sidebar;
    sidebar.append(QUrl::fromLocalFile(QDir::homePath()));
    sidebar.append(QUrl::fromLocalFile(QDir::rootPath()));
    dialog.setSidebarUrls(sidebar);

    /* Get file name */
    if (dialog.exec() != QDialog::Accepted)
        return QFile::NoError;

    fn = dialog.selectedFiles().first();
    if (fn.isEmpty() == true)
        return QFile::NoError;

    /* The extension the file type says, unless the name has one of ours */
    fn = saveAsFileName(fn, dialog.selectedNameFilter());

    /* A show with spotters on phones, under another name: a new version of it
       keeps its QR codes, so the cards already printed work; a new show gets
       its own, or the first one's cards would pair in it (safety review S2).
       The show open here becomes the new one, so it is its own tokens that
       change -- written into the file, and taken here only once it is
       written: a failed write lets no phone go, and a later Save never puts
       the new tokens into the original. The same file by another spelling (a
       folder's case, a symlink) is neither, and one never saved is its first. */
    OutputRuleKeeper *renewKeeper = nullptr;
    if (OutputRuleKeeper *keeper = m_doc->outputRuleKeeper();
        keeper != nullptr && keeper->spotterPhones() && !fileName().isEmpty() && !sameShowFile(fn, fileName()))
    {
        const SaveAsKind kind = askVersionOrNewShow(QFileInfo(fn).completeBaseName());
        if (kind == DontSaveAs)
            return QFile::NoError;
        /* Refused (checked as the renewal itself is), it is said and the
           new show keeps this one's, as before. */
        const QString why = keeper->spotterPlanProblem(keeper->spotterPlan(),
                                                       m_doc->operateSettings() != nullptr
                                                           && m_doc->operateSettings()->hasPin());
        if (kind == NewShow && !why.isEmpty())
            QMessageBox::warning(this, tr("Save Workspace As"),
                                 tr("The QR codes were not renewed: %1").arg(why));
        else if (kind == NewShow)
            renewKeeper = keeper;
    }

    /* Set the workspace path before saving the new XML. In this way local files
       can be loaded even if the workspace file will be moved */
    m_doc->setWorkspacePath(QFileInfo(fn).absolutePath());

    /* Save the document and set workspace name */
    if (renewKeeper != nullptr)
        renewKeeper->beginCopySave();
    const QString savedFrom = fileName();
    // The same name picked again was asked about by the dialog; another computer's version is still kept.
    m_replaceChanged = true;
    QFile::FileError error = saveXML(fn);
    m_replaceChanged = false;
    if (renewKeeper != nullptr)
    {
        /* Written: this window is the copy now, with the copy's id and
           tokens -- as the file has them, so it is not modified. */
        QString why;
        const bool adopted = error == QFile::NoError && renewKeeper->adoptCopyIdentity(&why);
        // Before anything can wait on the user (an autosave writes the show's own).
        renewKeeper->endCopySave();
        if (adopted)
            m_doc->resetModified();
        else if (error == QFile::NoError)
        {
            /* Refused after the write (fail closed): the copy on disk has
               codes this window does not, so every phone is let go and the
               show is left modified -- a Save writes one identity again. */
            renewKeeper->letGoOfPhones(tr("Save As could not renew the QR codes"));
            m_doc->setModified();
            QMessageBox::warning(this, tr("Save Workspace As"),
                                 tr("The copy was saved, but its QR codes were not renewed: %1 Every phone "
                                    "was let go. Save the show again before any card is printed from it.")
                                     .arg(why));
        }
    }

    if (handleFileError(error, fn))
    {
        // The recovery copy of the show it was until now
        removeOwnCopies(savedFrom);
    }

    // A QLC+ show became a .qlcc: say so, and offer the view that goes with it.
    if (error == QFile::NoError)
        noticeSavedAsQlcc(savedFrom, fn);

    updateFileOpenMenu(fn);
    return error;
}

bool App::noticeStockLosses(const QString &fileName, const QString &lead)
{
    if (!fileName.endsWith(KExtWorkspace, Qt::CaseInsensitive))
        return false;
    const QString key = QFileInfo(fileName).absoluteFilePath();
    if (m_stockNoticeShown.contains(key) || stockNoticeOff(fileName))
        return false;

    QStringList losses = StockQlcCheck::lossesInFile(fileName);
    // A venue's house fixtures are in its file beside the show, never in it.
    int house = 0;
    foreach (Fixture *fxi, m_doc->fixtures())
        if (m_doc->isVenueFixture(fxi->id()))
            ++house;
    if (house > 0)
        losses << tr("the venue's %n house fixture(s) (they are in the venue file beside the show)", "", house);
    m_lastStockLosses = losses;
    if (losses.isEmpty())
        return false;

    m_stockNoticeShown.insert(key);
    QString list = losses.first();
    if (losses.count() > 1)
        list = tr("%1 and %2").arg(QStringList(losses.mid(0, losses.count() - 1)).join(QStringLiteral(", ")),
                                   losses.last());
    /* @p lead first: what must not be lost under this notice (the ungated
       warning, review Q1). */
    const QString body = tr("Saved. QLC+ 4 can open this .qxw but leaves out what only qlcconsole has: %1. "
                            "Save it as .qlcc as well to keep everything.").arg(list);
    showViewNotice(lead.isEmpty() ? body : lead + QLatin1Char(' ') + body,
                   tr("Save as .qlcc…"), [this]() {
        m_saveAsQlccOnce = true;
        slotFileSaveAs();
    }, tr("Don't ask again for this show"), [fileName]() {
        setStockNoticeOff(fileName, true);
    });
    return true;
}

bool App::stockNoticeOff(const QString &fileName)
{
    QSettings settings;
    return settings.value(QStringLiteral("stockNoticeOff")).toStringList()
            .contains(QFileInfo(fileName).absoluteFilePath());
}

void App::setStockNoticeOff(const QString &fileName, bool off)
{
    QSettings settings;
    QStringList list = settings.value(QStringLiteral("stockNoticeOff")).toStringList();
    const QString key = QFileInfo(fileName).absoluteFilePath();
    list.removeAll(key);
    if (off)
        list << key;
    settings.setValue(QStringLiteral("stockNoticeOff"), list);
}

QStringList App::saveAsFilters()
{
    QStringList filters;
    filters << tr("qlcconsole Workspaces (*%1)").arg(KExtWorkspaceConsole);
    filters << tr("QLC+ 4 Workspaces (*%1)").arg(KExtWorkspace);
#if defined(WIN32) || defined(Q_OS_WIN)
    filters << tr("All Files (*.*)");
#else
    filters << tr("All Files (*)");
#endif
    return filters;
}

QString App::saveAsDefaultFilter(const QString &fileName)
{
    const QStringList filters = saveAsFilters();
    return fileName.endsWith(KExtWorkspace, Qt::CaseInsensitive) ? filters.at(1) : filters.at(0);
}

QString App::saveAsFileName(const QString &chosen, const QString &filter)
{
    if (chosen.endsWith(KExtWorkspaceConsole, Qt::CaseInsensitive)
            || chosen.endsWith(KExtWorkspace, Qt::CaseInsensitive))
        return chosen;
    return chosen + (filter == saveAsFilters().at(1) ? KExtWorkspace : KExtWorkspaceConsole);
}

void App::slotFileCollectForTransfer()
{
    if (!confirmSaveWithoutDefinitions())
        return;

    const QString base = m_fileName.isEmpty() ? tr("Show") : QFileInfo(m_fileName).completeBaseName();
    const QString start = m_fileName.isEmpty() ? QDir::homePath() : QFileInfo(m_fileName).absolutePath();
    const QString parent = QFileDialog::getExistingDirectory(this,
        tr("Collect for Transfer: where to make the “%1” folder").arg(base), start);
    if (parent.isEmpty())
        return;

    const QDir dir(QDir(parent).absoluteFilePath(base));
    if (dir.exists() && !dir.entryList(QDir::AllEntries | QDir::NoDotAndDotDot).isEmpty()
        && QMessageBox::question(this, tr("Collect for Transfer"),
               tr("There is already a folder called “%1” there. Files in it with the same "
                  "names will be replaced.\n\nCollect into it anyway?").arg(base),
               QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes)
        return;
    if (!QDir().mkpath(dir.absolutePath()))
    {
        QMessageBox::warning(this, tr("Collect for Transfer"),
                             tr("Could not make the folder %1.").arg(dir.absolutePath()));
        return;
    }

    /* Every picture it uses goes into the folder with it (truss socks, tower
       faces, plot images, RGB matrix images, the Virtual Console's),
       and the copy names them there, relative: not the originals here. */
    QStringList vcPictures;
    if (VirtualConsole *vc = VirtualConsole::instance())
    {
        if (vc->contents() != nullptr)
        {
            QList<VCWidget *> widgets = vc->contents()->findChildren<VCWidget *>();
            widgets.prepend(vc->contents());
            foreach (VCWidget *w, widgets)
            {
                vcPictures << w->backgroundImage();
                if (VCButton *button = qobject_cast<VCButton *>(w))
                    vcPictures << button->iconPath();
            }
        }
    }
    const QMap<QString, QString> pictures = m_doc->showEmbedding()->transferPictures(vcPictures);

    /* The show as a .qlcc (it carries the same files), saved as a copy: this
       window goes on with the show it has open. */
    const QString show = dir.absoluteFilePath(base + KExtWorkspaceConsole);
    m_doc->setComponentPathOverrides(pictures);
    // The copy gets its own show id and spotter tokens (safety review S2).
    if (OutputRuleKeeper *keeper = m_doc->outputRuleKeeper())
        keeper->beginCopySave();
    const QFile::FileError error = saveXML(show, true);
    if (OutputRuleKeeper *keeper = m_doc->outputRuleKeeper())
        keeper->endCopySave();
    m_doc->setComponentPathOverrides(QMap<QString, QString>());
    if (error != QFile::NoError)
    {
        handleFileError(error);
        return;
    }
    QStringList written;
    bool ok = m_doc->showEmbedding()->writeTransferFolder(dir.absolutePath(), &written, pictures);
    // The venues travel with it (gap 8): the room's focus corrections.
    VenueCorrections *venues = m_doc->programmer()->venueCorrections();
    if (!venues->venueNames().isEmpty())
    {
        if (venues->writeSidecarFor(show))
            written << VenueCorrections::sidecarPath(show);
        else
            ok = false;
    }
    if (!ok)
        QMessageBox::warning(this, tr("Collect for Transfer"),
            tr("The show is in %1, but some of the files it uses could not be written there.")
                .arg(dir.absolutePath()));
    else
        QMessageBox::information(this, tr("Collect for Transfer"),
            tr("Collected in %1: the show, and %n file(s) it uses that are not part of the "
               "app (fixture definitions, scripts, LED maps, pictures).", "", written.size())
                .arg(QDir::toNativeSeparators(dir.absolutePath())));
}

/*****************************************************************************
 * Control action slots
 *****************************************************************************/

void App::slotRigOverview()
{
    /* Ask the Lighting Studio for it: the Monitor owns the window (and the
       raise-the-existing-one behaviour), so the menu entry and the footer
       button open the SAME window rather than two that drift apart. But do
       NOT bring the Studio tab forward to do it -- the overview is a window
       of its own, opened to look at the rig beside whatever you are working
       in ("every time I open the rig view .. the studio tab comes up"). */
    if (Monitor *mon = Monitor::instance())
        mon->toggleStageOverview();
}

void App::slotFocusMode()
{
    if (Monitor *mon = Monitor::instance())
        mon->openFocusMode();
}

void App::slotControlMonitor()
{
    Monitor::createAndShow(this, m_doc);
}

void App::slotDmxMonitor()
{
    if (m_dmxMonitor == nullptr)
        m_dmxMonitor = new DmxMonitorWindow(m_doc, this);
    m_dmxMonitor->show();
    m_dmxMonitor->raise();
    m_dmxMonitor->activateWindow();
}

void App::slotControlFullScreen()
{
    if (windowState() & Qt::WindowFullScreen)
    {
        if (m_stateBeforeFullScreen & Qt::WindowMaximized)
            showMaximized();
        else
            showNormal();
    }
    else
    {
        m_stateBeforeFullScreen = windowState();
        showFullScreen();
    }
    // Checked as the window is, however it got there (the -f flag too).
    if (m_controlFullScreenAction != nullptr)
        m_controlFullScreenAction->setChecked(windowState() & Qt::WindowFullScreen);
}

void App::slotControlFullScreen(bool usingGeometry)
{
    if (usingGeometry == true)
    {
        // -f resize: the first screen's size, for a system without a
        // window manager that would honour a full-screen request.
        QScreen *screen = QGuiApplication::screens().first();
        setGeometry(screen->geometry());
    }
    else
    {
        slotControlFullScreen();
    }
}

void App::slotAddressTool()
{
    AddressTool at(this);
    at.exec();
}

void App::slotControlBlackout()
{
    m_doc->inputOutputMap()->setBlackout(!m_doc->inputOutputMap()->blackout());
}

void App::slotBlackoutChanged(bool state)
{
    m_controlBlackoutAction->setChecked(state);

    updateStageIndicator();
}

QString App::blindDesignTip()
{
    return tr("Blind: mute the physical rig but keep the 2D preview live, so you can "
              "build a look without hitting the stage. Turn off to take it live. "
              "Fixtures set to ignore Blackout stay as they are. In Operate it is the "
              "Blind view instead. Lit blue while on.");
}

void App::slotControlBlind(bool checked)
{
    // Operate: never a mute during a live show -- the Blind view, which
    // changes what the screens show and nothing on the wire.
    if (m_doc != NULL && m_doc->mode() != Doc::Design)
    {
        m_doc->inputOutputMap()->setOutputInhibited(false);
        setBlindView(checked);
        return;
    }
    if (m_doc != NULL)
        m_doc->inputOutputMap()->setOutputInhibited(checked);
}

void App::toggleBlind()
{
    if (m_controlBlindAction != NULL && m_controlBlindAction->isEnabled())
        m_controlBlindAction->trigger();     // toggles, then slotControlBlind()
}

void App::setBlindView(bool on)
{
    if (m_doc == NULL)
        return;
    on = on && m_doc->mode() == Doc::Operate;
    if (m_blindViewTimer == nullptr)
    {
        // What is in edit changes -- another cue, an edit, a look's value
        // dragged (which says nothing to the Doc): the view follows a few
        // times a second while it is on (one cue's levels, UI thread only),
        // and at once when another cue is picked.
        m_blindViewTimer = new QTimer(this);
        m_blindViewTimer->setInterval(200);
        connect(m_blindViewTimer, &QTimer::timeout, this, &App::refreshBlindView);
        connect(m_doc, &Doc::modified, this, [this]() { m_blindMachinesOld = true; });
        if (ShowTreeController *st = m_doc->showTree())
        {
            connect(st, &ShowTreeController::editedCueChanged, this, &App::refreshBlindView);
            // A tree edit (a Release, a cue's mode, a look, an undo): the
            // cue in edit drawn as it now is, at once, not at the next poll.
            connect(st, &ShowTreeController::changed, this, &App::refreshBlindView);
        }
    }
    if (m_controlBlindAction != NULL && m_doc->mode() == Doc::Operate
        && m_controlBlindAction->isChecked() != on)
        m_controlBlindAction->setChecked(on);
    if (on == m_blindView)
    {
        if (on)
            refreshBlindView();
        return;
    }
    m_blindView = on;
    m_blindMachinesOld = true;
    if (on)
    {
        refreshBlindView();
        m_blindViewTimer->start();
    }
    else
    {
        // Live again: the fixtures take the stage's values as they are now
        // (a universe only says when it changes).
        m_blindViewTimer->stop();
        if (m_blindEffects != nullptr)
            m_blindEffects->clear();
        updateBlindMotion();
        m_blindLevels.clear();
        for (Universe *uni : m_doc->inputOutputMap()->universes())
            if (uni != nullptr && uni->postGMValues() != nullptr)
                slotUniverseWritten(uni->id(), *uni->postGMValues());
    }
    updateBlindLook();
    // The Show Tree's badge and the Workbench's line say BLIND only while it
    // is on (Design's mute they hear from the map).
    if (ShowTreeView *view = ShowTreeView::instance())
        view->blindChanged();
    if (ProgrammingManager *build = ProgrammingManager::instance())
        if (build->workbench() != nullptr)
            build->workbench()->blindChanged();
}

void App::refreshBlindView()
{
    if (!m_blindView || m_doc == NULL)
        return;
    ShowTreeController *st = m_doc->showTree();
    const quint32 cueId = st != nullptr ? st->editedCue() : ShowTree::invalidId();
    m_blindLevels = st != nullptr ? st->blindLevels(cueId) : QHash<quint32, QByteArray>();
    // A curtain the cue doesn't set is where the cues before it left it, not
    // closed: worked out again after an edit, not at every poll.
    if (st != nullptr && (cueId != m_blindMachinesCue || m_blindMachinesOld))
    {
        m_blindMachines = st->machineryLevels(cueId);
        m_blindMachinesCue = cueId;
        m_blindMachinesOld = false;
    }
    for (auto it = m_blindMachines.constBegin(); it != m_blindMachines.constEnd(); ++it)
        if (!m_blindLevels.contains(it.key()))
            m_blindLevels.insert(it.key(), it.value());
    // Its effects too, as they would move: the stage's own effect runtime
    // on a private copy, never a universe. The same cue keeps them going.
    if (m_blindEffects == nullptr)
        m_blindEffects = new BlindEffects(m_doc);
    m_blindEffects->setCue(cueId);
    updateBlindMotion();
    pushBlindLevels();
    updateBlindLook();
}

void App::pushBlindLevels()
{
    const QHash<quint32, QByteArray> levels = m_blindEffects != nullptr
                                            ? m_blindEffects->apply(m_blindLevels) : m_blindLevels;
    // The group masters scale what the cue would put out, as the universe does
    // (intensity channels, not a Grand Master exempt one or a relay); the
    // Grand Master and Blackout stay out: this view shows the cue, not the rig.
    const QList<Universe *> universes = m_doc->inputOutputMap()->universes();
    const QMap<uint, uchar> desk = m_doc->outputRuleKeeper() != nullptr ? m_doc->outputRuleKeeper()->deskLevels()
                                                                       : QMap<uint, uchar>();
    foreach (Fixture *fixture, m_doc->fixtures())
    {
        QByteArray v = levels.value(fixture->id());
        const bool set = v.size() == int(fixture->channels());
        if (!set)
            v = QByteArray(int(fixture->channels()), 0);
        const int u = int(fixture->universe());
        Universe *uni = fixture->isPatched() && u >= 0 && u < universes.size() ? universes.at(u) : nullptr;
        // No cue has moved this curtain by now: it is where it is.
        if (!set && uni != nullptr && FixtureRest::freezesOnStop(fixture))
            for (int c = 0; c < v.size(); ++c)
                v[c] = char(uni->channelSnapshot(int(fixture->address()) + c).preGM);
        // What the Simple Desk holds is over the cue here too, last.
        if (!desk.isEmpty() && fixture->isPatched())
            for (auto it = desk.lowerBound(fixture->universeAddress());
                 it != desk.constEnd() && it.key() < fixture->universeAddress() + fixture->channels(); ++it)
                v[int(it.key() - fixture->universeAddress())] = char(it.value());
        if (uni != nullptr)
            for (int c = 0; c < v.size(); ++c)
            {
                const int abs = int(fixture->address()) + c;
                const uchar group = uni->groupMaster(abs);
                if (group == UCHAR_MAX || abs >= UNIVERSE_SIZE)
                    continue;
                const uchar mask = uni->channelCapabilities(ushort(abs));
                if ((mask & Universe::Intensity) && (mask & (Universe::GMExempt | Universe::SwitchOutput)) == 0)
                    v[c] = char((uint(uchar(v.at(c))) * group + 127) / 255);
            }
        fixture->setOwnChannelValues(v);   // its own channels, not a universe
    }
}

void App::updateBlindMotion()
{
    // Only while someone can see it: the view on, an effect in the cue,
    // the window up. A static cue costs nothing more than its levels.
    const bool run = m_blindView && m_blindEffects != nullptr && m_blindEffects->hasEffects()
                     && isVisible() && !isMinimized();
    if (m_blindMotionTimer == nullptr)
    {
        if (!run)
            return;
        m_blindMotionTimer = new QTimer(this);
        m_blindMotionTimer->setInterval(40);     // 25 frames a second: a screen's worth
        connect(m_blindMotionTimer, &QTimer::timeout, this, &App::blindMotionTick);
    }
    if (run && !m_blindMotionTimer->isActive())
    {
        m_blindMotionClock.start();
        m_blindMotionTimer->start();
    }
    else if (!run && m_blindMotionTimer->isActive())
        m_blindMotionTimer->stop();
}

void App::blindMotionTick()
{
    if (!m_blindView || m_blindEffects == nullptr || !isVisible() || isMinimized())
    {
        updateBlindMotion();
        return;
    }
    // Its own clock: real time while it runs, held while it is paused (a
    // late frame catches up a little, never a jump).
    m_blindEffects->advance(qMin<qint64>(m_blindMotionClock.restart(), 200));
    pushBlindLevels();
}

void App::updateBlindLook()
{
    OnView::setBlindView(m_blindView);
    // The rig views' targets: the cue in edit while the Blind view is on.
    if (Monitor *mon = Monitor::instance())
    {
        ShowTreeController *st = m_doc != NULL ? m_doc->showTree() : nullptr;
        mon->setBlindCue(m_blindView && st != nullptr ? st->editedCue() : ShowTree::invalidId());
    }
    const bool muted = m_doc != NULL && m_doc->inputOutputMap()->outputInhibited();
    const bool on = muted || m_blindView;
    // Turn the WHOLE footer blue while Blind is on so it's unmistakable at a
    // glance. Force white text on the plain chips for contrast; chips that
    // set their own colour (dirty/autosave) keep its hue, made to read on the
    // blue (FooterChips).
    if (QStatusBar *sb = statusBar())
    {
        const QString sheet = on
            ? QStringLiteral("QStatusBar { background: %1; } "
                             "QStatusBar QLabel, QStatusBar QToolButton, QStatusBar QPushButton { color: white; }")
                  .arg(BlindStyle::colour())
            : QString();
        if (sheet != m_footerSheet || sb->styleSheet() != sheet)
        {
            m_footerSheet = sheet;
            sb->setProperty("footerFill", on ? BlindStyle::colour() : QString());
            sb->setStyleSheet(sheet);
            // Leaving Blind must not leave the blue behind in any child or
            // cached style: re-polish the bar and everything on it.
            sb->style()->unpolish(sb);
            sb->style()->polish(sb);
            for (QWidget *w : sb->findChildren<QWidget *>())
            {
                w->style()->unpolish(w);
                w->style()->polish(w);
            }
            FooterChips::refresh(sb);       // their coloured words, on the blue
            sb->update();
        }
    }
    updateStageIndicator();
}

void App::slotOutputInhibitedChanged(bool state)
{
    // Engine is the source of truth: keep the toolbar action and the status chip
    // in step (Blind may be cleared elsewhere, e.g. forced off on →Operate).
    if (m_controlBlindAction != NULL && m_controlBlindAction->isChecked() != state
        && (m_doc == NULL || m_doc->mode() == Doc::Design))
        m_controlBlindAction->setChecked(state);
    updateBlindLook();
}

QString App::stageIndicatorText(Stage *stageOut, QString *tipOut) const
{
    Stage stage = Stage::NoList;
    QString text;
    QString tip;
    ShowTreeController *tree = m_doc != NULL ? m_doc->showTree() : nullptr;

    // What plays for real: the current production's running list and its cue, else
    // any running list by name. The others go in the tooltip.
    QString playing;
    QString blindCue;      // the same, the cue alone: the footer is short of room
    QStringList running;
    if (tree != nullptr)
    {
        running = tree->listsRunning();
        if (const ShowTree::Production *prod = tree->production(m_doc->currentProduction()))
            for (const ShowTree::CueList &l : prod->lists)
            {
                if (l.isSubCues() || l.looks)
                    continue;
                const quint32 cueId = tree->runningCue(l.id);
                if (cueId != ShowTree::invalidId())
                {
                    blindCue = tree->cueLabel(l, l.indexOf(cueId));
                    playing = QStringLiteral("%1 \u00b7 %2").arg(l.name, blindCue);
                    break;
                }
            }
        if (playing.isEmpty() && !running.isEmpty())
            playing = blindCue = running.first();
    }
    const QString runningTip = running.count() > 1
        ? tr("\nRunning: %1.").arg(running.join(QStringLiteral(", "))) : QString();

    const bool design = m_doc != NULL && m_doc->mode() == Doc::Design;
    // Rehearsal previews what is in edit as Design does.
    const bool editable = m_doc != NULL && !m_doc->isLocked();
    // The Show Tree's on-rig cue: the same state its toolbar line used to say.
    std::optional<QString> onRigCue;
    if (editable && tree != nullptr
        && (tree->previewState() == ShowTreeController::PreviewState::Playing
            || tree->previewState() == ShowTreeController::PreviewState::Dark))
        if (const ShowTree::CueList *pl = tree->listOfCue(tree->previewedCue()))
        {
            onRigCue = tree->cueLabel(*pl, pl->indexOf(tree->previewedCue()));
            // A hit is shown over the cue that is up under it.
            const quint32 under = tree->previewUnderCue();
            if (const ShowTree::CueList *ul = tree->listOfCue(under))
            {
                // Not fired, the cue is all that is on.
                const QString underCue = tree->cueLabel(*ul, ul->indexOf(under));
                onRigCue = tree->firedHits().contains(tree->previewedCue())
                               ? tr("%1 over %2").arg(onRigCue.value(), underCue) : underCue;
            }
        }
    const bool muted = m_doc != NULL && m_doc->inputOutputMap()->outputInhibited();
    const bool teachHold = m_doc != NULL && m_doc->teachingSettings() != nullptr
                           && m_doc->teachingSettings()->holdsOutput();
    const bool buildLook = editable
        && ((tree != nullptr && (tree->previewState() == ShowTreeController::PreviewState::Playing
                                 || tree->previewState() == ShowTreeController::PreviewState::Dark))
            || m_doc->hasProgrammerValues());

    if (teachHold)
    {
        stage = Stage::Held;
        text = tr("HELD \u00b7 no output");
        tip = tr("HELD: Teaching mode is holding real network output, so nothing reaches the lights. "
                 "The screens show what the show would do. Click for the Show Tree.");
    }
    else if (m_doc != NULL && m_doc->inputOutputMap()->blackout())
    {
        stage = Stage::Blackout;
        text = tr("BLACKOUT \u00b7 stage dark");
        tip = tr("Blackout is on: every light is at zero whatever plays. Click for the Show Tree.");
    }
    else if (m_blindView)
    {
        stage = Stage::BlindView;
        text = blindCue.isEmpty() ? tr("BLIND \u00b7 stage: nothing on")
                                  : tr("BLIND \u00b7 stage holds %1").arg(blindCue);
        QString editing;
        {
            const quint32 editId = tree != nullptr ? tree->editedCue() : ShowTree::invalidId();
            const ShowTree::CueList *editList = editId == ShowTree::invalidId() ? nullptr : tree->listOfCue(editId);
            if (editList != nullptr)
                editing = tr(" The screens show %1.").arg(tree->cueLabel(*editList, editList->indexOf(editId)));
        }
        tip = tr("Blind view: what you edit shows on the screens and does not reach the lights. "
                 "The stage keeps what the running cue list plays%1. Click for the Run tab.")
                 .arg(playing.isEmpty() ? QString() : QStringLiteral(" (%1)").arg(playing)) + editing + runningTip;
    }
    else if (muted)
    {
        stage = Stage::BlindMuted;
        text = tr("BLIND \u00b7 rig muted");
        tip = tr("Blind: the rig is muted, so nothing you do reaches the lights; the screens show "
                 "the edit. Turn Blind off to take it live. Click for the Run tab.");
    }
    else if (tree != nullptr && onRigCue.has_value())
    {
        // Design or Rehearsal: the cue picked in the Show Tree is on the rig, over any
        // list running for real, which goes on underneath (the old toolbar's
        // "On the rig" line, now here and nowhere else).
        stage = Stage::BuildLook;
        const bool dark = tree->previewState() == ShowTreeController::PreviewState::Dark;
        text = dark ? tr("Stage: %1 (plays nothing yet)").arg(onRigCue.value())
                    : tr("Stage: %1 (Show Tree)").arg(onRigCue.value());
        if (!dark && !running.isEmpty())
            text += tr(" \u00b7 %1 running").arg(running.join(QStringLiteral(", ")));
        tip = tr("The cue selected in the Show Tree is what the lights show now: it plays on the rig "
                 "and its changes show at once.")
              + (running.isEmpty() ? QString()
                 : tr(" The cue list %1 keeps running underneath and comes back when you "
                      "select nothing.").arg(running.join(QStringLiteral(", "))))
              + tr(" Click to jump to the cue in the Show Tree.");
    }
    else if (design && tree != nullptr && tree->soloPlaying())
    {
        // The Workbench's Solo: a running list is held off the stage under it.
        stage = Stage::BuildLook;
        text = tr("Stage: %1").arg(OnView::now(m_doc).what);
        tip = tr("Solo: only the layer selected in the Workbench is what the lights show now. "
                 "Click for the Show Tree.") + runningTip;
    }
    else if (buildLook)
    {
        stage = Stage::BuildLook;
        text = playing.isEmpty() ? tr("Stage: Build look") : tr("Stage: Build look \u00b7 over %1").arg(playing);
        tip = tr("The look you are building (the Workbench preview or the programmer) is what the "
                 "lights show now.") + (playing.isEmpty() ? QString()
                 : tr(" A cue list keeps running underneath: %1.").arg(running.join(QStringLiteral(", "))))
              + tr(" Click for the Show Tree.");
    }
    else if (!design && ProgrammingManager::instance() != nullptr
             && ProgrammingManager::instance()->workbench() != nullptr
             && ProgrammingManager::instance()->workbench()->playsLive())
    {
        // Operate: the Workbench's Play Live puts what is loaded on the stage.
        stage = Stage::Live;
        text = tr("\u25cf LIVE \u00b7 Workbench: %1")
                   .arg(ProgrammingManager::instance()->workbench()->liveName());
        tip = tr("The Workbench is playing what is loaded on the stage (Play Live). Click Take Off "
                 "Stage in the Workbench, or leave it, to take it off. Show-only fixtures still "
                 "wait for a GO.") + runningTip;
    }
    else if (!playing.isEmpty())
    {
        stage = Stage::Live;
        text = tr("\u25cf LIVE \u00b7 %1").arg(playing);
        tip = tr("A cue list is running and its output is what lights the stage now. "
                 "Click for the Run tab.") + runningTip;
    }
    else
    {
        stage = Stage::NoList;
        text = tr("Stage: nothing on");
        tip = tr("No cue list is running and nothing is being built: the stage is not lit by "
                 "the show. Click for the Show Tree.");
    }
    // The Show Tree's preview held back because GO took the stage (it was the old
    // toolbar's "Held" line): say so, and how to get it back.
    if (stage == Stage::NoList && design && tree != nullptr && tree->stopHeld())
    {
        text = tr("Stage: stopped");
        tip = tr("STOP ALL stopped everything. Click a cue in the Show Tree to show it on the rig, or press GO "
                 "to run the cue list. Click here for the Show Tree.");
    }
    else if ((stage == Stage::Live || stage == Stage::NoList) && design && tree != nullptr
        && tree->previewState() == ShowTreeController::PreviewState::Held)
        if (const ShowTree::CueList *hl = tree->listOfCue(tree->previewedCue()))
        {
            const QString held = tree->cueLabel(*hl, hl->indexOf(tree->previewedCue()));
            text += tr(" \u00b7 Show Tree preview held");
            tip += tr("\nHeld: GO took the stage, so the cue you selected in the Show Tree (%1) is not on "
                      "the rig. Press Play in the Show Tree toolbar (or the Workbench) to preview it "
                      "again; the running list keeps going underneath. Click here to jump to it.")
                       .arg(held);
        }
    // The curtains and lifts: no cue's look says where they are. Here only,
    // never on the chip's face.
    if (m_doc != NULL)
    {
        const QStringList machines = m_doc->stageMachines()->held();
        if (!machines.isEmpty())
            tip += QLatin1Char('\n') + machines.join(QLatin1Char('\n'));
    }
    if (stageOut != nullptr)
        *stageOut = stage;
    if (tipOut != nullptr)
        *tipOut = tip;
    return text;
}

void App::updateStageIndicator()
{
    if (m_statusStage == nullptr || m_doc == NULL)
        return;
    expireHeldNotice();
    Stage stage = Stage::NoList;
    QString tip;
    const QString full = stageIndicatorText(&stage, &tip);
    m_stage = stage;

    QString sheet;
    switch (stage)
    {
        case Stage::Live:
            sheet = QStringLiteral("QToolButton { background: #2e7d32; color: white; font-weight: bold;"
                                   " border-radius: 3px; padding: 0 6px; }");
            break;
        case Stage::BlindView:
        case Stage::BlindMuted:
            sheet = QStringLiteral("QToolButton { background: white; color: %1; font-weight: bold;"
                                   " border-radius: 3px; padding: 0 6px; }").arg(BlindStyle::colour());
            break;
        case Stage::Held:
            sheet = QStringLiteral("QToolButton { background: #ef6c00; color: black; font-weight: bold;"
                                   " border-radius: 3px; padding: 0 6px; }");
            break;
        case Stage::Blackout:
            sheet = QStringLiteral("QToolButton { background: #c62828; color: white; font-weight: bold;"
                                   " border-radius: 3px; padding: 0 6px; }");
            break;
        case Stage::BuildLook:
            sheet = QStringLiteral("QToolButton { font-weight: bold; padding: 0 6px; border: none; }");
            break;
        case Stage::NoList:
            sheet = QStringLiteral("QToolButton { color: #808080; padding: 0 6px; border: none; }");
            break;
    }
    if (sheet != m_stageStyle)       // only on a change
    {
        m_stageStyle = sheet;
        FooterChips::setStyle(m_statusStage, sheet);
    }

    /* The chip shortens before it is cut: the longest of its forms that fits
       the room the footer gives it (a third of the window, at most), longest
       first -- the whole line, then without what is running or held, then
       without the "(Show Tree)" aside, then the cue alone -- and only the
       last is elided with "...". The tooltip keeps all of it. */
    QFont bold = m_statusStage->font();
    bold.setBold(true);
    const QFontMetrics fm(bold);
    const int room = qBound(150, width() / 3, 520) - 16;
    QStringList forms;
    {
        const QString sep = QStringLiteral(" \u00b7 ");
        QStringList parts = full.split(sep);
        // LIVE . list . cue: the cue is what the crew reads, the list goes first.
        if (parts.size() == 3 && parts.first().contains(QStringLiteral("LIVE")))
        {
            forms << full << parts.first() + sep + parts.last();
            parts = QStringList{ parts.first() + sep + parts.last() };
        }
        while (!parts.isEmpty())
        {
            QString form = parts.join(sep);
            if (!forms.contains(form))
                forms << form;
            const int paren = form.lastIndexOf(QStringLiteral(" ("));
            if (paren > 0 && form.endsWith(QLatin1Char(')')) && parts.size() == 1)
            {
                const QString bare = form.left(paren);
                if (!forms.contains(bare))
                    forms << bare;
            }
            parts.removeLast();
        }
    }
    QString shown = forms.isEmpty() ? full : forms.last();
    for (const QString &form : forms)
        if (fm.horizontalAdvance(form) <= room)
        {
            shown = form;
            break;
        }
    shown = fm.elidedText(shown, Qt::ElideRight, room);
    if (m_statusStage->text() != shown)
        m_statusStage->setText(shown);
    const QString fullTip = shown == full ? tip : full + QStringLiteral("\n") + tip;
    if (m_statusStage->toolTip() != fullTip)
        m_statusStage->setToolTip(fullTip);
}

void App::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    updateStageIndicator();
    if (m_statusFitTimer != nullptr)
        m_statusFitTimer->start();
}

QList<QWidget *> App::statusChipsByPriority() const
{
    // What the stage shows, what is unsaved and the mode first (they are
    // what a crew checks at a glance); then readiness and what holds the
    // rig; the counters and the notices last.
    /* A second GO just held (the double-GO guard): the Next chip says so,
       and for its seconds it is as important as the mode -- it must not be
       the chip squeezed out to make room. */
    const bool goHeld = m_statusStandby != nullptr && m_statusStandby->property("goHeld").toBool();
    /* Busking over a running cue is who has the lights: its chip is read at a
       glance beside the mode, not squeezed to an icon at 1024 px. */
    const bool busking = m_statusOverridesChip != nullptr && m_statusOverridesChip->isVisibleTo(statusBar())
                         && m_overridesChipVariants.count() > 1;
    const QList<QWidget *> order = {
        m_statusStage, m_statusDirtyLabel,
        busking ? m_statusOverridesChip : nullptr,
        goHeld ? m_statusStandby : nullptr,
        m_statusPadRoleLabel, m_statusFollowLabel, m_statusModeLabel, m_statusHazardLabel, m_statusLevelLabel,
        m_statusShowOnlyLabel, busking ? nullptr : m_statusOverridesChip, m_statusSimpleDeskChip, m_statusTestChip,
        m_statusProgrammerLabel, m_statusGrandMasterBox, m_statusMastersHeldLabel, m_statusReviewLabel, m_venueChip,
        m_statusSelectionLabel, m_statusPadModeLabel,
        goHeld ? nullptr : m_statusStandby, m_statusTeachingLabel, m_statusSpeedMasters, m_statusRigNetLabel, m_statusUpdateLabel,
        m_statusShowTreeNotice, m_statusTimecodeLabel, m_statusLoadLabel,
        m_statusPowerLabel, m_statusDangleLabel, m_statusTimelineLabel,
        // Only boards that are not here and not missed: the first to give way.
        m_statusSurfaceChips != nullptr && m_statusSurfaceChips->isQuiet() ? m_statusSurfaceChips : nullptr
    };
    QList<QWidget *> out;
    for (QWidget *w : order)
        if (w != nullptr)
            out << w;
    return out;
}

void App::fitStatusBar()
{
    QStatusBar *sb = statusBar();
    if (sb == nullptr || !sb->isVisible())
        return;
    const QList<QWidget *> chips = statusChipsByPriority();
    const int gap = 6;                  // QStatusBar's spacing between items
    /* The window's width, not the bar's: a bar held wider than the window by
       its chips' minimums (a window made narrower, a tab detached) is never
       resized down to it, so measured by itself every chip still "fit" and
       nothing was squeezed -- the footer stuck at 1073 px in a 900 px
       window (viewlayout, CI 2026-11-27). */
    int room = qMin(sb->width(), width()) - 2 * gap;
    const FooterBar *bar = qobject_cast<const FooterBar *>(sb);
    const QList<QWidget *> permanent = bar != nullptr ? bar->permanentChips() : QList<QWidget *>();
    // What is not on the list (the Run controls, the spacers, the size grip)
    // keeps its place.
    for (QWidget *w : sb->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
    {
        // A chip's icon is counted with its chip, below.
        const FooterBadge *own = qobject_cast<FooterBadge *>(w);
        if (own != nullptr && chips.contains(own->chip()))
            continue;
        if (bar != nullptr && bar->isWords(w))
            continue;                   // below: it lies over the bar
        if (!chips.contains(w) && w->isVisibleTo(sb))
            room -= qMax(w->sizeHint().width(), w->minimumWidth()) + gap;
    }
    // A chip put away in View ▸ Footer that is not in the squeeze list.
    for (const QString &id : std::as_const(m_footerHidden))
    {
        QWidget *w = footerChip(id);
        if (w == nullptr || chips.contains(w))
            continue;
        const bool squeezed = w->property("statusSqueezed").toBool();
        if (!squeezed)
        {
            w->setProperty("statusMinWidth", w->minimumWidth());
            w->setProperty("statusMaxWidth", w->maximumWidth());
            w->setProperty("statusSqueezed", true);
            w->setMinimumWidth(0);
            w->setMaximumWidth(0);
        }
    }
    for (QWidget *w : sb->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
        if (w->property("statusSqueezed").toBool() && !chips.contains(w) && !w->property("footerBadge").toBool()
            && !m_footerHidden.contains(w->property("footerId").toString()))
        {
            // Put back (shown again in View ▸ Footer).
            w->setProperty("statusSqueezed", false);
            w->setMinimumWidth(w->property("statusMinWidth").toInt());
            w->setMaximumWidth(w->property("statusMaxWidth").toInt());
        }
    /* A squeezed chip is 0 wide but still an item of the bar's layout, with
       the spacing beside it: every shown chip's gap first, then the widths.
       Counted as each chip was decided, the gaps of the squeezed ones after
       the last that fitted took room it had been given -- the readiness chip
       was laid out 6 px short of its text at 1024 with the Follow chip on
       (gate 043j, Linux fonts). */
    for (QWidget *w : chips)
        if (w->isVisibleTo(sb))
        {
            room -= gap;
            // Its icon is an item of its own, with its own gap.
            if (m_footerBadgeOf.contains(w) && !m_footerHidden.contains(w->property("footerId").toString()))
                room -= gap;
        }
    /* What the footer says gets its words, up to two fifths of the bar, once
       the first chip has its own: what lights the stage is read at any time
       (at 1024 px a long message left the "Stage:" chip its icon alone, for
       as long as it stood). It lies over the left-hand chips, so their room
       is the message's too. */
    int words = bar != nullptr ? qMin(bar->wordsWidth(), qMin(sb->width(), width()) * 2 / 5) : 0;
    int underWords = 0;                 // taken out of room, still free for a left-hand chip
    // A size hint does not move with the maximum width, so a squeezed chip
    // is measured as it would be drawn: this is the same answer every time
    // the sizes have not changed, and then nothing is touched.
    for (QWidget *w : chips)
    {
        if (!w->isVisibleTo(sb))
            continue;
        if (w != chips.first() && words > 0)
        {
            underWords = qBound(0, room, words);
            room -= underWords;
            words = 0;
        }
        const int under = permanent.contains(w) ? 0 : underWords;
        auto take = [&](int px) {
            const int shared = qMin(px, under);
            underWords -= shared;
            room -= px - shared;
        };
        // The minimum width too, and a squeezed chip's own (kept aside while
        // it is 0): measured at 0, a chip of a fixed or reserved width came
        // back, did not fit at its real width, was squeezed again -- and the
        // footer flickered between the two.
        const bool squeezed = w->property("statusSqueezed").toBool();
        const int minW = squeezed ? w->property("statusMinWidth").toInt() : w->minimumWidth();
        int want = qMax(qMax(w->sizeHint().width(), w->minimumSizeHint().width()), minW);
        FooterBadge *badge = m_footerBadgeOf.value(w, nullptr);
        const bool userHidden = m_footerHidden.contains(w->property("footerId").toString());
        const int iconW = badge != nullptr && !userHidden ? badge->iconWidth() : 0;
        const int roomForText = room + under - iconW;
        if (w == m_statusFollowLabel && !m_followChipVariants.isEmpty())
        {
            /* The follow chip shortens before it goes: the longest of its
               lines that fits (updateFollowChip()); the whole line is in
               its tooltip. */
            int at = m_followChipVariants.size() - 1;
            for (int i = 0; i < m_followChipVariants.size(); ++i)
                if (qMax(followChipWidth(m_followChipVariants.at(i)), minW) <= roomForText)
                {
                    at = i;
                    break;
                }
            want = qMax(followChipWidth(m_followChipVariants.at(at)), minW);
            if (m_statusFollowLabel->property("followVariant").toInt() != at)
            {
                m_statusFollowLabel->setProperty("followVariant", at);
                m_statusFollowLabel->setText(m_followChipVariants.at(at));
            }
        }
        if (w == m_statusHazardLabel && m_hazardChipVariants.size() > 1)
        {
            /* The hazards chip shortens before it goes (board Q402 review):
               a call's state word is never dropped from the footer. */
            int at = m_hazardChipVariants.size() - 1;
            for (int i = 0; i < m_hazardChipVariants.size(); ++i)
                if (qMax(hazardChipWidth(m_hazardChipVariants.at(i)), minW) <= roomForText)
                {
                    at = i;
                    break;
                }
            want = qMax(hazardChipWidth(m_hazardChipVariants.at(at)), minW);
            setChipText(m_statusHazardLabel, m_hazardChipVariants.at(at));
        }
        if (w == m_statusOverridesChip && m_overridesChipVariants.size() > 1)
        {
            /* Busking shortens before it goes: "Busking · Park or Clear" is
               still readable at 1024 px; the whole line is in the tooltip. */
            int at = m_overridesChipVariants.size() - 1;
            for (int i = 0; i < m_overridesChipVariants.size(); ++i)
                if (qMax(overridesChipWidth(m_overridesChipVariants.at(i)), minW) <= roomForText)
                {
                    at = i;
                    break;
                }
            want = qMax(overridesChipWidth(m_overridesChipVariants.at(at)), minW);
            if (m_statusOverridesChip->text() != m_overridesChipVariants.at(at))
                m_statusOverridesChip->setText(m_overridesChipVariants.at(at));
        }
        const bool fits = !userHidden && want <= roomForText;
        if (fits)
            take(want + iconW);
        /* Squeezed for room, the chip shrinks to its icon before it goes:
           the icon names what it was, the full line is in the tooltip. */
        const bool iconOnly = !fits && !userHidden && badge != nullptr && iconW <= room + under;
        if (iconOnly)
            take(iconW);
        if (badge != nullptr)
        {
            const bool dropped = !fits && !iconOnly;
            if (badge->property("footerDropped").toBool() != dropped)
            {
                badge->setProperty("footerDropped", dropped);
                syncFooterBadge(badge);
            }
        }
        if (fits && squeezed)
        {
            // Back as it was (a chip of a fixed width has both ends set).
            w->setProperty("statusSqueezed", false);
            w->setMinimumWidth(w->property("statusMinWidth").toInt());
            w->setMaximumWidth(w->property("statusMaxWidth").toInt());
        }
        else if (!fits && !squeezed)
        {
            w->setProperty("statusMinWidth", w->minimumWidth());
            w->setProperty("statusMaxWidth", w->maximumWidth());
            w->setProperty("statusSqueezed", true);
            w->setMinimumWidth(0);
            w->setMaximumWidth(0);
        }
    }
    /* The Grand Master is a safety control: it never gives way to the Pad
       chip's hit line, which the Run tab shows in full anyway. */
    if (!m_padChipShort && m_statusGrandMasterBox != nullptr && m_statusGrandMasterBox->isVisibleTo(sb)
        && m_statusGrandMasterBox->property("statusSqueezed").toBool()
        && m_statusPadRoleLabel != nullptr && m_statusPadRoleLabel->isVisibleTo(sb)
        && m_doc != nullptr && m_doc->programmer() != nullptr
        && !m_doc->programmer()->padRun()->armedHitText().isEmpty())
    {
        m_padChipShort = true;
        m_padChipTooLong = m_doc->programmer()->padRun()->armedHitText(true).size();
        updatePadRoleChip();
    }
}

void App::slotFooterGrandMasterMoved(int value)
{
    if (m_doc == NULL)
        return;
    // Avoid a redundant write/feedback-loop tick when this only just moved
    // in response to slotFooterGrandMasterValueChanged() below.
    if (m_doc->inputOutputMap()->grandMasterValue() == uchar(value))
        return;
    m_doc->inputOutputMap()->setGrandMasterValue(uchar(value));
}

void App::slotFooterGrandMasterValueChanged(uchar value)
{
    if (m_statusGrandMasterSlider != NULL)
    {
        m_statusGrandMasterSlider->blockSignals(true);
        m_statusGrandMasterSlider->setValue(value);
        m_statusGrandMasterSlider->blockSignals(false);
    }
    if (m_statusGrandMasterValueLabel != NULL)
        m_statusGrandMasterValueLabel->setText(
            QString("%1%").arg(qRound(double(value) * 100.0 / 255.0)));
    updateMastersHeldChip();
}

void App::slotControlPanic()
{
    /* The one ALL OFF path, as the desk's stop, the pad, the phone and
       Companion take: every function stopped, Show-only channels cut and
       every fixture put at rest (a fogger, a gobo or a WLED effect kept the
       last value sent to it after its scene had stopped, UX-70). */
    if (m_doc != nullptr && m_doc->showControl() != nullptr)
        m_doc->showControl()->allOff(ShowControl::RouteKey);
}

void App::slotFadeAndStopAll()
{
    QAction *action = (QAction *)sender();
    int timeout = action->data().toInt();

    FixtureRest::stopAll(m_doc, timeout);
}

void App::slotDumpDmxIntoFunction()
{
    DmxDumpFactory ddf(m_doc, m_dumpProperties, this);
    if (ddf.exec() != QDialog::Accepted)
        return;
}

void App::slotFunctionLiveEdit()
{
    FunctionSelection fs(this, m_doc);
    fs.setMultiSelection(false);
    fs.setFilter(Function::SceneType | Function::ChaserType | Function::SequenceType | Function::EFXType | Function::RGBMatrixType);
    fs.disableFilters(Function::ShowType | Function::ScriptType | Function::CollectionType | Function::AudioType);

    if (fs.exec() == QDialog::Accepted)
    {
        if (fs.selection().count() > 0)
        {
            FunctionLiveEditDialog fle(m_doc, fs.selection().first(), this);
            fle.exec();
        }
    }
}

void App::slotLiveEditVirtualConsole()
{
    VirtualConsole::instance()->toggleLiveEdit();
}

void App::slotCaptureUndoPerformed(const QString &summary)
{
    setStatusMessage(summary);
}

void App::slotCaptureAutoStored(const QString &summary)
{
    setStatusMessage(summary);
    slotCapturePendingChanged();
}

void App::slotCaptureLiveEdits(bool checked)
{
    CaptureManager *cm = m_doc->captureManager();
    if (cm == NULL)
        return;

    if (checked)
    {
        cm->setCapturing(true);

        if (m_captureCoalesceTimer == nullptr)
        {
            m_captureCoalesceTimer = new QTimer(this);
            m_captureCoalesceTimer->setSingleShot(true);
            connect(m_captureCoalesceTimer, &QTimer::timeout,
                    this, &App::slotCapturePendingChanged);
        }
        if (m_captureCountConnection)
            disconnect(m_captureCountConnection);
        // overrideRecorded fires ~50 Hz (queued from the DMX thread) while a
        // control moves; coalesce the burst so buildPlan() runs at most ~10 Hz.
        m_captureCountConnection = connect(cm, &CaptureManager::overrideRecorded,
                                           this, [this](quint32, quint32, uchar) {
            if (!m_captureCoalesceTimer->isActive())
                m_captureCoalesceTimer->start(100);
        });
        connect(cm, &CaptureManager::undoStackChanged,
                this, &App::slotCaptureUndoStackChanged, Qt::UniqueConnection);
        connect(cm, &CaptureManager::changesApplied,
                this, &App::slotCapturePendingChanged, Qt::UniqueConnection);
        // Member slots: Qt::UniqueConnection takes no lambda (a Debug Qt
        // asserts on it; a Release one connected again on every toggle).
        connect(cm, &CaptureManager::undoPerformed,
                this, &App::slotCaptureUndoPerformed, Qt::UniqueConnection);
        connect(cm, &CaptureManager::autoStored,
                this, &App::slotCaptureAutoStored, Qt::UniqueConnection);

        m_captureStoreAction->setVisible(true);
        m_captureUndoAction->setVisible(true);
        slotCapturePendingChanged();
        slotCaptureUndoStackChanged();
        setStatusMessage(tr("Capturing live edits — move VC sliders / XY pads to record"));
    }
    else
    {
        if (m_captureCountConnection)
        {
            disconnect(m_captureCountConnection);
            m_captureCountConnection = QMetaObject::Connection();
        }
        if (m_captureCoalesceTimer != nullptr)
            m_captureCoalesceTimer->stop();
        // Capture stopped: if anything was recorded, present the diff
        // dialog so the user can apply or save-as-new. The dialog itself
        // is responsible for clearing overrides on apply/cancel.
        if (cm->overrideCount() > 0)
        {
            LiveCaptureDialog dlg(m_doc, this);
            dlg.exec();
        }
        cm->setCapturing(false);
        m_captureStoreAction->setVisible(false);
        m_captureStoreAction->setEnabled(false);
        m_captureStoreAction->setText(tr("Store"));
        m_captureUndoAction->setVisible(false);
        m_captureUndoAction->setEnabled(false);
        clearStatusMessage();
    }
}

void App::slotCaptureStore()
{
    CaptureManager *cm = m_doc->captureManager();
    if (cm == NULL || cm->overrideCount() == 0)
        return;
    LiveCaptureDialog dlg(m_doc, this);
    dlg.exec();
    slotCapturePendingChanged();
}

void App::slotCaptureUndo()
{
    CaptureManager *cm = m_doc->captureManager();
    if (cm == NULL || !cm->canUndo())
        return;
    cm->undoLast();
    slotCapturePendingChanged();
}

void App::slotCapturePendingChanged()
{
    CaptureManager *cm = m_doc->captureManager();
    if (cm == NULL)
        return;
    int channels = cm->overrideCount();
    int scenes = cm->impactedSceneCount();
    if (channels > 0)
    {
        m_captureStoreAction->setEnabled(true);
        m_captureStoreAction->setText(tr("Store (%1 scene%2, %3 ch)")
                                      .arg(scenes)
                                      .arg(scenes == 1 ? QString() : tr("s"))
                                      .arg(channels));
        setStatusMessage(tr("Capturing live edits — %1 recorded across %2")
                         .arg(tr("%n channel(s)", "", channels), tr("%n scene(s)", "", scenes)));
    }
    else
    {
        m_captureStoreAction->setEnabled(false);
        m_captureStoreAction->setText(tr("Store"));
        if (cm->isCapturing())
            setStatusMessage(tr("Capturing live edits — move VC sliders / XY pads to record"));
    }
}

void App::slotCaptureUndoStackChanged()
{
    CaptureManager *cm = m_doc->captureManager();
    if (cm == NULL)
        return;
    bool can = cm->canUndo();
    m_captureUndoAction->setEnabled(can);
    if (can)
    {
        m_captureUndoAction->setText(tr("Undo: %1").arg(cm->lastUndoLabel()));
        m_captureUndoAction->setToolTip(tr("Revert the most recent %1").arg(cm->lastUndoLabel()));
    }
    else
    {
        m_captureUndoAction->setText(tr("Undo Last Store"));
        m_captureUndoAction->setToolTip(tr("Revert the most recent capture commit"));
    }
}

void App::showEffects()
{
    // Build hidden (the qlcconsole view): the Library's effect palettes, in
    // the Show Tree -- never a switch to Everything.
    if (!buildInView() && tabInView(tr("Show Tree")) && ShowTreeView::instance() != nullptr)
    {
        showContext(tr("Show Tree"));
        ShowTreeView::instance()->showLibraryEffects();
        return;
    }
    showContext(tr("Build"));
    if (ProgrammingManager *pm = ProgrammingManager::instance())
        pm->setSection(ProgrammingManager::EffectsSection);
}

QStringList App::activeOverrides() const
{
    QStringList out;
    if (m_doc == nullptr)
        return out;
    if (ProgrammerController *pc = m_doc->programmer())
    {
        if (pc->hasParkedFixtures())
            out << tr("Park (%1)").arg(pc->parkedFixtures().count());
        if (pc->isHighlightActive())
            out << tr("Highlight");
    }
    if (m_doc->lastLook() != nullptr && m_doc->lastLook()->isActive())
        out << tr("Hold at end");
    if (FocusModePanel::instance() != nullptr)
        out << (m_doc->programmer() != nullptr && m_doc->programmer()->focusSession()->isRunningCalls()
                ? tr("Venue focus") : tr("Quick focus"));
    if (m_doc->inputOutputMap() != nullptr && m_doc->inputOutputMap()->outputInhibited())
        out << tr("Blind");
    const QString busk = buskOverCueText();
    if (!busk.isEmpty())
        out << busk;
    return out;
}

QString App::buskOverCueText(quint32 *listId) const
{
    ShowTreeController *st = m_doc != nullptr ? m_doc->showTree() : nullptr;
    ShowTreeController::BuskFight fight;
    if (st == nullptr || !st->buskOverRunningCue(&fight))
        return QString();
    if (listId != nullptr)
        *listId = fight.listId;
    const ShowTree::CueList *list = st->cueList(fight.listId);
    if (list == nullptr)
        return QString();
    return tr("Busking over cue %1").arg(st->cueLabel(*list, list->indexOf(fight.cueId)));
}

bool App::parkBuskedList()
{
    quint32 list = 0xFFFFFFFF;
    if (buskOverCueText(&list).isEmpty() || m_doc == nullptr || m_doc->showTree() == nullptr)
        return false;
    return m_doc->showTree()->parkList(list);
}

void App::clearOverrides()
{
    if (m_doc == nullptr)
        return;
    if (FocusModePanel *focus = FocusModePanel::instance())
        if (!focus->requestExit())
            return;   // Cancel: leave everything as it is
    if (ProgrammerController *pc = m_doc->programmer())
    {
        pc->unparkAllFixtures();
        pc->setHighlightActive(false);
    }
    if (m_doc->lastLook() != nullptr)
        m_doc->lastLook()->clear();
    if (m_doc->inputOutputMap() != nullptr && m_doc->inputOutputMap()->outputInhibited())
        slotControlBlind(false);
    // The Blind VIEW (Operate) isn't an override of the stage: it stays.
    if (m_controlBlindAction != nullptr && m_doc->mode() == Doc::Design)
        m_controlBlindAction->setChecked(false);
}

void App::showFunctions()
{
    // The stock QLC+ Function Manager: a tab in Classic QLC+ and Everything;
    // from the qlcconsole view this switches view, as any hidden tab does.
    showContext(tr("Functions"));
}

void App::setFunctionsWindowShown(bool shown)
{
    m_functionsWindowShown = shown;
    applyWorkspaceTabs();
}

/*****************************************************************************
 * Workspace views (View ▸ Workspace)
 *****************************************************************************/

QStringList App::workspaceViewTabs(WorkspaceView view)
{
    switch (view)
    {
    case ClassicView:
        // Stock QLC+ 4.x, in its order (Connections reads "Inputs/Outputs").
        return { tr("Fixtures"), tr("Functions"), tr("Shows"), tr("Virtual Console"),
                 tr("Simple Desk"), tr("Connections") };
    case ConsoleView:
        // Seven tabs, in show order (Q79, Q262): no Functions (Q32); Shows
        // reads Timeline (tabDisplayLabel()). Simple Desk opens on demand
        // as a tab you can close (Window menu). The Lighting Studio stays (Branson, after Q79).
        // No Build (Q228): its programmer strip is the Show Tree's too, the
        // Library has the palettes, and scenes and collections are built in
        // Classic / Everything; it runs on, hidden, lending the Show Tree its
        // Workbench.
        return { tr("Connections"), tr("Fixtures"), tr("Lighting Studio"),
                 tr("Show Tree"), tr("Shows"), tr("Virtual Console"), tr("Run") };
    case EverythingView:
    default:
        return { tr("Connections"), tr("Fixtures"), tr("Lighting Studio"), tr("Functions"),
                 tr("Build"), tr("Show Tree"), tr("Shows"), tr("Virtual Console"),
                 tr("Simple Desk"), tr("Run") };
    }
}

QString App::workspaceViewKey(WorkspaceView view)
{
    switch (view)
    {
    case ClassicView:    return QStringLiteral("classic");
    case EverythingView: return QStringLiteral("everything");
    case ConsoleView:
    default:             return QStringLiteral("qlcconsole");
    }
}

App::WorkspaceView App::workspaceViewFromKey(const QString &key, bool *ok)
{
    const QString k = key.trimmed().toLower();
    if (ok != nullptr)
        *ok = true;
    if (k == QLatin1String("classic"))
        return ClassicView;
    if (k == QLatin1String("everything"))
        return EverythingView;
    if (k == QLatin1String("qlcconsole"))
        return ConsoleView;
    if (ok != nullptr)
        *ok = false;
    return ConsoleView;
}

QStringList App::tabsShown() const
{
    QStringList shown;
    for (int i = 0; i < m_tab->count(); ++i)
        if (m_tab->isTabVisible(i))
            shown << tabDisplayLabel(m_tab->tabBar()->tabData(i).toString());
    return shown;
}

QString App::workspaceViewName(WorkspaceView view)
{
    switch (view)
    {
    case ClassicView:    return tr("Classic QLC+");
    case EverythingView: return tr("Everything");
    case ConsoleView:
    default:             return tr("qlcconsole");
    }
}

QKeySequence App::stopAllShortcut(bool mac)
{
    /* CTRL is ⌘ on a Mac (Qt's mapping): ⌘⇧Esc, as it always was. Ctrl+
       Shift+Esc opens the Task Manager on Windows (the system takes it
       first: Stop All would never run) and a system monitor on some Linux
       desktops; Ctrl+Shift+Backspace is taken by neither, and a text field
       does not keep it. */
    return mac ? QKeySequence(QStringLiteral("CTRL+SHIFT+ESC"))
               : QKeySequence(QStringLiteral("CTRL+SHIFT+Backspace"));
}

QKeySequence App::stopAllShortcut()
{
#if defined(Q_OS_MACOS)
    return stopAllShortcut(true);
#else
    return stopAllShortcut(false);
#endif
}

QString App::newShowsClassicSettingKey()
{
    return QStringLiteral("workspace/newShowsClassic");
}

bool App::newShowsClassic()
{
    return QSettings().value(newShowsClassicSettingKey(), false).toBool();
}

QString App::reopenLastShowSettingKey()
{
    return QStringLiteral("workspace/reopenLastShow");
}

bool App::reopenLastShow()
{
    return QSettings().value(reopenLastShowSettingKey(), false).toBool();
}

void App::setReopenLastShow(bool on)
{
    QSettings().setValue(reopenLastShowSettingKey(), on);
}

QString App::showToOpenAtStart(const QString &cliFile, const QSettings &settings,
                               bool shiftHeld, QString *notFound)
{
    if (notFound != nullptr)
        notFound->clear();
    if (cliFile.isEmpty() == false)
        return cliFile;
    if (shiftHeld || settings.value(reopenLastShowSettingKey(), false).toBool() == false)
        return QString();
    const QString last = settings.value(QString("%1%2").arg(SETTINGS_RECENTFILE).arg(0)).toString();
    if (last.isEmpty())
        return QString();
    if (QFileInfo::exists(last) == false)
    {
        if (notFound != nullptr)
            *notFound = last;
        return QString();
    }
    return last;
}

void App::openShowAtStart(const QString &workspaceFile)
{
    if (workspaceFile.isEmpty())
        return;

    /* An unnamed show was recovered and is open, unsaved: loaded over it, the
       two were one show, and Save wrote that over this file. */
    if (m_recoveredUnnamed)
    {
        const QString said = tr("Your recovered show is open and has no name yet, so %1 was not opened. "
                                "Save the recovered one under a name first.")
                                 .arg(QFileInfo(workspaceFile).fileName());
        qDebug() << "[Autosave]" << said;
        QTimer::singleShot(0, this, [this, said]() {
            showViewNotice(said, tr("Save As…"), [this]() { slotFileSaveAs(); });
        });
        return;
    }

    /* A folder (-o ~/Shows, or a last show that is a folder now) or a file
       that is gone: said in the bar, nothing read and nothing written. */
    const QString refusal = showPathRefusal(workspaceFile);
    if (!refusal.isEmpty())
    {
        qWarning() << Q_FUNC_INFO << refusal;
        const QString folder = showPathOpenFolder(workspaceFile);
        QTimer::singleShot(0, this, [this, refusal, folder]() {
            if (folder.isEmpty())
                showViewNotice(refusal, QString(), nullptr);
            else
                showViewNotice(refusal, tr("Open…"), [this, folder]() { openShowIn(folder); });
        });
        return;
    }

    /* Its recovery copies offered first, inline (Cancel: start empty). */
    QString recover;
    if (askAboutAutosave(workspaceFile, &recover) != CancelOpen
        && loadShowFile(workspaceFile, recover) == QFile::NoError)
        updateFileOpenMenu(m_openedSave.isEmpty() ? workspaceFile : fileName());
    // A show for a newer release, refused at startup: said, not silent (N1).
    if (!m_loadRefusal.isEmpty())
    {
        const QString why = m_loadRefusal;
        m_loadRefusal.clear();
        QTimer::singleShot(0, this, [this, why]() { showViewNotice(why, QString(), nullptr); });
    }
}

QString App::showPathRefusal(const QString &path)
{
    if (path.isEmpty())
        return QString();
    const QFileInfo info(path);
    QString name = QFileInfo(QDir::cleanPath(path)).fileName();
    if (name.isEmpty())
        name = QDir::toNativeSeparators(path);        // the root of a disk
    if (info.isDir())
        return tr("“%1” is a folder, not a show. Choose a show file (%2 or %3) inside it.")
                .arg(name, KExtWorkspaceConsole, KExtWorkspace);
    if (info.exists() == false)
        return tr("“%1” is not there any more: it was moved, renamed or deleted.").arg(name);
    return QString();
}

QString App::showPathOpenFolder(const QString &path)
{
    if (path.isEmpty())
        return QString();
    const QFileInfo info(path);
    if (info.isDir())
        return info.absoluteFilePath();
    if (info.exists() == false && info.absoluteDir().exists())
        return info.absolutePath();
    return QString();
}

bool App::refuseShowPath(const QString &path)
{
    /* Before anything is asked, cleared or read: the show on the desk stays. */
    const QString why = showPathRefusal(path);
    if (why.isEmpty())
        return false;
    qWarning() << Q_FUNC_INFO << why;
    if (m_noGui)
        return true;

    const QString folder = showPathOpenFolder(path);
    QMessageBox box(QMessageBox::Warning, tr("Open Show"), why, QMessageBox::NoButton, this);
    box.setObjectName(QStringLiteral("NotAShow"));
    QPushButton *open = nullptr;
    if (!folder.isEmpty())
    {
        open = box.addButton(tr("Open…"), QMessageBox::AcceptRole);
        open->setObjectName(QStringLiteral("OpenInFolder"));
    }
    QPushButton *close = box.addButton(QMessageBox::Close);
    close->setObjectName(QStringLiteral("Close"));
    box.setDefaultButton(open != nullptr ? open : close);
    box.exec();
    if (open != nullptr && box.clickedButton() == open)
        openShowIn(folder);
    return true;
}

void App::openShowIn(const QString &folder)
{
    m_openStartsIn = folder;
    slotFileOpen();
}

void App::setNewShowsClassic(bool on)
{
    QSettings().setValue(newShowsClassicSettingKey(), on);
}

App::WorkspaceView App::newShowView()
{
    return newShowsClassic() ? ClassicView : ConsoleView;
}

App::WorkspaceView App::defaultViewForLoadedShow() const
{
    /* A show with a Show Tree was made here: qlcconsole. One without, saved
       by QLC+ (or anything but qlcconsole): it opens the way QLC+ showed it. */
    const ShowTreeController *tree = m_doc != NULL ? m_doc->showTree() : nullptr;
    if (tree != nullptr && !tree->productions().isEmpty())
        return ConsoleView;
    if (m_loadedCreator == QLatin1String(APPNAME))
        return ConsoleView;
    return ClassicView;
}

QString App::tabDisplayLabel(const QString &label) const
{
    if (m_workspaceView == ClassicView && label == tr("Connections"))
        return tr("Inputs/Outputs");
    // QLC+'s Shows is the Timeline here (Q262); Classic keeps QLC+'s word.
    if (m_workspaceView != ClassicView && label == tr("Shows"))
        return tr("Timeline");
    return label;
}

QString App::tabAside(const QString &label) const
{
    /* Board Q266: the Show Tree keeps its name (every alternative collides
       with a QLC+ object this fork keeps first-class), and pays the
       findability cost in words instead: the tab's tooltip, its Window
       entry and its help title all say what is in it. */
    if (label == tr("Show Tree"))
        return tr("cue lists, cues and hits");
    return QString();
}

QString App::tabToolTipText(const QString &label) const
{
    const QString shown = tabDisplayLabel(label);
    const QString aside = tabAside(label);
    return aside.isEmpty() ? shown : tr("%1: your %2").arg(shown, aside);
}

QStringList App::effectiveViewTabs() const
{
    const QStringList all = workspaceViewTabs(EverythingView);
    const QString functions = tr("Functions");
    QStringList order;
    if (m_workspaceView != ClassicView && !m_customTabs.isEmpty())
    {
        // View ▸ Workspace ▸ Custom… (Q262): the show's own set, in its own order.
        order = m_customTabs;
    }
    else
    {
        order = workspaceViewTabs(m_workspaceView);
        if (m_functionsWindowShown && !order.contains(functions))
        {
            // At its place among everything (after Lighting Studio).
            const int at = all.indexOf(functions);
            int i = 0;
            while (i < order.size() && all.indexOf(order.at(i)) < at)
                ++i;
            order.insert(i, functions);
        }
        else if (!m_functionsWindowShown)
            order.removeAll(functions);
    }
    // Opened on demand (Simple Desk): at its place among everything.
    foreach (const QString &open, m_openTabs)
    {
        if (order.contains(open))
            continue;
        const int at = all.indexOf(open);
        int i = 0;
        while (i < order.size() && all.indexOf(order.at(i)) < at)
            ++i;
        order.insert(i, open);
    }
    // The level's (Q249): a tab it hides is named in the Window menu.
    foreach (const QString &hidden, levelHiddenTabs())
        order.removeAll(hidden);
    return order;
}

QStringList App::levelHiddenTabs() const
{
    QStringList out;
    const QStringList all = workspaceViewTabs(EverythingView), keys = tabKeys();
    for (const LevelRegistry::Row &r : LevelRegistry::rows())
        if (r.treatment == ShowLevel::Tab && !ShowLevel::shown(r.key) && keys.contains(r.tab))
            out << all.at(keys.indexOf(r.tab));
    return out;
}

QStringList App::tabKeys()
{
    // In Everything's order; the key is what a show file stores.
    return { QStringLiteral("Connections"), QStringLiteral("Fixtures"),
             QStringLiteral("Lighting Studio"), QStringLiteral("Functions"),
             QStringLiteral("Build"), QStringLiteral("Show Tree"), QStringLiteral("Shows"),
             QStringLiteral("Virtual Console"), QStringLiteral("Simple Desk"),
             QStringLiteral("Run") };
}

bool App::tabIsRequired(const QString &label)
{
    return label == tr("Run") || label == tr("Connections");
}

QStringList App::customTabs() const
{
    return m_customTabs;
}

void App::setCustomTabs(const QStringList &tabs, bool markModified)
{
    const QStringList all = workspaceViewTabs(EverythingView);
    QStringList set;
    // Everything's order is the only one the stock tabs were ever in; the
    // chosen order is kept, the unknown dropped, Run and Connections forced.
    foreach (const QString &t, tabs)
        if (all.contains(t) && !set.contains(t))
            set << t;
    // Connections leads and Run ends: where a dead output is found, and the pad's status.
    set.removeAll(tr("Connections"));
    set.removeAll(tr("Run"));
    set.prepend(tr("Connections"));
    set.append(tr("Run"));
    if (tabs.isEmpty() || set == workspaceViewTabs(m_workspaceView))
        set.clear();                    // the view's own: nothing to keep
    if (set == m_customTabs)
        return;
    m_customTabs = set;
    m_openTabs.clear();
    m_functionsWindowShown = (m_workspaceView != ClassicView && !m_customTabs.isEmpty()
                                  ? m_customTabs : workspaceViewTabs(m_workspaceView)).contains(tr("Functions"));
    applyWorkspaceTabs();
    if (markModified && m_doc != NULL)
        m_doc->setModified();
}

void App::closeOpenedTab(int index)
{
    if (m_tab == NULL || index < 0 || index >= m_tab->count())
        return;
    const QString label = m_tab->tabBar()->tabData(index).toString();
    if (!m_openTabs.contains(label))
        return;
    m_openTabs.removeAll(label);
    applyWorkspaceTabs();
}

bool App::setFeaturesOff(const QSet<int> &off, QWidget *parent)
{
    ShowFeatures *sf = ShowFeatures::instance();
    if (off == sf->offSet())
        return true;
    VenueCorrections *venues = m_doc != NULL && m_doc->programmer() != NULL
                                   ? m_doc->programmer()->venueCorrections() : nullptr;
    /* Venues turned off with one applied: its corrections are on the rig,
       so say so and ask, never leave the chip standing without a word. */
    if (off.contains(ShowFeatures::Venues) && sf->on(ShowFeatures::Venues)
        && venues != nullptr && venues->isActive())
    {
        QMessageBox ask(parent);
        ask.setObjectName(QStringLiteral("venueOffPrompt"));
        ask.setProperty("helpTopic", QStringLiteral("venues.md"));
        ask.setIcon(QMessageBox::Question);
        ask.setWindowTitle(tr("Turn Venues Off"));
        ask.setText(tr("%1 is applied to the rig.").arg(venues->activeVenue()));
        ask.setInformativeText(tr("Turning Venues off: clear the venue so its corrections leave "
                                  "the rig, or keep it applied (it stays in the footer so it is "
                                  "never live unseen)."));
        QPushButton *clear = ask.addButton(tr("Clear the Venue and Turn Off"), QMessageBox::AcceptRole);
        clear->setObjectName(QStringLiteral("venueOffClear"));
        QPushButton *keep = ask.addButton(tr("Keep It Applied"), QMessageBox::ActionRole);
        keep->setObjectName(QStringLiteral("venueOffKeep"));
        QPushButton *cancel = ask.addButton(QMessageBox::Cancel);
        ask.setDefaultButton(keep);
        ask.setEscapeButton(cancel);
        ask.exec();
        if (ask.clickedButton() == clear)
            venues->setActiveVenue(QString());
        else if (ask.clickedButton() != keep)
            return false;   // Cancel: nothing changes
    }
    sf->setOffSet(off);
    if (m_doc != NULL)
        m_doc->setModified();
    return true;
}

bool App::slotChooseTabs()
{
    /* Classic keeps QLC+'s own tabs (its list is greyed), but a show's
       features can always be turned back on from here (Q293). */
    const bool classic = m_workspaceView == ClassicView;
    QDialog dlg(this);
    dlg.setObjectName(QStringLiteral("chooseTabsDialog"));
    dlg.setWindowTitle(tr("Tabs & Features"));
    QVBoxLayout *col = new QVBoxLayout(&dlg);
    const QString hintText = classic
        ? tr("Classic QLC+ keeps QLC+'s own tabs: switch to the qlcconsole or Everything "
             "view (View ▸ Workspace) to choose them. The features below work in every view.")
        : tr("Click a tab to show or hide it, and drag it into order. "
             "Connections and Run are always there. Saved with the show, as Custom "
             "in View ▸ Workspace.\n"
             "Simple Desk opens from Window ▸ Simple Desk (⇧⌘D).");
    QLabel *hint = new QLabel(hintText, &dlg);
    hint->setWordWrap(true);
    col->addWidget(hint);
    QListWidget *list = new QListWidget(&dlg);
    list->setObjectName(QStringLiteral("chooseTabsList"));
    list->setEnabled(!classic);
    list->setDragDropMode(QAbstractItemView::InternalMove);
    col->addWidget(list);
    const QStringList now = effectiveViewTabs();
    QStringList rest = workspaceViewTabs(EverythingView);
    foreach (const QString &t, now)
        rest.removeAll(t);
    /* Every box works, or there is none: Connections and Run can be neither
       hidden nor moved (setCustomTabs() puts them first and last), so they are
       plain rows pinned at the ends, not a tick that does nothing. */
    auto add = [&](const QString &t, bool on) {
        QListWidgetItem *it = new QListWidgetItem(tabDisplayLabel(t), list);
        it->setData(Qt::UserRole, t);
        if (tabIsRequired(t))
        {
            it->setText(t == tr("Run") ? tr("%1 (always last)").arg(tabDisplayLabel(t))
                                       : tr("%1 (always first)").arg(tabDisplayLabel(t)));
            it->setFlags(Qt::ItemIsEnabled);
            it->setToolTip(tr("Always shown: where a dead output is found, and the pad's status"));
            return;
        }
        it->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDragEnabled
                     | Qt::ItemIsUserCheckable);
        it->setCheckState(on ? Qt::Checked : Qt::Unchecked);
    };
    add(tr("Connections"), true);
    foreach (const QString &t, now)
        if (!tabIsRequired(t))
            add(t, true);
    foreach (const QString &t, rest)
        if (!tabIsRequired(t))
            add(t, false);
    add(tr("Run"), true);
    // A click anywhere on a row toggles it, not only on its small box (a
    // click on the box already did: then leave it).
    auto clickToggles = [&dlg](QListWidget *l) {
        auto pressedState = std::make_shared<int>(-1);
        connect(l, &QListWidget::itemPressed, &dlg, [pressedState](QListWidgetItem *it) {
            *pressedState = (it->flags() & Qt::ItemIsUserCheckable) ? int(it->checkState()) : -1;
        });
        connect(l, &QListWidget::itemClicked, &dlg, [pressedState](QListWidgetItem *it) {
            if (*pressedState >= 0 && int(it->checkState()) == *pressedState)
                it->setCheckState(it->checkState() == Qt::Checked ? Qt::Unchecked : Qt::Checked);
            *pressedState = -1;
        });
    };
    clickToggles(list);
    // A row dropped above Connections or below Run: the pinned rows go back.
    auto pin = [list, this]() {
        for (int i = 0; i < list->count(); ++i)
        {
            const QString t = list->item(i)->data(Qt::UserRole).toString();
            if (t == tr("Connections") && i != 0)
                list->insertItem(0, list->takeItem(i));
            else if (t == tr("Run") && i != list->count() - 1)
                list->addItem(list->takeItem(i));
        }
    };
    connect(list->model(), &QAbstractItemModel::rowsMoved, &dlg, [list, pin]() {
        QTimer::singleShot(0, list, pin);
    });
    connect(list->model(), &QAbstractItemModel::rowsInserted, &dlg, [list, pin]() {
        QTimer::singleShot(0, list, pin);
    });
    /* Features (board Q293), for this show: one off is put away -- its chip,
       menu items and pages -- and its data kept; on again, back as it was. */
    QLabel *featuresHint = new QLabel(tr("<b>Features</b>, for this show: one turned off is put away "
                                         "(its footer chip, menu items and pages); its settings are "
                                         "kept. WLED is always on, and the follow spot's views appear "
                                         "once the show has a follow spot. The emergency stop is "
                                         "never hidden."), &dlg);
    featuresHint->setObjectName(QStringLiteral("chooseFeaturesHint"));
    featuresHint->setWordWrap(true);
    col->addWidget(featuresHint);
    QListWidget *features = new QListWidget(&dlg);
    features->setObjectName(QStringLiteral("chooseFeaturesList"));
    ShowFeatures *sf = ShowFeatures::instance();
    for (int f = 0; f < ShowFeatures::FeatureCount; ++f)
    {
        const ShowFeatures::Feature feat = ShowFeatures::Feature(f);
        QListWidgetItem *it = new QListWidgetItem(ShowFeatures::label(feat), features);
        it->setData(Qt::UserRole, f);
        it->setToolTip(ShowFeatures::description(feat));
        it->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
        it->setCheckState(sf->on(feat) ? Qt::Checked : Qt::Unchecked);
    }
    clickToggles(features);
    col->addWidget(features);
    /* A venue applied stays on the rig and in the footer whatever this
       switch says (Q293: its corrections are never live unseen), so the
       Venues row says so here, and turning it off asks (below). */
    VenueCorrections *venues = (m_doc != NULL && m_doc->programmer() != NULL)
                                   ? m_doc->programmer()->venueCorrections() : nullptr;
    if (venues != nullptr && venues->isActive())
    {
        QLabel *note = new QLabel(tr("%1 is applied to the rig. With Venues off it stays applied and "
                                     "stays in the footer, or you can clear it when you turn Venues off.")
                                      .arg(venues->activeVenue()), &dlg);
        note->setObjectName(QStringLiteral("chooseFeaturesVenueNote"));
        note->setWordWrap(true);
        col->addWidget(note);
        for (int i = 0; i < features->count(); ++i)
            if (features->item(i)->data(Qt::UserRole).toInt() == ShowFeatures::Venues)
                features->item(i)->setToolTip(note->text());
    }

    QDialogButtonBox *box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel
                                                 | QDialogButtonBox::RestoreDefaults, &dlg);
    box->setObjectName(QStringLiteral("chooseTabsButtons"));
    col->addWidget(box);
    connect(box, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(box, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    connect(box->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked, &dlg,
            [this, &dlg, classic]() {
        if (!classic)
            setCustomTabs(QStringList());
        const bool moves = ShowFeatures::instance()->offSet() != ShowFeatures::startsOff(m_doc);
        ShowFeatures::instance()->restoreDefaults(m_doc);
        if (moves && m_doc != NULL)
            m_doc->setModified();
        dlg.reject();
    });
    if (dlg.exec() != QDialog::Accepted)
        return false;
    QSet<int> off;
    for (int i = 0; i < features->count(); ++i)
        if (features->item(i)->checkState() != Qt::Checked)
            off.insert(features->item(i)->data(Qt::UserRole).toInt());
    if (!setFeaturesOff(off, this))
        return false;               // Cancel: nothing changes
    if (classic)
        return true;
    QStringList chosen;
    for (int i = 0; i < list->count(); ++i)
    {
        QListWidgetItem *it = list->item(i);
        if (!(it->flags() & Qt::ItemIsUserCheckable) || it->checkState() == Qt::Checked)
            chosen << it->data(Qt::UserRole).toString();
    }
    setCustomTabs(chosen);
    return true;
}

bool App::tabInView(const QString &label) const
{
    return effectiveViewTabs().contains(label);
}

int App::tabInsertIndex(const QString &label) const
{
    if (m_tab == NULL)
        return 0;
    const QStringList order = effectiveViewTabs();
    const int pos = order.indexOf(label);
    if (pos < 0)
        return m_tab->count();
    int idx = 0;
    for (int t = 0; t < m_tab->count(); ++t)
    {
        const int o = order.indexOf(m_tab->tabBar()->tabData(t).toString());
        if (o >= 0 && o < pos)
            ++idx;
    }
    return idx;
}

QWidget *App::contextWidget(const QString &label) const
{
    if (m_tab != NULL)
        for (int t = 0; t < m_tab->count(); ++t)
            if (m_tab->tabBar()->tabData(t).toString() == label)
                return m_tab->widget(t);
    foreach (DetachedContext *dw, findChildren<DetachedContext *>())
        if (dw->centralWidget() != NULL && dw->centralWidget()->property("tabLabel").toString() == label)
            return dw->centralWidget();
    foreach (QWidget *w, m_parkedContexts)
        if (w != NULL && w->property("tabLabel").toString() == label)
            return w;
    return nullptr;
}

void App::setWorkspaceView(WorkspaceView view, bool markModified)
{
    const bool changed = view != m_workspaceView;
    m_workspaceView = view;
    // Raw scenes and effects are offered Assign to Control… only in Classic (Q325).
    ControlLearnDialog::setClassicView(view == ClassicView);
    ItemIcons::setClassicView(view == ClassicView);        // QLC+'s own fixture group icon there
    m_openTabs.clear();
    m_functionsWindowShown = (m_workspaceView != ClassicView && !m_customTabs.isEmpty()
                                  ? m_customTabs : workspaceViewTabs(view)).contains(tr("Functions"));
    if (changed)
        hideViewNotice();
    if (m_conversionTour != nullptr && view == ClassicView)
        m_conversionTour->withdraw();       // its tabs are gone
    {
        // Levels don't apply in Classic QLC+ (Q344): applyShowLevel() below.
        const QSignalBlocker quiet(ShowLevel::instance());
        ShowLevel::instance()->setClassic(view == ClassicView);
    }
    applyShowLevel();
    // Saved with the show, but not an edit of it: no undo step.
    if (changed && markModified && m_doc != NULL)
        m_doc->setModified();
}

void App::applyWorkspaceTabs()
{
    if (m_tab == NULL)
        return;
    QWidget *front = m_tab->currentWidget();
    const QStringList order = effectiveViewTabs();
    const QList<DetachedContext *> windows = findChildren<DetachedContext *>();
    auto inWindow = [&windows](QWidget *w) {
        foreach (DetachedContext *dw, windows)
            if (dw->centralWidget() == w)
                return true;
        return false;
    };

    /* Every tab off the bar (the widgets live on), then the view's back on in
       its order. Signals held so the bar doesn't hand its tools round for
       each step. */
    const bool blocked = m_tab->blockSignals(true);
    QHash<QString, QWidget *> docked;
    while (m_tab->count() > 0)
    {
        const QString label = m_tab->tabBar()->tabData(0).toString();
        QWidget *w = m_tab->widget(0);
        w->setProperty("tabLabel", label);
        m_tab->removeTab(0);
        docked.insert(label, w);
    }

    QHash<QString, QWidget *> widgets;
    /* A tab the show's level hides does not stay open in a window of its
       own either: the Window menu names it "More Tabs at Standard…", and a
       Teaching show's Student level would mean nothing (train 053n). */
    const QStringList byLevel = levelHiddenTabs();
    QList<DetachedContext *> putAway;
    for (int k = 0; k < m_tabOriginals.size(); ++k)
    {
        const QString label = m_tabOriginals.at(k).first;
        QWidget *w = docked.value(label, nullptr);
        if (w == nullptr)
            w = contextWidget(label);
        if (w == nullptr)
            continue;
        widgets.insert(label, w);
        w->setProperty("tabLabel", label);
        w->setProperty("tabIcon", QVariant::fromValue(m_tabOriginals.at(k).second));
        const bool want = order.contains(label);
        w->setProperty("parked", !want);
        if (want)
            m_parkedContexts.removeAll(w);
        else if (!m_parkedContexts.contains(w))
            m_parkedContexts << w;
        // In a window of its own: it stays there (parked: closing it puts
        // it away rather than back on a bar that doesn't show it).
        if (!want && !inWindow(w))
        {
            w->setParent(this);
            w->hide();
        }
        else if (!want && byLevel.contains(label))
        {
            foreach (DetachedContext *dw, windows)
                if (dw->centralWidget() == w)
                    putAway << dw;
        }
    }

    foreach (const QString &label, order)
    {
        // Docked, or put away until now: on the bar. In a window: stays.
        QWidget *w = widgets.value(label, nullptr);
        if (w == nullptr || inWindow(w))
            continue;
        w->setParent(m_tab);
        const int idx = m_tab->addTab(w, w->property("tabIcon").value<QIcon>(), label);
        m_tab->tabBar()->setTabData(idx, label);
        w->setProperty("tabIndex", idx);
        // Only a tab opened on demand has a close button (Simple Desk).
        if (!m_openTabs.contains(label))
            m_tab->tabBar()->setTabButton(idx, QTabBar::RightSide, nullptr);
    }

    if (front != NULL && m_tab->indexOf(front) >= 0)
        m_tab->setCurrentWidget(front);
    m_tab->blockSignals(blocked);
    // Parked above, so closing the window puts it away (slotReattachContext).
    foreach (DetachedContext *dw, putAway)
        dw->close();
    applyTabLabelMode();
    updateWorkspaceViewActions();
    updateWindowJumps();
    slotTabChanged(m_tab->currentIndex());
    applyClassicChrome();
}

void App::applyClassicChrome()
{
    const bool classic = m_workspaceView == ClassicView;
    m_classicChrome = classic;

    // The QLC+ main toolbar: files, the Rig Overview (QLC+'s Monitor), the
    // address tool, help, dump and live edit, then Stop all, Blackout and
    // Design/Operate -- the same actions as the menus and the top bar.
    if (classic && m_classicToolbar == nullptr)
    {
        m_classicToolbar = new QToolBar(tr("QLC+ toolbar"), this);
        m_classicToolbar->setObjectName(QStringLiteral("classicToolbar"));
        m_classicToolbar->setMovable(false);
        m_classicToolbar->setFloatable(false);
        m_classicToolbar->setIconSize(QSize(20, 20));
        m_classicToolbar->setToolButtonStyle(Qt::ToolButtonIconOnly);   // as QLC+ draws it
        // Stop all, Blackout and Design/Operate are already in the top bar.
        const QList<QAction *> actions = {
            m_fileNewAction, m_fileOpenAction, m_fileSaveAction, m_fileSaveAsAction, nullptr,
            m_dmxMonitorAction, m_rigOverviewAction, m_addressToolAction, nullptr,
            m_controlFullScreenAction, m_helpIndexAction, nullptr,
            m_dumpDmxAction, m_liveEditAction, m_liveEditVirtualConsoleAction };
        for (QAction *a : actions)
        {
            if (a == nullptr)
                m_classicToolbar->addSeparator();
            else
                m_classicToolbar->addAction(a);
        }
        // The Help button had an icon in QLC+; these actions are menu items
        // here, so give the toolbar's buttons theirs. The monitor icon is
        // the DMX Monitor's (QLC+'s Monitor); the Rig Overview has the
        // Lighting Studio's.
        if (m_rigOverviewAction != nullptr && m_rigOverviewAction->icon().isNull())
            m_rigOverviewAction->setIcon(QIcon(":/grid.png"));
        if (m_helpIndexAction != nullptr && m_helpIndexAction->icon().isNull())
            m_helpIndexAction->setIcon(QIcon(":/help.png"));
        addToolBar(Qt::TopToolBarArea, m_classicToolbar);
    }
    if (m_classicToolbar != nullptr)
        m_classicToolbar->setVisible(classic);

    if (FixtureManager *fm = FixtureManager::instance())
        fm->setClassicToolbar(classic);
    if (FunctionManager *fn = FunctionManager::instance())
        fn->setClassicToolbar(classic);
    // Connections opens on QLC+'s own page in Classic, Devices otherwise.
    if (InputOutputManager *io = InputOutputManager::instance())
        io->showStartPage(classic);

    // The footer: the mode, the Grand Master and Ready only -- and the
    // venue chip once the show has venues (Q150).
    updateVenueFooter();
    applyFooterChips();
    slotTimecodeStatusChanged();        // shown only outside Classic, once there's a source
    if (m_statusStandby != NULL && classic)
        m_statusStandby->hide();
    else
        slotUpdateStandby();
    updateShowTreeNotice();
}

void App::updateShowTreeNotice()
{
    if (m_statusShowTreeNotice == nullptr)
        return;
    const bool show = m_workspaceView == ClassicView && !m_showTreeNoticeDismissed
                      && VirtualConsole::instance() != NULL
                      && VirtualConsole::instance()->usesShowTree();
    m_statusShowTreeNotice->setVisible(show);
}

bool App::showHasOwnWorkspace() const
{
    return !m_customTabs.isEmpty() || !ShowFeatures::instance()->isDefault();
}

bool App::workspaceIsCustom() const
{
    // Classic shows QLC+'s own tabs whatever the show asks (Q262).
    return m_workspaceView != ClassicView && showHasOwnWorkspace();
}

void App::updateWorkspaceViewActions()
{
    const bool custom = workspaceIsCustom();
    foreach (QAction *a, m_workspaceViewActions)
        a->setChecked(!custom && a->data().toInt() == int(m_workspaceView));
    if (m_chooseTabsAction != nullptr)      // Classic keeps QLC+'s tabs; its features still switch
    {
        m_chooseTabsAction->setChecked(custom);
        m_chooseTabsAction->setEnabled(true);
        m_chooseTabsAction->setToolTip(m_workspaceView == ClassicView
            ? tr("Turn features on or off for this show (Classic keeps QLC+'s own tabs)")
            : tr("Choose this show's tabs and their order, and turn features on or off; saved "
                 "with the show"));
    }
    // Custom again: nothing is put away, and the offer to go back is done with.
    if (custom)
    {
        m_putAwayCustom = PutAwayCustom();
        if (m_viewNotice != nullptr && m_viewNotice->property("backToCustom").toBool())
            hideViewNotice();
    }
}

/*****************************************************************************
 * Workspace levels (View ▸ Workspace; board Q249, WORKSPACE_LEVELS.md)
 *****************************************************************************/

void App::applyShowLevel()
{
    ShowLevel *sl = ShowLevel::instance();
    /* Never hidden at any level: a student can always stop the rig and see
       why it is the way it is. */
    sl->setNeverHidden({ m_controlPanicAction, m_controlBlackoutAction, m_controlBlindAction,
                         m_cueGoAction, m_cueBackAction, m_cueSubGoAction, m_cueSubBackAction,
                         m_modeToggleAction, m_statusGrandMasterBox, m_statusModeLabel });
    if (enforceStudentView())
        return;             // it switched the view, which put everything on
    applyWorkspaceTabs();
    sl->apply();
    updateLevelActions();
    updateLevelChip();
}

bool App::enforceStudentView()
{
    if (m_workspaceView != ClassicView || m_classicAllowed
        || ShowLevel::instance()->chosenLevel() != ShowLevel::Student)
        return false;
    setWorkspaceView(ConsoleView, false);
    showViewNotice(tr("The Student level shows the qlcconsole view. Classic QLC+ shows QLC+'s own "
                      "tabs in full."),
                   tr("Back to Classic QLC+"), [this]() {
        hideViewNotice();
        chooseWorkspaceView(ClassicView);
    });
    return true;
}

void App::chooseWorkspaceView(WorkspaceView view)
{
    ShowLevel *sl = ShowLevel::instance();
    if (view == ClassicView && !m_classicAllowed && sl->chosenLevel() == ShowLevel::Student)
    {
        /* Classic QLC+ shows everything: in a Teaching show that is the
           instructor's call (Q344). */
        const TeachingSettings *teach = m_doc != NULL ? m_doc->teachingSettings() : nullptr;
        ShowOperate *op = m_doc != NULL ? m_doc->operateSettings() : nullptr;
        if (teach != nullptr && teach->enabled() && op != nullptr && op->hasPin() && !sl->unlocked())
        {
            if (!ShowSettingsDialog::askForPin(this, op->pinHash(),
                    tr("This is a Teaching show at the Student level. The instructor's PIN opens "
                       "Classic QLC+ until the show is closed.")))
            {
                updateWorkspaceViewActions();
                return;
            }
            sl->setUnlocked(true);
        }
        m_classicAllowed = true;
    }
    /* A view picked by name is that view as it comes: the show's own tabs and
       features are put away, or the pick would do nothing and Custom… stay
       ticked. Classic never showed them. */
    if (view != ClassicView && showHasOwnWorkspace())
        putCustomAway(m_workspaceView == ClassicView ? view : m_workspaceView);
    if (view == ConsoleView && m_workspaceView == ClassicView)
        switchFromClassic();
    else
        setWorkspaceView(view);
    if (view == ClassicView || !m_putAwayCustom.valid || m_viewNotice == nullptr)
        return;
    showViewNotice(tr("Showing the %1 view. Your Custom tabs and features are kept until this show is closed.")
                       .arg(workspaceViewName(view)),
                   tr("Back to Custom"), [this]() { bringCustomBack(); });
    m_viewNotice->setProperty("backToCustom", true);
}

void App::putCustomAway(WorkspaceView view)
{
    PutAwayCustom kept;
    kept.valid = true;
    kept.view = view;
    kept.tabs = m_customTabs;
    kept.off = ShowFeatures::instance()->offSet();
    setCustomTabs(QStringList());
    ShowFeatures::instance()->restoreDefaults(m_doc);
    /* Blocking turned on and used since: that is how the show starts now, so
       there is nothing to come back to. */
    if (kept.tabs.isEmpty() && kept.off == ShowFeatures::instance()->offSet())
        return;
    m_putAwayCustom = kept;         // after: being custom forgets it (updateWorkspaceViewActions())
    if (m_doc != NULL)
        m_doc->setModified();
}

void App::bringCustomBack()
{
    const PutAwayCustom kept = m_putAwayCustom;
    if (!kept.valid)
        return;
    setWorkspaceView(kept.view);
    setCustomTabs(kept.tabs);
    ShowFeatures::instance()->setOffSet(kept.off);
    if (m_doc != NULL)
        m_doc->setModified();
}

void App::chooseCustomWorkspace()
{
    /* Custom… after a look at another view: the window opens on the show's
       own set, not on that view's; Cancel leaves the view as it was. */
    const WorkspaceView was = m_workspaceView;
    const bool back = was != ClassicView && !workspaceIsCustom() && m_putAwayCustom.valid;
    if (back)
        bringCustomBack();
    if (!slotChooseTabs() && back && workspaceIsCustom())
        chooseWorkspaceView(was);
    updateWorkspaceViewActions();       // the click ticked it, changed or not
}

bool App::requestLevel(int level)
{
    if (level < ShowLevel::Student || level > ShowLevel::Advanced)
        return false;
    ShowLevel *sl = ShowLevel::instance();
    const ShowLevel::Level want = ShowLevel::Level(level);
    const TeachingSettings *teach = m_doc != NULL ? m_doc->teachingSettings() : nullptr;
    if (teach != nullptr && teach->enabled())
    {
        /* A Teaching show opens at its saved level, and a pick here never
           changes it: up or down lasts until the show is closed (Q341,
           Q342), so a student who goes down can always come back. Going
           above the saved level asks the instructor's PIN once; with no
           PIN set, nothing is asked. */
        ShowOperate *op = m_doc->operateSettings();
        if (want > sl->level() && op != nullptr && op->hasPin() && !sl->unlocked())
        {
            if (!ShowSettingsDialog::askForPin(this, op->pinHash(),
                    tr("This is a Teaching show. The instructor's PIN opens the %1 level until "
                       "the show is closed.").arg(ShowLevel::name(want))))
            {
                updateLevelActions();
                return false;
            }
            sl->setUnlocked(true);
        }
        sl->setSessionLevel(want);
    }
    else
    {
        const QString before = sl->attribute();
        sl->setLevel(want);
        const bool changed = sl->attribute() != before;
        // Saved with the show, not an undo step (as the view).
        if (changed && m_doc != NULL)
            m_doc->setModified();
    }
    // Picking Student means it: Classic QLC+ gives way again (Q344).
    if (want == ShowLevel::Student && m_classicAllowed)
    {
        m_classicAllowed = false;
        applyShowLevel();
    }
    updateLevelActions();
    return true;
}

void App::offerLevelSwitch(int level, const QString &text)
{
    const ShowLevel::Level l = ShowLevel::Level(qBound(int(ShowLevel::Student), level, int(ShowLevel::Advanced)));
    showViewNotice(text, tr("Switch to %1").arg(ShowLevel::name(l)), [this, l]() {
        hideViewNotice();
        requestLevel(l);
    });
}

void App::updateLevelActions()
{
    const ShowLevel *sl = ShowLevel::instance();
    const bool classic = m_workspaceView == ClassicView;
    foreach (QAction *a, m_levelActions)
    {
        const ShowLevel::Level l = ShowLevel::Level(a->data().toInt());
        a->setChecked(l == sl->chosenLevel());
        QString tip;
        switch (l)
        {
        case ShowLevel::Student:
            tip = tr("The Show Tree, Run, focus calls and the Lighting Studio: what a class uses. "
                     "Everything else is one Switch away");
            break;
        case ShowLevel::Advanced:
            tip = tr("Standard, and the expert tools: the effect script editor and its settings");
            break;
        case ShowLevel::Standard:
        default:
            tip = tr("Every qlcconsole tool");
            break;
        }
        if (classic)
            tip = l == ShowLevel::Student
                ? tr("Switches to the qlcconsole view: Classic QLC+ shows QLC+'s own tabs in full")
                : tr("Saved with the show; Classic QLC+ shows QLC+'s own tabs in full");
        a->setToolTip(tip);
        a->setStatusTip(tip);
    }
}

void App::updateLevelChip()
{
    if (m_statusLevelLabel == nullptr)
        return;
    const ShowLevel *sl = ShowLevel::instance();
    const ShowLevel::Level l = sl->chosenLevel();
    // Only the Student level is said (the course needs it); Standard and
    // Advanced show nothing -- View ▸ Workspace has the level.
    const bool show = sl->applies() && l == ShowLevel::Student;
    m_statusLevelLabel->setText(tr("STUDENT"));
    m_statusLevelLabel->setToolTip(tr("The Student level: the Show Tree, Run, focus calls and the "
                                      "Lighting Studio. Click for the levels."));
    m_statusLevelLabel->setVisible(show);
    if (m_statusFitTimer != nullptr)
        m_statusFitTimer->start();
}

void App::showLevelMenu()
{
    QMenu menu(this);
    menu.setObjectName(QStringLiteral("levelMenu"));
    menu.setToolTipsVisible(true);
    const ShowLevel::Level at = ShowLevel::instance()->chosenLevel();
    for (int l = ShowLevel::Student; l <= ShowLevel::Advanced; ++l)
    {
        QAction *a = menu.addAction(ShowLevel::name(ShowLevel::Level(l)), this,
                                    [this, l]() { requestLevel(l); });
        a->setCheckable(true);
        a->setChecked(l == int(at));
    }
    menu.addSeparator();
    menu.addAction(tr("What Each Level Shows"), this, []() {
        HelpBrowser::open(QStringLiteral("getting-started.md#levels"));
    });
    menu.exec(QCursor::pos());
}

QString App::videoTracksOffScreenText() const
{
    QStringList lines;
    for (Function *f : m_doc->functionsByType(Function::ShowType))
    {
        Show *show = qobject_cast<Show *>(f);
        if (show == nullptr)
            continue;
        for (Track *t : show->videoTracksOffScreen())
            lines << tr("%1 is in %2: its video won't reach the audience screen")
                         .arg(t->name(), t->isTrain() ? tr("Train") : tr("Build"));
    }
    return lines.join(QStringLiteral("; "));
}

void App::noticeVideoTracksOffScreen()
{
    const QString text = videoTracksOffScreenText();
    if (text.isEmpty() || text == m_videoOffScreenWarned)
        return;
    m_videoOffScreenWarned = text;
    showViewNotice(text + tr(". To send it there, set it to Operate on its track header (its mode button, under L)."));
}

void App::showViewNotice(const QString &text, const QString &buttonText,
                         const std::function<void()> &action,
                         const QString &button2Text, const std::function<void()> &action2)
{
    if (m_viewNotice == nullptr)
        return;
    m_viewNotice->setStyleSheet(QString());     // showInputDeviceNotice() may have tinted it
    m_viewNotice->setProperty("staysOnClick", false);
    m_viewNotice->setProperty("backToCustom", false);
    m_viewNotice->setProperty("aboutFiles", false);
    m_viewNotice->setProperty("afterStop", QVariant());
    MessageLog::instance()->add(text, false);
    setNoticeProblem(0);        // a warning it takes the place of is the footer's to count
    // (Device and fixture names go in it as they are.)
    m_viewNoticeText->setTextFormat(Qt::PlainText);
    m_viewNoticeText->setText(text);
    m_viewNoticeAction = action;
    m_viewNoticeButton->setText(buttonText);
    m_viewNoticeButton->setVisible(!buttonText.isEmpty() && action != nullptr);
    m_viewNoticeAction2 = action2;
    m_viewNoticeButton2->setText(button2Text);
    m_viewNoticeButton2->setVisible(!button2Text.isEmpty() && action2 != nullptr);
    m_viewNoticeText->setToolTip(text);
    // Wanted (the Run tab's message row shows it whole or under +N more).
    m_viewNotice->setProperty("wanted", true);
    m_viewNotice->show();
}

void App::keepViewNoticeRoom()
{
    if (m_viewNotice == nullptr || m_tab == nullptr || centralWidget() == nullptr)
        return;
    QWidget *cur = m_tab->currentWidget();
    QWidget *row = cur != nullptr && cur->objectName() == QLatin1String("runTab")
                   ? cur->findChild<QWidget *>(QStringLiteral("crMessages")) : nullptr;
    QBoxLayout *home = qobject_cast<QBoxLayout *>(centralWidget()->layout());
    QBoxLayout *there = row != nullptr ? qobject_cast<QBoxLayout *>(row->layout()) : nullptr;
    QBoxLayout *to = there != nullptr ? there : home;
    if (to == nullptr || to->indexOf(m_viewNotice) >= 0)
        return;
    // Moving it hides it: it shows again where it goes if it showed (or waited under +N more).
    const bool shown = !m_viewNotice->isHidden() || m_viewNotice->property("folded").toBool();
    m_viewNotice->setProperty("folded", false);
    if (QWidget *from = m_viewNotice->parentWidget())
        if (from->layout() != nullptr)
            from->layout()->removeWidget(m_viewNotice);
    if (to == there)
    {
        // After venue focus (the row's left end), before the GO-held line.
        m_viewNotice->setProperty("runRowGuest", true);
        // One line there, asking its whole width: shown whole, folded, or cut when it is all there is.
        m_viewNoticeText->setWordWrap(false);
        m_viewNoticeText->setProperty("layoutSanityElides", true);
        m_viewNoticeText->setMinimumWidth(1);
        QWidget *focus = row->findChild<QWidget *>(QStringLiteral("crFocusArmed"), Qt::FindDirectChildrenOnly);
        const int at = focus != nullptr ? there->indexOf(focus) + 1 : 0;
        there->insertWidget(at, m_viewNotice, 2);
    }
    else
    {
        m_viewNotice->setProperty("runRowGuest", false);
        m_viewNoticeText->setWordWrap(true);
        m_viewNoticeText->setProperty("layoutSanityElides", false);
        m_viewNoticeText->setMinimumWidth(0);
        home->insertWidget(0, m_viewNotice);
    }
    m_viewNotice->setProperty("wanted", shown);
    m_viewNotice->setVisible(shown);
}

void App::hideViewNotice()
{
    if (m_viewNotice == nullptr)
        return;
    m_viewNotice->setProperty("wanted", false);
    m_viewNotice->setProperty("folded", false);
    m_viewNotice->hide();
    setNoticeProblem(0);
    m_viewNoticeAction = nullptr;
    m_viewNoticeAction2 = nullptr;
    // A notice that waited for this one (noticeWebEditsRebuilt()).
    if (!m_webNoticePending.isEmpty())
    {
        const QString text = m_webNoticePending;
        m_webNoticePending.clear();
        showViewNotice(text);
    }
}

void App::showInputDeviceNotice(const QString &text, bool warning)
{
    if (m_viewNotice == nullptr)
        return;
    const qint64 problem = warning ? MessageLog::instance()->add(text, true) : 0;
    /* A pad we know how to pair: How to Connect… beside it. The line stays
       (what stopped working is still true) until the pad is back: said once,
       it is not another in Recent messages. */
    const InputDeviceNotices::Device pad = warning && m_inputNotices != nullptr
                                           ? m_inputNotices->noticePad() : InputDeviceNotices::Device();
    if (!pad.padKind.isEmpty())
    {
        showViewNotice(text, InputDeviceNotices::howToLabel(), [this, pad]() {
            PadPairingHelp::open(m_doc, this, pad.universe, pad.name, pad.padKind);
        });
        m_viewNotice->setProperty("staysOnClick", true);
    }
    else
        showViewNotice(text);
    if (warning)
    {
        setNoticeProblem(problem);
        m_viewNotice->setStyleSheet(QStringLiteral(
            "QFrame#viewNotice { background:#f5a623; }"
            " QFrame#viewNotice QLabel, QFrame#viewNotice QToolButton { color:#000000; }"));
        return;
    }
    // Good news needs no dismissing: it goes, unless something else is said by then.
    QTimer::singleShot(8000, this, [this, text]() {
        if (m_viewNotice != nullptr && m_viewNotice->property("wanted").toBool()
                && m_viewNoticeText->text() == text)
            hideViewNotice();
    });
}

void App::setNoticeProblem(qint64 id)
{
    m_noticeProblem = id;
    if (FooterBar *bar = qobject_cast<FooterBar *>(statusBar()))
        bar->setShownElsewhere(id);
}

bool App::offerOperateAfterGo(bool held)
{
    /* Q92: GO in Design plays, but Design isn't for running a show (a
       click on a cue puts it on stage, edits go live). Say so once a
       session, from the Run tab's GO or Control ▸ GO only -- never from
       OSC, MSC or the VC -- and never hold GO up. */
    if (m_operateOffered || m_doc == nullptr || m_doc->mode() != Doc::Design)
        return false;
    m_operateOffered = true;
    const QString offer = tr("GO played in Design. To run the show, switch to Operate: "
                             "clicking a cue no longer puts it on stage, and changing a cue asks first.");
    showViewNotice(held ? heldForRunText() + QStringLiteral(" ") + offer : offer,
                   tr("Switch to Operate"), [this]() {
        hideViewNotice();
        slotModeOperate();
    });
    if (held)
        armHeldNotice();
    return true;
}

QString App::webEditsRebuiltText()
{
    return tr("Cues edited on the web were rebuilt. Save to keep them.");
}

QString App::webEditsNotRebuiltText()
{
    return tr("Cues edited on the web were not rebuilt: this show file is damaged, so its cues "
              "play as the app last saved them. Opening a complete copy rebuilds them.");
}

bool App::noticeWebEditsRebuilt()
{
    if (m_doc == nullptr)
        return false;
    QString text;
    if (m_doc->showTree()->webEditsRebuilt())
        text = webEditsRebuiltText();
    else if (m_doc->showTree()->webEdited())
        text = webEditsNotRebuiltText();
    if (text.isEmpty())
        return false;
    // Another notice in the bar (one with a button to act on, said as the
    // show opened): this one follows when it is closed, not over it.
    if (m_viewNotice != nullptr && m_viewNotice->property("wanted").toBool())
        m_webNoticePending = text;
    else
        showViewNotice(text);
    return true;
}

void App::settleOpenedShow()
{
    Tips::instance()->showOpened(fileName());   // the quiet start; a Teaching show's seen list
    m_doc->resetModified();
    if (m_doc->showTree()->webEditsRebuilt())
        m_doc->setModified();
    /* Spotters on phones and a show id or token made at the open (none, or
       not valid, in the file): owed to the file, or the cards printed now
       die at the next open -- a change, so Save is offered and close asks. */
    if (OutputRuleKeeper *keeper = m_doc->outputRuleKeeper())
        keeper->noteIdentityMadeAtLoad();
}

bool App::noticeDifferingDefinitions()
{
    m_filesNoticeOwed = false;
    if (m_doc == nullptr || m_doc->showEmbedding() == nullptr)
        return false;
    /* What a fixture's file says is Design's to sort out: the running show's
       line has STOP ALL's way back and an unplugged board to say. */
    if (m_doc->mode() == Doc::Operate)
    {
        m_filesNoticeOwed = true;
        return false;
    }
    ShowEmbedding *e = m_doc->showEmbedding();
    QStringList defs;
    int fixtures = 0;
    foreach (Fixture *fx, m_doc->fixtures())
    {
        const QLCFixtureDef *def = fx->fixtureDef();
        if (def == nullptr || !e->definitionDiffers(def->manufacturer(), def->model()))
            continue;
        ++fixtures;
        const QString name = def->manufacturer() + QLatin1Char(' ') + def->model();
        if (!defs.contains(name))
            defs << name;
    }
    if (fixtures == 0)
        return false;
    showViewNotice(tr("%n fixture(s) use this show's own copy of %1, and this computer has a different "
                      "one. Nothing switches by itself: Review… ▸ Use This Computer's to switch.",
                      "", fixtures).arg(defs.join(QStringLiteral(", "))),
                   tr("Review…"), [this]() {
        hideViewNotice();
        ShowDifferencesDialog dlg(m_doc, this);
        dlg.exec();
    });
    m_viewNotice->setProperty("aboutFiles", true);
    return true;
}

bool App::oweFilesNotice()
{
    if (m_viewNotice == nullptr || !m_viewNotice->property("aboutFiles").toBool()
        || !m_viewNotice->property("wanted").toBool())
        return false;
    m_filesNoticeOwed = true;
    return true;
}

void App::putAwayFilesNotice()
{
    if (m_doc->mode() == Doc::Operate)
    {
        if (oweFilesNotice())
            hideViewNotice();
    }
    // Back in Design, unless something else is being said there by now.
    else if (m_filesNoticeOwed && m_viewNotice != nullptr && !m_viewNotice->property("wanted").toBool())
        noticeDifferingDefinitions();
}

QString App::blackoutKeyGuardSettingKey()
{
    return QStringLiteral("showcontrol/blackoutKeyGuard");
}

int App::blackoutKeyGuard()
{
    return int(BlackoutKeyGuard::modeFromKey(QSettings().value(blackoutKeyGuardSettingKey()).toString()));
}

void App::setBlackoutKeyGuard(int mode)
{
    QSettings().setValue(blackoutKeyGuardSettingKey(), BlackoutKeyGuard::modeKey(BlackoutKeyGuard::Mode(mode)));
    if (m_doc != nullptr && m_doc->controlMap() != nullptr)
        m_doc->controlMap()->blackoutGuard()->setMode(BlackoutKeyGuard::Mode(blackoutKeyGuard()));
}

QString App::goGuardSettingKey()
{
    return QStringLiteral("showcontrol/goGuardMs");
}

int App::goGuardMs()
{
    return qBound(0, QSettings().value(goGuardSettingKey(), ShowControl::defaultGoGuardMs()).toInt(),
                  ShowControl::maxGoGuardMs());
}

void App::showHeldNotice(const QString &text)
{
    showViewNotice(text);
    armHeldNotice();
}

void App::armHeldNotice()
{
    const ShowTreeController *st = m_doc != nullptr ? m_doc->showTree() : nullptr;
    m_heldNoticeText = m_viewNoticeText != nullptr ? m_viewNoticeText->text() : QString();
    m_heldNoticeCue = st != nullptr ? st->previewedCue() : ShowTree::invalidId();
    // Read once, then gone (like the good-news input-device notice).
    const QString text = m_heldNoticeText;
    QTimer::singleShot(8000, this, [this, text]() {
        if (m_heldNoticeText == text)
            expireHeldNotice(true);
    });
}

void App::expireHeldNotice(bool force)
{
    if (m_heldNoticeText.isEmpty())
        return;
    const ShowTreeController *st = m_doc != nullptr ? m_doc->showTree() : nullptr;
    const bool stillTrue = st != nullptr
        && st->previewState() == ShowTreeController::PreviewState::Held
        && st->previewedCue() == m_heldNoticeCue
        && !st->listsRunning().isEmpty();
    if (stillTrue && !force)
        return;
    const QString text = m_heldNoticeText;
    m_heldNoticeText.clear();
    if (m_viewNotice != nullptr && m_viewNotice->property("wanted").toBool() && m_viewNoticeText->text() == text)
        hideViewNotice();
}

QString App::heldForRunText()
{
    return tr("GO stopped the Show Tree preview so the cue list plays alone. "
              "Press Play in the Show Tree toolbar to bring the preview back.");
}

bool App::runCommand(const ShowControl::Request &request, ShowControl::Route route)
{
    if (m_doc == nullptr)
        return false;
    ++m_runCommands;
    m_lastRunRoute = route;
    ShowControl *sc = m_doc->showControl();

    /* 1. With a focus-call cue armed, the next thing to do is begin its
       calls, and ⌘↩ does that (as the controller's Start does). It was a
       second shortcut on the same key, which made both ambiguous: neither
       GO nor the calls ran. With nothing to begin (no calls, or none with a
       light) it is GO again: it stayed on that cue for good. */
    if (route == ShowControl::RouteKey && request.command == ShowControl::Go
            && m_doc->programmer() != nullptr && m_doc->programmer()->focusCallCue()->isArmed()
            && m_doc->programmer()->focusCallCue()->nothingToFocus().isEmpty())
    {
        m_doc->programmer()->focusCallCue()->start();
        return true;
    }

    /* 2. Refused: the phone Run page's GO while the show does not allow
       remote GO (Settings ▸ Crew & Phones; off by default) -- not the emergency
       stop: ShowControl::webNeedsRemoteGo() says which (board Q256), the
       rule the web server reads too. decided: Operate's PIN and
       Teaching lock Design, not GO (can change); the PIN is the page's, once
       per session (webaccess), because only it knows the session. */
    if (route == ShowControl::RouteWeb && ShowControl::webNeedsRemoteGo(request.command)
            && !m_doc->operateSettings()->remoteGo())
    {
        emit sc->commandHandled(tr("%1 from the web page: GO from phones is off in Settings ▸ Crew & Phones")
                                .arg(ShowControl::commandName(request.command)), false);
        return false;
    }

    /* 3. RC8: what GO plays is all that reaches the stage. The previews
       hold BEFORE the command acts -- execute() holds them too, through
       aboutToTakeStage(), on the same condition, but this says what it
       held. */
    QStringList held;
    if (m_doc->showTree() != nullptr && sc->wouldTakeStage(request))
        held = m_doc->showTree()->takeStageForRun();

    const bool ok = sc->execute(request);

    /* 4. The console's own routes speak; the VC, the Control Map, OSC and
       MSC hold the previews quietly. */
    if (!ShowControl::isConsoleRoute(route))
        return ok;
    if (request.command == ShowControl::Go && offerOperateAfterGo(!held.isEmpty()))
        return ok;
    if (!held.isEmpty())
        showHeldNotice(heldForRunText());
    return ok;
}

void App::updateUpgradeAvailable()
{
    if (m_fileUpgradeAction == nullptr)
        return;
    // The Show Tree's banner and the Upgrade dialog's own test (Q90): a cue-list chaser, or a capture.
    ShowLevel::instance()->setAvailable(m_fileUpgradeAction, ShowConverter::hasUpgradeWork(m_doc));
}

bool App::offerConsoleViewAfterUpgrade()
{
    if (m_upgradeOfferMade || m_workspaceView != ClassicView)
        return false;
    const ShowTreeController *tree = m_doc != NULL ? m_doc->showTree() : nullptr;
    if (tree == nullptr || tree->productions().isEmpty())
        return false;              // nothing upgraded: nothing new to show
    m_upgradeOfferMade = true;
    showViewNotice(tr("This show now has a Show Tree. The qlcconsole view shows it, with the "
                      "Lighting Studio and Run, beside the QLC+ tabs you know."),
                   tr("Switch to the qlcconsole View"),
                   [this]() { switchFromClassic(); });
    return true;
}

/*****************************************************************************
 * A QLC+ show moves over (docs/design/QLC_CONVERSION.md)
 *****************************************************************************/

bool App::noticeSavedAsQlcc(const QString &from, const QString &to)
{
    if (!from.endsWith(KExtWorkspace, Qt::CaseInsensitive)
        || !to.endsWith(KExtWorkspaceConsole, Qt::CaseInsensitive))
        return false;
    m_convertedFrom = from;
    // A line that is up already (a warning about the save) is not covered.
    if (m_workspaceView != ClassicView || m_doc->mode() != Doc::Design || !m_doc->showTree()->listsRunning().isEmpty()
        || (m_viewNotice != nullptr && m_viewNotice->property("wanted").toBool()))
        return false;
    showViewNotice(tr("Saved as %1. %2 stays as it was. The qlcconsole view adds the Show Tree, the "
                      "Lighting Studio and Run.")
                       .arg(QFileInfo(to).fileName(), QFileInfo(from).fileName()),
                   tr("Switch to the qlcconsole View"), [this]() { switchFromClassic(); },
                   tr("Stay in Classic QLC+"), []() {});
    return true;
}

void App::switchFromClassic()
{
    setWorkspaceView(ConsoleView);
    // Tips off is no walkthrough either; the Help page still has it.
    if (!ConversionTour::seen() && Tips::enabled() && !m_doc->fixtures().isEmpty())
        startConversionTour();
}

bool App::conversionTourMayShow() const
{
    if (m_doc == nullptr || m_tab == nullptr || m_workspaceView == ClassicView
        || m_doc->mode() != Doc::Design || m_doc->inputOutputMap()->rehearsalHold())
        return false;
    return m_doc->showTree() == nullptr || m_doc->showTree()->listsRunning().isEmpty();
}

bool App::startConversionTour()
{
    if (!conversionTourMayShow())
        return false;
    if (m_conversionTour == nullptr)
    {
        m_conversionTour = new ConversionTour(m_tab, centralWidget());
        m_conversionTour->setStayCheck([this]() { return conversionTourMayShow(); });
        /* Only a tab that is on the bar: no level notice, no window raised,
           and a preview that runs keeps running. */
        m_conversionTour->setOpener([this](const QString &label) {
            PreviewKeep keep;
            for (int t = 0; t < m_tab->count(); ++t)
                if (m_tab->tabBar()->tabData(t).toString() == label)
                    m_tab->setCurrentIndex(t);
        });
    }
    const bool qlcc = fileName().endsWith(KExtWorkspaceConsole, Qt::CaseInsensitive);
    const bool qxw = qlcc && !m_convertedFrom.isEmpty() && QFileInfo::exists(m_convertedFrom);
    m_conversionTour->start(ConversionTour::stepsFor(m_doc, qlcc ? fileName() : QString(),
                                                     qxw ? m_convertedFrom : QString()));
    return true;
}

void App::showContextKeepingPreview(const QString &tabLabel)
{
    PreviewKeep keep;
    showContext(tabLabel);
}

void App::showContext(const QString &tabLabel)
{
    /* A tab the level hides (Q249): never a silent raise -- the notice,
       with its Switch. */
    if (levelHiddenTabs().contains(tabLabel))
    {
        const QStringList all = workspaceViewTabs(EverythingView), keys = tabKeys();
        const QString key = keys.value(all.indexOf(tabLabel));
        for (const LevelRegistry::Row &r : LevelRegistry::rows())
            if (r.treatment == ShowLevel::Tab && r.tab == key)
            {
                offerLevelSwitch(r.level, tr("%1 is at the %2 level.")
                                 .arg(tabDisplayLabel(tabLabel), ShowLevel::name(r.level)));
                return;
            }
    }

    /* Still docked? Switch to it and bring the main window forward.
       Matching on the label rather than the index is what makes this survive
       detaching: tabData is set once in addTab() and travels with the page
       through removeTab()/insertTab(). */
    for (int t = 0; t < m_tab->count(); ++t)
    {
        if (m_tab->tabBar()->tabData(t).toString() != tabLabel)
            continue;
        m_tab->setCurrentIndex(t);
        if (isMinimized())
            showNormal();
        raise();
        activateWindow();
        return;
    }

    /* Detached: the view IS open, it just lives in its own window now. Bring
       that window to the front. Picking an already-detached view used to do
       nothing visible, because there was no tab left here to select. */
    foreach (DetachedContext *dw, findChildren<DetachedContext *>())
    {
        QWidget *w = dw->centralWidget();
        if (w == NULL || w->property("tabLabel").toString() != tabLabel)
            continue;
        if (dw->isMinimized())
            dw->showNormal();
        else
            dw->show();
        dw->raise();
        dw->activateWindow();
        return;
    }

    /* Simple Desk is on demand outside Classic / Everything (Q262): it opens
       as a tab you can close. */
    if (!tabInView(tabLabel) && tabLabel == tr("Simple Desk") && contextWidget(tabLabel) != nullptr)
    {
        m_openTabs << tabLabel;
        applyWorkspaceTabs();
        showContext(tabLabel);
        return;
    }

    /* Not in this view (View ▸ Workspace): show everything, and say so --
       the show is the same, only the tabs on show change. With tabs of the
       show's own no view brings it: it opens in a window, below. */
    if ((m_workspaceView == ClassicView || m_customTabs.isEmpty())
        && !tabInView(tabLabel) && contextWidget(tabLabel) != nullptr
        && workspaceViewTabs(EverythingView).contains(tabLabel))
    {
        const WorkspaceView was = m_workspaceView;
        setWorkspaceView(EverythingView);
        if (tabInView(tabLabel))
        {
            showViewNotice(tr("%1 isn't in the %2 view: showing Everything (View ▸ Workspace).")
                               .arg(tabLabel, workspaceViewName(was)),
                           tr("Back to %1").arg(workspaceViewName(was)),
                           [this, was]() { setWorkspaceView(was); });
            showContext(tabLabel);
            return;
        }
    }

    /* Put away (parkContext()): open it in a window of its own. */
    foreach (QWidget *w, m_parkedContexts)
        if (w != NULL && w->property("tabLabel").toString() == tabLabel)
        {
            openContextWindow(w, tabLabel);
            return;
        }
}

void App::parkContext(const QString &tabLabel)
{
    for (int t = 0; t < m_tab->count(); ++t)
    {
        if (m_tab->tabBar()->tabData(t).toString() != tabLabel)
            continue;
        QWidget *context = m_tab->widget(t);
        context->setProperty("tabIndex", t);
        context->setProperty("tabIcon", QVariant::fromValue(m_tab->tabIcon(t)));
        context->setProperty("tabLabel", tabLabel);
        context->setProperty("parked", true);
        m_tab->removeTab(t);
        context->setParent(this);
        context->hide();
        m_parkedContexts << context;
        updateWindowTitle();
        return;
    }
}

QStringList App::detachedContexts() const
{
    QStringList out;
    foreach (DetachedContext *dw, findChildren<DetachedContext *>())
        if (dw->centralWidget() != NULL      // put back, a window holds nothing
            && !dw->centralWidget()->property("parked").toBool())   // no tab to go back to
            out << dw->centralWidget()->property("tabLabel").toString();
    return out;
}

void App::updateWindowJumps()
{
    if (m_windowMenu == NULL || m_windowHiddenSeparator == NULL || m_windowJumpsEnd == NULL
        || m_windowJumps.isEmpty())
        return;
    /* Numbered by what is on screen (Q69): in Classic QLC+, Fixtures is the
       first tab and ⇧⌘1. A tab in a window of its own keeps its number. */
    const QStringList order = effectiveViewTabs();
    QList<QAction *> shown, hidden;
    foreach (const QString &label, order)
        foreach (QAction *jump, m_windowJumps)
            if (jump->data().toString() == label)
                shown << jump;
    foreach (QAction *jump, m_windowJumps)
        if (shown.contains(jump) == false)
            hidden << jump;

    for (int i = 0; i < shown.size(); i++)
    {
        QAction *jump = shown.at(i);
        jump->setVisible(true);
        m_windowMenu->removeAction(jump);
        m_windowMenu->insertAction(m_windowHiddenSeparator, jump);
        jump->setShortcut(i < 10 ? QKeySequence(QString("CTRL+SHIFT+%1").arg((i + 1) % 10))
                                 : QKeySequence());
    }
    /* The tabs the level hides leave the menu for its one More Tabs line
       (Q249), shortcut and all. */
    const QStringList byLevel = levelHiddenTabs();
    QStringList levelNames;
    int lowest = -1;
    foreach (const QString &label, byLevel)
    {
        levelNames << tabDisplayLabel(label);
        const QStringList all = workspaceViewTabs(EverythingView), keys = tabKeys();
        for (const LevelRegistry::Row &r : LevelRegistry::rows())
            if (r.treatment == ShowLevel::Tab && r.tab == keys.value(all.indexOf(label))
                && (lowest < 0 || int(r.level) < lowest))
                lowest = int(r.level);
    }
    int offered = 0;
    foreach (QAction *jump, hidden)
    {
        m_windowMenu->removeAction(jump);
        m_windowMenu->insertAction(m_windowJumpsEnd, jump);
        const bool levelHides = byLevel.contains(jump->data().toString());
        jump->setVisible(!levelHides);
        if (!levelHides)
            ++offered;
        // Simple Desk opens on demand (Q262): D for Desk while it has no number.
        jump->setShortcut(jump->data().toString() == tr("Simple Desk") && !levelHides
                              ? QKeySequence(QStringLiteral("CTRL+SHIFT+D")) : QKeySequence());
    }
    if (m_windowMoreTabs != nullptr)
    {
        m_windowMenu->removeAction(m_windowMoreTabs);
        m_windowMenu->insertAction(m_windowJumpsEnd, m_windowMoreTabs);
        m_windowMoreTabs->setVisible(!byLevel.isEmpty());
        if (lowest >= 0)
        {
            const QString level = ShowLevel::name(ShowLevel::Level(lowest));
            m_windowMoreTabs->setText(tr("More Tabs at %1…").arg(level));
            m_windowMoreTabs->setToolTip(tr("%1: at the %2 level").arg(levelNames.join(QStringLiteral(", ")), level));
            m_windowMoreTabs->setData(lowest);
            m_windowMoreTabs->setProperty("tabNames", levelNames.join(QStringLiteral(", ")));
        }
    }
    m_windowHiddenSeparator->setVisible(offered > 0 || !byLevel.isEmpty());
}

void App::updateWindowMenu()
{
    const QStringList away = detachedContexts();
    foreach (QAction *jump, m_windowJumps)
    {
        const QString label = jump->data().toString();
        const QString shown = tabDisplayLabel(label);
        const QString aside = tabAside(label);
        jump->setText(away.contains(label) ? tr("%1 — In Its Own Window").arg(shown)
                      : aside.isEmpty() ? shown : tr("%1 — %2").arg(shown, aside));
    }
    // A pane in a window of its own (the Shows viewer) goes back the same way.
    QList<ViewerDock *> panesAway;
    foreach (ViewerDock *pane, findChildren<ViewerDock *>())
        if (pane->isBrokenOut())
            panesAway << pane;
    if (m_windowDockMenu != NULL)
    {
        m_windowDockMenu->clear();
        foreach (const QString &label, away)
            m_windowDockMenu->addAction(label, this, [this, label]() { reattachContext(label); });
        foreach (ViewerDock *pane, panesAway)
        {
            QPointer<ViewerDock> p(pane);
            QAction *a = m_windowDockMenu->addAction(pane->label(), this, [p]() { if (!p.isNull()) p->putBack(); });
            a->setObjectName(QStringLiteral("putBackPane"));
        }
        m_windowDockMenu->setEnabled(!away.isEmpty() || !panesAway.isEmpty());
    }
    if (m_windowDockAll != NULL)
        m_windowDockAll->setEnabled(!away.isEmpty() || !panesAway.isEmpty());
    if (m_windowBreakOut != NULL)
    {
        const int idx = m_tab != NULL ? m_tab->currentIndex() : -1;
        QString label = idx >= 0 ? m_tab->tabBar()->tabData(idx).toString() : QString();
        if (ViewerDock *pane = focusedPane())
            label = pane->label();
        m_windowBreakOut->setText(label.isEmpty() ? tr("Move to Its Own Window")
                                                  : tr("Move %1 to Its Own Window").arg(label));
        m_windowBreakOut->setEnabled(idx >= 0 || focusedPane() != nullptr);
    }
}

/** Whether @p w is a window someone opened and may be looking for: on the
 *  screen (or minimized), with a name, and no menu, tooltip or overlay. */
static bool isListedWindow(const QWidget *w)
{
    switch (w->windowType())
    {
        case Qt::Window:
        case Qt::Dialog:
        case Qt::Tool:
            return w->isVisible() && !w->windowTitle().isEmpty()
                   && !w->testAttribute(Qt::WA_DontShowOnScreen);
        default:
            return false;
    }
}

void App::listOpenWindows()
{
    if (m_windowMenu == nullptr || m_windowOpenEnd == nullptr)
        return;
    qDeleteAll(m_windowOpen);
    m_windowOpen.clear();

    const auto add = [this](const QString &title) {
        // A name is a name: no "[*]", and an "&" in it is not a shortcut.
        QString text = title;
        text.remove(QStringLiteral("[*]"));
        text = fontMetrics().elidedText(text.trimmed(), Qt::ElideMiddle, 420);
        QAction *a = new QAction(text.replace(QLatin1Char('&'), QStringLiteral("&&")), this);
        a->setObjectName(QStringLiteral("windowOpen"));
        m_windowMenu->insertAction(m_windowOpenEnd, a);
        m_windowOpen << a;
        return a;
    };

    /* Not the main window, nor what has an item of its own above: a tab in
       its own window, the Rig Overview and Crew Calls. */
    const Monitor *plot = Monitor::instance();
    QList<QWidget *> windows;
    foreach (QWidget *w, QApplication::topLevelWidgets())
        if (w != this && isListedWindow(w) && qobject_cast<DetachedContext *>(w) == nullptr
            && qobject_cast<CrewCallsWindow *>(w) == nullptr
            && (plot == nullptr || w != plot->stageOverviewWindow()))
            windows << w;
    std::sort(windows.begin(), windows.end(), [](const QWidget *a, const QWidget *b) {
        return a->windowTitle().localeAwareCompare(b->windowTitle()) < 0;
    });
    foreach (QWidget *w, windows)
    {
        QAction *a = add(w->windowTitle());
        a->setCheckable(true);
        a->setChecked(w->isActiveWindow());
        QPointer<QWidget> window(w);
        connect(a, &QAction::triggered, this, [window]() {
            if (window.isNull() || !window->isVisible())
                return;     // closed while the menu was open
            window->setWindowState(window->windowState() & ~Qt::WindowMinimized);
            window->show();
            window->raise();
            window->activateWindow();
        });
    }

    /* The Fixture Editor: another program, so it says what it has open. */
    const FixtureEditorLink::State editor = FixtureEditorLink::ask();
    if (editor.running && editor.open.isEmpty())
        connect(add(tr("Fixture Editor")), &QAction::triggered, this,
                [editor]() { FixtureEditorLink::show(editor, 0); });
    for (const FixtureEditorLink::Definition &def : editor.open)
        connect(add(tr("Fixture Editor — %1").arg(def.name)), &QAction::triggered, this,
                [editor, def]() { FixtureEditorLink::show(editor, def.id); });

    m_windowOpenSeparator->setVisible(!m_windowOpen.isEmpty());
}

#define SETTINGS_SHIFT_CLICK_BREAKS_OUT "workspace/shiftClickBreaksOut"

bool App::shiftClickBreaksOut() const
{
    return QSettings().value(SETTINGS_SHIFT_CLICK_BREAKS_OUT, true).toBool();
}

void App::setShiftClickBreaksOut(bool on)
{
    QSettings().setValue(SETTINGS_SHIFT_CLICK_BREAKS_OUT, on);
}

void App::reattachContext(const QString &tabLabel)
{
    foreach (DetachedContext *dw, findChildren<DetachedContext *>())
        if (dw->centralWidget() != NULL && dw->centralWidget()->property("tabLabel").toString() == tabLabel)
        {
            dw->close();                // closing puts it back (slotReattachContext)
            showContext(tabLabel);
            return;
        }
}

void App::reattachAllContexts()
{
    foreach (DetachedContext *dw, findChildren<DetachedContext *>())
        if (dw->centralWidget() != NULL)
            dw->close();
    foreach (ViewerDock *pane, findChildren<ViewerDock *>())
        pane->putBack();
}

ViewerDock *App::focusedPane() const
{
    QWidget *focus = QApplication::focusWidget();
    if (focus == nullptr)
        return nullptr;
    foreach (ViewerDock *pane, findChildren<ViewerDock *>())
        if (!pane->isBrokenOut() && pane->isVisible() && (pane == focus || pane->isAncestorOf(focus)))
            return pane;
    return nullptr;
}

void App::slotDetachContext(int index)
{
    /* Get the widget that has been shift-clicked */
    QWidget *context = m_tab->widget(index);
    if (context == nullptr)         // no such tab (-1: a view without it)
        return;
    context->setProperty("tabIndex", index);
    context->setProperty("tabIcon", QVariant::fromValue(m_tab->tabIcon(index)));
    // m_tab->tabText() is empty under Icons-Only tab-label mode; tabData
    // (set once in addTab()) keeps the real label regardless of display mode.
    QString tabLabel = m_tab->tabBar()->tabData(index).toString();
    if (tabLabel.isEmpty())
        tabLabel = m_tab->tabText(index);
    context->setProperty("tabLabel", tabLabel);

    qDebug() << "[TabBreakOut] detaching" << context << "tab" << index;

    // Remove the tab-bar entry (the widget itself isn't deleted) — without
    // this, the tab strip is left with a dangling entry for a page that no
    // longer lives here once setCentralWidget() below reparents it out, and
    // m_tab's currentIndex/currentChanged (which the window title tracks)
    // never shifts to reflect what's actually still showing.
    m_tab->removeTab(index);
    fitTabLabels();     // one tab fewer: the others may have room for words
    updateWindowTitle();
    openContextWindow(context, tabLabel);
}

void App::copyLayoutReport()
{
    const QString text = LayoutDiagnostics::report(this);
    QGuiApplication::clipboard()->setText(text);
    if (statusBar() != nullptr)
        statusBar()->showMessage(tr("Layout report copied to the clipboard: paste it into your report"), 6000);
}

void App::reportBug()
{
    BugReportContext context;
    context.doc = m_doc;
    context.viewName = workspaceIsCustom() ? tr("%1 (Custom)").arg(workspaceViewName(m_workspaceView))
                                           : workspaceViewName(m_workspaceView);
    context.showPath = fileName();
    context.layoutReport = [this]() { return LayoutDiagnostics::report(this); };
    context.logLines = BugReportDialog::recentLogLines();
    BugReportDialog *dialog = new BugReportDialog(context, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->show();
}

void App::openContextWindow(QWidget *context, const QString &tabLabel)
{
    DetachedContext *detachedWindow = new DetachedContext(this);
    detachedWindow->setCentralWidget(context);
    detachedWindow->resize(800, 600);
    // Identify both the showfile and which tab this window holds — a
    // detached window otherwise carries no title at all.
    QString title(appTitle());
    if (fileName().isEmpty() == false)
        title += QString(" - ") + QDir::toNativeSeparators(fileName());
    else
        title += tr(" - New Workspace");
    title += QString(" - ") + tabLabel;
    detachedWindow->setWindowTitle(title);
    WindowSizeGuard::watch(detachedWindow);     // the Q178 #11 self-heal
    detachedWindow->show();
    context->show();
    // In front, not opened behind the main window (where it looks as if the
    // Shift-click did nothing).
    detachedWindow->raise();
    detachedWindow->activateWindow();

    connect(detachedWindow, SIGNAL(closing()),
            this, SLOT(slotReattachContext()));
}

void App::slotReattachContext()
{
    DetachedContext *window = qobject_cast<DetachedContext *>(sender());
    QWidget *context = window != nullptr ? window->centralWidget() : nullptr;
    if (context == nullptr)         // nothing in it to put back
        return;

    int tabIndex = context->property("tabIndex").toInt();
    QIcon tabIcon = context->property("tabIcon").value<QIcon>();
    QString tabLabel = context->property("tabLabel").toString();

    if (context->property("parked").toBool())
    {
        // It has no tab: put it away again until it is asked for
        context->setParent(this);
        context->hide();
        return;
    }

    // Its place in the view now (the view may have changed meanwhile).
    tabIndex = tabInsertIndex(tabLabel);
    qDebug() << "Reattaching context" << tabIndex << tabLabel << context;

    context->setParent(m_tab);
    m_tab->insertTab(tabIndex, context, tabIcon, tabLabel);
    // insertTab() creates a fresh tab-bar entry with no data of its own;
    // restore it so a later re-detach (or the window title) can still find
    // the real label under Icons-Only tab-label mode.
    m_tab->tabBar()->setTabData(tabIndex, tabLabel);
    applyTabLabelMode();
    updateWindowTitle();
}

/*****************************************************************************
 * Help action slots
 *****************************************************************************/

QString App::helpTopicFor(QWidget *w) const
{
    /* The nearest "helpTopic" up from what has focus -- a dialog, a view, a
       tab -- else, in the main window, the tab on screen. */
    for (QWidget *p = w; p != nullptr; p = p->parentWidget())
    {
        if (HelpBrowser *help = qobject_cast<HelpBrowser *>(p))
            return help->currentFile();
        const QVariant topic = p->property("helpTopic");
        if (topic.isValid() && !topic.toString().isEmpty())
            return topic.toString();
    }
    if (m_tab != nullptr && m_tab->currentWidget() != nullptr
        && (w == nullptr || w->window() == this))
    {
        const QVariant topic = m_tab->currentWidget()->property("helpTopic");
        if (topic.isValid())
            return topic.toString();
    }
    return QStringLiteral("getting-started.md");
}

void App::slotHelpContext()
{
    QWidget *w = QApplication::focusWidget();
    if (w == nullptr)
        w = QApplication::activeWindow();
    HelpBrowser::open(helpTopicFor(w));
}

void App::slotHelpIndex()
{
    QDesktopServices::openUrl(QUrl("https://docs.qlcplus.org/"));
}

void App::slotHelpAbout()
{
    AboutBox ab(this);
    ab.exec();
}

void App::showShowControlSettings()
{
    if (InputOutputManager::instance() == NULL || m_tab == NULL)
        return;
    // By label, so a Connections detached into its own window comes forward too.
    showContext(tr("Connections"));
    InputOutputManager::instance()->showShowControlPage();
}

void App::slotRecentFileClicked(QAction *recent)
{
    if (recent == NULL)
        return;

    QString recentAbsPath = recent->text();
    /* Gone, or a folder now: said before the save question, with Open… in
       its folder; the open show stays. */
    if (refuseShowPath(recentAbsPath))
        return;

    /* Check that the user is aware of losing previous changes */
    if (saveModifiedDoc(tr("Open Show")) == false)
    {
        /* Second thoughts... Cancel loading. */
        return;
    }

    /* Recovery copies beside it: offered before anything is cleared */
    QString recover;
    if (askAboutAutosave(recentAbsPath, &recover) == CancelOpen)
        return;

    m_workingDirectory = QFileInfo(recentAbsPath).absoluteDir();
    QSettings settings;
    settings.setValue(SETTINGS_WORKINGPATH, m_workingDirectory.absolutePath());
    // A show for a newer release: refused before the open one is cleared.
    if (refuseNewerShow(recover.isEmpty() ? recentAbsPath : recover))
        return;

    replaceOpenShow(recentAbsPath, recover);
}

/*****************************************************************************
 * Load & Save
 *****************************************************************************/

void App::setFileName(const QString& fileName)
{
    m_fileName = fileName;
    if (m_cueResume != nullptr)
        m_cueResume->setShowFile(fileName);
    if (m_hazardRecord != nullptr)
        m_hazardRecord->setShowFile(fileName);
    m_doc->outputRuleKeeper()->sentToday()->setShowFile(fileName);
    updateEarlierSavesMenu();
}

QString App::fileName() const
{
    return m_fileName;
}

/*****************************************************************************
 * Definitions a show needs, kept on this computer
 *****************************************************************************/

namespace
{
/** Letters and digits only, lower case: "PHS Chorus" ~ "PHS-Chorus-8". */
QString squash(const QString &s)
{
    QString out;
    for (const QChar &c : s)
        if (c.isLetterOrNumber())
            out += c.toLower();
    return out;
}

/** The online-only definition files that may be @p manufacturer @p model,
 *  by their names (what is in them cannot be read without fetching them). */
QStringList candidatesFor(const QString &manufacturer, const QString &model)
{
    QStringList out;
    const QString man = squash(manufacturer), mod = squash(model);
    foreach (const QString &path, QLCFile::skippedOnlineOnly())
    {
        if (!path.endsWith(QString(KExtFixture), Qt::CaseInsensitive))
            continue;
        const QString name = squash(QFileInfo(path).completeBaseName());
        if ((!mod.isEmpty() && name.contains(mod)) || (!man.isEmpty() && name.contains(man)))
            out << path;
    }
    return out;
}
}

QStringList App::fetchFromCloud(const QStringList &paths, QWidget *parent)
{
    QStringList fetched;
    if (paths.isEmpty())
        return fetched;
    QProgressDialog progress(parent != nullptr ? parent : this);
    progress.setWindowTitle(tr("Cloud storage"));
    progress.setCancelButtonText(tr("Skip"));
    progress.setRange(0, paths.size());
    progress.setMinimumDuration(0);
    progress.setWindowModality(Qt::ApplicationModal);
    for (int i = 0; i < paths.size(); ++i)
    {
        const QString path = paths.at(i);
        progress.setValue(i);
        progress.setLabelText(tr("Waiting for the cloud to send %1…\n(%2 of %3 -- Skip to go on without the rest)")
                                  .arg(QFileInfo(path).fileName()).arg(i + 1).arg(paths.size()));
        // Reading it is what makes the cloud send it -- in a thread, so a
        // cloud that never answers holds up nothing but this window.
        auto done = std::make_shared<std::atomic<bool> >(false);
        std::thread([path, done]() {
            QFile f(path);
            if (f.open(QIODevice::ReadOnly))
                f.readAll();
            done->store(true);
        }).detach();
        while (!done->load() && !progress.wasCanceled())
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        if (progress.wasCanceled())
            break;
        if (!QLCFile::isOnlineOnly(path))
        {
            fetched << path;
            QLCFile::forgetSkippedOnlineOnly(path);
        }
    }
    progress.setValue(paths.size());
    return fetched;
}

void App::prepareShowDefinitions(const QString &fileName)
{
    // The show itself first: not here, it cannot even be read.
    if (QLCFile::isOnlineOnly(fileName))
        fetchFromCloud(QStringList() << fileName, this);
    QFile f(fileName);
    if (QLCFile::isOnlineOnly(fileName) || !f.open(QIODevice::ReadOnly))
        return;
    const QString text = QString::fromUtf8(f.readAll());
    f.close();

    // What it names, and which of those are not to hand.
    static const QRegularExpression fixtureRe(
        QStringLiteral("<Fixture>\\s*<Manufacturer>([^<]*)</Manufacturer>\\s*<Model>([^<]*)</Model>"));
    QLCFixtureDefCache *defs = m_doc->fixtureDefCache();
    QList<QPair<QString, QString> > missing;
    QRegularExpressionMatchIterator it = fixtureRe.globalMatch(text);
    while (it.hasNext())
    {
        const QRegularExpressionMatch m = it.next();
        const QPair<QString, QString> fx(m.captured(1).trimmed(), m.captured(2).trimmed());
        if (fx.second == QString(KXMLFixtureGeneric) || fx.second == QString(KXMLFixtureRGBPanel)
            || missing.contains(fx) || defs->fixtureDef(fx.first, fx.second) != nullptr)
            continue;
        if (defs->loadFromShowCache(fx.first, fx.second))
            continue;                               // the copy kept for shows
        missing << fx;
    }
    if (missing.isEmpty())
        return;

    // Not here, not cached: the cloud copies that may be them.
    QStringList fetch;
    for (const auto &fx : missing)
        foreach (const QString &path, candidatesFor(fx.first, fx.second))
            if (!fetch.contains(path))
                fetch << path;
    foreach (const QString &path, fetchFromCloud(fetch, this))
        defs->loadQXF(path, true);
    // And keep them, so the next run of this show needs nothing remote.
    for (const auto &fx : missing)
        defs->cacheForShows(defs->fixtureDef(fx.first, fx.second));
}

void App::cacheShowDefinitions()
{
    QLCFixtureDefCache *defs = m_doc->fixtureDefCache();
    foreach (Fixture *fx, m_doc->fixtures())
        if (fx != nullptr && !fx->definitionUnavailable())
            defs->cacheForShows(fx->fixtureDef());
}

bool App::confirmSaveWithoutDefinitions()
{
    QStringList models;
    int count = 0;
    foreach (Fixture *fx, m_doc->fixtures())
    {
        if (fx == nullptr || !fx->definitionUnavailable())
            continue;
        ++count;
        const QString m = fx->unavailableManufacturer() + QLatin1Char(' ') + fx->unavailableModel();
        if (!models.contains(m))
            models << m;
    }
    if (count == 0)
        return true;
    return QMessageBox::warning(this, tr("Save"),
        tr("%n fixture(s) have no definition on this computer and are standing in as "
           "dimmers:\n\n%1\n\nThey are saved as what they really are -- their make, model "
           "and mode -- so nothing is lost. But until their definitions are back they "
           "cannot be programmed properly. Fetch them first (the footer's warning) if "
           "you can.\n\nSave anyway?", "", count).arg(models.join(QStringLiteral("\n"))),
        QMessageBox::Save | QMessageBox::Cancel, QMessageBox::Cancel) == QMessageBox::Save;
}

void App::recoverUnavailableDefinitions(QWidget *parent)
{
    QLCFixtureDefCache *defs = m_doc->fixtureDefCache();
    /* Copied into the user folder since qlcconsole started (a show brought
       to a new computer, its definitions after it): read the folder again. */
    defs->load(QLCFixtureDefCache::userDefinitionDirectory());
    QList<Fixture *> waiting;
    QStringList fetch;
    foreach (Fixture *fx, m_doc->fixtures())
    {
        if (fx == nullptr || !fx->definitionUnavailable())
            continue;
        waiting << fx;
        if (defs->fixtureDef(fx->unavailableManufacturer(), fx->unavailableModel()) != nullptr
            || defs->loadFromShowCache(fx->unavailableManufacturer(), fx->unavailableModel()))
            continue;
        foreach (const QString &path, candidatesFor(fx->unavailableManufacturer(), fx->unavailableModel()))
            if (!fetch.contains(path))
                fetch << path;
    }
    foreach (const QString &path, fetchFromCloud(fetch, parent))
        defs->loadQXF(path, true);

    // Each its own definition back -- where the mode is there and the
    // channel count is what it was patched as.
    int restored = 0;
    QStringList still;
    foreach (Fixture *fx, waiting)
    {
        QLCFixtureDef *def = defs->fixtureDef(fx->unavailableManufacturer(), fx->unavailableModel());
        QLCFixtureMode *mode = def != nullptr ? def->mode(fx->unavailableMode()) : nullptr;
        if (mode != nullptr && quint32(mode->channels().size()) == fx->channels())
        {
            defs->cacheForShows(def);
            fx->setFixtureDefinition(def, mode);
            ++restored;
        }
        else
            still << fx->name();
    }
    if (restored > 0)
        m_doc->setModified();
    AppUtil::updateFixtureReadiness(m_doc);
    QMessageBox::information(parent, tr("Definitions"),
        still.isEmpty() ? tr("%n fixture(s) have their definitions back.", "", restored)
                        : tr("%n fixture(s) have their definitions back; these still have none: %1", "", restored)
                              .arg(still.join(QStringLiteral(", "))));
}

QFile::FileError App::loadXML(const QString& fileName, const QString &asShow)
{
    QFile::FileError retval = QFile::NoError;

    if (fileName.isEmpty() == true)
        return QFile::OpenError;

    /* Read from fileName; the show it is (a recovered autosave is read from
       its own file beside Show.qlcc and is Show.qlcc). */
    const QString show = asShow.isEmpty() ? fileName : asShow;

    /* A show a newer release wrote for releases from MinVersion on, and
       this one is older: refused, saying which release it needs (Q419 C). */
    m_loadRefusal = QLCFile::showLoadRefusal(fileName);
    if (m_loadRefusal.isEmpty() && EarlierSave::of(show).isEmpty())
        m_loadRefusal = QLCFile::notAShow(fileName);    // by name, and which: -o, a page's upload
    if (!m_loadRefusal.isEmpty())
    {
        qWarning() << Q_FUNC_INFO << m_loadRefusal;
        return QFile::ReadError;
    }

    /* Before it is read: a version that comes in meanwhile counts as changed.
       A recovered autosave goes by the show it was made from, so one another
       computer saved since is not taken for the base of this work. */
    QByteArray onDisk = asShow.isEmpty() ? QByteArray() : RecoveryCopy::read(fileName).base;
    if (onDisk.isEmpty())
        onDisk = QLCFile::fingerprint(show);

    m_damagedFile.clear();
    /* A show opened from a file is the operator's, whatever came in over
       web access before it (Script programs, RC8) */
    m_doc->setLoadedFromWeb(false);

    /* The definitions and scripts the show carries, put in use before any of
       it loads: where this computer has none, or a different one, the show's
       own (docs/design/SHOW_EMBEDDING_DESIGN.md). Its folder's Fixtures/, EffectScripts/,
       RGBScripts/ and ChannelModifiers/ too, for what neither has. */
    if (m_doc->showEmbedding()->readWorkspace(fileName))
        m_doc->showEmbedding()->apply(QFileInfo(show).absolutePath());

    // Every definition it needs on this computer before it loads.
    prepareShowDefinitions(fileName);

    QXmlStreamReader *doc = QLCFile::getXMLReader(fileName);
    if (doc == NULL || doc->device() == NULL || doc->hasError())
    {
        qWarning() << Q_FUNC_INFO << "Unable to read from" << fileName;
        return QFile::ReadError;
    }

    while (!doc->atEnd())
    {
        if (doc->readNext() == QXmlStreamReader::DTD)
            break;
    }
    if (doc->hasError())
    {
        QLCFile::releaseXMLReader(doc);
        return QFile::ResourceError;
    }

    /* Set the workspace path before loading the new XML. In this way local files
       can be loaded even if the workspace file has been moved. The show's
       folder: an earlier save of it is read from one inside it. */
    m_doc->setWorkspacePath(QFileInfo(show).absolutePath());

    if (doc->dtdName() == KXMLQLCWorkspace)
    {
        // The main window is already up by the time a -o/--open workspace is
        // read, so a big file reads as a frozen app without this.
        createLoadProgressDialog(show);

        if (loadXML(*doc) == false)
        {
            retval = QFile::ReadError;
        }
        else
        {
            /* Cut short or not well formed (F2): opened as far as it could
               be read, which is what the user sees -- but the file is not
               saved over with less (slotFileSave() goes to Save As). */
            const bool damaged = doc->hasError();
            const qint64 damagedLine = doc->lineNumber();
            setFileName(show);
            noteShowOnDisk(show, onDisk);
            if (damaged)
                m_damagedFile = show;
            /* The venue it was last focused for, from the file beside it:
               applied over the show's own calibration, never into it. */
            m_doc->programmer()->venueCorrections()->setShowFile(show, true);
            // The room's own hazards too, when their spotters are in the part that is missing.
            if (m_doc->outputRuleKeeper()->spottersLost())
                m_doc->outputRuleKeeper()->spottersNotRead();
            const QString venuesWhy = m_doc->programmer()->venueCorrections()->unreadableWhy();
            if (!venuesWhy.isEmpty())
            {
                m_doc->appendToErrorLog(venuesWhy.toHtmlEscaped());
                AppUtil::updateLoadProblems(m_doc->errorLog());
            }
            updateVenueFooter();
            if (damaged && m_noGui == false)
            {
                QTimer::singleShot(0, this, [this, damagedLine]() {
                    QString said = tr("This show file is damaged or incomplete (line %1). It was opened "
                                      "as far as it could be read: what came after that point is missing.\n\n"
                                      "The original is kept as it is. Save asks for a new name; "
                                      "to replace the original, choose its name there.").arg(damagedLine);
                    const QString hazards = m_doc->outputRuleKeeper()->spottersLostText();
                    if (!hazards.isEmpty())
                        said += QStringLiteral("\n\n") + hazards;
                    if (!EarlierSave::of(m_fileName).isEmpty())
                        said += QStringLiteral("\n\n") + tr("The saves before it are in File ▸ Earlier Saves.");
                    QMessageBox::warning(this, tr("Damaged show file"), said);
                });
            }
            /* Which venue, asked only when it isn't clear (board Q294,
               revising Q129): see FocusCallsDialog::askVenueIfUnclear().
               Not modal, so it never holds up a show opened from the
               command line. */
            if (m_noGui == false)
                QTimer::singleShot(0, this, [this, show]() {
                    /* No venue file of its own, but one beside it for the
                       same show (an earlier version, a Finder copy): offered
                       (gap 8); else, an old venue confirmed. */
                    QString said;
                    FocusCallsDialog::askVenueIfUnclear(m_doc, this, show, &said);
                    if (!said.isEmpty() && statusBar() != nullptr)
                        statusBar()->showMessage(said, 8000);
                });
            retval = QFile::NoError;
            cacheShowDefinitions();     // the next run of it needs nothing remote

            // Tabs constructed before this load (e.g. the app's startup-active
            // tab, built during App::startup() — BEFORE a -o/--open command-line
            // workspace has actually loaded) captured an empty doc. Force a
            // refresh now that the doc is fully populated, same as the
            // "recent file" open path already does. Without this, a workspace
            // whose saved CurrentWindow is "Monitor" starts on a Lighting
            // Studio tab that was filled from the empty doc and never
            // refilled — trusses/fixtures silently missing despite loading
            // correctly into the doc (confirmed present in Fixture Manager,
            // whose tab is built lazily on first view and so isn't affected).
            slotLoadProgress(tr("Building views"), 0);
            // "Always start with the plot locked" (the user's): before the
            // Studio is built from the show, so it opens locked.
            Monitor::applyStartPlotLock(m_doc);
            updateOutputReadiness();
            if (m_inputNotices != nullptr)
                m_inputNotices->reset();
            if (FixtureManager::instance() != NULL)
                FixtureManager::instance()->updateView();
            if (Monitor::instance() != NULL)
                Monitor::instance()->updateView();

            /* Opened, not changed: after the views are built, not before.
               Building the plot gathers each truss, riser, tower and pipe
               with the fixtures rigged on it (MonitorGraphicsView::
               ensureTrussGroup() and the rest) and marks the show modified
               when the file had no such group yet -- derived again the same
               on every open, so not an edit. Before, a show saved without
               them (Office.qlcc) asked "Save changes?" on close and wrote
               an autosave at open (F3). Cues edited on the web and rebuilt
               as it opened are a change, though (settleOpenedShow()). */
            settleOpenedShow();

            /* Opened after a session that ended without closing it (a
               crash, a force-quit, the power): the Run tab offers the cue
               each list was on, as standby -- in Operate, never played. */
            if (m_cueResume != nullptr)
                m_cueResume->showOpened(show);
            noteWebPagesOpened();
            pointToCueResume();

            /* "Open this show in Operate" (Settings ▸ Operate & PIN): once
               it's up, as -p does (after startup's own Design). */
            if (m_doc->operateSettings()->openInOperate())
                QTimer::singleShot(0, this, [this]() {
                    if (m_doc->mode() == Doc::Design && m_doc->operateSettings()->openInOperate())
                        startInOperate();
                });
        }
    }
    else
    {
        retval = QFile::ReadError;
        qWarning() << Q_FUNC_INFO << fileName
                   << "is not a workspace file";
    }

    destroyLoadProgressDialog();

    QLCFile::releaseXMLReader(doc);

    return retval;
}

bool App::loadXML(QXmlStreamReader& doc, bool goToConsole, bool fromMemory)
{
    if (doc.readNextStartElement() == false)
        return false;

    // Either root (Q419 C): the newer one older builds refuse.
    if (!QLCFile::isWorkspaceRoot(doc.name()))
    {
        qWarning() << Q_FUNC_INFO << "Workspace node not found";
        return false;
    }
    m_showRootNew = doc.name() == QLCFile::newWorkspaceRoot();

    QString activeWindowName = doc.attributes().value(KXMLQLCWorkspaceWindow).toString();
    // The view it was saved in (absent: an older show; see below).
    const QString viewKey = doc.attributes().value(KXMLQLCWorkspaceView).toString();
    const QString tabsAttr = doc.attributes().value(QStringLiteral("Tabs")).toString();
    /* The features turned off (Q293); none named, every one is on, Blocking
       only if the show uses it (loaded(), below). Set now, before the show's
       parts are read, so nothing reads the last show's. */
    ShowFeatures::instance()->setFromAttributes(
        doc.attributes().value(QStringLiteral("FeaturesOff")).toString(),
        doc.attributes().value(QStringLiteral("FeaturesOn")).toString());
    /* Its level (Q249): absent is Standard. Put on the window with the
       view, below; no PIN unlock carries over from the last show (Q342). */
    {
        const QSignalBlocker quiet(ShowLevel::instance());
        ShowLevel::instance()->resetForShow();
        ShowLevel::instance()->setFromAttribute(doc.attributes().value(QStringLiteral("Level")).toString());
    }
    m_classicAllowed = false;
    m_loadedCreator.clear();
    m_upgradeOfferMade = false;
    m_convertedFrom.clear();
    if (m_conversionTour != nullptr)
        m_conversionTour->withdraw();       // it counted the last show
    m_showTreeNoticeDismissed = false;      // P45: back each time the show opens

    /* N2 (outputpatch.h): a legacy <Fixture> outside <Engine> marks one at
       a time -- one scope, so a non-network output is held once, after all
       of them, with every channel at safe (review 17). */
    InputOutputMap::ShowOnlyMarks showOnlyMarks(m_doc->inputOutputMap());
    while (doc.readNextStartElement())
    {
        if (doc.name() == KXMLQLCEngine)
        {
            m_doc->loadXML(doc);
        }
        else if (doc.name() == KXMLQLCVirtualConsole)
        {
            VirtualConsole::instance()->loadXML(doc);
        }
        else if (doc.name() == KXMLQLCSimpleDesk)
        {
            SimpleDesk::instance()->loadXML(doc);
        }
        else if (doc.name() == KXMLFixture)
        {
            /* Legacy support code, nowadays in Doc */
            Fixture::loader(doc, m_doc);
        }
        else if (doc.name() == KXMLQLCFunction)
        {
            /* Legacy support code, nowadays in Doc */
            Function::loader(doc, m_doc);
        }
        else if (doc.name() == KXMLQLCCreator)
        {
            /* Only who saved it: a show without a view opens in Classic QLC+
               when QLC+ saved it (defaultViewForLoadedShow()). */
            while (doc.readNextStartElement())
            {
                if (doc.name() == KXMLQLCCreatorName)
                    m_loadedCreator = doc.readElementText().trimmed();
                else
                    doc.skipCurrentElement();
            }
            /* And auto-open shutters for a show saved without it: on when
               qlcconsole saved it, off (as QLC+) otherwise. */
            m_doc->shutterAutoOpen()->setLoadingCreator(m_loadedCreator);
        }
        else if (doc.name() == KXMLShowEmbedded)
        {
            /* Read before anything else (App::loadXML(fileName)). */
            doc.skipCurrentElement();
        }
        else if (doc.name() == QLatin1String("AppState"))
        {
            // Defer restoring windows until after the full workspace is loaded
            // so that Monitor and tabs are fully initialised first.
            // Collect the state now and act after the while loop.
            while (doc.readNextStartElement())
            {
                // "MonitorWindow" (pre-tab-conversion files: Monitor was a
                // lazily-created standalone Qt::Window with its own open/
                // geometry persistence) is silently ignored now — Monitor is
                // a permanent tab like any other, always present, and if it
                // was detached into its own window that's already covered by
                // the generic "DetachedWindow" case below.
                if (doc.name() == QLatin1String("Viewer"))
                {
                    if (ShowManager::instance() != nullptr)
                        ShowManager::instance()->loadViewerState(doc.attributes());
                }
                else if (doc.name() == QLatin1String("DetachedWindow"))
                {
                    QString cls = doc.attributes().value("class").toString();
                    int tabIdx  = doc.attributes().value("tabIndex").toInt();
                    QByteArray geo = QByteArray::fromBase64(
                        doc.attributes().value("geometry").toLatin1());
                    // Find the view that matches the class name and detach
                    // it: a tab, or one the current view has put away (the
                    // show's own view is applied after this, below).
                    QList<QWidget *> candidates;
                    for (int t = 0; t < m_tab->count(); ++t)
                        candidates << m_tab->widget(t);
                    candidates << m_parkedContexts;
                    for (QWidget *w : candidates)
                    {
                        if (w && QString(w->metaObject()->className()) == cls)
                        {
                            const int t = m_tab->indexOf(w);
                            w->setProperty("tabIndex", tabIdx);
                            if (t >= 0)
                            {
                                w->setProperty("tabIcon",  QVariant::fromValue(m_tab->tabIcon(t)));
                                w->setProperty("tabLabel", m_tab->tabBar()->tabData(t).toString());
                                // Without this, the tab strip is left with a
                                // dangling entry for a page that no longer
                                // lives there once setCentralWidget() below
                                // reparents it out (same fix as the
                                // interactive detach in slotDetachContext()).
                                m_tab->removeTab(t);
                            }
                            /* In a window of its own already, and put away by
                               the view: that window. A second one took the
                               page out of it and left it up, empty. */
                            DetachedContext *dw = nullptr;
                            foreach (DetachedContext *up, findChildren<DetachedContext *>())
                                if (up->centralWidget() == w)
                                    dw = up;
                            if (dw == nullptr)
                            {
                                dw = new DetachedContext(this);
                                dw->setCentralWidget(w);
                                connect(dw, SIGNAL(closing()), this, SLOT(slotReattachContext()));
                            }
                            if (!geo.isEmpty())
                                dw->restoreGeometry(geo);
                            else
                                dw->resize(800, 600);
                            // Saved geometry can be from a different machine's
                            // screen layout entirely (this is per-workspace-file
                            // state, unlike the main window's local QSettings),
                            // or restoreGeometry() above can have silently failed
                            // outright (Qt version/format mismatch) and left a
                            // tiny construction-time default -- fix up either way.
                            AppUtil::ensureWindowOnScreen(dw);
                            dw->show();
                            w->show();
                            break;
                        }
                    }
                }
                doc.skipCurrentElement();
            }
        }
        else
        {
            qWarning() << Q_FUNC_INFO << "Unknown Workspace tag:" << doc.name();
            doc.skipCurrentElement();
        }
    }

    ShowFeatures::instance()->loaded(m_doc);

    /* The show's view (View ▸ Workspace), before the tab it was saved on is
       brought forward. Not saved with one: an old QLC+ show opens in
       Classic QLC+, anything else in qlcconsole. */
    {
        bool known = false;
        WorkspaceView view = workspaceViewFromKey(viewKey, &known);
        if (!known)
            view = defaultViewForLoadedShow();
        m_customTabs.clear();
        m_putAwayCustom = PutAwayCustom();
        const QStringList all = workspaceViewTabs(EverythingView), keys = tabKeys();
        foreach (const QString &k, tabsAttr.split(QLatin1Char('|'), Qt::SkipEmptyParts))
            if (keys.contains(k))
                m_customTabs << all.at(keys.indexOf(k));
        setWorkspaceView(view, false);
        if (!m_customTabs.isEmpty())
        {
            const QStringList loaded = m_customTabs;
            m_customTabs.clear();
            setCustomTabs(loaded, false);
        }
    }
    /* The level was set with changed() blocked (above): say it now, with
       the view on the window, so a show saved at Student opens with the
       Student cue page and stage pane, not Standard's (2026-12-20 pass). */
    ShowLevel::instance()->announceLoaded();

    if (goToConsole == true)
        // Force the active window to be Virtual Console
        setActiveWindow(VirtualConsole::staticMetaObject.className());
    else
        // Set the active window to what was saved in the workspace file
        setActiveWindow(activeWindowName);

    applyUnitPreference(true);

    // Perform post-load operations
    VirtualConsole::instance()->postLoad();
    updateShowTreeNotice();
    // RC8: a fixture drawn from the show's own, different definition: said
    // once as the show opens (never switched by itself).
    if (fromMemory == false)
        noticeDifferingDefinitions();
    // Cues edited on the web, rebuilt or not (a damaged file), however the
    // show came (a file, web access): after the definitions' notice.
    noticeWebEditsRebuilt();

    /* Cut short or not well formed, wherever it was (the Engine says so
       itself; the Virtual Console and the rest after it do not). */
    if (doc.hasError())
    {
        qWarning() << Q_FUNC_INFO << "XML error at line" << doc.lineNumber() << ":" << doc.errorString();
        m_doc->appendToErrorLog(Doc::damagedFileMessage(doc));
    }

    /* What went wrong loading it: in the footer with every other problem,
       where it stays until it is fixed -- not a dialog seen once and gone
       (CONSOLIDATION_REVIEW #5). Missing definitions are left out here: the
       footer lists those fixtures already, with a fix. */
    if (fromMemory == false)
        AppUtil::updateLoadProblems(m_doc->errorLog());

    m_doc->inputOutputMap()->startUniverses();
    keepKeyboardOnPageSoon();

    return true;
}

QString App::newRootReason() const
{
    // Said one way everywhere (Q421 B).
    return tr("it has hazards that need their spotters");
}

bool App::refuseNewerShow(const QString &fileName)
{
    /* Before anything is cleared (review N2): the show on the desk stays. No
       show at all the same -- but one with earlier saves goes on, to where
       the newest of them is offered (loadShowFile()). */
    QString why = QLCFile::showLoadRefusal(fileName);
    if (why.isEmpty() && EarlierSave::of(fileName).isEmpty())
        why = QLCFile::notAShow(fileName);
    if (why.isEmpty())
        return false;
    qWarning() << Q_FUNC_INFO << why;
    if (m_noGui)
        m_loadRefusal = why;
    else
        QMessageBox::warning(this, tr("Open Show"), why);
    return true;
}

bool App::writeShowRoot(QXmlStreamWriter &doc) const
{
    const OutputRuleKeeper *k = m_doc != nullptr ? m_doc->outputRuleKeeper() : nullptr;
    const bool newRoot = k != nullptr && !k->hazardsOlderBuildsCannotHonour().isEmpty();
    doc.writeStartElement(newRoot ? QLCFile::newWorkspaceRoot() : KXMLQLCWorkspace);
    doc.writeAttribute("xmlns", QString("%1%2").arg(KXMLQLCplusNamespace).arg(KXMLQLCWorkspace));
    if (newRoot)
        doc.writeAttribute(QLCFile::minVersionAttribute(), QLCFile::newWorkspaceMinVersion());
    return newRoot;
}

void App::writeShowAttributes(QXmlStreamWriter &doc) const
{
    /* Currently active window */
    QWidget* widget = m_tab->currentWidget();
    if (widget != NULL)
        doc.writeAttribute(KXMLQLCWorkspaceWindow, QString(widget->metaObject()->className()));
    /* The view it is shown in (View ▸ Workspace). An attribute, which QLC+
       and older qlcconsole builds read past. */
    doc.writeAttribute(KXMLQLCWorkspaceView, workspaceViewKey(m_workspaceView));
    if (!m_customTabs.isEmpty())
    {
        // View ▸ Workspace ▸ Custom…: English keys in Everything's order's names.
        const QStringList all = workspaceViewTabs(EverythingView), keys = tabKeys();
        QStringList out;
        foreach (const QString &t, m_customTabs)
            out << keys.value(all.indexOf(t));
        doc.writeAttribute(QStringLiteral("Tabs"), out.join(QLatin1Char('|')));
    }
    /* View ▸ Workspace ▸ Custom…: the features turned off, by key; an older reader
       (and this one, for a feature it doesn't know) skips it. */
    if (const QString off = ShowFeatures::instance()->offAttribute(m_doc); !off.isEmpty())
        doc.writeAttribute(QStringLiteral("FeaturesOff"), off);
    if (const QString on = ShowFeatures::instance()->onAttribute(m_doc); !on.isEmpty())
        doc.writeAttribute(QStringLiteral("FeaturesOn"), on);
    /* The level saved in the show (never a Teaching session's raise);
       nothing at Standard, so an untouched show's file does not change.
       QLC+ 4 reads past it. A handout writes its own (Make Student Handout). */
    {
        const QString level = m_levelSaveOverride >= 0
            ? (m_levelSaveOverride == ShowLevel::Standard ? QString()
                                                          : ShowLevel::key(ShowLevel::Level(m_levelSaveOverride)))
            : ShowLevel::instance()->attribute();
        if (!level.isEmpty())
            doc.writeAttribute(QStringLiteral("Level"), level);
    }
}

/* A show is written to memory first, where QXmlStreamWriter::hasError() can
   mean one thing: a character XML can't hold (the vertical tab of a name
   pasted from Word), which it leaves out. All the rest is there, so it is no
   reason not to save: taken for a full disk, it kept the show from ever being
   saved again, and from having a recovery copy. */
static const char *const KLeftOut = "has a name or note with a character no file can hold; saved without that character";

QFile::FileError App::saveXML(const QString& fileName, bool autosave)
{
    /* A save (not an autosave or a copy) makes this file the show, so its
       folder is the show's folder already while it is written: what the
       show keeps beside it (truss and tower pictures, images/) goes there,
       and its paths are relative to there -- not to the folder of the file
       it was opened from (Save As to another folder, C3). Put back if the
       save fails. */
    const QString previousWorkspacePath = m_doc->workspacePath();
    bool saved = false;
    const auto restorePath = qScopeGuard([&]() {
        if (!autosave && !saved)
            m_doc->setWorkspacePath(previousWorkspacePath);
    });
    if (!autosave)
        m_doc->setWorkspacePath(QFileInfo(fileName).absolutePath());

    QString keptOther;      // the other computer's version, kept under this name
    /* Written beside the show under a name of its own, and put in its place in
       one step: removed first and renamed after, a crash between the two, or
       two apps saving at once with one temporary name, left no show at all. */
    QSaveFile file(fileName);
    if (file.open(QIODevice::WriteOnly) == false)
        return file.error();

    QByteArray xml;
    QBuffer buffer(&xml);
    buffer.open(QIODevice::WriteOnly);
    QXmlStreamWriter doc(&buffer);
    doc.setAutoFormatting(true);
    doc.setAutoFormattingIndent(1);

    doc.writeStartDocument();
    doc.writeDTD(QString("<!DOCTYPE %1>").arg(KXMLQLCWorkspace));

    /* Board Q419 C: a show older qlcconsole builds cannot honour (a Running
       hazard armed from a phone) gets a root they refuse, and the release
       it needs; every other show the root it always had. */
    const bool newRoot = writeShowRoot(doc);
    writeShowAttributes(doc);

    doc.writeStartElement(KXMLQLCCreator);
    doc.writeTextElement(KXMLQLCCreatorName, APPNAME);
    doc.writeTextElement(KXMLQLCCreatorVersion, APPVERSION);
    doc.writeTextElement(KXMLQLCCreatorAuthor, QLCFile::currentUserName());
    doc.writeEndElement(); // close KXMLQLCCreator

    /* What the show uses that is not part of the app, carried in it: the
       version in use, never quietly this computer's. A .qlcc only -- a .qxw
       stays as QLC+ can read it. Before <Engine>, so it is read first. */
    if (ShowEmbedding::embedsIn(fileName))
    {
        m_doc->showEmbedding()->collect();
        m_doc->showEmbedding()->saveXML(&doc);
    }

    /* Write engine components to the XML document; a .qxw as QLC+ 4 can
       read it (the Inventory's fixtures apart) */
    m_doc->saveXML(&doc, !ShowEmbedding::embedsIn(fileName));

    /* Write virtual console to the XML document */
    VirtualConsole::instance()->saveXML(&doc);

    /* Write Simple Desk to the XML document */
    SimpleDesk::instance()->saveXML(&doc);

    /* Write open window state */
    doc.writeStartElement("AppState");
    // Monitor is a permanent tab now (see App::init()), not a lazily-shown
    // standalone window — its own "MonitorWindow" persistence is retired;
    // if it's currently detached, the DetachedWindow loop below already
    // captures it like any other tab (its className is "Monitor").
    const QList<DetachedContext*> detached = findChildren<DetachedContext*>();
    for (DetachedContext *dw : detached)
    {
        QWidget *ctx = dw->centralWidget();
        if (!ctx) continue;
        doc.writeStartElement("DetachedWindow");
        doc.writeAttribute("class", QString(ctx->metaObject()->className()));
        doc.writeAttribute("tabIndex", QString::number(ctx->property("tabIndex").toInt()));
        doc.writeAttribute("geometry",
            QString::fromLatin1(dw->saveGeometry().toBase64()));
        doc.writeEndElement();
    }
    /* The Shows viewer: on show, its height, in its own window and where
       (per show, as the windows above). Older builds read past it. */
    if (ShowManager::instance() != nullptr)
        ShowManager::instance()->saveViewerState(&doc);
    doc.writeEndElement(); // AppState

    doc.writeEndElement(); // close KXMLQLCWorkspace

    /* End the document and close all the open elements */
    doc.writeEndDocument();
    buffer.close();
    // A short write (a full disk, a volume gone) must never replace the
    // show it was to replace: the old file stays, and the save says so.
    if (doc.hasError())
        qWarning() << fileName << KLeftOut;
    if (!writtenWhole(&file, xml))
    {
        qWarning() << "Could not write" << fileName << "-" << file.errorString() << "; kept as it was";
        return QFile::WriteError;
    }

    /* Another computer's version of the show came in since it was opened
       here (a synced folder keeps no old ones): never written over. Looked
       at now, not before the long write. Replace keeps it beside the show. */
    if (!autosave && fileName == m_fileName && showChangedOnDisk())
    {
        const QString aside = QLCFile::otherCopyName(fileName);
        if (!m_replaceChanged || !QFile::copy(fileName, aside))
        {
            qWarning() << "Not saved:" << fileName << "was changed elsewhere since it was opened";
            return QFile::WriteError;
        }
        qDebug() << "Changed elsewhere; that version kept as" << aside;
        keptOther = QFileInfo(aside).fileName();
    }
    const QByteArray writtenFingerprint = autosave ? QByteArray() : QLCFile::fingerprintOf(xml);

    /* The save this one replaces stays, with the nine before it: the way back
       from a bad one. What can't be kept never holds up the save; said once. */
    QString notKept;
    const bool kept = autosave || !keptOther.isEmpty()
                      || EarlierSave::keep(fileName, xml, m_wantedSave, &notKept);

    // This file only reaches the disk first (QSaveFile's fsync): a global
    // sync() blocks the UI for seconds on a slow or external volume.
    if (!file.commit())
    {
        qWarning() << "Could not replace" << fileName << "-" << file.errorString();
        return file.error() == QFile::NoError ? QFile::WriteError : file.error();
    }

    if (!autosave)
    {
        /* Set the file name for the current Doc instance and
           set it also in an unmodified state. */
        setFileName(fileName);
        noteShowOnDisk(fileName, writtenFingerprint);
        // Saved whole, wherever the user chose: no longer the damaged file.
        m_damagedFile.clear();
        // Saved here with its web pages on: opening it starts them, as chosen.
        if (m_doc->webAccess()->isEnabled())
            WebPagesHere::remember(fileName);
        // Saved under a new name: its venues go with it.
        m_doc->programmer()->venueCorrections()->setShowFile(fileName, false);
        m_doc->resetModified();
        /* A hazard's pin in a venue's stored copy that could not be written
           beside the show: the show stays modified now, so a Close's Save
           finds it unsaved and the close is stopped (said in the hazard log). */
        if (m_doc->programmer()->venueCorrections()->hasUnsavedRewrites())
            m_doc->setModified();
        cacheShowDefinitions();     // what it uses, kept on this computer
        /* The first save that gives the show the newer root says so, once
           (Q419 C); a show back on the usual root is quiet. A .qxw on it --
           the file type for QLC+ 4 -- says so every time (review S3). */
        if (newRoot && !ShowEmbedding::embedsIn(fileName))
            showViewNotice(tr("QLC+ 4 can't open this .qxw, nor can qlcconsole before %1: %2.")
                               .arg(QLCFile::newWorkspaceSince(), newRootReason()),
                           QString(), nullptr);
        else if (newRoot && !m_showRootNew)
            showViewNotice(tr("Older qlcconsole versions can't open this show: %1.").arg(newRootReason()),
                           QString(), nullptr);
        m_showRootNew = newRoot;
        // The earlier save that was open is the show now.
        if (!m_openedSave.isEmpty() && m_viewNoticeText != nullptr && m_viewNoticeText->text() == m_openedSaveSaid)
            hideViewNotice();
        m_openedSave.clear();
        if (!keptOther.isEmpty())
            showViewNotice(tr("Saved. The other computer's version is kept beside the show as %1.").arg(keptOther),
                           QString(), nullptr);
        else if (!kept && !m_saveNotKeptSaid)
            showViewNotice(tr("Saved. The save it replaced could not be put in File ▸ Earlier Saves: %1").arg(notKept),
                           QString(), nullptr);
        m_saveNotKeptSaid = !kept;
        updateEarlierSavesMenu();
    }

    saved = true;
    /* Hazards left on the Board operator alone keep the usual root, so
       0.5.0-0.5.2 -- and QLC+ 4, for a .qxw -- open the show and have no
       hazard arming (Q421 B): said once a session. Said last, or folded
       into the .qxw notice, so nothing covers it before it is read (Q1). */
    QString ungated;
    if (!autosave && !newRoot && !m_ungatedWarned && m_doc->outputRuleKeeper() != nullptr
        && m_doc->outputRuleKeeper()->hasHazards())
        ungated = ShowEmbedding::embedsIn(fileName)
                      ? tr("qlcconsole 0.5.2 and older open this show and play its hazards on their cues with no "
                           "hold or arm.")
                      : tr("QLC+ 4 and qlcconsole 0.5.2 and older open this show and play its hazards on their "
                           "cues with no hold or arm.");
    /* A .qxw for QLC+ 4: what it will leave out, said once, after the save
       is done -- never in its way. Not for a show on the newer root: neither
       QLC+ 4 nor an older qlcconsole opens it at all (Q419 C). */
    const bool stock = !autosave && !newRoot && noticeStockLosses(fileName, ungated);
    if (!ungated.isEmpty())
    {
        if (!stock)
            showViewNotice(ungated, QString(), nullptr);
        m_ungatedWarned = true;
    }
    return QFile::NoError;
}

QWidget *App::openOnTop()
{
    if (QWidget *menu = QApplication::activePopupWidget())
        return menu;
    return dialogOnTop();
}

QWidget *App::dialogOnTop()
{
    if (QWidget *dialog = QApplication::activeModalWidget())
        return dialog;
    // Not modal, yet what opened it waits for it (Fixture Properties).
    for (QWidget *w : QApplication::topLevelWidgets())
        if (w->isVisible() && w->property("ownLoop").toBool())
            return w;
    return nullptr;
}

bool App::anythingOpen() const
{
    /* The loop level: 1 is the app's own. Above it something is open, or was
       just shut and what opened it has yet to carry on. */
    return m_startupWindow != nullptr || m_loadProgressDialog != nullptr || m_doc->loadStatus() == Doc::Loading
           || openOnTop() != nullptr || QThread::currentThread()->loopLevel() > 1;
}

void App::openWaitingShow()
{
    if (m_waitingShow.isEmpty())
        return;
    if (anythingOpen())
    {
        if (m_waitingShowClock.elapsed() > 30000)
        {
            m_waitingShow.clear();
            showViewNotice(tr("A show was sent from the web page, but it could not be opened over what is open here. "
                              "Close it, then send the show again."), QString(), nullptr);
            return;
        }
        // As Escape does: what opened it ends as cancelled. A long job is waited for.
        QWidget *w = openOnTop();
        if (w != nullptr && qobject_cast<QProgressDialog *>(w) == nullptr)
            w->close();
        QTimer::singleShot(50, this, &App::openWaitingShow);
        return;
    }
    const QString xml = m_waitingShow;
    m_waitingShow.clear();
    slotLoadDocFromMemory(xml);
}

void App::slotLoadDocFromMemory(QString xmlData)
{
    if (xmlData.isEmpty())
        return;

    QBuffer databuf;
    databuf.setData(xmlData.simplified().toUtf8());
    /* A show for a newer release: refused before anything is cleared (the
       review of Q419 C, S2) -- the show on the desk stays. */
    {
        const QString why = QLCFile::showDataRefusal(databuf.data());
        if (!why.isEmpty())
        {
            qWarning() << Q_FUNC_INFO << why << ": the show is left as it was";
            m_loadRefusal = why;
            showViewNotice(why, QString(), nullptr);
            return;
        }
    }
    databuf.open(QIODevice::ReadOnly | QIODevice::Text);

    //qDebug() << "Buffer data:" << databuf.data();
    QXmlStreamReader doc(&databuf);

    if (doc.hasError())
    {
        qWarning() << Q_FUNC_INFO << "Unable to read from XML in memory";
        return;
    }

    while (!doc.atEnd())
    {
        if (doc.readNext() == QXmlStreamReader::DTD)
            break;
    }
    if (doc.hasError())
    {
        qWarning() << Q_FUNC_INFO << "XML has errors:" << doc.errorString() << ": the show is left as it was";
        return;
    }

    if (doc.dtdName() != KXMLQLCWorkspace)
    {
        qWarning() << Q_FUNC_INFO << "XML doesn't have a Workspace tag: the show is left as it was";
        return;
    }

    /* Never from under a menu, a dialog or a load in progress: each has the
       show's fixtures, functions and rows in hand, and went on with them
       after they were deleted. */
    if (anythingOpen())
    {
        const bool waiting = !m_waitingShow.isEmpty();
        m_waitingShow = xmlData;
        if (!waiting)
        {
            m_waitingShowClock.start();
            openWaitingShow();
        }
        return;
    }

    /* Only now that it is a show: the open one used to be cleared before
       anything was read, so a file that was not a show emptied the console */
    clearDocument();

    /* A show from web access is never trusted to run programs (RC8) */
    m_doc->setLoadedFromWeb(true);

    loadXML(doc, true, true);
}

void App::slotSaveAutostart(QString fileName)
{
    /* Set the workspace path before saving the new XML. In this way local files
       can be loaded even if the workspace file will be moved */
    m_doc->setWorkspacePath(QFileInfo(fileName).absolutePath());

    /* Save the document and set workspace name */
    QFile::FileError error = saveXML(fileName);
    handleFileError(error);
}

/*****************************************************************************
 * Autosave
 *****************************************************************************/

void App::initAutosave()
{
    QSettings settings;

    // Load autosave settings
    m_autosaveEnabled = settings.value(SETTINGS_AUTOSAVE_ENABLED, true).toBool();
    m_autosaveInterval = settings.value(SETTINGS_AUTOSAVE_INTERVAL, DEFAULT_AUTOSAVE_INTERVAL).toInt();

    // Create autosave timer
    m_autosaveTimer = new QTimer(this);
    connect(m_autosaveTimer, SIGNAL(timeout()), this, SLOT(slotAutosave()));

    // The show changed by another computer while it is open: said early, not only at Save.
    m_diskTimer = new QTimer(this);
    connect(m_diskTimer, &QTimer::timeout, this, &App::slotLookForOtherChanges);
    m_diskTimer->start(DISK_LOOK_MS);

    // Start timer if enabled
    if (m_autosaveEnabled && m_autosaveInterval > 0)
    {
        m_autosaveTimer->start(m_autosaveInterval * 60 * 1000);  // Convert minutes to ms
        qDebug() << "[Autosave] Enabled with interval of" << m_autosaveInterval << "minutes";
    }

    // Check for recovery file
    checkAutosaveRecovery();
}

bool App::isAutosaveEnabled() const
{
    return m_autosaveEnabled;
}

void App::setAutosaveEnabled(bool enable)
{
    m_autosaveEnabled = enable;

    QSettings settings;
    settings.setValue(SETTINGS_AUTOSAVE_ENABLED, enable);

    if (enable && m_autosaveInterval > 0)
    {
        m_autosaveTimer->start(m_autosaveInterval * 60 * 1000);
        qDebug() << "[Autosave] Enabled with interval of" << m_autosaveInterval << "minutes";
    }
    else
    {
        m_autosaveTimer->stop();
        m_lastAutosaveTime.clear();
        qDebug() << "[Autosave] Disabled";
    }

    updateStatusBar();
}

int App::autosaveInterval() const
{
    return m_autosaveInterval;
}

void App::setAutosaveInterval(int minutes)
{
    if (minutes < 1)
        minutes = 1;  // Minimum 1 minute

    m_autosaveInterval = minutes;

    QSettings settings;
    settings.setValue(SETTINGS_AUTOSAVE_INTERVAL, minutes);

    // Restart timer with new interval if enabled
    if (m_autosaveEnabled)
    {
        m_autosaveTimer->start(m_autosaveInterval * 60 * 1000);
        qDebug() << "[Autosave] Interval changed to" << minutes << "minutes";
    }
}

/*****************************************************************************
 * Tab label mode
 *****************************************************************************/

int App::tabLabelMode() const
{
    return m_tabLabelMode;
}

void App::setTabLabelMode(int mode)
{
    if (m_tabLabelMode == mode)
        return;
    m_tabLabelMode = mode;
    QSettings settings;
    settings.setValue(SETTINGS_TAB_LABEL_MODE, mode);
    applyTabLabelMode();
}

QString App::tabShortLabel(const QString &label) const
{
    /* decided: I/O, Studio, Console, Desk, Tree; the rest are short already. */
    if (label == tr("Connections"))     return tr("I/O");
    if (label == tr("Lighting Studio")) return tr("Studio");
    if (label == tr("Virtual Console")) return tr("Console");
    if (label == tr("Simple Desk"))     return tr("Desk");
    if (label == tr("Show Tree"))       return tr("Tree");
    return tabDisplayLabel(label);      // Timeline, not the Shows it is underneath
}

void App::changeEvent(QEvent *event)
{
    QMainWindow::changeEvent(event);
    if (event->type() == QEvent::LanguageChange && m_tab != NULL)
        applyTabLabelMode();
}

void App::fitTabLabels()
{
    if (!m_tab || m_fittingTabs || m_tabLabelMode != TabAuto)
        return;
    m_fittingTabs = true;
    QTabBar *bar = m_tab->tabBar();
    const int count = m_tab->count();
    /* Room: the strip's own row, less any corner widgets beside it. */
    int room = m_tab->width();
    if (QWidget *c = m_tab->cornerWidget(Qt::TopLeftCorner))
        room -= c->isVisible() ? c->width() : 0;
    if (QWidget *c = m_tab->cornerWidget(Qt::TopRightCorner))
        room -= c->isVisible() ? c->width() : 0;

    /* Ten icons fit even the window's minimum: the strip holds the window
       at least that wide (not left to whatever page happens to be widest).
       Measured again only when the tabs change. */
    QStringList tabKeys;
    for (int i = 0; i < count; ++i)
        tabKeys << bar->tabData(i).toString();
    const QString key = tabKeys.join(QLatin1Char('|'));
    if (key != m_iconStripKey)
    {
        m_iconStripKey = key;
        for (int i = 0; i < count; ++i)
            m_tab->setTabText(i, QString());
        setTabsCompact(true);
        bar->updateGeometry();
        int need = bar->sizeHint().width();
        for (Qt::Corner corner : { Qt::TopLeftCorner, Qt::TopRightCorner })
            if (QWidget *c = m_tab->cornerWidget(corner))
                need += c->isVisible() ? c->sizeHint().width() : 0;
        m_tab->setMinimumWidth(need);
    }

    /* The words are measured with the tabs' usual padding; only the icons
       step uses the tight padding. */
    setTabsCompact(false);
    int fit = TabFitIcons;
    for (int step = TabFitFull; step <= TabFitIcons; ++step)
    {
        for (int i = 0; i < count; ++i)
        {
            int o = -1;
            for (int k = 0; k < m_tabOriginals.size() && o < 0; ++k)
                if (m_tabOriginals.at(k).first == bar->tabData(i).toString())
                    o = k;
            if (o < 0)
                continue;
            const QString full = tabDisplayLabel(m_tabOriginals.at(o).first);
            m_tab->setTabIcon(i, m_tabOriginals.at(o).second);
            m_tab->setTabText(i, step == TabFitFull ? full
                                 : step == TabFitShort ? tabShortLabel(m_tabOriginals.at(o).first)
                                 : QString());
        }
        bar->updateGeometry();
        if (step == TabFitIcons || bar->sizeHint().width() <= room)
        {
            fit = step;
            break;
        }
        /* The short names a few pixels over: the tight padding keeps the
           words rather than dropping to bare icons. */
        if (step == TabFitShort)
        {
            setTabsCompact(true);
            bar->updateGeometry();
            if (bar->sizeHint().width() <= room)
            {
                fit = step;
                break;
            }
            setTabsCompact(false);
        }
    }
    m_tabFit = fit;
    setTabsCompact(fit == TabFitIcons || (fit == TabFitShort && m_tabsCompact));
    m_fittingTabs = false;
}

void App::setTabsCompact(bool compact)
{
    if (m_tabsCompact == compact || !m_tab)
        return;
    m_tabsCompact = compact;
    /* On the strip itself, over the window's chrome QSS (default.qss gives
       a tab 12px each side). */
    m_tab->tabBar()->setStyleSheet(compact
        ? QStringLiteral("QTabBar::tab { padding: 6px 1px; }") : QString());
    m_tab->tabBar()->updateGeometry();
}

void App::applyTabLabelMode()
{
    if (!m_tab)
        return;
    const int count = m_tab->count();
    /* Narrower than its tabs, the strip scrolls and Qt's minimum for the
       window follows the tabs' text. Auto sizes the tabs to the window, so
       let the strip shrink with it. */
    m_tab->tabBar()->setUsesScrollButtons(true);
    m_tab->tabBar()->setElideMode(Qt::ElideNone);
    if (m_tabLabelMode != TabAuto)
    {
        m_tabFit = TabFitFull;
        setTabsCompact(false);
    }
    for (int i = 0; i < count; ++i)
    {
        /* By the tab's own label, not its place: with a view put away or in
           a window of its own, the places no longer line up. */
        int o = -1;
        for (int k = 0; k < m_tabOriginals.size() && o < 0; ++k)
            if (m_tabOriginals.at(k).first == m_tab->tabBar()->tabData(i).toString())
                o = k;
        if (o < 0)
            continue;
        /* Operate, or the show's own lock, holds the patch: those two tabs
           wear a lock (PatchLock). */
        const bool patchTab = PatchLock::isPatchLocked(m_doc)
                              && (m_tabOriginals.at(o).first == tr("Connections")
                                  || m_tabOriginals.at(o).first == tr("Fixtures"));
        const QString origText = (patchTab ? QString::fromUtf8("\xF0\x9F\x94\x92 ") : QString())
                                 + tabDisplayLabel(m_tabOriginals.at(o).first);
        const QIcon origIcon = patchTab ? PatchLock::lockedIcon(m_tabOriginals.at(o).second)
                                        : m_tabOriginals.at(o).second;
        /* Whatever it shows, the tooltip names the tab in full -- and says
           what is in it where the name alone doesn't (Q266). */
        m_tab->setTabToolTip(i, tabToolTipText(m_tabOriginals.at(o).first));
        switch (m_tabLabelMode)
        {
        case TabIconOnly:
            m_tab->setTabText(i, QString());
            m_tab->setTabIcon(i, origIcon);
            break;
        case TabTextOnly:
            m_tab->setTabText(i, origText);
            m_tab->setTabIcon(i, QIcon());
            break;
        default: // TabIconAndText, TabAuto (fitTabLabels() below)
            m_tab->setTabText(i, origText);
            m_tab->setTabIcon(i, origIcon);
            break;
        }
    }
    fitTabLabels();

    // The same mode for the show controls (Design | Operate stays words).
    if (m_showControls != NULL)
        m_showControls->setLabelMode(m_tabLabelMode);

    // Keep the 2D monitor window's toolbars in sync if it is open.
    if (Monitor::instance() != NULL)
        Monitor::instance()->applyToolbarLabelMode();

    // Same for each manager's own toolbar — previously only the main
    // window's toolbar/tab bar (above) honored this setting; every
    // per-manager toolbar was stuck on Qt's default (icons only) regardless.
    if (FixtureManager::instance() != NULL)
        FixtureManager::instance()->applyToolbarLabelMode();
    if (FunctionManager::instance() != NULL)
        FunctionManager::instance()->applyToolbarLabelMode();
    if (InputOutputManager::instance() != NULL)
        InputOutputManager::instance()->applyToolbarLabelMode();
    if (VirtualConsole::instance() != NULL)
        VirtualConsole::instance()->applyToolbarLabelMode();
    if (ShowManager::instance() != NULL)
        ShowManager::instance()->applyToolbarLabelMode();
    if (ProgrammingManager *pm = findChild<ProgrammingManager *>())
        pm->applyToolbarLabelMode();

    // A tab's tools in the top bar keep their words beside the icons there,
    // whatever the tab just set.
    if (m_mainBar != NULL)
        m_mainBar->restyleHostedTools();
}

void App::switchToTabContaining(QWidget *w)
{
    if (m_tab == NULL || w == NULL)
        return;
    int idx = m_tab->indexOf(w);
    if (idx >= 0)
        m_tab->setCurrentIndex(idx);
}

int App::theme() const
{
    return m_theme;
}

QList<QPair<int, QString> > App::themeChoices()
{
    return { { ThemeDefault,     tr("Default") },
             { ThemeTan,         tr("Tan") },
             { ThemeBlue,        tr("Blue") },
             { ThemeQLCOriginal, tr("QLC+ Original") },
             { ThemeRedShift,    tr("Red Shift") },
             { ThemeVSCodeDark,  tr("VS Code Dark") } };
}

bool App::footerChipShown(FooterChip chip) const
{
    switch (chip)
    {
    case FooterLoad:         return m_showFooterLoad;
    case FooterPower:        return m_showFooterPower;
    case FooterGrandMaster:  return m_showFooterGM;
    case FooterSpeedMasters:
    default:                 return m_showFooterSpeed;
    }
}

void App::setFooterChipShown(FooterChip chip, bool on)
{
    QSettings settings;
    switch (chip)
    {
    case FooterLoad:
        m_showFooterLoad = on;
        settings.setValue(SETTINGS_SHOW_FOOTER_LOAD, on);
        break;
    case FooterPower:
        m_showFooterPower = on;
        settings.setValue(SETTINGS_SHOW_FOOTER_POWER, on);
        break;
    case FooterGrandMaster:
        m_showFooterGM = on;
        settings.setValue(SETTINGS_SHOW_FOOTER_GM, on);
        break;
    case FooterSpeedMasters:
        m_showFooterSpeed = on;
        settings.setValue(SETTINGS_SHOW_FOOTER_SPEED, on);
        break;
    }
    applyFooterChips();
}

int App::footerChipFeature(FooterChip chip)
{
    switch (chip)
    {
    case FooterLoad:         return ShowFeatures::EngineLoad;
    case FooterPower:        return ShowFeatures::Power;
    case FooterGrandMaster:  return ShowFeatures::GrandMaster;
    case FooterSpeedMasters:
    default:                 return ShowFeatures::SpeedMasters;
    }
}

bool App::footerChipWanted(FooterChip chip) const
{
    return footerChipShown(chip) && ShowFeatures::isOn(ShowFeatures::Feature(footerChipFeature(chip)));
}

void App::applyFooterChips()
{
    if (m_statusLoadLabel != NULL)
        m_statusLoadLabel->setVisible(footerChipWanted(FooterLoad) && !m_classicChrome);
    // Turned back on, the power chip stays hidden until the next
    // powerEstimateChanged repopulates it (Design mode only).
    if (m_statusPowerLabel != NULL && (!footerChipWanted(FooterPower) || m_classicChrome))
        m_statusPowerLabel->hide();
    else if (m_statusPowerLabel != NULL && m_statusPowerLabel->isHidden()
             && !m_statusPowerLabel->text().isEmpty() && m_doc != NULL && m_doc->mode() == Doc::Design
             && m_doc->powerDistribution() != NULL && !m_doc->powerDistribution()->sources().isEmpty())
        m_statusPowerLabel->show();     // back on: the last estimate at once, not at the next one
    if (m_statusGrandMasterBox != NULL)
        m_statusGrandMasterBox->setVisible(footerChipWanted(FooterGrandMaster));
    if (m_statusSpeedMasters != NULL)
        m_statusSpeedMasters->setVisible(footerChipWanted(FooterSpeedMasters) && !m_classicChrome);
    updateMastersHeldChip();
    if (m_statusFitTimer != nullptr)
        m_statusFitTimer->start();
}

void App::updateMastersHeldChip()
{
    if (m_statusMastersHeldLabel == nullptr || m_doc == NULL)
        return;
    QStringList parts, tip;
    const bool gmShown = m_statusGrandMasterBox != nullptr && !m_statusGrandMasterBox->isHidden();
    const uchar gm = m_doc->inputOutputMap()->grandMasterValue();
    if (!gmShown && gm < 255)
    {
        parts << tr("GM %1%").arg(qRound(double(gm) * 100.0 / 255.0));
        tip << tr("The Grand Master is at %1%, below full: everything sent is scaled by it.")
                   .arg(qRound(double(gm) * 100.0 / 255.0));
    }
    const bool speedShown = m_statusSpeedMasters != nullptr && !m_statusSpeedMasters->isHidden();
    if (!speedShown && m_doc->speedMasters() != nullptr)
    {
        SpeedMasters *sm = m_doc->speedMasters();
        for (int i = 0; i < sm->count(); ++i)
        {
            const QString name = sm->name(i).isEmpty() ? tr("Speed %1").arg(i + 1) : sm->name(i);
            if (sm->isPaused(i))
                parts << tr("%1 Paused").arg(name);
            else if (!qFuzzyCompare(sm->rate(i), 1.0))
                parts << tr("%1 ×%2").arg(name).arg(sm->rate(i), 0, 'f', 2);
            else
                continue;
            tip << tr("Speed master %1 is away from its set tempo.").arg(name);
        }
    }
    if (parts.isEmpty())
    {
        if (!m_statusMastersHeldLabel->isHidden())
        {
            m_statusMastersHeldLabel->hide();
            if (m_statusFitTimer != nullptr)
                m_statusFitTimer->start();
        }
        return;
    }
    m_statusMastersHeldLabel->setText(parts.join(QStringLiteral(" · ")));
    m_statusMastersHeldLabel->setToolTip(tip.join(QLatin1Char('\n')) + QStringLiteral("\n\n")
        + tr("Its own footer chip is put away (View ▸ Footer, or View ▸ Workspace ▸ "
             "Custom…); this stays while it is held, so a live master is never hidden."));
    if (m_statusMastersHeldLabel->isHidden())
    {
        m_statusMastersHeldLabel->show();
        if (m_statusFitTimer != nullptr)
            m_statusFitTimer->start();
    }
}

QString App::footerItemAt(const QPoint &pos) const
{
    QStatusBar *sb = statusBar();
    QWidget *w = sb->childAt(pos);
    while (w != nullptr && w->parentWidget() != sb)
        w = w->parentWidget();
    if (const FooterBadge *badge = qobject_cast<const FooterBadge *>(w))
        return badge->id();
    return w != nullptr ? w->property("footerId").toString() : QString();
}

QMenu *App::footerItemMenu(const QString &id, const QPoint &globalPos, bool exec)
{
    const FooterIcons::Entry *e = FooterIcons::find(id);
    if (e == nullptr)
        return nullptr;
    // What the item offers of its own comes first.
    QMenu *menu = nullptr;
    if (id == QLatin1String("review"))
        menu = showReviewChipMenu(globalPos, false);
    else if (id == QLatin1String("surfaces") && m_statusSurfaceChips != nullptr)
        menu = m_statusSurfaceChips->menu();
    if (menu == nullptr)
    {
        menu = new QMenu(this);
        menu->setObjectName(QStringLiteral("footerItemMenu"));
    }
    menu->setAttribute(Qt::WA_DeleteOnClose);
    menu->setToolTipsVisible(true);
    if (!menu->isEmpty())
        menu->addSeparator();
    QAction *hide = menu->addAction(e->locked ? tr("“%1” Can't Be Hidden").arg(e->label)
                                              : tr("Hide “%1”").arg(e->label));
    hide->setObjectName(QStringLiteral("footerHide"));
    if (e->locked)
    {
        hide->setEnabled(false);
        hide->setToolTip(tr("Always shown: it reports something the operator must not miss."));
    }
    else
    {
        hide->setToolTip(tr("Put it away on this computer. View ▸ Footer brings it back."));
        const QString label = e->label;
        connect(hide, &QAction::triggered, this, [this, id, label]() {
            setFooterShown(id, false);
            statusBar()->showMessage(tr("“%1” is hidden. View ▸ Footer brings it back.").arg(label), 8000);
        });
    }
    if (exec)
        menu->popup(globalPos);
    return menu;
}

void App::addFooterChip(QStatusBar *sb, QWidget *chip, const QString &id, bool permanent, bool withBadge)
{
    chip->setProperty("footerId", id);
    m_footerChips.insert(id, chip);
    if (withBadge)
    {
        FooterBadge *badge = new FooterBadge(id, chip, this);
        const int h = fontMetrics().height() + 4;
        badge->setFixedHeight(h);
        m_footerBadges << badge;
        m_footerBadgeOf.insert(chip, badge);
        chip->installEventFilter(this);
        if (permanent)
            sb->addPermanentWidget(badge);
        else
            sb->addWidget(badge, 0);
        syncFooterBadge(badge);
    }
    if (permanent)
        sb->addPermanentWidget(chip);
    else
        sb->addWidget(chip, 0);
    if (FooterBadge *badge = m_footerBadgeOf.value(chip, nullptr))
        syncFooterBadge(badge);
}

void App::syncFooterBadge(FooterBadge *badge)
{
    const bool user = m_footerHidden.contains(badge->id());
    // A click on the icon is the chip's (FooterBadge::event()): its pointer too.
    if (badge->chip()->testAttribute(Qt::WA_SetCursor))
        badge->setCursor(badge->chip()->cursor());
    badge->setVisible(!badge->chip()->isHidden() && !user && !badge->property("footerDropped").toBool());
}

QWidget *App::footerChip(const QString &id) const
{
    return m_footerChips.value(id, nullptr);
}

FooterBadge *App::footerBadge(const QString &id) const
{
    for (FooterBadge *b : m_footerBadges)
        if (b->id() == id)
            return b;
    return nullptr;
}

bool App::footerShown(const QString &id) const
{
    const FooterIcons::Entry *e = FooterIcons::find(id);
    if (e != nullptr && e->legacyChip >= 0)
        return footerChipShown(FooterChip(e->legacyChip));
    return !m_footerHidden.contains(id);
}

bool App::setFooterShown(const QString &id, bool shown)
{
    const FooterIcons::Entry *e = FooterIcons::find(id);
    if (e == nullptr || (e->locked && !shown))
        return false;
    if (e->legacyChip >= 0)
    {
        setFooterChipShown(FooterChip(e->legacyChip), shown);
        return true;
    }
    if (shown)
        m_footerHidden.remove(id);
    else
        m_footerHidden.insert(id);
    QStringList list = QStringList(m_footerHidden.begin(), m_footerHidden.end());
    list.sort();
    QSettings settings;
    if (list.isEmpty())
        settings.remove(SETTINGS_FOOTER_HIDDEN);
    else
        settings.setValue(SETTINGS_FOOTER_HIDDEN, list);
    if (FooterBadge *b = footerBadge(id))
        syncFooterBadge(b);
    if (m_statusFitTimer != nullptr)
        m_statusFitTimer->start();
    return true;
}

void App::resetFooter()
{
    const QSet<QString> was = m_footerHidden;
    m_footerHidden.clear();
    QSettings().remove(SETTINGS_FOOTER_HIDDEN);
    // The four optional chips as they ship: Load off, the rest on.
    setFooterChipShown(FooterLoad, false);
    setFooterChipShown(FooterPower, true);
    setFooterChipShown(FooterGrandMaster, true);
    setFooterChipShown(FooterSpeedMasters, true);
    for (const QString &id : was)
        if (FooterBadge *b = footerBadge(id))
            syncFooterBadge(b);
    if (m_statusFitTimer != nullptr)
        m_statusFitTimer->start();
}

void App::populateFooterMenu()
{
    if (m_footerMenu == nullptr)
        return;
    m_footerMenu->clear();
    m_footerMenu->setToolTipsVisible(true);
    // Classic QLC+'s footer never shows these (Q78): no tick for them there.
    static const QStringList notInClassic = { "speed", "load", "power", "next", "timecode" };
    const QColor ink = m_footerMenu->palette().color(QPalette::WindowText);
    for (const FooterIcons::Entry &e : FooterIcons::entries())
    {
        if (m_classicChrome && notInClassic.contains(e.id))
            continue;
        const bool featureOff = e.legacyChip >= 0
            && !ShowFeatures::isOn(ShowFeatures::Feature(footerChipFeature(FooterChip(e.legacyChip))));
        /* Ticked and yet not in the footer: the menu says why, or it reads
           as broken (the owner's X-Touch, 2026-12-25). */
        const QWidget *chip = footerChip(e.id);
        QString label = e.label;
        if (featureOff)
            label = tr("%1 (off for this show)").arg(e.label);
        else if (footerShown(e.id) && chip != nullptr && chip->isHidden())
            label = tr("%1 (nothing to show now)").arg(e.label);
        QAction *a = m_footerMenu->addAction(FooterIcons::icon(e.glyph, ink), label);
        a->setObjectName(QStringLiteral("footerShow_%1").arg(e.id));
        a->setCheckable(true);
        a->setChecked(footerShown(e.id));
        if (e.locked)
        {
            a->setChecked(true);
            a->setEnabled(false);
            a->setToolTip(tr("Always shown: it reports something the operator must not miss."));
        }
        else if (featureOff)
        {
            a->setEnabled(false);
            a->setToolTip(tr("Off for this show: View ▸ Workspace ▸ Custom…"));
        }
        else
            a->setToolTip(tr("Show or hide this chip on this computer. It also stays out of the way "
                             "when there is nothing to report."));
        const QString id = e.id;
        connect(a, &QAction::toggled, this, [this, id](bool on) { setFooterShown(id, on); });
    }
    m_footerMenu->addSeparator();
    QAction *reset = m_footerMenu->addAction(tr("Reset Footer"));
    reset->setObjectName(QStringLiteral("footerReset"));
    reset->setToolTip(tr("Show every chip as it ships"));
    connect(reset, &QAction::triggered, this, &App::resetFooter);
}

void App::reloadFooterBeatOptions()
{
    if (m_statusSpeedMasters != NULL)
        m_statusSpeedMasters->reloadBeatOptions();
}

void App::setTheme(int theme)
{
    if (m_theme == theme)
        return;
    m_theme = theme;
    QSettings settings;
    settings.setValue(SETTINGS_THEME, theme);
    applyTheme();
}

bool App::alwaysShowScrollBars() const
{
    return AppUtil::alwaysShowScrollBars();
}

void App::setAlwaysShowScrollBars(bool on)
{
    QSettings().setValue(SETTINGS_SCROLLBARS, on);
    if (on == AppUtil::alwaysShowScrollBars())
        return;
    AppUtil::setAlwaysShowScrollBars(on);
    // A new application style can bring its own palette: the theme's again.
    applyTheme();
}

void App::applyTheme()
{
    // Backstage color themes: warm/cool low-glare palettes, the kind
    // lighting consoles traditionally offer so the screen doesn't spill
    // light or wreck night vision. QPalette (not per-theme stylesheets) is
    // the mechanism: the chrome QSS (resources/qss/default.qss) already
    // reads colors via palette(...) functions rather than hardcoding them,
    // specifically so a QPalette swap here is all it takes for that chrome
    // to follow along. Content areas (panels, trees, lists, dialogs) follow
    // QPalette everywhere; some native macOS chrome (plain buttons, combo
    // boxes with no QSS of their own) only partially does, since this app
    // uses the native widget style outside of default.qss's reach — a
    // known Qt/macOS behavior, not a bug here.
    /* A rich-text label's links take the application's Link colour when its
       text is read, not when it is drawn: the palette change has every label
       that holds a link read again (AppUtil::installLinkRefresher(), on any
       palette change, not only a theme's). */
    AppUtil::installLinkRefresher();
    if (m_defaultPaletteStale && m_theme == ThemeDefault)
    {
        qApp->setPalette(QPalette());           // the native one again, to read it
        m_defaultPalette = qApp->palette();
        m_defaultPaletteStale = false;
    }
    qApp->setPalette(themePalette(m_theme, m_defaultPalette));
    /* Tooltips have a palette of their own (the platform's, which a theme
       never reached), and stay up while they are pointed at. */
    QToolTip::setPalette(toolTipPalette(qApp->palette()));
    AppUtil::installToolTipKeeper();
    /* The state colours (live, standby, warn, risk, blind, muted) are solved
       against the palette just set; anything that baked one into a
       stylesheet hears changed() and asks again. */
    StateColours::setTheme(m_theme);

    // Qt doesn't always re-evaluate palette(...)-based QSS on a palette
    // change alone — force the chrome stylesheet to re-polish against it.
    this->setStyleSheet(AppUtil::getStyleSheet("MAIN"));
    // The footer's coloured words, read again against the new window colour.
    FooterChips::refresh(this);
}

namespace
{
double themeLuminance(const QColor &c)
{
    auto lin = [](qreal v) { return v <= 0.03928 ? v / 12.92 : qPow((v + 0.055) / 1.055, 2.4); };
    return 0.2126 * lin(c.redF()) + 0.7152 * lin(c.greenF()) + 0.0722 * lin(c.blueF());
}

double themeContrast(const QColor &a, const QColor &b)
{
    const double la = themeLuminance(a), lb = themeLuminance(b);
    return (qMax(la, lb) + 0.05) / (qMin(la, lb) + 0.05);
}
} // namespace

QPalette App::toolTipPalette(const QPalette &themed)
{
    QPalette tip = themed;
    const bool dark = themeLuminance(themed.color(QPalette::Window)) < 0.18;
    QColor base = themed.color(QPalette::ToolTipBase);
    QColor text = themed.color(QPalette::ToolTipText);
    /* macOS (Dark mode) gives a 25% white wash with black text: unreadable
       on a dark window, and a theme's colours never reached it. Kept when
       the theme's are solid, of the page's family and 7:1. */
    if (base.alpha() < 255 || text.alpha() < 255 || themeContrast(base, text) < 7.0
        || (themeLuminance(base) < 0.18) != dark)
    {
        const QColor page = themed.color(QPalette::Base);
        const QColor ink = themed.color(QPalette::Text);
        const qreal k = dark ? 0.10 : 0.0;
        base = dark ? QColor::fromRgbF(page.redF() + (ink.redF() - page.redF()) * k,
                                       page.greenF() + (ink.greenF() - page.greenF()) * k,
                                       page.blueF() + (ink.blueF() - page.blueF()) * k)
                    : QColor("#fbfbf8");
        base.setAlpha(255);
        text = dark ? QColor("#f0f0f0") : QColor("#1a1a1a");
    }
    if (themeContrast(base, text) < 7.0)
        text = dark ? QColor(Qt::white) : QColor(Qt::black);
    const QPalette::ColorGroup groups[] = { QPalette::Active, QPalette::Inactive,
                                            QPalette::Disabled };
    for (QPalette::ColorGroup g : groups)
    {
        tip.setColor(g, QPalette::ToolTipBase, base);
        tip.setColor(g, QPalette::ToolTipText, text);
        tip.setColor(g, QPalette::Window, base);
        tip.setColor(g, QPalette::WindowText, text);
        tip.setColor(g, QPalette::Text, text);
    }
    return tip;
}

QPalette App::themePalette(int theme, const QPalette &base)
{
    QPalette pal = base;

    switch (theme)
    {
    case ThemeTan:
    {
        pal.setColor(QPalette::Window, QColor("#3a3428"));
        pal.setColor(QPalette::WindowText, QColor("#ecdfc4"));
        pal.setColor(QPalette::Base, QColor("#2e2920"));
        pal.setColor(QPalette::AlternateBase, QColor("#362f24"));
        pal.setColor(QPalette::Text, QColor("#ecdfc4"));
        pal.setColor(QPalette::Button, QColor("#4a4232"));
        pal.setColor(QPalette::ButtonText, QColor("#ecdfc4"));
        pal.setColor(QPalette::Highlight, QColor("#b8863b"));
        pal.setColor(QPalette::HighlightedText, QColor("#1a1610"));
        pal.setColor(QPalette::ToolTipBase, QColor("#4a4232"));
        pal.setColor(QPalette::ToolTipText, QColor("#ecdfc4"));
        pal.setColor(QPalette::Disabled, QPalette::WindowText, QColor("#8a8168"));
        pal.setColor(QPalette::Disabled, QPalette::ButtonText, QColor("#8a8168"));
        pal.setColor(QPalette::Disabled, QPalette::Text, QColor("#8a8168"));
        break;
    }
    case ThemeBlue:
    {
        pal.setColor(QPalette::Window, QColor("#262b33"));
        pal.setColor(QPalette::WindowText, QColor("#d7e0ea"));
        pal.setColor(QPalette::Base, QColor("#1e222a"));
        pal.setColor(QPalette::AlternateBase, QColor("#262b33"));
        pal.setColor(QPalette::Text, QColor("#d7e0ea"));
        pal.setColor(QPalette::Button, QColor("#333a44"));
        pal.setColor(QPalette::ButtonText, QColor("#d7e0ea"));
        pal.setColor(QPalette::Highlight, QColor("#3f6fa8"));
        pal.setColor(QPalette::HighlightedText, QColor("#eef4fb"));
        pal.setColor(QPalette::ToolTipBase, QColor("#333a44"));
        pal.setColor(QPalette::ToolTipText, QColor("#d7e0ea"));
        pal.setColor(QPalette::Disabled, QPalette::WindowText, QColor("#767f8a"));
        pal.setColor(QPalette::Disabled, QPalette::ButtonText, QColor("#767f8a"));
        pal.setColor(QPalette::Disabled, QPalette::Text, QColor("#767f8a"));
        break;
    }
    case ThemeQLCOriginal:
    {
        // Classic medium-grey Qt/Fusion chrome — clear contrast between
        // window/panel and button, white "paper" for text fields/lists,
        // not just a light tint. The first pass here (near-white
        // #efefef/#ffffff throughout) had too little contrast between
        // Window/Base/Button to read as anything but a flat white wash —
        // corrected per Branson's live check at the rig.
        pal.setColor(QPalette::Window, QColor("#d4d4d4"));
        pal.setColor(QPalette::WindowText, QColor("#000000"));
        pal.setColor(QPalette::Base, QColor("#ffffff"));
        pal.setColor(QPalette::AlternateBase, QColor("#eaeaea"));
        pal.setColor(QPalette::Text, QColor("#000000"));
        pal.setColor(QPalette::Button, QColor("#c0c0c0"));
        pal.setColor(QPalette::ButtonText, QColor("#000000"));
        pal.setColor(QPalette::Highlight, QColor("#3d7fc1"));
        pal.setColor(QPalette::HighlightedText, QColor("#ffffff"));
        pal.setColor(QPalette::ToolTipBase, QColor("#ffffdc"));
        pal.setColor(QPalette::ToolTipText, QColor("#000000"));
        pal.setColor(QPalette::Disabled, QPalette::WindowText, QColor("#8a8a8a"));
        pal.setColor(QPalette::Disabled, QPalette::ButtonText, QColor("#8a8a8a"));
        pal.setColor(QPalette::Disabled, QPalette::Text, QColor("#8a8a8a"));
        break;
    }
    case ThemeRedShift:
    {
        // Night-vision-preserving: blue channel kept near-zero everywhere
        // (the same principle as a red stage torch/astronomy light), so
        // working backstage in the dark doesn't blow out your eyes'
        // adaptation. A little green is let through for legibility (pure
        // red-on-red has poor contrast between UI elements) but blue stays
        // essentially off throughout.
        pal.setColor(QPalette::Window, QColor("#241008"));
        pal.setColor(QPalette::WindowText, QColor("#ffb08a"));
        pal.setColor(QPalette::Base, QColor("#150a05"));
        pal.setColor(QPalette::AlternateBase, QColor("#1e0f08"));
        pal.setColor(QPalette::Text, QColor("#ffb08a"));
        pal.setColor(QPalette::Button, QColor("#3a1f10"));
        pal.setColor(QPalette::ButtonText, QColor("#ffb08a"));
        pal.setColor(QPalette::Highlight, QColor("#b8481f"));
        pal.setColor(QPalette::HighlightedText, QColor("#fff0e0"));
        pal.setColor(QPalette::ToolTipBase, QColor("#3a1f10"));
        pal.setColor(QPalette::ToolTipText, QColor("#ffb08a"));
        pal.setColor(QPalette::Disabled, QPalette::WindowText, QColor("#8a6250"));
        pal.setColor(QPalette::Disabled, QPalette::ButtonText, QColor("#8a6250"));
        pal.setColor(QPalette::Disabled, QPalette::Text, QColor("#8a6250"));
        break;
    }
    case ThemeVSCodeDark:
    {
        // VS Code's "Dark+" default — the editor/sidebar greys and the
        // iconic #007acc accent blue.
        pal.setColor(QPalette::Window, QColor("#1e1e1e"));
        pal.setColor(QPalette::WindowText, QColor("#d4d4d4"));
        pal.setColor(QPalette::Base, QColor("#252526"));
        pal.setColor(QPalette::AlternateBase, QColor("#2d2d30"));
        pal.setColor(QPalette::Text, QColor("#d4d4d4"));
        pal.setColor(QPalette::Button, QColor("#3c3c3c"));
        pal.setColor(QPalette::ButtonText, QColor("#d4d4d4"));
        pal.setColor(QPalette::Highlight, QColor("#007acc"));
        pal.setColor(QPalette::HighlightedText, QColor("#ffffff"));
        pal.setColor(QPalette::ToolTipBase, QColor("#252526"));
        pal.setColor(QPalette::ToolTipText, QColor("#cccccc"));
        pal.setColor(QPalette::Disabled, QPalette::WindowText, QColor("#6a6a6a"));
        pal.setColor(QPalette::Disabled, QPalette::ButtonText, QColor("#6a6a6a"));
        pal.setColor(QPalette::Disabled, QPalette::Text, QColor("#6a6a6a"));
        break;
    }
    default: // ThemeDefault
        /* Qt's macOS palette gives the Inactive group a black ButtonText, in
           Dark too. Tool buttons have the right one in a palette of their own
           class, which Qt drops once the application sets any palette: every
           tool button went black on dark grey while the window was behind
           another. The other themes set every group; a palette whose Inactive
           text already reads is left as it was. */
        if (themeContrast(pal.color(QPalette::Inactive, QPalette::ButtonText),
                          pal.color(QPalette::Inactive, QPalette::Window)) < 4.5)
            pal.setColor(QPalette::Inactive, QPalette::ButtonText,
                         pal.color(QPalette::Active, QPalette::ButtonText));
        break;
    }

    /* A list's alternate row: a shade of its Base, never a light grey on a
       dark one. macOS in Dark mode gives the application palette an
       AlternateBase of #8e8e8e beside a #171717 Base (its item views' own
       is a 5% white the trees never get), so on the Default theme every
       other row of an alternating list -- Connections' By universe list --
       was light grey, and the red "⚠ Not connected" and grey "not patched"
       on it all but unreadable. Base moved 6% toward Text instead, as the
       dark themes' own alternates are. */
    {
        const QPalette::ColorGroup groups[] = { QPalette::Active, QPalette::Inactive,
                                                QPalette::Disabled };
        for (QPalette::ColorGroup g : groups)
        {
            const QColor b = pal.color(g, QPalette::Base);
            const QColor alt = pal.color(g, QPalette::AlternateBase);
            if (themeLuminance(b) >= 0.18 || themeContrast(b, alt) <= 1.3)
                continue;
            const QColor t = pal.color(g, QPalette::Text);
            const qreal k = 0.06;
            pal.setColor(g, QPalette::AlternateBase,
                         QColor::fromRgbF(b.redF() + (t.redF() - b.redF()) * k,
                                          b.greenF() + (t.greenF() - b.greenF()) * k,
                                          b.blueF() + (t.blueF() - b.blueF()) * k));
        }
    }

    /* Disabled and placeholder text on a dark theme: dark text on a dark
       fill (UX-37). The themes' disabled greys (#6a6a6a on #252526 is 3:1)
       and Qt's placeholder (the Text colour at half alpha, then dimmed again
       by a disabled field) left Connections' disabled Send To, "Universe on
       the Node" and Feedback Address nearly unreadable. Each is moved from
       the Text colour toward its fill only as far as 4.6:1 against the
       worst of the fills it can sit on (Base, AlternateBase, Window, Button),
       so it still reads dimmer than the enabled text. Light themes are
       left as they are. */
    {
        const QPalette::ColorGroup groups[] = { QPalette::Active, QPalette::Inactive,
                                                QPalette::Disabled };
        for (QPalette::ColorGroup g : groups)
        {
            const QColor fills[] = { pal.color(g, QPalette::Base), pal.color(g, QPalette::AlternateBase),
                                     pal.color(g, QPalette::Window), pal.color(g, QPalette::Button) };
            if (themeLuminance(pal.color(g, QPalette::Base)) >= 0.18)
                continue;
            /* A push button's face is not the palette's Button: Fusion
               (QFusionStylePrivate::buttonColor) lightens it -- by
               (180 - gray) / 6 percent, saturation cut to 75% -- and then
               draws a gradient from that colour lightened ~24% at the top.
               Measuring ButtonText against Button alone passed against a
               fill that is never drawn (3.2-3.9:1 on vscode-dark, blue and
               redshift). Here: the lightest fill the face reaches. */
            auto fusionFace = [](const QColor &button) {
                QColor f = button.lighter(100 + qMax(1, (180 - qGray(button.rgb())) / 6));
                int h, sat, v;
                f.getHsv(&h, &sat, &v);
                f.setHsv(h, int(sat * 0.75), v);
                return f.lighter(124);
            };
            auto mix = [](const QColor &a, const QColor &b, qreal k) {
                return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * k,
                                        a.greenF() + (b.greenF() - a.greenF()) * k,
                                        a.blueF() + (b.blueF() - a.blueF()) * k);
            };
            /* Even the enabled ButtonText only clears ~4.6-5.4:1 on that
               face, so a disabled text that is both 4.6:1 and dimmer has no
               room. A disabled button recedes instead: its face (the
               Disabled group's Button) moves toward Base just far enough
               that the text, dimmed a quarter of the way to Base, reads. */
            if (g == QPalette::Disabled)
            {
                const QColor text0 = mix(pal.color(QPalette::Active, QPalette::ButtonText), fills[0], 0.25);
                QColor btn = pal.color(g, QPalette::Button);
                for (qreal k = 0; k <= 0.7; k += 0.05)
                {
                    btn = mix(pal.color(g, QPalette::Button), fills[0], k);
                    if (themeContrast(text0, fusionFace(btn)) >= 4.6)
                        break;
                }
                pal.setColor(g, QPalette::Button, btn);
            }
            const QColor face = fusionFace(pal.color(g, QPalette::Button));
            auto worst = [&fills](const QColor &c, const QColor *extra = nullptr) {
                qreal w = 1000;
                for (const QColor &f : fills)
                    w = qMin(w, themeContrast(c, f));
                if (extra)
                    w = qMin(w, themeContrast(c, *extra));
                return w;
            };
            auto readable = [&](QPalette::ColorRole role, const QColor &text, qreal dim) {
                const QColor *extra = role == QPalette::ButtonText ? &face : nullptr;
                // dim: how far from the full text colour toward the fill (0..1).
                const QColor f = fills[0];
                QColor c = text;
                for (qreal k = dim; k >= 0; k -= 0.02)
                {
                    c = QColor::fromRgbF(text.redF() + (f.redF() - text.redF()) * k,
                                         text.greenF() + (f.greenF() - text.greenF()) * k,
                                         text.blueF() + (f.blueF() - text.blueF()) * k);
                    if (worst(c, extra) >= 4.6)
                        break;
                }
                pal.setColor(g, role, c);
            };
            const bool off = (g == QPalette::Disabled);
            readable(QPalette::PlaceholderText, pal.color(QPalette::Active, QPalette::Text), 0.45);
            if (off)
            {
                readable(QPalette::Text, pal.color(QPalette::Active, QPalette::Text), 0.40);
                readable(QPalette::WindowText, pal.color(QPalette::Active, QPalette::WindowText), 0.40);
                readable(QPalette::ButtonText, pal.color(QPalette::Active, QPalette::ButtonText), 0.40);
            }
        }
    }

    /* Off macOS the app runs on Fusion (main.cpp; offscreen renders do too),
       which draws bevels, frames, separators and default.qss's palette(mid)/
       palette(midlight) borders and hovers from the shade roles. Left at the
       native palette's values they are a light theme's greys -- bright lines
       and pale hover blocks across a dark theme. Derive them from the theme's
       own Button/Window colours, as QPalette(button, window) would, and make
       the accent the theme's highlight rather than the system accent colour.
       The native macOS style is left exactly as it was. */
    if (theme != ThemeDefault
        && AppUtil::styleName().compare(QLatin1String("fusion"), Qt::CaseInsensitive) == 0)
    {
        const QPalette derived(pal.color(QPalette::Button), pal.color(QPalette::Window));
        const QPalette::ColorRole shades[] = { QPalette::Light, QPalette::Midlight,
                                               QPalette::Mid, QPalette::Dark,
                                               QPalette::Shadow };
        const QPalette::ColorGroup groups[] = { QPalette::Active, QPalette::Inactive,
                                                QPalette::Disabled };
        for (QPalette::ColorGroup g : groups)
            for (QPalette::ColorRole r : shades)
                pal.setColor(g, r, derived.color(g, r));
        pal.setColor(QPalette::PlaceholderText,
                     pal.color(QPalette::Disabled, QPalette::Text));
        pal.setColor(QPalette::Accent, pal.color(QPalette::Highlight));
    }

    /* Links: the theme's own accent (the native one on the default theme),
       made to read on the theme's page and fields, in every style -- the
       native macOS style kept the system's dark blue on the dark themes. */
    const QColor linkSeed = theme == ThemeDefault ? pal.color(QPalette::Link)
                            : themeLuminance(pal.color(QPalette::Window)) < 0.18
                                ? pal.color(QPalette::Highlight).lighter(130)
                                : pal.color(QPalette::Highlight).darker(115);
    for (QPalette::ColorGroup g : { QPalette::Active, QPalette::Inactive })
    {
        const QColor link = AppUtil::readableColor(linkSeed, pal.color(g, QPalette::Window), pal.color(g, QPalette::Base));
        pal.setColor(g, QPalette::Link, link);
        pal.setColor(g, QPalette::LinkVisited, link);
    }

    return pal;
}

QString App::userDataFolder()
{
    QString userDir;
#if defined(WIN32) || defined(Q_OS_WIN)
    LPTSTR home = (LPTSTR) malloc(256 * sizeof(TCHAR));
    GetEnvironmentVariable(TEXT("UserProfile"), home, 256);
    userDir = QString("%1/%2").arg(QString::fromUtf16(reinterpret_cast<char16_t*>(home)))
                              .arg(USERQLCPLUSDIR);
    free(home);
#else
    userDir = QString("%1/%2").arg(getenv("HOME")).arg(USERQLCPLUSDIR);
#endif
    return userDir;
}

QString App::autosaveFilePath() const
{
    if (m_fileName.isEmpty())
        return unnamedAutosave();       // For unsaved documents, use a default location

    // The one written already, whatever this computer has come to be called.
    for (const RecoveryCopy &copy : RecoveryCopy::beside(m_fileName))
        if (copy.path != m_recoveredCopy && isOwnCopy(copy))
            return copy.path;
    QString path = RecoveryCopy::fileName(m_fileName);
    for (int n = 2; QFile::exists(path) && !isOwnCopy(RecoveryCopy::read(path)); ++n)
        path = RecoveryCopy::fileName(m_fileName, n);
    return path;
}

QString App::unnamedAutosave()
{
    return userDataFolder() + QDir::separator() + "untitled.qxw.autosave";
}

bool App::isOwnCopy(const RecoveryCopy &copy) const
{
    if (copy.isNull())
        return false;
    if (copy.fromHere() && copy.run == m_copyRun)
        return true;
    // Recovered here, and not written again since by whoever made it.
    return copy.path == m_recoveredCopy && !copy.fromAnotherComputer()
           && QLCFile::fingerprint(copy.path) == m_recoveredPrint;
}

bool App::writtenWhole(QFileDevice *file, const QByteArray &contents)
{
    return file->write(contents) == contents.size() && file->flush() && file->error() == QFileDevice::NoError;
}

void App::autosaveFailed(const QString &why)
{
    // Never silent: a designer working for hours believes a recovery copy
    // exists. The chip says it failed until the next autosave or save.
    m_autosaveFailure = why;
    if (m_statusDirtyLabel == NULL)
        return;
    setChipText(m_statusDirtyLabel, tr("⚠ Autosave failed"));
    m_statusDirtyLabel->setToolTip(tr("Autosave failed: %1. Save the show (⌘S) to keep your changes.").arg(why));
    FooterChips::setStyle(m_statusDirtyLabel, QStringLiteral("QLabel { color: #d04040; font-weight: bold; }"));
}

void App::slotAutosave()
{
    // Not of a show about to be replaced (askAboutAutosave()).
    if (m_recoveryAsking)
        return;
    /* A long note still being typed counts. A one-line field doesn't: half a
       cue's number is not put in the show, nor asked about, by a timer. Nor
       a list's own row, which would close. */
    const QTextEdit *note = qobject_cast<QTextEdit *>(QApplication::focusWidget());
    if (note != nullptr && !note->property("noteViewport").isValid())
        commitTyping();
    // Only autosave if document has been modified
    if (m_doc == NULL || m_doc->isModified() == false)
        return;

    writeAutosave(autosaveFilePath());
}

bool App::replaceAutosave(const QString &autosavePath, const QByteArray &xml)
{
    // As the show itself (saveXML()): a short write keeps the last good
    // recovery copy, the chip says so, and there is always one there.
    QSaveFile file(autosavePath);
    if (!xml.isEmpty() && file.open(QIODevice::WriteOnly) && writtenWhole(&file, xml) && file.commit())
        return true;
    qWarning() << "[Autosave] Could not write" << autosavePath << "-" << file.errorString();
    autosaveFailed(tr("couldn't write %1 (%2)").arg(QDir::toNativeSeparators(autosavePath), file.errorString()));
    return false;
}

bool App::writeAutosave(const QString &autosavePath)
{
    // Ensure directory exists
    QFileInfo fi(autosavePath);
    QDir dir = fi.absoluteDir();
    if (!dir.exists())
        dir.mkpath(".");

    qDebug() << "[Autosave] Saving to" << autosavePath;

    // Similar to saveXML but without changing m_fileName, and in memory first:
    // the last one, still right, is left alone. Its date is when the work
    // stopped, and a synced folder has nothing to send.
    QByteArray xml;
    QBuffer buffer(&xml);
    buffer.open(QIODevice::WriteOnly);
    QXmlStreamWriter doc(&buffer);
    doc.setAutoFormatting(true);
    doc.setAutoFormattingIndent(1);
    doc.writeStartDocument();
    doc.writeDTD(QString("<!DOCTYPE %1>").arg(KXMLQLCWorkspace));

    writeShowRoot(doc);         // as the show itself would be (Q419 C)
    // Its level, features and tabs too: recovered without them, a Student
    // show opened at Standard with every feature back on.
    writeShowAttributes(doc);
    // Whose it is, and what it was made from: recovered, Save asks if the show changed since.
    RecoveryCopy::writeMarks(doc, m_fileName == m_diskShow ? m_diskFingerprint : QByteArray(), m_copyRun);

    doc.writeStartElement(KXMLQLCCreator);
    doc.writeTextElement(KXMLQLCCreatorName, APPNAME);
    doc.writeTextElement(KXMLQLCCreatorVersion, APPVERSION);
    doc.writeTextElement(KXMLQLCCreatorAuthor, QLCFile::currentUserName());
    doc.writeEndElement();

    // A .qlcc's recovery copy carries what the show does.
    if (ShowEmbedding::embedsIn(m_fileName))
    {
        m_doc->showEmbedding()->collect();
        m_doc->showEmbedding()->saveXML(&doc);
    }

    m_doc->saveXML(&doc);
    VirtualConsole::instance()->saveXML(&doc);
    SimpleDesk::instance()->saveXML(&doc);

    doc.writeEndElement();
    doc.writeEndDocument();
    buffer.close();
    if (doc.hasError())
        qWarning() << "[Autosave]" << autosavePath << KLeftOut;
    if (QFile::exists(autosavePath)
        && QLCFile::fingerprint(autosavePath) == QLCFile::fingerprintOf(xml))
        qDebug() << "[Autosave] Nothing new since the last one:" << autosavePath;
    else if (!replaceAutosave(autosavePath, xml))
        return false;

    // What the show was recovered from is in this one now.
    if (!m_recoveredCopy.isEmpty())
    {
        if (m_recoveredCopy != autosavePath && isOwnCopy(RecoveryCopy::read(m_recoveredCopy)))
            QFile::remove(m_recoveredCopy);
        m_recoveredCopy.clear();
    }

    // Update last autosave time and the consolidated dirty/autosave/saved
    // chip. Autosave does NOT clear Doc::isModified() (it's a recovery
    // copy, not a substitute for a real save — see saveXML()'s `if
    // (!autosave)` guard around resetModified()), so the doc is still
    // "dirty" here; this label says so anyway, reassuring that the current
    // state IS captured somewhere. The very next edit re-fires
    // slotDocModified(true) (Doc::setModified() emits unconditionally, not
    // just on the dirty transition) and flips this back to "Unsaved
    // changes" on its own — no extra tracking state needed.
    m_lastAutosaveTime = QTime::currentTime().toString("hh:mm:ss");
    m_autosaveFailure.clear();
    if (m_statusDirtyLabel != NULL)
    {
        /* The chip keeps saying "Unsaved changes" -- they are, an autosave is
           a recovery copy -- and the autosave goes in its tooltip: turning
           the text to "Autosaved" and back on the next edit was two changes
           per cycle (UX-74). After a failed autosave this puts it right. */
        setChipText(m_statusDirtyLabel, tr("● Unsaved changes"));
        FooterChips::setStyle(m_statusDirtyLabel, QStringLiteral("QLabel { color: #d08020; font-weight: bold; }"));
        m_statusDirtyLabel->setCursor(Qt::PointingHandCursor);
        m_statusDirtyLabel->setToolTip(QString());     // the hover adds the autosave time
    }

    qDebug() << "[Autosave] Successfully saved to" << autosavePath;
    return true;
}

void App::checkAutosaveRecovery()
{
    // Check for autosave file for untitled documents
    const QString unnamed = unnamedAutosave();
    if (!QFile::exists(unnamed))
        return;

    /* A modal prompt cannot be answered where there is nobody to answer it.
       On the offscreen/minimal platforms -- the unit-test gate, headless
       soak harnesses, CI -- QMessageBox renders happily and then blocks
       App::init() forever, so the app never finishes starting and the test
       binary hangs until its watchdog fires. Skip the prompt there and
       leave the file alone, so a later interactive session can still
       offer the recovery. QLC_NO_RECOVERY_PROMPT forces the same
       behaviour for scripted runs on a real display. */
    if (canAskAboutRecovery() == false)
    {
        qDebug() << "[Autosave] Recovery file present but no interactive "
                    "display; left untouched:" << unnamed;
        return;
    }

    /* Said as what it is, a show with no name of its own: "recover the
       unsaved work?" was read as the last show's, which is opened next. */
    const QDateTime when = QFileInfo(unnamed).lastModified();
    const QString kept = RecoveryCopy::keptName(unnamed.chopped(int(qstrlen(".autosave"))), when);
    const QString opening = QFileInfo(m_openingAtStart).fileName();
    const QString question =
        opening.isEmpty()
            ? tr("Recover the show from %1 that was never given a name?")
                  .arg(QLocale().toString(when, QLocale::ShortFormat))
            : tr("Recover the show from %1 that was never given a name, instead of opening %2?")
                  .arg(QLocale().toString(when, QLocale::ShortFormat), opening);
    const QString detail = tr("It was open and not saved when qlcconsole last stopped. Don't Recover keeps it as %1.")
                               .arg(QDir::toNativeSeparators(kept));

    // During boot (m_startupWindow still open) this asks inline in that
    // same window instead of popping a separate QMessageBox -- a boot
    // sequence that's still deciding whether to load a recovery file
    // has no business spawning a second, unrelated-looking window.
    if (askRecovery(question, detail, { tr("Recover"), tr("Don't Recover") },
                    { QStringLiteral("Recover"), QStringLiteral("DontRecover") }, 0) == 0)
    {
        // Load the autosave file
        const QByteArray print = QLCFile::fingerprint(unnamed);
        if (loadXML(unnamed) == QFile::NoError)
        {
            m_recoveredCopy = unnamed;
            m_recoveredPrint = print;
            // Clear the filename so user must "Save As"
            setFileName(QString());
            m_doc->setModified();
            m_recoveredUnnamed = true;      // openShowAtStart() opens nothing over it
            qDebug() << "[Autosave] Recovered from" << unnamed;
        }
    }
    else if (QFile::rename(unnamed, kept))
    {
        // Not lost: the only copy of a show that was never saved.
        qDebug() << "[Autosave] Recovery declined, kept as" << kept;
    }
    else
    {
        qWarning() << "[Autosave] Could not keep" << unnamed << "as" << kept;
    }
}

void App::removeAutosaveFile()
{
    if (m_recoveryAsking == false)
        removeOwnCopies(m_fileName);
}

void App::removeOwnCopies(const QString &showFile)
{
    const QList<RecoveryCopy> copies = showFile.isEmpty() ? QList<RecoveryCopy>{ RecoveryCopy::read(unnamedAutosave()) }
                                                          : RecoveryCopy::beside(showFile);
    for (const RecoveryCopy &copy : copies)
    {
        if (!isOwnCopy(copy))
            continue;
        if (QFile::remove(copy.path))
            qDebug() << "[Autosave] Removed autosave file:" << copy.path;
        else
            qWarning() << "[Autosave] Failed to remove autosave file:" << copy.path;
    }
}

/*****************************************************************************
 * Recovering a saved show's autosave
 *****************************************************************************/

bool App::s_askRecoveryOffscreen = false;

bool App::canAskAboutRecovery()
{
    if (s_askRecoveryOffscreen)
        return true;
    /* A modal prompt cannot be answered where there is nobody to answer it
       (see checkAutosaveRecovery()). */
    const QString platform = QGuiApplication::platformName();
    return platform != QLatin1String("offscreen")
        && platform != QLatin1String("minimal")
        && qEnvironmentVariableIsSet("QLC_NO_RECOVERY_PROMPT") == false;
}

bool App::recoveryQuestion(const RecoveryCopy &copy, const QString &showFile, const QString &kept,
                           QString *question, QString *detail)
{
    const QString time = QLocale().toString(copy.when, QLocale::ShortFormat);
    const QString saved = QLocale().toString(QFileInfo(showFile).lastModified(), QLocale::ShortFormat);
    const QString show = QFileInfo(showFile).fileName();
    const bool ofThisVersion = !copy.base.isEmpty() && copy.base == QLCFile::fingerprint(showFile);
    const QString asks = tr("Recover opens it, and Save then asks before replacing the show.");

    if (copy.fromAnotherComputer())
    {
        // Its own to keep or remove: that computer may still have the show open.
        *question = ofThisVersion
            ? tr("Recover the changes %1 has not saved, from %2?").arg(copy.computer, time)
            : tr("Recover the changes %1 has not saved, from %2, without what was saved in the show at %3?")
                  .arg(copy.computer, time, saved);
        *detail = tr("%1 changed %2 and has not saved it. If it is still open there, save it there and open the "
                     "show again.").arg(copy.computer, show);
        if (!ofThisVersion)
            *detail += QLatin1Char(' ') + asks;
        *detail += QLatin1Char(' ') + tr("Open the Saved Show leaves the changes %1 made where they are.").arg(copy.computer);
        return false;
    }
    if (ofThisVersion)
    {
        // The usual one, after a crash: what a person knows, not what the app calls its file.
        *question = tr("Recover the unsaved changes from %1?").arg(time);
        *detail = tr("qlcconsole stopped before they were saved. %1 was last saved %2.").arg(show, saved);
    }
    else if (!copy.base.isEmpty())
    {
        *question = tr("Recover the unsaved changes from %1, without what was saved in the show at %2?").arg(time, saved);
        *detail = tr("They were never saved, and were made to an earlier version of %1: another computer or app has "
                     "saved the show since.").arg(show) + QLatin1Char(' ') + asks;
    }
    else
    {
        *question = tr("Recover the unsaved changes from %1?").arg(time);
        *detail = tr("They are newer than %1 (last saved %2), but don't say which computer they were made on, or to "
                     "which version of the show: an older qlcconsole kept them.").arg(show, saved);
    }
    *detail += QLatin1Char(' ')
               + tr("Open the Saved Show leaves them out, and keeps them beside it as %1.")
                     .arg(QFileInfo(kept).fileName());
    return ofThisVersion;
}

int App::askRecovery(const QString &question, const QString &detail, const QStringList &answers,
                     const QStringList &names, int preferred, const QString &title)
{
    /* Nothing writes an autosave while the question is open: the show that
       is open is about to be replaced. */
    m_recoveryAsking = true;
    const auto asked = qScopeGuard([this]() { m_recoveryAsking = false; });

    /* During start-up (-o): inline, in the start-up window. */
    if (m_startupWindow != NULL)
        return m_startupWindow->ask(question, answers, detail, preferred);

    QMessageBox box(this);
    box.setObjectName(QStringLiteral("RecoverAutosave"));
    box.setWindowTitle(title.isEmpty() ? tr("Recover Unsaved Changes") : title);
    box.setIcon(QMessageBox::Question);
    box.setText(question);
    box.setInformativeText(detail);
    QList<QPushButton *> buttons;
    for (int i = 0; i < answers.count(); ++i)
    {
        QPushButton *button = box.addButton(answers.at(i), i == 0 ? QMessageBox::AcceptRole
                                                           : i == answers.count() - 1 ? QMessageBox::RejectRole
                                                                                      : QMessageBox::ActionRole);
        button->setObjectName(names.at(i));
        buttons << button;
    }
    box.setDefaultButton(buttons.at(preferred));
    box.setEscapeButton(buttons.last());
    box.exec();
    for (int i = 0; i < buttons.count(); ++i)
        if (box.clickedButton() == buttons.at(i))
            return i;
    return int(answers.count()) - 1;
}

App::RecoveryChoice App::askAboutAutosave(const QString &showFile, QString *recover)
{
    recover->clear();
    if (showFile.isEmpty())
        return NoRecovery;

    /* Nobody to ask (offscreen, minimal, QLC_NO_RECOVERY_PROMPT): the show
       opens and the files stay as they are. This session's own autosave has
       another name (autosaveFilePath()), so a session that can ask still
       finds them. */
    if (canAskAboutRecovery() == false)
        return NoRecovery;

    RecoveryChoice choice = NoRecovery;
    for (const RecoveryCopy &copy : RecoveryCopy::pending(showFile))
    {
        // Its own: of the show open now, which was saved or let go to get here.
        if (copy.fromHere() && copy.run == m_copyRun)
            continue;

        const QString kept = RecoveryCopy::keptName(showFile, copy.when);
        QString question, detail;
        const bool safe = recoveryQuestion(copy, showFile, kept, &question, &detail);
        const int answer = askRecovery(question, detail, { tr("Recover"), tr("Open the Saved Show"), tr("Cancel") },
                                       { QStringLiteral("Recover"), QStringLiteral("OpenSavedShow"),
                                         QStringLiteral("Cancel") },
                                       safe ? 0 : 1);
        if (answer == 0)
        {
            qDebug() << "[Autosave] Recovering" << copy.path << "as" << showFile;
            *recover = copy.path;
            return RecoverAutosave;
        }
        if (answer != 1)
        {
            qDebug() << "[Autosave] Open cancelled; the autosave left as it is:" << copy.path;
            return CancelOpen;
        }
        choice = OpenSavedShow;
        if (copy.fromAnotherComputer())
            continue;
        /* Not lost: kept beside the show under a name of its own. */
        if (QFile::rename(copy.path, kept))
            qDebug() << "[Autosave] Saved show opened; the autosave kept as" << kept;
        else
            qWarning() << "[Autosave] Could not keep" << copy.path << "as" << kept
                       << "- left where it is, and not written over";
    }
    return choice;
}

QFile::FileError App::loadShowFile(const QString &showFile, const QString &recover)
{
    if (recover.isEmpty())
    {
        // Opened from its folder (File ▸ Open, -o): the show, not a file of its own.
        const QString of = EarlierSave::showOf(showFile);
        if (!of.isEmpty())
            return loadEarlierSave(showFile, of);

        const QFile::FileError error = loadXML(showFile);
        m_savedApartSaid.clear();
        // After the load's own notices: work that isn't in the show comes first.
        if (error == QFile::NoError)
            QTimer::singleShot(0, this, [this]() { saySavedApart(); });
        // Nothing of it can be read: not the end of the show, when an earlier save can.
        const QList<EarlierSave> saves = EarlierSave::of(showFile);
        if (error != QFile::NoError && m_loadRefusal.isEmpty() && !saves.isEmpty() && canAskAboutRecovery()
            && askRecovery(tr("%1 can't be read. Open the save before it, from %2?")
                               .arg(QFileInfo(showFile).fileName(),
                                    QLocale().toString(saves.first().when, QLocale::ShortFormat)),
                           tr("%1 stays as it is until you save. Once that save is open, the ones before it are in "
                              "File ▸ Earlier Saves.").arg(QFileInfo(showFile).fileName()),
                           { tr("Open That Save"), tr("Cancel") },
                           { QStringLiteral("OpenEarlierSave"), QStringLiteral("Cancel") }, 0,
                           tr("Open Earlier Save")) == 0)
        {
            clearDocument();
            return loadEarlierSave(saves.first().path, showFile, false);
        }
        return error;
    }

    /* The autosave's content, as the show: its name, folder and venue,
       so Save writes Show.qlcc. Not saved yet, so modified; the autosave
       stays until then, or until the show's next one has it all. */
    const QByteArray print = QLCFile::fingerprint(recover);
    m_recovering = true;                // pointToCueResume() says it with the cue
    const QFile::FileError error = loadXML(recover, showFile);
    m_recovering = false;
    if (error == QFile::NoError)
    {
        m_recoveredCopy = recover;
        m_recoveredPrint = print;
        m_doc->setModified();
        // Said, not only in the footer's "Unsaved changes": it opened as any show does.
        if (m_resumeNotice.isEmpty())
        {
            oweFilesNotice();
            const QString back = tr("Your unsaved changes are back: Save keeps them.");
            showViewNotice(back, tr("Save"), [this]() {
                hideViewNotice();
                slotFileSave();
            });
            if (m_viewNotice != nullptr)
                m_viewNotice->setProperty("afterStop", back);
        }
    }
    return error;
}

QFile::FileError App::loadEarlierSave(const QString &path, const QString &show, bool offerLast)
{
    QDateTime when = QFileInfo(path).lastModified();
    for (const EarlierSave &save : EarlierSave::of(show) + EarlierSave::savedApart(show))
    {
        if (QFileInfo(save.path) != QFileInfo(path))
            continue;
        when = save.when;
        if (save.apart)
            noteSavedApartOpened(path);
    }

    const QFile::FileError error = loadXML(path, show);
    if (error != QFile::NoError)
        return error;

    /* The save itself stays where it is. Modified, though nobody edited it:
       the show's file still says something else, so Save writes it and a
       close asks. */
    const QString from = QLocale().toString(when, QLocale::ShortFormat);
    m_openedSave = path;
    m_doc->changeJournal()->noteArea(ChangeJournal::Other, tr("Opened the save from %1").arg(from));
    m_doc->setModified();
    m_openedSaveEdits = m_doc->changeJournal()->editCount();
    m_openedSaveOthers = m_doc->changeJournal()->otherCount();
    updateEarlierSavesMenu();

    m_openedSaveSaid = tr("This is the save from %1. Save makes it the show; the one it replaces stays in "
                          "File ▸ Earlier Saves.").arg(from);
    // After the load's own notices: this one says what is open.
    QTimer::singleShot(0, this, [this, path, show, offerLast]() {
        if (m_openedSave != path)
            return;
        if (offerLast && QFile::exists(show))
            showViewNotice(m_openedSaveSaid, tr("Back to the Last Save"), [this, show]() { openSaveOfThisShow(show); });
        else
            showViewNotice(m_openedSaveSaid, QString(), nullptr);
    });
    return error;
}

/* The versions opened here, by file: each is said until then. */
#define SETTINGS_SAVED_APART_OPENED QStringLiteral("workspace/savedApartOpened")

void App::noteSavedApartOpened(const QString &path)
{
    QSettings settings;
    QStringList opened = settings.value(SETTINGS_SAVED_APART_OPENED).toStringList();
    const QString file = QFileInfo(path).absoluteFilePath();
    if (opened.contains(file))
        return;
    opened.prepend(file);
    settings.setValue(SETTINGS_SAVED_APART_OPENED, QStringList(opened.mid(0, 100)));
}

bool App::saySavedApart()
{
    if (m_fileName.isEmpty() || m_doc->mode() == Doc::Operate || !m_openedSave.isEmpty())
        return false;
    const QStringList opened = QSettings().value(SETTINGS_SAVED_APART_OPENED).toStringList();
    QList<EarlierSave> fresh;
    bool unsaid = false;
    for (const EarlierSave &save : EarlierSave::savedApart(m_fileName))
    {
        if (opened.contains(QFileInfo(save.path).absoluteFilePath()))
            continue;
        fresh << save;
        unsaid = unsaid || !m_savedApartSaid.contains(save.path);
    }
    if (!unsaid)
        return false;
    for (const EarlierSave &save : fresh)
        m_savedApartSaid << save.path;
    updateEarlierSavesMenu();

    const QString path = fresh.first().path;
    const QString show = QFileInfo(m_fileName).fileName();
    const QString when = QLocale().toString(fresh.first().when, QLocale::ShortFormat);
    const auto open = [this, path]() { openSaveOfThisShow(path); };
    /* Opened after a crash, the line there says where the show was and that
       the unsaved work is back: it stays, first, with its button, and this
       comes after it. It took that line's place. */
    const QString stopped = m_viewNotice != nullptr && m_viewNotice->property("wanted").toBool()
                            ? m_viewNotice->property("afterStop").toString() : QString();
    if (!stopped.isEmpty())
    {
        const bool resume = m_viewNoticeText->text() == m_resumeNotice;
        const std::function<void()> first = m_viewNoticeAction;
        const QString both = stopped + QLatin1Char(' ')
                             + (fresh.count() == 1
                                    ? tr("Another computer's version of %1, from %2, is in File ▸ Earlier Saves.")
                                          .arg(show, when)
                                    : tr("%2 other computers' versions of %1, the last from %3, are in "
                                         "File ▸ Earlier Saves.").arg(show, QString::number(fresh.count()), when));
        showViewNotice(both, m_viewNoticeButton->text(), first, tr("Open the Other Version"), open);
        m_viewNotice->setProperty("afterStop", stopped);
        if (resume)
            m_resumeNotice = both;
        return true;
    }
    showViewNotice(fresh.count() == 1
                       ? tr("Two computers saved %1 before either had the other's. The other version, from %2, is in "
                            "File ▸ Earlier Saves.").arg(show, when)
                       : tr("Two computers saved %1 before either had the other's. %2 other versions, the last from %3, "
                            "are in File ▸ Earlier Saves.").arg(show, QString::number(fresh.count()), when),
                   tr("Open the Other Version"), open);
    return true;
}

bool App::onlyOpenedAnEarlierSave() const
{
    return !m_openedSave.isEmpty() && m_doc->changeJournal()->editCount() == m_openedSaveEdits
           && m_doc->changeJournal()->otherCount() == m_openedSaveOthers;
}

void App::openSaveOfThisShow(const QString &path)
{
    // Not under a running show (the menu is greyed too).
    if (m_doc->mode() == Doc::Operate || refuseShowPath(path) || refuseNewerShow(path))
        return;
    commitTyping();
    // Going from one save to the next to find the right one: nothing to lose, nothing asked.
    if (!onlyOpenedAnEarlierSave())
    {
        // Saving first makes one more: not the one wanted that goes.
        m_wantedSave = path;
        const auto wanted = qScopeGuard([this]() { m_wantedSave.clear(); });
        if (!saveModifiedDoc(tr("Open Earlier Save")))
            return;
    }
    replaceOpenShow(path);
}

void App::updateEarlierSavesMenu()
{
    if (m_earlierSavesMenu == nullptr)
        return;
    m_earlierSavesMenu->clear();
    const QString show = fileName();
    const QFileInfo last(show);
    const QDateTime now = QDateTime::currentDateTime();

    /* The last save; what another computer saved while the two were apart;
       the last ten; what is left of the days before, the last save of each. */
    enum Part { LastSave, Apart, Before, Days };
    struct Row { QString path; QDateTime when; Part part; };
    QList<Row> rows;
    if (!show.isEmpty() && last.exists())
        rows << Row{ show, QDateTime::fromSecsSinceEpoch(last.lastModified().toSecsSinceEpoch()), LastSave };
    const int before = int(rows.count());
    int ten = 0;
    for (const EarlierSave &save : EarlierSave::savedApart(show) + EarlierSave::of(show))
        // One put there by a save that then failed is still the show's own.
        if (rows.isEmpty() || save.when != rows.first().when
            || QLCFile::fingerprint(save.path) != QLCFile::fingerprint(show))
            rows << Row{ save.path, save.when,
                         save.apart ? Apart : ++ten <= EarlierSave::Kept ? Before : Days };

    for (int i = 0; i < rows.count(); ++i)
    {
        const QString plain = EarlierSave::label(rows.at(i).when, now);
        const bool twice = std::count_if(rows.cbegin(), rows.cend(), [&](const Row &row) {
            return EarlierSave::label(row.when, now) == plain; }) > 1;
        const QString text = twice ? EarlierSave::label(rows.at(i).when, now, true) : plain;
        const QString path = rows.at(i).path;
        const Part part = rows.at(i).part;
        QAction *action = m_earlierSavesMenu->addAction(part == LastSave ? tr("Last Save: %1").arg(text)
                                                        : part == Apart ? tr("Other Version: %1").arg(text) : text);
        action->setData(path);
        action->setCheckable(true);
        action->setChecked(m_openedSave.isEmpty() ? i < before : QFileInfo(path) == QFileInfo(m_openedSave));
        action->setToolTip(part == Apart
                               ? tr("Saved on one computer while another saved the show too, before either had the "
                                    "other's. It is not in the show.\n%1").arg(QDir::toNativeSeparators(path))
                               : QDir::toNativeSeparators(path));
        // Queued: opening it fills this menu again, with the action clicked in it.
        connect(action, &QAction::triggered, this, [this, path]() { openSaveOfThisShow(path); },
                Qt::QueuedConnection);
        if (rows.count() > i + 1 && rows.at(i + 1).part != part)
            m_earlierSavesMenu->addSeparator();
    }

    const bool running = m_doc->mode() == Doc::Operate;
    m_earlierSavesMenu->setEnabled(!running && rows.count() > before);
    m_earlierSavesMenu->menuAction()->setToolTip(
        running ? tr("Not in Operate: go to Design first.")
        : rows.count() <= before ? tr("Each time you save, the save it replaces is kept here. There are none yet.")
                                 : tr("The last %1 saves of this show before the one on disk, then the last "
                                      "one of each day before those. Nothing is replaced until you save.")
                                       .arg(EarlierSave::Kept));
}

void App::countEarlierSavesCues()
{
    for (QAction *action : m_earlierSavesMenu->actions())
    {
        if (action->isSeparator() || action->property("counted").toBool())
            continue;
        action->setProperty("counted", true);
        const int cues = EarlierSave::cueCount(action->data().toString());
        if (cues >= 0)
            action->setText(QStringLiteral("%1 · %2").arg(action->text(), cues == 1 ? tr("1 Cue") : tr("%1 Cues").arg(cues)));
    }
}

/*****************************************************************************
 * Status Bar
 *****************************************************************************/

void App::updateVenueFooter()
{
    if (m_venueChip == nullptr)
    {
        return;
    }
    // Hidden with Venues off for the show (VenueChip::wanted()).
    m_venueChip->setAlwaysShown(m_workspaceView != ClassicView);
}

void App::applyShowFeatures()
{
    ShowFeatures *sf = ShowFeatures::instance();
    updateWorkspaceViewActions();       // Custom… is ticked while one is off
    // The footer: the four optional chips, the venue chip and Show Review's.
    applyFooterChips();
    updateVenueFooter();
    if (m_venueAction != nullptr)
        m_venueAction->setVisible(sf->on(ShowFeatures::Venues));
    updateReviewStatus();
    if (!sf->on(ShowFeatures::Review) && m_reviewTimer != nullptr)
        m_reviewTimer->stop();
    // The tabs' own surfaces look again.
    if (FixtureManager *fm = FixtureManager::instance())
        fm->updateView();
    if (m_statusFitTimer != nullptr)
        m_statusFitTimer->start();
}

QString App::venueFooterText() const
{
    return m_venueChip != nullptr && !m_venueChip->isHidden() ? m_venueChip->text() : QString();
}

QMenu *App::openVenueMenu()
{
    return m_venueChip != nullptr ? m_venueChip->openMenu() : nullptr;
}

void App::openBoardLog(quint32 universe, bool lampTest)
{
    // One log a board: an open one comes forward.
    for (BoardLogDialog *d : findChildren<BoardLogDialog *>())
        if (d->universe() == universe)
        {
            d->raise();
            d->activateWindow();
            if (lampTest)
                d->startLampTest();
            return;
        }
    BoardLogDialog *dlg = new BoardLogDialog(m_doc, universe, this);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->show();
    if (lampTest)
        dlg->startLampTest();
}

void App::initStatusBar()
{
    // One message at a time, never drawn under or over a chip (FooterBar).
    if (QStatusBar *old = statusBar(); qobject_cast<FooterBar *>(old) == nullptr)
    {
        setStatusBar(new FooterBar(this));
        /* Gone now, not later: QMainWindow only hides it and deletes it on
           a later turn, and until then the layout checks found the hidden
           old bar first and saw the central area stop short of nothing (a
           false "stuck mid-drag" self-heal at start-up, viewlayout). */
        delete old;
        /* Every message is kept with its time (Show readiness ▸ Recent
           messages), and on disk beside the boards' logs: a problem too
           quick to read could not be found afterwards (2026-12-23). */
        connect(MessageLog::instance(), &MessageLog::added, this, [this](const QString &text, bool problem) {
            if (problem)
                qWarning().noquote() << "[Message]" << text;
            SurfaceSetup *ss = m_doc != nullptr ? m_doc->surfaceSetup() : nullptr;
            if (ss != nullptr)
                ss->boardLog()->logMessage(text, problem);
        });
        connect(static_cast<FooterBar *>(statusBar()), &FooterBar::recentRequested, this, &App::showStatusDetails);
    }
    QStatusBar* sb = statusBar();
    m_statusFitTimer = new QTimer(this);
    m_statusFitTimer->setSingleShot(true);
    m_statusFitTimer->setInterval(0);
    connect(m_statusFitTimer, &QTimer::timeout, this, &App::fitStatusBar);
    if (FooterBar *bar = qobject_cast<FooterBar *>(statusBar()))
        connect(bar, &FooterBar::wordsChanged, m_statusFitTimer, qOverload<>(&QTimer::start));
    sb->installEventFilter(this);       // a chip's size changed: fit again

    // Create mode label (far left). No stretch: a dedicated spacer centres the
    // global MTC/Load chips between the mode label and the right-hand chips.
    m_statusModeLabel = new QLabel(this);
    m_statusModeLabel->setObjectName("footerReadiness");
    m_statusModeLabel->setMinimumWidth(160);
    m_statusModeLabel->installEventFilter(this);   // click → full ShowStatus details
    addFooterChip(sb, m_statusModeLabel, QStringLiteral("readiness"));

    // The venue chip (board Q129, Q150): "Venue: Lincoln HS", beside the
    // readiness chip; a click opens the venue menu. Keeps itself up to date.
    if (m_doc != NULL && m_doc->programmer() != NULL)
    {
        m_venueChip = new VenueChip(m_doc, this);
        addFooterChip(sb, m_venueChip, QStringLiteral("venue"));
        updateVenueFooter();
    }

    // Teaching mode (Settings ▸ Teaching): a chip while the show is a
    // teaching show, in every view. A click opens its menu.
    m_statusTeachingLabel = new QLabel(tr("TEACHING"), this);
    m_statusTeachingLabel->setObjectName(QStringLiteral("footerTeaching"));
    m_statusTeachingLabel->setCursor(Qt::PointingHandCursor);
    // The Student chips' blue, written once for TEACHING and the level chip.
    const QString studentBlue = QStringLiteral("QLabel { color: #1e73be; font-weight: bold; }");
    FooterChips::setStyle(m_statusTeachingLabel, studentBlue);
    m_statusTeachingLabel->setProperty("helpTopic", QStringLiteral("teaching.md"));
    m_statusTeachingLabel->installEventFilter(this);
    m_statusTeachingLabel->hide();
    addFooterChip(sb, m_statusTeachingLabel, QStringLiteral("teaching"));
    /* The level (Q249): STUDENT or ADVANCED, none at Standard; a click
       opens the three levels. */
    m_statusLevelLabel = new QLabel(this);
    m_statusLevelLabel->setObjectName(QStringLiteral("footerLevel"));
    m_statusLevelLabel->setCursor(Qt::PointingHandCursor);
    FooterChips::setStyle(m_statusLevelLabel, studentBlue);
    m_statusLevelLabel->setProperty("helpTopic", QStringLiteral("getting-started.md#levels"));
    m_statusLevelLabel->installEventFilter(this);
    m_statusLevelLabel->hide();
    addFooterChip(sb, m_statusLevelLabel, QStringLiteral("student"));
    updateLevelChip();
    if (m_doc != NULL)
        connect(m_doc->teachingSettings(), &TeachingSettings::teachingChanged,
                this, &App::updateTeachingStatus);
    updateTeachingStatus();

    // Show Review (docs/features/show-review.md): what's open in the show's
    // design, beside readiness. A click opens the Review panel. It re-checks
    // itself a moment after the show changes, in Design only (decided, can
    // change: the design's "live review" on by default, as every v1 check
    // is cheap); a run that took long stops that until the next Re-check.
    m_statusReviewLabel = new QLabel(this);
    m_statusReviewLabel->setObjectName(QStringLiteral("footerReview"));
    m_statusReviewLabel->setCursor(Qt::PointingHandCursor);
    m_statusReviewLabel->setProperty("helpTopic", QStringLiteral("show-review.md"));
    m_statusReviewLabel->installEventFilter(this);
    m_statusReviewLabel->hide();
    addFooterChip(sb, m_statusReviewLabel, QStringLiteral("review"));
    if (m_doc != NULL)
    {
        ShowReviewPanel::setShared(m_doc, this);
        ShowReviewPanel::setJumper([this](QWidget *parent, const QString &jump, const QVariantList &data) {
            return reviewJump(parent, jump, data);
        });
        // Every hazard surface opens the show's Hazards & Crew window here (H1).
        ShowSettingsDialog::setOpener([this](QWidget *, ShowSettingsDialog::Page page) {
            openShowSettings(page);
        });
        // Before the House Opens (docs/features/dress-rehearsal.md): what
        // the app knows about being ready, on one page. These are the parts
        // only the app holds; the rest it reads itself.
        PreshowCheck::setShared(m_doc, this);
        PreshowCheck::Hooks preshow;
        preshow.pads = [this]() {
            return m_inputNotices != nullptr ? m_inputNotices->devices() : QList<InputDeviceNotices::Device>();
        };
        preshow.autosaveOn = [this]() { return isAutosaveEnabled(); };
        preshow.autosaveMinutes = [this]() { return autosaveInterval(); };
        preshow.autosaveFailure = [this]() { return m_autosaveFailure; };
        preshow.turnAutosaveOn = [this]() { setAutosaveEnabled(true); };
        preshow.openPerformance = [this](QWidget *parent) {
            openSettings(QStringLiteral("performance"), parent);
            if (PreshowCheck::shared() != nullptr)
                PreshowCheck::shared()->refresh();
        };
        preshow.quickFocus = [this](QWidget *) { slotFocusMode(); };
        PreshowCheck::setHooks(preshow);
        /* One "is the show ready?" light (R2) for the Run tab and the footer,
           from the page above; a drop in Operate is said once (UX-53). */
        ReadyLight *ready = new ReadyLight(m_doc, this);
        connect(ready, &ReadyLight::changed, this, &App::updateStatusBar);
        connect(ready, &ReadyLight::dropped, this, [this](const QString &text) {
            if (ProgrammerController *pc = m_doc->programmer())
                emit pc->operatorAnnounce(text, ControllerScheme::ImportantPriority);
        });
        connect(m_doc->showReview(), &ShowReview::reviewed, this, &App::updateReviewStatus);
        connect(m_doc->showReview(), &ShowReview::acceptancesChanged, this, &App::updateReviewStatus);
        m_reviewTimer = new QTimer(this);
        m_reviewTimer->setSingleShot(true);
        m_reviewTimer->setInterval(2000);
        connect(m_reviewTimer, &QTimer::timeout, this, [this]() {
            if (m_doc == NULL || m_doc->mode() != Doc::Design
                || !ShowFeatures::isOn(ShowFeatures::Review))   // off for the show: Re-check only
                return;
            const ShowReview::Result &last = m_doc->showReview()->lastResult();
            if (last.ran && last.ms > 500)
                return;                 // too slow to run unasked: Re-check does
            m_doc->showReview()->run();
        });
        auto later = [this]() { m_reviewTimer->start(); };
        connect(m_doc, &Doc::loaded, this, later);
        connect(m_doc, &Doc::fixtureAdded, this, later);
        connect(m_doc, &Doc::fixtureRemoved, this, later);
        connect(m_doc, &Doc::fixtureChanged, this, later);
        connect(m_doc, &Doc::fixtureGroupAdded, this, later);
        connect(m_doc, &Doc::fixtureGroupRemoved, this, later);
        connect(m_doc, &Doc::fixtureGroupChanged, this, later);
        connect(m_doc, &Doc::paletteAdded, this, later);
        connect(m_doc, &Doc::paletteRemoved, this, later);
        connect(m_doc, &Doc::functionAdded, this, later);
        connect(m_doc, &Doc::functionRemoved, this, later);
        connect(m_doc, &Doc::functionChanged, this, later);
        connect(m_doc->showTree(), &ShowTreeController::changed, this, later);
        // The Virtual Console marks the show modified on every edit.
        connect(m_doc, &Doc::modified, this, later);
    }
    updateReviewStatus();

    // Rig network gate (InputOutputMap::transmitGateStatus()), right beside
    // the readiness chip: "Output held — not on the rig network". Hidden
    // while there is nothing to say.
    m_statusRigNetLabel = new QLabel(this);
    m_statusRigNetLabel->setObjectName("footerRigNetwork");
    m_statusRigNetLabel->setCursor(Qt::PointingHandCursor);
    m_statusRigNetLabel->setProperty("helpTopic", QStringLiteral("connections.md#only-transmit-on-the-rig-network"));
    m_statusRigNetLabel->installEventFilter(this);  // click → Settings, rig networks
    m_statusRigNetLabel->hide();
    addFooterChip(sb, m_statusRigNetLabel, QStringLiteral("rignet"));

    // Show only, beside it: "Lasers held: Design". A laser, fogger or flame
    // relay kept safe is said, never silent. Hidden while nothing holds one.
    m_statusShowOnlyLabel = new QLabel(this);
    m_statusShowOnlyLabel->setObjectName(QStringLiteral("footerShowOnly"));
    m_statusShowOnlyLabel->setCursor(Qt::PointingHandCursor);
    m_statusShowOnlyLabel->setProperty("helpTopic", QStringLiteral("fixture-manager.md#output-rules"));
    m_statusShowOnlyLabel->installEventFilter(this);   // click → their Output Rules
    m_statusShowOnlyLabel->hide();
    addFooterChip(sb, m_statusShowOnlyLabel, QStringLiteral("showonly"));
    if (m_doc != NULL && m_doc->outputRuleKeeper() != nullptr)
    {
        connect(m_doc->outputRuleKeeper(), &OutputRuleKeeper::showOnlyChanged,
                this, &App::updateShowOnlyFooter);
        // A stop left a curtain where it was: said here until the GO.
        connect(m_doc->outputRuleKeeper(), &OutputRuleKeeper::stageMachineryChanged,
                this, &App::updateShowOnlyFooter);
        connect(m_doc, &Doc::fixtureChanged, this, [this](quint32) { updateShowOnlyFooter(); });
        updateShowOnlyFooter();
    }

    /* Hazards (Q352/Q353): SAFE, ARMED, HOLD DOWN or ACTIVE whenever the show has
       one, and a cue that skipped one says so ("CO2 jet skipped — not
       held"). A click opens the spotter's controls. */
    m_statusHazardLabel = new QLabel(this);
    m_statusHazardLabel->setObjectName(QStringLiteral("footerHazard"));
    m_statusHazardLabel->setCursor(Qt::PointingHandCursor);
    m_statusHazardLabel->setProperty("helpTopic", QStringLiteral("fixture-manager.md#hazards-and-arming"));
    m_statusHazardLabel->installEventFilter(this);
    m_statusHazardLabel->hide();
    addFooterChip(sb, m_statusHazardLabel, QStringLiteral("hazard"));
    if (m_doc != NULL && m_doc->outputRuleKeeper() != nullptr)
    {
        connect(m_doc->outputRuleKeeper(), &OutputRuleKeeper::hazardsChanged, this, &App::updateHazardFooter);
        connect(m_doc->outputRuleKeeper(), &OutputRuleKeeper::hazardLogged, this, &App::updateHazardFooter);
        // A slider or the Simple Desk on a hazard: why it stays dark.
        connect(m_doc->outputRuleKeeper(), &OutputRuleKeeper::handHeldOnHazard, this, [this](const QString &why) {
            FooterBar::problem(this, why, 8000);
        });
        if (SimpleDesk *desk = SimpleDesk::instance())
            connect(desk, &SimpleDesk::said, this, [this](const QString &line) {
                statusBar()->showMessage(line, 15000);
            });
        /* A show opened with hazards its cues fire: said once, so a hazer
           that stays dark is never a surprise (053p review). */
        connect(m_doc, &Doc::loaded, this, [this]() {
            QTimer::singleShot(0, this, [this]() {
                if (m_doc == NULL || m_doc->outputRuleKeeper() == nullptr)
                    return;
                const QString notice = m_doc->outputRuleKeeper()->hazardLoadNotice();
                if (!notice.isEmpty())
                    statusBar()->showMessage(notice, 15000);
            });
        });
        /* What comes out follows its cue's fade, which signals nothing: the
           chip says ACTIVE for as long as it does. */
        QTimer *live = new QTimer(this);
        live->setInterval(250);
        connect(live, &QTimer::timeout, this, [this]() {
            const OutputRuleKeeper *k = m_doc != NULL ? m_doc->outputRuleKeeper() : nullptr;
            if (k != nullptr && k->hazardsLive() != m_hazardsLiveSaid)
                updateHazardFooter();
        });
        live->start();
        updateHazardFooter();
    }

    /* An old show that keeps console jobs (Blackout, Blind, Sub GO...) on
       its boards: offered, once it has opened, to move them to this computer
       (board Q433 B). Not on the offscreen/minimal platforms (the tests, CI)
       unless QLC_CONSOLE_JOBS_OFFER=1: nobody there to answer it. */
    if (m_doc != NULL)
        connect(m_doc, &Doc::loaded, this, [this]() {
            const QString platform = QGuiApplication::platformName();
            if ((platform == QLatin1String("offscreen") || platform == QLatin1String("minimal"))
                && qEnvironmentVariableIntValue("QLC_CONSOLE_JOBS_OFFER") != 1)
                return;
            QTimer::singleShot(0, this, [this]() {
                if (m_doc != NULL && m_doc->mode() == Doc::Design)
                    ConsoleJobsOffer::offer(m_doc, fileName(), this);
            });
        });

    // Software Update's chip: "Update available: 0.1.1". Never a pop-up --
    // a show may be running -- just this, until it is clicked.
    m_statusUpdateLabel = new QLabel(this);
    m_statusUpdateLabel->hide();
    addFooterChip(sb, m_statusUpdateLabel, QStringLiteral("update"));

    // P45, Classic QLC+ only: the Virtual Console plays Show Tree content
    // (a Cue Runner, buttons on cue lists or hits), which only the
    // qlcconsole view edits. Says so, offers the switch, never makes it.
    {
        m_statusShowTreeNotice = new QFrame(this);
        m_statusShowTreeNotice->setObjectName(QStringLiteral("footerShowTreeNotice"));
        m_statusShowTreeNotice->setProperty("helpTopic", QStringLiteral("getting-started.md#views"));
        QHBoxLayout *row = new QHBoxLayout(m_statusShowTreeNotice);
        row->setContentsMargins(4, 0, 0, 0);
        row->setSpacing(4);
        QLabel *text = new QLabel(tr("This show uses the Show Tree. Open the qlcconsole view to edit it."),
                                  m_statusShowTreeNotice);
        text->setObjectName(QStringLiteral("footerShowTreeNoticeText"));
        row->addWidget(text);
        m_statusShowTreeButton = new QPushButton(tr("Switch to the qlcconsole View"), m_statusShowTreeNotice);
        m_statusShowTreeButton->setObjectName(QStringLiteral("footerShowTreeNoticeButton"));
        // Its own face: the macOS style's is pale under a dark theme's pale words.
        m_statusShowTreeButton->setStyleSheet(QStringLiteral(
            "QPushButton { background: transparent; border: 1px solid palette(mid); "
            "border-radius: 3px; padding: 1px 8px; } QPushButton:hover { border-color: palette(window-text); }"));
        row->addWidget(m_statusShowTreeButton);
        QToolButton *close = new QToolButton(m_statusShowTreeNotice);
        close->setObjectName(QStringLiteral("footerShowTreeNoticeClose"));
        close->setText(QStringLiteral("×"));
        close->setAutoRaise(true);
        FooterChips::setStyle(close, QLatin1String(kPlainButtonSheet));
        close->setToolTip(tr("Dismiss (it comes back when the show is next opened)"));
        row->addWidget(close);
        connect(m_statusShowTreeButton, &QPushButton::clicked, this, [this]() {
            switchFromClassic();
        });
        connect(close, &QToolButton::clicked, this, [this]() {
            m_showTreeNoticeDismissed = true;
            updateShowTreeNotice();
        });
        m_statusShowTreeNotice->hide();
        sb->addWidget(m_statusShowTreeNotice, 0);
    }
    if (m_noGui == false)
    {
        m_updateManager = new UpdateManager(m_doc, this);
        m_updateManager->setFooterLabel(m_statusUpdateLabel);
        connect(m_updateManager, &UpdateManager::restartRequested, this, [this]() {
            m_restartForUpdate = true;
            if (close() == false)
                m_restartForUpdate = false;     // kept open (unsaved changes, cancel)
        });
        m_updateManager->scheduleChecks();
    }
    if (m_doc != NULL)
    {
        connect(m_doc->inputOutputMap(), &InputOutputMap::transmitGateChanged,
                this, [this]() { updateRigNetworkFooter(); updateOutputReadiness(); });
        updateRigNetworkFooter();
    }

    // Grand Master footer fader (far left, right after the mode label — moved
    // here from the right-hand permanent-chip group per Branson). GM
    // previously lived only inside the Virtual Console tab, unlike its
    // safety-tier siblings (Blackout, Blind, Show Lock), all global-toolbar/
    // footer. Compact horizontal slider, always visible and adjustable
    // regardless of the active tab. Driven by the same InputOutputMap GM
    // hooks the VC-embedded GrandMasterSlider widget uses, so both stay in
    // sync. Non-permanent (addWidget, not addPermanentWidget) — like
    // m_statusModeLabel, it would be temporarily hidden by statusBar()->
    // showMessage(), which this app doesn't currently use.
    {
        QWidget *gmBox = new QWidget(this);
        gmBox->setObjectName("footerGrandMaster");
        m_statusGrandMasterBox = gmBox;
        QHBoxLayout *gmLayout = new QHBoxLayout(gmBox);
        gmLayout->setContentsMargins(0, 0, 4, 0);
        gmLayout->setSpacing(4);
        m_statusGrandMasterSlider = new QSlider(Qt::Horizontal, gmBox);
        m_statusGrandMasterSlider->setRange(0, 255);
        // Cap, don't fix, the width — a hard setFixedWidth() here (stacked
        // right next to m_statusModeLabel's own hard 300px minimum, both in
        // the status bar's non-stretching left region) forced the whole
        // window's minimum size wider than some displays, making it
        // un-shrinkable and pushing it off-screen. A max lets the layout
        // actually compress this under pressure instead.
        m_statusGrandMasterSlider->setMaximumWidth(70);
        m_statusGrandMasterSlider->setToolTip(tr("Grand Master"));
        /* Never the keyboard: a show opened, or Operate began, with it in
           here, and Down meant for a list dimmed the whole rig (Home: to
           nothing). The mouse, the wheel and boards move it. */
        m_statusGrandMasterSlider->setFocusPolicy(Qt::NoFocus);
        gmLayout->addWidget(m_statusGrandMasterSlider);
        m_statusGrandMasterValueLabel = new QLabel(gmBox);
        // Fixed to the widest possible reading ("100%") so dragging the
        // fader doesn't reflow every chip to its right as the digit count
        // changes (1% vs 100%) — same reasoning as m_statusLoadLabel below.
        m_statusGrandMasterValueLabel->setFixedWidth(
            QFontMetrics(font()).horizontalAdvance(QStringLiteral("100%")) + 2);
        gmLayout->addWidget(m_statusGrandMasterValueLabel);
        if (m_doc != NULL)
        {
            uchar gmVal = m_doc->inputOutputMap()->grandMasterValue();
            m_statusGrandMasterSlider->setValue(gmVal);
            m_statusGrandMasterValueLabel->setText(
                QString("%1%").arg(qRound(double(gmVal) * 100.0 / 255.0)));
            connect(m_doc->inputOutputMap(), &InputOutputMap::grandMasterValueChanged,
                    this, &App::slotFooterGrandMasterValueChanged);
        }
        connect(m_statusGrandMasterSlider, &QSlider::valueChanged,
                this, &App::slotFooterGrandMasterMoved);
        gmBox->setVisible(footerChipWanted(FooterGrandMaster));   // View ▸ Footer, or its right-click ▸ Hide
        addFooterChip(sb, gmBox, QStringLiteral("gm"));
    }
    m_statusMastersHeldLabel = new QLabel(this);
    m_statusMastersHeldLabel->setObjectName(QStringLiteral("footerMastersHeld"));
    FooterChips::setStyle(m_statusMastersHeldLabel, QStringLiteral("QLabel { color: #b9770e; font-weight: bold; }"));
    m_statusMastersHeldLabel->hide();
    addFooterChip(sb, m_statusMastersHeldLabel, QStringLiteral("heldmasters"));
    if (m_doc != NULL)
        connect(m_doc->speedMasters(), &SpeedMasters::changed, this, [this](int) { updateMastersHeldChip(); });

    // The speed masters beside the GM: each master's tempo, lit on its beat;
    // a click opens the Speed Masters window at it.
    if (m_doc != NULL)
    {
        m_statusSpeedMasters = new SpeedMastersFooter(m_doc, this);
        m_statusSpeedMasters->setVisible(footerChipWanted(FooterSpeedMasters));   // View ▸ Footer, or its right-click ▸ Hide
        addFooterChip(sb, m_statusSpeedMasters, QStringLiteral("speed"));
    }

    // Spacer that pushes the centred health chips (MTC/Load, created below)
    // rightward off the mode label. The status bar's built-in message area
    // supplies the balancing stretch on their right, so the two chips sit
    // centred between the mode label and the right-hand permanent chip group.
    /* The tip chip (docs/design/TIPS.md): at the end of the left-hand
       chips, so a tip coming or going moves none of them. */
    if (m_tipChip == nullptr)
    {
        m_tipChip = new TipChip(sb);
        sb->addWidget(m_tipChip, 0);
    }

    QWidget *centreSpacer = new QWidget(this);
    sb->addWidget(centreSpacer, 1);

    // Global system-health chips: MIDI Time Code + engine load. These are
    // app-wide (the timecode source and MasterTimer are global), so they live
    // in the status bar and stay visible across tabs. Centred (not in the
    // right-hand group) per the footer layout.
    // Monospace so the changing digits keep a constant width and don't jiggle
    // the neighbouring chips as they update.
    QFont chipFont = font();
    chipFont.setStyleHint(QFont::Monospace);
    chipFont.setFamily(QFontDatabase::systemFont(QFontDatabase::FixedFont).family());

    /* What the main cue list's GO plays next (docs/design/SHOW_CONTROL_DESIGN.md);
       click for GO, Back, Stop and loading another cue. Hidden when the
       show has no cue list to follow. */
    m_statusStandby = new QToolButton(this);
    m_statusStandby->setObjectName(QStringLiteral("footerStandby"));
    m_statusStandby->setAutoRaise(true);
    m_statusStandby->setToolButtonStyle(Qt::ToolButtonTextOnly);
    FooterChips::setStyle(m_statusStandby, QLatin1String(kPlainButtonSheet));
    // Status only (Q74): Run is where GO is; a click brings it forward.
    m_statusStandby->setToolTip(tr("The main cue list: what GO (%1) plays next. Click for the Run tab.")
                                .arg(m_cueGoAction->shortcut().toString(QKeySequence::NativeText)));
    m_statusStandby->setProperty("helpTopic", QStringLiteral("show-control.md"));
    m_statusStandby->hide();
    connect(m_statusStandby, &QToolButton::clicked, this, [this]() { showContext(tr("Run")); });
    addFooterChip(sb, m_statusStandby, QStringLiteral("next"));
    QTimer *standby = new QTimer(this);
    connect(standby, &QTimer::timeout, this, &App::slotUpdateStandby);
    standby->start(250);

    m_statusTimecodeLabel = new QLabel(this);
    m_statusTimecodeLabel->setObjectName("footerTimecode");
    m_statusTimecodeLabel->setFont(chipFont);
    m_statusTimecodeLabel->setToolTip(tr("MIDI Time Code. Grey: no source. "
        "Amber: connected but not advancing (spoken scene / manual GO). "
        "Green: rolling.\n\nClick to bind the timecode source / Follow MTC."));
    m_statusTimecodeLabel->setCursor(Qt::PointingHandCursor);
    m_statusTimecodeLabel->installEventFilter(this);   // click → bind menu
    addFooterChip(sb, m_statusTimecodeLabel, QStringLiteral("timecode"));

    m_statusLoadLabel = new QLabel(this);
    m_statusLoadLabel->setObjectName("footerLoad");
    m_statusLoadLabel->setFont(chipFont);
    m_statusLoadLabel->setAlignment(Qt::AlignCenter);
    // Fixed width sized to the widest reading, so the % / ms changing never
    // shifts the MTC chip left/right.
    m_statusLoadLabel->setFixedWidth(
        QFontMetrics(chipFont).horizontalAdvance(QStringLiteral("Load: 00.00 / 00 ms (000%)  stall 000 ms")) + 14);
    m_statusLoadLabel->setToolTip(tr("Engine tick compute time vs the per-tick "
        "budget. Amber above 60%, red at/over budget (dropped frames likely).\n\n"
        "Click for the heaviest running functions."));
    m_statusLoadLabel->setCursor(Qt::PointingHandCursor);
    m_statusLoadLabel->installEventFilter(this);   // click → LoadBreakdown
    m_statusLoadLabel->setVisible(footerChipWanted(FooterLoad));   // View ▸ Footer, or its right-click ▸ Hide
    addFooterChip(sb, m_statusLoadLabel, QStringLiteral("load"));

    // Estimated electrical load (Design mode) — the designed peak draw across the
    // rig's power sources/circuits. Red when a circuit or UPS is over its limit.
    m_statusPowerLabel = new QLabel(this);
    m_statusPowerLabel->setFont(chipFont);
    m_statusPowerLabel->setToolTip(tr("Estimated peak electrical load across the rig "
        "(Design mode). Red = a circuit or UPS is over its rated/derated limit.\n\n"
        "Click to open the circuits editor."));
    m_statusPowerLabel->setCursor(Qt::PointingHandCursor);
    m_statusPowerLabel->installEventFilter(this);   // click → circuits dialog
    m_statusPowerLabel->hide();   // shown once a Design-mode estimate arrives
    addFooterChip(sb, m_statusPowerLabel, QStringLiteral("power"));

    // Move-in-black dangle warning — a Marked (positioned-but-dark) fixture
    // that no upcoming cue is about to light, i.e. a pre-set nothing is going
    // to reveal. Checked continuously regardless of Auto move-in-black being
    // on (manual marks dangle too). Amber pill; hidden when nothing dangles.
    m_statusDangleLabel = new QLabel(this);
    m_statusDangleLabel->setFont(chipFont);
    m_statusDangleLabel->setStyleSheet(
        "QLabel { color:#000000; background:#f5a623; padding:1px 6px; border-radius:3px; }");
    m_statusDangleLabel->hide();
    addFooterChip(sb, m_statusDangleLabel, QStringLiteral("dangle"));

    // "Under timeline control" chip — visible only in Operate while a show drives
    // the rig. Green = timeline driving; amber = suspended (VC takeover). Sits
    // with the centred health chips (the timeline is a global runtime state).
    m_statusTimelineLabel = new QLabel(this);
    m_statusTimelineLabel->setToolTip(tr("Timeline control. Green: the show timeline "
        "is driving the rig. Amber: suspended — the Virtual Console has taken over "
        "(the playhead keeps tracking; resume to hand it back)."));
    m_statusTimelineLabel->hide();
    addFooterChip(sb, m_statusTimelineLabel, QStringLiteral("timeline"));

    // Mirror centreSpacer on the right of the chip group: QStatusBar's own
    // built-in message-area stretch isn't a real, predictable counterpart to
    // an explicit stretch=1 spacer, so relying on it left the MTC/Load/Power
    // chips reading as right-justified instead of centred. Two matching
    // spacers bracketing the group is the reliable way to centre it.
    QWidget *centreSpacerRight = new QWidget(this);
    sb->addWidget(centreSpacerRight, 1);

    // Smooth the chip readout: anchor on each fresh position, then a ~30Hz timer
    // glides the displayed time between packets (bounded, like the show cursor),
    // so the chip reads smoothly even though MTC arrives in chunks.
    m_tcWall.start();
    m_tcDisplayTimer = new QTimer(this);
    m_tcDisplayTimer->setInterval(33);
    connect(m_tcDisplayTimer, &QTimer::timeout, this, &App::slotTimecodeStatusChanged);

    if (m_doc != NULL)
    {
        TimecodeSource *tc = m_doc->timecodeSource();
        connect(tc, &TimecodeSource::timeChanged, this, [this](quint32 ms) {
            m_tcAnchorMs = ms;                       // fresh position → re-anchor
            m_tcAnchorWallMs = m_tcWall.elapsed();
            slotTimecodeStatusChanged();
        });
        connect(tc, SIGNAL(runningChanged(bool)), this, SLOT(slotTimecodeStatusChanged()));
        // The source is picked here or in Connections → Devices → MIDI timecode.
        connect(tc, &TimecodeSource::sourceUniverseChanged,
                this, &App::slotTimecodeStatusChanged);
    }
    slotTimecodeStatusChanged();

    // Keep the timeline chip + exit button in sync with the ShowManager's
    // running/suspended state. (The singleton exists — its tab is built before
    // the status bar.)
    if (ShowManager::instance() != NULL)
    {
        connect(ShowManager::instance(), SIGNAL(timelineControlChanged()),
                this, SLOT(slotTimelineControlChanged()));
        connect(ShowManager::instance(), SIGNAL(followTimecodeChanged(bool)),
                this, SLOT(slotFollowTimecodeChanged(bool)));
        // A transport press the timeline refused (following MTC): why, here.
        connect(ShowManager::instance(), &ShowManager::refused, this,
                [this](const QString &why) { FooterBar::problem(this, why, 6000); });
        connect(ShowManager::instance(), &ShowManager::said, this,
                [this](const QString &why) { statusBar()->showMessage(why, 6000); });
        slotFollowTimecodeChanged(ShowManager::instance()->followTimecode());
    }
    slotTimelineControlChanged();

    m_healthTimer = new QTimer(this);
    m_healthTimer->setInterval(500);
    connect(m_healthTimer, SIGNAL(timeout()), this, SLOT(slotUpdateHealthFooter()));
    m_healthTimer->start();
    slotUpdateHealthFooter();

    // Programmer selection indicator (between mode and dirty). Hidden
    // when nothing is selected, otherwise shows fully-selected fixture
    // group names or a fixture count fallback.
    m_statusSelectionLabel = new QLabel(this);
    m_statusSelectionLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_statusSelectionLabel->hide();
    addFooterChip(sb, m_statusSelectionLabel, QStringLiteral("selection"), true);

    // Pad-grid mode indicator. Shows "Pad: Fixture select" etc. when
    // the matrix is in any mode other than Off; hides otherwise.
    m_statusPadModeLabel = new QLabel(this);
    m_statusPadModeLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_statusPadModeLabel->hide();
    addFooterChip(sb, m_statusPadModeLabel, QStringLiteral("padmode"), true);

    /* The game controller's role while it is Run (0.4 Pad Run): what the
       Run tab's Pad: button says, seen from every tab -- the follow spot's
       chip beside it only says what the sticks do. */
    m_statusPadRoleLabel = new QLabel(this);
    m_statusPadRoleLabel->setObjectName(QStringLiteral("footerPadRole"));
    m_statusPadRoleLabel->setAlignment(Qt::AlignCenter);
    m_statusPadRoleLabel->setProperty("helpTopic", QStringLiteral("show-control.md"));
    m_statusPadRoleLabel->hide();
    m_statusPadRoleLabel->installEventFilter(this);     // a click patches a pad not patched yet
    addFooterChip(sb, m_statusPadRoleLabel, QStringLiteral("pad"), true);

    // The follow spot at work, wherever you are (Show Tree, Run, Operate):
    // shown only while a follow spot is on.
    m_statusFollowLabel = new QLabel(this);
    m_statusFollowLabel->setObjectName(QStringLiteral("footerFollow"));
    m_statusFollowLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_statusFollowLabel->setTextFormat(Qt::PlainText);          // a group's or a target's own name
    m_statusFollowLabel->setProperty("helpTopic", QStringLiteral("stage-targets.md"));
    m_statusFollowLabel->hide();
    addFooterChip(sb, m_statusFollowLabel, QStringLiteral("follow"), true);


    // The one override indicator (Q80): hidden unless something holds the
    // rig over the show; a click lets go of all of it.
    m_statusOverridesChip = new QToolButton(this);
    m_statusOverridesChip->setObjectName("footerOverrides");
    m_statusOverridesChip->setAutoRaise(true);
    FooterChips::setStyle(m_statusOverridesChip, QStringLiteral("QToolButton { color: #a06000; font-weight: bold; padding: 0 6px; border: none; }"));
    m_statusOverridesChip->hide();
    // A plain click lets go of everything, as it always did; while busking
    // over a cue the chip says "Park or Clear" and the click offers both.
    connect(m_statusOverridesChip, &QToolButton::clicked, this, &App::overridesChipClicked);
    addFooterChip(sb, m_statusOverridesChip, QStringLiteral("overrides"), true);
    m_overridesPoll = new QTimer(this);
    m_overridesPoll->setInterval(250);
    connect(m_overridesPoll, &QTimer::timeout, this, [this]() {
        const QStringList now = activeOverrides();
        if (now.isEmpty())
        {
            m_statusOverridesChip->hide();
            if (!m_overridesChipVariants.isEmpty())
            {
                m_overridesChipVariants.clear();
                m_statusFitTimer->start();
            }
            return;
        }
        const QString busk = buskOverCueText();
        const QString verb = busk.isEmpty() ? tr("Clear") : tr("Park or Clear");
        QStringList variants = { tr("Overrides: %1 · %2").arg(now.join(QStringLiteral(", ")), verb) };
        if (!busk.isEmpty())
        {
            variants << tr("%1 · %2").arg(busk, verb);
            variants << tr("Busking · %1").arg(verb);
        }
        if (variants != m_overridesChipVariants)
        {
            m_overridesChipVariants = variants;
            m_statusOverridesChip->setText(variants.first());
            QString tip = tr("Holding the rig over the show: %1. Click to let go of all of it.")
                              .arg(now.join(QStringLiteral(", ")));
            if (!busk.isEmpty())
                tip = tr("Holding the rig over the show: %1. A busk look from Build is lighting what the "
                         "running cue lights; the later start wins. Click to park the cue list or let go "
                         "of the overrides.").arg(now.join(QStringLiteral(", ")));
            m_statusOverridesChip->setToolTip(tip);
            m_statusFitTimer->start();
        }
        m_statusOverridesChip->show();
    });
    m_overridesPoll->start();

    // Connections' Test mode: while it holds channels over the show, say so
    // from every tab; a click turns it off.
    m_statusTestChip = new QToolButton(this);
    m_statusTestChip->setObjectName("footerTestChannels");
    m_statusTestChip->setAutoRaise(true);
    FooterChips::setStyle(m_statusTestChip, QStringLiteral("QToolButton { color: #a06000; font-weight: bold; padding: 0 6px; border: none; }"));
    m_statusTestChip->hide();
    connect(m_statusTestChip, &QToolButton::clicked, this, [this]() {
        if (m_doc != nullptr && m_doc->testChannels() != nullptr)
            m_doc->testChannels()->setOn(false);
    });
    addFooterChip(sb, m_statusTestChip, QStringLiteral("test"), true);
    updateTestChip();

    /* The Simple Desk over everything: how many channels it holds, from
       every tab, and the way to let go of them. */
    m_statusSimpleDeskChip = new QToolButton(this);
    m_statusSimpleDeskChip->setObjectName("footerSimpleDesk");
    m_statusSimpleDeskChip->setAutoRaise(true);
    m_statusSimpleDeskChip->setPopupMode(QToolButton::InstantPopup);
    m_statusSimpleDeskChip->setProperty("helpTopic", QStringLiteral("other-improvements.md#simple-desk-wins"));
    QMenu *deskMenu = new QMenu(m_statusSimpleDeskChip);
    m_statusSimpleDeskChip->setMenu(deskMenu);
    connect(deskMenu, &QMenu::aboutToShow, this, [this, deskMenu]() {
        deskMenu->clear();
        SimpleDesk *desk = SimpleDesk::instance();
        if (desk == nullptr)
            return;
        const QList<uint> held = desk->heldChannels();
        connect(deskMenu->addAction(tr("Let Go of All")), &QAction::triggered, this, []() {
            if (SimpleDesk::instance() != nullptr)
                SimpleDesk::instance()->releaseAll();
        });
        deskMenu->addSeparator();
        const int shown = held.size() > 30 ? 30 : int(held.size());
        for (int i = 0; i < shown; ++i)
        {
            const uint address = held.at(i);
            connect(deskMenu->addAction(tr("Let Go of %1").arg(desk->heldText(address))), &QAction::triggered,
                    this, [address]() {
                if (SimpleDesk::instance() != nullptr)
                    SimpleDesk::instance()->resetChannel(address);
            });
        }
        if (held.size() > shown)
            deskMenu->addAction(tr("and %1 more").arg(held.size() - shown))->setEnabled(false);
    });
    m_statusSimpleDeskChip->hide();
    connect(StateColours::instance(), &StateColours::changed, this, [this]() {
        updateSimpleDeskChip();
        updateHazardFooter();
    });
    addFooterChip(sb, m_statusSimpleDeskChip, QStringLiteral("simpledesk"), true);
    if (m_doc != NULL && m_doc->outputRuleKeeper() != nullptr)
        connect(m_doc->outputRuleKeeper(), &OutputRuleKeeper::deskLevelsChanged, this, [this]() {
            updateSimpleDeskChip();
            // The Blind view shows the cue with the desk over it, as the stage will.
            if (m_blindView)
                pushBlindLevels();
        });
    updateSimpleDeskChip();

    /* This computer's desk (STOP, GM, GO, Back): green, amber or red, red
       with Patch It when this show's patch lacks its device; hidden while
       nothing is learned. A click opens Control ▸ Control Surfaces… on the tab
       of the role it names (GO, STOP or a hazard key). */
    m_statusDeskChip = new DeskChip(m_doc, this);
    connect(m_statusDeskChip, &DeskChip::said, this, [this](const QString &text) {
        statusBar()->showMessage(text, 8000);
    });
    connect(m_statusDeskChip, &DeskChip::setUpRequested, this, [this](bool hazards) {
        ControlSurfacesWindow::open(m_doc, this, hazards ? ControlSurfacesWindow::HazardsTab
                                                         : ControlSurfacesWindow::DeskRolesTab);
    });
    addFooterChip(sb, m_statusDeskChip, QStringLiteral("desk"), true);

    /* ONE chip for every patched surface (Q399): a click opens its
       page in Control ▸ Control Surfaces… (its map, jobs and options). */
    m_statusSurfaceChips = new SurfaceChips(m_doc, this);
    connect(m_statusSurfaceChips, &SurfaceChips::mapRequested, this, [this](quint32 universe) {
        // The board's own page in Control ▸ Control Surfaces… (several boards: the list, the first picked).
        ControlSurfacesWindow::openBoard(m_doc, this, universe);
    });
    // The chip's menu (▾, right-click): its Board Log, a lamp test, its setup.
    connect(m_statusSurfaceChips, &SurfaceChips::boardLogRequested, this, [this](quint32 universe) {
        openBoardLog(universe, false);
    });
    connect(m_statusSurfaceChips, &SurfaceChips::lampTestRequested, this, [this](quint32 universe) {
        InputPatch *ip = m_doc->inputOutputMap()->inputPatch(universe);
        // The PMJ's own lamp test steps through its levels and blinks.
        if (ip != nullptr && ip->profileName() == QLatin1String("PMJ Black 1") && m_pmjOverlay != nullptr)
        {
            PmjLampLogDialog *dlg = new PmjLampLogDialog(m_pmjOverlay, this);
            dlg->setAttribute(Qt::WA_DeleteOnClose);
            dlg->show();
            return;
        }
        openBoardLog(universe, true);
    });
    connect(m_statusSurfaceChips, &SurfaceChips::controlSurfacesRequested, this, [this]() {
        ControlSurfacesWindow::open(m_doc, this);
    });
    addFooterChip(sb, m_statusSurfaceChips, QStringLiteral("surfaces"), true, false);

    /* Edit Live (Q339): in Operate with a paged board, a click turns it on
       (the show's PIN if it has one); while on, red and always shown -- a
       click lists the trims with Store and Drop. After a GO, Store to Cue N
       beside it for 30 s. */
    m_statusEditLive = new EditLiveChip(m_doc, this);
    connect(m_statusEditLive, &EditLiveChip::said, this, [this](const QString &text) {
        if (!text.isEmpty())
            statusBar()->showMessage(text, 8000);
    });
    addFooterChip(sb, m_statusEditLive, QStringLiteral("editlive"), true);

    /* No Design/Operate chip: the Design / Operate buttons at the top right
       say the mode (and a click there switches it). */

    // What lights the stage, always (the "stage chip"): a cue list running (LIVE),
    // Blind (the stage holds what it had while you edit, on the blue footer), the
    // Build look, or nothing. Click: the Run tab while a list runs, else the Show Tree.
    m_statusStage = new QToolButton(this);
    m_statusStage->setObjectName(QStringLiteral("footerStage"));
    m_statusStage->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_statusStage->setAutoRaise(true);
    m_statusStage->setCursor(Qt::PointingHandCursor);
    m_statusStage->setFixedHeight(m_statusStage->fontMetrics().height() + 4);   // the labels' height
    m_statusStage->setProperty("helpTopic", QStringLiteral("show-tree.md"));
    connect(m_statusStage, &QToolButton::clicked, this, [this]() {
        const bool run = m_stage == Stage::Live || m_stage == Stage::BlindView || m_stage == Stage::BlindMuted;
        const ShowTreeController *held = m_doc != NULL ? m_doc->showTree() : nullptr;
        const bool heldPreview = m_stage == Stage::Live && held != nullptr
            && held->previewState() == ShowTreeController::PreviewState::Held;
        showContext(run && !heldPreview ? tr("Run") : tr("Show Tree"));
        // On the rig from the Show Tree: jump to that cue.
        ShowTreeController *st = m_doc != NULL ? m_doc->showTree() : nullptr;
        if ((!run || (m_stage == Stage::Live && st != nullptr
                      && st->previewState() == ShowTreeController::PreviewState::Held))
            && st != nullptr && st->previewedCue() != ShowTree::invalidId()
            && ShowTreeView::instance() != NULL)
            ShowTreeView::instance()->selectNode(st->previewedCue());
    });
    addFooterChip(sb, m_statusStage, QStringLiteral("stage"), true);
    if (ShowTreeController *st = m_doc->showTree())
    {
        // A list starts, stops or steps; the Build look plays or lets go: all signals.
        connect(st, &ShowTreeController::hitArmingChanged, this, &App::updateStageIndicator);
        connect(st, &ShowTreeController::previewChanged, this, &App::updateStageIndicator);
        connect(st, &ShowTreeController::editedCueChanged, this, &App::updateStageIndicator);
        connect(st, &ShowTreeController::currentProductionChanged, this, &App::updateStageIndicator);
        // A cue or hit renamed while it lights the stage: its new name.
        connect(st, &ShowTreeController::changed, this, &App::updateStageIndicator);
    }
    updateStageIndicator();

    // Programmer dirty indicator. Hidden when clean, red bullet + text
    // when dirty. Mirrors the in-frame SaveProgrammer button highlight.
    m_statusProgrammerLabel = new QLabel(this);
    m_statusProgrammerLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);   // its room is its widest text's
    m_statusProgrammerLabel->hide();
    addFooterChip(sb, m_statusProgrammerLabel, QStringLiteral("programmer"), true);

    // Consolidated Unsaved/Autosaved/Saved indicator — was three separate
    // chips (a Saved/Unsaved toggle, plus an always-visible "Autosave:
    // Enabled"/"Last autosave: HH:MM:SS" chip); folded into one, driven by
    // slotDocModified() (unsaved/saved) and the autosave completion point
    // in saveXML() (autosaved). Output-readiness moved out entirely — it
    // now lives in m_statusModeLabel's own slot (far left, see
    // updateOutputReadiness()), not a chip here.
    m_statusDirtyLabel = new QLabel(this);
    m_statusDirtyLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);   // its room is its widest text's
    addFooterChip(sb, m_statusDirtyLabel, QStringLiteral("saved"), true);
    m_statusDirtyLabel->installEventFilter(this);       // a click lists the changes
    slotDocModified(m_doc != NULL ? m_doc->isModified() : false);

    // One line for the whole right side (decided: no frame on any chip; only the
    // coloured states have a fill): same height, same 6 px inner padding, text
    // centred vertically -- a chip slots in here without its own rules.
    {
        const int h = fontMetrics().height() + 4;
        const QList<QWidget *> items = { m_statusSelectionLabel, m_statusPadModeLabel, m_statusOverridesChip, m_statusTestChip,
                                         m_statusSimpleDeskChip,
                                         m_statusDeskChip, m_statusSurfaceChips, m_statusEditLive,
                                         m_statusFollowLabel, m_statusStage,
                                         m_statusProgrammerLabel, m_statusDirtyLabel };
        for (QWidget *w : items)
        {
            if (w == nullptr)
                continue;
            w->setFixedHeight(h);
            if (QLabel *l = qobject_cast<QLabel *>(w))
                l->setContentsMargins(6, 0, 6, 0);
        }
        m_statusEditLive->setChipHeight(h);
    }
    // Unsaved/Saved's width counts the margins just set.
    slotDocModified(m_doc != NULL ? m_doc->isModified() : false);

    if (m_doc != NULL)
    {
        connect(m_doc, SIGNAL(programmerDirtyChanged(bool)),
                this, SLOT(slotProgrammerDirtyChanged(bool)));
        connect(m_doc, SIGNAL(programmerSelectionChanged()),
                this, SLOT(slotProgrammerSelectionChanged()));
        connect(m_doc, &Doc::padModeChanged,
                this, &App::slotPadModeChanged);
        slotProgrammerDirtyChanged(m_doc->isProgrammerDirty());
        slotProgrammerSelectionChanged();
        slotPadModeChanged(m_doc->padMode());
        if (m_doc->programmer() != nullptr)
        {
            connect(m_doc->programmer(), &ProgrammerController::followSpotStatusChanged,
                    this, &App::updateFollowChip);
            // Which controller is the stick: named on the chip.
            connect(m_doc->programmer(), &ProgrammerController::axisBindingChanged,
                    this, &App::updateFollowChip);
            // Where its operator stands: "from SL tower".
            connect(m_doc->programmer(), &ProgrammerController::followSpotOperatorChanged,
                    this, &App::updateFollowChip);
            /* The footer's Pad chip: PadRun's one state (stateChanged()),
               as the Run tab's button and border, and the pad's light. */
            PadRun *run = m_doc->programmer()->padRun();
            connect(run, &PadRun::stateChanged, this, &App::updatePadRoleChip);
            connect(run, &PadRun::noticeChanged, this, &App::updatePadRoleChip);
            connect(run, &PadRun::hitChanged, this, &App::updatePadRoleChip);
            connect(m_doc->programmer(), &ProgrammerController::focusControllerChanged,
                    this, &App::updatePadRoleChip);
            /* A pad patched by hand, or plugged in (a HID rescan) or
               unplugged: the chip follows at once, once for a burst (a
               show loading patches every universe). Build 4910: a
               DualShock 4 patched by hand still showed no chip. */
            m_padChipTimer = new QTimer(this);
            m_padChipTimer->setSingleShot(true);
            m_padChipTimer->setInterval(0);
            connect(m_padChipTimer, &QTimer::timeout, this, &App::updatePadRoleChip);
            InputOutputMap *iom = m_doc->inputOutputMap();
            auto later = [this]() { m_padChipTimer->start(); };
            connect(iom, &InputOutputMap::inputPatchChanged, this, later);
            connect(iom, &InputOutputMap::inputDeviceConnected, this, later);
            connect(iom, &InputOutputMap::inputDeviceDisconnected, this, later);
            connect(iom, &InputOutputMap::pluginConfigurationChanged, this, later);
            connect(iom, &InputOutputMap::offlinePatchesChanged, this, later);
        }
        updateFollowChip();
        updatePadRoleChip();
    }

    // A source registers into ShowStatus, not into this widget directly
    // (see showstatus.h) -- this one connection is what makes that reach
    // the footer at all, for every current AND future source alike.
    connect(ShowStatus::instance(), &ShowStatus::changed,
            this, &App::updateStatusBar);
    /* And whether anything is patched out at all ("No outputs: preview
       only"): a universe gaining or losing its outputs, or coming and going. */
    {
        InputOutputMap *io = m_doc->inputOutputMap();
        auto watchUniverse = [this](Universe *u) {
            if (u != NULL)
                connect(u, &Universe::outputPatchesCountChanged, this, &App::updateStatusBar,
                        Qt::UniqueConnection);
        };
        foreach (Universe *u, io->universes())
            watchUniverse(u);
        connect(io, &InputOutputMap::universeAdded, this, [this, io, watchUniverse](quint32 id) {
            // The one added, by id: not a pass over all of them for each
            // of a loading show's universes (F1).
            watchUniverse(io->universe(id));
            updateStatusBar();
        });
        connect(io, &InputOutputMap::universeRemoved, this, &App::updateStatusBar);
    }

    updateStatusBar();
}

QMenu *App::tabContextMenu(int index)
{
    QMenu *menu = new QMenu(this);
    menu->setObjectName(QStringLiteral("tabContextMenu"));
    QWidget *view = m_tab->widget(index);
    if (view == nullptr)
        return menu;
    QAction *open = menu->addAction(tr("Open in Its Own Window"));
    open->setObjectName(QStringLiteral("tabOpenInWindow"));
    connect(open, &QAction::triggered, this, [this, view]() {
        // After the menu has gone: detaching removes the tab under it.
        QTimer::singleShot(0, this, [this, view]() {
            const int at = m_tab->indexOf(view);
            if (at >= 0)
                slotDetachContext(at);
        });
    });
    return menu;
}

bool App::patchPadFromChip()
{
    if (!m_padChipUnpatched || m_doc == nullptr || m_doc->programmer() == nullptr)
        return false;
    ProgrammerController *pc = m_doc->programmer();
    const QList<ProgrammerController::UnpatchedPad> pads = pc->unpatchedPads();
    quint32 universe = UINT_MAX;
    if (pads.isEmpty() || !pc->patchPad(pads.first(), &universe))
    {
        updatePadRoleChip();
        return false;
    }
    Universe *uni = m_doc->inputOutputMap()->universe(universe);
    statusBar()->showMessage(tr("%1 patched to universe %2%3")
                                 .arg(ProgrammerController::shortPadName(pads.first().name, pads.first().kind))
                                 .arg(universe + 1)
                                 .arg(uni != nullptr && !uni->name().isEmpty()
                                      ? QStringLiteral(" (%1)").arg(uni->name()) : QString()),
                             5000);
    updatePadRoleChip();
    return true;
}

bool App::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_statusPadRoleLabel && m_padChipUnpatched && event->type() == QEvent::MouseButtonRelease
        && static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton)
    {
        patchPadFromChip();
        return true;
    }
    // A footer chip shown or hidden by its owner: its icon follows.
    if (event->type() == QEvent::Show || event->type() == QEvent::Hide
        || event->type() == QEvent::ShowToParent || event->type() == QEvent::HideToParent)
    {
        if (FooterBadge *badge = m_footerBadgeOf.value(watched, nullptr))
        {
            syncFooterBadge(badge);
            if (m_statusFitTimer != nullptr)
                m_statusFitTimer->start();
        }
    }
    if (m_tab != NULL && watched == m_tab && event->type() == QEvent::Resize && m_tabLabelMode == TabAuto)
        fitTabLabels();
    if (m_statusFitTimer != nullptr && watched == statusBar()
        && (event->type() == QEvent::LayoutRequest || event->type() == QEvent::Resize
            || event->type() == QEvent::Show))
    {
        // Wider again: the Pad chip may name the hit buttons (fitStatusBar() takes it back out).
        if (event->type() == QEvent::Resize && m_padChipShort)
        {
            m_padChipShort = false;
            updatePadRoleChip();
        }
        m_statusFitTimer->start();
    }
    /* Right-click an item of the footer: its own actions and Hide. The full
       list is View ▸ Footer's alone, so the bare footer has no menu (the
       owner, 2026-12-25). A chip's own right-click comes up to here. */
    if (watched == statusBar() && event->type() == QEvent::ContextMenu)
    {
        const QContextMenuEvent *ce = static_cast<QContextMenuEvent *>(event);
        footerItemMenu(footerItemAt(ce->pos()), ce->globalPos());
        return true;
    }
    // The right button is that menu's: it never does what a click on the chip does.
    if (event->type() == QEvent::MouseButtonPress
        && static_cast<QMouseEvent *>(event)->button() == Qt::RightButton
        && !watched->property("footerId").toString().isEmpty())
        return true;
    /* The footer's "Unsaved changes": hover says how many, a click lists them. */
    if (watched == m_statusDirtyLabel && m_statusDirtyLabel != NULL && m_doc != NULL && m_doc->isModified())
    {
        if (event->type() == QEvent::ToolTip)
        {
            QString tip = m_doc->changeJournal()->tooltip();
            if (!m_lastAutosaveTime.isEmpty())
                tip += QStringLiteral("\n\n") + tr("Autosaved %1 (a recovery copy).").arg(m_lastAutosaveTime);
            m_statusDirtyLabel->setToolTip(tip);
        }
        else if (event->type() == QEvent::MouseButtonRelease
                 && static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton)
            slotShowUnsavedChanges();
    }
    /* Right-click a tab: Open in Its Own Window. A Shift-click does the same,
       but on a Mac the first click on a window that isn't in front only
       brings it forward -- the Shift-click is lost. */
    if (m_tab != NULL && watched == m_tab->tabBar() && event->type() == QEvent::ContextMenu)
    {
        QContextMenuEvent *ce = static_cast<QContextMenuEvent *>(event);
        const int idx = m_tab->tabBar()->tabAt(ce->pos());
        if (idx >= 0)
        {
            QMenu *menu = tabContextMenu(idx);
            menu->exec(ce->globalPos());
            menu->deleteLater();
            return true;
        }
    }

    if (m_tab != NULL && watched == m_tab->tabBar() && event->type() == QEvent::MouseButtonPress)
    {
        QMouseEvent *me = static_cast<QMouseEvent *>(event);
        if (me->button() == Qt::LeftButton && (me->modifiers() & Qt::ShiftModifier)
            && shiftClickBreaksOut())
        {
            const int idx = m_tab->tabBar()->tabAt(me->pos());
            if (idx >= 0)
            {
                // Not from inside the tab bar's own event: detaching removes the tab.
                QWidget *view = m_tab->widget(idx);
                QTimer::singleShot(0, this, [this, view]() {
                    const int at = m_tab->indexOf(view);
                    if (at >= 0)
                        slotDetachContext(at);
                });
                return true;
            }
        }
    }

    // Click the Load chip → the heaviest running functions (measured while open).
    if (watched == m_statusLoadLabel && event->type() == QEvent::MouseButtonRelease
        && static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton && m_doc != NULL)
    {
        showLoadBreakdown();
        return true;
    }

    // Click the status-bar MTC chip → a menu to BIND the timecode: arm Follow
    // MTC and pick which universe carries the code (or accept any).
    if (watched == m_statusTimecodeLabel && event->type() == QEvent::MouseButtonPress
        && m_doc != NULL)
    {
        TimecodeSource *tc = m_doc->timecodeSource();
        QMenu menu(this);

        // --- Sync health: is the incoming clock steady and at real time? ---
        // Read-only diagnostic measured in TimecodeSource: advance rate vs wall
        // clock, inter-update jitter, and the effective update interval. Lets you
        // validate a MTC feed per configuration before trusting it to drive cues.
        if (tc != NULL && tc->lastUniverse() >= 0)
        {
            const double rate = tc->rateEstimate();
            const double jit  = tc->jitterMs();
            const double ivl  = tc->avgIntervalMs();
            QString verdict;
            switch (tc->health())
            {
                case TimecodeSource::Healthy:  verdict = tr("✓ healthy"); break;
                case TimecodeSource::Usable:   verdict = tr("~ usable"); break;
                case TimecodeSource::Unstable: verdict = tr("⚠ unstable"); break;
                default:                       verdict = tr("held (no fresh code)"); break;
            }

            QAction *sh = menu.addAction(tr("Sync: %1").arg(verdict));
            sh->setEnabled(false);
            if (tc->isRunning())
            {
                QAction *det = menu.addAction(
                    tr("   %1× real-time · jitter %2 ms · ~%3 ms/update")
                        .arg(rate, 0, 'f', 2)
                        .arg(qRound(jit))
                        .arg(qRound(ivl)));
                det->setEnabled(false);
            }
            menu.addSeparator();
        }

        if (m_followMtcAction != NULL)
        {
            menu.addAction(m_followMtcAction);
            menu.addSeparator();
        }

        // Assisted per-show offset calibration: tap in time with the music,
        // average → suggested timecodeOffset. Needs a current show to write to.
        Show *curShow = qobject_cast<Show*>(
            m_doc->function(ShowManager::instance() != NULL
                                ? ShowManager::instance()->currentShowId()
                                : Function::invalidId()));
        QAction *aCal = menu.addAction(tr("Calibrate Offset…"));
        aCal->setEnabled(curShow != NULL);
        if (curShow == NULL)
            aCal->setToolTip(tr("Select a show in the Show Manager first."));
        connect(aCal, &QAction::triggered, this, [this]() { openTimecodeCalibration(); });
        menu.addSeparator();

        QAction *hdr = menu.addAction(tr("Timecode Source Universe"));
        hdr->setEnabled(false);

        QActionGroup *grp = new QActionGroup(&menu);
        const qint32 cur = (tc != NULL) ? tc->sourceUniverse() : -1;

        QAction *anyA = menu.addAction(tr("Any Universe (auto-detect)"));
        anyA->setCheckable(true);
        anyA->setActionGroup(grp);
        anyA->setChecked(cur < 0);
        connect(anyA, &QAction::triggered, this, [this, tc]() {
            if (tc && tc->sourceUniverse() != -1)
            {
                tc->setSourceUniverse(-1);
                m_doc->setModified();      // saved with the show
            }
            slotTimecodeStatusChanged();
        });

        // LTC from the audio input: a source of its own, not a universe
        QAction *ltcA = menu.addAction(tr("Audio Input (LTC)"));
        ltcA->setCheckable(true);
        ltcA->setActionGroup(grp);
        ltcA->setChecked(cur == TimecodeSource::LtcUniverse);
        ltcA->setToolTip(tr("SMPTE timecode played into the audio input chosen in the audio "
                            "settings (its first channel)."));
        connect(ltcA, &QAction::triggered, this, [this, tc]() {
            if (tc && tc->sourceUniverse() != TimecodeSource::LtcUniverse)
            {
                tc->setSourceUniverse(TimecodeSource::LtcUniverse);
                m_doc->setModified();      // saved with the show
            }
            slotTimecodeStatusChanged();
        });

        /* Only universes that could actually deliver a frame. Timecode reaches
           the engine down exactly one path -- QLCIOPlugin::timeCodeChanged --
           and the MIDI plugin is the only implementation that emits it, so a
           universe with no input patch, or one patched to Art-Net/OSC/DMX-USB,
           is guaranteed to stay silent. Listing every universe made the menu
           dozens of rows long with nearly all of them dead, and worse, let you
           bind the source to one that could never carry code: the chip then
           sits on "armed — waiting" forever with nothing to investigate.

           Two exceptions stay listed even when they do not qualify: the
           CURRENT selection, so a binding that lost its MIDI patch is visible
           and clearable rather than invisible, and any universe that has
           actually delivered code, so an unexpected-but-working source is
           never filtered out of its own menu. */
        int midiInputs = 0;
        for (quint32 i = 0; i < m_doc->inputOutputMap()->universesCount(); i++)
        {
            const quint32 uniID = m_doc->inputOutputMap()->getUniverseID(i);
            InputPatch *ip = m_doc->inputOutputMap()->inputPatch(uniID);
            const bool isMidi = (ip != NULL && ip->pluginName() == "MIDI");
            // Art-Net carries ArtTimeCode, which follows the same path as MTC
            const bool isArtNet = (ip != NULL && ip->pluginName() == "ArtNet");
            const bool selected = (qint32(uniID) == cur);
            const bool sawCode = (tc != NULL && tc->lastUniverse() == qint32(uniID));

            if (isMidi || isArtNet)
                midiInputs++;
            else if (selected == false && sawCode == false)
                continue;

            QString nm = m_doc->inputOutputMap()->getUniverseNameByIndex(i);
            if (nm.isEmpty())
                nm = tr("Universe %1").arg(i + 1);
            if (isMidi)
                nm += QString("  —  %1").arg(ip->inputName());
            else if (isArtNet)
                nm += tr("  —  Art-Net TimeCode (%1)").arg(ip->inputName());
            else if (ip != NULL && ip->pluginName().isEmpty() == false)
                nm += tr("  —  %1 input: cannot carry MTC").arg(ip->pluginName());
            else
                nm += tr("  —  no MIDI input");
            QAction *a = menu.addAction(nm);
            a->setCheckable(true);
            a->setActionGroup(grp);
            a->setChecked(qint32(uniID) == cur);
            connect(a, &QAction::triggered, this, [this, tc, uniID]() {
                if (tc && tc->sourceUniverse() != qint32(uniID))
                {
                    tc->setSourceUniverse(qint32(uniID));
                    m_doc->setModified();  // saved with the show
                }
                slotTimecodeStatusChanged();   // reflect the selection immediately
            });
        }

        menu.addSeparator();
        if (midiInputs == 0)
        {
            QAction *warn = menu.addAction(tr("⚠ No MIDI or Art-Net input patched — no timecode can arrive"));
            warn->setEnabled(false);
        }
        else if (tc != NULL && tc->lastUniverse() >= 0)
        {
            QAction *hint = menu.addAction(tr("(last code seen on universe %1)")
                                               .arg(tc->lastUniverse() + 1));
            hint->setEnabled(false);
        }
        else
        {
            QAction *hint = menu.addAction(tr("(waiting for the source to roll…)"));
            hint->setEnabled(false);
        }
        menu.addAction(tr("Patch a MIDI Input (Connections)…"), this, [this]() {
            if (InputOutputManager::instance() != NULL && m_tab != NULL)
                m_tab->setCurrentWidget(InputOutputManager::instance());
        });

        QMouseEvent *me = static_cast<QMouseEvent *>(event);
        menu.exec(m_statusTimecodeLabel->mapToGlobal(me->pos()));
        return true;
    }

    // Click the status-bar Power chip → the circuits editor (the readout
    // moved here from the Programming canvas; this is its "Circuits…" button).
    if (watched == m_statusPowerLabel && event->type() == QEvent::MouseButtonPress)
    {
        if (ProgrammingManager *pm = findChild<ProgrammingManager *>())
            pm->openCircuitsDialog();
        return true;
    }

    // Click the footer Design/Operate chip → same action the toolbar
    // toggle button triggers (trigger(), not a direct slot call, so it
    // still respects the action's own enabled state).
    if (watched == m_statusTeachingLabel && event->type() == QEvent::MouseButtonPress)
    {
        showTeachingMenu();
        return true;
    }

    if (watched == m_statusLevelLabel && m_statusLevelLabel != nullptr
        && event->type() == QEvent::MouseButtonPress)
    {
        showLevelMenu();
        return true;
    }

    if (watched == m_statusReviewLabel && event->type() == QEvent::MouseButtonPress)
    {
        if (static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton)
            ShowReviewPanel::openShared();
        return true;
    }

    if (watched == m_statusHazardLabel && event->type() == QEvent::MouseButtonPress)
    {
        // Who spots what: the show's Hazards tab (H1, board Q406 A).
        if (static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton)
            openShowSettings(ShowSettingsDialog::Hazards);
        return true;
    }

    if (watched == m_statusShowOnlyLabel && event->type() == QEvent::MouseButtonPress)
    {
        if (m_doc != NULL && m_doc->outputRuleKeeper() != nullptr)
            OutputRulesDialog::edit(this, m_doc, QList<quint32>(),
                                    m_doc->outputRuleKeeper()->showOnlyFixtures());
        return true;
    }

    if (watched == m_statusRigNetLabel && event->type() == QEvent::MouseButtonPress)
    {
        if (m_doc != NULL && m_doc->inputOutputMap()->teachingHold())
            openSettings(QStringLiteral("teaching"));
        else
            showRigNetworkSettings();
        return true;
    }

    // Click "Not ready" → the full detail behind it (see updateStatusBar()'s
    // three densities). A no-op when nothing is registered / it currently
    // reads "Ready" — showStatusDetails() itself checks and returns.
    if (watched == m_statusModeLabel && event->type() == QEvent::MouseButtonPress)
    {
        // "No outputs: preview only" with nothing else listed: the fix is
        // giving a universe an output.
        if (m_statusModeLabel->property("previewOnly").toBool()
            && ShowStatus::instance()->allEntries().isEmpty())
            showContextKeepingPreview(tr("Connections"));
        else
            showStatusDetails();
        return true;
    }
    return QMainWindow::eventFilter(watched, event);
}

void App::openTimecodeCalibration()
{
    Show *curShow = qobject_cast<Show*>(
        m_doc->function(ShowManager::instance() != NULL
                            ? ShowManager::instance()->currentShowId()
                            : Function::invalidId()));
    TimecodeCalibrationDialog *d = new TimecodeCalibrationDialog(m_doc, curShow, this);
    d->setAttribute(Qt::WA_DeleteOnClose);
    d->show();
    d->raise();
}

void App::captureScenarioIfRequested()
{
    // Automated UI-eyeballing hook. When QLC_SHOT_DIR is set, defer past startup
    // so layout settles, then run ONE scripted scenario that navigates to a
    // state and dumps offscreen PNG grabs (QWidget::grab() renders even under
    // QT_QPA_PLATFORM=offscreen), then quits. No-op when the env is unset, so it
    // never touches a normal interactive run.
    const QByteArray dirEnv = qgetenv("QLC_SHOT_DIR");
    if (dirEnv.isEmpty())
        return;

    QTimer::singleShot(700, this, [this, dirEnv]() {
        const QString outDir = QString::fromLocal8Bit(dirEnv);
        QDir().mkpath(outDir);

        // Grabs can come out tiny if the window never got a real size offscreen.
        if (width() < 400 || height() < 300)
            resize(1280, 860);

        auto save = [&](QWidget *w, const QString &name) {
            if (w == NULL)
                return;
            const QString path = outDir + "/" + name + ".png";
            w->grab().save(path);
            fprintf(stderr, "[SHOT] %s\n", path.toLocal8Bit().constData());
        };

        // Optionally switch to a named tab (substring, case-insensitive).
        const QString tabWant = QString::fromLocal8Bit(qgetenv("QLC_SHOT_TAB"));
        if (tabWant.isEmpty() == false && m_tab != NULL)
        {
            for (int i = 0; i < m_tab->count(); i++)
                if (m_tab->tabText(i).contains(tabWant, Qt::CaseInsensitive))
                {
                    m_tab->setCurrentIndex(i);
                    break;
                }
        }

        // In the Programming tab, select a function so its subtree nests +
        // expands. QLC_SHOT_FUNC = name substring; default = first Show.
        if (ProgrammingManager *pm = findChild<ProgrammingManager *>())
        {
            const QString funcWant = QString::fromLocal8Bit(qgetenv("QLC_SHOT_FUNC"));
            Function *pick = NULL;
            foreach (Function *f, m_doc->functions())
            {
                if (f == NULL)
                    continue;
                if (funcWant.isEmpty() == false)
                {
                    if (f->name().contains(funcWant, Qt::CaseInsensitive))
                    {
                        pick = f;
                        break;
                    }
                }
                else if (f->type() == Function::ShowType && pick == NULL)
                {
                    pick = f;
                }
            }
            // Optional: force a configured show length so the end handle renders
            // as a distinct (red) line for screenshot verification.
            const QByteArray lenEnv = qgetenv("QLC_SHOT_SHOWLEN");
            if (lenEnv.isEmpty() == false && pick != NULL
                    && pick->type() == Function::ShowType)
                qobject_cast<Show *>(pick)->setConfiguredDuration(lenEnv.toUInt());

            if (pick != NULL)
                pm->showFunction(pick->id());
            // Expand the nav trees so nested subtrees (Show→tracks→functions)
            // are visible in the grab.
            foreach (QTreeWidget *tw, pm->findChildren<QTreeWidget *>())
                tw->expandAll();
        }

        qApp->processEvents();
        save(this, "main");

        // Focused grab of just the embedded timeline view, if present (scrolled
        // home so content + end handle are on-screen).
        if (ProgrammingManager *pm = findChild<ProgrammingManager *>())
            if (QGraphicsView *tv = pm->findChild<QGraphicsView *>())
            {
                tv->horizontalScrollBar()->setValue(0);
                tv->verticalScrollBar()->setValue(0);
                qApp->processEvents();
                save(tv, "timeline");
            }

        // Optionally open + grab the 2D monitor window (QLC_SHOT_MONITOR=1).
        if (qgetenv("QLC_SHOT_MONITOR") == QByteArray("1"))
        {
            Monitor::createAndShow(this, m_doc);
            qApp->processEvents();
            if (Monitor *mon = Monitor::instance())
            {
                mon->resize(1150, 780);
                const QByteArray pov = qgetenv("QLC_SHOT_MONITOR_POV");
                if (!pov.isEmpty())
                    if (MonitorGraphicsView *gv = mon->findChild<MonitorGraphicsView *>())
                    {
                        if (pov == "front") gv->setViewPOV(MonitorGraphicsView::PovFront);
                        else if (pov == "side") gv->setViewPOV(MonitorGraphicsView::PovSide);
                    }
                qApp->processEvents();
                save(mon, "monitor");
            }
        }

        // Optionally pop + grab the Fixture Studio group editor (its 3-plane
        // canvas), one PNG per plane. QLC_SHOT_STUDIO = a group id number, or a
        // name substring, or "1"/empty to pick the first studio (hasFrame) group.
        const QByteArray studioEnv = qgetenv("QLC_SHOT_STUDIO");
        if (studioEnv.isEmpty() == false && m_doc != NULL)
        {
            MonitorProperties *mp = m_doc->monitorProperties();
            quint32 gid = 0;
            bool byNum = false;
            const quint32 asNum = QString::fromLatin1(studioEnv).toUInt(&byNum);
            foreach (const MonitorProperties::MonitorGroup &g, mp->groups())
            {
                if (g.hasFrame == false)
                    continue;
                if (byNum && asNum > 1)          // explicit id
                {
                    if (g.id == asNum) { gid = g.id; break; }
                }
                else if (studioEnv != QByteArray("1") && studioEnv.isEmpty() == false
                         && byNum == false)      // name substring
                {
                    if (g.name.contains(QString::fromLocal8Bit(studioEnv),
                                        Qt::CaseInsensitive)) { gid = g.id; break; }
                }
                if (gid == 0)                    // first studio group as fallback
                    gid = g.id;
            }
            if (gid != 0)
            {
                StudioGroupEditor *dlg = new StudioGroupEditor(m_doc, gid, this);
                dlg->resize(900, 640);
                dlg->show();
                qApp->processEvents();
                // Grab each plane: drive the plane view directly so we don't
                // depend on which combo is first in the child list.
                static const char *planeName[3] = { "top", "front", "side" };
                if (StudioPlaneView *pv = dlg->findChild<StudioPlaneView *>())
                {
                    for (int pl = 0; pl < 3; ++pl)
                    {
                        pv->setPlane(StudioPlaneView::Plane(pl));
                        qApp->processEvents();
                        save(dlg, QString("studio_%1").arg(planeName[pl]));
                    }
                }
                else
                {
                    save(dlg, "studio_top");
                }
            }
        }

        // Optionally grab the structure Studio canvas (stand/tower/truss).
        // QLC_SHOT_STRUCTURE = "kind:id" (kind 0=Stand,1=Tower,2=Truss), one PNG
        // per plane.
        const QByteArray structEnv = qgetenv("QLC_SHOT_STRUCTURE");
        if (structEnv.isEmpty() == false && m_doc != NULL)
        {
            const QList<QByteArray> parts = structEnv.split(':');
            const int kind = parts.value(0).toInt();
            const quint32 sid = parts.value(1).toUInt();
            StructureStudioView *sv = new StructureStudioView(
                m_doc, StructureStudioView::Kind(kind), sid, this);
            sv->resize(720, 560);
            sv->show();
            qApp->processEvents();
            static const char *pn[3] = { "top", "front", "side" };
            for (int pl = 0; pl < 3; ++pl)
            {
                sv->setPlane(StructureStudioView::Plane(pl));
                qApp->processEvents();
                save(sv, QString("structure_%1").arg(pn[pl]));
            }
        }

        // Optionally seed a component + grab the Studio Components browser. Saves
        // the first studio group to the library, grabs the browser, then removes
        // the seeded file so the real library is left untouched.
        if (qgetenv("QLC_SHOT_COMPONENTS") == QByteArray("1") && m_doc != NULL)
        {
            MonitorProperties *mp = m_doc->monitorProperties();
            quint32 gid = 0;
            foreach (const MonitorProperties::MonitorGroup &g, mp->groups())
                if (g.hasFrame) { gid = g.id; break; }
            QString seeded;
            if (gid != 0)
                seeded = StudioTemplate::saveToLibrary(m_doc, gid,
                             QStringLiteral("Preview Component"), NULL);
            StudioComponentBrowser *br = new StudioComponentBrowser(
                m_doc, QList<quint32>(), this);
            br->resize(640, 440);
            br->show();
            qApp->processEvents();
            save(br, "components");
            if (!seeded.isEmpty())
                StudioTemplate::removeFile(seeded);
        }

        // Optionally pop + grab the timecode calibration dialog.
        if (qgetenv("QLC_SHOT_CALIBRATE") == QByteArray("1"))
        {
            openTimecodeCalibration();
            qApp->processEvents();
            foreach (QWidget *w, qApp->topLevelWidgets())
                if (TimecodeCalibrationDialog *d =
                        qobject_cast<TimecodeCalibrationDialog *>(w))
                    save(d, "calibrate");
        }

        if (qgetenv("QLC_SHOT_STAY") != QByteArray("1"))
            qApp->quit();
    });
}

void App::slotUpdateStandby()
{
    if (m_statusStandby == NULL || m_doc == NULL)
        return;
    /* The double-GO guard held a GO (ShowControl::run(), rule 2): for its
       few seconds the chip says so, in the Run tab's, the phone's and the
       pad's words -- in every view, Classic too: it is about the stage. */
    const QString held = m_doc->showControl()->heldNotice();
    const bool wasHeld = m_statusStandby->property("goHeld").toBool();
    if (!held.isEmpty())
    {
        if (!wasHeld)
        {
            m_statusStandby->setProperty("goHeld", true);
            FooterChips::setStyle(m_statusStandby, QStringLiteral("QToolButton { color: black; background: #d08a1c; "
                                                                  "font-weight: bold; padding: 0 6px; border: none; }"));
        }
        const QString shown = QFontMetrics(m_statusStandby->font()).elidedText(held, Qt::ElideRight,
                                                                               qBound(150, width() / 3, 520));
        if (m_statusStandby->text() != shown)
            m_statusStandby->setText(shown);
        m_statusStandby->show();
        if (!wasHeld && m_statusFitTimer != nullptr)
            m_statusFitTimer->start();          // its place moves up (statusChipsByPriority())
        return;
    }
    if (wasHeld)
    {
        m_statusStandby->setProperty("goHeld", false);
        FooterChips::setStyle(m_statusStandby, QLatin1String(kPlainButtonSheet));
        if (m_statusFitTimer != nullptr)
            m_statusFitTimer->start();
    }
    if (m_classicChrome)   // Classic QLC+'s footer has no Next (Q78)
    {
        m_statusStandby->hide();
        return;
    }
    // A focus-call cue armed: the footer says what it waits for.
    if (const FocusCallCue *fcc = m_doc->programmer() != NULL ? m_doc->programmer()->focusCallCue() : NULL)
        if (fcc->state() != FocusCallCue::Idle || fcc->isDone())
        {
            // The pad's Run role (PadRun rule 6): armed, LT + Menu starts and ends it.
            const ProgrammerController *pc = m_doc->programmer();
            const bool runRole = pc->padRun()->isEnabled();
            QString text;
            const PadRun::FocusStart start = pc->padRun()->focusStart();
            const QString nothing = fcc->isArmed() ? fcc->nothingToFocus() : QString();
            if (!nothing.isEmpty())
                text = tr("Venue focus: %1. GO for the next cue").arg(nothing);
            else if (fcc->isArmed() && !fcc->refusal().isEmpty())
                text = tr("Venue focus didn't begin (why: the Run tab)");
            else if (fcc->isArmed() && runRole && start == PadRun::NoArm)
                text = pc->padText(tr("Venue focus: waiting for the controller ({LT} + {Menu})"));
            else if (fcc->isArmed() && runRole && start == PadRun::NoFocusPad)
                text = tr("Venue focus: no controller does focus (start it on the Run tab)");
            else if (fcc->isArmed())
                text = runRole ? pc->padText(tr("Venue focus: waiting for the controller ({LT} + {Menu}, armed)"))
                       : PadNames::isPlayStation(pc->padFamily())
                         ? pc->padText(tr("Venue focus: waiting for the controller ({Menu})"))
                         : tr("Venue focus: waiting for the controller (Start)");
            else if (fcc->state() == FocusCallCue::NamingVenue)
                text = tr("Venue focus: name the venue on the laptop");
            else if (fcc->state() == FocusCallCue::Running)
                text = runRole ? pc->padText(tr("Venue focus running ({LT} + {Menu} ends it)"))
                               : pc->padText(tr("Venue focus running ({Menu} ends it)"));
            else
                text = runRole ? pc->padText(tr("Venue focus done: {LT} + {A} for the next cue"))
                               : tr("Venue focus done: GO for the next cue");
            m_statusStandby->setText(text);
            m_statusStandby->show();
            return;
        }
    ShowControl *sc = m_doc->showControl();
    Chaser *list = sc->cueList(QString());
    if (list == NULL)
    {
        m_statusStandby->hide();
        return;
    }
    QString text = standbyNextText(sc, list);
    // The cue playing has sub-cues on Sub GO: what Sub GO plays first
    // ("Sub: 4.S2 · Next: 5"), or that there are none left in it.
    const QString sub = standbySubCueText(list);
    if (!sub.isEmpty())
        text = sub + QStringLiteral(" \u00b7 ") + text;
    // The Show Tree's current production (P5): whose GO this is.
    if (const ShowTree::Production *prod = m_doc->showTree()->production(m_doc->currentProduction()))
        text = prod->name + QStringLiteral(" \u25b8 ") + text;
    /* A long cue name must not push the chips after it (the rig-network
       warning among them) out of the footer: it shortens to a share of the
       window like the stage chip, and the tooltip keeps all of it (UX-74). */
    if (m_statusStandby->property("baseTip").isNull())
        m_statusStandby->setProperty("baseTip", m_statusStandby->toolTip());
    QFont chipFont = m_statusStandby->font();
    const int room = qBound(150, width() / 4, 480);
    const QString shown = QFontMetrics(chipFont).elidedText(text, Qt::ElideRight, room - 16);
    if (m_statusStandby->text() != shown)
        m_statusStandby->setText(shown);
    const QString base = m_statusStandby->property("baseTip").toString();
    QString tip = shown == text ? base : text + QStringLiteral("\n\n") + base;
    /* Design, and the rig pictures show another cue (the one selected in
       the Show Tree): grey, and why (the owner's ask, 2026-12-23). Never in Operate.
       A mid grey, which FooterChips brings to 4.5:1 on the footer it is on:
       the Muted role is too near the plain words on a dark theme. */
    const QString other = OnView::whyNextIsNot(m_doc);
    if (!other.isEmpty())
        tip = other + QStringLiteral("\n\n") + tip;
    FooterChips::setStyle(m_statusStandby, other.isEmpty()
        ? QString::fromLatin1(kPlainButtonSheet)
        : QStringLiteral("QToolButton { color: %1; padding: 0 4px; border: none; }")
              .arg(QColor(Qt::darkGray).name()));
    if (m_statusStandby->toolTip() != tip)
        m_statusStandby->setToolTip(tip);
    m_statusStandby->show();
}

QString App::standbyNextText(const ShowControl *sc, const Chaser *list)
{
    if (sc == NULL || list == NULL)
        return QString();
    const int next = sc->standbyStep(list);
    if (next < 0)
        return tr("Next: (end of %1)").arg(list->name());

    const int sub = sc->standbySubCue(list);
    QString text = tr("Next: %1").arg(ShowControl::cueName(list, next, sub));
    const QString name = ShowControl::cueTitle(list, next, sub);
    if (!name.isEmpty())
        text += QStringLiteral(" \u2014 ") + name;
    return text;
}

QKeySequence App::cueSubGoShortcut()
{
    return QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Return);
}

QKeySequence App::cueSubBackShortcut()
{
    return QKeySequence(Qt::CTRL | Qt::ALT | Qt::SHIFT | Qt::Key_Return);
}

QString App::standbySubCueText(const Chaser *list)
{
    if (list == NULL || !list->isRunning())
        return QString();
    const int step = list->currentStepIndex();
    if (!list->isSubGoStep(step) || (list->currentSubCueIndex() < 0 && !list->isOnCueOwnLook()))
        return QString();
    const int sub = list->nextSubCueIndex();
    if (sub < 0)
        return tr("Sub: (end of %1)").arg(list->stepCue(step));
    return tr("Sub: %1").arg(list->subCue(step, sub));
}

void App::slotTimecodeStatusChanged()
{
    if (m_statusTimecodeLabel == NULL || m_doc == NULL)
        return;

    TimecodeSource *tc = m_doc->timecodeSource();

    /* Only once a source is picked or code has been heard (Q98): with none,
       "MTC: no source" was a chip about nothing. A source is picked in
       Connections ▸ Devices ▸ MIDI timecode. Never in Classic QLC+. */
    const bool wanted = !m_classicChrome && (tc->sourceUniverse() >= 0 || tc->lastUniverse() >= 0);
    if (m_statusTimecodeLabel->isHidden() == wanted)
        m_statusTimecodeLabel->setVisible(wanted);
    if (!wanted)
    {
        if (m_tcDisplayTimer != nullptr)
            m_tcDisplayTimer->stop();
        return;
    }

    const char *green = "QLabel { color:#ffffff; background:#2e7d32; padding:1px 6px; border-radius:3px; }";
    const char *amber = "QLabel { color:#000000; background:#f5a623; padding:1px 6px; border-radius:3px; }";
    const char *grey  = "QLabel { color:#dddddd; background:#555555; padding:1px 6px; border-radius:3px; }";

    // Apply a stylesheet only when it actually changes — re-parsing CSS on every
    // MTC packet is needless GUI-thread work on the timecode path.
    auto applyStyle = [this](const char *s) {
        if (m_tcLastStyle != QLatin1String(s))
        {
            m_tcLastStyle = QLatin1String(s);
            m_statusTimecodeLabel->setStyleSheet(s);
        }
    };

    if (tc->lastUniverse() < 0)
    {
        if (m_tcDisplayTimer != nullptr) m_tcDisplayTimer->stop();
        // A specific source SELECTED but no timecode received yet → show it as
        // armed/waiting (amber), not a bare grey "no source".
        if (tc->sourceUniverse() >= 0 && m_doc != NULL)
        {
            QString uname;
            if (tc->sourceUniverse() == TimecodeSource::LtcUniverse)
            {
                m_statusTimecodeLabel->setText(tr("LTC ◌ audio input — waiting"));
                applyStyle(amber);
                return;
            }
            InputOutputMap *iom = m_doc->inputOutputMap();
            for (quint32 i = 0; i < iom->universesCount(); i++)
                if (qint32(iom->getUniverseID(i)) == tc->sourceUniverse())
                {
                    uname = iom->getUniverseNameByIndex(i);
                    if (uname.isEmpty()) uname = tr("Universe %1").arg(i + 1);
                    break;
                }
            m_statusTimecodeLabel->setText(uname.isEmpty()
                ? tr("MTC ◌ armed — waiting")
                : tr("MTC ◌ %1 — waiting").arg(uname));
            applyStyle(amber);
        }
        else
        {
            m_statusTimecodeLabel->setText(tr("MTC: no source"));
            applyStyle(grey);
        }
        return;
    }

    // While rolling, glide the readout from the last anchor at ~real time,
    // capped so it can't run away (matches the show cursor's extrapolation).
    const bool running = tc->isRunning();
    if (m_tcDisplayTimer != nullptr)
    {
        if (running && !m_tcDisplayTimer->isActive())   m_tcDisplayTimer->start();
        else if (!running && m_tcDisplayTimer->isActive()) m_tcDisplayTimer->stop();
    }
    qint64 dt = m_tcWall.elapsed() - m_tcAnchorWallMs;
    if (dt < 0) dt = 0;
    if (dt > 400) dt = 400;   // SHOW_TC_EXTRAP_CAP_MS
    quint32 ms = running ? (m_tcAnchorMs + quint32(dt)) : m_tcAnchorMs;
    int fps = tc->fps() > 0 ? tc->fps() : 30;
    uint totalSec = ms / 1000;
    int hh = totalSec / 3600;
    int mm = (totalSec % 3600) / 60;
    int ss = totalSec % 60;
    int ff = int((ms % 1000) * fps / 1000);
    QString code = QString("%1:%2:%3:%4")
            .arg(hh, 2, 10, QChar('0')).arg(mm, 2, 10, QChar('0'))
            .arg(ss, 2, 10, QChar('0')).arg(ff, 2, 10, QChar('0'));

    // Append the run-of-show context: the current section (marker) under the
    // playhead and, if that section links a manual cue list, its next GO — so
    // the always-visible footer tells the operator where they are in the set
    // and what to fire, from any tab.
    QString ctx;
    if (ShowManager::instance() != NULL)
    {
        Show *show = qobject_cast<Show*>(
            m_doc->function(ShowManager::instance()->currentShowId()));
        if (show != NULL && show->isRunning())
        {
            const quint32 off = show->timecodeOffset();
            const quint32 posMs = (ms > off) ? ms - off : 0;
            // Past the show's end: the cursor parks at the end and the rig holds;
            // surface the overage so "complete" reads clearly, not a frozen clock.
            const quint32 endMs = show->totalDuration();
            if (endMs > 0 && posMs > endMs)
                ctx = tr("  ·  ✓ complete +%1s past end").arg((posMs - endMs) / 1000);
            QMapIterator<quint32, ShowMarker> it(show->markers());
            while (ctx.isEmpty() && it.hasNext())
            {
                it.next();
                if (posMs >= it.key() && posMs < it.value().end)
                {
                    // Prefix the section with a glyph so it reads as show
                    // content (where we are in the set), not as text arriving
                    // from the MTC stream itself.
                    ctx = QString("  ·  ▸ %1").arg(it.value().label);
                    Chaser *mc = qobject_cast<Chaser*>(
                        m_doc->function(it.value().cueListId));
                    if (mc != NULL)
                        ctx += mc->isRunning() ? tr("  ·  ▶ manual armed: %1").arg(mc->name())
                                               : tr("  ·  manual: %1").arg(mc->name());
                    break;
                }
            }
        }
    }

    const QString tag = tc->lastUniverse() == TimecodeSource::LtcUniverse ? QStringLiteral("LTC")
                                                                          : QStringLiteral("MTC");
    if (running)
    {
        m_statusTimecodeLabel->setText(QString("%1 ● %2 @%3fps%4").arg(tag, code).arg(fps).arg(ctx));
        applyStyle(green);
    }
    else
    {
        m_statusTimecodeLabel->setText(QString("%1 ❚❚ %2 (holding)%3").arg(tag, code, ctx));
        applyStyle(amber);
    }
}

void App::showLoadBreakdown()
{
    if (m_doc == NULL || m_statusLoadLabel == NULL)
        return;
    // One popup, one owner of the probe. A click on the chip that closed the
    // popup (its press, outside it) is not a click to open it again.
    if (m_loadBreakdown != nullptr && m_loadBreakdown->isVisible())
        return;
    if (m_loadClosedAt.isValid() && m_loadClosedAt.elapsed() < 250)
        return;
    LoadBreakdown *pop = new LoadBreakdown(m_doc, this);
    pop->setAttribute(Qt::WA_DeleteOnClose);
    connect(pop, &LoadBreakdown::closed, this, [this]() { m_loadClosedAt.start(); });
    connect(pop, &LoadBreakdown::jumpTo, this, [](quint32 id) { ProgrammingManager::openFunction(id); });
    pop->show();
    pop->adjustSize();
    // Above the chip, and kept there as its list grows (setAnchor()).
    pop->setAnchor(m_statusLoadLabel);
    m_loadBreakdown = pop;
}

void App::slotUpdateHealthFooter()
{
    if (m_statusLoadLabel != NULL && footerChipWanted(FooterLoad) && m_doc != NULL && m_doc->masterTimer() != NULL)
    {
        // Peak tick over the poll window — far more informative than the last
        // tick, which is tiny/noisy on a light show.
        //
        // Load is the CPU the tick actually burned, NOT its wall duration. The
        // wall figure includes any time the timer thread was descheduled
        // mid-tick, so on a contended machine it reported "896% load" while the
        // engine was idle — telling the operator to simplify the show when the
        // real problem was the OS not scheduling the console. The gap between
        // the two is exactly that scheduling jitter, so it is worth showing on
        // its own rather than hiding inside the load number.
        MasterTimer *mt = m_doc->masterTimer();
        double wallMs = mt->tickComputePeakMs();
        double cpuMs = mt->tickCpuPeakMs();
        double budget = double(MasterTimer::tick());
        // Platforms with no per-thread CPU clock report 0; fall back to wall.
        const bool haveCpu = cpuMs > 0.0;
        double loadMs = haveCpu ? cpuMs : wallMs;
        int pct = budget > 0 ? int((loadMs / budget) * 100.0) : 0;
        // A tick that took far longer in wall time than it spent on CPU was
        // stalled by the scheduler, not by us.
        double stallMs = haveCpu ? (wallMs - cpuMs) : 0.0;
        /* Hysteresis: a busy machine sits on the 60 % line, and a chip that
           flips amber/green and grows a "stall" word every 500 ms is a flash
           (UX-74). Enter amber at 60 %, leave below 50 %; red at 100 %, leave
           below 90 %; a stall is shown for 2 s after the last one. */
        if (stallMs >= 2.0)
        {
            m_loadStallMs = stallMs;
            m_loadStallUntil.start();
        }
        const bool stalled = m_loadStallUntil.isValid() && m_loadStallUntil.elapsed() < 2000;
        if (pct >= 100 || (m_loadLevel == 2 && pct >= 90))
            m_loadLevel = 2;
        else if (pct >= 60 || (m_loadLevel >= 1 && pct >= 50))
            m_loadLevel = 1;
        else
            m_loadLevel = 0;
        QString loadText = tr("Load: %1 / %2 ms (%3%)").arg(loadMs, 0, 'f', 2).arg(int(budget)).arg(pct);
        if (stalled)
            loadText += tr("  stall %1 ms").arg(m_loadStallMs, 0, 'f', 0);
        setChipText(m_statusLoadLabel, loadText);
        m_statusLoadLabel->setToolTip(
            tr("Engine load: %1 ms of CPU per tick against a %2 ms budget.\n"
               "Worst tick wall time: %3 ms.\n"
               "A large gap between the two means the OS is not scheduling the\n"
               "timer thread promptly (jitter), not that the engine is busy.")
                .arg(loadMs, 0, 'f', 2).arg(int(budget)).arg(wallMs, 0, 'f', 2));
        const char *green = "QLabel { color:#ffffff; background:#2e7d32; padding:1px 6px; border-radius:3px; }";
        const char *amber = "QLabel { color:#000000; background:#f5a623; padding:1px 6px; border-radius:3px; }";
        const char *red   = "QLabel { color:#ffffff; background:#c62828; padding:1px 6px; border-radius:3px; }";
        // Only on a change: setStyleSheet() re-polishes the label (and can
        // re-lay the status bar) even when handed the same sheet, and this
        // runs twice a second for as long as the app is open.
        FooterChips::setStyle(m_statusLoadLabel, QString::fromLatin1(m_loadLevel == 2 ? red
                                                  : ((m_loadLevel == 1 || stalled) ? amber : green)));
    }

    // Safety refresh for the timecode chip between watchdog transitions.
    slotTimecodeStatusChanged();
}

void App::slotControlTimelineSuspend(bool checked)
{
    if (ShowManager::instance() != NULL)
        ShowManager::instance()->setTimelineSuspended(checked);
    // The ShowManager emits timelineControlChanged(), which refreshes the chip
    // and button; call directly too in case nothing was running (no-op there).
    slotTimelineControlChanged();
}

void App::slotTimelineControlChanged()
{
    ShowManager *sm = ShowManager::instance();
    const bool active = sm != NULL && sm->timelineControlActive();
    const bool suspended = sm != NULL && sm->timelineSuspended();
    // "Running" here means a show is running in Operate (driving or suspended) —
    // the state in which the exit/resume control is meaningful.
    const bool running = active || suspended;

    if (m_statusTimelineLabel != NULL)
    {
        const char *green = "QLabel { color:#ffffff; background:#1565c0; padding:1px 6px; border-radius:3px; font-weight:bold; }";
        const char *amber = "QLabel { color:#000000; background:#f5a623; padding:1px 6px; border-radius:3px; font-weight:bold; }";
        if (active)
        {
            setChipText(m_statusTimelineLabel, tr("● UNDER TIMELINE CONTROL"));
            FooterChips::setStyle(m_statusTimelineLabel, green);
            m_statusTimelineLabel->show();
        }
        else if (suspended)
        {
            setChipText(m_statusTimelineLabel, tr("❚❚ TIMELINE SUSPENDED — VC control"));
            FooterChips::setStyle(m_statusTimelineLabel, amber);
            m_statusTimelineLabel->show();
        }
        else
        {
            m_statusTimelineLabel->hide();
        }
    }

    if (m_timelineSuspendAction != NULL)
    {
        m_timelineSuspendAction->setEnabled(running);
        m_timelineSuspendAction->blockSignals(true);
        m_timelineSuspendAction->setChecked(suspended);
        m_timelineSuspendAction->blockSignals(false);
        m_timelineSuspendAction->setText(suspended ? tr("Resume &Timeline Control")
                                                    : tr("Exit &Timeline Control"));
    }
}

void App::slotFollowTimecodeToggled(bool checked)
{
    if (ShowManager::instance() != NULL)
        ShowManager::instance()->setFollowTimecode(checked);
}

void App::slotFollowTimecodeChanged(bool enabled)
{
    if (m_followMtcAction != NULL && m_followMtcAction->isChecked() != enabled)
    {
        m_followMtcAction->blockSignals(true);
        m_followMtcAction->setChecked(enabled);
        m_followMtcAction->blockSignals(false);
    }
}

void App::slotLastLookToggled(bool checked)
{
    if (m_doc != NULL)
        m_doc->setLastLookEnabled(checked); // disabling also clears any held look
}

void App::slotProgrammerSelectionChanged()
{
    if (m_statusSelectionLabel == NULL || m_doc == NULL)
        return;

    const QList<quint32> selection = m_doc->programmerSelection();
    if (selection.isEmpty())
    {
        m_statusSelectionLabel->hide();
        return;
    }

    /* Whole groups picked are named as the groups (Q201, SelectionShape):
       "Selected: Front Wash (6)", "SR Tower + SL Tower (12)", "SR Tower +
       1 fixture" -- the same groups New Layer from Selection uses. */
    const QString text = tr("Selected: %1").arg(SelectionShape::label(m_doc, selection));
    m_statusSelectionLabel->setText(text);
    m_statusSelectionLabel->show();
}

void App::slotPadModeChanged(Doc::PadMode mode)
{
    if (m_statusPadModeLabel == NULL)
        return;
    QString label;
    switch (mode)
    {
    case Doc::PadModeFixtureSelect:
        label = tr("Fixture select");
        break;
    case Doc::PadModeGoboSelect:
        label = tr("Gobo select");
        break;
    case Doc::PadModeColorPalette:
        label = tr("Color palette");
        break;
    case Doc::PadModeOff:
    default:
        m_statusPadModeLabel->hide();
        return;
    }
    FooterChips::setStyle(m_statusPadModeLabel, QStringLiteral("QLabel { color: #00aa88; font-weight: bold; }"));
    m_statusPadModeLabel->setText(tr("▦ Pad: %1").arg(label));
    m_statusPadModeLabel->show();
}

void App::updateTestChip()
{
    if (m_statusTestChip == nullptr || m_doc == nullptr || m_doc->testChannels() == nullptr)
        return;
    TestChannels *t = m_doc->testChannels();
    if (!t->chipShown())
    {
        m_statusTestChip->hide();
        return;
    }
    m_statusTestChip->setText(t->chipText());
    m_statusTestChip->setToolTip(tr("Test mode is holding channels over the show. "
                                    "Click to stop Test and let them all go."));
    m_statusTestChip->show();
}

void App::updateSimpleDeskChip()
{
    if (m_statusSimpleDeskChip == nullptr || m_doc == nullptr || m_doc->outputRuleKeeper() == nullptr)
        return;
    FooterChips::setStyle(m_statusSimpleDeskChip, QStringLiteral("QToolButton { %1 padding: 0 6px; border: none; }"
                                                                 "QToolButton::menu-indicator { image: none; }")
                                                      .arg(StateColours::textStyle(StateColours::Risk, true)));
    const int held = int(m_doc->outputRuleKeeper()->deskLevels().size());
    if (held > 0)
    {
        m_statusSimpleDeskChip->setText(tr("Simple Desk Holds %1").arg(held));
        m_statusSimpleDeskChip->setToolTip(tr("Channels set by hand on the Simple Desk win over every cue, effect, "
                                              "Park and preview until you let go of them. Click to see which, and "
                                              "to let go."));
    }
    if (m_statusSimpleDeskChip->isHidden() == (held > 0))
    {
        m_statusSimpleDeskChip->setVisible(held > 0);
        if (m_statusFitTimer != nullptr)
            m_statusFitTimer->start();
    }
}

void App::updateFollowChip()
{
    if (m_statusFollowLabel == nullptr || m_doc == nullptr || m_doc->programmer() == nullptr)
        return;
    using Status = ProgrammerController::FollowSpotStatus;
    ProgrammerController *pc = m_doc->programmer();
    const Status st = pc->followSpotStatus();
    if (st.state == Status::Off)
    {
        m_statusFollowLabel->hide();
        return;
    }
    // Who follows: the look's groups (else its scene's name); whom: the subject.
    QStringList who;
    if (const Scene *scene = qobject_cast<const Scene *>(m_doc->function(st.sceneId)))
    {
        for (quint32 gid : scene->fixtureGroups())
            if (const FixtureGroup *g = m_doc->fixtureGroup(gid))
                who << g->name();
        if (who.isEmpty())
            who << scene->name();
    }
    QString text = who.join(QStringLiteral(", "));
    if (st.targetId != UINT_MAX)
        if (const StageTarget *t = m_doc->monitorProperties() != nullptr
                                   ? m_doc->monitorProperties()->stageTarget(st.targetId) : nullptr)
            text += QStringLiteral(" ← ") + t->name();
    QString word, colour;
    // The controller that is the stick, by name: "DUALSHOCK 4 · stick moving".
    const QString stick = pc->followSpotStickName();
    QString pad = stick.isEmpty() ? QString() : stick + QStringLiteral(" · ");
    /* Where the operator stands, when it isn't front of house: "from SL
       tower". Only a subject's moves are turned by it (free-fly is not). */
    const QString from = st.targetId != UINT_MAX ? pc->followSpotOperator().viewpointText() : QString();
    if (!from.isEmpty())
        pad += from + QStringLiteral(" · ");
    switch (st.state)
    {
    case Status::Moving:
        word = tr("stick moving");
        colour = QStringLiteral("#3ec46d");
        break;
    case Status::Holding:
        word = tr("stick");
        colour = QStringLiteral("#e0a820");
        break;
    case Status::NoStick:
    default:
        word = tr("no stick");
        pad.clear();
        colour = QStringLiteral("#d9534f");
        break;
    }
    /* What the pad just did, most urgent first, each in full and in few
       words: the narrow footer keeps these and drops the names. */
    QStringList extras, extrasShort;
    auto extra = [&](const QString &full, const QString &shortText) {
        extras << full;
        extrasShort << (shortText.isEmpty() ? full : shortText);
    };
    /* A controller tool on the follow spot's own lights (board Q253): it
       holds until the tool ends or moves off them, and says why -- the
       one status the Look Editor and the rig view also read. */
    if (!st.heldBy.isEmpty())
        extra(ProgrammerController::followSpotHeldText(st.heldBy), tr("holds: %1").arg(st.heldBy));
    /* Left stick click held: the facing being set from the push, and a
       moment after, what it set -- on the screen, not only in the voice. */
    if (st.settingFacing && st.state != Status::NoStick)
        extra(pc->padText(tr("setting the facing: push toward centre stage, let go of {LS}")), QString());
    else if (!st.facingSaid.isEmpty() && st.state != Status::NoStick)
        extra(st.facingSaid, st.facingShort);
    /* The D-pad's speed step, said while it is not x1 -- and for a moment
       after any change, back to x1 too -- so the operator sees what the
       press did. */
    if (st.speedShown && st.state != Status::NoStick)
        extra(ProgrammerController::followSpotSpeedText(st.speed), QString());
    /* The beam's size (Settings > Units), or its angle with no size: while
       the D-pad has it for this run, and a moment after any step. */
    const QString size = ProgrammerController::followSpotSizeText(st);
    if (!st.saved.isEmpty())
        extra(st.saved, QString());
    else if (st.sizeShown && st.state != Status::NoStick && !size.isEmpty())
        extra(size, QString());
    const QString sep = QStringLiteral(" · ");
    const QString tail = extras.isEmpty() ? QString() : sep + extras.join(sep);
    /* Longest first. A chip that does not fit used to vanish whole -- with
       the facing message in it, at 1024 and 1280 wide. Now the names go
       first (the pad, where the operator stands, then who and whom), then
       the stick's state, then the long wording. */
    QStringList variants;
    auto add = [&variants](const QString &v) {
        if (!v.isEmpty() && !variants.contains(v))
            variants << v;
    };
    add(tr("◎ Follow: %1 · %2").arg(text, pad + word) + tail);
    add(tr("◎ Follow: %1 · %2").arg(text, word) + tail);
    if (!extras.isEmpty())
    {
        add(tr("◎ Follow") + tail);
        add(tr("◎ Follow") + sep + extrasShort.join(sep));
        add(QStringLiteral("◎ ") + extrasShort.join(sep));
        add(QStringLiteral("◎ ") + extrasShort.first());
    }
    else
    {
        add(tr("◎ Follow · %1").arg(word));
    }
    m_followChipVariants = variants;
    FooterChips::setStyle(m_statusFollowLabel, QStringLiteral("QLabel { color: %1; font-weight: bold; }").arg(colour));
    m_statusFollowLabel->setProperty("fullText", variants.first());
    {
        // The one fitStatusBar() picked last time, if it is still as long.
        const int was = m_statusFollowLabel->property("followVariant").toInt();
        const int at = qBound(0, was, variants.size() - 1);
        m_statusFollowLabel->setText(variants.at(at));
        m_statusFollowLabel->setProperty("followVariant", at);
    }
    m_statusFollowLabel->setToolTip(variants.first() + QStringLiteral("\n\n") + pc->followSpotStatusText()
                                    + (st.live ? tr("\nFrom the cue playing now; the stick moves its subject "
                                                    "for this run only.")
                                               : tr("\nFrom the scene open in the Workbench."))
                                    + (st.state == Status::NoStick ? QString()
                                       : tr("\nThe left stick moves it at up to its Top Speed (%1), the right "
                                            "stick finely; D-pad Up and Down step the speed, Left and Right "
                                            "close and open the beam (Save Positions keeps it). Hold the left stick click and "
                                            "push toward centre stage to turn the stick to where you stand.")
                                             .arg(MeasurementUnits::formatSpeed(pc->followSpotTopSpeed())))
                                    + (size.isEmpty() ? QString() : tr("\nBeam: %1.").arg(size)));
    m_statusFollowLabel->show();
    if (m_statusFitTimer != nullptr)
        m_statusFitTimer->start();
}

void App::updatePadRoleChip()
{
    if (m_statusPadRoleLabel == nullptr || m_doc == nullptr || m_doc->programmer() == nullptr)
        return;
    ProgrammerController *pc = m_doc->programmer();
    const PadRun *run = pc->padRun();
    /* No game controller connected: no chip. It shows when one connects
       and goes when it is unplugged (focusControllerChanged); the Show
       Review's "Controllers connected" line says what the show maps. An
       arm or a stop still standing, or a notice (the pad was lost), is
       said whether or not the pad is there. */
    m_padChipUnpatched = false;
    if (!pc->focusController().present && !run->stateColour().isValid() && run->chipNotice().isEmpty())
    {
        /* Connected, not patched: said, and one click patches it (the
           operator never has to find Inputs/Outputs to use a pad). */
        const QList<ProgrammerController::UnpatchedPad> pads = pc->unpatchedPads();
        if (!pads.isEmpty())
        {
            const ProgrammerController::UnpatchedPad &pad = pads.first();
            m_padChipUnpatched = true;
            m_statusPadRoleLabel->setText(tr("Pad: %1 · not patched, click to use it")
                                              .arg(ProgrammerController::shortPadName(pad.name, pad.kind)));
            m_statusPadRoleLabel->setStyleSheet(QStringLiteral("QLabel { font-weight: bold; padding: 0 4px; }"));
            m_statusPadRoleLabel->setToolTip(tr("%1 is connected, but no universe takes its input, so it runs "
                                                "nothing. Click to patch it to a free universe (Edit ▸ Undo "
                                                "takes it back).").arg(pad.name.trimmed()));
            m_statusPadRoleLabel->setCursor(Qt::PointingHandCursor);
            m_statusPadRoleLabel->show();
            if (m_statusFitTimer != nullptr)
                m_statusFitTimer->start();
            return;
        }
        m_statusPadRoleLabel->hide();
        if (m_statusFitTimer != nullptr)
            m_statusFitTimer->start();
        return;
    }
    /* Tools: no chip -- but for a View + Menu held on the pad (Q251), which
       is told where Run / Tools is switched, on the screen too. */
    if (run->state() == PadRun::Tools && run->notice() != PadRun::roleSwitchText())
    {
        m_statusPadRoleLabel->hide();
        if (m_statusFitTimer != nullptr)
            m_statusFitTimer->start();
        return;
    }
    /* The Run tab's button's words, so the two never disagree -- and for a
       moment what the last press could not do ("Hold LB to arm."), which
       lights-only feedback never says aloud. */
    // A refusal the chip's own words already name the runner of: not twice.
    const QString notice = run->chipNotice();
    /* Walking says how to get back; a notice (a refused press, the list
       just stepped to) follows the role text, never replaces it. */
    QString text = run->roleText();
    if (run->isWalking())
        text += QStringLiteral(" · ") + pc->padText(tr("{Menu} to go back"));
    /* Armed: the hit buttons ("RT ▸ A H1 Ahhh", PadRun::armedHitText()), the
       Run tab's words with less round them, shortened in the middle past a long name so the chip still fits at
       1024 wide; the whole line is on the Run tab. A notice takes its place
       for its few seconds: both at once squeezed the chip off a narrow
       footer, the state with it. */
    const QString hit = run->armedHitText(true);
    if (m_padChipShort && hit.size() < m_padChipTooLong)
        m_padChipShort = false;         // less to say than what had no room: try again
    if (!notice.isEmpty())
    {
        text += QStringLiteral(" · ") + notice;
    }
    else if (!hit.isEmpty() && !m_padChipShort)
    {
        QFont bold = m_statusPadRoleLabel->font();
        bold.setBold(true);
        text += QStringLiteral(" · ") + QFontMetrics(bold).elidedText(hit, Qt::ElideMiddle, 260);
    }
    m_statusPadRoleLabel->setText(text);
    // Armed and stopped: the state's own colour, as on the Run tab and the pad.
    const QColor state = run->stateColour();
    m_statusPadRoleLabel->setStyleSheet(state.isValid()
        ? QStringLiteral("QLabel { color: %1; background: %2; font-weight: bold; padding: 0 4px; }")
              .arg(run->stateInk().name(), state.name())
        : QStringLiteral("QLabel { font-weight: bold; padding: 0 4px; }"));
    m_statusPadRoleLabel->setToolTip(run->helpHtml());
    m_statusPadRoleLabel->unsetCursor();
    m_statusPadRoleLabel->show();
    if (m_statusFitTimer != nullptr)
        m_statusFitTimer->start();
}

int App::followChipWidth(const QString &plain)
{
    // Measured as the chip draws it: the same font, margins and markup.
    if (m_followChipMeasure == nullptr)
    {
        m_followChipMeasure = new QLabel(this);
        m_followChipMeasure->setTextFormat(Qt::PlainText);
    }
    m_followChipMeasure->hide();
    m_followChipMeasure->setFont(m_statusFollowLabel->font());
    m_followChipMeasure->setContentsMargins(m_statusFollowLabel->contentsMargins());
    if (m_followChipMeasure->styleSheet() != m_statusFollowLabel->styleSheet())
        m_followChipMeasure->setStyleSheet(m_statusFollowLabel->styleSheet());
    m_followChipMeasure->setText(plain);
    return qMax(m_followChipMeasure->sizeHint().width(), m_followChipMeasure->minimumSizeHint().width());
}

void App::slotProgrammerDirtyChanged(bool dirty)
{
    if (m_statusProgrammerLabel == NULL)
        return;
    if (!dirty || m_doc == NULL)
    {
        m_statusProgrammerLabel->hide();
        return;
    }
    const int sceneCount = m_doc->editedSceneIds().size();
    const bool hasNew = m_doc->hasProgrammerValues();

    QStringList parts;
    if (sceneCount > 0)
        parts << tr("%n scene(s) edited", "", sceneCount);
    if (hasNew)
        parts << tr("new values pending");
    const QString detail = parts.join(QStringLiteral(", "));

    /* Two different situations wear the same red warning otherwise.
       The programmer holds a pre-edit snapshot per scene so Revert can undo an
       edit, and that snapshot deliberately SURVIVES a save -- you can save your
       work and still change your mind. But a red "● Programmer: 2 scenes
       edited" after saving reads as "you have unsaved work", which is exactly
       what the operator has just dealt with, so it teaches them to ignore the
       one indicator that matters when it is real.

       Red while the document is genuinely dirty; a calmer "held" while it is
       saved and the only thing outstanding is the ability to revert. Values
       captured in the programmer but not yet stored anywhere are always red,
       saved document or not -- those really would be lost. */
    /* Saved or not, the same width: saving turns the red line into the
       longer grey one, and must not move the footer (see slotDocModified()). */
    reserveStatusChipWidth(m_statusProgrammerLabel,
        { tr("● Programmer: %1").arg(detail), tr("◍ Programmer: %1 (saved, revertable)").arg(detail) });
    const bool docDirty = m_doc->isModified();
    if (docDirty || hasNew)
    {
        FooterChips::setStyle(m_statusProgrammerLabel, QStringLiteral("QLabel { color: #e60000; font-weight: bold; }"));
        m_statusProgrammerLabel->setText(tr("● Programmer: %1").arg(detail));
        m_statusProgrammerLabel->setToolTip(
            tr("The programmer is holding edits that are not saved yet."));
    }
    else
    {
        FooterChips::setStyle(m_statusProgrammerLabel, QStringLiteral("QLabel { color: #909090; font-weight: bold; }"));
        m_statusProgrammerLabel->setText(tr("◍ Programmer: %1 (saved, revertable)").arg(detail));
        m_statusProgrammerLabel->setToolTip(
            tr("Saved. The programmer still holds each scene's pre-edit state, "
               "so Revert can undo these edits."));
    }
    m_statusProgrammerLabel->show();
}

void App::updateStatusBar()
{
    // Update mode message — a real rig-readiness problem takes priority
    // over both the transient m_statusMessage and the idle "Ready" text,
    // since "are we ready" is exactly what this slot means. The problem
    // itself may come from anywhere: ShowStatus is a small registry any
    // part of the app can declare a reason into (see showstatus.h) rather
    // than this slot hand-checking one hardcoded source, so a second and
    // third source (PMJ hardware gone missing, a fixture profile that
    // failed to load, ...) need no changes here at all.
    if (m_statusModeLabel != NULL)
    {
        // Three densities on purpose, cheapest first: the chip itself says
        // only THAT something is wrong (not what — "Not ready" stays just
        // as short as "Ready" does, and does not grow or shrink as sources
        // come and go), the tooltip lists each source's own short reason
        // (one line per ShowStatus entry, not its full explanation), and a
        // click opens every entry's complete detail text in one place.
        const QList<ShowStatus::Entry> all = ShowStatus::instance()->allEntries();
        /* An Ok entry is information (definitions that came with the show),
           not a reason the show is not ready: "Ready", with a note to click. */
        QList<ShowStatus::Entry> entries, notes;
        /* One marked Not a Problem in Show Review is answered: it stays in
           the list a click opens, and the tooltip only says how many. */
        int accepted = 0;
        foreach (const ShowStatus::Entry &e, all)
        {
            if (ShowStatus::instance()->isAccepted(e))
                ++accepted;
            else
                (e.severity == ShowStatus::Ok ? notes : entries) << e;
        }
        const QStringList answered = accepted == 0 ? QStringList()
            : QStringList(tr("%n marked Not a Problem", "", accepted));
        /* Nothing patched to any output: nothing reaches a rig, so nothing
           listed can go wrong on stage. Grey, not red -- red that a class or
           a laptop session is told to ignore teaches people to ignore red.
           Universes "with no output" are what this chip already says. */
        const bool previewOnly = rigHasOutputs() == false;
        ReadyLight *rl = ReadyLight::instance();
        if (rl != nullptr)
            rl->setNoOutputs(previewOnly);      // the Run tab's badge says the same
        if (previewOnly)
        {
            const int toCheck = ReadyLight::toCheckCount(true);
            if (toCheck == 0 && m_statusMessage.isEmpty() == false)
            {
                setChipText(m_statusModeLabel, m_statusMessage);
                FooterChips::setStyle(m_statusModeLabel, QString());
            }
            else
            {
                setChipText(m_statusModeLabel, ReadyLight::badgeTextFor(ReadyLight::PreviewOnly, toCheck));
                FooterChips::setStyle(m_statusModeLabel, "QLabel { color: #909090; }");
            }
            m_statusModeLabel->setCursor(Qt::PointingHandCursor);
            QStringList lines;
            lines << tr("Nothing is patched to an output, so nothing reaches a rig: "
                        "looks play on screen only. Give a universe an output in "
                        "Connections to light the rig.");
            foreach (const ShowStatus::Entry &e, entries + notes)
                if (e.key != QLatin1String("universes.nooutput"))
                    lines << (e.summary.isEmpty() ? e.key : e.summary);
            lines << answered;
            lines << QString() << (toCheck == 0 && notes.isEmpty()
                                   ? tr("Click to open Connections") : tr("Click for details"));
            m_statusModeLabel->setToolTip(lines.join("\n"));
            m_statusModeLabel->setProperty("previewOnly", true);
            return;
        }
        m_statusModeLabel->setProperty("previewOnly", false);
        /* One "is the show ready?" light (R2): the Run tab's badge, word and
           symbol -- READY, CHECK n, STAGE AT RISK -- in the footer too. Its
           verdict is Before the House Opens' (ReadyLight); a footer entry it
           has not looked at yet counts at once. */
        int checks = 0;
        const ReadyLight::Verdict verdict = rl != nullptr ? rl->shownVerdict(&checks) : ReadyLight::Ready;
        const QString style = QStringLiteral("QLabel { %1 border-radius: 4px; padding: 0px 8px; }")
            .arg(StateColours::chipStyle(verdict == ReadyLight::AtRisk ? StateColours::Risk
                                         : verdict == ReadyLight::Check ? StateColours::Warn
                                                                        : StateColours::Live));
        if (verdict == ReadyLight::Ready && !notes.isEmpty())
        {
            setChipText(m_statusModeLabel, m_statusMessage.isEmpty()
                ? ReadyLight::badgeTextFor(verdict, 0) + QStringLiteral(" · ") + tr("%n note(s)", "", notes.count())
                : m_statusMessage + QStringLiteral(" · ") + tr("%n note(s)", "", notes.count()));
            FooterChips::setStyle(m_statusModeLabel, m_statusMessage.isEmpty() ? style : QString());
            m_statusModeLabel->setCursor(Qt::PointingHandCursor);
            QStringList lines;
            foreach (const ShowStatus::Entry &e, notes)
                lines << (e.summary.isEmpty() ? e.key : e.summary);
            lines << answered;
            lines << QString() << tr("Click for details");
            m_statusModeLabel->setToolTip(lines.join("\n"));
        }
        else if (verdict != ReadyLight::Ready)
        {
            setChipText(m_statusModeLabel, ReadyLight::badgeTextFor(verdict, checks));
            FooterChips::setStyle(m_statusModeLabel, style);
            m_statusModeLabel->setCursor(Qt::PointingHandCursor);

            // Each cause once: the ready line only when it is none of them.
            QStringList lines;
            foreach (const ShowStatus::Entry &e, entries + notes)
                lines << (e.summary.isEmpty() ? e.key : e.summary);
            const QString first = rl != nullptr ? rl->line() : QString();
            bool said = first.isEmpty();
            foreach (const ShowStatus::Entry &e, entries)
                said = said || (!e.summary.isEmpty() && first.contains(e.summary));
            if (!said)
                lines.prepend(first);
            if (entries.isEmpty() && rl != nullptr && !rl->detail().isEmpty())
                lines << rl->detail();
            lines << answered;
            lines << QString() << tr("Click for details");
            m_statusModeLabel->setToolTip(lines.join("\n"));
            m_statusModeLabel->setProperty("readyLight", true);
        }
        else
        {
            QStringList lines;
            if (rl != nullptr && !rl->line().isEmpty())
                lines << rl->line();
            lines << answered;
            lines << (answered.isEmpty() ? tr("Click for the recent messages") : tr("Click for details"));
            m_statusModeLabel->setToolTip(lines.join("\n"));
            m_statusModeLabel->setCursor(Qt::PointingHandCursor);
            if (m_statusMessage.isEmpty())
            {
                setChipText(m_statusModeLabel, ReadyLight::badgeTextFor(verdict, 0));
                FooterChips::setStyle(m_statusModeLabel, style);
            }
            else
            {
                setChipText(m_statusModeLabel, m_statusMessage);
                FooterChips::setStyle(m_statusModeLabel, QString());
            }
        }
    }
}

QString App::connectionsOffSettingKey()
{
    return QStringLiteral("network/connectionsWithoutDmx");
}

void App::setConnectionsOff(const QStringList &interfaces)
{
    InputOutputMap *ioMap = m_doc->inputOutputMap();
    ioMap->setConnectionsOff(interfaces);
    if (ioMap->connectionsOff().isEmpty())
        QSettings().remove(connectionsOffSettingKey());
    else
        QSettings().setValue(connectionsOffSettingKey(), ioMap->connectionsOff());
}

QString App::rigNetworkFooterText(const InputOutputMap::TransmitGateStatus &st, bool *alarm)
{
    typedef InputOutputMap::TransmitGateStatus S;
    if (alarm)
        *alarm = st.state == S::Held || st.state == S::Overridden;

    const QString nets = st.networks.join(QStringLiteral(", "));
    const QString connected = st.connected.isEmpty() ? tr("no network")
                                                     : st.connected.join(QStringLiteral(", "));
    switch (st.state)
    {
        case S::Held:
            if (st.rehearsal)
                return tr("Output held — Rehearse holds real output until the rehearsal ends. "
                          "%1 of %2 network outputs.").arg(st.held).arg(st.networkOutputs);
            if (st.teaching)
                return tr("Output held — Teaching mode holds real output (Settings ▸ Teaching). "
                          "%1 of %2 network outputs.").arg(st.held).arg(st.networkOutputs);
            if (st.heldByConnection >= st.held)
                return tr("Output held — Send DMX is off for its connection (Settings ▸ Network). "
                          "%1 of %2 network outputs.").arg(st.held).arg(st.networkOutputs);
            if (st.held >= st.networkOutputs)
                return tr("Output held — not on the rig network (%1). Connected: %2")
                        .arg(nets, connected);
            return tr("%1 of %2 outputs held — not on the rig network (%3). Connected: %4")
                    .arg(st.held).arg(st.networkOutputs).arg(nets, connected);
        case S::NotSet:
            return tr("Rig network not set — network output goes out on whatever network "
                      "this machine is on. Set it");
        case S::Overridden:
            return tr("Transmitting anyway — rig network check lifted for this session");
        case S::Clear:
        default:
            return QString();
    }
}

void App::updateRigNetworkFooter()
{
    if (m_statusRigNetLabel == NULL || m_doc == NULL)
        return;
    const InputOutputMap::TransmitGateStatus st = m_doc->inputOutputMap()->transmitGateStatus();
    bool alarm = false;
    const QString text = rigNetworkFooterText(st, &alarm);
    if (text.isEmpty())
    {
        m_statusRigNetLabel->hide();
        return;
    }
    setChipText(m_statusRigNetLabel, text);
    FooterChips::setStyle(m_statusRigNetLabel, alarm
        ? QStringLiteral("QLabel { color: #e60000; font-weight: bold; }")
        : QStringLiteral("QLabel { color: #d08000; font-weight: bold; }"));
    // Which universes, once for each reason, however many it holds.
    QMap<QString, QList<int>> held;
    const QList<Universe *> universes = m_doc->inputOutputMap()->universes();
    for (int u = 0; u < universes.size(); u++)
        for (int i = 0; i < universes.at(u)->outputPatchesCount(); i++)
            if (universes.at(u)->outputPatch(i) != nullptr && universes.at(u)->outputPatch(i)->isHeld())
                held[universes.at(u)->outputPatch(i)->heldReason()] << u + 1;
    QStringList tip;
    for (auto it = held.constBegin(); it != held.constEnd(); ++it)
        tip << QStringLiteral("%1: %2").arg(NetworkPicture::universesText(it.value()), it.key());
    if (tip.isEmpty() == false)
        tip << QString();
    tip << (st.heldByConnection > 0 ? tr("Click for the connections this computer sends DMX on.")
                                    : tr("Click to set the show's rig networks."));
    m_statusRigNetLabel->setToolTip(tip.join("\n"));
    m_statusRigNetLabel->show();
}

void App::updateShowOnlyFooter()
{
    if (m_statusShowOnlyLabel == nullptr || m_doc == NULL || m_doc->outputRuleKeeper() == nullptr)
        return;
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    // A curtain a stop left where it was comes first: the operator's next
    // move (GO) depends on it.
    const QString machinery = k->stageMachineryHeldText();
    QString text = k->showOnlyHeldText();
    if (!machinery.isEmpty())
        text = text.isEmpty() ? machinery : machinery + QStringLiteral(" · ") + text;
    if (text.isEmpty())
    {
        if (!m_statusShowOnlyLabel->isHidden())
        {
            m_statusShowOnlyLabel->hide();
            if (m_statusFitTimer != nullptr)
                m_statusFitTimer->start();
        }
        return;
    }
    setChipText(m_statusShowOnlyLabel, text);
    FooterChips::setStyle(m_statusShowOnlyLabel, QStringLiteral("QLabel { color: #d08000; font-weight: bold; }"));
    QStringList names;
    foreach (quint32 id, k->showOnlyFixtures())
        if (const Fixture *fx = m_doc->fixture(id))
            names << fx->name();
    const int shown = 12;
    QString list = QStringList(names.mid(0, shown)).join(QStringLiteral(", "));
    if (names.size() > shown)
        list += tr(" and %n more", "", int(names.size() - shown));
    QStringList tip;
    tip << (k->showOnlyHeldBy() == OutputRuleKeeper::HeldByBlind
                ? tr("Blind holds the Show-only fixtures at their safe value (off, closed).")
                : tr("Design never fires a Show-only fixture: previews, the Workbench, Locate, "
                     "Solo and focus leave it at its safe value (off, closed). The plot still "
                     "draws what it would do."))
        << tr("A GO in Operate drives it.")
        << QString() << list << QString() << tr("Click to see their Output Rules.");
    if (!machinery.isEmpty())
        tip = QStringList() << tr("A stop leaves a curtain where it is, mid-move too: it could be dragging "
                                  "a set piece. The next GO carries on from there.")
                            << (names.isEmpty() ? QStringList() : (QStringList() << QString() << tip));
    m_statusShowOnlyLabel->setToolTip(tip.join(QLatin1Char('\n')));
    if (m_statusShowOnlyLabel->isHidden())
    {
        m_statusShowOnlyLabel->show();
        if (m_statusFitTimer != nullptr)
            m_statusFitTimer->start();
    }
}

void App::updateHazardFooter()
{
    if (m_statusHazardLabel == nullptr || m_doc == NULL || m_doc->outputRuleKeeper() == nullptr)
        return;
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    /* In a few words: the footer has room for little (the full words are
       its tooltip). Shorter lines kept ready: the chip shortens before the
       footer would drop it (fitStatusBar()), its state word always in. */
    const QStringList variants = k->hazardChipVariants();
    const QString text = variants.value(0);
    if (text.isEmpty())
    {
        if (!m_statusHazardLabel->isHidden())
        {
            m_statusHazardLabel->hide();
            if (m_statusFitTimer != nullptr)
                m_statusFitTimer->start();
        }
        return;
    }
    m_hazardsLiveSaid = k->hazardsLive();
    const bool variantsChanged = variants != m_hazardChipVariants;
    m_hazardChipVariants = variants;
    if (variantsChanged)
        setChipText(m_statusHazardLabel, text);
    /* Its badge is the word's own (HazardViz's table, the Run tab's too):
       locked out over everything, then what is coming out, then a standby
       call, then what is armed or held. A cue that skipped one is an
       outline, and safe is only green text, quiet at rest. */
    const OutputRuleKeeper::HazardState st = k->hazardState();
    const OutputRuleKeeper::CallLook look = k->hazardCallLook();
    HazardViz::Look badge = HazardViz::LookSafe;
    if (k->hazardsLockedOut())
        badge = HazardViz::LookLockedOut;
    else if (!k->hazardsLive().isEmpty())
        badge = HazardViz::LookActive;
    else if (m_doc->mode() == Doc::Design)
        badge = HazardViz::LookSafe;    // whatever is armed or held
    else if (look == OutputRuleKeeper::LookStandby)
        badge = HazardViz::LookStandby;
    else if (look == OutputRuleKeeper::LookReady)
        badge = HazardViz::LookReady;
    else if (look == OutputRuleKeeper::LookRefused)
        badge = HazardViz::LookRefused;
    else if (look == OutputRuleKeeper::LookCut)
        badge = HazardViz::LookCut;
    else if (st == OutputRuleKeeper::HazardsHeld)
        badge = HazardViz::LookHoldDown;
    else if (st == OutputRuleKeeper::HazardsArmed)
        badge = HazardViz::LookArmed;
    else if (!k->hazardsSkipped().isEmpty())
        badge = HazardViz::LookSkipped;
    // One of two armed: not safe, not armed; the text says whom it waits for.
    const StateColours::Role quiet = k->hazardsArmed() && m_doc->mode() != Doc::Design ? StateColours::Warn : StateColours::Safe;
    /* Fires for real in Rehearsal: solid red, over whatever a call is at.
       Dry in the show: outlined, the audience would not see it. */
    const bool real = !k->hazardsWithAlert(OutputRuleKeeper::FiringAlert::FiresForReal).isEmpty();
    const bool dryShow = !k->hazardsWithAlert(OutputRuleKeeper::FiringAlert::DryInShow).isEmpty();
    if (real)
        badge = HazardViz::LookFiresForReal;
    else if (dryShow && badge == HazardViz::LookSafe)
        badge = HazardViz::LookDryRun;
    m_statusHazardLabel->setProperty("hazardFiring", real ? QStringLiteral("real") : dryShow ? QStringLiteral("dry") : QString());
    FooterChips::setStyle(m_statusHazardLabel, badge == HazardViz::LookSafe
        ? QStringLiteral("QLabel { %1 }").arg(StateColours::textStyle(quiet, true))
        : QStringLiteral("QLabel { %1 }").arg(HazardViz::lookStyle(badge)));
    m_statusHazardLabel->setProperty("hazardActive", !k->hazardsOutNow().isEmpty());
    m_statusHazardLabel->setProperty("hazardState", int(st));
    m_statusHazardLabel->setProperty("hazardLook", OutputRuleKeeper::callLookWord(look));
    QStringList tip;
    const QString full = k->hazardChipText();
    if (full != text)
        tip << full << QString();
    if (k->hazardsLockedOut())
        tip << tr("Locked out: no cue, phone, board or slider fires a hazard until Hazard Lockout is turned off "
                  "on the Run tab.") << QString();
    if (real)
        tip << tr("Fires for real: in this rehearsal the hazards named go off once their spotters clear them. Make "
                  "them a dry run with Dry or Live on the Run tab.") << QString();
    if (dryShow)
        tip << tr("Dry run: the cues of the hazards named play, and nothing comes out. Switch them with Dry or Live "
                  "on the Run tab.") << QString();
    if (m_doc->mode() == Doc::Design)
        tip << tr("Design: no cue fires a hazard for real, armed or not. The plot and the Rig Overview show what "
                  "the cue sets, marked SAFE.") << QString();
    tip << tr("The show's hazards fire only as the spotter lets them: a Burst (flame, CO2, confetti) "
              "while their Hazard hold is held down, a Running one (fog, haze, a laser) once their Hazard "
              "arm has armed it, until their Hazard kill. A cue reached otherwise skips it.")
        << tr("When the next cue fires a Burst, the chip gives the call: the spotter's Hazard hold counts only "
              "when pressed after it (one held down before the call is refused), and fires for the whole cue "
              "while held.");
    QStringList names;
    foreach (quint32 id, k->hazards())
        if (const Fixture *fx = m_doc->fixture(id))
            names << tr("%1 (%2)%3").arg(fx->name(), k->isBurstHazard(id) ? tr("Burst") : tr("Running"),
                                          k->hazardLive(id) ? tr(": ACTIVE")
                                          : m_doc->mode() != Doc::Design && k->hazardDryNow(id) ? tr(": dry run")
                                                                                                : QString());
    tip << QString() << names.join(QStringLiteral(", "));
    const QStringList log = k->hazardLog();
    if (!log.isEmpty())
        tip << QString() << tr("Last:") << QStringList(log.mid(qMax(0, int(log.size()) - 5)));
    tip << QString() << tr("Click to set who spots each hazard (Settings ▸ Hazards).");
    m_statusHazardLabel->setToolTip(tip.join(QLatin1Char('\n')));
    m_statusHazardLabel->setAccessibleName(k->hazardChipText());
    if (m_statusHazardLabel->isHidden())
    {
        m_statusHazardLabel->show();
        if (m_statusFitTimer != nullptr)
            m_statusFitTimer->start();
    }
    else if (variantsChanged)
        fitStatusBar();
}

int App::overridesChipWidth(const QString &text)
{
    // Measured as the chip draws it: the same font, sheet and margins.
    QToolButton measure;
    measure.setFont(m_statusOverridesChip->font());
    measure.setStyleSheet(m_statusOverridesChip->styleSheet());
    measure.setAutoRaise(true);
    measure.setText(text);
    return measure.sizeHint().width();
}

void App::overridesChipClicked()
{
    if (buskOverCueText().isEmpty())
    {
        clearOverrides();
        return;
    }
    delete m_overridesMenu;
    m_overridesMenu = new QMenu(this);
    m_overridesMenu->setObjectName("overridesMenu");
    m_overridesMenu->setAttribute(Qt::WA_DeleteOnClose);
    QAction *park = m_overridesMenu->addAction(tr("Park Cue List"));
    park->setToolTip(tr("Stop the cue list that is being busked over. The busk look stays; nothing else changes."));
    connect(park, &QAction::triggered, this, [this]() { parkBuskedList(); });
    QAction *clear = m_overridesMenu->addAction(tr("Clear Overrides"));
    clear->setToolTip(tr("Let go of everything the chip lists (Park, Highlight, Hold at end, Focus, Blind)."));
    connect(clear, &QAction::triggered, this, &App::clearOverrides);
    m_overridesMenu->setToolTipsVisible(true);
    m_overridesMenu->popup(m_statusOverridesChip->mapToGlobal(QPoint(0, -m_overridesMenu->sizeHint().height())));
}

int App::hazardChipWidth(const QString &text)
{
    // Measured as the chip draws it: the same font, sheet and margins.
    if (m_hazardChipMeasure == nullptr)
        m_hazardChipMeasure = new QLabel(this);
    m_hazardChipMeasure->hide();
    m_hazardChipMeasure->setFont(m_statusHazardLabel->font());
    m_hazardChipMeasure->setStyleSheet(m_statusHazardLabel->styleSheet());
    m_hazardChipMeasure->setContentsMargins(m_statusHazardLabel->contentsMargins());
    m_hazardChipMeasure->setText(text);
    return qMax(m_hazardChipMeasure->sizeHint().width(), m_hazardChipMeasure->minimumSizeHint().width());
}

void App::updateReviewStatus()
{
    if (m_statusReviewLabel == nullptr || m_doc == NULL)
        return;
    const ShowReview::Result &r = m_doc->showReview()->lastResult();
    if (!r.ran || !ShowFeatures::isOn(ShowFeatures::Review))   // or off for the show (Q293)
    {
        m_statusReviewLabel->hide();
        return;
    }
    const int blockers = r.open[ReviewFinding::Blocker];
    const int warnings = r.open[ReviewFinding::Warning];
    const int accepted = r.accepted[0] + r.accepted[1] + r.accepted[2];
    if (blockers + warnings == 0)
    {
        setChipText(m_statusReviewLabel, tr("Reviewed"));
        FooterChips::setStyle(m_statusReviewLabel, QStringLiteral("QLabel { color: #909090; }"));
    }
    else
    {
        QStringList parts;
        if (blockers > 0)
            parts << tr("%1 ⛔").arg(blockers);
        if (warnings > 0)
            parts << tr("%1 ⚠").arg(warnings);
        setChipText(m_statusReviewLabel, tr("Review · %1").arg(parts.join(QLatin1Char(' '))));
        FooterChips::setStyle(m_statusReviewLabel, blockers > 0 ? QStringLiteral("QLabel { color: #c0392b; font-weight: bold; }")
                                                        : QStringLiteral("QLabel { color: #b9770e; }"));
    }
    const QString summary = tr("Show Review: %1, %2, %3; %4 marked Not a Problem. Click for the Review panel.")
                            .arg(tr("%n blocker(s)", "", blockers), tr("%n warning(s)", "", warnings),
                                 tr("%n note(s) open", "", r.open[ReviewFinding::Note])).arg(accepted)
                            + QStringLiteral("\n") + ShowReviewMarker::stateSummary(m_doc);
    // The detail of what is open, as on every warning's mark.
    QString detail = ShowReviewMarker::tooltip(m_doc, ShowReviewMarker::openFindings(m_doc), 4);
    if (!detail.isEmpty())
        detail.replace(QStringLiteral("<qt>"), QStringLiteral("<qt>") + QString(summary.toHtmlEscaped())
                                               .replace(QLatin1Char('\n'), QStringLiteral("<br>"))
                                               + QStringLiteral("<br><br>"));
    m_statusReviewLabel->setToolTip(detail.isEmpty() ? summary : detail);
    m_statusReviewLabel->show();
}

QMenu *App::showReviewChipMenu(const QPoint &globalPos, bool exec)
{
    const QList<ReviewFinding> open = ShowReviewMarker::openFindings(m_doc);
    QMenu *menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    menu->setObjectName(QStringLiteral("footerReviewMenu"));
    menu->setToolTipsVisible(true);
    {
        ContextMenu cm(menu);
        if (open.isEmpty())
            cm.add(ContextMenu::Open, tr("Open in Show Review"), []() { ShowReviewPanel::openShared(); },
                   QStringLiteral("reviewOpen"));
        else
            ShowReviewMarker::fillMenu(cm, m_doc, open, this);
    }
    if (exec)
        menu->popup(globalPos);
    return menu;
}

bool App::reviewJump(QWidget *parent, const QString &jump, const QVariantList &data)
{
    Q_UNUSED(parent)
    const quint32 id = data.isEmpty() ? quint32(ShowTree::invalidId()) : data.first().toUInt();
    if (jump == QLatin1String("cue") || jump == QLatin1String("list"))
    {
        ShowTreeView *view = ShowTreeView::instance();
        if (view == nullptr)
            return false;
        const bool ok = view->selectNode(id);
        view->bringForward();
        return ok;
    }
    if (jump == QLatin1String("function"))
    {
        if (m_doc->showTree()->isGenerated(id) && ShowTreeView::instance() != nullptr)
            return ShowTreeView::instance()->reveal(id);
        showFunctions();
        if (FunctionManager::instance() != nullptr)
            FunctionManager::instance()->selectFunction(id);
        return true;
    }
    if (jump == QLatin1String("vc"))
    {
        showContext(tr("Virtual Console"));
        VirtualConsole *vc = VirtualConsole::instance();
        VCWidget *widget = vc != nullptr ? vc->widget(id) : nullptr;
        if (widget == nullptr)
            return vc != nullptr;
        vc->clearWidgetSelection();
        vc->setWidgetSelected(widget, true);
        return true;
    }
    if (jump == QLatin1String("plot"))
    {
        showContextKeepingPreview(tr("Lighting Studio"));
        // The lights it is about picked, where they are on the plot.
        QList<quint32> lights;
        for (const QVariant &v : data)
            if (m_doc->fixture(v.toUInt()) != nullptr)
                lights << v.toUInt();
        if (Monitor *studio = Monitor::instance(); studio != nullptr && !lights.isEmpty())
            studio->selectFixturesOnPlot(lights);
        return true;
    }
    if (jump == QLatin1String("palette"))
    {
        // The palette itself, where palettes are edited in this view: the
        // Show Tree's Library and Look Editor, or Build where it is a tab.
        if (ProgrammingManager::openPalette(id))
            return true;
        showContext(buildInView() || !tabInView(tr("Show Tree")) ? tr("Build") : tr("Show Tree"));
        return true;
    }
    if (jump == QLatin1String("showsettings"))
    {
        openSettings(QStringLiteral("operate"), parent);
        return true;
    }
    // FIX-22 (hazard workflow H1): who spots what is the show's; the keys this computer's.
    if (jump == QLatin1String("hazards"))
    {
        openShowSettings(ShowSettingsDialog::Hazards);
        return true;
    }
    if (jump == QLatin1String("hazardkeys"))
    {
        ControlSurfacesWindow::open(m_doc, parent != nullptr ? parent : this, ControlSurfacesWindow::HazardsTab);
        return true;
    }
    // "This computer": the desk's roles, or one board's page with its keys.
    if (jump == QLatin1String("deskroles"))
    {
        ControlSurfacesWindow::open(m_doc, parent != nullptr ? parent : this, ControlSurfacesWindow::DeskRolesTab);
        return true;
    }
    if (jump == QLatin1String("board"))
        return ControlSurfacesWindow::openBoardOf(m_doc, parent != nullptr ? parent : this,
                                                  data.isEmpty() ? QString() : data.first().toString());
    if (jump == QLatin1String("estop"))
    {
        ControlSurfacesWindow::openControlMap(m_doc, parent != nullptr ? parent : this, QStringLiteral("estop"));
        return true;
    }
    if (jump == QLatin1String("focuscalls"))
    {
        FocusCallsDialog::run(m_doc, parent != nullptr ? parent : this);
        return true;
    }
    if (jump == QLatin1String("venue"))
        return openVenueMenu() != nullptr;
    if (jump == QLatin1String("gobowheels"))
    {
        GoboWheelsDialog dlg(m_doc, id, parent != nullptr ? parent : this);
        if (dlg.exec() == QDialog::Accepted)
        {
            foreach (QWidget *w, QApplication::allWidgets())
            {
                if (StructureStudioView *sv = qobject_cast<StructureStudioView *>(w))
                    sv->update();
            }
        }
        return true;
    }
    if (jump == QLatin1String("fixtures") || jump == QLatin1String("power"))
    {
        showContextKeepingPreview(tr("Fixtures"));
        // The fixture itself: a jump with no light of its own is only the tab.
        if (FixtureManager::instance() != nullptr && m_doc->fixture(id) != nullptr)
            FixtureManager::instance()->selectFixture(id);
        return true;
    }
    if (jump == QLatin1String("panturn"))
        return centrePansFromReview(parent, data);
    return false;
}

bool App::centrePansFromReview(QWidget *parent, const QVariantList &data)
{
    /* MOV-14's fix: each head to the turn that keeps its seam off the
       stage. What changes is said first, plainly; one undo step for them
       all (several findings selected are one fix). */
    QList<quint32> fids, stuck;
    QStringList lines, live;
    for (const QVariant &v : data)
    {
        const quint32 fid = v.toUInt();
        const PanTurn::Info in = PanTurn::info(m_doc, fid);
        if (!in.valid)
            continue;
        // No turn clears it: its Facing (below), with its best turn.
        if (in.needsFacing())
        {
            stuck << fid;
            continue;
        }
        if (!in.improves())
            continue;
        fids << fid;
        lines << PanTurn::changeText(m_doc, fid, in.turn, in.proposal);
        if (PanTurn::isLive(m_doc, fid))
            if (const Fixture *fx = m_doc->fixture(fid))
                live << fx->name();
    }
    /* No turn clears the stage for these: their Facing turns toward it
       (PanTurn::facingProposal), said first with what it means -- the plot's
       Facing is how the head hangs, so the head is re-hung to match -- and
       done here, with the pan turns, as one step. No window to go to. */
    QMap<quint32, float> facings;
    QStringList facingLines, heldBack;
    for (quint32 fid : stuck)
    {
        float room = 0.0f;
        const float to = PanTurn::facingProposal(m_doc, fid, &room);
        const FixtureRigProps rp = m_doc->monitorProperties()->fixtureRigProps(fid);
        const Fixture *fx = m_doc->fixture(fid);
        if (qAbs(to - rp.panZeroDir) < 0.01f)
        {
            // No Facing does better: its best turn is all there is.
            if (PanTurn::info(m_doc, fid).improves())
            {
                fids << fid;
                lines << PanTurn::changeText(m_doc, fid, rp.panTurn, PanTurn::proposal(m_doc, fid));
                // That turn still swings a live beam: it is said, as always.
                if (PanTurn::isLive(m_doc, fid) && fx != nullptr)
                    live << fx->name();
            }
            continue;
        }
        /* A Facing is how the head HANGS: its looks are worked out from it at
           once, so until someone turns the head on its pipe every beam points
           somewhere else. Never that to a live head -- Monitor::proposePanTurns
           keeps the same rule for a turn, and faceAndCentreOnStage refuses it
           too. Its own best turn is still offered. */
        if (PanTurn::isLive(m_doc, fid))
        {
            const QString name = fx != nullptr ? fx->name() : QString::number(fid);
            heldBack << name;
            if (PanTurn::info(m_doc, fid).improves())
            {
                fids << fid;
                lines << PanTurn::changeText(m_doc, fid, rp.panTurn, PanTurn::proposal(m_doc, fid));
                /* Its Facing waits, but this turn still moves a live beam:
                   the warning and the warning icon stay on it. */
                live << name;
            }
            continue;
        }
        facings.insert(fid, to);
        facingLines << tr("%1: Facing %2\302\260 \342\206\222 %3\302\260 (%4\302\260 of room either side of the stage)")
                           .arg(fx != nullptr ? fx->name() : QString::number(fid))
                           .arg(qRound(rp.panZeroDir) % 360).arg(qRound(to) % 360).arg(qMax(0, qRound(room)));
        if (!fids.contains(fid))
            fids << fid;
        if (PanTurn::isLive(m_doc, fid))
            if (fx != nullptr)
                live << fx->name();
    }
    if (fids.isEmpty())
    {
        /* Nothing does better, even facing it another way -- or the only fix
           left is a live head's Facing, which waits for the show to stop. */
        QMessageBox::information(parent != nullptr ? parent : this, tr("Centre the Pan on Stage"),
                                 heldBack.isEmpty()
                                     ? tr("No Facing or pan turn keeps the seam off this stage: the stage fills "
                                          "too much of the round from where the head hangs. Move the head, or "
                                          "mark the finding Not a Problem.")
                                     : tr("%1 is live, and the only fix left is its Facing -- how the head hangs "
                                          "on its pipe. It waits until the show is not running.")
                                           .arg(heldBack.join(QStringLiteral(", "))));
        m_doc->showReview()->run();
        return true;
    }
    if (!facingLines.isEmpty())
        lines << facingLines;
    if (!heldBack.isEmpty())
        lines << (heldBack.size() > 1
                      ? tr("%1 are live: their Facings are left as they are -- turning a head on its pipe "
                           "is rig work, not for a live beam.")
                      : tr("%1 is live: its Facing is left as it is -- turning a head on its pipe is rig "
                           "work, not for a live beam."))
                     .arg(heldBack.join(QStringLiteral(", ")));
    QMessageBox box(parent != nullptr ? parent : this);
    box.setObjectName(QStringLiteral("centrePanConfirm"));
    box.setIcon(live.isEmpty() ? QMessageBox::Question : QMessageBox::Warning);
    box.setWindowTitle(fids.size() > 1 ? tr("Centre Their Pans on Stage") : tr("Centre the Pan on Stage"));
    box.setText(lines.join(QLatin1Char('\n')));
    QString more = tr("Its looks are worked out again on the new turn: the same places on the stage, "
                      "reached from the other end of the pan channel, so a move across the stage no "
                      "longer swings the head round. Undo puts it back.");
    if (!facings.isEmpty())
    {
        more = tr("A head's Facing is how it hangs: turn it on its pipe (or its yoke) to match, or its beams "
                  "land the wrong way. Its looks are worked out again from the new Facing and turn: the same "
                  "places on the stage. Undo puts it all back.");
        // Said plainly, since a live head is named above with its turn only.
        if (!heldBack.isEmpty())
            more += QLatin1Char(' ') + (heldBack.size() > 1
                                            ? tr("The live heads keep the Facing they have.")
                                            : tr("The live head keeps the Facing it has."));
    }
    if (!live.isEmpty())
        more = (live.size() > 1
                    ? tr("%1 are live: their beams move now, a whole turn round to the same place.")
                    : tr("%1 is live: its beam moves now, a whole turn round to the same place."))
                   .arg(live.join(QStringLiteral(", ")))
               + QStringLiteral("\n\n") + more;
    box.setInformativeText(more);
    QPushButton *go = box.addButton(fids.size() > 1 ? tr("Centre Their Pans") : tr("Centre the Pan"),
                                    QMessageBox::AcceptRole);
    box.addButton(QMessageBox::Cancel);
    box.setDefaultButton(go);
    box.exec();
    if (box.clickedButton() != go)
        return true;
    if (Monitor *mon = Monitor::instance())
    {
        if (facings.isEmpty())
            mon->centrePanOnStage(fids);
        else
            mon->faceAndCentreOnStage(facings, fids);
    }
    else
    {
        for (auto it = facings.constBegin(); it != facings.constEnd(); ++it)
        {
            FixtureRigProps rp = m_doc->monitorProperties()->fixtureRigProps(it.key());
            rp.panZeroDir = it.value();
            m_doc->monitorProperties()->setFixtureRigProps(it.key(), rp);
        }
        for (quint32 fid : fids)
            PanTurn::centre(m_doc, fid);
        m_doc->setModified();
    }
    m_doc->showReview()->run();
    return true;
}

void App::updateTeachingStatus()
{
    if (m_doc == NULL || m_doc->teachingSettings() == nullptr)
        return;
    updateStageIndicator();
    const TeachingSettings *teach = m_doc->teachingSettings();
    if (m_statusTeachingLabel != nullptr)
    {
        m_statusTeachingLabel->setVisible(teach->enabled());
        m_statusTeachingLabel->setToolTip(tr("Teaching mode: the practice features are on, and real "
                                             "network output is %1. Click for the menu.")
                                          .arg(teach->allowOutput() ? tr("let through") : tr("held")));
    }
    if (!teach->enabled())
    {
        m_teachingNoticeShown = false;
        m_teachingOperateAnswered = false;
    }
    // Operate in a Teaching show: also in the "Not ready" list.
    if (teach->enabled() && m_doc->mode() == Doc::Operate)
        ShowStatus::instance()->setStatus("teaching.operate", ShowStatus::Warning,
                                          tr("Teaching mode is on"),
                                          tr("This show is in Teaching mode. For a real show, turn it off "
                                             "in Settings \342\226\270 Teaching."));
    else
        ShowStatus::instance()->clearStatus("teaching.operate");
    updateWindowTitle();
    updateRigNetworkFooter();
}

void App::showTeachingMenu()
{
    QMenu menu(this);
    menu.setObjectName(QStringLiteral("teachingMenu"));
    menu.setToolTipsVisible(true);
    TeachingSettings *teach = m_doc->teachingSettings();
    menu.addAction(tr("What Teaching Mode Does"), this, []() {
        HelpBrowser::open(QStringLiteral("teaching.md"));
    });
    if (const QUrl handout = teach->handout(); !handout.isEmpty())
    {
        menu.addAction(teach->lesson().isEmpty() ? tr("Lesson Handout")
                                                 : tr("Lesson %1 handout").arg(teach->lesson()),
                       this, [handout]() { QDesktopServices::openUrl(handout); })
            ->setToolTip(handout.toDisplayString());
    }
    /* The PIN opens the higher levels until the show is closed (Q341,
       Q342): from here, rather than a new menu item. */
    const ShowLevel::Level at = ShowLevel::instance()->chosenLevel();
    if (at < ShowLevel::Standard)
        menu.addAction(tr("Unlock Standard…"), this, [this]() { requestLevel(ShowLevel::Standard); })
            ->setObjectName(QStringLiteral("teachingUnlockStandard"));
    if (at < ShowLevel::Advanced)
        menu.addAction(tr("Unlock Advanced…"), this, [this]() { requestLevel(ShowLevel::Advanced); })
            ->setObjectName(QStringLiteral("teachingUnlockAdvanced"));
    menu.addSeparator();
    QAction *settings = menu.addAction(tr("Teaching Settings…"), this,
                                       [this]() { openSettings(QStringLiteral("teaching")); });
    settings->setToolTip(tr("Settings ▸ Teaching: turn Teaching mode off, let real output through"));
    menu.exec(QCursor::pos());
}

void App::noteWebPagesOpened()
{
    m_webPagesUnsaid = !m_noGui && m_doc->webAccess()->isEnabled() && !WebPagesHere::servedFor(m_fileName);
    sayWebPagesStarted();       // the last show's server may be running on for this one
}

void App::sayWebPagesStarted()
{
    const ShowWebAccess *web = m_doc->webAccess();
    FooterBar *bar = qobject_cast<FooterBar *>(statusBar());
    if (!m_webPagesUnsaid || bar == nullptr || !web->isEnabled() || web->state() != ShowWebAccess::Running)
        return;
    m_webPagesUnsaid = false;
    WebPagesHere::remember(m_fileName);
    m_webPagesSaid = tr("This show turned on web pages (Settings ▸ Web Pages). %1").arg(web->reachSentence());
    bar->showProblem(m_webPagesSaid, tr("Turn Off"), [this]() { turnOffWebPages(); });
}

void App::turnOffWebPages()
{
    m_doc->webAccess()->setEnabled(false);
    // Not saved so, it brings them on again next time: said again then.
    WebPagesHere::forget(m_fileName);
    statusBar()->showMessage(tr("Web pages are off. Save the show to keep them off; Settings ▸ Web Pages turns them "
                                "on again."), 12000);
}

void App::showRigNetworkSettings()
{
    // Held, or let out anyway: the picture says where, and has the way out. None set yet: where they go.
    const InputOutputMap *ioMap = m_doc->inputOutputMap();
    const bool byConnection = ioMap->transmitGateStatus().heldByConnection > 0;
    openSettings(ioMap->rigNetworks().isEmpty() && !byConnection ? QStringLiteral("shownetwork")
                                                                : QStringLiteral("network"));
}

void App::showStatusDetails()
{
    if (ShowStatus::instance()->allEntries().isEmpty() && MessageLog::instance()->entries().isEmpty())
        return;
    /* Not modal: opened to read what was said in the middle of a show, it
       must not hold up GO. */
    if (m_statusDetails == nullptr)
    {
        m_statusDetails = new ShowStatusDialog(this);
        m_statusDetails->setAttribute(Qt::WA_DeleteOnClose);
        connect(m_statusDetails, &QObject::destroyed, this, [this]() { m_statusDetails = nullptr; });
    }
    m_statusDetails->show();
    m_statusDetails->raise();
    m_statusDetails->activateWindow();
    MessageLog::instance()->markAllSeen();
}

bool App::rigHasOutputs() const
{
    if (m_doc == NULL || m_doc->inputOutputMap() == NULL)
        return false;
    InputOutputMap *io = m_doc->inputOutputMap();
    for (quint32 u = 0; u < io->universesCount(); u++)
        if (io->outputPatchesCount(u) > 0)
            return true;
    return false;
}

void App::setStatusMessage(const QString& message)
{
    m_statusMessage = message;
    updateStatusBar();
}

void App::clearStatusMessage()
{
    m_statusMessage.clear();
    updateStatusBar();
}

/*****************************************************************************
 * Tips (docs/design/TIPS.md)
 *****************************************************************************/

bool App::tipsBusy() const
{
    if (QApplication::activeModalWidget() != nullptr)
        return true;
    return m_viewNotice != nullptr && m_viewNotice->isVisible();
}

void App::initTips()
{
    Tips *tips = Tips::instance();
    tips->setDoc(m_doc);
    tips->setBusyCheck([this]() { return tipsBusy(); });
    QPointer<App> self(this);
    HelpBrowser::setConversionTour([self]() { return !self.isNull() && self->startConversionTour(); });

    /* View ▸ Tips follows the switch, wherever it was turned. */
    connect(tips, &Tips::activeChanged, this, [this](bool) {
        if (m_viewTipsAction == nullptr)
            return;
        const QSignalBlocker block(m_viewTipsAction);
        m_viewTipsAction->setChecked(Tips::enabled());
    });

    /* Build: the first time it opens (it was a dialog on first run; UX-30). */
    tips->setShowMe(Tips::buildIntro(), [this]() { ProgrammingManager::showGuide(this); });

    /* F1: Show Me is F1's own help, for what is in front. */
    tips->setShowMe(Tips::f1Help(), [this]() { slotHelpContext(); });

    /* A game pad: a light aimed from an encoder bank's Position with no
       game pad connected. */
    if (m_doc->controlMap() != nullptr && m_doc->controlMap()->encoderBank() != nullptr)
    {
        connect(m_doc->controlMap()->encoderBank(), &EncoderBank::adjusted, this,
                [this](int bank, int, int, bool) {
            if (bank != EncoderBank::PositionBank || m_doc->programmer() == nullptr)
                return;
            if (!m_doc->programmer()->focusController().present)
                Tips::instance()->trigger(Tips::gamepadAims());
        });
    }
    // The same from a light's own V-Pot inside a layer (BoardTransport's, not the bank's).
    if (m_doc->programmer() != nullptr && m_doc->programmer()->boardCueEdit() != nullptr)
        connect(m_doc->programmer()->boardCueEdit(), &BoardCueEdit::aimedFromBoard, this, [this]() {
            if (!m_doc->programmer()->focusController().present)
                Tips::instance()->trigger(Tips::gamepadAims());
        });

    /* The Show Tree: a cue deleted by hand (undo), and a cue picked at the
       Student level (its right-click menu, which Show Me opens). */
    if (ShowTreeView *view = ShowTreeView::instance())
    {
        // A target move's Move on the Plot…: the plot, recording in that cue.
        connect(view, &ShowTreeView::moveOnPlot, this, [this](quint32 cueId, quint32 targetId) {
            if (m_doc->showTree()->editedCue() != cueId)
                m_doc->showTree()->pickCue(cueId);
            showContextKeepingPreview(tr("Lighting Studio"));
            Monitor *plot = Monitor::instance();
            if (plot != nullptr && plot->isVisible())   // not when the level hides the tab
                plot->recordTargetMove(targetId);
        });
        connect(view, &ShowTreeView::showOnPlot, this, [this](const QList<quint32> &fixtures) {
            QVariantList ids;
            for (quint32 id : fixtures)
                ids << id;
            reviewJump(this, QStringLiteral("plot"), ids);
        });
        connect(view, &ShowTreeView::deletedByHand, this, []() {
            Tips::instance()->trigger(Tips::undoDelete());
        });
        QPointer<ShowTreeView> v(view);
        connect(view->tree(), &QTreeWidget::itemSelectionChanged, this, [v]() {
            if (!v.isNull() && v->currentKind() == ShowTreeView::CueNode)
                Tips::instance()->trigger(Tips::cueRightClick());
        });
        tips->setShowMe(Tips::cueRightClick(), [v]() {
            if (v.isNull())
                return;
            QTreeWidgetItem *item = v->tree()->currentItem();
            if (item == nullptr)
                return;
            const QRect r = v->tree()->visualItemRect(item);
            emit v->tree()->customContextMenuRequested(QPoint(r.left() + 24, r.center().y()));
        });
    }
}

void App::noteTabSwitch(QWidget *page)
{
    if (page == nullptr)
        return;
    if (qobject_cast<ProgrammingManager *>(page) != nullptr)
        Tips::instance()->trigger(Tips::buildIntro());

    /* The same two tabs, back and forth, 6 times in 2 minutes: Shift-click
       puts one in a window of its own (when that is on). */
    const qint64 now = SteadyClock::ms();
    m_tabSwitches.append(qMakePair(page, now));
    while (!m_tabSwitches.isEmpty() && now - m_tabSwitches.first().second > 2 * 60 * 1000)
        m_tabSwitches.removeFirst();
    while (m_tabSwitches.size() > 6)
        m_tabSwitches.removeFirst();
    if (m_tabSwitches.size() < 6 || !shiftClickBreaksOut())
        return;
    QSet<QWidget *> pages;
    for (const auto &s : m_tabSwitches)
        pages.insert(s.first);
    if (pages.size() == 2 && Tips::instance()->trigger(Tips::tabWindow()))
        m_tabSwitches.clear();
}
