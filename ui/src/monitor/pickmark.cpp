/*
  Q Light Controller Plus
  pickmark.cpp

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

#include <QPainterPathStroker>
#include <QPainterPath>
#include <QPainter>
#include <QLineF>
#include <QPen>

#include <algorithm>

#include "selectionshape.h"
#include "fixturegroup.h"
#include "pickmark.h"
#include "fixture.h"
#include "doc.h"

/* Lights of one group this far from each other on the picture (pixels) are
   apart: each part gets the group's name. */
static const qreal kApart = 230.0;
/* This many loose lights are named one by one. */
static const int kNamedAlone = 8;

QColor PickMark::line()      { return QColor(246, 247, 250); }
QColor PickMark::underLine() { return QColor(8, 10, 14, 210); }
qreal PickMark::ringReach()  { return 5.5; }

/* The convex hull of @p points (Andrew's monotone chain). */
static QPolygonF hullOf(const QPolygonF &points)
{
    if (points.size() < 4)
        return points;
    QVector<QPointF> v(points.begin(), points.end());
    std::sort(v.begin(), v.end(), [](const QPointF &a, const QPointF &b) {
        return a.x() < b.x() || (!(b.x() < a.x()) && a.y() < b.y());
    });
    auto turn = [](const QPointF &o, const QPointF &a, const QPointF &b) {
        return (a.x() - o.x()) * (b.y() - o.y()) - (a.y() - o.y()) * (b.x() - o.x());
    };
    QVector<QPointF> h(2 * v.size());
    int k = 0;
    for (int i = 0; i < v.size(); ++i)
    {
        while (k >= 2 && turn(h.at(k - 2), h.at(k - 1), v.at(i)) <= 0.0)
            --k;
        h[k++] = v.at(i);
    }
    for (int i = int(v.size()) - 2, lower = k + 1; i >= 0; --i)
    {
        while (k >= lower && turn(h.at(k - 2), h.at(k - 1), v.at(i)) <= 0.0)
            --k;
        h[k++] = v.at(i);
    }
    h.resize(qMax(0, k - 1));
    return QPolygonF(h);
}

void PickMark::drawOutline(QPainter &p, const QPolygonF &points)
{
    if (points.isEmpty())
        return;
    const qreal least = 12.0;           // a light far off is a few pixels
    QPolygonF hull = hullOf(points);
    const QRectF box = hull.boundingRect();
    if (hull.size() < 3 || (box.width() < least && box.height() < least))
    {
        const QSizeF size(qMax(least, box.width()), qMax(least, box.height()));
        hull = QPolygonF(QRectF(box.center() - QPointF(size.width() / 2, size.height() / 2), size));
    }
    QPainterPath body;
    body.addPolygon(hull);
    body.closeSubpath();
    const QPainterPathStroker grow(QPen(Qt::black, 5.0, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
    const QPainterPath outside = (body | grow.createStroke(body)).simplified();
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(underLine(), 4.4, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
    p.drawPath(outside);
    p.setPen(QPen(line(), 1.8, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
    p.drawPath(outside);
    p.restore();
}

void PickMark::drawRing(QPainter &p, const QPointF &centre, qreal r)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(underLine(), 5.0));
    p.drawEllipse(centre, r + 4.0, r + 4.0);
    p.setPen(QPen(line(), 2.4));
    p.drawEllipse(centre, r + 4.0, r + 4.0);
    p.restore();
}

void PickNames::set(const Doc *doc, const QList<quint32> &fixtureIds)
{
    *this = PickNames();
    if (doc == nullptr || fixtureIds.isEmpty())
        return;
    const SelectionShape shape = SelectionShape::resolve(doc, fixtureIds);
    if (shape.groups.size() == 1 && shape.fixtures.isEmpty())
    {
        const FixtureGroup *g = doc->fixtureGroup(shape.groups.first());
        if (g == nullptr)
            return;
        m_group = g->name();
        for (quint32 fid : g->fixtureList())
            if (fixtureIds.contains(fid) && !m_members.contains(fid))
                m_members << fid;
        return;
    }
    if (shape.groups.isEmpty() && shape.fixtures.size() <= kNamedAlone)
    {
        for (quint32 fid : shape.fixtures)
            if (const Fixture *fx = doc->fixture(fid))
            {
                m_loose << fid;
                m_alone.insert(fid, fx->name());
            }
        return;
    }
    m_words = shape.words(doc);
}

QList<PickNames::Plate> PickNames::plates(const QHash<quint32, QRectF> &at) const
{
    QList<Plate> out;
    if (at.isEmpty())
        return out;
    if (!m_words.isEmpty())
    {
        QRectF around;
        for (const QRectF &r : at)
            around |= r;
        out << Plate{ around, m_words };
        return out;
    }
    for (quint32 fid : m_loose)
        if (at.contains(fid))
            out << Plate{ at.value(fid), m_alone.value(fid) };
    // One group: its lights that stand together share a name.
    QList<QRectF> left;
    for (quint32 fid : m_members)
        if (at.contains(fid))
            left << at.value(fid);
    while (!left.isEmpty())
    {
        QList<QRectF> part{ left.takeFirst() };
        for (int i = 0; i < part.size(); ++i)
            for (int k = int(left.size()) - 1; k >= 0; --k)
                if (QLineF(part.at(i).center(), left.at(k).center()).length() < kApart)
                    part << left.takeAt(k);
        QRectF around;
        for (const QRectF &r : std::as_const(part))
            around |= r;
        out << Plate{ around, part.size() == m_members.size()
                                  ? tr("%1 \u00b7 %2", "a group and how many lights").arg(m_group).arg(m_members.size())
                                  : tr("%1 \u00b7 %2 of %3", "a group, how many of its lights are here, of how many")
                                        .arg(m_group).arg(part.size()).arg(m_members.size()) };
    }
    return out;
}
