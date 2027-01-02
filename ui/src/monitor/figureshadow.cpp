/*
  Q Light Controller Plus
  figureshadow.cpp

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
#include <QFontMetricsF>
#include <QPainter>
#include <QColor>
#include <algorithm>
#include <cmath>

#include "monitorproperties.h"
#include "figureshadow.h"
#include "humanfigure.h"
#include "stagepoints.h"
#include "stagetarget.h"
#include "shadowcast.h"
#include "doc.h"

namespace
{
    /** Points round a section of the body: a shadow's outline is seen large. */
    const int kRound = 10;

    double turn(const QPointF &o, const QPointF &a, const QPointF &b)
    {
        return (a.x() - o.x()) * (b.y() - o.y()) - (a.y() - o.y()) * (b.x() - o.x());
    }

    /** The convex outline of @p pts, anticlockwise. */
    QVector<QPointF> outline(QVector<QPointF> pts)
    {
        std::sort(pts.begin(), pts.end(), [](const QPointF &a, const QPointF &b) {
            return a.x() < b.x() || (a.x() == b.x() && a.y() < b.y());
        });
        QVector<QPointF> hull;
        for (int pass = 0; pass < 2; ++pass)
        {
            const int from = int(hull.size());
            for (const QPointF &q : std::as_const(pts))
            {
                while (hull.size() >= from + 2 && turn(hull.at(hull.size() - 2), hull.last(), q) <= 0.0)
                    hull.removeLast();
                hull << q;
            }
            hull.removeLast();
            std::reverse(pts.begin(), pts.end());
        }
        return hull;
    }

    /** Keep what of @p in lies on the inner side of a plane through the light
     *  with normal @p n: how lit it is goes along the cut edges, as it does
     *  across the triangle. */
    void keep(const FigureShadow::Piece &in, const QVector3D &light, const QVector3D &n, FigureShadow::Piece &out)
    {
        out.clear();
        const int count = int(in.size());
        for (int i = 0; i < count; ++i)
        {
            const FigureShadow::Corner &c = in[i], &d = in[(i + 1) % count];
            const double dc = double(QVector3D::dotProduct(c.q - light, n));
            const double dd = double(QVector3D::dotProduct(d.q - light, n));
            if (dc >= 0.0)
                out.append(c);
            if ((dc >= 0.0) != (dd >= 0.0))
            {
                const double t = dc / (dc - dd);
                out.append(FigureShadow::Corner{ c.q + (d.q - c.q) * float(t), c.a + (d.a - c.a) * t });
            }
        }
    }
}

void FigureShadow::add(const QVector3D &light, const QVector3D &dir, double half, const Body &body,
                       QVector<Part> &out)
{
    const QVector3D middle = body.foot + QVector3D(0.0f, 0.0f, 0.5f * body.tall);
    const QVector3D to = middle - light;
    const float off = to.length();
    // On top of the light, or wide of its beam.
    if (off < 0.2f || body.tall <= 0.0f)
        return;
    const QVector3D axis = to / off;
    const double away = std::acos(qBound(-1.0, double(QVector3D::dotProduct(axis, dir.normalized())), 1.0));
    if (away > half + std::atan2(0.6 * double(body.tall), double(off)))
        return;

    // What the light sees, on a sheet square to the line to them.
    QVector3D across = QVector3D::crossProduct(QVector3D(0, 0, 1), axis);
    if (across.length() < 1e-3f)
        across = QVector3D(1, 0, 0);
    across.normalize();
    const QVector3D up = QVector3D::crossProduct(axis, across);

    for (const FigureLoft &loft : humanFigureLofts())
    {
        /* A part at a time, two sections of it together: the waist and the
           ankles stay narrow. The head is one. */
        const int rings = int(loft.size()), step = rings > 7 ? rings - 1 : 2;
        for (int r = 0; r + 1 < rings; r += step)
        {
            QVector<QPointF> seen;
            float from = off;
            bool past = true;       // all of it past the light
            for (int i = r; i <= qMin(r + step, rings - 1) && past; ++i)
            {
                const FigureRing &fr = loft.at(i);
                for (int s = 0; s < kRound; ++s)
                {
                    const double a = 2.0 * M_PI * s / kRound;
                    // As the rig view stands them: the right hand by the facing.
                    const float lx = (fr.cx + fr.rx * float(std::cos(a))) * body.tall;
                    const float ly = (fr.cy + fr.ry * float(std::sin(a))) * body.tall;
                    const QVector3D q = body.foot + QVector3D(lx * body.facing.y() + ly * body.facing.x(),
                                                              -lx * body.facing.x() + ly * body.facing.y(),
                                                              fr.z * body.tall) - light;
                    const float deep = QVector3D::dotProduct(q, axis);
                    past = past && deep > 0.05f;
                    if (!past)
                        break;
                    from = qMin(from, deep);
                    seen << QPointF(double(QVector3D::dotProduct(q, across) / deep),
                                    double(QVector3D::dotProduct(q, up) / deep));
                }
            }
            const QVector<QPointF> round = past ? outline(seen) : QVector<QPointF>();
            if (round.size() < 3)
                continue;
            Part part;
            part.from = from;
            for (int i = 0; i < round.size(); ++i)
            {
                const QPointF &a = round.at(i), &b = round.at((i + 1) % round.size());
                const QVector3D ra = axis + across * float(a.x()) + up * float(a.y());
                const QVector3D rb = axis + across * float(b.x()) + up * float(b.y());
                // Anticlockwise on the sheet: the inside is to the left.
                part.sides.append(QVector3D::crossProduct(ra, rb).normalized());
            }
            out << part;
        }
    }
}

QVector<FigureShadow::Piece> FigureShadow::cut(const Corner &a, const Corner &b, const Corner &c,
                                               const QVector3D &light, const QVector<Part> &parts)
{
    QVector<Piece> pieces;
    {
        Piece whole;
        whole.append(a);
        whole.append(b);
        whole.append(c);
        pieces << whole;
    }
    const float reach = qMax((a.q - light).length(), qMax((b.q - light).length(), (c.q - light).length()));
    QVector<Piece> next;
    for (const Part &part : parts)
    {
        if (reach < part.from)
            continue;               // it lands before it gets to them
        next.clear();
        for (const Piece &piece : std::as_const(pieces))
        {
            // Most lie wide of it: all on the outer side of one of its sides.
            const bool wide = std::any_of(part.sides.cbegin(), part.sides.cend(), [&](const QVector3D &n) {
                return std::all_of(piece.cbegin(), piece.cend(), [&](const Corner &k) {
                    return QVector3D::dotProduct(k.q - light, n) <= 0.0f; });
            });
            if (wide)
            {
                next << piece;
                continue;
            }
            /* What lies past a side but inside the ones before it, side by
               side. What is left inside them all is in the shade. */
            Piece rest = piece, beyond, inner;
            for (int i = 0; i < part.sides.size() && rest.size() >= 3; ++i)
            {
                keep(rest, light, -part.sides.at(i), beyond);
                if (beyond.size() >= 3)
                    next << beyond;
                keep(rest, light, part.sides.at(i), inner);
                rest = inner;
            }
        }
        pieces.swap(next);
        if (pieces.isEmpty())
            break;
    }
    return pieces;
}

void FigureShadow::drawMarks(QPainter &p, Doc *doc, const QList<EffectInstance::Shadow> &shadows,
                             const QColor &ink, const std::function<QPointF(const QVector3D &)> &at)
{
    const MonitorProperties *mp = doc->monitorProperties();
    p.save();
    p.setBrush(Qt::NoBrush);
    const QFontMetricsF fm(p.font());
    auto label = [&](const QPointF &where, const QString &text) {
        const QRectF box(where.x() + 8.0, where.y() - fm.height() / 2.0 - 1.0,
                         fm.horizontalAdvance(text) + 8.0, fm.height() + 2.0);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 150));
        p.drawRoundedRect(box, 3.0, 3.0);
        p.setBrush(Qt::NoBrush);
        p.setPen(QColor(235, 238, 245));
        p.drawText(box, Qt::AlignCenter, text);
    };
    for (const EffectInstance::Shadow &s : shadows)
    {
        if (!s.plan.there())
            continue;
        const StageTarget *t = mp->stageTarget(s.target);
        const QString who = t == nullptr ? QString() : t->name();
        const ShadowCast::Person person = ShadowCast::personAt(mp, t);
        const QVector3D walk = person.feet - s.plan.mark;
        const bool on = t != nullptr && std::hypot(walk.x(), walk.y()) <= StagePoints::reach();
        const QVector3D mark = s.plan.mark + QVector3D(0.0f, 0.0f, 0.01f);
        const float tall = person.tall;

        // From each light, over their head there, to the top of its shadow.
        QPen line(ink, 1.2, Qt::DashLine);
        p.setPen(line);
        const QVector3D head = s.plan.mark + QVector3D(0.0f, 0.0f, tall);
        p.drawLine(at(s.plan.lights.first().from), at(head));
        p.drawLine(at(head), at(s.plan.shadow.at));

        // A cross of tape, half a pace over: what a stage manager would lay.
        const float arm = 0.2f;
        p.setPen(QPen(ink, 3.0, Qt::SolidLine, Qt::FlatCap));
        p.drawLine(at(mark + QVector3D(-arm, -arm, 0)), at(mark + QVector3D(arm, arm, 0)));
        p.drawLine(at(mark + QVector3D(-arm, arm, 0)), at(mark + QVector3D(arm, -arm, 0)));

        // How tall it is, across the top of it.
        const QPointF top = at(s.plan.shadow.at);
        p.setPen(QPen(ink, 2.0));
        p.drawLine(top - QPointF(10.0, 0.0), top + QPointF(10.0, 0.0));
        label(top + QPointF(6.0, 0.0), ShadowCast::about(s.plan.shadow.height));
        // Under it: where somebody stands is written beside their own place.
        if (!on)
            label(at(mark) + QPointF(-8.0, fm.height() + 4.0),
                  who.isEmpty() ? QCoreApplication::translate("FigureShadow", "Mark")
                                : QCoreApplication::translate("FigureShadow", "Mark for %1").arg(who));
    }
    p.restore();
}
