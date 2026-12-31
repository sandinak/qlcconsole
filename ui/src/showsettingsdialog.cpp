/*
  Q Light Controller Plus
  showsettingsdialog.cpp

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

#include <QLayout>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QDir>
#include <QFormLayout>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QMessageBox>
#include <QKeyEvent>
#include <QLineEdit>
#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QScreen>
#include <QTabWidget>
#include <QScrollArea>
#include <QShortcut>
#include <QPointer>

#include "showsettingsdialog.h"
#include "hazardsettingspage.h"
#include "crewsettingspage.h"
#include "crewcalls.h"
#include "showwebaccess.h"
#include "outputrulekeeper.h"
#include "showtreecontroller.h"
#include "showlevel.h"
#include "teachingsettings.h"
#include "showoperate.h"
#include "doc.h"

QSize ShowSettingsDialog::minimumSizeHint() const
{
    QSize s = QWidget::minimumSizeHint();
    if (layout() != nullptr && s.width() > 0)
        s.setHeight(qMax(s.height(), layout()->totalMinimumHeightForWidth(s.width())));
    return s;
}

ShowSettingsDialog::ShowSettingsDialog(Doc *doc, QWidget *parent, Page page)
    : QDialog(parent)
    , m_doc(doc)
{
    setObjectName(QStringLiteral("showSettingsDialog"));
    setWindowTitle(tr("Hazards & Crew"));
    m_newPinHash = m_doc->operateSettings()->pinHash();

    QVBoxLayout *outer = new QVBoxLayout(this);
    m_tabs = new QTabWidget(this);
    m_tabs->setObjectName(QStringLiteral("showSettingsTabs"));
    outer->addWidget(m_tabs, 1);
    /* Each tab scrolls when the screen is short (a 1024x640 laptop): the
       dialog never grows past it. */
    auto scrolled = [this](QWidget *page, const QString &name) {
        QScrollArea *area = new QScrollArea(m_tabs);
        area->setObjectName(name);
        area->setWidgetResizable(true);
        area->setFrameShape(QFrame::NoFrame);
        area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        area->setWidget(page);
        return area;
    };
    /* Hazard workflow H1 (board Q406 A): the show's spotters and who holds
       each hazard, in one place, per show. */
    m_hazards = new HazardSettingsPage(m_doc);
    /* The phone path (H2): the page asks this dialog's own PIN, so the tick
       can set one there and then (applied with the rest on OK or Apply). */
    m_hazards->setPinProvider([this]() { return !m_newPinHash.isEmpty(); }, [this]() { return changePin(); });
    QScrollArea *hazardsArea = scrolled(m_hazards, QStringLiteral("showSettingsHazardsScroll"));
    m_tabs->addTab(hazardsArea, tr("Hazards"));

    /* Crew calls (docs/design/CREW_CALLS.md): the show's crew stations,
       their phones' QRs and the crew's own PIN, beside the spotters'. */
    m_crew = new CrewSettingsPage(m_doc);
    m_tabs->addTab(scrolled(m_crew, QStringLiteral("showSettingsCrewScroll")), tr("Crew"));

    /* What a phone needs works at once (a station or spotter added, the
       phones tick, New QR, the PINs), each its own step: Undo and Cancel
       take it back. */
    m_hazards->setStepSink([this](const QString &what, const std::function<void()> &undo) {
        addStep(what, undo, true);
    });
    m_crew->setStepSink([this](const QString &what, const std::function<void()> &undo) {
        addStep(what, undo, false);
    });
    // Print Sheets…, on both tabs: a page for every phone user of the show.
    m_hazards->setPrinter([this]() { return printSheets(); });
    m_crew->setPrinter([this]() { return printSheets(); });
    QShortcut *undo = new QShortcut(QKeySequence::Undo, this);
    undo->setObjectName(QStringLiteral("showSettingsUndo"));
    undo->setContext(Qt::WindowShortcut);
    connect(undo, &QShortcut::activated, this, [this]() { undoLastStep(); });
    // Running the show: the Hazards and Crew tabs, to read (they change in Design).
    m_readOnly = m_doc->mode() == Doc::Operate;
    if (m_readOnly)
    {
        m_hazards->setReadOnly(true);
        m_crew->setReadOnly(true);
    }
    m_tabs->setCurrentIndex(page == Hazards ? Hazards : Crew);
    if (page == StageManager)
        m_crew->pickStageManager();
    auto topic = [this]() {
        setProperty("helpTopic", m_tabs->currentIndex() == Crew ? QStringLiteral("show-control.md#crew-calls")
                                                                : QStringLiteral("fixture-manager.md#spotters"));
    };
    connect(m_tabs, &QTabWidget::currentChanged, this, topic);
    topic();

    QDialogButtonBox *btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Apply
                                                      | QDialogButtonBox::Cancel, this);
    // Apply: the rest of the settings in the show, the window kept open (a phone's QR works at once).
    m_apply = btns->button(QDialogButtonBox::Apply);
    m_apply->setObjectName(QStringLiteral("showSettingsApply"));
    m_apply->setToolTip(tr("Apply the settings and keep this window open. Cancel then keeps them."));
    m_apply->setEnabled(!m_readOnly);
    connect(m_apply, &QPushButton::clicked, this, [this]() {
        if (applyAll())
        {
            // Applied: Cancel no longer takes back what came before, and a PIN set here is asked for again.
            m_steps.clear();
            m_pinsSetHere.clear();
            m_hazards->reload();
            m_crew->reload();
        }
    });
    connect(btns, &QDialogButtonBox::accepted, this, &ShowSettingsDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, this, &ShowSettingsDialog::reject);
    outer->addWidget(btns);

    fitToScreen();
}

/** Opens as large as its tallest page needs, and never larger than the
 *  screen it opens on (WindowPlacement then keeps it on that screen). */
void ShowSettingsDialog::fitToScreen()
{
    const QWidget *anchor = parentWidget() != nullptr ? parentWidget()->window() : nullptr;
    const QScreen *on = anchor != nullptr ? anchor->screen() : screen();
    if (on == nullptr)
        return;
    // Room for the title bar, and for the main window to be seen behind it.
    const QSize room = on->availableGeometry().size() - QSize(40, 60);
    const int width = qMin(room.width(), qMax(sizeHint().width(), fontMetrics().averageCharWidth() * 150));
    int page = 0;
    for (int i = 0; i < m_tabs->count(); ++i)
        if (const QScrollArea *area = qobject_cast<const QScrollArea *>(m_tabs->widget(i)))
            if (const QWidget *w = area->widget(); w != nullptr && w->layout() != nullptr)
                page = qMax(page, w->layout()->totalHeightForWidth(width - 60));
    // The tab bar, the buttons and the margins around the page.
    const int around = sizeHint().height() - m_tabs->sizeHint().height() + m_tabs->tabBar()->sizeHint().height() + 24;
    resize(width, qMin(room.height(), qMax(sizeHint().height(), page + around)));
}

static bool s_testMode = false;
static std::function<void(QWidget *, ShowSettingsDialog::Page)> s_opener;

void ShowSettingsDialog::setOpener(const std::function<void(QWidget *, Page)> &opener)
{
    s_opener = opener;
}

ShowSettingsDialog *ShowSettingsDialog::openPage(Doc *doc, QWidget *parent, Page page)
{
    if (s_opener)
    {
        s_opener(parent, page);
        return nullptr;
    }
    ShowSettingsDialog *d = new ShowSettingsDialog(doc, parent, page);
    d->setAttribute(Qt::WA_DeleteOnClose);
    d->show();
    return d;
}

void ShowSettingsDialog::setTestMode(bool on)
{
    s_testMode = on;
    if (!on)
        testAnswers().clear();
}

bool ShowSettingsDialog::testMode()
{
    return s_testMode;
}

QString &ShowSettingsDialog::lastRefusal()
{
    static QString why;
    return why;
}

QStringList &ShowSettingsDialog::testAnswers()
{
    static QStringList answers;
    return answers;
}

bool ShowSettingsDialog::changePin()
{
    /* Changing the show's own PIN asks for it first; one set in this
       dialog doesn't. */
    const QString current = m_doc->operateSettings()->pinHash();
    if (!current.isEmpty() && !m_pinsSetHere.contains(current)
        && !askForPin(this, current, tr("Enter the current PIN to change it.")))
        return !m_newPinHash.isEmpty();
    const QString pin = askNewPin(this);
    if (!pin.isEmpty())
        setPinNow(ShowPin::hash(pin));
    return !m_newPinHash.isEmpty();
}

void ShowSettingsDialog::setPinNow(const QString &hash)
{
    ShowOperate *op = m_doc->operateSettings();
    const QString was = op->pinHash();
    if (m_readOnly || hash == was)
        return;
    /* In the show at once (a phone asks for it there and then; every
       unlocked page locks again), its own step. */
    if (hash.isEmpty())
        op->setPin(QString());
    else
    {
        op->setPinHash(hash);
        m_pinsSetHere << hash;
    }
    m_newPinHash = op->pinHash();
    m_hazards->pinChanged();
    QPointer<ShowSettingsDialog> self(this);
    Doc *doc = m_doc;
    addStep(hash.isEmpty() ? tr("Remove PIN") : tr("Set PIN"), [self, doc, was]() {
        ShowOperate *o = doc->operateSettings();
        const OutputRuleKeeper *k = doc->outputRuleKeeper();
        // Never phones without a PIN: their tick goes first (steps are taken back last first).
        if (was.isEmpty() && k != nullptr && k->spotterPhones())
            return;
        if (was.isEmpty())
            o->setPin(QString());
        else
            o->setPinHash(was);
        if (self)
        {
            self->m_newPinHash = o->pinHash();
            self->m_hazards->pinChanged();
        }
    }, true);
}

void ShowSettingsDialog::addStep(const QString &what, const std::function<void()> &undo, bool phones)
{
    Step st;
    st.what = what;
    st.undo = undo;
    st.phones = phones;
    m_steps << st;
}

QStringList ShowSettingsDialog::liveSteps() const
{
    QStringList out;
    for (const Step &st : m_steps)
        out << st.what;
    return out;
}

bool ShowSettingsDialog::undoLastStep()
{
    if (m_steps.isEmpty())
        return false;
    const Step st = m_steps.takeLast();
    if (st.undo)
        st.undo();
    // Said on the tab in front: ⌘Z is never silent about what it took back.
    const QString said = tr("Undone: %1.").arg(st.what);
    if (m_tabs->currentIndex() == Crew)
        m_crew->notify(said);
    else
        m_hazards->notify(said);
    return true;
}

std::function<void()> ShowSettingsDialog::startWebForPhones(Doc *doc)
{
    ShowWebAccess *web = doc != nullptr ? doc->webAccess() : nullptr;
    if (web == nullptr)
        return std::function<void()>();
    const bool enabled = web->isEnabled(), network = web->network();
    const ShowWebAccess::Reach reach = web->reach();
    /* Only the switches: the show network only whenever this computer is on it, every network only
       while it is not, for testing (board Q437; a show set to the show network only keeps it). Already
       on: phones on never answer from every network while the show network is there (Q437 review). */
    if (!enabled || !network)
        web->turnOnForPhones();
    else if (!web->followPhones())
        return std::function<void()>();
    QPointer<ShowWebAccess> guard(web);
    return [guard, enabled, network, reach]() {
        if (guard == nullptr)
            return;
        guard->setReach(reach);
        guard->setNetwork(network);
        guard->setEnabled(enabled);
    };
}

QList<PhoneQrSheet::Card> ShowSettingsDialog::qrCards() const
{
    QList<PhoneQrSheet::Card> out;
    // What the show has now: its names, each code read through the tab that draws it.
    if (const CrewCalls *crew = m_doc->crewCalls())
        for (const CrewCalls::Station &st : crew->stations())
            if (m_crew->qrLive(st.id))
                out << PhoneQrSheet::Card{ tr("Crew: %1").arg(st.name), m_crew->crewAddress(),
                                           m_crew->stationLink(st.id) };
    // Who calls them all: there whenever a phone can open a page.
    if (const ShowWebAccess *web = m_doc->webAccess(); web != nullptr && web->isEnabled() && web->network())
        out << PhoneQrSheet::Card{ PhoneSheet::stageManager().name, m_crew->callsAddress(), m_crew->callsLink() };
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    if (k != nullptr && k->spotterPhones())
        for (const OutputRuleKeeper::Spotter &p : k->spotterPeople())
            if (m_hazards->qrLive(p.id))
                out << PhoneQrSheet::Card{ tr("Spotter: %1").arg(p.name), m_hazards->spotterAddress(),
                                           m_hazards->spotterLink(p.id) };
    return out;
}

QString ShowSettingsDialog::noQrReason() const
{
    const QList<PhoneQrSheet::Card> cards = qrCards();
    if (cards.isEmpty())
        return tr("Nothing to print yet: add a crew station, tick Spotters use their phones and add a spotter, "
                  "or start web access for the stage manager's view.");
    // A code to an address no phone reaches is a dead card: none is printed.
    for (const PhoneQrSheet::Card &c : cards)
        if (c.link.isEmpty() || c.address.isEmpty())
        {
            // The crew network picked is not on this computer: said as the tabs say it.
            const ShowWebAccess *web = m_doc->webAccess();
            if (web != nullptr && web->crewNetworkUnusable())
                return tr("Not printed: %1").arg(web->crewNoQrReason());
            return tr("Not printed: this computer has no network address a phone can reach, so the codes "
                      "would not work. Join it to the show network, then print.");
        }
    return QString();
}

QString ShowSettingsDialog::printQrCodes()
{
    QString why = noQrReason();
    if (!why.isEmpty())
        return why;
    QList<PhoneQrSheet::Card> cards = qrCards();
    const int phones = int(cards.size());
    // The Wi-Fi's code first, when its name is known: one for everybody.
    const PhoneWifi wifi = PhoneWifi::on(PhoneWifi::networkOf(m_doc->webAccess()));
    if (wifi.isSet())
        cards.prepend(PhoneQrSheet::Card{ tr("Wi-Fi: %1").arg(wifi.name), tr("Join this first"), wifi.code() });
    if (!PhoneQrSheet::print(cards, this, &why))
        return why;
    return tr("Printed %n QR code(s).", "", phones);
}

QList<PhoneSheetPage> ShowSettingsDialog::sheetPages() const
{
    QStringList shows;
    if (const ShowTreeController *st = m_doc->showTree())
        for (const ShowTree::Production &p : st->productions())
            shows << p.name;
    QList<PhoneSheetPage> out;
    QList<PhoneSheet> sheets = PhoneSheet::build(m_doc);
    // After the stations they call, before the spotters.
    const auto spotters = std::find_if(sheets.begin(), sheets.end(),
                                       [](const PhoneSheet &s) { return s.role == PhoneSheet::Spotter; });
    if (const ShowWebAccess *web = m_doc->webAccess(); web != nullptr && web->isEnabled() && web->network())
        sheets.insert(spotters, PhoneSheet::stageManager());
    for (const PhoneSheet &s : std::as_const(sheets))
    {
        if (s.role == PhoneSheet::StageManager)
        {
            out << PhoneSheetPage{ s, shows.join(QStringLiteral(", ")), m_crew->callsAddress(), m_crew->callsLink(),
                                   QString(), PhoneWifi() };
            continue;
        }
        const bool crew = s.role == PhoneSheet::Crew;
        const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
        if (crew ? !m_crew->qrLive(s.id) : !(k->spotterPhones() && m_hazards->qrLive(s.id)))
            continue;
        out << PhoneSheetPage{ s, shows.join(QStringLiteral(", ")),
                               crew ? m_crew->crewAddress() : m_hazards->spotterAddress(),
                               crew ? m_crew->stationLink(s.id) : m_hazards->spotterLink(s.id), QString(),
                               PhoneWifi() };
    }
    return out;
}

QString ShowSettingsDialog::printSheets()
{
    QString why = noQrReason();
    if (!why.isEmpty())
        return why;
    PhoneSheetDialog dlg(m_doc, sheetPages(), m_crew->pinSetHere(), this);
    if (!m_readOnly)
        dlg.setPinSetter([this, &dlg]() {
            const QString pin = askNewPin(&dlg);
            return !pin.isEmpty() && m_crew->setCrewPin(pin) ? pin : QString();
        });
    PhoneSheetDialog::run(&dlg);
    if (dlg.choice() == PhoneSheetDialog::Nothing)
        return QString();
    // The words typed are the show's at once, one step: Undo and Cancel take them back.
    CrewCalls *calls = m_doc->crewCalls();
    const QHash<QString, QString> jobs = m_readOnly ? QHash<QString, QString>() : dlg.changedJobs();
    if (!jobs.isEmpty())
    {
        QHash<QString, QString> was;
        for (auto it = jobs.cbegin(); it != jobs.cend(); ++it)
        {
            was.insert(it.key(), calls->job(it.key()));
            calls->setJob(it.key(), it.value());
        }
        QPointer<CrewCalls> guard(calls);
        addStep(tr("What they do"), [guard, was]() {
            for (auto it = was.cbegin(); guard != nullptr && it != was.cend(); ++it)
                guard->setJob(it.key(), it.value());
        }, false);
    }
    if (dlg.choice() == PhoneSheetDialog::Codes)
        return printQrCodes();
    const QList<PhoneSheetPage> pages = dlg.chosen();
    if (!PhoneSheetPrint::print(pages, this, &why))
        return why;
    const QString said = tr("Printed a sheet for %n phone user(s).", "", int(pages.size()));
    // Cancel would take back the QR codes and the PIN just printed.
    return m_steps.isEmpty() ? said : said + QLatin1Char(' ') + tr("Press OK to keep what is on them: Cancel takes it back.");
}

void ShowSettingsDialog::accept()
{
    if (m_readOnly || applyAll())
    {
        m_steps.clear();
        QDialog::accept();
    }
}

void ShowSettingsDialog::keyPressEvent(QKeyEvent *e)
{
    /* Return in a text box comes here after the box has had it (a new
       spotter's name is added by then), and QDialog would press OK: the
       window closed on a name just typed, or one refused, its reason
       unread (the owner, 2026-12-23). */
    if ((e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter)
        && qobject_cast<QPushButton *>(focusWidget()) == nullptr)
    {
        e->accept();
        return;
    }
    QDialog::keyPressEvent(e);
}

void ShowSettingsDialog::reject()
{
    /* Cancel: every change that worked at once, taken back last first. A
       phone that paired meanwhile is let go (a spotter's here; a crew
       phone's pairing ends with its station or its QR). */
    bool phones = false;
    /* The show went to Operate meanwhile (remote show control): the changes
       stay, nothing is disarmed mid-show. */
    if (m_doc->mode() == Doc::Operate)
        m_steps.clear();
    while (!m_readOnly && !m_steps.isEmpty())
    {
        phones = phones || m_steps.last().phones;
        undoLastStep();
    }
    if (phones)
        if (OutputRuleKeeper *k = m_doc->outputRuleKeeper())
            k->letGoOfPhones(tr("Hazards & Crew was cancelled"));
    QDialog::reject();
}

bool ShowSettingsDialog::applyAll()
{
    ShowOperate *op = m_doc->operateSettings();

    /* Opened while the show ran: to read -- it applies nothing, even if the
       show went back to Design meanwhile. */
    if (m_readOnly)
        return true;

    /* The spotters (H1), before anything else is set: a change of who holds what disarms every
       hazard (OutputRuleKeeper::setSpotterPlan()); refused, it is said and
       the dialog stays open. */
    if (m_hazards != nullptr && m_hazards->changed())
    {
        OutputRuleKeeper *k = m_doc->outputRuleKeeper();
        QString why;
        /* The phones need a PIN (H2): refused without one, never just
           warned. A PIN set in this window goes first, so the plan sees it;
           one taken off while the phones stay on is refused. */
        if (m_hazards->plan().phones && m_newPinHash.isEmpty())
        {
            m_tabs->setCurrentIndex(Hazards);
            why = tr("Spotters use their phones needs a PIN: set one first. Without it no phone can hold.");
            if (!s_testMode)
                QMessageBox::warning(this, tr("Hazards & Crew"), why);
            else
                lastRefusal() = why;
            return false;
        }
        /* All or nothing (independent review): a plan the keeper would
           refuse is refused before the PIN changes -- a PIN change lets go
           of every phone's hold and arm (WebAccessSpotter). */
        if (k != nullptr)
            why = k->spotterPlanProblem(m_hazards->plan(), !m_newPinHash.isEmpty());
        const QString oldPinHash = op->pinHash();
        if (why.isEmpty() && m_newPinHash != oldPinHash && !m_newPinHash.isEmpty())
            op->setPinHash(m_newPinHash);
        if (!why.isEmpty() || (k != nullptr && !k->setSpotterPlan(m_hazards->plan(), &why)))
        {
            // Refused after all: the PIN as it was.
            if (op->pinHash() != oldPinHash)
            {
                if (oldPinHash.isEmpty())
                    op->setPin(QString());
                else
                    op->setPinHash(oldPinHash);
            }
            m_tabs->setCurrentIndex(Hazards);
            if (!s_testMode)
                QMessageBox::warning(this, tr("Hazards & Crew"), why);
            else
                lastRefusal() = why;
            return false;
        }
        // What each starts as, once the lists it goes with are in.
        m_hazards->applyStartsAs();
    }

    if (m_newPinHash != op->pinHash())
    {
        if (m_newPinHash.isEmpty())
            op->setPin(QString());
        else
            op->setPinHash(m_newPinHash);
    }
    m_hazards->pinChanged();
    // The crew stations (no PIN is needed to name them: a phone sees nothing until one is set).
    m_crew->apply();
    /* Phones on never answer from every network while the show network is there: an All networks
       chosen since moves to the show network when there, said in the footer (Q437 review). */
    if (ShowWebAccess *web = m_doc->webAccess())
        web->followPhones();
    return true;
}

HandoutOptions &ShowSettingsDialog::testHandout()
{
    static HandoutOptions options;
    return options;
}

bool ShowSettingsDialog::changeShowPin(Doc *doc, QWidget *parent, QStringList *setHere)
{
    ShowOperate *op = doc->operateSettings();
    const QString current = op->pinHash();
    if (!current.isEmpty() && !(setHere != nullptr && setHere->contains(current))
        && !askForPin(parent, current, tr("Enter the current PIN to change it.")))
        return false;
    const QString pin = askNewPin(parent);
    if (pin.isEmpty())
        return false;
    op->setPinHash(ShowPin::hash(pin));
    if (setHere != nullptr)
        *setHere << op->pinHash();
    return true;
}

bool ShowSettingsDialog::removeShowPin(Doc *doc, QWidget *parent, const QStringList &setHere, QString *why)
{
    ShowOperate *op = doc->operateSettings();
    /* The phones need a PIN: it stays while they are on. */
    const OutputRuleKeeper *k = doc->outputRuleKeeper();
    if (k != nullptr && k->spotterPhones())
    {
        if (why != nullptr)
            *why = tr("Spotters use their phones needs a PIN: untick it first (Settings ▸ Hazards ▸ Edit…).");
        return false;
    }
    const QString current = op->pinHash();
    if (current.isEmpty())
        return false;
    if (!setHere.contains(current) && !askForPin(parent, current, tr("Enter the current PIN to remove it.")))
        return false;
    op->setPin(QString());
    return true;
}

bool ShowSettingsDialog::setTeachingFlag(Doc *doc, QWidget *parent, TeachingFlag flag, bool on)
{
    ShowOperate *op = doc->operateSettings();
    TeachingSettings *teach = doc->teachingSettings();
    bool was = false;
    // What the PIN is asked for; loosening a hold asks, holding more does not.
    QString why;
    switch (flag)
    {
        case TeachingFlag::TeachingOn:
            was = teach->enabled();
            if (!on)
                why = tr("Enter the PIN to turn Teaching mode off.");
            break;
        case TeachingFlag::AllowOutput:
            was = teach->allowOutput();
            if (on)
                why = tr("Enter the PIN to let real output through.");
            break;
        case TeachingFlag::AllowShowControl:
            was = teach->allowShowControl();
            if (on)
                why = tr("Enter the PIN to change what Teaching holds.");
            break;
        case TeachingFlag::HoldInBlind:
            was = teach->holdShowControlInBlind();
            if (!on)
                why = tr("Enter the PIN to change what Teaching holds.");
            break;
        case TeachingFlag::TipsForStudents:
            // The instructor's either way.
            was = teach->tipsForStudents();
            why = tr("Enter the PIN to change what Teaching holds.");
            break;
    }
    if (on == was || (flag != TeachingFlag::TeachingOn && !teach->enabled()))
        return false;
    if (!why.isEmpty() && op->hasPin() && !askForPin(parent, op->pinHash(), why))
        return false;
    switch (flag)
    {
        case TeachingFlag::TeachingOn:
            teach->setEnabled(on);
            /* On sets the show to the Student level (Q341): the PIN then
               opens the others. Off: the level on screen (a PIN-unlocked
               session pick included) becomes the show's, so Save writes what
               the window shows. */
            ShowLevel::instance()->setLevel(on ? ShowLevel::Student : ShowLevel::instance()->chosenLevel());
            if (!on)
            {
                teach->setAllowOutput(false);
                teach->setAllowShowControl(false);
                teach->setHoldShowControlInBlind(false);
                teach->setTipsForStudents(false);
            }
            break;
        case TeachingFlag::AllowOutput:
            teach->setAllowOutput(on);
            break;
        case TeachingFlag::AllowShowControl:
            teach->setAllowShowControl(on);
            break;
        case TeachingFlag::HoldInBlind:
            teach->setHoldShowControlInBlind(on);
            break;
        case TeachingFlag::TipsForStudents:
            teach->setTipsForStudents(on);
            break;
    }
    return true;
}

bool ShowSettingsDialog::confirmResetToHandout(Doc *doc, QWidget *parent)
{
    const ShowOperate *op = doc->operateSettings();
    if (op->hasPin()
        && !askForPin(parent, op->pinHash(), tr("Enter the PIN to put the show back to its handout.")))
        return false;
    return s_testMode
        || QMessageBox::question(parent, tr("Reset to Handout"),
               tr("Put this show back to the way the handout was made? Everything changed since "
                  "then is replaced: the patch, looks, cues and the Virtual Console. The file on "
                  "disk is not touched until you save."),
               QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) == QMessageBox::Yes;
}

int &ShowSettingsDialog::patchQuestions()
{
    static int count = 0;
    return count;
}

bool ShowSettingsDialog::unlockPatch(Doc *doc, QWidget *parent)
{
    ShowOperate *op = doc != nullptr ? doc->operateSettings() : nullptr;
    if (op == nullptr || !op->lockPatch())
        return true;
    if (op->hasPin()
        && !askForPin(parent, op->pinHash(), tr("Enter the PIN to unlock the show's connections and fixtures.")))
        return false;
    op->setLockPatch(false);
    return true;
}

bool ShowSettingsDialog::confirmPatchUnlock(Doc *doc, QWidget *parent, const QString &what)
{
    if (doc == nullptr || doc->operateSettings() == nullptr || !doc->operateSettings()->lockPatch())
        return true;
    if (s_testMode)
    {
        patchQuestions()++;
        QStringList &answers = testAnswers();
        return !answers.isEmpty() && answers.takeFirst() == QLatin1String("yes") && unlockPatch(doc, parent);
    }
    QMessageBox box(QMessageBox::Question, tr("Connections and fixtures are locked"),
                    tr("This show's connections and fixtures are locked, so they don't change by mistake.\n\n"
                       "%1? They stay unlocked until you lock them again.").arg(what),
                    QMessageBox::Yes | QMessageBox::Cancel, parent);
    box.setObjectName(QStringLiteral("patchLockedBox"));
    box.setDefaultButton(QMessageBox::Cancel);
    box.button(QMessageBox::Yes)->setText(tr("Unlock and Change"));
    return box.exec() == QMessageBox::Yes && unlockPatch(doc, parent);
}

bool ShowSettingsDialog::confirmPatchChange(Doc *doc, QWidget *parent, const QString &what)
{
    // Locked: unlocking it for this is the answer, a Teaching show's too.
    if (doc != nullptr && doc->operateSettings() != nullptr && doc->operateSettings()->lockPatch())
        return confirmPatchUnlock(doc, parent, what);
    if (doc == nullptr || doc->teachingSettings() == nullptr || !doc->teachingSettings()->enabled())
        return true;
    if (s_testMode)
    {
        patchQuestions()++;
        QStringList &answers = testAnswers();
        return !answers.isEmpty() && answers.takeFirst() == QLatin1String("yes");
    }
    QMessageBox box(QMessageBox::Question, tr("Teaching show"),
                    tr("This is a Teaching show, and its patch is part of the lesson.\n\n"
                       "%1?").arg(what),
                    QMessageBox::Yes | QMessageBox::Cancel, parent);
    box.setObjectName(QStringLiteral("teachingPatchBox"));
    box.setDefaultButton(QMessageBox::Cancel);
    box.button(QMessageBox::Yes)->setText(tr("Change the Patch"));
    return box.exec() == QMessageBox::Yes;
}

/* One modal question with a hidden line edit: the text, or empty on Cancel. */
static QString askHidden(QWidget *parent, const QString &title, const QString &label)
{
    if (s_testMode)
    {
        QStringList &answers = ShowSettingsDialog::testAnswers();
        return answers.isEmpty() ? QString() : answers.takeFirst();
    }

    QDialog d(parent);
    d.setWindowTitle(title);
    QVBoxLayout *vl = new QVBoxLayout(&d);
    QLabel *l = new QLabel(label, &d);
    l->setWordWrap(true);
    vl->addWidget(l);
    QLineEdit *edit = new QLineEdit(&d);
    edit->setObjectName(QStringLiteral("pinEdit"));
    edit->setEchoMode(QLineEdit::Password);
    edit->setMaxLength(8);
    edit->setInputMethodHints(Qt::ImhDigitsOnly | Qt::ImhSensitiveData);
    vl->addWidget(edit);
    QDialogButtonBox *btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    QObject::connect(btns, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    QObject::connect(btns, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    vl->addWidget(btns);
    if (d.exec() != QDialog::Accepted)
        return QString();
    return edit->text();
}

QString ShowSettingsDialog::askNewPin(QWidget *parent)
{
    QString why;
    for (;;)
    {
        const QString pin = askHidden(parent, tr("Set PIN"),
                                      why + tr("A PIN of 4 to 8 digits:"));
        if (pin.isEmpty())
            return QString();
        if (!ShowPin::isValid(pin))
        {
            why = tr("That isn't 4 to 8 digits. ");
            continue;
        }
        const QString again = askHidden(parent, tr("Set PIN"), tr("The same PIN again:"));
        if (again.isEmpty())
            return QString();
        if (again != pin)
        {
            why = tr("The two didn't match. ");
            continue;
        }
        return pin;
    }
}

bool ShowSettingsDialog::askForPin(QWidget *parent, const QString &hash, const QString &why)
{
    const QString pin = askHidden(parent, tr("PIN"), why);
    if (pin.isEmpty())
        return false;
    if (ShowPin::verify(pin, hash))
        return true;
    if (!s_testMode)
        QMessageBox::warning(parent, tr("PIN"), tr("That isn't the PIN."));
    return false;
}

bool ShowSettingsDialog::setPhoneGo(Doc *doc, QWidget *parent, bool on)
{
    if (doc == nullptr)
        return false;
    ShowOperate *op = doc->operateSettings();
    if (op->remoteGo() == on)
        return true;
    // Running the show: a GO from a phone needs whoever holds the PIN.
    if (on && doc->mode() == Doc::Operate && op->hasPin()
        && !askForPin(parent, op->pinHash(), tr("Enter the show's PIN to allow GO from the phone Run page.")))
        return false;
    op->setRemoteGo(on);
    return true;
}

bool ShowSettingsDialog::askHandoutOptions(Doc *doc, QWidget *parent, HandoutOptions *out)
{
    if (s_testMode)
    {
        *out = testHandout();
        return !out->path.isEmpty();
    }

    TeachingSettings *teach = doc->teachingSettings();
    QDialog d(parent);
    d.setObjectName(QStringLiteral("studentHandoutDialog"));
    d.setWindowTitle(tr("Make Student Handout"));
    d.setProperty("helpTopic", QStringLiteral("teaching.md#make-student-handout"));
    QVBoxLayout *vl = new QVBoxLayout(&d);
    QLabel *intro = new QLabel(tr("A copy of this show for students, with Teaching mode on. "
                                  "This show is left as it is."), &d);
    intro->setWordWrap(true);
    vl->addWidget(intro);

    QString hash = doc->operateSettings()->pinHash();
    QHBoxLayout *fileRow = new QHBoxLayout();
    QLineEdit *path = new QLineEdit(&d);
    path->setObjectName(QStringLiteral("handoutPath"));
    const QString cur = doc->workspacePath();
    path->setText(QDir(cur.isEmpty() ? QDir::homePath() : cur).absoluteFilePath(tr("Handout.qlcc")));
    fileRow->addWidget(new QLabel(tr("Save as:"), &d));
    fileRow->addWidget(path, 1);
    QPushButton *browse = new QPushButton(tr("Browse…"), &d);
    QObject::connect(browse, &QPushButton::clicked, &d, [&]() {
        const QString f = QFileDialog::getSaveFileName(&d, tr("Make Student Handout"), path->text(),
                                                       tr("Show with its files (*.qlcc)"));
        if (!f.isEmpty())
            path->setText(f);
    });
    fileRow->addWidget(browse);
    vl->addLayout(fileRow);

    QHBoxLayout *pinRow = new QHBoxLayout();
    QLabel *pinText = new QLabel(&d);
    pinRow->addWidget(pinText, 1);
    QPushButton *setPin = new QPushButton(tr("Set PIN…"), &d);
    QPushButton *noPin = new QPushButton(tr("No PIN"), &d);
    auto showPin = [&]() {
        pinText->setText(hash.isEmpty() ? tr("The copy has no PIN: students can switch Teaching mode off.")
                                        : tr("The copy has a PIN: Teaching mode stays on without it."));
    };
    QObject::connect(setPin, &QPushButton::clicked, &d, [&]() {
        const QString pin = askNewPin(&d);
        if (!pin.isEmpty())
            hash = ShowPin::hash(pin);
        showPin();
    });
    QObject::connect(noPin, &QPushButton::clicked, &d, [&]() { hash.clear(); showPin(); });
    pinRow->addWidget(setPin);
    pinRow->addWidget(noPin);
    vl->addLayout(pinRow);
    showPin();

    QCheckBox *practice = new QCheckBox(tr("Leave out practice venues and their answer key"), &d);
    practice->setChecked(true);
    QCheckBox *names = new QCheckBox(tr("Blank the “checked by” names"), &d);
    names->setChecked(true);
    QCheckBox *hold = new QCheckBox(tr("Hold real network output in the copy"), &d);
    hold->setChecked(true);
    vl->addWidget(practice);
    vl->addWidget(names);
    vl->addWidget(hold);
    QFormLayout *lf = new QFormLayout();
    QLineEdit *lesson = new QLineEdit(teach->lesson(), &d);
    QLineEdit *link = new QLineEdit(teach->link(), &d);
    lf->addRow(tr("Lesson:"), lesson);
    lf->addRow(tr("Handout link:"), link);
    /* The copy's level (Q341): Student, unless the lesson needs more (the
       course's Level 3 handouts are Standard). Going up needs the PIN. */
    QComboBox *level = new QComboBox(&d);
    level->setObjectName(QStringLiteral("handoutLevel"));
    for (int l = ShowLevel::Student; l <= ShowLevel::Advanced; ++l)
        level->addItem(ShowLevel::name(ShowLevel::Level(l)), l);
    level->setCurrentIndex(0);
    level->setToolTip(tr("What the copy shows when it opens: Student for course Levels 0 to 2, "
                         "Standard for Level 3. The PIN opens the others."));
    lf->addRow(tr("Level:"), level);
    vl->addLayout(lf);

    QDialogButtonBox *btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    QObject::connect(btns, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    QObject::connect(btns, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    vl->addWidget(btns);
    if (d.exec() != QDialog::Accepted || path->text().trimmed().isEmpty())
        return false;

    out->path = path->text().trimmed();
    out->pinHash = hash;
    out->dropPractice = practice->isChecked();
    out->dropNames = names->isChecked();
    out->holdOutput = hold->isChecked();
    out->lesson = lesson->text().trimmed();
    out->link = link->text().trimmed();
    out->level = level->currentData().toInt();
    return true;
}
