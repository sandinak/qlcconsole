/*
  Q Light Controller Plus - qlcconsole
  connectionstree.h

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

#ifndef CONNECTIONSTREE_H
#define CONNECTIONSTREE_H

#include <QString>
#include <QHash>
#include <QSet>
#include <QVariant>
#include <QPair>
#include <QList>
#include <QStringList>

#include <QWidget>

#include "universepatcher.h"
#include "qlcui_export.h"

class QTreeWidgetItem;
class QLCIOPlugin;
class QMenu;
class QTreeWidget;
class QTimer;
class QCheckBox;
class QShowEvent;
class QHideEvent;
class Doc;

/**
 * Read-only "how is this console actually wired" view.
 *
 * The patch has always been presented universe-first: a flat list of plugin
 * lines named things like "ArtNet 1: 127.0.0.1" and "ArtNet 2: 192.168.1.245",
 * which does not tell you which is the show network, which is loopback, or
 * what is on the far end. This view inverts it and follows the signal outward
 * -- protocol, then interface, then the devices heard on it, then the
 * universes they carry -- so the question "where does universe 5 physically
 * come out" has a visible answer.
 *
 * Editing goes through one window, the connection editor (double-click a
 * universe, or Edit connection…). By universe, the rows also carry the
 * patch as columns -- output, IP, port, mode, input, profile, feedback,
 * passthrough -- shown or hidden from the header's right-click and
 * remembered (they were the Overview sub-tab's, board Q153).
 */
class QLC_UI_EXPORT ConnectionsTree : public QWidget
{
    Q_OBJECT

public:
    ConnectionsTree(Doc *doc, QWidget *parent = 0);
    ~ConnectionsTree();

    /** The show-control settings (OSC, MSC, timecode), shown on the right
     *  in place of the universe output view while one of the show-control
     *  rows is picked. */
    void setShowControlPanel(QWidget *panel);
    /** The show-control rows: {key, name, state} each (see
     *  ShowControlSyncPage::summary()). Updated in place, no rebuild. */
    void setShowControlRows(const QList<QStringList> &rows);
    /** Pick the show-control row for @p key ("osc", "msc", "mtc"), or the
     *  branch itself when empty. */
    void selectShowControlRow(const QString &key);
    /** Select @p universe's input row and say how to patch its feedback by hand. */
    void showFeedbackNeeded(quint32 universe);
    /** Select @p universe's input row and say how to give it its board again. */
    void showInputNeeded(quint32 universe);
    /** The universe of the selected row (UINT_MAX: none) and the note beside the toolbar. */
    quint32 selectedUniverse() const;
    QString noteText() const;
    /** Back to the wiring: nothing picked, the output view on the right. */
    void clearShowControlSelection();

    /** Whether arriving at the tab polls for devices by itself (one
     *  QLCIOPlugin::rescan(): Art-Net broadcasts an ArtPoll on every
     *  interface, patched or not). True by default. The app turns it off
     *  across startup, so a show saved with Connections in front, or a
     *  headless (offscreen) run, sends nothing onto the network nobody
     *  asked for; the operator's own arrival at the tab, or Rescan, polls
     *  (pb3). A first show while it is off leaves the poll for the next. */
    static void setArrivalScanEnabled(bool enable);
    static bool arrivalScanEnabled();

signals:
    /** A show-control row was picked: @p key, empty for the branch. */
    void showControlRowSelected(const QString &key);
    /** A board under Control surfaces was picked (UINT_MAX: no board): its page points at Control ▸ Control Surfaces…. */
    void surfaceBoardPicked(quint32 universe);

public slots:
    /** Rebuild from the current plugin/patch state. */
    void refresh();

private slots:
    /** An output's trouble changed: rebuild soon, if on screen. */
    void slotTargetProblemsChanged();
    /** Flash the universe row that just received input. */
    void slotInputActivity(quint32 universe, quint32 channel, uchar value);
    void slotActivityTimeout();

protected:
    /* The rebuild timer is only worth running while the tab is on screen.
       Started unconditionally in the constructor it clears and repopulates
       the whole tree every five seconds for the entire session, including
       right through a show, with nobody looking at it. */
    void showEvent(QShowEvent *ev) override;
    /** Narrow: the DMX grid goes under the universe's settings. */
    void resizeEvent(QResizeEvent *ev) override;
    void hideEvent(QHideEvent *ev) override;

private slots:
    void slotContextMenu(const QPoint &pos);
    /** The header's right-click: which patch columns By universe shows. */
    void slotHeaderMenu(const QPoint &pos);
    /** Poll every plugin for hardware now, rather than waiting for a tick. */
    void slotRescan();
    /** Put the last patch change back. */
    void slotUndoPatch();
    /** Enable/label the undo button from what PatchUndo is holding. */
    void slotUndoAvailabilityChanged();
    /** Commit an inline edit of a target's name. */
    void slotItemChanged(class QTreeWidgetItem *item, int column);
    /** A universe row: the cell under the pointer edited in place (a By
     *  universe patch cell, or the name). No window: the universe's
     *  connection is already in the pane beside the list. */
    void slotItemDoubleClicked(class QTreeWidgetItem *item, int column);
    /** The level (WORKSPACE_LEVELS.md): at Student nothing is edited in
     *  place. */
    void applyLevel();

private:
    /** The right-click at Student: the patch list, and one greyed line for
     *  the editing that is at Standard. The caller owns it. */
    QMenu *readOnlyMenu(class QTreeWidgetItem *item);
    /** Universe ids patched to this plugin line. */
    QList<quint32> universesOn(const QString &pluginName, quint32 line, bool output) const;
    /** Universe ids whose FEEDBACK is routed to this plugin line. */
    QList<quint32> feedbackOn(const QString &pluginName, quint32 line) const;

    /** A universe's row: a patched, pending or unpatched universe. */
    static bool isUniverseRow(const QTreeWidgetItem *item);
    /** A WLED output leg as the By universe Target cell reads it: its
     *  MAC, else its IP, else "no device yet" (+ its backups). */
    QString wledOutputText(class OutputPatch *op, quint32 universe) const;
    /** @p universe's WLED output (the one @p legId names, else the
     *  first), or null. */
    class OutputPatch *wledPatch(quint32 universe, const QString &legId) const;
    /** Its primary lantern's IP, as typed (empty: none yet). */
    QString wledPrimaryIp(quint32 universe, const QString &legId) const;
    /** Target typed on a WLED row: the primary's IP set, no discovery
     *  needed (bench M10), one step of Undo Patch Change; backups kept. */
    bool setWledPrimaryIp(quint32 universe, const QString &legId, const QString &value,
                          QString *error);
    /** A By universe row's Output it cannot reach now: ⚠, red, and why. */
    static void markUnreachable(QTreeWidgetItem *item, const QStringList &reasons);
    static void markWarning(QTreeWidgetItem *item, const QStringList &reasons);

    /** Patch an existing or new universe to this plugin line. */
    void patchUniverseTo(const QString &pluginName, quint32 line, bool output,
                         bool feedback = false);
    /** The feedback entries on a universe row's menu (null where they cannot act). */
    struct FeedbackMenu { class QAction *remove = nullptr; class QMenu *send = nullptr; };
    FeedbackMenu addFeedbackActions(class QMenu &menu, quint32 universe);
    bool handleFeedbackAction(class QAction *chosen, const FeedbackMenu &fb, quint32 universe);
    /** Tooltips on every branch, and a grey child line in each empty one. */
    void explainBranches();
    /** Pick @p universe's row (its input's first), its branch open. */
    void selectUniverseInput(quint32 universe);
    /** What a Show control & sync row is, in a sentence (its tooltip). */
    static QString showControlTip(const QString &key);
    /** Control surfaces' children: each board, each unset input, or a line saying none. */
    void addSurfaceRows(QTreeWidgetItem *parent);
public:
    /** A plugged-in device's menu under Control surfaces (Use as <profile>,
     *  Another Profile ▸, Not a Control Surface); null for any other row.
     *  The caller owns it. */
    QMenu *surfaceDeviceMenu(QTreeWidgetItem *item);
private:
    /** Say something short beside the toolbar ("Feedback goes back to X"). */
    void postNote(const QString &text);
    /** Pair a universe's feedback to its input's own output (MIDI, HID),
     *  noting it. Returns the device paired, or empty. */
    QString autoPairFeedback(quint32 universe);
    /** Resolve which of a plugin's lines an action should apply to: the only
     *  one if there is only one, otherwise a picker. False if the plugin has
     *  no line in that direction at all, or the user cancelled the picker.
     *  Exists because the protocol-level "add a connection" / "patch a
     *  universe" actions have no line context of their own to work from --
     *  unlike everything else in this menu, which is reached by right-
     *  clicking a specific line row. */
    bool pickPluginLine(class QLCIOPlugin *p, bool output, quint32 &lineOut,
                        int current = -1);
    /** "Add an interface…" -- resolve a line on @p p (asking direction and
     *  which line as needed) and pin it visible. Shared by the protocol
     *  row's own action and the host row's "Add a protocol" picker, so the
     *  two stay identical instead of drifting apart. */
    void revealInterface(class QLCIOPlugin *p);
    /** "Add a target…" -- reveal a line on @p p the same way
     *  revealInterface() does, then declare a target on it. Shared the same
     *  way revealInterface() is. */
    void addTargetOnNewInterface(class QLCIOPlugin *p);
    /** Drop just this line's patch, leaving the universe itself alone. */
    void unpatchFromLine(quint32 universe, const QString &pluginName,
                         quint32 line, bool output);
    /** Give up on a pending patch's interface ever coming back and clear it
     *  -- the one action that makes sense on a KIND_PENDING_UNIVERSE row
     *  besides renaming/deleting the universe itself (see
     *  OutputPatch::isPending()). */
    void forgetPendingPatch(quint32 universe);
    void renameUniverse(quint32 universe);
    void deleteUniverse(quint32 universe);
    /** The patch list, only @p universe's fixtures ("Patch List for U13…"). */
    void openPatchList(quint32 universe);
    /** Append a new universe (always the last one — see deleteUniverse()'s
     *  own "only the last can go" rule for why numbering never has gaps). */
    void addUniverse();
    /** Shared handling for the "Add/Delete Universe" and "Collapse/Expand
     *  everything below" actions that every per-kind menu in
     *  slotContextMenu() carries in addition to its own row-specific ones --
     *  offered on every row, not just empty space, since a fully-patched
     *  tree (the common case) has no empty space left to right-click.
     *  Returns true if @p chosen was one of these (and has already been
     *  fully acted on), so the caller knows to stop and return. */
    bool handleUniversalMenuAction(class QAction *chosen, QTreeWidgetItem *item,
                                   class QAction *collapseAll, class QAction *expandAll,
                                   class QAction *addUniv, class QAction *delUniv);
    /** Add the Collapse/Expand and Add/Delete Universe actions to an
     *  already-built per-kind menu, right before it is shown -- kept last so
     *  a menu reads top-down by hierarchy: what this exact row offers
     *  first, the actions that apply regardless of what was clicked last. */
    void appendUniversalMenuActions(class QMenu &menu, QTreeWidgetItem *item,
                                    class QAction *&collapseAll, class QAction *&expandAll,
                                    class QAction *&addUniv, class QAction *&delUniv);
    /** Move every universe currently output-patched to (pluginName, oldLine)
     *  onto a different line of the same plugin, in one step, preserving
     *  each patch's own settings (target IP, transmit mode, ...). */
    void rerouteLine(const QString &pluginName, quint32 oldLine,
                     const QList<quint32> &universes);

    /** Point this universe's feedback at a plugin line, or clear it. */
    void setFeedback(quint32 universe, const QString &pluginName, quint32 line);
    /** Apply an input profile to this universe, or clear it. */
    void setProfile(quint32 universe, const QString &profileName);
    /** Open a plugin's own configuration dialog. */
    void configurePlugin(const QString &pluginName);
    /** ArtNet transmit mode (Standard / Full / Partial) for one patch. */
    void setTransmitMode(quint32 universe, const QString &pluginName,
                         quint32 line, const QString &mode);
    /** Set a plugin parameter on this universe's patch on this line. */
    void setPatchParameter(quint32 universe, const QString &pluginName,
                           quint32 line, bool output,
                           const QString &prop, const QVariant &value);
    /** Current value of a plugin parameter on that patch, or an invalid QVariant. */
    QVariant patchParameter(quint32 universe, const QString &pluginName,
                            quint32 line, bool output, const QString &prop) const;
    /** Repoint the FEEDBACK patch of this universe at a node / port. */
    void retargetFeedback(quint32 universe);

    /** Repoint an existing output patch: its interface (asked again, the
     *  current one preselected), then its node / port on that interface. */
    void retargetPatch(quint32 universe, const QString &pluginName, quint32 line);
    /** Repoint every selected universe at one node, numbering the ports up. */
    void retargetSelection(const QString &pluginName);
    /** Universes selected in the tree, in row order, deduplicated. */
    QList<quint32> selectedUniverses(QString &pluginName, QList<quint32> &lines) const;

    /** Every selected universe -- patched, pending or not patched -- in the
     *  order they were PICKED, not the order they are listed in. A ctrl-click
     *  appends; a shift-click range appends what it adds in list order. */
    QList<quint32> orderedSelectedUniverses();
    /** Bring m_selectionOrder in line with what is selected now. */
    void syncSelectionOrder();

    /* The patch logic itself lives in UniversePatcher, shared with every
       other list a universe can be patched from (the Fixture Manager's
       universe rows); these are its names here, kept so this view and its
       tests read as they always have. */
    using OrderedPatchEntry = UniversePatcher::OrderedPatchEntry;
    using OrderedPatch = UniversePatcher::OrderedPatch;
    using TargetChoice = UniversePatcher::TargetChoice;
    using TargetPortChoice = UniversePatcher::TargetPortChoice;
    using UnpatchLeg = UniversePatcher::UnpatchLeg;

    OrderedPatch planOrderedPatch(const QList<quint32> &universes,
                                  const QString &pluginName, quint32 line,
                                  const QString &address,
                                  const QList<quint32> &ports,
                                  const QStringList &portNames,
                                  bool linesAsPorts) const;
    /** Carry out a plan as ONE undo step and one rebuild. Returns how many
     *  universes were patched. */
    int applyOrderedPatch(const OrderedPatch &plan);
    /** The dialogs in front of planOrderedPatch()/applyOrderedPatch(). */
    void patchSelectionTo(const QList<quint32> &universes);

    /** Every device listed under @p line of @p pluginName, in tree order. */
    QList<TargetChoice> visibleTargets(const QString &pluginName, quint32 line) const;

    /** Every port of visibleTargets(), free ones first then the ones another
     *  universe than @p universe already sends to, each saying which. */
    QList<TargetPortChoice> targetPortChoices(const QString &pluginName, quint32 line,
                                              quint32 universe) const;
    /** "Send it where?" for one universe: a visible device's port, another
     *  address typed by hand, or (with @p allowBroadcast) broadcast. In:
     *  the current target to preselect (@p address empty: none). Out: the
     *  choice, @p address empty for broadcast. False when cancelled, or when
     *  the port picked carries another universe already (said, nothing done). */
    bool askTargetPort(const QString &title, const QString &pluginName, quint32 line,
                       quint32 universe, bool allowBroadcast,
                       QString &address, quint32 &port);

    /** What "Unpatch" on each selected row would remove, deduplicated. */
    QList<UnpatchLeg> selectedUnpatchLegs() const;
    /** Remove all of them as ONE undo step and one rebuild. */
    void unpatchLegs(const QList<UnpatchLeg> &legs);
    /** Write outputIP / outputUni onto the patch of this universe on this line. */
    /** Which universe already sends to a node port, or invalidUniverse().
     *
     *  The destination is NOT the plugin line. For Art-Net and sACN a line is a
     *  network INTERFACE, and one interface carries as many universes as you
     *  like -- what distinguishes them is the node address plus the port
     *  address. Two universes on one NIC is ordinary; two universes on the same
     *  node port is a genuine fault, and the one worth refusing. */
    quint32 universeOnTarget(const QString &pluginName, quint32 line,
                             const QString &address, quint32 portAddress,
                             quint32 exceptUniverse) const;

    bool applyTarget(quint32 universe, const QString &pluginName, quint32 line,
                     const QString &address, quint32 portAddress);

    /** Give an interface an operator-facing name. */
    void renameLine(const QString &pluginName, const QString &lineName);
    /** Give an output target an operator-facing name. */
    void renameTarget(const QString &address);
    /** Patch a universe to a target typed in by hand. */
    void patchToNewTarget(const QString &pluginName, quint32 line);

    /** Declare a target this console cannot discover for itself. Returns
        the address that was declared, or an empty string if the user
        cancelled or it was already declared. */
    QString addManualTarget(const QString &pluginName, quint32 line);
    /** Same as addManualTarget(), but its ports come from a picked
        DeviceProfile instead of being typed in one at a time afterward. */
    void addTargetFromLibrary(const QString &pluginName, quint32 line);
    /** Add a port (net:sub:universe) to a hand-declared target. */
    void addManualPort(const QString &address);
    /** Drop a hand-declared target. Patches aimed at it are left alone. */
    void forgetTarget(const QString &address);

    /** Unicast a discovery probe at every address we believe in but have not
        heard from, so "silent" means no answer rather than no question. */
    void probeUnheardTargets();

    /** RDM (docs/design/RDM_DISCOVERY.md): @a p if it speaks RDM, else NULL */
    QLCIOPlugin *rdmPlugin(const QString &name) const;
    static QLCIOPlugin *rdmPlugin(QLCIOPlugin *p);
    /** The RDM Devices window on a node's ports (@a selectPort its
     *  Port-Address to start on, or -1), or through a universe's patch */
    void openRdmDevices(QLCIOPlugin *p, quint32 line, const QString &address, qint64 selectPort);
    void openRdmUniverse(QLCIOPlugin *p, quint32 line, quint32 universe);

    static QString itemPath(class QTreeWidgetItem *item);
    /** Put the list back at @p value after a rebuild. */
    void restoreScroll(const QPoint &value);

    /** Ordered name/value pairs as a tooltip table, or empty if there are none. */
    static QString propertyTooltip(const QString &title,
                                   const QList<QPair<QString, QString> > &props);
    /** Put a tooltip on every column, so it shows wherever the pointer lands. */
    static void setRowTooltip(class QTreeWidgetItem *item, const QString &html);

    /** Fill in a universe row's Carries cell with what is actually patched
     *  into it -- fixture count, head count (only when it differs from the
     *  fixture count -- most rigs are single-head and it would just repeat
     *  the same number), and channel usage out of 512, red when over. A
     *  no-op if nothing is patched to this universe. Shared by every kind
     *  of universe row (patched, pending, unpatched) so "what's configured
     *  here" reads the same regardless of whether the network path behind
     *  it currently resolves -- fixture assignment does not depend on
     *  that. */
    void setCarriesFixtures(class QTreeWidgetItem *item, quint32 universeId) const;

    /** Patch a universe and aim it at one physical port of a discovered node. */
    void patchUniverseToPort(const QString &pluginName, quint32 line,
                             const QString &deviceAddress, quint32 portAddress);
    /** The port address an output patch is aimed at, or invalid if untargeted. */
    bool patchTarget(quint32 universe, const QString &pluginName, quint32 line,
                     QString &address, quint32 &portAddress) const;

private:
    Doc *m_doc;
    QCheckBox *m_showUnused;
    /** "By universe": every universe in number order, each with where it
     *  goes, instead of the wiring tree (which has no place for a patched
     *  universe except under its output). */
    QCheckBox *m_byUniverse = nullptr;
    /** Build the "By universe" list (refresh() does, when it is on). */
    void buildUniverseList();
    /** Fill a By universe row's patch columns (output, IP, U, mode, input,
     *  profile, feedback, passthrough) from @p universe as it is now. */
    void setUniverseColumns(class QTreeWidgetItem *item, class Universe *universe) const;
    /** One of a universe's outputs as By universe shows it: its cells, why
     *  it cannot be reached now, its warnings (a duplicate, a broadcast
     *  beside an output to a node), and which output it is
     *  (ConnectionEditor::setLeg()). */
    struct OutputLegCells
    {
        QString out, ip, uni, uniDefault, mode, tip, key, plugin;
        QString names;              //!< the node's and the interface's, for the search
        QString id;                 //!< ConnectionEditor::legIdentity()
        QStringList trouble, warnings;
        int pick = 0;               //!< ConnectionEditor::LegPick
        int index = -1;
        int duplicateOf = -1;       //!< the earlier output it repeats, or -1
        bool broadcast = false, unicast = false;
    };
    QList<OutputLegCells> outputLegCells(class Universe *universe) const;
    /** Remove the output of @p universe that @p identity names
     *  (ConnectionEditor::legIdentity(): a live one closed, a kept one or its
     *  record dropped), one step of Undo Patch Change. Found again after the
     *  pane's edit is made, by what it is; gone or changed, nothing is
     *  removed and the note says so. */
    void removeOutputLeg(quint32 universe, const QString &identity);
    /** The pane beside the list on a new output for @p universe: nothing
     *  is sent until it is told where. */
    void addAnotherOutput(quint32 universe);
    /** Universes whose output rows were folded away by hand (By universe). */
    QSet<quint32> m_foldedUniverses;

    /** The search above the list, as Fixtures has: a row shows while it,
     *  a row above it or a row under it has the words in a column on
     *  screen (not Carries, which counts), or is the node, interface or
     *  protocol of that name. */
    class QLineEdit *m_search = nullptr;
    /** Whether the list on screen is a searched one: its open branches
     *  are the search's, not to be kept by the next rebuild. */
    bool m_searchShown = false;
    /** Hide the rows the search does not find (none, with no words). A
     *  rebuild calls it, so a search holds through the five-second tick,
     *  with @p folds: the branches opened and closed by hand meanwhile. */
    void applySearch(const QHash<QString, bool> &folds = QHash<QString, bool>());
    /** Which branches of the searched list are open, by path, for the
     *  rebuild about to happen; nothing when there is no search. */
    QHash<QString, bool> searchFolds() const;
    /** Keep which branches of the wiring are open (m_expanded), by path. */
    void rememberExpanded();

    /** By universe: the column a click on the header sorts the universes
     *  by (-1: number order) and which way. Kept in the settings. */
    int m_sortColumn = -1;
    bool m_sortDescending = false;
    /** A click on a header: by it, then the other way, then number order. */
    void slotHeaderClicked(int column);
    /** Put the universe rows in m_sortColumn's order, keeping what is open,
     *  picked and current (By universe; nothing in the wiring). */
    void sortUniverseRows();
    /** The arrow on the sorted column, By universe only. */
    void showSortIndicator();
    /** m_sortColumn while it is on screen By universe, else -1: a column
     *  taken off the list sorts nothing until it is back. */
    int sortColumnInUse() const;

    /** The patch columns By universe can show, by key ("output", "ip", "u",
     *  "mode", "input", "profile", "feedback", "pt"). */
    static QStringList universeColumnKeys();
    /** The ones shown, as remembered (connections/universeColumns). */
    QStringList shownUniverseColumns() const;
    /** Show or hide one, and remember it. */
    void setUniverseColumnShown(const QString &key, bool shown);
    /** Hide or show the patch columns for the view and the choice. */
    void applyUniverseColumns();
    /** The columns menu: a tick per patch column (header right-click, and
     *  the Columns button). */
    void fillColumnsMenu(class QMenu *menu);
    /** "Transmit mode of N selected universes": every Art-Net and sACN
     *  output leg of @p universes set to @p mode, as one undo step. */
    void setTransmitModeOn(const QList<quint32> &universes, const QString &mode);
    /** The "Show control & sync" branch and its rows, after the rest. */
    void addShowControlRows();
    /** The show-control branch, or nullptr. */
    class QTreeWidgetItem *showControlBranch() const;
    /** ⊞ ⊟: every row under the wiring's, or every universe's outputs */
    void foldAll(bool open);
    /** Mark every output row whose plugin reports trouble with where it goes
     *  (QLCIOPlugin::outputProblems()): the problem appended to Detail, in
     *  red, every problem in the tooltip. Both views end with it. */
    void markOutputProblems();
    /** By universe only: the patch columns to show (also the header's
     *  right-click). */
    class QToolButton *m_columnsButton = nullptr;
    class QPushButton *m_rescan;
    class QPushButton *m_undo;
    class QLabel *m_status;
    class QLabel *m_note = nullptr;
    /* Which branches are open, by full path, so the periodic rebuild does not
       fight the operator. Tracked as EXPANDED rather than collapsed because
       the default is now "protocol and interface open, devices closed": with a
       default that is closed in places and open in others, remembering only
       one direction cannot express the other. */
    QSet<QString> m_expanded;
    /* Line identities ("plugin|line") seen on the previous rebuild, so a line
       that was not there before can be recognised as newly plugged in. */
    QSet<QString> m_knownLines;
    bool m_linesBaselined;
    /* New lines stay visible for as long as the tab is open, rather than for
       the single rebuild in which they first appeared. */
    QSet<QString> m_newLines;
    /* Lines ("plugin|line") explicitly kept visible from the protocol row's
       "Add an interface..." action, session-persistently rather than just
       until the next rebuild -- unlike m_newLines. This is the closest this
       engine gets to "create an interface": a real network interface is a
       host NIC that already exists whether QLC+ has noticed it or not, so
       there is nothing to fabricate, only something to stop hiding. */
    QSet<QString> m_pinnedLines;
    bool m_populatedOnce;
    /* First show is the moment to go looking; the constructor may run long
       before anyone opens the tab. */
    bool m_shownOnce;
    /* The first-arrival poll has run (it waits for arrivalScanEnabled()). */
    bool m_arrivalPolled;
    static bool s_arrivalScanEnabled;
    /** Suppresses itemChanged while refresh() rebuilds the tree. */
    bool m_rebuilding;
    /* Nodes announce roughly once a second, so an empty tree in the first
       moments means "not yet", not "nothing there". */
    class QElapsedTimer *m_since;
    QTreeWidget *m_tree;
    /** Asks the patch questions and makes the change (shared). */
    UniversePatcher *m_patcher = nullptr;
    /** On the right: what the selected universe is sending. */
    class UniverseOutputView *m_output;
    /** The right side: the output view, or the show-control panel. */
    class QStackedWidget *m_side = nullptr;
    QWidget *m_outputPage = nullptr;

    /* The selected universe's connection, beside the list (the same form
       as Edit Connection…, made as each field is committed), then the DMX
       grid of what it sends. */
    friend class PatchCellDelegate;
    class ConnectionEditor *m_connPane = nullptr;
    class QStackedWidget *m_paneStack = nullptr;
    class QLabel *m_panePlaceholder = nullptr;
    class QSplitter *m_universeSplit = nullptr;
    class QSplitter *m_outerSplit = nullptr;
    class QScrollArea *m_outScroll = nullptr;
    /** Test mode (Doc::testChannels()): the Test button, and the banner that
     *  says "Testing channels: N held" (or why Test is refused). */
    class QPushButton *m_testButton = nullptr;
    class QLabel *m_testBanner = nullptr;
public:
    /** Turn Test mode on or off, as the Test button does. On is refused in
     *  Operate: false, with the reason in the banner. */
    bool setTestMode(bool on);
    QPushButton *testButton() const { return m_testButton; }
    QLabel *testBanner() const { return m_testBanner; }
private:
    void updateTestBanner();
    bool m_userSplit = false;
    int m_laidOutWidth = 0;
    int m_laidOutWanted = 0;
    /** Show @p item's universe (and leg) in the pane. */
    void showConnectionOf(QTreeWidgetItem *item);
    /** Share the width: list, settings, then the DMX grid (which gives way). */
    void layoutSide();
    /** The width the list wants By universe: the name and the output side's
     *  columns (Output, P, IP, U, Mode) whole, never scrolled to. 0 in the
     *  wiring. */
    int outputSideWidth() const;
    int outputColumnNeed() const;
public:
    /** By universe: Output has the width the other columns leave (see the
     *  .cpp). */
    void fitOutputColumn();
private:
    /** A By universe cell edited in place: a universe row, a patch column. */
    bool isGridCell(const QModelIndex &index) const;
    QWidget *createCellEditor(QWidget *parent, const QModelIndex &index);
    /** Make one cell's edit, through the same form the pane and Edit
     *  Connection… use: @p value is the protocol's name (Output), the text
     *  typed (IP, U), the mode, the input's label, the profile's name, or
     *  "on"/"off" (PT). False and @p error when it is refused. */
    bool commitCell(quint32 universe, int column, const QString &value, QString *error = nullptr,
                    const QString &legId = QString());
    QWidget *m_showControlPanel = nullptr;
    QList<QStringList> m_showControlRows;
    /* Nodes announce themselves about once a second, so a periodic rebuild
       keeps the view honest without a manual rescan. */
    QTimer *m_refreshTimer;
    QTimer *m_problemRefresh = nullptr;   ///< coalesces output-trouble rebuilds
    /* Rows tinted by live input, and the timer that fades them. Keyed by
       universe id: the row a universe occupies is rebuilt every few seconds,
       so a pointer would dangle. */
    QSet<quint32> m_activeUniverses;
    QTimer *m_activityTimer;

    /* Selected universes in the order they were clicked. A selection model
       only knows WHAT is selected, and lists it in row order, so the order
       someone picked them in -- which is the order they want them on a
       node's ports -- has to be recorded as it happens. */
    QList<quint32> m_selectionOrder;

    /* The plural actions of the menu that is open right now, so every
       per-kind branch of slotContextMenu() handles them the same way (see
       handleUniversalMenuAction()). Reset every time a menu opens. */
    class QAction *m_pluralRetarget = nullptr;
    class QAction *m_pluralPatch = nullptr;
    class QAction *m_pluralUnpatch = nullptr;
    /** "Transmit mode of N selected universes" ▸ one action per mode. */
    QList<class QAction *> m_pluralModes;
    QList<quint32> m_pluralUniverses;
    QList<UnpatchLeg> m_pluralLegs;
};

#endif
