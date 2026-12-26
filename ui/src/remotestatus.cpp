/*
  Q Light Controller Plus
  remotestatus.cpp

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

#include <QSet>

#include "inputdevicenotices.h"
#include "showtreecontroller.h"
#include "surfacelayout.h"
#include "showwebaccess.h"
#include "remotestatus.h"
#include "showoperate.h"
#include "crewcalls.h"
#include "doc.h"

QList<RemoteStatus::Remote> RemoteStatus::read(const Doc *doc)
{
    QList<Remote> out;
    if (doc == nullptr)
        return out;

    // Boards and game controllers: one line a device, whatever universes it is on.
    QSet<QString> patched;
    for (const InputDeviceNotices::Device &d : InputDeviceNotices::devicesOf(doc))
    {
        const QString key = QStringLiteral("dev\n%1\n%2").arg(d.plugin, d.name);
        if (patched.contains(key) || d.otherPort)
            continue;
        const SurfaceLayout layout = SurfaceLayout::forProfile(d.profile);
        Remote r;
        r.name = layout.isValid() ? layout.shortName() : InputDeviceNotices::plainName(d.name);
        if (d.connected)
            m_seen.insert(key, r.name);
        else if (m_seen.contains(key))
            r.state = DroppedDevice;
        else if (d.otherDesk)
            continue;       // another desk's or venue's: nothing is missing here
        else
            r.state = NotHere;
        patched.insert(key);
        out << r;
    }
    // Taken out of the show: it did not drop.
    for (auto it = m_seen.begin(); it != m_seen.end();)
        it = it.key().startsWith(QLatin1String("dev\n")) && !patched.contains(it.key()) ? m_seen.erase(it) : ++it;

    if (const CrewCalls *crew = doc->crewCalls())
    {
        const quint32 next = crew->nextCue();
        const ShowTree::Cue *cue = doc->showTree() != nullptr ? doc->showTree()->cue(next) : nullptr;
        for (const CrewStation &s : crew->stations())
        {
            const QString key = QStringLiteral("crew%1").arg(s.id);
            bool called = false;
            if (cue != nullptr)
                for (const ShowTree::CrewCall &c : crew->callsOf(next))     // a move by hand calls too
                    called = called || c.station == s.id;
            Remote r;
            r.name = s.name;
            r.crew = true;
            r.station = s.id;
            if (crew->hasPhone(s.id))
            {
                m_seen.insert(key, s.name);
                r.state = called && crew->acknowledged(s.id, next) ? StandingBy : Here;
            }
            else
                r.state = m_seen.contains(key) ? DroppedPhone : called ? Wanted : NotHere;
            out << r;
        }
    }

    if (const ShowWebAccess *web = doc->webAccess())
    {
        const QString key = QStringLiteral("run");
        Remote run;
        run.name = tr("Run page");
        run.count = web->runClients();
        if (run.count > 0)
        {
            m_seen.insert(key, run.name);
            out << run;
        }
        else if (m_seen.contains(key) && doc->operateSettings() != nullptr && doc->operateSettings()->remoteGo())
        {
            // It could GO: whoever holds it may still think so.
            run.state = DroppedPhone;
            out << run;
        }
        // A tool for focusing, not for the run: said only while it is there.
        if (web->focusClients() > 0)
        {
            Remote focus;
            focus.name = tr("Focus remote");
            focus.count = web->focusClients();
            out << focus;
        }
    }
    return out;
}

QString RemoteStatus::word(const Remote &r)
{
    switch (r.state)
    {
        case Here: return r.count > 1 ? tr("%1 HERE").arg(r.count) : tr("HERE");
        case StandingBy: return tr("STANDING BY");
        case NotHere:
        case Wanted: return tr("NOT HERE");
        case DroppedPhone:
        case DroppedDevice: return tr("DROPPED");
    }
    return QString();
}
