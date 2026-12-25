/*
  Q Light Controller Plus
  appsettings.cpp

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

#include <QScrollArea>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QSettings>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QPushButton>
#include <QDialogButtonBox>
#include <QMessageBox>
#include <QLineEdit>

#include <QFormLayout>
#include <QClipboard>
#include <QGuiApplication>
#include <QTimer>
#include <QTabWidget>

#include "menusections.h"
#include "statecolours.h"
#include "showfeatures.h"
#include "appsettings.h"
#include "wledconfigcheck.h"
#include "showtreeview.h"
#include "measurementunits.h"
#include "monitor.h"
#include "inputoutputmap.h"
#include "blackoutkeyguard.h"
#include "rignetwork.h"
#include "updatechecker.h"
#include "shutterautoopen.h"
#include "outputrulekeeper.h"
#include "script.h"
#include "programmercontroller.h"
#include "showcontrol.h"
#include "doc.h"
#include "app.h"
#include "speedmastersfooter.h"
#include "legacysettings.h"
#include "systemtuningpage.h"
#include "systemtuning.h"
#include "mastertimer.h"
#include "apputil.h"
#include "transportclick.h"
#include "showlevel.h"
#include "tips.h"
#include "tipsdialog.h"
#ifdef QLC_AI_ASSIST
#include "aisettingspage.h"
#endif

AppSettings::AppSettings(App *app, QWidget *parent)
    : QDialog(parent)
    , m_app(app)
{
    Q_ASSERT(app != nullptr);

    setWindowTitle(tr("Application Settings"));
    setProperty("helpTopic", QStringLiteral("other-improvements.md#appearance-settings"));
    setMinimumWidth(400);

    // Three tabs: General, what everyone sets; Appearance, how the window
    // looks (it was the View menu's); and Advanced -- settings for the
    // experienced, and the show's output behaviour (auto-open shutters).
    QVBoxLayout *dialogLayout = new QVBoxLayout(this);
    m_tabs = new QTabWidget(this);
    m_tabs->setObjectName(QStringLiteral("settingsTabs"));
    /* The tabs scroll up and down, OK and Cancel stay under them: General
       was taller than a laptop's screen (UX-34). */
    dialogLayout->addWidget(AppUtil::verticalScroller(m_tabs, this), 1);
    QWidget *generalPage = new QWidget(m_tabs);
    generalPage->setObjectName(QStringLiteral("settingsGeneral"));
    QVBoxLayout *mainLayout = new QVBoxLayout(generalPage);
    m_tabs->addTab(generalPage, tr("General"));
    QWidget *appearancePage = new QWidget(m_tabs);
    appearancePage->setObjectName(QStringLiteral("settingsAppearance"));
    appearancePage->setProperty("helpTopic", QStringLiteral("other-improvements.md#appearance-settings"));
    QVBoxLayout *lookLayout = new QVBoxLayout(appearancePage);
    m_tabs->addTab(appearancePage, tr("Appearance"));
    QWidget *advancedPage = new QWidget(m_tabs);
    m_advancedPage = advancedPage;
    advancedPage->setObjectName(QStringLiteral("settingsAdvanced"));
    advancedPage->setProperty("helpTopic", QStringLiteral("other-improvements.md#advanced-settings"));
    QVBoxLayout *advLayout = new QVBoxLayout(advancedPage);
    m_tabs->addTab(advancedPage, tr("Advanced"));
    // Performance: this computer's check for a steady DMX timer
    // (SystemTuning, docs/features/system-tuning.md)
    m_performancePage = new SystemTuningPage(app->doc(), m_tabs);
    m_tabs->addTab(m_performancePage, tr("Performance"));
#ifdef QLC_AI_ASSIST
    // AI Assist (docs/design/AI_ASSIST.md section 5): this computer's.
    m_aiPage = new AiSettingsPage(m_tabs);
    m_tabs->addTab(m_aiPage, tr("AI Assist"));
#endif

    // --- Appearance: this computer's, not the show's. Same settings the
    // View menu used to set (workspace/theme, workspace/tabLabelMode,
    // workspace/showFooter*, the speed masters' beat). Applied on OK.
    {
        QGroupBox *winGroup = new QGroupBox(tr("Window"), appearancePage);
        QFormLayout *winForm = new QFormLayout(winGroup);
        m_themeCombo = new QComboBox(winGroup);
        m_themeCombo->setObjectName(QStringLiteral("settingsTheme"));
        for (const auto &t : App::themeChoices())
            m_themeCombo->addItem(t.second, t.first);
        m_themeCombo->setCurrentIndex(qMax(0, m_themeCombo->findData(m_app->theme())));
        m_themeCombo->setToolTip(tr("The colours of the whole window. Red Shift and the dark "
                                    "themes are kinder near a stage or an audience."));
        winForm->addRow(tr("Theme:"), m_themeCombo);
        m_tabLabelModeCombo = new QComboBox(winGroup);
        m_tabLabelModeCombo->setObjectName(QStringLiteral("settingsToolbarStyle"));
        m_tabLabelModeCombo->addItem(tr("Automatic"),      App::TabAuto);
        m_tabLabelModeCombo->addItem(tr("Icons and text"), App::TabIconAndText);
        m_tabLabelModeCombo->addItem(tr("Icons only"),     App::TabIconOnly);
        m_tabLabelModeCombo->addItem(tr("Text only"),      App::TabTextOnly);
        m_tabLabelModeCombo->setCurrentIndex(m_tabLabelModeCombo->findData(m_app->tabLabelMode()));
        m_tabLabelModeCombo->setToolTip(tr("The tabs, the top bar and every tab's own tools: "
                                           "automatic (the tabs use full names, then short "
                                           "names, then icons, whichever fits the window), "
                                           "icons and text, icons only (tooltips name them) "
                                           "or text only."));
        winForm->addRow(tr("Toolbar style:"), m_tabLabelModeCombo);
        m_scrollBarsCheck = new QCheckBox(tr("Always show scroll bars"), winGroup);
        m_scrollBarsCheck->setObjectName(QStringLiteral("settingsAlwaysShowScrollBars"));
        m_scrollBarsCheck->setChecked(m_app->alwaysShowScrollBars());
        m_scrollBarsCheck->setToolTip(tr("Draw every scroll bar all the time, not only while "
                                         "scrolling (macOS hides them when the system's "
                                         "\"Show scroll bars\" is automatic or when "
                                         "scrolling). A long row of faders also scrolls "
                                         "sideways with Shift + the wheel, or a drag on the "
                                         "space between them."));
        winForm->addRow(QString(), m_scrollBarsCheck);
        m_menuSectionsCheck = new QCheckBox(tr("Colour menu sections"), winGroup);
        m_menuSectionsCheck->setObjectName(QStringLiteral("settingsColourMenuSections"));
        m_menuSectionsCheck->setChecked(MenuSections::coloured());
        m_menuSectionsCheck->setToolTip(tr("Right-click menus: this tab's own items on grey, what acts on the "
                                           "selection the same way everywhere on a dim shade of the selection's "
                                           "colour, and what takes something away on red. Off: plain menus, with "
                                           "only what takes something away in red."));
        winForm->addRow(QString(), m_menuSectionsCheck);
        // Moved here from the Window menu: a preference, not a window.
        m_shiftClickCheck = new QCheckBox(tr("Shift-click a tab to open it in a window"), winGroup);
        m_shiftClickCheck->setObjectName(QStringLiteral("settingsShiftClickBreaksOut"));
        m_shiftClickCheck->setChecked(m_app->shiftClickBreaksOut());
        m_shiftClickCheck->setToolTip(tr("A Shift-click on a tab opens that tab in a window of its "
                                         "own; Window \342\226\270 Put Back in Main Window "
                                         "brings it back."));
        winForm->addRow(QString(), m_shiftClickCheck);
        lookLayout->addWidget(winGroup);

        QGroupBox *footGroup = new QGroupBox(tr("Footer"), appearancePage);
        footGroup->setObjectName(QStringLiteral("settingsFooter"));
        QVBoxLayout *footLayout = new QVBoxLayout(footGroup);
        const struct { App::FooterChip chip; const char *name; const char *label; } chips[] = {
            { App::FooterLoad,         "settingsFooterLoad",         QT_TR_NOOP("Show the engine load") },
            { App::FooterPower,        "settingsFooterPower",        QT_TR_NOOP("Show the power estimate") },
            { App::FooterGrandMaster,  "settingsFooterGrandMaster",  QT_TR_NOOP("Show the grand master") },
            { App::FooterSpeedMasters, "settingsFooterSpeedMasters", QT_TR_NOOP("Show the speed masters") } };
        /* The same setting as the footer's right-click (Q293): it is named
           first, as the quicker way. */
        QLabel *footHint = new QLabel(tr("Right-click the footer to show or hide a chip; the same "
                                         "choice as here."), footGroup);
        footHint->setObjectName(QStringLiteral("settingsFooterHint"));
        footHint->setWordWrap(true);
        footHint->setStyleSheet(QStringLiteral("color: gray;"));
        footLayout->addWidget(footHint);
        for (const auto &c : chips)
        {
            QCheckBox *box = new QCheckBox(tr(c.label), footGroup);
            box->setObjectName(QString::fromLatin1(c.name));
            box->setChecked(m_app->footerChipShown(c.chip));
            const ShowFeatures::Feature f = ShowFeatures::Feature(App::footerChipFeature(c.chip));
            if (!ShowFeatures::isOn(f))
            {
                // Off for the show: its switch is the one that brings it back.
                box->setEnabled(false);
                box->setToolTip(tr("%1 is off for this show: View ▸ Workspace ▸ Tabs & Features…")
                                    .arg(ShowFeatures::label(f)));
            }
            footLayout->addWidget(box);
            m_footerChecks.insert(int(c.chip), box);
        }
        QFormLayout *beatForm = new QFormLayout();
        m_beatStyleCombo = new QComboBox(footGroup);
        m_beatStyleCombo->setObjectName(QStringLiteral("settingsFooterBeatStyle"));
        m_beatStyleCombo->addItem(tr("Blink"), int(SpeedMasterButton::Blink));
        m_beatStyleCombo->addItem(tr("Bar across each beat"), int(SpeedMasterButton::Bar));
        m_beatStyleCombo->addItem(tr("No beat"), int(SpeedMasterButton::NoBeat));
        m_beatStyleCombo->setCurrentIndex(qMax(0, m_beatStyleCombo->findData(int(SpeedMastersFooter::beatStyle()))));
        beatForm->addRow(tr("Speed master beat:"), m_beatStyleCombo);
        m_beatWhenCombo = new QComboBox(footGroup);
        m_beatWhenCombo->setObjectName(QStringLiteral("settingsFooterBeatWhen"));
        m_beatWhenCombo->addItem(tr("Always"), int(SpeedMastersFooter::Always));
        m_beatWhenCombo->addItem(tr("Only while something on it plays"), int(SpeedMastersFooter::WhilePlaying));
        m_beatWhenCombo->setCurrentIndex(qMax(0, m_beatWhenCombo->findData(int(SpeedMastersFooter::beatWhen()))));
        beatForm->addRow(tr("Show the beat:"), m_beatWhenCombo);
        footLayout->addLayout(beatForm);
        lookLayout->addWidget(footGroup);
        lookLayout->addStretch();
    }

    // --- Advanced: Output (this show) ---
    // The show's, saved with it: it changes what the rig does.
    QGroupBox *outGroup = new QGroupBox(tr("Output (saved with this show)"), advancedPage);
    outGroup->setObjectName(QStringLiteral("settingsOutput"));
    outGroup->setProperty("helpTopic", QStringLiteral("other-improvements.md#auto-open-shutters"));
    QVBoxLayout *outLayout = new QVBoxLayout(outGroup);
    m_autoOpenCheck = new QCheckBox(tr("Auto-open shutters when a light is given a level"), outGroup);
    m_autoOpenCheck->setObjectName(QStringLiteral("settingsAutoOpenShutters"));
    m_autoOpenCheck->setChecked(m_app->doc()->shutterAutoOpen()->isEnabled());
    m_autoOpenCheck->setToolTip(tr("A light given a level by a look, a cue or a slider, whose "
                                   "shutter nothing sets, has its shutter opened -- so a spot "
                                   "whose shutter rests closed lights from a dimmer look alone. "
                                   "A shutter look (Closed, Strobe...) always wins, and a light "
                                   "with no level is left alone. Saved with the show; a show "
                                   "saved by QLC+ opens with it off, sending what QLC+ sends."));
    outLayout->addWidget(m_autoOpenCheck);
    QLabel *outInfo = new QLabel(
        tr("Like a lighting console's auto-open. Off: a closed shutter stays closed until a "
           "look opens it (Shutter → Open), as in QLC+."), outGroup);
    outInfo->setWordWrap(true);
    outInfo->setStyleSheet("color: gray; font-size: 10px;");
    outLayout->addWidget(outInfo);
    // Output rules: when the "On when not in use" relays and lights come on.
    {
        QHBoxLayout *row = new QHBoxLayout();
        QLabel *lbl = new QLabel(tr("\"On when not in use\" fixtures come on:"), outGroup);
        m_onAtOpenCombo = new QComboBox(outGroup);
        m_onAtOpenCombo->setObjectName(QStringLiteral("settingsOnAtOpenWhen"));
        m_onAtOpenCombo->addItem(tr("When you switch to Operate"), int(OutputRuleKeeper::OnAtOperate));
        m_onAtOpenCombo->addItem(tr("When the show opens"), int(OutputRuleKeeper::OnAtShowOpen));
        m_onAtOpenCombo->setCurrentIndex(m_onAtOpenCombo->findData(
            int(m_app->doc()->outputRuleKeeper()->onAtOpenWhen())));
        m_onAtOpenCombo->setToolTip(tr("Power relays and house or work lights set to \"On when not "
                                       "in use\" (Output Rules…) go to full whenever nothing in the "
                                       "show sets them -- from the first switch to Operate (the "
                                       "safer choice), or as soon as the show is open. Saved with "
                                       "the show."));
        row->addWidget(lbl);
        row->addWidget(m_onAtOpenCombo, 1);
        outLayout->addLayout(row);
    }
    advLayout->addWidget(outGroup);

    // --- Advanced: Scripts (this computer) ---
    // A show is data: a Script's systemcommand runs a program here only
    // when the operator says so (RC8). Never for a show from web access.
    QGroupBox *scriptGroup = new QGroupBox(tr("Scripts (this computer)"), advancedPage);
    scriptGroup->setObjectName(QStringLiteral("settingsScripts"));
    scriptGroup->setProperty("helpTopic", QStringLiteral("troubleshooting.md#security"));
    QVBoxLayout *scriptLayout = new QVBoxLayout(scriptGroup);
    m_allowProgramsCheck = new QCheckBox(tr("Allow scripts to run programs"), scriptGroup);
    m_allowProgramsCheck->setObjectName(QStringLiteral("settingsAllowScriptPrograms"));
    m_allowProgramsCheck->setChecked(Script::programsAllowed());
    m_allowProgramsCheck->setToolTip(tr("A Script's systemcommand line starts a program on this "
                                        "computer. Off: the line is skipped and the footer says so. "
                                        "A show loaded over web access never runs programs, even "
                                        "with this on. A setting of this computer, not the show."));
    scriptLayout->addWidget(m_allowProgramsCheck);
    QLabel *scriptInfo = new QLabel(
        tr("Turn on only for shows you trust: a show's script can run any program you can."),
        scriptGroup);
    scriptInfo->setWordWrap(true);
    scriptInfo->setStyleSheet("color: gray; font-size: 10px;");
    scriptLayout->addWidget(scriptInfo);
    advLayout->addWidget(scriptGroup);

    // Autosave Group
    QGroupBox *autosaveGroup = new QGroupBox(tr("Autosave"), this);
    QVBoxLayout *autosaveLayout = new QVBoxLayout(autosaveGroup);

    // Enable checkbox
    m_autosaveEnabledCheck = new QCheckBox(tr("Enable autosave"), autosaveGroup);
    m_autosaveEnabledCheck->setChecked(m_app->isAutosaveEnabled());
    m_autosaveEnabledCheck->setToolTip(tr("Automatically save a backup of your workspace periodically"));
    autosaveLayout->addWidget(m_autosaveEnabledCheck);

    // Interval row
    QHBoxLayout *intervalLayout = new QHBoxLayout();
    QLabel *intervalLabel = new QLabel(tr("Autosave interval:"), autosaveGroup);
    intervalLayout->addWidget(intervalLabel);

    m_autosaveIntervalSpin = new QSpinBox(autosaveGroup);
    m_autosaveIntervalSpin->setMinimum(1);
    m_autosaveIntervalSpin->setMaximum(60);
    m_autosaveIntervalSpin->setValue(m_app->autosaveInterval());
    m_autosaveIntervalSpin->setSuffix(tr(" minutes"));
    m_autosaveIntervalSpin->setToolTip(tr("How often to save a backup (1-60 minutes)"));
    intervalLayout->addWidget(m_autosaveIntervalSpin);

    intervalLayout->addStretch();
    autosaveLayout->addLayout(intervalLayout);

    // Info label
    QLabel *infoLabel = new QLabel(
        tr("Autosave keeps a recovery copy: Show.qlcc.autosave (or Show.qxw.autosave)\n"
           "beside a saved show, untitled.qxw.autosave in the app's user folder for\n"
           "a show not saved yet. If the app closes unexpectedly, it is offered back\n"
           "when you open the show (or, for a show not saved yet, at the next start)."),
        autosaveGroup);
    infoLabel->setObjectName(QStringLiteral("autosaveInfo"));
    infoLabel->setStyleSheet("color: gray; font-size: 10px;");
    autosaveLayout->addWidget(infoLabel);

    mainLayout->addWidget(autosaveGroup);

    // The show's workspace view is View ▸ Workspace's alone (Q67), and the
    // toolbar style is on Appearance. Which one a NEW show starts in is
    // this computer's: QLC+ 4 users can start in Classic.
    {
        QGroupBox *viewGroup = new QGroupBox(tr("New Shows"), this);
        viewGroup->setProperty("helpTopic", QStringLiteral("getting-started.md#views"));
        QVBoxLayout *viewLayout = new QVBoxLayout(viewGroup);
        m_newShowsClassicCheck = new QCheckBox(tr("Start new shows in the Classic view"), viewGroup);
        m_newShowsClassicCheck->setObjectName(QStringLiteral("settingsNewShowsClassic"));
        m_newShowsClassicCheck->setChecked(App::newShowsClassic());
        m_newShowsClassicCheck->setToolTip(tr("File ▸ New (and the app with no show) opens in Classic "
                                              "QLC+: QLC+ 4's tabs and toolbar. A show you open keeps "
                                              "the view it was saved in."));
        viewLayout->addWidget(m_newShowsClassicCheck);
        mainLayout->addWidget(viewGroup);
    }

    // Tips (docs/design/TIPS.md): this computer's, the same switch as
    // View ▸ Tips. Show Tips Again and All Tips… act at once.
    {
        QGroupBox *tipsGroup = new QGroupBox(tr("Tips"), this);
        tipsGroup->setObjectName(QStringLiteral("settingsTipsGroup"));
        tipsGroup->setProperty("helpTopic", QStringLiteral("getting-started.md#tips"));
        QVBoxLayout *tipsLayout = new QVBoxLayout(tipsGroup);
        m_tipsCheck = new QCheckBox(tr("Show tips"), tipsGroup);
        m_tipsCheck->setObjectName(QStringLiteral("settingsShowTips"));
        m_tipsCheck->setChecked(Tips::enabled());
        m_tipsCheck->setToolTip(tr("A tip in the footer, once, when there is a faster way to do what you just "
                                   "did. Tips show in Design, never in Operate. The same switch as View ▸ Tips."));
        tipsLayout->addWidget(m_tipsCheck);
        QHBoxLayout *tipsRow = new QHBoxLayout();
        QPushButton *again = new QPushButton(tr("Show Tips Again"), tipsGroup);
        again->setObjectName(QStringLiteral("settingsShowTipsAgain"));
        again->setToolTip(tr("Every tip you've seen or turned off can show again, and the offers you "
                             "answered Never to ask again. Nothing saved in a show changes."));
        QLabel *againDone = new QLabel(tipsGroup);
        againDone->setObjectName(QStringLiteral("settingsShowTipsAgainDone"));
        connect(again, &QPushButton::clicked, this, [againDone]() {
            Tips::instance()->showAgain();
            againDone->setText(tr("Done: tips and offers will show again."));
        });
        QPushButton *all = new QPushButton(tr("All Tips…"), tipsGroup);
        all->setObjectName(QStringLiteral("settingsAllTips"));
        all->setToolTip(tr("Every tip, each with its own box and Show Me"));
        connect(all, &QPushButton::clicked, this, [this]() {
            TipsDialog dlg(this);
            dlg.exec();
        });
        tipsRow->addWidget(again);
        tipsRow->addWidget(all);
        tipsRow->addWidget(againDone, 1);
        tipsLayout->addLayout(tipsRow);
        mainLayout->addWidget(tipsGroup);
    }

    // At start: the last show, again (this computer's).
    {
        QGroupBox *startGroup = new QGroupBox(tr("At Start"), this);
        startGroup->setProperty("helpTopic", QStringLiteral("getting-started.md#starting-the-app"));
        QVBoxLayout *startLayout = new QVBoxLayout(startGroup);
        m_reopenLastCheck = new QCheckBox(tr("Open the Last Show at Start"), startGroup);
        m_reopenLastCheck->setObjectName(QStringLiteral("settingsReopenLastShow"));
        m_reopenLastCheck->setChecked(App::reopenLastShow());
        m_reopenLastCheck->setToolTip(tr("Start with the show you had open last (the top of "
                                         "File ▸ Open Recent) instead of an empty one. A show "
                                         "named on the command line (-o) is opened instead. "
                                         "Hold Shift while the app starts to skip it once, "
                                         "for example if that show will not load."));
        startLayout->addWidget(m_reopenLastCheck);
        mainLayout->addWidget(startGroup);
    }

    // QLC+ 4's settings on this computer (LegacySettings): the start-up
    // offer, again, for whoever said no or installed QLC+ later. Shown only
    // where QLC+ 4 has left settings.
    {
        std::unique_ptr<QSettings> qlcplus = LegacySettings::openQlcPlus();
        if (qlcplus->allKeys().isEmpty() == false)
        {
            QGroupBox *legacyGroup = new QGroupBox(tr("QLC+ 4"), this);
            legacyGroup->setObjectName(QStringLiteral("settingsQlcPlus4"));
            legacyGroup->setProperty("helpTopic", QStringLiteral("coming-from-qlc4.md#your-qlc-4-settings"));
            QHBoxLayout *legacyLayout = new QHBoxLayout(legacyGroup);
            m_qlcPlusLabel = new QLabel(legacyGroup);
            m_qlcPlusLabel->setWordWrap(true);
            legacyLayout->addWidget(m_qlcPlusLabel, 1);
            m_qlcPlusButton = new QPushButton(tr("Bring Over\342\200\246"), legacyGroup);
            m_qlcPlusButton->setObjectName(QStringLiteral("settingsBringOverQlcPlus"));
            m_qlcPlusButton->setToolTip(tr("Copy QLC+ 4's recent shows, I/O and plugin preferences and "
                                           "interface preferences into qlcconsole. QLC+ itself is not "
                                           "changed, and a setting qlcconsole already has is kept."));
            connect(m_qlcPlusButton, &QPushButton::clicked, this, &AppSettings::slotBringOverQlcPlus);
            legacyLayout->addWidget(m_qlcPlusButton);
            mainLayout->addWidget(legacyGroup);
            updateQlcPlusGroup();
        }
    }

    // --- Show controls: Stop all, Blackout, Blind, Design | Operate ---
    // One row at the top with the tab's own tools (the default), or in the
    // status bar, leaving the top to the tab. Applied on OK, no restart.
    QGroupBox *scGroupBox = new QGroupBox(tr("Show Controls"), this);
    scGroupBox->setProperty("helpTopic", QStringLiteral("getting-started.md#finding-your-way-around"));
    QVBoxLayout *scLayout = new QVBoxLayout(scGroupBox);
    QHBoxLayout *showCtlLayout = new QHBoxLayout();
    scLayout->addLayout(showCtlLayout);
    QLabel *showCtlLabel = new QLabel(tr("Stop all, Blackout, Blind and Design | Operate:"), scGroupBox);
    showCtlLabel->setWordWrap(true);
    showCtlLayout->addWidget(showCtlLabel);
    m_showControlsCombo = new QComboBox(scGroupBox);
    m_showControlsCombo->setObjectName(QStringLiteral("settingsShowControls"));
    m_showControlsCombo->addItem(tr("In the top bar, beside the tab's tools"), App::ShowControlsInTopBar);
    m_showControlsCombo->addItem(tr("In the status bar"), App::ShowControlsInStatusBar);
    m_showControlsCombo->setCurrentIndex(qMax(0, m_showControlsCombo->findData(m_app->showControlsPlacement())));
    m_showControlsCombo->setToolTip(tr("The top bar: one row above the tabs, the tab's own tools on the "
                                       "left and the show controls on the right. The status bar: the "
                                       "show controls at the right end of the bottom edge, beside "
                                       "Ready and the other show chips, and the top is the tab's alone. "
                                       "The shortcuts are the same either way."));
    showCtlLayout->addWidget(m_showControlsCombo);
    showCtlLayout->addStretch();
    /* The double-GO guard (board Q233; its rules at ShowControl::run()):
       two GOs on one cue list a moment apart -- the laptop and the pad, the
       phone, the same key twice -- and only the first plays. This
       computer's, applied on OK. */
    {
        QHBoxLayout *guardRow = new QHBoxLayout();
        QLabel *guardLabel = new QLabel(tr("Double-GO guard:"), scGroupBox);
        guardRow->addWidget(guardLabel);
        m_goGuardSpin = new QDoubleSpinBox(scGroupBox);
        m_goGuardSpin->setObjectName(QStringLiteral("settingsGoGuard"));
        m_goGuardSpin->setProperty("helpTopic", QStringLiteral("show-control.md#two-gos-at-once"));
        m_goGuardSpin->setRange(0.0, ShowControl::maxGoGuardMs() / 1000.0);
        m_goGuardSpin->setDecimals(1);
        m_goGuardSpin->setSingleStep(0.1);
        m_goGuardSpin->setSuffix(tr(" s"));
        m_goGuardSpin->setSpecialValueText(tr("Off"));
        m_goGuardSpin->setValue(App::goGuardMs() / 1000.0);
        m_goGuardSpin->setToolTip(tr("A second GO, Back, Sub GO, Sub Back or Stop on the same cue list within "
                                     "this long of one that played is held, from any source: the laptop, "
                                     "the pad, the phone, the VC, OSC. The Run tab, the footer, the phone and "
                                     "the pad say whose was taken. To catch up, keep pressing GO: the third "
                                     "press and each one after it go through. Emergency stop and Blackout are never "
                                     "held. Off turns it off."));
        guardLabel->setToolTip(m_goGuardSpin->toolTip());
        guardLabel->setBuddy(m_goGuardSpin);
        guardRow->addWidget(m_goGuardSpin);
        guardRow->addStretch();
        scLayout->addLayout(guardRow);
    }
    /* The Blackout key guard (board Q369; BlackoutKeyGuard): every board
       key that turns Blackout on or off, held for a second where it says.
       This computer's, applied on OK. The emergency stop is not Blackout:
       it is never held. */
    {
        QHBoxLayout *boRow = new QHBoxLayout();
        QLabel *boLabel = new QLabel(tr("Blackout key guard:"), scGroupBox);
        boRow->addWidget(boLabel);
        m_blackoutGuardCombo = new QComboBox(scGroupBox);
        m_blackoutGuardCombo->setObjectName(QStringLiteral("settingsBlackoutKeyGuard"));
        m_blackoutGuardCombo->setProperty("helpTopic", QStringLiteral("control-surfaces.md#a-blackout-key"));
        for (BlackoutKeyGuard::Mode m : { BlackoutKeyGuard::GuardedInOperate, BlackoutKeyGuard::AlwaysGuarded,
                                          BlackoutKeyGuard::NeverGuarded })
            m_blackoutGuardCombo->addItem(BlackoutKeyGuard::modeName(m), int(m));
        m_blackoutGuardCombo->setCurrentIndex(qMax(0, m_blackoutGuardCombo->findData(App::blackoutKeyGuard())));
        m_blackoutGuardCombo->setToolTip(tr("A board key that turns Blackout on or off (a Blackout job, the "
                                            "PMJ's O, a Virtual Console Blackout button played from a "
                                            "board). Guarded, a press only arms it: hold the key for 1 s "
                                            "and the footer shows it arming; let go sooner and nothing "
                                            "changes. Guarded in Operate only (the default): held while "
                                            "the show runs, one press while you build in Design. The "
                                            "emergency stop and the Blackout button on the screen act at "
                                            "once, whatever this says."));
        boLabel->setToolTip(m_blackoutGuardCombo->toolTip());
        boLabel->setBuddy(m_blackoutGuardCombo);
        boRow->addWidget(m_blackoutGuardCombo);
        boRow->addStretch();
        scLayout->addLayout(boRow);
    }
    mainLayout->addWidget(scGroupBox);

    /* The Timeline's click (the transport's Click, a board's CLICK key): a
       short tone on each beat, higher on the downbeat, through the default
       audio output. A sound effect, not an audio engine: no routing, no
       device choice. This computer's, applied on OK. */
    {
        QGroupBox *clickGroup = new QGroupBox(tr("Timeline Click"), this);
        clickGroup->setObjectName(QStringLiteral("settingsTimelineClick"));
        clickGroup->setProperty("helpTopic", QStringLiteral("shows.md"));
        QHBoxLayout *clickRow = new QHBoxLayout(clickGroup);
        m_clickSoundCheck = new QCheckBox(tr("Sound"), clickGroup);
        m_clickSoundCheck->setObjectName(QStringLiteral("settingsClickSound"));
        m_clickSoundCheck->setChecked(TransportClick::soundOn());
        m_clickSoundCheck->setToolTip(tr("When Click is on (the transport's Click, or CLICK on a board), "
                                         "play a short tone on each beat, higher on the first of a bar. "
                                         "Off, Click only flashes the position display."));
        clickRow->addWidget(m_clickSoundCheck);
        QLabel *volLabel = new QLabel(tr("Volume:"), clickGroup);
        clickRow->addWidget(volLabel);
        m_clickVolumeSpin = new QSpinBox(clickGroup);
        m_clickVolumeSpin->setObjectName(QStringLiteral("settingsClickVolume"));
        m_clickVolumeSpin->setRange(0, 100);
        m_clickVolumeSpin->setSuffix(QStringLiteral(" %"));
        m_clickVolumeSpin->setValue(TransportClick::volume());
        m_clickVolumeSpin->setEnabled(m_clickSoundCheck->isChecked());
        volLabel->setBuddy(m_clickVolumeSpin);
        connect(m_clickSoundCheck, &QCheckBox::toggled, m_clickVolumeSpin, &QWidget::setEnabled);
        clickRow->addWidget(m_clickVolumeSpin);
        clickRow->addStretch();
        mainLayout->addWidget(clickGroup);
    }

    // --- Units ---
    // One choice for the person, whatever show is open: fixture dimensions
    // and weights (here and in the fixture definition editor) and the
    // Lighting Studio's grid (App::applyUnitPreference) show in it.
    QGroupBox *unitsGroup = new QGroupBox(tr("Units"), this);
    unitsGroup->setObjectName(QStringLiteral("settingsUnits"));
    unitsGroup->setProperty("helpTopic", QStringLiteral("lighting-studio.md"));
    QHBoxLayout *unitsLayout = new QHBoxLayout(unitsGroup);
    unitsLayout->addWidget(new QLabel(tr("Lengths and weights in:"), unitsGroup));
    m_unitsCombo = new QComboBox(unitsGroup);
    m_unitsCombo->setObjectName(QStringLiteral("settingsUnitsCombo"));
    for (MeasurementUnits::LengthUnit u : { MeasurementUnits::Millimetres,
                                            MeasurementUnits::Centimetres,
                                            MeasurementUnits::Metres,
                                            MeasurementUnits::Inches,
                                            MeasurementUnits::Feet })
        m_unitsCombo->addItem(MeasurementUnits::name(u), int(u));
    m_unitsCombo->setCurrentIndex(qMax(0, m_unitsCombo->findData(int(MeasurementUnits::preferredLength()))));
    // Its examples written by MeasurementUnits itself.
    m_unitsCombo->setToolTip(tr("How every length and weight is shown and typed: fixture sizes "
                                "here and in the fixture definition editor, the Lighting "
                                "Studio's fields and labels, reports and the focus remote "
                                "(any unit can still be typed: %1, %2, %3). %4 unless you "
                                "choose another. The grid's cells are %5 with imperial units, "
                                "%6 with metric ones. Files keep millimetres and kilograms either way.")
                             .arg(MeasurementUnits::formatLength(190.5, MeasurementUnits::Inches),
                                  MeasurementUnits::formatLength(190.0, MeasurementUnits::Centimetres),
                                  MeasurementUnits::formatWeight(12.0, MeasurementUnits::Pounds),
                                  MeasurementUnits::name(MeasurementUnits::Feet),
                                  MeasurementUnits::formatLength(304.8, MeasurementUnits::Feet),
                                  MeasurementUnits::formatLength(1000.0, MeasurementUnits::Metres)));
    unitsLayout->addWidget(m_unitsCombo);
    unitsLayout->addStretch();
    mainLayout->addWidget(unitsGroup);

    // --- Effects ---
    QGroupBox *fxGroup = new QGroupBox(tr("Effects"), advancedPage);
    fxGroup->setObjectName(QStringLiteral("settingsEffects"));
    QHBoxLayout *fxLayout = new QHBoxLayout(fxGroup);
    fxLayout->addWidget(new QLabel(tr("Effect script editor:"), fxGroup));
    m_scriptEditorCombo = new QComboBox(fxGroup);
    m_scriptEditorCombo->addItem(tr("In-app editor"), QStringLiteral("internal"));
    m_scriptEditorCombo->addItem(tr("External editor (system default)"), QStringLiteral("external"));
    m_scriptEditorCombo->setToolTip(
        tr("Where \"New/Edit effect script…\" opens a .js — the built-in editor or "
           "your operating system's default editor for .js files."));
    {
        QSettings s;
        const QString cur = s.value(QStringLiteral("effectscript/editor"),
                                    QStringLiteral("internal")).toString();
        int idx = m_scriptEditorCombo->findData(cur);
        m_scriptEditorCombo->setCurrentIndex(idx < 0 ? 0 : idx);
    }
    fxLayout->addWidget(m_scriptEditorCombo);
    fxLayout->addStretch();
    advLayout->addWidget(fxGroup);

    // --- Advanced: Engine (this computer; the Advanced level, Q343) ---
    // The engine's timing: what the frame rate and the timer thread are
    // here, and the diagnostics to paste in a report. Both settings apply
    // from the app's next start: the engine's frame never changes mid-run.
    {
        QGroupBox *engineGroup = new QGroupBox(tr("Engine (this computer)"), advancedPage);
        engineGroup->setObjectName(QStringLiteral("settingsEngine"));
        engineGroup->setProperty("helpTopic", QStringLiteral("system-tuning.md#the-engine-settings--advanced-advanced-level"));
        QFormLayout *form = new QFormLayout(engineGroup);
        m_frameRateCombo = new QComboBox(engineGroup);
        m_frameRateCombo->setObjectName(QStringLiteral("settingsFrameRate"));
        const uint saved = MasterTimer::savedFrameRate();
        for (uint hz : MasterTimer::offeredFrameRates())
            m_frameRateCombo->addItem(hz == 50 ? tr("%1 frames a second (standard)").arg(hz)
                                               : tr("%1 frames a second").arg(hz), hz);
        if (m_frameRateCombo->findData(saved) < 0)      // set by hand, or the stress tool
            m_frameRateCombo->addItem(tr("%1 frames a second").arg(saved), saved);
        m_frameRateCombo->setCurrentIndex(m_frameRateCombo->findData(saved));
        m_frameRateCombo->setToolTip(tr("How often the engine works out and sends every universe. More "
                                        "frames make fast effects and fades smoother and cost more of "
                                        "the computer in proportion (100 is twice 50's work); fewer "
                                        "suit a slow computer or slow DMX interfaces. From the next start."));
        form->addRow(tr("Frame rate"), m_frameRateCombo);
        m_timerPriorityCombo = new QComboBox(engineGroup);
        m_timerPriorityCombo->setObjectName(QStringLiteral("settingsTimerPriority"));
        m_timerPriorityCombo->addItem(tr("Real-time (recommended)"), true);
        m_timerPriorityCombo->addItem(tr("Normal"), false);
        m_timerPriorityCombo->setCurrentIndex(MasterTimer::realtimeWanted() ? 0 : 1);
        m_timerPriorityCombo->setToolTip(tr("Real-time: the thread that sends every frame runs ahead of "
                                            "everything else, so frames leave on time on a busy computer. "
                                            "Normal: it waits its turn like any program (for a computer "
                                            "shared with audio software that needs it more). From the next start."));
        form->addRow(tr("Output thread priority"), m_timerPriorityCombo);
        QPushButton *diag = new QPushButton(tr("Copy Engine Diagnostics"), engineGroup);
        diag->setObjectName(QStringLiteral("settingsCopyDiagnostics"));
        diag->setToolTip(tr("Copies the engine's frame rate, its timer's scheduling, a frame's cost, late "
                            "and dropped frames and each universe's outputs, to paste in a report."));
        connect(diag, &QPushButton::clicked, this, [this, diag]() {
            QGuiApplication::clipboard()->setText(SystemTuning::engineDiagnostics(m_app->doc()));
            diag->setText(tr("Copied"));
            QTimer::singleShot(1500, diag, [diag]() { diag->setText(tr("Copy Engine Diagnostics")); });
        });
        form->addRow(QString(), diag);
        QLabel *engineInfo = new QLabel(tr("The frame rate and priority apply the next time the app starts."),
                                        engineGroup);
        engineInfo->setWordWrap(true);
        engineInfo->setStyleSheet(StateColours::textStyle(StateColours::Muted) + QStringLiteral(" font-size: 10px;"));
        form->addRow(engineInfo);
        advLayout->addWidget(engineGroup);
    }

    // --- Show Tree ---
    // Record as new cue: what to record when the selected cue, the list's
    // running cue and everything lit differ. Ask, or one of them -- per mode.
    QGroupBox *stGroup = new QGroupBox(tr("Show Tree"), this);
    stGroup->setObjectName(QStringLiteral("settingsShowTree"));
    stGroup->setProperty("helpTopic", QStringLiteral("show-tree.md"));
    QFormLayout *stLayout = new QFormLayout(stGroup);
    auto recordCombo = [stGroup](bool perform) {
        QComboBox *c = new QComboBox(stGroup);
        c->setObjectName(perform ? QStringLiteral("settingsRecordPerform") : QStringLiteral("settingsRecordDesign"));
        c->addItem(tr("Ask"), QStringLiteral("ask"));
        c->addItem(tr("The selected cue"), QStringLiteral("selected"));
        c->addItem(tr("The running cue"), QStringLiteral("running"));
        c->addItem(tr("Everything lit"), QStringLiteral("lit"));
        c->setToolTip(tr("Record as new cue, when what is on stage differs: ask, or record this. "
                         "When it names something not on stage (nothing running), it asks."));
        const int idx = c->findData(ShowTreeView::recordSetting(perform));
        c->setCurrentIndex(idx < 0 ? 0 : idx);
        return c;
    };
    m_recordDesignCombo = recordCombo(false);
    m_recordPerformCombo = recordCombo(true);
    stLayout->addRow(tr("Record in Design:"), m_recordDesignCombo);
    stLayout->addRow(tr("Record in Operate:"), m_recordPerformCombo);
    // Duplicate on a cue in a tracking list: ask, + Cue (it tracks) or a copy.
    m_duplicateCombo = new QComboBox(stGroup);
    m_duplicateCombo->setObjectName(QStringLiteral("settingsDuplicateInTracking"));
    m_duplicateCombo->addItem(tr("Ask"), QStringLiteral("ask"));
    m_duplicateCombo->addItem(tr("+ Cue (tracks)"), QStringLiteral("cue"));
    m_duplicateCombo->addItem(tr("Duplicate"), QStringLiteral("copy"));
    m_duplicateCombo->setToolTip(tr("Duplicate (⌘D) on a cue of a tracking list: a new cue after it already plays "
                                    "the same and follows later changes to it; a copy sets every value again."));
    {
        const int idx = m_duplicateCombo->findData(ShowTreeView::duplicateSetting());
        m_duplicateCombo->setCurrentIndex(idx < 0 ? 0 : idx);
    }
    stLayout->addRow(tr("Duplicate in a tracking list:"), m_duplicateCombo);
    // Where a cue picked in Design plays: the bar's On stage | Screens only.
    m_previewWhereCombo = new QComboBox(stGroup);
    m_previewWhereCombo->setObjectName(QStringLiteral("settingsPreviewWhere"));
    m_previewWhereCombo->addItem(tr("On stage"), QStringLiteral("stage"));
    m_previewWhereCombo->addItem(tr("Screens only while a list runs"), QStringLiteral("auto"));
    m_previewWhereCombo->addItem(tr("Screens only"), QStringLiteral("screens"));
    m_previewWhereCombo->setToolTip(tr("Where a cue you pick in Design plays. On stage: on the rig. Screens only: "
                                       "in the rig views, the stage keeps what it has. While a list runs: "
                                       "Screens only while a cue list is running, On stage when none is. "
                                       "The cue page's On stage | Screens only switch still changes it "
                                       "for now."));
    {
        const int idx = m_previewWhereCombo->findData(ShowTreeView::previewWhereSetting());
        m_previewWhereCombo->setCurrentIndex(idx < 0 ? 0 : idx);
    }
    stLayout->addRow(tr("Preview in Design:"), m_previewWhereCombo);
    // Move in black is set on the Show Tree's MIB button, its one switch (Q91).
    mainLayout->addWidget(stGroup);

    advLayout->addStretch();

    // --- Network: rig networks and the transmit gate ---
    // The networks are the SHOW's (saved in it); "only transmit on them" is
    // this machine's; "transmit anyway" lasts this session and is never saved.
    InputOutputMap *ioMap = m_app->doc()->inputOutputMap();
    QGroupBox *netGroup = new QGroupBox(tr("Network"), this);
    netGroup->setObjectName(QStringLiteral("settingsRigNetwork"));
    netGroup->setProperty("helpTopic", QStringLiteral("connections.md#only-transmit-on-the-rig-network"));
    QVBoxLayout *netLayout = new QVBoxLayout(netGroup);
    QHBoxLayout *rigRow = new QHBoxLayout();
    rigRow->addWidget(new QLabel(tr("This show's rig networks:"), netGroup));
    m_rigNetworksEdit = new QLineEdit(netGroup);
    m_rigNetworksEdit->setObjectName(QStringLiteral("settingsRigNetworks"));
    m_rigNetworksEdit->setText(ioMap->rigNetworks().join(QStringLiteral(", ")));
    m_rigNetworksEdit->setToolTip(tr("The IPv4 networks this show's Art-Net, sACN (E1.31), OSC "
                                     "and WLED output belongs on, e.g. 172.18.0.0/20 -- several "
                                     "separated by commas. Saved with the show."));
    const QStringList suggested = ioMap->suggestedRigNetworks();
    m_rigNetworksEdit->setPlaceholderText(suggested.isEmpty()
        ? tr("e.g. 172.18.0.0/20")
        : tr("e.g. %1 (from this show's patches)").arg(suggested.join(QStringLiteral(", "))));
    rigRow->addWidget(m_rigNetworksEdit, 1);
    if (ioMap->rigNetworks().isEmpty() && suggested.isEmpty() == false)
    {
        // Offered, never written by itself: the operator says yes.
        QPushButton *useSuggested = new QPushButton(tr("Use These"), netGroup);
        useSuggested->setObjectName(QStringLiteral("settingsRigUseSuggested"));
        useSuggested->setToolTip(tr("Fill in the networks this show's patches were saved "
                                    "with: %1").arg(suggested.join(QStringLiteral(", "))));
        connect(useSuggested, &QPushButton::clicked, this, [this, suggested]() {
            m_rigNetworksEdit->setText(suggested.join(QStringLiteral(", ")));
        });
        rigRow->addWidget(useSuggested);
    }
    netLayout->addLayout(rigRow);
    m_rigNetworksError = new QLabel(netGroup);
    m_rigNetworksError->setObjectName(QStringLiteral("settingsRigNetworksError"));
    m_rigNetworksError->setStyleSheet(QStringLiteral("color: #e60000;"));
    m_rigNetworksError->setWordWrap(true);
    m_rigNetworksError->hide();
    netLayout->addWidget(m_rigNetworksError);
    m_rigOnlyCheck = new QCheckBox(tr("Only transmit on rig networks"), netGroup);
    m_rigOnlyCheck->setObjectName(QStringLiteral("settingsRigNetworkOnly"));
    m_rigOnlyCheck->setChecked(ioMap->transmitGateEnabled());
    m_rigOnlyCheck->setToolTip(tr("Network output is held -- kept, nothing sent -- while this "
                                  "machine is not on one of the show's rig networks, and "
                                  "resumes by itself when it is. Loopback, USB DMX and MIDI are "
                                  "not affected. A setting of this machine, not the show."));
    netLayout->addWidget(m_rigOnlyCheck);
    QHBoxLayout *anywayRow = new QHBoxLayout();
    m_transmitAnywayButton = new QPushButton(netGroup);
    m_transmitAnywayButton->setObjectName(QStringLiteral("settingsTransmitAnyway"));
    connect(m_transmitAnywayButton, &QPushButton::clicked, this, &AppSettings::slotTransmitAnyway);
    anywayRow->addWidget(m_transmitAnywayButton);
    anywayRow->addStretch();
    netLayout->addLayout(anywayRow);
    QLabel *netInfo = new QLabel(
        tr("Keeps a laptop on some other network (a school's, a venue office's) from putting "
           "show traffic on it."), netGroup);
    netInfo->setWordWrap(true);
    netInfo->setStyleSheet("color: gray; font-size: 10px;");
    netLayout->addWidget(netInfo);
    m_wledMaxBriCheck = new QCheckBox(tr("Fix on Device sets WLED pixels to full brightness"), netGroup);
    m_wledMaxBriCheck->setObjectName(QStringLiteral("settingsWledForceMaxBrightness"));
    m_wledMaxBriCheck->setChecked(WledConfigCheck::forceMaxBrightness());
    m_wledMaxBriCheck->setToolTip(tr("Off (the default): a WLED's own brightness still scales "
                                     "what this show sends its LEDs. On: Fix on Device turns on its "
                                     "\"Force max brightness\", so the show's levels go out as sent "
                                     "-- brighter, and more current. A setting of this machine."));
    netLayout->addWidget(m_wledMaxBriCheck);
    mainLayout->addWidget(netGroup);
    updateTransmitAnywayButton();

    // --- Software Update ---
    // GitHub Releases, this machine's choice. IT can turn it off for every
    // account (UpdateChecker::isDisabledByPolicy()); then this says so.
    QGroupBox *updGroup = new QGroupBox(tr("Software Update"), this);
    updGroup->setObjectName(QStringLiteral("settingsUpdates"));
    updGroup->setProperty("helpTopic", QStringLiteral("updates.md"));
    QVBoxLayout *updLayout = new QVBoxLayout(updGroup);
    m_updateCheck = new QCheckBox(tr("Check for updates (at launch, and once a night when not in Operate)"), updGroup);
    m_updateCheck->setObjectName(QStringLiteral("settingsUpdateCheck"));
    m_updateCheck->setChecked(UpdateChecker::checkEnabled());
    m_updateCheck->setToolTip(tr("Asks GitHub's list of qlcconsole releases -- nothing is sent "
                                 "about this computer or the show."));
    updLayout->addWidget(m_updateCheck);
    QHBoxLayout *chanRow = new QHBoxLayout();
    chanRow->addWidget(new QLabel(tr("Channel:"), updGroup));
    m_updateChannel = new QComboBox(updGroup);
    m_updateChannel->setObjectName(QStringLiteral("settingsUpdateChannel"));
    m_updateChannel->addItem(tr("Stable"), int(UpdateChecker::Stable));
    m_updateChannel->addItem(tr("Beta (stable releases too)"), int(UpdateChecker::PreRelease));
    m_updateChannel->setCurrentIndex(m_updateChannel->findData(int(UpdateChecker::channel())));
    chanRow->addWidget(m_updateChannel);
    chanRow->addStretch();
    updLayout->addLayout(chanRow);
    m_updateAuto = new QCheckBox(tr("Install updates automatically"), updGroup);
    m_updateAuto->setObjectName(QStringLiteral("settingsUpdateAuto"));
    m_updateAuto->setChecked(UpdateChecker::autoInstall());
    m_updateAuto->setToolTip(tr("Download and check an update in the background, and install it "
                                "the next time you quit qlcconsole -- never during a show. "
                                "Off: the footer says an update is there and you choose."));
    updLayout->addWidget(m_updateAuto);

    // The show hold (a lockout while the show is finalised and run): its
    // own row, not under "Check for updates" -- it also stops an install
    // found by hand or staged before the hold.
    {
        const QDate today = QDate::currentDate();
        const QDate until = UpdateChecker::holdUntil();
        const bool on = until.isValid() && until >= today;
        QDate from = UpdateChecker::holdFrom();
        if (on == false || from.isValid() == false)
            from = today;
        QHBoxLayout *holdRow = new QHBoxLayout();
        m_updateHold = new QCheckBox(tr("Hold updates for a show, from"), updGroup);
        m_updateHold->setObjectName(QStringLiteral("settingsUpdateHold"));
        m_updateHold->setChecked(on);
        m_updateHold->setToolTip(tr("From the final rehearsals to the last performance: between these "
                                    "dates (both included) qlcconsole does not look for, download or "
                                    "install an update, whatever is set above. Help > Check for "
                                    "Updates... still shows what is out."));
        holdRow->addWidget(m_updateHold);
        m_updateHoldFrom = new QDateEdit(from, updGroup);
        m_updateHoldFrom->setObjectName(QStringLiteral("settingsUpdateHoldFrom"));
        m_updateHoldFrom->setCalendarPopup(true);
        holdRow->addWidget(m_updateHoldFrom);
        holdRow->addWidget(new QLabel(tr("to"), updGroup));
        m_updateHoldUntil = new QDateEdit(on ? until : today.addDays(28), updGroup);
        m_updateHoldUntil->setObjectName(QStringLiteral("settingsUpdateHoldUntil"));
        m_updateHoldUntil->setCalendarPopup(true);
        m_updateHoldUntil->setMinimumDate(m_updateHoldFrom->date());
        holdRow->addWidget(m_updateHoldUntil);
        holdRow->addStretch();
        updLayout->addLayout(holdRow);
        // The end never before the start.
        connect(m_updateHoldFrom, &QDateEdit::dateChanged, m_updateHoldUntil, &QDateEdit::setMinimumDate);
        connect(m_updateHold, &QCheckBox::toggled, m_updateHoldFrom, &QWidget::setEnabled);
        connect(m_updateHold, &QCheckBox::toggled, m_updateHoldUntil, &QWidget::setEnabled);
        m_updateHoldFrom->setEnabled(on);
        m_updateHoldUntil->setEnabled(on);
    }

    connect(m_updateCheck, &QCheckBox::toggled, m_updateChannel, &QWidget::setEnabled);
    connect(m_updateCheck, &QCheckBox::toggled, m_updateAuto, &QWidget::setEnabled);
    m_updateChannel->setEnabled(m_updateCheck->isChecked());
    m_updateAuto->setEnabled(m_updateCheck->isChecked());
    if (UpdateChecker::isDisabledByPolicy())
    {
        updGroup->setEnabled(false);
        QLabel *off = new QLabel(tr("Turned off for this computer by its administrator."), updGroup);
        off->setObjectName(QStringLiteral("settingsUpdatePolicy"));
        updLayout->addWidget(off);
    }
    mainLayout->addWidget(updGroup);

    // Add stretch to push buttons to bottom
    mainLayout->addStretch();

    // Dialog buttons
    QDialogButtonBox *buttonBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_buttonBox = buttonBox;
    connect(buttonBox, SIGNAL(accepted()), this, SLOT(accept()));
    connect(buttonBox, SIGNAL(rejected()), this, SLOT(reject()));
    dialogLayout->addWidget(buttonBox);
    connect(m_rigNetworksEdit, &QLineEdit::textChanged, this, &AppSettings::validateRigNetworks);
    validateRigNetworks();

    // Connect enable checkbox to enable/disable interval spinbox
    connect(m_autosaveEnabledCheck, &QCheckBox::toggled,
            m_autosaveIntervalSpin, &QSpinBox::setEnabled);
    m_autosaveIntervalSpin->setEnabled(m_autosaveEnabledCheck->isChecked());

    /* The level (WORKSPACE_LEVELS.md §2, Settings): General and Appearance
       are everyone's. Advanced, Performance and AI Assist show at Student
       greyed, under a banner with the switch, so a student can still read
       what is set (Auto-open shutters' tick, lesson 1.3). At Standard the
       effect script editor's choice and the Scripts box stay greyed: they
       are Advanced's, with the script editor (Q343). */
    ShowLevel *level = ShowLevel::instance();
    level->bindPage(m_advancedPage, QStringLiteral("settings.advanced"));
    level->bindPage(m_performancePage, QStringLiteral("settings.performance"));
#ifdef QLC_AI_ASSIST
    level->bindPage(m_aiPage, QStringLiteral("settings.ai"));
#endif
    if (QWidget *scripts = m_advancedPage->findChild<QWidget *>(QStringLiteral("settingsScripts")))
        level->bind(scripts, QStringLiteral("settings.scripts"));
    if (QWidget *fx = m_advancedPage->findChild<QWidget *>(QStringLiteral("settingsEffects")))
        level->bind(fx, QStringLiteral("settings.scripts"));
    if (QWidget *engine = m_advancedPage->findChild<QWidget *>(QStringLiteral("settingsEngine")))
        level->bind(engine, QStringLiteral("settings.engine"));
}

AppSettings::~AppSettings()
{
}

void AppSettings::showAdvanced()
{
    m_tabs->setCurrentWidget(m_advancedPage);
}

void AppSettings::showPerformance()
{
    m_tabs->setCurrentWidget(m_performancePage);
}

void AppSettings::focusRigNetworks()
{
    m_tabs->setCurrentIndex(0);
    m_rigNetworksEdit->setFocus(Qt::OtherFocusReason);
    m_rigNetworksEdit->selectAll();
}

void AppSettings::validateRigNetworks()
{
    QStringList bad, why;
    RigNetwork::parseList(m_rigNetworksEdit->text(), &bad, &why);
    QStringList lines;
    for (int i = 0; i < bad.count(); i++)
        lines << tr("%1: %2").arg(bad.at(i), why.value(i));
    m_rigNetworksError->setText(lines.join(QStringLiteral("\n")));
    m_rigNetworksError->setVisible(lines.isEmpty() == false);
    if (QPushButton *ok = m_buttonBox->button(QDialogButtonBox::Ok))
        ok->setEnabled(lines.isEmpty());
}

void AppSettings::updateTransmitAnywayButton()
{
    InputOutputMap *ioMap = m_app->doc()->inputOutputMap();
    if (ioMap->transmitOverride())
    {
        m_transmitAnywayButton->setText(tr("Check the Rig Network Again"));
        m_transmitAnywayButton->setToolTip(tr("End \"Transmit anyway\": hold network output "
                                              "that is not on a rig network again."));
        m_transmitAnywayButton->setEnabled(true);
    }
    else
    {
        m_transmitAnywayButton->setText(tr("Transmit Anyway, This Session…"));
        m_transmitAnywayButton->setToolTip(tr("Send network output wherever this machine is "
                                              "connected, until it quits or another show is "
                                              "opened. Asks first; never saved."));
        m_transmitAnywayButton->setEnabled(ioMap->transmitGateActive());
    }
}

void AppSettings::slotTransmitAnyway()
{
    InputOutputMap *ioMap = m_app->doc()->inputOutputMap();
    if (ioMap->transmitOverride())
    {
        ioMap->setTransmitOverride(false);
    }
    else
    {
        const InputOutputMap::TransmitGateStatus st = ioMap->transmitGateStatus();
        const QMessageBox::StandardButton answer = QMessageBox::warning(this,
            tr("Transmit anyway"),
            tr("This machine is connected to: %1.\n\n"
               "The show's rig networks are: %2.\n\n"
               "Transmitting anyway sends this show's Art-Net, sACN and WLED output on "
               "whatever network this machine is on -- broadcasts included -- until "
               "qlcconsole quits or another show is opened. Transmit anyway?")
                .arg(st.connected.isEmpty() ? tr("no network") : st.connected.join(QStringLiteral(", ")),
                     st.networks.join(QStringLiteral(", "))),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes)
            return;
        ioMap->setTransmitOverride(true);
    }
    updateTransmitAnywayButton();
}

void AppSettings::accept()
{
    // Tips: this computer's switch (View ▸ Tips follows it)
    if (m_tipsCheck != nullptr)
        Tips::instance()->setEnabled(m_tipsCheck->isChecked());

    // The show's rig networks (saved with it) and this machine's gate choice
    {
        QStringList bad;
        const QStringList nets = RigNetwork::parseList(m_rigNetworksEdit->text(), &bad);
        if (bad.isEmpty() == false)
        {
            validateRigNetworks();
            m_rigNetworksEdit->setFocus();
            return;
        }
        InputOutputMap *ioMap = m_app->doc()->inputOutputMap();
        if (nets != ioMap->rigNetworks())
        {
            ioMap->setRigNetworks(nets);
            m_app->doc()->setModified();
        }
        QSettings().setValue(App::rigNetworkGateSettingKey(), m_rigOnlyCheck->isChecked());
        WledConfigCheck::setForceMaxBrightness(m_wledMaxBriCheck->isChecked());
        ioMap->setTransmitGateEnabled(m_rigOnlyCheck->isChecked());
    }

    // Auto-open shutters: the show's (ShutterAutoOpen marks it modified)
    m_app->doc()->shutterAutoOpen()->setEnabled(m_autoOpenCheck->isChecked());
    // When "On when not in use" fixtures come on: the show's (marks it modified)
    if (m_onAtOpenCombo != nullptr)
        m_app->doc()->outputRuleKeeper()->setOnAtOpenWhen(
            OutputRuleKeeper::OnAtOpenWhen(m_onAtOpenCombo->currentData().toInt()));

    // The engine (this computer's; from the next start). Only when it is
    // shown: a greyed box is read, never written.
    if (m_frameRateCombo != nullptr && ShowLevel::shown(QStringLiteral("settings.engine")))
    {
        const uint hz = m_frameRateCombo->currentData().toUInt();
        if (hz != MasterTimer::savedFrameRate())
            MasterTimer::setSavedFrameRate(hz);
        const bool rt = m_timerPriorityCombo->currentData().toBool();
        if (rt != MasterTimer::realtimeWanted())
            MasterTimer::setRealtimeWanted(rt);
    }

    // Scripts: running programs (this computer's)
    if (m_allowProgramsCheck->isChecked() != Script::programsAllowed())
        Script::setProgramsAllowed(m_allowProgramsCheck->isChecked());

    // The view new shows start in (this computer's)
    if (m_newShowsClassicCheck->isChecked() != App::newShowsClassic())
        App::setNewShowsClassic(m_newShowsClassicCheck->isChecked());

    if (m_reopenLastCheck->isChecked() != App::reopenLastShow())
        App::setReopenLastShow(m_reopenLastCheck->isChecked());

    // Apply autosave settings
    m_app->setAutosaveEnabled(m_autosaveEnabledCheck->isChecked());
    m_app->setAutosaveInterval(m_autosaveIntervalSpin->value());

    // Appearance (this computer's)
    const int mode = m_tabLabelModeCombo->currentData().toInt();
    if (mode != m_app->tabLabelMode())
        m_app->setTabLabelMode(mode);
    const int theme = m_themeCombo->currentData().toInt();
    if (theme != m_app->theme())
        m_app->setTheme(theme);
    if (m_scrollBarsCheck->isChecked() != m_app->alwaysShowScrollBars())
        m_app->setAlwaysShowScrollBars(m_scrollBarsCheck->isChecked());
    if (m_menuSectionsCheck->isChecked() != MenuSections::coloured())
        MenuSections::setColoured(m_menuSectionsCheck->isChecked());
    if (m_shiftClickCheck->isChecked() != m_app->shiftClickBreaksOut())
        m_app->setShiftClickBreaksOut(m_shiftClickCheck->isChecked());
    for (auto it = m_footerChecks.constBegin(); it != m_footerChecks.constEnd(); ++it)
        if (it.value()->isChecked() != m_app->footerChipShown(App::FooterChip(it.key())))
            m_app->setFooterChipShown(App::FooterChip(it.key()), it.value()->isChecked());
    const auto style = SpeedMasterButton::BeatStyle(m_beatStyleCombo->currentData().toInt());
    const auto when = SpeedMastersFooter::BeatWhen(m_beatWhenCombo->currentData().toInt());
    if (style != SpeedMastersFooter::beatStyle() || when != SpeedMastersFooter::beatWhen())
    {
        SpeedMastersFooter::setBeatStyle(style);
        SpeedMastersFooter::setBeatWhen(when);
        m_app->reloadFooterBeatOptions();
    }

    TransportClick::setSoundOn(m_clickSoundCheck->isChecked());
    TransportClick::setVolume(m_clickVolumeSpin->value());

    // Where the show controls sit (live)
    m_app->setShowControlsPlacement(m_showControlsCombo->currentData().toInt());
    // Only when changed: OK on another page leaves the show's guard as it is.
    if (qRound(m_goGuardSpin->value() * 1000.0) != App::goGuardMs())
        m_app->setGoGuardMs(qRound(m_goGuardSpin->value() * 1000.0));
    if (m_blackoutGuardCombo->currentData().toInt() != App::blackoutKeyGuard())
        m_app->setBlackoutKeyGuard(m_blackoutGuardCombo->currentData().toInt());

    // Show Tree: what Record records when the choices differ.
    QSettings().setValue(ShowTreeView::recordSettingKey(false), m_recordDesignCombo->currentData().toString());
    QSettings().setValue(ShowTreeView::recordSettingKey(true), m_recordPerformCombo->currentData().toString());
    QSettings().setValue(ShowTreeView::duplicateSettingKey(), m_duplicateCombo->currentData().toString());
    ShowTreeView::setPreviewWhereSetting(m_previewWhereCombo->currentData().toString());
    const MeasurementUnits::LengthUnit unit =
            MeasurementUnits::LengthUnit(m_unitsCombo->currentData().toInt());
    if (unit != MeasurementUnits::preferredLength())
    {
        MeasurementUnits::setPreferredLength(unit);
        m_app->applyUnitPreference(false);
        if (Monitor::instance() != nullptr)
            Monitor::instance()->unitsChanged();
    }

    // Effect script editor preference (read by the Look Editor authoring flow).
    QSettings().setValue(QStringLiteral("effectscript/editor"),
                         m_scriptEditorCombo->currentData().toString());

    if (UpdateChecker::isDisabledByPolicy() == false)
    {
        UpdateChecker::setCheckEnabled(m_updateCheck->isChecked());
        UpdateChecker::setChannel(UpdateChecker::Channel(m_updateChannel->currentData().toInt()));
        UpdateChecker::setAutoInstall(m_updateAuto->isChecked());
        if (m_updateHold->isChecked())
            UpdateChecker::setHold(m_updateHoldFrom->date(), m_updateHoldUntil->date());
        else
            UpdateChecker::setHold(QDate(), QDate());
    }

    static_cast<SystemTuningPage *>(m_performancePage)->apply();
#ifdef QLC_AI_ASSIST
    static_cast<AiSettingsPage *>(m_aiPage)->apply();
#endif
    QDialog::accept();
}

void AppSettings::updateQlcPlusGroup()
{
    if (m_qlcPlusLabel == nullptr)
        return;
    std::unique_ptr<QSettings> qlcplus = LegacySettings::openQlcPlus();
    QSettings own;
    const LegacySettings::Plan plan = LegacySettings::plan(*qlcplus, own);
    m_qlcPlusLabel->setText(plan.isEmpty()
        ? tr("QLC+ 4's recent shows and preferences are here already.")
        : tr("QLC+ 4 has settings on this computer that qlcconsole doesn't:\n%1")
              .arg(LegacySettings::describe(plan)));
    m_qlcPlusButton->setEnabled(plan.isEmpty() == false);
}

void AppSettings::slotBringOverQlcPlus()
{
    std::unique_ptr<QSettings> qlcplus = LegacySettings::openQlcPlus();
    QSettings own;
    const LegacySettings::Plan plan = LegacySettings::plan(*qlcplus, own);
    if (plan.isEmpty() == false
        && QMessageBox::question(this, tr("QLC+ 4 settings"),
               tr("Bring these over from QLC+ 4?\n%1\n\nQLC+ itself is not changed, and a "
                  "setting qlcconsole already has is kept. I/O and plugin preferences take "
                  "effect at the next start.").arg(LegacySettings::describe(plan)),
               QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes) == QMessageBox::Yes)
    {
        LegacySettings::apply(*qlcplus, own, plan);
        LegacySettings::markOffered(own);
        m_app->reloadRecentFiles();
    }
    updateQlcPlusGroup();
}
