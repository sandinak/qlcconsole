/*
  Q Light Controller Plus
  blackoutkeyguard.cpp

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

#include <QStringList>
#include <QTimer>
#include <iterator>

#include "blackoutkeyguard.h"
#include "inputoutputmap.h"
#include "inputpatch.h"
#include "outputrulekeeper.h"
#include "doc.h"

BlackoutKeyGuard::BlackoutKeyGuard(Doc *doc, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
    , m_timer(new QTimer(this))
{
    m_timer->setSingleShot(true);
    connect(m_timer, &QTimer::timeout, this, &BlackoutKeyGuard::slotHeld);
    if (InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr)
    {
        // A board that goes (or comes back) while its key is held: the release never comes.
        connect(iom, &InputOutputMap::inputDeviceDisconnected, this,
                [this](quint32 universe) { slotDeviceChanged(universe); });
        connect(iom, &InputOutputMap::inputDeviceConnected, this,
                [this](quint32 universe) { slotDeviceChanged(universe); });
    }
    // Design and Operate hold differently: a mode change lets go of an arming.
    if (m_doc != nullptr)
        connect(m_doc, &Doc::modeChanged, this, [this]() {
            cancel(tr("Blackout not changed: the mode changed while its key was held."));
            /* A computer key's release may go to another widget across the
               switch: up, so its next press is a press (Q369 review). */
            releaseComputerKeys();
        });
}

BlackoutKeyGuard::~BlackoutKeyGuard()
{
}

void BlackoutKeyGuard::setMode(Mode mode)
{
    m_mode = mode;
    if (isArming() && !isGuardedNow())
        cancel();
}

QString BlackoutKeyGuard::modeName(Mode mode)
{
    switch (mode)
    {
        case AlwaysGuarded: return tr("Always guarded");
        case NeverGuarded:  return tr("Never guarded");
        case GuardedInOperate:
        default:            return tr("Guarded in Operate only");
    }
}

QString BlackoutKeyGuard::modeKey(Mode mode)
{
    switch (mode)
    {
        case AlwaysGuarded: return QStringLiteral("always");
        case NeverGuarded:  return QStringLiteral("never");
        case GuardedInOperate:
        default:            return QStringLiteral("operate");
    }
}

BlackoutKeyGuard::Mode BlackoutKeyGuard::modeFromKey(const QString &key)
{
    if (key == QLatin1String("always"))
        return AlwaysGuarded;
    if (key == QLatin1String("never"))
        return NeverGuarded;
    return GuardedInOperate;
}

bool BlackoutKeyGuard::isGuardedNow() const
{
    switch (m_mode)
    {
        case AlwaysGuarded: return true;
        case NeverGuarded:  return false;
        case GuardedInOperate:
        default:
            return m_doc != nullptr && m_doc->mode() == Doc::Operate;
    }
}

QString BlackoutKeyGuard::armingText() const
{
    // What the hold will do: decided at the press (m_target), so the line and the result agree.
    const QString what = m_target ? tr("Blackout") : tr("Blackout off");
    const QString secs = QString::number(m_holdMs / 1000.0, 'g', 2);
    return m_keyName.isEmpty()
               ? tr("%1: arming — keep holding the key for %2 s.").arg(what, secs)
               : tr("%1: arming — keep holding %2 for %3 s.").arg(what, m_keyName, secs);
}

QString BlackoutKeyGuard::tooSoonText() const
{
    const QString secs = QString::number(m_holdMs / 1000.0, 'g', 2);
    return tr("Blackout not changed: let go too soon. A Blackout key is held for %1 s %2 "
              "(Settings ▸ General ▸ Show Controls).")
        .arg(secs, m_mode == AlwaysGuarded ? tr("in either mode") : tr("in Operate"));
}

void BlackoutKeyGuard::press(const QString &source, quint32 universe, const QString &keyName)
{
    if (source.isEmpty())
        return;
    /* A key already down (a value it sends again while held: a pad's
       pressure, a key repeating) is the one press: never a second toggle. */
    if (m_down.contains(source))
        return;
    m_down.insert(source, universe);
    if (isArming())
        return;     // one at a time: a second key while one arms is not a new press
    InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
    if (iom == nullptr)
        return;
    if (!isGuardedNow())
    {
        toggle(source, !iom->blackout());
        return;
    }
    m_source = source;
    m_universe = universe;
    m_keyName = keyName;
    m_target = !iom->blackout();
    /* An emergency stop lets go of an arming (it is never delayed by one;
       the keeper is made after the map, so connected here). */
    if (OutputRuleKeeper *rules = m_doc->outputRuleKeeper())
        connect(rules, &OutputRuleKeeper::emergencyStopStruck, this, &BlackoutKeyGuard::slotEmergencyStop,
                Qt::UniqueConnection);
    m_timer->start(qMax(0, m_holdMs));
    emit arming(armingText());
}

void BlackoutKeyGuard::release(const QString &source)
{
    m_down.remove(source);
    if (!isArming() || source != m_source)
        return;
    const QString text = tooSoonText();
    endArming();
    emit said(text);
}

void BlackoutKeyGuard::cancel(const QString &why)
{
    if (!isArming())
        return;
    endArming();
    if (!why.isEmpty())
        emit said(why);
}

void BlackoutKeyGuard::releaseComputerKeys()
{
    QStringList keys;
    for (auto it = m_down.constBegin(); it != m_down.constEnd(); ++it)
        if (it.value() == 0xFFFFFFFF)
            keys << it.key();
    for (const QString &k : keys)
        release(k);
}

void BlackoutKeyGuard::reset()
{
    m_down.clear();
    cancel();
}

void BlackoutKeyGuard::slotHeld()
{
    if (!isArming())
        return;
    /* The hold is timed on this thread from the press it was given. A
       release the board has sent may still wait in its input patch (read,
       not yet delivered: a slow frame, a busy main thread): it goes first,
       so a tap is never taken for a hold because the app was late to hear
       the let-go (val, Intel, 12-24: a 40 ms tap came in after the 150 ms
       test hold). */
    if (InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr)
        if (m_universe != 0xFFFFFFFF && m_universe < iom->universesCount())
            if (InputPatch *ip = iom->inputPatch(m_universe))
                ip->deliverNow();
    if (!isArming())
        return;     // it was let go of in time: release() said so
    const QString source = m_source;
    const bool target = m_target;
    endArming();
    toggle(source, target);
}

void BlackoutKeyGuard::slotEmergencyStop()
{
    cancel(tr("Blackout not changed: the emergency stop let go of its key."));
}

void BlackoutKeyGuard::slotDeviceChanged(quint32 universe)
{
    // Its keys' releases never come: up, so their next press is a press.
    for (auto it = m_down.begin(); it != m_down.end();)
        it = it.value() == universe ? m_down.erase(it) : std::next(it);
    if (!isArming() || universe != m_universe)
        return;
    endArming();
    emit said(tr("Blackout not changed: the board went away while its key was held."));
}

void BlackoutKeyGuard::toggle(const QString &source, bool target)
{
    InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
    if (iom == nullptr)
        return;
    // Already there (the toolbar got there first): nothing to do, nothing toggled back.
    if (iom->blackout() == target)
        return;
    m_lastSource = source;
    iom->setBlackout(target);
    emit toggled(iom->blackout());
}

void BlackoutKeyGuard::endArming()
{
    m_timer->stop();
    m_source.clear();
    m_keyName.clear();
    m_universe = 0xFFFFFFFF;
    emit armingEnded();
}
