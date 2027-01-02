/*
  Q Light Controller Plus
  app.h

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

#ifndef APP_H
#define APP_H

#include <QMainWindow>
#include <QSet>
#include <QKeySequence>
#include <QApplication>
#include <QString>
#include <QList>
#include <QFile>
#include <QDateTime>
#include <QTimer>
#include <QElapsedTimer>
#include <QIcon>
#include <QPair>
#include <QPalette>
#include <QPointer>
#include <QHash>
#include <functional>

#include "dmxdumpfactoryproperties.h"
#include "qlcfixturedefcache.h"
#include "doc.h"
#include "showcontrol.h"
#include "changejournal.h"
#include "qlcui_export.h"

class QProgressDialog;
class SignalWatcher;
class QSettings;
class QXmlStreamWriter;
class VideoProvider;
class QMessageBox;
class QToolButton;
class QMenu;
class ViewerDock;
class QFileDialog;
class QTabWidget;
class QStatusBar;
class WebAccess;
class QToolBar;
class MainBar;
class ShowControls;
class QPixmap;
class QAction;
class QLabel;
class QSlider;
class App;
class StartupWindow;
struct RecoveryCopy;
class Chaser;
class ShowControl;
class BlindEffects;

/** @addtogroup ui UI
 * @{
 */

#define KXMLQLCWorkspace QStringLiteral("Workspace")

class DetachedContext final : public QMainWindow
{
    Q_OBJECT

public:
    DetachedContext(QWidget *parent) : QMainWindow(parent) {}

protected slots:
    void closeEvent(QCloseEvent *ev) override
    {
        emit closing();
        // avoid the real context to be destroyed !
        setCentralWidget(NULL);
        QMainWindow::closeEvent(ev);
    }

signals:
    void closing();
};

class QLC_UI_EXPORT App final : public QMainWindow
{
    Q_OBJECT
    Q_DISABLE_COPY(App)
    friend class HelpShots;     // sets up views for the help's pictures

    /*********************************************************************
     * Initialization
     *********************************************************************/
public:
    App();
    ~App();
private:
    /** ~App(), just before the show goes: the windows still open on it are
     *  deleted, and nothing it says as it closes reaches this window. */
    void stopShowingTheShow();
public:
    /** @param workspaceFile If non-empty, loaded through the same
     *         StartupWindow used for the rest of boot -- see the comment
     *         on the StartupWindow member -- instead of main() loading it
     *         separately after the main window is already visible. */
    void startup(const QString &workspaceFile = QString());
    void enableOverscan();
    void disableGUI();

    /** If QLC_SHOT_DIR is set, after load schedule a one-shot scenario that
     *  navigates to a UI state and dumps offscreen PNG grabs (for automated UI
     *  eyeballing), then quits. No-op when the env var is unset. */
    void captureScenarioIfRequested();

private:
    void init();
    bool event(QEvent *event) override;
    void closeEvent(QCloseEvent*) override;
    void setActiveWindow(const QString& name);
    /** Open the assisted timecode-offset calibration dialog for the current show. */
    void openTimecodeCalibration();

protected:
    /** Clicking the status-bar MTC chip opens the timecode-bind menu. */
    bool eventFilter(QObject *watched, QEvent *event) override;
    /** The stage chip shortens its cue to the room the footer has. */
    void resizeEvent(QResizeEvent *event) override;
    /** A language change re-words the tabs (Auto re-measures them). */
    void changeEvent(QEvent *event) override;

public slots:
    /** Help > Troubleshooting > Copy Layout Report (LayoutDiagnostics). */
    void copyLayoutReport();
    /** Help > Troubleshooting > Report a Bug: BugReportDialog. */
    void reportBug();

protected:

#if defined(WIN32) || defined(Q_OS_WIN)
    bool nativeEvent(const QByteArray &eventType, void *message, qintptr *result) override;
    void disableTimerResolutionThrottling();
#endif

    /*********************************************************************
     * Tab label mode
     *********************************************************************/
public:
    /** TabAuto (the default) fits the tab strip to the window: full names,
        else short names, else icons only (fitTabLabels()). The other
        toolbars read it as Icons and text. */
    enum TabLabelMode { TabIconAndText = 0, TabIconOnly = 1, TabTextOnly = 2, TabAuto = 3 };
    enum TabFit { TabFitFull = 0, TabFitShort = 1, TabFitIcons = 2 };

    int tabLabelMode() const;
    void setTabLabelMode(int mode);
    void applyTabLabelMode();
    /** The short form of a tab's label (Auto mode, second step). */
    QString tabShortLabel(const QString &label) const;
    /** Auto mode's chosen step now (TabFit); TabFitFull in any other mode. */
    int tabFit() const { return m_tabFit; }

    /** Auto mode: the widest of full / short / icons-only whose tabs all fit
     *  the strip, by the real font metrics and style. Run again on resize,
     *  view switch, detach/reattach and language change. */
    void fitTabLabels();

    /** Switch the main tab strip to whichever tab hosts @p w (no-op if @p w
     *  isn't a direct tab-page widget). Lets a tab's own content navigate
     *  elsewhere in the app — e.g. a Show-timeline clip's double-click
     *  jumping to the Programming tab to edit the look it plays. */
    void switchToTabContaining(QWidget *w);

private:
    int m_tabLabelMode = TabAuto;
    int m_tabFit = TabFitFull;
    bool m_fittingTabs = false;
    bool m_tabsCompact = false;
    QString m_iconStripKey;     // the tabs the window's minimum was measured for
    void setTabsCompact(bool compact);
    QList<QPair<QString, QIcon>> m_tabOriginals; // stored on first tab add

    /*********************************************************************
     * Workspace views (View ▸ Workspace; board Q35/Q36)
     *********************************************************************/
public:
    /** Which tabs the main window shows. Classic QLC+: the stock QLC+ tabs,
     *  in stock order and names; qlcconsole: the qlcconsole workflow
     *  (Functions folded into Build); Everything: every tab. Saved with the
     *  show ("View" on <Workspace>, which older readers ignore). Switching
     *  only shows and hides tabs -- never the show itself. */
    enum WorkspaceView { ClassicView = 0, ConsoleView = 1, EverythingView = 2 };

    WorkspaceView workspaceView() const { return m_workspaceView; }
    /** Show @p view's tabs. @p markModified: the show is modified (the view
     *  is saved with it; it is not an undo step). Hidden tabs keep their
     *  widgets; a view in a window of its own stays in it. */
    void setWorkspaceView(WorkspaceView view, bool markModified = true);
    /** The tab labels @p view shows, in its order. */
    static QStringList workspaceViewTabs(WorkspaceView view);
    /** "classic", "qlcconsole", "everything": as saved. */
    static QString workspaceViewKey(WorkspaceView view);
    static WorkspaceView workspaceViewFromKey(const QString &key, bool *ok = nullptr);
    /** What the View menu calls @p view. */
    static QString workspaceViewName(WorkspaceView view);
    /** Stop All's key (the panic, one ALL OFF path: ShowControl::allOff()).
     *  ⌘⇧Esc on a Mac; never Ctrl+Shift+Esc on Windows, where it opens the
     *  Task Manager (and on Linux desktops that copy it): Ctrl+Shift+Backspace
     *  there. @p mac picks the Mac's; stopAllShortcut() is this computer's. */
    static QKeySequence stopAllShortcut(bool mac);
    static QKeySequence stopAllShortcut();
    /** A show saved without a view: Classic for an old QLC+ show (no Show
     *  Tree, not saved by qlcconsole), else qlcconsole. */
    WorkspaceView defaultViewForLoadedShow() const;
    /** Settings ▸ qlcconsole, "Start new shows in the Classic view": this
     *  computer's, off by default. File ▸ New and the app's start use it;
     *  an opened show keeps its own view. */
    static QString newShowsClassicSettingKey();
    static bool newShowsClassic();
    static void setNewShowsClassic(bool on);
    /** Settings ▸ qlcconsole, "Open the Last Show at Start": this computer's
     *  (workspace/reopenLastShow), off by default. */
    static QString reopenLastShowSettingKey();
    static bool reopenLastShow();
    static void setReopenLastShow(bool on);
    /** The show App::startup() opens: @p cliFile (-o) when given, else --
     *  with the setting on and @p shiftHeld false -- the top of the Open
     *  Recent list (workspace/recent0) if it still exists. Empty = start
     *  empty. A recent file that is gone is named in @p notFound. */
    static QString showToOpenAtStart(const QString &cliFile, const QSettings &settings,
                                     bool shiftHeld, QString *notFound = nullptr);
    /** Why @p path cannot be opened as a show, found before anything is
     *  read, cleared or written: a folder ("“Shows” is a folder, not a
     *  show. Choose a show file (.qlcc or .qxw) inside it."), or nothing
     *  there any more. Empty: it is a file, so open it (a file that is not
     *  a show is loadXML()'s to refuse). */
    static QString showPathRefusal(const QString &path);
    /** Where Open… looks after showPathRefusal(@p path): the folder itself,
     *  or a missing show's folder when that is still there; else empty. */
    static QString showPathOpenFolder(const QString &path);
    /** The view a new show starts in: Classic QLC+ by the preference, else qlcconsole. */
    static WorkspaceView newShowView();
    /** What tab @p label reads as in the current view ("Inputs/Outputs" for
     *  Connections in Classic QLC+); its identity stays @p label. */
    QString tabDisplayLabel(const QString &label) const;
    /** What tab @p label holds, in a person's words ("cue lists, cues and
     *  hits"); empty when its name says it already. Board Q266: "Show Tree"
     *  names the widget's shape, not the job, so the tab's tooltip and its
     *  Window entry say what is in it -- where someone looking for "cues"
     *  looks. No rename, and no new menu item. */
    QString tabAside(const QString &label) const;
    /** The tooltip tab @p label wears: its name in full, plus what is in it
     *  when the name doesn't say ("Show Tree: your cue lists, cues and
     *  hits"). What applyTabLabelMode() sets, so a test can ask for it. */
    QString tabToolTipText(const QString &label) const;
    /** "<track> is in Build: its video won't reach the audience screen",
     *  one per video track kept off it (Show::videoTracksOffScreen(), board
     *  Q444 B), joined; empty when none */
    QString videoTracksOffScreenText() const;
    /** That, as the quiet line above the tabs, once per way into Operate
     *  (the switch, Before the House Opens); nothing when it is empty */
    void noticeVideoTracksOffScreen();
    /** A quiet line above the tabs: @p text, with a button @p buttonText
     *  running @p action when given; × puts it away. */
    void showViewNotice(const QString &text, const QString &buttonText = QString(),
                        const std::function<void()> &action = nullptr,
                        const QString &button2Text = QString(),
                        const std::function<void()> &action2 = nullptr);
    void hideViewNotice();
    /** On the Run tab the notice line lives in the tab's message row
     *  (CueRunner, always there at one height): a notice coming or going
     *  never moves GO or the list under the operator's click
     *  (fix/060-run-tab-stable-layout). Elsewhere it is the line above the
     *  tabs, taking room only while it shows. */
    void keepViewNoticeRoom();
    /** Quitting with a game controller still stuck being opened (the HID
     *  plugin's openingCount()): logged, and one line on the status bar --
     *  the app may not finish quitting until the computer restarts. Never
     *  waits or asks; false when nothing is stuck. */
    bool noteStuckControllersAtQuit();
    /** A device input came or went (InputDeviceNotices): the notice line,
     *  amber while @p warning; a plain one puts itself away after a while. */
    void showInputDeviceNotice(const QString &text, bool warning);
    /** Problem @p id (MessageLog) is the one on the line above the tabs
     *  now; 0: none is. */
    void setNoticeProblem(qint64 id);
    /** After Upgrade This Show… on a Classic show that now has a Show Tree:
     *  offer (once per show) the qlcconsole view. True: offered. */
    bool offerConsoleViewAfterUpgrade();
    /** Save As took the .qxw @p from to the .qlcc @p to: in Classic QLC+,
     *  say so and offer the qlcconsole view. Never switched for them, and
     *  never over a line already up. True: offered. */
    bool noticeSavedAsQlcc(const QString &from, const QString &to);
    /** Classic QLC+ to the qlcconsole view, asked for by the person: the
     *  switch, then once on a computer what changed (ConversionTour). */
    void switchFromClassic();
    /** Show what changed from QLC+ (the Help page's button too). False when
     *  it can't: Classic QLC+, not Design, a list running, a rehearsal. */
    bool startConversionTour();
    bool conversionTourMayShow() const;
    class ConversionTour *conversionTour() const { return m_conversionTour; }
    /** File ▸ Upgrade This Show… (and the Run tab's offer) only while the
     *  show has something to upgrade (ShowConverter::hasUpgradeWork()):
     *  checked again a moment after the show changes, and as File opens. */
    void updateUpgradeAvailable();
    /** P45: in Classic QLC+, a show whose Virtual Console plays Show Tree
     *  content (VirtualConsole::usesShowTree()) says so in the footer, with
     *  a button to the qlcconsole view. Never forced; × puts it away until
     *  the show is next opened. Run on every view change and load. */
    void updateShowTreeNotice();
    /** Q92: the first GO pressed in Design this session (Run tab or Control
     *  ▸ GO) offers Operate in the notice bar. Once a session. With
     *  @a held, the notice says first that GO held the previews (RC8).
     *  True when it offered. */
    bool offerOperateAfterGo(bool held = false);

    /** The one GO path (docs/design/RUN_COMMANDS.md): every run command
     *  from anywhere -- ⌘↩ and its family, the Run tab, a VC Cue Runner,
     *  the pad, the Control Map, a focus-call cue, OSC, MSC -- comes here,
     *  through ShowControl::run() (this is its run handler), and only here
     *  is it guarded before ShowControl::execute() carries it out:
     *  1. ⌘↩ with a focus-call cue armed begins its calls instead;
     *  2. nothing is refused today: Operate's PIN and Teaching lock Design,
     *     not GO (a remote route's "allow remote GO" goes here);
     *  3. RC8, "GO holds previews": a GO, Back, Sub GO or Sub Back that will
     *     play holds the Show Tree, the Workbench, Solo and the editors'
     *     Test plays first (ShowTreeController::takeStageForRun()), so only
     *     the run's values reach the stage; Simple Desk, the VC,
     *     Focus/Refine and the programmer keep running;
     *  4. the console's own routes (ShowControl::isConsoleRoute()) say what
     *     was held, and a GO in Design offers Operate (Q92). */
    bool runCommand(const ShowControl::Request &request, ShowControl::Route route);
    /** The notice runCommand() shows when it held something. */
    static QString heldForRunText();
    /** heldForRunText() in the bar, cleared the moment it stops being true
     *  (preview resumed or moved, the list stopped) or after 8 s. */
    void showHeldNotice(const QString &text);
    void armHeldNotice();
    void expireHeldNotice(bool force = false);
    /** The double-GO guard's window, ms, as it was kept on this computer
     *  before a show kept its own (Settings ▸ This Show; the rules at
     *  ShowControl::run()): ShowControl::defaultGoGuardMs() unless set, 0
     *  is off. Read for a show that has none, and never written. */
    static QString goGuardSettingKey();
    static int goGuardMs();
    /** The Blackout key guard (board Q369), this computer's (Settings ▸
     *  Control Surfaces): BlackoutKeyGuard::defaultMode() unless
     *  set. setBlackoutKeyGuard() keeps it and hands it to the show's
     *  guard (ControlMap::blackoutGuard()). */
    static QString blackoutKeyGuardSettingKey();
    static int blackoutKeyGuard();
    void setBlackoutKeyGuard(int mode);
    /** Blind's tooltip in Design (the mute). */
    static QString blindDesignTip();

    /** The one way a person changes the show's level (View ▸ Workspace's
     *  levels, the footer chip, the notice line's Switch, the Teaching
     *  chip's Unlock; docs/design/WORKSPACE_LEVELS.md, board Q249). Going
     *  up in a Teaching show asks the instructor's PIN once (it then holds
     *  until the show is closed, never saved: Q341, Q342) and raises it for
     *  this session only; anything else sets the level saved in the show.
     *  False when it did not change (a wrong PIN, Cancel). */
    bool requestLevel(int level);
    /** View ▸ Workspace's view items: setWorkspaceView(), except Classic
     *  in a show at the Student level, which asks the PIN in Teaching
     *  (Q344) and then shows QLC+'s tabs in full for this session. The
     *  other two put the show's own tabs and features away, with Back to
     *  Custom in the notice line. */
    void chooseWorkspaceView(WorkspaceView view);
    /** Custom… is the ticked item: the show has tabs of its own, or a
     *  feature off, and the view isn't Classic (which shows neither). */
    bool workspaceIsCustom() const;
    /** The tabs the level hides now (Build, Functions, Simple Desk and the
     *  Timeline at Student), by label. */
    QStringList levelHiddenTabs() const;
    /** The notice line's offer: @p text, with Switch to @p level. */
    void offerLevelSwitch(int level, const QString &text);
    /** RC8: as a show opens, when any fixture is drawn from the show's own
     *  copy of a definition that differs from this computer's (and was not
     *  dealt with), say so once in the notice bar, with Review… -- never
     *  switch by itself. True when it said so. */
    bool noticeDifferingDefinitions();
    /** That line is Design's: put away as Operate starts, back after it. */
    void putAwayFilesNotice();
    /** The line now up is noticeDifferingDefinitions()'s and gives its place
     *  to another: it comes back after. False: it isn't. */
    bool oweFilesNotice();
    /** A show whose cues were edited on the web was rebuilt as it opened
     *  (ShowTreeController::rebuildWebEdits()), or, from a damaged file,
     *  was not: said once in the notice bar -- after the notice already
     *  there, when one is (m_webNoticePending). True when there was
     *  something to say. */
    bool noticeWebEditsRebuilt();
    /** The tr() texts of that notice: rebuilt, and not rebuilt. */
    static QString webEditsRebuiltText();
    static QString webEditsNotRebuiltText();
    /** After a show is opened: not modified -- unless its web edits were
     *  rebuilt as it opened, which the file does not hold yet. */
    void settleOpenedShow();

private:
    /** The current view's tabs, in order, with Functions in or out by
     *  setFunctionsWindowShown(). */
    QStringList effectiveViewTabs() const;
    /** Language-independent names of Everything's tabs, as a show stores them. */
    static QStringList tabKeys();
    /** Run and Connections can't be hidden (Q262). */
    static bool tabIsRequired(const QString &label);
    void closeOpenedTab(int index);
    /** The show has tabs of its own or a feature off, whatever the view. */
    bool showHasOwnWorkspace() const;
    /** The Tabs & Features window (Q262, Q293). False when it was cancelled,
     *  or put the defaults back. */
    bool slotChooseTabs();
    /** The show's own tabs and features, put away by picking a stock view
     *  (from @p view), until the show is custom again or another is opened. */
    void putCustomAway(WorkspaceView view);
    void bringCustomBack();
    /** The level (ShowLevel) put on the window: the tabs, the bound menu
     *  items and their More lines, the Window menu's More Tabs line, the
     *  level items and the footer chip. Run on every level change. */
    void applyShowLevel();
    /** A show at the Student level in Classic QLC+ switches to the
     *  qlcconsole view and offers Back to Classic QLC+ (Q344). */
    bool enforceStudentView();
    void updateLevelActions();
    void updateLevelChip();
    /** The footer level chip's menu: the three levels, and the help. */
    void showLevelMenu();
    /** The show's features (ShowFeatures) put on the window: chips, menu
     *  items, and the tabs' own surfaces told to look again. */
    void applyShowFeatures();
    /** The four optional chips shown or hidden by footerChipWanted(). */
    void applyFooterChips();
    /** Put the tab bar in step with the view: its tabs in its order, the
     *  rest put away (or left in their own windows). */
    void applyWorkspaceTabs();
    /** Classic QLC+ looks like QLC+ (Q78): its main toolbar, the stock
     *  Fixtures and Functions toolbars, and a footer of the mode, the Grand
     *  Master and Ready only. Run on every view change. */
    void applyClassicChrome();
    /** Whether @p label is a tab of the current view. */
    bool tabInView(const QString &label) const;
    /** Going to Operate or Rehearsal leaves the tab in front where it is.
     *  After a crash, with another tab in front, a notice says which cue the
     *  show was on and offers the Run tab, where it can be loaded. A show that
     *  stopped while it ran opens on Run, in Design, with that notice. */
    void pointToCueResume();
    /** That notice goes once the offer has, or the Run tab is in front. */
    void dropResumeNotice();
    bool m_recovering = false;              //!< loadShowFile() is opening the unsaved changes
    QString m_resumeNotice;                 //!< its words while it may show
    /** The page in front has the keyboard once a show opens, the mode changes
     *  or a tab comes forward -- never the footer (its Grand Master took it,
     *  and Down dimmed the rig), the bar over the pages, or a page that does
     *  not show. A page's first time, its list has it, not the first button or box
     *  on it. Where the person put it stays. */
    void keepKeyboardOnPage();
    /** The same once what is going on now is done (a dialog closing, a load). */
    void keepKeyboardOnPageSoon();
    bool m_keyboardPlaced = false;          //!< the window has been in front once
public:
    /** The show's own tab set, empty for the view's default (View ▸
     *  Workspace ▸ Custom…). */
    QStringList customTabs() const;
    void setCustomTabs(const QStringList &tabs, bool markModified = true);
private:
    /** Where @p label goes in the tab bar now: after the docked tabs that
     *  come before it in the current view. */
    int tabInsertIndex(const QString &label) const;
    /** The widget for tab @p label, wherever it is (tab, window, put away). */
    QWidget *contextWidget(const QString &label) const;
    void updateWorkspaceViewActions();

    WorkspaceView m_workspaceView = ConsoleView;
    QString m_loadedCreator;                   ///< <Creator><Name> of the show loaded
    bool m_upgradeOfferMade = false;           ///< offerConsoleViewAfterUpgrade(), per show
    QList<QAction *> m_workspaceViewActions;   ///< View ▸ Workspace
    QList<QAction *> m_levelActions;           ///< View ▸ Workspace's levels
    QAction *m_windowMoreTabs = nullptr;       ///< Window ▸ More Tabs at Standard…
    bool m_classicAllowed = false;             ///< Back to Classic QLC+ chosen at Student, this show
    int m_levelSaveOverride = -1;              ///< Make Student Handout's level, while it writes
    QWidget *m_viewNotice = nullptr;
    qint64 m_noticeProblem = 0;             //!< setNoticeProblem()
    class QWidget *m_statusDetails = nullptr;   //!< showStatusDetails()'s window
    /** Board Q419 C: the show was read, or last saved, with the newer root
     *  (older builds refuse it); the first save that moves it there says so */
    bool m_showRootNew = false;
    /** Q421 B: the "0.5.2 and older play its hazards ungated" warning was
     *  given this session */
    bool m_ungatedWarned = false;
    /** Why the last loadXML(fileName) refused the file (a newer release's) */
    QString m_loadRefusal;
    /** The show's root element and its attributes: "ShowWorkspace" with a
     *  MinVersion when OutputRuleKeeper::hazardsOlderBuildsCannotHonour()
     *  names any (true), else "Workspace" */
    bool writeShowRoot(class QXmlStreamWriter &doc) const;
    /** The root's other attributes: the window and view it is shown in, its
     *  tabs, the features turned off, its level */
    void writeShowAttributes(class QXmlStreamWriter &doc) const;
    /** Why a show is on the newer root, in a few words */
    QString newRootReason() const;
    /** A show for a newer release (QLCFile::showLoadRefusal()): said and
     *  true, before anything is cleared */
    bool refuseNewerShow(const QString &fileName);
    /** showPathRefusal() said -- a message box offering Open… in
     *  showPathOpenFolder(), or a warning in the log with no GUI -- and
     *  true; the show on the desk stays as it is */
    bool refuseShowPath(const QString &path);
    /** File ▸ Open, starting once in @p folder (Open… after a refusal) */
    void openShowIn(const QString &folder);
    /** The folder the next File ▸ Open starts in, once; empty: the working
     *  folder, with the open show selected */
    QString m_openStartsIn;
    /** startup()'s open of @p file (-o, or the last show): its autosave
     *  offered, then loaded; a folder or a missing file is refused before
     *  any of that, said in the bar above the tabs with Open… there */
    void openShowAtStart(const QString &file);
    class QLabel *m_viewNoticeText = nullptr;
    /** noticeDifferingDefinitions() has a line to say, back in Design */
    bool m_filesNoticeOwed = false;
    class QPushButton *m_viewNoticeButton = nullptr;
    std::function<void()> m_viewNoticeAction;
    class QPushButton *m_viewNoticeButton2 = nullptr;
    std::function<void()> m_viewNoticeAction2;
    /** noticeWebEditsRebuilt()'s text, waiting for the notice in the bar
     *  to be closed; empty: none waits. */
    QString m_webNoticePending;
    QString m_heldNoticeText;                  ///< the held-preview notice in the bar; empty: none
    quint32 m_heldNoticeCue = 0;               ///< the cue it was about
    class InputDeviceNotices *m_inputNotices = nullptr;

    /*********************************************************************
     * Show controls placement (MainBar)
     *********************************************************************/
public:
    /** Where Stop all / Blackout / Blind / Design|Operate sit: in the one
     *  top bar beside the current tab's own tools (the default), or in the
     *  status bar, leaving the top to the tab's tools alone. */
    enum ShowControlsPlacement { ShowControlsInTopBar = 0, ShowControlsInStatusBar = 1 };

    int showControlsPlacement() const { return m_showControlsPlacement; }
    /** Saved, and applied at once (no restart) */
    void setShowControlsPlacement(int placement);
    static QString showControlsPlacementKey();

private:
    void applyShowControlsPlacement();

    int m_showControlsPlacement = ShowControlsInTopBar;

    /*********************************************************************
     * Backstage color theme
     *********************************************************************/
public:
    enum Theme { ThemeDefault = 0, ThemeTan = 1, ThemeBlue = 2,
                 ThemeQLCOriginal = 3, ThemeRedShift = 4, ThemeVSCodeDark = 5 };

    int theme() const;
    void setTheme(int theme);
    /** Settings ▸ Appearance ▸ Always show scroll bars (this computer's,
     *  workspace/alwaysShowScrollBars): AppUtil::setAlwaysShowScrollBars(),
     *  then the theme again over the new style. */
    bool alwaysShowScrollBars() const;
    void setAlwaysShowScrollBars(bool on);
    void applyTheme();
    /** The palette @p theme gives, built on @p base (the native one for
     *  ThemeDefault) -- what applyTheme() sets; a test renders with it. */
    static QPalette themePalette(int theme, const QPalette &base);
    /** The tooltips' palette for a theme's @p themed one: a solid panel of
     *  the page's family with text at 7:1 or better (the theme's own colours
     *  when they are), never macOS's translucent wash with black text. */
    static QPalette toolTipPalette(const QPalette &themed);
    /** Every theme and its name, in the order Settings ▸ Appearance lists them. */
    static QList<QPair<int, QString> > themeChoices();

    /** The footer's optional chips, each shown or hidden for this computer
     *  (QSettings workspace/showFooter*): set in View ▸ Footer;
     *  a right-click on the chip hides it (footerItemMenu()). */
    enum FooterChip { FooterLoad, FooterPower, FooterGrandMaster, FooterSpeedMasters };
    bool footerChipShown(FooterChip chip) const;
    void setFooterChipShown(FooterChip chip, bool on);
    /** The show's feature behind a chip (board Q293): off, the chip is not
     *  shown whatever this computer's setting. */
    static int footerChipFeature(FooterChip chip);
    /** Shown on this computer and its feature on for the open show. */
    bool footerChipWanted(FooterChip chip) const;
    /** The Load chip, clicked: the heaviest running functions (measured while open) */
    void showLoadBreakdown();
    /** The id of the footer item (its chip or icon) at @p pos on the
     *  status bar; empty for the bare footer. */
    QString footerItemAt(const QPoint &pos) const;
    /** A footer item's right-click: its own actions (Review, the control
     *  surfaces), then Hide; a safety chip says it can't be hidden. Opened
     *  at @p globalPos when @p exec. Null for no such item. */
    class QMenu *footerItemMenu(const QString &id, const QPoint &globalPos, bool exec = true);
    /** The speed masters' beat (SpeedMastersFooter's settings) read again. */
    void reloadFooterBeatOptions();

    /** View ▸ Footer: every chip by its FooterIcons id, shown or hidden for
     *  this computer (QSettings footer/hidden; the four optional chips keep
     *  their own keys). A safety chip (FooterIcons::Entry::locked) is never
     *  hidden. */
    bool footerShown(const QString &id) const;
    bool setFooterShown(const QString &id, bool shown);
    /** Every chip as it was shipped. */
    void resetFooter();
    /** The chip widget behind @p id and its icon. */
    QWidget *footerChip(const QString &id) const;
    class FooterBadge *footerBadge(const QString &id) const;
    /** The View ▸ Footer submenu (its items are made as it opens). */
    class QMenu *footerMenu() const { return m_footerMenu; }
    /** (Re)make the submenu's items; as it opens, and a test. */
    void populateFooterMenu();
    /** Fit the footer at once (a test; it is otherwise queued). */
    void fitFooterNow() { fitStatusBar(); }

    /** Tips (docs/design/TIPS.md): the footer's tip chip, and View ▸ Tips,
     *  this computer's switch (the same as Settings ▸ Appearance ▸ Tips). */
    class TipChip *tipChip() const { return m_tipChip; }
    QAction *viewTipsAction() const { return m_viewTipsAction; }
    /** Wire the tips' triggers and Show Me, once the tabs and menus exist. */
    void initTips();
    /** A tab came to the front (@p page): the tab-window tip watches for
     *  the same two tabs swapped back and forth (6 times in 2 minutes). */
    void noteTabSwitch(QWidget *page);
    /** True while a dialog or a notice is up: no tip then. */
    bool tipsBusy() const;

private:
    int m_theme = ThemeDefault;
    // Captured once, before any theme is ever applied (QApplication always
    // exists by the time App is constructed — see main.cpp), so selecting
    // "Default" can restore the true native palette exactly.
    QPalette m_defaultPalette = qApp->palette();
    /** macOS changed its appearance since: read it again for the Default theme. */
    bool m_defaultPaletteStale = false;

private:
    QTabWidget* m_tab;
    QDir m_workingDirectory;
    bool m_overscan;
    bool m_noGui;

    /*********************************************************************
     * Progress dialog
     *********************************************************************/
public:
    /** Re-check whether every patched universe can actually reach its output,
        and update the footer indicator. Cheap; safe to call after any load or
        re-patch. */
    void updateOutputReadiness();

    /** Re-read @p file's physical properties into the loaded definitions
     *  from it, whenever it changes on disk from now on -- a definition
     *  opened from the footer's "declare no light output" to set its lumens
     *  takes effect when it is saved, show still open. */
    void watchDefinition(const QString &file);
private:
    class QFileSystemWatcher *m_definitionWatcher = nullptr;
    /** The user's fixture folder: a type made while the app runs is loaded
     *  (QLCFixtureDefCache::loadNew()), so it can be added at once. */
    class QFileSystemWatcher *m_definitionFolderWatcher = nullptr;
    void watchDefinitionFolder();
    bool m_definitionFolderRead = false;    ///< a read of it is already on its way
public:

    /** Busy dialog shown while a workspace is being read outside of boot
        (File > Open, a recent file, autosave recovery) -- the main window
        is already visible then, which is exactly when a large workspace
        looks like a hang. A no-op (routes into StartupWindow instead) when
        called during App::startup()'s own workspaceFile load, so callers
        don't need to know which case they're in. */
    void createLoadProgressDialog(const QString& fileName);
    void destroyLoadProgressDialog();

public slots:
    /** Drives createLoadProgressDialog()'s dialog (or, during boot,
        StartupWindow) from Doc::loadProgress(). */
    void slotLoadProgress(const QString& stage, int count);

private:
    QProgressDialog* m_loadProgressDialog;

    /** Owns the whole visible boot sequence: App::init()'s engine/plugin/UI
        build, and -- when App::startup() was given a workspaceFile --
        that file's load too, so a -o launch never shows more than this one
        window before the fully-loaded main window appears. NULL once
        startup() returns; every startup-time step guards on that so the
        same code path works when App::init() is called directly (as the
        autosave test does) with no StartupWindow at all. */
    StartupWindow* m_startupWindow;

    /*********************************************************************
     * Doc
     *********************************************************************/
public:
    void clearDocument();

    /** Show the stage in the person's unit (Settings -> Units): metres for
     *  mm/cm/m, feet for in/ft. After a show loads (@a fromShow: the first
     *  show ever opened may seed an unset preference from its own grid unit),
     *  after New, and when the preference changes. */
    void applyUnitPreference(bool fromShow);

    Doc *doc();
    /** Show control's OSC listener and settings (QLab). */
    class ShowControlListener *showControlListener() const { return m_showControlListener; }
    /** Open Connections ▸ Devices at its Show control & sync rows. */
    void showShowControlSettings();

    /** Settings (⌘,) on page @p page (AppSettings::pageIds()); empty: the
     *  page last looked at. Waited for in Design; in Operate it opens beside
     *  the console, never over the GO, and is returned. */
    class AppSettings *openSettings(const QString &page = QString(), QWidget *parent = nullptr);

    /** A show from a file opened: when it turns on web pages and this
     *  computer hasn't served them for it before (WebPagesHere), that is
     *  said in the footer once they run, with a button to turn them off
     *  (the owner, 2026-12-29) */
    void noteWebPagesOpened();
    /** Say it, if it is still to be said and the web pages run */
    void sayWebPagesStarted();
    void turnOffWebPages();
    /** Still to be said, for the show open now */
    bool m_webPagesUnsaid = false;
    /** What was said; over with the show, or once they are off */
    QString m_webPagesSaid;

    /** Open Settings at the network picture, or at the show's networks when
     *  it has none (the rig network footer chip's click). */
    void showRigNetworkSettings();

    /** The QSettings key of the connections this computer sends no DMX on
     *  (InputOutputMap::setConnectionsOff()): their names, none by default */
    static QString connectionsOffSettingKey();
    /** Keep them, and hold or let go what is sent there */
    void setConnectionsOff(const QStringList &interfaces);

    /** The rig network footer chip's text for @a st, and whether it is the
     *  red kind (@a alarm) -- empty when there is nothing to say. */
    static QString rigNetworkFooterText(const InputOutputMap::TransmitGateStatus &st,
                                        bool *alarm = nullptr);

private slots:
    void slotDocModified(bool state);
    void slotDocAutosave();
    void slotUniverseWritten(quint32 idx, const QByteArray& ua);
    /** Re-run updateWindowTitle() when the active tab changes, so the title
     *  bar's tab name stays current. */
    void slotTabChanged(int index);

private:
    /** Rebuild and apply the main window's title: app name, showfile name
     *  (or "New Workspace"), a modified-state "*", and the active tab's
     *  name — so the title bar always identifies both the open file and
     *  which tab is showing, even before any edit has happened. */
    void updateWindowTitle();
    /** The title every window starts with: APPNAME, and a bench build's name */
    static QString appTitle();

private:
    void initDoc();
    /** Connections, just made: what listens for other apps (made with the show,
     *  before any tab), and where its pages' buttons go. */
    void connectConnectionsTab();

private:
    class ShowControlListener *m_showControlListener = nullptr;
    class LiveInputListener *m_liveInputListener = nullptr;
    Doc* m_doc;

    /** Device-agnostic control-surface engine + the PMJ Black 1 overlay
     *  (docs/design/CONTROL_SURFACE_DESIGN.md). Parented to `this`, no manual cleanup
     *  needed. Constructed at the end of initDoc(), once Doc's I/O map is
     *  fully ready. */
    class ControlSurfaceEngine* m_controlSurfaceEngine = nullptr;
    class PMJOverlay* m_pmjOverlay = nullptr;

    /*********************************************************************
     * Main operating mode
     *********************************************************************/
public:
    void enableKioskMode();
    void createKioskCloseButton(const QRect& rect);

public:
    /** Operate without asking about Teaching mode: a start (-p, Open in
     *  Operate) nobody is there to answer for. */
    void startInOperate();
    /** Whether the Operate switch offers Before the House Opens first
     *  (Q441). On in the app; a test that drives Operate through the App
     *  for something else turns it off for its run. */
    static void setPreshowOfferEnabled(bool on);
    static bool preshowOfferEnabled();

public slots:
    void slotModeOperate();
    void slotModeDesign();
    /** A person's way back to Design (the mode button, the menu, Ctrl+F12,
     *  the patch lock's button, a board's Design / Operate key): leaving
     *  Operate always asks first (bench XT25, 0.7), then slotModeDesign(). A running show
     *  asks there (Keep Running / Stop the Show and Edit), a show set
     *  to ask for its PIN there (locksDesign()) asks for that: one question, never two. */
    void slotModeDesignAsked();
    void slotModeToggle();
    /** Rehearsal mode (docs/design/REHEARSAL_MODE.md B): the show runs as
     *  in Operate with the lock off. From Design: the questions going live
     *  asks (programmer edits, Teaching), not Before the House Opens; from
     *  Operate: the show's PIN if Design asks for it. */
    void slotModeRehearsal();
    /** The web page's Design / Operate toggle: as slotModeToggle(), without
        Teaching's question on the console (any PIN the show has is
        asked for on the console). */
    void slotModeToggleFromWeb();
    void slotModeChanged(Doc::Mode mode);
    /** Rehearsal mode on or off: Doc::mode() stays Operate between the two,
     *  so what going to Operate does is done here (Blind off, what to know). */
    void slotRehearsalModeChanged(bool on);

    /*********************************************************************
     * Actions and toolbar
     *********************************************************************/
private:
    void initActions();
    void initToolBar();
    /** Build the native (macOS top-of-screen) menu bar: File/View/Control/Help.
     *  About/Preferences/Quit are relocated to the application menu by Qt via
     *  their QAction::menuRole on macOS. */
    void initMenuBar();
    bool handleFileError(QFile::FileError error, const QString &fileName = QString());
    /** Asks "Save the changes to PadBench?" with Save, Don't Save and Cancel
     *  when there is something to save. True: saved, or not wanted -- go on
     *  with @p title (what was asked for: Close, Open Show). */
    bool saveModifiedDoc(const QString &title);

    /** Put what is typed in the field with the keyboard, and not left yet,
     *  into the show, before the show is saved or asked about: Save wrote it
     *  without that and said Saved. The field keeps the keyboard. */
    void commitTyping();
    /** Why the show stays unsaved after a Save (H3: a venue copy's kept
     *  hazard protections the venues file could not take); empty: none */
    QString venuePinsOwedReason() const;
    /** The close / open prompt's words, with that reason when there is one */
    QString closePromptMessage(const QString &message) const;

    /** Load @p fileName into a new, throwaway Doc (not m_doc) for File >
     *  Import to pick items from. Returns NULL and sets @p error on
     *  failure; caller owns the returned Doc on success. */
    Doc *loadScratchDoc(const QString &fileName, QString &error);

    /** File > Import of an ETC Eos show (@p asciiPath, its USITT ASCII
     *  export): the EosImportWizard, the usual picker and merge, then the
     *  cue lists into the Show Tree (docs/design/EOS_IMPORT_DESIGN.md). */
    void importEosShow(const QString &asciiPath);
    /** File > Import of another show's universes and I/O setup: the
     *  ConfigImportDialog form, then the `import_config` operation as one
     *  undo step (docs/design/AI_ASSIST.md section 5b). */
    void importConfigFile(const QString &path);
    /** File > Import's report: the merge, with @p before as its details
     *  (what an Eos file held) and @p after appended (the Show Tree). */
    void showImportSummary(const class QxwImportResult &result, const QStringList &before = QStringList(),
                           const QStringList &after = QStringList());
    /** File ▸ Import ▸ Workspace: a .qxw/.qlcc's fixtures, groups,
     *  functions and palettes, picked in ImportSelectionDialog and merged
     *  into the current show (QxwImporter). */
    void importWorkspaceFile(const QString &path);
    /** File ▸ Import ▸ Fixtures List: a Fixture Manager export (.qxfl),
     *  its fixtures and groups added to the current show. */
    void importFixtureListFile(const QString &path);

public:
    /** One entry of File ▸ Import: a kind of file the app can bring into
     *  the open show. importSources() is the whole table -- the submenu,
     *  its sections, each entry's file dialog filters and "Any Supported
     *  File…"'s dispatch by extension all come from it, so a new source
     *  (QLab is the next one expected, see docs/design/EOS_IMPORT_DESIGN.md) is one
     *  more row there and one handler. List only importers that work. */
    struct ImportSource
    {
        QString key;            ///< the action's objectName is "fileImport_<key>"
        QString section;        ///< the submenu section it sits under
        QString label;          ///< the menu item
        QString title;          ///< its file dialog's title
        QString tip;
        QString icon;           ///< resource path; empty for none
        QStringList filters;    ///< the file dialog's name filters, its own first
        QStringList extensions; ///< ".qxw"...: what "Any Supported File…" matches
        void (App::*handler)(const QString &path);
    };
    QList<ImportSource> importSources() const;
    /** "Any Supported File…": the source whose extension @p path has (a
     *  workspace when none does, as the one Import did), then its handler. */
    void importFile(const QString &path);
    /** File ▸ Import ▸ (submenu). */
    QMenu *fileImportMenu() const { return m_fileImportMenu; }

    /** Test seams. A picker replaces the import file dialog (returns the
     *  path, or empty for Cancel); a run hook replaces calling the source's
     *  handler (it gets the source's key and the path). */
    typedef std::function<QString(const QString &title, const QStringList &filters)> ImportFilePicker;
    typedef std::function<void(const QString &key, const QString &path)> ImportRunHook;
    void setImportFilePicker(ImportFilePicker picker) { m_importFilePicker = picker; }
    void setImportRunHook(ImportRunHook hook) { m_importRunHook = hook; }

private:
    void populateImportMenu(QMenu *menu);
    QString pickImportFile(const QString &title, const QStringList &filters);
    void runImport(const ImportSource &source, const QString &path);
    QMenu *m_fileImportMenu = nullptr;
    ImportFilePicker m_importFilePicker;
    ImportRunHook m_importRunHook;

public:
    /** A show to start from (File ▸ New from Template). */
    struct ShowTemplate
    {
        QString title;      //!< "Show-choir stage (classroom)"
        QString resource;   //!< ":/templates/ShowChoir-Classroom.qlcc"
        QString toolTip;
    };
    static QList<ShowTemplate> showTemplates();
    /** Save As: ⇧⌘S / Ctrl+Shift+S on every platform (Windows has no
     *  standard one). */
    static QKeySequence saveAsShortcut();
    /** Quit: ⌘Q / Ctrl+Q on every platform (Windows has no standard one). */
    static QKeySequence quitShortcut();
    /** "Undo Cue Change (⌘Z)" (macOS) or "Undo Cue Change<tab>Ctrl+Z":
     *  the keys a tab handles itself, shown in a menu item that doesn't bind
     *  them (so they never fire twice). Every binding, " / " between. */
    static QString menuTextWithKeys(const QString &text, QKeySequence::StandardKey key);
    /** "Settings…" in the macOS application menu too (Qt titles that item
     *  itself); once per run. */
    static void installSettingsTitle();
    /** A new, untitled show that starts as @p resource holds it: asks to
     *  save the open one first (false on Cancel, or when it can't be read).
     *  Save asks for a name, so the template itself is never written. Opens
     *  on the Lighting Studio, with what was made and what to do next. */
    bool newFromTemplate(const QString &resource);
    /** The show's Hazards & Crew window at @p page (ShowSettingsDialog::
     *  Page): who watches what, the crew's stations and their phones, taken
     *  whole on OK. Read-only, beside the console, in Operate. */
    void openShowSettings(int page, QWidget *parent = nullptr);
public:
    /** Make Student Handout…: asks for its options, writes it and says where
     *  it is. */
    void makeStudentHandout(QWidget *parent);
    /** The tabs of the window now, in order, by the names on them. */
    QStringList tabsShown() const;
    /** View ▸ Workspace ▸ Custom…: slotChooseTabs(), on the show's own set
     *  even after a stock view was picked over it. */
    void chooseCustomWorkspace();
    /** This show's features off (ShowFeatures), saved with it. Venues off
     *  with one applied asks first; false when that was cancelled. */
    bool setFeaturesOff(const QSet<int> &off, QWidget *parent);
    /** Put the show back to the state Make Student Handout wrote into it. */
    void resetToHandout();
    /** Make Student Handout: write a copy of the show for students (Teaching
     *  on, the PIN, practice venues left out). The open show, its file name
     *  and its settings are untouched. False, with @p why, on failure. */
    bool writeStudentHandout(const struct HandoutOptions &options, QString *why = nullptr);
    /** The Teaching chip, tool-tip and the title: what the show's Teaching
     *  settings say (docs/features/teaching.md). */
    void updateTeachingStatus();
    /** Control ▸ Live Edit's actions: on in Operate unless the show's PIN
     *  locks Design. Follows the mode and the lock. */
    void updateLiveEditActions();
    /** The Review chip (docs/features/show-review.md): "Review · 2 ⛔ 5 ⚠"
     *  from Show Review's last run, grey "Reviewed" when nothing is open. */
    void updateReviewStatus();
    /** The footer Review chip's right-click: the open warnings' answers
     *  (ShowReviewMarker). Shown at @a globalPos when @a exec; the menu
     *  deletes itself on close. */
    QMenu *showReviewChipMenu(const QPoint &globalPos, bool exec = true);
    QLabel *reviewChip() const { return m_statusReviewLabel; }
    /** The follow spot's chip: "Follow: AT-Spots ← ES-Witch · moving"
     *  while one is on (a cue playing it or the Workbench's), hidden
     *  otherwise (docs/features/stage-targets.md). */
    QLabel *followChip() const { return m_statusFollowLabel; }
    /** The footer chip "Testing channels: N held" (Connections' Test mode);
     *  hidden while Test is off. */
    QToolButton *testChannelsChip() const { return m_statusTestChip; }
    QToolButton *simpleDeskChip() const { return m_statusSimpleDeskChip; }
    /** The footer's chip for this computer's desk (DeskChip). */
    class DeskChip *deskChip() const { return m_statusDeskChip; }
    class SurfaceChips *surfaceChips() const { return m_statusSurfaceChips; }
    class EditLiveChip *editLiveChip() const { return m_statusEditLive; }
    /** The game controller's role, beside it: "Pad: Run", "Pad: ARMED",
     *  "Pad: Walk" while the Run role is on (as the Run tab's Pad: button
     *  says), hidden in Tools (docs/features/show-control.md). */
    QLabel *padRoleChip() const { return m_statusPadRoleLabel; }
    /** Show Review's Fix: a finding's jump kind and ids to the view it is
     *  fixed in (a Show Tree cue, Functions, Fixtures, the plot, Build). */
    bool reviewJump(QWidget *parent, const QString &jump, const QVariantList &data);
    /** MOV-14's fix ("panturn"): Centre the pan on the stage for those
     *  heads, after saying what changes (one undo step). */
    bool centrePansFromReview(QWidget *parent, const QVariantList &data);
private:
    /** The Teaching chip's menu */
    void showTeachingMenu();

public:
    /** What ⌘N makes in a place, and the doing of it. */
    struct NewThing
    {
        QString label;                  ///< "New Cue After 0.0.3" (empty: nothing now)
        std::function<void()> make;
        QString whyNot;                 ///< Said in the status bar when there is nothing
    };
    /** ⌘N where you are: the tab (or its own window) with the focus, else
     *  the tab in front. Each tab's main New: a universe, a fixture, a cue,
     *  a track... Never a new show: that is ⇧⌘N everywhere. */
    NewThing newThing() const;
    /** ⌘N / Ctrl+N and ⇧⌘N / Ctrl+Shift+N. */
    static QKeySequence newThingShortcut();
    static QKeySequence newShowShortcut();

public slots:
    /** ⌘N: make newThing(), or say why there is nothing to make. */
    void slotNewThing();
    /** File ▸ New (⇧⌘N): slotFileNew(), but a show that is open is never
     *  closed without asking, saved or not. */
    void slotFileNewAsking();
    bool slotFileNew();
    QFile::FileError slotFileOpen();
    /** File ▸ Import ▸ Any Supported File…: one dialog for every source,
     *  dispatched by extension (importFile()). Imports merge into the
     *  CURRENT document (unlike Open, which replaces it). */
    void slotFileImport();
    QFile::FileError slotFileSave();
    QFile::FileError slotFileSaveAs();
    /** File → Collect for Transfer…: the show as a .qlcc in a folder of its
     *  own, with Fixtures/, EffectScripts/, RGBScripts/ and HeadLayouts/
     *  beside it (docs/design/SHOW_EMBEDDING_DESIGN.md §6). */
    void slotFileCollectForTransfer();

    void slotControlMonitor();
    /** View ▸ DMX Monitor (Classic's toolbar too): QLC+ 4's Monitor, the
     *  channels and values of a universe's fixtures, in its own window. */
    void slotDmxMonitor();
    /** View ▸ Full Screen (Ctrl+F11; ⌃⌘F on macOS), as QLC+ 4 had it:
     *  full screen, or back to how the window was. */
    void slotControlFullScreen();
    /** The -f command-line flag: full screen, or with @p usingGeometry
     *  ("-f resize") the window made the first screen's size. */
    void slotControlFullScreen(bool usingGeometry);
    /** Open the rig overview (View menu). Delegates to the Monitor, which owns
     *  the window, so the menu and the studio footer share one instance. */
    void slotRigOverview();
    /** Focus mode: Monitor::openFocusMode(). */
    void slotFocusMode();
    /** The footer's "Unsaved changes": what changed since the last save. */
    void slotShowUnsavedChanges();
    void slotUnsavedJump(const ChangeJournal::Subject &subject);
    void slotAddressTool();
    void slotControlBlackout();
    /** Toggle global Blind (output inhibit) from the main toolbar. */
    void slotControlBlind(bool checked);
    /** The Blind button pressed (a control surface's too): one rule -- a
     *  mute in Design, the Blind view in Operate (slotControlBlind()) */
    void toggleBlind();
    void slotBlackoutChanged(bool state);
    /** Show/hide the global Blind (output-inhibited) status-bar chip. */
    void slotOutputInhibitedChanged(bool state);
public:
    /** Live / blind (docs/design/LIVE_BLIND.md). In Operate, Blind is a
     *  view: the rig views (the plot, the studio, every fixture picture)
     *  show the look in edit -- the Show Tree's cue -- while the stage
     *  plays the run. Nothing on the wire changes. Off: they show the
     *  stage (Live). */
    bool blindView() const { return m_blindView; }
    void setBlindView(bool on);
private:
    /** Blind's colour on the footer and its caption: Design's mute or
     *  Operate's view. */
    void updateBlindLook();
    /** Feed the fixtures the look in edit (Blind view on). */
    void refreshBlindView();
    /** The look in edit's levels with its effects' frame over them, to
     *  the fixtures. */
    void pushBlindLevels();
    /** Its effects run while the view is on, the cue has one and the
     *  window shows; paused otherwise. */
    void updateBlindMotion();
    /** One frame of them, on the view's own clock. */
    void blindMotionTick();
    bool m_blindView = false;
    /** The footer's sheet as last applied (updateBlindLook()). */
    QString m_footerSheet;
    QTimer *m_blindViewTimer = nullptr;
    /** The cue in edit's effects, off the stage (engine/src/blindeffects.h). */
    BlindEffects *m_blindEffects = nullptr;
    /** Which cue each list was on, for the Run tab's offer after a crash
     *  (engine/src/cueresume.h); the Doc's, made with it. */
    class CueResume *m_cueResume = nullptr;
    /** The hazards' record on disk (none in the tests' offscreen runs) */
    class HazardRecord *m_hazardRecord = nullptr;
    QTimer *m_blindMotionTimer = nullptr;
    QElapsedTimer m_blindMotionClock;
    /** The cue in edit's levels, without its effects, and any override hit live over them (blindLevels()). */
    QHash<quint32, QByteArray> m_blindLevels;
    /** ShowTreeController::machineryLevels() of the cue Blind shows, until
     *  the next edit */
    QHash<quint32, QByteArray> m_blindMachines;
    quint32 m_blindMachinesCue = 0xFFFFFFFF;
    bool m_blindMachinesOld = true;
    /** The footer's "what lights the stage" chip (docs/features/show-tree.md, Stage chip). */
    QToolButton *m_statusStage = nullptr;
    QString m_stageStyle;
    /** The state the stage chip says now (updateStageIndicator()). */
    enum class Stage { NoList, BuildLook, Live, BlindView, BlindMuted, Blackout, Held };
    Stage m_stage = Stage::NoList;
    /** The chip's full, unelided text, its tooltip and state, from the engine's state as it is
     *  now; called when a list starts, stops or steps, on Blind, Blackout, Teaching and mode
     *  changes -- never per frame. */
    QString stageIndicatorText(Stage *stage = nullptr, QString *tip = nullptr) const;
    void updateStageIndicator();
public slots:
    /** Footer Grand Master fader moved by the user. */
    void slotFooterGrandMasterMoved(int value);
    /** Engine-side Grand Master value changed (VC's own GM fader, MIDI/DMX
     *  input, etc.) — keep the footer fader in sync. */
    void slotFooterGrandMasterValueChanged(uchar value);
    /** Toggle the running show's timeline suspend (Operate-mode VC takeover). */
    void slotControlTimelineSuspend(bool checked);
    /** Refresh the footer "under timeline control" chip + exit button state. */
    void slotTimelineControlChanged();
    /** Arm/disarm global timecode-follow from the main toolbar. */
    void slotFollowTimecodeToggled(bool checked);
    void slotFollowTimecodeChanged(bool enabled);
    void slotLastLookToggled(bool checked);
    void slotControlPanic();
    void slotFadeAndStopAll();
    void slotDumpDmxIntoFunction();
    void slotFunctionLiveEdit();
    void slotLiveEditVirtualConsole();
    void slotCaptureLiveEdits(bool checked);
    void slotCaptureStore();
    void slotCaptureUndo();
    void slotCapturePendingChanged();
    void slotCaptureUndoStackChanged();
    void slotCaptureUndoPerformed(const QString &summary);
    void slotCaptureAutoStored(const QString &summary);
    /** Bring a view to the front by its tab label, wherever it lives: switch
     *  to its tab if it is docked, or raise its own window if it has been
     *  detached. */
    void showContext(const QString &tabLabel);
    /** showContext() for a jump that only looks (Show, Review, Why on, the
     *  footer): a Show Tree or Workbench preview keeps playing across it. */
    void showContextKeepingPreview(const QString &tabLabel);
    /** Window → Functions: the Functions tab (the QLC+ Function Manager);
     *  from a view without it, showContext() switches view as it does for
     *  any hidden tab. */
    void showFunctions();
    /** What is overriding the rig right now (Q80), by name, in footer
     *  order: "Park (3)", "Highlight", "Hold at end", "Focus mode", "Blind". */
    QStringList activeOverrides() const;
    /** "Busking over cue 2.5": a running Build function lights what the
     *  running cue of a list lights (@a listId: that list); empty when not.
     *  Part of activeOverrides(); guidance only, nothing is blocked. */
    QString buskOverCueText(quint32 *listId = nullptr) const;
    /** Park the cue list that is being busked over (stop its chaser). */
    bool parkBuskedList();
    /** Let go of every override activeOverrides() lists (Focus mode may ask
     *  about unsaved offsets first). */
    void clearOverrides();
    /** Effects: Build ▸ Effects where Build is a tab of the view; in the
     *  qlcconsole view (no Build, board Q228) the Show Tree's Library, at
     *  its effect palettes. */
    void showEffects();
    /** Whether Build is a tab of the current view (board Q228: not in the
     *  qlcconsole view -- it runs on, for the Show Tree's Workbench). What
     *  opened in Build opens in the Show Tree when it isn't. */
    bool buildInView() const { return tabInView(tr("Build")); }
    /** Whether the Show Tree is a tab of the current view: not in Classic
     *  QLC+, nor at a show level (or in a set of tabs) without it. */
    bool showTreeInView() const { return tabInView(tr("Show Tree")); }
    /** THE switch for the Functions window (Function Manager), board Q32:
     *  shown, it is a tab of its own again and Window → Functions brings it
     *  forward; hidden -- the qlcconsole view -- it has no tab and Window →
     *  Functions switches to a view that has it. setWorkspaceView() sets it
     *  for the view (shown in Classic QLC+ and Everything). Opening a
     *  function from elsewhere (Show Tree Open, Edit Chase…) loads it in the
     *  Workbench either way. */
    void setFunctionsWindowShown(bool shown);
    bool functionsWindowShown() const { return m_functionsWindowShown; }
    /** The help topic for @p w ("lighting-studio.md#mounting-a-fixture"):
     *  the nearest "helpTopic" property up its parents, else the tab on
     *  screen's, else Getting Started. */
    QString helpTopicFor(QWidget *w) const;
    /** Take a view off the tab bar, there to open from the Window menu in a
     *  window of its own (showContext()); closing that window puts it away
     *  again. Functions lives this way while hidden. */
    void parkContext(const QString &tabLabel);

    /** The views broken out into their own windows, by tab label. */
    QStringList detachedContexts() const;
    /** Put the view @p tabLabel back in the main window, and show it. */
    void reattachContext(const QString &tabLabel);
    /** Put every broken-out view back in the main window. */
    void reattachAllContexts();
    /** The docked pane (a ViewerDock: the Shows viewer) that has the focus,
     *  for Window ▸ Move to Its Own Window; null: none (the tab moves). */
    ViewerDock *focusedPane() const;
    /** The Window menu, as things are: which views are in their own windows. */
    void updateWindowMenu();
    /** Every other window open now, in the Window menu, the active one
     *  ticked: ours, then what the Fixture Editor has open (a program of its
     *  own, FixtureEditorLink). Done as the menu opens. */
    void listOpenWindows();
    /** The Window menu's tab jumps in the view's order, numbered by it:
     *  ⇧⌘1 is the first tab the view shows, ⇧⌘0 the tenth. Tabs the view
     *  hides follow, with no shortcut. Run on every view change (Q69). */
    void updateWindowJumps();

    void slotDetachContext(int index);

    /** Shift-click on a tab breaks the view out into its own window
     *  (Settings ▸ Appearance, remembered). A plain double-click no longer does: it
     *  tore views off the tab bar by accident. */
    bool shiftClickBreaksOut() const;
    /** A tab's right-click menu (Open in Its Own Window). */
    QMenu *tabContextMenu(int index);
    void setShiftClickBreaksOut(bool on);
private:
    /** Show @p context in a window of its own, titled for @p tabLabel. */
    void openContextWindow(QWidget *context, const QString &tabLabel);
    QList<QWidget *> m_parkedContexts;      ///< views with no tab (parkContext())
    bool m_functionsWindowShown = false;    ///< setFunctionsWindowShown()
    QStringList m_customTabs;               ///< the show's own set (empty: the view's)
    struct PutAwayCustom
    {
        bool valid = false;
        WorkspaceView view = ConsoleView;
        QStringList tabs;
        QSet<int> off;
    };
    PutAwayCustom m_putAwayCustom;          ///< putCustomAway()
    QStringList m_openTabs;                 ///< opened on demand, closable (Simple Desk)
    QAction *m_chooseTabsAction = nullptr;  ///< View ▸ Workspace ▸ Custom…
    QAction *m_venueAction = nullptr;       ///< View ▸ Venue… (hidden with Venues off)
public slots:
    void slotReattachContext();

    void slotHelpIndex();
    /** F1: the help on what is in front (helpTopicFor()). */
    void slotHelpContext();
    void slotHelpAbout();

    void slotRecentFileClicked(QAction *recent);
    /** File ▸ Earlier Saves: open @a path, a save of the open show or the
     *  show's own file, as that show. Asks about unsaved changes first,
     *  not about an earlier save that was only opened. */
    void openSaveOfThisShow(const QString &path);


public:
    /** Update checks and installs (nullptr without a GUI). */
    class UpdateManager *updateManager() const { return m_updateManager; }
private:
    class UpdateManager *m_updateManager = nullptr;
    /** Software Update's "Restart and Install": the close in progress
     *  reopens the show once the update is in place. */
    bool m_restartForUpdate = false;

private:
    QAction* m_fileNewAction;
    QAction* m_fileOpenAction;
    QAction* m_fileImportAction;
    QAction* m_fileSaveAction;
    QAction* m_fileSaveAsAction;

    QAction* m_modeToggleAction;
    /** The mode button's ▾ (Design, Rehearsal, Operate) and ⌥⌘F12 */
    QMenu *m_modeMenu = nullptr;
    QAction *m_modeDesignAction = nullptr;
    QAction *m_modeRehearsalAction = nullptr;
    QAction *m_modeOperateAction = nullptr;
    void syncModeMenu();
    /** What going live asks first (unsaved programmer edits, a Teaching
     *  show that looks real); false: the person said no */
    bool askBeforeLive();
    QAction* m_controlMonitorAction;
    QAction* m_addressToolAction;
    QAction* m_rigOverviewAction;
    QAction* m_controlFullScreenAction = nullptr;
    QAction* m_dmxMonitorAction = nullptr;
    class DmxMonitorWindow* m_dmxMonitor = nullptr;
    Qt::WindowStates m_stateBeforeFullScreen = Qt::WindowNoState;
    /** Classic QLC+'s main toolbar (Q78); hidden in the other views. */
    class QToolBar* m_classicToolbar = nullptr;
    /** Classic QLC+'s footer: no load, power, timecode, Next or speed chips. */
    bool m_classicChrome = false;
    QList<QAction *> m_windowJumps;         ///< Window menu: a view each (Everything's order)
    QMenu *m_windowMenu = nullptr;
    QAction *m_windowHiddenSeparator = nullptr;  ///< Window menu: before the view's hidden tabs
    QAction *m_windowJumpsEnd = nullptr;         ///< Window menu: after the last tab jump
    QMenu *m_windowDockMenu = nullptr;      ///< Window > Put Back in Main Window
    QAction *m_windowDockAll = nullptr;
    QAction *m_windowOpenSeparator = nullptr;   ///< The line above the open windows, hidden with none
    QAction *m_windowOpenEnd = nullptr;         ///< The line below them
    QList<QAction *> m_windowOpen;              ///< One each (listOpenWindows())
    QAction *m_windowBreakOut = nullptr;    ///< Window > Move <view> to Its Own Window
    QAction* m_controlBlackoutAction;
    QAction* m_controlBlindAction;
    /** Exit/resume timeline control (Operate-mode VC takeover). */
    QAction* m_timelineSuspendAction;
    /** Global Follow-MTC toggle (moved out of the Show Manager toolbar). */
    QAction* m_followMtcAction;
    /** Last-look persistence: toggle (enable) + momentary clear of a held look. */
    QAction* m_lastLookAction;
    QAction* m_controlPanicAction;
    QAction* m_cueGoAction = nullptr;       ///< the main cue list's GO
    QAction* m_cueBackAction = nullptr;
    QAction* m_cueSubGoAction = nullptr;    ///< its Sub GO (docs/design/SUBCUES_DESIGN.md)
    QAction* m_cueSubBackAction = nullptr;
    QAction* m_dumpDmxAction;
    QAction* m_liveEditAction;
    /** File ▸ New from Template: Design only; File ▸ Show Settings… */
    QMenu *m_fileTemplatesMenu = nullptr;
    QAction *m_fileShowSettingsAction = nullptr;
    /** The Settings page last looked at: ⌘, opens there again */
    QString m_settingsPage;
    /** File ▸ Upgrade This Show… and its check, run a moment after a change */
    QAction *m_fileUpgradeAction = nullptr;
    QTimer *m_upgradeCheck = nullptr;
    QAction* m_liveEditVirtualConsoleAction;
    QAction* m_captureLiveEditsAction;
    QAction* m_captureStoreAction;
    QAction* m_captureUndoAction;
    QMetaObject::Connection m_captureCountConnection;
    /** Coalesces the ~50 Hz overrideRecorded burst into one buildPlan()/UI
     *  refresh: buildPlan() walks the whole Doc and locks the override hash
     *  (contending the DMX thread), so it must not run per DMX tick. */
    QTimer* m_captureCoalesceTimer = nullptr;
    QAction* m_appSettingsAction;

    QAction* m_helpIndexAction;
    QAction* m_helpContextAction = nullptr;
    QAction* m_helpAboutAction;
    QAction* m_checkUpdatesAction = nullptr;    ///< Help → Check for Updates…
    QAction* m_quitAction;
    QMenu* m_fileOpenMenu;
    QMenu* m_fadeAndStopMenu;

private:
    /** The one top bar: holds m_mainBar (the tab's tools + show controls) */
    QWidget* m_toolbar;
    MainBar* m_mainBar = nullptr;
    ShowControls* m_showControls = nullptr;

    /*********************************************************************
     * Utilities
     *********************************************************************/
private:
    DmxDumpFactoryProperties *m_dumpProperties;
    VideoProvider *m_videoProvider;

    /*********************************************************************
     * Load & Save
     *********************************************************************/
public:
    /**
     * Set the name of the current workspace file
     */
    void setFileName(const QString& fileName);

    /**
     * Get the name of the current workspace file
     */
    QString fileName() const;

    /**
     * Update the recent file drop down menu
     */
    void updateFileOpenMenu(QString addRecent);

    /** Open Recent opens: it holds a show, and the show open isn't running. */
    void enableOpenRecent();
    /** File ▸ Earlier Saves: the last save on top, then the ones before it,
     *  the open one ticked (EarlierSave::of()). */
    void updateEarlierSavesMenu();
    /** How many cues each has, read when the list opens */
    void countEarlierSavesCues();
    QMenu *m_earlierSavesMenu = nullptr;
    /** The earlier save that is open as the show, until it is saved; the
     *  edits when it opened, and what was said of it above the tabs */
    QString m_openedSave;
    int m_openedSaveEdits = 0;
    int m_openedSaveOthers = 0;
    QString m_openedSaveSaid;
    /** The one about to be opened: kept through the save asked for before it */
    QString m_wantedSave;
    /** Said that a replaced save could not be kept: not at each save */
    bool m_saveNotKeptSaid = false;
    /** Versions of the open show another computer, or this one, saved while
     *  the two were apart (EarlierSave::savedApart()), and nobody here has
     *  opened yet: said above the tabs, once while the show is open.
     *  @return whether it said so */
    bool saySavedApart();
    /** That one was opened here: not said again when the show opens */
    void noteSavedApartOpened(const QString &path);
    QStringList m_savedApartSaid;
    /** An earlier save is open and nothing was changed in it */
    bool onlyOpenedAnEarlierSave() const;

    /** Rebuild File ▸ Open Recent from the settings (after they changed) */
    void reloadRecentFiles();

    /** QLC+ 4's settings (LegacySettings): offered once, at the first start
     *  that finds any; Settings ▸ qlcconsole offers them again */
    void offerQlcPlusSettings();

    /**
     * Load workspace contents from a file with the given name.
     *
     * A file cut short or not well formed opens as far as it can be read
     * (NoError), says so, and is never saved over by a plain Save:
     * see damagedFile().
     *
     * @param fileName The name of the file to load from.
     * @param asShow The show file it stands for, when it is read from
     *        elsewhere (a recovered autosave): the file name, folder, venue
     *        and recent list are that show's, so Save writes the show.
     * @return QFile::NoError if successful.
     */
    QFile::FileError loadXML(const QString& fileName, const QString &asShow = QString());

    /** The show file that opened damaged or incomplete, while it is still
     *  the current file (empty otherwise): Save goes to Save As for it, so
     *  the original is never replaced with only what could be read. */
    QString damagedFile() const { return m_damagedFile; }

    /**
     * Load workspace contents from the given XML document.
     *
     * @param doc The XML document to load from.
     */
    bool loadXML(QXmlStreamReader &doc, bool goToConsole = false, bool fromMemory = false);

    /**
     * Save workspace contents to a file with the given name. Changes the
     * current workspace file name to the given fileName.
     *
     * @param fileName The name of the file to save to.
     * @return QFile::NoError if successful.
     */
    QFile::FileError saveXML(const QString& fileName, bool autosave = false);
    /** Write @a contents to @a file; whether all of it reached it (the flush
     *  took): a save that didn't never replaces the file it was to replace. */
    static bool writtenWhole(QFileDevice *file, const QByteArray &contents);

    /** Save As's file types: qlcconsole's .qlcc, QLC+ 4's .qxw, any file. */
    static QStringList saveAsFilters();
    /** The type Save As starts on for the show @p fileName: .qxw for a
     *  .qxw, else .qlcc. */
    static QString saveAsDefaultFilter(const QString &fileName);
    /** @p chosen, given the extension @p filter stands for unless it ends
     *  in .qlcc or .qxw already. */
    static QString saveAsFileName(const QString &chosen, const QString &filter);
    /** Whether @p a and @p b are the one show file on disk (Save As: the
     *  same file is no copy). When in doubt, two files: a copy is asked
     *  about and renewed. */
    static bool sameShowFile(const QString &a, const QString &b);
    /** sameShowFile()'s rule on the canonical paths @p ca and @p cb and,
     *  when @p idsOk, each one's device and inode: the same path, or paths
     *  that differ only in case with one nonzero inode on one device (a
     *  case-insensitive volume). An inode of 0 (SMB, FUSE) proves nothing. */
    static bool sameFileByIds(const QString &ca, const QString &cb, bool idsOk,
                              quint64 devA, quint64 inoA, quint64 devB, quint64 inoB);
    /** After a save to the .qxw @p fileName: what QLC+ 4 leaves out of it
     *  (StockQlcCheck, and a venue's house fixtures), in one sentence in
     *  the notice bar with "Save as .qlcc…". Once a file a session; the
     *  save is done by then. True when it said so. */
    bool noticeStockLosses(const QString &fileName, const QString &lead = QString());
    /** What the last noticeStockLosses() found (tests). */
    QStringList lastStockLosses() const { return m_lastStockLosses; }
private:
    QSet<QString> m_stockNoticeShown;
    QStringList m_lastStockLosses;
    /** "Don't ask again for this show": the .qxw paths whose notice is off
     *  (this computer's settings, never the show). */
    static bool stockNoticeOff(const QString &fileName);
    static void setStockNoticeOff(const QString &fileName, bool off);
    bool m_saveAsQlccOnce = false;      ///< the notice's Save as .qlcc…
public:

    /*********************************************************************
     * Definitions a show needs, kept on this computer
     *********************************************************************/
public:
    /** Before @p fileName loads: every fixture definition it names, from
     *  the library, else the show cache, else fetched from cloud storage
     *  (with a window that says what it waits on, and lets you skip). */
    void prepareShowDefinitions(const QString &fileName);
    /** Copy every definition the show uses into the show cache, so the next
     *  run of it needs nothing remote. */
    void cacheShowDefinitions();
    /** Fixtures standing in as dimmers for a definition that was not here:
     *  fetch what can be fetched and give them their own back. */
    void recoverUnavailableDefinitions(QWidget *parent);
    /** A save with fixtures standing in for missing definitions: say so
     *  first. False when the user cancels. */
    bool confirmSaveWithoutDefinitions();
    /** Read @p paths (online-only files), which makes the cloud send them,
     *  in a thread, under a window saying what it waits on; Skip stops.
     *  The ones now on this computer. */
    QStringList fetchFromCloud(const QStringList &paths, QWidget *parent);

public slots:
    /** A show sent from the web page: opened in place of this one once
     *  nothing is open over it (anythingOpen()) */
    void slotLoadDocFromMemory(QString xmlData);

    void slotSaveAutostart(QString fileName);

private:
    /** What must be shut before the show can go from under it: the menu,
     *  dialog or window with an event loop of its own that is on top. Each
     *  holds parts of the show, and carries on with them once it is shut. */
    static QWidget *openOnTop();
    /** The dialog among them (nullptr none), whatever menu is over it */
    static QWidget *dialogOnTop();
    /** True while a show is being read, a long job runs, or anything is open
     *  or still finishing: not the moment to replace the show or to quit */
    bool anythingOpen() const;
    /** Shut what is open over the show, one thing at a time, then open the
     *  show that came from the web page */
    void openWaitingShow();
    /** The show sent from the web page, until it is opened; the last one wins */
    QString m_waitingShow;
    QElapsedTimer m_waitingShowClock;

private:
    QString m_fileName;
    QString m_damagedFile;

    /*********************************************************************
     * The show changed on disk by another computer
     *********************************************************************/
public:
    /** The open show's file holds something else than this window read from
     *  it or saved to it (another computer, through a synced folder). Save
     *  asks then; saveXML() writes nothing and fails. A file that is gone is
     *  not changed: a save puts it back. */
    bool showChangedOnDisk() const;

private slots:
    /** Say once, in Design, that the show changed on disk while it is open */
    void slotLookForOtherChanges();

private:
    /** Save As of a show with spotters on phones: a new version of it, whose
     *  printed QR codes go on working (first, and Return's), or a new show */
    enum SaveAsKind { NewVersion, NewShow, DontSaveAs };
    SaveAsKind askVersionOrNewShow(const QString &name);

    enum ChangedChoice { SaveUnderNewName, ReplaceKeepingOther, DontSave };
    ChangedChoice askAboutChangedShow();
    /** What @a path held when last read or written here */
    void noteShowOnDisk(const QString &path, const QByteArray &fingerprint);
    QString m_diskShow;
    QByteArray m_diskFingerprint;
    /** The other computer's version already said (slotLookForOtherChanges()) */
    QByteArray m_diskSaid;
    /** Its date and size when last looked at, so it is read only when they change */
    QDateTime m_diskSeenWhen;
    qint64 m_diskSeenSize = -1;
    /** The person said Replace: saveXML() keeps the other version aside */
    bool m_replaceChanged = false;
    QTimer *m_diskTimer = nullptr;

private:

    /*********************************************************************
     * Autosave
     *********************************************************************/
public:
    /** Check if autosave is enabled */
    bool isAutosaveEnabled() const;

    /** Enable or disable autosave */
    void setAutosaveEnabled(bool enable);

    /** Get autosave interval in minutes */
    int autosaveInterval() const;

    /** Set autosave interval in minutes */
    void setAutosaveInterval(int minutes);

    /** Where the open show's recovery copy goes: this computer's own file
     *  beside the show (RecoveryCopy::fileName()), never one another
     *  computer, another run of the app or an older build wrote. In the
     *  user folder for a show with no name yet. */
    QString autosaveFilePath() const;

private slots:
    /** Slot called by autosave timer to perform autosave */
    void slotAutosave();
    /** Write the show's recovery copy to @a autosavePath, as it is now;
     *  false when it could not (m_autosaveFailure says why). One that says
     *  the same already is left alone: its date is when the work stopped,
     *  and a synced folder has nothing to send. */
    bool writeAutosave(const QString &autosavePath);
    /** Put @a xml where the last recovery copy was, which stays if it can't
     *  be written whole; false then, said in the footer */
    bool replaceAutosave(const QString &autosavePath, const QByteArray &xml);
    /** The status chip says the last autosave failed, and @a why on hover */
    void autosaveFailed(const QString &why);

private:
    /** Initialize autosave system */
    void initAutosave();

    /** Offer the recovery copy of a show that never had a name; "Don't
     *  Recover" keeps it under a dated name. Recovered, it is the open show:
     *  openShowAtStart() opens nothing over it. */
    void checkAutosaveRecovery();

    /** Remove the open show's recovery copy: saved, or not wanted */
    void removeAutosaveFile();
    /** The recovery copies this app wrote for @a showFile (empty: the show
     *  with no name), and the one the open show was recovered from: never
     *  another computer's, nor another run's */
    void removeOwnCopies(const QString &showFile);
    bool isOwnCopy(const RecoveryCopy &copy) const;

    /** The user's qlcconsole folder (an unnamed show's autosave is there) */
    static QString userDataFolder();
    static QString unnamedAutosave();

    /*********************************************************************
     * Saved, and quit, from outside (appsignals.cpp)
     *********************************************************************/
public:
    /** From now on a Unix signal is answered (main() calls it once the show
     *  is open): SIGUSR1 saves; SIGUSR2, SIGTERM, SIGHUP and SIGINT save and
     *  quit. In Operate and Rehearsal each writes a recovery copy and the
     *  show runs on. Work that could not be saved keeps the app open. */
    void listenForSignals();

    /** Where the answer to the last signal is written, one line */
    static QString signalResultFile();

private slots:
    void slotSignalCaught(int signo);
    /** Save and quit as asked, or look again in a moment */
    void answerSignal();

private:
    /** Save without asking anything; true when closing now loses nothing */
    bool saveForSignal(bool live, QString *said);
    void finishSignal(const QString &said, bool quit);

    SignalWatcher *m_signalWatcher = nullptr;
    bool m_signalPending = false;
    bool m_signalQuit = false;
    QString m_signalName;
    int m_signalCloses = 0;
    QElapsedTimer m_signalClock;
    /** How long a show being opened is waited for */
    int m_signalPatienceMs = 60000;
    /** closeEvent() asks nothing: the show was saved for a signal */
    bool m_quitBySignal = false;
    /** Ends the event loop; a test puts its own here */
    std::function<void()> m_signalExit = []() { QCoreApplication::exit(0); };

public:
    /** What to do with a saved show's autosave when the show is opened */
    enum RecoveryChoice
    {
        NoRecovery,     ///< nothing to offer: open the show
        RecoverAutosave,///< open the autosave's content as the show, modified
        OpenSavedShow,  ///< open the show; the autosave is kept aside
        CancelOpen      ///< open nothing
    };

    /** Before a saved show is opened: offer each recovery copy beside it
     *  with work the show may not have (RecoveryCopy::pending()), one at a
     *  time (inline in the start-up window, else a message box), and act on
     *  the answer: Recover gives its path in @a recover; Open the Saved Show
     *  moves it aside, or leaves it where it is when another computer wrote
     *  it. With nobody to ask, the files are left as they are. */
    RecoveryChoice askAboutAutosave(const QString &showFile, QString *recover);

    /** Open @a showFile after askAboutAutosave(): the content of the
     *  recovery copy @a recover as the show (modified), or with none the
     *  show itself. One of a show's earlier saves is opened as that show;
     *  a show that can't be read at all offers its newest. */
    QFile::FileError loadShowFile(const QString &showFile, const QString &recover = QString());

private:
    /** The rest of File ▸ Open and Open Recent, once what is open was saved
     *  or let go: clear it, load @a file, fill the pages */
    QFile::FileError replaceOpenShow(const QString &file, const QString &recover = QString());
    /** The earlier save @a path as @a show: modified, so Save makes it the
     *  show and a close asks. @a offerLast: the way back to the show's own
     *  file is offered (not when that one can't be read) */
    QFile::FileError loadEarlierSave(const QString &path, const QString &show, bool offerLast = true);
    /** What askAboutAutosave() asks about @a copy, said as it is: another
     *  computer's, or without what was saved in the show since. True when
     *  Recover is the safe answer: made here, or by nobody knows whom, from
     *  the show as it is now. */
    static bool recoveryQuestion(const RecoveryCopy &copy, const QString &showFile, const QString &kept,
                                 QString *question, QString *detail);
    /** Ask, in the start-up window or a box; @a names are the buttons'
     *  object names, the last one Escape's. The index of the answer. */
    int askRecovery(const QString &question, const QString &detail, const QStringList &answers,
                    const QStringList &names, int preferred, const QString &title = QString());

    /** Whether a recovery prompt can be answered here (not offscreen or
     *  minimal, not QLC_NO_RECOVERY_PROMPT; a test can lift that) */
    static bool canAskAboutRecovery();
    /** Tests: ask even offscreen, answering through the box they find */
    static bool s_askRecoveryOffscreen;

    /** The question is open: no recovery copy is written or removed */
    bool m_recoveryAsking;
    /** Marks this app's recovery copies of the open show: new with each show
     *  (clearDocument()), so one left behind is never taken for its own */
    QByteArray m_copyRun;
    /** The copy the open show was recovered from, as it was then: this app's
     *  own to replace and remove, unless another computer wrote it */
    QString m_recoveredCopy;
    QByteArray m_recoveredPrint;
    /** An unnamed show was recovered at the start and is the open one */
    bool m_recoveredUnnamed = false;
    /** The show startup() is about to open, for the question before it */
    QString m_openingAtStart;

private:
    QTimer *m_autosaveTimer;
    bool m_autosaveEnabled;
    int m_autosaveInterval;  // in minutes
    QString m_lastAutosaveTime;
    /** Why the last autosave failed, until the next one or a save; empty
     *  when it didn't (Before the House Opens reads it) */
    QString m_autosaveFailure;

    /*********************************************************************
     * Status Bar
     *********************************************************************/
public:
    /** Set the mode message shown in the status bar */
    void setStatusMessage(const QString& message);

    /** Clear the mode message from the status bar */
    void clearStatusMessage();

    /** True when any universe is patched to an output. Without one nothing
     *  reaches a rig: the readiness chip reads "No outputs: preview only",
     *  in grey, instead of a red "Not ready". */
    bool rigHasOutputs() const;

private:
    /** Initialize the status bar */
    /** @p universe's Board Log (BoardLogDialog), its lamp test started
     *  with @p lampTest. */
    void openBoardLog(quint32 universe, bool lampTest);
    void initStatusBar();
    /** The footer's chips, when the window is too narrow for all of them:
     *  the least important ones give up their room (a chip squeezed to no
     *  width is not drawn, and gets its place back when there is room), the
     *  stage chip, Unsaved and Design/Operate last. Re-run on every resize
     *  and every change of a chip's size (a timer: once per burst). */
    void fitStatusBar();
    /** The footer's chips, most important first. */
    QList<QWidget *> statusChipsByPriority() const;
    /** A footer chip that says one of several things keeps the width of the
     *  widest, so saving (Unsaved -> Saved) moves nothing beside it and
     *  never gives a squeezed chip its room back for one save (or takes it
     *  away again on the next edit). Kept while the chip is squeezed too. */
    void reserveStatusChipWidth(QLabel *chip, const QStringList &texts);

    /** Update the status bar display */
    void updateStatusBar();

    /** Full detail for every currently-registered ShowStatus entry, opened
     *  by clicking the "Not ready" chip -- the third and most complete of
     *  the chip's three information densities (see updateStatusBar()). */
    void showStatusDetails();

private slots:
    /** Programmer dirty/clean transition — refresh the status bar. */
    void slotProgrammerDirtyChanged(bool dirty);

    /** Programmer selection changed — refresh the "Selected: ..." label. */
    void slotProgrammerSelectionChanged();

    /** Pad-grid mode changed — refresh the "Pad: ..." label. */
    void slotPadModeChanged(Doc::PadMode mode);
    /** The follow spot's chip, from ProgrammerController::followSpotStatus(). */
    void updateFollowChip();
    /** The pad's role chip, from PadRun. */
    void updatePadRoleChip();
    /** A key held down is one press for every action of the main window,
     *  but Undo, Redo and the zooms. */
    void oneActionPerPress();

    /** QLC_FSPOT_PROBE: the follow spot's stick on stderr, once a second. */
    void startFollowSpotProbe();

    /** Refresh the global timecode chip (position/state colour). */
    /** The footer's "Next:" -- the main cue list's standby cue. */
    void slotUpdateStandby();
    void slotTimecodeStatusChanged();

    /** Poll + refresh the global engine-load chip (and timecode chip). */
    void slotUpdateHealthFooter();

public:
    /** The footer's sub-cue part for @a list (docs/design/SUBCUES_DESIGN.md): "Sub: 4.S2"
     *  (what Sub GO plays), "Sub: (end of 4)", or empty when the cue playing
     *  has no sub-cues on Sub GO. */
    static QString standbySubCueText(const Chaser *list);
    /** The footer's "Next:" part for @a list: what GO plays -- a LOADed
     *  sub-cue as its number and its own name ("Next: 4.S2 — Wash"), a cue
     *  as its number and its function's ("Next: 5 — Blackout") -- or
     *  "Next: (end of <list>)". */
    static QString standbyNextText(const ShowControl *sc, const Chaser *list);
    /** Sub GO and Sub Back on the main cue list: ⌥⌘↩ and ⌥⌘⇧↩ on macOS
     *  (beside GO ⌘↩ and Back ⌘⇧↩). */
    static QKeySequence cueSubGoShortcut();
    static QKeySequence cueSubBackShortcut();

private:
    QLabel* m_statusModeLabel;
    /** Unsaved/Autosaved/Saved — one consolidated chip instead of three
     *  (a separate "Saved"/"Unsaved" chip plus an always-visible
     *  "Autosave: Enabled"/"Last autosave: HH:MM:SS" chip). Driven by the
     *  existing Doc::modified signal (unsaved/saved) and the autosave
     *  completion point (autosaved) — see slotDocModified() and the
     *  autosave path in saveXML(). */
    QLabel* m_statusDirtyLabel;
    QPointer<QDialog> m_unsavedDialog;
    QLabel* m_statusProgrammerLabel;
    QLabel* m_statusSelectionLabel;
    QLabel* m_statusPadModeLabel;
    QLabel *m_statusPadRoleLabel = nullptr;     ///< "Pad: Run" / "Pad: ARMED" (PadRun)
    QLabel *m_statusFollowLabel = nullptr;
    /** The follow chip's line, most said first, then shorter: the footer
     *  shows the longest that fits (fitStatusBar()) rather than dropping the
     *  chip -- the last ones keep only what the pad just did. */
    QStringList m_followChipVariants;
    QLabel *m_followChipMeasure = nullptr;      ///< measures a variant, never shown
    int followChipWidth(const QString &plain);
    /** The hazards chip's lines, longest first (OutputRuleKeeper::
     *  hazardChipVariants()): the footer shows the longest that fits. */
    QStringList m_hazardChipVariants;
    /** The hazards the chip last said were coming out */
    QList<quint32> m_hazardsLiveSaid;
    QLabel *m_hazardChipMeasure = nullptr;      ///< measures a line, never shown
    int hazardChipWidth(const QString &text);
    /** Rig network transmit gate: red while network output is held because
     *  this machine is not on the show's rig network, amber when the show
     *  has none set or the check is off/lifted. Click opens the setting. */
    QLabel* m_statusRigNetLabel = nullptr;
    void updateRigNetworkFooter();
    /** Show only (Output Rules): "Lasers held: Design" while the Show-only
     *  fixtures are held at their safe value -- amber, never silent; hidden
     *  in Operate or with none. A click opens their Output Rules. */
    QLabel *m_statusShowOnlyLabel = nullptr;
    void updateShowOnlyFooter();
    /** Hazards (Q352/Q353): SAFE / ARMED / HOLD DOWN / ACTIVE, and what a cue skipped */
    QLabel *m_statusHazardLabel = nullptr;
    void updateHazardFooter();
    /** The venue chip (board Q150): "Venue: Lincoln HS" or "Set Venue…",
     *  amber with a count when the venue clashes; a click opens the venue
     *  menu. Always there in the qlcconsole and Everything views; in Classic
     *  only when the show has venues. */
    class VenueChip* m_venueChip = nullptr;
    /** "TEACHING" while the show is in Teaching mode; a click opens a menu */
    QLabel* m_statusTeachingLabel = nullptr;
    /** "STUDENT" or "ADVANCED" (none at Standard); a click opens the levels */
    QLabel* m_statusLevelLabel = nullptr;
    /** Show Review's chip; a click opens the Review panel */
    QLabel* m_statusReviewLabel = nullptr;
    /** Re-checks the show quietly a moment after it changes (Design only) */
    QTimer* m_reviewTimer = nullptr;
    bool m_teachingNoticeShown = false;     //!< the Operate notice, once per show
    QString m_videoOffScreenWarned;         //!< said since the last Design
    bool m_teachingOperateAnswered = false; //!< "Operate in Teaching Mode", once per show
    bool m_unattendedOperate = false;       //!< slotModeOperate() from startInOperate()
    /** Before the House Opens was passed (Go to Operate) for this show this
     *  session: the Operate switch doesn't offer it again (Q441). */
    bool m_preshowOffered = false;
    /** Go to Operate is going on to Operate: not offered again on the way. */
    bool m_preshowGoing = false;
    /** A STOP without its guard in this show: in the footer, going into Operate. */
    void sayUnguardedStops();
    /** Going to Operate, from Design or Rehearsal, offers Before the House
     *  Opens first (board Q441). True: offered, Operate waits for its Go to Operate. */
    bool offerPreshowFirst();
public:
    void updateVenueFooter();
    /** The chip's text while it is shown, else empty. */
    QString venueFooterText() const;
    /** View ▸ Venue…: the venue menu, under the chip (at the mouse while
     *  the chip is hidden). */
    class QMenu *openVenueMenu();
private:
    /** "Update available: 0.1.1" -- driven by m_updateManager, hidden while
     *  there is nothing to say; a click opens Software Update. */
    QLabel* m_statusUpdateLabel = nullptr;
    /** updateShowTreeNotice(): the footer's "This show uses the Show Tree"
     *  line, its button, and whether × put it away for this opening. */
    class QFrame *m_statusShowTreeNotice = nullptr;
    class QPushButton *m_statusShowTreeButton = nullptr;
    bool m_showTreeNoticeDismissed = false;
    /** The one override indicator (Q80): what is holding the rig over the
     *  show right now -- Park, Highlight, Hold at end, Focus mode, Blind --
     *  and a click clears them all. Hidden when nothing is. */
    class QToolButton* m_statusOverridesChip = nullptr;
    /** "Testing channels: N held": Test mode on Connections' DMX map is on
     *  (hidden otherwise); a click turns it off. */
    class QToolButton* m_statusTestChip = nullptr;
    /** "Simple Desk Holds 3": shown while it holds any channel. Its menu
     *  lists each one and lets go of it, or of all. */
    class QToolButton* m_statusSimpleDeskChip = nullptr;
    void updateSimpleDeskChip();
    /** Add @p chip to the footer with its icon (FooterBadge) before it. */
    void addFooterChip(class QStatusBar *sb, QWidget *chip, const QString &id, bool permanent = false,
                       bool withBadge = true);
    QHash<QString, QWidget *> m_footerChips;
    void syncFooterBadge(class FooterBadge *badge);
    QList<class FooterBadge *> m_footerBadges;
    QHash<QObject *, class FooterBadge *> m_footerBadgeOf;
    QSet<QString> m_footerHidden;
    class QMenu *m_footerMenu = nullptr;
    class TipChip *m_tipChip = nullptr;
    class ConversionTour *m_conversionTour = nullptr;   ///< made when first shown
    QString m_convertedFrom;        ///< the .qxw this show was saved as a .qlcc from
    QAction *m_viewTipsAction = nullptr;
    int m_helpGuideOpens = 0;                   ///< Help guides opened from the menu (the F1 tip)
    QList<QPair<QWidget *, qint64>> m_tabSwitches; ///< recent tab switches (the tab-window tip)
    class DeskChip* m_statusDeskChip = nullptr;
    class SurfaceChips* m_statusSurfaceChips = nullptr;
    class EditLiveChip* m_statusEditLive = nullptr;
    void updateTestChip();
    class QTimer* m_overridesPoll = nullptr;
    /** The Overrides chip's lines, longest first (shortened for room by
     *  fitStatusBar()); more than one only while busking over a cue. */
    QStringList m_overridesChipVariants;
    QPointer<class QMenu> m_overridesMenu;
    int overridesChipWidth(const QString &text);
    /** The chip's click: lets go of everything, or, while busking over a
     *  cue, offers Park Cue List and Clear Overrides. */
    void overridesChipClicked();
    /** Compact footer Grand Master fader — GM previously lived only inside
     *  the Virtual Console tab, unlike its safety-tier siblings (Blackout,
     *  Blind, Show Lock), which are all global-toolbar/footer. This mirrors
     *  those, always visible and adjustable regardless of active tab. */
    QSlider* m_statusGrandMasterSlider = nullptr;
    QLabel* m_statusGrandMasterValueLabel = nullptr;
    /** The GM label+slider+value's shared container — toggled as one unit
     *  by m_showFooterGM, same pattern as Load/Power below. */
    QWidget* m_statusGrandMasterBox = nullptr;
    /** "GM 30%", "Speed 1 ×0.50": a master held away from neutral while its
     *  chip is put away (the show's feature off, or the footer setting) --
     *  a live state is never hidden (Q293). */
    QLabel* m_statusMastersHeldLabel = nullptr;
    void updateMastersHeldChip();
    /** The Pad chip leaves out the hit buttons (the Run tab still says it):
     *  with it, a narrow footer squeezed the Grand Master out. */
    bool m_padChipShort = false;
    /** How long the hit line was that had no room. */
    qsizetype m_padChipTooLong = 0;
    /** The Pad chip names a game controller connected but not patched:
     *  a click patches it (build 4910: a DualShock 4 showed no chip). */
    bool m_padChipUnpatched = false;
    class QTimer *m_padChipTimer = nullptr;     ///< a patch or a device changed: the chip, once
    /** Patch the controller the Pad chip names; false: none to patch. */
    bool patchPadFromChip();
    QLabel* m_statusTimecodeLabel;
    class QToolButton* m_statusStandby = nullptr;   ///< "Next: 12.5 — ..."
    QLabel* m_statusLoadLabel;
    int m_loadLevel = 0;                // the Load chip's colour, with hysteresis (UX-74)
    QElapsedTimer m_loadStallUntil;     // started at the last stall: shown 2 s
    double m_loadStallMs = 0.0;
    QLabel* m_statusPowerLabel = nullptr;
    // Whether the engine-load / power-estimate / GM-fader footer chips are
    // shown at all, set in View ▸ Footer and persisted
    // (workspace/showFooterLoad, workspace/showFooterPower,
    // workspace/showFooterGM). Independent of whether a chip currently has
    // anything to show (e.g. Power only ever appears once an estimate exists).
    bool m_operateOffered = false;   ///< Q92: offered once a session
    /** What the last runCommand() came by, and how many came (the tests). */
    ShowControl::Route m_lastRunRoute = ShowControl::RouteOther;
    int m_runCommands = 0;
    bool m_showFooterLoad = false;
    /** The Load chip's popup while open (showLoadBreakdown()) */
    QPointer<class LoadBreakdown> m_loadBreakdown;
    QElapsedTimer m_loadClosedAt;
    bool m_showFooterPower = true;
    bool m_showFooterGM = true;
    bool m_showFooterSpeed = true;
    class SpeedMastersFooter* m_statusSpeedMasters = nullptr;
    // Move-in-black dangle warning: marked (positioned-but-dark) fixtures no
    // upcoming cue is about to light. Hidden when empty; ProgrammerController
    // forwards MarkPlanner::dangleFixturesChanged() into this.
    QLabel* m_statusDangleLabel = nullptr;
    // Smooth (extrapolated) MTC chip readout, decoupled from the chunky packet
    // rate: anchor on each fresh position, then glide the display on a timer.
    QTimer* m_tcDisplayTimer = nullptr;
    QElapsedTimer m_tcWall;
    quint32 m_tcAnchorMs = 0;
    qint64  m_tcAnchorWallMs = 0;
    QString m_tcLastStyle;
    /** "Under timeline control" / "Timeline suspended" chip (Operate mode). */
    QLabel* m_statusTimelineLabel;
    QTimer* m_healthTimer;
    QTimer* m_statusFitTimer = nullptr;   ///< coalesces fitStatusBar()
    QString m_statusMessage;
};

/** @} */

#endif
