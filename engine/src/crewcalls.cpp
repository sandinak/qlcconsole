/*
  Q Light Controller Plus - qlcconsole
  crewcalls.cpp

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

#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <algorithm>
#include <iterator>

#include "crewcalls.h"
#include "phonesheet.h"
#include "outputrulekeeper.h"
#include "showoperate.h"
#include "showtreecontroller.h"
#include "showcontrol.h"
#include "chaserstep.h"
#include "padrun.h"
#include "chaser.h"
#include "doc.h"

namespace
{
/* Every byte looked at, whatever the first difference: the time says nothing. */
bool sameSecret(const QString &want, const QString &got)
{
    if (want.isEmpty())
        return false;
    const QByteArray a = want.toUtf8(), b = got.toUtf8();
    int diff = a.size() ^ b.size();
    for (int i = 0; i < a.size(); ++i)
        diff |= a.at(i) ^ (i < b.size() ? b.at(i) : char(0));
    return diff == 0;
}
}

/****************************************************************************
 * CrewPlan
 ****************************************************************************/

int CrewPlan::indexOf(quint32 id) const
{
    for (int i = 0; i < stations.size(); ++i)
        if (stations.at(i).id == id)
            return i;
    return -1;
}

QString CrewPlan::nameProblem(const QString &name, quint32 except) const
{
    const QString n = name.simplified();
    if (n.isEmpty())
        return CrewCalls::tr("Type the station's name first (House, Fly rail, Spot 1…).");
    for (const CrewStation &s : stations)
        if (s.id != except && s.name.compare(n, Qt::CaseInsensitive) == 0)
            return CrewCalls::tr("There is already a station called %1.").arg(s.name);
    if (except == 0 && stations.size() >= kMaxCrewStations)
        return CrewCalls::tr("A show has at most %1 crew stations.").arg(int(kMaxCrewStations));
    return QString();
}

quint32 CrewPlan::add(const QString &name)
{
    if (!nameProblem(name).isEmpty())
        return 0;
    if (showId.isEmpty())
        showId = OutputRuleKeeper::newSpotterToken().left(16);
    CrewStation s;
    s.id = qMax<quint32>(nextId, 1);
    s.name = name.simplified();
    s.token = OutputRuleKeeper::newSpotterToken();
    nextId = s.id + 1;
    stations << s;
    return s.id;
}

bool CrewPlan::rename(quint32 id, const QString &name)
{
    const int i = indexOf(id);
    if (i < 0 || !nameProblem(name, id).isEmpty() || stations.at(i).name == name.simplified())
        return false;
    stations[i].name = name.simplified();
    return true;
}

bool CrewPlan::remove(quint32 id)
{
    const int i = indexOf(id);
    if (i < 0)
        return false;
    stations.removeAt(i);
    return true;
}

bool CrewPlan::reissue(quint32 id)
{
    const int i = indexOf(id);
    if (i < 0)
        return false;
    stations[i].token = OutputRuleKeeper::newSpotterToken();
    return true;
}

/****************************************************************************
 * CrewCalls
 ****************************************************************************/

CrewCalls::CrewCalls(Doc *doc)
    : QObject(doc)
    , m_doc(doc)
{
    /* A cue taken or a list stopped: whoever stood by, stood by for what
       was next before it (review: Back, then the cue replayed, kept its
       old ack). Queued when it comes from another thread. */
    if (ShowControl *sc = m_doc->showControl())
    {
        connect(sc, &ShowControl::cueTaken, this, [this]() { clearAcks(); });
        connect(sc, &ShowControl::cueListStopped, this, [this]() { clearAcks(); });
    }
}

void CrewCalls::clearAcks()
{
    m_ackNext = nextCue();
    if (m_acks.isEmpty())
        return;
    m_acks.clear();
    emit liveChanged();
}

void CrewCalls::sweepAcks() const
{
    const quint32 next = nextCue();
    if (next == m_ackNext)
        return;
    m_ackNext = next;
    if (m_acks.isEmpty())
        return;
    m_acks.clear();
    emit const_cast<CrewCalls *>(this)->liveChanged();
}

void CrewCalls::setPlan(const Plan &plan)
{
    if (plan == m_plan)
        return;
    m_plan = plan;
    // A removed station has no phone and stood by for nothing.
    for (auto it = m_acks.begin(); it != m_acks.end();)
        it = m_plan.indexOf(it.key()) < 0 ? m_acks.erase(it) : std::next(it);
    QSet<quint32> phones;
    for (quint32 id : std::as_const(m_phones))
        if (id == kStageManager || m_plan.indexOf(id) >= 0)
            phones.insert(id);
    m_phones = phones;
    m_doc->setModified();
    emit stationsChanged();
    emit liveChanged();
}

void CrewCalls::setJob(const QString &key, const QString &text)
{
    const QString now = text.simplified();
    if (key.isEmpty() || m_jobs.value(key) == now)
        return;
    if (now.isEmpty())
        m_jobs.remove(key);
    else
        m_jobs.insert(key, now);
    m_doc->setModified();
}

QString CrewCalls::stationName(quint32 id) const
{
    const int i = m_plan.indexOf(id);
    return i >= 0 ? m_plan.stations.at(i).name : QString();
}

bool CrewCalls::setPin(const QString &pin)
{
    if (!pin.isEmpty() && !ShowPin::isValid(pin))
        return false;
    Plan p = m_plan;
    p.pinHash = pin.isEmpty() ? QString() : ShowPin::hash(pin);
    setPlan(p);
    return true;
}

bool CrewCalls::checkPin(const QString &pin) const
{
    return hasPin() && ShowPin::verify(pin, m_plan.pinHash);
}

quint32 CrewCalls::addStation(const QString &name)
{
    Plan p = m_plan;
    const quint32 id = p.add(name);
    if (id != 0)
        setPlan(p);
    return id;
}

bool CrewCalls::removeStation(quint32 id)
{
    Plan p = m_plan;
    if (!p.remove(id))
        return false;
    setPlan(p);
    return true;
}

bool CrewCalls::pairMatches(const QString &showId, quint32 id, const QString &token) const
{
    const int i = m_plan.indexOf(id);
    // Both looked at in full, whatever the first says.
    const bool show = sameSecret(m_plan.showId, showId);
    const bool tok = i >= 0 && m_plan.stations.at(i).token.size() >= 16
                     && sameSecret(m_plan.stations.at(i).token, token);
    return show && tok;
}

/* The list GO plays, its id in the tree, and the step GO plays next
   (-1: none left). */
static Chaser *playedList(Doc *doc, quint32 *listId, int *from)
{
    ShowTreeController *st = doc->showTree();
    ShowControl *sc = doc->showControl();
    Chaser *ch = st != nullptr && sc != nullptr ? PadRun::playedList(doc) : nullptr;
    if (ch == nullptr)
        return nullptr;
    quint32 lid = 0xFFFFFFFF;
    st->productionOfChaser(ch->id(), &lid);
    if (st->cueList(lid) == nullptr)
        return nullptr;
    int step = sc->standbyStep(ch);
    if (step < 0)
        step = !ch->isRunning() ? 0 : ch->hasLinks() ? ch->stepsCount() : ch->currentStepIndex() + 1;
    *listId = lid;
    *from = step;
    return ch;
}

void CrewCalls::walkAhead(const std::function<bool(quint32 cueId, const QList<ShowTree::CrewCall> &calls)> &take) const
{
    quint32 lid = 0xFFFFFFFF;
    int from = 0;
    Chaser *ch = playedList(m_doc, &lid, &from);
    if (ch == nullptr)
        return;
    const ShowTreeController *st = m_doc->showTree();
    const QList<int> steps = ch->stepsAhead(qMax(0, from));     // links and loops followed
    const QHash<int, StageMachines::HandMoves> moves = m_doc->stageMachines()->handMovesAhead(ch, steps);
    for (int step : steps)
    {
        const ChaserStep *cs = ch->stepAt(step);
        if (cs != nullptr && cs->skip)
            continue;
        const quint32 cueId = st->cueOfStep(lid, step);
        const ShowTree::Cue *cue = st->cue(cueId);
        if (cue != nullptr && !cue->skip && !take(cueId, withMoves(cue->calls, moves.value(step))))
            return;
    }
}

QList<CrewCalls::Ahead> CrewCalls::ahead(int max) const
{
    QList<Ahead> out;
    if (max != 0)
        walkAhead([&out, max](quint32 cueId, const QList<ShowTree::CrewCall> &calls) {
            out << Ahead { cueId, calls };
            return max < 0 || out.size() < max;
        });
    return out;
}

QList<CrewCalls::Upcoming> CrewCalls::upcoming(quint32 id, int max) const
{
    QList<Upcoming> out;
    if (max <= 0 || m_plan.indexOf(id) < 0)
        return out;
    const ShowTreeController *st = m_doc->showTree();
    walkAhead([&](quint32 cueId, const QList<ShowTree::CrewCall> &calls) {
        for (const ShowTree::CrewCall &c : calls)
            if (c.station == id)
            {
                const ShowTree::CueList *list = st->listOfCue(cueId);
                const int at = list->indexOf(cueId);
                Upcoming u;
                u.cueId = cueId;
                u.number = st->cueNumber(*list, at);
                u.name = list->cues.at(at).name;
                u.standby = c.standby;
                u.go = c.go;
                out << u;
            }
        return out.size() < max;
    });
    return out;
}

/* The cue on now: what it did call, not what it would from where everything
   is now, and what its sub-cues still ask for. */
static StageMachines::HandMoves movesOnNow(const Doc *doc, const Chaser *ch)
{
    StageMachines::HandMoves moves;
    for (const StageMachines::HandCall &c : doc->stageMachines()->handCalls())
        if (c.list == ch->id() && c.step == ch->currentStepIndex())
            moves << c.move;
    return moves + doc->stageMachines()->handMovesLeft(ch);
}

bool CrewCalls::onNow(quint32 id, Upcoming *call) const
{
    ShowTreeController *st = m_doc->showTree();
    Chaser *ch = st != nullptr ? PadRun::playedList(m_doc) : nullptr;
    if (ch == nullptr || !ch->isRunning() || ch->holdsRemovedStep() || m_plan.indexOf(id) < 0)
        return false;
    quint32 lid = 0xFFFFFFFF;
    st->productionOfChaser(ch->id(), &lid);
    const ShowTree::CueList *list = st->cueList(lid);
    const quint32 cueId = st->cueOfStep(lid, ch->currentStepIndex());
    const ShowTree::Cue *cue = st->cue(cueId);
    if (list == nullptr || cue == nullptr)
        return false;
    for (const ShowTree::CrewCall &c : withMoves(cue->calls, movesOnNow(m_doc, ch)))
        if (c.station == id)
        {
            if (call != nullptr)
            {
                call->cueId = cueId;
                call->number = st->cueNumber(*list, list->indexOf(cueId));
                call->name = cue->name;
                call->standby = c.standby;
                call->go = c.go;
            }
            return true;
        }
    return false;
}

bool CrewCalls::saysMove(const ShowTree::CrewCall &typed, const StageMachines::HandMove &move)
{
    return typed.station == move.station && move.at.isEmpty()
           && (typed.standby + typed.go).contains(move.name, Qt::CaseInsensitive);
}

QList<ShowTree::CrewCall> CrewCalls::withMoves(QList<ShowTree::CrewCall> typed,
                                               const StageMachines::HandMoves &moves)
{
    auto join = [](const QString &words, const QString &more) {
        return words.isEmpty() ? more : QStringLiteral("%1 · %2").arg(words, more);
    };
    for (const StageMachines::HandMove &move : moves)
    {
        if (move.station == 0)
            continue;
        auto its = std::find_if(typed.begin(), typed.end(), [&move](const ShowTree::CrewCall &c) {
            return c.station == move.station;
        });
        if (its == typed.end())
        {
            ShowTree::CrewCall call;
            call.station = move.station;
            its = typed.insert(typed.end(), call);
        }
        // The caller's own words for the same move stand.
        else if (saysMove(*its, move))
            continue;
        // A standby typed with no GO words shows at GO too: it stays there.
        const QString go = its->go.isEmpty() ? its->standby : its->go;
        its->standby = join(its->standby, move.standbyText());
        its->go = join(go, move.goText());
    }
    return typed;
}

/** The list cue @p cueId's hand moves are read from; null: it has none
 *  (a sub-cue is in its cue's calls) */
static const Chaser *handMovesList(const Doc *doc, quint32 cueId, quint32 *listId)
{
    const ShowTree::CueList *list = doc->stageMachines()->hasHandMoved() ? doc->showTree()->listOfCue(cueId) : nullptr;
    if (list == nullptr || list->isSubCues())
        return nullptr;
    *listId = list->id;
    return qobject_cast<Chaser *>(doc->function(list->chaser));
}

QList<ShowTree::CrewCall> CrewCalls::callsOnPaper(quint32 cueId) const
{
    const ShowTreeController *st = m_doc->showTree();
    const ShowTree::Cue *cue = st->cue(cueId);
    if (cue == nullptr)
        return QList<ShowTree::CrewCall>();
    quint32 list = 0xFFFFFFFF;
    if (const Chaser *ch = handMovesList(m_doc, cueId, &list))
        for (int step = 0; step < ch->stepsCount(); ++step)
            if (st->cueOfStep(list, step) == cueId)
                return withMoves(cue->calls, m_doc->stageMachines()->handMoves(ch, step));
    return cue->calls;
}

QHash<quint32, StageMachines::HandMoves> CrewCalls::movesOnPaper(quint32 listId) const
{
    QHash<quint32, StageMachines::HandMoves> out;
    const ShowTreeController *st = m_doc->showTree();
    const ShowTree::CueList *list = m_doc->stageMachines()->hasHandMoved() ? st->cueList(listId) : nullptr;
    const Chaser *ch = list == nullptr || list->isSubCues() ? nullptr
                                                            : qobject_cast<Chaser *>(m_doc->function(list->chaser));
    if (ch == nullptr)
        return out;
    for (int step = 0; step < ch->stepsCount(); ++step)
    {
        const quint32 cueId = st->cueOfStep(listId, step);
        const ShowTree::Cue *cue = st->cue(cueId);
        // A cue's first step speaks for it, as on paper (callsOnPaper()).
        if (cue == nullptr || out.contains(cueId))
            continue;
        StageMachines::HandMoves own;
        for (const StageMachines::HandMove &move : m_doc->stageMachines()->handMoves(ch, step))
            if (move.station == 0
                || std::none_of(cue->calls.cbegin(), cue->calls.cend(),
                                [&move](const ShowTree::CrewCall &c) { return saysMove(c, move); }))
                own << move;
        out.insert(cueId, own);
    }
    return out;
}

QList<ShowTree::CrewCall> CrewCalls::callsOf(quint32 cueId) const
{
    ShowTreeController *st = m_doc->showTree();
    const ShowTree::Cue *cue = st->cue(cueId);
    if (cue == nullptr)
        return QList<ShowTree::CrewCall>();
    quint32 list = 0xFFFFFFFF;
    const Chaser *ch = handMovesList(m_doc, cueId, &list);
    if (ch == nullptr)
        return cue->calls;
    if (ch->isRunning() && !ch->holdsRemovedStep() && st->cueOfStep(list, ch->currentStepIndex()) == cueId)
        return withMoves(cue->calls, movesOnNow(m_doc, ch));
    quint32 lid = 0xFFFFFFFF;
    int from = 0;
    if (playedList(m_doc, &lid, &from) == ch && nextCue() == cueId)
    {
        const QList<int> ahead = ch->stepsAhead(qMax(0, from));
        const QHash<int, StageMachines::HandMoves> moves = m_doc->stageMachines()->handMovesAhead(ch, ahead);
        for (int step : ahead)
            if (st->cueOfStep(lid, step) == cueId)
                return withMoves(cue->calls, moves.value(step));
    }
    return callsOnPaper(cueId);
}

quint32 CrewCalls::nextCue() const
{
    quint32 lid = 0xFFFFFFFF;
    int from = 0;
    Chaser *ch = playedList(m_doc, &lid, &from);
    if (ch == nullptr)
        return 0xFFFFFFFF;
    ShowTreeController *st = m_doc->showTree();
    for (int step : ch->stepsAhead(qMax(0, from)))
    {
        const ChaserStep *cs = ch->stepAt(step);
        if (cs != nullptr && cs->skip)
            continue;
        const quint32 cueId = st->cueOfStep(lid, step);
        const ShowTree::Cue *cue = st->cue(cueId);
        if (cue != nullptr && !cue->skip)
            return cueId;
    }
    return 0xFFFFFFFF;
}

void CrewCalls::setPhones(const QSet<quint32> &ids)
{
    if (ids == m_phones)
        return;
    m_phones = ids;
    emit liveChanged();
}

void CrewCalls::acknowledge(quint32 id, quint32 cueId)
{
    sweepAcks();
    // Only for the cue GO plays next: anything else would be stale at once.
    if (m_plan.indexOf(id) < 0 || cueId != m_ackNext || m_acks.value(id, 0xFFFFFFFF) == cueId)
        return;
    m_acks.insert(id, cueId);
    emit liveChanged();
}

bool CrewCalls::acknowledged(quint32 id, quint32 cueId) const
{
    sweepAcks();
    return m_acks.value(id, 0xFFFFFFFF) == cueId;
}

void CrewCalls::reset()
{
    const bool had = !m_plan.stations.isEmpty() || !m_acks.isEmpty() || !m_phones.isEmpty();
    m_plan = Plan();
    m_jobs.clear();
    m_acks.clear();
    m_phones.clear();
    if (had)
    {
        emit stationsChanged();
        emit liveChanged();
    }
}

void CrewCalls::saveXML(QXmlStreamWriter *doc) const
{
    // The jobs of people still in the show, in a fixed order.
    QStringList jobs;
    for (const Station &s : m_plan.stations)
        jobs << PhoneSheet::key(PhoneSheet::Crew, s.id);
    if (const OutputRuleKeeper *k = m_doc->outputRuleKeeper())
        for (const OutputRuleKeeper::Spotter &s : k->spotterPeople())
            jobs << PhoneSheet::key(PhoneSheet::Spotter, s.id);
    jobs.removeIf([this](const QString &key) { return !m_jobs.contains(key); });
    // Only a show with stations, a crew PIN or a job: every other one saves as it always did.
    if (m_plan.stations.isEmpty() && m_plan.pinHash.isEmpty() && jobs.isEmpty())
        return;
    doc->writeStartElement(KXMLQLCCrewStations);
    doc->writeAttribute(QStringLiteral("Next"), QString::number(m_plan.nextId));
    if (!m_plan.showId.isEmpty())
        doc->writeAttribute(QStringLiteral("Show"), m_plan.showId);
    // Hashed, as the show's PIN (an older build skips the whole element).
    if (!m_plan.pinHash.isEmpty())
        doc->writeAttribute(QStringLiteral("PinHash"), m_plan.pinHash);
    for (const Station &s : m_plan.stations)
    {
        doc->writeStartElement(QStringLiteral("Station"));
        doc->writeAttribute(QStringLiteral("Id"), QString::number(s.id));
        doc->writeAttribute(QStringLiteral("Name"), s.name);
        doc->writeAttribute(QStringLiteral("Token"), s.token);
        doc->writeEndElement();
    }
    // Their sheets' words (an older build skips the element).
    for (const QString &key : std::as_const(jobs))
    {
        doc->writeStartElement(QStringLiteral("Job"));
        doc->writeAttribute(QStringLiteral("For"), key);
        doc->writeCharacters(m_jobs.value(key));
        doc->writeEndElement();
    }
    doc->writeEndElement();
}

void CrewCalls::loadXML(QXmlStreamReader &root)
{
    Plan plan;
    bool ok = false;
    const quint32 next = root.attributes().value(QStringLiteral("Next")).toUInt(&ok);
    const QString showId = root.attributes().value(QStringLiteral("Show")).toString().trimmed();
    if (OutputRuleKeeper::validToken(showId + showId))     // 16 hex digits
        plan.showId = showId;
    plan.pinHash = root.attributes().value(QStringLiteral("PinHash")).toString().trimmed();
    QHash<QString, QString> jobs;
    while (root.readNextStartElement())
    {
        if (root.name() == QLatin1String("Job"))
        {
            const QString key = root.attributes().value(QStringLiteral("For")).toString();
            const QString text = root.readElementText(QXmlStreamReader::SkipChildElements).simplified();
            if (!key.isEmpty() && !text.isEmpty())
                jobs.insert(key, text);
            continue;
        }
        if (root.name() == QLatin1String("Station"))
        {
            const QXmlStreamAttributes a = root.attributes();
            bool idOk = false;
            const quint32 id = a.value(QStringLiteral("Id")).toUInt(&idOk);
            const QString name = a.value(QStringLiteral("Name")).toString().simplified();
            QString token = a.value(QStringLiteral("Token")).toString().trimmed();
            bool taken = false;
            for (const Station &o : std::as_const(plan.stations))
                taken = taken || o.token == token;
            // A hand-edited or copied token is made new (that card is then dead).
            if (!OutputRuleKeeper::validToken(token) || taken)
                token = OutputRuleKeeper::newSpotterToken();
            if (idOk && id != 0 && !name.isEmpty() && plan.indexOf(id) < 0
                && plan.nameProblem(name).isEmpty())
            {
                plan.stations << Station { id, name, token };
                plan.nextId = qMax(plan.nextId, id + 1);
            }
        }
        root.skipCurrentElement();
    }
    if (ok)
        plan.nextId = qMax(plan.nextId, next);
    if (plan.showId.isEmpty() && !plan.stations.isEmpty())
        plan.showId = OutputRuleKeeper::newSpotterToken().left(16);
    m_plan = plan;
    m_jobs = jobs;
    m_acks.clear();
    m_phones.clear();
    emit stationsChanged();
    emit liveChanged();
}
