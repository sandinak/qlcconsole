/*
  Q Light Controller Plus - qlcconsole
  controlsurfaceboards.h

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

#ifndef CONTROLSURFACEBOARDS_H
#define CONTROLSURFACEBOARDS_H

#include <QHash>
#include <QList>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QWidget>
#include <climits>

#include "qlcui_export.h"
#include "universe.h"

class ControllerTestPanel;
class Doc;
class QCheckBox;
class QComboBox;
class QGridLayout;
class QBoxLayout;
class QStackedWidget;
class QTreeWidget;
class QTreeWidgetItem;
class QVBoxLayout;
class QLabel;
class QPushButton;

/** @addtogroup ui_io
 * @{
 */

/**
 * The Boards tab of Control ▸ Control Surfaces…: every control surface this
 * computer has found, connected or not -- the boards the show has patched
 * (plugged in or not), and the boards plugged in with no universe yet. It is
 * laid out as the rest of the app is: a tree on the left (below the
 * workspace when the window is narrow), its sections Plugged in, Not set up,
 * This show's boards, not plugged in here, and Game controllers, one row a
 * board (its name and its status in words, a warning sign only where
 * something is wrong -- never colour alone; a board's other ports folded
 * under it). Each board is listed once: two universes on one port are one
 * row, which says so and offers to unpatch the extra one.
 *
 * The workspace on the right is the board picked, as the footer chip shows
 * it: its name and status, its layout (a menu of the layouts that fit, the
 * default marked "(Default)") and its buttons Set Up, Remove (an unplugged
 * board), Never for This Board, Patch It… (a board not here), its patch in
 * one line, the show's and this computer's jobs on it, then the detail
 * widget the window gives it (the board's map, with Lamp Test, Board Log and
 * pages). It keeps nothing of its own: SurfaceAutoPatch does each act, and
 * the rows are read again whenever a board comes or goes.
 *
 * Game controllers are listed after the boards (board Q417 A: every
 * control-surface setting is here; Connections keeps the patch): each one
 * connected, and each one this computer keeps jobs for that is not. A
 * controller's page holds its jobs on this computer (ControllerJobs: Run
 * cues, Follow spot, Focus) and, connected, Test This Controller: the
 * live picture, every input, the sticks and Check Mapping
 * (ControllerTestPanel) under it. The test takes the pad (the runner is
 * disarmed, as the Controller Test window did), so only that button, or
 * ControlSurfacesWindow::openController(), starts it; any other row, tab or
 * closing the window ends it.
 */
class QLC_UI_EXPORT ControlSurfaceBoards final : public QWidget
{
    Q_OBJECT

public:
    explicit ControlSurfaceBoards(Doc *doc, QWidget *parent = nullptr);

    /** The tree's sections, in their order. */
    enum Section { PluggedIn, NotSetUp, NotHere, KeptHere, Controllers, Sections };
    /** A section's title: "Plugged in", "Not set up"... */
    static QString sectionTitle(Section section);

    /** One board, as a row says it. */
    struct Board
    {
        Section section = PluggedIn;   ///< where the tree lists it
        quint32 universe = UINT_MAX;   ///< its universe; UINT_MAX: none yet (plugged in, not set up)
        bool plugged = true;
        QString name;                  ///< "APC40 mkII"
        QString device;                ///< the port's name
        QString plugin;
        QString current;               ///< the layout it is patched with (empty: none)
        QString defaultLayout;
        QStringList layouts;           ///< the layouts that fit it, the default first
        QString status;                ///< "Connected", "Not Connected"... in words
        bool warns = false;            ///< a DAW may drive it too, or a control has two jobs
        bool declined = false;         ///< Never for This Board
        bool unknown = false;          ///< plugged in, no profile claims its name: Set Up asks which one it is
        bool pad = false;              ///< a game controller (its jobs and test, no layout)
        QString identity;              ///< a game controller's (ControllerJobs); a board's, as this computer's desk knows it
        bool kept = false;             ///< not here nor in this show: listed for this computer's console keys on it
        QStringList consoleKeys;       ///< this computer's console keys on it, one line each: "F1: Blackout"
        quint32 line = UINT_MAX;       ///< a connected game controller's input line on its plugin
        bool inShowOnly = false;       ///< listed for what the show has on it (no layout drawn for it)
        QString patch;                 ///< how it is patched, in words: "MIDI · APC40 mkII · universe 3 · Akai APC40 mkII"
        QString showJobs;              ///< what this show gives it: "12 triggers, the Encoder bank"
        QString computerJobs;          ///< what this computer gives it: desk roles, a controller's jobs
        QString state;                 ///< the tree's word: Connected, Check, Not set up, Not plugged in here...
        bool profileMissing = false;   ///< its profile is not installed on this computer
        QStringList mapped;            ///< the show's Control Map entries on it, one line each
        QList<quint32> shared;         ///< other universes listening to its port (one row: a warning, a fix)
        QStringList otherPorts;        ///< its other ports plugged in here, not used ("APC64 Notes (APC64)")
    };
    /** Every board this computer has found, by universe, then the free
     *  ones; and every board the show has (a patch kept for a device not
     *  here, one with no layout drawn, with jobs or triggers on it), whatever
     *  this computer sees. */
    static QList<Board> boardsOf(Doc *doc);
    /** What the show gives @p universe's board (its triggers, the Encoder
     *  bank, a page set for @p profile), in words; empty: nothing. */
    static QString showJobsOf(Doc *doc, quint32 universe, const QString &profile);
    /** What this computer gives @p universe's board (its desk roles). */
    static QString computerJobsOf(Doc *doc, quint32 universe);
    /** This computer's console keys on the board @p identity, one line each. */
    static QStringList consoleKeysOf(Doc *doc, const QString &identity);
    /** Pick the board this computer's desk knows as @p identity
     *  (DeskRecord::jobBoards()); false when no row is it. */
    bool selectIdentity(const QString &identity);
    /** Take every console key of the board @p identity off this computer
     *  (Forget This Board). The PIN where the desk is locked; false: not done. */
    bool forgetBoard(const QString &identity);
    /** Forget This Board… on @p row's page; null on a board that is here, or
     *  that has no console keys on this computer. */
    QPushButton *forgetButton(int row) const { return m_rows.at(row).forget; }
    /** "Its console keys on this computer" on @p row's page; null where the
     *  board's map shows them. */
    QLabel *consoleKeysLabel(int row) const { return m_rows.at(row).consoleKeys; }
    /** The show's Control Map entries on @p universe: "Clip 1,1: Warm wash (Toggle)". */
    static QStringList mappedOf(Doc *doc, quint32 universe);

    int rowCount() const { return int(m_rows.size()); }
    Board board(int row) const { return m_rows.at(row).board; }
    QLabel *nameLabel(int row) const { return m_rows.at(row).name; }
    QLabel *statusLabel(int row) const { return m_rows.at(row).status; }
    QComboBox *layoutBox(int row) const { return m_rows.at(row).layout; }
    QPushButton *setUpButton(int row) const { return m_rows.at(row).setUp; }
    QPushButton *removeButton(int row) const { return m_rows.at(row).remove; }
    QPushButton *neverButton(int row) const { return m_rows.at(row).never; }
    /** "Use Its Desk Roles…" on a patched board with no drawing whose
     *  profile declares GO, Back or the Grand Master (Surfaces S3a): null
     *  when it has none to offer. */
    QPushButton *typeRolesButton(int row) const { return m_rows.at(row).typeRoles; }
    /** What that button does: @p universe's type roles learned for this
     *  computer (DeskRecord::useTypeRoles()), a control the show uses -- a
     *  Control Map trigger, a Virtual Console widget, the show's Grand
     *  Master input -- skipped and named in @p notes. The PIN where the desk
     *  is locked. Never in Operate. Returns how many were learned. */
    static int useTypeRoles(Doc *doc, quint32 universe, QWidget *parent, QStringList *notes = nullptr);
    QLabel *emptyLine() const { return m_empty; }
    /** Patch It… on @p row's page (a board not connected, or its profile
     *  missing); null otherwise. The only one: the tree has none. */
    QPushButton *patchButton(int row) const { return m_rows.at(row).patch; }
    /** "What the show maps on it" on @p row's page (a board with no map drawn); null otherwise. */
    QLabel *mappedLabel(int row) const { return m_rows.at(row).mapped; }
    /** The one-line patch on @p row's page: "MIDI · APC40 mkII · universe 1". */
    QLabel *patchLabel(int row) const { return m_rows.at(row).patchLine; }
    /** The show's and this computer's jobs on @p row's page. */
    QLabel *jobsLabel(int row) const { return m_rows.at(row).jobsLine; }
    /** "Universe 2 and universe 79 both listen to …" on @p row's page; null
     *  when one universe has its port. */
    QLabel *sharedLabel(int row) const { return m_rows.at(row).shared; }
    /** Unpatch Universe N (the extra one on @p row's port), by universe. */
    QList<QPushButton *> unpatchButtons(int row) const { return m_rows.at(row).unpatch; }
    /** Undo of the last Unpatch Universe N, on the page of the board it
     *  was on; null elsewhere. */
    QPushButton *undoUnpatchButton(int row) const { return m_rows.at(row).undoUnpatch; }
    /** Take @p universe off the port it shares with another (live or kept
     *  for a board not here); Undo is offered on the board's page (and, live,
     *  Edit ▸ Undo). False: it shares no port. */
    bool unpatchShared(quint32 universe);
    /** Put back what the last unpatchShared() took. */
    bool undoUnpatchShared();
    /** The tree of boards on the left. */
    QTreeWidget *tree() const { return m_tree; }
    /** @p row's line in the tree (its other ports are its children). */
    QTreeWidgetItem *itemOf(int row) const;
    /** @p section's title line; null when nothing is listed in it. */
    QTreeWidgetItem *sectionItem(Section section) const;
    /** @p row's line as the tree says it: "APC40 mkII  Connected". */
    QString rowText(int row) const;
    /** Pick @p row (as a click on its line does). */
    void setCurrentRow(int row);
    /** The board picked (-1: none). */
    int currentRow() const;
    /** Pick the board of @p universe; false when no row has it. */
    bool selectUniverse(quint32 universe);
    /** The widget under the board's own buttons (the window's map); shown
     *  only while the picked board is patched. */
    void setDetail(QWidget *detail);

    /** Pick the game controller @p device (its input line's name) of
     *  @p plugin, or the first controller connected when @p device is
     *  empty; false when no row has it. */
    bool selectController(const QString &plugin = QString(), const QString &device = QString());
    /** The switch of @p job (a ControllerJobs::Job) on @p row's page; null
     *  on a board's. */
    QCheckBox *jobSwitch(int row, int job) const;
    /** The "Known as" line of @p row's page (a controller's): how it is
     *  told from another of its model. */
    QLabel *knownAsLabel(int row) const { return m_rows.at(row).knownAs; }
    /** Test This Controller on @p row's page; null on a board's or an
     *  unplugged controller's. */
    QPushButton *testButton(int row) const { return m_rows.at(row).test; }
    /** Start the test of the controller picked (Test This Controller):
     *  null when the row picked is not a connected controller. */
    ControllerTestPanel *startTest();
    /** End the test (the pad is the runner's again). */
    void stopTest();
    /** The test on now, or null. */
    ControllerTestPanel *controllerTest() const;

signals:
    /** A board was picked (or the list was read again and this one is still
     *  picked): its universe (UINT_MAX: not patched yet), and whether it is
     *  plugged in. -1 universe row: nothing is listed. */
    void boardSelected(quint32 universe, bool plugged);
    /** The list is empty. */
    void noBoard();
    /** A game controller's row was picked: the window hides the board's map. */
    void controllerSelected(bool plugged);
    /** Patch It…: Connections, on @p universe's input (where the fix is). */
    void patchRequested(quint32 universe);

public slots:
    /** Read the boards again. */
    void refresh();

private:
    struct Row
    {
        Board board;
        QWidget *page = nullptr;
        QLabel *name = nullptr;
        QLabel *status = nullptr;
        QComboBox *layout = nullptr;
        QPushButton *setUp = nullptr;
        QPushButton *remove = nullptr;
        QPushButton *never = nullptr;
        QPushButton *typeRoles = nullptr;
        QHash<int, QCheckBox *> jobs;   ///< a controller's: by ControllerJobs::Job
        QLabel *knownAs = nullptr;
        QPushButton *test = nullptr;
        QPushButton *patch = nullptr;
        QLabel *mapped = nullptr;
        QLabel *patchLine = nullptr;
        QLabel *jobsLine = nullptr;
        QLabel *consoleKeys = nullptr;
        QPushButton *forget = nullptr;
        QLabel *shared = nullptr;
        QList<QPushButton *> unpatch;
        QPushButton *undoUnpatch = nullptr;
        QTreeWidgetItem *item = nullptr;
    };
    /** What unpatchShared() took, for its Undo. */
    struct Unpatched
    {
        quint32 universe = UINT_MAX;
        QString device;
        bool live = false;
        QString plugin;
        quint32 line = 0;
        QString profile;
        QList<Universe::OfflinePatch> kept;    ///< a board not here: its kept input patches
    };
    /** The tree's lines, from m_rows. */
    void fillTree(int pick);
    /** The tree beside the workspace, or above it when narrow. */
    void fitDirection();
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;
    /** The scroll area's viewport it is in: its width says narrow or not. */
    bool eventFilter(QObject *watched, QEvent *event) override;
    QPointer<QWidget> m_viewport;
    /** A game controller's page: its jobs, how it is told apart, its test. */
    void buildPadPage(Row &r);
    void refreshJobs();
    void setUpRow(int row);
    void removeRow(int row);
    void neverRow(int row);

    void announce();

    Doc *m_doc;
    QTreeWidget *m_tree = nullptr;
    QStackedWidget *m_stack = nullptr;
    QVBoxLayout *m_right = nullptr;
    QWidget *m_detail = nullptr;
    QWidget *m_body = nullptr;
    QLabel *m_empty;
    QBoxLayout *m_cols = nullptr;
    QWidget *m_workspace = nullptr;
    QList<Row> m_rows;
    QList<QTreeWidgetItem *> m_sections;    ///< by Section; null: nothing in it
    Unpatched m_unpatched;
    int m_current = -1;                     ///< the row picked (a port under it picks it too)
    QWidget *m_testBox = nullptr;           ///< under the pages: the test, while one is on
    QPointer<QWidget> m_test;               ///< a ControllerTestPanel (QPointer of the whole type only in the .cpp)
    QString m_testKey;                      ///< the row it tests (keyOf() in the .cpp)
    bool m_queued = false;
    QStringList m_keptIds;                  ///< the boards with console keys here when last read
};

/** @} */

#endif
