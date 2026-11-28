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

#include <QTimer>

#include "blackoutkeyguard.h"
#include "inputoutputmap.h"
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
    const InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
    const bool on = iom != nullptr && iom->blackout();
    const QString what = on ? tr("Blackout off") : tr("Blackout");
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
    if (source.isEmpty() || isArming())
        return;     // one at a time: a second key while one arms is not a new press
    if (!isGuardedNow())
    {
        toggle(source);
        return;
    }
    m_source = source;
    m_universe = universe;
    m_keyName = keyName;
    m_timer->start(qMax(0, m_holdMs));
    emit arming(armingText());
}

void BlackoutKeyGuard::release(const QString &source)
{
    if (!isArming() || source != m_source)
        return;
    const QString text = tooSoonText();
    endArming();
    emit said(text);
}

void BlackoutKeyGuard::cancel()
{
    if (isArming())
        endArming();
}

void BlackoutKeyGuard::slotHeld()
{
    if (!isArming())
        return;
    const QString source = m_source;
    endArming();
    toggle(source);
}

void BlackoutKeyGuard::slotDeviceChanged(quint32 universe)
{
    if (!isArming() || universe != m_universe)
        return;
    endArming();
    emit said(tr("Blackout not changed: the board went away while its key was held."));
}

void BlackoutKeyGuard::toggle(const QString &source)
{
    InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
    if (iom == nullptr)
        return;
    m_lastSource = source;
    emit toggled(iom->toggleBlackout());
}

void BlackoutKeyGuard::endArming()
{
    m_timer->stop();
    m_source.clear();
    m_keyName.clear();
    m_universe = 0xFFFFFFFF;
    emit armingEnded();
}
