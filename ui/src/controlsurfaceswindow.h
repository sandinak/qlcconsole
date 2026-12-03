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

#include "qlcui_export.h"

class ControlSurfaceBoards;
class DeskSetupPanel;
class QTabWidget;
class Doc;

/** @addtogroup ui_io
 * @{
 */

/**
 * File ▸ Control Surfaces… (board Q417 A): the one window where this
 * computer's control surfaces are set up, like Logic Pro's Control Surfaces
 * ▸ Setup. Three tabs: Boards (every board this computer has found,
 * connected or not: its layout, Set Up, Remove, Never for This Board and
 * its status), Desk Roles (GO, Back, STOP, Grand Master) and Hazards (this
 * computer's Hazard hold, arm and kill keys). It replaces Desk Set-Up: the
 * two desk tabs are DeskSetupPanel's own pages. Connections ▸ Devices keeps
 * the mappings (what each control does). Not modal: the Run tab stays
 * usable. One per window. The spotters are the show's, in File ▸ Show
 * Settings ▸ Hazards.
 */
class QLC_UI_EXPORT ControlSurfacesWindow final : public QDialog
{
    Q_OBJECT

public:
    enum Tab { BoardsTab, DeskRolesTab, HazardsTab };

    explicit ControlSurfacesWindow(Doc *doc, QWidget *parent = nullptr);

    ControlSurfaceBoards *boards() const { return m_boards; }
    DeskSetupPanel *rolesPanel() const { return m_roles; }
    DeskSetupPanel *hazardsPanel() const { return m_hazards; }
    QTabWidget *tabs() const { return m_tabs; }
    void showTab(Tab tab);

    /** Show the window (one per show; raised when it is open already),
     *  on @p tab when given (else the tab it was left on). Returns it. */
    static ControlSurfacesWindow *open(Doc *doc, QWidget *parent, int tab = -1);

private:
    QTabWidget *m_tabs;
    ControlSurfaceBoards *m_boards;
    DeskSetupPanel *m_roles;
    DeskSetupPanel *m_hazards;
};

/** @} */

#endif
