/*
  Q Light Controller Plus
  layerreach.cpp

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

#include "showtreecontroller.h"
#include "beamlanding.h"
#include "layerreach.h"
#include "fixture.h"
#include "doc.h"

using namespace ShowTree;

namespace
{
QString tr(const char *text)
{
    return QCoreApplication::translate("LayerReach", text);
}
}

QString LayerReach::words(const QStringList &keys)
{
    QStringList all;
    for (const QString &key : keys)
    {
        if (key == KeyColour)
            all << tr("colour mixing");
        else if (key == KeyDimmer)
            all << tr("dimmer");
        else if (key == KeyPosition)
            all << tr("pan") << tr("tilt");
        else if (key == KeyGobo)
            all << tr("gobo");
        else if (key == KeyZoom)
            all << tr("zoom");
        else if (key == KeyBeam)
            all << tr("focus") << tr("frost") << tr("iris");
        else if (key == KeyShutter)
            all << tr("shutter");
        else
            all << keyLabel(key).toLower();
    }
    if (all.count() < 2)
        return all.join(QString());
    const QString last = all.takeLast();
    return tr("%1 or %2").arg(all.join(QStringLiteral(", ")), last);
}

QString LayerReach::noneOfThese(const QStringList &keys, int lights)
{
    if (keys.isEmpty())
        return QString();
    return (lights == 1 ? tr("This light has no %1.") : tr("These lights have no %1.")).arg(words(keys));
}

QList<quint32> LayerReach::unknown(Doc *doc, const Target &target)
{
    QList<quint32> out;
    for (quint32 id : doc->showTree()->targetFixtures(target))
    {
        const Fixture *fx = doc->fixture(id);
        if (fx != nullptr && fx->definitionUnavailable())
            out << id;
    }
    return out;
}

QString LayerReach::notCounting(Doc *doc, const Target &target, const QList<quint32> &unknown)
{
    if (unknown.isEmpty())
        return QString();
    const QString name = doc->showTree()->partLabel(target, unknown);
    if (unknown.count() == 1 && !name.isEmpty())
        return tr("Not counting %1: its definition is missing.").arg(name);
    return tr("Not counting %1: their definition is missing.")
           .arg(name.isEmpty() ? tr("%1 of them").arg(unknown.count()) : name);
}

QString LayerReach::missing(Doc *doc, const Target &target, const QList<quint32> &unknown)
{
    if (unknown.isEmpty())
        return QString();
    const QString name = doc->showTree()->partLabel(target, unknown);
    const QString who = name.isEmpty() ? tr("%1 lights").arg(unknown.count()) : name;
    return (unknown.count() == 1 ? tr("Definition missing: %1") : tr("Definitions missing: %1")).arg(who);
}

QString LayerReach::noneHere(const QString &key)
{
    return tr("no %1").arg(words({ key }));
}

QString LayerReach::onlySome(Doc *doc, const Target &target, const QList<quint32> &misses)
{
    const ShowTreeController *st = doc->showTree();
    const QList<quint32> all = st->targetFixtures(target);
    QList<quint32> reached;
    for (quint32 id : all)
        if (!misses.contains(id))
            reached << id;
    /* By name while it fits on the row's one line ("applies to 10 of 16" did):
       whose it is, else whose it isn't, else how many. The hover has them all. */
    const int most = 20;
    const QString has = st->partLabel(target, reached), hasNot = st->partLabel(target, misses);
    const QString only = tr("%1 only").arg(has), allBut = tr("all but %1").arg(hasNot);
    if (!has.isEmpty() && only.length() <= most)
        return only;
    if (!hasNot.isEmpty() && allBut.length() <= most)
        return allBut;
    return tr("%1 of %2 lights").arg(reached.count()).arg(all.count());
}

QString LayerReach::whereFixed(Doc *doc, const Target &target, const QList<quint32> &misses, QList<quint32> *lights)
{
    QList<BeamLanding::Result> landings;
    QList<quint32> known;
    for (quint32 id : misses)
    {
        const BeamLanding::Result r = BeamLanding::landFixed(doc, id);
        if (!r.valid())
            continue;
        landings << r;
        known << id;
    }
    if (lights != nullptr)
        *lights = known;
    if (known.isEmpty())
        return QString();
    const ShowTreeController *st = doc->showTree();
    const QString places = BeamLanding::places(doc, landings);
    const int n = int(known.count()), total = int(st->targetFixtures(target).count());
    if (n < total)
    {
        const QString name = st->partLabel(target, known);
        // Beside others that don't move but have no one place (bars, strips).
        if (misses.count() == total)
            return name.isEmpty() ? tr("Fixed: %1 of them point %2.").arg(n).arg(places)
                   : n == 1       ? tr("Fixed: %1 points %2.").arg(name, places)
                                  : tr("Fixed: %1 point %2.").arg(name, places);
        // Beside lights that move: by name.
        return name.isEmpty() ? tr("%1 of them are fixed: %2.").arg(n).arg(places)
               : n == 1       ? tr("%1 is fixed: %2.").arg(name, places)
                              : tr("%1 are fixed: %2.").arg(name, places);
    }
    bool one = true;
    for (const BeamLanding::Result &r : landings)
        one = one && BeamLanding::places(doc, { r }) == places;
    return n == 1         ? tr("Fixed: points %1.").arg(places)
           : one && n == 2 ? tr("Fixed: both point %1.").arg(places)
           : one           ? tr("Fixed: all %1 point %2.").arg(n).arg(places)
                           : tr("Fixed: %1.").arg(places);
}
