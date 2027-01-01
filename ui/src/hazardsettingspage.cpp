/*
  Q Light Controller Plus
  hazardsettingspage.cpp

  Copyright (C) Branson Matheson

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

#include <QCheckBox>
#include <QDesktopServices>
#include <QDir>
#include <QComboBox>
#include <QFontMetrics>
#include <QGridLayout>
#include <QGroupBox>
#include <QPainter>
#include <QUrl>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMap>
#include <QSet>
#include <QPushButton>
#include <QDialog>
#include <QMenu>
#include <QResizeEvent>
#include <QStyledItemDelegate>
#include <QScrollArea>
#include <QScrollBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>
#include <memory>

#include "hazardsettingspage.h"
#include "hazardrecord.h"
#include "hazardsenttoday.h"
#include "statecolours.h"
#include <QPointer>
#include "monitor/monitor.h"
#include "showsettingsdialog.h"
#include "showwebaccess.h"
#include "showoperate.h"
#include "qrencoder.h"
#include "showtreecontroller.h"
#include "flowlayout.h"
#include "fixture.h"
#include "fixturerest.h"
#include "measurementunits.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "doc.h"

namespace
{
std::function<void()> s_afterPin;
const char *kRed = "color: #c62828; font-weight: bold;";
/* A person is a round chip filled with the selection's colour; a hazard is a
   square one outlined as a warning. The two sections list the same pairs, so
   the shape and the mark say which kind a chip is (the owner, 2026-12-23:
   the two read as one). Neither is green: green only ever means SAFE. */
const char *kPersonChip = "QToolButton { background: palette(highlight); color: palette(highlighted-text); "
                          "border: 2px solid palette(highlight); border-radius: 10px; padding: 2px 8px; "
                          "font-weight: bold; }";
const char *kUntickedChip = "QToolButton { border: 1px dashed #8a8a8a; border-radius: 10px; padding: 2px 8px; } "
                            "QToolButton::menu-indicator { image: none; }";

QString hazardChipStyle()
{
    return QStringLiteral("QToolButton { %1 border-radius: 2px; padding: 2px 8px; font-weight: bold; }")
        .arg(StateColours::outlineStyle(StateColours::Warn, 2));
}

/** A section's heading, larger than its rows, and beside it what its rows say. */
QWidget *sectionHeading(const QString &title, const QString &says, const QString &name, QWidget *parent)
{
    QWidget *w = new QWidget(parent);
    QHBoxLayout *h = new QHBoxLayout(w);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(12);
    QLabel *t = new QLabel(title, w);
    t->setObjectName(name);
    QFont f = t->font();
    f.setBold(true);
    f.setPointSizeF(f.pointSizeF() * 1.25);
    t->setFont(f);
    h->addWidget(t);
    QLabel *s = new QLabel(says, w);
    s->setObjectName(name + QStringLiteral("Says"));
    s->setWordWrap(true);
    h->addWidget(s, 1);
    return w;
}

/** The spotters' rows are widgets: the item under one draws nothing. */
class RowDelegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *, const QStyleOptionViewItem &, const QModelIndex &) const override {}
};
}

void HazardSettingsPage::setAfterPinHook(const std::function<void()> &hook)
{
    s_afterPin = hook;
}

HazardSettingsPage::HazardSettingsPage(Doc *doc, QWidget *parent)
    : QWidget(parent)
    , m_doc(doc)
{
    setObjectName(QStringLiteral("hazardSettingsPage"));
    if (OutputRuleKeeper *k = m_doc->outputRuleKeeper())
    {
        m_plan = k->spotterPlan();
    }
    m_opened = m_plan;

    QVBoxLayout *root = new QVBoxLayout(this);
    m_readOnlyLine = new QLabel(tr("Running the show (Operate): spotters change in Design. A change disarms "
                                   "every hazard."), this);
    m_readOnlyLine->setObjectName(QStringLiteral("hazardSettingsReadOnly"));
    m_readOnlyLine->setWordWrap(true);
    m_readOnlyLine->setStyleSheet(QStringLiteral("color: #a06000;"));
    m_readOnlyLine->hide();
    root->addWidget(m_readOnlyLine);

    // The spotters: the Board operator and the named people, each with their hazards.
    root->addWidget(sectionHeading(tr("Spotters"), tr("One row per person: the hazards each one watches."),
                                   QStringLiteral("hazardSpottersHeading"), this));
    QGroupBox *people = new QGroupBox(this);
    QVBoxLayout *pl = new QVBoxLayout(people);
    /* Hazard workflow H2 (board Q410 A): the phone path in one tick. */
    QHBoxLayout *phoneRow = new QHBoxLayout();
    m_phones = new QCheckBox(tr("Spotters use their phones"), people);
    m_phones->setObjectName(QStringLiteral("hazardPhones"));
    m_phones->setToolTip(tr("Spotters hold, arm and kill from their phones. Ticking it starts web access if it "
                            "is off, reachable from the network (the show network only when this computer is "
                            "on it), and needs a PIN. Each spotter then has a QR that pairs their phone to "
                            "their name, working at once."));
    phoneRow->addWidget(m_phones);
    phoneRow->addStretch(1);
    pl->addLayout(phoneRow);
    QHBoxLayout *addressRow = new QHBoxLayout();
    m_addressLabel = new QLabel(people);
    m_addressLabel->setObjectName(QStringLiteral("hazardPhonesAddress"));
    m_addressLabel->setWordWrap(true);
    m_addressLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    addressRow->addWidget(m_addressLabel, 1);
    m_phonesDetails = new QToolButton(people);
    m_phonesDetails->setObjectName(QStringLiteral("hazardPhonesDetails"));
    m_phonesDetails->setText(tr("Details"));
    m_phonesDetails->setCheckable(true);
    m_phonesDetails->setAutoRaise(true);
    m_phonesDetails->setToolTip(tr("Web access, the PIN and the phones' network, in full. They show by themselves "
                                   "when something keeps a phone out."));
    connect(m_phonesDetails, &QToolButton::toggled, this, &HazardSettingsPage::refreshPhones);
    addressRow->addWidget(m_phonesDetails);
    pl->addLayout(addressRow);
    m_phonesStatus = new QLabel(people);
    m_phonesStatus->setObjectName(QStringLiteral("hazardPhonesStatus"));
    m_phonesStatus->setWordWrap(true);
    m_phonesStatus->setTextInteractionFlags(Qt::TextSelectableByMouse);
    pl->addWidget(m_phonesStatus);
    m_phonesNote = new QLabel(people);
    m_phonesNote->setObjectName(QStringLiteral("hazardPhonesNote"));
    m_phonesNote->setWordWrap(true);
    m_phonesNote->setStyleSheet(QStringLiteral("color: #a06000; font-weight: bold;"));
    m_phonesNote->hide();
    pl->addWidget(m_phonesNote);
    m_setPin = new QPushButton(tr("Set PIN…"), people);
    m_setPin->setObjectName(QStringLiteral("hazardPhonesSetPin"));
    m_setPin->setToolTip(tr("The show's PIN (also in Settings ▸ Operate & PIN): a phone asks for it before it can hold, "
                            "arm or kill."));
    m_addressPick = new QComboBox(people);
    m_addressPick->setObjectName(QStringLiteral("hazardPhonesAddressPick"));
    m_addressPick->setAccessibleName(tr("This computer's address the QRs send a phone to"));
    m_addressPick->setToolTip(tr("The address on this computer the QRs send a phone to. Addresses on the show "
                                 "network come first; one outside it is warned about in the status lines. "
                                 "Kept with the show."));
    m_print = new QPushButton(tr("Print Sheets…"), people);
    m_print->setObjectName(QStringLiteral("hazardPrintQr"));
    m_print->setToolTip(tr("A page for each phone user, crew and spotters: their QR and PIN, what they do and the "
                           "cues to watch for. Or every QR code on one sheet."));
    m_print->hide();
    /* A spotter's QR, large, in a window of its own: QR on their row. */
    m_qrBox = new QDialog(this);
    m_qrBox->setObjectName(QStringLiteral("hazardQrWindow"));
    m_newQr = new QPushButton(tr("New QR"), m_qrBox);
    m_newQr->setObjectName(QStringLiteral("hazardPhonesNewQr"));
    m_newQr->setToolTip(tr("Give the spotter picked a new QR (a lost card): the old one stops working at once "
                           "and a phone paired by it is let go."));
    phoneRow->addWidget(m_setPin);
    phoneRow->addWidget(m_addressPick);
    phoneRow->addWidget(m_print);
    m_list = new QListWidget(people);
    m_list->setObjectName(QStringLiteral("hazardSpotterList"));
    m_list->setAccessibleName(tr("The show's spotters"));
    /* Each row is a widget (rebuildList()): the name, their hazards, their
       phone, QR, Rename and Remove. The item keeps the name and the id. */
    m_list->setItemDelegate(new RowDelegate(m_list));
    m_list->setSelectionMode(QAbstractItemView::NoSelection);
    m_list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_list->setFocusPolicy(Qt::NoFocus);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->viewport()->installEventFilter(this);
    pl->addWidget(m_list);
    QHBoxLayout *addRow = new QHBoxLayout();
    m_name = new QLineEdit(people);
    m_name->setObjectName(QStringLiteral("hazardSpotterName"));
    m_name->setPlaceholderText(tr("New spotter's name (SL pyro, LSO…)"));
    m_name->setAccessibleName(tr("New spotter's name"));
    m_name->setMaximumWidth(m_name->fontMetrics().averageCharWidth() * 50);
    addRow->addWidget(m_name, 2);
    m_add = new QPushButton(tr("Add"), people);
    m_add->setObjectName(QStringLiteral("hazardSpotterAdd"));
    m_add->setToolTip(tr("Add a spotter with the name typed: they hold from their phone."));
    addRow->addWidget(m_add);
    addRow->addStretch(1);
    pl->addLayout(addRow);
    root->addWidget(people);

    QVBoxLayout *qrCol = new QVBoxLayout(m_qrBox);
    m_qr = new QLabel(m_qrBox);
    m_qr->setObjectName(QStringLiteral("hazardPhonesQr"));
    m_qr->setAlignment(Qt::AlignCenter);
    m_qr->setAccessibleName(tr("The selected spotter's QR code"));
    m_qrCaption = new QLabel(m_qrBox);
    m_qrCaption->setObjectName(QStringLiteral("hazardPhonesQrCaption"));
    m_qrCaption->setWordWrap(true);
    m_qrCaption->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
    m_qrCaption->setTextInteractionFlags(Qt::TextSelectableByMouse);
    qrCol->addWidget(m_qr);
    qrCol->addWidget(m_qrCaption);
    QHBoxLayout *qrButtons = new QHBoxLayout();
    QPushButton *qrClose = new QPushButton(tr("Close"), m_qrBox);
    qrClose->setDefault(true);
    connect(qrClose, &QPushButton::clicked, m_qrBox, &QDialog::hide);
    qrButtons->addWidget(m_newQr);
    qrButtons->addStretch(1);
    qrButtons->addWidget(qrClose);
    qrCol->addLayout(qrButtons);

    // Each hazard and its spotters, as chips.
    QWidget *hazardsHead = sectionHeading(tr("Hazards"),
                                          tr("Everyone ticked has to hold it (flame, CO2, confetti) or arm it (haze, a "
                                             "laser) before it fires. Design is always dry."),
                                          QStringLiteral("hazardHazardsHeading"), this);
    hazardsHead->setToolTip(tr("The Board operator holds and arms with this computer's keys (Control ▸ Control "
                               "Surfaces… ▸ Hazards); everyone else from their phone (web access, then /spotter). "
                               "Saved with the show."));
    root->addWidget(hazardsHead);
    QGroupBox *hazards = new QGroupBox(this);
    QVBoxLayout *hl = new QVBoxLayout(hazards);
    m_noHazards = new QLabel(tr("This show has no hazard yet. Set a fixture's Behaves as to Hazard (Burst or "
                                "Running) in Fixture Properties; it starts on the Board operator."), hazards);
    m_noHazards->setObjectName(QStringLiteral("hazardSettingsNone"));
    m_noHazards->setWordWrap(true);
    hl->addWidget(m_noHazards);
    QScrollArea *scroll = new QScrollArea(hazards);
    scroll->setObjectName(QStringLiteral("hazardRowsScroll"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    m_rowsHost = new QWidget(scroll);
    m_rows = new QGridLayout(m_rowsHost);
    scroll->setWidget(m_rowsHost);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->viewport()->installEventFilter(this);
    m_rowsScroll = scroll;
    hl->addWidget(scroll);
    root->addWidget(hazards);

    // The cues that fire hazards, and whom each needs (derived, never typed).
    QGroupBox *cues = new QGroupBox(tr("Cues that fire hazards, and whom they need"), this);
    QVBoxLayout *cl = new QVBoxLayout(cues);
    m_cues = new QListWidget(cues);
    m_cues->setObjectName(QStringLiteral("hazardCueNeeds"));
    m_cues->setAccessibleName(tr("Cues that fire hazards and the spotters each needs"));
    m_cues->setSelectionMode(QAbstractItemView::NoSelection);
    QHBoxLayout *recordRow = new QHBoxLayout();
    recordRow->addWidget(m_cues, 1);
    cl->addLayout(recordRow);
    m_record = new QPushButton(tr("Open Hazard Record"), cues);
    m_record->setObjectName(QStringLiteral("hazardRecordOpen"));
    m_record->setToolTip(tr("The folder this computer keeps the hazards' record in: a file for each run of the app, "
                            "with the date, the mode, the cue and who armed, held, fired or killed."));
    connect(m_record, &QPushButton::clicked, this, []() {
        const QString dir = HazardRecord::defaultDir();
        QDir().mkpath(dir);
        QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
    });
    recordRow->addWidget(m_record, 0, Qt::AlignBottom);
    root->addWidget(cues);

    m_problems = new QLabel(this);
    m_problems->setObjectName(QStringLiteral("hazardSettingsProblems"));
    m_problems->setWordWrap(true);
    m_problems->setStyleSheet(QStringLiteral("color: #c62828; font-weight: bold;"));
    root->addWidget(m_problems);
    m_message = new QLabel(this);
    m_message->setObjectName(QStringLiteral("hazardSettingsMessage"));
    m_message->setWordWrap(true);
    m_message->setStyleSheet(QStringLiteral("color: #a06000;"));
    m_message->hide();
    root->addWidget(m_message);
    /* The page is as tall as its people, hazards and cues: the boxes keep small
       margins of their own, so it fits a laptop's window unscrolled on every
       platform's style (a Mac's are the widest). */
    for (QVBoxLayout *box : { pl, hl, cl })
    {
        box->setContentsMargins(9, 5, 9, 5);
        box->setSpacing(4);
    }
    root->setSpacing(6);
    // Every box as tall as what it holds, so the page fits a laptop's screen.
    root->addStretch(1);

    connect(m_add, &QPushButton::clicked, this, [this]() {
        if (addSpotter(m_name->text()))
            m_name->clear();
    });
    connect(m_name, &QLineEdit::returnPressed, m_add, &QPushButton::click);
    connect(m_name, &QLineEdit::textChanged, this, &HazardSettingsPage::updateButtons);
    connect(m_list, &QListWidget::currentItemChanged, this, [this]() { updateButtons(); showQr(); });
    connect(m_phones, &QCheckBox::toggled, this, [this](bool on) {
        if (m_updating)
            return;
        if (!setPhones(on))
            refreshPhones();
    });
    connect(m_setPin, &QPushButton::clicked, this, [this]() {
        if (m_askPin)
            m_askPin();
        pinChanged();
    });
    connect(m_print, &QPushButton::clicked, this, [this]() {
        if (m_printer)
        {
            const QString said = m_printer();
            if (!said.isEmpty())
                say(said);
        }
    });
    connect(m_newQr, &QPushButton::clicked, this, [this]() {
        if (QListWidgetItem *item = m_list->currentItem())
            reissue(item->data(Qt::UserRole).toUInt());
    });
    connect(m_addressPick, &QComboBox::activated, this, [this](int index) {
        if (m_updating)
            return;
        if (ShowWebAccess *web = m_doc->webAccess())
            web->setPhoneAddress(m_addressPick->itemText(index));
    });
    if (ShowWebAccess *web = m_doc->webAccess())
    {
        connect(web, &ShowWebAccess::settingsChanged, this, [this]() { rebuildList(); refreshPhones(); });
        // The crew network coming or going (a status): the QR follows.
        connect(web, &ShowWebAccess::statusChanged, this, [this]() { refreshPhones(); showQr(); updateButtons(); });
    }
    if (ShowOperate *op = m_doc->operateSettings())
        connect(op, &ShowOperate::settingsChanged, this, &HazardSettingsPage::pinChanged);
    if (OutputRuleKeeper *k = m_doc->outputRuleKeeper())
        connect(k, &OutputRuleKeeper::hazardsChanged, this, &HazardSettingsPage::refreshPhoneBadges);
    connect(m_list, &QListWidget::itemChanged, this, [this](QListWidgetItem *item) {
        const quint32 id = item->data(Qt::UserRole).toUInt();
        const QString text = item->text();
        if (id == OutputRuleKeeper::kBoardOperator || text == nameOf(id))
            return;
        /* Once the edit is done with (the list is laid out again, this
           item with it); refused, back to the name it had (said why). */
        QMetaObject::invokeMethod(this, [this, id, text]() {
            if (!renameSpotter(id, text))
                rebuildList();
        }, Qt::QueuedConnection);
    });
    rebuild();
}

bool HazardSettingsPage::changed() const
{
    return m_opened.people != m_plan.people || m_opened.lists != m_plan.lists
           || m_opened.rehearsalLists != m_plan.rehearsalLists || startsAsPending()
           || m_opened.mustHold != m_plan.mustHold || m_opened.phones != m_plan.phones;
}

bool HazardSettingsPage::hasPin() const
{
    if (m_hasPin)
        return m_hasPin();
    return m_doc->operateSettings() != nullptr && m_doc->operateSettings()->hasPin();
}

void HazardSettingsPage::setPinProvider(const std::function<bool()> &hasPin, const std::function<bool()> &askPin)
{
    m_hasPin = hasPin;
    m_askPin = askPin;
    refreshPhones();
}

void HazardSettingsPage::pinChanged()
{
    refreshPhones();
}

bool HazardSettingsPage::pending() const
{
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    if (k == nullptr)
        return true;
    const OutputRuleKeeper::SpotterPlan live = k->spotterPlan();
    return live.people != m_plan.people || live.lists != m_plan.lists
           || live.rehearsalLists != m_plan.rehearsalLists || startsAsPending() || live.mustHold != m_plan.mustHold
           || live.phones != m_plan.phones;
}

void HazardSettingsPage::reload()
{
    if (OutputRuleKeeper *k = m_doc->outputRuleKeeper())
    {
        m_plan = k->spotterPlan();
    }
    m_opened = m_plan;
    m_startsAs.clear();
    m_ownRehearsal.clear();
    m_phonesText.clear();
    rebuild();
}

void HazardSettingsPage::setPrinter(const std::function<QString()> &print)
{
    m_printer = print;
    refreshPhones();
}

void HazardSettingsPage::step(const QString &what, const std::function<void()> &undo)
{
    if (m_sink)
        m_sink(what, undo);
}

bool HazardSettingsPage::editLive(const std::function<void(OutputRuleKeeper::SpotterPlan &)> &edit, QString *why)
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    if (k == nullptr)
        return false;
    OutputRuleKeeper::SpotterPlan live = k->spotterPlan();
    const bool fresh = m_plan.generation == live.generation;
    edit(live);
    if (!k->setSpotterPlan(live, why))
        return false;
    edit(m_plan);
    edit(m_opened);
    /* Fresh only if it was: a plan changed elsewhere since this page opened
       is still refused at OK (safety re-review S4). */
    if (fresh)
    {
        m_plan.generation = k->spotterPlan().generation;
        m_plan.showId = k->spotterShowId();
    }
    rebuild();
    return true;
}

bool HazardSettingsPage::setPhones(bool on)
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    if (m_readOnly || k == nullptr)
        return false;
    if (on == m_plan.phones && on == k->spotterPhones())
    {
        refreshPhones();
        return true;
    }
    if (on)
    {
        // No PIN, no tick: asked for there and then, refused without one.
        if (!hasPin() && m_askPin)
            m_askPin();
        if (!hasPin())
        {
            say(tr("Spotters use their phones needs a PIN: a phone asks for it before it can hold. Set one "
                   "(Set PIN…), then tick this again."));
            refreshPhones();
            return false;
        }
    }
    // In the show at once, its own step.
    QString why;
    const bool was = k->spotterPhones();
    if (!editLive([on](OutputRuleKeeper::SpotterPlan &p) { p.phones = on; }, &why))
    {
        say(why);
        refreshPhones();
        return false;
    }
    // On: web access started if it is off, so the QRs work as they are drawn.
    const std::function<void()> webUndo = on ? ShowSettingsDialog::startWebForPhones(m_doc)
                                             : std::function<void()>();
    QPointer<HazardSettingsPage> self(this);
    step(on ? tr("Spotters use their phones") : tr("Spotters off their phones"), [self, was, webUndo]() {
        if (self)
            self->editLive([was](OutputRuleKeeper::SpotterPlan &p) { p.phones = was; });
        if (webUndo)
            webUndo();
    });
    phonesSay(on ? tr("Phones on: each spotter's QR works now. Cancel takes it back.")
                 : tr("Phones off: their QRs no longer work; web access stays as it is."));
    return true;
}

QString HazardSettingsPage::spotterAddress() const
{
    const ShowWebAccess *web = m_doc->webAccess();
    const QString base = web != nullptr ? web->phoneBaseUrl() : QString();
    return base.isEmpty() ? QString() : base + QStringLiteral("/spotter");
}

QString HazardSettingsPage::spotterLink(quint32 id) const
{
    const int i = m_plan.indexOf(id);
    const QString address = spotterAddress();
    if (i < 0 || address.isEmpty() || id == OutputRuleKeeper::kBoardOperator)
        return QString();
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const QString show = k != nullptr ? k->spotterShowId() : QString();
    return QStringLiteral("%1?w=%2&s=%3&t=%4").arg(address, QString::fromLatin1(QUrl::toPercentEncoding(show)))
        .arg(id).arg(QString::fromLatin1(QUrl::toPercentEncoding(m_plan.people.at(i).token)));
}

bool HazardSettingsPage::qrLive(quint32 id) const
{
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    if (k == nullptr || !m_plan.phones || !k->spotterPhones())
        return false;
    const int i = m_plan.indexOf(id);
    return i >= 0 && id != OutputRuleKeeper::kBoardOperator && !k->spotterShowId().isEmpty()
           && k->spotterTokenMatches(id, m_plan.people.at(i).token);
}

bool HazardSettingsPage::reissue(quint32 id)
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    if (m_readOnly || k == nullptr || id == OutputRuleKeeper::kBoardOperator || m_plan.indexOf(id) < 0
        || k->spotterToken(id).isEmpty())
        return false;
    // At once: the old card stops working and a phone paired by it is let go.
    const QString was = k->spotterToken(id);
    const QString token = OutputRuleKeeper::newSpotterToken();
    auto setToken = [id](const QString &t) {
        return [id, t](OutputRuleKeeper::SpotterPlan &p) {
            const int at = p.indexOf(id);
            if (at >= 0)
                p.people[at].token = t;
        };
    };
    QString why;
    if (!editLive(setToken(token), &why))
    {
        say(why);
        return false;
    }
    QPointer<HazardSettingsPage> self(this);
    step(tr("New QR"), [self, setToken, was]() {
        if (self)
            self->editLive(setToken(was));
    });
    phonesSay(tr("%1 has a new QR: the old card no longer works. Save the show: until it is saved, an earlier "
                 "save of this show brings the old card back.").arg(nameOf(id)));
    return true;
}

void HazardSettingsPage::showQr()
{
    if (m_qr == nullptr)
        return;
    const QListWidgetItem *item = m_list->currentItem();
    const quint32 id = item != nullptr ? item->data(Qt::UserRole).toUInt() : OutputRuleKeeper::kNoSpotter;
    const QString link = qrLive(id) ? spotterLink(id) : QString();
    const QImage qr = link.isEmpty() ? QImage() : QrEncoder::image(link, 5);
    m_qrBox->setWindowTitle(id == OutputRuleKeeper::kNoSpotter ? tr("QR") : tr("QR for %1").arg(nameOf(id)));
    if (qr.isNull())
    {
        m_qr->clear();
        m_qrCaption->clear();
        m_qr->setVisible(m_plan.phones);
        m_qrCaption->setVisible(m_plan.phones);
        const ShowWebAccess *web = m_doc->webAccess();
        m_qrCaption->setText(m_plan.phones && id == OutputRuleKeeper::kBoardOperator
                                 ? tr("The Board operator holds with this computer's keys: no QR.")
                             // Never a QR for an address the phones cannot reach.
                             : m_plan.phones && web != nullptr && web->crewNetworkUnusable() ? web->crewNoQrReason()
                             : m_plan.phones ? tr("Pick a spotter to see their QR.")
                                             : QString());
        m_qr->setMinimumSize(0, 0);
        return;
    }
    m_qr->setPixmap(QPixmap::fromImage(qr));
    m_qr->setAccessibleDescription(tr("%1: opens %2").arg(nameOf(id), spotterAddress()));
    m_qrCaption->setText(tr("%1<br>%2").arg(nameOf(id).toHtmlEscaped(), spotterAddress().toHtmlEscaped()));
    m_qrCaption->setTextFormat(Qt::RichText);
    m_qr->show();
    m_qrCaption->show();
    m_qrCaption->setMaximumWidth(qr.width());
}

void HazardSettingsPage::phonesSay(const QString &text)
{
    m_phonesText = text;
    refreshPhones();
}

void HazardSettingsPage::refreshPhones()
{
    if (m_phones == nullptr)
        return;
    const QSignalBlocker block(m_phones);
    const bool was = m_updating;
    m_updating = true;
    m_phones->setChecked(m_plan.phones);
    m_phones->setEnabled(!m_readOnly);
    const ShowWebAccess *web = m_doc->webAccess();
    const bool pin = hasPin();
    const bool pend = pending();
    const QString address = spotterAddress();

    /* The address picker: only when this computer has more than one, and the phones' network is
       Automatic (one picked in Settings ▸ Web Pages decides the address). */
    const QStringList usable = web != nullptr ? web->usableAddresses() : QStringList();
    const bool crewNet = web != nullptr && !web->crewNetwork().isEmpty();
    m_addressPick->clear();
    m_addressPick->addItems(usable);
    if (web != nullptr)
        m_addressPick->setCurrentText(web->phoneHost());
    m_addressPick->setVisible(m_plan.phones && usable.size() > 1 && !crewNet);

    QStringList lines;
    QString style;
    if (!m_plan.phones)
    {
        lines << tr("Off: a phone can open the spotter page and pick its name, if web access is on and the show has a PIN. "
                    "Tick it to pair each spotter's phone by QR.");
    }
    else
    {
        QString webLine;
        if (web == nullptr)
            webLine = tr("Web access: not available.");
        else if (web->state() == ShowWebAccess::Failed)
            webLine = tr("<b>Web access did not start:</b> %1").arg(web->message().toHtmlEscaped());
        else if (!web->isEnabled() || !web->network())
            webLine = tr("Web access: off, so no phone reaches its page. Start it in Settings ▸ Web Pages, or untick and "
                         "tick this again.");
        else if (web->reach() == ShowWebAccess::ShowNetworkOnly)
            webLine = tr("Web access: on, reachable from the show network only.");
        else
            webLine = tr("Web access: on. %1").arg(web->reachSentence().toHtmlEscaped());
        lines << webLine;
        lines << (pin ? tr("PIN: set; a phone asks for it before it can hold.")
                      : tr("<b>PIN: none.</b> No phone can hold until one is set."));
        // The phones' network: set in Settings, said here (one control, one place).
        if (crewNet && web->crewNetworkUnusable())
            lines << QStringLiteral("<span style=\"%1\">%2</span>")
                         .arg(QString::fromLatin1(kRed),
                              tr("%1 Set in Settings ▸ Web Pages (Phones join).")
                                  .arg(web->crewNetworkSentence().toHtmlEscaped()));
        else if (crewNet)
            lines << tr("%1 Set in Settings ▸ Web Pages.").arg(web->crewNetworkSentence().toHtmlEscaped());
        else
            lines << tr("Phones join: Automatic (the show network, else all); set in Settings ▸ Web Pages.");
        if (web != nullptr && !address.isEmpty() && web->phoneHostOffShowNetwork())
            lines << QStringLiteral("<span style=\"%1\">%2</span>")
                         .arg(QString::fromLatin1(kRed),
                              tr("WARNING: the QRs point at %1, which is not on the show network (%2). A phone "
                                 "there sends the page and the PIN over plain http on another network. Pick "
                                 "the show network's address, or join this computer to it.")
                                  .arg(web->phoneHost().toHtmlEscaped(),
                                       web->showNetworks().join(QStringLiteral(", ")).toHtmlEscaped()));
        else if (web != nullptr && !address.isEmpty() && !crewNet && web->showNetworks().isEmpty())
            lines << tr("No show network is known: the QRs point at %1, this computer's default route, which "
                        "may be the house network. Make sure phones reach it only on the show's own network.")
                         .arg(web->phoneHost().toHtmlEscaped());
        if (address.isEmpty() && !crewNet)
        {
            lines << QStringLiteral("<span style=\"%1\">%2</span>")
                         .arg(QString::fromLatin1(kRed),
                              tr("No network address a phone can reach. Join this computer to the show "
                                 "network."));
        }
    }
    m_phonesStatus->setTextFormat(Qt::RichText);
    m_phonesStatus->setText(lines.join(QStringLiteral("<br>")));
    m_phonesStatus->setStyleSheet(style);
    /* In full when asked, and by itself while something keeps a phone out or
       needs a look; else the address line says enough. */
    const bool fine = m_plan.phones && web != nullptr && web->isEnabled() && web->network()
                      && web->state() != ShowWebAccess::Failed && pin && !address.isEmpty()
                      && !web->phoneHostOffShowNetwork()
                      && (crewNet ? !web->crewNetworkUnusable() : !web->showNetworks().isEmpty());
    m_phonesDetails->setVisible(fine);
    m_phonesStatus->setVisible(!fine || m_phonesDetails->isChecked());
    // What is owed or pending, in words, right under the status lines.
    QStringList notes;
    const OutputRuleKeeper *keeper = m_doc->outputRuleKeeper();
    if (m_plan.phones || pend)
    {
        if (pend)
            notes << tr("Pending: Apply (or OK) to put these changes in the show.");
        if (keeper != nullptr && keeper->qrRotationUnsaved())
            notes << tr("Save the show: until it is saved, an earlier save of it brings a replaced QR's old "
                        "card back.");
        if (!m_phonesText.isEmpty())
            notes << m_phonesText;
    }
    m_phonesNote->setText(notes.join(QLatin1Char(' ')));
    m_phonesNote->setVisible(!notes.isEmpty());
    m_addressLabel->setVisible(m_plan.phones && !address.isEmpty());
    m_addressLabel->setText(pin ? tr("PIN set. Phones open %1").arg(address) : tr("Phones open %1").arg(address));
    m_setPin->setText(pin ? tr("Change PIN…") : tr("Set PIN…"));
    m_setPin->setEnabled(!m_readOnly && static_cast<bool>(m_askPin));
    m_setPin->setVisible(static_cast<bool>(m_askPin));
    m_print->setVisible(static_cast<bool>(m_printer));
    m_newQr->setVisible(m_plan.phones);
    refreshPhoneBadges();
    m_updating = was;
    updateButtons();
    showQr();
}

void HazardSettingsPage::setReadOnly(bool readOnly)
{
    m_readOnly = readOnly;
    m_readOnlyLine->setVisible(readOnly);
    m_name->setEnabled(!readOnly);
    for (QToolButton *b : std::as_const(m_chips))
        b->setEnabled(!readOnly);
    rebuildList();
    refreshPhones();
    updateButtons();
}

QString HazardSettingsPage::nameOf(quint32 id) const
{
    return m_plan.nameOf(id);
}

QString HazardSettingsPage::namesOf(const QList<quint32> &ids) const
{
    QStringList names;
    for (quint32 id : ids)
    {
        const QString n = nameOf(id);
        names << (n.isEmpty() ? tr("a spotter no longer in the show") : n);
    }
    if (names.size() <= 1)
        return names.value(0);
    const QString last = names.takeLast();
    return tr("%1 and %2").arg(names.join(QStringLiteral(", ")), last);
}

void HazardSettingsPage::say(const QString &text)
{
    m_message->setText(text);
    m_message->setVisible(!text.isEmpty());
}

bool HazardSettingsPage::addSpotter(const QString &name)
{
    if (m_readOnly)
        return false;
    const QString n = name.simplified();
    if (n.isEmpty())
    {
        say(tr("Type the spotter's name first."));
        return false;
    }
    if (m_plan.people.size() >= OutputRuleKeeper::kMaxSpotters)
    {
        say(tr("A show has at most %1 spotters besides the Board operator.").arg(OutputRuleKeeper::kMaxSpotters));
        return false;
    }
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    if (k == nullptr)
        return false;
    // Free here and in the show (a Rename or Remove not applied yet may differ).
    const OutputRuleKeeper::SpotterPlan show = k->spotterPlan();
    QString bad = OutputRuleKeeper::spotterNameProblem(m_plan, n);
    if (bad.isEmpty())
        bad = OutputRuleKeeper::spotterNameProblem(show, n);
    if (!bad.isEmpty())
    {
        say(bad);
        return false;
    }
    /* In the show at once, so their QR works as it is drawn: one spotter,
       the same id and secret here and in the show. Ids are never reused. */
    OutputRuleKeeper::Spotter sp;
    sp.id = qMax<quint32>(qMax(show.nextId, m_plan.nextId), 1);
    sp.name = n;
    sp.token = OutputRuleKeeper::newSpotterToken();
    QString why;
    if (!editLive([sp](OutputRuleKeeper::SpotterPlan &p) {
            p.people << sp;
            p.nextId = qMax(p.nextId, sp.id + 1);
        }, &why))
    {
        say(why);
        return false;
    }
    const quint32 id = sp.id;
    // On phones: web access started if it is off, so their phone reaches its page.
    const std::function<void()> webUndo = k->spotterPhones() ? ShowSettingsDialog::startWebForPhones(m_doc)
                                                             : std::function<void()>();
    QPointer<HazardSettingsPage> self(this);
    step(tr("Add %1").arg(n), [self, id, webUndo]() {
        if (self)
            self->editLive([id](OutputRuleKeeper::SpotterPlan &p) {
                const int at = p.indexOf(id);
                if (at >= 0)
                    p.people.removeAt(at);
                for (auto it = p.lists.begin(); it != p.lists.end(); ++it)
                    it.value().removeAll(id);
            });
        if (webUndo)
            webUndo();
    });
    say(tr("%1 added. Tick them on the hazards they hold. Cancel takes it back.").arg(n));
    for (int i = 0; i < m_list->count(); ++i)
        if (m_list->item(i)->data(Qt::UserRole).toUInt() == id)
            m_list->setCurrentRow(i);
    return true;
}

bool HazardSettingsPage::renameSpotter(quint32 id, const QString &name)
{
    if (m_readOnly)
        return false;
    const int i = m_plan.indexOf(id);
    if (i < 0)
        return false;
    const QString n = name.simplified();
    const QString bad = OutputRuleKeeper::spotterNameProblem(m_plan, n, id);
    if (!bad.isEmpty())
    {
        say(bad);
        return false;
    }
    const QString was = m_plan.people.at(i).name;
    m_plan.people[i].name = n;
    say(tr("%1 is now %2: their hazards and phone stay theirs.").arg(was, n));
    rebuild();
    return true;
}

void HazardSettingsPage::removeSpotter(quint32 id)
{
    if (m_readOnly || id == OutputRuleKeeper::kBoardOperator)
        return;
    const int i = m_plan.indexOf(id);
    if (i < 0)
        return;
    const QString name = m_plan.people.at(i).name;
    m_plan.people.removeAt(i);
    QStringList alone;
    for (auto it = m_plan.lists.begin(); it != m_plan.lists.end(); ++it)
        if (it.value().removeAll(id) > 0 && it.value().isEmpty())
            if (const Fixture *fx = m_doc->fixture(it.key()))
                alone << fx->name();
    for (auto it = m_plan.rehearsalLists.begin(); it != m_plan.rehearsalLists.end(); ++it)
        if (it.value().removeAll(id) > 0 && it.value().isEmpty())
            if (const Fixture *fx = m_doc->fixture(it.key()); fx != nullptr && !alone.contains(fx->name()))
                alone << tr("%1 in Rehearsal").arg(fx->name());
    say(alone.isEmpty() ? tr("%1 removed.").arg(name)
                        : tr("%1 removed: %2 now has no spotter and never fires until you tick someone.")
                              .arg(name, alone.join(QStringLiteral(", "))));
    rebuild();
}

void HazardSettingsPage::setOnList(quint32 fixtureId, quint32 id, bool on)
{
    if (m_readOnly)
        return;
    QList<quint32> list = m_plan.listOf(fixtureId);
    if (on && !list.contains(id))
        list << id;
    else if (!on)
        list.removeAll(id);
    const QList<quint32> ordered = inOrder(list);
    if (ordered == QList<quint32>({ OutputRuleKeeper::kBoardOperator }))
        m_plan.lists.remove(fixtureId);
    else
        m_plan.lists.insert(fixtureId, ordered);
    rebuild();
}

QList<quint32> HazardSettingsPage::inOrder(const QList<quint32> &list) const
{
    // In the show's order: the Board operator first, then the people.
    QList<quint32> ordered;
    if (list.contains(quint32(OutputRuleKeeper::kBoardOperator)))
        ordered << quint32(OutputRuleKeeper::kBoardOperator);
    for (const OutputRuleKeeper::Spotter &p : std::as_const(m_plan.people))
        if (list.contains(p.id))
            ordered << p.id;
    for (quint32 s : std::as_const(list))
        if (!ordered.contains(s))
            ordered << s;
    return ordered;
}

void HazardSettingsPage::setOnRehearsalList(quint32 fixtureId, quint32 id, bool on)
{
    if (m_readOnly)
        return;
    QList<quint32> list = m_plan.listIn(fixtureId, OutputRuleKeeper::ShowMode::Rehearsal);
    if (on && !list.contains(id))
        list << id;
    else if (!on)
        list.removeAll(id);
    m_plan.rehearsalLists.insert(fixtureId, inOrder(list));
    m_ownRehearsal.insert(fixtureId);
    rebuild();
}

void HazardSettingsPage::setOwnRehearsalList(quint32 fixtureId, bool own)
{
    if (m_readOnly)
        return;
    if (own)
        m_ownRehearsal.insert(fixtureId);
    else
    {
        m_ownRehearsal.remove(fixtureId);
        m_plan.rehearsalLists.remove(fixtureId);
    }
    rebuild();
}

OutputRuleKeeper::Firing HazardSettingsPage::startsAs(quint32 fixtureId, OutputRuleKeeper::ShowMode mode) const
{
    const auto it = m_startsAs.constFind(qMakePair(fixtureId, int(mode)));
    if (it != m_startsAs.constEnd())
        return it.value();
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    return k != nullptr ? k->startsAs(fixtureId, mode) : OutputRuleKeeper::Firing::Dry;
}

void HazardSettingsPage::setStartsAs(quint32 fixtureId, OutputRuleKeeper::ShowMode mode,
                                     OutputRuleKeeper::Firing firing)
{
    if (m_readOnly || mode == OutputRuleKeeper::ShowMode::Design)
        return;
    m_startsAs.insert(qMakePair(fixtureId, int(mode)), firing);
    rebuild();
}

bool HazardSettingsPage::startsAsPending() const
{
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    for (auto it = m_startsAs.constBegin(); k != nullptr && it != m_startsAs.constEnd(); ++it)
        if (k->startsAs(it.key().first, OutputRuleKeeper::ShowMode(it.key().second)) != it.value())
            return true;
    return false;
}

void HazardSettingsPage::applyStartsAs()
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    if (k == nullptr || m_readOnly)
        return;
    // Only what the page changed: one set elsewhere meanwhile stays as it is.
    const auto set = m_startsAs;
    m_startsAs.clear();
    for (auto it = set.constBegin(); it != set.constEnd(); ++it)
        k->setStartsAs(it.key().first, OutputRuleKeeper::ShowMode(it.key().second), it.value());
}

void HazardSettingsPage::setMustHold(quint32 fixtureId, bool on)
{
    if (m_readOnly)
        return;
    if (on)
        m_plan.mustHold.insert(fixtureId);
    else
        m_plan.mustHold.remove(fixtureId);
    rebuild();
}

QToolButton *HazardSettingsPage::rehearsalButton(quint32 fixtureId, const QString &text, const QString &tip, bool own)
{
    QToolButton *b = new QToolButton(m_rowsHost);
    b->setObjectName((own ? QStringLiteral("hazardRehearsalOwn%1") : QStringLiteral("hazardRehearsalSame%1"))
                         .arg(fixtureId));
    b->setText(text);
    b->setToolTip(tip);
    b->setEnabled(!m_readOnly);
    connect(b, &QToolButton::clicked, this, [this, fixtureId, own]() {
        QMetaObject::invokeMethod(this, [this, fixtureId, own]() { setOwnRehearsalList(fixtureId, own); },
                                  Qt::QueuedConnection);
    });
    return b;
}

QToolButton *HazardSettingsPage::rehearsalChip(quint32 fixtureId, quint32 id) const
{
    return m_rehearsalChips.value(qMakePair(fixtureId, id), nullptr);
}

QToolButton *HazardSettingsPage::chip(quint32 fixtureId, quint32 id) const
{
    return m_chips.value(qMakePair(fixtureId, id), nullptr);
}

QLabel *HazardSettingsPage::needsLabel(quint32 fixtureId) const
{
    return m_needs.value(fixtureId, nullptr);
}

void HazardSettingsPage::rebuild()
{
    rebuildList();
    rebuildRows();
    rebuildCues();
    refreshPhones();
    updateButtons();
}

void HazardSettingsPage::rebuildList()
{
    const quint32 current = m_list->currentItem() != nullptr ? m_list->currentItem()->data(Qt::UserRole).toUInt()
                                                             : OutputRuleKeeper::kNoSpotter;
    const QSignalBlocker block(m_list);
    m_list->clear();
    m_phoneBadges.clear();
    m_qrButtons.clear();
    QListWidgetItem *board = new QListWidgetItem(tr("%1 (this computer's keys)")
                                                     .arg(OutputRuleKeeper::boardOperatorName()));
    board->setData(Qt::UserRole, OutputRuleKeeper::kBoardOperator);
    board->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    board->setToolTip(tr("Built in: whoever runs this computer. Holds with its Hazard hold key and arms with "
                         "its Hazard arm key (Control ▸ Control Surfaces… ▸ All Surfaces ▸ GO, STOP and Hazards). Cannot be renamed or removed."));
    m_list->addItem(board);
    m_list->setItemWidget(board, spotterRow(OutputRuleKeeper::kBoardOperator));
    for (int i = 0; i < m_plan.people.size(); ++i)
    {
        const OutputRuleKeeper::Spotter &p = m_plan.people.at(i);
        QListWidgetItem *item = new QListWidgetItem(p.name);
        item->setData(Qt::UserRole, p.id);
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable);
        item->setToolTip(i < OutputRuleKeeper::kMaxSpotters
                             ? tr("Holds and arms from their phone.")
                             : tr("No hold: a show has at most %1 spotters besides the Board operator, so "
                                  "their hazards never fire. Remove one above.").arg(OutputRuleKeeper::kMaxSpotters));
        m_list->addItem(item);
        m_list->setItemWidget(item, spotterRow(p.id));
        if (p.id == current)
            m_list->setCurrentItem(item);
    }
    if (m_list->currentItem() == nullptr && current == OutputRuleKeeper::kBoardOperator)
        m_list->setCurrentItem(board);
    layoutSpotterRows();
    refreshPhoneBadges();
}

QWidget *HazardSettingsPage::spotterRow(quint32 id)
{
    const bool board = id == OutputRuleKeeper::kBoardOperator;
    const QString who = nameOf(id);
    QWidget *row = new QWidget();
    row->setObjectName(QStringLiteral("hazardSpotterRow%1").arg(id));
    QHBoxLayout *h = new QHBoxLayout(row);
    h->setContentsMargins(8, 3, 8, 3);
    const int nameWidth = row->fontMetrics().averageCharWidth() * 24;
    // The buttons act on this row's spotter: the one picked from then on.
    auto pick = [this, id]() {
        for (int i = 0; i < m_list->count(); ++i)
            if (m_list->item(i)->data(Qt::UserRole).toUInt() == id)
                m_list->setCurrentRow(i);
    };
    QLineEdit *name = nullptr;
    if (board)
    {
        QLabel *l = new QLabel(QStringLiteral("<b>%1</b><br>%2").arg(who.toHtmlEscaped(), tr("this computer's keys")),
                               row);
        l->setFixedWidth(nameWidth);
        h->addWidget(l);
    }
    else
    {
        name = new QLineEdit(who, row);
        name->setObjectName(QStringLiteral("hazardSpotterRowName%1").arg(id));
        name->setAccessibleName(tr("%1's name").arg(who));
        name->setToolTip(tr("Click to rename: their hazards and their phone stay theirs."));
        name->setFrame(false);
        name->setReadOnly(m_readOnly);
        QFont bold = name->font();
        bold.setBold(true);
        name->setFont(bold);
        name->setFixedWidth(nameWidth);
        name->setCursorPosition(0);
        h->addWidget(name);
        connect(name, &QLineEdit::editingFinished, this, [this, id, name]() {
            const QString text = name->text();
            if (text == nameOf(id))
                return;
            // Once the edit is done with (the rows are laid out again); refused, back to the name it had.
            QMetaObject::invokeMethod(this, [this, id, text]() {
                if (text != nameOf(id) && !renameSpotter(id, text))
                    rebuildList();
            }, Qt::QueuedConnection);
        });
    }

    // Their hazards, each with a ✕, and + Hazard for the others.
    QWidget *chips = new QWidget(row);
    FlowLayout *flow = new FlowLayout(chips, 0);
    QMenu *menu = new QMenu(chips);
    int held = 0;
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    for (quint32 fid : k != nullptr ? k->hazards() : QList<quint32>())
    {
        const Fixture *fx = m_doc->fixture(fid);
        if (fx == nullptr)
            continue;
        auto set = [this, fid, id](bool on) {
            QMetaObject::invokeMethod(this, [this, fid, id, on]() { setOnList(fid, id, on); }, Qt::QueuedConnection);
        };
        if (!m_plan.listOf(fid).contains(id))
        {
            connect(menu->addAction(fx->name()), &QAction::triggered, this, [set]() { set(true); });
            continue;
        }
        ++held;
        QToolButton *b = new QToolButton(chips);
        b->setObjectName(QStringLiteral("hazardOfSpotter_%1_%2").arg(id).arg(fid));
        b->setText(tr("⚠ %1  ✕").arg(fx->name()));
        b->setFont(row->font());
        b->setAccessibleName(tr("Take %1 off %2").arg(who, fx->name()));
        b->setToolTip(tr("Click to take %1 off %2.").arg(who, fx->name()));
        b->setStyleSheet(hazardChipStyle());
        b->setEnabled(!m_readOnly);
        connect(b, &QToolButton::clicked, this, [set]() { set(false); });
        flow->addWidget(b);
    }
    if (!menu->isEmpty())
    {
        QToolButton *add = new QToolButton(chips);
        add->setObjectName(QStringLiteral("hazardAddTo%1").arg(id));
        add->setText(tr("+ Hazard"));
        add->setAccessibleName(tr("Give %1 a hazard").arg(who));
        add->setToolTip(tr("Pick a hazard %1 must hold or arm.").arg(who));
        add->setPopupMode(QToolButton::InstantPopup);
        add->setMenu(menu);
        add->setFont(row->font());
        add->setStyleSheet(QString::fromLatin1(kUntickedChip));
        add->setEnabled(!m_readOnly);
        flow->addWidget(add);
    }
    if (held == 0 && menu->isEmpty())
        flow->addWidget(new QLabel(tr("no hazard"), chips));
    h->addWidget(chips, 1);
    if (board)
        return row;

    QLabel *badge = new QLabel(row);
    badge->setObjectName(QStringLiteral("hazardSpotterPhone%1").arg(id));
    badge->setAlignment(Qt::AlignCenter);
    h->addWidget(badge);
    m_phoneBadges.insert(id, badge);
    QPushButton *qr = new QPushButton(tr("QR"), row);
    qr->setObjectName(QStringLiteral("hazardSpotterQr"));
    qr->setAccessibleName(tr("%1's QR").arg(who));
    qr->setToolTip(tr("Show the QR that pairs %1's phone, large enough to scan from here.").arg(who));
    connect(qr, &QPushButton::clicked, this, [this, pick]() {
        pick();
        showQr();
        m_qrBox->show();
        m_qrBox->raise();
        m_qrBox->activateWindow();
    });
    h->addWidget(qr);
    m_qrButtons.insert(id, qr);
    QPushButton *rename = new QPushButton(tr("Rename"), row);
    rename->setObjectName(QStringLiteral("hazardSpotterRename"));
    rename->setAccessibleName(tr("Rename %1").arg(who));
    rename->setToolTip(tr("Rename %1: their hazards and their phone stay theirs.").arg(who));
    rename->setEnabled(!m_readOnly);
    connect(rename, &QPushButton::clicked, this, [pick, name]() {
        pick();
        name->setFocus();
        name->selectAll();
    });
    h->addWidget(rename);
    QPushButton *remove = new QPushButton(tr("Remove"), row);
    remove->setObjectName(QStringLiteral("hazardSpotterRemove"));
    remove->setAccessibleName(tr("Remove %1").arg(who));
    remove->setToolTip(tr("Take %1 out of the show and off every hazard's list. A hazard left with nobody "
                          "never fires.").arg(who));
    remove->setEnabled(!m_readOnly);
    connect(remove, &QPushButton::clicked, this, [this, id]() {
        QMetaObject::invokeMethod(this, [this, id]() { removeSpotter(id); }, Qt::QueuedConnection);
    });
    h->addWidget(remove);
    for (QPushButton *b : { qr, rename, remove })
        b->setAutoDefault(false);
    return row;
}

void HazardSettingsPage::layoutSpotterRows()
{
    // Each row as tall as its hazards need; five in view, more scroll.
    const int width = m_list->viewport()->width();
    int height = 2 * m_list->frameWidth();
    for (int i = 0; i < m_list->count(); ++i)
    {
        const QWidget *row = m_list->itemWidget(m_list->item(i));
        if (row == nullptr || row->layout() == nullptr)
            continue;
        const int h = qMax(row->minimumSizeHint().height(), row->layout()->totalHeightForWidth(width));
        const QSignalBlocker block(m_list);
        m_list->item(i)->setSizeHint(QSize(0, h));
        if (i < 5)
            height += h;
    }
    m_list->doItemsLayout();
    m_list->setFixedHeight(height);
}

void HazardSettingsPage::layoutHazardRows()
{
    // As tall as its hazards, about six; more scroll in their own box.
    if (m_rowsScroll == nullptr || m_rows == nullptr)
        return;
    // -1 while there are no rows
    const int all = qMax(0, m_rows->totalHeightForWidth(m_rowsScroll->viewport()->width()));
    m_rowsScroll->setFixedHeight(qMin(all, m_rowsScroll->fontMetrics().height() * 20));
}

bool HazardSettingsPage::eventFilter(QObject *obj, QEvent *e)
{
    if (m_list != nullptr && obj == m_list->viewport() && e->type() == QEvent::Resize)
    {
        const QResizeEvent *re = static_cast<QResizeEvent *>(e);
        if (re->size().width() != re->oldSize().width())
            QMetaObject::invokeMethod(this, &HazardSettingsPage::layoutSpotterRows, Qt::QueuedConnection);
    }
    if (m_rowsScroll != nullptr && obj == m_rowsScroll->viewport() && e->type() == QEvent::Resize)
    {
        const QResizeEvent *re = static_cast<QResizeEvent *>(e);
        if (re->size().width() != re->oldSize().width())
            QMetaObject::invokeMethod(this, &HazardSettingsPage::layoutHazardRows, Qt::QueuedConnection);
    }
    return QWidget::eventFilter(obj, e);
}

void HazardSettingsPage::refreshPhoneBadges()
{
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    for (auto it = m_phoneBadges.constBegin(); it != m_phoneBadges.constEnd(); ++it)
    {
        const bool here = k != nullptr && k->spotterPhoneHere(it.key());
        it.value()->setText(here ? tr("Phone here") : tr("No phone"));
        QFont f = it.value()->font();
        f.setBold(here);
        it.value()->setFont(f);
        it.value()->setVisible(m_plan.phones);
        m_qrButtons.value(it.key())->setVisible(m_plan.phones);
    }
}

void HazardSettingsPage::rebuildRows()
{
    // A new host each time: the old rows (and their chips) go with it.
    QScrollArea *scroll = findChild<QScrollArea *>(QStringLiteral("hazardRowsScroll"));
    m_chips.clear();
    m_rehearsalChips.clear();
    m_needs.clear();
    m_clearKept.clear();
    m_rowsHost = new QWidget();
    m_rowsHost->setObjectName(QStringLiteral("hazardRows"));
    m_rows = new QGridLayout(m_rowsHost);
    m_rows->setContentsMargins(0, 2, 0, 2);     // the box has margins of its own
    m_rows->setColumnStretch(1, 1);
    m_rows->setColumnMinimumWidth(0, fontMetrics().averageCharWidth() * 24);
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const QList<quint32> hazards = k != nullptr ? k->hazards() : QList<quint32>();
    QList<quint32> everyone { OutputRuleKeeper::kBoardOperator };
    for (const OutputRuleKeeper::Spotter &p : std::as_const(m_plan.people))
        everyone << p.id;
    int row = 0;
    for (quint32 fid : hazards)
    {
        const Fixture *fx = m_doc->fixture(fid);
        if (fx == nullptr)
            continue;
        const bool burst = k->isBurstHazard(fid);
        QWidget *head = new QWidget(m_rowsHost);
        QVBoxLayout *hv = new QVBoxLayout(head);
        hv->setContentsMargins(0, 0, 0, 0);
        QLabel *name = new QLabel(QStringLiteral("<b>⚠ %1</b> · %2").arg(fx->name().toHtmlEscaped(),
                                                                      burst ? tr("Burst") : tr("Running")),
                                  head);
        name->setTextFormat(Qt::RichText);
        hv->addWidget(name);
        using Mode = OutputRuleKeeper::ShowMode;
        using Firing = OutputRuleKeeper::Firing;
        const QList<quint32> list = m_plan.listOf(fid), rehearsal = m_plan.listIn(fid, Mode::Rehearsal);
        const bool own = m_plan.rehearsalLists.contains(fid) || m_ownRehearsal.contains(fid);
        QLabel *needs = new QLabel(head);
        needs->setObjectName(QStringLiteral("hazardNeeds%1").arg(fid));
        needs->setWordWrap(true);
        bool lso = !burst && k->needsLsoFor(fx);
        for (quint32 s : list)
            lso = lso && s == OutputRuleKeeper::kBoardOperator;
        if (list.isEmpty())
        {
            needs->setText(rehearsal.isEmpty() ? tr("NO SPOTTER: never fires, in any mode")
                                               : tr("NO SPOTTER in Operate: never fires there"));
            needs->setStyleSheet(QStringLiteral("color: #c62828; font-weight: bold;"));
        }
        else if (lso)
        {
            needs->setText(tr("It needs a laser safety officer: put a spotter besides the Board operator "
                              "on its list. Never fires until then."));
            needs->setStyleSheet(QStringLiteral("color: #c62828; font-weight: bold;"));
        }
        else
            needs->setText(burst ? tr("Fires while all hold: %1").arg(namesOf(list))
                           : m_plan.mustHold.contains(fid)
                               ? tr("On while all have armed and hold: %1. qlcconsole 0.6 ignores Must Hold and arms once.")
                                     .arg(namesOf(list))
                               : tr("On once all have armed: %1").arg(namesOf(list)));
        // Whether it has been on yet today, for whoever is about to ask.
        needs->setToolTip(k->sentToday()->text(fid));
        /* What it kept of an old show's type row (the one pin): said on its row,
           with the way to let it go (Design only, the PIN when the show has
           one, one undo step). */
        const OutputRuleKeeper::UnitKeep keep = k->unitKeep(fid);
        if (keep.limitMs > 0 || keep.lso)
        {
            QStringList kept;
            if (keep.limitMs > 0)
                kept << tr("a %1 Burst limit").arg(OutputRuleKeeper::limitText(keep.limitMs));
            if (keep.lso)
                kept << tr("an LSO");
            QLabel *keptLine = new QLabel(head);
            keptLine->setObjectName(QStringLiteral("hazardKept%1").arg(fid));
            keptLine->setWordWrap(true);
            keptLine->setTextFormat(Qt::RichText);
            keptLine->setText(tr("Its own limits: %1 (<a href=\"clear\">Clear Kept Protections…</a>)")
                                  .arg(kept.join(tr(" and ")).toHtmlEscaped()));
            keptLine->setTextInteractionFlags(m_readOnly ? Qt::NoTextInteraction : Qt::TextBrowserInteraction);
            connect(keptLine, &QLabel::linkActivated, this, [this, fid]() {
                QMetaObject::invokeMethod(this, [this, fid]() { clearKept(fid); }, Qt::QueuedConnection);
            });
            hv->addWidget(keptLine);
            QToolButton *clear = new QToolButton(head);
            clear->setObjectName(QStringLiteral("hazardClearKept%1").arg(fid));
            clear->setText(tr("Clear Kept Protections…"));
            clear->setToolTip(tr("Let go of %1's own limits (%2): disarms every hazard, asks "
                                 "the show's PIN when it has one, and is one undo step. In Design only.")
                                  .arg(fx->name(), kept.join(tr(" and "))));
            clear->setEnabled(!m_readOnly && m_doc->mode() == Doc::Design);
            connect(clear, &QToolButton::clicked, this, [this, fid]() {
                QMetaObject::invokeMethod(this, [this, fid]() { clearKept(fid); }, Qt::QueuedConnection);
            });
            hv->addWidget(clear, 0, Qt::AlignLeft);
            m_clearKept.insert(fid, clear);
        }
        // An old show's type row still on it (FIX-29 moves it here): its distance and words too.
        OutputRuleKeeper::HazardType old;
        const bool typed = k->hazardTypeOf(fx, &old);
        const double clearance = qMax(fx->hazardClearanceMm(), typed ? old.clearanceMm : 0.0);
        const QString notes = !typed || !fx->hazardNotes().isEmpty() ? fx->hazardNotes() : old.notes;
        const uint limit = burst ? k->effectiveLimitMs(fx) : 0;
        QStringList more;
        if (limit > 0 && keep.limitMs == 0)
            more << tr("cut after %1").arg(OutputRuleKeeper::limitText(limit));
        if (clearance > 0.0)
            more << tr("keep clear %1").arg(MeasurementUnits::formatLength(clearance));
        if (!notes.isEmpty())
            more << notes;
        if (!more.isEmpty())
            needs->setText(needs->text() + QStringLiteral(" · ") + more.join(QStringLiteral(" · ")));
        m_needs.insert(fid, needs);
        m_rows->addWidget(head, row, 0, Qt::AlignVCenter);

        // Everyone in the show, ticked where they are on @p on's list.
        auto chipsFor = [&](Mode mode) {
            const bool forShow = mode == Mode::Operate;
            const QList<quint32> &on = forShow ? list : rehearsal;
            QWidget *chips = new QWidget(m_rowsHost);
            FlowLayout *flow = new FlowLayout(chips, 0);
            for (quint32 s : std::as_const(everyone))
            {
                const QString person = nameOf(s);
                const bool ticked = on.contains(s);
                QToolButton *b = new QToolButton(chips);
                b->setObjectName((forShow ? QStringLiteral("hazardChip_%1_%2")
                                          : QStringLiteral("hazardRehearsalChip_%1_%2")).arg(fid).arg(s));
                b->setCheckable(true);
                b->setChecked(ticked);
                // The word says it, never the colour alone.
                b->setText(ticked ? QStringLiteral("✓ %1").arg(person) : person);
                b->setAccessibleName((forShow ? tr("%1 on %2's list") : tr("%1 on %2's list in Rehearsal"))
                                         .arg(person, fx->name()));
                b->setToolTip(ticked ? tr("%1 must %2 %3. Click to take them off its list.")
                                           .arg(person, burst ? tr("hold") : tr("arm"), fx->name())
                                     : tr("Click: %1 must %2 %3 too.").arg(person, burst ? tr("hold") : tr("arm"),
                                                                           fx->name()));
                b->setFont(m_rowsHost->font());
                b->setStyleSheet(QString::fromLatin1(ticked ? kPersonChip : kUntickedChip));
                b->setEnabled(!m_readOnly);
                connect(b, &QToolButton::toggled, this, [this, fid, s, forShow](bool checked) {
                    // Laid out again once this chip is done with (it is deleted).
                    QMetaObject::invokeMethod(this, [this, fid, s, forShow, checked]() {
                        if (forShow)
                            setOnList(fid, s, checked);
                        else
                            setOnRehearsalList(fid, s, checked);
                    }, Qt::QueuedConnection);
                });
                flow->addWidget(b);
                (forShow ? m_chips : m_rehearsalChips).insert(qMakePair(fid, s), b);
            }
            if (!forShow)
                flow->addWidget(rehearsalButton(fid, tr("Same as Operate"),
                                                tr("Whoever clears %1 in Operate clears it in Rehearsal too.")
                                                    .arg(fx->name()), false));
            return chips;
        };
        // What it starts as in that mode: may it really come out?
        auto firingFor = [&](Mode mode) {
            QComboBox *c = new QComboBox(m_rowsHost);
            const bool forShow = mode == Mode::Operate;
            c->setObjectName((forShow ? QStringLiteral("hazardOperateFiring%1")
                                      : QStringLiteral("hazardRehearsalFiring%1")).arg(fid));
            c->addItems({ tr("Live"), tr("Dry") });
            c->setCurrentIndex(startsAs(fid, mode) == Firing::Dry ? 1 : 0);
            c->setAccessibleName((forShow ? tr("%1 in Operate") : tr("%1 in Rehearsal")).arg(fx->name()));
            c->setToolTip(tr("What %1 starts as in %2. Live: it comes out, once everyone on its list clears it.\n"
                             "Dry: its cue and its spotters work the same and nothing comes out. The Run tab can "
                             "switch it for the moment.").arg(fx->name(), forShow ? tr("Operate") : tr("Rehearsal")));
            c->setFocusPolicy(Qt::StrongFocus);
            c->setEnabled(!m_readOnly);
            connect(c, &QComboBox::activated, this, [this, fid, mode](int index) {
                QMetaObject::invokeMethod(this, [this, fid, mode, index]() {
                    setStartsAs(fid, mode, index == 1 ? Firing::Dry : Firing::Live);
                }, Qt::QueuedConnection);
            });
            return c;
        };
        QVBoxLayout *who = new QVBoxLayout();
        who->setSpacing(2);
        const int modeWidth = fontMetrics().horizontalAdvance(tr("Rehearsal")) + 8;
        for (Mode mode : { Mode::Operate, Mode::Rehearsal })
        {
            const bool forShow = mode == Mode::Operate;
            QHBoxLayout *line = new QHBoxLayout();
            line->setSpacing(8);
            QLabel *word = new QLabel(forShow ? tr("Operate") : tr("Rehearsal"), m_rowsHost);
            word->setFixedWidth(modeWidth);
            line->addWidget(word, 0, Qt::AlignVCenter);
            line->addWidget(firingFor(mode), 0, Qt::AlignVCenter);
            if (forShow || own)
                line->addWidget(chipsFor(mode), 1);
            else
            {
                line->addWidget(new QLabel(tr("Same as Operate"), m_rowsHost), 0, Qt::AlignVCenter);
                line->addWidget(rehearsalButton(fid, tr("Different for Rehearsal…"),
                                                tr("Give %1 a list of its own for Rehearsal.").arg(fx->name()), true),
                                0, Qt::AlignVCenter);
                // One list for both: what it needs is said beside it, a line less a hazard.
                line->addSpacing(8);
                line->addWidget(needs, 1);
            }
            who->addLayout(line);
        }
        if (own)
            who->addWidget(needs);
        // What is odd about a mode, said on the row it is about.
        QStringList wrong, mind;
        if (startsAs(fid, Mode::Operate) == Firing::Dry)
            wrong << tr("DRY RUN in Operate: the audience never sees it.");
        if (rehearsal.isEmpty() && !list.isEmpty())
            wrong << tr("NO SPOTTER in Rehearsal: never fires there.");
        const bool needsLso = !burst && k->needsLsoFor(fx);
        if (needsLso && own && !rehearsal.isEmpty()
            && std::all_of(rehearsal.cbegin(), rehearsal.cend(),
                           [](quint32 s) { return s == OutputRuleKeeper::kBoardOperator; }))
            wrong << tr("It needs a laser safety officer in Rehearsal too: never fires there until then.");
        QList<quint32> spared;
        for (quint32 s : list)
            if (!rehearsal.contains(s))
                spared << s;
        if (!spared.isEmpty() && !rehearsal.isEmpty())
            mind << tr("In Rehearsal it doesn't wait for %1.").arg(namesOf(spared));
        if (burst && startsAs(fid, Mode::Rehearsal) == Firing::Live)
            mind << tr("FIRES FOR REAL in Rehearsal.");
        for (const QStringList &lines : { wrong, mind })
        {
            if (lines.isEmpty())
                continue;
            const bool red = lines == wrong;
            QLabel *l = new QLabel(lines.join(QLatin1Char(' ')), m_rowsHost);
            l->setObjectName((red ? QStringLiteral("hazardModeWrong%1") : QStringLiteral("hazardModeMind%1")).arg(fid));
            l->setWordWrap(true);
            l->setStyleSheet(QStringLiteral("color: %1; font-weight: bold;")
                                 .arg(StateColours::text(red ? StateColours::Risk : StateColours::Warn).name()));
            who->addWidget(l);
        }
        m_rows->addLayout(who, row, 1);
        /* What the spotters do for it: a Burst is always held; anything else is
           armed once, or held as well when the show wants a hand on it. */
        if (!burst)
        {
            QComboBox *must = new QComboBox(m_rowsHost);
            must->setObjectName(QStringLiteral("hazardMustHold%1").arg(fid));
            must->addItems({ tr("Arm Once"), tr("Must Hold") });
            must->setCurrentIndex(m_plan.mustHold.contains(fid) ? 1 : 0);
            must->setAccessibleName(tr("What %1's spotters do").arg(fx->name()));
            must->setToolTip(tr("Arm Once: every spotter arms, then each GO that fires it turns it on.\n"
                                "Must Hold: every spotter arms and holds as the GO goes. Letting go turns it off at "
                                "once, and it stays off until the next GO that fires it."));
            must->setFocusPolicy(Qt::StrongFocus);
            must->setEnabled(!m_readOnly);
            connect(must, &QComboBox::activated, this, [this, fid](int index) {
                QMetaObject::invokeMethod(this, [this, fid, index]() { setMustHold(fid, index == 1); },
                                          Qt::QueuedConnection);
            });
            m_rows->addWidget(must, row, 2, Qt::AlignVCenter);
        }
        ++row;
    }
    m_rows->setRowStretch(row, 1);
    m_noHazards->setVisible(row == 0);
    if (scroll != nullptr)
        scroll->setWidget(m_rowsHost);      // the old host deleted
    if (scroll != nullptr)
        scroll->setVisible(row > 0);
    layoutHazardRows();
}

void HazardSettingsPage::rebuildCues()
{
    m_cues->clear();
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    ShowTreeController *st = m_doc->showTree();
    QStringList problems;
    if (k != nullptr && st != nullptr)
    {
        const QList<quint32> hazards = k->hazards();
        const QSet<quint32> hazardSet(hazards.cbegin(), hazards.cend());
        for (const ShowTree::Production &p : st->productions())
            for (const ShowTree::CueList &l : p.lists)
            {
                if (l.looks || l.isSubCues())
                    continue;
                for (quint32 cueId : st->cuesWithSubCues(l))
                {
                    const ShowTree::CueList *of = st->listOfCue(cueId);
                    const QHash<quint32, QByteArray> levels = st->cueLevels(cueId, hazardSet);
                    QStringList fires;
                    QList<quint32> need;
                    bool never = false;
                    for (quint32 fid : hazards)
                    {
                        const QByteArray v = levels.value(fid);
                        if (!std::any_of(v.cbegin(), v.cend(), [](char ch) { return ch != 0; }))
                            continue;
                        if (const Fixture *fx = m_doc->fixture(fid))
                            fires << fx->name();
                        const QList<quint32> list = m_plan.listOf(fid);
                        never = never || list.isEmpty();
                        for (quint32 s : list)
                            if (!need.contains(s))
                                need << s;
                    }
                    if (fires.isEmpty())
                        continue;
                    // In the show's order: the Board operator, then the people.
                    QList<quint32> ordered;
                    if (need.contains(quint32(OutputRuleKeeper::kBoardOperator)))
                        ordered << quint32(OutputRuleKeeper::kBoardOperator);
                    for (const OutputRuleKeeper::Spotter &sp : std::as_const(m_plan.people))
                        if (need.contains(sp.id))
                            ordered << sp.id;
                    QString text = tr("%1 — %2 — needs %3").arg(st->cueLabel(*of, of->indexOf(cueId)), fires.join(QStringLiteral(", ")),
                                                                ordered.isEmpty() ? tr("nobody") : namesOf(ordered));
                    if (never)
                        text += tr(" (one never fires: no spotter)");
                    QListWidgetItem *item = new QListWidgetItem(text, m_cues);
                    item->setData(Qt::UserRole, cueId);
                }
            }
        for (quint32 fid : hazards)
            if (m_plan.listOf(fid).isEmpty())
            {
                if (const Fixture *fx = m_doc->fixture(fid))
                    problems << tr("%1 has no spotter: it never fires.").arg(fx->name());
            }
    }
    for (int i = OutputRuleKeeper::kMaxSpotters; i < m_plan.people.size(); ++i)
        problems << tr("%1 has no hold (a show has at most %2 spotters): their hazards never fire.")
                        .arg(m_plan.people.at(i).name).arg(OutputRuleKeeper::kMaxSpotters);
    if (m_cues->count() == 0)
    {
        QListWidgetItem *none = new QListWidgetItem(tr("No cue fires a hazard yet."), m_cues);
        none->setFlags(Qt::ItemIsEnabled);
    }
    // As tall as its cues, up to four; more scroll.
    const int cueRow = qMax(m_cues->sizeHintForRow(0), m_cues->fontMetrics().height());
    m_cues->setFixedHeight(cueRow * qBound(1, m_cues->count(), 4) + 2 * m_cues->frameWidth() + 4);
    m_problems->setText(problems.join(QLatin1Char(' ')));
    m_problems->setVisible(!problems.isEmpty());
}

void HazardSettingsPage::updateButtons()
{
    const QListWidgetItem *item = m_list->currentItem();
    const bool person = item != nullptr && item->data(Qt::UserRole).toUInt() != OutputRuleKeeper::kBoardOperator;
    m_add->setEnabled(!m_readOnly && !m_name->text().simplified().isEmpty());
    if (m_newQr != nullptr)
    {
        // No QR can be shown while the crew network cannot be used: nor a new one made to show.
        const ShowWebAccess *web = m_doc->webAccess();
        const bool crewOff = web != nullptr && web->crewNetworkUnusable();
        m_newQr->setEnabled(!m_readOnly && person && m_plan.phones && !crewOff);
        m_newQr->setToolTip(crewOff ? tr("Greyed: %1").arg(web->crewNoQrReason())
                                    : tr("Give the spotter picked a new QR (a lost card): the old one stops working "
                                         "and a phone paired by it is let go."));
        m_newQr->setText(person ? tr("New QR for %1").arg(item->text()) : tr("New QR"));
    }
}

/****************************************************************************
 * What a hazard keeps (hazard workflow H3, the one pin)
 ****************************************************************************/

bool HazardSettingsPage::clearKept(quint32 fixtureId)
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const Fixture *fx = m_doc->fixture(fixtureId);
    if (k == nullptr || fx == nullptr || !fx->hasHazardKeep())
        return false;
    if (m_readOnly || m_doc->mode() != Doc::Design)
    {
        say(tr("Kept protections are cleared in Design only."));
        return false;
    }
    const ShowOperate *op = m_doc->operateSettings();
    if (op != nullptr && op->hasPin()
        && !ShowSettingsDialog::askForPin(this, op->pinHash(),
                                          tr("Enter the PIN to clear %1's own limits.")
                                              .arg(fx->name())))
    {
        say(tr("Not cleared: the PIN was not given."));
        return false;
    }
    if (s_afterPin)
        s_afterPin();
    /* While the PIN was asked, the show may have gone to Operate or the
       unit away: found again, checked again. */
    k = m_doc->outputRuleKeeper();
    fx = m_doc->fixture(fixtureId);
    if (k == nullptr || fx == nullptr || !fx->hasHazardKeep() || m_readOnly || m_doc->mode() != Doc::Design)
    {
        say(tr("Not cleared: the show changed while the PIN was asked (Design only)."));
        return false;
    }
    const std::shared_ptr<OutputRuleKeeper::UnitKeep> was = k->clearUnitKeepTracked(fixtureId);
    if (!was)
        return false;
    /* One undo step: put back as it was (only ever tighter than what it has
       then); the record follows a venue renamed meanwhile. */
    QPointer<Doc> d(m_doc);
    m_lastClearUndo = [d, fixtureId, was]() {
        if (!d.isNull() && d->outputRuleKeeper() != nullptr)
            d->outputRuleKeeper()->restoreUnitKeep(fixtureId, *was);
    };
    if (Monitor *mon = Monitor::instance())
        mon->pushUndoCallback(m_lastClearUndo);
    say(tr("%1 no longer keeps those protections: every hazard was disarmed.").arg(fx->name()));
    rebuildRows();
    return true;
}

bool HazardSettingsPage::undoLastClear()
{
    if (!m_lastClearUndo)
        return false;
    const std::function<void()> undo = m_lastClearUndo;
    m_lastClearUndo = nullptr;
    undo();
    rebuildRows();
    return true;
}
