/*
  Q Light Controller Plus - qlcconsole
  crewsettingspage.cpp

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
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPixmap>
#include <QPointer>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>

#include "crewsettingspage.h"
#include "showwebaccess.h"
#include "showoperate.h"
#include "showsettingsdialog.h"
#include "qrencoder.h"
#include "outputrulekeeper.h"
#include "doc.h"

namespace
{
const char *kRed = "color: #c62828; font-weight: bold;";
const char *kAmber = "color: #b26a00; font-weight: bold;";
/** The stage manager's row, which has no station's id */
constexpr int kStageManagerRole = Qt::UserRole + 1;
}

CrewSettingsPage::CrewSettingsPage(Doc *doc, QWidget *parent)
    : QWidget(parent)
    , m_doc(doc)
{
    setObjectName(QStringLiteral("crewSettingsPage"));
    if (CrewCalls *crew = m_doc->crewCalls())
        m_plan = crew->plan();
    m_opened = m_plan;

    QVBoxLayout *root = new QVBoxLayout(this);
    QLabel *intro = new QLabel(tr("Crew stations: the house curtain, the house lights, a follow spot, the fly rail. "
                                  "Give a cue a call for a station (Window ▸ Crew Calls) and the "
                                  "station's phone shows its standby as the cue comes up, a Standing by button "
                                  "you see on the Run tab, and the GO when it fires. A call never holds GO. "
                                  "Saved with the show."), this);
    intro->setObjectName(QStringLiteral("crewSettingsIntro"));
    intro->setWordWrap(true);
    root->addWidget(intro);

    m_readOnlyLine = new QLabel(tr("Running the show (Operate): stations change in Design. Their QRs still show "
                                   "here."), this);
    m_readOnlyLine->setObjectName(QStringLiteral("crewSettingsReadOnly"));
    m_readOnlyLine->setWordWrap(true);
    m_readOnlyLine->setStyleSheet(QStringLiteral("color: #a06000;"));
    m_readOnlyLine->hide();
    root->addWidget(m_readOnlyLine);

    QGroupBox *box = new QGroupBox(tr("Stations"), this);
    QVBoxLayout *bl = new QVBoxLayout(box);
    m_status = new QLabel(box);
    m_status->setObjectName(QStringLiteral("crewPhonesStatus"));
    m_status->setWordWrap(true);
    m_status->setTextFormat(Qt::RichText);
    m_status->setTextInteractionFlags(Qt::TextSelectableByMouse);
    bl->addWidget(m_status);
    QHBoxLayout *webRow = new QHBoxLayout();
    m_setPin = new QPushButton(tr("Set Crew PIN…"), box);
    m_setPin->setObjectName(QStringLiteral("crewSetPin"));
    m_setPin->setToolTip(tr("The crew PIN: a crew phone shows nothing until it is given. It is the crew's own "
                            "and never works GO or opens Design. It also lets a spotter's phone in, once it has "
                            "scanned that spotter's QR."));
    m_removePin = new QPushButton(tr("Remove Crew PIN"), box);
    m_removePin->setObjectName(QStringLiteral("crewRemovePin"));
    m_removePin->setToolTip(tr("Take the crew PIN away: every crew phone then shows nothing."));
    m_startWeb = new QPushButton(tr("Start Web Access"), box);
    m_startWeb->setObjectName(QStringLiteral("crewStartWeb"));
    m_startWeb->setToolTip(tr("Start web access, reachable from the show network, so the crew's phones can "
                              "open their page (the same switches as Settings ▸ Web Pages)."));
    m_print = new QPushButton(tr("Print Sheets…"), box);
    m_print->setObjectName(QStringLiteral("crewPrintQr"));
    m_print->setToolTip(tr("A page for each phone user, crew and spotters: their QR and PIN, what they do and the "
                           "cues to watch for. Or every QR code on one sheet."));
    m_print->hide();
    webRow->addWidget(m_setPin);
    webRow->addWidget(m_removePin);
    webRow->addWidget(m_startWeb);
    webRow->addWidget(m_print);
    webRow->addStretch(1);
    bl->addLayout(webRow);

    QHBoxLayout *addRow = new QHBoxLayout();
    m_name = new QLineEdit(box);
    m_name->setObjectName(QStringLiteral("crewStationName"));
    m_name->setPlaceholderText(tr("Name (House, Fly rail, Spot 1…)"));
    m_name->setAccessibleName(tr("New station's name"));
    addRow->addWidget(m_name, 1);
    m_add = new QPushButton(tr("Add"), box);
    m_add->setObjectName(QStringLiteral("crewStationAdd"));
    m_add->setToolTip(tr("Add a crew station with the name typed."));
    addRow->addWidget(m_add);
    bl->addLayout(addRow);
    QHBoxLayout *editRow = new QHBoxLayout();
    m_rename = new QPushButton(tr("Rename"), box);
    m_rename->setObjectName(QStringLiteral("crewStationRename"));
    m_rename->setToolTip(tr("Rename the station picked: its calls and its phone stay its own."));
    m_remove = new QPushButton(tr("Remove"), box);
    m_remove->setObjectName(QStringLiteral("crewStationRemove"));
    m_remove->setToolTip(tr("Take the station picked out of the show: its calls are no longer shown."));
    m_newQr = new QPushButton(tr("New QR"), box);
    m_newQr->setObjectName(QStringLiteral("crewStationNewQr"));
    m_newQr->setToolTip(tr("Give the station picked a new QR (a lost card): the old one stops working at "
                           "once, and a phone paired by it is let go."));
    editRow->addWidget(m_rename);
    editRow->addWidget(m_remove);
    editRow->addWidget(m_newQr);
    editRow->addStretch(1);
    bl->addLayout(editRow);

    QHBoxLayout *listRow = new QHBoxLayout();
    m_list = new QListWidget(box);
    m_list->setObjectName(QStringLiteral("crewStationList"));
    m_list->setAccessibleName(tr("The show's crew stations"));
    m_list->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
    listRow->addWidget(m_list, 1);
    QVBoxLayout *qrCol = new QVBoxLayout();
    m_qr = new QLabel(box);
    m_qr->setObjectName(QStringLiteral("crewQr"));
    m_qr->setAlignment(Qt::AlignCenter);
    m_qr->setAccessibleName(tr("The selected station's QR code"));
    m_qrCaption = new QLabel(box);
    m_qrCaption->setObjectName(QStringLiteral("crewQrCaption"));
    m_qrCaption->setWordWrap(true);
    m_qrCaption->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
    m_qrCaption->setTextInteractionFlags(Qt::TextSelectableByMouse);
    qrCol->addWidget(m_qr);
    qrCol->addWidget(m_qrCaption);
    qrCol->addStretch(1);
    listRow->addLayout(qrCol, 0);
    bl->addLayout(listRow, 1);
    root->addWidget(box, 1);

    m_message = new QLabel(this);
    m_message->setObjectName(QStringLiteral("crewSettingsMessage"));
    m_message->setWordWrap(true);
    m_message->setStyleSheet(QStringLiteral("color: #a06000;"));
    m_message->hide();
    root->addWidget(m_message);

    connect(m_add, &QPushButton::clicked, this, [this]() {
        if (addStation(m_name->text()))
            m_name->clear();
    });
    connect(m_name, &QLineEdit::returnPressed, m_add, &QPushButton::click);
    connect(m_name, &QLineEdit::textChanged, this, &CrewSettingsPage::updateButtons);
    connect(m_rename, &QPushButton::clicked, this, [this]() {
        if (QListWidgetItem *item = m_list->currentItem())
        {
            // Edit the name alone, not the phone's words after it.
            item->setText(m_plan.stations.value(m_plan.indexOf(item->data(Qt::UserRole).toUInt())).name);
            m_list->editItem(item);
        }
    });
    connect(m_remove, &QPushButton::clicked, this, [this]() {
        if (QListWidgetItem *item = m_list->currentItem())
            removeStation(item->data(Qt::UserRole).toUInt());
    });
    connect(m_newQr, &QPushButton::clicked, this, [this]() {
        if (QListWidgetItem *item = m_list->currentItem())
            reissue(item->data(Qt::UserRole).toUInt());
    });
    connect(m_setPin, &QPushButton::clicked, this, [this]() {
        const QString pin = ShowSettingsDialog::askNewPin(this);
        if (!pin.isEmpty())
            setCrewPin(pin);
    });
    connect(m_removePin, &QPushButton::clicked, this, [this]() { setCrewPin(QString()); });
    connect(m_print, &QPushButton::clicked, this, [this]() {
        if (m_printer)
        {
            const QString said = m_printer();
            if (!said.isEmpty())
                say(said);
        }
    });
    connect(m_startWeb, &QPushButton::clicked, this, [this]() {
        if (ShowWebAccess *web = m_doc->webAccess())
            web->turnOnForPhones();     // the show network only whenever it is there (Q437)
        refreshStatus();
    });
    connect(m_list, &QListWidget::currentItemChanged, this, [this]() { updateButtons(); showQr(); });
    connect(m_list, &QListWidget::itemChanged, this, [this](QListWidgetItem *item) {
        if (m_updating)
            return;
        const quint32 id = item->data(Qt::UserRole).toUInt();
        const QString text = item->text();
        QMetaObject::invokeMethod(this, [this, id, text]() {
            if (!renameStation(id, text))
                rebuildList();
        }, Qt::QueuedConnection);
    });
    if (ShowWebAccess *web = m_doc->webAccess())
    {
        connect(web, &ShowWebAccess::settingsChanged, this, [this]() { refreshStatus(); showQr(); });
        // The phones' network coming or going is a status.
        connect(web, &ShowWebAccess::statusChanged, this, [this]() { refreshStatus(); showQr(); });
    }
    if (CrewCalls *crew = m_doc->crewCalls())
        connect(crew, &CrewCalls::liveChanged, this, &CrewSettingsPage::rebuildList);
    rebuildList();
    refreshStatus();
}

bool CrewSettingsPage::hasPin() const
{
    return !m_plan.pinHash.isEmpty();
}

void CrewSettingsPage::setPrinter(const std::function<QString()> &print)
{
    m_printer = print;
    m_print->setVisible(static_cast<bool>(print));
}

void CrewSettingsPage::step(const QString &what, const std::function<void()> &undo)
{
    if (m_sink)
        m_sink(what, undo);
}

void CrewSettingsPage::editLive(const std::function<void(CrewCalls::Plan &)> &edit)
{
    if (CrewCalls *crew = m_doc->crewCalls())
    {
        CrewCalls::Plan live = crew->plan();
        edit(live);
        crew->setPlan(live);
    }
    edit(m_plan);
    edit(m_opened);
    rebuildList();
    refreshStatus();
}

bool CrewSettingsPage::setCrewPin(const QString &pin)
{
    if (m_readOnly || (!pin.isEmpty() && !ShowPin::isValid(pin)) || m_doc->crewCalls() == nullptr)
        return false;
    /* In the show at once: a phone asks for the new one there and then
       (every unlocked page locks again). */
    const QString hash = pin.isEmpty() ? QString() : ShowPin::hash(pin);
    const QString was = m_doc->crewCalls()->pinHash();
    editLive([hash](CrewCalls::Plan &p) { p.pinHash = hash; });
    QPointer<CrewSettingsPage> self(this);
    step(pin.isEmpty() ? tr("Remove Crew PIN") : tr("Set Crew PIN"), [self, was]() {
        if (self)
            self->editLive([was](CrewCalls::Plan &p) { p.pinHash = was; });
    });
    m_pinHere = pin;
    say(pin.isEmpty() ? tr("Crew PIN removed: crew phones show nothing until one is set.")
                      : tr("Crew PIN set: a crew phone asks for it once; phones already unlocked ask again."));
    return true;
}

void CrewSettingsPage::apply()
{
    CrewCalls *crew = m_doc->crewCalls();
    if (crew == nullptr || m_readOnly || !changed())
        return;
    if (m_plan == m_opened)
    {
        reload();
        return;
    }
    // A Rename or Remove (the rest is in the show already).
    crew->setPlan(m_plan);
    // Never All networks with crew phones on (Q437 review): said in the footer when it moves.
    if (ShowWebAccess *web = m_doc->webAccess())
        web->followPhones();
    reload();
}

void CrewSettingsPage::reload()
{
    if (CrewCalls *crew = m_doc->crewCalls())
        m_plan = crew->plan();
    m_opened = m_plan;
    rebuildList();
    refreshStatus();
}

void CrewSettingsPage::setReadOnly(bool readOnly)
{
    m_readOnly = readOnly;
    m_readOnlyLine->setVisible(readOnly);
    m_name->setEnabled(!readOnly);
    m_list->setEditTriggers(readOnly ? QAbstractItemView::NoEditTriggers
                                     : QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
    refreshStatus();
    updateButtons();
}

void CrewSettingsPage::say(const QString &text)
{
    m_message->setText(text);
    m_message->setVisible(!text.isEmpty());
}

bool CrewSettingsPage::addStation(const QString &name)
{
    CrewCalls *crew = m_doc->crewCalls();
    if (m_readOnly || crew == nullptr)
        return false;
    // Free here and in the show (a Rename or Remove not applied yet may differ).
    const CrewCalls::Plan show = crew->plan();
    QString why = m_plan.nameProblem(name);
    if (why.isEmpty())
        why = show.nameProblem(name);
    if (!why.isEmpty())
    {
        say(why);
        return false;
    }
    /* In the show at once, so its QR works as it is drawn: one station, the
       same id and secret here and in the show. */
    CrewCalls::Station st;
    st.id = qMax<quint32>(qMax(show.nextId, m_plan.nextId), 1);
    st.name = name.simplified();
    st.token = OutputRuleKeeper::newSpotterToken();
    const QString showId = !show.showId.isEmpty() ? show.showId
                           : !m_plan.showId.isEmpty() ? m_plan.showId
                                                      : OutputRuleKeeper::newSpotterToken().left(16);
    editLive([st, showId](CrewCalls::Plan &p) {
        p.stations << st;
        p.nextId = qMax(p.nextId, st.id + 1);
        if (p.showId.isEmpty())
            p.showId = showId;
    });
    /* Web access on if it is off, so the phone can open its page: the show network only whenever this
       computer is on it (Q437). After the station is in, so a phone-on show never stays on All networks. */
    const std::function<void()> webUndo = ShowSettingsDialog::startWebForPhones(m_doc);
    const quint32 id = st.id;
    QPointer<CrewSettingsPage> self(this);
    step(tr("Add %1").arg(st.name), [self, id, webUndo]() {
        if (self)
            self->editLive([id](CrewCalls::Plan &p) { p.remove(id); });
        if (webUndo)
            webUndo();
    });
    say(tr("%1 added: scan its QR with the station's phone. Cancel takes it back.").arg(st.name));
    for (int i = 0; i < m_list->count(); ++i)
        if (m_list->item(i)->data(Qt::UserRole).toUInt() == id)
            m_list->setCurrentRow(i);
    return true;
}

bool CrewSettingsPage::renameStation(quint32 id, const QString &name)
{
    if (m_readOnly)
        return false;
    const int i = m_plan.indexOf(id);
    if (i < 0)
        return false;
    if (m_plan.stations.at(i).name == name.simplified())
    {
        rebuildList();
        return true;
    }
    const QString why = m_plan.nameProblem(name, id);
    if (!why.isEmpty())
    {
        say(why);
        return false;
    }
    m_plan.rename(id, name);
    say(QString());
    rebuildList();
    refreshStatus();
    return true;
}

void CrewSettingsPage::removeStation(quint32 id)
{
    if (m_readOnly || !m_plan.remove(id))
        return;
    say(tr("Removed. Its calls stay on their cues but are shown nowhere; Cancel to keep the station."));
    rebuildList();
    refreshStatus();
}

bool CrewSettingsPage::reissue(quint32 id)
{
    CrewCalls *crew = m_doc->crewCalls();
    const int i = m_plan.indexOf(id);
    const int live = crew != nullptr ? crew->plan().indexOf(id) : -1;
    if (m_readOnly || i < 0 || live < 0)
        return false;
    // At once: the old card stops working and a phone paired by it is let go.
    const QString was = crew->plan().stations.at(live).token;
    const QString token = OutputRuleKeeper::newSpotterToken();
    auto setToken = [id](const QString &t) {
        return [id, t](CrewCalls::Plan &p) {
            const int at = p.indexOf(id);
            if (at >= 0)
                p.stations[at].token = t;
        };
    };
    editLive(setToken(token));
    QPointer<CrewSettingsPage> self(this);
    step(tr("New QR"), [self, setToken, was]() {
        if (self)
            self->editLive(setToken(was));
    });
    say(tr("%1 has a new QR: the old card no longer works.").arg(m_plan.stations.at(i).name));
    return true;
}

QString CrewSettingsPage::crewAddress() const
{
    const ShowWebAccess *web = m_doc->webAccess();
    const QString base = web != nullptr ? web->phoneBaseUrl() : QString();
    return base.isEmpty() ? QString() : base + QStringLiteral("/crew");
}

QString CrewSettingsPage::callsAddress() const
{
    const ShowWebAccess *web = m_doc->webAccess();
    const QString base = web != nullptr ? web->phoneBaseUrl() : QString();
    return base.isEmpty() ? QString() : base + QStringLiteral("/calls");
}

QString CrewSettingsPage::callsLink() const
{
    // The show's id is made with its first station: without one, the address alone.
    const QString address = callsAddress(), show = m_plan.showId;
    return address.isEmpty() || show.isEmpty()
               ? address
               : QStringLiteral("%1?w=%2").arg(address, QString::fromLatin1(QUrl::toPercentEncoding(show)));
}

bool CrewSettingsPage::stageManagerPicked() const
{
    return m_list->currentItem() != nullptr && m_list->currentItem()->data(kStageManagerRole).toBool();
}

void CrewSettingsPage::pickStageManager()
{
    for (int i = 0; i < m_list->count(); ++i)
        if (m_list->item(i)->data(kStageManagerRole).toBool())
            m_list->setCurrentRow(i);
    m_list->scrollToItem(m_list->currentItem());
    m_list->setFocus();
}

QString CrewSettingsPage::stationLink(quint32 id) const
{
    const int i = m_plan.indexOf(id);
    const QString address = crewAddress();
    if (i < 0 || address.isEmpty())
        return QString();
    return QStringLiteral("%1?w=%2&c=%3&t=%4")
        .arg(address, QString::fromLatin1(QUrl::toPercentEncoding(m_plan.showId)))
        .arg(id)
        .arg(QString::fromLatin1(QUrl::toPercentEncoding(m_plan.stations.at(i).token)));
}

bool CrewSettingsPage::qrLive(quint32 id) const
{
    const CrewCalls *crew = m_doc->crewCalls();
    const int i = m_plan.indexOf(id);
    return crew != nullptr && i >= 0 && crew->pairMatches(m_plan.showId, id, m_plan.stations.at(i).token);
}

void CrewSettingsPage::rebuildList()
{
    const quint32 current = m_list->currentItem() != nullptr ? m_list->currentItem()->data(Qt::UserRole).toUInt()
                                                              : 0;
    const bool manager = stageManagerPicked();
    const bool was = m_updating;
    m_updating = true;
    m_list->clear();
    const CrewCalls *crew = m_doc->crewCalls();
    for (const CrewCalls::Station &s : std::as_const(m_plan.stations))
    {
        const QString phone = crew != nullptr && crew->hasPhone(s.id) ? tr("phone: connected")
                                                                      : tr("phone: none");
        QListWidgetItem *item = new QListWidgetItem(tr("%1 — %2").arg(s.name, phone), m_list);
        item->setData(Qt::UserRole, s.id);
        item->setFlags(item->flags() | (m_readOnly ? Qt::NoItemFlags : Qt::ItemIsEditable));
        if (s.id == current)
            m_list->setCurrentItem(item);
    }
    if (m_plan.stations.isEmpty())
    {
        QListWidgetItem *item = new QListWidgetItem(tr("No crew station yet: type a name above and Add."), m_list);
        item->setFlags(Qt::NoItemFlags);
        item->setData(Qt::UserRole, 0u);
    }
    // Who calls them all: not a station, so the last row, and the one picked only when asked for.
    QListWidgetItem *sm = new QListWidgetItem(
        tr("%1 — %2").arg(tr("Stage manager, sees every call"),
                          crew != nullptr && crew->hasPhone(CrewCalls::kStageManager) ? tr("phone: connected")
                                                                                       : tr("phone: none")), m_list);
    sm->setData(Qt::UserRole, 0u);
    sm->setData(kStageManagerRole, true);
    sm->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    sm->setToolTip(tr("Every call and cue as it comes up, and who is standing by, on the stage manager's phone or "
                      "iPad. It only looks: it plays nothing and answers for nobody."));
    if (manager || m_plan.stations.isEmpty())
        m_list->setCurrentItem(sm);
    else if (m_list->currentItem() == nullptr)
        m_list->setCurrentRow(0);
    m_updating = was;
    updateButtons();
    showQr();
}

void CrewSettingsPage::refreshStatus()
{
    const ShowWebAccess *web = m_doc->webAccess();
    const QString address = crewAddress();
    QStringList lines;
    bool webOn = false;
    if (web == nullptr)
        lines << tr("Web access: not available.");
    else if (web->state() == ShowWebAccess::Failed)
        lines << tr("<b>Web access did not start:</b> %1").arg(web->message().toHtmlEscaped());
    else if (!web->isEnabled() || !web->network())
        lines << tr("Web access: off. The crew's phones cannot reach their page until it starts.");
    else
    {
        webOn = true;
        lines << tr("Web access: on. %1").arg(web->reachSentence().toHtmlEscaped());
        const QString everyPhone = web->everyPhoneSentence();
        if (!everyPhone.isEmpty())
            lines << QStringLiteral("<span style=\"%1\">%2</span>")
                         .arg(QString::fromLatin1(kAmber), everyPhone.toHtmlEscaped());
    }
    lines << (hasPin() ? tr("Crew PIN: set; a phone asks for it before it shows any call. It is the crew's own: "
                            "it unlocks nothing else.")
                       : QStringLiteral("<span style=\"%1\">%2</span>")
                             .arg(QString::fromLatin1(kRed), tr("Set a crew PIN so phones can join.")));
    if (web != nullptr && web->crewNetworkUnusable())
        // Set but not here (another computer, a cable out), or overlapping the show network: plainly, and no QR.
        lines << QStringLiteral("<span style=\"%1\">%2 %3</span>")
                     .arg(QString::fromLatin1(kRed), web->crewNetworkSentence().toHtmlEscaped(),
                          tr("Pick another network in Settings ▸ Web Pages."));
    else if (web != nullptr && !web->crewNetwork().isEmpty())
        lines << web->crewNetworkSentence().toHtmlEscaped();
    if (web != nullptr && web->crewNetworkUnusable())
    {
        // Said above: no address to give.
    }
    else if (webOn && address.isEmpty())
        lines << QStringLiteral("<span style=\"%1\">%2</span>")
                     .arg(QString::fromLatin1(kRed),
                          tr("No network address a phone can reach. Join this computer to the show network."));
    else if (webOn && web->phoneHostOffShowNetwork())
        lines << QStringLiteral("<span style=\"%1\">%2</span>")
                     .arg(QString::fromLatin1(kRed),
                          tr("WARNING: the QRs point at %1, which is not on the show network (%2).")
                              .arg(web->phoneHost().toHtmlEscaped(),
                                   web->showNetworks().join(QStringLiteral(", ")).toHtmlEscaped()));
    else if (webOn)
        lines << tr("Phones open: %1").arg(address.toHtmlEscaped());
    if (changed())
        lines << QStringLiteral("<b>%1</b>").arg(tr("Pending: Apply (or OK) to put the renames and "
                                                    "removals in the show."));
    m_status->setText(lines.join(QStringLiteral("<br>")));
    m_setPin->setText(hasPin() ? tr("Change Crew PIN…") : tr("Set Crew PIN…"));
    m_setPin->setEnabled(!m_readOnly);
    m_removePin->setVisible(hasPin());
    m_removePin->setEnabled(!m_readOnly);
    m_startWeb->setVisible(!webOn && web != nullptr);
    m_startWeb->setEnabled(!m_readOnly);
}

void CrewSettingsPage::updateButtons()
{
    const QListWidgetItem *item = m_list->currentItem();
    const bool picked = item != nullptr && m_plan.indexOf(item->data(Qt::UserRole).toUInt()) >= 0;
    m_add->setEnabled(!m_readOnly && !m_name->text().simplified().isEmpty());
    m_rename->setEnabled(!m_readOnly && picked);
    m_remove->setEnabled(!m_readOnly && picked);
    m_newQr->setEnabled(!m_readOnly && picked);
}

void CrewSettingsPage::showQr()
{
    const QListWidgetItem *item = m_list->currentItem();
    const quint32 id = item != nullptr ? item->data(Qt::UserRole).toUInt() : 0;
    const int i = m_plan.indexOf(id);
    const bool manager = stageManagerPicked();
    const ShowWebAccess *web = m_doc->webAccess();
    const bool webOn = web != nullptr && web->isEnabled() && web->network();
    const bool live = manager || qrLive(id);
    const QString name = manager ? tr("Stage manager") : i < 0 ? QString() : m_plan.stations.at(i).name;
    const QString link = !live ? QString() : !manager ? stationLink(id) : webOn ? callsLink() : QString();
    const QWidget *top = window();
    const int scale = top != nullptr && top->height() < 700 ? 3 : 4;
    const QImage qr = link.isEmpty() ? QImage() : QrEncoder::image(link, scale);
    if (qr.isNull())
    {
        m_qr->clear();
        m_qr->setMinimumSize(0, 0);
        m_qrCaption->setTextFormat(Qt::PlainText);
        m_qrCaption->setText(!live ? QString()
                             // Never a QR for an address the phones cannot reach.
                             : web != nullptr && web->crewNetworkUnusable() ? web->crewNoQrReason()
                             : !webOn && manager ? tr("Start web access to show the stage manager's QR.")
                             : !webOn ? tr("Start web access to show %1's QR.").arg(name)
                                      : tr("No address a phone can reach: join this computer to the show "
                                           "network."));
        m_qrCaption->setMaximumWidth(QWIDGETSIZE_MAX);
        return;
    }
    m_qr->setPixmap(QPixmap::fromImage(qr));
    const QString address = manager ? callsAddress() : crewAddress();
    m_qr->setAccessibleDescription(tr("%1: opens %2").arg(name, address));
    m_qrCaption->setTextFormat(Qt::RichText);
    m_qrCaption->setText(QStringLiteral("%1<br>%2").arg(name.toHtmlEscaped(), address.toHtmlEscaped()));
    m_qrCaption->setMaximumWidth(qr.width());
}
