/*
  Q Light Controller Plus - qlcconsole
  desksetupwindow.h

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

#ifndef DESKSETUPWINDOW_H
#define DESKSETUPWINDOW_H

#include <QDialog>

#include "qlcui_export.h"

class DeskSetupPanel;
class Doc;

/** @addtogroup ui_io
 * @{
 */

/**
 * Desk Set-Up…: this computer's desk -- GO, Back, STOP, Grand Master and
 * the spotter's Hazard hold / arm / kill -- in a window of its own (not
 * modal: the Run tab stays usable). It is the same DeskSetupPanel that
 * Connections ▸ Control surfaces shows as its Desk Roles and Hazards tabs.
 * Opened from the Run tab's Hazards box, from Connections ▸ Control
 * surfaces, and by whatever else wants it (the footer's surfaces chip).
 */
class QLC_UI_EXPORT DeskSetupWindow final : public QDialog
{
    Q_OBJECT

public:
    explicit DeskSetupWindow(Doc *doc, QWidget *parent = nullptr);

    DeskSetupPanel *panel() const { return m_panel; }

    /** Show the window (one per show; raised when it is open already),
     *  on the Hazards tab when @p hazards. Returns it. */
    static DeskSetupWindow *open(Doc *doc, QWidget *parent, bool hazards = false);

private:
    DeskSetupPanel *m_panel;
};

/** @} */

#endif
