/*
  Q Light Controller Plus
  appsettings.h

  Copyright (c) Massimo Callegari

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

#ifndef APPSETTINGS_H
#define APPSETTINGS_H

#include <QDialog>
#include <QMap>

class QCheckBox;
class QComboBox;
class QDateEdit;
class QDoubleSpinBox;
class QSpinBox;
class QLineEdit;
class QLabel;
class QPushButton;
class QDialogButtonBox;
class QTabWidget;
class App;

/** @addtogroup ui UI
 * @{
 */

class AppSettings : public QDialog
{
    Q_OBJECT

public:
    AppSettings(App *app, QWidget *parent = nullptr);
    ~AppSettings();

    /** Put the cursor in the show's rig networks (the footer chip's click) */
    void focusRigNetworks();

    /** Open on the Advanced tab */
    void showAdvanced();

    /** Open on the Performance tab (SystemTuningPage) */
    void showPerformance();

protected slots:
    void accept() override;

private slots:
    /** Check the rig networks as typed; OK only while they parse */
    void validateRigNetworks();
    /** "Transmit anyway, this session" -- confirmed, never saved -- or,
     *  while that is in force, turn the check back on */
    void slotTransmitAnyway();
    /** Settings ▸ General ▸ QLC+ 4: bring QLC+ 4's settings over (asks) */
    void slotBringOverQlcPlus();

private:
    App *m_app;
    QTabWidget *m_tabs = nullptr;
    QWidget *m_advancedPage = nullptr;
    /** Settings ▸ Performance (a SystemTuningPage) */
    QWidget *m_performancePage = nullptr;
    /** Settings ▸ AI Assist (an AiSettingsPage; null without QLC_AI_ASSIST) */
    QWidget *m_aiPage = nullptr;
    // Advanced: the show's auto-open shutters (ShutterAutoOpen)
    QCheckBox *m_autoOpenCheck = nullptr;
    class QComboBox *m_onAtOpenCombo = nullptr;
    // Advanced: Scripts -- "Allow scripts to run programs" (Script)
    QCheckBox *m_allowProgramsCheck = nullptr;

    // Autosave widgets
    QCheckBox *m_newShowsClassicCheck = nullptr;
    QCheckBox *m_reopenLastCheck = nullptr;
    QCheckBox *m_tipsCheck = nullptr;
    QCheckBox *m_autosaveEnabledCheck;
    QSpinBox  *m_autosaveIntervalSpin;

    // Appearance: theme, toolbar style (tab label mode), footer chips and
    // the speed masters' beat -- this computer's (was the View menu)
    QComboBox *m_themeCombo = nullptr;
    QComboBox *m_tabLabelModeCombo = nullptr;
    QMap<int, QCheckBox *> m_footerChecks;      ///< App::FooterChip -> its box
    QComboBox *m_beatStyleCombo = nullptr;
    QComboBox *m_beatWhenCombo = nullptr;
    QCheckBox *m_scrollBarsCheck = nullptr;
    QCheckBox *m_menuSectionsCheck = nullptr;
    QCheckBox *m_shiftClickCheck = nullptr;
    QCheckBox *m_clickSoundCheck = nullptr;
    QSpinBox *m_clickVolumeSpin = nullptr;
    // Show controls: top bar or status bar (App::ShowControlsPlacement)
    QComboBox *m_showControlsCombo;
    /** The double-GO guard's window, seconds (0: off); App::setGoGuardMs() */
    QDoubleSpinBox *m_goGuardSpin = nullptr;
    QComboBox *m_blackoutGuardCombo = nullptr;
    QComboBox *m_scriptEditorCombo;
    /** Settings ▸ Advanced ▸ Engine (Advanced level, board Q343) */
    QComboBox *m_frameRateCombo = nullptr;
    QComboBox *m_timerPriorityCombo = nullptr;

    // Show Tree: Record as new cue, when the choices differ
    QComboBox *m_recordDesignCombo;
    QComboBox *m_recordPerformCombo;
    QComboBox *m_duplicateCombo;
    QComboBox *m_previewWhereCombo;
    // Auto move-in-black: the show's (ProgrammerController), saved with it
    // Measurement units (MeasurementUnits::preferredLength)
    QComboBox *m_unitsCombo;

    // Network: the show's rig networks and the transmit gate
    QLineEdit *m_rigNetworksEdit;
    QLabel *m_rigNetworksError;
    QCheckBox *m_rigOnlyCheck;
    QCheckBox *m_wledMaxBriCheck;
    QPushButton *m_transmitAnywayButton;

    // Software Update (UpdateChecker): this machine's, not the show's
    QCheckBox *m_updateCheck = nullptr;
    QComboBox *m_updateChannel = nullptr;
    QCheckBox *m_updateAuto = nullptr;
    // The show hold: no update looked for, downloaded or installed between two dates
    QCheckBox *m_updateHold = nullptr;
    QDateEdit *m_updateHoldFrom = nullptr;
    QDateEdit *m_updateHoldUntil = nullptr;
    QDialogButtonBox *m_buttonBox;
    void updateTransmitAnywayButton();

    // General: QLC+ 4's settings (LegacySettings), shown when it has any
    QLabel *m_qlcPlusLabel = nullptr;
    QPushButton *m_qlcPlusButton = nullptr;
    void updateQlcPlusGroup();
};

/** @} */

#endif // APPSETTINGS_H

