/*
  Q Light Controller Plus
  hazardlimitsdialog.cpp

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
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QVBoxLayout>

#include "hazardlimitsdialog.h"
#include "outputrulekeeper.h"
#include "measurementunits.h"
#include "showsettingsdialog.h"
#include "lengthspinbox.h"
#include "fixturerest.h"
#include "showoperate.h"
#include "fixture.h"
#include "monitor/monitor.h"
#include "doc.h"

QList<quint32> HazardLimitsDialog::hazardsOf(const Doc *doc, const QList<quint32> &fids)
{
    QList<quint32> out;
    for (quint32 fid : fids)
    {
        const Fixture *fx = doc->fixture(fid);
        if (fx != nullptr && Fixture::isHazardBehaviour(FixtureRest::behaviour(fx)))
            out << fid;
    }
    return out;
}

QString HazardLimitsDialog::words(const Doc *doc, quint32 fid)
{
    const Fixture *fx = doc->fixture(fid);
    const OutputRuleKeeper *k = doc->outputRuleKeeper();
    if (fx == nullptr || k == nullptr)
        return QString();
    // An older show's hazard type still counts beside its own.
    OutputRuleKeeper::HazardType old;
    const bool typed = k->hazardTypeOf(fx, &old);
    const bool burst = FixtureRest::behaviour(fx) == Fixture::HazardBurstBehaviour;
    const double clearance = qMax(fx->hazardClearanceMm(), typed ? old.clearanceMm : 0.0);
    const QString notes = !typed || !fx->hazardNotes().isEmpty() ? fx->hazardNotes() : old.notes;
    QStringList says;
    if (burst && k->effectiveLimitMs(fx) > 0)
        says << tr("cut after %1").arg(OutputRuleKeeper::limitText(k->effectiveLimitMs(fx)));
    if (!burst && k->needsLsoFor(fx))
        says << tr("needs an LSO");
    if (clearance > 0.0)
        says << tr("keep clear %1").arg(MeasurementUnits::formatLength(clearance));
    if (!notes.isEmpty())
        says << notes;
    return says.join(QStringLiteral(" · "));
}

HazardLimitsDialog::HazardLimitsDialog(Doc *doc, const QList<quint32> &fids, QWidget *parent)
    : QDialog(parent)
    , m_doc(doc)
    , m_fids(hazardsOf(doc, fids))
{
    setObjectName(QStringLiteral("hazardLimits"));
    const Fixture *first = m_fids.isEmpty() ? nullptr : m_doc->fixture(m_fids.first());
    setWindowTitle(m_fids.size() == 1 && first != nullptr ? tr("Hazard limits for %1").arg(first->name())
                                                          : tr("Hazard limits for %n fixture(s)", "", int(m_fids.size())));

    bool burst = false, running = false, limitDiffers = false, lsoDiffers = false, clearDiffers = false,
         notesDiffer = false, typed = false;
    for (quint32 fid : std::as_const(m_fids))
    {
        const Fixture *fx = m_doc->fixture(fid);
        burst = burst || FixtureRest::behaviour(fx) == Fixture::HazardBurstBehaviour;
        running = running || FixtureRest::behaviour(fx) == Fixture::HazardRunningBehaviour;
        limitDiffers = limitDiffers || fx->hazardKeepLimitMs() != first->hazardKeepLimitMs();
        lsoDiffers = lsoDiffers || fx->hazardKeepLso() != first->hazardKeepLso();
        clearDiffers = clearDiffers || qAbs(fx->hazardClearanceMm() - first->hazardClearanceMm()) >= 0.05;
        notesDiffer = notesDiffer || fx->hazardNotes() != first->hazardNotes();
        typed = typed || (m_doc->outputRuleKeeper() != nullptr && m_doc->outputRuleKeeper()->hazardTypeOf(fx));
    }

    QVBoxLayout *col = new QVBoxLayout(this);
    QFormLayout *form = new QFormLayout();
    col->addLayout(form);

    m_limit = new QDoubleSpinBox(this);
    m_limit->setObjectName(QStringLiteral("hazardLimitsBurst"));
    m_limit->setDecimals(2);
    m_limit->setRange(limitDiffers ? -1.0 : 0.0, OutputRuleKeeper::kTypeLimitMaxMs / 1000.0);
    m_limit->setSuffix(tr(" s"));
    m_limit->setSpecialValueText(limitDiffers ? tr("mixed") : tr("The cue's"));
    m_limit->setValue(limitDiffers || first == nullptr ? m_limit->minimum() : first->hazardKeepLimitMs() / 1000.0);
    m_limit->setToolTip(tr("The longest a burst of it stays out. It cuts sooner than the cue's own Burst limit, "
                           "never later. 0 leaves it to the cue."));
    form->addRow(tr("Burst limit:"), m_limit);
    form->setRowVisible(m_limit, burst);
    connect(m_limit, &QDoubleSpinBox::valueChanged, this, [this]() { m_limitSet = true; });

    m_lso = new QCheckBox(tr("Needs a laser safety officer (LSO)"), this);
    m_lso->setObjectName(QStringLiteral("hazardLimitsLso"));
    m_lso->setTristate(lsoDiffers);
    m_lso->setCheckState(lsoDiffers ? Qt::PartiallyChecked
                                    : first != nullptr && first->hazardKeepLso() ? Qt::Checked : Qt::Unchecked);
    m_lso->setToolTip(tr("It fires only with a spotter besides the Board operator on its list, who arms it too."));
    form->addRow(QString(), m_lso);
    form->setRowVisible(m_lso, running);
    connect(m_lso, &QCheckBox::clicked, this, [this]() {
        m_lso->setTristate(false);
        m_lsoSet = true;
    });

    m_clearance = new LengthSpinBox(1.0, this);
    m_clearance->setObjectName(QStringLiteral("hazardLimitsClearance"));
    m_clearance->setRange(clearDiffers ? -1.0 : 0.0, OutputRuleKeeper::kTypeClearanceMaxMm);
    m_clearance->setSingleStep(MeasurementUnits::preferredLength() == MeasurementUnits::Feet ? 304.8 : 500.0);
    m_clearance->setSpecialValueText(clearDiffers ? tr("mixed") : tr("Not said"));
    m_clearance->setValue(clearDiffers || first == nullptr ? m_clearance->minimum() : first->hazardClearanceMm());
    m_clearance->setToolTip(tr("How far everyone keeps clear when it fires, the permit's distance. For the crew to "
                               "read: it stops nothing."));
    form->addRow(tr("Keep clear:"), m_clearance);
    connect(m_clearance, &QDoubleSpinBox::valueChanged, this, [this]() { m_clearanceSet = true; });

    m_notes = new QLineEdit(notesDiffer || first == nullptr ? QString() : first->hazardNotes(), this);
    m_notes->setObjectName(QStringLiteral("hazardLimitsNotes"));
    m_notes->setPlaceholderText(notesDiffer ? tr("mixed") : tr("Permit, protective gear, fuel…"));
    m_notes->setMinimumWidth(m_notes->fontMetrics().averageCharWidth() * 36);
    form->addRow(tr("Notes:"), m_notes);
    connect(m_notes, &QLineEdit::textEdited, this, [this]() { m_notesSet = true; });

    if (typed)
    {
        QLabel *old = new QLabel(tr("An old hazard type in this show counts too: the stricter of the two holds. Fix it "
                                    "in Show Review (FIX-29) to have it all here."), this);
        old->setObjectName(QStringLiteral("hazardLimitsOldType"));
        old->setWordWrap(true);
        col->addWidget(old);
    }
    m_message = new QLabel(tr("A changed Burst limit or LSO disarms every hazard."), this);
    m_message->setObjectName(QStringLiteral("hazardLimitsMessage"));
    m_message->setWordWrap(true);
    col->addWidget(m_message);

    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &HazardLimitsDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &HazardLimitsDialog::reject);
    col->addWidget(buttons);
}

void HazardLimitsDialog::accept()
{
    using Limits = OutputRuleKeeper::UnitLimits;
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    if (k == nullptr)
        return;
    const bool limitSet = m_limitSet && m_limit->value() >= 0.0;
    const bool clearanceSet = m_clearanceSet && m_clearance->value() >= 0.0;
    QList<QPair<quint32, Limits>> now, was;
    bool looser = false;
    auto collect = [&]() {
        now.clear();
        was.clear();
        looser = false;
        for (quint32 fid : std::as_const(m_fids))
        {
            const Fixture *fx = m_doc->fixture(fid);
            if (fx == nullptr)
                continue;
            const Limits old = k->unitLimits(fid);
            Limits to = old;
            // A Burst limit is a Burst's, an LSO a Running one's: the other is left as it is.
            const bool burst = FixtureRest::behaviour(fx) == Fixture::HazardBurstBehaviour;
            if (limitSet && burst)
                to.limitMs = m_limit->value() <= 0.0 ? 0 : qMax(OutputRuleKeeper::kTypeLimitMinMs,
                                                               uint(qRound(m_limit->value() * 1000.0)));
            if (m_lsoSet && !burst)
                to.lso = m_lso->isChecked();
            if (clearanceSet)
                to.clearanceMm = m_clearance->value();
            if (m_notesSet)
                to.notes = m_notes->text().trimmed();
            if (to == old)
                continue;
            was << qMakePair(fid, old);
            now << qMakePair(fid, to);
            looser = looser || to.looserThan(old);
        }
    };
    collect();
    if (now.isEmpty())
    {
        QDialog::accept();
        return;
    }
    const ShowOperate *op = m_doc->operateSettings();
    if (looser && op != nullptr && op->hasPin()
        && !ShowSettingsDialog::askForPin(this, op->pinHash(), tr("Enter the PIN to make a hazard's limits looser.")))
    {
        m_message->setText(tr("Not changed: the PIN was not given."));
        return;
    }
    // While the PIN was asked, the show may have changed: read again.
    collect();
    for (const QPair<quint32, Limits> &set : std::as_const(now))
    {
        QString why;
        // A venue copy's own stricter limit goes only when this one is let go here.
        if (!k->setUnitLimits(set.first, set.second, set.second.looserThan(k->unitLimits(set.first)), &why))
        {
            m_message->setText(why);
            return;
        }
    }
    if (Monitor *mon = Monitor::instance())
    {
        QPointer<Doc> doc(m_doc);
        mon->pushUndoCallback([doc, was]() {
            if (doc.isNull() || doc->outputRuleKeeper() == nullptr)
                return;
            // A show with a PIN: an undo never loosens a limit or an LSO without it.
            const bool pin = doc->operateSettings() != nullptr && doc->operateSettings()->hasPin();
            for (const QPair<quint32, Limits> &old : was)
            {
                Limits back = old.second;
                if (pin)
                    back = back.tightestWith(doc->outputRuleKeeper()->unitLimits(old.first));
                doc->outputRuleKeeper()->setUnitLimits(old.first, back, false);
            }
        });
    }
    QDialog::accept();
}
