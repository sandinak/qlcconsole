/*
  Q Light Controller Plus - qlcconsole
  consolejobsoffer.cpp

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

#include <QMessageBox>
#include <QPushButton>
#include <QPointer>

#include "showsettingsdialog.h"
#include "consolejobsoffer.h"
#include "showoperate.h"
#include "controlowners.h"
#include "deskrecord.h"
#include "controlmap.h"
#include "doc.h"

namespace
{
ConsoleJobsOffer::PinAsker s_pinAsker;

/** The show's other listeners on its console jobs' keys -- a Virtual Console
    widget, a speed master's or channel group's input, the encoder bank, the
    show's Grand Master input: a key this computer took would leave them
    deaf (the triggers the engine checks itself). Key -> what, in words. */
QHash<quint64, QString> takenBy(Doc *doc)
{
    QHash<quint64, QString> out;
    ControlMap *cm = doc != nullptr ? doc->controlMap() : nullptr;
    if (cm == nullptr)
        return out;
    for (const ControlMap::Binding &b : cm->showConsoleJobs())
    {
        const QHash<quint32, QString> on = ConsoleJobsOffer::listenersOn(doc, b.universe, QList<quint32>() << b.channel);
        if (on.contains(b.channel))
            out.insert((quint64(b.universe) << 32) | b.channel, on.value(b.channel));
    }
    return out;
}

/** The show's console jobs this computer could take now (its rules), on a
    key no other listener of the show has. */
QList<ControlMap::Binding> movable(Doc *doc)
{
    QList<ControlMap::Binding> out;
    ControlMap *cm = doc != nullptr ? doc->controlMap() : nullptr;
    DeskRecord *desk = doc != nullptr ? doc->deskRecord() : nullptr;
    if (cm == nullptr || desk == nullptr)
        return out;
    const QHash<quint64, QString> taken = takenBy(doc);
    for (const ControlMap::Binding &b : cm->showConsoleJobs())
    {
        if (!desk->jobRefusal(b.universe, b.channel, ControlMap::consoleJobKey(b.target)).isEmpty()
            || taken.contains((quint64(b.universe) << 32) | b.channel))
            continue;
        bool other = false;
        for (const ControlMap::Binding &o : cm->bindingsOn(b.universe, b.channel))
            other = other || o.target != b.target;
        if (!other)
            out << b;
    }
    return out;
}
}

void ConsoleJobsOffer::setPinAsker(const PinAsker &asker)
{
    s_pinAsker = asker;
}

bool ConsoleJobsOffer::shouldOffer(Doc *doc, const QString &path)
{
    if (doc == nullptr || DeskRecord::neverOfferFor(path))
        return false;
    return !movable(doc).isEmpty();
}

QString ConsoleJobsOffer::questionText(Doc *doc)
{
    const QList<ControlMap::Binding> jobs = movable(doc);
    QStringList names;
    for (const ControlMap::Binding &b : jobs)
    {
        const QString n = doc->controlMap()->targetName(b.target);
        if (!names.contains(n))
            names << n;
    }
    QString list = names.mid(0, 4).join(QStringLiteral(", "));
    if (names.size() > 4)
        list += tr("…");
    const QString count = jobs.size() == 1 ? tr("1 console job") : tr("%1 console jobs").arg(jobs.size());
    return tr("This show keeps %1 on its boards (%2). Console jobs belong to this computer now, so they "
              "work in every show you open here.\n\nMove them to this computer? The show file changes only "
              "when you save it, and Undo puts them back.").arg(count, list);
}

QMessageBox *ConsoleJobsOffer::offer(Doc *doc, const QString &path, QWidget *parent)
{
    if (!shouldOffer(doc, path))
        return nullptr;
    QMessageBox *box = new QMessageBox(QMessageBox::Question, tr("Move Console Jobs to This Computer?"),
                                       questionText(doc), QMessageBox::NoButton, parent);
    box->setObjectName(QStringLiteral("consoleJobsOffer"));
    box->setAttribute(Qt::WA_DeleteOnClose);
    QPushButton *move = box->addButton(tr("Move"), QMessageBox::AcceptRole);
    move->setObjectName(QStringLiteral("consoleJobsMove"));
    QPushButton *notNow = box->addButton(tr("Not Now"), QMessageBox::RejectRole);
    notNow->setObjectName(QStringLiteral("consoleJobsNotNow"));
    QPushButton *never = box->addButton(tr("Never for This Show"), QMessageBox::DestructiveRole);
    never->setObjectName(QStringLiteral("consoleJobsNever"));
    box->setDefaultButton(move);
    box->setEscapeButton(notNow);
    QPointer<Doc> d(doc);
    QPointer<QWidget> owner(parent);
    QObject::connect(box, &QMessageBox::buttonClicked, box, [d, owner, path, move, never](QAbstractButton *b) {
        if (d.isNull())
            return;
        const Choice c = b == move ? Move : b == never ? Never : NotNow;
        QString summary;
        if (apply(d.data(), path, c, owner.data(), &summary) && c == Move)
            movedBox(d.data(), summary, owner.data());
    });
    box->open();
    return box;
}

bool ConsoleJobsOffer::apply(Doc *doc, const QString &path, Choice choice, QWidget *parent, QString *summary)
{
    DeskRecord *desk = doc != nullptr ? doc->deskRecord() : nullptr;
    if (desk == nullptr)
        return false;
    switch (choice)
    {
        case NotNow:
            return false;
        case Never:
            DeskRecord::setNeverOfferFor(path, true);
            return false;
        case Move:
            break;
    }
    // Q436: changing this computer's console jobs asks for the show's PIN, as every desk change.
    if (desk->isLocked())
    {
        const QString why = tr("Enter the show's PIN to move its console jobs to this computer.");
        const bool ok = s_pinAsker ? s_pinAsker(parent, why)
                                   : ShowSettingsDialog::askForPin(parent, doc->operateSettings()->pinHash(), why);
        if (!ok)
        {
            if (summary != nullptr)
                *summary = desk->lockedText();
            return false;
        }
        desk->setUnlocked(true);
    }
    QStringList kept;
    const int n = desk->moveShowJobs(summary, &kept, takenBy(doc));
    desk->relock();
    if (summary != nullptr && !kept.isEmpty())
        *summary += QStringLiteral("\n") + tr("Kept in the show: %1.").arg(kept.join(QStringLiteral("; ")));
    return n > 0;
}

QMessageBox *ConsoleJobsOffer::movedBox(Doc *doc, const QString &summary, QWidget *parent)
{
    QMessageBox *box = new QMessageBox(QMessageBox::Information, tr("Console Jobs Moved"),
                                       summary + QStringLiteral("\n\n")
                                           + tr("Save the show to keep it without them."),
                                       QMessageBox::NoButton, parent);
    box->setObjectName(QStringLiteral("consoleJobsMoved"));
    box->setAttribute(Qt::WA_DeleteOnClose);
    QPushButton *undo = box->addButton(tr("Undo"), QMessageBox::RejectRole);
    undo->setObjectName(QStringLiteral("consoleJobsUndo"));
    QPushButton *ok = box->addButton(QMessageBox::Ok);
    box->setDefaultButton(ok);
    QPointer<Doc> d(doc);
    QPointer<QWidget> owner(parent);
    QObject::connect(undo, &QPushButton::clicked, box, [d, owner]() {
        if (d.isNull() || d->deskRecord() == nullptr)
            return;
        DeskRecord *desk = d->deskRecord();
        if (desk->isLocked())
        {
            const QString why = tr("Enter the show's PIN to put the console jobs back.");
            const bool ok = s_pinAsker ? s_pinAsker(owner.data(), why)
                                       : ShowSettingsDialog::askForPin(owner.data(), d->operateSettings()->pinHash(), why);
            if (!ok)
                return;
            desk->setUnlocked(true);
        }
        desk->undoMove();
        desk->relock();
    });
    box->open();
    return box;
}

QHash<quint32, QString> ConsoleJobsOffer::listenersOn(Doc *doc, quint32 universe, const QList<quint32> &channels)
{
    QHash<quint32, QString> out;
    if (doc == nullptr)
        return out;
    // One walk of the show for the whole lot (ControlOwners::ownersOn()).
    const QHash<quint32, QList<ControlOwners::Owner>> owners = ControlOwners::ownersOn(doc, universe, channels);
    for (auto it = owners.constBegin(); it != owners.constEnd(); ++it)
    {
        QList<ControlOwners::Owner> others;
        for (const ControlOwners::Owner &o : it.value())
            if (o.kind != ControlOwners::Trigger && o.kind != ControlOwners::EmergencyStop
                && o.kind != ControlOwners::Desk && o.kind != ControlOwners::Pad && o.kind != ControlOwners::Keyboard)
                others << o;
        if (!others.isEmpty())
            out.insert(it.key(), ControlOwners::ownersText(others));
    }
    return out;
}

void ConsoleJobsOffer::installTakenProvider(Doc *doc)
{
    if (doc == nullptr || doc->deskRecord() == nullptr)
        return;
    QPointer<Doc> d(doc);
    doc->deskRecord()->setTakenProvider([d](quint32 universe, const QList<quint32> &channels) {
        return d.isNull() ? QHash<quint32, QString>() : ConsoleJobsOffer::listenersOn(d.data(), universe, channels);
    });
}
