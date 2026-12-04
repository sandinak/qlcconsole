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

#include <QList>
#include <QString>
#include <QStringList>
#include <QWidget>

#include "qlcui_export.h"

class Doc;
class QComboBox;
class QGridLayout;
class QListWidget;
class QStackedWidget;
class QVBoxLayout;
class QLabel;
class QPushButton;

/** @addtogroup ui_io
 * @{
 */

/**
 * The Boards tab of File ▸ Control Surfaces…: every control surface this
 * computer has found, connected or not -- the boards the show has patched
 * (plugged in or not), and the known boards that are plugged in with no
 * universe yet. Pick a board in the list on the left (its name and its status
 * in words: Connected, Not Connected, Not Set Up, with a warning sign when a
 * DAW may drive it too -- never colour alone); on the right is what it does,
 * as the footer chip shows it: its layout (a menu of the layouts that fit,
 * the default marked "(Default)") and its buttons Set Up, Remove (an
 * unplugged board), Never for This Board, then the detail widget the window
 * gives it (the board's map, with its jobs, Lamp Test, Board Log and
 * pages). It keeps nothing of its own: SurfaceAutoPatch does each act, and
 * the rows are read again whenever a board comes or goes.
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
        bool declined = false;         ///< Never for This Board
    };
    /** Every board this computer has found, by universe, then the free ones. */
    static QList<Board> boardsOf(Doc *doc);

    int rowCount() const { return int(m_rows.size()); }
    Board board(int row) const { return m_rows.at(row).board; }
    QLabel *nameLabel(int row) const { return m_rows.at(row).name; }
    QLabel *statusLabel(int row) const { return m_rows.at(row).status; }
    QComboBox *layoutBox(int row) const { return m_rows.at(row).layout; }
    QPushButton *setUpButton(int row) const { return m_rows.at(row).setUp; }
    QPushButton *removeButton(int row) const { return m_rows.at(row).remove; }
    QPushButton *neverButton(int row) const { return m_rows.at(row).never; }
    QLabel *emptyLine() const { return m_empty; }
    /** The list of boards on the left. */
    QListWidget *list() const { return m_list; }
    /** The board picked (-1: none). */
    int currentRow() const;
    /** Pick the board of @p universe; false when no row has it. */
    bool selectUniverse(quint32 universe);
    /** The widget under the board's own buttons (the window's map); shown
     *  only while the picked board is patched. */
    void setDetail(QWidget *detail);

signals:
    /** A board was picked (or the list was read again and this one is still
     *  picked): its universe (UINT_MAX: not patched yet), and whether it is
     *  plugged in. -1 universe row: nothing is listed. */
    void boardSelected(quint32 universe, bool plugged);
    /** The list is empty. */
    void noBoard();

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
    };
    void setUpRow(int row);
    void removeRow(int row);
    void neverRow(int row);

    void announce();

    Doc *m_doc;
    QListWidget *m_list = nullptr;
    QStackedWidget *m_stack = nullptr;
    QVBoxLayout *m_right = nullptr;
    QWidget *m_detail = nullptr;
    QWidget *m_body = nullptr;
    QLabel *m_empty;
    QList<Row> m_rows;
    bool m_queued = false;
};

/** @} */

#endif
