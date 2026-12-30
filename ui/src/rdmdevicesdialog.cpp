/*
  Q Light Controller Plus
  rdmdevicesdialog.cpp

  Licensed under the Apache License Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt

  Unless required by applicable law or agreed to in writing software
  distributed under the License is distributed on an "AS IS" BASIS
  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND either express or implied.
  See the License for the specific language governing permissions and
  limitations under the License.
*/

#include <QDialogButtonBox>
#include <QTreeWidget>
#include <QHeaderView>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QSplitter>
#include <QLineEdit>
#include <QComboBox>
#include <QSpinBox>
#include <QLabel>
#include <QTimer>
#include <QPointer>
#include <algorithm>

#include "apputil.h"
#include "rdmdevicesdialog.h"
#include "qlcioplugin.h"
#include "fixture.h"
#include "doc.h"
#include "treefold.h"

enum
{
    ColIdentify = 0,
    ColDevice,
    ColLabel,
    ColAddress,
    ColFootprint,
    ColMode,
    ColFirmware,
    ColUid,
    ColShow,
    ColStatus,
    ColCount
};

#define ROLE_UID (Qt::UserRole + 1)
#define ROLE_PORT (Qt::UserRole + 2)

RdmDevicesDialog::RdmDevicesDialog(Doc *doc, QWidget *parent)
    : QDialog(parent)
    , m_doc(doc)
{
    setObjectName(QStringLiteral("rdmDevicesDialog"));
    setWindowTitle(tr("RDM Devices"));
    resize(1000, 560);

    QVBoxLayout *lay = new QVBoxLayout(this);

    m_note = new QLabel(this);
    m_note->setObjectName(QStringLiteral("rdmNote"));
    m_note->setWordWrap(true);
    lay->addWidget(m_note);

    QSplitter *split = new QSplitter(Qt::Horizontal, this);
    lay->addWidget(split, 1);

    /* Left: node ▸ port, as Connections shows them */
    m_portTree = new QTreeWidget(split);
    m_portTree->setObjectName(QStringLiteral("rdmPortTree"));
    m_portTree->setHeaderLabels({ tr("Where"), tr("Devices") });
    m_portTree->setRootIsDecorated(true);
    TreeFoldButtons::above(m_portTree);
    m_portTree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    connect(m_portTree, &QTreeWidget::itemSelectionChanged, this, &RdmDevicesDialog::slotPortChanged);

    /* Right: the device table, the selected device's settings under it */
    QWidget *right = new QWidget(split);
    QVBoxLayout *rlay = new QVBoxLayout(right);
    rlay->setContentsMargins(0, 0, 0, 0);

    QHBoxLayout *top = new QHBoxLayout();
    m_find = new QPushButton(tr("Find Devices"), right);
    m_find->setObjectName(QStringLiteral("rdmFind"));
    m_find->setToolTip(tr("Ask the devices on this port to answer. Each one found is read: "
                          "what it is, its address, its mode and its label."));
    connect(m_find, &QPushButton::clicked, this, &RdmDevicesDialog::findDevices);
    top->addWidget(m_find);
    m_status = new QLabel(right);
    m_status->setObjectName(QStringLiteral("rdmStatus"));
    top->addWidget(m_status, 1);
    m_allOff = new QPushButton(tr("Identify Off for All"), right);
    m_allOff->setObjectName(QStringLiteral("rdmAllOff"));
    connect(m_allOff, &QPushButton::clicked, this, &RdmDevicesDialog::slotIdentifyAllOff);
    top->addWidget(m_allOff);
    rlay->addLayout(top);

    m_table = new QTreeWidget(right);
    m_table->setObjectName(QStringLiteral("rdmTable"));
    m_table->setRootIsDecorated(false);
    m_table->setAllColumnsShowFocus(true);
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_table->setSortingEnabled(false);
    QStringList cols;
    cols << tr("Identify") << tr("Device") << tr("Label") << tr("Address") << tr("Slots")
         << tr("Mode") << tr("Firmware") << tr("UID") << tr("In the Show") << tr("Status");
    m_table->setHeaderLabels(cols);
    m_table->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_table->header()->setStretchLastSection(true);
    connect(m_table, &QTreeWidget::itemSelectionChanged,
            this, &RdmDevicesDialog::slotDeviceSelectionChanged);
    connect(m_table, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem *item, int column) {
        if (m_updating || column != ColIdentify || currentSession() == nullptr || editable() == false)
            return;
        currentSession()->setIdentify(item->data(0, ROLE_UID).toString(),
                                      item->checkState(ColIdentify) == Qt::Checked);
    });
    rlay->addWidget(m_table, 1);

    QGroupBox *box = new QGroupBox(right);
    box->setObjectName(QStringLiteral("rdmDetail"));
    QVBoxLayout *blay = new QVBoxLayout(box);
    m_detailTitle = new QLabel(box);
    m_detailTitle->setObjectName(QStringLiteral("rdmDetailTitle"));
    blay->addWidget(m_detailTitle);
    QFormLayout *form = new QFormLayout();
    m_label = new QLineEdit(box);
    m_label->setObjectName(QStringLiteral("rdmLabel"));
    m_label->setMaxLength(32);
    m_label->setToolTip(tr("The name the device keeps for itself (up to 32 characters)"));
    form->addRow(tr("Label"), m_label);
    m_address = new QSpinBox(box);
    m_address->setObjectName(QStringLiteral("rdmAddress"));
    m_address->setRange(1, 512);
    form->addRow(tr("Address"), m_address);
    m_mode = new QComboBox(box);
    m_mode->setObjectName(QStringLiteral("rdmMode"));
    m_mode->setToolTip(tr("The device's personality: changing it changes how many slots it uses"));
    form->addRow(tr("Mode"), m_mode);
    blay->addLayout(form);

    QHBoxLayout *acts = new QHBoxLayout();
    m_identify = new QPushButton(tr("Identify"), box);
    m_identify->setObjectName(QStringLiteral("rdmIdentify"));
    m_identify->setCheckable(true);
    m_identify->setToolTip(tr("Make the device show itself (flash, move or light up) so you can "
                              "tell which one it is"));
    connect(m_identify, &QPushButton::toggled, this, &RdmDevicesDialog::slotIdentifyToggled);
    acts->addWidget(m_identify);
    m_refresh = new QPushButton(tr("Read Again"), box);
    m_refresh->setObjectName(QStringLiteral("rdmRefresh"));
    connect(m_refresh, &QPushButton::clicked, this, [this]() {
        if (currentSession() != nullptr)
            for (const QString &uid : selectedUids())
                currentSession()->refresh(uid);
    });
    acts->addWidget(m_refresh);
    acts->addStretch(1);
    m_apply = new QPushButton(tr("Send to Device"), box);
    m_apply->setObjectName(QStringLiteral("rdmApply"));
    m_apply->setToolTip(tr("Send the label, address and mode above. What the device then "
                           "reports is what the table shows."));
    connect(m_apply, &QPushButton::clicked, this, &RdmDevicesDialog::slotApply);
    acts->addWidget(m_apply);
    blay->addLayout(acts);

    QHBoxLayout *layoutRow = new QHBoxLayout();
    layoutRow->addWidget(new QLabel(tr("Address the selected devices one after another from"), box));
    m_layoutStart = new QSpinBox(box);
    m_layoutStart->setObjectName(QStringLiteral("rdmLayoutStart"));
    m_layoutStart->setRange(1, 512);
    layoutRow->addWidget(m_layoutStart);
    m_layout = new QPushButton(tr("Address Them"), box);
    m_layout->setObjectName(QStringLiteral("rdmLayout"));
    connect(m_layout, &QPushButton::clicked, this, &RdmDevicesDialog::slotLayOut);
    layoutRow->addWidget(m_layout);
    layoutRow->addStretch(1);
    blay->addLayout(layoutRow);

    /* The show's patch (docs/design/RDM_DISCOVERY.md §5) */
    QHBoxLayout *showRow = new QHBoxLayout();
    m_remember = new QPushButton(tr("This Is the Fixture at This Address"), box);
    m_remember->setObjectName(QStringLiteral("rdmRemember"));
    m_remember->setToolTip(tr("The show remembers this unit for the fixture patched at its "
                              "address, so a unit that is later moved is still recognised."));
    connect(m_remember, &QPushButton::clicked, this, &RdmDevicesDialog::slotRemember);
    showRow->addWidget(m_remember);
    m_toPatch = new QPushButton(tr("Set Device to the Show's Address"), box);
    m_toPatch->setObjectName(QStringLiteral("rdmToPatch"));
    m_toPatch->setToolTip(tr("This unit is patched in the show at another address: send that "
                             "address to the unit."));
    connect(m_toPatch, &QPushButton::clicked, this, &RdmDevicesDialog::slotToPatch);
    showRow->addWidget(m_toPatch);
    showRow->addStretch(1);
    blay->addLayout(showRow);
    rlay->addWidget(box);

    split->setStretchFactor(0, 1);
    split->setStretchFactor(1, 4);

    QDialogButtonBox *bb = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    lay->addWidget(bb);

    if (m_doc != nullptr)
        connect(m_doc, &Doc::modeChanged, this, [this]() { updateButtons(); });

    updateButtons();
    updateDetail();
}

RdmDevicesDialog::~RdmDevicesDialog()
{
    releaseSessions();
}

bool RdmDevicesDialog::editable() const
{
    return m_doc == nullptr || m_doc->mode() != Doc::Operate;
}

int RdmDevicesDialog::addNodePort(QLCIOPlugin *plugin, quint32 line, const QString &nodeAddress,
                                  const QString &nodeName, int portNumber, quint32 portAddress,
                                  qint64 patchedUniverse)
{
    Port p;
    p.universe = patchedUniverse;
    p.ref.plugin = plugin;
    p.ref.line = line;
    p.ref.target = nodeAddress;
    p.ref.port = portAddress;
    p.label = tr("port %1").arg(portNumber);

    /* One row per node, its ports under it */
    const QString nodeText = nodeName.isEmpty() || nodeName == nodeAddress
            ? nodeAddress : tr("%1 (%2)").arg(nodeName, nodeAddress);
    QTreeWidgetItem *nodeItem = nullptr;
    for (int i = 0; i < m_portTree->topLevelItemCount(); i++)
        if (m_portTree->topLevelItem(i)->text(0) == nodeText)
            nodeItem = m_portTree->topLevelItem(i);
    if (nodeItem == nullptr)
    {
        nodeItem = new QTreeWidgetItem(m_portTree, { nodeText });
        nodeItem->setFlags(nodeItem->flags() & ~Qt::ItemIsSelectable);
        nodeItem->setExpanded(true);
    }
    p.item = new QTreeWidgetItem(nodeItem, { p.label });
    p.item->setData(0, ROLE_PORT, int(m_ports.count()));
    p.item->setToolTip(0, patchedUniverse >= 0
                       ? tr("Art-Net universe %1:%2:%3, the show's U%4")
                             .arg(portAddress >> 8).arg((portAddress >> 4) & 0x0F).arg(portAddress & 0x0F)
                             .arg(patchedUniverse + 1)
                       : tr("Art-Net universe %1:%2:%3, not patched in the show")
                             .arg(portAddress >> 8).arg((portAddress >> 4) & 0x0F).arg(portAddress & 0x0F));
    m_ports.append(p);
    if (m_current < 0)
        selectPort(0);
    return m_ports.count() - 1;
}

int RdmDevicesDialog::addUniversePort(QLCIOPlugin *plugin, quint32 line, quint32 universe,
                                      const QString &name)
{
    Port p;
    p.ref.plugin = plugin;
    p.ref.line = line;
    p.ref.byUniverse = true;
    p.ref.universe = universe;
    p.universe = universe;
    p.wired = plugin != nullptr && plugin->isNetworkDmxOutput() == false;
    p.label = name;
    p.item = new QTreeWidgetItem(m_portTree, { name });
    p.item->setData(0, ROLE_PORT, int(m_ports.count()));
    m_ports.append(p);
    if (m_current < 0)
        selectPort(0);
    return m_ports.count() - 1;
}

void RdmDevicesDialog::selectPort(int index)
{
    if (index < 0 || index >= m_ports.count())
        return;
    m_portTree->setCurrentItem(m_ports.at(index).item);
    m_ports.at(index).item->setSelected(true);
    if (m_current != index)
    {
        m_current = index;
        rebuildTable();
    }
}

RdmSession *RdmDevicesDialog::session(int index)
{
    if (index < 0 || index >= m_ports.count())
        return nullptr;
    Port &p = m_ports[index];
    if (p.session == nullptr)
    {
        p.session = new RdmSession(p.ref, this);
        connect(p.session, &RdmSession::deviceAdded, this, &RdmDevicesDialog::slotSessionChanged);
        connect(p.session, &RdmSession::deviceChanged, this, &RdmDevicesDialog::slotSessionChanged);
        connect(p.session, &RdmSession::busyChanged, this, &RdmDevicesDialog::slotSessionChanged);
        connect(p.session, &RdmSession::discoveryFinished, this, &RdmDevicesDialog::slotSessionChanged);
        connect(p.session, &RdmSession::problem, this, &RdmDevicesDialog::slotProblem);
    }
    return p.session;
}

RdmSession *RdmDevicesDialog::currentSession() const
{
    if (m_current < 0 || m_current >= m_ports.count())
        return nullptr;
    return m_ports.at(m_current).session;
}

void RdmDevicesDialog::findDevices()
{
    if (editable() == false || m_current < 0)
        return;
    RdmSession *s = session(m_current);
    m_status->setText(tr("Finding devices…"));
    s->discover();
    rebuildTable();
}

void RdmDevicesDialog::slotPortChanged()
{
    QList<QTreeWidgetItem *> sel = m_portTree->selectedItems();
    if (sel.isEmpty())
        return;
    const QVariant v = sel.first()->data(0, ROLE_PORT);
    if (v.isValid() == false)
        return;
    if (v.toInt() != m_current)
    {
        m_current = v.toInt();
        m_status->clear();
        rebuildTable();
    }
}

QString RdmDevicesDialog::stateText(const RdmDevice &dev) const
{
    switch (dev.state)
    {
        case RdmDevice::Waiting:
        case RdmDevice::Reading: return tr("reading…");
        case RdmDevice::NoReply: return tr("not answering");
        case RdmDevice::Gone: return tr("not found this time");
        case RdmDevice::Ready: break;
    }
    return QString();
}

void RdmDevicesDialog::rebuildTable()
{
    m_updating = true;
    const QStringList keep = selectedUids();
    m_table->clear();

    RdmSession *s = currentSession();
    const QList<RdmDevice> devs = s != nullptr ? s->devices() : QList<RdmDevice>();
    const QHash<QString, QStringList> clash = RdmSession::overlaps(devs);
    QHash<QString, QString> nameOf;
    for (const RdmDevice &d : devs)
        nameOf.insert(d.uid, d.label.isEmpty() ? (d.model.isEmpty() ? d.uid : d.model) : d.label);

    for (const RdmDevice &d : devs)
    {
        QTreeWidgetItem *it = new QTreeWidgetItem(m_table);
        it->setData(0, ROLE_UID, d.uid);
        it->setFlags(it->flags() | Qt::ItemIsUserCheckable);
        it->setCheckState(ColIdentify, d.identify ? Qt::Checked : Qt::Unchecked);
        QString what = d.manufacturer;
        if (d.model.isEmpty() == false)
            what = what.isEmpty() ? d.model : tr("%1 · %2").arg(what, d.model);
        it->setText(ColDevice, what);
        it->setText(ColLabel, d.label);
        if (d.address == 0xFFFF || (d.footprint == 0 && d.state == RdmDevice::Ready))
            it->setText(ColAddress, tr("none"));
        else if (d.address > 0)
            it->setText(ColAddress, d.lastSlot() > d.address
                        ? tr("%1-%2").arg(d.address).arg(d.lastSlot()) : QString::number(d.address));
        it->setText(ColFootprint, d.footprint > 0 ? QString::number(d.footprint) : QString());
        if (d.personality > 0)
            it->setText(ColMode, d.personalityCount > 1
                        ? tr("%1 (%2 of %3)").arg(d.personalityName(d.personality))
                              .arg(d.personality).arg(d.personalityCount)
                        : d.personalityName(d.personality));
        it->setText(ColFirmware, d.firmware);
        it->setText(ColUid, QString("%1:%2").arg(d.uid.left(4), d.uid.mid(4)));
        const Match m = matchOf(d, m_ports.at(m_current).universe);
        it->setText(ColShow, m.text);
        if (m.kind == Match::Moved)
            it->setBackground(ColShow, QColor(245, 166, 35, 70));
        else if (m.kind == Match::Matched)
            it->setBackground(ColShow, QColor(46, 125, 50, 50));

        QStringList status;
        const QString st = stateText(d);
        if (st.isEmpty() == false)
            status << st;
        if (clash.contains(d.uid))
        {
            QStringList with;
            for (const QString &o : clash.value(d.uid))
                with << nameOf.value(o);
            status << tr("overlaps %1").arg(with.join(", "));
            it->setBackground(ColAddress, QColor(220, 60, 60, 70));
            it->setBackground(ColStatus, QColor(220, 60, 60, 70));
        }
        if (d.problem.isEmpty() == false)
            status << d.problem;
        it->setText(ColStatus, status.join(" · "));
        if (d.state == RdmDevice::Gone || d.state == RdmDevice::NoReply)
            for (int c = 0; c < ColCount; c++)
                it->setForeground(c, AppUtil::quietTextColor(palette()));
        if (keep.contains(d.uid))
            it->setSelected(true);
    }

    if (m_current >= 0 && m_current < m_ports.count())
        m_ports[m_current].item->setText(1, s != nullptr && devs.isEmpty() == false
                                             ? QString::number(devs.count()) : QString());

    if (s != nullptr && s->busy() == false)
    {
        if (devs.isEmpty())
            m_status->setText(m_status->text().startsWith(tr("Finding")) ? tr("No devices answered.")
                                                                        : m_status->text());
        else
            m_status->setText(clash.isEmpty()
                              ? tr("%n device(s).", nullptr, devs.count())
                              : tr("%n device(s), some overlapping.", nullptr, devs.count()));
    }
    m_updating = false;
    updateDetail();
    updateButtons();
}

void RdmDevicesDialog::slotSessionChanged()
{
    /* Many changes arrive in a burst (a table, then each device's
       values): one rebuild per turn of the event loop */
    static const char *pending = "rdmRebuildPending";
    if (property(pending).toBool())
        return;
    setProperty(pending, true);
    QPointer<RdmDevicesDialog> self(this);
    QTimer::singleShot(0, this, [self]() {
        if (self == nullptr)
            return;
        self->setProperty(pending, false);
        self->rebuildTable();
    });
}

QStringList RdmDevicesDialog::selectedUids() const
{
    QStringList out;
    for (QTreeWidgetItem *it : m_table->selectedItems())
        out << it->data(0, ROLE_UID).toString();
    return out;
}

void RdmDevicesDialog::slotDeviceSelectionChanged()
{
    if (m_updating)
        return;
    updateDetail();
    updateButtons();
}

void RdmDevicesDialog::updateDetail()
{
    const bool was = m_updating;
    m_updating = true;
    const QStringList uids = selectedUids();
    RdmSession *s = currentSession();
    if (uids.count() == 1 && s != nullptr && s->hasDevice(uids.first()))
    {
        const RdmDevice d = s->device(uids.first());
        m_detailTitle->setText(d.label.isEmpty() ? d.model : tr("%1 (%2)").arg(d.label, d.model));
        if (m_label->hasFocus() == false)
            m_label->setText(d.label);
        if (m_address->hasFocus() == false && d.address >= 1 && d.address <= 512)
            m_address->setValue(d.address);
        m_mode->clear();
        if (d.personalities.isEmpty() && d.personality > 0)
            m_mode->addItem(d.personalityName(d.personality), d.personality);
        for (const RdmPersonality &p : d.personalities)
            m_mode->addItem(tr("%1 (%n slot(s))", nullptr, p.footprint)
                            .arg(p.name.isEmpty() ? QString::number(p.index) : p.name), p.index);
        m_mode->setCurrentIndex(m_mode->findData(d.personality));
        m_identify->setChecked(d.identify);
    }
    else
    {
        m_detailTitle->setText(uids.count() > 1 ? tr("%n device(s) selected", nullptr, uids.count())
                                                : tr("Select a device to change it."));
        m_label->clear();
        m_mode->clear();
        m_identify->setChecked(false);
    }
    m_updating = was;
}

void RdmDevicesDialog::updateButtons()
{
    const bool edit = editable();
    RdmSession *s = currentSession();
    const QStringList uids = selectedUids();
    const bool one = uids.count() == 1 && s != nullptr && s->hasDevice(uids.first())
            && s->device(uids.first()).state == RdmDevice::Ready;
    const bool searching = s != nullptr && s->discovering();

    m_find->setEnabled(edit && m_current >= 0 && searching == false);
    m_label->setEnabled(edit && one);
    m_address->setEnabled(edit && one);
    m_mode->setEnabled(edit && one && m_mode->count() > 1);
    m_identify->setEnabled(edit && one);
    m_apply->setEnabled(edit && one);
    m_refresh->setEnabled(uids.isEmpty() == false && searching == false);
    m_layout->setEnabled(edit && uids.count() > 1 && searching == false);
    m_layoutStart->setEnabled(edit && uids.count() > 1);
    m_allOff->setEnabled(s != nullptr && s->identifying().isEmpty() == false);
    Match m;
    if (one)
        m = matchOf(s->device(uids.first()), m_ports.at(m_current).universe);
    m_remember->setEnabled(edit && one && m.kind == Match::ByAddress);
    m_toPatch->setEnabled(edit && one && m.kind == Match::Moved);

    QString note;
    if (edit == false)
        note = tr("The show is in Operate: devices can't be searched for or changed. "
                  "Go to Design to set them up.");
    else if (m_current >= 0 && m_ports.at(m_current).wired)
        note = tr("Finding devices on a wired line pauses its DMX for a few seconds.");
    else
        note = tr("The node finds the devices on its own DMX line. A node that can't do RDM "
                  "(many can only send) finds none.");
    m_note->setText(note);
}

void RdmDevicesDialog::slotApply()
{
    RdmSession *s = currentSession();
    const QStringList uids = selectedUids();
    if (s == nullptr || uids.count() != 1 || editable() == false)
        return;
    const RdmDevice d = s->device(uids.first());
    if (m_label->text() != d.label)
        s->setLabel(d.uid, m_label->text());
    const int mode = m_mode->currentData().toInt();
    if (mode > 0 && mode != d.personality)
        s->setPersonality(d.uid, mode);
    if (m_address->value() != d.address)
        s->setAddress(d.uid, m_address->value());
}

void RdmDevicesDialog::slotIdentifyToggled(bool on)
{
    if (m_updating || editable() == false)
        return;
    RdmSession *s = currentSession();
    const QStringList uids = selectedUids();
    if (s != nullptr && uids.count() == 1)
        s->setIdentify(uids.first(), on);
}

void RdmDevicesDialog::slotLayOut()
{
    RdmSession *s = currentSession();
    if (s == nullptr || editable() == false)
        return;
    /* In the table's order, which is the order found */
    QStringList uids;
    const QStringList sel = selectedUids();
    for (const RdmDevice &d : s->devices())
        if (sel.contains(d.uid))
            uids << d.uid;
    const QHash<QString, int> plan = s->planAddresses(uids, m_layoutStart->value());
    if (plan.count() < uids.count())
        m_status->setText(tr("%n device(s) didn't fit below 512 or have no known size, and were left as they are.",
                             nullptr, int(uids.count() - plan.count())));
    s->applyAddresses(plan);
}

void RdmDevicesDialog::slotIdentifyAllOff()
{
    for (Port &p : m_ports)
        if (p.session != nullptr)
            p.session->identifyAllOff();
}

void RdmDevicesDialog::slotProblem(const QString &message)
{
    m_status->setText(message);
}

void RdmDevicesDialog::done(int r)
{
    releaseSessions();
    QDialog::done(r);
}

void RdmDevicesDialog::releaseSessions()
{
    /* Nothing keeps flashing after the window closes: an identify still on
       is turned off, and the session lives on (without the window) until
       that has been sent */
    for (Port &p : m_ports)
    {
        RdmSession *s = p.session;
        if (s == nullptr)
            continue;
        p.session = nullptr;
        s->disconnect(this);
        if (s->identifying().isEmpty())
        {
            s->cancel();
            s->deleteLater();
            continue;
        }
        s->cancel();
        s->identifyAllOff();
        s->setParent(nullptr);
        connect(s, &RdmSession::busyChanged, s, [s](bool busy) {
            if (busy == false)
                s->deleteLater();
        });
        QTimer::singleShot(10000, s, &QObject::deleteLater);
    }
}

RdmDevicesDialog::Match RdmDevicesDialog::matchOf(const RdmDevice &dev, qint64 universe) const
{
    Match m;
    if (m_doc == nullptr)
        return m;

    /* The unit the show already knows, wherever it is patched */
    for (Fixture *f : m_doc->fixtures())
    {
        if (f == nullptr || f->rdmUid() != dev.uid)
            continue;
        m.fixtureId = f->id();
        const bool here = universe >= 0 && f->universe() == quint32(universe)
                && int(f->address()) + 1 == dev.address;
        m.kind = here ? Match::Matched : Match::Moved;
        m.text = here ? f->name()
                      : tr("%1, patched at U%2 %3").arg(f->name()).arg(f->universe() + 1)
                            .arg(f->address() + 1);
        return m;
    }

    /* Else a fixture patched at its address (not confirmed: another unit
       could be sitting there) */
    if (universe >= 0 && dev.address >= 1 && dev.address <= 512)
    {
        for (Fixture *f : m_doc->fixtures())
        {
            if (f == nullptr || f->universe() != quint32(universe)
                    || int(f->address()) + 1 != dev.address || f->rdmUid().isEmpty() == false)
                continue;
            m.kind = Match::ByAddress;
            m.fixtureId = f->id();
            m.text = tr("%1?").arg(f->name());
            return m;
        }
    }
    /* Found and not in the show: not an error (§5), just said */
    m.text = universe >= 0 ? tr("not patched") : QString();
    return m;
}

void RdmDevicesDialog::slotRemember()
{
    RdmSession *s = currentSession();
    const QStringList uids = selectedUids();
    if (s == nullptr || uids.count() != 1 || editable() == false || m_doc == nullptr)
        return;
    const Match m = matchOf(s->device(uids.first()), m_ports.at(m_current).universe);
    Fixture *f = m_doc->fixture(m.fixtureId);
    if (m.kind != Match::ByAddress || f == nullptr)
        return;
    f->setRdmUid(uids.first());
    m_doc->setModified();
    rebuildTable();
}

void RdmDevicesDialog::slotToPatch()
{
    RdmSession *s = currentSession();
    const QStringList uids = selectedUids();
    if (s == nullptr || uids.count() != 1 || editable() == false || m_doc == nullptr)
        return;
    const Match m = matchOf(s->device(uids.first()), m_ports.at(m_current).universe);
    Fixture *f = m_doc->fixture(m.fixtureId);
    if (m.kind != Match::Moved || f == nullptr)
        return;
    if (m_ports.at(m_current).universe >= 0 && f->universe() != quint32(m_ports.at(m_current).universe))
    {
        m_status->setText(tr("%1 is patched in another universe (U%2): move it there or "
                             "change its patch.").arg(f->name()).arg(f->universe() + 1));
        return;
    }
    s->setAddress(uids.first(), int(f->address()) + 1);
}
