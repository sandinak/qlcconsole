/*
  Q Light Controller Plus - qlcconsole
  webaccessspotter.cpp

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

#include <algorithm>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDateTime>
#include <chrono>
#include <QStringList>

#include "webaccessspotter.h"
#include "outputrulekeeper.h"
#include "readycheck.h"
#include "showoperate.h"
#include "crewcalls.h"
#include "showcontrol.h"
#include "showtreecontroller.h"
#include "fixture.h"
#include "chaser.h"
#include "doc.h"

/* File-local copies of OutputRuleKeeper's ids. MinGW imports the exported class's
   static constexpr members when they are bound to a reference (QHash::value and
   insert take const T&), and the Windows link then fails; these never need it. */
static constexpr quint32 kNoSpotter = OutputRuleKeeper::kNoSpotter;
static constexpr quint32 kBoardOperator = OutputRuleKeeper::kBoardOperator;

namespace
{
/* A clock a wall-clock step cannot move: presence ages on it. */
qint64 monoMs()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
}

WebAccessSpotter::WebAccessSpotter(Doc *doc, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
{
    // The keeper may hold a set from an earlier server: ours is empty until a page says hello.
    publishPresence();
    // Four times a second while a page is open, and at once on a change.
    m_timer.setInterval(250);
    connect(&m_timer, &QTimer::timeout, this, &WebAccessSpotter::poll);
    /* The next cues that fire each hazard are worked out again only when
       the show moves or changes (safety review S1), never per poll: the
       walk reads every cue's levels. */
    auto stale = [this]() { m_cuesValid = false; };
    if (OutputRuleKeeper *k = m_doc->outputRuleKeeper())
    {
        for (const OutputRuleKeeper::Spotter &p : k->spotterPeople())
            if (k->spotterHasHoldId(p.id))
                m_spotters << p.id;
        connect(k, &OutputRuleKeeper::hazardsChanged, this, stale);
        connect(k, &OutputRuleKeeper::hazardsChanged, this, &WebAccessSpotter::poll, Qt::QueuedConnection);
    }
    if (ShowControl *sc = m_doc->showControl())
        connect(sc, &ShowControl::commandHandled, this, stale);
    if (ShowTreeController *st = m_doc->showTree())
        connect(st, &ShowTreeController::changed, this, stale);
    connect(m_doc, &Doc::fixtureChanged, this, stale);
    connect(m_doc, &Doc::fixtureRemoved, this, stale);
    connect(m_doc, &Doc::functionChanged, this, stale);
    /* Another show (or the same one opened again, same names and all):
       no phone holds or arms anything, and each must lift before its next
       press counts -- a press in flight across it is no fresh one
       (re-review R1). Its spotters are another show's: picked again. */
    connect(m_doc, &Doc::cleared, this, [this]() {
        m_holder.clear();
        m_armer.clear();
        if (OutputRuleKeeper *k = m_doc->outputRuleKeeper())
            k->forgetPhoneOwners();
        for (auto it = m_spotterOf.begin(); it != m_spotterOf.end(); ++it)
        {
            mustLift(it.key());
            // Its spotter by name in the show opened next (ids are each show's).
            const QString name = m_names.value(it.value());
            if (!name.isEmpty() && !m_pairOf.contains(it.key()))
                m_pickAgain.insert(it.key(), name);
            it.value() = kNoSpotter;
        }
        m_cuesValid = false;
        m_last.clear();
        publishPresence();
    });
    if (ReadyCheck *check = m_doc->readyCheck())
        connect(check, &ReadyCheck::changed, this, &WebAccessSpotter::poll, Qt::QueuedConnection);
    /* The crew PIN changed: a page let in by the old one is locked again,
       and what it held or armed is let go. */
    if (CrewCalls *crew = m_doc->crewCalls())
        connect(crew, &CrewCalls::stationsChanged, this, [this]() {
            const QList<const void *> pages = m_crewUnlocked.keys();
            bool any = false;
            for (const void *client : pages)
            {
                if (m_crewUnlocked.value(client) == m_doc->crewCalls()->pinHash())
                    continue;
                m_crewUnlocked.remove(client);
                m_last.remove(client);
                any = true;
                if (!m_unlocked.contains(client))
                    letGo(client, m_spotterOf.value(client, kNoSpotter));
            }
            if (any)
                poll();
        });
    /* The show's PIN changed (set, changed, cleared): no page keeps the
       old unlock, and what an unlocked page held or armed is let go
       (review N5). */
    if (ShowOperate *op = m_doc->operateSettings())
    {
        m_pinHash = op->pinHash();
        connect(op, &ShowOperate::settingsChanged, this, [this]() {
            const QString now = m_doc->operateSettings()->pinHash();
            if (now == m_pinHash)
                return;
            m_pinHash = now;
            m_unlocked.clear();
            m_crewUnlocked.clear();
            OutputRuleKeeper *k = m_doc->outputRuleKeeper();
            for (auto it = m_holder.constBegin(); it != m_holder.constEnd(); ++it)
                if (k != nullptr)
                    k->setSpotterHeld(it.key(), false);
            for (auto it = m_armer.constBegin(); it != m_armer.constEnd(); ++it)
                if (k != nullptr)
                    k->setSpotterArmed(it.key(), false);
            m_holder.clear();
            m_armer.clear();
            m_last.clear();
            poll();
        });
    }
}

QList<int> WebAccessSpotter::showPlace() const
{
    QList<int> at;
    if (const ShowTreeController *st = m_doc->showTree())
        for (const ShowTree::Production &p : st->productions())
            for (const ShowTree::CueList &l : p.lists)
            {
                const Chaser *c = l.isSubCues() ? nullptr : qobject_cast<Chaser *>(m_doc->function(l.chaser));
                if (c != nullptr && c->isRunning())
                    at << int(c->id()) << c->currentStepIndex() << c->currentSubCueIndex();
            }
    return at;
}

QJsonArray WebAccessSpotter::cuesOf(quint32 hazard) const
{
    const QList<int> place = showPlace();
    if (!m_cuesValid || m_cuesPlace != place)
    {
        m_cues.clear();
        m_cuesValid = true;
        m_cuesPlace = place;
    }
    auto it = m_cues.constFind(hazard);
    if (it != m_cues.constEnd())
        return it.value();
    QJsonArray cues;
    if (OutputRuleKeeper *k = m_doc->outputRuleKeeper())
    {
        ++m_cueLookups;
        for (const QPair<QString, QString> &c : k->cuesFiring(hazard, 3))
            cues.append(QJsonObject{ { QStringLiteral("num"), c.first }, { QStringLiteral("name"), c.second } });
    }
    m_cues.insert(hazard, cues);
    return cues;
}

bool WebAccessSpotter::pinRequired() const
{
    if (m_doc->operateSettings() != nullptr && m_doc->operateSettings()->hasPin())
        return true;
    // Phones on and no PIN: a PIN is required that nobody can give.
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    return k != nullptr && k->spotterPhones();
}

bool WebAccessSpotter::locked(const void *client) const
{
    if (!pinRequired())
        return false;
    const bool hasPin = m_doc->operateSettings() != nullptr && m_doc->operateSettings()->hasPin();
    return !hasPin || !(m_unlocked.contains(client) || crewUnlocked(client));
}

bool WebAccessSpotter::crewPinOpens(const QString &pin) const
{
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const CrewCalls *crew = m_doc->crewCalls();
    return k != nullptr && k->spotterPhones() && crew != nullptr && crew->checkPin(pin);
}

bool WebAccessSpotter::crewUnlocked(const void *client) const
{
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const CrewCalls *crew = m_doc->crewCalls();
    const QString given = m_crewUnlocked.value(client);
    return !given.isEmpty() && k != nullptr && k->spotterPhones() && crew != nullptr && crew->pinHash() == given;
}

void WebAccessSpotter::setCrewUnlocked(const void *client)
{
    if (const CrewCalls *crew = m_doc->crewCalls())
        m_crewUnlocked.insert(client, crew->pinHash());
    m_last.remove(client);
    poll();
}

bool WebAccessSpotter::pairedNow(const void *client) const
{
    const quint32 id = spotterOf(client);
    const auto it = m_pairOf.constFind(client);
    return id != kNoSpotter && it != m_pairOf.constEnd() && it->id == id && !it->token.isEmpty();
}

bool WebAccessSpotter::mayKill(const void *client) const
{
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    if (k == nullptr || spotterOf(client) == kNoSpotter)
        return false;
    /* Board Q443 A: a phone paired by its spotter's QR may KILL without the
       show's PIN -- a KILL only makes things safer, and a PIN lockout never
       takes it away. Hold and arm still need the PIN. */
    if (pairedNow(client))
        return true;
    // Picked by name: only with the show's phones off, and the PIN given (as ever).
    return !k->spotterPhones() && !locked(client);
}

void WebAccessSpotter::letGo(const void *client, quint32 id)
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    if (m_holder.value(id, nullptr) == client)
    {
        if (k != nullptr)
            k->setSpotterHeld(id, false);
        m_holder.remove(id);
    }
    if (m_armer.value(id, nullptr) == client)
    {
        if (k != nullptr)
            k->setSpotterArmed(id, false);
        m_armer.remove(id);
    }
}

quint32 WebAccessSpotter::spotterOf(const void *client) const
{
    const quint32 id = m_spotterOf.value(client, kNoSpotter);
    // A phone is never the Board operator: that one holds on this computer.
    return id != kBoardOperator && m_spotters.contains(id) ? id : kNoSpotter;
}

WebAccessSpotter::~WebAccessSpotter()
{
    /* Torn down (web access off, a port or network change, a re-bind that had
       to restart): nobody is there any more, and what the phones held or
       armed is let go of now, not when its lease runs out. */
    if (OutputRuleKeeper *k = m_doc->outputRuleKeeper())
    {
        for (auto it = m_holder.cbegin(); it != m_holder.cend(); ++it)
            k->setSpotterHeld(it.key(), false);
        for (auto it = m_armer.cbegin(); it != m_armer.cend(); ++it)
            k->setSpotterArmed(it.key(), false);
        k->setSpotterPhones(QSet<quint32>());
        // No phone of ours may kill from the network thread any more.
        k->setPhoneKillers(QHash<quint64, quint32>());
    }
}

void WebAccessSpotter::heard(const void *client)
{
    m_heard.insert(client, monoMs());
}

void WebAccessSpotter::setHeardAgo(const void *client, int ms)
{
    m_heard.insert(client, monoMs() - ms);
    publishPresence();
}

void WebAccessSpotter::publishPresence()
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    if (k == nullptr)
        return;
    const qint64 now = monoMs();
    QSet<quint32> here;
    QHash<quint64, quint32> killers;
    QSet<quint64> noPin;
    for (auto it = m_spotterOf.constBegin(); it != m_spotterOf.constEnd(); ++it)
    {
        const quint32 id = spotterOf(it.key());
        /* A page that has not given the show's PIN cannot hold anything yet:
           it is no phone here (NO PHONE, not SAFE). */
        if (id != kNoSpotter && !locked(it.key()) && now - m_heard.value(it.key(), 0) <= qint64(PresenceMs))
            here.insert(id);
        /* Who may KILL from the network thread, by connection id: what
           kill() itself asks (mayKill(): paired by its QR, or the PIN given
           with the show's phones off), as of now -- said again on every
           change. A paired phone with no PIN yet is marked, for the log. */
        const quint64 phone = phoneId(it.key());
        if (phone != 0 && mayKill(it.key()))
        {
            killers.insert(phone, id);
            if (locked(it.key()))
                noPin.insert(phone);
        }
    }
    k->setSpotterPhones(here);
    k->setPhoneKillers(killers, noPin);
}

void WebAccessSpotter::addClient(const void *client)
{
    heard(client);
    if (!m_spotterOf.contains(client))
        m_spotterOf.insert(client, kNoSpotter);
    m_last.remove(client);
    if (!m_timer.isActive())
        m_timer.start();
    poll();
}

void WebAccessSpotter::removeClient(const void *client)
{
    // Its hold and its arm, if it had them, let go now: a closed page holds nothing.
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    for (auto it = m_holder.begin(); it != m_holder.end();)
    {
        if (it.value() == client)
        {
            if (k != nullptr)
                k->setSpotterHeld(it.key(), false);
            it = m_holder.erase(it);
        }
        else
            ++it;
    }
    for (auto it = m_armer.begin(); it != m_armer.end();)
    {
        if (it.value() == client)
        {
            if (k != nullptr)
                k->setSpotterArmed(it.key(), false);
            it = m_armer.erase(it);
        }
        else
            ++it;
    }
    m_spotterOf.remove(client);
    m_heard.remove(client);
    m_pairOf.remove(client);
    m_pickAgain.remove(client);
    m_unlocked.remove(client);
    m_crewUnlocked.remove(client);
    m_mustLift.remove(client);
    m_last.remove(client);
    if (m_spotterOf.isEmpty())
        m_timer.stop();
    poll();
}

void WebAccessSpotter::pick(const void *client, const QString &name)
{
    if (!m_spotterOf.contains(client))
        addClient(client);
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    /* A paired phone is its spotter's and nobody else's, and with the
       show's phones on none picks by name: only a QR pairs (board Q410). */
    const bool pairedHere = m_pairOf.contains(client) && m_spotterOf.value(client, kNoSpotter) != kNoSpotter;
    if (pairedHere || (k != nullptr && k->spotterPhones()))
    {
        m_last.remove(client);
        poll();
        return;
    }
    // A pairing that only waits (its spotter gone, or phones off again) is let go: the page picks a name.
    m_pairOf.remove(client);
    const quint32 was = m_spotterOf.value(client, kNoSpotter);
    quint32 id = k != nullptr ? k->spotterId(name) : kNoSpotter;
    if (id == kBoardOperator)
        id = kNoSpotter;
    if (was != id && m_holder.value(was) == client)
    {
        if (k != nullptr)
            k->setSpotterHeld(was, false);
        m_holder.remove(was);
    }
    if (was != id && m_armer.value(was) == client)
    {
        if (k != nullptr)
            k->setSpotterArmed(was, false);
        m_armer.remove(was);
    }
    m_spotterOf.insert(client, id);
    m_pickAgain.remove(client);
    m_last.remove(client);
    poll();
}

WebAccessSpotter::Result WebAccessSpotter::pair(const void *client, const QString &showId, quint32 id,
                                                const QString &token)
{
    if (!m_spotterOf.contains(client))
        addClient(client);
    heard(client);
    syncSpotters();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    /* No show in yet (it is being opened, the app just started): the card
       may well be its spotter's. Refused, the page would forget it, and the
       student would have to scan again. */
    if (k != nullptr && k->spotterShowId().isEmpty())
        return NotYet;
    if (k == nullptr || id == kBoardOperator || id == kNoSpotter || !m_spotters.contains(id)
        || !k->spotterShowMatches(showId) || !k->spotterTokenMatches(id, token))
    {
        m_last.remove(client);
        poll();
        return BadPair;
    }
    const quint32 was = m_spotterOf.value(client, kNoSpotter);
    if (was != id && was != kNoSpotter
        && (m_holder.value(was, nullptr) == client || m_armer.value(was, nullptr) == client))
        return NeedsRelease;
    if (was != id)
        letGo(client, was);
    m_spotterOf.insert(client, id);
    m_pairOf.insert(client, Pairing { showId, id, token });
    m_pickAgain.remove(client);
    m_last.remove(client);
    poll();
    return Done;
}

void WebAccessSpotter::setUnlocked(const void *client)
{
    m_unlocked.insert(client);
    m_last.remove(client);
    poll();
}

void WebAccessSpotter::syncSpotters()
{
    /* The show's spotters changed: each hold starts over on the console,
       so no phone holds one until it is touched again. By id: a rename
       keeps every phone on its spotter. */
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    QList<quint32> now;
    if (k != nullptr)
        for (const OutputRuleKeeper::Spotter &p : k->spotterPeople())
            if (k->spotterHasHoldId(p.id))
            {
                now << p.id;
                m_names.insert(p.id, p.name);
            }
    /* Each pairing is true only while its spotter is in the show with that
       token: a reissued QR, a removed spotter or another show unpairs the
       phone (its holds let go); the same show opened again pairs it again. */
    for (auto it = m_pairOf.begin(); it != m_pairOf.end();)
    {
        const bool valid = k != nullptr && now.contains(it.value().id) && k->spotterShowMatches(it.value().showId)
                           && k->spotterTokenMatches(it.value().id, it.value().token);
        const quint32 cur = m_spotterOf.value(it.key(), kNoSpotter);
        if (valid)
        {
            if (cur != it.value().id)
            {
                letGo(it.key(), cur);
                m_spotterOf.insert(it.key(), it.value().id);
                m_last.remove(it.key());
            }
            ++it;
            continue;
        }
        if (cur != kNoSpotter)
        {
            letGo(it.key(), cur);
            m_spotterOf.insert(it.key(), kNoSpotter);
            mustLift(it.key());
            m_last.remove(it.key());
        }
        /* A token that no longer matches is gone for good; a spotter that is
           merely not there (between two shows) is waited for: the same show
           opened again pairs this phone again, and the token must match. */
        if (k != nullptr && (now.contains(it.value().id)
                             || (!k->spotterShowId().isEmpty() && !k->spotterShowMatches(it.value().showId))))
            it = m_pairOf.erase(it);
        else
            ++it;
    }
    /* With the show's phones on nobody is a spotter by name: a page that
       picked one before is back to the list (holds let go), and no page is
       found again by name from the show before (safety review S1: that
       loop below put it back for a moment). */
    if (k != nullptr && k->spotterPhones())
    {
        m_pickAgain.clear();
        for (auto it = m_spotterOf.begin(); it != m_spotterOf.end(); ++it)
            if (it.value() != kNoSpotter && !m_pairOf.contains(it.key()))
            {
                letGo(it.key(), it.value());
                it.value() = kNoSpotter;
                mustLift(it.key());
                m_last.remove(it.key());
            }
    }
    // A page from the show before, its spotter found again by name.
    for (auto it = m_pickAgain.begin(); it != m_pickAgain.end();)
    {
        /* By the exact name only (safety re-review R3): a name another show
           spells in another case is another person -- the phone picks. */
        quint32 id = kNoSpotter;
        if (k != nullptr)
            for (const OutputRuleKeeper::Spotter &p : k->spotterPeople())
                if (p.name == it.value())
                    id = p.id;
        if (id != kNoSpotter && now.contains(id))
        {
            m_spotterOf.insert(it.key(), id);
            it = m_pickAgain.erase(it);
        }
        else
            ++it;
    }
    if (now != m_spotters)
    {
        /* Every hold changes hands: no phone holds or arms one, and each
           must lift before its next press counts -- a press in flight
           across the change is not a fresh one (safety review S2). */
        const bool had = !m_spotters.isEmpty();
        m_spotters = now;
        m_holder.clear();
        m_armer.clear();
        // The keeper's record too: no phone's beats keep a hold or arm alive.
        if (k != nullptr)
            k->forgetPhoneOwners();
        if (had)
            for (auto it = m_spotterOf.constBegin(); it != m_spotterOf.constEnd(); ++it)
                mustLift(it.key());
        return;
    }
    /* A hold the console let go of and wants pressed again (its phone's
       lease ran out, a disarm): no phone holds it now, so a phone that
       came back on a new connection -- or another -- may press it. An arm
       the console dropped (a kill, a lapse): nobody arms it now. */
    for (auto it = m_holder.begin(); it != m_holder.end();)
    {
        if (k != nullptr && !k->isSpotterHeld(it.key()) && k->spotterMustLetGo(it.key()))
            it = m_holder.erase(it);
        else
            ++it;
    }
    for (auto it = m_armer.begin(); it != m_armer.end();)
    {
        if (k == nullptr || !k->isSpotterArmed(it.key()))
            it = m_armer.erase(it);
        else
            ++it;
    }
}

WebAccessSpotter::Result WebAccessSpotter::hold(const void *client, bool down)
{
    syncSpotters();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const quint32 id = spotterOf(client);
    if (k == nullptr || id == kNoSpotter || (k->spotterPhones() && !m_pairOf.contains(client)))
        return NoSpotter;
    const void *holder = m_holder.value(id, nullptr);
    if (!down)
    {
        m_mustLift.remove(client);
        /* Only the phone that holds it lets it go (or any, when none
           does: an up then only says a finger left the glass). */
        if (holder == client || holder == nullptr)
        {
            k->setSpotterHeld(id, false);
            m_holder.remove(id);
        }
        poll();
        return Done;
    }
    if (locked(client))
        return NeedPin;
    if (m_mustLift.contains(client))
        return NeedsRelease;
    if (holder != nullptr && holder != client)
        return HeldElsewhere;
    m_holder.insert(id, client);
    if (!k->setSpotterHeld(id, true, phoneId(client)))
    {
        poll();
        return NeedsRelease;
    }
    poll();
    return Done;
}

void WebAccessSpotter::mustLift(const void *client)
{
    m_mustLift.insert(client);
    ++m_changes;
    m_last.remove(client);      // it hears the new count at the next poll
}

WebAccessSpotter::Result WebAccessSpotter::arm(const void *client, bool on, qint64 seen)
{
    syncSpotters();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const quint32 id = spotterOf(client);
    if (k == nullptr || id == kNoSpotter || (k->spotterPhones() && !m_pairOf.contains(client)))
        return NoSpotter;
    const void *armer = m_armer.value(id, nullptr);
    if (!on)
    {
        // Disarming is always allowed from the phone that armed (or any, when none did).
        if (armer == client || armer == nullptr)
        {
            k->setSpotterArmed(id, false);
            m_armer.remove(id);
        }
        poll();
        return Done;
    }
    if (locked(client))
        return NeedPin;
    /* An arm is a permission like a hold: one sent before the page heard of
       the change arms nothing. A tap on the page as it is now does, at once:
       a laser spotter has no HOLD to lift. */
    if (m_mustLift.contains(client) && seen != m_changes)
        return NeedsRelease;
    if (armer != nullptr && armer != client)
        return HeldElsewhere;
    bool running = false;
    for (quint32 f : k->hazardsOf(id))
        running = running || !k->isBurstHazard(f);
    if (!running)
        return NothingToArm;
    m_armer.insert(id, client);
    k->setSpotterArmed(id, true, phoneId(client));
    poll();
    return Done;
}

WebAccessSpotter::Result WebAccessSpotter::inPlace(const void *client, quint32 round)
{
    syncSpotters();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    ReadyCheck *check = m_doc->readyCheck();
    const quint32 id = spotterOf(client);
    if (k == nullptr || check == nullptr || id == kNoSpotter || (k->spotterPhones() && !m_pairOf.contains(client)))
        return NoSpotter;
    if (locked(client))
        return NeedPin;
    // Its tap is word that it is there, whatever the last beat said.
    heard(client);
    publishPresence();
    const bool taken = check->answer(ReadyCheck::Spotter, id, round);
    m_last.remove(client);
    poll();
    return taken ? Done : NotAsked;
}

WebAccessSpotter::Result WebAccessSpotter::kill(const void *client)
{
    syncSpotters();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const quint32 id = spotterOf(client);
    if (k == nullptr || id == kNoSpotter || (k->spotterPhones() && !m_pairOf.contains(client)))
        return NoSpotter;
    // Board Q443 A: paired by its QR is enough; picked by name needs the PIN.
    if (!mayKill(client))
        return NeedPin;
    k->killHazards(k->phoneKillSource(id, locked(client)));
    m_holder.clear();
    m_armer.clear();
    poll();
    return Done;
}

void WebAccessSpotter::killedFromPhone(const void *client)
{
    Q_UNUSED(client)
    // Every hold and arm let go by the keeper: no phone holds or arms one now.
    m_holder.clear();
    m_armer.clear();
    poll();
}

void WebAccessSpotter::beat(const void *client, bool down, bool leaseRenewed)
{
    heard(client);
    syncSpotters();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const quint32 id = spotterOf(client);
    if (k == nullptr || id == kNoSpotter)
        return;
    /* Each lease only from the page that owns it (safety re-review B1):
       another phone's beats never keep a lost phone's hold or arm. */
    if (m_holder.value(id, nullptr) == client)
    {
        if (down)
        {
            if (!leaseRenewed)
                k->renewSpotterHold(id);
        }
        else
        {
            // The page is up: an up the console never heard (a lost message).
            k->setSpotterHeld(id, false);
            m_holder.remove(id);
            poll();
        }
    }
    if (m_armer.value(id, nullptr) == client && !leaseRenewed)
        k->renewSpotterArm(id);
}

void WebAccessSpotter::poll()
{
    syncSpotters();
    publishPresence();
    for (auto it = m_spotterOf.constBegin(); it != m_spotterOf.constEnd(); ++it)
    {
        const QByteArray now = stateJson(it.key());
        if (m_last.value(it.key()) == now)
            continue;
        m_last.insert(it.key(), now);
        emit stateChanged(it.key(), now);
    }
}

QByteArray WebAccessSpotter::stateJson(const void *client) const
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const quint32 id = spotterOf(client);
    QJsonObject o;
    o[QStringLiteral("api")] = 1;
    o[QStringLiteral("mode")] = m_doc->isRehearsalMode() ? QStringLiteral("REHEARSAL")
                                : m_doc->mode() == Doc::Operate ? QStringLiteral("LIVE") : QStringLiteral("DESIGN");
    o[QStringLiteral("beat")] = OutputRuleKeeper::kSpotterBeatMs;
    o[QStringLiteral("lease")] = OutputRuleKeeper::kSpotterLeaseMs;
    o[QStringLiteral("pin")] = locked(client);
    o[QStringLiteral("seen")] = double(m_changes);
    // Board Q443 A: KILL works now (a paired phone before its PIN too).
    o[QStringLiteral("kill")] = mayKill(client);
    const bool phones = k != nullptr && k->spotterPhones();
    const bool hasPin = m_doc->operateSettings() != nullptr && m_doc->operateSettings()->hasPin();
    o[QStringLiteral("phones")] = phones;
    // The show's phones are on and the console has no PIN: nobody can hold.
    o[QStringLiteral("nopin")] = phones && !hasPin;
    o[QStringLiteral("paired")] = m_pairOf.contains(client) && id != kNoSpotter;
    /* The names are for picking: not offered to a paired phone, nor at all
       while the show's phones are on (only a QR pairs). */
    QJsonArray names;
    const QStringList spotters = k != nullptr && !phones && !(m_pairOf.contains(client) && id != kNoSpotter)
                                     ? k->spotters()
                                                                                        : QStringList();
    for (const QString &s : spotters)
        names.append(s);
    o[QStringLiteral("spotters")] = names;
    const bool known = k != nullptr && id != kNoSpotter;
    const QString name = known ? k->spotterName(id) : QString();
    o[QStringLiteral("spotter")] = name;
    o[QStringLiteral("id")] = known ? double(id) : -1.0;
    o[QStringLiteral("known")] = known;
    if (!known)
        return QJsonDocument(o).toJson(QJsonDocument::Compact);

    // A locked page is no phone yet (publishPresence()): it is not asked.
    if (const ReadyCheck *check = m_doc->readyCheck(); check != nullptr && check->isOn() && !locked(client))
    {
        const ReadyCheck::State s = check->state(ReadyCheck::Spotter, id);
        o[QStringLiteral("check")] = QJsonObject{ { QStringLiteral("round"), double(check->round()) },
                                                  { QStringLiteral("in"), s == ReadyCheck::InPlace || s == ReadyCheck::ByHand } };
    }

    const void *holder = m_holder.value(id, nullptr);
    o[QStringLiteral("held")] = k->isSpotterHeld(id);
    o[QStringLiteral("mine")] = holder == client;
    o[QStringLiteral("elsewhere")] = holder != nullptr && holder != client;
    o[QStringLiteral("release")] = k->spotterMustLetGo(id);
    const void *armer = m_armer.value(id, nullptr);
    o[QStringLiteral("armed")] = k->isSpotterArmed(id);
    o[QStringLiteral("armMine")] = armer == client;
    o[QStringLiteral("armElsewhere")] = armer != nullptr && armer != client;

    /* Each hazard's state, and the one that matters most: GO (out now),
       REFUSED, CUT, READY, STANDBY -- the console's own words, for this
       spotter's own part of the call (H1: READY for them while the others
       on its list still have to press: "waiting for SR pyro"). */
    static const QStringList order { QStringLiteral("GO"), QStringLiteral("DRY RUN"), QStringLiteral("REFUSED"), QStringLiteral("CUT"),
                                     QStringLiteral("READY"), QStringLiteral("STANDBY") };
    QHash<QString, QStringList> by;
    QStringList waitingFor, dryNames, realNames;
    bool resumable = false;
    bool arms = false, bursts = false, holds = false;
    // Set to Must Hold: armed, but this spotter (or another on its list) does not hold yet.
    QStringList toHold, keepHolding, onHeld;
    QList<quint32> holdWaitingOn;
    const bool iHold = k->isSpotterHolding(id);
    // Their Running hazards, by what each is doing now.
    QStringList on, dryOn, armedNow, missed, waiting;
    QList<quint32> waitingOn;
    QString nextCue;
    const bool iArmed = k->isSpotterArmed(id);
    QJsonArray hazards;
    for (quint32 hz : k->hazardsOf(id))
    {
        const Fixture *fx = m_doc->fixture(hz);
        const QString hzName = fx != nullptr ? fx->name() : tr("A hazard");
        const bool burst = k->isBurstHazard(hz);
        const bool must = k->mustHold(hz);
        QJsonArray with;
        QStringList others;
        for (quint32 s : k->spottersNow(hz))
            if (s != id)
            {
                with.append(k->spotterName(s));
                others << k->spotterName(s);
            }
        QString state;
        if (k->hazardLive(hz))
            state = burst ? QStringLiteral("GO") : QStringLiteral("ON");
        else if (k->hazardDryRunning(hz))
            state = QStringLiteral("DRY RUN");
        else if (!burst)
            state = !iArmed ? QString() : k->armedFor(hz) ? QStringLiteral("ARMED") : QStringLiteral("WAITING");
        else
            switch (k->hazardHoldCallFor(hz, id))
            {
                case OutputRuleKeeper::CallRefused: state = QStringLiteral("REFUSED"); break;
                case OutputRuleKeeper::CallReady:
                    state = QStringLiteral("READY");
                    if (k->hazardHoldCall(hz) != OutputRuleKeeper::CallReady)
                        waitingFor << others;
                    break;
                case OutputRuleKeeper::CallStandby: state = QStringLiteral("STANDBY"); break;
                case OutputRuleKeeper::NoCall: break;
            }
        if (burst && state.isEmpty() && k->hazardResumable(hz))
        {
            state = QStringLiteral("CUT");
            resumable = true;
        }
        else if (burst && state.isEmpty() && k->hazardCutBySpotter(hz))
            state = QStringLiteral("CUT");
        if (burst && !state.isEmpty())
            by[state] << hzName;
        arms = arms || !burst;
        bursts = bursts || burst;
        holds = holds || burst || must;
        // Dry or Live, for theirs: what clearing it would really do.
        const bool dry = m_doc->mode() != Doc::Design && k->hazardDryNow(hz);
        if (dry)
            dryNames << hzName;
        // One made real under their arm is said here whatever it starts as.
        else if (k->firingAlert(hz) == OutputRuleKeeper::FiringAlert::FiresForReal || k->madeLiveNow(hz))
            realNames << hzName;
        const QJsonArray cues = cuesOf(hz);
        if (!burst)
        {
            if (state == QLatin1String("ON"))
                (must ? onHeld : on) << hzName;
            else if (state == QLatin1String("DRY RUN"))
                dryOn << hzName;
            else if (state == QLatin1String("ARMED"))
            {
                if (must && !iHold)
                    toHold << hzName;
                else if (must)
                {
                    keepHolding << hzName;
                    for (quint32 s : k->spottersNow(hz))
                        if (!k->isSpotterHolding(s) && !holdWaitingOn.contains(s))
                            holdWaitingOn << s;
                }
                else
                    (k->hazardsSkipped().contains(hz) ? missed : armedNow) << hzName;
                if (nextCue.isEmpty() && !cues.isEmpty())
                    nextCue = QStringLiteral("%1 %2").arg(cues.first().toObject().value(QStringLiteral("num")).toString(),
                                                          cues.first().toObject().value(QStringLiteral("name")).toString())
                                  .simplified();
            }
            else if (state == QLatin1String("WAITING"))
            {
                waiting << hzName;
                for (quint32 s : k->spottersNow(hz))
                    if (!k->isSpotterArmed(s) && !waitingOn.contains(s))
                        waitingOn << s;
            }
        }
        hazards.append(QJsonObject{ { QStringLiteral("id"), double(hz) }, { QStringLiteral("name"), hzName },
                                    { QStringLiteral("kind"), burst ? QStringLiteral("Burst") : QStringLiteral("Running") },
                                    { QStringLiteral("hold"), must }, { QStringLiteral("state"), state }, { QStringLiteral("with"), with },
                                    { QStringLiteral("dry"), dry }, { QStringLiteral("cues"), cues } });
    }
    o[QStringLiteral("hazards")] = hazards;
    o[QStringLiteral("arms")] = arms;
    // HOLD is for a Burst or one set to Must Hold: nobody else is offered it.
    o[QStringLiteral("holds")] = holds;
    o[QStringLiteral("real")] = realNames.isEmpty() ? QString()
                                                    : tr("FIRES FOR REAL: %1").arg(realNames.join(QStringLiteral(", ")));
    o[QStringLiteral("dry")] = dryNames.isEmpty() ? QString()
                                                  : tr("DRY RUN: %1. Nothing comes out.").arg(dryNames.join(QStringLiteral(", ")));
    QString call, say;
    for (const QString &w : order)
    {
        if (!by.contains(w))
            continue;
        call = w;
        const QString who = by.value(w).join(QStringLiteral(", "));
        if (w == QLatin1String("GO"))
            say = tr("%1 firing — keep holding; lift to cut it").arg(who);
        else if (w == QLatin1String("DRY RUN"))
            say = tr("%1 dry run — keep holding as you would for real").arg(who);
        else if (w == QLatin1String("REFUSED"))
            say = tr("%1: you were holding before the call — lift, then press and hold").arg(who);
        else if (w == QLatin1String("CUT") && resumable)
            say = tr("%1 cut — this cue lets you resume: press and hold").arg(who);
        else if (w == QLatin1String("CUT"))
            say = tr("%1 cut — off until the next standby call").arg(who);
        else if (w == QLatin1String("READY") && !waitingFor.isEmpty())
        {
            waitingFor.removeDuplicates();
            say = tr("%1 READY for you — keep holding; it also needs %2")
                      .arg(who, waitingFor.join(QStringLiteral(", ")));
        }
        else if (w == QLatin1String("READY"))
            say = std::all_of(by.value(w).cbegin(), by.value(w).cend(),
                              [&dryNames](const QString &n) { return dryNames.contains(n); })
                      ? tr("%1 READY — dry run with the GO while you hold").arg(who)
                      : tr("%1 READY — fires with the GO while you hold").arg(who);
        else
            say = tr("Standby %1 — press and hold").arg(who);
        break;
    }
    // Locked out at the desk: nothing arms, holds or fires, so no word of theirs may say it will.
    if (k->hazardsLockedOut())
    {
        call = QStringLiteral("LOCKED OUT");
        say = tr("Hazards are locked out at the console: nothing arms or fires until they are unlocked there.");
    }
    /* No Burst calls for them: what their Running hazards (a laser, haze) are
       doing, and what to do next. Armed and on are not the same thing. */
    if (call.isEmpty() && arms && (!bursts || iArmed || !on.isEmpty() || !onHeld.isEmpty()))
    {
        const QString onto = nextCue.isEmpty() ? tr("its cue") : tr("cue %1").arg(nextCue);
        if (!onHeld.isEmpty())
        {
            call = QStringLiteral("ON");
            say = tr("On now: %1. Keep holding: let go and it goes off.").arg((onHeld + on).join(QStringLiteral(", ")));
        }
        else if (!on.isEmpty())
        {
            call = QStringLiteral("ON");
            say = tr("On now: %1. KILL turns every hazard off.").arg(on.join(QStringLiteral(", ")));
        }
        else if (!dryOn.isEmpty())
        {
            call = QStringLiteral("DRY RUN");
            say = tr("%1 would be on now. Do as you would for real.").arg(dryOn.join(QStringLiteral(", ")));
        }
        else if (!waiting.isEmpty())
        {
            call = QStringLiteral("WAITING");
            say = waitingOn.isEmpty()
                      ? tr("You are armed, but %1 can't fire: ask the console.").arg(waiting.join(QStringLiteral(", ")))
                      : tr("You are armed. Waiting for %1 to arm: %2.")
                            .arg(k->spotterNames(waitingOn), waiting.join(QStringLiteral(", ")));
        }
        else if (!toHold.isEmpty())
        {
            call = QStringLiteral("HOLD");
            say = tr("Armed. Press and keep holding: the GO of %1 turns on %2 only while you hold.")
                      .arg(onto, toHold.join(QStringLiteral(", ")));
        }
        else if (!keepHolding.isEmpty() && !holdWaitingOn.isEmpty())
        {
            call = QStringLiteral("WAITING");
            say = tr("Keep holding. Waiting for %1 to hold: %2.")
                      .arg(k->spotterNames(holdWaitingOn), keepHolding.join(QStringLiteral(", ")));
        }
        else if (!keepHolding.isEmpty())
        {
            call = QStringLiteral("READY");
            say = tr("Keep holding: the GO of %1 turns on %2.").arg(onto, keepHolding.join(QStringLiteral(", ")));
        }
        else if (!missed.isEmpty())
        {
            call = QStringLiteral("ARMED");
            say = tr("Armed now, but too late for this cue. Its GO must be pressed again: %1.")
                      .arg(missed.join(QStringLiteral(", ")));
        }
        else if (!armedNow.isEmpty())
        {
            call = QStringLiteral("ARMED");
            say = tr("Nothing to hold: the GO of %1 turns on %2.").arg(onto, armedNow.join(QStringLiteral(", ")));
        }
        else
        {
            call = QStringLiteral("SAFE");
            say = holds ? tr("When it is clear, tap ARM. Then press HOLD for the GO.")
                        : tr("When it is clear, tap ARM once. The GO then fires it.");
        }
    }
    else if (call.isEmpty())
        say = k->hazardsOf(id).isEmpty() ? tr("No hazard is given to you in this show")
                                         : tr("No call: wait for your standby");
    o[QStringLiteral("call")] = call;
    o[QStringLiteral("say")] = say;
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

QString WebAccessSpotter::pairingKey(const void *client) const
{
    const auto it = m_pairOf.constFind(client);
    if (it == m_pairOf.constEnd() || it->token.isEmpty())
        return QString();
    return it->showId + QLatin1Char('|') + QString::number(it->id) + QLatin1Char('|') + it->token;
}
