/*
  Q Light Controller
  showmanager.h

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

#ifndef SHOWMANAGER_H
#define SHOWMANAGER_H

#include <QGraphicsView>
#include <QWidget>
#include <QList>
#include <QHash>

#include <QPointer>
#include <QElapsedTimer>
#include <QKeySequence>
#include "multitrackview.h"
#include "boardtransport.h"
#include "sequenceitem.h"
#include "trackitem.h"
#include "scene.h"
#include "show.h"
#include "doc.h"
#include "teachingsettings.h"
#include "rehearsal.h"
#include "rehearsebar.h"
#include "qlcui_export.h"

class QComboBox;
class QKeyEvent;
class ComboMenuButton;
class QHBoxLayout;
class QVBoxLayout;
class QXmlStreamWriter;
class QXmlStreamAttributes;
class ViewerDock;
class StagePane;
class QCheckBox;
class QSplitter;
class QToolBar;
class QToolButton;
class QSpinBox;
class QAction;
class QLabel;
class QMenu;
class QTreeWidgetItem;
class QTimer;
class Doc;
class Function;
class FunctionsTreeWidget;
class TransportClick;
class QShortcut;
class QHBoxLayout;
class OperatorVoice;

/** @addtogroup ui_shows
 * @{
 */

class QLC_UI_EXPORT ShowManager final : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY(ShowManager)

    /*********************************************************************
     * Initialization
     *********************************************************************/
public:
    ShowManager(QWidget* parent, Doc* doc);
    ~ShowManager();

    /** Get the singleton instance */
    static ShowManager* instance();

    /** Start from scratch; clear everything */
    void clearContents();

    /** Match the main window's icon/text display preference
     *  ("workspace/tabLabelMode"). */
    void applyToolbarLabelMode();

    /** A Show Tree cue's Play / Stop timeline (TimelineCues' player): plays
     *  @a show from @a ms as Play does here -- shown on this tab, with the
     *  count-in when one is set -- or stops it (@a ms < 0). False: not
     *  this tab's to do (the engine does it). */
    bool playForCue(Show *show, qint64 ms);

    /*********************************************************************
     * Timeline control (global coordination — Operate mode)
     *********************************************************************/
public:
    /** True when the timeline is actively driving the rig: Operate mode, a show
     *  running, and not suspended. Drives the footer "under timeline control"
     *  indicator. */
    bool timelineControlActive() const;

    /** True when a running timeline has been suspended (VC takeover). */
    bool timelineSuspended() const;

    /** Suspend/resume the running show's output (keeps the playhead position).
     *  No-op when no show is running. Emits timelineControlChanged(). */
    void setTimelineSuspended(bool enable);

    /** Toggle timeline suspend on the running show (for the MIDI-mappable VC
     *  action / global button). No-op when no show is running. */
    void toggleTimelineSuspended();

    /** Id of the currently-selected show (invalid if none). */
    quint32 currentShowId() const;

    /** Arm/disarm timecode-follow on the current show (global control). */
    void setFollowTimecode(bool enable);
    bool followTimecode() const;
    void toggleFollowTimecode();

    /*********************************************************************
     * Rehearse (board Q445; docs/features/shows.md, "Rehearse")
     *********************************************************************/
public:
    /** Why Rehearse can't start on the current show now (no show, it
     *  follows timecode, Operate, nothing to call); empty: it can */
    QString rehearseBlockedReason() const;
    /** Rehearse the current show from the playhead: @p student calls it,
     *  scored by @p settings (saved with the show). The Show plays, video
     *  inline in the viewer, real output and show control held, each GO
     *  scored, not sent. False (said on the status line) when it can't. */
    bool startRehearsal(const QString &student, const TeachingSettings::Rehearse &settings);
    /** Ends it: the show stops, output and the GOs are as they were, and
     *  (@p report) the report opens */
    void endRehearsal(bool report = true);
    Rehearsal *rehearsal() const { return m_rehearsal.data(); }
    /** The tracks Rehearse calls in @p show: its Train tracks (Q444 B)
     *  when it has any, else every track */
    static Rehearsal::TrackFilter rehearsalFilter(const Show *show);
    RehearseBar *rehearseBar() const { return m_rehearseBar; }
    /** The last report opened (null: none, or closed) */
    RehearseReportDialog *rehearseReport() const { return m_rehearseReport.data(); }
    QAction *rehearseAction() const { return m_rehearseAction; }

private slots:
    /** Play ▾ ▸ Rehearse…: the start dialog, or End Rehearse */
    void slotRehearse();

private:
    /** A GO from the Shows tab while rehearsing (Space, Return, the bar) */
    void rehearseGo();
    void updateRehearseAction();
    QAction *m_rehearseAction = nullptr;
    QPointer<Rehearsal> m_rehearsal;
    RehearseBar *m_rehearseBar = nullptr;
    OperatorVoice *m_rehearseVoice = nullptr;
    QPointer<RehearseReportDialog> m_rehearseReport;
    QList<QShortcut *> m_rehearseGoKeys;
    QKeySequence m_playKeyBeforeRehearse;
    bool m_viewerBeforeRehearse = false;

    /*********************************************************************
     * The viewer (docs/features/shows.md, "The viewer")
     *********************************************************************/
public:
    /** The video under the playhead, above the tracks (Q442) */
    ViewerDock *viewerDock() const { return m_viewerDock; }
    /** On show (docked, or in its own window) */
    bool viewerShown() const { return m_viewerShown; }
    /** The person's (or the show's) own word: until said otherwise, on each
     *  timeline with a video on it (foldViewer()) */
    void setViewerShown(bool shown);
    /** Its height above the tracks while docked (px) */
    int viewerHeight() const;
    /** Its state in the show: <Viewer> in the show's AppState, and back */
    void saveViewerState(QXmlStreamWriter *doc) const;
    void loadViewerState(const QXmlStreamAttributes &attrs);
    /** @p sf's clip in the viewer: shown, and the playhead on the clip
     *  unless it is there already or the show plays (Show in Viewer) */
    void showInViewer(ShowFunction *sf);
    /** The video clips under @p ms on the current show, the top track's
     *  first */
    QList<QPair<Track *, ShowFunction *> > videosAt(quint32 ms) const;

    /** The rig beside the viewer (0.7; docs/features/shows.md, "The rig
     *  beside the viewer"): the Rig Overview's live picture in the strip
     *  above the tracks, right of the viewer, or alone when the viewer is
     *  hidden or in its own window. Made the first time it is asked for. */
    StagePane *rigPane() const { return m_rigPane; }
    bool rigShown() const { return m_rigShown; }
    void setRigShown(bool shown);
    /** The functions list left of the tracks (View ▸ Functions List; kept
     *  per computer) */
    bool functionsListShown() const;
    void setFunctionsListShown(bool shown);
    /** Its width beside the viewer while both are docked (px) */
    int rigWidth() const;

private:
    /** The strip above the tracks shown while the viewer (docked) or the
     *  rig is; the two side by side at the rig's width. @p reapply: its
     *  height (and widths) set again, as after it was hidden */
    void syncViewerRow(bool reapply = false);
    /** The viewer to the playhead at @p ms (the cursor's when < 0): the
     *  clip there, followed while it plays, else its frame decoded there */
    void updateViewer(qint64 ms = -1);
    /** A video clip was put on the timeline: the first opens the viewer */
    void noteVideoPlaced();
    /** The viewer on show, folded away on a timeline with no video clip (a
     *  black box in the best place on the page) and back on one with a clip.
     *  Not one asked for here by hand (View ▸ Video), nor one in a window of
     *  its own. After another timeline, a clip added or removed, a show read. */
    void foldViewer();
    /** m_showview->addVideo(), then noteVideoPlaced() */
    void addVideoItem(Video *video, Track *track, ShowFunction *sf = NULL);
    /** The number of video clips on the current show's tracks */
    int videoClipCount() const;
    /** Any show of the document has a video clip on a track */
    bool docHasVideoClips() const;
    /** The viewer follows the clips' outputs as they start and stop (a
     *  Test play in Design, say): VideoProvider::outputChanged */
    void linkVideoProvider();
    QPointer<QObject> m_linkedVideoProvider;
    ViewerDock *m_viewerDock = nullptr;
    QSplitter *m_viewerSplit = nullptr;
    /** The strip above the tracks: the viewer, then the rig */
    QSplitter *m_viewerRow = nullptr;
    StagePane *m_rigPane = nullptr;
    /** The Rig button on the viewer's bar */
    QToolButton *m_rigButton = nullptr;
    bool m_rigShown = false;
    int m_rigWidth = 0;
    bool m_viewerShown = false;
    bool m_viewerFolded = false;    //!< wanted, but this timeline has no video: back by itself
    quint32 m_viewerAskedOn = UINT_MAX;     //!< the timeline with no video it was asked for on
    /** The show said how the viewer was (its <Viewer>): not decided here */
    bool m_viewerStateFromShow = false;
    int m_viewerHeight = 0;
    /** Show in Viewer's clip: shown while under the playhead, over the top
     *  track's */
    QPointer<ShowFunction> m_viewerPreferred;

signals:
    /** Emitted when the FunctionManager's tab is de/activated */
    void functionManagerActive(bool active);

    /** Emitted when the timeline-control state changes (running/suspended/mode)
     *  so global indicators (footer, toolbar) can refresh. */
    void timelineControlChanged();

    /** Emitted when the current show's timecode-follow arming changes. */
    void followTimecodeChanged(bool enabled);

    /** A line for the app's footer: why a transport press did nothing
     *  (following timecode). */
    void said(const QString &text);
    /** The said() that follows is a refusal: what was asked did not happen. */
    void refused(const QString &text);

protected:
    /** @reimp */
    void showEvent(QShowEvent* ev) override;

    /** @reimp */
    void hideEvent(QHideEvent* ev) override;

    /** @reimp: the page's own keys (pageKeyAction()) */
    bool event(QEvent *ev) override;
    /** The page action (New sequence ⌘E, Add a track ⌘N, Duplicate ⌘D)
     *  whose key @a ke is, while it can act; null otherwise. */
    QAction *pageKeyAction(const QKeyEvent *ke) const;

protected:
    static ShowManager *s_instance;

    Doc *m_doc;
    /** Currently selected show */
    Show *m_show;
    /** Currently selected track */
    Track *m_currentTrack;
    /** Currently selected scene */
    Scene *m_currentScene;
    /** Scene editor instance reference */
    QWidget *m_sceneEditor;
    /** Right editor instance reference (can edit Chaser, Audio, Video) */
    QWidget *m_currentEditor;
    /** ID of the Function currently edited on the right */
    quint32 m_editorFunctionID;

    /** Index of the currently selected Show
     * (basically the m_showsCombo index) */
    int m_selectedShowIndex;

    /** Track if cursor is interactively being moved during pause */
    bool cursorMovedDuringPause;

private:
    void showSceneEditor(Scene *scene);
    void hideRightEditor();
    void showRightEditor(Function *function);

private:
    QSplitter *m_splitter; // main view splitter (horizontal)
    QSplitter *m_vsplitter; // multitrack view splitter (vertical)
    MultiTrackView *m_showview;
    /** Drag source: functions to drop onto timeline tracks */
    FunctionsTreeWidget *m_funcTree;

    /** Add a function to a track at a given start time, creating the right
     *  timeline item for its type (scenes are wrapped in a Sequence). Returns
     *  the created ShowFunction (for collision resolution), or NULL. */
    ShowFunction *addFunctionToTrack(Function *f, Track *track, quint32 startTime);

    /** Stop + wait for the runner before a structural edit, so the timer thread
     *  isn't walking the track/ShowFunction lists we're about to mutate (UAF). */
    void stopForStructuralEdit();

    /*********************************************************************
     * Menus, toolbar & actions
     *********************************************************************/
protected:
    void initActions();
    void initToolbar();
    void updateShowsCombo();
    void updateMultiTrackView();
    /** A mixer board's Timeline mode (BoardTransport, the iCON P1-M's
     *  TRACK): its transport, jog and strips play and work this view.
     *  Only the main Timeline (instance()) is handed to it. */
    void registerBoardTransport();
    /** The playhead to @p ms: a running show is restarted there, a stopped
     *  or paused one has its cursor moved (the board's REW, FF and jog). */
    void boardSeek(quint32 ms);
    /** A click on the ruler or a track put the playhead at @p ms. A running
     *  show seeks there and plays on in Design; in Operate, or with the show
     *  locked, only with ⌥ held (two controls, as a board's SHIFT + FF):
     *  a click alone leaves the show where it plays and the footer says how. */
    void clickSeek(quint32 ms, Qt::KeyboardModifiers mods);
    /** Markers that follow a cue go to its first clip's start: called by
     *  every edit that moves or places a clip, inside its undo step. */
    void syncFollowedMarkers();
    /** The playhead to the previous (-1) or next (+1) marker; back from
     *  just after a marker (under half a second) goes to the one before it,
     *  as a DAW's. A playing show jumps and plays on. ⌥← / ⌥→ and a
     *  board's Rewind / FF. */
    /** @p dir -1: the marker before the playhead, or the start; +1: the
     *  next marker, and with @p toEnd (the board's FF) the end of the show
     *  when there is none ahead (the keyboard's Alt+Right stays). */
    void jumpToMarker(int dir, bool toEnd = false);
    QPointer<BoardTransport> m_boardTransport;
    /** A board's seek restarted the running show: where to, and when (ms
     *  since the epoch). The stopped show's last times arrive queued after
     *  it, and are not where the show is (slotUpdateTimeAndCursor()). */
    quint32 m_boardSeekTo = 0;
    qint64 m_boardSeekAtMs = 0;

private:
    bool checkOverlapping(quint32 startTime, quint32 duration);
    /** An item doesn't fit where the playhead is: says what to do about it */
    void sayNoRoom(quint32 duration);

    /** The earliest start at or after @p start where a clip of @p duration
     *  fits on @p track without overlapping one already there (touching is
     *  fine: songs sit one after another). */
    quint32 firstFreeStart(Track *track, quint32 start, quint32 duration) const;
    /** Put @p audio on @p track at the cursor, or after the clip in the way
     *  (said in the footer). @p duration 0 = the file's own length; @p at
     *  < 0 = the cursor. */
    ShowFunction *placeAudio(Audio *audio, Track *track, quint32 duration = 0, qint64 at = -1);

    /** Show exactly one of the manual-transport / MTC-indicator toolbar
     *  widgets, matching @p followingMtc. Called from both
     *  slotFollowMtcToggled() and updateMultiTrackView() — the latter
     *  syncs the follow state via blockSignals() when the active show
     *  changes, which bypasses the toggled()-driven slot. */
    void updateTransportVisibility(bool followingMtc);

    /** The show follows timecode (the show's own flag, whichever surface
     *  armed it): the transport bar is shown greyed out, Space and the
     *  timeline keys do nothing to the show and say so. */
    bool followingTimecode() const;
    /** The transport controls enabled, and their tooltips, for the follow
     *  state and the play state (To Start only when stopped). */
    void updateTransportEnabled();
    /** Why a transport control does nothing while following: to the
     *  timeline's status line and the app's footer. */
    void sayFollowingTimecode();
    static QString followingTimecodeWhy();

    /** True while the timeline plays (running, not paused, and not a Design
     *  preview held in Operate, which Play claims). */
    bool transportPlaying() const;
    /** The play chip says what a press does: Stop while it plays, Play
     *  when it doesn't -- from the show's real state, whatever stopped it. */
    void updatePlayStopChip();

    QToolBar *m_toolbar;
    QToolBar *m_bottomToolbar;  //!< grid/snap row below the main toolbar, mirrors the 2D view's
    QToolButton *m_showButton;  //!< "Show" dropdown: New/Rename/Delete show
    QToolButton *m_editButton;  //!< "Edit" dropdown: add Track/Sequence/Audio/Video + edit actions
    QToolButton *m_lengthButton; //!< "Length…" show-duration setter
    QToolButton *m_playStopButton; //!< Play/Stop toggle, Stop (and back to 0) in the dropdown
    QWidget *m_transportManualWidget; //!< Play/Stop + time division + BPM — manual (non-MTC) mode
    QWidget *m_transportMtcWidget;    //!< MTC-following indicator + TC offset — MTC mode
    // QToolBar::addWidget() implicitly wraps a widget in a QWidgetAction; a
    // later toolbar layout recompute (e.g. setToolButtonStyle()) re-syncs the
    // widget's visibility FROM that action, silently undoing a plain
    // widget->setVisible() call. Toggle visibility through these actions
    // instead so it sticks — see updateTransportVisibility().
    QAction *m_transportManualAction;
    QAction *m_transportMtcAction;
    QAction *m_lengthAction = nullptr;  //!< the transport sits before it on the clock's row
    QAction *m_editAction = nullptr;
    /** "View" dropdown: what the page shows (the video, the rig, the
     *  functions list), each on or off (0.7, his ask 2026-12-22) */
    QToolButton *m_viewButton = nullptr;
    QAction *m_viewVideoAction = nullptr;
    QAction *m_viewRigAction = nullptr;
    QAction *m_viewFunctionsAction = nullptr;
    /** The View menu's ticks as the page is now */
    void updateViewMenu();
    /** The transport on the clock's row, compacted step by step as the row
     *  narrows (applyTransportCompaction()), then the lower-use controls
     *  fold into its ⋯ (applyTransportOverflow()). Never a second row. */
    void updateTransportFit();
    void applyTransportCompaction(int level);
    /** The ⋯ menu: 0 nothing in it .. 3 the time division, Click, Snap, A and B */
    void applyTransportOverflow(int stage);
    int m_overflowStage = -1;
    QHBoxLayout *m_transportLay = nullptr;
    QToolButton *m_moreButton = nullptr;
    QWidget *m_morePanel = nullptr;
    QVBoxLayout *m_moreLay = nullptr;
    bool m_fittingTransport = false;
    int m_transportFitLevel = -1;
    int m_transportFitWidth = -1;
    Qt::ToolButtonStyle m_baseToolStyle = Qt::ToolButtonTextUnderIcon;
    /** @a style as the toolbar's buttons take it where the toolbar is now:
     *  in the top bar (MainBar hosts it) words go beside the icons, never
     *  under them -- one slim row (MainBar::restyleHostedTools()) */
    Qt::ToolButtonStyle styleWhereShown(Qt::ToolButtonStyle style) const;
    QToolButton *m_followMtcButton; //!< authoritative Timer/MTC toggle for this show (m_followMtcAction)
    /** The shows, the model of m_showsButton (hidden) */
    QComboBox *m_showsCombo;
    /** Which show the timeline is on: its name, the shows in its menu */
    ComboMenuButton *m_showsButton = nullptr;
    QLabel *m_timeLabel;
    /** The timeline's status line: what a drop did, or why it didn't. */
    QLabel *m_statusLabel = nullptr;
    void setStatus(const QString &text);
    /** Operate locks the show: true (and the status line and the footer
     *  say so, OperateLock::refusedText()) when an edit must be refused */
    bool refuseWhileLocked();
    /** The New Show dialog (the show's name, @p suggested filled in):
     *  false when cancelled */
    bool askShowName(const QString &suggested, QString *name);
    /** A new show named @p name, made the current one; NULL if it could
     *  not be added */
    Show *createShow(const QString &name);
    /** Right-click entries of the track sidebar / an item (the hook of the view). */
    void fillContextMenu(QMenu *menu, Track *track, ShowItem *item);
    /** The Edit menu's add actions (track, sequence, audio, video), appended. */
    void addEditAddActions(QMenu *menu);
    /** Right-click entries of the Functions sidebar: on a function, add it
     *  at the playhead (the selected track, or a new one) or open it; on a
     *  category or empty space, make a new one of that kind. */
    void fillFunctionTreeMenu(QMenu *menu, QTreeWidgetItem *item);
    /** A new function of @a type (Scene, Chaser, Collection, RGB Matrix,
     *  EFX), selected in the sidebar. Its id (invalid: none made). */
    quint32 newFunctionFromSidebar(int type);
    static QString newFunctionLabel(int type);
    /** Function @a fid in its editor: Build's Workbench, or (no Build tab)
     *  the editor beside the timeline. */
    void openFunctionEditor(quint32 fid);
    QAction *m_addShowAction;
    QAction *m_renameShowAction;
    QAction *m_deleteShowAction;
    QAction *m_addTrackAction;
    QAction *m_addSequenceAction;
    QAction *m_addAudioAction;
    QAction *m_addVideoAction;
    QAction *m_copyAction;
    QAction *m_pasteAction;
    QAction *m_duplicateAction = nullptr;    ///< Edit ▸ Duplicate, ⌘D
    QAction *m_selectAllAction = nullptr;    ///< Edit ▸ Select All, ⌘A
    QAction *m_deleteAction;
    QAction *m_colorAction;
    QAction *m_lockAction;
    QAction *m_timingsAction;
    QAction *m_snapGridAction;
    QAction *m_stopAction;
    QAction *m_playAction;
    QComboBox *m_timeDivisionCombo;     //!< the model of m_timeDivisionButton (hidden)
    ComboMenuButton *m_timeDivisionButton = nullptr;
    QSpinBox *m_bpmField;

    /*********************************************************************
     * Transport bar (docs/design/TIMELINE_TRANSPORT.md)
     *********************************************************************/
    /** Go to start, cycle, A / B, count-in and click, in the manual cluster */
    void initTransportBar(QHBoxLayout *lay);
    /** The show's tempo (BPM) and beats in a bar (Time: 4) */
    int transportBpm() const;
    int beatsPerBar() const;
    double beatMs() const { return 60000.0 / double(qMax(1, transportBpm())); }
    /** The song with its own tempo under @p ms (an audio item's, Q400),
     *  else null: the show's tempo */
    const ShowSongTempo *songAt(quint32 ms) const;
    /** A beat's length at @p ms: the song's there, else the show's */
    double beatMsAt(quint32 ms) const;
    /** The beat number at @p ms (beat 0: the song's first downbeat, or the
     *  show's start) */
    qint64 beatIndexAt(quint32 ms) const;
    /** The position display's text for @p ms: bar.beat with a tempo, else
     *  time. Inside a song with its own tempo its bars, counted from its
     *  first downbeat (the lead-in reads 0.x). */
    QString positionText(quint32 ms) const;
    /** Song Tempo... of an audio item: the tempo dialog, one Undo step */
    void editSongTempo(AudioItem *item);
    /** A song's silent lead-in before its first downbeat, skipped (the left
     *  trim set to it, the clip where it was): bar 1 is the first thing
     *  heard. One Undo step. */
    void skipSilentLeadIn(AudioItem *item, qint32 ms);
    /** The beats in a bar at show time @p ms: a song's own meter inside it,
     *  else the show's Time division */
    int beatsPerBarAt(quint32 ms) const;
    /** The first bar line at or after @p ms (a song's inside it), for a
     *  count-in that lands on the bar */
    quint32 nextBarAt(quint32 ms) const;
    /** The first beat at or after @p ms (a song's own grid inside it), for
     *  a count-in that lands on the beat after the playhead */
    quint32 nextBeatAt(quint32 ms) const;
    /** Find the tempo of the audio items just placed for @p functions */
    void detectSongTempos(const QList<quint32> &functions);
    /** The snap menu on the transport bar: Bar, Beat, 1/2, 1/4, Off
     *  (the button; the combo is its hidden model) */
    QComboBox *m_snapCombo = nullptr;
    ComboMenuButton *m_snapButton = nullptr;
    void slotSnapChosen(int index);
    /** The cycle to the show, the ruler and the buttons */
    void applyCycle();
    /** A usable cycle around the playhead when none is set: the section under
     *  it, else four bars from it */
    void defaultCycleRange();
    /** Count-in bars chosen (0 none) and whether one is counting now */
    int countInBars() const;
    bool countingIn() const;
    void cancelCountIn();
    /** The metronome: a click when the beat at @p ms changes while playing */
    void clickOnBeat(quint32 ms);
    bool eventFilter(QObject *obj, QEvent *ev) override;

    QToolButton *m_goStartButton = nullptr;
    QToolButton *m_cycleButton = nullptr;
    QToolButton *m_cycleAButton = nullptr;
    QToolButton *m_cycleBButton = nullptr;
    QComboBox *m_countInCombo = nullptr;        //!< the model of m_countInButton (hidden)
    ComboMenuButton *m_countInButton = nullptr;
    QToolButton *m_clickButton = nullptr;
    QAction *m_goStartAction = nullptr;
    QAction *m_cycleAction = nullptr;
    QAction *m_clickAction = nullptr;
    /** Each control's own tooltip, put back when follow is turned off */
    QHash<QObject *, QString> m_transportTips;
    QShortcut *m_followSpaceShortcut = nullptr;
    /** The timecode offset's button: "Timeline 0 = 01:00:00", short only
     *  at the narrowest step */
    QToolButton *m_tcOffsetButton = nullptr;
    bool m_tcOffsetShort = false;
    void updateTcOffsetText();
    TransportClick *m_click = nullptr;
    QTimer *m_countInTimer = nullptr;
    int m_countInLeft = 0;      //!< beats still to count in
    int m_countInTotal = 0;     //!< beats in this count-in
    /** The count-in's beats are kept on this clock (each timer re-armed to
     *  the next beat's time, so they never drift); the roll's time on it */
    QElapsedTimer m_countInClock;
    double m_countInBeatMs = 0;
    qint64 m_countInRolledAt = -1;
    /** Where the count-in rolls from (a bar line, to the ms) */
    quint32 m_countInFrom = 0;
    bool m_rollFromCountIn = false;
    /** Timecode came, but everything was stopped by hand: it starts the
     *  timeline with the next GO (ShowControl::timecodeWaits()). */
    bool m_followHeldBack = false;
    /** The songs primed during the count-in (bench 1.10b): their outputs open
     *  and read ahead, so the song starts on its first sample at the roll */
    QList<quint32> m_primedSongs;
    void primeSongsAt(quint32 ms, quint32 preRollMs = 0);
    void releasePrimedSongs();
    quint32 m_cycleStart = 0;
    quint32 m_cycleEnd = 0;
    QPointer<Show> m_cycleShow; //!< the show the cycle was handed to
    qint64 m_lastBeat = -1;     //!< the metronome's last beat
    qint64 m_lastBeatSong = -1; //!< ... and the song it was in (its start; -1 the show)

protected slots:
    void slotGoToStart();
    void slotCycleToggled(bool on);
    void slotSetCycleA();
    void slotSetCycleB();
    void slotCycleDragged(quint32 startMs, quint32 endMs);
    void slotCountInBeat();

private:
    /* MIDI Time Code follow */
    QAction *m_followMtcAction;

protected slots:
    /** Slot called when the user selects a show from
     *  the shows combo box */
    void slotShowsComboChanged(int idx);

    /** Slot called when the user request to add a new show */
    void slotAddShow();
    /** Rename the current show (inline dialog). */
    void slotRenameShow();
    /** Delete the current show (with confirmation). */
    void slotDeleteShow();
    /** Undo the last timeline edit (Ctrl-Z). */
    void slotUndo();

    void slotAddItem();
    void slotAddSequence();
    void slotAddAudio();
    void slotAddVideo();
    /** Audio / video files dropped on the timeline (see MultiTrackView). */
    void slotFilesDropped(const QStringList &paths, quint32 startTime, Track *track);
    void slotFilesDragEntered(const QStringList &paths);
    /** Duplicate the selected item, else the current track (Edit ▸ Duplicate,
     *  Cmd+D on the page). */
    void slotDuplicate();
    /** A clip selected, or a current track: something for Duplicate */
    bool canDuplicate() const;
    /** Edit ▸ Duplicate enabled only while canDuplicate() */
    void updateDuplicateAction();
    void duplicateTrack(Track *track);
    /** The clips again, right after themselves, spaced as they are. */
    void duplicateItems(const QList<ShowItem *> &items);
    /** The track @p sf is on, or null. */
    Track *trackOf(ShowFunction *sf) const;
    void renameItem(ShowItem *item);
    void moveItemsToTrack(const QList<ShowItem *> &items, Track *dest);

    /** Select every clip on the timeline (Edit ▸ Select All, Cmd+A on the
     *  page; a text field keeps its own). */
    void slotSelectAll();

    void slotCopy();
    void slotPaste();
    void slotDelete();

    /*********************************************************************
     * Playback
     *********************************************************************/
protected slots:
    /** Stops the show and everything it runs (songs included): the play chip
     *  and Space while it runs, leaving the tab, the show's end. On a show
     *  already stopped, as at its end, the playhead goes back to the start. */
    void slotStopPlayback();
    /** Stop (the ▾ menu, its key, a board's STOP): stops a running show (or
     *  a count-in) and nothing else; a stopped show's playhead stays (To
     *  Start or REW goes to the start). */
    void slotStopInPlace();
    /** A board's STOP in Operate: a running show is paused (the look holds)
     *  and nothing else -- never claimed, never resumed. */
    void boardPause();
    /** Play, or resume a paused show (a board's play/pause pauses). */
    void slotStartPlayback();
    /** The play chip and Space: Stop while the show plays, else Play. */
    void slotPlayStop();
    void slotShowStopped();
    void slotShowRunningChanged();

    /*********************************************************************
     * MIDI Time Code follow
     *********************************************************************/
protected slots:
    void slotFollowMtcToggled(bool enable);
    void slotTimecodePosition(quint32 msPosition);
    void slotTimecodeRunningChanged(bool running);

private:
    /*********************************************************************
     * Time division
     *********************************************************************/
protected slots:
    void slotTimeDivisionTypeChanged(int idx);
    void slotBPMValueChanged(int value);

    /*********************************************************************
     * UI events
     *********************************************************************/
protected slots:
    void slotViewClicked(QMouseEvent *event);
    void slotShowItemMoved(ShowItem *item, quint32 time, bool moved);

    void slotUpdateTime(quint32 msec_time);
    void slotUpdateTimeAndCursor(quint32 msec_time);
    void slotTrackClicked(Track *track);
    void slotTrackDoubleClicked(Track *track);
    void slotTrackMoved(Track *track, int direction);
    void slotTrackDelete(Track *track);
    void slotChangeColor();
    void slotChangeLock();
    void slotShowTimingsTool();
    void slotShowItemStartTimeChanged(ShowItem *item, int msec);
    void slotShowItemDurationChanged(ShowItem *item, int msec, bool stretch);
    void slotFunctionDropped(quint32 funcID, quint32 startTime, Track *track);
    void slotAddAtRequested(quint32 startTime, Track *track);
    void slotNewTrackRequested();
    void slotItemDroppedBelowTracks(ShowItem *item);
    void slotShowLockedChanged(bool locked);
    void slotTrackColorChangeRequested(Track *track);
    void slotMarkerAddRequested(quint32 time);
    void slotMarkerEditRequested(quint32 time);
    void slotMarkerDeleteRequested(quint32 time);
    void slotMarkerColorRequested(quint32 time);
    void slotMarkerSetCueList(quint32 time);
    /** Follow cue ▸ @p functionId: one undo step */
    void slotMarkerFollow(quint32 time, quint32 functionId);
    /** Unbind: one undo step */
    void slotMarkerUnfollow(quint32 time);
    /** Stop Here on the marker at @p time on or off: one undo step */
    void slotMarkerStopHere(quint32 time, bool on);
    /** Playback reached a Stop Here marker: stopped, the playhead on it */
    void slotStoppedHere(quint32 ms);
    void slotMarkerRelabel(quint32 time, QString label);
    void slotMarkerMoved(quint32 oldStart, quint32 newStart, quint32 newEnd,
                         QString label, QColor color);
    void slotShowLengthChangeRequested(quint32 ms);
    void slotShowEndAtSmpteRequested(quint32 smpteMs);
    void slotToggleSnapToGrid(bool enable);
    void slotChangeSize(int width, int height);
    void slotStepSelectionChanged(int index);

    /*********************************************************************
     * Doc events
     *********************************************************************/
protected slots:
    void slotDocClearing();
    void slotDocLoaded();
    void slotFunctionRemoved(quint32 id);

private:
    /** Play in Operate: an explicit run -- the show for Show-only
     *  fixtures from now on */
    void claimForShow();
    FunctionParent functionParent() const;

    /** May the show currently drive DMX output? In Operate mode: always (VC
        coordination handles priority). In Design mode: only when the Show tab
        is the active/visible tab — the active tab owns the rig, so a background
        show doesn't fight the Programming-tab live preview. */
    bool showMayOutput() const;

    /** Enable/disable the show-scoped toolbar actions (rename/delete show, add
     *  track, …) based on whether a show currently exists. */
    void updateShowControls();

    /*********************************************************************
     * Undo (coarse whole-timeline snapshots)
     *********************************************************************/
private:
    /** One ShowFunction placement on a track. */
    struct SFSnapshot
    {
        quint32 functionID;
        quint32 startTime;
        quint32 duration;
        QColor  color;
        bool    locked;
        double  tempoBpm;
        qint32  downbeatMs;
        quint32 sourceOffset = 0;
        int     tempoSource;
        QVector<TempoPoint> tempoPoints;
        qint32  tempoSteadyFrom;
        int     beatsPerBar = 0;
        bool    cueTimes = false;
    };
    /** One track's identity + its placed functions. */
    struct TrackSnapshot
    {
        QString name;
        bool    mute;
        QColor  color;
        quint32 sceneID;
        // The track's own settings (Shows "Flags"), so an Undo that rebuilds
        // the tracks doesn't reset them.
        bool    locked;
        bool    solo;
        bool    soloSafe;
        bool    holdLast;
        int     playMode;
        int     priority;
        qreal   intensity;
        QList<SFSnapshot> funcs;
    };
    /** The whole timeline of the current show (tracks + markers). */
    struct TimelineSnapshot
    {
        QList<TrackSnapshot> tracks;
        QMap<quint32, ShowMarker> markers;
        /** When it was taken: in order with the Show Tree steps made on a
         *  cue-list clip (PaletteOps::nextUndoStamp()) */
        quint64 stamp = 0;
    };
    /** Whether the Show Tree's last step was made on a cue-list clip
     *  after the last timeline snapshot: Undo takes that back first. */
    bool treeStepIsNewer() const;
    /** Whether the last thing done was Delete show…: Undo takes that back
     *  first, with the step Build made for it (m_deletedShowStamp). */
    bool deletedShowIsNewer() const;

    /** Capture the current show's timeline. */
    TimelineSnapshot captureSnapshot() const;
    /** Rebuild the current show's timeline from a snapshot + refresh the view. */
    void restoreSnapshot(const TimelineSnapshot &snap);
    /** Push a pre-edit snapshot onto the undo stack (bounded). Call at the TOP
     *  of a mutating slot, before it changes the model. No-op if no show. */
    void pushUndoSnapshot();

    QList<TimelineSnapshot> m_undoStack;
    QAction *m_undoAction;
    /** The show m_undoStack belongs to: another show, or another document,
     *  starts it fresh (it restored one show's tracks into another) */
    quint32 m_undoShowId = UINT_MAX;
    void clearUndo();
    quint32 m_deletedShow = UINT_MAX;
    quint64 m_deletedShowStamp = 0;
};

/** @} */

#endif
