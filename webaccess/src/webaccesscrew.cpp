/*
  Q Light Controller Plus - qlcconsole
  webaccesscrew.cpp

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
#include <QJsonObject>
#include <chrono>

#include "webaccesscrew.h"
#include "webaccesscalls.h"
#include "outputrulekeeper.h"
#include "showtreecontroller.h"
#include "showcontrol.h"
#include "crewcalls.h"
#include "readycheck.h"
#include "padrun.h"
#include "chaser.h"
#include "doc.h"

namespace
{
/* A clock a wall-clock step cannot move: presence and GO age on it. */
qint64 monoMs()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

constexpr int kGoShowDefaultMs = 5000;
int s_goShowMs = 0;
}

int WebAccessCrew::goShowMs()
{
    return s_goShowMs > 0 ? s_goShowMs : kGoShowDefaultMs;
}

void WebAccessCrew::setGoShowMs(int ms)
{
    s_goShowMs = ms;
}

WebAccessCrew::WebAccessCrew(Doc *doc, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
    , m_calls(new WebAccessCalls(doc, this))
{
    m_timer.setInterval(250);
    connect(&m_timer, &QTimer::timeout, this, &WebAccessCrew::poll);
    if (ShowControl *sc = m_doc->showControl())
        connect(sc, &ShowControl::commandHandled, this, &WebAccessCrew::poll);
    connect(m_doc->stageMachines(), &StageMachines::handCallsChanged, this, &WebAccessCrew::poll);
    if (ShowTreeController *st = m_doc->showTree())
    {
        connect(st, &ShowTreeController::changed, this, &WebAccessCrew::poll);
        // A cue that comes by itself too: how long it has been on counts from here.
        connect(st, &ShowTreeController::hitArmingChanged, this, &WebAccessCrew::poll);
    }
    connect(m_calls, &WebAccessCalls::stale, this, &WebAccessCrew::poll);
    if (CrewCalls *crew = m_doc->crewCalls())
    {
        /* The crew PIN changed (set, changed, removed): no page keeps the
           old unlock. */
        m_pinHash = crew->pinHash();
        connect(crew, &CrewCalls::stationsChanged, this, [this]() {
            const QString now = m_doc->crewCalls()->pinHash();
            if (now != m_pinHash)
            {
                m_pinHash = now;
                m_unlocked.clear();
                m_last.clear();
                m_bookSent.clear();
            }
        });
        connect(crew, &CrewCalls::stationsChanged, this, &WebAccessCrew::poll);
        connect(crew, &CrewCalls::liveChanged, this, &WebAccessCrew::poll);
        crew->setPhones(QSet<quint32>());
    }
    if (ReadyCheck *check = m_doc->readyCheck())
        connect(check, &ReadyCheck::changed, this, &WebAccessCrew::poll);
}

WebAccessCrew::~WebAccessCrew()
{
    if (CrewCalls *crew = m_doc->crewCalls())
        crew->setPhones(QSet<quint32>());
}

bool WebAccessCrew::hasPin() const
{
    // The crew PIN, never the show's (that one is the Run page's and the spotters').
    return m_doc->crewCalls() != nullptr && m_doc->crewCalls()->hasPin();
}

bool WebAccessCrew::locked(const void *client) const
{
    // No PIN set: nobody can give it, so every page stays locked.
    return !hasPin() || !m_unlocked.contains(client);
}

quint32 WebAccessCrew::stationOf(const void *client) const
{
    const CrewCalls *crew = m_doc->crewCalls();
    auto it = m_pairOf.constFind(client);
    if (crew == nullptr || it == m_pairOf.constEnd())
        return 0;
    return crew->pairMatches(it->showId, it->id, it->token) ? it->id : 0;
}

void WebAccessCrew::checkPairings()
{
    /* A pairing holds only while its station is in the show with that
       token: a new QR or a removed station unpairs the phone; another show
       opened unpairs it too (its show id is not this one's). */
    for (auto it = m_pairOf.begin(); it != m_pairOf.end();)
    {
        if (stationOf(it.key()) == 0)
        {
            m_last.remove(it.key());
            it = m_pairOf.erase(it);
        }
        else
            ++it;
    }
}

void WebAccessCrew::addClient(const void *client)
{
    m_clients.insert(client);
    m_heard.insert(client, monoMs());
    m_last.remove(client);
    if (!m_timer.isActive())
        m_timer.start();
    poll();
}

void WebAccessCrew::removeClient(const void *client)
{
    if (!m_clients.remove(client))
        return;
    m_pairOf.remove(client);
    m_unlocked.remove(client);
    m_heard.remove(client);
    m_last.remove(client);
    m_callers.remove(client);
    m_bookSent.remove(client);
    if (m_clients.isEmpty())
        m_timer.stop();
    poll();
}

WebAccessCrew::PinResult WebAccessCrew::unlock(const void *client, const QString &pin)
{
    if (!m_clients.contains(client))
        addClient(client);
    const qint64 now = monoMs();
    if (now < m_lockedUntil)
        return PinLocked;
    const CrewCalls *crew = m_doc->crewCalls();
    if (crew == nullptr || !crew->checkPin(pin))
    {
        if (++m_failures >= kMaxTries)
        {
            m_failures = 0;
            m_lockedUntil = now + kLockoutMs;
            return PinLocked;
        }
        return PinBad;
    }
    m_failures = 0;
    m_unlocked.insert(client);
    m_last.remove(client);
    poll();
    return PinOk;
}

void WebAccessCrew::setUnlocked(const void *client)
{
    if (!m_clients.contains(client))
        addClient(client);
    m_unlocked.insert(client);
    m_last.remove(client);
    poll();
}

WebAccessCrew::Result WebAccessCrew::pair(const void *client, const QString &showId, quint32 id,
                                          const QString &token)
{
    if (!m_clients.contains(client))
        addClient(client);
    m_heard.insert(client, monoMs());
    m_callers.remove(client);
    const CrewCalls *crew = m_doc->crewCalls();
    if (crew == nullptr || !crew->pairMatches(showId, id, token))
    {
        m_pairOf.remove(client);
        m_last.remove(client);
        poll();
        return BadPair;
    }
    m_pairOf.insert(client, Pairing { showId, id, token });
    m_last.remove(client);
    poll();
    return Done;
}

void WebAccessCrew::watchCalls(const void *client, const QString &showId)
{
    if (!m_clients.contains(client))
        addClient(client);
    m_pairOf.remove(client);
    m_callers.insert(client, showId);
    m_last.remove(client);
    m_bookSent.remove(client);
    poll();
}

void WebAccessCrew::beat(const void *client)
{
    if (!m_clients.contains(client))
        return;
    const bool wasHere = monoMs() - m_heard.value(client, 0) <= qint64(PresenceMs);
    m_heard.insert(client, monoMs());
    if (!wasHere)
        publishPresence();
}

void WebAccessCrew::setHeardAgo(const void *client, int ms)
{
    m_heard.insert(client, monoMs() - ms);
    publishPresence();
}

WebAccessCrew::Result WebAccessCrew::acknowledge(const void *client, quint32 cueId)
{
    checkPairings();
    CrewCalls *crew = m_doc->crewCalls();
    const quint32 id = stationOf(client);
    if (crew == nullptr || id == 0)
        return NoStation;
    if (locked(client))
        return NeedPin;
    // Only the call it is on standby for now: an ack that crossed a GO never lands on the next cue.
    const QList<CrewCalls::Upcoming> next = crew->upcoming(id, 1);
    if (next.isEmpty() || next.first().cueId != cueId || crew->nextCue() != cueId)
        return NoCall;
    crew->acknowledge(id, cueId);
    m_last.remove(client);
    poll();
    return Done;
}

WebAccessCrew::Result WebAccessCrew::inPlace(const void *client, quint32 round)
{
    checkPairings();
    const quint32 id = stationOf(client);
    ReadyCheck *check = m_doc->readyCheck();
    if (check == nullptr || id == 0)
        return NoStation;
    if (locked(client))
        return NeedPin;
    // Its tap is word that it is there, whatever the last beat said.
    m_heard.insert(client, monoMs());
    publishPresence();
    const bool taken = check->answer(ReadyCheck::Crew, id, round);
    m_last.remove(client);
    poll();
    return taken ? Done : NoCall;
}

WebAccessCrew::Result WebAccessCrew::moveDone(const void *client, quint32 fixture, quint32 serial)
{
    checkPairings();
    const quint32 id = stationOf(client);
    if (id == 0)
        return NoStation;
    if (locked(client))
        return NeedPin;
    for (const StageMachines::HandCall &c : m_doc->stageMachines()->handCalls())
        if (c.move.fixture == fixture && c.move.station == id
            && m_doc->stageMachines()->confirmHandMove(fixture, serial))
        {
            poll();
            return Done;
        }
    return NoCall;
}

void WebAccessCrew::publishPresence()
{
    CrewCalls *crew = m_doc->crewCalls();
    if (crew == nullptr)
        return;
    const qint64 now = monoMs();
    QSet<quint32> here;
    for (const void *c : std::as_const(m_clients))
    {
        const bool caller = m_callers.contains(c);
        const quint32 id = caller ? CrewCalls::kStageManager : stationOf(c);
        // A page without the PIN sees nothing: it is no phone for its station yet.
        if ((caller || id != 0) && !locked(c) && now - m_heard.value(c, 0) <= qint64(PresenceMs))
            here.insert(id);
    }
    crew->setPhones(here);
}

void WebAccessCrew::poll()
{
    // Reading the acks may say liveChanged, which asks for a poll: once more, after this one.
    if (m_polling)
    {
        m_pollAgain = true;
        return;
    }
    m_polling = true;
    do
    {
        m_pollAgain = false;
        pollOnce();
    } while (m_pollAgain);
    m_polling = false;
}

void WebAccessCrew::pollOnce()
{
    // The cue on now, and since when: GO shows for a moment after it came on.
    quint32 onCue = 0xFFFFFFFF;
    if (Chaser *ch = PadRun::playedList(m_doc))
        if (ch->isRunning() && !ch->holdsRemovedStep())
        {
            quint32 lid = 0xFFFFFFFF;
            m_doc->showTree()->productionOfChaser(ch->id(), &lid);
            onCue = m_doc->showTree()->cueOfStep(lid, ch->currentStepIndex());
        }
    if (onCue != m_onCue)
    {
        m_onCue = onCue;
        m_onSince = monoMs();
    }
    checkPairings();
    publishPresence();
    for (const void *c : std::as_const(m_clients))
    {
        const bool caller = m_callers.contains(c) && !locked(c);
        if (caller)
        {
            const QByteArray &book = m_calls->book();
            if (m_bookSent.value(c, -1) != m_calls->bookRevision())
            {
                m_bookSent.insert(c, m_calls->bookRevision());
                emit bookChanged(c, book);
            }
        }
        QByteArray now = stateJson(c);
        if (m_last.value(c) == now)
            continue;
        m_last.insert(c, now);
        /* How long the cue has been on goes along, for the page to count on
           from; on its own it is no news. */
        if (caller)
            now.replace(0, 1, QByteArrayLiteral("{\"age\":") + QByteArray::number(monoMs() - m_onSince)
                                  + QByteArrayLiteral(","));
        emit stateChanged(c, now);
    }
}

QByteArray WebAccessCrew::stateJson(const void *client) const
{
    const CrewCalls *crew = m_doc->crewCalls();
    const quint32 id = stationOf(client);
    QJsonObject o;
    /* The PIN not given (or the show has none to give): nothing of the
       show at all -- not its mode, not whether the card paired (review 6). */
    if (locked(client))
    {
        o[QStringLiteral("locked")] = true;
        return QJsonDocument(o).toJson(QJsonDocument::Compact);
    }
    if (m_callers.contains(client))
        return QJsonDocument(m_calls->state()).toJson(QJsonDocument::Compact);
    o[QStringLiteral("api")] = 1;
    o[QStringLiteral("mode")] = m_doc->mode() == Doc::Operate ? QStringLiteral("LIVE") : QStringLiteral("DESIGN");
    o[QStringLiteral("beat")] = int(OutputRuleKeeper::kSpotterBeatMs);
    o[QStringLiteral("known")] = id != 0;
    // Unlocked, not paired (or the card is not this show's now): scan.
    if (crew == nullptr || id == 0)
        return QJsonDocument(o).toJson(QJsonDocument::Compact);

    o[QStringLiteral("station")] = crew->stationName(id);
    if (const ReadyCheck *check = m_doc->readyCheck(); check != nullptr && check->isOn())
    {
        const ReadyCheck::State s = check->state(ReadyCheck::Crew, id);
        o[QStringLiteral("check")] = QJsonObject{ { QStringLiteral("round"), double(check->round()) },
                                                  { QStringLiteral("in"), s == ReadyCheck::InPlace || s == ReadyCheck::ByHand } };
    }
    const QList<CrewCalls::Upcoming> coming = crew->upcoming(id, 4);
    const quint32 next = crew->nextCue();
    CrewCalls::Upcoming on;
    QString call;
    CrewCalls::Upcoming shown;
    if (crew->onNow(id, &on) && on.cueId == m_onCue && monoMs() - m_onSince < qint64(goShowMs()))
    {
        call = QStringLiteral("GO");
        shown = on;
        o[QStringLiteral("text")] = on.go.isEmpty() ? on.standby : on.go;
    }
    else if (!coming.isEmpty() && coming.first().cueId == next)
    {
        call = QStringLiteral("STANDBY");
        shown = coming.first();
        o[QStringLiteral("text")] = shown.standby.isEmpty() ? shown.go : shown.standby;
        o[QStringLiteral("acked")] = crew->acknowledged(id, shown.cueId);
    }
    o[QStringLiteral("call")] = call;
    if (!call.isEmpty())
        o[QStringLiteral("cue")] = QJsonObject{ { QStringLiteral("id"), double(shown.cueId) },
                                                { QStringLiteral("num"), shown.number },
                                                { QStringLiteral("name"), shown.name } };
    QJsonArray later;
    // The sub-cues of the cue on now that move something of this station's.
    for (const StageMachines::HandMove &m : m_doc->stageMachines()->handMovesLeft(PadRun::playedList(m_doc)))
        if (m.station == id)
            later.append(QJsonObject{ { QStringLiteral("num"), m.at }, { QStringLiteral("name"), QString() },
                                      { QStringLiteral("standby"), m.standbyText() } });
    for (const CrewCalls::Upcoming &u : coming)
    {
        if (call == QLatin1String("STANDBY") && u.cueId == shown.cueId)
            continue;
        later.append(QJsonObject{ { QStringLiteral("num"), u.number }, { QStringLiteral("name"), u.name },
                                  { QStringLiteral("standby"), u.standby.isEmpty() ? u.go : u.standby } });
    }
    o[QStringLiteral("upcoming")] = later;
    QJsonArray moves;
    for (const StageMachines::HandCall &c : m_doc->stageMachines()->handCalls())
        if (c.move.station == id && !c.done)
            moves.append(QJsonObject{ { QStringLiteral("fixture"), double(c.move.fixture) },
                                      { QStringLiteral("serial"), double(c.serial) },
                                      { QStringLiteral("text"), StageMachines::HandMove{ c.move.fixture, id,
                                            c.move.name, c.move.to, QString() }.standbyText() },
                                      { QStringLiteral("cue"), c.cue } });
    if (!moves.isEmpty())
        o[QStringLiteral("moves")] = moves;
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

QString WebAccessCrew::pairingKey(const void *client) const
{
    // The stage manager's QR: this show's id, a secret only its cards have.
    const QString show = m_callers.value(client);
    if (!show.isEmpty() && m_doc->crewCalls() != nullptr && show == m_doc->crewCalls()->showId())
        return show + QStringLiteral("|calls");
    const auto it = m_pairOf.constFind(client);
    if (it == m_pairOf.constEnd() || it->token.isEmpty())
        return QString();
    return it->showId + QLatin1Char('|') + QString::number(it->id) + QLatin1Char('|') + it->token;
}
