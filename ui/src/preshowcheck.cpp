/*
  Q Light Controller Plus - qlcconsole
  preshowcheck.cpp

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
#include <QApplication>
#include <QCheckBox>
#include <QCursor>
#include <QMenu>
#include <QScrollArea>
#include <QSpacerItem>
#include <QGridLayout>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QDateTime>
#include <QLocale>
#include <QLabel>
#include <QTimer>

#include "preshowcheck.h"
#include "outputcauses.h"
#include "showsettingsdialog.h"
#include "programmercontroller.h"
#include "showtreecontroller.h"
#include "showoperate.h"
#include "controlmap.h"
#include "controlsurfaceswindow.h"
#include "outputrulekeeper.h"
#include "deskrecord.h"
#include "cuerunner.h"
#include "padrun.h"
#include "chaser.h"
#include "showstatusdialog.h"
#include "showreviewpanel.h"
#include "inputoutputmap.h"
#include "helpbrowser.h"
#include "showstatus.h"
#include "showreview.h"
#include "videoprovider.h"
#include "outputpatch.h"
#include "qlcioplugin.h"
#include "universe.h"
#include "video.h"
#include "fixture.h"
#include "doc.h"

PreshowCheck::Hooks PreshowCheck::s_hooks;
QPointer<PreshowCheck> PreshowCheck::s_shared;
Doc *PreshowCheck::s_doc = nullptr;
QPointer<QWidget> PreshowCheck::s_parent;

namespace
{
const char *const kHelp = "dress-rehearsal.md";

/* The footer's design entries are Show Review's too: the review line has
   them. The pads line has "input.devices", the computer lines Settings ▸
   Performance's own entry. */
bool coveredElsewhere(const QString &key)
{
    return PreshowCheck::isOutputKey(key) || key == QLatin1String("input.devices")
           || key == SystemTuning::statusKey() || !ShowReview::footerCheckId(key).isEmpty();
}

const SystemTuning::Item *itemOf(const QList<SystemTuning::Item> &items, const QString &key)
{
    for (const SystemTuning::Item &it : items)
        if (it.key == key)
            return &it;
    return nullptr;
}

/* Each hazard's way out: its universe sent, and the node it goes to there.
   A node that never answered is said here, for a hazard, and nowhere else
   (QLCIOPlugin::targetAnswer()). */
struct HazardPath
{
    QStringList wrong;      ///< "SL-LASER: no answer yet from 172.18.2.7"
    QStringList explained;  ///< the same, by a cause the outputs line has: "SL-LASER, SR-LASER: Off the show's network"
    QStringList unknown;    ///< the hazards nothing can be heard back from
    quint32 universe = UINT_MAX;    ///< the first one that is wrong
};

HazardPath hazardPath(const Doc *doc, const QList<quint32> &hazards)
{
    HazardPath out;
    const QList<Universe *> universes = doc->inputOutputMap()->universes();
    const OutputCauses::Reading causes = hazards.isEmpty() ? OutputCauses::Reading()
                                                           : OutputCauses::read(const_cast<Doc *>(doc));
    QStringList order;
    QHash<QString, QStringList> names;      // a cause -> the hazards it keeps DMX from
    auto because = [&order, &names](const QString &cause, const Fixture *fx) {
        if (cause.isEmpty())
            return false;
        if (!order.contains(cause))
            order << cause;
        if (!names[cause].contains(fx->name()))
            names[cause] << fx->name();
        return true;
    };
    for (quint32 id : hazards)
    {
        const Fixture *fx = doc->fixture(id);
        if (fx == nullptr)
            continue;
        QStringList wrong;
        bool heard = false, kept = false;
        const Universe *u = fx->isPatched() && fx->universe() < quint32(universes.size())
                                ? universes.at(int(fx->universe())) : nullptr;
        if (u == nullptr)
            wrong << PreshowCheck::tr("not patched");
        else if (u->outputPatchesCount() == 0 && !because(causes.whyOf(fx->universe()), fx))
            wrong << PreshowCheck::tr("universe %1 has no output").arg(fx->universe() + 1);
        else if (u->outputPatchesCount() == 0)
            kept = true;
        for (int i = 0; u != nullptr && i < u->outputPatchesCount(); ++i)
        {
            const OutputPatch *op = u->outputPatch(i);
            if (because(causes.why.value(qMakePair(fx->universe(), i)), fx))
            {
                kept = true;
                continue;
            }
            if (op == nullptr || op->plugin() == nullptr)
                continue;
            const QStringList problems = op->plugin()->outputProblems(op->output(), u->id());
            QString target;
            const QLCIOPlugin::TargetAnswer answer = op->plugin()->targetAnswer(op->output(), u->id(), &target);
            heard = heard || answer == QLCIOPlugin::AnswerHeard;
            if (!problems.isEmpty())
                wrong << problems;
            else if (answer == QLCIOPlugin::AnswerNone)
                wrong << PreshowCheck::tr("no answer yet from %1").arg(target);
        }
        for (const QString &w : std::as_const(wrong))
            out.wrong << QStringLiteral("%1: %2").arg(fx->name(), w);
        if ((!wrong.isEmpty() || kept) && out.universe == UINT_MAX && u != nullptr)
            out.universe = fx->universe();
        if (wrong.isEmpty() && !kept && !heard)
            out.unknown << fx->name();
    }
    for (const QString &cause : std::as_const(order))
        out.explained << QStringLiteral("%1: %2").arg(names.value(cause).join(QStringLiteral(", ")), cause);
    return out;
}

/* The fix a ShowStatus entry offers, on its first item (or @a fallback). */
std::function<void(QWidget *)> statusFix(const QString &key, const QVariantList &data)
{
    return [key, data](QWidget *parent) { ShowStatus::instance()->runAction(key, parent, data); };
}
}

/*****************************************************************************
 * The lines
 *****************************************************************************/

void PreshowCheck::setHooks(const Hooks &hooks)
{
    s_hooks = hooks;
}

const PreshowCheck::Hooks &PreshowCheck::hooks()
{
    return s_hooks;
}

bool PreshowCheck::isOutputKey(const QString &key)
{
    return key.startsWith(QLatin1String("output.")) || key == QLatin1String("outputs.problems")
           || key == QLatin1String("universes.nooutput") || key == QLatin1String("network.route")
           || key == QLatin1String("artnet.ports") || key.startsWith(QLatin1String("wled."));
}

QString PreshowCheck::stateWord(State state)
{
    switch (state)
    {
        case Ready: return tr("Ready");
        case Check: return tr("Check");
        case NotReady: return tr("Not ready");
        case ByHand: return tr("By hand");
        default: return tr("Not used");
    }
}

QString PreshowCheck::stateSymbol(State state)
{
    switch (state)
    {
        case Ready: return QStringLiteral("✓");
        case Check: return QStringLiteral("⚠");
        case NotReady: return QStringLiteral("✕");
        case ByHand: return QStringLiteral("○");
        default: return QStringLiteral("–");
    }
}

QList<PreshowCheck::Line> PreshowCheck::gather(Doc *doc, const Hooks &hooks, const SystemTuning::Probe &probe)
{
    QList<Line> lines;
    if (doc == nullptr)
        return lines;
    ShowStatus *status = ShowStatus::instance();
    const QList<ShowStatus::Entry> entries = status->allEntries();
    InputOutputMap *io = doc->inputOutputMap();

    /* Every universe reaching its node: the footer's output entries */
    {
        Line l;
        l.key = QStringLiteral("outputs");
        l.title = tr("Every universe reaches its node");
        QList<quint32> used;
        for (Fixture *fx : doc->fixtures())
            if (fx != nullptr && fx->isPatched() && !used.contains(fx->universe()))
                used << fx->universe();
        int sending = 0;
        for (Universe *u : io->universes())
            if (u != nullptr && u->outputPatchesCount() > 0)
                sending++;
        QStringList summaries, accepted;
        for (const ShowStatus::Entry &e : entries)
        {
            if (!isOutputKey(e.key))
                continue;
            if (status->isAccepted(e))
            {
                accepted << tr("Marked Not a Problem in Show Review: %1").arg(e.summary);
                continue;
            }
            summaries << e.summary;
            /* One line for each thing wrong; what a cause explains only as
               how many and which: the footer's list opens them. */
            if (e.items.size() > 1 || (e.items.size() == 1 && !e.summary.contains(e.items.first())))
                l.items << e.items;
            for (const ShowStatus::Part &p : e.parts)
                l.items << p.title;
            if (!l.fix && !status->actionLabel(e.key).isEmpty())
            {
                QVariantList data = (e.itemData.isEmpty() && !e.parts.isEmpty() ? e.parts.first().itemData
                                                                               : e.itemData).mid(0, 1);
                if (data.isEmpty() && !used.isEmpty())
                    data << used.first();
                l.fixLabel = status->actionLabel(e.key);
                l.fix = statusFix(e.key, data);
            }
        }
        if (!summaries.isEmpty())
        {
            l.state = NotReady;
            l.text = summaries.join(QStringLiteral("; ")) + QLatin1Char('.');
        }
        else if (used.isEmpty())
        {
            l.state = NotUsed;
            l.text = tr("No fixture is patched yet.");
        }
        else if (sending == 0)
        {
            l.state = NotReady;
            l.text = tr("No universe has an output: nothing reaches the rig.");
            l.fixLabel = status->actionLabel(QStringLiteral("connections.universe"));
            if (!l.fixLabel.isEmpty())
                l.fix = statusFix(QStringLiteral("connections.universe"), QVariantList() << used.first());
        }
        else
        {
            l.state = Ready;
            l.text = (sending == 1 ? tr("1 universe sending") : tr("%1 universes sending").arg(sending))
                     + tr(", and no node has stopped answering. Look at each node's own light too.");
        }
        l.items << accepted;
        lines << l;
    }

    const QList<SystemTuning::Item> items = SystemTuning::check(probe);
    auto performanceFix = [&hooks](Line *l) {
        if (!hooks.openPerformance)
            return;
        l->fixLabel = tr("Settings ▸ Performance…");
        l->fix = hooks.openPerformance;
    };

    /* macOS can refuse the app the network, silently */
    {
        Line l;
        l.key = QStringLiteral("localnetwork");
        l.title = tr("Local Network allowed");
        const SystemTuning::Item *it = itemOf(items, QStringLiteral("localnetwork"));
        if (it == nullptr)
        {
            l.state = NotUsed;
            l.text = probe.os == SystemTuning::OsMac ? tr("No Art-Net or sACN output to refuse.")
                                                     : tr("Only macOS asks for this.");
        }
        else if (it->status == SystemTuning::CanImprove)
        {
            l.state = NotReady;
            l.text = tr("Every network output is failing: macOS has most likely refused the app "
                        "the network.") + QLatin1Char(' ') + it->howTo;
            performanceFix(&l);
        }
        else if (it->status == SystemTuning::NotAvailable)
        {
            // Every output waits for its network: "allowed" isn't known.
            l.state = Check;
            l.text = tr("Can't tell yet: no network output is sending. Their networks are not here, "
                        "or the outputs are held.");
            for (const ShowStatus::Entry &e : entries)
                l.explained = l.explained || e.key.startsWith(QLatin1String("output."));
        }
        else
        {
            const int notSending = probe.failingOutputs + probe.waitingOutputs;
            l.state = Ready;
            l.text = notSending > 0
                ? tr("Allowed: %1 of %2 network outputs are sending.")
                      .arg(probe.networkOutputs - notSending).arg(probe.networkOutputs)
                : tr("Allowed: the network outputs are sending.");
        }
        lines << l;
    }

    /* The controllers the show is patched to */
    {
        Line l;
        l.key = QStringLiteral("pads");
        l.title = tr("Controllers connected");
        const QList<InputDeviceNotices::Device> pads = hooks.pads ? hooks.pads()
                                                                  : QList<InputDeviceNotices::Device>();
        QStringList here, away, elsewhere;
        quint32 awayUniverse = 0;
        for (const InputDeviceNotices::Device &d : pads)
        {
            const QString name = d.slotCount > 1 && !d.connected
                               ? tr("one of %1").arg(d.slotDevices.join(QStringLiteral(", ")))
                               : d.name;
            const QString row = tr("%1 (universe %2)").arg(name).arg(d.universe + 1);
            if (d.connected)
            {
                here << row;
            }
            else if (d.otherDesk)
            {
                /* The X-Touch at home, or one marked Not Used on This
                   Computer: nothing is missing here (as the footer says). */
                elsewhere << tr("%1: another desk's, not used on this computer").arg(row);
            }
            else
            {
                if (away.isEmpty())
                    awayUniverse = d.universe;
                away << row;
            }
        }
        if (pads.isEmpty())
        {
            l.state = NotUsed;
            l.text = tr("No pad or MIDI surface is patched in this show.");
        }
        else if (!away.isEmpty())
        {
            l.state = NotReady;
            l.text = (away.count() == 1 ? tr("1 not connected") : tr("%1 not connected").arg(away.count()))
                     + tr(": turn it on, charge it or plug it in.");
            l.items = away;
            const QString key = QStringLiteral("connections.universe");
            if (!status->actionLabel(key).isEmpty())
            {
                l.fixLabel = status->actionLabel(key);
                l.fix = statusFix(key, QVariantList() << awayUniverse);
            }
        }
        else if (here.isEmpty())
        {
            l.state = NotUsed;
            l.text = tr("None of this show's controllers is used on this computer.");
            l.items = elsewhere;
        }
        else
        {
            l.state = Ready;
            l.text = here.count() == 1 ? tr("1 connected.") : tr("%1 connected.").arg(here.count());
            l.items = here + elsewhere;
        }
        lines << l;
    }

    /* Board Q441: what the Run tab plays, what the pad does, whether a
       phone may GO -- each set here in one click. */
    {
        Line l;
        l.key = QStringLiteral("runlist");
        l.title = tr("The list Run plays");
        ShowTreeController *st = doc->showTree();
        // The Run tab's box's choices, as they are now.
        auto choices = [](Doc *d) {
            QList<QPair<QString, quint32>> lists;
            ShowTreeController *tree = d->showTree();
            if (tree == nullptr)
                return lists;
            const ShowTree::Production *cur = tree->production(tree->currentProduction());
            lists << qMakePair(cur == nullptr ? tr("The main cue list")
                                              : tr("Current production (%1)").arg(cur->name),
                               ShowTree::invalidId());
            for (const ShowTree::Production &p : tree->productions())
                for (quint32 lid : tree->playableLists(p.id))
                    lists << qMakePair(QStringLiteral("%1 · %2").arg(p.name, tree->cueList(lid)->name), lid);
            return lists;
        };
        const QList<QPair<QString, quint32>> lists = choices(doc);
        const Chaser *ch = CueRunner::runTabChaser(doc);
        quint32 lid = ShowTree::invalidId();
        const quint32 pid = ch != nullptr && st != nullptr ? st->productionOfChaser(ch->id(), &lid)
                                                           : ShowTree::invalidId();
        const ShowTree::Production *prod = st != nullptr ? st->production(pid) : nullptr;
        const ShowTree::CueList *list = st != nullptr ? st->cueList(lid) : nullptr;
        const QString name = prod != nullptr && list != nullptr ? QStringLiteral("%1 · %2").arg(prod->name, list->name)
                             : ch != nullptr ? ch->name() : QString();
        if (ch == nullptr && lists.count() <= 1)
        {
            l.state = NotUsed;
            l.text = tr("No cue list yet: the Run tab has nothing to play.");
        }
        else if (ch == nullptr)
        {
            const quint32 chosen = doc->controlMap()->runTabList();
            l.state = NotReady;
            l.text = chosen != ShowTree::invalidId() && (st == nullptr || st->cueList(chosen) == nullptr)
                   ? tr("The Run tab's list is gone: GO has nothing to play.")
                   : tr("The current production has no main cue list: GO has nothing to play.");
        }
        else if (ch->stepsCount() == 0)
        {
            l.state = NotReady;
            l.text = tr("%1 has no cues: GO has nothing to play.").arg(name);
        }
        else
        {
            l.state = Ready;
            l.text = (ch->stepsCount() == 1 ? tr("%1, 1 cue.").arg(name)
                                            : tr("%1, %2 cues.").arg(name).arg(ch->stepsCount()))
                     + QLatin1Char(' ') + tr("The Run tab's GO, a board's GO and the pad play it.");
        }
        // More than one list to choose from: pick it here.
        if (lists.count() > 2 || (ch == nullptr && lists.count() > 1))
        {
            l.fixLabel = tr("Change…");
            l.fix = [doc, choices](QWidget *parent) {
                // Read when it opens: the lists may have changed since the line was drawn.
                const QList<QPair<QString, quint32>> lists = choices(doc);
                QMenu *menu = new QMenu(parent);
                menu->setObjectName(QStringLiteral("preshowRunListMenu"));
                menu->setAttribute(Qt::WA_DeleteOnClose);
                const quint32 now = doc->controlMap()->runTabList();
                for (const auto &item : lists)
                {
                    QAction *a = menu->addAction(item.first);
                    a->setCheckable(true);
                    a->setChecked(item.second == now);
                    const quint32 id = item.second;
                    QObject::connect(a, &QAction::triggered, doc, [doc, id]() {
                        doc->controlMap()->setRunTabList(id);
                    });
                }
                menu->popup(QCursor::pos());
            };
        }
        lines << l;
    }

    {
        Line l;
        l.key = QStringLiteral("padrole");
        l.title = tr("The game pad's job");
        ProgrammerController *pc = doc->programmer();
        PadRun *run = pc != nullptr ? pc->padRun() : nullptr;
        QString padName;
        if (hooks.gamePad)
            padName = hooks.gamePad();
        else if (pc != nullptr && pc->focusController().present)
            padName = pc->focusController().name;
        if (run == nullptr || padName.isEmpty())
        {
            l.state = NotUsed;
            l.text = run != nullptr && run->isEnabled()
                   ? tr("No game pad connected. One that connects runs the show.")
                   : tr("No game pad connected.");
        }
        else if (!PadRun::padRunSupported())
        {
            l.state = NotUsed;
            l.text = PadRun::notSupportedText();
        }
        else if (run->isEnabled())
        {
            l.state = Ready;
            l.text = tr("%1 runs the show: LB + RB arms it, then hold LT and press A for GO.").arg(padName);
        }
        else
        {
            l.state = Check;
            l.text = tr("%1 is on Tools: it can't GO or Back. Use it for running if it is the show's pad.")
                         .arg(padName);
            l.fixLabel = tr("Use for Running");
            l.fix = [run](QWidget *) { run->setEnabled(true); };
        }
        lines << l;
    }

    {
        Line l;
        l.key = QStringLiteral("phonego");
        l.title = tr("GO from the phone");
        ShowOperate *op = doc->operateSettings();
        if (op->remoteGo() && op->hasPin())
        {
            l.state = Ready;
            l.text = tr("On: the phone Run page can GO once it is given the show's PIN.");
        }
        else if (op->remoteGo())
        {
            // Anyone on the network: worth a look, never green.
            l.state = Check;
            l.text = tr("On, and the show has no PIN: any phone that opens the Run page can GO. Set a PIN in "
                        "Settings ▸ Operate & PIN (Design), or turn phone GO off.");
            l.fixLabel = tr("Turn Phone GO Off");
            l.fix = [doc](QWidget *parent) { ShowSettingsDialog::setPhoneGo(doc, parent, false); };
        }
        else
        {
            l.state = NotUsed;
            l.text = tr("Off: the phone Run page follows the show but can't GO.");
            l.fixLabel = tr("Allow Phone GO");
            l.fix = [doc](QWidget *parent) { ShowSettingsDialog::setPhoneGo(doc, parent, true); };
        }
        lines << l;
    }

    /* The show's hazards (hazard workflow): their nodes, whom each needs, the kill, the
       lockout. Never in Operate's way: one that isn't cleared stays off and
       the show goes on. */
    {
        Line l;
        l.key = QStringLiteral("hazards");
        l.title = tr("Hazards");
        OutputRuleKeeper *k = doc->outputRuleKeeper();
        const DeskRecord *desk = doc->deskRecord();
        const QList<quint32> cued = k != nullptr ? k->hazardsCued() : QList<quint32>();
        QStringList alone, noKey;
        QHash<quint32, QStringList> away;       // a spotter with no phone here: their hazards
        for (quint32 id : cued)
        {
            const Fixture *fx = doc->fixture(id);
            if (fx == nullptr)
                continue;
            const QList<quint32> list = k->spottersOf(id);
            if (list.isEmpty())
                alone << fx->name();
            for (quint32 s : list)
            {
                if (s != OutputRuleKeeper::kBoardOperator)
                {
                    if (!k->spotterPhoneHere(s))
                        away[s] << fx->name();
                    continue;
                }
                QList<DeskRecord::Role> roles;
                if (!k->isBurstHazard(id))
                    roles << DeskRecord::HazardArm;
                if (k->needsHold(id))
                    roles << DeskRecord::HazardHold;
                for (const DeskRecord::Role role : std::as_const(roles))
                    if (desk == nullptr || !desk->isLive(role))
                        noKey << tr("%1: the Board operator's %2 can't be pressed (%3)")
                                     .arg(fx->name(), DeskRecord::roleName(role),
                                          desk != nullptr ? desk->stateText(role) : tr("not set"));
            }
        }
        for (const QString &name : std::as_const(alone))
            l.items << tr("%1: NO SPOTTER, so it never fires").arg(name);
        for (const OutputRuleKeeper::Spotter &p : k != nullptr ? k->spotterPeople() : QList<OutputRuleKeeper::Spotter>())
            if (away.contains(p.id))
                l.items << (k->spotterPhones()
                                ? tr("%1's phone is not here, so %2 won't fire").arg(p.name, away.value(p.id).join(QStringLiteral(", ")))
                                : tr("Phones are off for this show, so %1 has none and %2 won't fire")
                                      .arg(p.name, away.value(p.id).join(QStringLiteral(", "))));
        const HazardPath path = hazardPath(doc, cued);
        l.items << path.wrong << path.explained << noKey;
        const bool killLive = desk != nullptr && desk->isLive(DeskRecord::HazardKill);
        const bool killSet = desk != nullptr && desk->isSet(DeskRecord::HazardKill);
        if (!killLive)
            l.items << (killSet ? tr("Hazard kill can't be pressed: %1").arg(desk->stateText(DeskRecord::HazardKill))
                                : tr("No Hazard kill is set on this computer: no button here turns them all off at once"));
        const bool locked = k != nullptr && k->hazardsLockedOut();
        auto settings = [doc](QWidget *parent) { ShowSettingsDialog::openPage(doc, parent, ShowSettingsDialog::Hazards); };
        auto keys = [doc](QWidget *parent) { ControlSurfacesWindow::open(doc, parent, ControlSurfacesWindow::HazardsTab); };
        if (cued.isEmpty())
        {
            l.state = NotUsed;
            l.text = tr("Nothing in this show fires a hazard.");
            l.items.clear();
        }
        else if (locked)
        {
            l.state = NotReady;
            l.text = tr("LOCKED OUT: no cue fires a hazard until they are unlocked. Unlocked, each one still waits "
                        "for its spotters.");
            l.fixLabel = tr("Unlock Hazards");
            l.fix = [doc](QWidget *) { doc->outputRuleKeeper()->setHazardLockout(false); };
        }
        else if (!path.wrong.isEmpty())
        {
            l.state = NotReady;
            l.text = tr("DMX isn't known to reach every hazard.");
            const QString key = QStringLiteral("connections.universe");
            if (path.universe != UINT_MAX && !status->actionLabel(key).isEmpty())
            {
                l.fixLabel = status->actionLabel(key);
                l.fix = statusFix(key, QVariantList() << path.universe);
            }
        }
        else if (!alone.isEmpty() || !away.isEmpty())
        {
            l.state = NotReady;
            l.text = tr("Not every spotter is here. The show can go on; a hazard they haven't cleared stays off.");
            if (away.isEmpty())
                l.text = tr("A hazard has nobody to clear it. The show can go on without it.");
            l.fixLabel = tr("Spotters…");
            l.fix = settings;
        }
        else if (!noKey.isEmpty() || !killLive)
        {
            // The spotters' phones can kill too: with no kill set here, look; a dead one looks done and isn't.
            l.state = !noKey.isEmpty() || killSet ? NotReady : Check;
            l.text = tr("This computer's hazard buttons aren't ready.");
            l.fixLabel = tr("Hazard Buttons…");
            l.fix = keys;
        }
        else if (!path.explained.isEmpty())
        {
            // The outputs line has the cause; here, which hazards it means.
            l.state = NotReady;
            l.explained = true;
            l.text = tr("DMX doesn't reach every hazard, for the reason the outputs have above.");
        }
        else if (!path.unknown.isEmpty())
        {
            l.state = Check;
            l.text = tr("Every spotter is here and Hazard kill works. Whether DMX reaches %1 can't be checked from "
                        "here: its output never answers. Look at the unit.")
                         .arg(path.unknown.join(QStringLiteral(", ")));
        }
        else
        {
            l.state = Ready;
            l.text = tr("Every spotter is here, each hazard's node answers, Hazard kill works, and nothing is locked "
                        "out.");
        }
        lines << l;
    }

    /* Show Review: the show's design */
    {
        Line l;
        l.key = QStringLiteral("review");
        l.title = tr("Show Review");
        const ShowReview::Result &r = doc->showReview()->lastResult();
        const int blockers = r.open[ReviewFinding::Blocker];
        const int warnings = r.open[ReviewFinding::Warning];
        QString first;
        for (const ReviewFinding &f : r.findings)
        {
            if (!f.isOpen() || f.severity != ReviewFinding::Blocker)
                continue;
            if (first.isEmpty())
                first = f.key();
            if (l.items.count() < 4)
                l.items << QStringLiteral("%1: %2").arg(f.check, f.message);
        }
        if (!r.ran)
        {
            l.state = Check;
            l.text = tr("Not checked yet.");
        }
        else if (blockers > 0)
        {
            l.state = NotReady;
            l.text = (blockers == 1 ? tr("1 blocker open.") : tr("%1 blockers open.").arg(blockers))
                     + (warnings == 1 ? QLatin1Char(' ') + tr("1 warning.")
                        : warnings > 1 ? QLatin1Char(' ') + tr("%1 warnings.").arg(warnings) : QString());
        }
        else if (warnings > 0)
        {
            l.state = Check;
            l.text = warnings == 1 ? tr("No blockers; 1 warning open: fix it, or mark it Not a Problem.")
                             : tr("No blockers; %1 warnings open: fix each one, or mark it Not a Problem.").arg(warnings);
        }
        else
        {
            l.state = Ready;
            l.text = tr("No blockers or warnings open.");
        }
        if (l.state != Ready)
        {
            l.fixLabel = tr("Open Show Review");
            l.fix = [doc, first](QWidget *parent) {
                ShowReviewPanel *panel = ShowReviewPanel::canOpenShared() ? ShowReviewPanel::openShared()
                                                                         : nullptr;
                if (panel == nullptr)
                {
                    panel = new ShowReviewPanel(doc, parent);
                    panel->setAttribute(Qt::WA_DeleteOnClose);
                    panel->show();
                }
                if (!first.isEmpty())
                    panel->selectFinding(first);
            };
        }
        lines << l;
    }

    /* The readiness footer: everything it says that no line above covers */
    {
        Line l;
        l.key = QStringLiteral("readiness");
        l.title = tr("The footer's readiness list");
        bool error = false;
        for (const ShowStatus::Entry &e : entries)
        {
            if (coveredElsewhere(e.key) || e.severity == ShowStatus::Ok)
                continue;
            error = error || e.severity == ShowStatus::Error;
            l.items << e.summary;
        }
        if (l.items.isEmpty())
        {
            l.state = Ready;
            l.text = tr("Nothing else is listed as not ready.");
        }
        else
        {
            l.state = error ? NotReady : Check;
            l.text = l.items.count() == 1 ? tr("1 more thing listed as not ready.")
                                         : tr("%1 more things listed as not ready.").arg(l.items.count());
            l.fixLabel = tr("Show Details…");
            l.fix = [](QWidget *parent) {
                ShowStatusDialog *dlg = new ShowStatusDialog(parent);
                dlg->setAttribute(Qt::WA_DeleteOnClose);
                dlg->show();
            };
        }
        lines << l;
    }

    /* Mains */
    {
        Line l;
        l.key = QStringLiteral("power");
        l.title = tr("Mains power");
        const SystemTuning::Item *it = itemOf(items, QStringLiteral("power"));
        if (it == nullptr || it->status == SystemTuning::NotAvailable)
        {
            l.state = NotUsed;
            l.text = tr("This computer doesn't say. Check the charger is in.");
        }
        else if (it->status == SystemTuning::CanImprove)
        {
            const bool low = probe.batteryPercent >= 0 && probe.batteryPercent < 25;
            l.state = low ? NotReady : Check;
            l.text = probe.batteryPercent >= 0
                   ? tr("On battery, %1%: plug it in. The show stops when the battery does.").arg(probe.batteryPercent)
                   : tr("On battery: plug it in. The show stops when the battery does.");
        }
        else
        {
            l.state = Ready;
            l.text = tr("Plugged in.");
        }
        lines << l;
    }

    /* The clips' screens, when a clip has one of its own */
    {
        QStringList missing;
        int wanting = 0;
        for (Function *f : doc->functionsByType(Function::VideoType))
        {
            Video *video = qobject_cast<Video *>(f);
            if (video == nullptr || video->screen() < 1)
                continue;
            ++wanting;
            if (VideoWidget::screenMissing(video))
                missing << tr("%1: Screen %2").arg(video->name()).arg(video->screen() + 1);
        }
        if (wanting > 0)
        {
            Line l;
            l.key = QStringLiteral("videoscreens");
            l.title = tr("Video screens connected");
            l.state = missing.isEmpty() ? Ready : NotReady;
            l.text = missing.isEmpty() ? tr("Every clip's screen is there.")
                                       : tr("A clip's screen isn't connected: it would play in a small window here. "
                                            "Plug the projector in, or pick another screen in the clip's editor.");
            l.items = missing;
            lines << l;
        }
    }

    /* The screen */
    {
        Line l;
        l.key = QStringLiteral("screen");
        l.title = tr("Screen stays awake");
        const SystemTuning::Item *it = itemOf(items, QStringLiteral("screenlock"));
        if (it == nullptr || it->status == SystemTuning::NotAvailable)
        {
            l.state = NotUsed;
            l.text = tr("This computer doesn't say.");
        }
        else if (it->status == SystemTuning::Good)
        {
            l.state = Ready;
            l.text = probe.keepDisplayAwake && probe.fullSpeedInOperate
                   ? tr("Held awake during Operate (Settings ▸ Performance).")
                   : it->state.left(1).toUpper() + it->state.mid(1) + QLatin1Char('.');
        }
        else
        {
            l.state = Check;
            l.text = (it->state.isEmpty() ? QString() : it->state.left(1).toUpper() + it->state.mid(1) + QStringLiteral(". "))
                     + it->howTo;
            performanceFix(&l);
        }
        lines << l;
    }

    /* Wi-Fi */
    {
        Line l;
        l.key = QStringLiteral("wifi");
        l.title = tr("DMX off Wi-Fi");
        const SystemTuning::Item *it = itemOf(items, QStringLiteral("wifi"));
        if (it == nullptr)
        {
            l.state = NotUsed;
            l.text = tr("This computer doesn't say.");
        }
        else if (it->status == SystemTuning::CanImprove && it->important)
        {
            l.state = Check;
            l.text = tr("Art-Net or sACN goes out over Wi-Fi: it arrives in bursts. Send it wired.");
            performanceFix(&l);
        }
        else
        {
            l.state = Ready;
            l.text = it->status == SystemTuning::Good ? tr("No Wi-Fi in use.")
                                                      : tr("Wi-Fi is up; no Art-Net or sACN output uses it.");
        }
        lines << l;
    }

    /* The rest of Settings ▸ Performance that matters during Operate */
    {
        Line l;
        l.key = QStringLiteral("computer");
        l.title = tr("This computer, for the show");
        static const QStringList shown { QStringLiteral("localnetwork"), QStringLiteral("power"),
                                         QStringLiteral("screenlock"), QStringLiteral("wifi") };
        for (const SystemTuning::Item &it : SystemTuning::importantProblems(items))
            if (!shown.contains(it.key))
                l.items << QStringLiteral("%1: %2").arg(it.title, it.state);
        if (l.items.isEmpty())
        {
            l.state = Ready;
            l.text = tr("Nothing important in Settings ▸ Performance is off.");
        }
        else
        {
            l.state = Check;
            l.text = (l.items.count() == 1 ? tr("1 thing") : tr("%1 things").arg(l.items.count()))
                     + tr(" in Settings ▸ Performance can make DMX frames late.");
            performanceFix(&l);
        }
        lines << l;
    }

    /* Autosave */
    {
        Line l;
        l.key = QStringLiteral("autosave");
        l.title = tr("Autosave on");
        const QString failed = hooks.autosaveFailure ? hooks.autosaveFailure() : QString();
        if (!hooks.autosaveOn)
        {
            l.state = NotUsed;
            l.text = tr("Not known here.");
        }
        else if (!failed.isEmpty())
        {
            l.state = NotReady;
            l.text = tr("The last autosave failed: %1. Save the show (⌘S).").arg(failed);
        }
        else if (!hooks.autosaveOn())
        {
            l.state = Check;
            l.text = tr("Autosave is off: a crash loses everything since the last save.");
            if (hooks.turnAutosaveOn)
            {
                l.fixLabel = tr("Turn It On");
                l.fix = [hooks](QWidget *) { hooks.turnAutosaveOn(); };
            }
        }
        else
        {
            l.state = Ready;
            const int minutes = hooks.autosaveMinutes ? hooks.autosaveMinutes() : 0;
            l.text = minutes > 0 ? minutes == 1 ? tr("A recovery copy every minute.")
                                 : tr("A recovery copy every %1 minutes.").arg(minutes) : tr("On.");
        }
        lines << l;
    }

    /* The channel check: a person in the room */
    {
        Line l;
        l.key = QStringLiteral("walk");
        l.title = tr("Channel check");
        l.state = ByHand;
        l.text = tr("Walk every light from the pad: Quick Focus, the other heads dark, lights one at a "
                    "time and RB steps to the next. Watch each one come up.");
        if (hooks.quickFocus)
        {
            l.fixLabel = tr("Quick Focus…");
            l.fix = hooks.quickFocus;
            if (doc->mode() == Doc::Operate)
                l.text += QLatin1Char(' ') + tr("It runs in Design: do it before going to Operate.");
        }
        lines << l;
    }
    return lines;
}

/*****************************************************************************
 * The page
 *****************************************************************************/

PreshowCheck::PreshowCheck(Doc *doc, QWidget *parent)
    : QDialog(parent)
    , m_doc(doc)
{
    setObjectName(QStringLiteral("preshowCheck"));
    setWindowTitle(tr("Before the House Opens"));
    setProperty("helpTopic", QString::fromLatin1(kHelp));

    QVBoxLayout *lay = new QVBoxLayout(this);
    QHBoxLayout *top = new QHBoxLayout;
    m_summary = new QLabel(this);
    m_summary->setObjectName(QStringLiteral("preshowSummary"));
    QFont big = m_summary->font();
    big.setBold(true);
    big.setPointSizeF(big.pointSizeF() * 1.25);
    m_summary->setFont(big);
    top->addWidget(m_summary, 1);
    m_when = new QLabel(this);
    m_when->setObjectName(QStringLiteral("preshowWhen"));
    m_when->setEnabled(false);
    top->addWidget(m_when);
    m_again = new QPushButton(tr("Check Again"), this);
    m_again->setObjectName(QStringLiteral("preshowAgain"));
    m_again->setToolTip(tr("Run Show Review and look at this computer again"));
    connect(m_again, &QPushButton::clicked, this, &PreshowCheck::refresh);
    top->addWidget(m_again);
    lay->addLayout(top);

    m_scroll = new QScrollArea(this);
    m_scroll->setObjectName(QStringLiteral("preshowLines"));
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    lay->addWidget(m_scroll, 1);

    QHBoxLayout *bottom = new QHBoxLayout;
    m_checklist = new QPushButton(tr("Dress-Rehearsal Checklist"), this);
    m_checklist->setObjectName(QStringLiteral("preshowChecklist"));
    m_checklist->setToolTip(tr("What to check in the room that the app can't see: candles, lanterns, "
                               "fountains, lasers, the follow spot, power"));
    connect(m_checklist, &QPushButton::clicked, this, []() { HelpBrowser::open(QString::fromLatin1(kHelp)); });
    bottom->addWidget(m_checklist);
    bottom->addStretch(1);
    /* Offered by the Operate switch (Q441): on to Operate, or stay. */
    m_operateBar = new QWidget(this);
    m_operateBar->setObjectName(QStringLiteral("preshowOperateBar"));
    QHBoxLayout *ob = new QHBoxLayout(m_operateBar);
    ob->setContentsMargins(0, 0, 0, 0);
    m_goOperate = new QPushButton(tr("Go to Operate"), m_operateBar);
    m_goOperate->setObjectName(QStringLiteral("preshowGoOperate"));
    m_goOperate->setToolTip(tr("Run the show: switch to Operate now (no cue plays or stops until GO)."));
    connect(m_goOperate, &QPushButton::clicked, this, &PreshowCheck::goOperate);
    ob->addWidget(m_goOperate);
    m_operateBar->hide();
    /* The show's choice, saved the moment it is ticked (whether Operate
       follows or not), and unticked here again to have it back. */
    m_dontOffer = new QCheckBox(tr("Don't show this before Operate for this show"), this);
    m_dontOffer->setObjectName(QStringLiteral("preshowDontOffer"));
    m_dontOffer->setToolTip(tr("Saved with the show. Show Review ▸ Before the House Opens… still opens it; "
                               "untick this here to have it offered again."));
    m_dontOffer->setChecked(m_doc != nullptr && !m_doc->operateSettings()->preshowFirst());
    connect(m_dontOffer, &QCheckBox::toggled, this, [this](bool on) {
        if (m_doc != nullptr)
            m_doc->operateSettings()->setPreshowFirst(!on);
    });
    bottom->addWidget(m_dontOffer);
    bottom->addWidget(m_operateBar);
    QDialogButtonBox *box = new QDialogButtonBox(QDialogButtonBox::Close, this);
    m_close = box->button(QDialogButtonBox::Close);
    connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);
    bottom->addWidget(box);
    lay->addLayout(bottom);

    /* The sources change under it: redraw a moment later, without probing */
    m_later = new QTimer(this);
    m_later->setSingleShot(true);
    m_later->setInterval(150);
    connect(m_later, &QTimer::timeout, this, &PreshowCheck::rebuild);
    connect(ShowStatus::instance(), &ShowStatus::changed, m_later, qOverload<>(&QTimer::start));
    if (m_doc != nullptr)
    {
        connect(m_doc->showReview(), &ShowReview::reviewed, m_later, qOverload<>(&QTimer::start));
        connect(m_doc, &Doc::modeChanged, m_later, qOverload<>(&QTimer::start));
        // In Operate by another way: nothing to offer.
        connect(m_doc, &Doc::modeChanged, this, [this]() {
            if (m_doc->mode() != Doc::Design)
                offerOperate(nullptr);
        });
        connect(m_doc, &Doc::rehearsalModeChanged, this, [this]() { offerOperate(nullptr); });
        // The lines Q441 added follow what they read.
        connect(m_doc->operateSettings(), &ShowOperate::settingsChanged, m_later, qOverload<>(&QTimer::start));
        connect(m_doc->operateSettings(), &ShowOperate::settingsChanged, this, [this]() {
            const QSignalBlocker block(m_dontOffer);
            m_dontOffer->setChecked(!m_doc->operateSettings()->preshowFirst());
        });
        connect(m_doc->showTree(), &ShowTreeController::changed, m_later, qOverload<>(&QTimer::start));
        connect(m_doc->showTree(), &ShowTreeController::currentProductionChanged,
                m_later, qOverload<>(&QTimer::start));
        /* A node's first answer is no trouble gone, so nothing signals it:
           looked at while the page is open and the show has hazards. */
        QTimer *paths = new QTimer(this);
        paths->setInterval(2000);
        connect(paths, &QTimer::timeout, this, [this]() {
            const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
            if (!isVisible() || k == nullptr || k->hazards().isEmpty())
                return;
            const HazardPath now = hazardPath(m_doc, k->hazards());
            const QStringList said = QStringList(now.wrong) << now.explained << now.unknown;
            if (said != m_hazardPaths)
            {
                m_hazardPaths = said;
                m_later->start();
            }
        });
        paths->start();
        connect(m_doc->controlMap(), &ControlMap::runTabListChanged, m_later, qOverload<>(&QTimer::start));
        connect(m_doc->outputRuleKeeper(), &OutputRuleKeeper::hazardsChanged, m_later, qOverload<>(&QTimer::start));
        connect(m_doc->deskRecord(), &DeskRecord::changed, m_later, qOverload<>(&QTimer::start));
        connect(m_doc->programmer()->padRun(), &PadRun::enabledChanged, m_later, qOverload<>(&QTimer::start));
        connect(m_doc->programmer(), &ProgrammerController::focusControllerChanged,
                m_later, qOverload<>(&QTimer::start));
    }

    resize(720, 620);
    refresh();
}

PreshowCheck::Line PreshowCheck::line(const QString &key) const
{
    for (const Line &l : m_lines)
        if (l.key == key)
            return l;
    return Line();
}

void PreshowCheck::refresh()
{
    if (m_doc == nullptr)
        return;
    if (s_hooks.probe)
    {
        m_probe = s_hooks.probe();
    }
    else
    {
        m_probe = SystemTuning::probeDoc(m_doc);
        SystemTuning::probeHost(&m_probe, m_doc->mode() != Doc::Operate);
        if (SystemTuning::instance() != nullptr)
            SystemTuning::instance()->rememberLook(&m_probe);
    }
    m_doc->showReview()->run();      // reviewed() redraws too; this is now
    m_when->setText(tr("Checked %1").arg(QLocale().toString(QTime::currentTime(), QLocale::ShortFormat)));
    rebuild();
}

void PreshowCheck::rebuild()
{
    m_later->stop();
    m_lines = gather(m_doc, s_hooks, m_probe);
    m_stateLabels.clear();
    m_fixButtons.clear();

    const bool dark = palette().color(QPalette::Window).lightness() < 128;
    auto colour = [dark](State s) {
        switch (s)
        {
            case Ready: return QColor(dark ? "#5cc160" : "#2e7d32");
            case Check: return QColor(dark ? "#f0b429" : "#a05a00");
            case NotReady: return QColor(dark ? "#ff6b5e" : "#c0392b");
            default: return QColor();
        }
    };

    QWidget *content = new QWidget;
    content->setObjectName(QStringLiteral("preshowContent"));
    QGridLayout *grid = new QGridLayout(content);
    // The fix sits by its line, not across a wide screen: the words stop
    // at a reading width and what is left goes after the buttons.
    grid->setColumnStretch(1, 4);
    grid->setColumnStretch(3, 1);
    grid->addItem(new QSpacerItem(0, 0, QSizePolicy::Expanding, QSizePolicy::Minimum), 0, 3);
    grid->setHorizontalSpacing(14);
    grid->setVerticalSpacing(12);
    int notReady = 0, check = 0, row = 0;
    for (const Line &l : m_lines)
    {
        notReady += l.state == NotReady && !l.explained;
        check += l.state == Check && !l.explained;

        QLabel *state = new QLabel(stateSymbol(l.state) + QLatin1Char(' ') + stateWord(l.state), content);
        state->setObjectName(QStringLiteral("preshowState_") + l.key);
        QFont bold = state->font();
        bold.setBold(true);
        state->setFont(bold);
        const QColor c = colour(l.state);
        if (c.isValid())
            state->setStyleSheet(QStringLiteral("QLabel { color: %1; }").arg(c.name()));
        else
            state->setEnabled(l.state == ByHand);
        state->setMinimumWidth(state->fontMetrics().horizontalAdvance(QStringLiteral("✕ Not ready")) + 8);
        grid->addWidget(state, row, 0, Qt::AlignTop);

        QString html = QStringLiteral("<b>%1</b><br>%2").arg(l.title.toHtmlEscaped(), l.text.toHtmlEscaped());
        for (const QString &item : l.items)
            html += QStringLiteral("<br>&nbsp;&nbsp;• ") + item.toHtmlEscaped();
        QLabel *text = new QLabel(html, content);
        text->setObjectName(QStringLiteral("preshowText_") + l.key);
        text->setTextFormat(Qt::RichText);
        text->setWordWrap(true);
        text->setTextInteractionFlags(Qt::TextSelectableByMouse);
        text->setMaximumWidth(text->fontMetrics().averageCharWidth() * 100);
        grid->addWidget(text, row, 1, Qt::AlignTop);

        if (l.fix && !l.fixLabel.isEmpty())
        {
            QPushButton *fix = new QPushButton(l.fixLabel, content);
            fix->setObjectName(QStringLiteral("preshowFix_") + l.key);
            const QString key = l.key;
            connect(fix, &QPushButton::clicked, this, [this, key]() { runFix(key); });
            grid->addWidget(fix, row, 2, Qt::AlignTop);
            m_fixButtons.insert(l.key, fix);
        }
        m_stateLabels.insert(l.key, state);
        row++;
    }
    grid->setRowStretch(row, 1);
    m_scroll->setWidget(content);       // the last one goes

    if (notReady > 0)
        m_summary->setText(stateSymbol(NotReady) + QLatin1Char(' ')
                           + tr("Not ready: %1 to fix").arg(notReady)
                           + (check > 0 ? tr(", %1 to check").arg(check) : QString()));
    else if (check > 0)
        m_summary->setText(stateSymbol(Check) + QLatin1Char(' ') + tr("Nothing stops the show; %1 to check").arg(check));
    else
        m_summary->setText(stateSymbol(Ready) + QLatin1Char(' ') + tr("Ready for the house"));
    m_notReady = notReady;
    answerReturn();
    const QColor c = colour(notReady > 0 ? NotReady : check > 0 ? Check : Ready);
    m_summary->setStyleSheet(QStringLiteral("QLabel { color: %1; }").arg(c.name()));
}

void PreshowCheck::offerOperate(const std::function<void()> &goOperate)
{
    m_goOperateFn = goOperate;
    const bool on = bool(goOperate);
    m_answer = nullptr;
    m_operateBar->setVisible(on);
    {
        const QSignalBlocker block(m_dontOffer);
        m_dontOffer->setChecked(m_doc != nullptr && !m_doc->operateSettings()->preshowFirst());
    }
    m_goOperate->setAutoDefault(on);
    if (m_close != nullptr)
    {
        m_close->setDefault(false);
        m_close->setAutoDefault(true);
        m_close->setText(!on                                               ? tr("Close")
                         : m_doc != nullptr && m_doc->isRehearsalMode() ? tr("Stay in Rehearsal")
                                                                        : tr("Stay in Design"));
    }
    answerReturn();
}

/* Return answers what the page just said: on to Operate, or, with something
   Not ready, no further -- Go to Operate is the button beside it. It went on
   to Operate whatever the page said. */
void PreshowCheck::answerReturn()
{
    if (!isOfferingOperate() || m_close == nullptr)
    {
        m_goOperate->setDefault(false);
        return;
    }
    QPushButton *answer = m_notReady > 0 ? m_close : m_goOperate;
    QPushButton *other = m_notReady > 0 ? m_goOperate : m_close;
    if (answer->isDefault() && answer == m_answer)
        return;
    // A line got ready, or stopped being so: the keyboard follows, unless it is on a line's own button.
    const bool here = m_answer == nullptr || !isVisible() || focusWidget() == nullptr || other->hasFocus();
    m_answer = answer;
    other->setDefault(false);
    answer->setDefault(true);
    if (here)
        answer->setFocus();
}

void PreshowCheck::goOperate()
{
    const std::function<void()> go = m_goOperateFn;
    offerOperate(nullptr);
    close();
    if (go)
        go();
}

void PreshowCheck::runFix(const QString &key)
{
    const Line l = line(key);
    if (!l.fix)
        return;
    l.fix(this);
    /* A fix done here (autosave on) shows a moment later -- not now: the
       button pressed is in the rows a redraw replaces. One done elsewhere
       shows as its source changes. */
    m_later->start();
}

/*****************************************************************************
 * The shared page
 *****************************************************************************/

void PreshowCheck::setShared(Doc *doc, QWidget *parent)
{
    s_doc = doc;
    s_parent = parent;
}

PreshowCheck *PreshowCheck::shared()
{
    return s_shared.data();
}

PreshowCheck *PreshowCheck::openShared()
{
    if (s_doc == nullptr)
        return nullptr;
    if (s_shared.isNull())
    {
        s_shared = new PreshowCheck(s_doc, s_parent.data());
        s_shared->setAttribute(Qt::WA_DeleteOnClose);
    }
    else
    {
        s_shared->refresh();
    }
    s_shared->offerOperate(nullptr);   // the Operate switch offers it itself
    s_shared->show();
    s_shared->raise();
    s_shared->activateWindow();
    return s_shared.data();
}

PreshowCheck *PreshowCheck::openFor(Doc *doc, QWidget *parent)
{
    if (s_doc != nullptr)
        return openShared();
    PreshowCheck *page = new PreshowCheck(doc, parent);
    page->setAttribute(Qt::WA_DeleteOnClose);
    page->show();
    return page;
}
