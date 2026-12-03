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
class QLabel;
class QPushButton;

/** @addtogroup ui_io
 * @{
 */

/**
 * The Boards tab of File ▸ Control Surfaces…: every control surface this
 * computer has found, connected or not -- the boards the show has patched
 * (plugged in or not), and the known boards that are plugged in with no
 * universe yet. One row each: its name, its layout (a menu of the layouts
 * that fit, the default marked "(Default)"), its status in words (Connected,
 * Not Connected, Not Set Up, with a warning sign when a DAW may drive it
 * too -- never colour alone) and its buttons: Set Up, Remove (an unplugged
 * board), Never for This Board. It keeps nothing of its own: SurfaceAutoPatch
 * does each act, and the rows are read again whenever a board comes or goes.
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

public slots:
    /** Read the boards again. */
    void refresh();

private:
    struct Row
    {
        Board board;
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

    Doc *m_doc;
    QGridLayout *m_grid;
    QLabel *m_empty;
    QList<Row> m_rows;
    bool m_queued = false;
};

/** @} */

#endif
