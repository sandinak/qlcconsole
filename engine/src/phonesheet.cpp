/*
  Q Light Controller Plus - qlcconsole
  phonesheet.cpp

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

#include <QHash>
#include <QObject>
#include <QSet>
#include <algorithm>

#include "showtreecontroller.h"
#include "outputrulekeeper.h"
#include "showtreemodel.h"
#include "fixturerest.h"
#include "phonesheet.h"
#include "crewcalls.h"
#include "stagemachines.h"
#include "function.h"
#include "fixture.h"
#include "doc.h"

using namespace ShowTree;

namespace
{
bool isOn(const QByteArray &levels)
{
    return std::any_of(levels.cbegin(), levels.cend(), [](char c) { return c != 0; });
}

/** One cue as it plays, and what every phone user needs of it */
struct Played
{
    PhoneSheet::Cue cue;
    QHash<quint32, QByteArray> levels;      // the hazards' and the machinery's
    QHash<quint32, QByteArray> before;      // the same in the cue before it
    QList<CrewCall> calls;
};

/** Every cue of the show in the order GO plays them, the skipped left out */
QList<Played> playedCues(const Doc *doc, const QSet<quint32> &watched)
{
    QList<Played> out;
    ShowTreeController *st = doc->showTree();
    if (st == nullptr)
        return out;
    QList<quint32> lists;
    for (const Production &p : st->productions())
        lists << st->playableLists(p.id);
    for (quint32 listId : std::as_const(lists))
    {
        const CueList *list = st->cueList(listId);
        quint32 prodId = invalidId();
        for (const Production &p : st->productions())
            if (st->playableLists(p.id).contains(listId))
                prodId = p.id;
        const Production *prod = st->production(prodId);
        if (list == nullptr || prod == nullptr)
            continue;
        QList<bool> songSkipped;
        const QList<int> order = st->playOrderOf(listId, &songSkipped);
        const QList<Section> sections = sectionsOf(*list, prod->numbering);
        QHash<quint32, QByteArray> before;
        QString after, comes = QObject::tr("GO");
        auto add = [&](const ShowTree::Cue &c, const QString &number, const QString &section, const QString &how) {
            Played p;
            p.cue.id = c.id;
            p.cue.list = lists.count() > 1 ? list->name : QString();
            p.cue.section = section;
            p.cue.number = number;
            p.cue.name = c.name;
            p.cue.comes = how;
            p.cue.after = after;
            p.calls = doc->crewCalls()->callsOnPaper(c.id);     // a curtain pulled by hand calls too
            p.before = before;
            if (!watched.isEmpty())
                p.levels = st->cueLevels(c.id, watched);
            before = p.levels;
            after = QStringLiteral("%1 %2").arg(number, c.name).trimmed();
            out << p;
        };
        for (int i : order)
        {
            const ShowTree::Cue &cue = list->cues.at(i);
            if (cue.skip || (i < songSkipped.count() && songSkipped.at(i)))
                continue;
            const int sec = sectionOfIndex(sections, i);
            const QString section = sec < 0 ? QString() : sectionTitle(sections.at(sec));
            const QString number = st->cueNumber(*list, i);
            add(cue, number, section, comes);
            comes = cue.hold == Function::infiniteSpeed()
                        ? QObject::tr("GO")
                        : QObject::tr("by itself, %1 after %2").arg(OutputRuleKeeper::limitText(cue.hold), number);
            const CueList *subs = st->cueList(st->subCueList(cue.id));
            if (subs == nullptr)
                continue;
            for (int s = 0; s < subs->cues.count(); ++s)
            {
                const ShowTree::Cue &sub = subs->cues.at(s);
                if (sub.skip)
                    continue;
                add(sub, st->cueNumber(*subs, s), section,
                    sub.follow ? QObject::tr("by itself, after %1").arg(OutputRuleKeeper::limitText(sub.wait))
                               : QObject::tr("Sub GO"));
            }
        }
    }
    return out;
}
}

bool PhoneSheet::hasBurst() const
{
    return std::any_of(hazards.cbegin(), hazards.cend(), [](const Hazard &h) { return h.burst; });
}

bool PhoneSheet::hasRunning() const
{
    return std::any_of(hazards.cbegin(), hazards.cend(), [](const Hazard &h) { return !h.burst && !h.mustHold; });
}

bool PhoneSheet::hasMustHold() const
{
    return std::any_of(hazards.cbegin(), hazards.cend(), [](const Hazard &h) { return h.mustHold; });
}

PhoneSheet PhoneSheet::stageManager()
{
    PhoneSheet p;
    p.role = StageManager;
    p.name = QObject::tr("Stage manager");
    return p;
}

QString PhoneSheet::key(Role role, quint32 id)
{
    return (role == Crew ? QStringLiteral("crew:%1") : QStringLiteral("spotter:%1")).arg(id);
}

QList<PhoneSheet> PhoneSheet::build(const Doc *doc)
{
    QList<PhoneSheet> out;
    const CrewCalls *crew = doc != nullptr ? doc->crewCalls() : nullptr;
    const OutputRuleKeeper *k = doc != nullptr ? doc->outputRuleKeeper() : nullptr;
    if (crew == nullptr || k == nullptr)
        return out;

    const QList<quint32> hazards = k->hazards();
    QList<quint32> machinery;
    for (const Fixture *fx : doc->fixtures())
        if (!hazards.contains(fx->id()) && FixtureRest::behaviour(fx) == Fixture::MachineryBehaviour)
            machinery << fx->id();
    QSet<quint32> watched(hazards.cbegin(), hazards.cend());
    for (quint32 id : std::as_const(machinery))
        watched.insert(id);
    auto nameOf = [doc](quint32 id) {
        const Fixture *fx = doc->fixture(id);
        return fx != nullptr ? fx->name() : QObject::tr("a hazard");
    };

    // The show's lists, whatever mode it is printed in: Rehearsal may have others (hazardsOf()).
    auto hazardsOf = [k, &hazards](quint32 spotter) {
        QList<quint32> mine;
        for (quint32 id : hazards)
            if (k->spottersOf(id).contains(spotter))
                mine << id;
        return mine;
    };

    for (const CrewCalls::Station &s : crew->stations())
    {
        PhoneSheet p;
        p.role = Crew;
        p.id = s.id;
        p.name = s.name;
        out << p;
    }
    for (const OutputRuleKeeper::Spotter &s : k->spotterPeople())
    {
        PhoneSheet p;
        p.role = Spotter;
        p.id = s.id;
        p.name = s.name;
        for (quint32 id : hazardsOf(s.id))
        {
            Hazard h;
            h.name = nameOf(id);
            h.burst = k->isBurstHazard(id);
            h.mustHold = k->mustHold(id);
            OutputRuleKeeper::HazardType type;
            if (k->hazardTypeOf(doc->fixture(id), &type))
            {
                h.clearanceMm = type.clearanceMm;
                h.notes = type.notes.simplified();
            }
            QList<quint32> others = k->spottersOf(id);
            others.removeAll(s.id);
            h.others = k->spotterNames(others);
            p.hazards << h;
        }
        out << p;
    }
    if (out.isEmpty())
        return out;

    const QList<Played> cues = playedCues(doc, watched);
    for (PhoneSheet &p : out)
    {
        p.job = crew->job(key(p.role, p.id));
        const QList<quint32> mine = p.role == Spotter ? hazardsOf(p.id) : QList<quint32>();
        for (const Played &c : cues)
        {
            Cue line = c.cue;
            if (p.role == Spotter)
            {
                QStringList on, stays, off;
                for (quint32 id : mine)
                {
                    const bool now = isOn(c.levels.value(id)), was = isOn(c.before.value(id));
                    if (now)
                        (was ? stays : on) << nameOf(id);
                    else if (was)
                        off << nameOf(id);
                }
                const QString comma = QStringLiteral(", ");
                if (!on.isEmpty())
                    line.does << QObject::tr("ON: %1").arg(on.join(comma));
                if (!stays.isEmpty())
                    line.does << QObject::tr("Stays on: %1").arg(stays.join(comma));
                if (!off.isEmpty())
                    line.does << QObject::tr("Off: %1").arg(off.join(comma));
            }
            else
            {
                for (const CrewCall &call : c.calls)
                {
                    if (call.station != p.id)
                        continue;
                    if (!call.standby.isEmpty())
                        line.does << QObject::tr("Standby: %1").arg(call.standby);
                    if (!call.go.isEmpty())
                        line.does << QObject::tr("GO: %1").arg(call.go);
                }
            }
            if (line.does.isEmpty())
                continue;
            // What else goes on around them: other hazards out, scenery that moves, other calls.
            for (quint32 id : hazards)
                if (!mine.contains(id) && isOn(c.levels.value(id)))
                {
                    const QString who = k->spotterNames(k->spottersOf(id));
                    line.also << (who.isEmpty() ? QObject::tr("Hazard: %1").arg(nameOf(id))
                                                : QObject::tr("Hazard: %1 (%2)").arg(nameOf(id), who));
                }
            // One that calls its own station is in that call, here or below.
            auto called = [&](quint32 id) {
                return StageMachines::isHandMoved(doc->fixture(id))
                       && std::any_of(c.calls.cbegin(), c.calls.cend(), [&](const CrewCall &call) {
                              return !crew->stationName(call.station).isEmpty()
                                     && (call.standby + call.go).contains(nameOf(id), Qt::CaseInsensitive);
                          });
            };
            for (quint32 id : std::as_const(machinery))
                if (!called(id) && c.levels.contains(id) && c.levels.value(id) != c.before.value(id)
                    && (isOn(c.levels.value(id)) || isOn(c.before.value(id))))
                    line.also << QObject::tr("%1 moves").arg(nameOf(id));
            for (const CrewCall &call : c.calls)
            {
                const QString station = crew->stationName(call.station);
                if (station.isEmpty() || (p.role == Crew && call.station == p.id))
                    continue;
                const QString words = call.go.isEmpty() ? call.standby : call.go;
                if (!words.isEmpty())
                    line.also << QStringLiteral("%1: %2").arg(station, words);
            }
            p.cues << line;
        }
    }
    return out;
}
