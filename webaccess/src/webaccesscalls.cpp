/*
  Q Light Controller Plus - qlcconsole
  webaccesscalls.cpp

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

#include <QJsonArray>
#include <QJsonDocument>
#include <algorithm>

#include "webaccesscalls.h"
#include "showtreecontroller.h"
#include "outputrulekeeper.h"
#include "timecodesource.h"
#include "callingscript.h"
#include "timecodecues.h"
#include "stagemachines.h"
#include "chaserstep.h"
#include "crewcalls.h"
#include "function.h"
#include "fixture.h"
#include "chaser.h"
#include "padrun.h"
#include "doc.h"

using namespace ShowTree;

namespace
{
constexpr quint32 kNone = 0xFFFFFFFF;

/** How a cue comes when it is not GO that plays it: at its timecode, or by
 *  the wait of the cue @p before it (null: nothing is before it). */
QString comesBy(Doc *doc, const CueList &list, const Cue *before, const Cue &cue)
{
    if (list.followTimecode && cue.timecode >= 0)
    {
        const TimecodeSource *src = doc->timecodeSource();
        return WebAccessCalls::tr("by itself, at %1").arg(TimecodeCues::format(cue.timecode, src != nullptr ? src->fps() : 0));
    }
    if (before == nullptr || before->hold == Function::infiniteSpeed())
        return QString();
    return before->hold == 0 ? WebAccessCalls::tr("by itself")
                             : WebAccessCalls::tr("by itself, after %1").arg(OutputRuleKeeper::limitText(before->hold));
}

/** The song (or act) @p cueId is in, by its name; empty when nobody named
 *  one: its number alone says no more than the cue's own. */
QString songOf(const QList<Section> &songs, const CueList &list, quint32 cueId)
{
    const int i = sectionOfIndex(songs, list.indexOf(cueId));
    return i < 0 ? QString() : songs.at(i).name;
}

QJsonObject row(const QString &who, const QString &say, const char *state, const QString &word)
{
    return QJsonObject{ { QStringLiteral("who"), who }, { QStringLiteral("say"), say },
                        { QStringLiteral("st"), QLatin1String(state) }, { QStringLiteral("word"), word } };
}
}

WebAccessCalls::WebAccessCalls(Doc *doc, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
{
    m_quiet.setSingleShot(true);
    m_quiet.setInterval(kBookQuietMs);
    connect(&m_quiet, &QTimer::timeout, this, [this]() {
        m_cueHazards.clear();
        m_bookStale = true;
        emit stale();
    });
    auto changed = [this]() { m_quiet.start(); };
    if (ShowTreeController *st = m_doc->showTree())
    {
        connect(st, &ShowTreeController::changed, this, changed);
        connect(st, &ShowTreeController::currentProductionChanged, this, changed);
    }
    if (CrewCalls *crew = m_doc->crewCalls())
        connect(crew, &CrewCalls::stationsChanged, this, changed);
    connect(m_doc, &Doc::functionChanged, this, changed);
    connect(m_doc, &Doc::fixtureChanged, this, changed);
}

/****************************************************************************
 * Hazards
 ****************************************************************************/

QList<quint32> WebAccessCalls::hazardsIn(quint32 cueId) const
{
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const QList<quint32> hazards = k != nullptr ? k->hazards() : QList<quint32>();
    if (hazards != m_cueHazardsOf)
    {
        m_cueHazards.clear();
        m_cueHazardsOf = hazards;
    }
    if (hazards.isEmpty() || cueId == kNone)
        return QList<quint32>();
    const auto known = m_cueHazards.constFind(cueId);
    if (known != m_cueHazards.constEnd())
        return known.value();
    const QHash<quint32, QByteArray> levels =
        m_doc->showTree()->cueLevels(cueId, QSet<quint32>(hazards.cbegin(), hazards.cend()));
    QList<quint32> out;
    for (quint32 id : hazards)
    {
        const QByteArray v = levels.value(id);
        if (std::any_of(v.cbegin(), v.cend(), [](char c) { return c != 0; }))
            out << id;
    }
    m_cueHazards.insert(cueId, out);
    return out;
}

QList<quint32> WebAccessCalls::subFires(const CueList &subs, int index) const
{
    if (subs.cues.at(index).skip)
        return QList<quint32>();
    int from = index - 1;
    while (from >= 0 && subs.cues.at(from).skip)
        --from;
    const QList<quint32> before = hazardsIn(from < 0 ? subs.subOf : subs.cues.at(from).id);
    QList<quint32> out = hazardsIn(subs.cues.at(index).id);
    out.removeIf([&before](quint32 id) { return before.contains(id); });
    return out;
}

QList<WebAccessCalls::Watch> WebAccessCalls::watchesOf(const QList<quint32> &hazards) const
{
    QList<Watch> out;
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    auto of = [&out](bool nobody, quint32 spotter) -> Watch & {
        for (Watch &w : out)
            if (w.nobody == nobody && w.spotter == spotter)
                return w;
        out.append(Watch { nobody, spotter, QList<quint32>() });
        return out.last();
    };
    for (quint32 id : hazards)
    {
        const QList<quint32> spotters = k->spottersNow(id);
        if (spotters.isEmpty())
            of(true, 0).hazards << id;
        for (quint32 s : spotters)
            of(false, s).hazards << id;
    }
    return out;
}

QString WebAccessCalls::hazardsSaid(const QList<quint32> &ids, const QString &sub) const
{
    return sub.isEmpty() ? hazardNames(ids) : tr("%1, in %2").arg(hazardNames(ids), sub);
}

QString WebAccessCalls::hazardNames(const QList<quint32> &ids) const
{
    QStringList names;
    for (quint32 id : ids)
        if (const Fixture *fx = m_doc->fixture(id))
            names << fx->name();
    const int more = names.count() - 3;
    if (more <= 0)
        return names.join(QStringLiteral(", "));
    return tr("%1 and %n more", nullptr, more).arg(QStringList(names.mid(0, 3)).join(QStringLiteral(", ")));
}

QJsonObject WebAccessCalls::hazardRow(const Watch &watch, const QString &sub) const
{
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const QString what = hazardsSaid(watch.hazards, sub);
    if (watch.nobody)
        return row(tr("No spotter"), what, "bad", tr("Never fires"));
    const quint32 s = watch.spotter;
    QString who = s == OutputRuleKeeper::kBoardOperator ? k->spotterName(s) : tr("%1, hazard spotter").arg(k->spotterName(s));
    if (m_doc->mode() == Doc::Operate
        && std::all_of(watch.hazards.cbegin(), watch.hazards.cend(), [k](quint32 id) { return k->hazardDryNow(id); }))
        who = tr("%1, dry run").arg(who);
    if (k->hazardsLockedOut())
        return row(who, what, "safe", tr("Locked out"));
    // Parked, or a run where nothing arms: there is nothing to wait for.
    if (k->rehearsing()
        || std::all_of(watch.hazards.cbegin(), watch.hazards.cend(), [k](quint32 id) { return k->isParkedHazard(id); }))
        return row(who, what, "none", tr("Parked"));
    /* What this one still has to do, in the order they do it: arm (what is
       not a Burst), then hold (a Burst from its standby call on, and what
       is set to Must Hold). */
    bool arms = false, holds = false, refused = false, held = true;
    for (quint32 id : watch.hazards)
    {
        if (k->isParkedHazard(id))
            continue;
        const bool burst = k->isBurstHazard(id);
        // A Burst is called, and held, once its Sub GO is next: not before.
        if (burst && !sub.isEmpty())
            continue;
        arms = arms || !burst;
        holds = holds || k->needsHold(id);
        if (burst)
        {
            const OutputRuleKeeper::HoldCall call = k->hazardHoldCallFor(id, s);
            refused = refused || call == OutputRuleKeeper::CallRefused;
            held = held && call == OutputRuleKeeper::CallReady;
        }
        else if (k->mustHold(id))
            held = held && k->isSpotterHolding(s);
    }
    if (!arms && !holds)
        return row(who, what, "later", tr("Holds at Sub GO"));
    if (refused)
        return row(who, what, "bad", tr("Must let go first"));
    if (arms && !k->isSpotterArmed(s))
    {
        if (s != OutputRuleKeeper::kBoardOperator && k->spotterPhones() && !k->spotterPhoneHere(s))
            return row(who, what, "none", tr("No phone"));
        return row(who, what, "wait", tr("Not armed"));
    }
    if (holds && !held)
        return row(who, what, "wait", tr("Not holding"));
    return row(who, what, "armed", holds ? tr("Holding ✓") : tr("Armed ✓"));
}

QString WebAccessCalls::spottersSaid() const
{
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    QStringList out;
    if (k != nullptr)
        for (quint32 id : k->hazards())
            out << QStringLiteral("%1:%2").arg(id).arg(k->spotterNames(k->spottersNow(id)));
    return out.join(QLatin1Char('\n'));
}

/****************************************************************************
 * The page's words
 ****************************************************************************/

QString WebAccessCalls::callsLine(quint32 cueId, const QList<CrewCall> &calls) const
{
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    QStringList out;
    for (const CrewCall &c : calls)
    {
        const QString station = m_doc->crewCalls()->stationName(c.station);
        if (!station.isEmpty())     // a station removed since: shown nowhere
            out << QStringLiteral("%1: %2").arg(station, c.standby.isEmpty() ? c.go : c.standby);
    }
    auto add = [&](const QList<quint32> &hazards, const QString &sub) {
        for (const Watch &w : watchesOf(hazards))
            out << QStringLiteral("%1: %2").arg(hazardsSaid(w.hazards, sub), w.nobody ? tr("no spotter") : k->spotterName(w.spotter));
    };
    add(hazardsIn(cueId), QString());
    const ShowTreeController *st = m_doc->showTree();
    if (const CueList *subs = st->cueList(st->subCueList(cueId)))
        for (int i = 0; i < subs->cues.count(); ++i)
            add(subFires(*subs, i), st->cueNumber(*subs, i));
    return out.join(QStringLiteral(" · "));
}

QJsonObject WebAccessCalls::state() const
{
    QJsonObject o;
    o[QStringLiteral("api")] = 1;
    o[QStringLiteral("calls")] = true;
    o[QStringLiteral("mode")] = m_doc->isRehearsalMode() ? QStringLiteral("REHEARSAL")
                                : m_doc->mode() == Doc::Operate ? QStringLiteral("LIVE") : QStringLiteral("DESIGN");
    o[QStringLiteral("beat")] = int(OutputRuleKeeper::kSpotterBeatMs);

    const CrewCalls *crew = m_doc->crewCalls();
    const ShowTreeController *st = m_doc->showTree();
    const Chaser *ch = st != nullptr && crew != nullptr ? PadRun::playedList(m_doc) : nullptr;
    quint32 listId = kNone;
    const quint32 production = ch != nullptr ? st->productionOfChaser(ch->id(), &listId) : kNone;
    const CueList *list = ch != nullptr ? st->cueList(listId) : nullptr;
    if (list == nullptr)
    {
        o[QStringLiteral("none")] = tr("This show has no cue list yet.");
        return o;
    }
    if (st->playableLists(production).count() > 1)
        o[QStringLiteral("list")] = list->name;
    const QList<Section> songs = st->sections(listId);
    auto cueJson = [&](const Cue &cue) {
        QJsonObject c { { QStringLiteral("id"), double(cue.id) },
                        { QStringLiteral("num"), st->cueNumber(*list, list->indexOf(cue.id)) },
                        { QStringLiteral("name"), cue.name } };
        if (!cue.note.isEmpty())
            c[QStringLiteral("note")] = cue.note;
        return c;
    };

    // On stage: the cue on now, what it called, and what is still moving.
    const bool running = ch->isRunning();
    const bool held = running && ch->holdsRemovedStep();
    const int step = running && !held ? ch->currentStepIndex() : -1;
    const Cue *on = step >= 0 ? st->cue(st->cueOfStep(listId, step)) : nullptr;
    const QList<StageMachines::HandCall> asked = m_doc->stageMachines()->handCalls();
    if (held)
        o[QStringLiteral("held")] = true;
    if (on != nullptr)
    {
        QJsonObject now = cueJson(*on);
        QJsonArray did;
        for (const CrewCall &c : crew->callsOf(on->id))
        {
            const QString station = crew->stationName(c.station);
            if (station.isEmpty())
                continue;
            int move = 0;
            for (const StageMachines::HandCall &a : asked)
                if (a.list == ch->id() && a.step == step && a.move.station == c.station && move != 1)
                    move = a.done ? 2 : 1;
            did.append(QJsonObject{ { QStringLiteral("who"), station },
                                    { QStringLiteral("say"), c.go.isEmpty() ? c.standby : c.go },
                                    { QStringLiteral("move"), move } });
        }
        if (!did.isEmpty())
            now[QStringLiteral("did")] = did;
        // What Sub GO plays next, and who clears what it fires.
        const CueList *subs = st->cueList(st->subCueList(on->id));
        const int sub = subs != nullptr && ch->isSubGoStep(step) ? ch->nextSubCueIndex() : -1;
        if (sub >= 0 && sub < subs->cues.count())
        {
            QJsonArray rows;
            for (const Watch &w : watchesOf(subFires(*subs, sub)))
                rows.append(hazardRow(w));
            now[QStringLiteral("sub")] = QJsonObject{ { QStringLiteral("num"), st->cueNumber(*subs, sub) },
                                                      { QStringLiteral("name"), subs->cues.at(sub).name },
                                                      { QStringLiteral("rows"), rows } };
        }
        o[QStringLiteral("on")] = now;
    }
    QJsonArray moves;
    for (const StageMachines::HandCall &a : asked)
    {
        const QString station = crew->stationName(a.move.station);
        const bool here = on != nullptr && a.list == ch->id() && a.step == step;
        if (a.done || (here && !station.isEmpty()))
            continue;       // said with its cue above
        StageMachines::HandMove words = a.move;
        words.at.clear();
        QJsonObject m { { QStringLiteral("who"), station.isEmpty() ? tr("No station") : station },
                        { QStringLiteral("say"), words.standbyText() } };
        if (!here)
            m[QStringLiteral("cue")] = a.cue;
        moves.append(m);
    }
    if (!moves.isEmpty())
        o[QStringLiteral("moves")] = moves;

    // Next, with what everyone in it has answered; then what comes after.
    const QList<CrewCalls::Ahead> ahead = crew->ahead(kComing + 1);
    const Cue *before = on;
    QJsonArray later;
    for (int i = 0; i < ahead.count(); ++i)
    {
        const CrewCalls::Ahead &a = ahead.at(i);
        const Cue *cue = st->cue(a.cueId);
        if (cue == nullptr)
            continue;
        QJsonObject c = cueJson(*cue);
        const QString song = songOf(songs, *list, cue->id), comes = comesBy(m_doc, *list, before, *cue);
        before = cue;
        if (!song.isEmpty())
            c[QStringLiteral("song")] = song;
        if (!comes.isEmpty())
            c[QStringLiteral("auto")] = comes;
        if (i > 0)
        {
            const QString line = callsLine(cue->id, a.calls);
            if (!line.isEmpty())
                c[QStringLiteral("line")] = line;
            later.append(c);
            continue;
        }
        QJsonArray rows;
        QStringList waiting;
        int asked = 0;
        auto add = [&rows, &waiting, &asked](const QJsonObject &r, const QString &name) {
            rows.append(r);
            const QString said = r.value(QStringLiteral("st")).toString();
            if (said == QLatin1String("later"))
                return;         // nothing to do before this GO
            ++asked;
            if (said != QLatin1String("ok") && said != QLatin1String("armed"))
                waiting << name;
        };
        for (const CrewCall &call : a.calls)
        {
            const QString station = crew->stationName(call.station);
            if (station.isEmpty())
                continue;
            const QString say = call.standby.isEmpty() ? call.go : call.standby;
            if (crew->acknowledged(call.station, cue->id))
                add(row(station, say, "ok", tr("Standing by ✓")), station);
            else if (crew->hasPhone(call.station))
                add(row(station, say, "wait", tr("Not yet")), station);
            else
                add(row(tr("%1, call it on headset").arg(station), say, "none", tr("No phone")), station);
        }
        auto addWatches = [&](const QList<quint32> &hazards, const QString &sub) {
            for (const Watch &w : watchesOf(hazards))
                add(hazardRow(w, sub), w.nobody ? tr("a spotter") : m_doc->outputRuleKeeper()->spotterName(w.spotter));
        };
        addWatches(hazardsIn(cue->id), QString());
        // What its sub-cues fire too: its spotter arms before this GO.
        if (const CueList *subs = st->cueList(st->subCueList(cue->id)))
            for (int s = 0; s < subs->cues.count(); ++s)
                addWatches(subFires(*subs, s), st->cueNumber(*subs, s));
        if (!rows.isEmpty())
            c[QStringLiteral("rows")] = rows;
        if (asked > 0)
        {
            o[QStringLiteral("wait")] = waiting.isEmpty()      ? tr("Everyone has answered")
                                        : waiting.count() == 1 ? tr("Waiting for %1").arg(waiting.first())
                                                               : tr("Waiting for %1 of %2").arg(waiting.count()).arg(asked);
        }
        o[QStringLiteral("next")] = c;
    }
    if (!later.isEmpty())
        o[QStringLiteral("later")] = later;
    const QString song = on != nullptr ? songOf(songs, *list, on->id)
                                       : o.value(QStringLiteral("next")).toObject().value(QStringLiteral("song")).toString();
    if (!song.isEmpty())
        o[QStringLiteral("song")] = song;
    return o;
}

const QByteArray &WebAccessCalls::book()
{
    ShowTreeController *st = m_doc->showTree();
    const Chaser *ch = st != nullptr ? PadRun::playedList(m_doc) : nullptr;
    quint32 listId = kNone;
    const quint32 production = ch != nullptr ? st->productionOfChaser(ch->id(), &listId) : kNone;
    const QString spotters = spottersSaid();
    if (!m_bookStale && listId == m_bookList && spotters == m_bookSpotters)
        return m_book;
    m_bookStale = false;
    m_bookList = listId;
    m_bookSpotters = spotters;

    QJsonObject o;
    if (const CueList *list = ch != nullptr ? st->cueList(listId) : nullptr)
    {
        const QList<Section> songs = st->sections(listId);
        const Cue *before = nullptr;
        QJsonArray cues;
        for (int i = 0; i < ch->stepsCount(); ++i)
        {
            const ChaserStep *cs = const_cast<Chaser *>(ch)->stepAt(i);
            const Cue *cue = st->cue(st->cueOfStep(listId, i));
            if (cue == nullptr || cue->skip || (cs != nullptr && cs->skip))
                continue;
            QJsonObject c { { QStringLiteral("id"), double(cue->id) },
                            { QStringLiteral("num"), st->cueNumber(*list, list->indexOf(cue->id)) },
                            { QStringLiteral("name"), cue->name } };
            const QString song = songOf(songs, *list, cue->id), comes = comesBy(m_doc, *list, before, *cue),
                          line = callsLine(cue->id, m_doc->crewCalls()->callsOnPaper(cue->id));
            before = cue;
            if (!cue->note.isEmpty())
                c[QStringLiteral("note")] = cue->note;
            if (!song.isEmpty())
                c[QStringLiteral("song")] = song;
            if (!comes.isEmpty())
                c[QStringLiteral("auto")] = comes;
            if (!line.isEmpty())
                c[QStringLiteral("line")] = line;
            cues.append(c);
        }
        o[QStringLiteral("cues")] = cues;

        const CallingScriptSheet sheet = CallingScriptSheet::build(m_doc, production, listId);
        if (!sheet.isEmpty())
        {
            QJsonArray lines;
            for (const CallingScriptSheet::Line &l : sheet.lines())
            {
                QJsonArray marks;
                for (const CallingScriptSheet::Marker &m : l.markers)
                    marks.append(QJsonArray{ double(m.cueId), m.go ? 1 : 0, m.number, m.name });
                lines.append(QJsonArray{ l.text, l.heading ? 1 : 0, marks });
            }
            o[QStringLiteral("script")] = QJsonObject{ { QStringLiteral("title"), sheet.title() },
                                                       { QStringLiteral("lines"), lines } };
        }
    }
    const QByteArray now = QJsonDocument(o).toJson(QJsonDocument::Compact);
    if (now != m_book)
    {
        m_book = now;
        ++m_bookRevision;
    }
    return m_book;
}
