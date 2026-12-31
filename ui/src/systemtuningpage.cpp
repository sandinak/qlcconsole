/*
  Q Light Controller Plus - qlcconsole
  systemtuningpage.cpp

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

#include <QGuiApplication>
#include <QPlainTextEdit>
#include <QTreeWidget>
#include <QHeaderView>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QGroupBox>
#include <QCheckBox>
#include <QComboBox>
#include <QClipboard>
#include <QLabel>
#include <QLocale>
#include <QTimer>

#include "systemtuningpage.h"
#include "systemprobe.h"

namespace
{
/** Settings ▸ Performance's own settings apply at once: the hold and the
 *  footer follow */
void applyTuning()
{
    if (SystemTuning::instance() != nullptr)
        SystemTuning::instance()->apply();
}
}

SystemTuningPage::SystemTuningPage(Doc *doc, QWidget *parent, FirstLook look)
    : SettingsPage(parent)
    , m_doc(doc)
{
    setObjectName(QStringLiteral("settingsPerformance"));
    setProperty("helpTopic", QStringLiteral("system-tuning.md"));
    m_probe = [this]() {
        /* In Operate only the light look: the full one starts processes */
        SystemTuning::Probe p = SystemTuning::probeDoc(m_doc);
        SystemTuning::probeHost(&p, m_doc->mode() != Doc::Operate);
        if (SystemTuning::instance() != nullptr)
            SystemTuning::instance()->rememberLook(&p);
        return p;
    };

    // First what is wrong here, then what can be set.
    addCheckSection();
    addSection(tr("During Operate"), QStringLiteral("tuningOperate"));
#if defined(Q_OS_MACOS)
    const QString speed = tr("Run at full speed (no App Nap, no idle sleep)");
#else
    const QString speed = tr("Run at full speed (no power throttling, no idle sleep)");
#endif
    m_fullSpeed = addCheck(QStringLiteral("tuningFullSpeed"), speed,
        tr("Keeps the system from slowing the app down, or going to sleep, while a show runs."),
        &SystemTuning::fullSpeedInOperate,
        [](bool on) { SystemTuning::setFullSpeedInOperate(on); applyTuning(); }, true);
    m_display = addCheck(QStringLiteral("tuningDisplay"), tr("Keep the display awake"),
        tr("The screen doesn't dim or lock while a show runs, so the operator is never left typing a password."),
        &SystemTuning::keepDisplayAwakeInOperate,
        [](bool on) { SystemTuning::setKeepDisplayAwakeInOperate(on); applyTuning(); }, true);
    m_warn = addCheck(QStringLiteral("tuningWarn"),
        tr("Say in Show Status when something the check marks important is off"),
        tr("So you hear about it before the show, not during it."), &SystemTuning::warnInOperate,
        [](bool on) { SystemTuning::setWarnInOperate(on); applyTuning(); }, true);
    showWhatCanBeHeld(SystemProbe::canHoldFullSpeed());

    addOutputSection();
    addEngineSection();

    /* The full-speed item follows the box */
    connect(m_fullSpeed, &QCheckBox::toggled, this, &SystemTuningPage::showFound);
    connect(m_display, &QCheckBox::toggled, this, &SystemTuningPage::showFound);

    if (look == LookNow)
        checkAgain();
}

void SystemTuningPage::addCheckSection()
{
    QGroupBox *check = addSection(tr("System Check"), QStringLiteral("tuningCheck"));
    addNote(tr("What helps every DMX frame leave on time (50 a second), and what could get in the way during a "
               "show. Point at a line for the reason, and for the fix when there is one. The app changes nothing "
               "here that needs an administrator: copy the command, or follow the steps."));

    m_tree = new QTreeWidget(check);
    m_tree->setObjectName(QStringLiteral("tuningItems"));
    m_tree->setRootIsDecorated(false);
    m_tree->setHeaderLabels(QStringList() << tr("Status") << tr("Item") << tr("Now"));
    m_tree->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_tree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    // The page scrolls, not the list in it: every line shows (showFound()).
    m_tree->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    addRow(QString(), QString(), m_tree);
    addSearchWords(m_tree, tr("mains power battery Wi-Fi temperature screen sleep lock backups Time Machine "
                              "updates memory disk network permission timer processor"));

    /* What the selected line is about, and the fix: all one row */
    QWidget *details = new QWidget(check);
    details->setObjectName(QStringLiteral("tuningDetails"));
    QVBoxLayout *lines = new QVBoxLayout(details);
    lines->setContentsMargins(0, 0, 0, 0);
    m_what = new QLabel(details);
    m_what->setObjectName(QStringLiteral("tuningWhat"));
    m_what->setWordWrap(true);
    lines->addWidget(m_what);
    m_howTo = new QLabel(details);
    m_howTo->setObjectName(QStringLiteral("tuningHowTo"));
    m_howTo->setWordWrap(true);
    m_howTo->setTextInteractionFlags(Qt::TextSelectableByMouse);
    lines->addWidget(m_howTo);

    QHBoxLayout *cmdRow = new QHBoxLayout();
    m_command = new QPlainTextEdit(details);
    m_command->setObjectName(QStringLiteral("tuningCommand"));
    m_command->setReadOnly(true);
    m_command->setMaximumHeight(m_command->fontMetrics().lineSpacing() * 4);
    m_copy = new QPushButton(tr("Copy"), details);
    m_copy->setObjectName(QStringLiteral("tuningCopy"));
    m_copy->setToolTip(tr("Copy the command, to paste in a terminal"));
    m_copy->setAutoDefault(false);
    cmdRow->addWidget(m_command, 1);
    cmdRow->addWidget(m_copy, 0, Qt::AlignTop);
    lines->addLayout(cmdRow);

    QHBoxLayout *againRow = new QHBoxLayout();
    QPushButton *again = new QPushButton(tr("Check Again"), details);
    again->setObjectName(QStringLiteral("tuningCheckAgain"));
    again->setAutoDefault(false);
    againRow->addWidget(again, 0, Qt::AlignTop);
    m_fullCheck = new QLabel(details);
    m_fullCheck->setObjectName(QStringLiteral("tuningFullCheck"));
    m_fullCheck->setWordWrap(true);
    againRow->addWidget(m_fullCheck, 1);
    lines->addLayout(againRow);
    addRow(QString(), QString(), details);

    connect(m_tree, &QTreeWidget::currentItemChanged, this, [this]() { showSelected(); });
    connect(m_copy, &QPushButton::clicked, this, &SystemTuningPage::copyCommand);
    connect(again, &QPushButton::clicked, this, &SystemTuningPage::checkAgain);
}

void SystemTuningPage::addOutputSection()
{
    addSection(tr("DMX Output"), QStringLiteral("tuningOutput"));
    /* How the universe threads are scheduled: this computer's, saved here */
    const Universe::ThreadPriority def = Universe::defaultThreadPriority();
    Choices threads;
    for (Universe::ThreadPriority pr : { Universe::PriorityStandard, Universe::PriorityResponsive,
                                         Universe::PriorityRealtime })
    {
        if (!Universe::threadPrioritySupported(pr))
            continue;
        const QString text = SystemTuning::universeThreadsText(pr);
        threads << qMakePair(pr == def ? tr("%1 (default)").arg(text) : text, QVariant(int(pr)));
    }
    QString tip = tr("How the system schedules the threads that compute and send each universe. Real-time keeps "
                     "frames on time on a busy computer, for a little more CPU. Standard: ordinary threads.");
#if defined(Q_OS_MACOS)
    /* A thread that has been real-time can't take a QoS class again */
    tip += QLatin1Char(' ') + tr("From Real-time to Responsive takes effect after a restart.");
#endif
    m_universeThreads = addChoice(QStringLiteral("tuningUniverseThreads"), tr("Universe threads"), tip, threads,
        []() { return QVariant(int(SystemTuning::universeThreads())); },
        [](const QVariant &pr) {
            SystemTuning::setUniverseThreads(Universe::ThreadPriority(pr.toInt()));
            applyTuning();
        }, QVariant(int(def)));
    if (Universe::threadPriorityOverridden())
    {
        m_universeThreads->setEnabled(false);
        setTip(m_universeThreads, tr("Set for this run by QLC_UNIVERSE_SCHED, which overrides it."));
    }
    m_universeThreadsNote = addNote(QString(), QStringLiteral("tuningUniverseThreadsNote"));
    setAvailable(m_universeThreadsNote, false);
    if (m_universeThreads->count() <= 1)
        setAvailable(m_universeThreads, false);
}

void SystemTuningPage::addEngineSection()
{
    /* The engine's timing: what the frame rate and the timer thread are
       here, and the diagnostics to paste in a report. The frame rate and
       the priority apply from the app's next start: the engine's frame
       never changes mid-run. */
    addSection(tr("Engine"), QStringLiteral("settingsEngine"),
               QStringLiteral("system-tuning.md#the-engine-advanced-level"));
    Choices rates;
    const uint saved = MasterTimer::savedFrameRate();
    bool offered = false;
    for (uint hz : MasterTimer::offeredFrameRates())
    {
        offered = offered || hz == saved;
        rates << qMakePair(hz == 50 ? tr("%1 frames a second (standard)").arg(hz)
                                    : tr("%1 frames a second").arg(hz), QVariant(hz));
    }
    if (!offered)       // set by hand, or the stress tool
        rates << qMakePair(tr("%1 frames a second").arg(saved), QVariant(saved));
    m_frameRate = addChoice(QStringLiteral("settingsFrameRate"), tr("Frame rate"),
        tr("How often the engine works out and sends every universe. More frames make fast effects and fades "
           "smoother and cost more of the computer in proportion (100 is twice 50's work); fewer suit a slow "
           "computer or slow DMX interfaces. From the next start."), rates,
        []() { return QVariant(MasterTimer::savedFrameRate()); },
        [](const QVariant &hz) {
            if (hz.toUInt() != MasterTimer::savedFrameRate())
                MasterTimer::setSavedFrameRate(hz.toUInt());
        }, QVariant(50u));
    m_timerPriority = addChoice(QStringLiteral("settingsTimerPriority"), tr("Output thread priority"),
        tr("Real-time: the thread that sends every frame runs ahead of everything else, so frames leave on time "
           "on a busy computer. Normal: it waits its turn like any program (for a computer shared with audio "
           "software that needs it more). From the next start."),
        { { tr("Real-time (recommended)"), true }, { tr("Normal"), false } },
        []() { return QVariant(MasterTimer::realtimeWanted()); },
        [](const QVariant &rt) {
            if (rt.toBool() != MasterTimer::realtimeWanted())
                MasterTimer::setRealtimeWanted(rt.toBool());
        }, true);

    QPushButton *diag = addButton(QStringLiteral("settingsCopyDiagnostics"), tr("Engine diagnostics"),
        tr("Copy"), tr("Copies the engine's frame rate, its timer's scheduling, a frame's cost, late "
                       "and dropped frames and each universe's outputs, to paste in a report."),
        [this]() {
            QGuiApplication::clipboard()->setText(SystemTuning::engineDiagnostics(m_doc));
            QPushButton *button = findChild<QPushButton *>(QStringLiteral("settingsCopyDiagnostics"));
            button->setText(tr("Copied"));
            QTimer::singleShot(1500, button, [button]() { button->setText(tr("Copy")); });
        });
    Q_UNUSED(diag)
    addNote(tr("The frame rate and the output thread's priority apply the next time the app starts."));
}

void SystemTuningPage::setProbe(const std::function<SystemTuning::Probe()> &probeFn)
{
    m_probe = probeFn;
    checkAgain();
}

void SystemTuningPage::showEvent(QShowEvent *e)
{
    SettingsPage::showEvent(e);
    if (!m_looked)
        checkAgain();
}

void SystemTuningPage::checkAgain()
{
    m_looked = true;
    m_found = m_probe();
    showWhatCanBeHeld(m_found.fullSpeedSupported);
    showFound();
    /* Say why screen lock, backups and programs may be a minute old */
    const QDateTime last = SystemTuning::lastFullCheck();
    m_fullCheck->setText(last.isValid()
        ? tr("Screen lock, backups and other programs are checked only outside Operate (last at %1).")
              .arg(QLocale().toString(last.time(), QLocale::ShortFormat))
        : tr("Screen lock, backups and other programs are checked only outside Operate."));
}

void SystemTuningPage::showWhatCanBeHeld(bool canHold)
{
    for (QCheckBox *box : { m_fullSpeed, m_display })
    {
        box->setEnabled(canHold);
        setTip(box, canHold ? QString() : tr("This system has nothing for the app to hold: see the list below."));
    }
}

void SystemTuningPage::showFound()
{
    if (!m_looked)
        return;
    SystemTuning::Probe p = m_found;
    p.fullSpeedInOperate = m_fullSpeed->isChecked();
    p.keepDisplayAwake = m_display->isChecked();
    m_items = SystemTuning::check(p);
    setAvailable(m_universeThreadsNote, p.universesPastRealtime());
    m_universeThreadsNote->setText(p.universesPastRealtime()
        ? tr("This show runs as Standard: it has %1 universes, and this computer runs up to %2 in Real-time.")
              .arg(p.universeThreads).arg(p.universeRealtimeLimit)
        : QString());

    const QString key = m_tree->currentItem() ? m_tree->currentItem()->data(0, Qt::UserRole).toString()
                                              : QString();
    m_tree->clear();
    QTreeWidgetItem *select = nullptr;
    bool selectedImportant = false;
    for (const SystemTuning::Item &it : m_items)
    {
        QTreeWidgetItem *row = new QTreeWidgetItem(m_tree);
        QString status = SystemTuning::statusText(it.status);
        if (it.important && it.status == SystemTuning::CanImprove)
            status += QStringLiteral(" ●");
        row->setText(0, status);
        row->setText(1, it.title);
        row->setText(2, it.state);
        /* Why it matters, and the fix: on the line itself (the owner,
           2026-12-27: "you note a problem but not why") */
        QStringList why;
        why << QStringLiteral("%1: %2").arg(it.title, it.state) << it.what;
        if (it.status != SystemTuning::Good && !it.howTo.isEmpty())
            why << it.howTo;
        for (int column = 0; column < 3; ++column)
            row->setToolTip(column, why.join(QStringLiteral("\n\n")));
        row->setData(0, Qt::UserRole, it.key);
        if (it.status == SystemTuning::CanImprove)
            row->setForeground(0, QColor(0xd0, 0x8a, 0x1c));
        else if (it.status == SystemTuning::Good)
            row->setForeground(0, QColor(0x3a, 0x9a, 0x4a));
        /* What was selected stays selected; otherwise the first thing to
           fix, and an important one before any other */
        const bool important = it.important && it.status == SystemTuning::CanImprove;
        if (it.key == key
            || (key.isEmpty() && it.status == SystemTuning::CanImprove
                && (select == nullptr || (important && selectedImportant == false))))
        {
            select = row;
            selectedImportant = important;
        }
    }
    if (select == nullptr)
        select = m_tree->topLevelItem(0);
    m_tree->setCurrentItem(select);
    const int row = m_tree->topLevelItemCount() > 0 ? m_tree->sizeHintForRow(0) : 0;
    m_tree->setFixedHeight(m_tree->header()->sizeHint().height() + row * m_tree->topLevelItemCount()
                           + 2 * m_tree->frameWidth() + 2);
    showSelected();
}

void SystemTuningPage::showSelected()
{
    const int row = m_tree->currentItem() ? m_tree->indexOfTopLevelItem(m_tree->currentItem()) : -1;
    if (row < 0 || row >= m_items.size())
    {
        m_what->clear();
        m_howTo->clear();
        m_command->clear();
        m_command->setVisible(false);
        m_copy->setVisible(false);
        return;
    }
    const SystemTuning::Item &it = m_items.at(row);
    m_what->setText(it.important ? it.what + QLatin1Char(' ') + tr("(● important: said in Show Status during Operate)")
                                 : it.what);
    m_howTo->setText(it.howTo);
    m_howTo->setVisible(it.howTo.isEmpty() == false);
    m_command->setPlainText(it.command);
    m_command->setVisible(it.command.isEmpty() == false);
    m_copy->setVisible(it.command.isEmpty() == false);
}

void SystemTuningPage::copyCommand()
{
    if (m_command->toPlainText().isEmpty())
        return;
    QGuiApplication::clipboard()->setText(m_command->toPlainText());
}
