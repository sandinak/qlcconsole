/*
  Q Light Controller Plus
  cuerunner.h

  Copyright (C) Branson Matheson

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

#ifndef CUERUNNER_H
#define CUERUNNER_H

#include <QPointer>
#include <QAction>
#include <QFrame>
#include <QHash>
#include <QWidget>

#include "padrun.h"
#include "showcontrol.h"
#include "remotestatus.h"
#include "qlcui_export.h"

class QTreeWidgetItem;
class ReadyCheckPanel;
class HazardPanel;
class StateRows;
class QFont;
class CueRunnerHandle;
class CueListFollow;
class CueRunnerFrame;
class QProgressBar;
class QTreeWidget;
class QToolButton;
class QPushButton;
class QAction;
class QComboBox;
class QLabel;
class QHBoxLayout;
class QShortcut;
class QFrame;
class QLineEdit;
class QScrollArea;
class VCButton;
class QTimer;
class Chaser;
class Doc;

namespace ShowTree { struct Section; }

/** @addtogroup ui UI
 * @{
 */

/**
 * The cue runner (docs/design/SHOW_TREE_DESIGN.md §6B, D26, D27; P7): one component
 * with two homes -- the full-screen Run tab and the Cue Runner Virtual
 * Console widget (compact or list size). It follows a cue list of the Show
 * Tree, or the current production (the show's main cue list), and shows the
 * same state everywhere because it keeps none of its own: what plays is the
 * list's chaser, what is loaded is ShowControl's. Every button goes through
 * ShowControl::run() (docs/design/RUN_COMMANDS.md), the same path ⌘↩, the
 * pad, the Control Map and QLab / OSC / MSC take.
 *
 * The Run tab in Operate (board Q441, from the 2026-12-05 workflow
 * evaluation): a click on a cue only picks it; Enter or Load puts it on
 * STANDBY, and so does a cue number typed and Enter -- so a stray click
 * never changes what the next GO plays. In Design, and in the VC sizes, a
 * click LOADs at once (it becomes STANDBY). Double-click = jump to it now
 * (a sub-cue: its cue first). GO plays the loaded cue, else the next; into a
 * cue with sub-cues it plays the first and holds; Sub GO the next sub-cue;
 * Back the main cue before the last GO; Sub Back the previous sub-cue.
 *
 * The VC sizes (compact, list) are an info area over a button area: the
 * info takes what the widget grows by (a larger cue name, more upcoming
 * cues), the buttons keep the height set for them. Two handles size them
 * -- between the info and the buttons, and between GO and Sub GO -- while
 * unlocked (the VC widget unlocks them in Design mode only).
 */
class QLC_UI_EXPORT CueRunner final : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY(CueRunner)

public:
    enum Size
    {
        Full,       //!< the Run tab: big targets, the list, every button
        Compact,    //!< on now, next, big GO + Sub GO
        List        //!< the whole runner, VC-sized
    };

    CueRunner(Doc *doc, Size size, QWidget *parent = nullptr);
    ~CueRunner();

    /** "Focus calls: waiting for the controller" while a focus-call cue is
     *  armed (running: that it runs); empty otherwise. */
    QString focusArmedText() const;
    /** The double-GO guard's hold as the Run tab shows it under its header
     *  (ShowControl::heldNotice(): the footer's and the phone's words);
     *  empty while none is shown. */
    QString goHeldText() const;

    Size runnerSize() const { return m_size; }
    void setRunnerSize(Size size);

    /** The Show Tree cue list it follows (invalid: the current production,
     *  i.e. the show's main cue list -- a plain chaser too). */
    quint32 follow() const { return m_follow; }
    void setFollow(quint32 listId);

    /** The chaser it runs now (null: none). */
    Chaser *chaser() const;
    /** The tree list that chaser plays (invalid: a plain chaser, or none). */
    quint32 listId() const;

    /** What the lines say now, for the tests and the VC widget's caption. */
    QString headerText() const;
    QString nowText() const;
    QString nextText() const;
    /** Where the curtains and lifts are (the Run tab; empty: no machine) */
    QString machinesText() const;
    /** What GO and Back would move now (the Run tab) */
    QString movesText() const;
    QString subNextText() const;
    QString timecodeText() const;
    QString modeText() const;
    /** What the BLIND chip says ("BLIND, GO IS LIVE"); empty while it is off. */
    QString blindText() const;
    /** The main window's mode and Blind actions: what a click on the mode
     *  and BLIND chips triggers. None (a test, no App): plain labels. */
    static void setShowActions(QAction *mode, QAction *blind);
    QTreeWidget *cueTree() const { return m_tree; }
    /** The Run tab's Load: the cue picked in the list (or the number typed
     *  beside it) onto STANDBY. Null in the VC sizes. */
    QPushButton *loadButton() const { return m_loadBtn; }
    /** The Run tab's cue-number box: a number and Enter LOADs that cue. */
    QLineEdit *loadCueEdit() const { return m_loadCue; }
    /** The cue picked (selected) in the list, "" for none. */
    QString pickedRowCue() const;
    /** Whether a click on a row LOADs it (true) or only picks it: the Run
     *  tab in Operate only picks (Q441). */
    bool clickLoads() const;
    /** The Calls column's words for cue @p cueId (docs/design/CREW_CALLS.md):
     *  its stations; on the NEXT cue (@p isNext) each with "✓" (standing by),
     *  "no ack" or "no phone" */
    QString callsText(quint32 cueId, bool isNext, QString *tip = nullptr) const;
    /** The Calls column: with a crew station, or a hazard to call */
    bool callsShown() const;
    QList<quint32> hazardsInCue(quint32 cueId) const;
    mutable QHash<quint32, QList<quint32>> m_cueHazards;    //!< by cue, for m_cueHazardsOf
    mutable QList<quint32> m_cueHazardsOf;
    /** The colour a line's text is drawn in now ("now", "next", "subnext",
     *  "upcoming0".. ): the cue's text colour made readable, else the
     *  theme's. For the tests. */
    QColor textColour(const QString &part) const;

    /** Q62: the Run tab with no main cue list says so and offers to
     *  upgrade the show: its button triggers @a action (File ▸ Upgrade
     *  This Show…, set by the App; a test's own). Null: no button. */
    static void setUpgradeAction(QAction *action);
    static QAction *upgradeAction();
    /** Carry out @a request on @a doc by the one run path
     *  (ShowControl::run(), docs/design/RUN_COMMANDS.md): in the app,
     *  App::runCommand() -- the guards, the preview hold (RC8), then
     *  ShowControl::execute(). */
    static bool runCommand(Doc *doc, const ShowControl::Request &request, ShowControl::Route route);
    /** The chaser tree list @a listId plays (null: that list is gone);
     *  invalid @a listId: the show's main cue list. The Run tab's chaser() and
     *  runTabChaser() both read it. */
    static Chaser *chaserOf(Doc *doc, quint32 listId);
    /** The chaser the Run tab plays: the show's Run tab list
     *  (ControlMap::runTabList()), else the main cue list. Null: none. */
    static Chaser *runTabChaser(Doc *doc);
    /** Whether a GO / a Back on @a chaser would do something now: the Run
     *  tab's GO and Back buttons are enabled on exactly this, and a desk's Go
     *  and Back lamps (the PMJ's) light on it. */
    static bool canGo(Doc *doc, const Chaser *chaser);
    static bool canBack(const Chaser *chaser);
    /** @a command (GO, Back) on the Run tab's list, as its own buttons send
     *  it (runCommand(), RouteRunTab: the double-GO guard, the preview
     *  hold, the Operate offer after a GO in Design). A desk's Go and Back
     *  call this, so there is one GO. False: no list, or not carried out. */
    static bool runTabCommand(Doc *doc, ShowControl::Command command);
    /** The Run tab's empty state (no main cue list) shown now. */
    bool isEmptyStateShown() const;
    QPushButton *upgradeButton() const { return m_upgrade; }
    /** After a crash (CueResume, Run tab only, Operate only): "The show was
     *  at cue 2.3.1 (Main) when it stopped. Load it?", Load as Standby and
     *  Dismiss. Shown now? Its words, and its buttons for the tests. */
    bool isResumeOfferShown() const;
    QString resumeOfferText() const;
    QPushButton *resumeLoadButton() const { return m_resumeLoad; }
    QPushButton *resumeDismissButton() const { return m_resumeDismiss; }

    /*********************************************************************
     * The Run tab at a glance (R1, docs/design/RUN_AT_A_GLANCE.md)
     *********************************************************************/
    /** The two panes over the list: ON STAGE (the Live fill, the cue in
     *  large type, its fade) and STANDBY (the Standby outline, what GO
     *  plays, its timing and note). Full size only; null on the VC sizes. */
    QWidget *onStagePane() const { return m_onStage; }
    QWidget *standbyPane() const { return m_standbyPane; }
    /** Their words: "1.0.0  Pose", "ON STAGE"; "1.0.2  Chorus", "STANDBY · GO
     *  plays this"; the standby's "fade 2s · Note: …" line. */
    QString onStageName() const;
    QString onStageCaption() const;
    QString standbyName() const;
    QString standbyCaption() const;
    QString standbyInfo() const;
    /** "Space" under GO (Operate: Space is GO anywhere in the window), and
     *  the game controller's keys beside it: "Space · LT + A". */
    QLabel *goKeyLabel() const { return m_goKey; }
    /** The game controller's keys under @p button's word (Back, Sub GO, Sub
     *  Back, STOP ALL), as printed on the pad in hand (PadRun::keysNow());
     *  empty while no pad's keys do it. Null: a button no pad key does. */
    QLabel *padKeyLabel(const QToolButton *button) const;
    /** R2: the ready light in the header (ReadyLight's badge; hidden when
     *  the app made none). A click opens Before the House Opens. */
    QLabel *readyBadge() const { return m_ready; }
    /** The safety strip under the buttons: its own STOP ALL and Blackout,
     *  away from GO, 44 pt tall. They trigger the window's actions
     *  (setSafetyActions()). */
    QToolButton *stopAllButton() const { return m_stopAllBtn; }
    QToolButton *blackoutButton() const { return m_blackoutBtn; }
    /** The window's Stop All and Blackout actions, given once by the App. */
    static void setSafetyActions(QAction *stopAll, QAction *blackout);
    /** S: the stage pane beside the list (Student level), or null. */
    class StagePane *stagePane() const { return m_stagePane; }
    /** Whether the list has sub-cues: Sub GO and Sub Back are shown only
     *  then (or while Sub GO fires the cue's hits), keeping their room. */
    bool listHasSubCues() const { return m_hasSubCues; }

    /*********************************************************************
     * The recovery strip (R3)
     *********************************************************************/
    /** What just happened and the way back, in the message row, Operate
     *  only: after a Stop ("Stopped at 1.0.3 Scream (8:41 PM)." Load 1.0.3
     *  as Standby), a Back ("Went back from 1.0.4 to 1.0.3." Load 1.0.4 as
     *  Standby), Stop All, or a Blackout (Blackout Off). Its buttons take no
     *  focus, so Space stays GO; nothing plays until GO. Gone on the next
     *  GO, on Dismiss, or when the blackout is let go. In Design only STOP
     *  ALL has a line (RecoverStopDesign): stopped, and its button shows the
     *  cue again without running the list. */
    enum Recovery { NoRecovery, RecoverStop, RecoverBack, RecoverStopAll, RecoverBlackout,
                    RecoverStopDesign };
    Recovery recovery() const { return m_recovery; }
    bool isRecoveryShown() const;
    QString recoveryText() const;
    QPushButton *recoveryButton() const { return m_recoverAct; }
    QPushButton *recoveryDismissButton() const { return m_recoverDismiss; }

    static QString sizeToString(Size size);
    static Size stringToSize(const QString &str);

    /** A song section's header row (Q190) as the Run draws it, on @a item
     *  (already in its tree): the section's title across the row, bold in
     *  @a font, a heading and not a cue (enabled, never selectable). The
     *  VC Cue List draws its section rows with this too, so they look the
     *  same. */
    static void styleSectionRow(QTreeWidgetItem *item, const ShowTree::Section &section, const QFont &font);

    /*********************************************************************
     * The VC sizes' layout (compact, list; the Run tab ignores these)
     *********************************************************************/
    /** How many cues after NEXT the compact runner lists, room allowing
     *  (0..kMaxUpcoming). */
    int upcomingCount() const { return m_upcomingCount; }
    void setUpcomingCount(int count);
    /** The timecode chip (shown only while there is a source). */
    bool showTimecode() const { return m_showTimecode; }
    void setShowTimecode(bool show);
    /** The small secondary buttons: Back and Stop (list: Sub Back and
     *  Pause too). */
    bool showSecondary() const { return m_showSecondary; }
    void setShowSecondary(bool show);
    bool showSubGo() const { return m_showSubGo; }
    void setShowSubGo(bool show);
    /** The button area's height in pixels (it shrinks below this only
     *  when the widget is too small for it and the info). */
    int buttonHeight() const { return m_buttonHeight; }
    void setButtonHeight(int px);
    /** GO's share of the GO | Sub GO row, in percent. */
    int goShare() const { return m_goShare; }
    void setGoShare(int percent);
    /** Locked: the handles are hidden and do nothing. */
    bool handlesLocked() const { return m_handlesLocked; }
    void setHandlesLocked(bool locked);
    /** Not interactive: the buttons and the list let the mouse through
     *  (to the VC widget under them, in Design mode). */
    void setControlsInteractive(bool interactive);
    bool controlsInteractive() const { return m_interactive; }

    /** The parts, for the VC widget and the tests (null in the Run tab). */
    QWidget *infoArea() const { return m_info; }
    QWidget *buttonArea() const { return m_buttons; }
    QWidget *infoHandle() const;
    QWidget *goHandle() const;
    QToolButton *goButton() const { return m_go; }
    QToolButton *editLiveButton() const { return m_editLiveBtn; }
    /** The Run tab's Phone GO (board Q441): the show's "Allow GO from the
     *  phone Run page", set in Operate too, behind the show's PIN. */
    QToolButton *phoneGoButton() const { return m_phoneGoBtn; }
    QToolButton *subGoButton() const { return m_subGo; }
    /** The upcoming lines shown now. */
    QStringList upcomingTexts() const;

    static const int kMaxUpcoming = 5;
    static const int kMinButtonHeight = 32;
    static const int kMaxButtonHeight = 240;
    static const int kMinGoShare = 40;
    static const int kMaxGoShare = 90;

    /*********************************************************************
     * What each action can do now (the VC widget's feedback)
     *********************************************************************/
    bool canGo() const { return m_flags & FlagGo; }
    bool canSubGo() const { return m_flags & FlagSubGo; }
    bool canBack() const { return m_flags & FlagBack; }
    bool canSubBack() const { return m_flags & FlagSubBack; }
    bool isPaused() const { return m_flags & FlagPaused; }
    bool canStop() const { return m_flags & FlagStop; }
    bool canLoadNext() const { return m_flags & FlagLoadNext; }
    bool canLoadPrevious() const { return m_flags & FlagLoadPrevious; }

public slots:
    void go();
    void back();
    /** Shift + Back: the list's first cue is next; nothing plays. */
    void toStart();
    void subGo();
    void subBack();
    void pauseResume();
    void stop();
    /** LOAD the main cue after (before) the one on standby. */
    void loadNext();
    void loadPrevious();
    /** Click: LOAD the cue (or sub-cue) numbered @a cue. */
    void load(const QString &cue);
    /** Double-click: jump to it now. */
    void jump(const QString &cue);
    /** Load (Enter, the Load button): the number typed in the cue box if
     *  there is one, else the cue picked in the list. False: nothing to
     *  load, or no such cue (the box says so). */
    bool loadPicked();
    /** Bring everything up to date (also on a timer while shown). */
    void refresh();
    /** Rehearse a cue list on its own (REHEARSAL_MODE.md A; Full only):
     *  list @p listId (followed first; invalid: the one followed), with
     *  the start box when @p ask. While one runs, ends it. False: refused
     *  (why said) or cancelled. */
    bool rehearseList(quint32 listId = 0xFFFFFFFF, bool ask = true);
    /** The list rehearsal this tab hosts; null until the first */
    class ListRehearse *listRehearse() const { return m_listRehearse; }
    QToolButton *rehearseButton() const { return m_rehearseBtn; }
    /** Rehearsal mode keeps each list's run (REHEARSAL_MODE.md B; Full only) */
    class RehearsalRun *rehearsalRun() const { return m_run; }
    /** Keep Timing: the followed list's kept run becomes its calling
     *  reference (one undo step). Shown in Rehearsal mode, or while a run
     *  is kept. */
    QToolButton *keepTimingButton() const { return m_keepTimingBtn; }
    /** N in Rehearsal mode: a note on the live cue of the followed list
     *  (the Show Tree's notes), asked for when @p text is empty. False:
     *  no live cue, or nothing written. */
    bool noteLiveCue(const QString &text = QString());

signals:
    /** It follows another list (the VC widget saves it). */
    void followChanged();
    /** A handle was dragged (the VC widget saves the new sizes). */
    void layoutEdited();
    /** What the actions can do changed (canGo() ...). */
    void statesChanged();
    /** A line for the status bar (a list rehearsal's) */
    void said(const QString &text);

protected:
    void showEvent(QShowEvent *ev) override;
    void hideEvent(QHideEvent *ev) override;
    void resizeEvent(QResizeEvent *ev) override;
    bool eventFilter(QObject *watched, QEvent *ev) override;

private:
    enum Flag
    {
        FlagGo = 1 << 0, FlagSubGo = 1 << 1, FlagBack = 1 << 2, FlagSubBack = 1 << 3,
        FlagPaused = 1 << 4, FlagStop = 1 << 5, FlagLoadNext = 1 << 6, FlagLoadPrevious = 1 << 7
    };

    bool execute(ShowControl::Command command, const QString &cue = QString());
    void buildLayout();
    void buildFullLayout();
    QToolButton *makeButton(const QString &text, const QString &tip, const char *name);
    void makeButtons();
    void makeFollowBox();
    void makeTree();
    /** ⊟: folds the songs and sub-cues, but not what plays or is next */
    void foldCues();
    /** The Run tab's Load box: a cue number and the Load button. */
    QWidget *makeLoadBox(const QFont &font);
    /** The Load button's words and state: "Load 2.1" for what it would load. */
    void refreshLoadButton();
    /** The cue box says @a why in red (empty: back to its hint). */
    void sayLoad(const QString &why);
    /** LOAD @a cue as a click in Design does: on standby, and on the rig. */
    void loadRow(const QString &cue);
    void fitStateColumn();
    void buildPanelLayout();
    /** Sizes the button area, the GO row and the info's fonts and lines to
     *  the room there is (VC sizes). */
    void layoutPanel();
    void applyVisibility();
    void applyInteractive();
    /** The cue number LOAD takes for main cue @a step. */
    QString stepCue(int step) const;
    /** The step LOAD next (@a delta +1) or previous (-1) puts on standby:
     *  the next one GO comes to from the standby cue, skipped ones passed
     *  over; -1: none. */
    int loadStep(int delta) const;
    void rebuildTree();
    void updateStates();
    void fillFollowBox();
    /** "2.1" for the row's cue (or sub-cue). */
    QString rowCue(const QTreeWidgetItem *item) const;
    /** Draw @a label in cue @a cueId's text colour (invalid, or none: the
     *  theme's; @a dim: the theme's dimmed). */
    void tint(QLabel *label, quint32 cueId, bool dim);
    static QString backTip();
    void refreshMachines(const Chaser *ch);
    /** A Done button per move a person was asked for and hasn't made */
    void refreshHandDone();

    Doc *m_doc;
    Size m_size;
    /** Design: the cue clicked in the list plays (the latest action wins,
     *  docs/design/LIVE_BLIND.md) until GO, another pick or leaving. */
    void pickRowCue(const QString &cue);
    quint32 m_pickedCue = 0xFFFFFFFF;
    quint32 m_follow;
    QTimer *m_timer;
    /** What the tree was built from (list content and chaser), to rebuild
     *  only when it changes. */
    QString m_builtFor;
    bool m_treeDirty = true;

    QLabel *m_header = nullptr;
    QComboBox *m_followBox = nullptr;
    QLabel *m_timecode = nullptr;
    QLabel *m_mode = nullptr;
    int m_modeTheme = -1;               //!< StateColours::theme() its sheet was made for
    QLabel *m_blind = nullptr;
    static QPointer<QAction> s_modeAction;
    static QPointer<QAction> s_blindAction;
    /** The mode action a click may use now, or null. */
    QAction *modeAction() const;
    QAction *blindAction() const;
    void refreshModeTip(const QString &word, bool live, bool rehearsal);
    void refreshBlind();
    void placeBlind();
    QHBoxLayout *m_head = nullptr;          //!< the Run tab's header; null in the VC sizes
    QHBoxLayout *m_blindRow = nullptr;      //!< the message row, with room for BLIND
    QTreeWidget *m_tree = nullptr;
    QLineEdit *m_loadCue = nullptr;
    QPushButton *m_loadBtn = nullptr;
    CueListFollow *m_scrollFollow = nullptr;
    qint64 m_followKey = -1;     // what the list last scrolled to
    QLabel *m_now = nullptr;
    QLabel *m_machines = nullptr;           //!< the Run tab: machinesText()
    QLabel *m_moves = nullptr;              //!< the Run tab: movesText()
    QWidget *m_handDone = nullptr;          //!< the Run tab: refreshHandDone()'s buttons
    QList<QPair<quint32, quint32> > m_handCalls;    //!< each one's fixture and call
    QStringList m_handWords;                //!< and its text
    QLabel *m_next = nullptr;
    QLabel *m_subNext = nullptr;
    QLabel *m_tcNext = nullptr;         //!< the next cue at a timecode (TimecodeCues)
    /** Board Q351, Full only: what is parked -- held over every cue -- by
     *  name, with Unpark; hidden while nothing is. No count. */
    QWidget *m_parkedBox = nullptr;
    class QListWidget *m_parked = nullptr;
    QPushButton *m_unpark = nullptr;
    void refreshParked();
    /** Full only: the column under STOP ALL and Blackout -- hazards and
     *  spotters (HazardPanel), the crew with its ready check, the other
     *  remotes (RemoteStatus), what is parked. Hidden with nothing to say. */
    QScrollArea *m_side = nullptr;
    QWidget *m_safety = nullptr;        //!< STOP ALL and Blackout, the column's width
    HazardPanel *m_hazards = nullptr;
    StateRows *m_crewRows = nullptr;
    StateRows *m_remoteRows = nullptr;
    ReadyCheckPanel *m_readyCheck = nullptr;
    RemoteStatus m_remotes;
    /** Every row in view: details go first, then the rows pair up */
    void fitSide();
    void refreshHazards();
    void refreshRemotes();
    /** What the next cue does with the hazards (HazardPanel::next()), in the
     *  NEXT pane */
    QLabel *m_nextHazards = nullptr;
    void refreshNextHazards();
    void elideNextHazards();
    /** The Name column keeps room for the names: number, timing and note
     *  give up their spare width first (Full only) */
    void fitColumns();
    bool m_showStandby = false;         //!< bring the next cue's row into view, once
    bool m_columnsDragged = false;      //!< a hand sized them: left alone
    quint32 m_hazardNextCue = 0xFFFFFFFF;
    QToolButton *m_go = nullptr;
    QToolButton *m_subGo = nullptr;
    QToolButton *m_subBack = nullptr;
    QToolButton *m_back = nullptr;
    QToolButton *m_pause = nullptr;
    QToolButton *m_stop = nullptr;
    /** UX review M2: in Operate the Stop button takes two presses -- the
     *  first arms it (red, "Press Again") for kStopArmMs, the second stops
     *  the list. A missed Pause, beside it, must not end the show. The
     *  keyboard Stop All and the pad's e-stop stay one action. */
    QTimer *m_stopArm = nullptr;
    static constexpr int kStopArmMs = 3000;
    void stopPressed();
    void disarmStop();
    /** Q62: no main cue list -- what that means, and Upgrade (Run tab). */
    QWidget *m_empty = nullptr;
    QPushButton *m_upgrade = nullptr;
    QLabel *m_emptyText = nullptr;

    // The VC sizes.
    QWidget *m_info = nullptr;
    QWidget *m_buttons = nullptr;
    QWidget *m_secondary = nullptr;
    QProgressBar *m_fade = nullptr;
    CueRunnerHandle *m_infoHandle = nullptr;
    CueRunnerHandle *m_goHandle = nullptr;
    QList<QLabel *> m_upcoming;
    QStringList m_upcomingTexts;
    int m_upcomingCount = 2;
    bool m_showTimecode = true;
    bool m_showSecondary = true;
    bool m_showSubGo = true;
    int m_buttonHeight = 64;
    int m_goShare = 70;
    bool m_handlesLocked = false;
    bool m_interactive = true;
    int m_flags = 0;
    /** A handle's drag: the height or share it started from. */
    int m_dragFrom = 0;
private:
    void refreshFocusArmed();
    /** The Venue focus button: greyed, with why, with nothing to focus. */
    void refreshFocusCalls();
    void refreshPadRun();
    void refreshEditLive();
    void refreshPhoneGo();
    QToolButton *m_phoneGoBtn = nullptr;
    QToolButton *m_focusCallsBtn = nullptr;
    QToolButton *m_rehearseBtn = nullptr;
    QToolButton *m_keepTimingBtn = nullptr;
    class RehearsalRun *m_run = nullptr;
    void refreshKeepTiming();
    class ListRehearse *m_listRehearse = nullptr;
    void refreshRehearse();
    /** The pad's Run role (0.4): on / off, and armed while LB is held. */
    QToolButton *m_padRunBtn = nullptr;
    QToolButton *m_editLiveBtn = nullptr;
    CueRunnerFrame *m_padFrame = nullptr;
    QWidget *m_focusArmed = nullptr;
    QLabel *m_focusArmedLabel = nullptr;
    /** The Run tab's message row: always there at one height, so a message
     *  that comes or goes never moves a control (GO held, the crash offer,
     *  venue focus, the pad's hit). */
    QWidget *m_messages = nullptr;
    /** More messages than the row holds: the rest folded here (listed on
     *  hover and click, with their buttons). */
    QToolButton *m_messagesMore = nullptr;
    /** "No messages", dim, while the row is empty. */
    QLabel *m_messagesQuiet = nullptr;
    bool m_fittingMessages = false;
    bool m_fitMessagesPending = false;
    /** Shows the row's messages by priority, each whole or folded under
     *  +N More; never resizes the row. */
    void fitMessages();
    void scheduleFitMessages();
    /** Clicking +N More: a panel with each folded message whole (its full
     *  sentence, wrapped) and its own buttons, each clicking the row's
     *  button -- the same slot, so a folded crash offer still loads. Not a
     *  popup: a child over the cue list only (never over GO, the transport
     *  or the group masters, scrolling inside), so a click on GO is GO.
     *  Closes on its ×, Esc, a second click on +N More or after an action. */
    void toggleMorePanel();
    /** Fills and places the open panel (again when the folded set changes). */
    void fillMorePanel();
    void closeMorePanel();
    QPointer<QFrame> m_morePanel;
    QPointer<QWidget> m_moreContent;
    /** 0 a GO held, 1 a controller unplugged, 2 the crash offer, 3 the rest. */
    int messagePriority(const QWidget *w) const;
    static QString messageText(const QWidget *w);
    /** A message in the row on or off (wanted; fitMessages() decides if it is
     *  shown whole or folded). */
    void setMessageShown(QWidget *w, bool on);
    bool isMessageShown(const QWidget *w) const;
    /** The window's notice line, lent to the message row: handed back
     *  (parentless) before the row goes. */
    void releaseGuests();
    /** Scoped hits (Q157): the VC buttons whose armed hit overrides a
     *  wider one now -- "HIT 1: Strobe ↳ overrides Blackout" (Run tab). */
    void refreshHitsNow();
    QLabel *m_hitsNow = nullptr;
    /** The pad's hit buttons while armed, "Hits ▸ hold RT: A H1 Staff
     *  Slam": PadRun::armedHitText(), its hitChanged() (rule 2). */
    void refreshPadHit();
    QLabel *m_padHit = nullptr;
    /** The hit strip under GO: a button for each hit armed now, narrowest
     *  place first. Each fires through a VCButton that holds the hit (the
     *  one path a Virtual Console button takes), in Operate only. */
    void refreshHitStrip();
    void fitHitStrip();
    QScrollArea *m_hitScroll = nullptr;
    QWidget *m_hitStrip = nullptr;
    QString m_hitStripKey;
    QHash<quint32, QPointer<VCButton>> m_hitProxies;
    /** The proxies' home: parentless and never shown, so a rebuild or a
     *  resize of the layout does not take an on hit's VCButton with it. */
    QWidget *m_hitHome = nullptr;
    void letGoProxy(VCButton *proxy);
    void refreshGoHeld();
    QLabel *m_goHeld = nullptr;
    QToolButton *m_focusStart = nullptr;
    /** The crash-resume offer (Run tab): its words and buttons. */
    void refreshResume();
    QWidget *m_resumeBar = nullptr;
    QLabel *m_resumeText = nullptr;
    QPushButton *m_resumeLoad = nullptr;
    QPushButton *m_resumeDismiss = nullptr;
    /** The CueResume whose offerChanged() this runner follows. */
    QPointer<QObject> m_resumeFollowed;

    /* R1: the panes, GO's key, the safety strip. */
    void refreshGlance(Chaser *ch, quint32 listId, int cur, int curSub, int standby,
                       bool loaded, int loadedSub, int progress, bool heldDeleted);
    void applyGlanceColours();
    QFrame *m_onStage = nullptr;
    QLabel *m_onStageCaption = nullptr;
    QLabel *m_onStageName = nullptr;
    QProgressBar *m_onStageFade = nullptr;
    QFrame *m_standbyPane = nullptr;
    QLabel *m_standbyCaption = nullptr;
    QLabel *m_standbyName = nullptr;
    QLabel *m_standbyInfo = nullptr;
    QLabel *m_goKey = nullptr;
    struct PadKey
    {
        QToolButton *button;
        QLabel *label;
        PadRun::Action action;
    };
    QList<PadKey> m_padKeys;
    QString m_goPadKeys;        //!< PadRun::keysNow(Go), kept between its changes
    /** A small line inside @p button, under its word. */
    QLabel *makeKeyLabel(QToolButton *button, const QString &name);
    static void placeKeyLabel(QLabel *label);
    void addPadKey(QToolButton *button, PadRun::Action action, const QString &name);
    void refreshPadKeys();
    void refreshGoKey();
    QLabel *m_ready = nullptr;
    QToolButton *m_stopAllBtn = nullptr;
    QToolButton *m_blackoutBtn = nullptr;
    QShortcut *m_spaceGo = nullptr;
    void refreshSpaceGo();
    bool m_hasSubCues = false;
    bool m_listHasSubHits = false;          //!< some cue's hits are on Sub GO, for m_subHitsList
    quint32 m_subHitsList = 0xFFFFFFFF;

    /* R3: the recovery strip. */
    void setRecovery(Recovery kind, const QString &text, const QString &action, const QString &cue);
    void clearRecovery();
    void onCueTaken(int command, quint32 chaserId, int fromStep, int step);
    void onListStopped(quint32 chaserId);
    void onBlackoutChanged(bool on);
    /** Design: everything was stopped (ShowTreeController::holdForStop()). */
    void onStopHeld(bool on);
    quint32 stoppedCue() const;
    void showStoppedCue();
    /** S: the stage beside the list at Student level (Full only). */
    void syncStagePane();
    class QHBoxLayout *m_midRow = nullptr;
    class StagePane *m_stagePane = nullptr;
    QToolButton *m_stageBtn = nullptr;  //!< on or off, above Student level
    QFrame *m_recoverBar = nullptr;
    QLabel *m_recoverText = nullptr;
    QPushButton *m_recoverAct = nullptr;
    QPushButton *m_recoverDismiss = nullptr;
    Recovery m_recovery = NoRecovery;
    QString m_recoverCue;
    /** The step last seen playing (updateStates()): what a Stop stopped. */
    int m_lastPlayingStep = -1;
};

/** @} */

#endif
