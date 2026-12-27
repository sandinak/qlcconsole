/*
  Q Light Controller Plus
  rehearsebar.cpp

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

#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QStandardPaths>
#include <QTableWidget>
#include <QHeaderView>
#include <QApplication>
#include <QFileDialog>
#include <QPushButton>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QClipboard>
#include <QLineEdit>
#include <QCheckBox>
#include <QSettings>
#include <QLabel>
#include <QFile>
#include <QDir>
#include <QRegularExpression>

#include "rehearsebar.h"
#include "operatorvoice.h"
#include "controllerscheme.h"
#include "cuelistclip.h"
#include "rehearsal.h"
#include "show.h"

#define SETTINGS_STUDENT QStringLiteral("rehearse/student")

/*****************************************************************************
 * The bar
 *****************************************************************************/

RehearseBar::RehearseBar(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("rehearseBar"));
    setAutoFillBackground(true);

    QVBoxLayout *col = new QVBoxLayout(this);
    col->setContentsMargins(8, 4, 8, 4);
    col->setSpacing(2);

    QHBoxLayout *top = new QHBoxLayout();
    top->setSpacing(8);
    m_chip = new QLabel(tr("REHEARSE"), this);
    m_chip->setObjectName(QStringLiteral("rehearseChip"));
    m_chip->setStyleSheet(QStringLiteral("QLabel { background: #2a6fb0; color: white; font-weight: bold;"
                                         " border-radius: 3px; padding: 2px 6px; }"));
    m_chip->setToolTip(tr("A rehearsal: the show plays, real output and show control out are held, "
                          "and your GOs are scored, not sent"));
    top->addWidget(m_chip);

    m_call = new QLabel(this);
    m_call->setObjectName(QStringLiteral("rehearseCall"));
    QFont f = m_call->font();
    f.setBold(true);
    f.setPixelSize(20);
    m_call->setFont(f);
    m_call->setMinimumWidth(120);
    m_call->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    top->addWidget(m_call, 1);

    m_go = new QPushButton(tr("GO"), this);
    m_go->setObjectName(QStringLiteral("rehearseGo"));
    m_go->setToolTip(tr("GO (Space, \342\214\230\342\206\251, a board's GO or a pad): scored against the cue on standby"));
    m_go->setFocusPolicy(Qt::NoFocus);
    QFont gf = m_go->font();
    gf.setBold(true);
    m_go->setFont(gf);
    m_go->setMinimumWidth(72);
    connect(m_go, &QPushButton::clicked, this, &RehearseBar::goPressed);
    top->addWidget(m_go);

    m_end = new QPushButton(tr("End Rehearse"), this);
    m_end->setObjectName(QStringLiteral("rehearseEnd"));
    m_end->setToolTip(tr("Stop the show, let output through again and show the report"));
    m_end->setFocusPolicy(Qt::NoFocus);
    connect(m_end, &QPushButton::clicked, this, &RehearseBar::endPressed);
    top->addWidget(m_end);
    col->addLayout(top);

    QHBoxLayout *bottom = new QHBoxLayout();
    bottom->setSpacing(12);
    m_who = new QLabel(this);
    m_who->setObjectName(QStringLiteral("rehearseWho"));
    m_who->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    bottom->addWidget(m_who, 1);
    m_result = new QLabel(this);
    m_result->setObjectName(QStringLiteral("rehearseResult"));
    bottom->addWidget(m_result);
    m_counts = new QLabel(this);
    m_counts->setObjectName(QStringLiteral("rehearseCounts"));
    bottom->addWidget(m_counts);
    col->addLayout(bottom);

    setCall(QString(), QStringLiteral("idle"));
}

void RehearseBar::setRehearsal(Rehearsal *rehearsal, OperatorVoice *voice)
{
    if (!m_rehearsal.isNull())
        disconnect(m_rehearsal, nullptr, this, nullptr);
    m_rehearsal = rehearsal;
    m_voice = voice;
    m_result->clear();
    if (rehearsal == nullptr)
    {
        setCall(QString(), QStringLiteral("idle"));
        return;
    }
    connect(rehearsal, &Rehearsal::standby, this, &RehearseBar::showStandby);
    connect(rehearsal, &Rehearsal::goCalled, this, &RehearseBar::showGo);
    connect(rehearsal, &Rehearsal::scored, this, &RehearseBar::showScored);
    connect(rehearsal, &Rehearsal::stray, this, &RehearseBar::showStray);
    // A list on its own counts in on its own clock: 3, 2, 1, then the calls.
    connect(rehearsal, &Rehearsal::countIn, this, [this](int left) {
        if (left > 0)
            setCall(tr("Starting in %1").arg(left), QStringLiteral("idle"));
    });
    const QString who = rehearsal->student().isEmpty() ? tr("Rehearsing") : tr("Rehearsing: %1").arg(rehearsal->student());
    m_who->setText(tr("%1 \302\267 %2 \302\267 output held, GOs scored, not sent").arg(who, rehearsal->listNames()));
    m_who->setToolTip(m_who->text());
    const int next = rehearsal->next();
    setCall(next >= 0 ? tr("First: %1").arg(Rehearsal::cueText(rehearsal->calls().at(next)))
                      : tr("Nothing to call"),
            QStringLiteral("idle"));
    updateCounts();
}

void RehearseBar::setCall(const QString &text, const QString &state)
{
    m_state = state;
    m_call->setText(text);
    m_call->setToolTip(text);
    QString css;
    if (state == QLatin1String("standby"))
        css = QStringLiteral("QLabel { background: #b07a00; color: white; border-radius: 3px; padding: 2px 8px; }");
    else if (state == QLatin1String("go"))
        css = QStringLiteral("QLabel { background: #23863a; color: white; border-radius: 3px; padding: 2px 8px; }");
    else
        css = QStringLiteral("QLabel { padding: 2px 8px; }");
    m_call->setStyleSheet(css);
}

void RehearseBar::speak(const QString &text, int priority)
{
    if (m_voice.isNull() || m_rehearsal.isNull() || !m_rehearsal->settings().speak)
        return;
    m_voice->say(text, priority);
}

void RehearseBar::showStandby(int index)
{
    if (m_rehearsal.isNull() || index < 0 || index >= m_rehearsal->calls().count())
        return;
    // The GO on screen stays until it is scored; a standby waits for it.
    if (m_state == QLatin1String("go"))
    {
        speak(Rehearsal::standbyText(m_rehearsal->calls().at(index)), ControllerScheme::ConfirmPriority);
        return;
    }
    const QString text = Rehearsal::standbyText(m_rehearsal->calls().at(index));
    setCall(text, QStringLiteral("standby"));
    speak(text, ControllerScheme::ConfirmPriority);
}

void RehearseBar::showGo(int index)
{
    if (m_rehearsal.isNull() || index < 0 || index >= m_rehearsal->calls().count())
        return;
    const Rehearsal::Call c = m_rehearsal->calls().at(index);
    // Already scored (an early GO): the GO is not called over it.
    if (c.outcome != Rehearsal::Pending)
        return;
    setCall(Rehearsal::goText(c), QStringLiteral("go"));
    speak(Rehearsal::goText(c), ControllerScheme::ImportantPriority);
}

void RehearseBar::showScored(int index)
{
    if (m_rehearsal.isNull() || index < 0 || index >= m_rehearsal->calls().count())
        return;
    const Rehearsal::Call c = m_rehearsal->calls().at(index);
    m_result->setText(tr("%1: %2").arg(c.number, m_rehearsal->resultText(c)));
    updateCounts();
    // The next call on standby, if its Standby has come; else what is next.
    const int cur = m_rehearsal->current();
    if (cur >= 0)
        setCall(Rehearsal::standbyText(m_rehearsal->calls().at(cur)), QStringLiteral("standby"));
    else
    {
        const int next = m_rehearsal->next();
        setCall(next >= 0 ? tr("Next: %1").arg(Rehearsal::cueText(m_rehearsal->calls().at(next)))
                          : tr("No more cues"),
                QStringLiteral("idle"));
    }
}

void RehearseBar::showStray(const QString &why)
{
    m_result->setText(why);
    updateCounts();
}

void RehearseBar::updateCounts()
{
    m_counts->setText(m_rehearsal.isNull() ? QString() : m_rehearsal->summary());
}

QString RehearseBar::callText() const
{
    return m_call->text();
}

QString RehearseBar::resultText() const
{
    return m_result->text();
}

QString RehearseBar::countText() const
{
    return m_counts->text();
}

/*****************************************************************************
 * Before
 *****************************************************************************/

static QDoubleSpinBox *secondsBox(QWidget *parent, double min, double max, double value, const QString &tip)
{
    QDoubleSpinBox *b = new QDoubleSpinBox(parent);
    b->setDecimals(1);
    b->setSingleStep(0.1);
    b->setRange(min, max);
    b->setValue(value);
    // units-ok: seconds, a time, not a length
    b->setSuffix(QStringLiteral(" s"));
    b->setToolTip(tip);
    return b;
}

RehearseStartDialog::RehearseStartDialog(const QString &what, const TeachingSettings::Rehearse &settings,
                                         bool voiceAvailable, QWidget *parent, bool list, bool rig)
    : QDialog(parent)
    , m_base(settings)
{
    setObjectName(QStringLiteral("rehearseStart"));
    setWindowTitle(tr("Rehearse"));
    QVBoxLayout *lay = new QVBoxLayout(this);

    const QString held = list ? tr("A count-in, then each cue is called ahead at the list's own times: "
                                   "Standby, then GO. Press GO (Space, the Run tab's GO, a board's GO "
                                   "or a pad) on the call. Real output and show control are held until "
                                   "you end it; each GO is scored, not sent.\n\nCalls %1.").arg(what)
                              : tr("The show plays and each cue is called ahead: Standby, then GO. "
                                   "Press GO (Space, \342\214\230\342\206\251, a board's GO or a pad) on "
                                   "the call. Real output and show control are held until you end it; "
                                   "each GO is scored, not sent.\n\nCalls %1.").arg(what);
    const QString live = tr("A count-in, then each cue is called ahead at the list's own times: "
                            "Standby, then GO. Press GO (Space, the Run tab's GO, a board's GO or a pad) "
                            "on the call. Each GO is scored and goes out for real: the list runs on the "
                            "rig and stays on stage when it ends. Hazards stay parked.\n\nCalls %1.").arg(what);
    QLabel *intro = new QLabel(held, this);
    intro->setObjectName(QStringLiteral("rehearseIntro"));
    intro->setWordWrap(true);
    lay->addWidget(intro);

    QFormLayout *form = new QFormLayout();
    m_student = new QLineEdit(lastStudent(), this);
    m_student->setObjectName(QStringLiteral("rehearseStudent"));
    m_student->setPlaceholderText(tr("Your name, for the report"));
    form->addRow(tr("Student:"), m_student);

    const double s = 1000.0;
    m_onTime = secondsBox(this, TeachingSettings::Rehearse::minOnTimeMs() / s,
                          TeachingSettings::Rehearse::maxOnTimeMs() / s, settings.onTimeMs / s,
                          tr("A GO this close to the cue's time, before or after, is on time"));
    m_onTime->setObjectName(QStringLiteral("rehearseOnTime"));
    m_onTime->setPrefix(QStringLiteral("± "));
    form->addRow(tr("On time within:"), m_onTime);
    m_missed = secondsBox(this, TeachingSettings::Rehearse::minOnTimeMs() / s,
                          TeachingSettings::Rehearse::maxMissedMs() / s, settings.missedMs / s,
                          tr("No GO this long after the cue's time: the cue is missed"));
    m_missed->setObjectName(QStringLiteral("rehearseMissed"));
    form->addRow(tr("Missed after:"), m_missed);
    m_standby = secondsBox(this, TeachingSettings::Rehearse::minStandbyMs() / s,
                           TeachingSettings::Rehearse::maxStandbyMs() / s, settings.standbyMs / s,
                           tr("How long before the cue its Standby is called"));
    m_standby->setObjectName(QStringLiteral("rehearseStandby"));
    form->addRow(tr("Standby before:"), m_standby);
    m_speak = new QCheckBox(tr("Speak the calls"), this);
    m_speak->setObjectName(QStringLiteral("rehearseSpeak"));
    m_speak->setChecked(settings.speak && voiceAvailable);
    m_speak->setEnabled(voiceAvailable);
    m_speak->setToolTip(voiceAvailable ? tr("Say each Standby and GO aloud as well as on screen")
                                       : tr("This computer has no voice to speak with: the calls are on screen only"));
    form->addRow(QString(), m_speak);
    if (list && rig)
    {
        /* Rehearsal mode (REHEARSAL_MODE.md A): a list left on stage after
           the run is expected there, so the GO can go out for real. */
        m_rig = new QCheckBox(tr("Run on the rig"), this);
        m_rig->setObjectName(QStringLiteral("rehearseOnRig"));
        m_rig->setToolTip(tr("Each GO is scored and carried out: the lights follow the student. "
                             "Off: output held, the GO only scored."));
        connect(m_rig, &QCheckBox::toggled, intro, [intro, held, live](bool on) {
            intro->setText(on ? live : held);
        });
        m_rig->setChecked(true);
        form->addRow(QString(), m_rig);
    }
    lay->addLayout(form);

    QLabel *saved = new QLabel(tr("The scoring is saved with the show."), this);
    saved->setEnabled(false);
    lay->addWidget(saved);

    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Rehearse"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    lay->addWidget(buttons);
}

bool RehearseStartDialog::onRig() const
{
    return m_rig != nullptr && m_rig->isChecked();
}

QString RehearseStartDialog::student() const
{
    return m_student->text().simplified();
}

TeachingSettings::Rehearse RehearseStartDialog::settings() const
{
    TeachingSettings::Rehearse r = m_base;
    r.onTimeMs = qRound(m_onTime->value() * 1000.0);
    r.missedMs = qRound(m_missed->value() * 1000.0);
    r.standbyMs = qRound(m_standby->value() * 1000.0);
    r.speak = m_speak->isEnabled() ? m_speak->isChecked() : m_base.speak;
    return r.bounded();
}

QString RehearseStartDialog::lastStudent()
{
    return QSettings().value(SETTINGS_STUDENT).toString();
}

void RehearseStartDialog::setLastStudent(const QString &name)
{
    QSettings().setValue(SETTINGS_STUDENT, name);
}

/*****************************************************************************
 * After
 *****************************************************************************/

RehearseReportDialog::RehearseReportDialog(const Rehearsal *rehearsal, QWidget *parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("rehearseReport"));
    setWindowTitle(tr("Rehearsal report"));
    setAttribute(Qt::WA_DeleteOnClose);
    QVBoxLayout *lay = new QVBoxLayout(this);

    Q_ASSERT(rehearsal != nullptr);
    m_text = rehearsal->reportText();
    m_csv = rehearsal->reportCsv();
    const QString showName = rehearsal->show() != nullptr ? rehearsal->show()->name() : rehearsal->listNames();
    QString base = tr("Rehearse");
    if (!rehearsal->student().isEmpty())
        base += QLatin1Char('-') + rehearsal->student();
    if (!showName.isEmpty())
        base += QLatin1Char('-') + showName;
    base.replace(QRegularExpression(QStringLiteral("[\\\\/:*?\"<>|]")), QStringLiteral("_"));
    m_fileName = base + QStringLiteral(".csv");

    QLabel *head = new QLabel(this);
    head->setObjectName(QStringLiteral("rehearseReportHead"));
    head->setWordWrap(true);
    head->setText(tr("<b>%1</b> \302\267 %2 \302\267 %3<br>%4")
                      .arg((rehearsal->student().isEmpty() ? tr("(not named)") : rehearsal->student()).toHtmlEscaped(),
                           showName.toHtmlEscaped(), rehearsal->listNames().toHtmlEscaped(),
                           rehearsal->summary().toHtmlEscaped()));
    lay->addWidget(head);

    const QList<Rehearsal::Call> calls = rehearsal->calls();
    m_table = new QTableWidget(calls.count(), 4, this);
    m_table->setObjectName(QStringLiteral("rehearseReportTable"));
    m_table->setHorizontalHeaderLabels({ tr("Cue"), tr("Name"), tr("Time"), tr("Result") });
    m_table->verticalHeader()->hide();
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    for (int r = 0; r < calls.count(); ++r)
    {
        const Rehearsal::Call &c = calls.at(r);
        m_table->setItem(r, 0, new QTableWidgetItem(c.number));
        m_table->setItem(r, 1, new QTableWidgetItem(c.name));
        m_table->setItem(r, 2, new QTableWidgetItem(CueListClip::formatTime(c.ms)));
        QTableWidgetItem *res = new QTableWidgetItem(rehearsal->resultText(c));
        if (c.outcome == Rehearsal::OnTime)
            res->setForeground(QColor(0x23, 0x86, 0x3a));
        else if (c.outcome == Rehearsal::Missed || c.outcome == Rehearsal::Early || c.outcome == Rehearsal::Late)
            res->setForeground(QColor(0xb0, 0x5a, 0x00));
        m_table->setItem(r, 3, res);
    }
    m_table->resizeColumnToContents(0);
    m_table->resizeColumnToContents(2);
    m_table->resizeColumnToContents(3);
    lay->addWidget(m_table, 1);

    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    QPushButton *copy = buttons->addButton(tr("Copy"), QDialogButtonBox::ActionRole);
    copy->setObjectName(QStringLiteral("rehearseCopy"));
    copy->setToolTip(tr("Copy the report as text, to paste into a message or the course"));
    QPushButton *save = buttons->addButton(tr("Save CSV\342\200\246"), QDialogButtonBox::ActionRole);
    save->setObjectName(QStringLiteral("rehearseSaveCsv"));
    save->setToolTip(tr("Save the report as a CSV file for a spreadsheet"));
    connect(copy, &QPushButton::clicked, this, [this]() {
        QApplication::clipboard()->setText(m_text);
    });
    connect(save, &QPushButton::clicked, this, [this]() {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
        const QString path = QFileDialog::getSaveFileName(this, tr("Save rehearsal report"),
                                                          QDir(dir).filePath(m_fileName), tr("CSV (*.csv)"));
        if (!path.isEmpty())
            saveCsv(path);
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    lay->addWidget(buttons);
    resize(560, 420);
}

bool RehearseReportDialog::saveCsv(const QString &path, QString *why) const
{
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
    {
        if (why != nullptr)
            *why = f.errorString();
        return false;
    }
    f.write(m_csv.toUtf8());
    return true;
}
