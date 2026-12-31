/*
  Q Light Controller Plus - qlcconsole
  desksetuppanel.cpp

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

#include <QFileDialog>
#include <QScopeGuard>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QPushButton>
#include <QCheckBox>
#include <QTabWidget>
#include <QTabBar>
#include <QVBoxLayout>
#include <QSettings>
#include <QLabel>
#include <QKeyEvent>
#include <QComboBox>
#include <QLineEdit>
#include <QHeaderView>
#include <QTableWidget>
#include <QScrollArea>
#include <QToolButton>

#include "showsettingsdialog.h"
#include "desksetuppanel.h"
#include "showoperate.h"
#include "outputrulekeeper.h"
#include "controlmap.h"
#include "fixture.h"
#include "doc.h"

namespace
{
std::function<bool(QWidget *, const QString &)> s_pinAsker;
std::function<QString(QWidget *, bool)> s_fileAsker;
std::function<bool(QWidget *, const QStringList &)> s_replaceAsker;

const char *kObject[DeskRecord::RoleCount] = { "deskStop", "deskGrandMaster", "deskGo", "deskBack",
                                               "deskHazardHold", "deskHazardArm", "deskHazardKill", "deskHazardLockout" };
}

void DeskSetupPanel::setPinAsker(const std::function<bool(QWidget *, const QString &)> &asker)
{
    s_pinAsker = asker;
}

void DeskSetupPanel::setFileAsker(const std::function<QString(QWidget *, bool)> &asker)
{
    s_fileAsker = asker;
}

void DeskSetupPanel::setReplaceAsker(const std::function<bool(QWidget *, const QStringList &)> &asker)
{
    s_replaceAsker = asker;
}

bool DeskSetupPanel::askToReplace(const QStringList &lines)
{
    if (lines.isEmpty())
        return true;
    if (s_replaceAsker)
        return s_replaceAsker(this, lines);
    QMessageBox box(QMessageBox::Warning, tr("Import This Computer's Desk"),
                    tr("Replace this computer's desk with the file's?"), QMessageBox::NoButton, this);
    box.setInformativeText(QStringLiteral("• ") + lines.join(QStringLiteral("\n• "))
                           + tr("\n\nThere is no Undo. To keep a copy, press Cancel and use Export… first."));
    QPushButton *replace = box.addButton(tr("Replace This Desk"), QMessageBox::DestructiveRole);
    QPushButton *cancel = box.addButton(QMessageBox::Cancel);
    box.setDefaultButton(cancel);
    box.setEscapeButton(cancel);
    box.exec();
    return box.clickedButton() == replace;
}

DeskSetupPanel::DeskSetupPanel(Doc *doc, QWidget *parent, Part part)
    : QWidget(parent)
    , m_doc(doc)
    , m_desk(doc->deskRecord())
    , m_part(part)
{
    setObjectName(QStringLiteral("deskSetupPanel"));
    setProperty("helpTopic", QStringLiteral("control-surfaces.md#this-computers-desk"));

    /* Two pages, the roles (GO, STOP...) and the hazards, in one tab widget. In the Desk
       Set-Up window both tabs show; on Connections ▸ Control surfaces each
       page is its own tab of that page, so the tab bar here is hidden. */
    QVBoxLayout *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    m_tabs = new QTabWidget(this);
    m_tabs->setObjectName(QStringLiteral("deskSetupTabs"));
    /* No document mode: that strip is as wide as the window with its tabs
       at the left, and macOS draws it in its own colours. */
    QWidget *rolesPage = new QWidget(m_tabs);
    rolesPage->setObjectName(QStringLiteral("deskRolesPage"));
    QWidget *hazardsPage = new QWidget(m_tabs);
    hazardsPage->setObjectName(QStringLiteral("deskHazardsPage"));
    QGridLayout *rolesGrid = new QGridLayout(rolesPage);
    rolesGrid->setContentsMargins(0, 6, 0, 0);
    rolesGrid->setColumnStretch(1, 1);
    QGridLayout *hazardGrid = new QGridLayout(hazardsPage);
    hazardGrid->setContentsMargins(0, 6, 0, 0);
    hazardGrid->setColumnStretch(1, 1);
    m_tabs->addTab(rolesPage, tr("Desk Roles"));
    /* The Hazards page scrolls (board Q403 A: the spotter list grows with
       the show), so the window keeps the roles page's size and fits a
       1024x640 screen. */
    if (part == HazardsOnly)
    {
        // On Control surfaces the page is the tab, as tall as it needs.
        m_tabs->addTab(hazardsPage, tr("Hazards"));
    }
    else
    {
        QScrollArea *hazardsScroll = new QScrollArea(m_tabs);
        hazardsScroll->setObjectName(QStringLiteral("deskHazardsScroll"));
        hazardsScroll->setFrameShape(QFrame::NoFrame);
        hazardsScroll->setWidgetResizable(true);
        hazardsScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        hazardsScroll->setWidget(hazardsPage);
        m_tabs->addTab(hazardsScroll, tr("Hazards"));
    }
    outer->addWidget(m_tabs, 1);
    QGridLayout *grid = rolesGrid;
    QGridLayout *common = new QGridLayout();
    common->setColumnStretch(1, 1);
    outer->addLayout(common);

    QLabel *head = new QLabel(QStringLiteral("<b>%1</b><br>%2")
                                  .arg(tr("This computer's desk").toHtmlEscaped(),
                                       tr("STOP, the Grand Master, GO and Back for every show opened on "
                                          "this computer. Kept on this computer, never in the show; the "
                                          "show's own stop still works.").toHtmlEscaped()),
                              this);
    head->setObjectName(QStringLiteral("deskHead"));
    head->setWordWrap(true);
    head->setTextFormat(Qt::RichText);
    grid->addWidget(head, 0, 0, 1, 5);

    struct Text { QString name; QString what; };
    const Text text[DeskRecord::RoleCount] = {
        { tr("STOP"), tr("ALL OFF. Learn: press the button, release it, press it again.") },
        { tr("Grand Master"), tr("The level of the whole show. Learn: move the fader.") },
        { tr("GO"), tr("GO on the Run tab's list, one press. Learn: press the button.") },
        { tr("Back"), tr("Back on the Run tab's list. Learn: press the button.") },
        { tr("Hazard hold"), tr("The spotter's deadman: a Burst hazard (flame, CO2, confetti) fires only "
                                "while it is held down. A momentary button on a plugged-in device. Learn: "
                                "press it, hold about a second, let go.") },
        { tr("Hazard arm"), tr("Arms the Running hazards (fog, haze, lasers): on from the next cue that "
                               "sets them. A button on a plugged-in device. Learn: press the button.") },
        { tr("Hazard kill"), tr("Every hazard off at once, and disarmed. Learn: press the button.") },
        { tr("Hazard lockout"), tr("Every hazard off, and nothing arms or fires one until it is pressed again. "
                                   "Learn: press the button.") },
    };
    int r = 1;
    int hr = 0;
    for (DeskRecord::Role role : DeskRecord::roles())
    {
        const bool hazardRole = DeskRecord::isHazardRole(role);
        QGridLayout *g = hazardRole ? hazardGrid : rolesGrid;
        QWidget *host = hazardRole ? hazardsPage : rolesPage;
        int &row = hazardRole ? hr : r;
        if (role == DeskRecord::HazardHold)
        {
            m_hazardHead = new QLabel(QStringLiteral("<b>%1</b><br>%2")
                                          .arg(tr("Hazards — this computer's keys").toHtmlEscaped(),
                                               tr("Which control on this computer is the Board operator's Hazard "
                                                  "hold, arm, kill and lockout: never GO's, Back's, a STOP's or each other's "
                                                  "control, never a computer key; Hold and Arm only on a "
                                                  "plugged-in device, not the network. Lost (unplugged), every "
                                                  "hazard is disarmed. Who spots what is the show's: "
                                                  "Settings ▸ Hazards.").toHtmlEscaped()),
                                      host);
            m_hazardHead->setObjectName(QStringLiteral("deskHazardHead"));
            m_hazardHead->setWordWrap(true);
            m_hazardHead->setTextFormat(Qt::RichText);
            g->addWidget(m_hazardHead, row++, 0, 1, 5);
            /* Always there, so the buttons can be set up before the show
               has a hazard; this line says so when it has none. */
            m_noHazards = new QLabel(tr("This show has no hazard fixtures yet (Fixtures tab ▸ Output "
                                        "rules ▸ Behaves as Hazard). The buttons can be set up now."),
                                     host);
            m_noHazards->setObjectName(QStringLiteral("deskNoHazards"));
            m_noHazards->setWordWrap(true);
            m_noHazards->setStyleSheet(QStringLiteral("color: #a06000;"));
            g->addWidget(m_noHazards, row++, 0, 1, 5);
        }
        const QString base = QString::fromLatin1(kObject[role]);
        QLabel *what = new QLabel(QStringLiteral("<b>%1</b><br>%2").arg(text[role].name.toHtmlEscaped(),
                                                                       text[role].what.toHtmlEscaped()), host);
        what->setObjectName(base + QStringLiteral("What"));
        what->setWordWrap(true);
        what->setTextFormat(Qt::RichText);
        m_status[role] = new QLabel(host);
        m_status[role]->setObjectName(base + QStringLiteral("Status"));
        m_status[role]->setWordWrap(true);
        m_on[role] = new QCheckBox(tr("On"), host);
        m_on[role]->setObjectName(base + QStringLiteral("On"));
        m_on[role]->setToolTip(tr("Turn %1 off on this computer only: the control is then free for the show.")
                                   .arg(text[role].name));
        m_on[role]->setAccessibleName(tr("%1 on this computer").arg(text[role].name));
        m_learn[role] = new QPushButton(tr("Learn…"), host);
        m_learn[role]->setObjectName(base + QStringLiteral("Learn"));
        m_learn[role]->setAccessibleName(tr("Learn %1").arg(text[role].name));
        g->addWidget(what, row, 0);
        g->addWidget(m_status[role], row, 1);
        g->addWidget(m_on[role], row, 2, Qt::AlignTop);
        g->addWidget(m_learn[role], row, 3, Qt::AlignTop);
        m_clear[role] = new QPushButton(tr("Clear"), host);
        m_clear[role]->setObjectName(base + QStringLiteral("Clear"));
        g->addWidget(m_clear[role], row, 4, Qt::AlignTop);
        connect(m_clear[role], &QPushButton::clicked, this, [this, role]() { clearOrUndo(role); });
        connect(m_learn[role], &QPushButton::clicked, this, [this, role]() { startLearn(role); });
        connect(m_on[role], &QCheckBox::toggled, this, [this, role](bool on) {
            if (m_desk->binding(role).on == on)
                return;
            if (!unlocked(tr("Enter the show's PIN to change this computer's desk.")))
            {
                refresh();
                return;
            }
            m_desk->setOn(role, on);
            m_desk->relock();   // Q319: one PIN, one change
        });
        ++row;
    }
    /* Hazard workflow H1 (board Q406 A): who spots what is the show's,
       edited in Settings ▸ Hazards; this window keeps only this
       computer's keys. One line and a button there. */
    m_spotterHead = new QLabel(QStringLiteral("<b>%1</b><br>%2")
                                   .arg(tr("Spotters (saved with the show)").toHtmlEscaped(),
                                        tr("Each hazard fires only while every spotter on its list holds (arms) "
                                           "it. The Board operator holds with the Hazard hold above; the others "
                                           "from their phones. Name them and give each hazard its spotters in "
                                           "Settings ▸ Hazards.").toHtmlEscaped()),
                               hazardsPage);
    m_spotterHead->setObjectName(QStringLiteral("deskSpotterHead"));
    m_spotterHead->setWordWrap(true);
    m_spotterHead->setTextFormat(Qt::RichText);
    hazardGrid->addWidget(m_spotterHead, hr++, 0, 1, 3);
    m_openSpotters = new QPushButton(tr("Open the Show's Spotters…"), hazardsPage);
    m_openSpotters->setObjectName(QStringLiteral("deskOpenSpotters"));
    m_openSpotters->setToolTip(tr("Settings ▸ Hazards: the show's spotters and who holds each hazard."));
    connect(m_openSpotters, &QPushButton::clicked, this, [this]() {
        ShowSettingsDialog::openPage(m_doc, this, ShowSettingsDialog::Hazards);
    });
    hazardGrid->addWidget(m_openSpotters, hr - 1, 3, 1, 2, Qt::AlignTop);
    /* This computer's console keys (board Q431), one fold per board, closed
       at first so the tab still fits a 1024x640 screen; Learn stays on the
       map (one place to give a job). */
    m_jobsBox = new QWidget(rolesPage);
    m_jobsBox->setObjectName(QStringLiteral("deskConsoleJobs"));
    QVBoxLayout *jobsLayout = new QVBoxLayout(m_jobsBox);
    jobsLayout->setContentsMargins(0, 6, 0, 0);
    jobsLayout->setSpacing(2);
    rolesGrid->addWidget(m_jobsBox, r++, 0, 1, 5);
    rolesGrid->setRowStretch(r, 1);
    hazardGrid->setRowStretch(hr, 1);
    grid = common;
    r = 0;

    m_learnLine = new QLabel(this);
    m_learnLine->setObjectName(QStringLiteral("deskLearnLine"));
    m_learnLine->setWordWrap(true);
    m_learnLine->hide();
    grid->addWidget(m_learnLine, r++, 0, 1, 4);

    m_warning = new QLabel(this);
    m_warning->setObjectName(QStringLiteral("deskWarning"));
    m_warning->setWordWrap(true);
    m_warning->setStyleSheet(QStringLiteral("color: #a06000;"));
    m_warning->hide();
    grid->addWidget(m_warning, r++, 0, 1, 4);

    m_hazardNote = new QLabel(this);
    m_hazardNote->setObjectName(QStringLiteral("deskHazardNote"));
    m_hazardNote->setWordWrap(true);
    m_hazardNote->setStyleSheet(QStringLiteral("color: #a06000;"));
    m_hazardNote->hide();
    grid->addWidget(m_hazardNote, r++, 0, 1, 4);

    QHBoxLayout *files = new QHBoxLayout();
    files->addStretch(1);
    m_export = new QPushButton(tr("Export…"), this);
    m_export->setObjectName(QStringLiteral("deskExport"));
    m_export->setToolTip(tr("Save this computer's desk to a file, to set up another computer the same way."));
    m_import = new QPushButton(tr("Import…"), this);
    m_import->setObjectName(QStringLiteral("deskImport"));
    m_import->setToolTip(tr("Set this computer's desk from a file exported on another computer."));
    files->addWidget(m_export);
    files->addWidget(m_import);
    grid->addLayout(files, r++, 0, 1, 4);
    connect(m_export, &QPushButton::clicked, this, &DeskSetupPanel::slotExport);
    connect(m_import, &QPushButton::clicked, this, &DeskSetupPanel::slotImport);

    connect(m_desk, &DeskRecord::changed, this, &DeskSetupPanel::refresh);
    connect(m_desk, &DeskRecord::learned, this, [this](DeskRecord::Role role) {
        m_learnLine->setText(tr("%1 learned: %2.").arg(DeskRecord::roleName(role), m_desk->stateText(role)));
        m_learnLine->show();
        refresh();
    });
    connect(m_desk, &DeskRecord::learnRefused, this, [this](const QString &why) {
        m_learnLine->setText(why);
        m_learnLine->show();
    });
    connect(m_desk, &DeskRecord::learnCancelled, this, [this](const QString &why) {
        m_learnLine->setText(why);
        m_learnLine->setVisible(!why.isEmpty());
        refresh();
    });
    connect(m_desk, &DeskRecord::learnConfirming, this, [this](DeskRecord::Role role) {
        m_learnLine->setText(role == DeskRecord::HazardHold ? tr("Keep holding it… then let go.")
                                                            : tr("Release it and press it again."));
        m_learnLine->show();
    });
    connect(m_desk, &DeskRecord::grandMasterWaitingChanged, this, &DeskSetupPanel::refresh);
    if (OutputRuleKeeper *k = m_doc->outputRuleKeeper())
        connect(k, &OutputRuleKeeper::hazardsChanged, this, &DeskSetupPanel::refresh);
    // A show loaded after this was built: its hazards are read again.
    connect(m_doc, &Doc::loaded, this, &DeskSetupPanel::refresh);

    if (m_part == RolesOnly || m_part == HazardsOnly)
    {
        m_tabs->tabBar()->hide();
        m_tabs->setCurrentIndex(m_part == RolesOnly ? 0 : 1);
        m_export->setVisible(m_part == RolesOnly);
        m_import->setVisible(m_part == RolesOnly);
    }
    else
    {
        QSettings settings;
        m_tabs->setCurrentIndex(qBound(0, settings.value(QStringLiteral("deskSetup/tab"), 0).toInt(), 1));
        connect(m_tabs, &QTabWidget::currentChanged, this, [](int index) {
            QSettings().setValue(QStringLiteral("deskSetup/tab"), index);
        });
    }
    refresh();
}

void DeskSetupPanel::showHazards()
{
    m_tabs->setCurrentIndex(1);
}

void DeskSetupPanel::keyPressEvent(QKeyEvent *event)
{
    if (m_desk != nullptr && m_desk->isLearning() && !event->isAutoRepeat() && event->key() != Qt::Key_Escape
        && event->key() != Qt::Key_Tab)
    {
        m_desk->handleInput(ControlMap::KeyboardUniverse, quint32(event->key()), UCHAR_MAX);
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

DeskSetupPanel::~DeskSetupPanel()
{
    if (m_desk != nullptr)
        m_desk->cancelLearn();
}

void DeskSetupPanel::hideEvent(QHideEvent *event)
{
    /* A learn left open on a panel no one sees would take the next control
       touched (another tab, the Run tab, Operate): it ends with the panel. */
    if (m_desk != nullptr && m_desk->isLearning())
        m_desk->cancelLearn();
    // An Undo is for the slip just made, not for the next time the page is opened.
    for (DeskRecord::Binding &b : m_cleared)
        b = DeskRecord::Binding();
    refresh();
    QWidget::hideEvent(event);
}

bool DeskSetupPanel::unlocked(const QString &why)
{
    if (!m_desk->isLocked())
        return true;
    const bool ok = s_pinAsker ? s_pinAsker(this, why)
                               : ShowSettingsDialog::askForPin(this, m_doc->operateSettings()->pinHash(), why);
    if (ok)
        m_desk->setUnlocked(true);
    return ok;
}

void DeskSetupPanel::startLearn(DeskRecord::Role role)
{
    if (m_desk->isLearning() && m_desk->learningRole() == role)
    {
        m_desk->cancelLearn();
        m_learnLine->hide();
        refresh();
        return;
    }
    if (!unlocked(tr("Enter the show's PIN to change this computer's desk.")))
        return;
    const bool started = m_desk->learn(role);
    m_desk->relock();       // Q319: one PIN, one change (the learn is it)
    if (!started)
        return;
    m_learnLine->setText(DeskRecord::takesFader(role)
                             ? tr("Move the fader for %1. Press Cancel to stop.").arg(DeskRecord::roleName(role))
                             : role == DeskRecord::Stop
                                   ? tr("Press the button for STOP, release it, and press it again.")
                             : role == DeskRecord::HazardHold
                                   ? tr("Press the button for the Hazard hold, hold it about a second, and let go.")
                                   : tr("Press the button for %1.").arg(DeskRecord::roleName(role)));
    m_learnLine->show();
    refresh();
}

bool DeskSetupPanel::canUndoClear(DeskRecord::Role role) const
{
    const DeskRecord::Binding &was = m_cleared[role];
    if (!was.isSet() || m_desk->isSet(role))
        return false;
    for (DeskRecord::Role r : DeskRecord::roles())
    {
        const DeskRecord::Binding b = m_desk->binding(r);
        if (b.isSet() && b.identity == was.identity && b.channel == was.channel)
            return false;
    }
    return true;
}

void DeskSetupPanel::clearOrUndo(DeskRecord::Role role)
{
    const bool undo = canUndoClear(role);
    if (!undo && !m_desk->isSet(role))
        return;
    if (!unlocked(tr("Enter the show's PIN to change this computer's desk.")))
        return;
    if (m_desk->isLearning())
        m_desk->cancelLearn();
    const DeskRecord::Binding was = undo ? m_cleared[role] : m_desk->binding(role);
    // Set before the change: refresh() reads it as the desk says changed().
    m_cleared[role] = undo ? DeskRecord::Binding() : was;
    const bool done = undo ? m_desk->setBinding(role, was) : m_desk->clear(role);
    m_desk->relock();   // Q319: one PIN, one change
    if (!done)
        m_cleared[role] = undo ? was : DeskRecord::Binding();
    else
    {
        m_learnLine->setText(undo ? tr("%1 is on %2 again.").arg(DeskRecord::roleName(role), was.device)
                                  : tr("%1 cleared: it was %2 on %3.")
                                        .arg(DeskRecord::roleName(role), was.control, was.device));
        m_learnLine->show();
    }
    refresh();
}

void DeskSetupPanel::refreshJobs()
{
    QLayout *l = m_jobsBox->layout();
    while (QLayoutItem *it = l->takeAt(0))
    {
        if (it->widget() != nullptr)
        {
            it->widget()->hide();
            it->widget()->deleteLater();
        }
        delete it;
    }
    m_folds.clear();
    m_undoMove = nullptr;
    const QStringList boards = m_desk->jobBoards();
    if (boards.isEmpty() && !m_desk->canUndoMove())
    {
        m_jobsBox->hide();
        return;
    }
    m_jobsBox->show();
    QLabel *head = new QLabel(QStringLiteral("<b>%1</b><br>%2")
                                  .arg(tr("Console keys").toHtmlEscaped(),
                                       tr("Blackout, Blind, Sub GO and the like on a board: this computer's, in "
                                          "every show. To give a key its job, pick the board on the "
                                          "left and click the key.").toHtmlEscaped()),
                              m_jobsBox);
    head->setObjectName(QStringLiteral("deskConsoleJobsHead"));
    head->setWordWrap(true);
    head->setTextFormat(Qt::RichText);
    l->addWidget(head);
    for (const QString &id : boards)
    {
        const QList<DeskRecord::Job> jobs = m_desk->jobsOf(id);
        const QString device = jobs.first().device.isEmpty() ? id : jobs.first().device;
        QToolButton *fold = new QToolButton(m_jobsBox);
        fold->setObjectName(QStringLiteral("deskJobsFold"));
        fold->setProperty("identity", id);
        fold->setCheckable(true);
        fold->setChecked(m_openFolds.contains(id));
        fold->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        fold->setArrowType(fold->isChecked() ? Qt::DownArrow : Qt::RightArrow);
        fold->setAutoRaise(true);
        fold->setText(tr("Console Keys on %1 (%2)").arg(device).arg(jobs.size()));
        fold->setAccessibleName(fold->text());
        l->addWidget(fold);
        m_folds.insert(id, fold);
        QWidget *body = new QWidget(m_jobsBox);
        body->setObjectName(QStringLiteral("deskJobsBody"));
        QGridLayout *g = new QGridLayout(body);
        g->setContentsMargins(18, 0, 0, 4);
        g->setColumnStretch(2, 1);
        int row = 0;
        for (const DeskRecord::Job &j : jobs)
        {
            g->addWidget(new QLabel(j.control, body), row, 0);
            g->addWidget(new QLabel(m_desk->jobName(j.job), body), row, 1);
            QLabel *st = new QLabel(m_desk->jobStateText(j), body);
            st->setWordWrap(true);
            g->addWidget(st, row, 2);
            QPushButton *clear = new QPushButton(tr("Clear"), body);
            clear->setObjectName(QStringLiteral("deskJobClear"));
            clear->setAccessibleName(tr("Clear %1 on %2").arg(m_desk->jobName(j.job), j.control));
            connect(clear, &QPushButton::clicked, this, [this, id, ch = j.channel]() {
                if (!unlocked(tr("Enter the show's PIN to change this computer's console keys.")))
                    return;
                m_desk->clearJob(id, ch);
                m_desk->relock();
            });
            g->addWidget(clear, row, 3);
            ++row;
        }
        body->setVisible(fold->isChecked());
        l->addWidget(body);
        connect(fold, &QToolButton::toggled, this, [this, id, fold, body](bool open) {
            if (open)
                m_openFolds.insert(id);
            else
                m_openFolds.remove(id);
            fold->setArrowType(open ? Qt::DownArrow : Qt::RightArrow);
            body->setVisible(open);
        });
    }
    if (m_desk->canUndoMove())
    {
        m_undoMove = new QPushButton(tr("Undo the Move"), m_jobsBox);
        m_undoMove->setObjectName(QStringLiteral("deskUndoMove"));
        m_undoMove->setToolTip(tr("Give the show back the console keys it kept, and this computer's as they were."));
        connect(m_undoMove, &QPushButton::clicked, this, [this]() {
            if (!unlocked(tr("Enter the show's PIN to change this computer's console keys.")))
                return;
            m_desk->undoMove();
            m_desk->relock();
        });
        static_cast<QVBoxLayout *>(l)->addWidget(m_undoMove, 0, Qt::AlignLeft);
    }
}

void DeskSetupPanel::refresh()
{
    refreshJobs();
    for (DeskRecord::Role role : DeskRecord::roles())
    {
        QString status = m_desk->stateText(role);
        if (role == DeskRecord::GrandMaster && m_desk->grandMasterWaiting())
            status += QStringLiteral("\n") + m_desk->grandMasterHint();
        if (role == DeskRecord::Go && m_desk->isLive(DeskRecord::Go))
            status += QStringLiteral("\n") + m_desk->goTargetText();
        m_status[role]->setText(status);
        const DeskRecord::Binding b = m_desk->binding(role);
        m_on[role]->blockSignals(true);
        m_on[role]->setChecked(b.isSet() && b.on);
        m_on[role]->setEnabled(b.isSet());
        m_on[role]->blockSignals(false);
        const bool learning = m_desk->isLearning() && m_desk->learningRole() == role;
        m_learn[role]->setText(learning ? tr("Cancel") : tr("Learn…"));
        const bool undo = canUndoClear(role);
        const QString name = DeskRecord::roleName(role);
        m_clear[role]->setText(undo ? tr("Undo") : tr("Clear"));
        m_clear[role]->setVisible(b.isSet() || undo);
        m_clear[role]->setAccessibleName(undo ? tr("Undo clearing %1").arg(name) : tr("Clear %1").arg(name));
        m_clear[role]->setToolTip(undo ? tr("Put %1 back on %2.").arg(name, m_cleared[role].device)
                                       : tr("Forget %1's control on this computer, plugged in or not. "
                                            "Undo is offered.").arg(name));
    }
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    bool hazards = k != nullptr && !k->hazards().isEmpty();
    for (DeskRecord::Role role : { DeskRecord::HazardHold, DeskRecord::HazardArm, DeskRecord::HazardKill,
                                   DeskRecord::HazardLockout })
        hazards = hazards || m_desk->isSet(role);
    m_hazardRowsShown = hazards;
    // The Hazards tab is always there; with no hazard in the show it says so.
    m_noHazards->setVisible(k == nullptr || k->hazards().isEmpty());
    const QString note = m_desk->hazardDeviceNote();
    m_hazardNote->setText(note);
    m_hazardNote->setVisible(m_part != RolesOnly && !note.isEmpty());
    const QString dup = m_desk->duplicateWarning();
    m_warning->setText(dup);
    m_warning->setVisible(!dup.isEmpty());
    m_export->setEnabled(m_desk->anySet() || !m_desk->jobs().isEmpty());
}

void DeskSetupPanel::slotExport()
{
    const QString path = s_fileAsker ? s_fileAsker(this, true)
                                     : QFileDialog::getSaveFileName(this, tr("Export This Computer's Desk"),
                                                                    QString(), tr("Desk files (*.qlcdesk)"));
    if (path.isEmpty())
        return;
    QString error;
    if (!m_desk->exportTo(path, &error) && !s_fileAsker)
        QMessageBox::warning(this, tr("Export This Computer's Desk"), error);
}

void DeskSetupPanel::slotImport()
{
    if (!unlocked(tr("Enter the show's PIN to change this computer's desk.")))
        return;
    // Q319: one PIN, one change -- the import, or none if it is cancelled.
    auto relock = qScopeGuard([this]() { m_desk->relock(); });
    const QString path = s_fileAsker ? s_fileAsker(this, false)
                                     : QFileDialog::getOpenFileName(this, tr("Import This Computer's Desk"),
                                                                    QString(), tr("Desk files (*.qlcdesk)"));
    if (path.isEmpty())
        return;
    /* The whole desk is the file's afterwards: what goes from this computer
       is named first (the show Mac's STOP was replaced without a word). */
    QString error;
    const QStringList lost = m_desk->importReplaces(path, &error);
    if (error.isEmpty() && !askToReplace(lost))
        return;
    const bool done = m_desk->importFrom(path, &error);
    if (!s_fileAsker && (!done || !m_desk->importNote().isEmpty()))
    {
        QMessageBox box(done ? QMessageBox::Information : QMessageBox::Warning, tr("Import This Computer's Desk"),
                        done ? m_desk->importNote() : error, QMessageBox::Ok, this);
        box.exec();
    }
    refresh();
}
