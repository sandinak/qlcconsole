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

#include "qlcui_export.h"

class ControllerTestPanel;
class Doc;
class QCheckBox;
class QComboBox;
class QGridLayout;
class QTableWidget;
class QStackedWidget;
class QVBoxLayout;
class QLabel;
class QPushButton;

/** @addtogroup ui_io
 * @{
 */

/**
 * The Boards tab of Control ▸ Control Surfaces…: every control surface this
 * computer has found, connected or not -- the boards the show has patched
 * (plugged in or not), and the known boards that are plugged in with no
 * universe yet -- then the game controllers. One table lists them, once
 * each (his bench, build aae500e0c: "I don't understand this layout"): the
 * board's short name (its serial or address in the tooltip), Connected or
 * Not connected, the universe it is patched to, and how many jobs the show
 * and this computer give it. Never colour alone: a warning is a sign and
 * words.
 *
 * Under the table is the page of the board picked: its name and status
 * once, then one aligned row a fact, each with its own action -- Layout
 * (the menu of layouts that fit, the default marked "(Default)", Set Up,
 * and why Set Up is off when it is), Patched to (Patch It… where the fix
 * is in Connections), In this show (what the Control Map has on it, with
 * links to the Control Map and Triggers and Jobs tabs), On this computer
 * (its desk roles, a link to Desk Roles, Use Its Desk Roles… where its
 * profile offers them) -- and the secondary acts as small text buttons:
 * Remove (an unplugged board; Undo is offered) and Never Set Up by Itself.
 * Under the page is the detail widget the window gives it (the board's map,
 * with its jobs, Lamp Test, Board Log and pages). It keeps nothing of its
 * own: SurfaceAutoPatch does each act, and the rows are read again whenever
 * a board comes or goes.
 *
 * Game controllers are listed after the boards (board Q417 A: every
 * control-surface setting is here; Connections keeps the patch): each one
 * connected, and each one this computer keeps jobs for that is not. A
 * controller's page is laid out the same way: its jobs on this computer
 * (ControllerJobs: Run cues, Follow spot, Focus), how it is known and,
 * connected, Test This Controller: the live picture, every input, the
 * sticks and Check Mapping (ControllerTestPanel) under it. The test takes
 * the pad (the runner is disarmed, as the Controller Test window did), so
 * only that button, or ControlSurfacesWindow::openController(), starts it;
 * any other row, tab or closing the window ends it.
 */
class QLC_UI_EXPORT ControlSurfaceBoards final : public QWidget
{
    Q_OBJECT

public:
    explicit ControlSurfaceBoards(Doc *doc, QWidget *parent = nullptr);

    /** One board, as a row says it. */
    struct Board
    {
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
        bool declined = false;         ///< Never Set Up by Itself
        bool pad = false;              ///< a game controller (its jobs and test, no layout)
        QString identity;              ///< a game controller's (ControllerJobs)
        quint32 line = UINT_MAX;       ///< a connected game controller's input line on its plugin
        bool inShowOnly = false;       ///< listed for what the show has on it (no layout drawn for it)
        QString patch;                 ///< how it is patched, in full (the tooltip): "MIDI · APC40 mkII · universe 3 · Akai APC40 mkII"
        QString showJobs;              ///< what this show gives it: "12 triggers, the Encoder bank"
        QString computerJobs;          ///< what this computer gives it: desk roles, a controller's jobs
        int showJobCount = 0;          ///< how many: each trigger, the Encoder bank, a page set
        int computerJobCount = 0;      ///< how many: each desk role, each of a controller's jobs
        bool profileMissing = false;   ///< its profile is not installed on this computer
        QStringList mapped;            ///< the show's Control Map entries on it, one line each
    };
    /** Every board this computer has found, by universe, then the free
     *  ones; and every board the show has (a patch kept for a device not
     *  here, one with no layout drawn, with jobs or triggers on it), whatever
     *  this computer sees. */
    static QList<Board> boardsOf(Doc *doc);
    /** What the show gives @p universe's board (its triggers, the Encoder
     *  bank, a page set for @p profile), in words; empty: nothing. How many
     *  in @p count when given. */
    static QString showJobsOf(Doc *doc, quint32 universe, const QString &profile, int *count = nullptr);
    /** What this computer gives @p universe's board (its desk roles); how many in @p count. */
    static QString computerJobsOf(Doc *doc, quint32 universe, int *count = nullptr);
    /** A board's name as the list says it: @p name less a trailing serial
     *  or address in brackets ("DualSense Wireless Controller (4C:B9:…)"). */
    static QString shortName(const QString &name);
    /** The table's words for @p b: "Connected" / "Not connected"; "Universe
     *  1" / "Not patched"; "3 in this show · 1 on this computer" / "None". */
    static QString statusText(const Board &b);
    static QString patchedText(const Board &b);
    static QString jobsText(const Board &b);
    /** The show's Control Map entries on @p universe: "Clip 1,1: Warm wash (Toggle)". */
    static QStringList mappedOf(Doc *doc, quint32 universe);

    int rowCount() const { return int(m_rows.size()); }
    Board board(int row) const { return m_rows.at(row).board; }
    /** The page's heading: the board's name, and its status in words. */
    QLabel *nameLabel(int row) const { return m_rows.at(row).name; }
    QLabel *statusLabel(int row) const { return m_rows.at(row).status; }
    QComboBox *layoutBox(int row) const { return m_rows.at(row).layout; }
    QPushButton *setUpButton(int row) const { return m_rows.at(row).setUp; }
    /** Why Set Up is off, beside it (hidden while it is on). */
    QLabel *setUpReason(int row) const { return m_rows.at(row).setUpWhy; }
    /** Patched to: "Universe 3", "Not patched". */
    QLabel *patchedLabel(int row) const { return m_rows.at(row).patched; }
    /** On this computer: its desk roles, and the link to Desk Roles. */
    QLabel *computerLabel(int row) const { return m_rows.at(row).computer; }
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
    /** The one list: a line a board, then a line a game controller. */
    QTableWidget *list() const { return m_list; }
    enum Column { BoardColumn, StatusColumn, PatchedColumn, JobsColumn, Columns };
    /** Patch It… on @p row's page (a board not connected, or with a
     *  profile this computer does not have); null otherwise. */
    QPushButton *patchButton(int row) const { return m_rows.at(row).patch; }
    /** In this show on @p row's page: what the show maps on it, with links
     *  to the Control Map and Triggers and Jobs; null on a board with no
     *  universe and on a game controller's. */
    QLabel *mappedLabel(int row) const { return m_rows.at(row).mapped; }
    /** Pick the board of @p row (the list and its page). */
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
    /** A link on a page: the window's tab @p tab (ControlSurfacesWindow::Tab). */
    void tabRequested(int tab);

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
        QLabel *setUpWhy = nullptr;
        QLabel *patched = nullptr;
        QLabel *computer = nullptr;
        QPushButton *remove = nullptr;
        QPushButton *never = nullptr;
        QPushButton *typeRoles = nullptr;
        QHash<int, QCheckBox *> jobs;   ///< a controller's: by ControllerJobs::Job
        QLabel *knownAs = nullptr;
        QPushButton *test = nullptr;
        QPushButton *patch = nullptr;
        QLabel *mapped = nullptr;
    };
    /** The list's lines, from m_rows. */
    void fillList();
    /** The list as tall as its lines (a few; more scroll). */
    void fitList();
    /** Show @p row's page, the stack as tall as it. */
    void showPage(int row);
    /** The heading of a page: its name and its status, once. */
    void buildHeading(Row &r, QGridLayout *grid, const QString &tip);
    /** A board's page: its rows of facts and their acts. */
    void buildBoardPage(Row &r, int index);
    /** A game controller's page: its jobs, how it is told apart, its test. */
    void buildPadPage(Row &r);
    void refreshJobs();
    void setUpRow(int row);
    void removeRow(int row);
    void neverRow(int row);

    void announce();

    Doc *m_doc;
    QTableWidget *m_list = nullptr;
    QStackedWidget *m_stack = nullptr;
    QVBoxLayout *m_right = nullptr;
    QWidget *m_detail = nullptr;
    QWidget *m_body = nullptr;
    QLabel *m_empty;
    QList<Row> m_rows;
    QWidget *m_testBox = nullptr;           ///< under the pages: the test, while one is on
    QPointer<QWidget> m_test;               ///< a ControllerTestPanel (QPointer of the whole type only in the .cpp)
    QString m_testKey;                      ///< the row it tests (keyOf() in the .cpp)
    bool m_queued = false;
};

/** @} */

#endif
