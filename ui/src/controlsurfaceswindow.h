/*
  Q Light Controller Plus - qlcconsole
  controlsurfaceswindow.h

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

#ifndef CONTROLSURFACESWINDOW_H
#define CONTROLSURFACESWINDOW_H

#include <QDialog>

#include "controlsearch.h"
#include "qlcui_export.h"

class ControlSurfaceBoards;
class ControllerTestPanel;
class ControlSurfacesPanel;
class JumpSearch;
class QLabel;
class ControlMapPanel;
class DeskSetupPanel;
class QHideEvent;
class QShowEvent;
class QTabWidget;
class Doc;

/** @addtogroup ui_io
 * @{
 */

/**
 * Control ▸ Control Surfaces… (board Q417 A, refined 2026-12-04: the one home of
 * everything a board does), like Logic Pro's Control Surfaces ▸ Setup. Five
 * tabs: Boards (pick a board on the left, as the footer's Surfaces chip
 * shows it on the right: its layout, Set Up, Remove, Never for This Board,
 * then its map with the jobs, Lamp Test, Board Log and pages; boards found,
 * connected or not), Control Map (the one table of what each control fires,
 * with Emergency Stop… and the encoder bank: it moved here from Connections
 * 2026-12-04), Triggers and Jobs (the status of the Control Map, emergency stop,
 * encoder bank, Virtual Console inputs, speed masters, Grand Master, who has
 * each control), Board Options (the PMJ, boards without feedback, controller
 * setup, the devices waiting for a set-up), Desk Roles (GO, Back, STOP,
 * Grand Master) and Hazards (this computer's Hazard hold, arm and kill
 * keys). The Boards tab lists the game controllers too, after the boards:
 * each one's jobs and its test (it replaces the Controller Test window, from
 * Settings ▸ Advanced and Connections). It replaces Desk Set-Up.
 * Connections ▸ Devices keeps the devices:
 * HID and MIDI info and the universe or port a board is patched to. Not
 * modal: the Run tab stays usable. One per window. The spotters are the
 * show's, in File ▸ Show Settings ▸ Hazards.
 */
class QLC_UI_EXPORT ControlSurfacesWindow final : public QDialog
{
    Q_OBJECT

public:
    enum Tab { BoardsTab, ControlMapTab, JobsTab, OptionsTab, DeskRolesTab, HazardsTab };

    explicit ControlSurfacesWindow(Doc *doc, QWidget *parent = nullptr);

    ControlSurfaceBoards *boards() const { return m_boards; }
    /** The panel that owns the Triggers and Jobs and Board Options pages. */
    ControlSurfacesPanel *panel() const { return m_panel; }
    /** The Control Map: the one table of what each control fires, with the
     *  emergency stop and the encoder bank (it is not in Connections). */
    ControlMapPanel *controlMap() const { return m_map; }
    DeskSetupPanel *rolesPanel() const { return m_roles; }
    DeskSetupPanel *hazardsPanel() const { return m_hazards; }
    QTabWidget *tabs() const { return m_tabs; }
    void showTab(Tab tab);
    /** The search over the tabs: a job on any board, in any of its modes and
     *  pages ("Blind", "Hazard hold"), by what it moves too ("curtain",
     *  "3.45"). A match rings its key on that board's map and foundLine()
     *  says what else the job takes (a mode's key, Shift). It only looks. */
    JumpSearch *searchBox() const { return m_search; }
    QLabel *foundLine() const { return m_found; }
    /** Bring the Control Map tab forward with the part @p key in view (see openControlMap()). */
    void showControlMap(const QString &key);

    /** Show the window (one per show; raised when it is open already),
     *  on @p tab when given (else the tab it was left on). Returns it. */
    static ControlSurfacesWindow *open(Doc *doc, QWidget *parent, int tab = -1);
    /** Open on the Control Map tab with the part @p key ("map": the table,
     *  "estop": Emergency Stop…, "encoder": the encoder bank) in view. */
    static ControlSurfacesWindow *openControlMap(Doc *doc, QWidget *parent, const QString &key);
    /** As open(), with the board of @p universe picked on the Boards tab. */
    static ControlSurfacesWindow *openBoard(Doc *doc, QWidget *parent, quint32 universe);
    /** As open(), with the game controller @p device of @p plugin (the
     *  first connected when empty) picked on the Boards tab and its test
     *  started. The window either way; its test is controllerTest(), null
     *  when no such controller is connected. */
    static ControlSurfacesWindow *openController(Doc *doc, QWidget *parent,
                                                 const QString &plugin = QString(),
                                                 const QString &device = QString());
    /** The game controller test on the Boards tab, or null. */
    ControllerTestPanel *controllerTest() const;

protected:
    /** Shown again after a close (open() replaces a closed window, but any
     *  other path may show it): its rows read the show again. */
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    void goToControl(const ControlSearch::BoardMatch &match);

    JumpSearch *m_search;
    QLabel *m_found;
    QList<ControlSearch::BoardMatch> m_matches;
    QTabWidget *m_tabs;
    ControlSurfaceBoards *m_boards;
    ControlSurfacesPanel *m_panel;
    ControlMapPanel *m_map;
    DeskSetupPanel *m_roles;
    DeskSetupPanel *m_hazards;
};

/** @} */

#endif
