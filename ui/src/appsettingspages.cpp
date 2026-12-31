/*
  Q Light Controller Plus
  appsettingspages.cpp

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

#include <QAbstractItemView>
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDateEdit>
#include <QDoubleSpinBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHostAddress>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QStandardItemModel>
#include <QTimer>

#include "appsettings.h"
#include "apputil.h"
#include "settingspage.h"
#include "statecolours.h"
#include "systemtuningpage.h"
#include "blackoutkeyguard.h"
#include "commandkeys.h"
#include "commandterminal.h"
#include "controlsurfaceswindow.h"
#include "crewcalls.h"
#include "inputoutputmap.h"
#include "legacysettings.h"
#include "measurementunits.h"
#include "menusections.h"
#include "monitor.h"
#include "networkpicture.h"
#include "outputrulekeeper.h"
#include "phonewifi.h"
#include "rignetwork.h"
#include "networkroute.h"
#include "script.h"
#include "showcontrol.h"
#include "showfeatures.h"
#include "showlevel.h"
#include "showoperate.h"
#include "showsettingsdialog.h"
#include "showtreeview.h"
#include "showwebaccess.h"
#include "shutterautoopen.h"
#include "speedmastersfooter.h"
#include "teachingsettings.h"
#include "tips.h"
#include "tipsdialog.h"
#include "transportclick.h"
#include "updatechecker.h"
#include "wledconfigcheck.h"
#include "doc.h"
#include "app.h"
#include "recoverycopy.h"
#ifdef QLC_AI_ASSIST
#include "aiassist.h"
#include "aisettings.h"
#include "aisettingspage.h"
#endif

/* The pages of Settings (AppSettings), in the sidebar's order. A row reads
   its setting where the app does and writes it there: nothing is kept in
   the window. */

/*****************************************************************************
 * qlcconsole: how you like it, in every show
 *****************************************************************************/

void AppSettings::buildAppearance()
{
    SettingsPage *p = addPage(QStringLiteral("appearance"), tr("Appearance"));
    p->setObjectName(QStringLiteral("settingsAppearance"));
    p->setProperty("helpTopic", QStringLiteral("settings.md#appearance"));

    p->addSection(tr("Window"), QStringLiteral("settingsWindowLook"));
    SettingsPage::Choices themes;
    for (const auto &t : App::themeChoices())
        themes << qMakePair(t.second, QVariant(t.first));
    p->addChoice(QStringLiteral("settingsTheme"), tr("Theme"),
        tr("The colours of the whole window. Red Shift and the dark themes are kinder near a stage or an audience."),
        themes, [this]() { return QVariant(m_app->theme()); },
        [this](const QVariant &v) { m_app->setTheme(v.toInt()); }, int(App::ThemeDefault));
    p->addChoice(QStringLiteral("settingsToolbarStyle"), tr("Toolbar style"),
        tr("The tabs, the top bar and every tab's own tools. Automatic: the tabs use full names, then short "
           "names, then icons, whichever fits the window."),
        { { tr("Automatic"), int(App::TabAuto) }, { tr("Icons and text"), int(App::TabIconAndText) },
          { tr("Icons only"), int(App::TabIconOnly) }, { tr("Text only"), int(App::TabTextOnly) } },
        [this]() { return QVariant(m_app->tabLabelMode()); },
        [this](const QVariant &v) { m_app->setTabLabelMode(v.toInt()); }, int(App::TabAuto));
    QComboBox *controls = p->addChoice(QStringLiteral("settingsShowControls"),
        tr("Stop All, Blackout, Blind and Design | Operate sit"),
        tr("In the top bar: one row above the tabs, the tab's own tools on the left and the show controls on the "
           "right. In the status bar: at the right end of the bottom edge, and the top is the tab's alone. The "
           "shortcuts are the same either way."),
        { { tr("In the top bar"), int(App::ShowControlsInTopBar) },
          { tr("In the status bar"), int(App::ShowControlsInStatusBar) } },
        [this]() { return QVariant(m_app->showControlsPlacement()); },
        [this](const QVariant &v) { m_app->setShowControlsPlacement(v.toInt()); }, int(App::ShowControlsInTopBar));
    p->addSearchWords(controls, tr("show controls panic"));
    p->addCheck(QStringLiteral("settingsAlwaysShowScrollBars"), tr("Always show scroll bars"),
        tr("Draw every scroll bar all the time, not only while scrolling (macOS hides them when the system's "
           "\"Show scroll bars\" is automatic or when scrolling). A long row of faders also scrolls sideways with "
           "Shift + the wheel, or a drag on the space between them."),
        [this]() { return m_app->alwaysShowScrollBars(); },
        [this](bool on) { m_app->setAlwaysShowScrollBars(on); }, false);
    p->addCheck(QStringLiteral("settingsColourMenuSections"), tr("Colour menu sections"),
        tr("Right-click menus: this tab's own items on grey, what acts on the selection the same way everywhere on "
           "a dim shade of the selection's colour, and what takes something away on red. Off: plain menus, with "
           "only what takes something away in red."),
        &MenuSections::coloured, &MenuSections::setColoured, false);
    p->addCheck(QStringLiteral("settingsShiftClickBreaksOut"), tr("Shift-click a tab to open it in a window"),
        tr("A Shift-click on a tab opens that tab in a window of its own; Window ▸ Put Back in Main Window brings "
           "it back."),
        [this]() { return m_app->shiftClickBreaksOut(); },
        [this](bool on) { m_app->setShiftClickBreaksOut(on); }, true);

    p->addSection(tr("Units"), QStringLiteral("settingsUnits"));
    /* One choice for the person, whatever show is open: every length and
       weight, and the Lighting Studio's grid (App::applyUnitPreference). */
    SettingsPage::Choices units;
    for (MeasurementUnits::LengthUnit u : { MeasurementUnits::Millimetres, MeasurementUnits::Centimetres,
                                            MeasurementUnits::Metres, MeasurementUnits::Inches,
                                            MeasurementUnits::Feet })
        units << qMakePair(MeasurementUnits::name(u), QVariant(int(u)));
    QComboBox *unit = p->addChoice(QStringLiteral("settingsUnitsCombo"), tr("Lengths and weights in"),
        // Its examples written by MeasurementUnits itself.
        tr("How every length and weight is shown and typed: fixture sizes, the Lighting Studio's fields and "
           "labels, reports and the focus remote (any unit can still be typed: %1, %2, %3). The grid's cells are "
           "%4 with imperial units, %5 with metric ones. Files keep millimetres and kilograms either way.")
            .arg(MeasurementUnits::formatLength(190.5, MeasurementUnits::Inches),
                 MeasurementUnits::formatLength(190.0, MeasurementUnits::Centimetres),
                 MeasurementUnits::formatWeight(12.0, MeasurementUnits::Pounds),
                 MeasurementUnits::formatLength(304.8, MeasurementUnits::Feet),
                 MeasurementUnits::formatLength(1000.0, MeasurementUnits::Metres)),
        units, []() { return QVariant(int(MeasurementUnits::preferredLength())); },
        [this](const QVariant &v) {
            MeasurementUnits::setPreferredLength(MeasurementUnits::LengthUnit(v.toInt()));
            m_app->applyUnitPreference(false);
            if (Monitor::instance() != nullptr)
                Monitor::instance()->unitsChanged();
        }, int(MeasurementUnits::Feet));
    p->addSearchWords(unit, tr("units metric imperial"));

    p->addSection(tr("Footer"), QStringLiteral("settingsFooter"));
    p->addChoice(QStringLiteral("settingsFooterBeatStyle"), tr("Speed master beat"),
        tr("How a speed master in the footer shows its beat."),
        { { tr("Blink"), int(SpeedMasterButton::Blink) }, { tr("Bar across each beat"), int(SpeedMasterButton::Bar) },
          { tr("No beat"), int(SpeedMasterButton::NoBeat) } },
        []() { return QVariant(int(SpeedMastersFooter::beatStyle())); },
        [this](const QVariant &v) {
            SpeedMastersFooter::setBeatStyle(SpeedMasterButton::BeatStyle(v.toInt()));
            m_app->reloadFooterBeatOptions();
        }, int(SpeedMasterButton::Blink));
    p->addChoice(QStringLiteral("settingsFooterBeatWhen"), tr("Show the beat"),
        tr("All the time, or only while something on that speed master plays."),
        { { tr("Always"), int(SpeedMastersFooter::Always) },
          { tr("Only while something on it plays"), int(SpeedMastersFooter::WhilePlaying) } },
        []() { return QVariant(int(SpeedMastersFooter::beatWhen())); },
        [this](const QVariant &v) {
            SpeedMastersFooter::setBeatWhen(SpeedMastersFooter::BeatWhen(v.toInt()));
            m_app->reloadFooterBeatOptions();
        }, int(SpeedMastersFooter::WhilePlaying));
    // Which chips show is chosen in one place, View ▸ Footer.
    p->addNote(tr("Choose what the footer shows in View ▸ Footer. Right-click an item in the footer to hide it."),
               QStringLiteral("settingsFooterHint"));

    // Tips (docs/design/TIPS.md): the same switch as View ▸ Tips.
    p->addSection(tr("Tips"), QStringLiteral("settingsTipsGroup"), QStringLiteral("getting-started.md#tips"));
    p->addCheck(QStringLiteral("settingsShowTips"), tr("Show tips"),
        tr("A tip in the footer, once, when there is a faster way to do what you just did. Tips show in Design, "
           "never in Operate. The same switch as View ▸ Tips."),
        &Tips::enabled, [](bool on) { Tips::instance()->setEnabled(on); }, true);
    /* The one setting a show can have a say in: what this one does is said
       here, and where it is set, never set twice. */
    p->addInfo(QStringLiteral("settingsTipsHere"), tr("In this show"),
        tr("A Teaching show can show its tips to students on any computer: This Show ▸ Teaching ▸ Tips for "
           "students."),
        [this]() {
            const TeachingSettings *teach = m_app->doc()->teachingSettings();
            return teach->enabled() && teach->tipsForStudents()
                ? tr("On: the instructor turned them on (Teaching)") : tr("As set above");
        });
    p->addButton(QStringLiteral("settingsShowTipsAgain"), tr("Tips you've seen or turned off"), tr("Show Again"),
        tr("Every tip you've seen or turned off can show again, and the offers you answered Never to ask again. "
           "Nothing saved in a show changes."),
        [this, p]() {
            Tips::instance()->showAgain();
            if (QLabel *done = findChild<QLabel *>(QStringLiteral("settingsShowTipsAgainDone")))
            {
                done->setText(tr("Done: tips and offers will show again."));
                p->setAvailable(done, true);
            }
        });
    p->setAvailable(p->addNote(QString(), QStringLiteral("settingsShowTipsAgainDone")), false);
    p->addButton(QStringLiteral("settingsAllTips"), tr("Every tip"), tr("All Tips…"),
        tr("Every tip, each with its own box and Show Me"), [this]() {
            TipsDialog dlg(this);
            dlg.exec();
        });
}

void AppSettings::buildApp()
{
    SettingsPage *p = page(QStringLiteral("app"));
    p->setObjectName(QStringLiteral("settingsApp"));
    p->setProperty("helpTopic", QStringLiteral("settings.md#qlcconsole"));

    p->addSection(tr("When the App Starts"), QStringLiteral("settingsAtStart"),
                  QStringLiteral("getting-started.md#starting-the-app"));
    p->addCheck(QStringLiteral("settingsReopenLastShow"), tr("Open the last show"),
        tr("Start with the show you had open last (the top of File ▸ Open Recent) instead of an empty one. A show "
           "named on the command line (-o) is opened instead. Hold Shift while the app starts to skip it once, for "
           "example if that show will not load."),
        &App::reopenLastShow, &App::setReopenLastShow, false);
    /* The show's workspace view is View ▸ Workspace's alone (Q67). Which one
       a NEW show starts in is this person's: QLC+ 4 users can start in
       Classic. */
    p->addCheck(QStringLiteral("settingsNewShowsClassic"), tr("Start new shows in the Classic view"),
        tr("File ▸ New (and the app with no show) opens in Classic QLC+: QLC+ 4's tabs and toolbar. A show you open "
           "keeps the view it was saved in."),
        &App::newShowsClassic, &App::setNewShowsClassic, false);
    p->addInfo(QStringLiteral("settingsViewHere"), tr("This show's view"),
        tr("Each show keeps its own: View ▸ Workspace."),
        [this]() {
            return m_app->workspaceIsCustom() ? tr("Custom") : App::workspaceViewName(m_app->workspaceView());
        });

    p->addSection(tr("Autosave"), QStringLiteral("settingsAutosave"));
    QCheckBox *autosave = p->addCheck(QStringLiteral("settingsAutosaveEnabled"), tr("Keep a recovery copy"),
        tr("Saved every few minutes beside the show (%1), or in the app's user folder for a show "
           "not saved yet. Each computer writes its own. If the app closes unexpectedly, it is offered back when "
           "you open the show, or at the next start.").arg(RecoveryCopy::fileName(QStringLiteral("Show.qlcc"))),
        [this]() { return m_app->isAutosaveEnabled(); },
        [this](bool on) { m_app->setAutosaveEnabled(on); }, true);
    QSpinBox *every = new QSpinBox();
    every->setRange(1, 60);
    every->setSuffix(tr(" minutes"));
    p->addNumber(every, QStringLiteral("settingsAutosaveInterval"), tr("Every"),
        tr("How often to save the recovery copy: 1 to 60 minutes."),
        [this]() { return m_app->autosaveInterval(); }, [this](int m) { m_app->setAutosaveInterval(m); }, 5);
    connect(autosave, &QCheckBox::toggled, every, &QWidget::setEnabled);
    every->setEnabled(autosave->isChecked());

    /* QLC+ 4's settings on this computer (LegacySettings): the start-up
       offer, again, for whoever said no or installed QLC+ later. Here only
       where QLC+ 4 has left settings. */
    const std::unique_ptr<QSettings> qlcplus = LegacySettings::openQlcPlus();
    if (qlcplus->allKeys().isEmpty())
        return;
    p->addSection(tr("QLC+ 4"), QStringLiteral("settingsQlcPlus4"),
                  QStringLiteral("coming-from-qlc4.md#your-qlc-4-settings"));
    p->addInfo(QStringLiteral("settingsQlcPlus4State"), tr("Its settings on this computer"), QString(), []() {
        const std::unique_ptr<QSettings> old = LegacySettings::openQlcPlus();
        QSettings own;
        const LegacySettings::Plan plan = LegacySettings::plan(*old, own);
        return plan.isEmpty() ? tr("QLC+ 4's recent shows and preferences are here already.")
                              : tr("qlcconsole doesn't have:\n%1").arg(LegacySettings::describe(plan));
    });
    QPushButton *bring = p->addButton(QStringLiteral("settingsBringOverQlcPlus"), tr("Copy them into qlcconsole"),
        tr("Bring Over…"),
        tr("Copy QLC+ 4's recent shows, I/O and plugin preferences and interface preferences into qlcconsole. QLC+ "
           "itself is not changed, and a setting qlcconsole already has is kept."),
        [this]() { bringOverQlcPlus(); });
    QSettings own;
    bring->setEnabled(!LegacySettings::plan(*qlcplus, own).isEmpty());
}

void AppSettings::bringOverQlcPlus()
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
    if (QPushButton *bring = findChild<QPushButton *>(QStringLiteral("settingsBringOverQlcPlus")))
        bring->setEnabled(!LegacySettings::plan(*qlcplus, own).isEmpty());
    refresh();
}

void AppSettings::buildEditing()
{
    SettingsPage *p = addPage(QStringLiteral("editing"), tr("Editing"));
    p->setObjectName(QStringLiteral("settingsEditing"));
    p->setProperty("helpTopic", QStringLiteral("settings.md#editing"));

    p->addSection(tr("Show Tree"), QStringLiteral("settingsShowTree"), QStringLiteral("show-tree.md"));
    for (const bool perform : { false, true })
        p->addChoice(perform ? QStringLiteral("settingsRecordPerform") : QStringLiteral("settingsRecordDesign"),
            perform ? tr("Record in Operate") : tr("Record in Design"),
            tr("Record as new cue, when what is on stage differs: ask, or record this. When it names something not "
               "on stage (nothing running), it asks."),
            { { tr("Ask"), QStringLiteral("ask") }, { tr("The selected cue"), QStringLiteral("selected") },
              { tr("The running cue"), QStringLiteral("running") }, { tr("Everything lit"), QStringLiteral("lit") } },
            [perform]() { return QVariant(ShowTreeView::recordSetting(perform)); },
            [perform](const QVariant &v) {
                QSettings().setValue(ShowTreeView::recordSettingKey(perform), v.toString());
            }, QStringLiteral("ask"));
    p->addChoice(QStringLiteral("settingsDuplicateInTracking"), tr("Duplicate in a tracking list"),
        tr("Duplicate (⌘D) on a cue of a tracking list: a new cue after it already plays the same and follows later "
           "changes to it; a copy sets every value again."),
        { { tr("Ask"), QStringLiteral("ask") }, { tr("+ Cue (tracks)"), QStringLiteral("cue") },
          { tr("Duplicate"), QStringLiteral("copy") } },
        []() { return QVariant(ShowTreeView::duplicateSetting()); },
        [](const QVariant &v) { QSettings().setValue(ShowTreeView::duplicateSettingKey(), v.toString()); },
        QStringLiteral("ask"));
    p->addChoice(QStringLiteral("settingsPreviewWhere"), tr("A cue you pick in Design plays"),
        tr("On stage: on the rig. Screens only: in the rig views, the stage keeps what it has. While a list runs: "
           "Screens only while a cue list is running, On stage when none is. The cue page's On stage | Screens only "
           "switch still changes it for now."),
        { { tr("On stage"), QStringLiteral("stage") },
          { tr("Screens only while a list runs"), QStringLiteral("auto") },
          { tr("Screens only"), QStringLiteral("screens") } },
        []() { return QVariant(ShowTreeView::previewWhereSetting()); },
        [](const QVariant &v) { ShowTreeView::setPreviewWhereSetting(v.toString()); }, QStringLiteral("stage"));

    p->addSection(tr("Command Line"), QStringLiteral("settingsCommandLine"),
                  QStringLiteral("show-tree.md#editing-the-line"));
    const QString ctrl = QKeySequence(CommandKeys::control() | Qt::Key_A).toString(QKeySequence::NativeText).chopped(1);
    auto keysOf = [](CommandKeys::Style which) {
        return [which]() { return CommandKeys::styles().testFlag(which); };
    };
    auto setKeysOf = [](CommandKeys::Style which) {
        return [which](bool on) { CommandKeys::setStyles(CommandKeys::styles().setFlag(which, on)); };
    };
    QCheckBox *emacs = p->addCheck(QStringLiteral("settingsEmacsKeys"), tr("Emacs keys"),
        tr("In the Show Tree's and Build's command lines, as in a terminal: %1A and %1E go to the ends, %1W cuts a "
           "word, %1U the line, %1Y puts it back, %1P and %1N bring back earlier commands. Off: %1 does what it does "
           "in any text field.").arg(ctrl),
        keysOf(CommandKeys::Emacs), setKeysOf(CommandKeys::Emacs),
        CommandKeys::defaultStyles().testFlag(CommandKeys::Emacs));
    p->addSearchWords(emacs, tr("shell terminal readline bash zsh keyboard editing keys command"));
    QCheckBox *vi = p->addCheck(QStringLiteral("settingsViKeys"), tr("vi keys"),
        tr("In the same lines, with the Emacs keys or without: Esc, then letters are commands (k and j bring back "
           "earlier ones), and i or a types again. Beside the line it says which."),
        keysOf(CommandKeys::Vi), setKeysOf(CommandKeys::Vi),
        CommandKeys::defaultStyles().testFlag(CommandKeys::Vi));
    p->addSearchWords(vi, tr("vim shell terminal keyboard editing keys command"));
    QComboBox *prompt = p->addChoice(QStringLiteral("settingsPrompt"), tr("Prompt shows"),
        tr("Before the Show Tree's command line. Last part: the cue, or the layer (1.0.2>). Full path: the production, "
           "the cue list, the song and the cue (/Fall/Set 1/Thriller/1.0.2>). The terminal's title and the prompt's "
           "tooltip have the full path either way."),
        { { tr("Last part"), QStringLiteral("last") }, { tr("Full path"), QStringLiteral("path") } },
        []() { return QVariant(CommandTerminal::wholePrompt() ? QStringLiteral("path") : QStringLiteral("last")); },
        [](const QVariant &v) { CommandTerminal::setWholePrompt(v.toString() == QLatin1String("path")); },
        QStringLiteral("last"));
    p->addSearchWords(prompt, tr("path cd directory where shell terminal"));
    QSpinBox *lines = new QSpinBox();
    lines->setRange(3, 40);
    lines->setSuffix(tr(" lines"));
    p->addNumber(lines, QStringLiteral("settingsTerminalLines"), tr("Terminal opens to"),
        tr("The ▴ at the end of the Show Tree's command line opens it to a terminal this many lines high. Its top edge "
           "drags; a double click on it goes back to this."),
        &CommandTerminal::lines, &CommandTerminal::setLines, CommandTerminal::DefaultLines);
    p->addSearchWords(lines, tr("console window height size shell history scroll"));
    QComboBox *look = p->addChoice(QStringLiteral("settingsTerminalColours"), tr("Terminal colours"),
        tr("The open terminal's. Theme: the window's, a step darker than the tree. Red Shift keeps its own colours, "
           "whatever is picked here."),
        { { tr("Theme"), QStringLiteral("theme") }, { tr("Green on black"), QStringLiteral("green") },
          { tr("Amber on black"), QStringLiteral("amber") } },
        []() {
            const CommandTerminal::Look now = CommandTerminal::look();
            return QVariant(now == CommandTerminal::Green ? QStringLiteral("green")
                            : now == CommandTerminal::Amber ? QStringLiteral("amber") : QStringLiteral("theme"));
        },
        [](const QVariant &v) {
            CommandTerminal::setLook(v.toString() == QLatin1String("green") ? CommandTerminal::Green
                                     : v.toString() == QLatin1String("amber") ? CommandTerminal::Amber : CommandTerminal::Theme);
        },
        QStringLiteral("theme"));
    p->addSearchWords(look, tr("background screen retro console black green amber theme"));

    p->addSection(tr("Locate Flash"), QStringLiteral("settingsLocate"), QStringLiteral("lighting-studio.md"));
    QPushButton *colour = p->addButton(QStringLiteral("settingsLocateColour"), tr("Colour"), tr("Choose…"),
        tr("What a light does when you ask where it is. Three white flashes at full is a lot of light to stand "
           "next to, and in a dark house it lights the room."),
        [this, p]() {
            const QColor c = QColorDialog::getColor(Monitor::locateColor(), this, tr("Locate Flash"));
            if (!c.isValid())
                return;
            Monitor::setLocateColor(c);
            p->refresh();
        });
    p->onLoad(colour, [colour]() {
        QPixmap swatch(16, 16);
        swatch.fill(Monitor::locateColor());
        colour->setIcon(swatch);
        colour->setAccessibleDescription(Monitor::locateColor().name());
    });
    p->track(colour, []() { return Monitor::locateColor() != QColor(Qt::white); }, tr("white"),
             []() { Monitor::setLocateColor(Qt::white); });
    QSpinBox *bright = new QSpinBox();
    bright->setRange(1, 100);
    bright->setSuffix(QStringLiteral(" %"));
    p->addNumber(bright, QStringLiteral("settingsLocateIntensity"), tr("Brightness"),
        tr("How bright the flash is. A light with no dimmer is dimmed through its colours."),
        []() { return qMax(1, qRound(Monitor::locateIntensity() / 2.55)); },
        [](int percent) { Monitor::setLocateIntensity(qRound(percent * 2.55)); }, 100);
    QSpinBox *flashes = new QSpinBox();
    flashes->setRange(1, 10);
    p->addNumber(flashes, QStringLiteral("settingsLocateFlashes"), tr("Flashes"),
        tr("How many times the light flashes."), &Monitor::locateFlashes, &Monitor::setLocateFlashes, 3);

    p->addSection(tr("Effect Scripts"), QStringLiteral("settingsEffects"));
    p->addChoice(QStringLiteral("settingsScriptEditor"), tr("Effect script editor"),
        tr("Where \"New/Edit effect script…\" opens a .js: the built-in editor or your operating system's default "
           "editor for .js files."),
        { { tr("In-app editor"), QStringLiteral("internal") },
          { tr("External editor (system default)"), QStringLiteral("external") } },
        []() {
            return QVariant(QSettings().value(QStringLiteral("effectscript/editor"),
                                              QStringLiteral("internal")).toString());
        },
        [](const QVariant &v) { QSettings().setValue(QStringLiteral("effectscript/editor"), v.toString()); },
        QStringLiteral("internal"));
}

void AppSettings::buildAi()
{
#ifdef QLC_AI_ASSIST
    SettingsPage *p = addPage(QStringLiteral("ai"), tr("AI Assist"));
    p->setObjectName(QStringLiteral("settingsAi"));
    p->setProperty("helpTopic", QStringLiteral("ai-assist.md"));
    p->addSection(tr("AI Assist"), QStringLiteral("settingsAiGroup"));
    AiSettingsPage *ai = new AiSettingsPage();
    p->addRow(QString(), QString(), ai);
    p->addSearchWords(ai, tr("AI Assist assistant provider model endpoint API key MCP server Claude"));
    p->track(ai, []() { return AiSettings::load() != AiSettings(); }, tr("off, and nothing is sent"),
             [ai]() { ai->restoreDefaults(); });
    // It applies as it is changed, like every page.
    auto apply = [ai, p]() {
        ai->apply();
        p->updateMarks();
    };
    for (QCheckBox *box : ai->findChildren<QCheckBox *>())
        connect(box, &QCheckBox::toggled, p, apply);
    for (QComboBox *box : ai->findChildren<QComboBox *>())
        connect(box, &QComboBox::currentIndexChanged, p, apply);
    for (QSpinBox *box : ai->findChildren<QSpinBox *>())
        connect(box, &QSpinBox::editingFinished, p, apply);
    for (QLineEdit *edit : ai->findChildren<QLineEdit *>())
        connect(edit, &QLineEdit::editingFinished, p, apply);
#endif
}

/*****************************************************************************
 * This Computer: what it is and may do, whatever show is open
 *****************************************************************************/

void AppSettings::buildComputer()
{
    SettingsPage *p = page(QStringLiteral("computer"));
    p->setObjectName(QStringLiteral("settingsComputer"));
    p->setProperty("helpTopic", QStringLiteral("settings.md#this-computer"));

    /* The Timeline's click (the transport's Click, a board's CLICK key): a
       short tone on each beat, higher on the downbeat, through the default
       audio output. A sound effect, not an audio engine. */
    p->addSection(tr("Timeline Click"), QStringLiteral("settingsTimelineClick"), QStringLiteral("shows.md"));
    QCheckBox *sound = p->addCheck(QStringLiteral("settingsClickSound"), tr("Play a sound on each beat"),
        tr("When Click is on (the transport's Click, or CLICK on a board), play a short tone on each beat, higher on "
           "the first of a bar. Off, Click only flashes the position display."),
        &TransportClick::soundOn, &TransportClick::setSoundOn, true);
    QSpinBox *volume = new QSpinBox();
    volume->setRange(0, 100);
    volume->setSuffix(QStringLiteral(" %"));
    p->addNumber(volume, QStringLiteral("settingsClickVolume"), tr("Volume"), tr("How loud the click is."),
                 &TransportClick::volume, &TransportClick::setVolume, 70);
    volume->setEnabled(sound->isChecked());
    connect(sound, &QCheckBox::toggled, volume, &QWidget::setEnabled);
}

void AppSettings::buildPerformance()
{
    m_performance = new SystemTuningPage(m_app->doc(), nullptr, SystemTuningPage::LookWhenShown);
    addPage(QStringLiteral("performance"), tr("Performance"), m_performance);
}

void AppSettings::buildNetwork()
{
    SettingsPage *p = addPage(QStringLiteral("network"), tr("Network"));
    p->setObjectName(QStringLiteral("settingsNetwork"));
    p->setProperty("helpTopic", QStringLiteral("settings.md#network"));
    Doc *doc = m_app->doc();
    InputOutputMap *ioMap = doc->inputOutputMap();
    const ShowWebAccess *web = doc->webAccess();

    p->addSection(tr("Networks"), QStringLiteral("settingsNetworkNow"));
    NetworkPicture *picture = new NetworkPicture(doc);
    p->addRow(QString(), QString(), picture, [picture]() { picture->refresh(); });
    p->addSearchWords(picture, tr("routing connected address IP Ethernet Wi-Fi universes what goes where"));
    connect(picture, &NetworkPicture::dmxPressed, this, [this, picture](const QString &network) {
        // A connection that is off is turned on here; else the show's list decides.
        for (const NetworkPicture::Network &n : picture->model().networks)
            if (n.network == network && n.off)
            {
                showPage(QStringLiteral("network"), QStringLiteral("settingsSending"));
                if (QCheckBox *box = m_sendOn->findChild<QCheckBox *>(sendOnName(n.connections.first().iface)))
                    box->setFocus(Qt::OtherFocusReason);
                return;
            }
        showPage(QStringLiteral("shownetwork"));
        m_rigNetworksEdit->setFocus(Qt::OtherFocusReason);
    });
    connect(picture, &NetworkPicture::webPressed, this, [this]() {
        showPage(QStringLiteral("webpages"));
        findChild<QCheckBox *>(QStringLiteral("settingsWebOn"))->setFocus(Qt::OtherFocusReason);
    });
    /* A cable in or out, output held or let go, the server up or down: the
       picture follows while it is looked at. */
    connect(ioMap, &InputOutputMap::transmitGateChanged, picture, &NetworkPicture::refresh);
    connect(web, &ShowWebAccess::settingsChanged, picture, &NetworkPicture::refresh);
    connect(web, &ShowWebAccess::statusChanged, picture, &NetworkPicture::refresh);
    QTimer *look = new QTimer(picture);
    look->setInterval(2000);
    connect(look, &QTimer::timeout, picture, [picture]() {
        if (picture->isVisible())
            picture->refresh();
    });
    look->start();
    m_allowHereButton = p->addButton(QStringLiteral("settingsAllowDmxHere"), tr("DMX is held here"), QString(),
                                     QString(), [this]() { allowDmxHere(); });
    p->addSearchWords(m_allowHereButton, tr("held allow send"));
    p->onLoad(m_allowHereButton, [this]() { updateAllowHereButton(); });
    connect(ioMap, &InputOutputMap::transmitGateChanged, m_allowHereButton,
            [this]() { updateAllowHereButton(); });

    p->addSection(tr("Sending DMX"), QStringLiteral("settingsSending"),
                  QStringLiteral("connections.md#only-transmit-on-the-rig-network"));
    /* The computer says which of its connections send, the show which
       networks it belongs on (the owner, 2026-12-28): both, or nothing goes. */
    m_sendOn = new QWidget();
    m_sendOn->setObjectName(QStringLiteral("settingsSendOn"));
    QVBoxLayout *boxes = new QVBoxLayout(m_sendOn);
    boxes->setContentsMargins(0, 0, 0, 0);
    p->addRow(tr("Send DMX on"),
        tr("The connections of this computer that Art-Net, sACN, OSC and WLED output may go out on, whatever show is "
           "open. Off, nothing is sent there, and the footer says so when output is held for it. USB DMX and MIDI "
           "are not affected."),
        m_sendOn, [this]() { updateSendOn(); });
    p->addSearchWords(m_sendOn, tr("transmit rig network hold Ethernet Wi-Fi interface output only send"));
    p->track(m_sendOn, [ioMap]() { return !ioMap->connectionsOff().isEmpty(); }, tr("on for every connection"),
             [this]() { m_app->setConnectionsOff(QStringList()); });
    connect(ioMap, &InputOutputMap::transmitGateChanged, m_sendOn, [this]() { updateSendOn(); });
    m_transmitAnywayButton = p->addButton(QStringLiteral("settingsTransmitAnyway"),
        tr("Send on any network, until qlcconsole quits"), QString(), QString(),
        [this]() { transmitAnyway(); });
    p->addSearchWords(m_transmitAnywayButton, tr("send anyway transmit anyway wherever"));
    p->addNote(tr("DMX goes out on a connection that is ticked here and is on one of the show's networks (This Show ▸ "
                  "Show Network). A show with no networks set sends on every one that is ticked."));

    buildPhonesWifi(p);

    p->addSection(tr("WLED"), QStringLiteral("settingsWled"));
    p->addCheck(QStringLiteral("settingsWledForceMaxBrightness"),
        tr("Fix on Device sets WLED pixels to full brightness"),
        tr("Off (the default): a WLED's own brightness still scales what this show sends its LEDs. On: Fix on Device "
           "turns on its \"Force max brightness\", so the show's levels go out as sent -- brighter, and more "
           "current."),
        &WledConfigCheck::forceMaxBrightness, &WledConfigCheck::setForceMaxBrightness, false);
}

/** The network the show's output is held off now, that could be let on: one
 *  this computer is on, a universe would go out there, and the show's list
 *  has not got it. Empty: nothing is held, or not for that (Teaching, a
 *  rehearsal, the show's own cable out). */
static QString heldHere(Doc *doc)
{
    const InputOutputMap::TransmitGateStatus st = doc->inputOutputMap()->transmitGateStatus();
    if (st.state != InputOutputMap::TransmitGateStatus::Held || st.teaching)
        return QString();
    const NetworkPicture::Model m = NetworkPicture::read(doc);
    for (const NetworkPicture::Network &n : m.networks)
        if (n.here && !n.shows && !n.off && !n.held.isEmpty())
            return n.network;
    return QString();
}

void AppSettings::updateAllowHereButton()
{
    const QString net = heldHere(m_app->doc());
    page(QStringLiteral("network"))->setAvailable(m_allowHereButton, !net.isEmpty());
    m_allowHereButton->setText(tr("Allow DMX on %1…").arg(net));
    m_allowHereButton->setToolTip(tr("Add this computer's network to the show's (This Show ▸ Show Network), so its "
                                     "output is sent here. Asks first."));
}

void AppSettings::allowDmxHere()
{
    InputOutputMap *ioMap = m_app->doc()->inputOutputMap();
    const QString net = heldHere(m_app->doc());
    if (net.isEmpty()
        || QMessageBox::warning(this, tr("Allow DMX Here"),
               tr("%1 becomes one of this show's networks, and its output is sent there from now on, here and on "
                  "every computer that opens it. On a school's or an office's network that is traffic for everybody "
                  "on it. Allow it?").arg(net),
               QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;
    ioMap->setRigNetworks(ioMap->rigNetworks() << net);
    m_app->doc()->setModified();
    refresh();
}

void AppSettings::buildWebPages()
{
    SettingsPage *p = addPage(QStringLiteral("webpages"), tr("Web Pages"));
    p->setObjectName(QStringLiteral("settingsWebPagesPage"));
    p->setProperty("helpTopic", QStringLiteral("settings.md#web-pages"));
    ShowWebAccess *web = m_app->doc()->webAccess();
    p->addSection(tr("Web Server"), QStringLiteral("settingsWebPages"),
                  QStringLiteral("other-improvements.md#web-access-saved-with-the-show"));
    QCheckBox *on = p->addCheck(QStringLiteral("settingsWebOn"), tr("Start web pages with this show"),
        tr("Opening this show starts the web server: the phones' pages (crew, spotters, Run), the Virtual Console "
           "and Simple Desk in a browser. It turns on by itself when a crew station or a spotter's phone needs it. "
           "Starting qlcconsole with -w overrides it."),
        [web]() { return web->isEnabled(); }, [web](bool yes) { web->setEnabled(yes); }, false);
    p->addSearchWords(on, tr("web access server browser tablet phone"));

    // Who gets the console's own pages, not only a phone's.
    enum { Here = -1 };
    p->addChoice(QStringLiteral("settingsWebReach"), tr("Every page opens on"),
        tr("Where the Virtual Console, Simple Desk and Run pages can be opened from. Whoever opens them can run the "
           "show, and nothing is encrypted: keep them on the show's network. With \"else all\", every network is open "
           "only while this computer isn't on the show's, to try things at home."),
        { { tr("This computer only"), int(Here) },
          { tr("The show's network only"), int(ShowWebAccess::ShowNetworkOnly) },
          { tr("The show's network, else all"), int(ShowWebAccess::ShowNetworkWhenThere) },
          { tr("Every network"), int(ShowWebAccess::AllNetworks) } },
        [web]() { return QVariant(web->network() ? int(web->reach()) : int(Here)); },
        [web](const QVariant &v) {
            if (v.toInt() != Here)
                web->setReach(ShowWebAccess::Reach(v.toInt()));
            web->setNetwork(v.toInt() != Here);
        }, int(Here));
    p->addCheck(QStringLiteral("settingsWebLogin"), tr("People log in"),
        tr("Everyone logs in with an account (Configuration ▸ Users on the web page; the first is made from this "
           "computer). Without it, other devices can look but change nothing."),
        [web]() { return web->login(); }, [web](bool yes) { web->setLogin(yes); }, false);
    QSpinBox *port = new QSpinBox();
    port->setRange(1, 65535);
    port->setGroupSeparatorShown(false);
    p->addNumber(port, QStringLiteral("settingsWebPort"), tr("Port"),
        tr("9999 unless something else on this computer uses it. It is part of every address and QR code."),
        [web]() { return web->port(); }, [web](int v) { web->setPort(v); }, ShowWebAccess::DefaultPort);
    p->addInfo(QStringLiteral("settingsWebNow"), tr("Now"), tr("Whether the pages are being served, and where."),
        [web]() {
            switch (web->state())
            {
            case ShowWebAccess::Running:
                return tr("On, at %1").arg(web->url());
            case ShowWebAccess::CommandLine:
                return tr("On, at %1: started with -w, so the settings here wait").arg(web->url());
            case ShowWebAccess::Failed:
                return web->message().isEmpty() ? tr("Could not start") : web->message();
            case ShowWebAccess::Off:
                break;
            }
            return tr("Off");
        });

    p->addSection(tr("Phones' Network"), QStringLiteral("settingsWebPhones"),
                  QStringLiteral("show-control.md#crew-calls"));
    // Which of this computer's networks the phones are on.
    QComboBox *join = new QComboBox();
    join->setObjectName(QStringLiteral("settingsPhonesJoin"));
    join->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    auto fill = [join, web]() {
        // Never under the user's hand: an open list is left as it is.
        if (join->view() != nullptr && join->view()->isVisible())
            return;
        const QSignalBlocker block(join);
        const QString now = web->crewNetwork();
        join->clear();
        join->addItem(tr("Automatic (the show's network)"), QString());
        for (const ShowWebAccess::Interface &i : ShowWebAccess::networkInterfaces())
        {
            const QString wifi = PhoneWifi::on(i.network).name;
            const QString inside = web->showNetworkOverlapping(i.network);
            join->addItem(QStringLiteral("%1, %2").arg(NetworkPicture::connectionName(i.name, i.ip),
                                                       wifi.isEmpty() ? i.ip : i.ip + tr(", ") + wifi), i.network);
            if (inside.isEmpty() || i.network == now)
                continue;
            // Picked, every page of the console from there would be a phone's.
            const int at = join->count() - 1;
            join->setItemText(at, tr("%1: the show's network, use Automatic").arg(join->itemText(at)));
            if (QStandardItemModel *model = qobject_cast<QStandardItemModel *>(join->model()))
                model->item(at)->setEnabled(false);
        }
        if (!now.isEmpty() && join->findData(now) < 0)
            join->addItem(tr("%1, not on this computer").arg(now), now);
        join->setCurrentIndex(qMax(0, join->findData(now)));
    };
    fill();
    p->addRow(tr("Phones join"),
        tr("The network the crew's, the spotters' and your own phones are on. Every QR code opens this computer's "
           "address there, and says which network to join. On a network that isn't the show's, a phone gets the crew "
           "and spotter pages only. Codes already printed open the old address: print them again after a change."),
        join, fill);
    p->addSearchWords(join, tr("phones' network QR code crew spotters"));
    p->track(join, [web]() { return !web->crewNetwork().isEmpty(); }, tr("Automatic (the show's network)"),
             [this]() { setPhonesNetwork(QString()); });
    connect(join, &QComboBox::activated, this, [this, join]() { setPhonesNetwork(join->currentData().toString()); });
    m_printAgain = p->addNote(tr("QR codes and sheets already printed open the old address. Print them again: "
                                 "This Show ▸ Crew & Phones."), QStringLiteral("settingsPrintAgain"));
    AppUtil::setThemedText(m_printAgain, StateColours::text(StateColours::Warn));
    p->setAvailable(m_printAgain, false);

    QPushButton *itsWifi = p->addButton(QStringLiteral("settingsPhonesWifiOpen"), tr("Its Wi-Fi's name and password"),
        tr("This Computer ▸ Network"),
        tr("For the code on the phone sheets that joins it. Kept on this computer, never in the show."),
        [this]() { showPage(QStringLiteral("network"), QStringLiteral("settingsPhonesWifi")); });
    p->addSearchWords(itsWifi, tr("SSID QR code sheet"));
    connect(web, &ShowWebAccess::settingsChanged, p, &SettingsPage::refresh);
    connect(web, &ShowWebAccess::statusChanged, p, &SettingsPage::refresh);
    p->addNote(tr("The network is saved by its address, so another computer at the same place sends phones there too."));
}

void AppSettings::buildPhonesWifi(SettingsPage *p)
{
    const ShowWebAccess *web = m_app->doc()->webAccess();
    p->addSection(tr("Phones' Wi-Fi"), QStringLiteral("settingsPhonesWifi"),
                  QStringLiteral("show-control.md#crew-calls"));
    // The Wi-Fi's own code on the sheets. Which network the phones are on is the show's.
    auto network = [web]() { return PhoneWifi::networkOf(web); };
    p->addInfo(QStringLiteral("settingsWifiNetwork"), tr("For the network"),
        tr("The network this show sends phones to (This Show ▸ Web Pages ▸ Phones join). Each network keeps its own "
           "Wi-Fi here."),
        [network]() { return network().isEmpty() ? tr("None: this show's phones have no network to join here") : network(); });
    QLineEdit *name = p->addText(QStringLiteral("settingsWifiName"), tr("Wi-Fi name"),
        tr("The Wi-Fi of the network phones join, as phones list it. Printed on every phone sheet with a code that "
           "joins it. Kept on this computer for that network, never in the show."),
        [network]() { return PhoneWifi::on(network()).name; },
        [network](const QString &text) {
            PhoneWifi w = PhoneWifi::on(network());
            w.name = text;
            PhoneWifi::keep(network(), w);
        }, tr("None: a line to write it on"));
    name->setMaxLength(32);
    QLineEdit *password = p->addText(QStringLiteral("settingsWifiPassword"), tr("Wi-Fi password"),
        tr("In the code on the sheet, never in words: whoever scans it joins. Kept on this computer, never in the "
           "show, so a copy of the show handed on doesn't carry it. Empty for a Wi-Fi without one."),
        [network]() { return PhoneWifi::on(network()).password; },
        [network](const QString &text) {
            PhoneWifi w = PhoneWifi::on(network());
            w.password = text;
            PhoneWifi::keep(network(), w);
        });
    password->setMaxLength(63);
    password->setEchoMode(QLineEdit::PasswordEchoOnEdit);
    p->addSearchWords(name, tr("SSID QR code sheet"));
    p->addNote(tr("For a Wi-Fi with one password for everyone. One where each person signs in with their own account "
                  "can't be joined by a code."), QStringLiteral("settingsWifiKind"));
    m_wifiWarning = p->addNote(QString(), QStringLiteral("settingsWifiWarning"));
    AppUtil::setThemedText(m_wifiWarning, StateColours::text(StateColours::Warn));
    // After the fields have been read: what is greyed, and what to be told.
    p->onLoad(m_wifiWarning, [this, p, name, password, network, web]() {
        const PhoneWifi w = PhoneWifi::on(network());
        name->setEnabled(!network().isEmpty());
        password->setEnabled(w.isSet());
        QString say = PhoneWifi::passwordProblem(w.password);
        if (say.isEmpty() && w.isSet() && web->onShowNetwork(QHostAddress::parseSubnet(network()).first.toString()))
            say = tr("The lights are on this network too: whoever has a sheet can join it. A separate Wi-Fi for "
                     "phones keeps them apart.");
        m_wifiWarning->setText(say);
        p->setAvailable(m_wifiWarning, !say.isEmpty());
    });
    connect(name, &QLineEdit::editingFinished, p, &SettingsPage::refresh);
    connect(password, &QLineEdit::editingFinished, p, &SettingsPage::refresh);
    connect(web, &ShowWebAccess::settingsChanged, p, &SettingsPage::refresh);
    connect(web, &ShowWebAccess::statusChanged, p, &SettingsPage::refresh);
}

void AppSettings::setPhonesNetwork(const QString &network)
{
    ShowWebAccess *web = m_app->doc()->webAccess();
    if (network == web->crewNetwork())
        return;
    const QString was = web->qrHost();
    web->setCrewNetwork(network);       // refused: the picker reads the old one again
    if (web->qrHost() != was && web->phonesOn())
        page(QStringLiteral("webpages"))->setAvailable(m_printAgain, true);
    refresh();
}

/** This computer's connections with the addresses each has now, those that
 *  are off and not connected last */
static QList<QPair<QString, QStringList> > connectionsHere(const InputOutputMap *ioMap)
{
    QList<QPair<QString, QStringList> > here;
    auto of = [&here](const QString &iface) -> QStringList & {
        for (QPair<QString, QStringList> &c : here)
            if (c.first == iface)
                return c.second;
        here << qMakePair(iface, QStringList());
        return here.last().second;
    };
    for (const NetworkRoute::LocalAddress &a : NetworkRoute::localAddresses())
        if (!a.ip.isLoopback() && !a.tunnel && !a.iface.isEmpty())      // a VPN is no cable of the room's
            of(a.iface) << a.ip.toString();
    for (const QString &off : ioMap->connectionsOff())
        of(off);
    return here;
}

void AppSettings::updateSendOn()
{
    const InputOutputMap *ioMap = m_app->doc()->inputOutputMap();
    const QList<QPair<QString, QStringList> > here = connectionsHere(ioMap);
    QStringList want, have;
    for (const QPair<QString, QStringList> &c : here)
        want << (c.second.isEmpty() ? tr("%1, not connected now").arg(c.first)
                                    : QStringLiteral("%1, %2").arg(NetworkPicture::connectionName(c.first, c.second.first()),
                                                                   c.second.join(QStringLiteral(", "))));
    if (want.isEmpty())
        want << tr("This computer isn't on a network.");
    for (const QWidget *w : m_sendOn->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
        have << w->property("said").toString();
    if (want != have)
    {
        for (QWidget *w : m_sendOn->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
        {
            // One of them may be the one just clicked.
            m_sendOn->layout()->removeWidget(w);
            w->hide();
            w->setParent(nullptr);
            w->deleteLater();
        }
        for (int i = 0; i < want.size(); ++i)
        {
            QWidget *w = nullptr;
            if (here.isEmpty())
                w = new QLabel(want.at(i), m_sendOn);
            else
            {
                const QString iface = here.at(i).first;
                QCheckBox *box = new QCheckBox(want.at(i), m_sendOn);
                box->setObjectName(sendOnName(iface));
                box->setAccessibleName(tr("Send DMX on %1").arg(want.at(i)));
                connect(box, &QCheckBox::clicked, this, [this, iface](bool on) { sendOn(iface, on); });
                w = box;
            }
            w->setProperty("said", want.at(i));
            m_sendOn->layout()->addWidget(w);
            w->show();
        }
    }
    for (const QPair<QString, QStringList> &c : here)
        m_sendOn->findChild<QCheckBox *>(sendOnName(c.first))->setChecked(!ioMap->connectionsOff().contains(c.first));
    page(QStringLiteral("network"))->updateMarks();
}

void AppSettings::sendOn(const QString &iface, bool on)
{
    Doc *doc = m_app->doc();
    /* A slip here takes the lights out: asked first while the show runs. */
    if (!on && doc->mode() == Doc::Operate)
    {
        QList<int> live;
        QString name = iface;
        for (const NetworkPicture::Network &n : NetworkPicture::read(doc).networks)
            for (const NetworkPicture::Connection &c : n.connections)
                if (c.iface == iface)
                {
                    live << n.sending;
                    name = c.name;
                }
        if (!live.isEmpty()
            && QMessageBox::warning(this, tr("Stop Sending DMX"),
                   tr("The show is running. Going out on %2 now: %1.\n\nOff, nothing more is sent there. Turn it off?")
                       .arg(NetworkPicture::universesText(live), name),
                   QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        {
            updateSendOn();
            return;
        }
    }
    QStringList off = doc->inputOutputMap()->connectionsOff();
    off.removeAll(iface);
    if (!on)
        off << iface;
    m_app->setConnectionsOff(off);
    refresh();
}

void AppSettings::updateTransmitAnywayButton()
{
    const InputOutputMap *ioMap = m_app->doc()->inputOutputMap();
    QString tip;
    if (ioMap->transmitOverride())
    {
        m_transmitAnywayButton->setText(tr("Check the Network Again"));
        tip = tr("End \"Send Anyway\": hold network output that is not on one of the show's networks again.");
        m_transmitAnywayButton->setEnabled(true);
    }
    else
    {
        m_transmitAnywayButton->setText(tr("Send Anyway…"));
        tip = tr("Send network output wherever this computer is connected, until qlcconsole quits or another show is "
                 "opened. Asks first; never saved. A connection that is off stays off. Greyed while the show has no "
                 "networks set.");
        m_transmitAnywayButton->setEnabled(ioMap->rigGateActive());
    }
    m_transmitAnywayButton->setToolTip(tip);
    m_transmitAnywayButton->parentWidget()->setToolTip(tip);
}

void AppSettings::transmitAnyway()
{
    InputOutputMap *ioMap = m_app->doc()->inputOutputMap();
    if (ioMap->transmitOverride())
        ioMap->setTransmitOverride(false);
    else
    {
        const InputOutputMap::TransmitGateStatus st = ioMap->transmitGateStatus();
        const QMessageBox::StandardButton answer = QMessageBox::warning(this,
            tr("Send Anyway"),
            tr("This computer is connected to: %1.\n\n"
               "The show's networks are: %2.\n\n"
               "Sending anyway puts this show's Art-Net, sACN and WLED output on whatever network this computer is "
               "on -- broadcasts included -- until qlcconsole quits or another show is opened. Send anyway?")
                .arg(st.connected.isEmpty() ? tr("no network") : st.connected.join(QStringLiteral(", ")),
                     st.networks.join(QStringLiteral(", "))),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes)
            return;
        ioMap->setTransmitOverride(true);
    }
    refresh();
}

void AppSettings::buildSurfaces()
{
    SettingsPage *p = addPage(QStringLiteral("surfaces"), tr("Control Surfaces"));
    p->setObjectName(QStringLiteral("settingsSurfaces"));
    p->setProperty("helpTopic", QStringLiteral("control-surfaces.md"));

    p->addSection(tr("Safety"), QStringLiteral("settingsSurfaceSafety"),
                  QStringLiteral("control-surfaces.md#a-blackout-key"));
    /* The Blackout key guard (board Q369; BlackoutKeyGuard): every board key
       that turns Blackout on or off, held for a second where it says. The
       emergency stop is not Blackout: it is never held. */
    SettingsPage::Choices modes;
    for (BlackoutKeyGuard::Mode m : { BlackoutKeyGuard::GuardedInOperate, BlackoutKeyGuard::AlwaysGuarded,
                                      BlackoutKeyGuard::NeverGuarded })
        modes << qMakePair(BlackoutKeyGuard::modeName(m), QVariant(int(m)));
    QComboBox *guard = p->addChoice(QStringLiteral("settingsBlackoutKeyGuard"), tr("Blackout key guard"),
        tr("A board key that turns Blackout on or off (a Blackout job, the PMJ's O, a Virtual Console Blackout "
           "button played from a board). Guarded, a press only arms it: hold the key for 1 s and the footer shows it "
           "arming; let go sooner and nothing changes. Guarded in Operate only (the default): held while the show "
           "runs, one press while you build in Design. The emergency stop and the Blackout button on the screen act "
           "at once, whatever this says."),
        modes, []() { return QVariant(App::blackoutKeyGuard()); },
        [this](const QVariant &v) { m_app->setBlackoutKeyGuard(v.toInt()); }, int(BlackoutKeyGuard::GuardedInOperate));
    guard->setProperty("helpTopic", QStringLiteral("control-surfaces.md#a-blackout-key"));

    p->addSection(tr("Boards"), QStringLiteral("settingsBoards"));
    p->addButton(QStringLiteral("settingsOpenControlSurfaces"), tr("The boards here, and what each key and fader does"),
        tr("Control Surfaces…"), tr("The same window as Control ▸ Control Surfaces…."), [this]() {
            ControlSurfacesWindow::open(m_app->doc(), m_app);
            accept();                   // it is worked with beside the console, not under this window
        });
}

void AppSettings::buildUpdates()
{
    SettingsPage *p = addPage(QStringLiteral("updates"), tr("Updates & Security"));
    p->setObjectName(QStringLiteral("settingsUpdatesAndSecurity"));
    p->setProperty("helpTopic", QStringLiteral("settings.md#updates--security"));

    // GitHub Releases. IT can turn it off for every account
    // (UpdateChecker::isDisabledByPolicy()); then this says so.
    QGroupBox *updates = p->addSection(tr("Software Update"), QStringLiteral("settingsUpdates"),
                                       QStringLiteral("updates.md"));
    QCheckBox *check = p->addCheck(QStringLiteral("settingsUpdateCheck"), tr("Check for updates"),
        tr("At launch, and once a night when not in Operate. Asks GitHub's list of qlcconsole releases: nothing is "
           "sent about this computer or the show."),
        &UpdateChecker::checkEnabled, &UpdateChecker::setCheckEnabled, true);
    QComboBox *channel = p->addChoice(QStringLiteral("settingsUpdateChannel"), tr("Channel"),
        tr("Beta gets the stable releases too."),
        { { tr("Stable"), int(UpdateChecker::Stable) },
          { tr("Beta (stable releases too)"), int(UpdateChecker::PreRelease) } },
        []() { return QVariant(int(UpdateChecker::channel())); },
        [](const QVariant &v) { UpdateChecker::setChannel(UpdateChecker::Channel(v.toInt())); },
        int(UpdateChecker::defaultChannel()));
    QCheckBox *install = p->addCheck(QStringLiteral("settingsUpdateAuto"), tr("Install updates automatically"),
        tr("Download and check an update in the background, and install it the next time you quit qlcconsole -- never "
           "during a show. Off: the footer says an update is there and you choose."),
        &UpdateChecker::autoInstall, &UpdateChecker::setAutoInstall, false);
    for (QWidget *w : { static_cast<QWidget *>(channel), static_cast<QWidget *>(install) })
    {
        w->setEnabled(check->isChecked());
        connect(check, &QCheckBox::toggled, w, &QWidget::setEnabled);
    }

    /* The show hold (a lockout while the show is finalised and run): not
       under "Check for updates" -- it also stops an install found by hand
       or staged before the hold. */
    auto held = []() {
        const QDate until = UpdateChecker::holdUntil();
        return until.isValid() && until >= QDate::currentDate();
    };
    const QString holdTip = tr("From the final rehearsals to the last performance: between these dates (both "
                               "included) qlcconsole does not look for, download or install an update, whatever is "
                               "set above. Help ▸ Check for Updates… still shows what is out.");
    QCheckBox *hold = p->addCheck(QStringLiteral("settingsUpdateHold"), tr("Hold updates for a show"), holdTip, held,
        [this](bool on) {
            if (on)
                applyUpdateHold();
            else
                UpdateChecker::setHold(QDate(), QDate());
        }, false);
    QWidget *dates = new QWidget();
    dates->setObjectName(QStringLiteral("settingsUpdateHoldDates"));
    QHBoxLayout *row = new QHBoxLayout(dates);
    row->setContentsMargins(0, 0, 0, 0);
    const QDate today = QDate::currentDate();
    const bool on = held();
    const QDate from = on && UpdateChecker::holdFrom().isValid() ? UpdateChecker::holdFrom() : today;
    m_updateHoldFrom = new QDateEdit(from, dates);
    m_updateHoldFrom->setObjectName(QStringLiteral("settingsUpdateHoldFrom"));
    m_updateHoldFrom->setAccessibleName(tr("Hold updates from"));
    m_updateHoldFrom->setCalendarPopup(true);
    row->addWidget(m_updateHoldFrom);
    row->addWidget(new QLabel(tr("to"), dates));
    m_updateHoldUntil = new QDateEdit(on ? UpdateChecker::holdUntil() : today.addDays(28), dates);
    m_updateHoldUntil->setObjectName(QStringLiteral("settingsUpdateHoldUntil"));
    m_updateHoldUntil->setAccessibleName(tr("Hold updates until"));
    m_updateHoldUntil->setCalendarPopup(true);
    m_updateHoldUntil->setMinimumDate(from);            // the end never before the start
    row->addWidget(m_updateHoldUntil);
    p->addRow(tr("From"), holdTip, dates);
    connect(m_updateHoldFrom, &QDateEdit::dateChanged, m_updateHoldUntil, &QDateEdit::setMinimumDate);
    for (QDateEdit *d : { m_updateHoldFrom, m_updateHoldUntil })
    {
        d->setEnabled(on);
        d->setKeyboardTracking(false);
        connect(hold, &QCheckBox::toggled, d, &QWidget::setEnabled);
        connect(d, &QDateEdit::dateChanged, this, [this, hold]() {
            if (hold->isChecked())
                applyUpdateHold();
        });
    }
    if (UpdateChecker::isDisabledByPolicy())
    {
        p->addNote(tr("Turned off for this computer by its administrator."), QStringLiteral("settingsUpdatePolicy"));
        updates->setEnabled(false);
    }

    /* A show is data: a Script's systemcommand runs a program here only when
       the operator says so (RC8). Never for a show from web access. */
    p->addSection(tr("Scripts"), QStringLiteral("settingsScripts"), QStringLiteral("troubleshooting.md#security"));
    p->addCheck(QStringLiteral("settingsAllowScriptPrograms"), tr("Let scripts run programs on this computer"),
        tr("A Script's systemcommand line starts a program on this computer. Off: the line is skipped and the footer "
           "says so. Turn on only for shows you trust: a show's script can run any program you can. A show loaded "
           "over web access never runs programs, even with this on."),
        &Script::programsAllowed, &Script::setProgramsAllowed, false);
}

void AppSettings::applyUpdateHold()
{
    if (!UpdateChecker::isDisabledByPolicy())
        UpdateChecker::setHold(m_updateHoldFrom->date(), m_updateHoldUntil->date());
}

/*****************************************************************************
 * This Show: saved in the show, and goes where it goes
 *****************************************************************************/

void AppSettings::buildShow()
{
    SettingsPage *p = page(QStringLiteral("show"));
    p->setObjectName(QStringLiteral("settingsShow"));
    p->setProperty("helpTopic", QStringLiteral("settings.md#this-show"));

    p->addSection(tr("GO"), QStringLiteral("settingsGo"), QStringLiteral("show-control.md#two-gos-at-once"));
    /* The double-GO guard (board Q233; its rules at ShowControl::run()):
       two GOs on one cue list a moment apart -- the laptop and the pad, the
       phone, the same key twice -- and only the first plays. */
    QDoubleSpinBox *guard = new QDoubleSpinBox();
    guard->setProperty("helpTopic", QStringLiteral("show-control.md#two-gos-at-once"));
    guard->setRange(0.0, ShowControl::maxGoGuardMs() / 1000.0);
    guard->setDecimals(1);
    guard->setSingleStep(0.1);
    guard->setSuffix(tr(" s"));
    guard->setSpecialValueText(tr("Off"));
    p->addNumber(guard, QStringLiteral("settingsGoGuard"), tr("Double-GO guard"),
        tr("A second GO, Back, Sub GO, Sub Back or Stop on the same cue list within this long of one that played is "
           "held, from any source: the laptop, the pad, the phone, the VC, OSC. The Run tab, the footer, the phone "
           "and the pad say whose was taken. To catch up, keep pressing GO: the third press and each one after it "
           "go through. Emergency stop and Blackout are never held. Off turns it off."),
        [this]() { return m_app->doc()->showControl()->goGuardMs() / 1000.0; },
        [this](double seconds) {
            m_app->doc()->showControl()->setShowGoGuardMs(qRound(seconds * 1000.0));
            m_app->doc()->setModified();
            page(QStringLiteral("show"))->refresh();
        },
        ShowControl::defaultGoGuardMs() / 1000.0);
    // Said only where the show would not play as it does on the next computer.
    QLabel *whose = p->addNote(tr("This show was saved before it kept its own guard, so it uses this computer's. "
                                  "Change it to keep it in the show."), QStringLiteral("settingsGoGuardWhose"));
    p->onLoad(whose, [this, p, whose]() {
        const ShowControl *sc = m_app->doc()->showControl();
        p->setAvailable(whose, sc->goGuardFromComputer() && sc->goGuardMs() != ShowControl::defaultGoGuardMs());
    });
}

void AppSettings::buildOperate()
{
    SettingsPage *p = addPage(QStringLiteral("operate"), tr("Operate & PIN"));
    p->setObjectName(QStringLiteral("settingsOperate"));
    p->setProperty("helpTopic", QStringLiteral("settings.md#operate--pin"));
    ShowOperate *op = m_app->doc()->operateSettings();

    p->addSection(tr("Operate"), QStringLiteral("settingsOperateGroup"));
    p->addCheck(QStringLiteral("showSettingsOpenInOperate"), tr("Open this show in Operate"),
        tr("Opening the show goes straight to Operate, as the -p command-line option does, so the show is ready to "
           "run."),
        [op]() { return op->openInOperate(); }, [op](bool on) { op->setOpenInOperate(on); }, false);
    QCheckBox *lock = p->addCheck(QStringLiteral("showSettingsLockDesign"),
        tr("Going back to Design asks for the PIN"),
        tr("Off unless you tick it. With a PIN set, the show then stays in Operate until the PIN is given, and Live "
           "Edit is off. Phones and Teaching mode ask for the PIN either way. Greyed while the show has no PIN."),
        [op]() { return op->lockDesignSetting(); }, [op](bool on) { op->setLockDesign(on); }, false);

    p->addSection(tr("PIN"), QStringLiteral("settingsPin"));
    p->addInfo(QStringLiteral("showSettingsPinText"), tr("This show"),
        tr("One PIN for the show. It keeps curious hands off: phones ask for it, and so does turning Teaching mode "
           "off, letting real output through or unlocking the show's connections and fixtures."),
        [op]() { return op->hasPin() ? tr("A PIN is set.") : tr("No PIN: anyone can change these settings."); });
    QPushButton *set = p->addButton(QStringLiteral("showSettingsSetPin"), tr("The PIN, 4 to 8 digits"), QString(),
        tr("Changing the PIN asks for the one it has now."),
        [this, p]() {
            if (ShowSettingsDialog::changeShowPin(m_app->doc(), this, &m_pinsSetHere))
                p->refresh();
        });
    QPushButton *remove = p->addButton(QStringLiteral("showSettingsRemovePin"), tr("Take the PIN off the show"),
        tr("Remove PIN…"), tr("Asks for the PIN. Greyed while the show has none."), [this, p]() {
            QString why;
            if (!ShowSettingsDialog::removeShowPin(m_app->doc(), this, m_pinsSetHere, &why) && !why.isEmpty())
                QMessageBox::warning(this, tr("Remove PIN"), why);
            p->refresh();
        });
    p->onLoad(set, [op, set, remove, lock]() {
        set->setText(op->hasPin() ? tr("Change PIN…") : tr("Set PIN…"));
        remove->setEnabled(op->hasPin());
        lock->setEnabled(op->hasPin());
    });
    p->addNote(tr("Not a lock against someone who can edit the show file. Keep a copy without the PIN."));
}

void AppSettings::buildOutput()
{
    SettingsPage *p = addPage(QStringLiteral("output"), tr("Output"));
    p->setObjectName(QStringLiteral("settingsOutputPage"));
    p->setProperty("helpTopic", QStringLiteral("other-improvements.md#auto-open-shutters"));

    p->addSection(tr("Lights"), QStringLiteral("settingsOutput"));
    QCheckBox *open = p->addCheck(QStringLiteral("settingsAutoOpenShutters"),
        tr("Open the shutter when a light is given a level"),
        tr("A light given a level by a look, a cue or a slider, whose shutter nothing sets, has its shutter opened "
           "-- so a spot whose shutter rests closed lights from a dimmer look alone, like a lighting console's "
           "auto-open. A shutter look (Closed, Strobe...) always wins, and a light with no level is left alone. Off: a "
           "closed shutter stays closed until a look opens it (Shutter → Open), as in QLC+. A show saved by QLC+ opens "
           "with it off, sending what QLC+ sends."),
        [this]() { return m_app->doc()->shutterAutoOpen()->isEnabled(); },
        [this](bool on) { m_app->doc()->shutterAutoOpen()->setEnabled(on); }, true);
    p->addSearchWords(open, tr("auto-open shutters"));
    // Output rules: when the "On when not in use" relays and lights come on.
    p->addChoice(QStringLiteral("settingsOnAtOpenWhen"), tr("\"On when not in use\" fixtures come on"),
        tr("Power relays and house or work lights set to \"On when not in use\" (Output Rules…) go to full whenever "
           "nothing in the show sets them -- from the first switch to Operate (the safer choice), or as soon as the "
           "show is open. Choosing the second turns them on now."),
        { { tr("When you switch to Operate"), int(OutputRuleKeeper::OnAtOperate) },
          { tr("When the show opens"), int(OutputRuleKeeper::OnAtShowOpen) } },
        [this]() { return QVariant(int(m_app->doc()->outputRuleKeeper()->onAtOpenWhen())); },
        [this](const QVariant &v) {
            m_app->doc()->outputRuleKeeper()->setOnAtOpenWhen(OutputRuleKeeper::OnAtOpenWhen(v.toInt()));
        }, int(OutputRuleKeeper::OnAtOperate));
}

void AppSettings::buildShowNetwork()
{
    SettingsPage *p = addPage(QStringLiteral("shownetwork"), tr("Show Network"));
    p->setObjectName(QStringLiteral("settingsShowNetwork"));
    p->setProperty("helpTopic", QStringLiteral("connections.md#only-transmit-on-the-rig-network"));
    InputOutputMap *ioMap = m_app->doc()->inputOutputMap();

    p->addSection(tr("Networks This Show May Send On"), QStringLiteral("settingsRigNetwork"));
    m_rigNetworksTaken = ioMap->rigNetworks().join(QStringLiteral(", "));
    m_rigNetworksEdit = new QLineEdit(m_rigNetworksTaken);
    m_rigNetworksEdit->setObjectName(QStringLiteral("settingsRigNetworks"));
    m_rigNetworksEdit->setMinimumWidth(m_rigNetworksEdit->fontMetrics().averageCharWidth() * 34);
    const QStringList suggested = ioMap->suggestedRigNetworks();
    m_rigNetworksEdit->setPlaceholderText(suggested.isEmpty()
        ? tr("e.g. 172.18.0.0/20")
        : tr("e.g. %1 (from this show's patches)").arg(suggested.join(QStringLiteral(", "))));
    p->addRow(tr("Networks"),
        tr("The IPv4 networks this show's Art-Net, sACN (E1.31), OSC and WLED output belongs on, e.g. 172.18.0.0/20 "
           "-- several, one for each place it plays, separated by commas."),
        m_rigNetworksEdit, [this, ioMap]() {
            // Allow DMX on… adds to them too; half typed, they are left alone.
            if (m_rigNetworksEdit->text() != m_rigNetworksTaken)
                return;
            m_rigNetworksTaken = ioMap->rigNetworks().join(QStringLiteral(", "));
            m_rigNetworksEdit->setText(m_rigNetworksTaken);
        });
    p->addSearchWords(m_rigNetworksEdit, tr("rig networks address IP"));
    m_rigNetworksError = p->addNote(QString(), QStringLiteral("settingsRigNetworksError"));
    AppUtil::setThemedText(m_rigNetworksError, QColor(0xe6, 0x00, 0x00));
    p->setAvailable(m_rigNetworksError, false);
    if (ioMap->rigNetworks().isEmpty() && suggested.isEmpty() == false)
        // Offered, never written by itself: the operator says yes.
        p->addButton(QStringLiteral("settingsRigUseSuggested"), tr("The networks its patches were saved with"),
            tr("Use These"), tr("Fill in the networks this show's patches were saved with: %1")
                                 .arg(suggested.join(QStringLiteral(", "))),
            [this, suggested]() {
                m_rigNetworksEdit->setText(suggested.join(QStringLiteral(", ")));
                applyRigNetworks();
            });
    p->addInfo(QStringLiteral("settingsShowNetworkHere"), tr("This computer is on"),
        tr("The networks this computer is on now, and its address on each."), [ioMap]() {
            const QStringList on = ioMap->transmitGateStatus().connected;
            return on.isEmpty() ? tr("No network") : on.join(QLatin1Char('\n'));
        });
    p->addNote(tr("A show patched for another network still opens and edits here. Nothing is sent until a network "
                  "this computer is on is in the list. Which of this computer's connections send is This Computer ▸ "
                  "Network."));
    connect(m_rigNetworksEdit, &QLineEdit::textChanged, this, [this]() { validateRigNetworks(); });
    connect(m_rigNetworksEdit, &QLineEdit::editingFinished, this, [this]() { applyRigNetworks(); });
}

bool AppSettings::validateRigNetworks()
{
    QStringList bad, why;
    RigNetwork::parseList(m_rigNetworksEdit->text(), &bad, &why);
    QStringList lines;
    for (int i = 0; i < bad.count(); i++)
        lines << tr("%1: %2").arg(bad.at(i), why.value(i));
    if (!lines.isEmpty())
        lines << tr("The show keeps the networks it had until this is put right.");
    m_rigNetworksError->setText(lines.join(QLatin1Char('\n')));
    page(QStringLiteral("shownetwork"))->setAvailable(m_rigNetworksError, !lines.isEmpty());
    return lines.isEmpty();
}

void AppSettings::applyRigNetworks()
{
    /* Nothing typed: nothing to take. The text could be older than the
       show's own list, and writing it back would hold output again. */
    if (m_rigNetworksEdit->text() == m_rigNetworksTaken || !validateRigNetworks())
        return;
    m_rigNetworksTaken = m_rigNetworksEdit->text();
    Doc *doc = m_app->doc();
    const QStringList nets = RigNetwork::parseList(m_rigNetworksEdit->text());
    if (nets == doc->inputOutputMap()->rigNetworks())
        return;
    doc->inputOutputMap()->setRigNetworks(nets);
    doc->setModified();
    refresh();
}

void AppSettings::buildHazards()
{
    SettingsPage *p = addPage(QStringLiteral("hazards"), tr("Hazards"));
    p->setObjectName(QStringLiteral("settingsHazards"));
    p->setProperty("helpTopic", QStringLiteral("fixture-manager.md#spotters"));
    OutputRuleKeeper *k = m_app->doc()->outputRuleKeeper();

    /* Who holds what is one plan, taken whole or not at all, and a change to
       it disarms every hazard: it stays in its own window, with OK and
       Cancel. This page says how it stands. */
    p->addSection(tr("Who Watches What"), QStringLiteral("settingsHazardsGroup"));
    p->addInfo(QStringLiteral("settingsHazardList"), tr("Hazards in this show"), QString(), [this, k]() {
        QStringList names;
        for (quint32 id : k->hazards())
            if (const Fixture *f = m_app->doc()->fixture(id))
                names << QStringLiteral("%1: %2").arg(f->name(), k->spotterNames(k->spottersOf(id)));
        return names.isEmpty() ? tr("None") : names.join(QLatin1Char('\n'));
    });
    p->addInfo(QStringLiteral("settingsSpotterList"), tr("Spotters"), QString(), [k]() {
        QStringList names;
        for (const OutputRuleKeeper::Spotter &s : k->spotterPeople())
            names << s.name;
        return names.isEmpty() ? tr("The board operator only") : names.join(QStringLiteral(", "));
    });
    p->addInfo(QStringLiteral("settingsSpotterPhones"), tr("Spotters use their phones"), QString(),
               [k]() { return k->spotterPhones() ? tr("Yes") : tr("No"); });
    QPushButton *edit = p->addButton(QStringLiteral("settingsEditHazards"), tr("Spotters, who holds what, and phones"),
        tr("Edit…"), tr("Taken together on OK: a change of who holds what disarms every hazard. To read only in "
                        "Operate."),
        [this]() {
            m_app->openShowSettings(ShowSettingsDialog::Hazards, this);
            refresh();
        });
    p->setUsableReadOnly(edit);
}

void AppSettings::buildCrew()
{
    SettingsPage *p = addPage(QStringLiteral("crew"), tr("Crew & Phones"));
    p->setObjectName(QStringLiteral("settingsCrew"));
    p->setProperty("helpTopic", QStringLiteral("show-control.md#crew-calls"));
    Doc *doc = m_app->doc();
    ShowOperate *op = doc->operateSettings();

    p->addSection(tr("Phones"), QStringLiteral("settingsPhones"));
    QCheckBox *go = p->addCheck(QStringLiteral("showSettingsRemoteGo"), tr("Allow GO from the phone Run page"),
        tr("Web access serves a Run page (address/run) with GO, Back and Stop for a phone or tablet. With a PIN set, "
           "the page asks for it once per session. Companion (a Stream Deck) uses the same commands and follows this "
           "switch too; only its ALL OFF works with it off."),
        [op]() { return op->remoteGo(); }, [op](bool on) { op->setRemoteGo(on); }, false);
    p->addSearchWords(go, tr("web access remote Stream Deck Companion tablet"));
    p->addInfo(QStringLiteral("settingsPhonesNetwork"), tr("Phones join"),
        tr("The network every QR code opens on, and its Wi-Fi."), [doc]() {
            const ShowWebAccess *web = doc->webAccess();
            if (!web->isEnabled())
                return tr("Web pages are off");
            const QString net = PhoneWifi::networkOf(web);
            const PhoneWifi wifi = PhoneWifi::on(net);
            return net.isEmpty() ? tr("No network") : wifi.isSet() ? tr("%1 (%2)").arg(wifi.name, net) : net;
        });
    QPushButton *where = p->addButton(QStringLiteral("settingsPhonesNetworkOpen"),
        tr("The web pages, and the network phones join"), tr("This Show ▸ Web Pages"),
        tr("Turn the web pages on or off, say who can open them, and pick the network phones join."),
        [this]() { showPage(QStringLiteral("webpages")); });
    p->setUsableReadOnly(where);

    p->addSection(tr("Crew Stations"), QStringLiteral("settingsStations"));
    p->addInfo(QStringLiteral("settingsStationList"), tr("Stations"),
        tr("Each station (the fly rail, a deck) gets its own page of calls on a phone."), [doc]() {
            QStringList names;
            for (const CrewCalls::Station &s : doc->crewCalls()->stations())
                names << s.name;
            return names.isEmpty() ? tr("None yet") : names.join(QStringLiteral(", "));
        });
    p->addInfo(QStringLiteral("settingsCrewPin"), tr("Crew PIN"),
        tr("The crew's own, apart from the show's: a phone sees nothing until one is set."),
        [doc]() { return doc->crewCalls()->hasPin() ? tr("Set") : tr("Not set"); });
    QPushButton *edit = p->addButton(QStringLiteral("settingsEditCrew"), tr("Stations, their QR codes and sheets"),
        tr("Edit…"), tr("Add stations, set the crew PIN, show and print the QR codes. To read only in Operate."),
        [this]() {
            m_app->openShowSettings(ShowSettingsDialog::Crew, this);
            refresh();
        });
    p->setUsableReadOnly(edit);
}

void AppSettings::buildTeaching()
{
    SettingsPage *p = addPage(QStringLiteral("teaching"), tr("Teaching"));
    p->setObjectName(QStringLiteral("settingsTeaching"));
    p->setProperty("helpTopic", QStringLiteral("teaching.md"));
    Doc *doc = m_app->doc();
    TeachingSettings *teach = doc->teachingSettings();
    typedef ShowSettingsDialog::TeachingFlag Flag;
    // Turning it off, or loosening what it holds, asks for the show's PIN.
    auto set = [this, doc](Flag flag, bool on) { ShowSettingsDialog::setTeachingFlag(doc, this, flag, on); };

    p->addSection(tr("Teaching Mode"), QStringLiteral("settingsTeachingGroup"));
    p->addCheck(QStringLiteral("showSettingsTeaching"), tr("Teaching mode"),
        tr("A show handed to students: the scramble practice is on, real network output is held, and running the show "
           "says it is a teaching show. Turning it on sets the show to the Student level."),
        [teach]() { return teach->enabled(); }, [set](bool on) { set(Flag::TeachingOn, on); }, false);
    const QList<QWidget *> held = {
        p->addCheck(QStringLiteral("showSettingsAllowOutput"), tr("Let real output through (instructor)"),
            tr("Teaching mode holds Art-Net, sACN and other network output so a student copy cannot reach the school "
               "network. Tick this to send it."),
            [teach]() { return teach->allowOutput(); }, [set](bool on) { set(Flag::AllowOutput, on); }, false),
        p->addCheck(QStringLiteral("showSettingsAllowShowControl"),
            tr("Let show control out to QLab, OSC and MSC (instructor)"),
            tr("Teaching mode holds the cue triggers a GO sends to QLab, OSC and MSC, so a student copy cannot fire a "
               "real show. Tick this to send them."),
            [teach]() { return teach->allowShowControl(); }, [set](bool on) { set(Flag::AllowShowControl, on); }, false),
        p->addCheck(QStringLiteral("showSettingsHoldBlindControl"),
            tr("Hold show control out while Blind is on (instructor)"),
            tr("Off: a GO sends its show control out in Blind too, as in any show. On: nothing is sent while Blind is "
               "on."),
            [teach]() { return teach->holdShowControlInBlind(); }, [set](bool on) { set(Flag::HoldInBlind, on); }, false),
        p->addCheck(QStringLiteral("showSettingsTipsForStudents"), tr("Tips for students (instructor)"),
            tr("Tips in the footer show in this show on any computer, even where they are turned off, and a student "
               "can't turn them off. Each class's copy gets its tips fresh."),
            [teach]() { return teach->tipsForStudents(); }, [set](bool on) { set(Flag::TipsForStudents, on); }, false),
        p->addText(QStringLiteral("showSettingsLesson"), tr("Lesson"), tr("The lesson's number, said to the students."),
            [teach]() { return teach->lesson(); }, [teach](const QString &t) { teach->setLesson(t, teach->link()); },
            tr("3.6")),
        p->addText(QStringLiteral("showSettingsLink"), tr("Handout link"),
            tr("The page of the lesson's handout, opened from the footer's Teaching chip."),
            [teach]() { return teach->link(); }, [teach](const QString &t) { teach->setLesson(teach->lesson(), t); },
            tr("Page of the lesson handout (a web address)")) };

    p->addSection(tr("Handout"), QStringLiteral("settingsHandout"));
    p->addButton(QStringLiteral("showSettingsHandout"), tr("A copy of this show for students"),
        tr("Make Student Handout…"),
        tr("Save a copy of this show for students, with Teaching mode on. This show is left as it is."),
        [this]() {
            commitPages();
            m_app->makeStudentHandout(this);
        });
    QPushButton *reset = p->addButton(QStringLiteral("showSettingsReset"), tr("Back to the way it was handed out"),
        tr("Reset to Handout…"),
        tr("Put this show back to the way Make Student Handout wrote it: the students' changes go. Asks for the PIN "
           "when there is one. Only a show made as a handout carries that state."),
        [this]() {
            if (!ShowSettingsDialog::confirmResetToHandout(m_app->doc(), this))
                return;
            // The show, and these settings with it, are replaced: once this window has closed.
            QTimer::singleShot(0, m_app, &App::resetToHandout);
            reject();
        });
    p->onLoad(reset, [teach, reset, held]() {
        for (QWidget *w : held)
            w->setEnabled(teach->enabled());
        reset->setEnabled(teach->enabled() && teach->hasHandoutSnapshot());
    });
}

void AppSettings::buildTabs()
{
    SettingsPage *p = addPage(QStringLiteral("tabs"), tr("Tabs & Features"));
    p->setObjectName(QStringLiteral("settingsTabsAndFeatures"));
    p->setProperty("helpTopic", QStringLiteral("getting-started.md#views"));

    p->addSection(tr("Tabs in This Show"), QStringLiteral("settingsShowTabs"));
    p->addInfo(QStringLiteral("settingsTabsShown"), tr("Shown"),
        tr("The tabs this show has, in their order. A show with tabs of its own is Custom in View ▸ Workspace."),
        [this]() { return m_app->tabsShown().join(QStringLiteral(", ")); });
    p->addButton(QStringLiteral("settingsChooseTabs"), tr("Which tabs, and their order"), tr("Custom…"),
        tr("The same window as View ▸ Workspace ▸ Custom…"), [this]() {
            m_app->chooseCustomWorkspace();
            refresh();
        });

    /* The features (board Q293): one off is put away -- its chip, menu items
       and pages -- and its data kept; on again, back as it was. */
    p->addSection(tr("Features in This Show"), QStringLiteral("settingsFeatures"));
    for (int f = 0; f < ShowFeatures::FeatureCount; ++f)
    {
        const ShowFeatures::Feature feature = ShowFeatures::Feature(f);
        p->addCheck(QStringLiteral("settingsFeature%1").arg(ShowFeatures::key(feature)), ShowFeatures::label(feature),
            ShowFeatures::description(feature), [feature]() { return ShowFeatures::isOn(feature); },
            [this, feature](bool on) {
                QSet<int> off = ShowFeatures::instance()->offSet();
                if (on)
                    off.remove(int(feature));
                else
                    off.insert(int(feature));
                m_app->setFeaturesOff(off, this);
            }, [feature]() { return ShowFeatures::instance()->startedOn(feature); });
    }
    p->addNote(tr("Off puts a feature away and keeps its settings. The emergency stop is never hidden."));
}

/*****************************************************************************
 * The levels
 *****************************************************************************/

void AppSettings::bindLevels()
{
    /* (WORKSPACE_LEVELS.md §2, Settings): Performance, AI Assist and the
       show's Output and Web Pages show at Student greyed, under a banner with the switch,
       so a student can still read what is set (the shutters' tick, lesson
       1.3). At Standard the effect script editor's choice, the Scripts box
       and the Engine box stay greyed: they are Advanced's (Q343). */
    ShowLevel *level = ShowLevel::instance();
    level->bindPage(page(QStringLiteral("performance")), QStringLiteral("settings.performance"));
    level->bindPage(page(QStringLiteral("output")), QStringLiteral("settings.output"));
    if (SettingsPage *ai = page(QStringLiteral("ai")))
        level->bindPage(ai, QStringLiteral("settings.ai"));
    level->bindPage(page(QStringLiteral("webpages")), QStringLiteral("connections.webaccess"));
    level->bind(findChild<QGroupBox *>(QStringLiteral("settingsPhonesWifi")), QStringLiteral("connections.webaccess"));
    // Told of before bind(): greyed, a box says its level instead, and has this back after.
    const struct { const char *name; const char *key; QString what; } advanced[] = {
        { "settingsScripts", "settings.scripts", tr("letting a show's scripts run programs on this computer") },
        { "settingsEffects", "settings.scripts", tr("which editor opens an effect script") },
        { "settingsEngine", "settings.engine", tr("the engine's frame rate, its output threads and its "
                                                  "diagnostics") } };
    for (const auto &a : advanced)
    {
        SettingsSection *box = findChild<SettingsSection *>(QLatin1String(a.name));
        if (box == nullptr)
            continue;
        box->setAdvanced(a.what);
        level->bind(box, QLatin1String(a.key));
    }
}
