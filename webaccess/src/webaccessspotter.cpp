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

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>

#include "webaccessspotter.h"
#include "outputrulekeeper.h"
#include "showoperate.h"
#include "showcontrol.h"
#include "showtreecontroller.h"
#include "fixture.h"
#include "doc.h"

WebAccessSpotter::WebAccessSpotter(Doc *doc, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
{
    // Four times a second while a page is open, and at once on a change.
    m_timer.setInterval(250);
    connect(&m_timer, &QTimer::timeout, this, &WebAccessSpotter::poll);
    /* The next cues that fire each hazard are worked out again only when
       the show moves or changes (safety review S1), never per poll: the
       walk reads every cue's levels. */
    if (OutputRuleKeeper *k = m_doc->outputRuleKeeper())
        m_spotters = k->spotters();
    auto stale = [this]() { m_cuesValid = false; };
    if (OutputRuleKeeper *k = m_doc->outputRuleKeeper())
    {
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
       no phone holds anything, and each must lift before its next press
       counts -- a press in flight across it is no fresh one (re-review R1). */
    connect(m_doc, &Doc::cleared, this, [this]() {
        m_holder.clear();
        for (auto it = m_spotterOf.constBegin(); it != m_spotterOf.constEnd(); ++it)
            m_mustLift.insert(it.key());
        m_cuesValid = false;
        m_last.clear();
    });
    /* The show's PIN changed (set, changed, cleared): no page keeps the
       old unlock, and what an unlocked page held is let go (review N5). */
    if (ShowOperate *op = m_doc->operateSettings())
    {
        m_pinHash = op->pinHash();
        connect(op, &ShowOperate::settingsChanged, this, [this]() {
            const QString now = m_doc->operateSettings()->pinHash();
            if (now == m_pinHash)
                return;
            m_pinHash = now;
            m_unlocked.clear();
            OutputRuleKeeper *k = m_doc->outputRuleKeeper();
            for (auto it = m_holder.constBegin(); it != m_holder.constEnd(); ++it)
                if (k != nullptr)
                    k->setSpotterHold(it.key(), false);
            m_holder.clear();
            m_last.clear();
            poll();
        });
    }
}

QJsonArray WebAccessSpotter::cuesOf(quint32 hazard) const
{
    if (!m_cuesValid)
    {
        m_cues.clear();
        m_cuesValid = true;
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
    return m_doc->operateSettings() != nullptr && m_doc->operateSettings()->hasPin();
}

void WebAccessSpotter::addClient(const void *client)
{
    if (!m_spotterOf.contains(client))
        m_spotterOf.insert(client, QString());
    m_last.remove(client);
    if (!m_timer.isActive())
        m_timer.start();
    poll();
}

void WebAccessSpotter::removeClient(const void *client)
{
    // Its hold, if it had one, is let go now: a closed page holds nothing.
    for (auto it = m_holder.begin(); it != m_holder.end();)
    {
        if (it.value() == client)
        {
            if (OutputRuleKeeper *k = m_doc->outputRuleKeeper())
                k->setSpotterHold(it.key(), false);
            it = m_holder.erase(it);
        }
        else
            ++it;
    }
    m_spotterOf.remove(client);
    m_unlocked.remove(client);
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
    const QString was = m_spotterOf.value(client);
    if (was != name && m_holder.value(was) == client)
    {
        if (OutputRuleKeeper *k = m_doc->outputRuleKeeper())
            k->setSpotterHold(was, false);
        m_holder.remove(was);
    }
    m_spotterOf.insert(client, name);
    m_last.remove(client);
    poll();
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
       so no phone holds one until it is touched again. */
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const QStringList now = k != nullptr ? k->spotters() : QStringList();
    if (now != m_spotters)
    {
        /* Every hold changes hands: no phone holds one, and each must lift
           before its next press counts -- a press in flight across the
           change is not a fresh one (safety review S2). */
        const bool had = !m_spotters.isEmpty();
        m_spotters = now;
        m_holder.clear();
        if (had)
            for (auto it = m_spotterOf.constBegin(); it != m_spotterOf.constEnd(); ++it)
                m_mustLift.insert(it.key());
        return;
    }
    /* A hold the console let go of and wants pressed again (its phone's
       lease ran out, a disarm): no phone holds it now, so a phone that
       came back on a new connection -- or another -- may press it. */
    for (auto it = m_holder.begin(); it != m_holder.end();)
    {
        if (k != nullptr && !k->spotterHeld(it.key()) && k->spotterNeedsRelease(it.key()))
            it = m_holder.erase(it);
        else
            ++it;
    }
}

WebAccessSpotter::Result WebAccessSpotter::hold(const void *client, bool down)
{
    syncSpotters();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const QString name = m_spotterOf.value(client);
    if (k == nullptr || name.isEmpty() || !k->spotters().contains(name))
        return NoSpotter;
    const void *holder = m_holder.value(name, nullptr);
    if (!down)
    {
        m_mustLift.remove(client);
        /* Only the phone that holds it lets it go (or any, when none
           does: an up then only says a finger left the glass). */
        if (holder == client || holder == nullptr)
        {
            k->setSpotterHold(name, false);
            m_holder.remove(name);
        }
        poll();
        return Done;
    }
    if (pinRequired() && !m_unlocked.contains(client))
        return NeedPin;
    if (m_mustLift.contains(client))
        return NeedsRelease;
    if (holder != nullptr && holder != client)
        return HeldElsewhere;
    m_holder.insert(name, client);
    if (!k->setSpotterHold(name, true))
    {
        poll();
        return NeedsRelease;
    }
    poll();
    return Done;
}

void WebAccessSpotter::beat(const void *client, bool down)
{
    syncSpotters();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const QString name = m_spotterOf.value(client);
    if (k == nullptr || name.isEmpty() || m_holder.value(name, nullptr) != client)
        return;
    if (down)
        k->renewSpotterLease(name);
    else
    {
        // The page is up: an up the console never heard (a lost message).
        k->setSpotterHold(name, false);
        m_holder.remove(name);
        poll();
    }
}

void WebAccessSpotter::poll()
{
    syncSpotters();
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
    const QString name = m_spotterOf.value(client);
    QJsonObject o;
    o[QStringLiteral("api")] = 1;
    o[QStringLiteral("mode")] = m_doc->mode() == Doc::Operate ? QStringLiteral("LIVE") : QStringLiteral("DESIGN");
    o[QStringLiteral("beat")] = OutputRuleKeeper::kSpotterBeatMs;
    o[QStringLiteral("lease")] = OutputRuleKeeper::kSpotterLeaseMs;
    o[QStringLiteral("pin")] = pinRequired() && !m_unlocked.contains(client);
    QJsonArray names;
    const QStringList spotters = k != nullptr ? k->spotters() : QStringList();
    for (const QString &s : spotters)
        names.append(s);
    o[QStringLiteral("spotters")] = names;
    const bool known = k != nullptr && spotters.contains(name);
    o[QStringLiteral("spotter")] = known ? name : QString();
    o[QStringLiteral("known")] = known;
    if (!known)
        return QJsonDocument(o).toJson(QJsonDocument::Compact);

    const void *holder = m_holder.value(name, nullptr);
    o[QStringLiteral("held")] = k->spotterHeld(name);
    o[QStringLiteral("mine")] = holder == client;
    o[QStringLiteral("elsewhere")] = holder != nullptr && holder != client;
    o[QStringLiteral("release")] = k->spotterNeedsRelease(name);

    /* Each hazard's state, and the one that matters most: GO (out now),
       REFUSED, CUT, READY, STANDBY -- the console's own words. */
    static const QStringList order { QStringLiteral("GO"), QStringLiteral("REFUSED"), QStringLiteral("CUT"),
                                     QStringLiteral("READY"), QStringLiteral("STANDBY") };
    QHash<QString, QStringList> by;
    bool resumable = false;
    QJsonArray hazards;
    for (quint32 id : k->hazardsOfSpotter(name))
    {
        const Fixture *fx = m_doc->fixture(id);
        const QString hz = fx != nullptr ? fx->name() : tr("A hazard");
        QString state;
        if (k->hazardLive(id))
            state = QStringLiteral("GO");
        else
            switch (k->hazardHoldCall(id))
            {
                case OutputRuleKeeper::CallRefused: state = QStringLiteral("REFUSED"); break;
                case OutputRuleKeeper::CallReady: state = QStringLiteral("READY"); break;
                case OutputRuleKeeper::CallStandby: state = QStringLiteral("STANDBY"); break;
                case OutputRuleKeeper::NoCall: break;
            }
        if (state.isEmpty() && k->hazardResumable(id))
        {
            state = QStringLiteral("CUT");
            resumable = true;
        }
        else if (state.isEmpty() && k->hazardCutBySpotter(id))
            state = QStringLiteral("CUT");
        if (!state.isEmpty())
            by[state] << hz;
        const QJsonArray cues = cuesOf(id);
        hazards.append(QJsonObject{ { QStringLiteral("id"), double(id) }, { QStringLiteral("name"), hz },
                                    { QStringLiteral("state"), state }, { QStringLiteral("cues"), cues } });
    }
    o[QStringLiteral("hazards")] = hazards;
    QString call, say;
    for (const QString &w : order)
    {
        if (!by.contains(w))
            continue;
        call = w;
        const QString who = by.value(w).join(QStringLiteral(", "));
        if (w == QLatin1String("GO"))
            say = tr("%1 firing — keep holding; lift to cut it").arg(who);
        else if (w == QLatin1String("REFUSED"))
            say = tr("%1: you were holding before the call — lift, then press and hold").arg(who);
        else if (w == QLatin1String("CUT") && resumable)
            say = tr("%1 cut — this cue lets you resume: press and hold").arg(who);
        else if (w == QLatin1String("CUT"))
            say = tr("%1 cut — off until the next standby call").arg(who);
        else if (w == QLatin1String("READY"))
            say = tr("%1 READY — fires with the GO while you hold").arg(who);
        else
            say = tr("Standby %1 — press and hold").arg(who);
        break;
    }
    if (call.isEmpty())
        say = k->hazardsOfSpotter(name).isEmpty() ? tr("No hazard is given to you in this show")
                                                  : tr("No call: wait for your standby");
    o[QStringLiteral("call")] = call;
    o[QStringLiteral("say")] = say;
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}
