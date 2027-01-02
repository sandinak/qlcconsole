/*
  Q Light Controller Plus
  flightpath.cpp

  The way a thrown ball goes, drawn on the plot and in the rig view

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

#include <QPainter>

#include "monitorproperties.h"
#include "flightpath.h"
#include "qlcpalette.h"
#include "flight.h"
#include "scene.h"
#include "doc.h"

namespace
{
constexpr int kSteps = 32;

/* The effect of a scene that throws a ball: null, none. */
const QLCPalette *thrown(Doc *doc, const Scene *scene)
{
    if (scene == nullptr)
        return nullptr;
    for (quint32 pid : scene->runtimePalettes())
    {
        const QLCPalette *p = doc->palette(pid);
        if (p != nullptr && p->type() == QLCPalette::Effect && QLCPalette::effectOwnsLook(p))
            return p;
    }
    return nullptr;
}
}

QList<quint32> FlightPath::throwing(Doc *doc, const QList<quint32> &scenes)
{
    QList<quint32> out;
    for (quint32 sid : scenes)
        if (!out.contains(sid) && thrown(doc, qobject_cast<const Scene *>(doc->function(sid))) != nullptr)
            out << sid;
    return out;
}

QList<FlightPath::Way> FlightPath::ways(Doc *doc, const QList<quint32> &scenes)
{
    QList<Way> out;
    if (scenes.isEmpty() || doc->mode() != Doc::Design)
        return out;
    for (quint32 sid : scenes)
    {
        const Scene *scene = qobject_cast<const Scene *>(doc->function(sid));
        const QLCPalette *p = thrown(doc, scene);
        if (p == nullptr)
            continue;
        const Flight::Ends ends = Flight::ends(doc->monitorProperties(), Flight::thrower(doc, p),
                                               Flight::lander(doc, scene));
        const Flight::Settings s = Flight::between(ends, Flight::fromParams(p->effectParamValues()));
        Way w;
        w.scene = sid;
        w.effect = p->id();
        w.points = Flight::path(ends.from, ends.to, s.arcM, kSteps);
        w.size = s.sizeM;
        out << w;
    }
    return out;
}

void FlightPath::draw(QPainter &painter, const QPolygonF &line, double radius)
{
    if (line.size() < 2)
        return;
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setBrush(Qt::NoBrush);
    const QColor light(255, 190, 70);
    const QPointF middle = line.at(line.size() / 2);
    // A dark line under each: a light background picture shows it too.
    for (int pass = 0; pass < 2; ++pass)
    {
        QPen pen(pass == 0 ? QColor(0, 0, 0, 150) : light, pass == 0 ? 4.0 : 2.0);
        pen.setCosmetic(true);
        pen.setCapStyle(Qt::FlatCap);
        pen.setDashPattern(pass == 0 ? QVector<qreal>{ 3.0, 2.0 } : QVector<qreal>{ 6.0, 4.0 });
        painter.setPen(pen);
        painter.drawPolyline(line);
        pen.setStyle(Qt::SolidLine);
        painter.setPen(pen);
        painter.drawEllipse(middle, radius, radius);
    }
    // Where it lands, and so which way it goes: an arrow head on the last of the line.
    const QLineF last(line.at(line.size() - 3), line.last());
    if (last.length() > 0.0)
    {
        const double head = qMin(radius * 0.6, last.length() * 3.0);
        QLineF a = QLineF::fromPolar(head, last.angle() + 150.0), b = QLineF::fromPolar(head, last.angle() - 150.0);
        a.translate(line.last());
        b.translate(line.last());
        QPen pen(light, 2.0);
        pen.setCosmetic(true);
        painter.setPen(pen);
        painter.drawLine(a);
        painter.drawLine(b);
    }
    painter.restore();
}
