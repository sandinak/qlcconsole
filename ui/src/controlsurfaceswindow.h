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
class QLayout;
class ControlMapPanel;
class DeskSetupPanel;
class QHideEvent;
class QShowEvent;
class QTabWidget;
class QLabel;
class SurfaceKeyLine;
class Doc;

/** @addtogroup ui_io
 * @{
 */

/**
 * Control ▸ Control Surfaces… (board Q417 A; the owner 2026-12-24: "the idea
 * of the surfaces on the left and then when selected options on the right ..
 * if we need tabs per board they can be under there"): the one home of
 * everything a board does.
 *
 * Over both, the search for a job on any board (JumpSearch, ControlSearch).
 * On the left, every surface (ControlSurfaceBoards): All Surfaces, the boards
 * plugged in and not configured, the show's boards plugged in or not, the
 * game controllers, the computer keyboard; Add…, Remove and Rescan under it.
 * On the right, the one picked:
 *  - a board: Keys (its drawing, here or not: SurfaceMaps), Key List (what
 *    each key does, searchable: ControlMapPanel of that board) and Options
 *    (saved with this show / only on this computer), with the key picked and
 *    its job in one line under them (SurfaceKeyLine);
 *  - All Surfaces: GO, STOP and Hazards (this computer's keys for them),
 *    Control Map (every trigger, the emergency stop, the encoder bank) and
 *    Options (what else a control can drive, Companion, board logs);
 *  - a game controller: its jobs and test; the keyboard: its keys.
 * Connections keeps the devices and the universe each is patched to. Not
 * modal: the Run tab stays usable. One per window. The spotters are the
 * show's, in File ▸ Show Settings ▸ Hazards.
 */
class QLC_UI_EXPORT ControlSurfacesWindow final : public QDialog
{
    Q_OBJECT

public:
    /** Where to open it: a board, or a tab of All Surfaces (HazardsTab: the
     *  hazard keys of GO, STOP and Hazards; JobsTab and OptionsTab: Options). */
    enum Tab { BoardsTab, ControlMapTab, JobsTab, OptionsTab, DeskRolesTab, HazardsTab };

    explicit ControlSurfacesWindow(Doc *doc, QWidget *parent = nullptr);

    ControlSurfaceBoards *boards() const { return m_boards; }
    /** The panel that owns All Surfaces ▸ Options and the drawings. */
    ControlSurfacesPanel *panel() const { return m_panel; }
    /** The Control Map: the one table of what each control fires, with the
     *  emergency stop and the encoder bank (it is not in Connections). */
    ControlMapPanel *controlMap() const { return m_map; }
    DeskSetupPanel *rolesPanel() const { return m_roles; }
    DeskSetupPanel *hazardsPanel() const { return m_hazards; }
    /** All Surfaces' tabs. */
    QTabWidget *tabs() const { return m_tabs; }
    /** A board's tabs: Keys, Key List, Options. */
    QTabWidget *boardTabs() const { return m_boardTabs; }
    /** The Key List tab's list, of the board picked. */
    ControlMapPanel *keyList() const { return m_keyList; }
    /** The Computer Keyboard's list. */
    ControlMapPanel *keyboardList() const { return m_keyboard; }
    /** The key picked and its job, under a board's tabs. */
    SurfaceKeyLine *keyLine() const { return m_keyLine; }
    void showTab(Tab tab);
    /** What is shown: BoardsTab, ControlMapTab, OptionsTab or DeskRolesTab. */
    Tab currentTab() const;
    /** The search over the list and the surface picked: a job on any board,
     *  plugged in or not, in any of its modes and pages ("Blind", "Hazard
     *  hold"), by what it moves too ("curtain", "3.45"). A match picks its
     *  board and rings its key on the drawing (one with no drawing: its row in
     *  the list that has it), and foundLine() says what else the job takes (a
     *  mode's key, Shift). It only looks. */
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
    /** As open(), with the board of @p universe picked. */
    static ControlSurfacesWindow *openBoard(Doc *doc, QWidget *parent, quint32 universe);
    /** As openBoard(), with the board this computer's desk knows as
     *  @p identity, here or not (its console keys are on its page). False:
     *  no such board is listed (the window opens all the same). */
    static bool openBoardOf(Doc *doc, QWidget *parent, const QString &identity);
    /** As open(), with the game controller @p device of @p plugin (the
     *  first connected when empty) picked and its test
     *  started. The window either way; its test is controllerTest(), null
     *  when no such controller is connected. */
    static ControlSurfacesWindow *openController(Doc *doc, QWidget *parent,
                                                 const QString &plugin = QString(),
                                                 const QString &device = QString());
    /** The game controller test that is on, or null. */
    ControllerTestPanel *controllerTest() const;

protected:
    /** Shown again after a close (open() replaces a closed window, but any
     *  other path may show it): its rows read the show again. */
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    /** Return in a search box presses no button (Add… is the first one). */
    void keyPressEvent(QKeyEvent *event) override;

private:
    /** The board picked: its drawing, its list, its key line. */
    void showPicked(quint32 universe, bool plugged);
    /** No button is drawn as the one Return presses: it presses none here. */
    void noDefaultButton();
    /** The search box and what it found, in one row. */
    QLayout *searchRow();
    void goToControl(const ControlSearch::BoardMatch &match);

    Doc *m_doc;
    JumpSearch *m_search;
    QLabel *m_found;
    QList<ControlSearch::BoardMatch> m_matches;
    QTabWidget *m_tabs;
    QTabWidget *m_boardTabs;
    ControlMapPanel *m_keyList;
    ControlMapPanel *m_keyboard;
    SurfaceKeyLine *m_keyLine;
    QLabel *m_unmapped;
    quint32 m_universe = 0xFFFFFFFF;
    ControlSurfaceBoards *m_boards;
    ControlSurfacesPanel *m_panel;
    ControlMapPanel *m_map;
    DeskSetupPanel *m_roles;
    DeskSetupPanel *m_hazards;
};

/** @} */

#endif
