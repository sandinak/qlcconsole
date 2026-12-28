/*
  Q Light Controller Plus - qlcconsole
  systemtuningpage.h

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

#ifndef SYSTEMTUNINGPAGE_H
#define SYSTEMTUNINGPAGE_H

#include <functional>

#include "settingspage.h"
#include "systemtuning.h"
#include "qlcui_export.h"

class QCheckBox;
class QComboBox;
class QTreeWidget;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QShowEvent;

/** @addtogroup ui UI
 * @{
 */

/**
 * Settings ▸ Performance: the "during Operate" settings, this computer's
 * check (SystemTuning::check()) -- each item's status, with why it matters
 * and the fix on its mouse-over, and under the list for the selected one,
 * with the command to copy -- and the engine's timing (the Advanced level,
 * board Q343).
 */
class QLC_UI_EXPORT SystemTuningPage final : public SettingsPage
{
    Q_OBJECT

public:
    /** When the first look at the computer runs: as the page is made, or as
     *  it is first shown (it starts system tools, so Settings opened on
     *  another page doesn't wait for it) */
    enum FirstLook { LookNow, LookWhenShown };
    explicit SystemTuningPage(Doc *doc, QWidget *parent = nullptr, FirstLook look = LookNow);

    /** Tests: what the check looks at */
    void setProbe(const std::function<SystemTuning::Probe()> &probeFn);

    /** Run the check again (the "Check Again" button) */
    void checkAgain();

    /** Copy the selected item's command to the clipboard */
    void copyCommand();

    QTreeWidget *itemsTree() const { return m_tree; }
    QCheckBox *fullSpeedCheck() const { return m_fullSpeed; }
    QCheckBox *displayCheck() const { return m_display; }
    QCheckBox *warnCheck() const { return m_warn; }
    QPlainTextEdit *commandEdit() const { return m_command; }
    QPushButton *copyButton() const { return m_copy; }
    QLabel *fullCheckLabel() const { return m_fullCheck; }
    /** Universe threads: Standard / Responsive / Real-time, each item's
     *  data a Universe::ThreadPriority; its row is away where there is no
     *  choice */
    QComboBox *universeThreadsCombo() const { return m_universeThreads; }
    QComboBox *frameRateCombo() const { return m_frameRate; }
    QComboBox *timerPriorityCombo() const { return m_timerPriority; }

protected:
    void showEvent(QShowEvent *e) override;

private:
    void addOutputSection();
    void addCheckSection();
    void addEngineSection();
    void showSelected();
    /** The list again from what was last found, without looking again */
    void showFound();
    /** Full speed and the display are greyed where the system has nothing
     *  for the app to hold */
    void showWhatCanBeHeld(bool canHold);

private:
    Doc *m_doc;
    std::function<SystemTuning::Probe()> m_probe;
    SystemTuning::Probe m_found;
    QList<SystemTuning::Item> m_items;
    bool m_looked = false;

    QCheckBox *m_fullSpeed;
    QCheckBox *m_display;
    QCheckBox *m_warn;
    QComboBox *m_frameRate = nullptr;
    QComboBox *m_timerPriority = nullptr;
    QComboBox *m_universeThreads = nullptr;
    QLabel *m_universeThreadsNote = nullptr;    ///< Standard for this show, and why
    QTreeWidget *m_tree = nullptr;
    QLabel *m_what = nullptr;
    QLabel *m_howTo = nullptr;
    QPlainTextEdit *m_command = nullptr;
    QPushButton *m_copy = nullptr;
    QLabel *m_fullCheck = nullptr;
};

/** @} */

#endif
