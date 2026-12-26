/*
  Q Light Controller Plus
  plotstack.cpp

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
#include <algorithm>
#include <functional>

#include "plotstack.h"
#include "monitorproperties.h"
#include "hanger.h"
#include "pipe.h"
#include "truss.h"

QString PlotStack::key(const QString &kind, quint32 id)
{
    return kind + QLatin1Char(':') + QString::number(id);
}

QString PlotStack::mountOf(const MonitorProperties *props, const QString &kind, quint32 id)
{
    if (kind == QLatin1String("fixture"))
    {
        const FixtureRigProps rp = props->fixtureRigProps(id);
        if (rp.onHanger())
            return key(QStringLiteral("hanger"), rp.hangerId);
        if (rp.trussId != Truss::invalidId())
            return key(QStringLiteral("truss"), rp.trussId);
        if (rp.onTower())
            return key(QStringLiteral("tower"), rp.towerId);
        if (rp.onPipe())
            return key(QStringLiteral("pipe"), rp.pipeId);
        if (rp.onRiser())
            return key(QStringLiteral("platform"), rp.riserPlatformId);
        return QString();
    }
    if (kind == QLatin1String("hanger"))
    {
        const Hanger *h = props->hanger(id);
        if (h == nullptr)
            return QString();
        return key(h->parentKind() == Hanger::OnTower ? QStringLiteral("tower") : QStringLiteral("truss"), h->parentId());
    }
    if (kind == QLatin1String("truss"))
    {
        const Truss *t = props->truss(id);
        if (t != nullptr && t->isChildBar())
            return key(QStringLiteral("truss"), t->parentTrussId());
        if (t != nullptr && t->isStandMounted())
            return key(QStringLiteral("stand"), t->standId());
        return QString();
    }
    if (kind == QLatin1String("pipe"))
    {
        const Pipe *p = props->pipe(id);
        if (p != nullptr && p->isBarOnPipe())
            return key(QStringLiteral("pipe"), p->parentPipeId());
        if (p != nullptr && p->isTrussHung())
            return key(QStringLiteral("truss"), p->parentTrussId());
        if (p != nullptr && p->isStandMounted())
            return key(QStringLiteral("stand"), p->standId());
        return QString();
    }
    return QString();
}

QStringList PlotStack::topToBottom(const MonitorProperties *props, const QList<Thing> &things)
{
    /* The list as a tree. A node is a thing, or a group; a structure that
       has a group of its own ("T-1 · on truss") is that group's node. */
    QHash<QString, int> thingOf;
    for (int i = 0; i < things.size(); i++)
        thingOf.insert(key(things.at(i).kind, things.at(i).id), i);

    QHash<QString, QString> nodeOf;             // thing -> its node, when another's
    QHash<QString, QString> anchorOf;           // the other way
    QHash<quint32, MonitorProperties::MonitorGroup> groups;
    foreach (const MonitorProperties::MonitorGroup &g, props->groups())
    {
        groups.insert(g.id, g);
        const QString anchor = key(g.anchorKind, g.anchorId);
        if (!g.anchorKind.isEmpty() && thingOf.contains(anchor)
            && things.at(thingOf.value(anchor)).groupId == g.id)
        {
            nodeOf.insert(anchor, key(QStringLiteral("group"), g.id));
            anchorOf.insert(key(QStringLiteral("group"), g.id), anchor);
        }
    }
    auto node = [&](const QString &k) { return nodeOf.value(k, k); };
    auto layerKey = [&](quint32 id) { return key(QStringLiteral("layer"), props->layer(id).id); };

    QHash<QString, QString> parentOf;
    QStringList nodes;                          // groups first, then as gathered
    QList<quint32> gids = groups.keys();
    std::sort(gids.begin(), gids.end());
    foreach (quint32 gid, gids)
    {
        const MonitorProperties::MonitorGroup g = groups.value(gid);
        const QString k = key(QStringLiteral("group"), gid);
        nodes << k;
        parentOf.insert(k, groups.contains(g.parentGroupId) ? key(QStringLiteral("group"), g.parentGroupId)
                                                            : layerKey(g.layerId));
    }
    foreach (const Thing &t, things)
    {
        const QString k = key(t.kind, t.id);
        if (nodeOf.contains(k))
            continue;
        nodes << k;
        QString up = groups.contains(t.groupId) ? key(QStringLiteral("group"), t.groupId) : layerKey(t.layerId);
        /* Under what it is mounted on, on the same layer. In a group of its
           own it stays, unless what it is on is in there too. */
        if (thingOf.contains(t.on))
        {
            const Thing &host = things.at(thingOf.value(t.on));
            const bool grouped = groups.contains(t.groupId) && t.groupId != host.groupId
                                 && groups.value(t.groupId).anchorKind.isEmpty();
            if (props->layer(host.layerId).id == props->layer(t.layerId).id
                && !grouped && node(t.on) != k)
                up = node(t.on);
        }
        parentOf.insert(k, up);
    }

    QHash<QString, QStringList> childrenOf;
    foreach (const QString &k, nodes)
        childrenOf[parentOf.value(k)] << k;

    // How high a node reaches by kind: a group's is the highest in it.
    QHash<QString, double> heights;
    std::function<double(const QString &, int)> heightOf = [&](const QString &k, int depth) -> double {
        const auto known = heights.constFind(k);
        if (known != heights.constEnd())
            return known.value();
        double h = thingOf.contains(k) ? things.at(thingOf.value(k)).height : -1e6;
        const QString anchor = anchorOf.value(k);
        if (!anchor.isEmpty())
        {
            // A structure goes by its own kind, whatever hangs on it.
            h = things.at(thingOf.value(anchor)).height;
        }
        else if (!thingOf.contains(k) && depth < 64)
        {
            foreach (const QString &c, childrenOf.value(k))
                h = qMax(h, heightOf(c, depth + 1));
        }
        heights.insert(k, h);
        return h;
    };

    QHash<QString, int> rank;
    const QStringList ordered = props->drawOrder();
    for (int i = 0; i < ordered.size(); i++)
        if (!rank.contains(ordered.at(i)))
            rank.insert(ordered.at(i), i);

    QStringList out;
    QSet<QString> done;
    std::function<void(const QString &)> put = [&](const QString &k) {
        if (done.contains(k))
            return;
        done.insert(k);
        QStringList byHand, byKind;
        foreach (const QString &c, childrenOf.value(k))
            (rank.contains(c) ? byHand : byKind) << c;
        std::stable_sort(byHand.begin(), byHand.end(),
                         [&](const QString &a, const QString &b) { return rank.value(a) < rank.value(b); });
        std::stable_sort(byKind.begin(), byKind.end(),
                         [&](const QString &a, const QString &b) { return heightOf(a, 0) > heightOf(b, 0); });
        /* A thing nobody placed goes over the first one of its kind or a
           lower one: a new light over the decks, a new deck under the lights. */
        QStringList row;
        foreach (const QString &h, byHand)
        {
            while (!byKind.isEmpty() && heightOf(byKind.first(), 0) >= heightOf(h, 0))
                row << byKind.takeFirst();
            row << h;
        }
        row << byKind;
        foreach (const QString &c, row)
            put(c);
        // Under what is on it.
        const QString anchor = anchorOf.value(k);
        if (!anchor.isEmpty())
            out << anchor;
        if (!k.startsWith(QLatin1String("layer:")))
            out << k;
    };
    foreach (const MonitorProperties::MonitorLayer &l, props->layers())
        put(key(QStringLiteral("layer"), l.id));
    foreach (const QString &k, nodes)           // a group that is in itself, in an old file
        put(k);
    return out;
}
