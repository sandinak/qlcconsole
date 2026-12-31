/*
  Q Light Controller
  addfixture.cpp

  Copyright (c) Heikki Junnila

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

#include <QNetworkAccessManager>
#include <QCheckBox>
#include <QDateTime>
#include <QLocale>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QNetworkProxy>
#include <QJsonDocument>
#include <QJsonObject>
#include <QHBoxLayout>
#include <QTimer>
#include <QDialogButtonBox>
#include <QTreeWidgetItem>
#include <QKeyEvent>
#include <QTreeWidget>
#include <QPushButton>
#include <QMessageBox>
#include <QHeaderView>
#include <QByteArray>
#include <QSettings>
#include <QLineEdit>
#include <QComboBox>
#include <QStandardItemModel>
#include <QSpinBox>
#include <QLabel>
#include <QHostAddress>
#include <QDebug>
#include <QAction>
#include <QSet>

#include "qlcfixturedefcache.h"
#include "qlcfixturemode.h"
#include "qlcfixturedef.h"

#include "treefold.h"
#include "wledconfigcheck.h"
#include "devicehttp.h"
#include "wledfixture.h"
#include "addresstool.h"
#include <QGridLayout>
#include <QVBoxLayout>
#include "addfixture.h"
#include "onlinefixturelibrary.h"
#include "statecolours.h"
#include "fixtureindex.h"
#include "apputil.h"
#include "patchplanner.h"
#include "doc.h"

#define SETTINGS_GEOMETRY "addfixture/geometry"

#define KColumnName 0
#define KColumnSource 1

AddFixture::AddFixture(QWidget* parent, const Doc* doc, const Fixture* fxi)
    : QDialog(parent)
    , m_doc(doc)
{
    setProperty("helpTopic", QStringLiteral("fixture-manager.md#patching-the-patch-dialog"));
    /* A fixture type made since the app started (the Fixture Editor, a file
       put in the folder) is listed without a restart. The App's watch on
       the folder does this as it happens; this is for a folder that tells
       nobody (a synced or network one). */
    if (m_doc != NULL && m_doc->fixtureDefCache() != NULL)
        m_doc->fixtureDefCache()->loadNew(QLCFixtureDefCache::userDefinitionDirectory());
    m_addressValue = 0;
    m_universeValue = 0;
    m_amountValue = 1;
    m_gapValue = 0;
    m_channelsValue = 1;
    m_fixtureDef = NULL;
    m_mode = NULL;
    m_fxiCount = 0;
    m_fixtureID = Fixture::invalidId();
    m_invalidAddressFlag = false;
    m_inventoryMode = false;

    setupUi(this);
    TreeFoldButtons::above(m_tree);
    m_addrErrorLabel->hide();
    m_nameErrorLabel->hide();

    /* Search online: definitions this computer doesn't have, from the QLC+
       fixture library and the Open Fixture Library, under the search box. */
    m_onlineCheck = new QCheckBox(tr("Search online"), this);
    m_onlineCheck->setObjectName(QStringLiteral("m_onlineCheck"));
    m_onlineCheck->setToolTip(tr("Also list fixtures from the QLC+ fixture library and the "
                                 "Open Fixture Library that aren't on this computer. Picking "
                                 "one downloads it, checks it and adds it to your Fixtures "
                                 "folder; saving the show keeps a copy in it."));
    m_onlineCheck->setChecked(OnlineFixtureLibrary::enabled());
    if (QGridLayout *grid = qobject_cast<QGridLayout *>(layout()))
    {
        grid->removeWidget(m_searchEdit);
        QHBoxLayout *row = new QHBoxLayout();
        row->addWidget(m_searchEdit, 1);
        row->addWidget(m_onlineCheck);
        grid->addLayout(row, 0, 1);
    }

    /* Connection: DMX (through a converter node / wireless receiver) or
       Network (the fixture speaks ArtNet/sACN itself and takes a unicast IP). */
    m_connectionCombo = new QComboBox(m_propertiesGroup);
    m_connectionCombo->setObjectName(QStringLiteral("m_connectionCombo"));
    m_connectionCombo->addItem(tr("DMX"), connectionKey(Fixture::Dmx, Fixture::ArtNetTransport));
    m_connectionCombo->addItem(tr("Network (ArtNet/sACN)"), connectionKey(Fixture::Network, Fixture::ArtNetTransport));
    m_connectionCombo->addItem(tr("Network (WLED, JSON over Wi-Fi)"), connectionKey(Fixture::Network, Fixture::WledTransport));
    m_connectionCombo->addItem(tr("Network (WLED pixels, DDP)"), connectionKey(Fixture::Network, Fixture::DdpTransport));
    m_connectionCombo->setItemData(m_connectionCombo->count() - 1,
        tr("A WLED as its LEDs, sent by DDP, WLED's own pixel protocol: one run of LEDs "
           "with no universes to set on the device. For WLED models."), Qt::ToolTipRole);
    m_connectionCombo->setToolTip(tr("DMX fixtures hang off a node or wireless receiver. "
                                     "Network fixtures are their own endpoint and are "
                                     "sent to at their own IP -- as Art-Net DMX, as DDP "
                                     "for a WLED's LEDs, or for WLED on Wi-Fi, as its "
                                     "look's state through WLED's own API, only when it "
                                     "changes."));
    m_ipEdit = new QLineEdit(m_propertiesGroup);
    m_ipEdit->setPlaceholderText(tr("unicast IP, e.g. 172.18.2.41"));
    m_ipEdit->setEnabled(false);
    if (QGridLayout *pg = qobject_cast<QGridLayout *>(m_propertiesGroup->layout()))
    {
        const int row = pg->rowCount();
        pg->addWidget(new QLabel(tr("Connection:"), m_propertiesGroup), row, 0);
        pg->addWidget(m_connectionCombo, row, 2);
        pg->addWidget(new QLabel(tr("IP address:"), m_propertiesGroup), row + 1, 0);
        pg->addWidget(m_ipEdit, row + 1, 2);
        // A batch of network fixtures: one IP each, counting up -- say which.
        m_ipRangeLabel = new QLabel(m_propertiesGroup);
        m_ipRangeLabel->setStyleSheet("QLabel { color: #909090; }");
        m_ipRangeLabel->hide();
        pg->addWidget(m_ipRangeLabel, row + 2, 2);

        /* A WLED as its LEDs: how many, read from the device (or typed). */
        m_ledsLabel = new QLabel(tr("LEDs:"), m_propertiesGroup);
        m_ledsSpin = new QSpinBox(m_propertiesGroup);
        m_ledsSpin->setObjectName(QStringLiteral("m_ledsSpin"));
        m_ledsSpin->setRange(1, WledFixture::MaxPixels);
        m_ledsSpin->setValue(50);
        m_ledsSpin->setToolTip(tr("How many LEDs the WLED drives: each is a head of its own, "
                                  "so pixel effects and RGB Matrix run on every LED."));
        m_ledsReadButton = new QPushButton(tr("Read from WLED"), m_propertiesGroup);
        m_ledsReadButton->setObjectName(QStringLiteral("m_ledsReadButton"));
        m_ledsReadButton->setToolTip(tr("Ask the WLED at the IP address how many LEDs it drives, "
                                        "and whether they have a white channel."));
        QHBoxLayout *ledRow = new QHBoxLayout();
        ledRow->setContentsMargins(0, 0, 0, 0);
        ledRow->addWidget(m_ledsSpin, 1);
        ledRow->addWidget(m_ledsReadButton);
        pg->addWidget(m_ledsLabel, row + 3, 0);
        pg->addLayout(ledRow, row + 3, 2);
        m_ledsInfoLabel = new QLabel(m_propertiesGroup);
        m_ledsInfoLabel->setObjectName(QStringLiteral("m_ledsInfoLabel"));
        m_ledsInfoLabel->setStyleSheet("QLabel { color: #909090; }");
        m_ledsInfoLabel->setWordWrap(true);
        pg->addWidget(m_ledsInfoLabel, row + 4, 2);
        m_ipConflictLabel = new QLabel(m_propertiesGroup);
        m_ipConflictLabel->setObjectName(QStringLiteral("m_ipConflictLabel"));
        m_ipConflictLabel->setStyleSheet("QLabel { color: #e08000; }");
        m_ipConflictLabel->setWordWrap(true);
        m_ipConflictLabel->hide();
        pg->addWidget(m_ipConflictLabel, row + 5, 2);
        m_ledsLabel->hide();
        m_ledsSpin->hide();
        m_ledsReadButton->hide();
        m_ledsInfoLabel->hide();
    }
    m_nam = new DeviceHttp(this);
    m_nam->setProxy(QNetworkProxy::NoProxy);        // WLEDs are on the show LAN
    m_ledsReadTimer = new QTimer(this);
    m_ledsReadTimer->setSingleShot(true);
    m_ledsReadTimer->setInterval(700);
    connect(m_ledsReadTimer, &QTimer::timeout, this, [this]() {
        if (pixelModePicked() && !ipAddress().isEmpty() && ipAddress() != m_ledsAskedIp)
            readLedsFromDevice();
    });
    if (m_ledsSpin != NULL)
    {
        connect(m_ledsSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int) {
            if (pixelModePicked())
                buildPixelPreview();
        });
        connect(m_ledsReadButton, &QPushButton::clicked, this, [this]() { readLedsFromDevice(); });
    }
    /* WLED by its own API: a universe of its own, sent to its IP -- said
       where the universe and address are, which don't apply. */
    if (QGridLayout *pg = qobject_cast<QGridLayout *>(m_propertiesGroup->layout()))
    {
        const int at = pg->indexOf(m_addrErrorLabel);
        if (at >= 0)
        {
            int row, col, rowSpan, colSpan;
            pg->getItemPosition(at, &row, &col, &rowSpan, &colSpan);
            delete pg->takeAt(at);
            QVBoxLayout *box = new QVBoxLayout();
            box->setContentsMargins(0, 0, 0, 0);
            box->setSpacing(0);
            m_ownUniverseLabel = new QLabel(tr("Gets a universe of its own, sent to its IP."),
                                            m_propertiesGroup);
            m_ownUniverseLabel->setObjectName(QStringLiteral("m_ownUniverseLabel"));
            m_ownUniverseLabel->setStyleSheet("QLabel { color: #909090; }");
            m_ownUniverseLabel->setWordWrap(true);
            m_ownUniverseLabel->hide();
            box->addWidget(m_ownUniverseLabel);
            box->addWidget(m_addrErrorLabel);
            pg->addLayout(box, row, col, rowSpan, colSpan);
        }
    }
    connect(m_connectionCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) {
                m_ipEdit->setEnabled(connection() == Fixture::Network);
                // The pixel modes are offered on Network (ArtNet/sACN) and DDP only.
                if (m_fixtureDef != NULL)
                {
                    const QString was = m_modeCombo->currentText();
                    fillModeCombo();
                    const int idx = m_modeCombo->findText(was);
                    if (idx > 0)
                    {
                        m_modeCombo->setCurrentIndex(idx);
                        slotModeActivated(idx);
                    }
                }
                updateMaximumAmount();
                updateIpRange();
                updateAddressFields();
                updateIpConflict();
            });
    connect(m_ipEdit, &QLineEdit::textChanged, this, [this]() {
        updateIpRange();
        updateIpConflict();
        if (pixelModePicked())
            m_ledsReadTimer->start();
        updateAddressFields();
    });

    QAction* action = new QAction(this);
    action->setShortcut(QKeySequence(QKeySequence::Close));
    connect(action, SIGNAL(triggered(bool)), this, SLOT(reject()));
    addAction(action);

    connect(m_tree, SIGNAL(itemSelectionChanged()),
            this, SLOT(slotSelectionChanged()));
    connect(m_tree, SIGNAL(itemDoubleClicked(QTreeWidgetItem*,int)),
            this, SLOT(slotTreeDoubleClicked(QTreeWidgetItem*)));
    connect(m_modeCombo, SIGNAL(activated(int)),
            this, SLOT(slotModeActivated(int)));
    connect(m_universeCombo, SIGNAL(activated(int)),
            this, SLOT(slotUniverseActivated(int)));
    connect(m_addressSpin, SIGNAL(valueChanged(int)),
            this, SLOT(slotAddressChanged(int)));
    connect(m_channelsSpin, SIGNAL(valueChanged(int)),
            this, SLOT(slotChannelsChanged(int)));
    connect(m_nameEdit, SIGNAL(textEdited(const QString&)),
            this, SLOT(slotNameEdited(const QString&)));
    connect(m_gapSpin, SIGNAL(valueChanged(int)),
            this, SLOT(slotGapSpinChanged(int)));
    connect(m_amountSpin, SIGNAL(valueChanged(int)),
            this, SLOT(slotAmountSpinChanged(int)));
    connect(m_searchEdit, SIGNAL(textChanged(QString)),
            this, SLOT(slotSearchFilterChanged(QString)));
    connect(m_diptoolButton, SIGNAL(clicked()),
            this, SLOT(slotDiptoolButtonClicked()));
    OnlineFixtureLibrary *online = OnlineFixtureLibrary::instance();
    connect(m_onlineCheck, &QCheckBox::toggled, this, &AddFixture::slotOnlineToggled);
    connect(online, &OnlineFixtureLibrary::indexReady, this, &AddFixture::slotOnlineIndexReady);
    connect(online, &OnlineFixtureLibrary::indexFailed, this, &AddFixture::slotOnlineIndexFailed);
    connect(online, &OnlineFixtureLibrary::installed, this, &AddFixture::slotOnlineInstalled);
    connect(online, &OnlineFixtureLibrary::failed, this, &AddFixture::slotOnlineFailed);
    if (m_onlineCheck->isChecked())
        online->load();
    m_searchEdit->installEventFilter(this);     // Return picks a match

    /* Fill fixture definition tree (and select a fixture def) */
    if (fxi != NULL)
    {
        fillTree(fxi->fixtureDef()->manufacturer(), fxi->fixtureDef()->model());
        m_fixtureID = fxi->id();
    }
    else
        fillTree(KXMLFixtureGeneric, KXMLFixtureGeneric);

    /* Fill universe combo with available universes */
    m_universeCombo->addItems(m_doc->inputOutputMap()->universeNames());

    /* Simulate first selection and find the next free address */
    slotSelectionChanged();

    if (fxi != NULL)
    {
        // Universe
        m_universeCombo->setCurrentIndex(fxi->universe());
        slotUniverseActivated(fxi->universe());

        m_addressSpin->setValue(fxi->address() + 1);
        m_addressValue = fxi->address();

        m_multipleGroup->setEnabled(false);

        m_connectionCombo->setCurrentIndex(m_connectionCombo->findData(
            connectionKey(fxi->connection(), fxi->connection() == Fixture::Network
                                             ? fxi->transport() : Fixture::ArtNetTransport)));
        m_ipEdit->setText(fxi->ipAddress());

        // Name
        m_nameEdit->setText(fxi->name());
        slotNameEdited(fxi->name());
        m_nameEdit->setModified(true); // Prevent auto-naming

        // A WLED as its LEDs: as many as it has (not asked again).
        if (WledFixture::isPixelMode(fxi) && m_ledsSpin != NULL)
        {
            m_ledsAskedIp = fxi->ipAddress();
            m_ledsSpin->blockSignals(true);
            m_ledsSpin->setValue(fxi->heads());
            m_ledsSpin->blockSignals(false);
        }

        // Mode
        int index = m_modeCombo->findText(fxi->fixtureMode()->name());
        if (index != -1)
        {
            m_channelsSpin->setValue(fxi->channels());
            m_modeCombo->setCurrentIndex(index);
            slotModeActivated(index);
        }
    }
    else
    {
        slotUniverseActivated(0);
        findAddress();

        m_channelsSpin->setValue(1);
    }

    QSettings settings;
    QVariant var = settings.value(SETTINGS_GEOMETRY);
    if (var.isValid() == true)
        restoreGeometry(var.toByteArray());
    AppUtil::ensureWidgetIsVisible(this);

    // Set focus on the search bar
    m_searchEdit->setFocus();
}

AddFixture::~AddFixture()
{
    delete m_pixelDef;
    QSettings settings;
    settings.setValue(SETTINGS_GEOMETRY, saveGeometry());

    // A search opens what it finds: that isn't what the user keeps open.
    if (!m_searchEdit->text().trimmed().isEmpty())
        return;

    QList<QVariant> expanded;
    QTreeWidgetItem * root = m_tree->invisibleRootItem();

    for (int i=0; i < root->childCount(); i++)
    {
        QTreeWidgetItem * manuf = root->child(i);
        if (manuf->isExpanded())
        {
            expanded << manuf->text(KColumnName);
        }
    }

    settings.setValue(SETTINGS_EXPANDED, expanded);
}

/*****************************************************************************
 * Value getters
 *****************************************************************************/

QLCFixtureDef* AddFixture::fixtureDef() const
{
    return m_fixtureDef;
}

QLCFixtureMode *AddFixture::mode() const
{
    return m_mode;
}

QString AddFixture::name() const
{
    return m_nameValue;
}

quint32 AddFixture::address() const
{
    return m_addressValue;
}

quint32 AddFixture::universe() const
{
    return m_universeValue;
}

int AddFixture::amount() const
{
    return m_amountValue;
}

quint32 AddFixture::gap() const
{
    return m_gapValue;
}

quint32 AddFixture::channels() const
{
    return m_channelsValue;
}

bool AddFixture::ownUniverse() const
{
    return !m_inventoryMode && connection() == Fixture::Network
           && (transport() == Fixture::WledTransport || pixelModePicked());
}

int AddFixture::pixelLeds() const
{
    return (pixelModePicked() && m_ledsSpin != NULL) ? m_ledsSpin->value() : 0;
}

bool AddFixture::pixelRgbw() const
{
    bool rgbw = false;
    return pixelModePicked(&rgbw) && rgbw;
}

bool AddFixture::pixelModePicked(bool *rgbw) const
{
    const int data = m_modeCombo->currentData().toInt();
    if (m_fixtureDef == NULL || data >= 0 || !m_modeCombo->currentData().isValid())
        return false;
    if (rgbw != NULL)
        *rgbw = data == -2;
    return true;
}

void AddFixture::buildPixelPreview()
{
    bool rgbw = false;
    if (!pixelModePicked(&rgbw) || m_ledsSpin == NULL)
        return;
    const int leds = m_ledsSpin->value();
    const bool ddp = connection() == Fixture::Network && transport() == Fixture::DdpTransport;
    QLCFixtureDef *def = WledFixture::pixelDefinition(m_fixtureDef, leds, rgbw, ddp ? -1 : 0);
    m_mode = def->modes().first();
    delete m_pixelDef;
    m_pixelDef = def;

    const int channels = m_mode->channels().size();
    m_channelsValue = quint32(channels);
    m_channelsSpin->blockSignals(true);
    m_channelsSpin->setMaximum(qMax(1000, channels));   // all of them, as many as there are
    m_channelsSpin->setValue(channels);
    m_channelsSpin->blockSignals(false);

    // The channels: the first LEDs, not thousands of rows.
    m_channelList->clear();
    const int shown = qMin(channels, 12);
    for (int i = 0; i < shown; i++)
        new QListWidgetItem(QString("%1: %2").arg(i + 1).arg(m_mode->channel(quint32(i))->name()),
                            m_channelList);
    if (shown < channels)
        new QListWidgetItem(tr("… %1 channels in all, %2 per LED").arg(channels).arg(rgbw ? 4 : 3),
                            m_channelList);

    // Where they go: one universe, or a run of them as WLED takes them.
    const WledFixture::UniverseSpan span = WledFixture::universeSpan(leds, rgbw, 0);
    if (ddp)
    {
        const int n = WledFixture::ddpUniverseCount(leds, rgbw);
        m_ledsInfoLabel->setText(n > 1 ? tr("%1 channels: one run of LEDs by DDP, over %2 universes "
                                            "of its own in this show. Nothing to set on the WLED "
                                            "but to listen.").arg(channels).arg(n)
                                       : tr("%1 channels: one run of LEDs by DDP, one universe of "
                                            "its own in this show.").arg(channels));
    }
    else if (span.leds.size() > 1)
        m_ledsInfoLabel->setText(tr("%1 channels: %2 universes of its own, one after another, "
                                    "%3 LEDs each from channel 1 (the last %4), as WLED takes them.")
                                     .arg(channels).arg(span.leds.size())
                                     .arg(WledFixture::ledsPerUniverse(rgbw)).arg(span.leds.last()));
    else
        m_ledsInfoLabel->setText(tr("%1 channels: one universe of its own.").arg(channels));
    updateAddressFields();
}

void AddFixture::updatePixelRows()
{
    if (m_ledsSpin == NULL)
        return;
    const bool pixels = pixelModePicked();
    m_ledsLabel->setVisible(pixels);
    m_ledsSpin->setVisible(pixels);
    m_ledsReadButton->setVisible(pixels);
    m_ledsInfoLabel->setVisible(pixels);
    m_ledsReadButton->setEnabled(!ipAddress().isEmpty());
}

void AddFixture::readLedsFromDevice()
{
    const QString ip = ipAddress();
    if (ip.isEmpty() || m_nam == NULL)
        return;
    m_ledsAskedIp = ip;
    m_ledsInfoLabel->setText(tr("Asking %1 how many LEDs it drives…").arg(ip));
    QNetworkRequest req(QUrl(WledConfigCheck::baseUrl(ip) + QStringLiteral("/json/info")));
    req.setTransferTimeout(3000);
    QNetworkReply *r = m_nam->get(req);
    connect(r, &QNetworkReply::finished, this, [this, r, ip]() {
        r->deleteLater();
        if (ip != ipAddress())
            return;                 // asked about another one since
        const QJsonObject leds = r->error() == QNetworkReply::NoError
            ? QJsonDocument::fromJson(r->readAll()).object().value(QStringLiteral("leds")).toObject()
            : QJsonObject();
        const int count = leds.value(QStringLiteral("count")).toInt();
        if (count <= 0)
        {
            m_ledsInfoLabel->setText(tr("%1 did not answer: type how many LEDs it has.").arg(ip));
            return;
        }
        /* White: "rgbw" (older firmware) or the light capabilities' white
           bit (lc, bit 1). */
        const bool white = leds.value(QStringLiteral("rgbw")).toBool()
                           || (leds.value(QStringLiteral("lc")).toInt() & 0x02) != 0;
        const int want = m_modeCombo->findData(white ? -2 : -1);
        if (want >= 0 && want != m_modeCombo->currentIndex())
        {
            m_modeCombo->setCurrentIndex(want);
            slotModeActivated(want);
        }
        m_ledsSpin->setValue(qMin(count, WledFixture::MaxPixels));
        buildPixelPreview();
        m_ledsInfoLabel->setText(tr("Read from the WLED: %1 LEDs, %2. ").arg(count)
                                     .arg(white ? tr("RGBW") : tr("RGB"))
                                 + m_ledsInfoLabel->text());
    });
}

void AddFixture::updateIpConflict()
{
    if (m_ipConflictLabel == NULL)
        return;
    const QString ip = ipAddress();
    const bool wledHere = transport() == Fixture::WledTransport
        || (m_fixtureDef != NULL
            && m_fixtureDef->manufacturer().compare(QLatin1String("WLED"), Qt::CaseInsensitive) == 0);
    QString text;
    if (!ip.isEmpty() && wledHere)
    {
        const bool api = transport() == Fixture::WledTransport;
        foreach (Fixture *other, m_doc->fixtures())
        {
            if (other == NULL || other->id() == m_fixtureID || other->ipAddress() != ip
                || other->connection() != Fixture::Network
                || !WledConfigCheck::isWled(other)
                || (other->transport() == Fixture::WledTransport) == api)
                continue;
            text = api ? tr("%1 is already %2, sent to as Art-Net/sACN: while that streams, the WLED "
                            "ignores this one's looks. Use one of the two.").arg(ip, other->name())
                       : tr("%1 is already %2, driven through WLED's API: while this streams, the WLED "
                            "ignores that one's looks. Use one of the two.").arg(ip, other->name());
            break;
        }
    }
    m_ipConflictLabel->setText(text);
    m_ipConflictLabel->setVisible(!text.isEmpty());
}

bool AddFixture::routesElsewhere() const
{
    /* A WLED patched as its LEDs gets its own run of universes
       (ownUniverse()), never this. */
    if (m_inventoryMode || connection() != Fixture::Network
        || transport() != Fixture::ArtNetTransport || pixelModePicked())
        return false;
    const QString first = ipAddress();
    if (QHostAddress(first).protocol() != QAbstractSocket::IPv4Protocol)
        return false;
    const int n = qMax(1, m_amountValue);
    for (int i = 0; i < n; i++)
    {
        const QString ip = n > 1 ? AppUtil::nthAddress(first, i) : first;
        if (ip.isEmpty())
            break;
        if (PatchPlanner::universeReaches(const_cast<Doc *>(m_doc), m_universeValue, ip) != PatchPlanner::NetRouted)
            return true;
    }
    return false;
}

void AddFixture::updateAddressFields()
{
    QTreeWidgetItem *item = m_tree->currentItem();
    const bool picked = item != NULL && item->parent() != NULL;
    const bool own = ownUniverse();
    const bool elsewhere = !own && routesElsewhere();
    m_universeCombo->setEnabled(picked && !own);
    m_addressSpin->setEnabled(picked && !own);
    m_diptoolButton->setEnabled(!own);
    // Each device is its own universe there, at the address given.
    m_gapSpin->setEnabled(picked && !own && !elsewhere);
    m_gapLabel->setEnabled(!own && !elsewhere);
    m_universeLabel->setEnabled(!own);
    m_addressLabel->setEnabled(!own);
    if (m_ownUniverseLabel != NULL)
    {
        bool rgbw = false;
        if (own && pixelModePicked(&rgbw) && m_ledsSpin != NULL && transport() == Fixture::DdpTransport)
        {
            const int n = WledFixture::ddpUniverseCount(m_ledsSpin->value(), rgbw);
            m_ownUniverseLabel->setText(n > 1 ? tr("Gets %1 universes of its own, one after another, "
                                                   "sent to its IP as DDP.").arg(n)
                                              : tr("Gets a universe of its own, sent to its IP as DDP."));
        }
        else if (own && pixelModePicked(&rgbw) && m_ledsSpin != NULL)
        {
            const int n = WledFixture::universeSpan(m_ledsSpin->value(), rgbw, 0).leds.size();
            m_ownUniverseLabel->setText(n > 1 ? tr("Gets %1 universes of its own, one after another, "
                                                   "sent to its IP as Art-Net.").arg(n)
                                              : tr("Gets a universe of its own, sent to its IP as Art-Net."));
        }
        else if (own)
            m_ownUniverseLabel->setText(tr("Gets a universe of its own, sent to its IP."));
        else if (elsewhere)
        {
            QString detail;
            const PatchPlanner::NetRoute r =
                PatchPlanner::universeReaches(const_cast<Doc *>(m_doc), m_universeValue, ipAddress(), &detail);
            const QString uni = m_universeCombo->currentText();
            m_ownUniverseLabel->setText(r == PatchPlanner::NetNoOutput
                ? tr("%1 has no output yet: it gets one, sent to its IP.").arg(uni)
                : r == PatchPlanner::NetOtherIp && !detail.isEmpty()
                ? tr("%1 goes to %2, not this IP: it goes on a universe sent to its IP, "
                     "at this address.").arg(uni, detail)
                : tr("%1 doesn't reach this IP: it goes on a universe sent to its IP, "
                     "at this address.").arg(uni));
        }
        m_ownUniverseLabel->setVisible(own || elsewhere);
    }
    checkOverlapping();
}

void AddFixture::setInventoryMode(bool inventory)
{
    m_inventoryMode = inventory;
    QWidget *addressBits[] = { m_universeLabel, m_universeCombo, m_addressLabel, m_addressSpin,
                               m_diptoolButton, m_gapLabel, m_gapSpin, m_addrErrorLabel };
    for (QWidget *w : addressBits)
        w->setVisible(!inventory);
    // The channel count is a footprint decision, so it is made when patching
    // (the Patch dialog has a Mode / channels column). A generic dimmer starts
    // at one channel; a real fixture starts in the mode preselected here, which
    // can be changed then too.
    m_channelsLabel->setVisible(!inventory);
    m_channelsSpin->setVisible(!inventory);
    m_modeCombo->setToolTip(inventory
        ? tr("The mode you expect to use. It can be changed when you patch, unless a "
             "scene sets this fixture's channels directly.")
        : QString());
    if (inventory)
    {
        setWindowTitle(tr("Add to Inventory"));
        m_addrErrorLabel->hide();
        m_invalidAddressFlag = false;
    }
    updateMaximumAmount();
    updateAddressFields();
}

int AddFixture::connectionKey(Fixture::Connection c, Fixture::Transport t)
{
    return int(c) * 10 + int(t);
}

Fixture::Connection AddFixture::connection() const
{
    return Fixture::Connection(m_connectionCombo->currentData().toInt() / 10);
}

Fixture::Transport AddFixture::transport() const
{
    return Fixture::Transport(m_connectionCombo->currentData().toInt() % 10);
}

QString AddFixture::ipAddress() const
{
    return connection() == Fixture::Network ? m_ipEdit->text().trimmed() : QString();
}

bool AddFixture::invalidAddress()
{
    return m_invalidAddressFlag;
}

/*****************************************************************************
 * Fillers
 *****************************************************************************/

void AddFixture::fillTree(const QString& selectManufacturer,
                          const QString& selectModel)
{
    QTreeWidgetItem* parent = NULL;
    QTreeWidgetItem* child;
    QString manuf;
    QString model;
    QList<QVariant> expanded;

    QSettings settings;
    QVariant var = settings.value(SETTINGS_EXPANDED);
    if (var.isValid() == true)
    {
        expanded = var.toList();
    }

    /* Clear the tree of any previous data */
    m_tree->clear();
    m_fxiCount = 0;

    const bool filtering = !m_searchEdit->text().trimmed().isEmpty();
    const QHash<QString, QLCFixtureDef *> defs = AppUtil::definitionsByName(m_doc->fixtureDefCache());
    m_tree->setColumnCount(2);
    m_tree->setHeaderLabels(QStringList() << tr("Fixture Model") << tr("Source"));
    // The model column takes what the Source column leaves, never the
    // other way round (it was cut to "Generic RG…").
    m_tree->setMinimumWidth(320);
    m_tree->header()->setStretchLastSection(false);
    m_tree->header()->setSectionResizeMode(KColumnName, QHeaderView::Stretch);
    m_tree->header()->setSectionResizeMode(KColumnSource, QHeaderView::ResizeToContents);

    /* Add all known fixture definitions to the tree */
    QStringListIterator it(m_doc->fixtureDefCache()->manufacturers());
    while (it.hasNext() == true)
    {
        bool manufAdded = false;

        manuf = it.next();
        if (manuf == KXMLFixtureGeneric)
            continue;

        QStringListIterator modit(m_doc->fixtureDefCache()->models(manuf));
        while (modit.hasNext() == true)
        {
            model = modit.next();

            /* The fixture to select (one just fetched online) always shows. */
            if (matchesSearch(manuf, model) == false &&
                (manuf != selectManufacturer || model != selectModel))
                    continue;

            if (manufAdded == false)
            {
                parent = new QTreeWidgetItem(m_tree);
                parent->setText(KColumnName, manuf);
                manufAdded = true;
            }
            child = new QTreeWidgetItem(parent);
            child->setText(KColumnName, model);
            AppUtil::showDefinitionSource(child, KColumnSource, defs.value(manuf + QLatin1Char('\n') + model));

            if (manuf == selectManufacturer &&
                    model == selectModel)
            {
                parent->setExpanded(true);
                m_tree->setCurrentItem(child);
            }
            else if (filtering || expanded.indexOf(manuf) != -1)
            {
                parent->setExpanded(true);      // a search shows its matches
            }
            m_fxiCount++;
        }
    }

    /* Sort the tree A-Z BEFORE appending a generic entries */
    m_tree->sortItems(0, Qt::AscendingOrder);

    fillOnline();

    /* Create a parent for the generic devices */
    parent = new QTreeWidgetItem(m_tree);
    parent->setText(KColumnName, KXMLFixtureGeneric);
    QStringListIterator modit(m_doc->fixtureDefCache()->models(KXMLFixtureGeneric));
    while (modit.hasNext() == true)
    {
        model = modit.next();
        child = new QTreeWidgetItem(parent);
        child->setText(KColumnName, model);

        if (selectManufacturer == KXMLFixtureGeneric &&
                model == selectModel)
        {
            parent->setExpanded(true);
            m_tree->setCurrentItem(child);
        }
        // The generic types are always listed; a search counts its matches.
        const bool matches = matchesSearch(KXMLFixtureGeneric, model);
        if (filtering ? matches : expanded.indexOf(KXMLFixtureGeneric) != -1)
            parent->setExpanded(true);
        if (matches)
            m_fxiCount++;
    }

    /* Create a child for generic dimmer device */
    child = new QTreeWidgetItem(parent);
    child->setText(KColumnName, KXMLFixtureGeneric);
    if (filtering && matchesSearch(KXMLFixtureGeneric, KXMLFixtureGeneric))
        parent->setExpanded(true);

    parent->sortChildren(0, Qt::AscendingOrder);

    /* Select generic dimmer by default */
    if (selectManufacturer == KXMLFixtureGeneric &&
            selectModel == KXMLFixtureGeneric)
    {
        parent->setExpanded(true);
        m_tree->setCurrentItem(child);
    }

    m_countText = tr("Fixtures found: %1").arg(m_fxiCount);
    updateStatusLine();
}

bool AddFixture::matchesSearch(const QString &manufacturer, const QString &model) const
{
    QString text = manufacturer + QLatin1Char(' ') + model;
    if (manufacturer == KXMLFixtureGeneric && model == KXMLFixtureGeneric)
        text += QLatin1Char(' ') + KXMLFixtureDimmer;     // it is the dimmer
    const QStringList words = m_searchEdit->text().simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    for (const QString &word : words)
        if (!text.contains(word, Qt::CaseInsensitive))
            return false;
    return true;
}

void AddFixture::fillModeCombo(const QString& text)
{
    /* DDP carries a WLED's LEDs: offered for a WLED model only. Another
       model picked while it is chosen goes back to Network (ArtNet/sACN). */
    if (m_connectionCombo != NULL)
    {
        const bool wled = m_fixtureDef != NULL
            && m_fixtureDef->manufacturer().compare(QLatin1String("WLED"), Qt::CaseInsensitive) == 0;
        const int ddpIndex = m_connectionCombo->findData(connectionKey(Fixture::Network, Fixture::DdpTransport));
        if (QStandardItemModel *model = qobject_cast<QStandardItemModel *>(m_connectionCombo->model()))
            if (QStandardItem *item = model->item(ddpIndex))
                item->setEnabled(wled);
        if (!wled && ddpIndex >= 0 && m_connectionCombo->currentIndex() == ddpIndex)
        {
            // Fills the modes again, for Art-Net.
            m_connectionCombo->setCurrentIndex(
                m_connectionCombo->findData(connectionKey(Fixture::Network, Fixture::ArtNetTransport)));
            return;
        }
    }

    m_modeCombo->clear();

    if (m_fixtureDef == NULL)
    {
        m_modeCombo->setEnabled(false);
        m_modeCombo->addItem(text);
        m_modeCombo->setCurrentIndex(0);
        m_mode = NULL;
    }
    else
    {
        m_modeCombo->setEnabled(true);

        QListIterator <QLCFixtureMode*> it(m_fixtureDef->modes());
        int index = 0;
        while (it.hasNext() == true)
            m_modeCombo->addItem(it.next()->name(), index++);

        /* A WLED on the network by Art-Net or sACN can be patched as its
           LEDs: a head per LED, as many as it drives. By DDP that is all it
           can be: DDP carries LEDs, so the definition's own modes go. */
        const bool wled = m_fixtureDef->manufacturer().compare(QLatin1String("WLED"), Qt::CaseInsensitive) == 0;
        const bool ddp = connection() == Fixture::Network && transport() == Fixture::DdpTransport;
        if (wled && ddp)
            m_modeCombo->clear();
        if (wled && connection() == Fixture::Network
            && (transport() == Fixture::ArtNetTransport || ddp))
        {
            m_modeCombo->addItem(WledFixture::pixelModeName(false), -1);
            m_modeCombo->setItemData(m_modeCombo->count() - 1,
                tr("One RGB head per LED (WLED's DMX mode Multi RGB): pixel effects, RGB Matrix "
                   "and pixel paths run on every LED, on this show's timing."), Qt::ToolTipRole);
            m_modeCombo->addItem(WledFixture::pixelModeName(true), -2);
            m_modeCombo->setItemData(m_modeCombo->count() - 1,
                tr("One RGBW head per LED (WLED's DMX mode Multi RGBW), for LEDs with a white "
                   "channel."), Qt::ToolTipRole);
        }

        /* Select the first mode by default */
        m_modeCombo->setCurrentIndex(0);
        slotModeActivated(0);
    }
}

void AddFixture::findAddress()
{
    /* Find the next free address space for x fixtures, each taking y
       channels, leaving z channels gap in-between. */
    quint32 address = findAddress((m_channelsValue + m_gapValue) * m_amountValue,
                                  m_doc->fixtures(),
                                  m_doc->inputOutputMap()->universesCount());

    /* Set the address only if the channel space was really found */
    if (address != QLCChannel::invalid())
    {
        m_universeCombo->setCurrentIndex(address >> 9);
        m_addressSpin->setValue((address & 0x01FF) + 1);
    }
}

quint32 AddFixture::findAddress(quint32 numChannels,
                                QList<Fixture*> const& fixtures,
                                quint32 maxUniverses)
{
    /* Try to find contiguous space from one universe at a time */
    for (quint32 universe = 0; universe < maxUniverses; universe++)
    {
        quint32 ch = findAddress(universe, numChannels, fixtures);
        if (ch != QLCChannel::invalid())
            return ch;
    }

    return QLCChannel::invalid();
}

quint32 AddFixture::findAddress(quint32 universe, quint32 numChannels,
                                QList<Fixture*> const& fixtures, quint32 currentFixture)
{
    quint32 freeSpace = 0;
    const quint32 maxChannels = 512;

    /* Construct a map of unallocated channels */
    int map[maxChannels];
    std::fill(map, map + maxChannels, 0);

    QListIterator <Fixture*> fxit(fixtures);
    while (fxit.hasNext() == true)
    {
        Fixture* fxi(fxit.next());
        Q_ASSERT(fxi != NULL);

        // An inventory fixture's 0/0 (or an address clash's wanted spot)
        // holds no channels: it must not push new fixtures off address 1.
        if (fxi->universe() != universe || !fxi->isPatched())
            continue;

        if (fxi->id() == currentFixture && currentFixture != Fixture::invalidId())
            continue;

        for (quint32 ch = 0; ch < fxi->channels(); ch++)
        {
            quint32 addr = (fxi->universeAddress() & 0x01FF) + ch;
            if (addr > 511)
                continue;

            map[addr] = 1;
        }
    }

    /* Try to find the next contiguous free address space */
    for (quint32 addr = 0; addr < maxChannels; addr++)
    {
        if (map[addr] == 0)
            freeSpace++;
        else
            freeSpace = 0;

        if (freeSpace == numChannels)
            return (addr - freeSpace + 1) | (universe << 9);
    }

    return QLCChannel::invalid();
}

void AddFixture::updateMaximumAmount()
{
    /* Staged fixtures hold no address, so how many fit in the rest of the
       universe has nothing to do with how many can be added. That limit,
       read off the hidden address, held a 165-channel fixture to ONE ("why
       can't I add more than 1 fixture here?"). */
    if (m_inventoryMode || ownUniverse())
    {
        // A WLED by its API takes a universe each: the address doesn't limit it.
        m_amountSpin->setRange(1, 999);
        return;
    }
    /* As many as the universe can hold: when they do not fit after the
       address shown, the address moves to a gap that takes them
       (checkOverlapping()) -- it used to stop the count at what was left
       after the address. Editing one fixture, the address is its own. */
    const int step = m_channelsSpin->value() + m_gapSpin->value();
    if (m_fixtureID != Fixture::invalidId())
        m_amountSpin->setRange(1, qMax(1, (513 - m_addressSpin->value()) / step));
    else
        m_amountSpin->setRange(1, qMax(1, (512 + m_gapSpin->value()) / step));
}

bool AddFixture::checkAddressAvailability(int value, int channels)
{
    // Not on channels the venue applied keeps for itself (not ours).
    if (m_doc->isOnNotOurs(quint32(value) >> 9, quint32(value) & 0x01FF, quint32(qMax(0, channels))))
        return false;
    for (int i = 0; i < channels; i++)
    {
        quint32 fid = m_doc->fixtureForAddress(value + i);
        if (fid != Fixture::invalidId() && fid != m_fixtureID)
            return false;
    }
    return true;
}

/*****************************************************************************
 * Slots
 *****************************************************************************/

void AddFixture::slotModeActivated(int modeIndex)
{
    if (m_fixtureDef == NULL || m_fixtureDef->modes().isEmpty())
        return;

    if (pixelModePicked())
    {
        buildPixelPreview();
        updatePixelRows();
        updateMaximumAmount();
        if (!ipAddress().isEmpty() && ipAddress() != m_ledsAskedIp)
            readLedsFromDevice();
        return;
    }
    updatePixelRows();
    updateAddressFields();
    if (modeIndex < 0 || modeIndex >= m_fixtureDef->modes().size())
        return;

    m_mode = m_fixtureDef->modes().at(modeIndex);
    m_channelsSpin->setMaximum(1000);
    if (m_mode == NULL)
    {
        /* Generic dimmers don't have modes, so bail out */
        // slotSelectionChanged();
        return;
    }

    m_channelsSpin->setValue(m_mode->channels().size());
    m_channelsValue = quint32(m_mode->channels().size());

    /* Show all selected mode channels in the list */
    m_channelList->clear();
    for (int i = 0; i < m_mode->channels().size(); i++)
    {
        QLCChannel* channel = m_mode->channel(i);
        Q_ASSERT(channel != NULL);

        new QListWidgetItem(
            QString("%1: %2").arg(i + 1).arg(channel->name()),
            m_channelList);
    }
}

void AddFixture::preselectLike(const Fixture *like)
{
    if (like == NULL || like->fixtureDef() == NULL)
        return;                                   // generic: the default already
    fillTree(like->fixtureDef()->manufacturer(), like->fixtureDef()->model());
    if (like->fixtureMode() != NULL)
    {
        const int idx = m_modeCombo->findText(like->fixtureMode()->name());
        if (idx >= 0)
        {
            m_modeCombo->setCurrentIndex(idx);
            slotModeActivated(idx);
        }
    }
}

void AddFixture::preselectManufacturer(const QString &manufacturer)
{
    if (manufacturer.isEmpty())
        return;
    // Open its models and bring them into view; no model is picked for you.
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
    {
        QTreeWidgetItem *it = m_tree->topLevelItem(i);
        if (it->text(KColumnName) != manufacturer)
            continue;
        it->setExpanded(true);
        m_tree->scrollToItem(it, QAbstractItemView::PositionAtTop);
        break;
    }
}

void AddFixture::preselectUniverse(quint32 universe)
{
    if ((int)universe >= m_universeCombo->count())
        return;
    m_universeCombo->setCurrentIndex((int)universe);
    // Same path the combo's activated() signal drives, so the address is
    // re-found within the chosen universe.
    slotUniverseActivated((int)universe);
}

void AddFixture::slotUniverseActivated(int universe)
{
    m_universeValue = universe;

    /* Adjust the available address range */
    slotChannelsChanged(m_channelsValue);

    quint32 addr = findAddress(universe, m_channelsSpin->value(), m_doc->fixtures(), m_fixtureID);
    if (addr != QLCChannel::invalid())
        m_addressSpin->setValue((addr & 0x01FF) + 1);
    else
        m_addressSpin->setValue(1);
    // The first free address holds one: all of them may need the next gap.
    checkOverlapping(true);
    updateAddressFields();      // does this universe reach a network fixture's IP?
}

void AddFixture::slotAddressChanged(int value)
{
    m_addressValue = value - 1;

    /* Set the maximum number of fixtures */
    updateMaximumAmount();

    checkOverlapping();
}

void AddFixture::slotChannelsChanged(int value)
{
    m_channelsValue = value;

    /* Set the maximum possible address so that channels cannot overflow
       beyond DMX's range of 512 channels */
    m_addressSpin->setRange(1, 513 - value);

    /* Set the maximum number of fixtures */
    updateMaximumAmount();

    checkOverlapping(true);
}

void AddFixture::slotNameEdited(const QString &text)
{
    /* If the user clears the text in the name field,
       start substituting the name with the model again. */
    if (text.length() == 0)
        m_nameEdit->setModified(false);
    else
        m_nameEdit->setModified(true);
    m_nameValue = text;

    checkNameConflict();
}

void AddFixture::updateIpRange()
{
    if (m_ipRangeLabel == NULL)
        return;
    const int n = amount();
    const QString first = ipAddress();
    if (n <= 1 || first.isEmpty())
    {
        m_ipRangeLabel->hide();
        return;
    }
    const QString last = AppUtil::nthAddress(first, n - 1);
    m_ipRangeLabel->setText(last.isEmpty()
        ? tr("Not enough addresses after %1 for %2 fixtures").arg(first).arg(n)
        : tr("One each: %1 to %2").arg(first, last));
    m_ipRangeLabel->show();
}

void AddFixture::slotAmountSpinChanged(int value)
{
    m_amountValue = value;
    updateIpRange();
    updateAddressFields();

    checkOverlapping(true);
    checkNameConflict();
}

QSet<QString> AddFixture::existingFixtureNames() const
{
    QSet<QString> names;
    for (Fixture *fxi : m_doc->fixtures())
    {
        if (fxi != NULL && fxi->id() != m_fixtureID)
            names.insert(fxi->name());
    }
    return names;
}

void AddFixture::checkNameConflict()
{
    /* Fixture names are unique. Adding: a taken name is numbered on (the
       label says to what). Changing an existing fixture: a taken name is
       refused -- OK stays off until the name is free. */
    const QString typed = m_nameEdit->text();
    const bool conflict = m_nameEdit->isEnabled() && existingFixtureNames().contains(typed);
    const bool editing = m_fixtureID != Fixture::invalidId();
    if (conflict)
    {
        QString text;
        if (editing)
            text = tr("Another fixture is already called this.");
        else if (m_amountValue > 1)
            text = tr("That name exists — the new fixtures will be numbered past it.");
        else
            text = tr("That name exists — it will be added as “%1”.")
                       .arg(m_doc->uniqueFixtureName(typed));
        m_nameErrorLabel->setText(QString("<html><body><p><span style=\" color:#e08000;\">%1"
                                          "</span></p></body></html>").arg(text.toHtmlEscaped()));
    }
    m_nameErrorLabel->setVisible(conflict);
    if (QPushButton *ok = m_buttonBox->button(QDialogButtonBox::Ok))
        ok->setEnabled(!(editing && conflict));
}

void AddFixture::slotGapSpinChanged(int value)
{
    m_gapValue = value;

    /* Set the maximum number of fixtures */
    updateMaximumAmount();

    checkOverlapping(true);
}

void AddFixture::slotSearchFilterChanged(QString)
{
    /* What is picked stays picked only while the search lists it: OK, or
       Return in the search box, added a model that was no longer shown.
       Clearing the search brings it back. A fixture being edited stays
       what it is until another model is picked. */
    QTreeWidgetItem *current = m_tree->currentItem();
    if (current != NULL && current->parent() != NULL && current->flags().testFlag(Qt::ItemIsSelectable)
        && !current->data(KColumnName, Qt::UserRole).isValid())
    {
        m_pickedManuf = current->parent()->text(KColumnName);
        m_pickedModel = current->text(KColumnName);
        m_pickedMode = m_modeCombo->currentText();
    }
    const bool keep = !m_pickedModel.isEmpty() && matchesSearch(m_pickedManuf, m_pickedModel);
    const bool wasPicked = m_buttonBox->standardButtons().testFlag(QDialogButtonBox::Ok);

    m_tree->blockSignals(true);
    fillTree(keep ? m_pickedManuf : QString(), keep ? m_pickedModel : QString());
    if (!keep)
        m_tree->setCurrentItem(NULL);
    m_tree->blockSignals(false);

    const QTreeWidgetItem *now = m_tree->currentItem();
    const bool picked = now != NULL && now->parent() != NULL;
    if (m_fixtureID != Fixture::invalidId() || picked == wasPicked)
        return;
    const bool typing = m_searchEdit->hasFocus();
    slotSelectionChanged();
    if (picked)
    {
        const int mode = m_modeCombo->findText(m_pickedMode);
        if (mode > 0)
        {
            m_modeCombo->setCurrentIndex(mode);
            slotModeActivated(mode);
        }
    }
    if (typing)
        m_searchEdit->setFocus();       // picking goes on to the name; typing goes on here
}

bool AddFixture::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_searchEdit && event->type() == QEvent::KeyPress
        && !m_buttonBox->standardButtons().testFlag(QDialogButtonBox::Ok))
    {
        const int key = static_cast<QKeyEvent *>(event)->key();
        if (key == Qt::Key_Return || key == Qt::Key_Enter)
        {
            /* Nothing picked: Return picks the first match (a second one adds
               it) and never presses Cancel. Not an online one: picking that
               downloads it. */
            for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
            {
                QTreeWidgetItem *maker = m_tree->topLevelItem(i);
                for (int j = 0; j < maker->childCount(); ++j)
                {
                    QTreeWidgetItem *model = maker->child(j);
                    if (model->data(KColumnName, Qt::UserRole).isValid()
                        || !model->flags().testFlag(Qt::ItemIsSelectable)
                        || !matchesSearch(maker->text(KColumnName), model->text(KColumnName)))
                        continue;
                    m_tree->setCurrentItem(model);
                    m_tree->scrollToItem(model);
                    return true;
                }
            }
            return true;
        }
    }
    return QDialog::eventFilter(watched, event);
}

void AddFixture::slotSelectionChanged()
{
    /* If there is no valid selection (user has selected only a
       manufacturer or nothing at all) don't let him press OK. */
    QTreeWidgetItem* item = m_tree->currentItem();
    /* An online fixture: fetch it; it is selected as a local one when it
       has been checked and installed (slotOnlineInstalled). */
    if (item != NULL && item->data(KColumnName, Qt::UserRole).isValid())
    {
        const int i = item->data(KColumnName, Qt::UserRole).toInt();
        const QList<FixtureIndex::Entry> found =
            OnlineFixtureLibrary::instance()->index().search(m_searchEdit->text());
        if (i >= 0 && i < found.size())
        {
            const FixtureIndex::Entry e = found.at(i);
            m_onlineStatus = tr("Getting %1 %2 from the %3...")
                                 .arg(e.manufacturer, e.model, FixtureIndex::sourceLabel(e.source));
            m_onlineError = false;
            updateStatusLine();
            OnlineFixtureLibrary::instance()->download(e, m_doc->fixtureDefCache());
        }
        item = NULL;
    }
    if (item == NULL || item->parent() == NULL)
    {
        /* Reset the selected fixture pointer */
        m_fixtureDef = NULL;

        /* Since there is no m_fixtureDef, mode combo is cleared */
        fillModeCombo();

        /* Clear the name box unless it has been modified by user */
        if (m_nameEdit->isModified() == false)
        {
            m_nameEdit->setText(QString());
            slotNameEdited(QString());
            m_nameEdit->setModified(false);
        }
        m_nameEdit->setEnabled(false);

        m_channelsSpin->setValue(0);
        m_channelList->clear();
        m_addressSpin->setEnabled(false);
        m_universeCombo->setEnabled(false);

        m_multipleGroup->setEnabled(false);
        m_amountSpin->setEnabled(false);
        m_gapSpin->setEnabled(false);
        m_channelsSpin->setEnabled(false);

        m_nameErrorLabel->hide();

        m_buttonBox->setStandardButtons(QDialogButtonBox::Cancel);
        updateAddressFields();

        return;
    }

    /* Item & its parent should be valid here */
    QString manuf(item->parent()->text(KColumnName));
    QString model(item->text(KColumnName));
    if (manuf == KXMLFixtureGeneric && model == KXMLFixtureGeneric)
    {
        /* Generic dimmer selected. User enters number of channels. */
        if (m_fixtureID != Fixture::invalidId())
        {
            Fixture *fxi = m_doc->fixture(m_fixtureID);
            if (fxi != NULL)
            {
                m_fixtureDef = fxi->fixtureDef();
                m_mode = fxi->fixtureMode();

                if (m_fixtureDef->manufacturer() != manuf || m_fixtureDef->model() != model)
                {
                    m_fixtureDef = NULL;
                }
            }
            else
            {
                m_fixtureDef = NULL;
            }
        }
        else
        {
            m_fixtureDef = NULL;
        }
        fillModeCombo();
        m_modeCombo->setEnabled(false);
        m_channelsSpin->setValue(1);
        m_channelsSpin->setEnabled(true);
        m_channelList->clear();

        /* Set the model name as the fixture's friendly name ONLY
           if the user hasn't modified the friendly name field. */
        if (m_nameEdit->isModified() == false)
        {
            const QSet<QString> used = existingFixtureNames();
            m_nameEdit->setText(Doc::nextUniqueModelName(tr("Dimmers"),
                [&used](const QString &c) { return used.contains(c); }));
            slotNameEdited(m_nameEdit->text());
            m_nameEdit->setModified(false);
        }
        m_nameEdit->setEnabled(true);
    }
    else
    {
        /* Specific fixture definition selected. */
        m_fixtureDef = m_doc->fixtureDefCache()->fixtureDef(manuf, model);
        Q_ASSERT(m_fixtureDef != NULL);

        /* Put fixture def's modes to the mode combo */
        fillModeCombo();

        /* Fixture def contains number of channels, so disable the
           spin box to prevent user from modifying it. */
        m_channelsSpin->setEnabled(false);

        /* Set the model name as the fixture's friendly name ONLY
           if the user hasn't modified the friendly name field. */
        if (m_nameEdit->isModified() == false)
        {
            const QSet<QString> used = existingFixtureNames();
            m_nameEdit->setText(Doc::nextUniqueModelName(m_fixtureDef->model(),
                [&used](const QString &c) { return used.contains(c); }));
            slotNameEdited(m_nameEdit->text());
            m_nameEdit->setModified(false);
        }
        m_nameEdit->setEnabled(true);
    }

    /* Set the maximum number of fixtures */
    updateMaximumAmount();

    /* Guide the user to edit the friendly name field */
    m_nameEdit->setSelection(0, m_nameEdit->text().length());
    m_nameEdit->setFocus();

    m_addressSpin->setEnabled(true);
    m_universeCombo->setEnabled(true);

    m_multipleGroup->setEnabled(true);
    m_amountSpin->setEnabled(true);
    m_gapSpin->setEnabled(true);

    /* Recalculate the first available address for the newly selected fixture */
    quint32 addr = findAddress(m_universeValue, m_channelsSpin->value(), m_doc->fixtures(), m_fixtureID);
    if (addr != QLCChannel::invalid())
        m_addressSpin->setValue((addr & 0x01FF) + 1);
    else
        m_addressSpin->setValue(1);

    /* OK is again possible */
    m_buttonBox->setStandardButtons(QDialogButtonBox::Ok |
                                    QDialogButtonBox::Cancel);

    checkNameConflict();
    updateAddressFields();
}

void AddFixture::slotTreeDoubleClicked(QTreeWidgetItem* item)
{
    /* Select and accept (click OK for the user) */
    slotSelectionChanged();
    // An online fixture is still downloading: nothing to add yet.
    if (item != NULL && item->parent() != NULL
        && !item->data(KColumnName, Qt::UserRole).isValid())
        accept();
}

void AddFixture::slotDiptoolButtonClicked()
{
    AddressTool at(this, m_addressSpin->value());
    at.exec();
    m_addressSpin->setValue(at.getAddress());
}

bool AddFixture::blockFits(int address)
{
    const int step = m_channelsValue + m_gapValue;
    // The last one ends inside the universe.
    if (address < 0 || address + (m_amountValue - 1) * step + m_channelsValue > 512)
        return false;
    for (int i = 0; i < m_amountValue; ++i)
    {
        const int absAddress = (address + i * step) | (m_universeValue << 9);
        if (checkAddressAvailability(absAddress, m_channelsValue) == false)
            return false;
    }
    return true;
}

int AddFixture::nextFittingAddress(int from)
{
    // The next gap up from where it is; none there, the first from the start.
    for (int a = qMax(0, from); a < 512; ++a)
        if (blockFits(a))
            return a;
    for (int a = 0; a < qMin(from, 512); ++a)
        if (blockFits(a))
            return a;
    return -1;
}

void AddFixture::checkOverlapping(bool mayMove)
{
    if (m_inventoryMode || ownUniverse() || routesElsewhere())
    {
        // Staged fixtures hold no address, so there is nothing to overlap;
        // a WLED by its API is placed on a universe of its own, and so is a
        // network fixture this universe doesn't reach.
        m_addrErrorLabel->hide();
        m_invalidAddressFlag = false;
        return;
    }

    if (blockFits(m_addressValue))
    {
        m_addrErrorLabel->hide();
        m_invalidAddressFlag = false;
        return;
    }

    const int step = m_channelsValue + m_gapValue;
    const int needed = (m_amountValue - 1) * step + m_channelsValue;
    /* Adding, and the count, the mode or the gap grew past the gap it is
       in: on to the next gap on this universe that takes all of them,
       said beside the address. Not for an address typed by hand (it would
       jump about under the typing), nor for a fixture being edited (its
       address is its own). */
    if (mayMove && m_fixtureID == Fixture::invalidId())
    {
        const int to = nextFittingAddress(m_addressValue);
        if (to >= 0)
        {
            const int was = m_addressValue + 1;
            {
                const QSignalBlocker block(m_addressSpin);
                m_addressSpin->setValue(to + 1);
            }
            m_addressValue = to;
            m_addrErrorLabel->setText(tr("Moved to address %1: no room at %2 for %3 channels.")
                                          .arg(to + 1).arg(was).arg(needed));
            m_addrErrorLabel->show();
            m_invalidAddressFlag = false;
            return;
        }
        m_addrErrorLabel->setText(QStringLiteral("<span style=\"color:#ff0000;\">%1</span>")
                                      .arg(tr("No free gap of %1 channels on this universe.").arg(needed)));
    }
    else
        m_addrErrorLabel->setText(QStringLiteral("<span style=\"color:#ff0000;\">%1</span>")
                                      .arg(tr("ERROR: Address already used!")));

    // Show overlapping error
    m_addrErrorLabel->show();
    m_invalidAddressFlag = true;
}

/*****************************************************************************
 * Search online
 *****************************************************************************/

void AddFixture::fillOnline()
{
    if (m_onlineCheck == NULL || !m_onlineCheck->isChecked())
        return;
    const QString text = m_searchEdit->text().trimmed();
    if (text.isEmpty())
        return;
    OnlineFixtureLibrary *online = OnlineFixtureLibrary::instance();
    const QList<FixtureIndex::Entry> found = online->index().search(text);

    QTreeWidgetItem *parent = new QTreeWidgetItem(m_tree);
    parent->setText(KColumnName, tr("Online"));
    /* The nightly list stopped coming: say how old it is, so nobody takes
       an old list for everything there is. */
    if (!online->index().isEmpty() && online->index().isStale(QDateTime::currentDateTimeUtc()))
    {
        const QDateTime at = online->index().generatedAt();
        parent->setText(KColumnSource, at.isValid()
            ? tr("List from %1, out of date").arg(QLocale().toString(at.toLocalTime().date(), QLocale::ShortFormat))
            : tr("List date unknown"));
        parent->setForeground(KColumnSource, StateColours::text(StateColours::Warn));
    }
    parent->setFlags(parent->flags() & ~Qt::ItemIsSelectable);
    QFont bold = parent->font(KColumnName);
    bold.setBold(true);
    parent->setFont(KColumnName, bold);
    int shown = 0;
    for (int i = 0; i < found.size(); i++)
    {
        const FixtureIndex::Entry &e = found.at(i);
        if (m_doc->fixtureDefCache()->fixtureDef(e.manufacturer, e.model) != NULL)
            continue;       // already here: listed above
        QTreeWidgetItem *child = new QTreeWidgetItem(parent);
        child->setText(KColumnName, e.manufacturer + QLatin1Char(' ') + e.model);
        child->setText(KColumnSource, FixtureIndex::sourceLabel(e.source));
        child->setData(KColumnName, Qt::UserRole, i);
        QStringList modes;
        for (const FixtureIndex::Mode &m : e.modes)
            modes << tr("%1 (%n ch)", "", m.channels).arg(m.name);
        child->setToolTip(KColumnName, tr("%1 from the %2\nModes: %3")
                                           .arg(e.type, FixtureIndex::sourceLabel(e.source),
                                                modes.join(QStringLiteral(", "))));
        shown++;
    }
    if (shown == 0)
    {
        QTreeWidgetItem *none = new QTreeWidgetItem(parent);
        none->setFlags(Qt::NoItemFlags);
        none->setText(KColumnName, online->index().isEmpty()
                                       ? (online->isLoading() ? tr("Loading the online fixture list...")
                                                              : tr("The online fixture list isn't available"))
                                       : tr("No other matches online"));
    }
    parent->setExpanded(true);
}

void AddFixture::updateStatusLine()
{
    if (m_onlineStatus.isEmpty())
    {
        m_fixturesCount->setStyleSheet(QString());
        m_fixturesCount->setText(m_countText);
        return;
    }
    m_fixturesCount->setStyleSheet(m_onlineError ? StateColours::textStyle(StateColours::Warn) : QString());
    m_fixturesCount->setText(m_onlineStatus);
}

void AddFixture::slotOnlineToggled(bool on)
{
    OnlineFixtureLibrary::setEnabled(on);
    if (on)
        OnlineFixtureLibrary::instance()->load();
    m_onlineStatus.clear();
    updateStatusLine();
    slotSearchFilterChanged(m_searchEdit->text());
}

void AddFixture::slotOnlineIndexReady()
{
    if (m_onlineCheck->isChecked() && !m_searchEdit->text().trimmed().isEmpty())
        slotSearchFilterChanged(m_searchEdit->text());
}

void AddFixture::slotOnlineIndexFailed(const QString &reason)
{
    if (!m_onlineCheck->isChecked())
        return;
    m_onlineStatus = reason;
    m_onlineError = true;
    updateStatusLine();
    slotSearchFilterChanged(m_searchEdit->text());
}

void AddFixture::slotOnlineInstalled(QLCFixtureDef *def)
{
    if (def == NULL)
        return;
    m_onlineStatus = tr("%1 %2 is now in your Fixtures folder.").arg(def->manufacturer(), def->model());
    m_onlineError = false;
    updateStatusLine();
    m_tree->blockSignals(true);
    fillTree(def->manufacturer(), def->model());
    m_tree->blockSignals(false);
    slotSelectionChanged();
}

void AddFixture::slotOnlineFailed(const QString &reason)
{
    m_onlineStatus = reason;
    m_onlineError = true;
    updateStatusLine();
}
