/*
  Q Light Controller
  monitor.h

  Copyright (c) Heikki Junnila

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

#ifndef MONITOR_H
#define MONITOR_H

#include <QWidget>
#include <QSet>
#include <QPointer>
#include "performerfill.h"
#include <functional>
#include <QHash>
#include <QList>
#include <QVector3D>
#include <QPointF>
#include <QColor>
#include <QString>

#include "monitorproperties.h"

class MonitorGraphicsView;
class StructureStudioView;
class StageTarget;
class MonitorLayersPanel;
class MonitorInventoryPanel;
class FirstSteps;
class MonitorFixture;
class MonitorLayout;
class QScrollArea;
class QComboBox;
class QSplitter;
class QToolBar;
class QToolButton;
class QSpinBox;
class QAction;
class QLabel;
class Fixture;
class Monitor;
class QTimer;
class Doc;

/** \addtogroup ui_mon DMX Monitor
 * @{
 */

class Monitor final : public QWidget
{
    Q_OBJECT
    friend class FixtureFields;     // the shared fixture rows use the rig helpers
    friend class HelpShots;         // sets up the plot for the help's pictures
    Q_DISABLE_COPY(Monitor)

    /*********************************************************************
     * Initialization
     *********************************************************************/
public:
    /** Get the monitor singleton instance. Can be NULL. */
    static Monitor* instance();

    /** Select @p ids on the plot and scroll to the first (Show Review's Go
     *  There). A fixture not on the plot is skipped. */
    void selectFixturesOnPlot(const QList<quint32> &ids);

    /** Item 10: the rig views draw only the stage targets the cue on show
     *  uses -- Aim looks (lines too) and effects centred on a target, in the
     *  scenes playing and the scene loaded in Build; in Blind, the cue in
     *  edit (@a cueId, invalid: Live). Nothing on show: all of them; Show ▸
     *  All targets: all of them always. */
    void setBlindCue(quint32 cueId);
    void refreshTargetScope();
    /** The stage targets a scene's looks use. */
    static QSet<quint32> targetsUsedBy(Doc *doc, quint32 sceneId);
    /** Show ▸ All targets (per user). */
    bool allTargets() const { return m_allTargets; }
    void setAllTargets(bool on);

    /** Fixture Properties for ONE fixture -- the one fixture dialog, opened by
     *  a double-click on a fixture wherever it is (plot, studio, Layers,
     *  Fixture Manager). */
    void editFixtureProperties(quint32 fid);
    /** Every fixture on the plot re-reads the look it is drawn with (the
     *  show's "draw Auto fixtures as their closest stage look" changed). */
    void refreshStageLooks();
    /** Fixture Properties for several at once: the rows they share, "mixed"
     *  where they differ. */
    void editFixturesProperties(const QList<quint32> &fids);
    /** Fixture Properties: brings @p row (one of its fields) into view --
     *  its tab current, Aim & Mount's More unfolded if it is in it -- as a
     *  click on them would, but not remembered as the person's choice.
     *  False when it is not in Fixture Properties or still not shown. */
    static bool revealFixtureEditorRow(QWidget *row);

    /** Constructed once as a permanent tab (see App::init()) — public like
     *  every other tab-hosted manager (FunctionManager, ShowManager, …);
     *  single-instance-ness is enforced by Q_ASSERT(s_instance == NULL) in
     *  the constructor body, the same convention those use, not by hiding
     *  the constructor. */
    Monitor(QWidget* parent, Doc* doc, Qt::WindowFlags f = Qt::Widget);

    /** Switch to the Lighting Studio tab (or raise its window if it's
     *  currently detached into one) — does NOT create it; Monitor always
     *  exists once the app has started up. */
    static void createAndShow(QWidget* parent, Doc* doc);

    /** "Always start with the plot locked": a per-user setting (QSettings
     *  monitor/startPlotLocked), off by default. */
    static bool startPlotLocked();
    static void setStartPlotLocked(bool on);
    /** A show just opened: lock its whole plot when that setting is on.
     *  Called by App before the views are built; the show is not marked
     *  changed by it. */
    static void applyStartPlotLock(Doc *doc);

    /** Apply the workspace tab-label mode (icons only / text only / text under
     *  icon) to the monitor's own toolbars, so this window matches the main
     *  window. Reads the same "workspace/tabLabelMode" setting; called at
     *  toolbar build and live from App when the preference changes. */
    void applyToolbarLabelMode();

    /** The show's features (ShowFeatures, board Q293) on the plot: the Power
     *  overlay only with the Power estimate on; the Rig Overview's operator
     *  views only once the show has a follow spot. Follows them by itself. */
    void applyShowFeatures();

    /** Normal public destructor */
    ~Monitor();

    /** Refresh fixtures & show current view */
    void updateView();
    /** The person's unit changed (Settings -> Units): redraw the grid,
     *  rulers and readouts here and in every Studio window */
    void unitsChanged();

    /** Mark the given fixtures as picked in the 2D graphics view.
     *  Passing an empty list clears all highlights. */
    void highlightFixtures(const QList<quint32> &ids);
private:
    /** highlightFixtures() of what the programmer has marked now. */
    void followPicks();
    /** The marks are those, not lights shown for another reason. */
    bool m_marksFollow = true;
public:
    /** Fixtures picked on the plot or in a Studio view (Q201): they become
     *  the programmer selection (everything follows it) and
     *  fixturesSelected() tells the Show Tree's Workbench. @a inRigView: in
     *  a Studio view, not on the plot. */
    void pickFixtures(const QList<quint32> &ids, bool inRigView = false);
    /** Q201: the near-miss chip on the plot for the pick @a ids. */
    void offerSelectionHint(const QList<quint32> &ids);
    class SelectionHintChip *selectionHint() const { return m_selectionHint; }

    /** Set the active scene context for aim-line rendering.
     *  Pass Function::invalidId() to hide all aim lines. */
    void setActiveScene(quint32 sceneId);

    /** Show or move the followspot current-position pin on the 2D floor map.
     *  visible=false hides the pin. xMeters/yMeters are in stage space. */
    void setFollowSpotPin(bool visible, float xMeters, float yMeters);
protected:
    /** Initialize the monitor view */
    void initView();

    /** Initialize the monitor view in DMX mode */
    void initDMXView();

    /** Drop any built DMX-view widgets and mark the view as needing a rebuild.
        The widgets themselves are only created when the DMX view is actually
        shown -- see populateDMXView(). */
    void fillDMXView();

    /** Build the MonitorFixture widgets for the DMX view, if not already
        built. One MonitorFixture holds three QLabels per DMX channel, so on a
        large workspace this is tens of thousands of widgets; doing it eagerly
        cost ~9.5s of every startup for a view that may never be opened. */
    void populateDMXView();

    /** show */
    void showDMXView();

    /** Initialize the monitor view in 2D graphics mode */
    void initGraphicsView();

    /** Track the cursor over the canvas viewport to drive the ruler markers. */
    bool eventFilter(QObject *watched, QEvent *event) override;

    /** Initialize settings & fill fixtures. @p keepView leaves the zoom as
     *  it is (an undo, not a new document). */
    void fillGraphicsView(bool keepView = false);

    /** show */
    void showGraphicsView();

    void showCurrentView();
protected:
    void saveSettings();

protected:
    /** The singleton Monitor instance */
    static Monitor* s_instance;
    Doc* m_doc;
    MonitorProperties *m_props;

    /*********************************************************************
     * Running functions
     *********************************************************************/
protected slots:
    void slotFunctionStarted(quint32 id);

    /*********************************************************************
     * Menu
     *********************************************************************/
protected:

    /** Create DMX view toolbar */
    void initDMXToolbar();

    void initGraphicsToolbar();

protected slots:
    /** Menu action slot for font selection */
    void slotChooseFont();

    /** Menu action slot for channel style selection */
    void slotChannelStyleTriggered();

    /** Menu action slot for value style selection */
    void slotValueStyleTriggered();

    /** Menu action slot to trigger display mode switch */
    void slotSwitchMode();

    /********************************************************************
     * Monitor Fixtures
     ********************************************************************/
public:
    /** Update monitor fixture labels */
    void updateFixtureLabelStyles();

    /** The rig as it stands -- every structure, placement and rig prop, and
     *  the fixtures' names -- for undo and Cancel (RigEditSession). */
    QByteArray rigSnapshot() const;
    /** Put the rig back as @p snap had it, and redraw. */
    void restoreRig(const QByteArray &snap);
    /** One undo step back to @p before, if the rig is not as it was. */
    void pushRigUndo(const QByteArray &before);
    /** One undo step that @p undo puts back (fixtures added with their
     *  universes, say: more than a rig snapshot holds). */
    void pushUndoCallback(const std::function<void()> &undo);
    /** The same, with @p redo to do it again after the undo (⇧⌘Z): a
     *  duplicate, a new group, a rename on the Fixtures tab. */
    void pushUndoCallback(const std::function<void()> &undo, const std::function<void()> &redo);
    /** The same for a step another history has too (the Show Tree's): @p done
     *  says whether it stands. Taken back there, it is passed over here. */
    void pushUndoCallback(const std::function<void()> &undo, const std::function<void()> &redo,
                          const std::function<bool()> &done);
    /** Fixtures came back to the show with their places: draw them. */
    void refreshFixturesOnPlot();

    /** Number-in-plot-order dialog for @p fids (the plot's right-click ▸
     *  Number…): Unit # and / or Channel from N in plot order, optionally
     *  patching in that order; one undo step. Returns whether it changed. */
    bool numberInPlotOrder(const QList<quint32> &fids, QWidget *parent = nullptr);

    /** "Centre the pan on the stage" (PanTurn::centre) for @p fids: one
     *  undo step, and the notice line says what changed. Fixture
     *  Properties' button for a selection, the plot's menu, Show Review's
     *  fix. Returns what changed, a line a head (PanTurn::changeText). */
    QStringList centrePanOnStage(const QList<quint32> &fids);
    /** Take the offsets head @p fid's measured points fit (FocusFit, the
     *  plot's "Take Fitted Offsets"): only when asked, one undo step, and
     *  the notice line says what changed or why not. True when it changed. */
    bool takeFittedOffsets(quint32 fid);
    /** Show Review's MOV-14 fix where no turn clears the stage: each head
     *  in @p facings turned to its new Facing (degrees), then every head of
     *  @p fids centred on the stage -- one undo step for all of it. */
    QStringList faceAndCentreOnStage(const QMap<quint32, float> &facings, const QList<quint32> &fids);
    /** The person placed, moved or patched @p fids: a head's pan turn
     *  changes only when the stage now crosses its seam
     *  (PanTurn::proposalAfterMove), and the notice line says so. Its own
     *  undo step unless @p ownStep is false (inside a dialog's). */
    QStringList proposePanTurns(const QList<quint32> &fids, bool ownStep = true);

private:
    /** proposePanTurns() once a drag or a drop is over (coalesced). */
    void schedulePanTurns(const QList<quint32> &fids);
    QList<quint32> m_pendingTurns;
    /** restoreRig() is putting the rig back: what it patches is not placed. */
    bool m_restoringRig = false;
    /** Says @p changes on the notice line and the window's status bar. */
    void sayTurnChanges(const QStringList &changes, bool proposed);
public:
    /** Undo the rig's last change -- a move, a dialog's edit, a patch. */
    void undo();
    /** Something to undo on the rig (Edit ▸ Undo, Q81). */
    bool canUndo() const;
    /** Do again the last step undone, if it can be (⇧⌘Z). */
    void redo();
    /** Something undone that redo() can do again. */
    bool canRedo() const;

    /** Focus mode's current head: ring it on the plot and in the Rig
     *  Overview. UINT_MAX clears it. */
    void showFocusFixture(quint32 fid);
    /** Focus mode's lights with unsaved changes: marked on the plot and in
     *  the Rig Overview. Empty clears them. */
    void showFocusUnsaved(const QList<quint32> &ids);
    /** Focus mode (Q126): where head @p fid would land with its saved
     *  calibration, a dashed ghost on the plot labelled @p label; @p on
     *  false takes it away. */
    void showFocusGhost(quint32 fid, const QVector3D &point, const QString &label, bool on = true);
    /** Badge the lights that need focus in the venue applied (Q133). */
    void refreshNeedsFocus();
    /** Ring the lights the footer says are buried in the stage (FIX-15). */
    void refreshBuried();
    /** Show only: badge the Show-only fixtures "held" on the plot while
     *  their output is kept safe (OutputRuleKeeper::showOnlyHeldBy()) */
    void refreshShowOnlyHeld();
    /** Open Focus mode (FocusModePanel) on the selected scene and the heads
     *  selected on the plot or in the programmer. */
    void openFocusMode();

    /** A new curtain fixture (Generic > Stage Curtain, unpatched until it is
     *  given an address) to drive the curtain @p sid, linked to it: a main
     *  drape opens and flies, a traveler opens. Null if it is not a curtain
     *  or the definition is missing. */
    Fixture *addCurtainFixture(quint32 sid);

    /** What a paste does with the fixtures a copied truss brings. */
    enum PasteFixtures
    {
        PastePatched,       ///< patched at the next free addresses after the originals
        PasteUnpatched,     ///< left unpatched (Patch Others Like This later)
        PasteTrussOnly,     ///< the truss without its fixtures
        PasteCancelled      ///< nothing is pasted
    };
    /** In place of the paste's question (tests): asked with how many
     *  fixtures come with the truss. Unset: a message box, Patch the
     *  default. */
    typedef std::function<PasteFixtures(int count)> PasteFixturesAsk;
    void setPasteFixturesAsk(const PasteFixturesAsk &ask) { m_pasteFixturesAsk = ask; }

    /** Where a new object goes (board Q159-1): the active layer, unless it
     *  is locked -- then asks, in the chooser "placementLayerChooser": the
     *  unlocked layers (the first one picked, as before), "Unlock '<layer>'
     *  and place here", or Cancel (false: nothing is placed). The answer
     *  holds for the rest of that placement (every fixture of one drop,
     *  everything one paste makes) and is asked again next time. */
    bool askPlacementLayer(quint32 *layerId);

protected:
    /** Create a new MonitorFixture* and append it to the layout */
    void createMonitorFixture(Fixture* fxi);

protected slots:
    /** Slot for fixture additions (to append the new fixture to layout) */
    void slotFixtureAdded(quint32 fxi_id);

    /** Slot for fixture contents & layout changes */
    void slotFixtureChanged(quint32 fxi_id);

    /** Slot for fixture removals (to remove the fixture from layout) */
    void slotFixtureRemoved(quint32 fxi_id);

    /** Slot called when a universe combo item is selected */
    void slotUniverseSelected(int index);

signals:
    void channelStyleChanged(MonitorProperties::ChannelStyle style);
    void valueStyleChanged(MonitorProperties::ValueStyle style);
    /** Emitted when the user clicks a fixture (or empty space) in the 2D view.
     *  @p fixtureIds is the current graphics-view selection (may be empty). */
    void fixturesSelected(QList<quint32> fixtureIds);

protected:
    /** Holds the DMX and 2D toolbars, one shown (the main window's top bar
     *  borrows it while this is the current tab) */
    QWidget* m_toolsHolder = nullptr;
    QToolBar* m_DMXToolBar;
    QScrollArea* m_scrollArea;
    QWidget* m_monitorWidget;
    MonitorLayout* m_monitorLayout;
    QList <MonitorFixture*> m_monitorFixtures;
    /** false until populateDMXView() has built m_monitorFixtures */
    bool m_dmxViewPopulated;
    quint32 m_currentUniverse;

    /********************************************************************
     * Graphics View
     ********************************************************************/

    /** Open the fixture properties / test dialog for a specific fixture ID.
     *  Can be called from outside the Monitor (e.g. SimpleDesk, Fixture Manager).
     *  The Monitor must already be constructed; call Monitor::createAndShow() first. */
public:
    void showFixturePropertiesById(quint32 fxId);

    /** The plot: what is selected on it, and its Stage Groups. */
    MonitorGraphicsView *plotView() const { return m_graphicsView; }

    /** Flash a fixture at full intensity 3x to help find it on the rig -- same
     *  mechanism as the rig editor's own "Locate" button, but callable directly
     *  (e.g. from a right-click), no dialog required. Calling this again on a
     *  fixture that's still flashing cancels it early. No-op for an invalid id. */
    void locateFixture(quint32 fxId);

    /** Locate appearance (Settings ▸ Editing). Read at flash time so a
     *  change applies to the next Locate. */
    static QColor locateColor();
    static int    locateIntensity();
    static int    locateFlashes();
    static void   setLocateColor(const QColor &color);
    static void   setLocateIntensity(int level);
    static void   setLocateFlashes(int count);

    /** Flash every fixture in @p ids at once -- a group Locate. Public for the
     *  same reason locateFixture() is: Fixtures & Groups and the studio canvas
     *  both drive it. */
    void locateFixtures(const QList<quint32> &ids);

    /** Why Locate leaves @p fxi alone, empty when it flashes it: a hazer,
     *  fogger or fan (its output would fire) or a laser. A strobe light is
     *  located at a quarter of the Locate level; a dimmer pack or a bar
     *  flashes every dimmer. */
    static QString locateRefusal(const Fixture *fxi);
    /** Why Identify / Reset (sendMaintenance()) won't drive @p fxi, or
     *  empty: a Show-only fixture (Output Rules) is never driven by a
     *  maintenance tool, Design or Operate, as Locate never fires it */
    static QString maintenanceRefusal(const Fixture *fxi);

    /** Send a fixture's "reset" Maintenance-channel capability once -- same
     *  detection the old Fixture Test quick-dialog uses, but callable directly
     *  (e.g. from a right-click). No-op if the fixture has no Maintenance-group
     *  capability whose name contains "reset". */
    void resetFixture(quint32 fxId);

    /** A Maintenance value (Identify, Reset) sent to @p fxId's channel
     *  @p channel, held maintenanceHoldMs() and then put back to what was
     *  there before -- unless something has set that channel since. */
    void sendMaintenance(quint32 fxId, int channel, uchar value);
    /** How long a Maintenance value is held: 3 s. Settable for tests. */
    static int maintenanceHoldMs();
    static void setMaintenanceHoldMs(int ms);

protected:
    /** Dismiss any open fixture property editor (no-op with popup design). */
    void hideFixtureItemEditor();

    /** Open a modal fixture properties dialog for the current selection. */
    /** @param onlyFid if non-zero, edit JUST that fixture (studio single path,
     *  bypassing the map selection / group select-together); else edit the
     *  current map selection. */
    /** @p onlyFid == Fixture::invalidId() means "use the map selection".
     *  Spelt out rather than calling Fixture::invalidId() because monitor.h
     *  only forward-declares Fixture; 0 is a REAL fixture id (the first one in
     *  any workspace) and must never be used as the sentinel. */
    void showFixtureItemEditor(quint32 onlyFid = quint32(~0u));
    void showFixtureItemEditor(const QList<quint32> &fids);
private:
    /** One Fixture Properties editor for @p fids; @p next is set to the fixture
     *  clicked in a rig view meanwhile (the editor closed as OK for it). */
    void fixtureEditorOnce(const QList<quint32> &fids, quint32 &next);
    /** What holds @p kind / @p id in its own editor: ItemLock::Hold flags
     *  (its own lock, its layer's, the plot's), 0 for none. Read from the
     *  model; not for a light's mount, nor for the thing just being added. */
    int editHolds(const QString &kind, quint32 id, quint32 *layerId = nullptr) const;
    /** Its editor's lock line, with Edit Anyway, when it is held (EditHold);
     *  @p view is the editor's structure view, whose lights it frees too. */
    void holdWhileLocked(class QDialog *dlg, class QDialogButtonBox *buttons, const QString &kind, quint32 id,
                         const QString &name, const QList<QWidget *> &fields,
                         StructureStudioView *view = nullptr);
    /** The same for Fixture Properties, of one or several. */
    void holdFixturesWhileLocked(class QDialog *dlg, class QDialogButtonBox *buttons,
                                 const QList<quint32> &fids, const QList<QWidget *> &fields);
    /** Just added, its editor opening for the first time: no lock holds it
     *  (a plot locked as a whole would, before it has a place at all). */
    QPair<QString, quint32> m_addingItem;
    /** Shows @p dlg beside the usable rig views (look, zoom, pan, pick) with the
     *  rest of the app held still, and returns its result. */
    int execFixtureEditor(class QDialog &dlg, const QList<quint32> &fids, quint32 &next);
public:

public:
    /** A read-only angled look at the whole rig (StructureStudioView's
     *  StageKind). Public so App's View menu and the studio footer button open
     *  the SAME window; the Monitor owns it and raises the existing one. */
    void showStageOverview();
    /** ⇧⌘R: open it -- or, when it is the window in front, close it. Open
     *  behind others, it is brought forward rather than shut unseen. */
    void toggleStageOverview();
    /** The Rig Overview's window; null while it is closed. */
    const QWidget *stageOverviewWindow() const;
    /** Rig Overview saved views (named cameras, saved with the show). */
    /** The patch problems the DMX overlay outlines: fixture -> (colour, what). */
    QHash<quint32, QPair<QColor, QString> > patchProblems() const;
    void saveCurrentView(class StructureStudioView *view, const QString &name);
    bool applySavedView(class StructureStudioView *view, const QString &name);
    /** The Rig Overview's view (Q212: a note's snapshot of the view); with
     *  @a open, the window is opened first when it isn't. Null: not open. */
    class StructureStudioView *stageOverviewView(bool open = false);

    /** The show's stage marks (MonitorProperties::stageMarks()) or their
     *  positions changed: redraw them on the plot and the Rig Overview. */
    void stageMarksChanged();
    /** A stage piece's properties (MonitorProperties::StagePiece), from a
     *  double-click on it, its menu or its row in Plot layers. */
    void editStagePiece(int piece);

protected:

private:
    static int s_maintenanceHoldMs;

    /** The Rig Overview (Q79): a dock on the main window -- docked beside
     *  the tabs, or dragged out to float on top -- never a window that falls
     *  behind. Kept so a second click raises it rather than stacking
     *  another; cleared when it closes. */
    class QDockWidget *m_overviewDlg = NULL;
    /** The overview's renderer, so the active scene can reach it too --
     *  it shows the same aim the studio draws as dashed lines. */
    class StructureStudioView *m_overviewView = NULL;
    /** A stage piece's properties while they are open (editStagePiece()). */
    class StagePieceDialog *m_stagePieceDialog = NULL;
    quint32 m_activeSceneId = 0xFFFFFFFF;   ///< mirrors the graphics view's
    quint32 m_blindCue = 0xFFFFFFFF;        ///< setBlindCue()
    bool m_allTargets = false;
    class QTimer *m_scopeTimer = nullptr;

public:

protected slots:
    /** Slot called when the grid width changes */
    void slotGridWidthChanged(int value);

    /** Slot called when the grid height changes */
    void slotGridHeightChanged(int value);

    /** Slot called when the unit metrics changes */

    /** Slot called when the grid sub-divisions value changes */
    void slotGridSubdivisionsChanged(int value);

    /** Slot called when the snap-to-grid level changes */
    void slotSnapChanged(int index);

    /** Slot called when the 2D-map view overlay changes (Normal/Power/...) */
    void slotMapViewChanged(int index);

    /** Slot called when the layout lock state is toggled */
    void slotLockToggled(bool locked);

    /** Slot called when the Layers-panel toolbar toggle is clicked */
    void slotToggleLayersPanel(bool show);

    /** Slot called when the point-of-view combo (Top/Front/Side) changes */
    void slotPOVChanged(int index);
    void updatePlotRotButton();

    /** Group / ungroup the current 2D-map selection. */
    void slotGroupItems();
    void slotUngroupItems();

    /** Enable/disable the Group/Ungroup actions for the current selection. */
    void slotMapSelectionChanged();

    /** Update the Plot/Locked toggle's icon, label and tooltip for the given
     *  state. "Edit Plot" (unlocked) vs "Plot Locked" (frozen for the show). */
    void updatePlotLockAppearance(bool locked);

    /** Slot called when the user wants to add
     *  a fixture to the graphics view */
    void slotAddFixture();

    /** Slot called when the user wants to remove
     *  a fixture from the graphics view */
    void slotRemoveFixture();

    /** Slot called when the user wants to set
     *  a background picture on the graphics view */
    void slotSetBackground();

    /** Add a new truss interactively and refresh the canvas. */
    void slotAddTruss();

    /** Open the truss-management dialog (edit / remove existing trusses). */
    void slotManageTrusses();

    /** Open the truss-edit form for a specific truss ID (from double-click). */
    void slotEditTruss(quint32 tid);

    /** Create a cross-bar hung on @p parentId at @p offset (metres; <0 = mid-
     *  span), attached + grouped. Returns the new bar's id (invalid on failure).
     *  Does NOT redraw/open an editor — callers decide. */
    quint32 createBarOnTruss(quint32 parentId, float offset);

    /** Remove Selected / Delete Selected: removeSelection(). */
    void slotRemoveSelected();

    /** Open the background color picker. */
    void slotSetBackgroundColor();

    /** Show the fixture properties editor on double-click. */
    void slotFixtureDoubleClicked(quint32 fid);

    /** True for a LINEAR fixture (strip/bar/tape): multi-head OR physically much
     *  wider than it is deep/tall. Drives the Face+Angle quick-settings. */
    bool isLinearFixture(class Fixture *fx) const;
    /** True if the fixture is already mounted on some feature (truss/pipe/tower/
     *  riser/deck/studio-group). */
    bool fixtureIsMounted(quint32 fid) const;

    /** Fill an Orientation combo with the options valid for a fixture's MOUNT
     *  (vertical→sideways only; horizontal→on-top/under/side; tower→on/under shelf;
     *  else upright/sideways/hung). Each item carries mountingType (UserRole) +
     *  trussMountSide (UserRole+1, -1 = leave as-is). Selects the current value. */
    void fillOrientationCombo(class QComboBox *cb, const struct FixtureRigProps &rp) const;
    /** What a fixture's centred test pose is, by its orientation: "Straight
     *  down" hung, "Straight up" upright, "Straight out" on a side arm. */
    QString centredPoseName(quint32 fid) const;

    /** Open truss edit dialog on double-click. */
    void slotTrussDoubleClicked(quint32 tid);
    void slotTrussRemoveRequested(quint32 tid);
    void slotAddBarToTruss(quint32 parentId, float offset);
    void slotAddBarToPipe(quint32 parentPipeId);
    void slotPlatformRemoveRequested(quint32 pid);
    void slotPipeRemoveRequested(quint32 pid);
    void slotHangerRemoveRequested(quint32 hid);
    void slotStandRemoveRequested(quint32 sid);
    void slotTowerRemoveRequested(quint32 tid);
    void slotSceneryRemoveRequested(quint32 sid);
    void slotAddImage();
    /** Add Scenery > Number Line: one of the show's own, on a layer. */
    void slotAddNumberLine();
    /** Add No-light Zone: a floor area that must stay dark (Show Review PWR-11). */
    void slotAddNoLightZone();
    void slotEditNoLightZone(quint32 zoneId);
    void slotMoveNoLightZone(quint32 zoneId, float dx, float dy, float dz);
    void slotRemoveNoLightZone(quint32 zoneId);
    /** Add House Floor: a floor of the house off the stage deck's height (a
     *  house floor below a raised stage, a rake, a pit). */
    void slotAddHouseArea();
    void slotEditHouseArea(quint32 areaId);
    void slotMoveHouseArea(quint32 areaId, float dx, float dy, float dz);
    void slotRemoveHouseArea(quint32 areaId);

protected:
    /** The zone's dialog; false when refused (nothing changed). */
    bool editNoLightZone(quint32 zoneId);
    /** The house area's dialog; false when refused (nothing changed). */
    bool editHouseArea(quint32 areaId);
    /** After a house area changes: the plot, the decks standing on it and
     *  the Rig Overview. */
    void houseAreasChanged();
    /** A number line's dialog, following its fields on the plot; false when
     *  refused (nothing changed). */
    bool editNumberLine(quint32 imageId);

protected slots:

    /** Stage a fixture in the inventory (no universe/address yet). */
    void slotAddToInventory();
    /** The empty plot's first steps: built once, shown while the plot is bare. */
    void buildFirstSteps(QWidget *over);
    void applyInventoryAuto(int waiting);
    void setupFirstSteps();
    void refreshFirstSteps();
    /** Fixtures dragged from the Inventory panel landed on the plot. */
    void slotFixturesDropped(const QList<quint32> &fixtureIds, QPointF scenePos);
    void slotEditImage(quint32 id);
    void slotImageRemoveRequested(quint32 id);

    /** Add a new network node (ArtNet/sACN gateway, direct fixture interface,
     *  or wireless DMX transmitter) interactively and refresh the canvas. */
    void slotAddNetworkNode();
    /** Open the network-node edit form for a specific node index (double-click). */
    void slotEditNetworkNode(quint32 nodeIndex);
    /** Show the network summary for the data package (N5). */
    void slotNetworkReport();
    /** Print or save the plot as a drawing (PlotPrintDialog): title block,
     *  symbol key with counts, layer and owner key, scale bar. */
    void slotPlotPdf();
    void slotNetworkNodeRemoveRequested(quint32 nodeIndex);

    /** Show the Add context menu at the given scene position. */
    void slotCanvasContextMenu(QPointF scenePos);
public:
    /** The empty plot's right-click menu into @p menu (the canon's layout) */
    void fillCanvasMenu(class QMenu *menu, QPointF scenePos);
protected slots:

    /** Add a fixture onto a truss at the given offset (from TrussItem right-click). */
    void slotAddFixtureToTruss(quint32 trussId, float offsetMetres);

    /** Add a new platform and open its editor. */
    void slotAddPlatform();
    /** A flight of steps: 2 x 8" rise and run, 3' wide, climbing upstage. */
    void slotAddSteps();
    /** A Box: 2' wide, 2' deep, 18" high, a clear top, LEDs on its front
     *  (StagePlatform::isPropBox()). */
    void slotAddBox();
    void slotAddPipe();
    void slotAddElectric();
    void slotAddStand();
    void slotEditStand(quint32 sid);
    void slotAddTower();
    /** Add a cyclorama: where the canvas menu was opened, or across the back
     *  of the stage (full width, at the upstage edge) from the toolbar. */
    void slotAddCyclorama();
    /** Ask how far, and turn the plot's selection (MonitorGraphicsView::
     *  rotateSelectedItems()). */
    void slotRotateSelection();
    /** Add a piece of scenery of @p kind (Scenery::Kind) where it usually
     *  goes, or where the canvas menu was opened; then edit it. */
    void slotAddScenery(int kind);
    /** A fountain: a base with a rounded front, an outer and an inner wall
     *  of blocks round it, and a silk flame in the middle -- grouped, so it
     *  moves and turns as one. Asks for the sizes first. */
    void slotAddFountain();
    void slotEditScenery(quint32 sid);
    void slotEditTower(quint32 tid);

    /** Build the embedded graphical structure canvas pane (plane switcher + the
     *  StructureStudioView) for the object editors. kind: 0=Stand,1=Tower,2=Truss.
     *  If @p outView is non-null it receives the view so the caller can reload()
     *  it after a live geometry edit. */
    /** The canvas-centric object-editor body: a splitter of
     *  [ Geometry (collapsible) + fixtures-by-group tree | canvas | inspector ].
     *  @p geometryForm is the per-kind geometry widget (may be null). */
    class QWidget *makeStudioPane(class QDialog *dlg, int kind, quint32 id,
                                  class QWidget *geometryForm,
                                  class StructureStudioView **outView);

    /** Structure-studio actions: mount fixtures / a whole fixture group onto the
     *  structure, or add a bar. kind: 0=Stand,1=Tower,2=Truss,3=Platform,4=Pipe. */
    void studioAddFixture(int kind, quint32 id, class StructureStudioView *view);
    void studioAddGroup(int kind, quint32 id, class StructureStudioView *view);
    /** Add a bar to the structure this editor shows: on a truss at @p offset
     *  metres along it (mid-span when -1), a crossbar on a stand's or pipe's
     *  boom. */
    void studioAddBar(int kind, quint32 id, class StructureStudioView *view, float offset = -1.0f);
    /** A hanger on truss (kind 2) or Tower (kind 1) @p id, at @p offset along it
     *  (-1: three quarters up); opens its editor. */
    void studioAddHanger(int kind, quint32 id, class StructureStudioView *view, float offset = -1.0f);
public:
    /** The same hanger as @p hid on every tower (standing truss or Tower)
     *  that lacks one at that height and direction. Returns how many. */
    int copyHangerToEveryTower(quint32 hid);
    /* Back to slots: a bare "protected:" here once ended the slots section,
       and every string-connected slot below (Add Target, Add Person, Copy,
       Paste...) silently stopped answering. monitor_test fails on "No such
       slot" now. */
protected slots:

    /** What a fixture is mounted on, in words -- shared by the Fixture
     *  Properties dialog and the Lighting Studio inspector so they cannot
     *  describe the same fixture differently. */
    QString mountDescription(const struct FixtureRigProps &rp, quint32 fid) const;
    /** Asks before @p fids leave another feature for this one
     *  (MonitorGraphicsView::confirmMountMove()). */
    bool confirmMountOnStructure(const QList<quint32> &fids, int kind, quint32 id, quint32 boomId);
    /** Mount one fixture on the structure (clears its other mounts). */
    void mountFixtureOnStructure(quint32 fid, int kind, quint32 id, quint32 boomId);
    /** The pipe id to hang fixtures on for a stand/pipe kind (invalid if none). */
    quint32 structureBoomId(int kind, quint32 id) const;
    /** Create a NEW fixture group from the given fixtures (prompts for a name). */
    void studioCreateGroup(const QList<quint32> &fids, class StructureStudioView *view);
    /** Open the Fixtures-tab head-layout grid editor for a fixture group. */
    void openGroupLayout(quint32 groupId);
    /** Open the unified studio editor for a studio (frame) group — replaces the
     *  old standalone Studio Group window. */
    void openGroupStudio(quint32 groupId);
    /** Evenly space @p fids (or all on-object fixtures) along the current face. */
    void studioDistribute(int kind, quint32 id, class StructureStudioView *view,
                          const QList<quint32> &fids);

    /** Open the platform edit dialog for the given platform ID. */
    void slotEditPlatform(quint32 pid);
    void slotEditPipe(quint32 bid);
    void slotEditHanger(quint32 hid);

    /** Open platform edit on double-click. */
    void slotPlatformDoubleClicked(quint32 pid);

    /** Add a new stage target and open its editor. */
    void slotAddTarget();

    /** Add a line target (docs/design/LINE_TARGET_DESIGN.md): straight across the stage,
     *  4 m long, centred where the click was; then its editor. */
    void slotAddTargetLine();

    /** Stand a person where the click was: a Person target, named and placed
     *  in one step, with no dialog in the way. Whoever it is, its height comes
     *  from the follow-spot subject height, so the views draw it at the size
     *  the lighting is aimed for. */
    void slotAddPerson();
    /** Stand rows of people on risers (PerformerFill): @p platformIds, or
     *  the selected platforms when it is empty. Asks how many, how tall and
     *  in what costume; one undo step. */
    void slotFillWithPeople(const QList<quint32> &platformIds = QList<quint32>());
    /** A performer line where the click was (asks how many, how tall). */
    void slotAddPerformerLine();
public:
    /** One performer line across the stage, centred at @p centre (metres),
     *  in the Performers layer; one undo step. */
    StageTarget *addPerformerLine(const QPointF &centre, int count,
                                  const PerformerFill::Options &options);
    /** The fill itself, without asking (the dialog's OK, and tests). */
    PerformerFill::Result fillWithPeople(const QList<quint32> &platformIds,
                                         const PerformerFill::Options &options);
    /** The platforms selected on the plot. */
    QList<quint32> selectedPlatformIds() const;
protected slots:

    /** Open the target edit dialog for the given target ID. */
    void slotEditTarget(quint32 tid);

public:
    /** The plot recording moves in the cue in edit, target @p targetId
     *  selected. False when there is no cue to record in. */
    bool recordTargetMove(quint32 targetId);

protected:
    void hideEvent(QHideEvent *event) override;

private:
    /** The line at the top of Edit Target: it edits Default; this cue's
     *  blocking, and a button that switches the plot to it. A set picked
     *  goes to @p moveInSet and the dialog accepts. */
    QWidget *targetBlockingNote(quint32 tid, class QDialog *dlg, quint32 *moveInSet);
    /** slotAddTarget() and slotAddTargetLine(): place, edit, link an Aim. */
    quint32 addTarget(bool line, bool edit = true);

protected slots:

    /** Open target edit on double-click. */
    void slotTargetDoubleClicked(quint32 tid);

    /** Copy the currently selected stage features (trusses / platforms /
     *  targets) into the internal clipboard. */
    void slotCopySelected();

    /** Paste the clipboard's stage features back onto the canvas, offset from
     *  their originals so the copies are immediately visible and draggable. */
    void slotPasteFeatures();

    /** Slot called when the user wants to show
     *  or hide fixtures labels */
    void slotShowLabels(bool visible);

    /** Slot called when a fixture is moved in the graphics view */
    void slotFixtureMoved(quint32 fid, QPointF pos);

    /** Slot called when the graphics view is clicked */
    void slotViewClicked();

protected:
    QToolBar* m_graphicsToolBar;
    /** Custom toolbar buttons (added via addWidget, so the toolbar's button
     *  style doesn't reach them) — restyled explicitly in applyToolbarLabelMode(). */
    QToolButton* m_addBtn = nullptr;
    QToolButton* m_moreBtn = nullptr;
    QToolButton* m_focusBtn = nullptr;
    QSplitter* m_splitter;
    /** Scene-space position of the last canvas right-click; used to place new
     *  fixtures/trusses at the cursor location. */
    QPointF m_pendingAddScenePos;
    MonitorGraphicsView* m_graphicsView;
    class SelectionHintChip *m_selectionHint = nullptr;    ///< Q201's near-miss chip
    MonitorLayersPanel* m_layersPanel;
    MonitorInventoryPanel* m_inventoryPanel;
    FirstSteps *m_firstSteps = nullptr;     ///< the empty plot's first steps
    bool m_placingNew = false;              ///< Add Fixture is making and placing
    bool m_inventoryAutoOpened = false;     ///< open because fixtures wait, not by hand
    bool m_inventoryWaiting = false;
    bool m_inventoryChecking = false;       ///< the idle recount is reloading the panel
    bool m_inventoryCheckQueued = false;
    int m_inventoryWaitingNow = 0;        ///< fixtures waited at the last count
    QSpinBox* m_gridWSpin;
    QSpinBox *m_gridHSpin;
    QLabel *m_unitsLabel;   ///< the grid's unit, from Settings -> Units
    void updateUnitsLabel();
    QSpinBox *m_gridSubdivSpin;
    QComboBox *m_snapCombo;
    QToolButton *m_plotRotBtn = nullptr;
    QToolButton *m_snapToggle = nullptr;
    int m_mapView = 0;       ///< current 2D-map overlay (0=Normal/1=Power/2=Stage; was m_viewCombo)
    QComboBox *m_povCombo;   ///< Top / Front / Side point of view
    QComboBox *m_overlayCombo = nullptr;   ///< Normal / Power / DMX / Network / Stage
    /** The Rig Overview's View list: its Operator views come and go with the
     *  show's follow spot (applyShowFeatures()). */
    QPointer<QComboBox> m_overviewPlaneCombo;
    /** applyShowFeatures() once after a burst of show edits (a joystick bake
     *  changes a scene 50 times a second): not on every one. */
    class QTimer *m_featuresSoon = nullptr;
    QComboBox *m_dmxViewCombo = nullptr;   ///< View selector shown in the DMX-grid toolbar
    /** Blocking (docs/design/BLOCKING.md): the footer's picker -- which
     *  blocking the plot shows and a drag edits -- and the banner over the
     *  plot that says so when it is not Default. */
    class QToolButton *m_blockingBtn = nullptr;
    QAction   *m_blockingAct = nullptr;     ///< the button's place in the toolbar: hidden with Blocking off
    void fillBlockingMenu(class QMenu *menu);
    /** Over the plot while a drag changes something else than homes: what,
     *  how many cues, and Done. */
    QWidget   *m_blockingBar = nullptr;
    QLabel    *m_blockingBanner = nullptr;
    class QToolButton *m_recordMovesBtn = nullptr;
    void refreshBlockingBar();
    void refreshRecordMoves();
    quint32    m_shownBlocking = 0;     ///< the blocking the plot last drew
    void fillBlockingCombo();
    void refreshBlocking();
    /** "Save Positions as Blocking...": the targets where the plot shows
     *  them now, as a new set the plot then shows and moves. */
    void saveBlockingFromPlot();

    /* Footer measurement bar (built in initGraphicsFooter). */
    class MonitorRuler *m_hRuler = nullptr;  ///< top ruler
    class MonitorRuler *m_vRuler = nullptr;  ///< left ruler
    QWidget   *m_rulerCorner = nullptr;      ///< top-left corner filler
    QLabel    *m_readoutLabel = nullptr;     ///< live X/Y coordinate readout
    QWidget   *m_footerRow = nullptr;        ///< the footer's bar and the readout
    class ShrinkableBar *m_footerBar = nullptr;
    /** View and the turn button: in the footer's bar, or in
     *  m_footerViewBar on the readout's line when the bar can't hold them. */
    QWidget   *m_footerView = nullptr;
    class ShrinkableBar *m_footerViewBar = nullptr;
    int        m_footerViewAt = 0;           ///< where in the bar's row it goes back
    int        m_footerViewMore = 0;         ///< px the row is wider with it than their sum
    /** The readout beside the footer's controls when they all fit whole,
     *  else on a line of its own under them (UX-34), with m_footerView
     *  beside it when the controls don't fit on theirs. */
    void fitFooterReadout();
    /** The footer's status line: what an edit did that the plot can't show
     *  (fixtures pasted unpatched). Clears itself after a while. */
    QLabel    *m_noticeLabel = nullptr;
    QTimer    *m_noticeTimer = nullptr;
    void showNotice(const QString &text);
    /** The notice in the footer's row where it fits whole, else over the
     *  foot of the plot: showing it never changes the plot's size. */
    void placeNotice();
    /** Its words' colour, and @a backing under them where it is over the plot. */
    static QString noticeStyle(const QColor &backing = QColor());
    /** What the notice adds to the footer row's width now (0: not in it). */
    int noticeInRow() const;
    class QToolButton *m_offStageBtn = nullptr;  ///< footer "N off stage" warning
    QLabel    *m_modeLabel = nullptr;        ///< prominent current-mode chip
    /** Refresh the footer mode chip from the POV / overlay / Build state. */
    void updateModeIndicator();
    /** Band the rulers with the selection's extent, as the view stands now;
     *  returns the extent (viewport pixels, invalid: nothing selected). */
    QRectF refreshRulerBand();
    QAction   *m_rulersAction = nullptr;     ///< show/hide rulers toggle
    /** Build the footer bar (grid/units/snap controls + rulers toggle + origin
     *  + live readout) and the ruler widgets around the graphics view. */
    void initGraphicsFooter(QWidget *gcontainer, QWidget *viewArea);
    /** Show/hide the ruler strips (persisted). */
    void setRulersVisible(bool on);

    /** 2D-map view overlays (see slotMapViewChanged). */
    enum MapView { ViewNormal = 0, ViewPower = 1, ViewStage = 2, ViewDMX = 3, ViewNet = 4, ViewOwner = 5 };
    /** Apply a view overlay: tint/annotate every placed fixture. */
    void applyMapView(int view);
    QAction *m_labelsAction;
    QAction *m_lockAction;
    /** "Targets stay adjustable" (Q183), beside the plot lock and shown only
     *  while it is on. Per user (QSettings), off by default. */
    QAction *m_targetsAdjustableAction = nullptr;
    /** "Always start with the plot locked", in the lock button's menu. */
    QAction *m_startLockedAction = nullptr;
    QAction *m_undoAction = nullptr;
    QAction *m_layersAction;
    QAction *m_inventoryAction;
    QAction *m_groupAction;
    QAction *m_ungroupAction;
    QAction *m_addPlatformAction;
    QAction *m_pasteAction;

private:
    /** Opaque state for an in-progress locateFixture() flash sequence -- defined
     *  in monitor.cpp (owns a FixtureLocate + QTimer, both file-local types
     *  there). One per fixture id currently flashing; erased when the sequence
     *  finishes or is cancelled by a second locateFixture() call on the same id. */
    struct LocateSession;
    QHash<quint32, LocateSession *> m_locateSessions;
    /** Stops and deletes every in-progress locateFixture() session -- called
     *  as the show is shut and from the destructor. Defined next to LocateSession's own definition
     *  (needs the complete type to actually delete each one). */
    void cancelAllLocateSessions();

    /** Which structural feature a fixture lookup is scoped to. */
    enum FeatureKind { TrussFeature, PipeFeature, TowerFeature, PlatformFeature };
    /** Fixture ids currently mounted on the given feature (direct rig mount, or —
     *  for a platform — a studio frame group anchored to it). */
    QList<quint32> fixturesOnFeature(FeatureKind kind, quint32 id) const;
    /** What to do with a feature's attached fixtures when it is deleted. */
    enum FeatureDeleteChoice { DeleteCancel, DeleteDetach, DeleteWithFixtures };
    /** Graceful delete confirmation: names the feature, reports how many fixtures
     *  are attached, and offers Detach&Keep / Remove-fixtures-too / Cancel. With no
     *  attached fixtures it's a plain Delete / Cancel. @p also: more to say,
     *  what else uses it. */
    FeatureDeleteChoice confirmFeatureDelete(const QString &kind, const QString &name,
                                             const QList<quint32> &fids, const QString &also = QString());
    /** The selected structures, targets, images and scenery, after one
     *  question; removeSelection() takes the fixtures. */
    void removeSelectedFeatures();

    /** Value snapshots of stage features for the copy/paste clipboard. The
     *  engine models are owned by MonitorProperties and may be deleted, so we
     *  store geometry/appearance by value rather than holding pointers. */
    struct TrussClip
    {
        QString   name;
        int       type;        ///< Truss::TrussType
        QVector3D origin;       ///< metres
        QPointF   direction;    ///< normalised XY
        float     length;       ///< metres
        float     width;        ///< metres
        int       profile;      ///< Truss::Profile
        bool      locked;
    };
    struct PlatformClip
    {
        QString name;
        float   originX, originY;   ///< metres
        float   width, depth, height;
        float   rotation, frontCurve;
        QColor  color;
        QColor  finish;             ///< invalid: stage black
        /* What it is: a flight of steps, a Box, its top, and how it sits
           with the others -- a copy of steps was a plain riser before. */
        int     shape = 0;          ///< StagePlatform::Shape
        int     stepCount = 2;
        float   stepRise = 0.2f, stepRun = 0.2f, stepWidth = 1.0f;
        int     climb = 0;
        int     assembly = -1;      ///< index into m_assemblyClipboard (a fountain's base)
        bool    propBox = false;
        int     topMaterial = 0;
        bool    solid = true, stackable = false;
    };
    struct TargetClip
    {
        QString name;
        float   x, y, z;            ///< metres
        QColor  color;
        int     kind = 0;           ///< StageTarget::Kind
        QVector<QVector3D> linePoints;   ///< a line's points, relative
        /** The whole target as saved, minus id and group: kind, colour,
         *  footprint, aim and person heights, a line's points and people. */
        QByteArray xml;
    };

    /** A copied feature lights can be on: its id, and its place in the
     *  clipboard list its kind is kept in. */
    struct CopiedFeature
    {
        QString kind;
        quint32 id;
        int     index;
    };

    /** A light on a copied feature: pasted as a new fixture on the
     *  feature's copy (unpatched -- the copy's address is a patching choice). */
    struct FixtureClip
    {
        quint32            source = 0; ///< the original
        QString            kind;       ///< truss, platform, tower or pipe
        int                feature = -1;    ///< index into that kind's clipboard
        int                assembly = -1;   ///< index into m_assemblyClipboard
        QByteArray         xml;        ///< the fixture (definition, mode, rules…)
        FixturePreviewItem item;       ///< plot position, rotation, gel, layer
        FixtureRigProps    rig;        ///< its mount on the feature
        bool               patched = false;    ///< the original's patch, when copied:
        quint32            universe = 0;       ///< where the copies' addresses follow on
        quint32            address = 0;
        quint32            channels = 0;
    };

    QList<TrussClip>    m_trussClipboard;
    QList<FixtureClip>  m_fixtureClipboard;
    QList<PlatformClip> m_platformClipboard;
    QList<TargetClip>   m_targetClipboard;
    /** Scenery, towers, booms and stands: kept as their own XML, without
     *  their id and group, so a paste is a copy of everything they have. */
    struct StructureClip
    {
        enum Kind { SceneryKind, TowerKind, PipeKind, StandKind } kind;
        QByteArray xml;
        int assembly = -1;      ///< index into m_assemblyClipboard (a fountain's wall)
        QPointF origin;         ///< metres: Paste Here's reference
    };
    QList<StructureClip> m_structureClipboard;
    QStringList m_assemblyClipboard;        ///< names of the fountains copied
    QList<QByteArray> m_groupClipboard;     ///< fixture groups wholly on what was copied
    /** How many times the current clipboard has been pasted; each paste
     *  cascades a little further so repeats don't stack exactly. Reset on copy. */
    int                 m_pasteCount = 0;

    /** True when there is anything to paste. */
    bool clipboardHasFeatures() const;

    /** Re-create the clipboard features, translating each by (dxM, dyM) metres.
     *  Shared by the keyboard/toolbar (cascading offset) and "Paste here"
     *  (cursor-anchored) paths. When a copied truss brings fixtures, asks
     *  first (PasteFixtures); false when that was cancelled, or there was
     *  nothing to paste. */
    bool pasteClipboard(float dxM, float dyM);
public:
    /** Duplicate (Cmd/Ctrl+D, and the right-click menu's Duplicate): copy
     *  the selection and paste it half a metre on, one undo step. False
     *  when nothing selected can be copied. */
    bool duplicateSelected();
    /** ⌫ / Delete on the plot or in Plot layers: what is selected comes off
     *  the plot, as Remove Selected does (a structure asks first), and every
     *  selected fixture with it, back to the Inventory -- one undo step.
     *  False: nothing came off (nothing selected, or the question was
     *  cancelled). In Design only: a key is easily hit. */
    bool removeSelectionWithUndo();
    /** The same from the toolbar and the menus. */
    bool removeSelection();
    /** ⌘N on the Lighting Studio: a new Target Position (Add Here ▸ Target
     *  Position, without the dialog) at the pointer, else mid-view, on the
     *  active layer with its Aim palette; selected, its name open in Plot
     *  layers; one undo step. StageTarget::invalidId(): nothing made. */
    quint32 newHere();
    /** What newHere() would make ("New Target Position"; empty: the plot is
     *  locked or not being edited) -- the Edit menu's text. */
    QString newHereLabel() const;
    /** F2 on the plot: rename the (first) selected item in Plot layers. */
    void renameSelected();
    /** ⌘F on the plot: to Plot layers' search box (the panel opens). */
    void focusLayersSearch();
    /** The next free name like @p name among the targets: "Soloist" ->
     *  "Soloist 2", "Lead 2" -> "Lead 4" when 3 is taken. */
    QString nextTargetName(const QString &name) const;
private:
    PasteFixturesAsk m_pasteFixturesAsk;
    /** askPlacementLayer()'s answer, kept until the event loop next runs. */
    bool m_placementAnswered = false;
    quint32 m_placementAnswer = 0;
    /** Patch the fixtures just pasted at the next free addresses after
     *  their originals; returns the status line that says where. */
    QString patchPastedFixtures(const QList<quint32> &fids, const QList<int> &clips);
};

/** @} */

#endif
