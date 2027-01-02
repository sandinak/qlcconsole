/*
  Q Light Controller Plus - qlcconsole
  housearea.cpp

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
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QtMath>

#include "housearea.h"
#include "qlcfile.h"

QString HouseArea::kindToString(int kind)
{
    switch (kind)
    {
        case Rake: return QStringLiteral("Rake");
        case Pit: return QStringLiteral("Pit");
        default: return QStringLiteral("Flat");
    }
}

int HouseArea::stringToKind(const QString &s)
{
    if (s == QLatin1String("Rake"))
        return Rake;
    if (s == QLatin1String("Pit"))
        return Pit;
    return Flat;
}

QString HouseArea::kindLabel(int kind)
{
    switch (kind)
    {
        case Rake: return QCoreApplication::translate("HouseArea", "Raked floor");
        case Pit: return QCoreApplication::translate("HouseArea", "Pit");
        default: return QCoreApplication::translate("HouseArea", "Flat floor");
    }
}

QString HouseArea::defaultName(int kind)
{
    switch (kind)
    {
        case Rake: return QCoreApplication::translate("HouseArea", "Raked house");
        case Pit: return QCoreApplication::translate("HouseArea", "Orchestra pit");
        default: return QCoreApplication::translate("HouseArea", "House floor");
    }
}

bool HouseArea::contains(float px, float py) const
{
    return px >= x && px <= x + width && py >= y && py <= y + depth;
}

float HouseArea::surfaceAt(float px, float py) const
{
    Q_UNUSED(px)
    if (kind != Rake || depth <= 0.0f)
        return height;
    const float f = qBound(0.0f, (py - y) / depth, 1.0f);
    return height + (backHeight - height) * f;
}

float HouseArea::topZ() const
{
    return kind == Rake ? qMax(height, backHeight) : height;
}

float HouseArea::bottomZ() const
{
    return kind == Rake ? qMin(height, backHeight) : height;
}

QVector3D HouseArea::normal() const
{
    if (kind != Rake || depth <= 0.0f)
        return QVector3D(0, 0, 1);
    const float slope = (backHeight - height) / depth;     // dz per metre downstage
    return QVector3D(0.0f, -slope, 1.0f).normalized();
}

bool HouseArea::operator==(const HouseArea &o) const
{
    return id == o.id && name == o.name && x == o.x && y == o.y && width == o.width
           && depth == o.depth && height == o.height && backHeight == o.backHeight && kind == o.kind;
}

void HouseArea::saveXML(QXmlStreamWriter *w) const
{
    w->writeStartElement(QStringLiteral("HouseArea"));
    w->writeAttribute(QStringLiteral("ID"), QString::number(id));
    w->writeAttribute(QStringLiteral("Name"), name);
    w->writeAttribute(QStringLiteral("Kind"), kindToString(kind));
    w->writeAttribute(QStringLiteral("X"), QString::number(double(x), 'f', 3));
    w->writeAttribute(QStringLiteral("Y"), QString::number(double(y), 'f', 3));
    w->writeAttribute(QStringLiteral("W"), QString::number(double(width), 'f', 3));
    w->writeAttribute(QStringLiteral("D"), QString::number(double(depth), 'f', 3));
    w->writeAttribute(QStringLiteral("Z"), QString::number(double(height), 'f', 3));
    if (kind == Rake)
        w->writeAttribute(QStringLiteral("BackZ"), QString::number(double(backHeight), 'f', 3));
    w->writeEndElement();
}

bool HouseArea::loadXML(QXmlStreamReader &r, HouseArea &a)
{
    if (r.name() != QLatin1String("HouseArea"))
        return false;
    const QXmlStreamAttributes at = r.attributes();
    a.id = at.value(QStringLiteral("ID")).toUInt();
    a.name = at.value(QStringLiteral("Name")).toString();
    a.kind = stringToKind(at.value(QStringLiteral("Kind")).toString());
    a.x = float(QLCFile::number(at.value(QStringLiteral("X"))));
    a.y = float(QLCFile::number(at.value(QStringLiteral("Y"))));
    a.width = qMax(0.1f, float(QLCFile::number(at.value(QStringLiteral("W")))));
    a.depth = qMax(0.1f, float(QLCFile::number(at.value(QStringLiteral("D")))));
    a.height = float(QLCFile::number(at.value(QStringLiteral("Z"))));
    a.backHeight = at.hasAttribute(QStringLiteral("BackZ")) ? float(QLCFile::number(at.value(QStringLiteral("BackZ"))))
                                                            : a.height;
    if (a.name.isEmpty())
        a.name = defaultName(a.kind);
    r.skipCurrentElement();
    return true;
}

/****************************************************************************
 * The ground
 ****************************************************************************/

namespace HouseGround
{

const HouseArea *areaAt(const QList<HouseArea> &areas, float x, float y)
{
    for (int i = areas.size() - 1; i >= 0; --i)       // later on top
        if (areas.at(i).contains(x, y))
            return &areas.at(i);
    return nullptr;
}

float heightAt(const QList<HouseArea> &areas, float x, float y)
{
    const HouseArea *a = areaAt(areas, x, y);
    return a != nullptr ? a->surfaceAt(x, y) : 0.0f;
}

float lowest(const QList<HouseArea> &areas)
{
    float low = 0.0f;
    for (const HouseArea &a : areas)
        low = qMin(low, a.bottomZ());
    return low;
}

bool rayHit(const QList<HouseArea> &areas, const QVector3D &p, const QVector3D &d,
            double minT, double maxT, double &t, QVector3D *normal)
{
    double best = -1.0;
    QVector3D bestN(0, 0, 1);
    auto offer = [&](double c, const QVector3D &n) {
        if (c > minT && c <= maxT && (best < 0.0 || c < best))
        {
            best = c;
            bestN = n;
        }
    };
    auto at = [&](double c) { return p + d * float(c); };

    // The stage deck, z = 0, where no area replaces it.
    if (d.z() < 0.0f)
    {
        const double c = -double(p.z()) / double(d.z());
        const QVector3D q = at(c);
        if (areaAt(areas, q.x(), q.y()) == nullptr)
            offer(c, QVector3D(0, 0, 1));
    }

    for (int i = 0; i < areas.size(); ++i)
    {
        const HouseArea &a = areas.at(i);
        // Its floor: z = h0 + s * (y - a.y), met from above.
        const double s = (a.kind == HouseArea::Rake && a.depth > 0.0f)
                             ? double(a.backHeight - a.height) / double(a.depth) : 0.0;
        const double den = double(d.z()) - s * double(d.y());
        if (den < -1e-9)
        {
            const double c = (double(a.height) + s * (double(p.y()) - double(a.y)) - double(p.z())) / den;
            const QVector3D q = at(c);
            if (a.contains(q.x(), q.y()) && areaAt(areas, q.x(), q.y()) == &a)
                offer(c, a.normal());
        }

        /* Its four sides: a wall wherever its floor and the ground beside it
           differ -- the front of the stage seen from a lower house, a pit's
           sides. Asked just inside and just outside the edge. */
        static const float eps = 1e-3f;
        struct Side { int axis; float at; float out; };
        const Side sides[4] = { { 0, a.x, -1.0f }, { 0, a.x + a.width, 1.0f },
                                { 1, a.y, -1.0f }, { 1, a.y + a.depth, 1.0f } };
        for (const Side &sd : sides)
        {
            const float dv = sd.axis == 0 ? d.x() : d.y();
            if (qAbs(dv) < 1e-9f)
                continue;
            const float pv = sd.axis == 0 ? p.x() : p.y();
            const double c = (double(sd.at) - double(pv)) / double(dv);
            if (c <= minT || c > maxT || (best >= 0.0 && c >= best))
                continue;
            const QVector3D q = at(c);
            // Within the edge's length.
            const float along = sd.axis == 0 ? q.y() : q.x();
            const float lo = sd.axis == 0 ? a.y : a.x;
            const float hi = sd.axis == 0 ? a.y + a.depth : a.x + a.width;
            if (along < lo || along > hi)
                continue;
            QVector3D in = q, out = q;
            if (sd.axis == 0)
            {
                in.setX(q.x() - sd.out * eps);
                out.setX(q.x() + sd.out * eps);
            }
            else
            {
                in.setY(q.y() - sd.out * eps);
                out.setY(q.y() + sd.out * eps);
            }
            if (areaAt(areas, in.x(), in.y()) != &a)
                continue;                       // another area covers this edge
            const float zIn = a.surfaceAt(in.x(), in.y());
            const float zOut = heightAt(areas, out.x(), out.y());
            if (q.z() < qMin(zIn, zOut) || q.z() > qMax(zIn, zOut))
                continue;
            // Facing the ray.
            QVector3D n = sd.axis == 0 ? QVector3D(1, 0, 0) : QVector3D(0, 1, 0);
            if (QVector3D::dotProduct(n, d) > 0.0f)
                n = -n;
            offer(c, n);
        }
    }
    if (best < 0.0)
        return false;
    t = best;
    if (normal != nullptr)
        *normal = bestN;
    return true;
}

} // namespace HouseGround
