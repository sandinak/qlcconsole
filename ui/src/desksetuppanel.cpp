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
#include <QApplication>
#include <QClipboard>
#include <QUrl>

#include "showsettingsdialog.h"
#include "desksetuppanel.h"
#include "showoperate.h"
#include "outputrulekeeper.h"
#include "controlmap.h"
#include "fixture.h"
#include "showwebaccess.h"
#include "qrencoder.h"
#include "doc.h"

namespace
{
std::function<bool(QWidget *, const QString &)> s_pinAsker;
std::function<QString(QWidget *, bool)> s_fileAsker;
std::function<void(const QString &)> s_navigator;

const char *kObject[DeskRecord::RoleCount] = { "deskStop", "deskGrandMaster", "deskGo", "deskBack",
                                               "deskHazardHold", "deskHazardArm", "deskHazardKill" };
}

void DeskSetupPanel::setPinAsker(const std::function<bool(QWidget *, const QString &)> &asker)
{
    s_pinAsker = asker;
}

void DeskSetupPanel::setFileAsker(const std::function<QString(QWidget *, bool)> &asker)
{
    s_fileAsker = asker;
}

void DeskSetupPanel::setNavigator(const std::function<void(const QString &)> &navigator)
{
    s_navigator = navigator;
}

QStringList DeskSetupPanel::phoneAddresses(const Doc *doc, int port, const QString &path)
{
    /* The show's own pick of this computer's usable addresses
       (ShowWebAccess: the show network first, never loopback, link-local,
       a VPN or a /32), the picked one first -- the Connections page's. */
    const ShowWebAccess *web = doc != nullptr ? doc->webAccess() : nullptr;
    if (web == nullptr)
        return QStringList();
    QStringList hosts;
    const QString first = web->phoneHost();
    if (!first.isEmpty())
        hosts << first;
    if (web->reach() == ShowWebAccess::AllNetworks)
        for (const QString &a : web->usableAddresses())
            if (!hosts.contains(a))
                hosts << a;
    QStringList out;
    for (const QString &h : std::as_const(hosts))
        out << QStringLiteral("http://%1:%2/%3").arg(h).arg(port).arg(path);
    return out;
}

DeskSetupPanel::DeskSetupPanel(Doc *doc, QWidget *parent, Part part)
    : QWidget(parent)
    , m_doc(doc)
    , m_desk(doc->deskRecord())
    , m_part(part)
{
    setObjectName(QStringLiteral("deskSetupPanel"));
    setProperty("helpTopic", QStringLiteral("control-surfaces.md#this-computers-desk"));

    /* Two pages, Desk Roles and Hazards, in one tab widget. In the Desk
       Set-Up window both tabs show; on Connections ▸ Control surfaces each
       page is its own tab of that page, so the tab bar here is hidden. */
    QVBoxLayout *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    m_tabs = new QTabWidget(this);
    m_tabs->setObjectName(QStringLiteral("deskSetupTabs"));
    m_tabs->setDocumentMode(true);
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
       the show), so the window keeps the Desk Roles tab's size and fits a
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
    grid->addWidget(head, 0, 0, 1, 4);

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
                                          .arg(tr("Hazards — the spotter's controls").toHtmlEscaped(),
                                               tr("For the spotter or laser safety officer, not the operator: "
                                                  "never GO's, Back's, a STOP's or each other's control, never a "
                                                  "computer key; Hold and Arm only on a plugged-in device, not the "
                                                  "network (a spotter's phone, below, lets go by itself when it "
                                                  "goes quiet). Lost (unplugged), every hazard is "
                                                  "disarmed.").toHtmlEscaped()),
                                      host);
            m_hazardHead->setObjectName(QStringLiteral("deskHazardHead"));
            m_hazardHead->setWordWrap(true);
            m_hazardHead->setTextFormat(Qt::RichText);
            g->addWidget(m_hazardHead, row++, 0, 1, 4);
            /* Always there, so the buttons can be set up before the show
               has a hazard; this line says so when it has none. */
            m_noHazards = new QLabel(tr("This show has no hazard fixtures yet (Fixture Manager ▸ Output "
                                        "rules ▸ Behaves as Hazard). The buttons can be set up now."),
                                     host);
            m_noHazards->setObjectName(QStringLiteral("deskNoHazards"));
            m_noHazards->setWordWrap(true);
            m_noHazards->setStyleSheet(QStringLiteral("color: #a06000;"));
            g->addWidget(m_noHazards, row++, 0, 1, 4);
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
    /* Board Q403 A: a spotter per hazard, saved with the show. Each Burst
       hazard given a spotter fires only under that spotter's hold, held on
       their phone; with none, under this desk's Hazard hold. */
    m_spotterHead = new QLabel(QStringLiteral("<b>%1</b><br>%2")
                                   .arg(tr("Spotters — one per hazard (saved with the show)").toHtmlEscaped(),
                                        tr("A Burst hazard given a spotter fires only while that spotter holds "
                                           "the button on their phone (the address is below the list). Left "
                                           "on Hazard hold, it takes this desk's button. A cue firing two "
                                           "hazards needs both spotters. Type a name to add a spotter.")
                                            .toHtmlEscaped()),
                               hazardsPage);
    m_spotterHead->setObjectName(QStringLiteral("deskSpotterHead"));
    m_spotterHead->setWordWrap(true);
    m_spotterHead->setTextFormat(Qt::RichText);
    hazardGrid->addWidget(m_spotterHead, hr++, 0, 1, 4);
    m_spotterTable = new QTableWidget(0, 2, hazardsPage);
    m_spotterTable->setObjectName(QStringLiteral("deskSpotters"));
    m_spotterTable->setHorizontalHeaderLabels({ tr("Burst hazard"), tr("Spotter") });
    m_spotterTable->verticalHeader()->hide();
    m_spotterTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_spotterTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_spotterTable->setSelectionMode(QAbstractItemView::NoSelection);
    m_spotterTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_spotterTable->setMaximumHeight(m_spotterTable->fontMetrics().height() * 9);
    m_spotterTable->setAccessibleName(tr("Spotter of each Burst hazard"));
    hazardGrid->addWidget(m_spotterTable, hr++, 0, 1, 4);

    /* The phones' side, here where the spotters are given (the lead's ask:
       web access was only on Connections ▸ Show control & sync ▸ Web
       access): whether a phone can reach this computer, the address to
       open, and the show's PIN. The same setting as that page
       (ShowWebAccess): one source of truth. */
    m_phones = new QWidget(hazardsPage);
    m_phones->setObjectName(QStringLiteral("deskSpotterPhones"));
    QGridLayout *pg = new QGridLayout(m_phones);
    pg->setContentsMargins(0, 4, 0, 0);
    pg->setColumnStretch(1, 1);
    m_webLine = new QLabel(m_phones);
    m_webLine->setObjectName(QStringLiteral("deskSpotterWeb"));
    m_webLine->setWordWrap(true);
    m_webLine->setTextFormat(Qt::RichText);
    m_webLine->setTextInteractionFlags(Qt::TextSelectableByMouse);
    pg->addWidget(m_webLine, 0, 0, 1, 2);
    m_webQr = new QLabel(m_phones);
    m_webQr->setObjectName(QStringLiteral("deskSpotterQr"));
    m_webQr->hide();
    QVBoxLayout *qrCol = new QVBoxLayout();
    qrCol->addWidget(m_webQr, 0, Qt::AlignRight);
    m_webPick = new QComboBox(m_phones);
    m_webPick->setObjectName(QStringLiteral("deskSpotterWebPick"));
    m_webPick->setToolTip(tr("The address the QR code sends a phone to: the one on the network the phones "
                             "are on. Kept with the show (the same pick as Connections ▸ Web access)."));
    qrCol->addWidget(m_webPick);
    qrCol->addStretch();
    pg->addLayout(qrCol, 0, 2, 3, 1);
    QHBoxLayout *webButtons = new QHBoxLayout();
    m_webOn = new QPushButton(tr("Turn On Web Access"), m_phones);
    m_webOn->setObjectName(QStringLiteral("deskSpotterWebOn"));
    m_webOn->setToolTip(tr("Start web access with this show, reachable from other devices on the network "
                           "-- the same setting as Connections ▸ Show control & sync ▸ Web access."));
    m_webCopy = new QPushButton(tr("Copy Address"), m_phones);
    m_webCopy->setObjectName(QStringLiteral("deskSpotterWebCopy"));
    m_webSettings = new QPushButton(tr("Open Web Access Settings…"), m_phones);
    m_webSettings->setObjectName(QStringLiteral("deskSpotterWebSettings"));
    m_webSettings->setToolTip(tr("Connections ▸ Show control & sync ▸ Web access: the port, who can reach it, "
                                 "logins."));
    webButtons->addWidget(m_webOn);
    webButtons->addWidget(m_webCopy);
    webButtons->addWidget(m_webSettings);
    webButtons->addStretch(1);
    pg->addLayout(webButtons, 1, 0, 1, 2);
    QHBoxLayout *pinRow = new QHBoxLayout();
    m_pinLine = new QLabel(m_phones);
    m_pinLine->setObjectName(QStringLiteral("deskSpotterPin"));
    m_pinLine->setWordWrap(true);
    m_setPin = new QPushButton(m_phones);
    m_setPin->setObjectName(QStringLiteral("deskSpotterSetPin"));
    m_setPin->setToolTip(tr("Show Settings (Design): the show's PIN. A phone asks for it before it can hold."));
    pinRow->addWidget(m_pinLine, 1);
    pinRow->addWidget(m_setPin);
    pg->addLayout(pinRow, 2, 0, 1, 2);
    hazardGrid->addWidget(m_phones, hr++, 0, 1, 4);
    connect(m_webOn, &QPushButton::clicked, this, [this]() {
        if (ShowWebAccess *web = m_doc->webAccess())
        {
            web->setNetwork(true);
            web->setEnabled(true);
        }
        refreshPhones();
    });
    connect(m_webPick, &QComboBox::activated, this, [this](int index) {
        if (ShowWebAccess *web = m_doc->webAccess())
            web->setPhoneAddress(m_webPick->itemText(index));
    });
    connect(m_webCopy, &QPushButton::clicked, this, [this]() {
        const QString url = m_webCopy->property("url").toString();
        if (!url.isEmpty() && QApplication::clipboard() != nullptr)
            QApplication::clipboard()->setText(url);
    });
    connect(m_webSettings, &QPushButton::clicked, this, [this]() {
        if (s_navigator)
            s_navigator(QStringLiteral("web"));
        emit navigateRequested(QStringLiteral("web"));
    });
    connect(m_setPin, &QPushButton::clicked, this, [this]() {
        if (s_navigator)
            s_navigator(QStringLiteral("pin"));
        emit navigateRequested(QStringLiteral("pin"));
    });
    if (ShowWebAccess *web = m_doc->webAccess())
    {
        connect(web, &ShowWebAccess::settingsChanged, this, &DeskSetupPanel::refreshPhones);
        connect(web, &ShowWebAccess::statusChanged, this, &DeskSetupPanel::refreshPhones);
    }
    if (ShowOperate *op = m_doc->operateSettings())
        connect(op, &ShowOperate::settingsChanged, this, &DeskSetupPanel::refreshPhones);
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

void DeskSetupPanel::refresh()
{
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
    }
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    bool hazards = k != nullptr && !k->hazards().isEmpty();
    for (DeskRecord::Role role : { DeskRecord::HazardHold, DeskRecord::HazardArm, DeskRecord::HazardKill })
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
    m_export->setEnabled(m_desk->anySet());
    refreshSpotters();
}

QString DeskSetupPanel::deskHoldText()
{
    return tr("Hazard hold (this desk)");
}

void DeskSetupPanel::refreshSpotters()
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    QList<quint32> bursts;
    if (k != nullptr)
        for (quint32 id : k->hazards())
            if (k->isBurstHazard(id) && m_doc->fixture(id) != nullptr)
                bursts << id;
    m_spotterHead->setVisible(m_part != RolesOnly && !bursts.isEmpty());
    m_spotterTable->setVisible(m_part != RolesOnly && !bursts.isEmpty());
    m_phones->setVisible(m_part != RolesOnly && !bursts.isEmpty());
    refreshPhones();
    // Not under a box's own signal: it is laid out again just after.
    if (m_applyingSpotter)
        return;
    /* Laid out again only when what it lists changed: refresh() follows
       every hazard event of a running show, and a name being typed must
       not be thrown away. */
    QStringList sig;
    for (quint32 id : std::as_const(bursts))
        sig << QStringLiteral("%1=%2=%3").arg(id).arg(m_doc->fixture(id)->name(), k->spotterOf(id));
    if (k != nullptr)
        sig << k->spotters();
    if (sig == m_spotterSig)
        return;
    m_spotterSig = sig;
    m_spotterTable->clearSpans();
    m_spotterTable->setRowCount(int(bursts.size()) + 1);
    int row = 0;
    for (quint32 id : std::as_const(bursts))
    {
        QTableWidgetItem *name = new QTableWidgetItem(m_doc->fixture(id)->name());
        name->setFlags(Qt::ItemIsEnabled);
        m_spotterTable->setItem(row, 0, name);
        QComboBox *box = new QComboBox(m_spotterTable);
        box->setObjectName(QStringLiteral("deskSpotter%1").arg(id));
        box->setEditable(true);
        box->setInsertPolicy(QComboBox::NoInsert);
        box->setAccessibleName(tr("Spotter of %1").arg(m_doc->fixture(id)->name()));
        box->addItem(deskHoldText());
        box->addItems(k->spotters());
        const QString now = k->spotterOf(id);
        box->setCurrentText(now.isEmpty() ? deskHoldText() : now);
        box->setToolTip(tr("Who holds %1: this desk's Hazard hold, or a spotter's phone. Type a name to add "
                           "one.").arg(m_doc->fixture(id)->name()));
        auto apply = [this, id, box]() {
            OutputRuleKeeper *keeper = m_doc->outputRuleKeeper();
            if (keeper == nullptr)
                return;
            QString name = box->currentText().simplified();
            if (name == deskHoldText())
                name.clear();
            if (name == keeper->spotterOf(id))
                return;
            m_applyingSpotter = true;
            const bool ok = keeper->setSpotterOf(id, name);
            m_applyingSpotter = false;
            if (!ok)
            {
                m_learnLine->setText(tr("A show has at most %1 spotters: give %2 to one of them.")
                                         .arg(OutputRuleKeeper::kMaxSpotters).arg(m_doc->fixture(id)->name()));
                m_learnLine->show();
            }
            // Laid out again once this box is done with (it may be the one deleted).
            QMetaObject::invokeMethod(this, [this]() { refresh(); }, Qt::QueuedConnection);
        };
        connect(box, &QComboBox::activated, this, apply);
        connect(box->lineEdit(), &QLineEdit::editingFinished, this, apply);
        m_spotterTable->setCellWidget(row, 1, box);
        ++row;
    }
    // The last row says how a spotter is added (UX review: seen, not only read).
    m_spotterTable->removeCellWidget(row, 1);
    QTableWidgetItem *add = new QTableWidgetItem(tr("+ Add a spotter: type their name in a hazard's Spotter box"));
    add->setFlags(Qt::ItemIsEnabled);
    add->setForeground(m_spotterTable->palette().color(QPalette::PlaceholderText));
    QFont italic = add->font();
    italic.setItalic(true);
    add->setFont(italic);
    m_spotterTable->setItem(row, 0, add);
    m_spotterTable->setItem(row, 1, nullptr);
    m_spotterTable->setSpan(row, 0, 1, 2);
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
    QString error;
    if (!m_desk->importFrom(path, &error) && !s_fileAsker)
        QMessageBox::warning(this, tr("Import This Computer's Desk"), error);
    refresh();
}

void DeskSetupPanel::refreshPhones()
{
    const ShowWebAccess *web = m_doc->webAccess();
    if (web == nullptr || m_phones == nullptr)
        return;
    const ShowWebAccess::State state = web->state();
    const bool running = state == ShowWebAccess::Running || state == ShowWebAccess::CommandLine;
    // The port it runs on (-w's when it ran from the command line), else the setting's.
    int port = web->port();
    if (running && !web->url().isEmpty())
    {
        const QUrl url(web->url());
        if (url.port() > 0)
            port = url.port();
    }
    const bool reachable = web->isEnabled() && web->network();
    const QStringList urls = phoneAddresses(m_doc, port, QStringLiteral("spotter"));
    QString line;
    if (!web->isEnabled() && state != ShowWebAccess::CommandLine)
        line = tr("<b>Phones: web access is OFF.</b> A spotter's phone cannot reach this computer.");
    else if (!reachable && state != ShowWebAccess::CommandLine)
        line = tr("<b>Phones: web access is on for this computer only.</b> A phone cannot reach it.");
    else if (state == ShowWebAccess::Failed)
        line = tr("<b>Phones: web access did not start:</b> %1").arg(web->message().toHtmlEscaped());
    else if (urls.isEmpty())
        line = tr("<b>Phones: no network.</b> Join this computer to the show Wi-Fi's network.");
    else
    {
        QStringList shown;
        for (const QString &u : urls)
            shown << QStringLiteral("<b>%1</b>").arg(u.toHtmlEscaped());
        line = tr("Phones open %1 on the show Wi-Fi.").arg(shown.join(tr(" or ")));
    }
    m_webLine->setText(line);
    const bool off = !reachable && state != ShowWebAccess::CommandLine;
    m_webOn->setVisible(off);
    m_webOn->setText(web->isEnabled() ? tr("Let Phones Reach It") : tr("Turn On Web Access"));
    const QString phone = off || urls.isEmpty() || state == ShowWebAccess::Failed ? QString() : urls.first();
    m_webCopy->setVisible(!phone.isEmpty());
    {
        const QSignalBlocker block(m_webPick);
        m_webPick->clear();
        if (web->reach() == ShowWebAccess::AllNetworks)
            m_webPick->addItems(web->usableAddresses());
        m_webPick->setCurrentText(web->phoneHost());
    }
    m_webPick->setVisible(!phone.isEmpty() && m_webPick->count() > 1);
    m_webCopy->setProperty("url", phone);
    const QImage qr = phone.isEmpty() ? QImage() : QrEncoder::image(phone, 3);
    m_webQr->setProperty("qrUrl", phone);
    if (qr.isNull())
    {
        m_webQr->clear();
        m_webQr->hide();
    }
    else
    {
        m_webQr->setPixmap(QPixmap::fromImage(qr));
        m_webQr->setToolTip(tr("Point a phone camera here to open the spotter page: %1").arg(phone));
        m_webQr->show();
    }
    const bool pin = m_doc->operateSettings() != nullptr && m_doc->operateSettings()->hasPin();
    m_pinLine->setText(pin ? tr("PIN set: a phone asks for it before it can hold.")
                           : tr("No PIN: anyone on the Wi-Fi can hold a hazard."));
    m_pinLine->setStyleSheet(pin ? QString() : QStringLiteral("color: #a06000;"));
    m_setPin->setText(pin ? tr("Change PIN…") : tr("Set PIN…"));
}
