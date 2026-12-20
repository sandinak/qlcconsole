/*
  Q Light Controller Plus - qlcconsole
  connectioneditor.cpp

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
#include <QDialogButtonBox>
#include <QStackedWidget>
#include <QFormLayout>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QDir>
#include <QFile>
#include <QPushButton>
#include <QGroupBox>
#include <QComboBox>
#include <QLineEdit>
#include <QCheckBox>
#include <QSpinBox>
#include <QLabel>
#include <QMap>
#include <QSet>
#include <QScopeGuard>
#include <QTimer>
#include <climits>
#include <QHostAddress>

#include "connectioneditor.h"
#include "inputprofileeditor.h"
#include "audiosettingspanel.h"
#include "qlcfile.h"
#include "qlcinputprofile.h"
#include "inputdevicenotices.h"
#include "wleddevicesdialog.h"
#include "wledconfigcheck.h"
#include "olanodecheck.h"
#include "ioplugincache.h"
#include "inputoutputmap.h"
#include "qlcioplugin.h"
#include "outputpatch.h"
#include "networkroute.h"
#include "inputpatch.h"
#include "controlmap.h"
#include "statecolours.h"
#include "surfacelayout.h"
#include "patchundo.h"
#include "universe.h"
#include "doc.h"
#include "apputil.h"

#define ROLE_PLUGIN (Qt::UserRole)
#define ROLE_LINE   (Qt::UserRole + 1)
#define ROLE_NAME   (Qt::UserRole + 2)

/* A MIDI input's channel "every channel" (the plugin's MAX_MIDI_CHANNELS). */
static const int kMidiOmni = 16;

/* The target list's two entries that are not a port. */
#define TARGET_BROADCAST (-1)

ConnectionEditor::ConnectionEditor(Doc *doc, quint32 universe, const QString &pluginName,
                                   quint32 line, QWidget *parent)
    : QDialog(parent)
    , m_doc(doc)
    , m_patcher(new UniversePatcher(doc, this))
    , m_universe(universe)
    , m_origPlugin(pluginName)
    , m_origLine(line)
{
    Q_ASSERT(doc != nullptr);
    setObjectName(QStringLiteral("connectionEditor"));
    setWindowTitle(tr("Edit Connection"));
    setProperty("helpTopic", QStringLiteral("connections.md#editing-a-connection"));
    buildForm();
    load();
}

ConnectionEditor::~ConnectionEditor()
{
}

bool ConnectionEditor::edit(Doc *doc, quint32 universe, const QString &pluginName,
                            quint32 line, QWidget *parent, const QString &section)
{
    if (doc == nullptr || doc->inputOutputMap() == nullptr
            || doc->inputOutputMap()->universe(universe) == nullptr)
        return false;
    ConnectionEditor dlg(doc, universe, pluginName, line, parent);
    if (section.isEmpty() == false)
        dlg.focusSection(section);
    return dlg.exec() == QDialog::Accepted;
}

ConnectionEditor::Kind ConnectionEditor::kindOf(const QLCIOPlugin *plugin)
{
    if (plugin == nullptr)
        return KindNone;
    const QString name = plugin->name();
    if (name == QLatin1String("WLED"))
        return KindWled;
    if (plugin->supportsOutputTargets())
        return KindTargets;
    if (name == QLatin1String("E1.31"))
        return KindSacn;
    if (name.contains(QLatin1String("MIDI"), Qt::CaseInsensitive))
        return KindMidi;
    return KindDevice;
}

/*********************************************************************
 * The form
 *********************************************************************/

void ConnectionEditor::buildForm()
{
    /* The form scrolls up and down, OK and Cancel stay under it: it was
       taller than a laptop's screen (UX-34). */
    QWidget *body = new QWidget(this);
    QVBoxLayout *vl = new QVBoxLayout(body);
    vl->setContentsMargins(0, 0, 0, 0);

    // ---- Which universe, which protocol, which interface ----
    m_paneNote = new QLabel(this);
    m_paneNote->setObjectName(QStringLiteral("connPaneNote"));
    m_paneNote->setWordWrap(true);
    m_paneNote->setStyleSheet(QStringLiteral("QLabel { color: #d05a5a; }"));
    m_paneNote->hide();
    vl->addWidget(m_paneNote);
    /* The way out of a refusal that names another output: one click to it. */
    m_goOutputButton = new QPushButton(this);
    m_goOutputButton->setObjectName(QStringLiteral("connPaneGoOutput"));
    m_goOutputButton->hide();
    vl->addWidget(m_goOutputButton, 0, Qt::AlignLeft);
    connect(m_goOutputButton, &QPushButton::clicked, this, [this]() {
        const QString id = m_errorGoLeg;
        m_goOutputButton->hide();
        if (id.isEmpty() == false)
            emit showOutputRequested(m_universe, id);
    });
    m_paneNote->installEventFilter(this);

    QFormLayout *top = new QFormLayout;
    m_topForm = top;
    m_universeCombo = new QComboBox(this);
    m_universeCombo->setObjectName(QStringLiteral("connUniverse"));
    if (InputOutputMap *iom = m_doc->inputOutputMap())
    {
        foreach (Universe *u, iom->universes())
            if (u != nullptr)
                m_universeCombo->addItem(tr("%1: %2").arg(u->id() + 1).arg(u->name()), u->id());
    }
    top->addRow(tr("Universe:"), m_universeCombo);

    m_nameEdit = new QLineEdit(this);
    m_nameEdit->setObjectName(QStringLiteral("connName"));
    top->addRow(tr("Name:"), m_nameEdit);

    /* The same Slot as the Universes toolbar (board Q138): Tour, or House. */
    m_slotCombo = new QComboBox(this);
    m_slotCombo->setObjectName(QStringLiteral("connSlot"));
    m_slotCombo->addItem(RigOwner::displayName(RigOwner::Tour), int(RigOwner::Tour));
    m_slotCombo->addItem(RigOwner::displayName(RigOwner::House), int(RigOwner::House));
    m_slotCombo->setToolTip(tr("Which kind of fixture the show means to put in this universe: the tour "
                               "package, or a venue's house rig. The clash check lists a fixture in the "
                               "other kind's slot. With a venue applied, an output changed here is "
                               "that venue's (its file), and the show keeps its own."));
    top->addRow(tr("Slot:"), m_slotCombo);

    m_protocolCombo = new QComboBox(this);
    m_protocolCombo->setObjectName(QStringLiteral("connProtocol"));
    m_protocolCombo->addItem(tr("Not patched"), QString());
    if (m_doc->ioPluginCache() != nullptr)
    {
        foreach (QLCIOPlugin *p, m_doc->ioPluginCache()->plugins())
            if (p != nullptr && (p->capabilities() & QLCIOPlugin::Output)
                    && p->outputs().isEmpty() == false)
                m_protocolCombo->addItem(p->name(), p->name());
    }
    top->addRow(tr("Protocol:"), m_protocolCombo);

    /* Which interface: for Art-Net and sACN it follows from where the
       universe is sent (the network that address is on, or the route the
       system takes to it), so it is shown, not asked -- "shouldn't need to
       set interface anymore". Choosing one by hand stays a click away. */
    m_interfaceRow = new QWidget(this);
    QHBoxLayout *ifl = new QHBoxLayout(m_interfaceRow);
    ifl->setContentsMargins(0, 0, 0, 0);
    m_interfaceAuto = new QLabel(m_interfaceRow);
    m_interfaceAuto->setObjectName(QStringLiteral("connInterfaceAuto"));
    m_interfaceAuto->setWordWrap(true);
    m_interfaceAuto->setTextInteractionFlags(Qt::TextSelectableByMouse);
    ifl->addWidget(m_interfaceAuto, 1);
    m_interfaceCombo = new QComboBox(m_interfaceRow);
    m_interfaceCombo->setObjectName(QStringLiteral("connInterface"));
    ifl->addWidget(m_interfaceCombo, 1);
    m_interfaceChoose = new QPushButton(m_interfaceRow);
    m_interfaceChoose->setObjectName(QStringLiteral("connInterfaceChoose"));
    m_interfaceChoose->setAutoDefault(false);
    ifl->addWidget(m_interfaceChoose, 0, Qt::AlignTop);
    top->addRow(tr("Interface:"), m_interfaceRow);
    vl->addLayout(top);

    m_pendingNote = new QLabel(this);
    m_pendingNote->setObjectName(QStringLiteral("connPendingNote"));
    m_pendingNote->setWordWrap(true);
    m_pendingNote->setStyleSheet(QStringLiteral("QLabel { color: #a06000; }"));
    vl->addWidget(m_pendingNote);
    m_otherLegs = new QLabel(this);
    m_otherLegs->setObjectName(QStringLiteral("connOtherLegs"));
    m_otherLegs->setWordWrap(true);
    m_otherLegs->setStyleSheet(QStringLiteral("QLabel { color: #8a8e99; }"));
    vl->addWidget(m_otherLegs);

    // ---- The protocol's own settings, in place ----
    m_settingsBox = new QGroupBox(tr("Settings"), this);
    m_settingsBox->setObjectName(QStringLiteral("connSettingsBox"));
    QVBoxLayout *sv = new QVBoxLayout(m_settingsBox);
    m_settings = new QStackedWidget(m_settingsBox);
    m_settings->setObjectName(QStringLiteral("connSettings"));
    sv->addWidget(m_settings);

    // Not patched
    {
        QLabel *none = new QLabel(tr("Pick a protocol above to send this universe somewhere."));
        none->setObjectName(QStringLiteral("connPageNone"));
        none->setWordWrap(true);
        m_settings->addWidget(none);
    }
    // A node and port (Art-Net)
    {
        QWidget *page = new QWidget;
        page->setObjectName(QStringLiteral("connPageTargets"));
        QFormLayout *f = new QFormLayout(page);
        /* One control: type the node's address, or open the list for
           Broadcast and the nodes heard so far ("so I don't have to scroll
           all the available IPs to Another Address"). */
        m_targetCombo = new QComboBox(page);
        m_targetCombo->setObjectName(QStringLiteral("connTarget"));
        m_targetCombo->setEditable(true);
        m_targetCombo->setInsertPolicy(QComboBox::NoInsert);
        m_targetCombo->setCompleter(nullptr);
        m_targetCombo->setMinimumContentsLength(16);
        m_targetCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        m_targetIP = m_targetCombo->lineEdit();
        m_targetIP->setObjectName(QStringLiteral("connTargetIP"));
        /* Broadcast is the empty field, so typing an address starts
           clean -- there is no "Broadcast" to delete first. */
        m_targetIP->setPlaceholderText(tr("Broadcast — type a node's IP to send to it"));
        m_targetCombo->setToolTip(tr("Where this universe is sent. Type a node's IP address to "
                                     "send to that node only, or open the list for Broadcast and "
                                     "the nodes heard on the network. A universe newly given "
                                     "Art-Net sends nothing until you do one or the other. Any IP "
                                     "is accepted and saved; \"Not connected\" beside it means "
                                     "this computer is not on that IP's network right now, and "
                                     "nothing is sent until it is."));
        /* A short status beside the address: it is never a reason to refuse it. */
        QWidget *sendRow = new QWidget(page);
        QHBoxLayout *sendLay = new QHBoxLayout(sendRow);
        sendLay->setContentsMargins(0, 0, 0, 0);
        sendLay->addWidget(m_targetCombo, 1);
        m_targetReach = new QLabel(sendRow);
        m_targetReach->setObjectName(QStringLiteral("connTargetReach"));
        m_targetReach->setStyleSheet(QStringLiteral("QLabel { color: #a06000; }"));
        sendLay->addWidget(m_targetReach);
        f->addRow(tr("Send To:"), sendRow);
        m_targetNote = new QLabel(page);
        m_targetNote->setObjectName(QStringLiteral("connTargetNote"));
        m_targetNote->setWordWrap(true);
        f->addRow(QString(), m_targetNote);
        m_targetPort = new QLineEdit(page);
        m_targetPort->setObjectName(QStringLiteral("connTargetPort"));
        m_targetPort->setPlaceholderText(tr("A number (15) or 0:0:15"));
        m_targetPort->setToolTip(tr("The Art-Net universe on the node: a number from 0 to "
                                    "32767, or net:subnet:universe (net 0-127, subnet and "
                                    "universe 0-15). 15 is 0:0:15, 300 is 1:2:12."));
        f->addRow(tr("Universe on the Node:"), m_targetPort);
        m_transmitMode = new QComboBox(page);
        m_transmitMode->setObjectName(QStringLiteral("connTransmitMode"));
        m_transmitMode->addItems(QStringList() << QStringLiteral("Standard")
                                 << QStringLiteral("Full") << QStringLiteral("Partial"));
        m_transmitMode->setToolTip(tr("Standard sends the universe when a channel changes, plus a "
                                      "refresh every few seconds; Full sends every frame; Partial "
                                      "sends only the channels in use."));
        f->addRow(tr("Transmit Mode:"), m_transmitMode);
        m_targetOla = new QLabel(page);
        m_targetOla->setObjectName(QStringLiteral("connTargetOla"));
        m_targetOla->setWordWrap(true);
        m_targetOla->setTextInteractionFlags(Qt::TextSelectableByMouse);
        m_targetOla->hide();
        f->addRow(QString(), m_targetOla);
        m_settings->addWidget(page);
    }
    // sACN
    {
        QWidget *page = new QWidget;
        page->setObjectName(QStringLiteral("connPageSacn"));
        QFormLayout *f = new QFormLayout(page);
        m_sacnUniverse = new QSpinBox(page);
        m_sacnUniverse->setObjectName(QStringLiteral("connSacnUniverse"));
        m_sacnUniverse->setRange(1, 63999);
        f->addRow(tr("sACN Universe:"), m_sacnUniverse);
        m_sacnMulticast = new QCheckBox(tr("Multicast"), page);
        m_sacnMulticast->setObjectName(QStringLiteral("connSacnMulticast"));
        f->addRow(QString(), m_sacnMulticast);
        m_sacnIP = new QLineEdit(page);
        m_sacnIP->setObjectName(QStringLiteral("connSacnIP"));
        m_sacnIP->setPlaceholderText(tr("Type the receiver's IP to unicast"));
        f->addRow(tr("Unicast To:"), m_sacnIP);
        m_sacnPriority = new QSpinBox(page);
        m_sacnPriority->setObjectName(QStringLiteral("connSacnPriority"));
        m_sacnPriority->setRange(0, 200);
        m_sacnPriority->setToolTip(tr("A receiver hearing this universe from two sources "
                                      "takes the higher priority (default 100)"));
        f->addRow(tr("Priority:"), m_sacnPriority);
        m_sacnMode = new QComboBox(page);
        m_sacnMode->setObjectName(QStringLiteral("connSacnMode"));
        m_sacnMode->addItems(QStringList() << QStringLiteral("Full") << QStringLiteral("Partial"));
        f->addRow(tr("Transmit Mode:"), m_sacnMode);
        m_sacnOla = new QLabel(page);
        m_sacnOla->setObjectName(QStringLiteral("connSacnOla"));
        m_sacnOla->setWordWrap(true);
        m_sacnOla->setTextInteractionFlags(Qt::TextSelectableByMouse);
        m_sacnOla->hide();
        f->addRow(QString(), m_sacnOla);
        m_settings->addWidget(page);
    }
    // WLED
    {
        QWidget *page = new QWidget;
        page->setObjectName(QStringLiteral("connPageWled"));
        QVBoxLayout *l = new QVBoxLayout(page);
        m_wledNote = new QLabel(page);
        m_wledNote->setWordWrap(true);
        l->addWidget(m_wledNote);
        m_wledButton = new QPushButton(UniversePatcher::retargetText(QStringLiteral("WLED")), page);
        m_wledButton->setObjectName(QStringLiteral("connWledDevices"));
        l->addWidget(m_wledButton, 0, Qt::AlignLeft);
        m_wledStatus = new QLabel(page);
        m_wledStatus->setObjectName(QStringLiteral("connWledStatus"));
        m_wledStatus->setWordWrap(true);
        m_wledStatus->setTextInteractionFlags(Qt::TextSelectableByMouse);
        m_wledStatus->hide();
        l->addWidget(m_wledStatus);
        /* "Send there instead?": the universe points where nothing answers,
           its fixture's WLED answers at its own address. */
        m_wledSendThere = new QPushButton(page);
        m_wledSendThere->setObjectName(QStringLiteral("connWledSendThere"));
        m_wledSendThere->hide();
        l->addWidget(m_wledSendThere, 0, Qt::AlignLeft);
        connect(m_wledSendThere, &QPushButton::clicked, this, [this]() {
            if (WledConfigCheck *check = WledConfigCheck::instance())
                if (check->sendThere(m_universe))
                {
                    loadSettings();
                    emit changed();
                }
        });
        l->addStretch(1);
        m_settings->addWidget(page);
    }
    // MIDI
    {
        QWidget *page = new QWidget;
        page->setObjectName(QStringLiteral("connPageMidi"));
        QFormLayout *f = new QFormLayout(page);
        m_midiMode = new QComboBox(page);
        m_midiMode->setObjectName(QStringLiteral("connMidiMode"));
        m_midiMode->addItems(QStringList() << QStringLiteral("Control Change")
                             << QStringLiteral("Note Velocity") << QStringLiteral("Program Change"));
        f->addRow(tr("MIDI Output Mode:"), m_midiMode);
        m_settings->addWidget(page);
    }
    // A device: the interface is the widget
    {
        QWidget *page = new QWidget;
        page->setObjectName(QStringLiteral("connPageDevice"));
        QVBoxLayout *l = new QVBoxLayout(page);
        m_deviceNote = new QLabel(page);
        m_deviceNote->setObjectName(QStringLiteral("connDeviceNote"));
        m_deviceNote->setWordWrap(true);
        l->addWidget(m_deviceNote);
        l->addStretch(1);
        m_settings->addWidget(page);
    }
    /* The plugin's own settings window: per widget, per protocol, not per
       patch (a USB widget's output speed, Art-Net's interfaces). It stays a
       window of its own -- the plugins only have it as one. */
    m_configureButton = new QPushButton(m_settingsBox);
    m_configureButton->setObjectName(QStringLiteral("connConfigurePlugin"));
    m_configureButton->setToolTip(tr("Opens the protocol's own settings window."));
    sv->addWidget(m_configureButton, 0, Qt::AlignLeft);
    vl->addWidget(m_settingsBox);

    // ---- The universe: input, feedback, passthrough ----
    m_inputBox = new QGroupBox(tr("Input && Feedback"), this);
    m_inputBox->setObjectName(QStringLiteral("connInputBox"));
    QFormLayout *inf = new QFormLayout(m_inputBox);
    m_inputCombo = new QComboBox(m_inputBox);
    m_inputCombo->setObjectName(QStringLiteral("connInput"));
    m_inputCombo->addItem(tr("None"));
    m_feedbackCombo = new QComboBox(m_inputBox);
    m_feedbackCombo->setObjectName(QStringLiteral("connFeedback"));
    m_feedbackCombo->addItem(tr("None"));
    fillLineLists();
    inf->addRow(tr("Input:"), m_inputCombo);
    m_profileCombo = new QComboBox(m_inputBox);
    m_profileCombo->setObjectName(QStringLiteral("connProfile"));
    m_profileCombo->addItem(tr("None"), QString());
    if (m_doc->inputOutputMap() != nullptr)
    {
        QStringList profiles = m_doc->inputOutputMap()->profileNames();
        profiles.sort();
        foreach (const QString &pn, profiles)
            m_profileCombo->addItem(pn, pn);
    }
    /* Edit the profile chosen, as the Universes tab's profile cell does. */
    m_profileEdit = new QPushButton(tr("Edit…"), m_inputBox);
    m_profileEdit->setObjectName(QStringLiteral("connProfileEdit"));
    m_profileEdit->setToolTip(tr("Open the chosen input profile in the profile editor: what each "
                                 "control of the board is called and does"));
    /* The buttons on a row of their own: three beside the list made the
       pane wider than a small window's. */
    QWidget *profileRow = new QWidget(m_inputBox);
    QHBoxLayout *profileLay = new QHBoxLayout(profileRow);
    profileLay->setContentsMargins(0, 0, 0, 0);
    profileLay->setSpacing(2);
    profileLay->addWidget(m_profileEdit);
    m_profileNew = new QPushButton(tr("New…"), m_inputBox);
    m_profileNew->setObjectName(QStringLiteral("connProfileNew"));
    m_profileNew->setToolTip(tr("Make a new input profile, for a controller none of these describes"));
    m_profileDelete = new QPushButton(tr("Delete"), m_inputBox);
    m_profileDelete->setObjectName(QStringLiteral("connProfileDelete"));
    m_profileDelete->setToolTip(tr("Delete the chosen input profile's file"));
    m_profileDelete->setEnabled(false);
    profileLay->addWidget(m_profileNew);
    profileLay->addWidget(m_profileDelete);
    foreach (QPushButton *b, QList<QPushButton *>() << m_profileEdit << m_profileNew << m_profileDelete)
        b->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);   // shrink with the pane, not widen it
    connect(m_profileNew, &QPushButton::clicked, this, &ConnectionEditor::slotNewProfile);
    connect(m_profileDelete, &QPushButton::clicked, this, &ConnectionEditor::slotDeleteProfile);
    inf->addRow(tr("Input Profile:"), m_profileCombo);
    /* No stretch after them: an Ignored button next to a stretch is given
       no width at all (layoutsanity: zero-size Edit…, New…, Delete). They
       share the row instead. */
    inf->addRow(QString(), profileRow);
    /* The board's own stop guard (board Q392): set here, once a board, and
       saved with the show; its map shows it. Not a patch setting: it takes
       effect at once, nothing to commit. */
    m_stopShift = new QCheckBox(tr("Stop needs Shift"), m_inputBox);
    m_stopShift->setObjectName(QStringLiteral("connStopNeedsShift"));
    inf->addRow(QString(), m_stopShift);
    connect(m_stopShift, &QCheckBox::toggled, this, [this](bool on) {
        if (m_loading || !m_stopShift->isEnabled())
            return;
        const QString board = m_profileCombo->currentData().toString();
        if (ControlMap *cm = m_doc->controlMap())
            cm->setShiftGuardStop(board, on ? ControlMap::GuardOn : ControlMap::GuardOff);
    });
    connect(m_profileCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) {
                const bool has = !m_profileCombo->currentData().toString().isEmpty();
                m_profileEdit->setEnabled(has);
                m_profileDelete->setEnabled(has);
                updateStopShift();
            });
    connect(m_profileEdit, &QPushButton::clicked, this, [this]() {
        InputOutputMap *iom = m_doc->inputOutputMap();
        QLCInputProfile *profile = iom != nullptr ? iom->profile(m_profileCombo->currentData().toString()) : nullptr;
        if (profile == nullptr)
            return;
        InputProfileEditor ite(this, profile, iom);
        if (ite.exec() != QDialog::Accepted)
            return;
        *profile = *ite.profile();
        if (!profile->saveXML(profile->path()))
            QMessageBox::warning(this, tr("Saving failed"), tr("Unable to save %1").arg(profile->name()));
    });
    m_midiChannel = new QComboBox(m_inputBox);
    m_midiChannel->setObjectName(QStringLiteral("connMidiChannel"));
    /* The MIDI plugin's own numbering: 0-15 are channels 1-16, and 16
       (MAX_MIDI_CHANNELS) is every channel -- an input's default. */
    m_midiChannel->addItem(tr("All channels"), kMidiOmni);
    for (int ch = 1; ch <= 16; ch++)
        m_midiChannel->addItem(tr("Channel %1").arg(ch), ch - 1);
    inf->addRow(tr("MIDI Input Channel:"), m_midiChannel);
    m_artnetInUni = new QSpinBox(m_inputBox);
    m_artnetInUni->setObjectName(QStringLiteral("connArtNetInputUniverse"));
    m_artnetInUni->setRange(0, 32767);
    m_artnetInUni->setToolTip(tr("Which Art-Net universe this input listens to."));
    inf->addRow(tr("Art-Net Input Universe:"), m_artnetInUni);
    inf->addRow(tr("Feedback To:"), m_feedbackCombo);
    m_feedbackIP = new QLineEdit(m_inputBox);
    m_feedbackIP->setObjectName(QStringLiteral("connFeedbackIP"));
    m_feedbackIP->setPlaceholderText(tr("Empty: broadcast"));
    inf->addRow(tr("Feedback Address:"), m_feedbackIP);
    m_feedbackPort = new QLineEdit(m_inputBox);
    m_feedbackPort->setObjectName(QStringLiteral("connFeedbackPort"));
    m_feedbackPort->setPlaceholderText(tr("A number (15) or 0:0:15"));
    inf->addRow(tr("Feedback Universe:"), m_feedbackPort);
    m_passthrough = new QCheckBox(tr("Passthrough"), m_inputBox);
    m_passthrough->setObjectName(QStringLiteral("connPassthrough"));
    m_passthrough->setToolTip(tr("Pass incoming values straight through to the output "
                                 "instead of into the engine"));
    inf->addRow(QString(), m_passthrough);
    vl->addWidget(m_inputBox);
    vl->addStretch(1);          // tall (a pane beside a list): spare height below, not inside

    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_buttons = buttons;
    connect(buttons, &QDialogButtonBox::accepted, this, &ConnectionEditor::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &ConnectionEditor::reject);
    QVBoxLayout *dialogLayout = new QVBoxLayout(this);
    dialogLayout->addWidget(AppUtil::verticalScroller(body, this), 1);
    dialogLayout->addWidget(buttons);

    connect(m_universeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &ConnectionEditor::slotUniverseChanged);
    connect(m_protocolCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &ConnectionEditor::slotProtocolChanged);
    connect(m_interfaceCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &ConnectionEditor::slotInterfaceChanged);
    connect(m_targetCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &ConnectionEditor::slotTargetChanged);
    connect(m_targetCombo, QOverload<int>::of(&QComboBox::activated),
            this, &ConnectionEditor::slotTargetChanged);
    connect(m_targetIP, &QLineEdit::textEdited, this, &ConnectionEditor::slotTargetTyped);
    connect(m_targetPort, &QLineEdit::editingFinished, this, &ConnectionEditor::slotPortCommitted);
    connect(m_feedbackPort, &QLineEdit::editingFinished, this, [this]() {
        quint32 pa = 0;
        if (UniversePatcher::parsePortAddress(m_feedbackPort->text(), pa))
            m_feedbackPort->setText(UniversePatcher::portAddressText(pa));
    });
    connect(m_interfaceChoose, &QPushButton::clicked, this, &ConnectionEditor::slotChooseInterface);
    connect(m_sacnMulticast, &QCheckBox::toggled, this, &ConnectionEditor::slotSacnMulticastToggled);
    connect(m_sacnIP, &QLineEdit::textEdited, this, &ConnectionEditor::slotSacnTyped);
    connect(m_inputCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &ConnectionEditor::slotInputChanged);
    connect(m_feedbackCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &ConnectionEditor::slotFeedbackChanged);
    connect(m_configureButton, &QPushButton::clicked, this, &ConnectionEditor::slotConfigurePlugin);
    connect(m_wledButton, &QPushButton::clicked, this, &ConnectionEditor::slotWledDevices);
    if (WledConfigCheck *check = WledConfigCheck::instance())
        connect(check, &WledConfigCheck::writeChanged, this, &ConnectionEditor::updateWledStatus);
    /* The OLA node at the address as it is typed: asked, and said under
       the settings once it answers. */
    connect(m_targetIP, &QLineEdit::textChanged, this, &ConnectionEditor::updateOlaStatus);
    connect(m_targetPort, &QLineEdit::textChanged, this, &ConnectionEditor::updateOlaStatus);
    connect(m_sacnIP, &QLineEdit::textChanged, this, &ConnectionEditor::updateOlaStatus);
    connect(m_sacnUniverse, QOverload<int>::of(&QSpinBox::valueChanged),
            this, &ConnectionEditor::updateOlaStatus);
    connect(m_sacnMulticast, &QCheckBox::toggled, this, &ConnectionEditor::updateOlaStatus);
    if (OlaNodeCheck *check = OlaNodeCheck::instance())
        connect(check, &OlaNodeCheck::changed, this, &ConnectionEditor::updateOlaStatus);
}

void ConnectionEditor::updateOlaStatus()
{
    if (m_targetOla == nullptr || m_sacnOla == nullptr)
        return;
    OlaNodeCheck *check = OlaNodeCheck::instance();
    QLCIOPlugin *p = pickedPlugin();
    const Kind kind = kindOf(p);
    QLabel *label = kind == KindTargets && p != nullptr && p->name() == QLatin1String("ArtNet")
                    ? m_targetOla : kind == KindSacn ? m_sacnOla : nullptr;
    QString text;
    bool bad = false;
    const UniversePatcher::Destination d = destination();
    if (check != nullptr && label != nullptr && d.kind == UniversePatcher::Destination::Unicast)
    {
        OlaNodeCheck::Target t;
        t.universe = m_universe;
        t.ip = d.address;
        bool known = true;
        if (kind == KindTargets)
        {
            /* As it would be saved: nothing typed is the first free port
               on that node (validated()). */
            t.protocol = OlaNodeCheck::ArtNet;
            const QString txt = m_targetPort->text().trimmed();
            t.address = txt.isEmpty() ? firstFreePort(p->name(), d.address) : m_universe;
            if (txt.isEmpty() == false && UniversePatcher::parsePortAddress(txt, t.address) == false)
                known = false;
        }
        else
        {
            t.protocol = OlaNodeCheck::Sacn;
            t.address = quint32(m_sacnUniverse->value());
        }
        OlaNodeCheck::Node node;
        if (known && check->node(d.address, &node))
        {
            const OlaNodeCheck::Finding f = OlaNodeCheck::evaluate(t, node);
            bad = f.problems.isEmpty() == false;
            QStringList lines = bad ? f.problems : QStringList(f.ok);
            lines << f.notes;
            for (QString &line : lines)
                if (line.isEmpty() == false)
                    line[0] = line.at(0).toUpper();
            text = (bad ? QStringLiteral("⚠ ") : QString()) + lines.join(QLatin1Char('\n'));
        }
        check->probe(d.address);
    }
    foreach (QLabel *each, QList<QLabel *>() << m_targetOla << m_sacnOla)
    {
        const bool shown = each == label && text.isEmpty() == false;
        each->setText(shown ? text : QString());
        each->setToolTip(shown ? tr("Read from the OLA node's own patch (its OLA page, port %1). "
                                    "Nothing is changed on the node from here.")
                                     .arg(check != nullptr ? check->webPort() : 9090)
                               : QString());
        each->setStyleSheet(QStringLiteral("QLabel { %1 }")
                                .arg(StateColours::textStyle(bad ? StateColours::Warn : StateColours::Muted)));
        each->setVisible(shown);
    }
}

void ConnectionEditor::updateWledStatus()
{
    WledConfigCheck *check = WledConfigCheck::instance();
    QStringList lines;
    bool failed = false;
    if (check != nullptr && kindOf(pickedPlugin()) == KindWled && editedPatch() != nullptr)
    {
        foreach (const QString &ip, WledConfigCheck::wledIps(m_doc, m_universe))
        {
            const QString said = check->writeStatus(ip);
            if (said.isEmpty())
                continue;
            const bool bad = check->writeFailed(ip);
            failed = failed || bad;
            lines << (bad ? QStringLiteral("⚠ ") : QString()) + said;
        }
    }
    m_wledStatus->setText(lines.join(QStringLiteral("\n")));
    m_wledStatus->setStyleSheet(failed ? QStringLiteral("QLabel { color: #d05a5a; }")
                                       : QStringLiteral("QLabel { color: #8a8e99; }"));
    m_wledStatus->setVisible(lines.isEmpty() == false);
    const QString there = check != nullptr && kindOf(pickedPlugin()) == KindWled
                          ? check->suggestedIp(m_universe) : QString();
    m_wledSendThere->setText(tr("Send to %1").arg(there));
    m_wledSendThere->setVisible(there.isEmpty() == false);
}

QStringList ConnectionEditor::lineLabels(QLCIOPlugin *p, bool output) const
{
    QStringList labels;
    if (p == nullptr)
        return labels;
    /* As every line row in the Connections tree reads: the operator's name
       for it wins over the NIC's. */
    const QStringList lines = output ? p->outputs() : p->inputs();
    for (int i = 0; i < lines.count(); i++)
    {
        const QString ifname = p->lineDescription(quint32(i), output);
        const QString alias = m_doc->inputOutputMap()
            ? m_doc->inputOutputMap()->lineAlias(p->name(), lines.at(i)) : QString();
        const QString shown = alias.isEmpty() ? ifname : alias;
        labels << (shown.isEmpty() ? lines.at(i) : tr("%1 (%2)").arg(shown, lines.at(i)));
    }
    return labels;
}

quint32 ConnectionEditor::pickedLineNow(const QComboBox *combo, bool output) const
{
    const QString plugin = combo->currentData(ROLE_PLUGIN).toString();
    const QString name = combo->currentData(ROLE_NAME).toString();
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (plugin.isEmpty() || iom == nullptr)
        return UINT_MAX;
    const QStringList lines = output ? iom->pluginOutputs(plugin) : iom->pluginInputs(plugin);
    const int listed = combo->currentData(ROLE_LINE).toInt();
    if (listed >= 0 && listed < lines.count() && lines.at(listed) == name)
        return quint32(listed);
    const int now = int(lines.indexOf(name));
    return now >= 0 ? quint32(now) : UINT_MAX;
}

void ConnectionEditor::fillLineLists()
{
    /* The lines as they are now, not as they were when the form was made:
       the pane lives as long as Connections does, and a board plugged in
       since (bench 5: the PMJ was missing from Input) or a port gone (every
       line after it moved up: a feedback chosen on Network RTP Session 1
       went to the iCON P1-M listed there now) has to be read again. What
       is picked stays picked, by its name. */
    const bool wasLoading = m_loading;
    m_loading = true;
    struct Pick { QString plugin, name; };
    const Pick in { m_inputCombo->currentData(ROLE_PLUGIN).toString(), m_inputCombo->currentData(ROLE_NAME).toString() };
    const Pick fb { m_feedbackCombo->currentData(ROLE_PLUGIN).toString(), m_feedbackCombo->currentData(ROLE_NAME).toString() };
    while (m_inputCombo->count() > 1)
        m_inputCombo->removeItem(m_inputCombo->count() - 1);
    while (m_feedbackCombo->count() > 1)
        m_feedbackCombo->removeItem(m_feedbackCombo->count() - 1);
    if (m_doc->ioPluginCache() != nullptr)
    {
        foreach (QLCIOPlugin *p, m_doc->ioPluginCache()->plugins())
        {
            if (p == nullptr)
                continue;
            if (p->capabilities() & QLCIOPlugin::Input)
            {
                const QStringList lines = p->inputs();
                const QStringList labels = lineLabels(p, false);
                for (int i = 0; i < labels.count(); i++)
                {
                    m_inputCombo->addItem(tr("%1: %2").arg(p->name(), labels.at(i)));
                    m_inputCombo->setItemData(m_inputCombo->count() - 1, p->name(), ROLE_PLUGIN);
                    m_inputCombo->setItemData(m_inputCombo->count() - 1, i, ROLE_LINE);
                    m_inputCombo->setItemData(m_inputCombo->count() - 1, lines.value(i), ROLE_NAME);
                }
            }
            /* Feedback is a capability of its own: a plugin that outputs
               DMX cannot necessarily send anything back. */
            if (p->capabilities() & QLCIOPlugin::Feedback)
            {
                const QStringList lines = p->outputs();
                const QStringList labels = lineLabels(p, true);
                for (int i = 0; i < labels.count(); i++)
                {
                    m_feedbackCombo->addItem(tr("%1: %2").arg(p->name(), labels.at(i)));
                    m_feedbackCombo->setItemData(m_feedbackCombo->count() - 1, p->name(), ROLE_PLUGIN);
                    m_feedbackCombo->setItemData(m_feedbackCombo->count() - 1, i, ROLE_LINE);
                    m_feedbackCombo->setItemData(m_feedbackCombo->count() - 1, lines.value(i), ROLE_NAME);
                }
            }
        }
    }
    auto find = [](QComboBox *c, const Pick &p) {
        if (p.plugin.isEmpty())
            return 0;
        for (int i = 1; i < c->count(); i++)
            if (c->itemData(i, ROLE_PLUGIN).toString() == p.plugin && c->itemData(i, ROLE_NAME).toString() == p.name)
                return i;
        return 0;
    };
    m_inputCombo->setCurrentIndex(find(m_inputCombo, in));
    m_feedbackCombo->setCurrentIndex(find(m_feedbackCombo, fb));
    m_loading = wasLoading;
}

/*********************************************************************
 * Filling it in
 *********************************************************************/

OutputPatch *ConnectionEditor::editedPatch() const
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    Universe *u = iom != nullptr ? iom->universe(m_universe) : nullptr;
    if (u == nullptr || m_origIndex < 0 || m_origIndex >= u->outputPatchesCount())
        return nullptr;
    return u->outputPatch(m_origIndex);
}

QVariant ConnectionEditor::origParam(const QString &key) const
{
    /* Only the patch's own values, and only while the protocol is the one it
       has: absent is the plugin's default, not zero. */
    OutputPatch *op = editedPatch();
    if (op == nullptr && m_pend.plugin.isEmpty() == false && pickedPluginName() == m_pend.plugin)
        return m_pend.params.contains(key) ? m_pend.params.value(key) : QVariant();
    if (op == nullptr || pickedPluginName() != m_origPlugin)
        return QVariant();
    const QMap<QString, QVariant> pp = op->getPluginParameters();
    return pp.contains(key) ? pp.value(key) : QVariant();
}

void ConnectionEditor::load()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    Universe *u = iom != nullptr ? iom->universe(m_universe) : nullptr;
    if (u == nullptr)
        return;
    fillLineLists();
    m_loading = true;

    /* The leg: the one asked for; else (it moved to another interface, say)
       the first on that protocol; else the first that is really there. */
    int wanted = -1, samePlugin = -1, first = -1;
    for (int i = 0; i < u->outputPatchesCount(); i++)
    {
        OutputPatch *op = u->outputPatch(i);
        if (op == nullptr || op->plugin() == nullptr || op->isPending())
            continue;
        if (first < 0)
            first = i;
        if (op->plugin()->name() == m_origPlugin)
        {
            if (samePlugin < 0)
                samePlugin = i;
            if (wanted < 0 && op->output() == m_origLine)
                wanted = i;
        }
    }
    m_origIndex = wanted >= 0 ? wanted : samePlugin >= 0 ? samePlugin : first;
    /* One output asked for by its row (setLeg()): that one, whatever the
       others are. Gone since (removed, moved): the first, as always. */
    m_pend = PendingLeg();
    const QList<Universe::OfflinePatch> records = u->offlinePatches();
    auto livePick = [&](int i) {
        OutputPatch *op = i >= 0 && i < u->outputPatchesCount() ? u->outputPatch(i) : nullptr;
        return op != nullptr && op->plugin() != nullptr && op->isPending() == false;
    };
    auto keptPick = [&](int i) {
        OutputPatch *op = i >= 0 && i < u->outputPatchesCount() ? u->outputPatch(i) : nullptr;
        return op != nullptr && op->plugin() != nullptr && op->isPending();
    };
    auto recordPick = [&](int i) {
        return i >= 0 && i < records.count() && records.at(i).tag == Universe::OutputPatchTag
               && m_doc->ioPluginCache() != nullptr
               && m_doc->ioPluginCache()->plugin(records.at(i).plugin) != nullptr;
    };
    /* By what it is, not where it was: the kept-patch retry or an apply
       may have moved it (a record opened, another output gone before it). */
    if (m_legPick == PickLive || m_legPick == PickKept || m_legPick == PickRecord)
    {
        LegPick now = PickAuto;
        int at = -1;
        if (m_legPickId.isEmpty() == false && findLeg(u, m_legPickId, &now, &at))
        {
            m_legPick = now;
            m_legPickIndex = at;
        }
        else
            m_legPick = PickAuto;
    }
    if ((m_legPick == PickLive && livePick(m_legPickIndex) == false)
            || (m_legPick == PickKept && keptPick(m_legPickIndex) == false)
            || (m_legPick == PickRecord && recordPick(m_legPickIndex) == false))
        m_legPick = PickAuto;
    if (m_legPick == PickLive)
        m_origIndex = m_legPickIndex;
    else if (m_legPick == PickKept)
    {
        OutputPatch *op = u->outputPatch(m_legPickIndex);
        m_origIndex = -1;
        m_pend.plugin = op->plugin()->name();
        m_pend.uid = op->outputName();
        m_pend.held = op->isHeld() ? op->heldReason() : QString();
        m_pend.params = op->getPluginParameters();
        m_pend.opIndex = m_legPickIndex;
    }
    else if (m_legPick == PickRecord)
    {
        const Universe::OfflinePatch &rec = records.at(m_legPickIndex);
        m_origIndex = -1;
        m_pend.plugin = rec.plugin;
        m_pend.uid = rec.uid;
        m_pend.params = rec.params;
        m_pend.line = rec.line;
        m_pend.network = rec.network;
        m_pend.offlineIndex = m_legPickIndex;
    }
    else if (m_legPick == PickNew)
        m_origIndex = -1;
    /* Nothing live, but a leg kept for an interface this computer lacks: it is
       still where the universe goes, so it is what the form shows. */
    if (m_origIndex < 0 && m_legPick == PickAuto)
    {
        for (int i = 0; m_pend.plugin.isEmpty() && i < u->outputPatchesCount(); i++)
        {
            OutputPatch *op = u->outputPatch(i);
            if (op != nullptr && op->plugin() != nullptr && op->isPending())
            {
                m_pend.plugin = op->plugin()->name();
                m_pend.uid = op->outputName();
                m_pend.held = op->isHeld() ? op->heldReason() : QString();
                m_pend.params = op->getPluginParameters();
                m_pend.opIndex = i;
            }
        }
        const QList<Universe::OfflinePatch> kept = u->offlinePatches();
        for (int i = 0; m_pend.plugin.isEmpty() && i < kept.count(); i++)
        {
            const Universe::OfflinePatch &op = kept.at(i);
            if (op.tag == Universe::OutputPatchTag && m_doc->ioPluginCache() != nullptr
                    && m_doc->ioPluginCache()->plugin(op.plugin) != nullptr)
            {
                m_pend.plugin = op.plugin;
                m_pend.uid = op.uid;
                m_pend.params = op.params;
                m_pend.line = op.line;
                m_pend.network = op.network;
                m_pend.offlineIndex = i;
            }
        }
    }
    QStringList others;
    for (int i = 0; i < u->outputPatchesCount(); i++)
    {
        OutputPatch *op = u->outputPatch(i);
        if (op == nullptr || op->plugin() == nullptr || op->isPending())
            continue;
        if (i == m_origIndex)
        {
            m_origPlugin = op->plugin()->name();
            m_origLine = op->output();
        }
        else
            others << m_patcher->outputLegText(op);
    }
    if (m_origIndex < 0)
        m_origPlugin.clear();
    m_otherLegs->setText(others.isEmpty() ? QString()
                         : tr("Also goes out: %1").arg(others.join(QStringLiteral(" · "))));
    m_otherLegs->setVisible(others.isEmpty() == false);

    /* The other kept legs: never touched from here (the form edits one leg). */
    QStringList pending;
    const QList<Universe::OfflinePatch> offline = u->offlinePatches();
    for (int i = 0; i < offline.count(); i++)
    {
        const Universe::OfflinePatch &p = offline.at(i);
        if (p.tag != Universe::InputPatchTag && p.tag != Universe::FeedbackPatchTag
                && i != m_pend.offlineIndex)
            pending << (p.uid.isEmpty() ? p.plugin : tr("%1 \"%2\"").arg(p.plugin, p.uid));
    }
    for (int i = 0; i < u->outputPatchesCount(); i++)
        if (OutputPatch *op = u->outputPatch(i))
            if (op->isPending() && i != m_pend.opIndex)
                pending << op->pluginName();
    m_pendingNote->setText(pending.isEmpty() ? QString()
        : tr("Also patched to %1, which is not here now: kept as saved.")
              .arg(pending.join(QStringLiteral(", "))));
    m_pendingNote->setVisible(pending.isEmpty() == false);

    m_universeCombo->setCurrentIndex(qMax(0, m_universeCombo->findData(m_universe)));
    if (m_paneTitle != nullptr)
    {
        /* Sent two or more ways: which of them the form is on, numbered as
           the list's rows are. */
        const QList<QPair<LegPick, int> > legs = outputLegs(u);
        QString which;
        if (m_legPick == PickNew)
            which = tr(" · New output");
        else if (legs.count() > 1)
        {
            int n = -1;
            for (int i = 0; n < 0 && i < legs.count(); i++)
            {
                const bool record = legs.at(i).first == PickRecord;
                const int at = legs.at(i).second;
                if ((record == false && (at == m_origIndex || (m_origIndex < 0 && at == m_pend.opIndex)))
                        || (record && m_origIndex < 0 && at == m_pend.offlineIndex))
                    n = i;
            }
            if (n >= 0)
                which = tr(" · Output %1 of %2").arg(n + 1).arg(legs.count());
        }
        m_paneTitle->setText(tr("Universe %1: %2").arg(m_universe + 1).arg(u->name()) + which);
    }
    m_nameEdit->setText(u->name());
    m_slotCombo->setCurrentIndex(qMax(0, m_slotCombo->findData(int(iom->universeSlotOwner(int(m_universe))))));
    m_protocolCombo->setCurrentIndex(qMax(0, m_protocolCombo->findData(
        m_origPlugin.isEmpty() ? m_pend.plugin : m_origPlugin)));
    m_loading = false;
    slotProtocolChanged();

    // The universe's input, profile, feedback and passthrough.
    m_loading = true;
    InputPatch *ip = u->inputPatch();
    int inIdx = 0;
    if (ip != nullptr && ip->plugin() != nullptr)
    {
        for (int i = 1; i < m_inputCombo->count(); i++)
            if (m_inputCombo->itemData(i, ROLE_PLUGIN).toString() == ip->plugin()->name()
                    && m_inputCombo->itemData(i, ROLE_LINE).toUInt() == ip->input())
                inIdx = i;
    }
    m_inputCombo->setCurrentIndex(inIdx);
    m_profileCombo->setCurrentIndex(qMax(0, m_profileCombo->findData(ip != nullptr ? ip->profileName()
                                                                                   : QString())));
    const QMap<QString, QVariant> inParams = ip != nullptr ? ip->getPluginParameters()
                                                           : QMap<QString, QVariant>();
    m_midiChannel->setCurrentIndex(qMax(0, m_midiChannel->findData(inParams.value(
                                       QStringLiteral("midichannel"), kMidiOmni).toInt())));
    m_artnetInUni->setValue(inParams.value(QStringLiteral("inputUni"), m_universe).toInt());

    OutputPatch *fb = u->feedbackPatch();
    int fbIdx = 0;
    if (fb != nullptr && fb->plugin() != nullptr)
    {
        for (int i = 1; i < m_feedbackCombo->count(); i++)
            if (m_feedbackCombo->itemData(i, ROLE_PLUGIN).toString() == fb->plugin()->name()
                    && m_feedbackCombo->itemData(i, ROLE_LINE).toUInt() == fb->output())
                fbIdx = i;
    }
    m_feedbackCombo->setCurrentIndex(fbIdx);
    const QMap<QString, QVariant> fbParams = fb != nullptr ? fb->getPluginParameters()
                                                           : QMap<QString, QVariant>();
    m_feedbackIP->setText(fbParams.value(QStringLiteral("outputIP")).toString());
    m_feedbackPort->setText(fbParams.contains(QStringLiteral("outputUni"))
        ? UniversePatcher::portAddressText(fbParams.value(QStringLiteral("outputUni")).toUInt())
        : QString());
    m_passthrough->setChecked(iom->getUniversePassthrough(int(m_universe)));
    updateStopShift();
    /* The rows that apply, as the patch is: never a feedback moved because
       the form was filled (bench 5: every feedback chosen on another MIDI
       port bounced back to the input's own one after each commit). */
    slotInputChanged();
    m_loading = false;
    slotFeedbackChanged();
    m_prevInput = qMakePair(m_inputCombo->currentData(ROLE_PLUGIN).toString(),
                            m_inputCombo->currentData(ROLE_NAME).toString());
    markClean();
}

void ConnectionEditor::updateStopShift()
{
    if (m_stopShift == nullptr)
        return;
    const QString board = m_profileCombo->currentData().toString();
    const SurfaceLayout l = board.isEmpty() ? SurfaceLayout() : SurfaceLayout::forProfile(board);
    const bool chord = l.isValid() && !l.stopChord().isEmpty();
    const bool shift = l.isValid() && l.shiftChannel() != 0xFFFFFFFF;
    m_stopShift->setVisible(chord || shift);
    const QSignalBlocker block(m_stopShift);
    if (chord)
    {
        // Two keys together, always: nothing to take off.
        m_stopShift->setText(tr("Stop takes two keys: %1").arg(l.guardedStopWords().isEmpty()
                                                                   ? tr("pressed together") : l.guardedStopWords()));
        m_stopShift->setChecked(true);
        m_stopShift->setEnabled(false);
        m_stopShift->setToolTip(tr("This board stops only with its two stop keys held together. There is no "
                                   "setting to make it one key."));
        return;
    }
    m_stopShift->setText(tr("Stop needs Shift"));
    m_stopShift->setEnabled(shift);
    const ControlMap *cm = m_doc->controlMap();
    const int set = cm != nullptr ? cm->shiftGuardStopSetting(board) : int(ControlMap::GuardAuto);
    m_stopShift->setChecked(set == ControlMap::GuardAuto ? l.shiftGuardsStop() : set == ControlMap::GuardOn);
    m_stopShift->setToolTip(l.shiftGuardsStop()
        ? tr("On (this board's default): STOP alone does nothing, Shift+STOP stops everything. Off: "
             "STOP is one key, and going into Operate says so. Saved with this show, for this board only.")
        : tr("On: STOP needs Shift held on this board. Saved with this show, for this board only."));
}

QLCIOPlugin *ConnectionEditor::pickedPlugin() const
{
    const QString name = pickedPluginName();
    if (name.isEmpty() || m_doc->ioPluginCache() == nullptr)
        return nullptr;
    return m_doc->ioPluginCache()->plugin(name);
}

QString ConnectionEditor::pickedPluginName() const
{
    return m_protocolCombo->currentData().toString();
}

quint32 ConnectionEditor::pickedLine() const
{
    return m_interfaceCombo->currentIndex() < 0 ? 0 : quint32(m_interfaceCombo->currentIndex());
}

void ConnectionEditor::showSettingsFor(Kind kind)
{
    const char *page = "connPageNone";
    switch (kind)
    {
        case KindTargets: page = "connPageTargets"; break;
        case KindSacn: page = "connPageSacn"; break;
        case KindWled: page = "connPageWled"; break;
        case KindMidi: page = "connPageMidi"; break;
        case KindDevice: page = "connPageDevice"; break;
        case KindNone: break;
    }
    for (int i = 0; i < m_settings->count(); i++)
        if (m_settings->widget(i)->objectName() == QLatin1String(page))
            m_settings->setCurrentIndex(i);
    updateOlaStatus();
}

void ConnectionEditor::slotUniverseChanged()
{
    if (m_loading)
        return;
    const quint32 u = m_universeCombo->currentData().toUInt();
    if (u == m_universe)
        return;
    m_universe = u;
    m_origPlugin.clear();
    m_origLine = 0;
    load();
}

void ConnectionEditor::slotProtocolChanged()
{
    if (m_loading)
        return;
    QLCIOPlugin *p = pickedPlugin();
    const bool sameLeg = p != nullptr && editedPatch() != nullptr && p->name() == m_origPlugin;
    m_loading = true;
    m_interfaceCombo->clear();
    if (p != nullptr)
        m_interfaceCombo->addItems(lineLabels(p, true));
    int cur = sameLeg ? int(m_origLine) : 0;
    /* A new patch on a network protocol starts on the first interface that
       is not loopback; the destination moves it from there. */
    if (sameLeg == false && UniversePatcher::linesAreAddresses(p))
        cur = UniversePatcher::autoLine(p->outputs(), UniversePatcher::Destination(), -1).line;
    m_interfaceCombo->setCurrentIndex(qBound(-1, cur, m_interfaceCombo->count() - 1));
    m_interfaceCombo->setEnabled(m_interfaceCombo->count() > 1);
    m_autoInterface = true;
    m_loading = false;

    m_configureButton->setVisible(p != nullptr && p->canConfigure());
    if (p != nullptr)
        m_configureButton->setText(tr("Configure %1…").arg(p->name()));
    showSettingsFor(kindOf(p));
    m_settingsBox->setTitle(p != nullptr ? tr("%1 Settings").arg(p->name()) : tr("Settings"));
    loadSettings();

    /* A saved show keeps the interface it was patched on. Where the
       destination would pick that same one anyway it reads "automatic";
       where it was set to another one by hand, it stays chosen by hand. */
    if (sameLeg && UniversePatcher::linesAreAddresses(p))
    {
        const UniversePatcher::AutoLine a =
            UniversePatcher::autoLine(p->outputs(), destination(), int(m_origLine));
        m_autoInterface = (a.line == int(m_origLine));
        if (m_autoInterface == false && kindOf(p) == KindTargets)
            loadTargets();              // the nodes on that interface only
    }
    updateInterface();
    updateTargetNote();
    schedulePaneCommit();
}

void ConnectionEditor::slotInterfaceChanged()
{
    if (m_loading)
        return;
    /* Only what depends on the interface: the nodes heard on it. What was
       typed stays. */
    const Kind kind = kindOf(pickedPlugin());
    if (kind == KindTargets)
    {
        const QString typed = m_targetIP->text();
        const QString port = m_targetPort->text();
        const bool broadcastPicked = m_targetCombo->currentIndex() == 0;
        loadTargets();
        m_loading = true;
        if (broadcastPicked)
            m_targetCombo->setCurrentIndex(0);
        m_targetIP->setText(typed);
        m_targetPort->setText(port);
        m_loading = false;
        updateTargetNote();
    }
    else if (kind == KindWled)
        loadSettings();
    updateInterface();
    schedulePaneCommit();
}

void ConnectionEditor::slotChooseInterface()
{
    m_autoInterface = !m_autoInterface;
    if (kindOf(pickedPlugin()) == KindTargets)
    {
        const QString typed = m_targetIP->text();
        const QString port = m_targetPort->text();
        const bool broadcastPicked = m_targetCombo->currentIndex() == 0;
        loadTargets();
        m_loading = true;
        if (broadcastPicked)
            m_targetCombo->setCurrentIndex(0);
        m_targetIP->setText(typed);
        m_targetPort->setText(port);
        m_loading = false;
    }
    updateInterface();
    updateTargetNote();
    if (m_autoInterface == false)
        m_interfaceCombo->setFocus();
    schedulePaneCommit();
}

UniversePatcher::Destination ConnectionEditor::destination() const
{
    switch (kindOf(pickedPlugin()))
    {
        case KindTargets:
            return UniversePatcher::readDestination(m_targetIP->text());
        case KindSacn:
            if (m_sacnMulticast->isChecked())
                return UniversePatcher::Destination();
            return UniversePatcher::readDestination(m_sacnIP->text());
        default:
            return UniversePatcher::Destination();
    }
}

void ConnectionEditor::updateInterface()
{
    QLCIOPlugin *p = pickedPlugin();
    const Kind kind = kindOf(p);
    const bool network = (kind == KindTargets || kind == KindSacn)
                         && UniversePatcher::linesAreAddresses(p);
    if (network == false)
    {
        m_interfaceAuto->hide();
        m_interfaceChoose->hide();
        m_interfaceCombo->show();
        return;
    }
    m_interfaceChoose->show();
    if (m_autoInterface == false)
    {
        m_interfaceAuto->hide();
        m_interfaceCombo->show();
        m_interfaceChoose->setText(tr("Automatic"));
        m_interfaceChoose->setToolTip(tr("Let the address it is sent to pick the interface again"));
        return;
    }

    const UniversePatcher::AutoLine a =
        UniversePatcher::autoLine(p->outputs(), destination(), int(pickedLine()));
    if (a.line >= 0 && a.line != m_interfaceCombo->currentIndex())
    {
        m_loading = true;
        m_interfaceCombo->setCurrentIndex(a.line);
        m_loading = false;
    }
    m_interfaceAuto->setText(tr("%1 (automatic)\n%2").arg(a.via, a.why).trimmed());
    /* The kept leg: where it was saved, and where it would go from if it
       is patched again (only on an edit of its output, confirmed). */
    if (m_origIndex < 0 && m_pend.plugin == p->name() && m_pend.uid.isEmpty() == false)
        m_interfaceAuto->setText(tr("%1\nWill send from: %2")
            .arg(m_pend.held.isEmpty() ? tr("Saved on %1 (not on this computer)").arg(m_pend.uid)
                                       : tr("Held on %1: %2").arg(m_pend.uid, m_pend.held),
                 a.via));
    m_interfaceAuto->setStyleSheet(a.fallback ? QStringLiteral("QLabel { color: #a06000; }")
                                              : QString());
    m_interfaceAuto->setToolTip(tr("Picked from where this universe is sent: the interface on "
                                   "that address's network, or the one the system routes it "
                                   "through"));
    m_interfaceAuto->show();
    m_interfaceCombo->hide();
    m_interfaceChoose->setText(tr("Choose"));
    m_interfaceChoose->setToolTip(tr("Pick the interface by hand instead"));
}

void ConnectionEditor::updateTargetReach()
{
    QLCIOPlugin *p = pickedPlugin();
    if (m_targetReach == nullptr)
        return;
    QString text;
    if (kindOf(p) == KindTargets && UniversePatcher::linesAreAddresses(p))
    {
        const UniversePatcher::Destination d = destination();
        /* Answering: what the plugin already tracks for the patch that is
           saved on this very address (no polling of our own). */
        bool answering = true;
        QString saved;
        quint32 pa = 0;
        if (d.kind == UniversePatcher::Destination::Unicast && editedPatch() != nullptr
                && p->name() == m_origPlugin
                && m_patcher->patchTarget(m_universe, p->name(), m_origLine, saved, pa)
                && saved == d.address)
            answering = p->outputProblems(m_origLine, m_universe).isEmpty();
        text = UniversePatcher::reachStatus(p->outputs(), d, answering);
    }
    m_targetReach->setText(text);
    m_targetReach->setToolTip(text.isEmpty() ? QString()
        : text != tr("Not connected")
            ? tr("This computer is on that network, but nothing is answering from "
                 "that address.")
        : destinationNotConnected()
            ? tr("This computer is not on that address's network right now. It is saved, "
                 "and sends nothing until this computer is on that network.")
            : tr("This computer is not on that address's network right now. It is sent "
                 "from the interface chosen."));
}

bool ConnectionEditor::destinationNotConnected() const
{
    QLCIOPlugin *p = pickedPlugin();
    if (p == nullptr || kindOf(p) != KindTargets || UniversePatcher::linesAreAddresses(p) == false
            || m_autoInterface == false)
        return false;
    const UniversePatcher::Destination d = destination();
    if (UniversePatcher::notConnected(p->outputs(), d) == false)
        return false;
    // A node heard on one of the interfaces answers there: it is reached.
    foreach (const QLCIOPlugin::Device &dev, p->discoveredDevices())
        if (dev.address == d.address)
            return false;
    return true;
}

QString ConnectionEditor::legChangedNote() const
{
    return tr("The output of universe %1 changed while this was open: it is shown as it "
              "is now. Nothing was changed.").arg(m_universe + 1);
}

bool ConnectionEditor::refindLeg()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    Universe *u = iom != nullptr ? iom->universe(m_universe) : nullptr;
    if (u == nullptr)
        return false;
    if (m_origIndex >= 0)
    {
        auto same = [&](int i) {
            OutputPatch *op = i < u->outputPatchesCount() ? u->outputPatch(i) : nullptr;
            return op != nullptr && op->plugin() != nullptr && op->isPending() == false
                   && op->plugin()->name() == m_origPlugin && op->output() == m_origLine;
        };
        if (same(m_origIndex))
            return true;
        for (int i = 0; i < u->outputPatchesCount(); i++)
            if (same(i))
            {
                m_origIndex = i;
                return true;
            }
        return false;
    }
    auto target = [](const QMap<QString, QVariant> &pp) {
        return pp.value(QStringLiteral("outputIP")).toString() + QLatin1Char('/')
               + pp.value(QStringLiteral("outputUni")).toString();
    };
    if (m_pend.opIndex >= 0)
    {
        auto same = [&](int i) {
            OutputPatch *op = i < u->outputPatchesCount() ? u->outputPatch(i) : nullptr;
            return op != nullptr && op->isPending() && op->plugin() != nullptr
                   && op->plugin()->name() == m_pend.plugin && op->outputName() == m_pend.uid
                   && target(op->getPluginParameters()) == target(m_pend.params);
        };
        if (same(m_pend.opIndex))
            return true;
        for (int i = 0; i < u->outputPatchesCount(); i++)
            if (same(i))
            {
                m_pend.opIndex = i;
                return true;
            }
        return false;
    }
    if (m_pend.offlineIndex >= 0)
    {
        const QList<Universe::OfflinePatch> kept = u->offlinePatches();
        auto same = [&](int i) {
            if (i >= kept.count())
                return false;
            const Universe::OfflinePatch &rec = kept.at(i);
            return rec.tag == Universe::OutputPatchTag && rec.plugin == m_pend.plugin
                   && rec.uid == m_pend.uid && rec.line == m_pend.line
                   && rec.network == m_pend.network && target(rec.params) == target(m_pend.params);
        };
        if (same(m_pend.offlineIndex))
            return true;
        for (int i = 0; i < kept.count(); i++)
            if (same(i))
            {
                m_pend.offlineIndex = i;
                return true;
            }
        return false;
    }
    return true;
}

void ConnectionEditor::updateTargetNote()
{
    updateTargetReach();
    if (kindOf(pickedPlugin()) != KindTargets)
        return;
    const UniversePatcher::Destination d = UniversePatcher::readDestination(m_targetIP->text());
    QString text;
    bool bad = false;
    const bool waiting = awaitingDestination();
    m_targetIP->setPlaceholderText(waiting ? tr("Type a node's IP, or pick Broadcast from the list")
                                           : tr("Broadcast — type a node's IP to send to it"));
    switch (d.kind)
    {
        case UniversePatcher::Destination::Broadcast:
            text = waiting
                ? tr("Nothing is sent until you say where: type a node's IP, or pick "
                     "Broadcast from the list.")
                : d.network.isEmpty()
                ? tr("Broadcast to every node on the interface's network, as Art-Net "
                     "universe %1 (this universe's own number).")
                      .arg(UniversePatcher::portAddressText(m_universe))
                : tr("Broadcast on %1, as Art-Net universe %2 (this universe's own number).")
                      .arg(d.network, UniversePatcher::portAddressText(m_universe));
        break;
        case UniversePatcher::Destination::Unicast:
        {
            QString name;
            foreach (const UniversePatcher::TargetPortChoice &c, m_ports)
                if (c.address == d.address)
                    name = c.text.section(QStringLiteral(" — "), 0, 0);
            text = name.isEmpty() || name == d.address ? tr("Unicast to %1.").arg(d.address)
                                                       : tr("Unicast to %1.").arg(name);
        }
        break;
        case UniversePatcher::Destination::Partial:
            text = tr("An IP address is four numbers, like 172.18.2.50.");
        break;
        case UniversePatcher::Destination::Invalid:
            text = d.error;
            bad = true;
        break;
    }
    m_targetNote->setText(text);
    m_targetNote->setStyleSheet(bad ? QStringLiteral("QLabel { color: #d05a5a; }")
                                    : QStringLiteral("QLabel { color: #8a8e99; }"));
    const bool broadcast = d.kind == UniversePatcher::Destination::Broadcast;
    m_targetPort->setEnabled(broadcast == false);
    m_targetPort->setToolTip(broadcast
        ? tr("Broadcast goes out as this universe's own number. Type a node's IP in Send To "
             "to choose the universe on the node.")
        : tr("The Art-Net universe on the node: a number from 0 to 32767, or "
             "net:subnet:universe (net 0-127, subnet and universe 0-15). 15 is 0:0:15, "
             "300 is 1:2:12."));
}

void ConnectionEditor::loadSettings()
{
    QLCIOPlugin *p = pickedPlugin();
    const Kind kind = kindOf(p);
    m_loading = true;
    switch (kind)
    {
        case KindTargets:
        {
            const QString mode = origParam(QStringLiteral("transmitMode")).toString();
            m_transmitMode->setCurrentIndex(qMax(0, m_transmitMode->findText(mode)));
            m_loading = false;
            loadTargets();
            m_loading = true;
        }
        break;
        case KindSacn:
        {
            const QVariant mc = origParam(QStringLiteral("multicast"));
            m_sacnMulticast->setChecked(mc.isValid() ? mc.toInt() != 0 : true);
            m_sacnIP->setText(origParam(QStringLiteral("ucastIP")).toString());
            const QVariant uni = origParam(QStringLiteral("universe"));
            m_sacnUniverse->setValue(uni.isValid() ? uni.toInt() : int(m_universe) + 1);
            const QVariant pr = origParam(QStringLiteral("priority"));
            m_sacnPriority->setValue(pr.isValid() ? pr.toInt() : 100);
            const QString mode = origParam(QStringLiteral("transmitMode")).toString();
            m_sacnMode->setCurrentIndex(qMax(0, m_sacnMode->findText(mode)));
        }
        break;
        case KindMidi:
        {
            const QString mode = origParam(QStringLiteral("mode")).toString();
            m_midiMode->setCurrentIndex(qMax(0, m_midiMode->findText(mode)));
        }
        break;
        case KindWled:
        {
            const bool patched = editedPatch() != nullptr && m_origPlugin == p->name()
                                 && m_origLine == pickedLine();
            m_wledButton->setEnabled(patched);
            m_wledNote->setText(patched
                ? tr("A WLED universe goes to its devices -- the primary and any backup "
                     "lanterns mirroring it. They are set in their own window; setting them "
                     "sets each device up for this show.")
                : m_pane
                ? tr("A WLED universe goes to its devices, set in their own window: the button "
                     "below opens it as soon as this universe is sent to WLED.")
                : tr("A WLED universe goes to its devices, set in their own window: it "
                     "opens when you press OK."));
            updateWledStatus();
        }
        break;
        case KindDevice:
            m_deviceNote->setText(tr("The interface above is the device: %1 sends this "
                                     "universe straight out of it. Its own settings, if it "
                                     "has any, are in Configure %1… below.")
                                  .arg(p != nullptr ? p->name() : QString()));
        break;
        case KindNone:
        break;
    }
    m_loading = false;
}

void ConnectionEditor::loadTargets()
{
    QLCIOPlugin *p = pickedPlugin();
    if (p == nullptr)
        return;
    m_loading = true;
    /* With the interface automatic, every node heard on any of them: the
       node picked then decides the interface, not the other way round. */
    QList<quint32> lines;
    if (m_autoInterface && UniversePatcher::linesAreAddresses(p))
    {
        for (int i = 0; i < p->outputs().count(); i++)
            lines << quint32(i);
    }
    else
        lines << pickedLine();
    m_ports.clear();
    m_portLines.clear();
    QSet<QString> seen;
    foreach (quint32 line, lines)
        foreach (const UniversePatcher::TargetPortChoice &c,
                 m_patcher->targetPortChoices(p->name(), line, m_universe))
        {
            const QString key = QStringLiteral("%1/%2").arg(c.address).arg(c.port);
            if (seen.contains(key))
                continue;
            seen.insert(key);
            m_ports << c;
            m_portLines << line;
        }
    m_targetCombo->clear();
    m_targetCombo->addItem(tr("Broadcast"), TARGET_BROADCAST);
    for (int i = 0; i < m_ports.count(); i++)
        m_targetCombo->addItem(m_ports.at(i).text, i);

    // Where it goes now, when it is this plugin.
    QString addr;
    quint32 pa = 0;
    const bool same = editedPatch() != nullptr && p->name() == m_origPlugin;
    if (same && m_patcher->patchTarget(m_universe, p->name(), m_origLine, addr, pa))
    {
        int pick = -1;
        for (int i = 0; i < m_ports.count(); i++)
            if (m_ports.at(i).address == addr && m_ports.at(i).port == pa)
            {
                pick = i + 1;
                m_targetCombo->setItemText(i + 1, tr("%1  (current)").arg(m_ports.at(i).text));
            }
        m_targetCombo->setCurrentIndex(pick);
        m_targetIP->setText(addr);
        m_targetPort->setText(UniversePatcher::portAddressText(pa));
    }
    else if (m_pend.plugin == p->name() && m_pend.params.contains(QStringLiteral("outputIP")))
    {
        /* The leg kept for an interface that is not here: where it was
           sent is still shown and editable. */
        addr = m_pend.params.value(QStringLiteral("outputIP")).toString();
        pa = m_pend.params.value(QStringLiteral("outputUni"), m_universe).toUInt();
        int pick = -1;
        for (int i = 0; i < m_ports.count(); i++)
            if (m_ports.at(i).address == addr && m_ports.at(i).port == pa)
                pick = i + 1;
        m_targetCombo->setCurrentIndex(pick);
        m_targetIP->setText(addr);
        m_targetPort->setText(UniversePatcher::portAddressText(pa));
    }
    else
    {
        /* Its own leg, or the kept one, broadcasting: Broadcast. A new leg:
           nothing picked yet -- never broadcast by default. */
        const bool own = (editedPatch() != nullptr && p->name() == m_origPlugin)
                         || (m_origIndex < 0 && m_pend.plugin == p->name());
        m_targetCombo->setCurrentIndex(own ? 0 : -1);
        m_targetIP->clear();
        m_targetPort->clear();
    }
    m_loading = false;
    updateTargetNote();
}

void ConnectionEditor::slotTargetChanged()
{
    if (m_loading)
        return;
    const int which = m_targetCombo->currentData().toInt();
    if (m_targetCombo->currentIndex() < 0)
        return;
    m_loading = true;
    if (which >= 0 && which < m_ports.count())
    {
        m_targetIP->setText(m_ports.at(which).address);
        m_targetPort->setText(UniversePatcher::portAddressText(m_ports.at(which).port));
    }
    else if (which == TARGET_BROADCAST)
    {
        m_targetIP->clear();
        m_targetPort->clear();
    }
    m_loading = false;
    updateTargetNote();
    updateInterface();
    schedulePaneCommit();
}

quint32 ConnectionEditor::firstFreePort(const QString &plugin, const QString &address) const
{
    /* The lowest port address no other universe (live or kept) already sends
       to on that node: 0 for a fresh one, gaps first. */
    QSet<quint32> used;
    InputOutputMap *iom = m_doc->inputOutputMap();
    for (quint32 v = 0; iom != nullptr && v < iom->universesCount(); v++)
    {
        Universe *ou = iom->universe(v);
        if (ou == nullptr)
            continue;
        for (int k = 0; k < ou->outputPatchesCount(); k++)
        {
            OutputPatch *op = ou->outputPatch(k);
            if (op == nullptr || op->pluginName() != plugin || (v == m_universe && k == m_origIndex))
                continue;
            const QMap<QString, QVariant> pp = op->getPluginParameters();
            if (pp.value(QStringLiteral("outputIP")).toString() == address)
                used.insert(pp.value(QStringLiteral("outputUni"), v).toUInt());
        }
        foreach (const Universe::OfflinePatch &r, ou->offlinePatches())
            if (r.tag == Universe::OutputPatchTag && r.plugin == plugin
                    && r.params.value(QStringLiteral("outputIP")).toString() == address)
                used.insert(r.params.value(QStringLiteral("outputUni"), v).toUInt());
    }
    quint32 pa = 0;
    while (used.contains(pa))
        pa++;
    return pa;
}

void ConnectionEditor::slotTargetTyped()
{
    if (m_loading)
        return;
    /* The Universe on the Node left empty says what it will be. */
    {
        QLCIOPlugin *pl = pickedPlugin();
        const UniversePatcher::Destination d = destination();
        if (pl != nullptr && kindOf(pl) == KindTargets && d.kind == UniversePatcher::Destination::Unicast
                && m_targetPort->text().trimmed().isEmpty())
            m_targetPort->setPlaceholderText(tr("%1 (first free on that node)")
                .arg(UniversePatcher::portAddressText(firstFreePort(pl->name(), d.address))));
        else
            m_targetPort->setPlaceholderText(tr("A number (15) or 0:0:15"));
    }
    /* Typed: Send To is that address now, whatever the list had picked --
       an IP is unicast, a broadcast address broadcast; the interface
       follows it. */
    updateTargetNote();
    updateInterface();
}

void ConnectionEditor::slotPortCommitted()
{
    if (m_loading)
        return;
    const QString txt = m_targetPort->text().trimmed();
    quint32 pa = 0;
    if (txt.isEmpty() == false && UniversePatcher::parsePortAddress(txt, pa))
        m_targetPort->setText(UniversePatcher::portAddressText(pa));   // 15 → 0:0:15
    else if (txt.isEmpty() == false)
    {
        m_targetNote->setText(UniversePatcher::portAddressError(txt));
        m_targetNote->setStyleSheet(QStringLiteral("QLabel { color: #d05a5a; }"));
    }
    schedulePaneCommit();
}

void ConnectionEditor::slotSacnMulticastToggled()
{
    if (m_loading == false && m_sacnMulticast->isChecked())
        m_sacnIP->clear();
    updateInterface();
    schedulePaneCommit();
}

void ConnectionEditor::slotSacnTyped()
{
    /* An address typed is unicast to it; emptied, multicast again. */
    m_loading = true;
    m_sacnMulticast->setChecked(m_sacnIP->text().trimmed().isEmpty());
    m_loading = false;
    updateInterface();
}

void ConnectionEditor::slotInputChanged()
{
    const QString plugin = m_inputCombo->currentData(ROLE_PLUGIN).toString();
    const bool any = plugin.isEmpty() == false;
    m_profileCombo->setEnabled(any);
    /* Rows that do not apply stay, greyed, so the window keeps its shape. */
    m_midiChannel->setEnabled(plugin.contains(QLatin1String("MIDI"), Qt::CaseInsensitive));
    m_artnetInUni->setEnabled(plugin == QLatin1String("ArtNet"));
    /* A board picked: its lamps go back to it. Feedback still on None or on
       another line of the same plugin (the board patched here before) moves
       to the board's own output; one on another plugin is left. The input
       let go (None): its own port's feedback goes with it (bench 5: the
       FaderPort's input unpatched left its feedback, and patched again a
       second one). Only for a person's pick, never the form's own fill. */
    if (m_loading)
        return;
    const QPair<QString, QString> was = m_prevInput;
    m_prevInput = qMakePair(plugin, m_inputCombo->currentData(ROLE_NAME).toString());
    const QString fbPlugin = m_feedbackCombo->currentData(ROLE_PLUGIN).toString();
    if (!any)
    {
        if (!was.first.isEmpty() && fbPlugin == was.first
                && m_feedbackCombo->currentData(ROLE_NAME).toString() == was.second)
            m_feedbackCombo->setCurrentIndex(0);
        return;
    }
    if (!fbPlugin.isEmpty() && fbPlugin != plugin)
        return;
    const int partner = m_doc->inputOutputMap()->partnerOutput(plugin, m_inputCombo->currentData(ROLE_LINE).toUInt());
    if (partner < 0)
        return;
    for (int i = 1; i < m_feedbackCombo->count(); i++)
        if (m_feedbackCombo->itemData(i, ROLE_PLUGIN).toString() == plugin
                && m_feedbackCombo->itemData(i, ROLE_LINE).toInt() == partner)
            m_feedbackCombo->setCurrentIndex(i);
}

void ConnectionEditor::slotFeedbackChanged()
{
    const QString plugin = m_feedbackCombo->currentData(ROLE_PLUGIN).toString();
    const bool targets = plugin.isEmpty() == false && m_patcher->supportsTargets(plugin);
    m_feedbackIP->setEnabled(targets);
    m_feedbackPort->setEnabled(targets);
}

void ConnectionEditor::slotNewProfile()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (iom == nullptr)
        return;
    /* As the Universes tab: edit a new profile, save it in the user's
       profile folder (asking before a file of the same name is replaced),
       and use it here. */
    InputProfileEditor ite(this, nullptr, iom);
    while (ite.exec() == QDialog::Accepted)
    {
        QString path = QStringLiteral("%1/%2-%3%4").arg(QDir(InputOutputMap::userProfileDirectory()).absolutePath())
                           .arg(ite.profile()->manufacturer().remove(QChar(' ')))
                           .arg(ite.profile()->model().remove(QChar(' '))).arg(KExtInputProfile);
        if (QFile::exists(path))
        {
            const int r = QMessageBox::warning(this, tr("Existing Input Profile"),
                    tr("An input profile at %1 already exists. Do you wish to overwrite it?")
                        .arg(QDir::toNativeSeparators(path)),
                    QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::No);
            if (r == QMessageBox::Cancel)
                continue;
            if (r == QMessageBox::No)
            {
                path = QFileDialog::getSaveFileName(this, tr("Save Input Profile"), path,
                                                    tr("Input Profiles (*%1)").arg(KExtInputProfile));
                if (path.isEmpty())
                    continue;
            }
        }
        QDir().mkpath(QFileInfo(path).absolutePath());
        QLCInputProfile *profile = ite.profile()->createCopy();
        if (profile->saveXML(path) == false)
        {
            delete profile;
            QMessageBox::warning(this, tr("Saving failed"),
                                 tr("Unable to save the profile to %1").arg(QDir::toNativeSeparators(path)));
            continue;
        }
        const QString name = profile->name();
        if (iom->profile(name) != nullptr)
            iom->removeProfile(name);
        iom->addProfile(profile);
        if (m_profileCombo->findData(name) < 0)
            m_profileCombo->addItem(name, name);
        m_profileCombo->setCurrentIndex(m_profileCombo->findData(name));    // used here, as picked from the list
        return;
    }
}

void ConnectionEditor::slotDeleteProfile()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    const QString name = m_profileCombo->currentData().toString();
    QLCInputProfile *profile = iom != nullptr ? iom->profile(name) : nullptr;
    if (profile == nullptr)
        return;
    if (QMessageBox::question(this, tr("Delete profile"),
                              tr("Do you wish to permanently delete profile \"%1\"?").arg(name),
                              QMessageBox::Yes, QMessageBox::No) != QMessageBox::Yes)
        return;
    QFile file(profile->path());
    if (file.remove() == false)
    {
        QMessageBox::warning(this, tr("File deletion failed"),
                             tr("Unable to delete file %1").arg(file.errorString()));
        return;
    }
    /* Every universe that used it has none now. */
    m_profileCombo->setCurrentIndex(0);
    for (quint32 u = 0; u < iom->universesCount(); u++)
        if (iom->inputPatch(u) != nullptr && iom->inputPatch(u)->profileName() == name)
            iom->setInputProfile(u, QString());
    iom->removeProfile(name);
    m_profileCombo->removeItem(m_profileCombo->findData(name));
}

void ConnectionEditor::slotConfigurePlugin()
{
    QLCIOPlugin *p = pickedPlugin();
    if (p == nullptr)
        return;
    const quint32 line = pickedLine();
    p->configure();
    /* Its interfaces and devices may be different now. */
    m_loading = true;
    m_interfaceCombo->clear();
    m_interfaceCombo->addItems(lineLabels(p, true));
    m_interfaceCombo->setCurrentIndex(qBound(-1, int(line), m_interfaceCombo->count() - 1));
    m_interfaceCombo->setEnabled(m_interfaceCombo->count() > 1);
    m_loading = false;
    loadSettings();
    updateInterface();
}

void ConnectionEditor::slotWledDevices()
{
    if (WledDevicesDialog::edit(m_doc, m_universe, m_origLine, this))
        loadSettings();
}

void ConnectionEditor::focusSection(const QString &section)
{
    if (section == QLatin1String("input"))
        m_inputCombo->setFocus();
    else if (section == QLatin1String("feedback"))
        m_feedbackCombo->setFocus();
    else if (section == QLatin1String("passthrough"))
        m_passthrough->setFocus();
}

/*********************************************************************
 * Making the change
 *********************************************************************/

QString ConnectionEditor::validate(QString &address, quint32 &portAddress,
                                   QString &fbAddress, quint32 &fbPort) const
{
    QLCIOPlugin *p = pickedPlugin();
    const Kind kind = kindOf(p);
    if (p != nullptr && m_interfaceCombo->count() == 0)
        return tr("%1 has no interface to send on.").arg(p->name());

    const UniversePatcher::Destination dest = destination();
    if (kind == KindTargets || kind == KindSacn)
    {
        if (dest.kind == UniversePatcher::Destination::Invalid)
            return dest.error;
        if (dest.kind == UniversePatcher::Destination::Partial)
            return tr("\"%1\" is not a whole IP address yet: it is four numbers, like "
                      "172.18.2.50.").arg(kind == KindTargets ? m_targetIP->text().trimmed()
                                                              : m_sacnIP->text().trimmed());
    }
    if (kind == KindTargets && dest.kind == UniversePatcher::Destination::Unicast)
    {
        address = dest.address;
        /* Nothing typed: this universe's own number, as the plugin sends
           when it is not told one. */
        const QString txt = m_targetPort->text().trimmed();
        portAddress = txt.isEmpty() ? firstFreePort(p->name(), address) : m_universe;
        if (txt.isEmpty() == false && UniversePatcher::parsePortAddress(txt, portAddress) == false)
            return UniversePatcher::portAddressError(txt);
        /* Another universe on the same node port is a warning in the list
           (ConnectionsTree::outputLegCells), never a refusal: two
           universes patched the wrong way round are swapped in two edits,
           the first one leaving the clash until the second. */
    }
    if (kind == KindSacn && m_sacnMulticast->isChecked() == false
            && m_sacnIP->text().trimmed().isEmpty())
        return tr("Unicast to which receiver? Type its IP, or tick Multicast.");

    if (m_feedbackIP->isEnabled() && m_feedbackIP->text().trimmed().isEmpty() == false)
    {
        fbAddress = m_feedbackIP->text().trimmed();
        const QString txt = m_feedbackPort->text().trimmed();
        fbPort = m_universe;
        if (txt.isEmpty() == false && UniversePatcher::parsePortAddress(txt, fbPort) == false)
            return UniversePatcher::portAddressError(txt);
    }
    return QString();
}

bool ConnectionEditor::isExactCopy(OutputPatch *a, OutputPatch *b)
{
    if (a == nullptr || b == nullptr || a->plugin() != b->plugin())
        return false;
    /* The same line, and every parameter the same, whatever the plugin
       keeps them under (Art-Net outputIP/outputUni, sACN universe/ucastIP/
       multicast, WLED's ...): two sACN outputs to different universes are
       two outputs, never a copy. Compared as text: a show's "1" and a
       typed 1 are one value. */
    const bool pending = a->isPending() || b->isPending();
    if (pending ? a->outputName() != b->outputName() : a->output() != b->output())
        return false;
    const QMap<QString, QVariant> pa = a->getPluginParameters();
    const QMap<QString, QVariant> pb = b->getPluginParameters();
    if (pa.size() != pb.size())
        return false;
    for (auto it = pa.constBegin(); it != pa.constEnd(); ++it)
    {
        if (pb.contains(it.key()) == false || pb.value(it.key()).toString() != it.value().toString())
            return false;
    }
    return true;
}

bool ConnectionEditor::eventFilter(QObject *o, QEvent *e)
{
    if (o == m_paneNote && e->type() == QEvent::Hide && m_goOutputButton != nullptr)
        m_goOutputButton->hide();
    return QDialog::eventFilter(o, e);
}

bool ConnectionEditor::apply()
{
    /* Whatever was applied, the OLA nodes are read again: the footer and
       Connections say at once whether a node takes the new patch. */
    const auto recheckOla = qScopeGuard([]() {
        if (OlaNodeCheck *check = OlaNodeCheck::instance())
            QTimer::singleShot(0, check, &OlaNodeCheck::checkNow);
    });
    m_error.clear();
    m_errorGoLeg.clear();
    m_errorGoText.clear();
    m_dropCopies.clear();
    InputOutputMap *iom = m_doc->inputOutputMap();
    Universe *u = iom != nullptr ? iom->universe(m_universe) : nullptr;
    if (u == nullptr)
    {
        m_error = tr("That universe is gone.");
        return false;
    }

    QString address, fbAddress;
    quint32 portAddress = 0, fbPort = 0;
    m_error = validate(address, portAddress, fbAddress, fbPort);
    if (m_error.isEmpty() == false)
        return false;

    /* The output leg is touched only when one of its own fields was edited:
       a rename, a slot, an input leave it -- a kept leg with its saved
       interface too -- exactly as it is, and start nothing. */
    QLCIOPlugin *p = pickedPlugin();
    const QString plugin = p != nullptr ? p->name() : QString();
    const quint32 line = pickedLine();
    bool doOutput = outputFormState() != m_cleanOutput;
    if (doOutput && awaitingDestination())
    {
        /* A protocol picked, nowhere to send yet: no broadcast by default. */
        if (m_pane == false)
        {
            m_error = tr("Where does %1 send? Type a node's IP in Send To, or pick "
                         "Broadcast from its list.").arg(plugin);
            return false;
        }
        doOutput = false;
    }
    /* Send To names a node on no network this computer is on ("Not
       connected"): the leg is kept as typed and sends nothing -- never out
       of whatever interface the default route happens to be -- until an
       interface on that network is here. */
    const bool holdLeg = doOutput && p != nullptr && destinationNotConnected();
    /* The leg as load() found it, where it is now: the kept-patch retry (a
       5 s timer) or a show reload while the form was open may have
       reconnected, removed or moved it. Never another one by its old index. */
    if (doOutput && refindLeg() == false)
    {
        m_error = legChangedNote();
        load();
        return false;
    }
    /* The kept leg patched again: only on an interface the user has seen
       and said yes to. */
    if (doOutput && holdLeg == false && p != nullptr && m_origIndex < 0
            && m_pend.plugin.isEmpty() == false)
    {
        QString where;
        if (kindOf(p) == KindTargets)
            where = address.isEmpty()
                ? tr("broadcast, as universe %1").arg(UniversePatcher::portAddressText(m_universe))
                : tr("%1, universe %2").arg(address, UniversePatcher::portAddressText(portAddress));
        else if (kindOf(p) == KindSacn)
            where = m_sacnMulticast->isChecked() ? tr("multicast")
                                                 : m_sacnIP->text().trimmed();
        if (confirmRebind(p, line, where) == false)
        {
            m_error = tr("Left as saved: nothing was changed.");
            if (m_pane)
                load();
            return false;
        }
    }

    /* Phase R: an input repatch that moves the show's controls on this
       universe (the stop, the Grand Master, GO...) says what moves before
       anything changes; Cancel leaves everything as it was. */
    /* By name, where each line is now: a list filled before a port came or
       went has its numbers wrong, never the name (bench 5). Gone since: said. */
    foreach (QComboBox *c, QList<QComboBox *>() << m_inputCombo << m_feedbackCombo)
        if (c->currentData(ROLE_PLUGIN).toString().isEmpty() == false
                && pickedLineNow(c, c == m_feedbackCombo) == UINT_MAX)
        {
            m_error = tr("%1 is not connected now: pick it again when it is.")
                          .arg(c->currentData(ROLE_NAME).toString());
            if (m_pane)
                load();
            return false;
        }
    {
        const QString inPlugin = m_inputCombo->currentData(ROLE_PLUGIN).toString();
        const quint32 inLine = pickedLineNow(m_inputCombo, false);
        InputPatch *ip = u->inputPatch();
        const bool inSame = (ip == nullptr || ip->plugin() == nullptr)
            ? inPlugin.isEmpty()
            : (ip->plugin()->name() == inPlugin && ip->input() == inLine);
        if (inSame == false)
        {
            const QStringList lines = inPlugin.isEmpty() ? QStringList() : iom->pluginInputs(inPlugin);
            const QString device = inPlugin.isEmpty() ? QString()
                                 : int(inLine) < lines.count() ? lines.at(int(inLine)) : inPlugin;
            if (InputDeviceNotices::confirmRepatch(this, m_doc, m_universe, device) == false)
            {
                if (m_pane)
                    load();
                m_error = tr("The input was left as it was.");
                return false;
            }
        }
    }

    /* Again after the dialogs: the retry timer runs in their event loops. */
    if (doOutput && refindLeg() == false)
    {
        m_error = legChangedNote();
        load();
        return false;
    }

    /* Never a broadcast and a unicast on the same network in one universe
       (the user's rule, 053): the broadcast already reaches that node, which
       would get every frame twice. Other networks are allowed (said with a
       ⚠ in the list). Refused, nothing changed. */
    if (doOutput && p != nullptr && kindOf(p) == KindTargets)
    {
        LegReach mine;
        mine.plugin = plugin;
        if (address.isEmpty())
        {
            mine.broadcast = true;
            mine.network = NetworkRoute::networkForLine(p->outputs().value(int(line)));
        }
        else
            mine.unicast = address;
        const int editingPatch = m_origIndex >= 0 ? m_origIndex : m_pend.opIndex;
        const int editingRecord = m_origIndex < 0 && m_pend.opIndex < 0 ? m_pend.offlineIndex : -1;
        const QList<QPair<LegPick, int> > legs = outputLegs(u);
        for (int n = 0; n < legs.count(); n++)
        {
            const bool record = legs.at(n).first == PickRecord;
            if ((record && legs.at(n).second == editingRecord)
                    || (record == false && legs.at(n).second == editingPatch))
                continue;
            /* PickAuto onto a universe with no output being edited replaces
               the first (apply() below): that one is not beside it. */
            if (record == false && editingPatch < 0 && editingRecord < 0
                    && m_legPick != PickNew && legs.at(n).second == 0)
                continue;
            const QString clash = broadcastClash(mine, legReach(m_doc, u, legs.at(n).first, legs.at(n).second));
            if (clash.isEmpty() == false)
            {
                m_error = clash;
                return false;
            }
        }
    }

    /* One output per interface per universe: the protocol keeps one
       destination for a universe on an interface (Art-Net's controller), so
       a second output there would re-aim the first and leave its node dark.
       Another interface, or this output edited instead. */
    if (doOutput && p != nullptr && holdLeg == false)
    {
        const int editing = m_origIndex >= 0 ? m_origIndex
                          : m_pend.opIndex >= 0 ? m_pend.opIndex
                          : (m_pend.offlineIndex >= 0 || m_legPick == PickNew) ? -1 : 0;
        const QString lineName = p->outputs().value(int(line));
        OutputPatch *mineNow = editing >= 0 ? u->outputPatch(editing) : nullptr;
        for (int j = 0; j < u->outputPatchesCount(); j++)
        {
            OutputPatch *other = u->outputPatch(j);
            if (j == editing || other == nullptr || other->plugin() != p)
                continue;
            const bool sameLine = other->isPending()
                                  ? (lineName.isEmpty() == false && other->outputName() == lineName)
                                  : other->output() == line;
            if (sameLine)
            {
                /* An exact copy of the output being edited (a show that
                   came in with the same output twice): never a dead end.
                   The edit goes through and the copy goes in the same
                   step, said in the footer. */
                if (mineNow != nullptr && isExactCopy(mineNow, other))
                {
                    m_dropCopies << j;
                    continue;
                }
                const QString alias = iom->lineAlias(plugin, lineName);
                m_error = tr("This universe already sends from %1 (output %2); a second output "
                             "needs another network interface. Pick another interface, or edit "
                             "output %2 instead.")
                              .arg(alias.isEmpty() ? lineName : alias).arg(j + 1);
                m_errorGoLeg = legIdentity(u, PickLive, j);
                m_errorGoText = tr("Edit output %1").arg(j + 1);
                return false;
            }
        }
    }

    // One step for all of it.
    if (iom->patchUndo() != nullptr)
        iom->patchUndo()->capture(QList<quint32>() << m_universe,
                                  tr("edit the connection of universe %1").arg(m_universe + 1));

    // ---- The output leg ----
    if (doOutput == false)
    {
        // As it is.
    }
    else if (p == nullptr)
    {
        /* Not patched: this leg goes -- the kept one too, when it is the
           one shown. */
        if (m_origIndex >= 0)
            iom->setOutputPatch(m_universe, QString(), QString(), 0, false, m_origIndex);
        else if (m_pend.opIndex >= 0)
            iom->setOutputPatch(m_universe, QString(), QString(), 0, false, m_pend.opIndex);
        else if (m_pend.offlineIndex >= 0)
            u->removeOfflinePatch(m_pend.offlineIndex);
    }
    else
    {
        /* A new patch replaces the kept leg it was shown in place of (a
           record kept without its plugin: beside the others), else the
           universe's first, as patching it always has. */
        /* A new output (setLeg(PickNew)): beside the others, never in
           place of the first. */
        int index = m_origIndex >= 0 ? m_origIndex
                        : m_pend.opIndex >= 0 ? m_pend.opIndex
                        : (m_pend.offlineIndex >= 0 || m_legPick == PickNew) ? u->outputPatchesCount() : 0;
        const bool samePlugin = m_origIndex >= 0 && plugin == m_origPlugin;
        /* The whole target in one step (review 21): on its line still, one
           closing frame for the old node, then address, port and mode
           together (setPluginParameters() below); onto another line, the
           leg opens already aimed (setOutputPatch(..., values)), the old
           line closed to its own node -- never a frame to the plugin's
           default target, nor to a new address on the old port, on the
           way. */
        QMap<QString, QVariant> values;
        QStringList unset;
        switch (kindOf(p))
        {
            case KindTargets:
                if (address.isEmpty())
                    unset << QStringLiteral("outputIP") << QStringLiteral("outputUni");
                else
                {
                    values.insert(QStringLiteral("outputIP"), address);
                    values.insert(QStringLiteral("outputUni"), portAddress);
                }
                values.insert(QStringLiteral("transmitMode"), m_transmitMode->currentText());
            break;
            case KindSacn:
                values.insert(QStringLiteral("multicast"), m_sacnMulticast->isChecked() ? 1 : 0);
                if (m_sacnMulticast->isChecked())
                    unset << QStringLiteral("ucastIP");
                else
                    values.insert(QStringLiteral("ucastIP"), m_sacnIP->text().trimmed());
                values.insert(QStringLiteral("universe"), m_sacnUniverse->value());
                values.insert(QStringLiteral("priority"), m_sacnPriority->value());
                values.insert(QStringLiteral("transmitMode"), m_sacnMode->currentText());
            break;
            case KindMidi:
                values.insert(QStringLiteral("mode"), m_midiMode->currentText());
            break;
            case KindWled:
            case KindDevice:
            case KindNone:
            break;
        }
        if (holdLeg)
        {
            /* Kept by where it goes, as a venue's room output is
               (InputOutputMap::loadPatch()): saved with the show, opened by
               retryOfflinePatches() once an interface here reaches it. The
               leg it replaces goes, closed to its own node. */
            Universe::OfflinePatch kept;
            kept.tag = Universe::OutputPatchTag;
            kept.plugin = plugin;
            kept.line = line < quint32(p->outputs().count()) ? line : 0;
            kept.params = values;
            if (m_origIndex >= 0)
                iom->setOutputPatch(m_universe, QString(), QString(), 0, false, m_origIndex);
            else if (m_pend.opIndex >= 0)
                iom->setOutputPatch(m_universe, QString(), QString(), 0, false, m_pend.opIndex);
            else if (m_pend.offlineIndex >= 0)
                u->removeOfflinePatch(m_pend.offlineIndex);
            u->addOfflinePatch(kept);
            m_origIndex = -1;
            m_pend = PendingLeg();
            // The form goes on with the record it is now.
            if (m_legPick != PickAuto)
            {
                m_legPick = PickRecord;
                m_legPickIndex = u->offlinePatches().count() - 1;
                m_legPickId = legIdentity(u, m_legPick, m_legPickIndex);
            }
            emit iom->offlinePatchesChanged();
        }
        else
        {
            if (samePlugin == false || line != m_origLine)
            {
                if (iom->setOutputPatch(m_universe, plugin, QString(), line, false, index, values) == false)
                {
                    m_error = iom->lastPatchRefusal().isEmpty() == false
                              ? iom->lastPatchRefusal()
                              : tr("Could not patch that universe to %1.").arg(plugin);
                    return false;
                }
            }
            OutputPatch *op = iom->outputPatch(m_universe, index);
            if (op == nullptr || op->plugin() == nullptr || op->plugin()->name() != plugin)
            {
                m_error = tr("Could not patch that universe to %1.").arg(plugin);
                return false;
            }
            /* The kept record of the leg this replaces is done with; any other
               stays as saved. */
            if (m_origIndex < 0 && m_pend.offlineIndex >= 0)
            {
                u->removeOfflinePatch(m_pend.offlineIndex);
                m_pend.offlineIndex = -1;
            }
            /* Another protocol's settings mean nothing to this one. */
            if (samePlugin == false)
            {
                foreach (const QString &key, op->getPluginParameters().keys())
                {
                    if (values.contains(key) == false && unset.contains(key) == false)
                        unset << key;
                }
            }
            if (values.isEmpty() == false || unset.isEmpty() == false)
                op->setPluginParameters(values, unset);
            /* The exact copies of this output, gone in this same step. */
            if (m_dropCopies.isEmpty() == false)
            {
                QList<int> drop = m_dropCopies;
                std::sort(drop.begin(), drop.end());
                for (int k = drop.count() - 1; k >= 0; k--)
                {
                    iom->setOutputPatch(m_universe, QString(), QString(), 0, false, drop.at(k));
                    if (drop.at(k) < index)
                        index--;
                    if (drop.at(k) < m_origIndex)
                        m_origIndex--;
                }
                emit footerNote(drop.count() == 1
                    ? tr("Output %1 was a copy of this one: it is gone, and this output is changed.")
                          .arg(drop.first() + 1)
                    : tr("%1 copies of this output are gone, and this output is changed.").arg(drop.count()));
                m_dropCopies.clear();
            }
            // The form goes on with the output it made or changed.
            if (m_legPick != PickAuto)
            {
                m_legPick = PickLive;
                m_legPickIndex = index;
                m_legPickId = legIdentity(u, m_legPick, m_legPickIndex);
            }
        }
    }

    // ---- Input, profile ----
    const QString inPlugin = m_inputCombo->currentData(ROLE_PLUGIN).toString();
    const quint32 inLine = inPlugin.isEmpty() ? 0 : pickedLineNow(m_inputCombo, false);
    const QString inName = m_inputCombo->currentData(ROLE_NAME).toString();
    const QString profile = inPlugin.isEmpty() ? QString() : m_profileCombo->currentData().toString();
    InputPatch *ip = u->inputPatch();
    const bool inSame = (ip == nullptr || ip->plugin() == nullptr)
        ? inPlugin.isEmpty()
        : (ip->plugin()->name() == inPlugin && ip->input() == inLine);
    if (inSame == false)
        iom->setInputPatch(m_universe, inPlugin, inName, inLine, profile);
    else if (inPlugin.isEmpty() == false && ip != nullptr && ip->profileName() != profile)
        iom->setInputProfile(m_universe, profile);
    ip = u->inputPatch();
    if (ip != nullptr && inPlugin.isEmpty() == false)
    {
        const QMap<QString, QVariant> pp = ip->getPluginParameters();
        if (m_midiChannel->isEnabled()
                && pp.value(QStringLiteral("midichannel"), kMidiOmni).toInt()
                   != m_midiChannel->currentData().toInt())
            ip->setPluginParameter(QStringLiteral("midichannel"), m_midiChannel->currentData().toInt());
        if (m_artnetInUni->isEnabled()
                && pp.value(QStringLiteral("inputUni"), m_universe).toInt() != m_artnetInUni->value())
            ip->setPluginParameter(QStringLiteral("inputUni"), m_artnetInUni->value());
    }

    // ---- Feedback ----
    const QString fbPlugin = m_feedbackCombo->currentData(ROLE_PLUGIN).toString();
    const quint32 fbLine = fbPlugin.isEmpty() ? 0 : pickedLineNow(m_feedbackCombo, true);
    const QString fbName = m_feedbackCombo->currentData(ROLE_NAME).toString();
    OutputPatch *fb = u->feedbackPatch();
    const bool fbSame = (fb == nullptr || fb->plugin() == nullptr || fb->isPatched() == false)
        ? fbPlugin.isEmpty()
        : (fb->plugin()->name() == fbPlugin && fb->output() == fbLine);
    if (fbSame == false)
        iom->setOutputPatch(m_universe, fbPlugin, fbPlugin.isEmpty() ? QString() : fbName, fbLine, true, 0);
    /* This universe's input given a device: a feedback to that device's own
       port left on a universe with no input of its own (its input let go
       before, its feedback kept) goes, so the board never has two (bench 5:
       the FaderPort patched again had U01's and U08's). */
    if (inSame == false && inPlugin.isEmpty() == false)
        iom->dropOrphanFeedback(m_universe);
    fb = u->feedbackPatch();
    if (fb != nullptr && fbPlugin.isEmpty() == false && m_feedbackIP->isEnabled())
    {
        // In one step, as an output's target (review 21).
        if (fbAddress.isEmpty())
            fb->setPluginParameters({}, { QStringLiteral("outputIP"), QStringLiteral("outputUni") });
        else
            fb->setPluginParameters({ { QStringLiteral("outputIP"), fbAddress },
                                      { QStringLiteral("outputUni"), fbPort } });
    }

    // ---- The universe itself ----
    if (iom->getUniversePassthrough(int(m_universe)) != m_passthrough->isChecked())
    {
        iom->setUniversePassthrough(int(m_universe), m_passthrough->isChecked());
        iom->saveDefaults();
    }
    const RigOwner::Owner slot = RigOwner::Owner(m_slotCombo->currentData().toInt());
    if (iom->universeSlotOwner(int(m_universe)) != slot)
        iom->setUniverseSlotOwner(int(m_universe), slot);
    const QString name = m_nameEdit->text().trimmed();
    if (name.isEmpty() == false && name != u->name())
        iom->setUniverseName(int(m_universe), name);

    m_doc->setModified();
    /* The leg it is now, so a pane filled again finds it. */
    if (doOutput)
    {
        m_origPlugin = plugin;
        m_origLine = line;
    }
    return true;
}

bool ConnectionEditor::confirmRebind(QLCIOPlugin *plugin, quint32 line, const QString &where)
{
    const QString lineName = plugin->outputs().value(int(line));
    const QString via = UniversePatcher::linesAreAddresses(plugin)
                        ? UniversePatcher::lineVia(lineName)
                        : lineLabels(plugin, true).value(int(line), lineName);
    QMessageBox box(QMessageBox::Question, tr("Patch Again"), tr("Send from %1?").arg(via),
                    QMessageBox::Cancel, this);
    const QString saved = m_pend.held.isEmpty() == false
        ? tr("Universe %1 is held on %2: %3.").arg(m_universe + 1).arg(m_pend.uid, m_pend.held)
        : m_pend.uid.isEmpty() && m_pend.params.contains(QStringLiteral("outputIP"))
        ? tr("Universe %1 was kept for %2, on a network this computer was not on.")
              .arg(m_universe + 1).arg(m_pend.params.value(QStringLiteral("outputIP")).toString())
        : tr("Universe %1 was saved on %2, which is not on this computer.")
              .arg(m_universe + 1).arg(m_pend.uid.isEmpty() ? m_pend.plugin : m_pend.uid);
    box.setInformativeText(where.isEmpty()
        ? tr("%1 It will be sent out of %2 from now on.").arg(saved, via)
        : tr("%1 It will be sent out of %2 to %3 from now on.").arg(saved, via, where));
    QPushButton *go = box.addButton(tr("Send from %1").arg(via), QMessageBox::AcceptRole);
    box.setDefaultButton(QMessageBox::Cancel);
    box.setObjectName(QStringLiteral("rebindConfirm"));
    box.exec();
    return box.clickedButton() == go;
}

void ConnectionEditor::reject()
{
    if (m_pane)
    {
        load();                 // Esc in the pane: back to the patch as it is
        m_paneNote->hide();
        return;
    }
    QDialog::reject();
}

void ConnectionEditor::accept()
{
    if (m_pane)
    {
        slotCommit();
        return;
    }
    const bool wasWled = m_origPlugin == QLatin1String("WLED") && m_origIndex >= 0;
    if (apply() == false)
    {
        QMessageBox::warning(this, windowTitle(), m_error);
        return;
    }
    /* A universe newly sent to WLED: now it has a patch, its devices. */
    if (kindOf(pickedPlugin()) == KindWled && (wasWled == false || pickedLine() != m_origLine))
        WledDevicesDialog::edit(m_doc, m_universe, pickedLine(), parentWidget());
    QDialog::accept();
}

/*********************************************************************
 * As a pane
 *********************************************************************/

ConnectionEditor *ConnectionEditor::createPane(Doc *doc, QWidget *parent)
{
    ConnectionEditor *ed = new ConnectionEditor(doc, 0, QString(), 0, parent);
    ed->m_pane = true;
    ed->setWindowFlags(Qt::Widget);
    ed->setObjectName(QStringLiteral("connectionPane"));
    ed->m_buttons->hide();
    ed->m_topForm->setRowVisible(ed->m_universeCombo, false);
    /* Which universe, as a heading: the list on the left picks it. */
    ed->m_paneTitle = new QLabel(ed);
    ed->m_paneTitle->setObjectName(QStringLiteral("connPaneTitle"));
    QFont f = ed->m_paneTitle->font();
    f.setBold(true);
    ed->m_paneTitle->setFont(f);
    ed->m_paneTitle->setWordWrap(true);     // a long universe name wraps, isn't cut
    if (QWidget *body = ed->m_paneNote->parentWidget())
        if (QVBoxLayout *vl = qobject_cast<QVBoxLayout *>(body->layout()))
            vl->insertWidget(0, ed->m_paneTitle);

    /* Made as each is committed: a list picked, a field left. */
    auto commit = [ed]() { ed->schedulePaneCommit(); };
    foreach (QComboBox *c, QList<QComboBox *>() << ed->m_transmitMode << ed->m_sacnMode
             << ed->m_midiMode << ed->m_inputCombo << ed->m_profileCombo << ed->m_midiChannel
             << ed->m_feedbackCombo << ed->m_slotCombo)
        connect(c, QOverload<int>::of(&QComboBox::currentIndexChanged), ed, commit);
    foreach (QLineEdit *e, QList<QLineEdit *>() << ed->m_targetIP << ed->m_sacnIP
             << ed->m_feedbackIP << ed->m_feedbackPort << ed->m_nameEdit)
        connect(e, &QLineEdit::editingFinished, ed, commit);
    foreach (QSpinBox *sp, QList<QSpinBox *>() << ed->m_sacnUniverse << ed->m_sacnPriority
             << ed->m_artnetInUni)
        connect(sp, &QSpinBox::editingFinished, ed, commit);
    connect(ed->m_passthrough, &QCheckBox::toggled, ed, commit);
    /* The computer's audio, as the Universes tab's Audio page has it. */
    if (QWidget *body = ed->m_paneNote->parentWidget())
        if (QVBoxLayout *vl = qobject_cast<QVBoxLayout *>(body->layout()))
            vl->insertWidget(qMax(0, vl->count() - 1), new AudioSettingsPanel(doc, ed));
    ed->markClean();
    return ed;
}

QList<QPair<ConnectionEditor::LegPick, int> > ConnectionEditor::outputLegs(Universe *u)
{
    QList<QPair<LegPick, int> > legs;
    if (u == nullptr)
        return legs;
    for (int i = 0; i < u->outputPatchesCount(); i++)
    {
        OutputPatch *op = u->outputPatch(i);
        if (op != nullptr)
            legs << qMakePair(op->isPending() || op->plugin() == nullptr ? PickKept : PickLive, i);
    }
    const QList<Universe::OfflinePatch> records = u->offlinePatches();
    for (int r = 0; r < records.count(); r++)
        if (records.at(r).tag == Universe::OutputPatchTag)
            legs << qMakePair(PickRecord, r);
    return legs;
}

namespace
{
/* What one output is: patch or record, protocol, interface, destination,
   universe at the far end. */
QString legBase(Universe *u, ConnectionEditor::LegPick pick, int index)
{
    QString plugin, name;
    QMap<QString, QVariant> pp;
    if (pick == ConnectionEditor::PickRecord)
    {
        const QList<Universe::OfflinePatch> records = u->offlinePatches();
        if (index < 0 || index >= records.count())
            return QString();
        plugin = records.at(index).plugin;
        name = records.at(index).uid;
        pp = records.at(index).params;
    }
    else
    {
        OutputPatch *op = index >= 0 && index < u->outputPatchesCount() ? u->outputPatch(index) : nullptr;
        if (op == nullptr)
            return QString();
        plugin = op->pluginName();
        name = op->outputName();
        pp = op->getPluginParameters();
    }
    QStringList v;
    v << (pick == ConnectionEditor::PickRecord ? QStringLiteral("R") : QStringLiteral("P"))
      << plugin << name
      << pp.value(QStringLiteral("outputIP")).toString()
      << pp.value(QStringLiteral("outputUni")).toString()
      << pp.value(QStringLiteral("ucastIP")).toString()
      << pp.value(QStringLiteral("universe")).toString();
    return v.join(QChar(0x1f));
}
}

ConnectionEditor::LegReach ConnectionEditor::legReach(Doc *doc, Universe *u, LegPick pick, int index)
{
    LegReach r;
    if (u == nullptr)
        return r;
    QMap<QString, QVariant> pp;
    QLCIOPlugin *plugin = nullptr;
    if (pick == PickRecord)
    {
        const QList<Universe::OfflinePatch> records = u->offlinePatches();
        if (index < 0 || index >= records.count())
            return r;
        const Universe::OfflinePatch &rec = records.at(index);
        r.plugin = rec.plugin;
        plugin = doc != nullptr && doc->ioPluginCache() != nullptr
                 ? doc->ioPluginCache()->plugin(rec.plugin) : nullptr;
        pp = rec.params;
        r.network = rec.network;
    }
    else
    {
        OutputPatch *op = index >= 0 && index < u->outputPatchesCount() ? u->outputPatch(index) : nullptr;
        if (op == nullptr)
            return r;
        r.plugin = op->pluginName();
        plugin = op->plugin();
        pp = op->getPluginParameters();
        r.network = op->isPending() ? op->pendingNetwork()
                                    : NetworkRoute::networkForLine(op->outputName());
    }
    if (kindOf(plugin) != KindTargets)
        return LegReach();
    if (pp.contains(QStringLiteral("outputIP")))
    {
        r.unicast = pp.value(QStringLiteral("outputIP")).toString();
        r.network.clear();
    }
    else
        r.broadcast = true;
    return r;
}

QString ConnectionEditor::broadcastClash(const LegReach &added, const LegReach &other)
{
    if (added.plugin.isEmpty() || added.plugin != other.plugin)
        return QString();
    auto inside = [](const QString &ip, const QString &network) {
        const QPair<QHostAddress, int> net = QHostAddress::parseSubnet(network);
        const QHostAddress a(ip);
        return net.first.isNull() == false && a.isNull() == false && a.isInSubnet(net);
    };
    if (other.broadcast && added.unicast.isEmpty() == false && inside(added.unicast, other.network))
        return tr("This universe already broadcasts on %1; a unicast output to %2 would get the "
                  "same data twice. Remove the broadcast output, or send to another network.")
                   .arg(other.network, added.unicast);
    if (added.broadcast && other.unicast.isEmpty() == false && inside(other.unicast, added.network))
        return tr("This universe already sends to %1, on %2; a broadcast there would send it the "
                  "same data twice. Remove that output, or broadcast on another network.")
                   .arg(other.unicast, added.network);
    return QString();
}

QString ConnectionEditor::legIdentity(Universe *u, LegPick pick, int index)
{
    if (u == nullptr || pick == PickAuto || pick == PickNew)
        return QString();
    const bool record = pick == PickRecord;
    const QList<QPair<LegPick, int> > legs = outputLegs(u);
    QStringList bases;
    for (int i = 0; i < legs.count(); i++)
    {
        const QString base = legBase(u, legs.at(i).first, legs.at(i).second);
        if ((legs.at(i).first == PickRecord) == record && legs.at(i).second == index)
            return base + QLatin1Char('#') + QString::number(bases.count(base));
        bases << base;
    }
    return QString();
}

bool ConnectionEditor::findLeg(Universe *u, const QString &identity, LegPick *pick, int *index)
{
    if (u == nullptr || identity.isEmpty())
        return false;
    const QList<QPair<LegPick, int> > legs = outputLegs(u);
    QStringList bases;
    for (int i = 0; i < legs.count(); i++)
    {
        const QString base = legBase(u, legs.at(i).first, legs.at(i).second);
        if (base + QLatin1Char('#') + QString::number(bases.count(base)) == identity)
        {
            if (pick != nullptr)
                *pick = legs.at(i).first;
            if (index != nullptr)
                *index = legs.at(i).second;
            return true;
        }
        bases << base;
    }
    return false;
}

void ConnectionEditor::setLeg(quint32 universe, LegPick pick, int index)
{
    m_universe = universe;
    m_legPick = pick;
    m_legPickIndex = index;
    {
        InputOutputMap *iom = m_doc->inputOutputMap();
        m_legPickId = legIdentity(iom != nullptr ? iom->universe(universe) : nullptr, pick, index);
    }
    m_origPlugin.clear();
    m_origLine = 0;
    m_paneNote->hide();
    load();
}

void ConnectionEditor::setUniverse(quint32 universe, const QString &pluginName, quint32 line)
{
    m_legPick = PickAuto;
    m_legPickIndex = -1;
    m_legPickId.clear();
    m_universe = universe;
    m_origPlugin = pluginName;
    m_origLine = line;
    m_paneNote->hide();
    load();
}

bool ConnectionEditor::commitPending()
{
    if (m_pane == false)
        return true;
    if (isClean())
    {
        m_commitQueued = false;
        return true;
    }
    slotCommit();
    return m_paneNote->isHidden();
}

void ConnectionEditor::discardPending()
{
    m_commitQueued = false;
    m_paneNote->hide();
    load();
}

void ConnectionEditor::reloadIfClean()
{
    /* A commit queued with nothing changed (a fill's own) is no edit. */
    if (isClean() == false)
        return;
    load();
}

QString ConnectionEditor::formState() const
{
    return outputFormState() + QChar(0x1e) + otherFormState();
}

QString ConnectionEditor::outputFormState() const
{
    QStringList v;
    v << pickedPluginName() << QString::number(m_interfaceCombo->currentIndex())
      << QString::number(m_autoInterface)
      << m_targetIP->text().trimmed() << QString::number(m_targetCombo->currentIndex() == 0)
      << m_targetPort->text().trimmed()
      << m_transmitMode->currentText()
      << QString::number(m_sacnMulticast->isChecked()) << m_sacnIP->text().trimmed()
      << QString::number(m_sacnUniverse->value()) << QString::number(m_sacnPriority->value())
      << m_sacnMode->currentText() << m_midiMode->currentText();
    return v.join(QChar(0x1f));
}

QString ConnectionEditor::otherFormState() const
{
    QStringList v;
    v << QString::number(m_inputCombo->currentIndex())
      << QString::number(m_profileCombo->currentIndex())
      << QString::number(m_midiChannel->currentIndex())
      << QString::number(m_artnetInUni->value())
      << QString::number(m_feedbackCombo->currentIndex())
      << m_feedbackIP->text().trimmed() << m_feedbackPort->text().trimmed()
      << QString::number(m_passthrough->isChecked()) << m_nameEdit->text().trimmed()
      << QString::number(m_slotCombo->currentData().toInt());
    return v.join(QChar(0x1f));
}

bool ConnectionEditor::isClean() const
{
    return outputFormState() == m_cleanOutput && otherFormState() == m_cleanOther;
}

void ConnectionEditor::markClean()
{
    m_cleanOutput = outputFormState();
    m_cleanOther = otherFormState();
}

bool ConnectionEditor::awaitingDestination() const
{
    QLCIOPlugin *p = pickedPlugin();
    if (p == nullptr || kindOf(p) != KindTargets)
        return false;
    // Its own leg, or the kept one as saved: where it goes is known.
    if ((editedPatch() != nullptr && p->name() == m_origPlugin)
            || (m_origIndex < 0 && m_pend.plugin == p->name()))
        return false;
    return m_targetIP->text().trimmed().isEmpty() && m_targetCombo->currentIndex() != 0;
}

void ConnectionEditor::schedulePaneCommit()
{
    if (m_pane == false || m_loading || m_commitQueued)
        return;
    m_commitQueued = true;
    QTimer::singleShot(0, this, &ConnectionEditor::slotCommit);
}

void ConnectionEditor::slotCommit()
{
    m_commitQueued = false;
    if (m_pane == false || isClean())
        return;
    /* A protocol picked with nowhere to send yet: nothing to apply until
       Send To says where (the line under it asks); any other edit goes now,
       and the pick stays on screen. */
    const bool waiting = awaitingDestination();
    if (waiting && otherFormState() == m_cleanOther)
        return;
    if (apply() == false)
    {
        m_paneNote->setText(m_error);
        m_paneNote->show();
        m_goOutputButton->setText(m_errorGoText);
        m_goOutputButton->setVisible(m_errorGoLeg.isEmpty() == false);
        return;
    }
    m_paneNote->hide();
    if (waiting)
    {
        m_cleanOther = otherFormState();
        emit changed();
        return;
    }
    load();
    emit changed();
}
