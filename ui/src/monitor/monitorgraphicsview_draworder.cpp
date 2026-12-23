/*
  Q Light Controller Plus
  monitorgraphicsview_draworder.cpp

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

/* What draws over what on the plot, from the order of Plot Layers
   (MonitorProperties::listOrderDraws(), PlotStack). Looking down only: Front
   and Side keep each kind's own height, and the Rig Overview is true 3D. */

#include <QGraphicsScene>
#include <QTimer>

#include "monitorgraphicsview.h"
#include "monitorfixtureitem.h"
#include "monitorproperties.h"
#include "monitorimageitem.h"
#include "networknodeitem.h"
#include "networktopology.h"
#include "platformitem.h"
#include "pipeitem.h"
#include "powerdistribution.h"
#include "powersourceitem.h"
#include "hangeritem.h"
#include "hanger.h"
#include "pipe.h"
#include "plotstack.h"
#include "scenery.h"
#include "sceneryitem.h"
#include "stageplatform.h"
#include "stagepieceitem.h"
#include "stagetarget.h"
#include "stand.h"
#include "standitem.h"
#include "targetitem.h"
#include "tower.h"
#include "toweritem.h"
#include "truss.h"
#include "trussitem.h"
#include "doc.h"

namespace
{
    // Each kind's own height on the plot, as its item sets it.
    const double kFixtureZ = 2.0;
    const double kBackgroundZ = 0.0;
    const double kStep = 1e-5;          ///< one thing under another
}

QList<MonitorGraphicsView::PlotThing> MonitorGraphicsView::plotThings() const
{
    QList<PlotThing> out;
    MonitorProperties *props = m_doc->monitorProperties();
    if (props == nullptr)
        return out;
    auto add = [&](const char *kind, quint32 id, quint32 layerId, quint32 groupId, double z,
                   const QList<QGraphicsItem *> &items) {
        PlotThing t;
        t.kind = QLatin1String(kind);
        t.id = id;
        t.layerId = layerId;
        t.groupId = groupId;
        t.on = PlotStack::mountOf(props, t.kind, id);
        t.height = t.z = z;
        t.items = items;
        out << t;
    };

    QList<quint32> ids = props->fixtureItemsID();
    std::sort(ids.begin(), ids.end());
    foreach (quint32 fid, ids)
        if (MonitorFixtureItem *it = m_fixtures.value(fid, nullptr))
            add("fixture", fid, props->fixtureLayer(fid), props->fixtureGroup(fid), kFixtureZ, { it });
    foreach (Truss *t, props->trusses())
        if (TrussItem *it = m_trussItems.value(t->id(), nullptr))
            add("truss", t->id(), t->layerId(), t->groupId(), -0.5, { it });
    foreach (StagePlatform *p, props->platforms())
    {
        PlatformItem *it = m_platformItems.value(p->id(), nullptr);
        if (it == nullptr || props->isApronPlatform(p->id()))
            continue;
        add("platform", p->id(), p->layerId(), p->groupId(), -1.0, { it });
        // Of two decks nobody ordered, the higher one is on top.
        out.last().height += 0.001 * qBound(0.0, double(props->platformBaseZ(p->id()) + p->height()), 10.0);
    }
    foreach (Pipe *p, props->pipes())
        if (PipeItem *it = m_pipeItems.value(p->id(), nullptr))
            add("pipe", p->id(), p->layerId(), p->groupId(), -0.5, { it });
    foreach (Stand *s, props->stands())
        if (StandItem *it = m_standItems.value(s->id(), nullptr))
            add("stand", s->id(), s->layerId(), s->groupId(), -0.8, { it });
    foreach (Scenery *s, props->sceneries())
        if (SceneryItem *it = m_sceneryItems.value(s->id(), nullptr))
            add("scenery", s->id(), s->layerId(), s->groupId(), isElevation() ? -1.2 : -0.95, { it });
    foreach (Hanger *h, props->hangers())
    {
        HangerItem *it = m_hangerItems.value(h->id(), nullptr);
        if (it == nullptr)
            continue;
        // With what it hangs off, as in the list.
        quint32 lid = h->layerId(), gid = 0;
        if (h->parentKind() == Hanger::OnTruss)
        {
            if (const Truss *t = props->truss(h->parentId())) { lid = t->layerId(); gid = t->groupId(); }
        }
        else if (const Tower *t = props->tower(h->parentId())) { lid = t->layerId(); gid = t->groupId(); }
        add("hanger", h->id(), lid, gid, 1.8, { it });
    }
    foreach (Tower *t, props->towers())
        if (TowerItem *it = m_towerItems.value(t->id(), nullptr))
            add("tower", t->id(), t->layerId(), t->groupId(), -0.9, { it });
    foreach (StageTarget *t, props->stageTargets())
        if (TargetItem *it = m_targetItems.value(t->id(), nullptr))
            add("target", t->id(), t->layerId(), t->groupId(), 3.0, { it });
    const PowerDistribution *pd = m_doc->powerDistribution();
    foreach (PowerSourceItem *it, m_powerSourceItems)
        if (it->sourceIndex() >= 0 && it->sourceIndex() < pd->sources().size())
        {
            const PowerSource &src = pd->sources().at(it->sourceIndex());
            add("power", quint32(it->sourceIndex()), src.layerId, src.groupId, 0.5, { it });
        }
    const NetworkTopology *nt = m_doc->networkTopology();
    foreach (NetworkNodeItem *it, m_networkNodeItems)
        if (it->nodeIndex() >= 0 && it->nodeIndex() < nt->nodes().size())
        {
            const NetworkNode &n = nt->nodes().at(it->nodeIndex());
            add("network", quint32(it->nodeIndex()), n.layerId, n.groupId, 0.5, { it });
        }
    for (auto it = m_imageItems.constBegin(); it != m_imageItems.constEnd(); ++it)
    {
        const MonitorProperties::MonitorImage img = props->image(it.key());
        add("image", it.key(), img.layerId, img.groupId, -2.0, { it.value() });
    }
    if (m_apronDeckItem != nullptr)
    {
        QList<QGraphicsItem *> items { m_apronDeckItem };
        // What picks it, over the deck it draws.
        if (QGraphicsItem *piece = m_stagePieceItems.value(int(MonitorProperties::ApronPiece), nullptr))
            items.prepend(piece);
        // With the main deck, which it carries on, whatever layer it is listed on.
        const StagePlatform *deck = props->mainDeck();
        add("stage", quint32(MonitorProperties::ApronPiece), deck != nullptr ? deck->layerId() : 0, 0, -0.98, items);
    }
    return out;
}

QStringList MonitorGraphicsView::plotOrder() const
{
    QList<PlotStack::Thing> things;
    foreach (const PlotThing &t, plotThings())
        things << t;
    return PlotStack::topToBottom(m_doc->monitorProperties(), things);
}

void MonitorGraphicsView::scheduleDrawOrder()
{
    if (m_drawOrderQueued)
        return;
    m_drawOrderQueued = true;
    QTimer::singleShot(0, this, [this]() {
        if (m_drawOrderQueued && !m_itemsRebuilding)
            applyDrawOrder();
        m_drawOrderQueued = false;
    });
}

namespace
{
    /* What an item covers on the plot, and all it draws (its name too). */
    struct Placed
    {
        QRectF body, whole;
        double z = 0.0;
        bool covers = false;
    };

    Placed placed(const QGraphicsItem *it)
    {
        Placed p;
        p.body = it->mapToScene(MonitorGraphicsView::itemGeometryRect(it)).boundingRect();
        p.whole = p.body.united(it->sceneBoundingRect());
        p.covers = it->isVisible();
        return p;
    }
}

void MonitorGraphicsView::applyDrawOrder()
{
    m_drawOrderQueued = false;
    MonitorProperties *props = m_doc->monitorProperties();
    if (props == nullptr || m_scene == nullptr)
        return;
    const bool byList = props->listOrderDraws() && m_pov == PovTop;
    if (!byList && !m_drawnByList)
        return;                         // by kind, as every item is made
    m_drawnByList = byList;
    if (m_bgItem != nullptr)
        m_bgItem->setZValue(byList ? -1000.0 : kBackgroundZ);

    const QList<PlotThing> things = plotThings();
    QHash<QString, int> at;
    QList<PlotStack::Thing> plain;
    for (int i = 0; i < things.size(); i++)
    {
        at.insert(PlotStack::key(things.at(i).kind, things.at(i).id), i);
        plain << things.at(i);
    }

    /* Each keeps its kind's own height, so the grid, the aim lines and the
       light pools stay between the decks and the lights, unless something
       listed above it lies over it: then it goes just under that. */
    QList<Placed> above;
    above.reserve(things.size());
    foreach (const QString &k, PlotStack::topToBottom(props, plain))
    {
        const int i = at.value(k, -1);
        if (i < 0)
            continue;                   // a group
        const PlotThing &t = things.at(i);
        QGraphicsItem *first = t.items.last();      // the one it draws with
        /* A selected light comes to the front to be taken hold of
           (MonitorFixtureItem::itemChange()): it keeps that. */
        const bool raised = t.kind == QLatin1String("fixture") && first->isSelected();
        Placed p = placed(first);
        p.z = t.z;
        if (raised)
            continue;
        if (byList)
        {
            foreach (const Placed &a, above)
                if (a.z - kStep < p.z && a.body.intersects(p.whole))
                    p.z = a.z - kStep;
        }
        foreach (QGraphicsItem *it, t.items)
            it->setZValue(p.z + (it == first ? 0.0 : kStep / 2.0));     // same: does nothing
        if (p.covers)
            above << p;
    }
}

void MonitorGraphicsView::orderPlotByList()
{
    MonitorProperties *props = m_doc->monitorProperties();
    if (props == nullptr || props->listOrderDraws())
        return;
    // The layers stay in the order the person left them.
    props->setListOrderDraws(true);
    m_doc->setModified();
    scheduleDrawOrder();
}
