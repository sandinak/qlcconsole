/*
  Q Light Controller Plus
  floorfollow.cpp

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

#include <QCoreApplication>

#include "floorfollow.h"
#include "monitorproperties.h"
#include "qlcfixturemode.h"
#include "qlcchannel.h"
#include "righeads.h"
#include "fixture.h"
#include "truss.h"
#include "doc.h"

QString FloorFollow::modeKey()   { return QStringLiteral("floorLights"); }
QString FloorFollow::radiusKey() { return QStringLiteral("floorRadius"); }
QString FloorFollow::fadeKey()   { return QStringLiteral("floorFade"); }

bool FloorFollow::cannotPoint(const Fixture *fx)
{
    if (fx == nullptr || fx->fixtureMode() == nullptr)
        return false;
    for (const QLCChannel *ch : fx->fixtureMode()->channels())
    {
        if (ch != nullptr && (ch->group() == QLCChannel::Pan || ch->group() == QLCChannel::Tilt))
            return false;
    }
    return true;
}

bool FloorFollow::isFloorLight(Doc *doc, quint32 fid)
{
    if (doc == nullptr || doc->monitorProperties() == nullptr)
        return false;
    MonitorProperties *props = doc->monitorProperties();
    if (!cannotPoint(doc->fixture(fid)) || !props->containsFixture(fid))
        return false;

    const FixtureRigProps rp = props->fixtureRigProps(fid);
    switch (rp.primaryMount())
    {
        case FixtureRigProps::DeckMount:
        case FixtureRigProps::RiserMount:
            /* On a deck, or a riser's or a step's face or top (inside a
               clear-topped step too): what people walk on. */
            return true;
        case FixtureRigProps::NoMount:
            /* Placed free (or in a studio group's frame): on the floor
               when it sits low. */
            return RigHeads::fixtureCentre(doc, fid).z() <= float(kFloorBand);
        default:
            /* Truss, pipe, tower, hanger: overhead or on the side. */
            return false;
    }
}

QVector<QPointF> FloorFollow::cellPoints(Doc *doc, quint32 fid)
{
    QVector<QPointF> out;
    Fixture *fx = doc != nullptr ? doc->fixture(fid) : nullptr;
    if (fx == nullptr || doc->monitorProperties() == nullptr)
        return out;
    if (fx->heads() > 1)
    {
        const QVector<QVector3D> heads = RigHeads::headPositions(doc, fid);
        out.reserve(heads.size());
        for (const QVector3D &h : heads)
            out << QPointF(h.x(), h.y());
        if (!out.isEmpty())
            return out;
    }
    const QVector3D c = RigHeads::fixtureCentre(doc, fid);
    out << QPointF(c.x(), c.y());
    return out;
}

bool FloorFollow::markPoint(Doc *doc, quint32 fid, QVector3D &at)
{
    Fixture *fx = doc != nullptr ? doc->fixture(fid) : nullptr;
    if (fx == nullptr || doc->monitorProperties() == nullptr)
        return false;
    MonitorProperties *props = doc->monitorProperties();
    const FixtureRigProps rp = props->fixtureRigProps(fid);
    if (!props->containsFixture(fid) && rp.primaryMount() == FixtureRigProps::NoMount)
        return false;
    at = RigHeads::fixtureCentre(doc, fid);
    const FixtureRigProps::MountKind mount = rp.primaryMount();
    const bool hangs = mount == FixtureRigProps::HangerMount
        || ((mount == FixtureRigProps::TrussMount || mount == FixtureRigProps::PipeMount)
            && rp.mountingType == Truss::TopHung);
    if (!hangs)
    {
        const QLCFixtureMode *mode = fx->fixtureMode();
        const int mmHigh = mode != nullptr ? mode->physical().height() : 0;
        at.setZ(at.z() + (mmHigh > 0 ? float(mmHigh) / 1000.0f : 0.1f) * 0.5f);
    }
    return true;
}

double FloorFollow::level(double distM, double radiusM)
{
    const double r = qMax(kLeastRadiusM, radiusM);
    if (distM < 0.0)
        return 0.0;
    if (distM <= r)
        return 1.0;
    return qBound(0.0, 2.0 - distM / r, 1.0);
}

QVector<double> FloorFollow::levels(const Settings &s, const QVector<double> &distM)
{
    QVector<double> out(distM.size(), 0.0);
    if (s.mode == WithinRadius)
    {
        for (int i = 0; i < distM.size(); ++i)
            out[i] = level(distM.at(i), s.radiusM);
    }
    else if (s.mode == Nearest)
    {
        int best = -1;
        for (int i = 0; i < distM.size(); ++i)
            if (distM.at(i) >= 0.0 && (best < 0 || distM.at(i) < distM.at(best)))
                best = i;
        if (best >= 0)
            out[best] = level(distM.at(best), s.radiusM);
    }
    return out;
}

QString FloorFollow::modeName(int mode)
{
    switch (mode)
    {
        case WithinRadius: return QCoreApplication::translate("FloorFollow", "Within radius");
        case Nearest:      return QCoreApplication::translate("FloorFollow", "Nearest");
        default:           return QCoreApplication::translate("FloorFollow", "Off");
    }
}
