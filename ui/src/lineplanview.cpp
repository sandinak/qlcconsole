/*
  Q Light Controller Plus
  lineplanview.cpp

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

#include <QContextMenuEvent>
#include <QCloseEvent>
#include <QHideEvent>
#include <QPainter>
#include <QToolButton>
#include <QVBoxLayout>
#include <QSettings>
#include <QShortcut>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QRectF>
#include <QFontMetricsF>
#include <QLineF>
#include <algorithm>
#include <QtGlobal>
#include <climits>
#include <cmath>

#include "lineplanview.h"
#include "linespreadpreview.h"
#include "monitorproperties.h"
#include "apputil.h"
#include "stagetarget.h"
#include "linecurve.h"
#include "linespread.h"
#include "aimsolver.h"
#include "qlcpalette.h"
#include "fixture.h"
#include "beamlanding.h"
#include "scene.h"
#include "doc.h"

namespace
{
// From above, as LineFormation's: x across, y up / downstage (downstage at the bottom).
QPointF plan(const QVector3D &v)
{
    return QPointF(v.x(), v.y());
}
}

LinePlanView::LinePlanView(Doc *doc, QWidget *parent)
    : QWidget(parent)
    , m_doc(doc)
{
    setObjectName(QStringLiteral("lineplanView"));
    setMinimumSize(200, 140);
    m_popOut = new QToolButton(this);
    m_popOut->setObjectName(QStringLiteral("linePlanPopOut"));
    m_popOut->setText(QStringLiteral("\u2922"));
    m_popOut->setAutoRaise(true);
    m_popOut->setCursor(Qt::ArrowCursor);
    m_popOut->setToolTip(tr("Open the strip and the plan in a window"));
    connect(m_popOut, &QToolButton::clicked, this, &LinePlanView::popOutRequested);
    setToolTip(tr("The plan, from above: the line, each light where it hangs and its beam to its point "
                  "(numbered as the strip above). Rings: where the previous cue put the same lights -- "
                  "the beams sweep from there over the cue's fade."));
}

void LinePlanView::setFormation(const Scene *scene, const QLCPalette *look,
                                const Scene *prevScene, const QLCPalette *prevLook)
{
    m_line.clear();
    m_beams.clear();
    m_form = LineFormation();
    m_cover = AreaCover::Coverage();
    m_stage = QRectF();
    m_marks.clear();
    m_otherLines.clear();
    MonitorProperties *props = m_doc != nullptr ? m_doc->monitorProperties() : nullptr;
    const StageTarget *target = (props != nullptr && look != nullptr)
            ? props->stageTarget(look->stageTargetId()) : nullptr;
    collectAreas(target);
    if (target != nullptr && scene != nullptr && AreaCover::covers(target))
    {
        setArea(scene, look, target);
        return;
    }
    if (target == nullptr || !target->isLine() || scene == nullptr)
    {
        update();
        return;
    }
    const LineCurve curve(props->targetLinePoints(target));
    for (const QVector3D &s : curve.samples())
        m_line << plan(s);

    m_form = LineFormation::build(m_doc, scene, look);

    // The previous cue's points for the same lights, when it aimed them at
    // a line too.
    QHash<quint32, QVector3D> before;
    if (prevScene != nullptr && prevLook != nullptr)
    {
        const StageTarget *pt = props->stageTarget(prevLook->stageTargetId());
        if (pt != nullptr && pt->isLine())
            before = AimSolver::linePoints(m_doc, prevLook, pt,
                                           AimSolver::aimHeads(m_doc, prevScene, prevLook->id()));
    }

    for (const LineFormation::Light &l : m_form.lights())
    {
        if (!l.placed)
            continue;
        Beam b;
        b.fixture = l.fixture;
        b.number = l.number;
        b.name = l.name;
        b.from = l.from;
        b.to = l.to;
        b.group = l.group;
        b.colour = m_form.colourFor(l);
        if (before.contains(l.fixture))
        {
            b.hasPrevious = true;
            b.previous = plan(before.value(l.fixture));
        }
        m_beams << b;
    }
    update();
}

void LinePlanView::setArea(const Scene *scene, const QLCPalette *look, const StageTarget *target)
{
    const QList<GroupHead> members = AimSolver::aimMembers(m_doc, scene, look->id());
    m_cover = AreaCover::coverage(m_doc, target, members, scene, AreaCover::pointsAtCentre(look));
    // Each light from where it hangs to its zone, numbered in the members' order.
    int number = 0;
    for (const AreaCover::Beam &ab : m_cover.beams)
    {
        const Fixture *fx = m_doc->fixture(ab.member.fxi);
        Beam b;
        b.fixture = ab.member.fxi;
        b.number = ++number;
        b.name = fx == nullptr ? QString()
               : ab.member.head < 0 ? fx->name()
                                    : tr("%1 arm %2").arg(fx->name()).arg(ab.member.head + 1);
        b.from = plan(ab.origin);
        b.to = plan(ab.aim);
        b.colour = LineFormation::pointColour();
        m_beams << b;
    }
    update();
}

void LinePlanView::setAreaPlan(bool on)
{
    if (m_areaPlan == on)
        return;
    m_areaPlan = on;
    if (!on)
        m_areas.clear();
    update();
}

void LinePlanView::collectAreas(const StageTarget *except)
{
    m_areas.clear();
    const MonitorProperties *props = m_doc != nullptr ? m_doc->monitorProperties() : nullptr;
    if (!m_areaPlan || props == nullptr)
        return;
    for (const StageTarget *t : props->stageTargets())
        if (t != nullptr && t != except && AreaCover::covers(t) && props->targetOnStage(t))
            m_areas << qMakePair(AreaCover::areaRect(props, t), t->name());
}

void LinePlanView::setPositions(const QList<QList<quint32>> &groups,
                                const QList<const QLCPalette *> &palettes)
{
    m_cover = AreaCover::Coverage();
    m_line.clear();
    m_beams.clear();
    m_marks.clear();
    m_otherLines.clear();
    m_stage = QRectF();
    collectAreas(nullptr);
    m_form = LineFormation::positions(m_doc, groups, palettes);
    MonitorProperties *props = m_doc != nullptr ? m_doc->monitorProperties() : nullptr;
    if (props != nullptr)
    {
        const double width = double(props->gridSize().x() * props->gridUnitMetres());
        const double front = double(props->downstageEdgeY());
        if (width > 0.0 && front > 0.0)
            m_stage = QRectF(0.0, 0.0, width, front);
        for (const StageTarget *t : props->stageTargets())
        {
            if (t == nullptr || !props->targetOnStage(t))
                continue;
            if (t->isLine())
            {
                QList<QPointF> pts;
                const LineCurve curve(props->targetLinePoints(t));
                for (const QVector3D &v : curve.samples())
                    pts << plan(v);
                m_otherLines << pts;
            }
            else if (m_areaPlan && AreaCover::covers(t))
                continue;                       // drawn as itself (m_areas), not a cross
            else
                m_marks << qMakePair(plan(props->targetAimPoint(t)), t->name());
        }
    }
    for (const LineFormation::Light &l : m_form.lights())
    {
        Beam b;
        b.fixture = l.fixture;
        b.number = l.number;
        b.name = l.name;
        b.from = l.from;
        b.to = l.to;
        b.group = l.group;
        b.colour = m_form.colourFor(l);
        b.lands = l.landing == BeamLanding::OnStage;
        b.hits = l.hits;
        m_beams << b;
    }
    update();
}

void LinePlanView::setDimmed(bool dimmed)
{
    if (m_dimmed == dimmed)
        return;
    m_dimmed = dimmed;
    update();
}

void LinePlanView::setPoppable(bool poppable)
{
    m_poppable = poppable;
    m_popOut->setVisible(poppable);
}

double LinePlanView::drawScale() const
{
    return qBound(1.0, qMin(width() / 260.0, height() / 170.0), 3.5);
}

void LinePlanView::resizeEvent(QResizeEvent *)
{
    m_popOut->move(width() - m_popOut->width() - 2, 2);
}

void LinePlanView::contextMenuEvent(QContextMenuEvent *event)
{
    if (!m_poppable)
        return;
    QMenu menu;     // no parent: a GO on a board draws the cue's rows again while it is open
    QAction *open = menu.addAction(tr("Open in a Window"));
    if (AppUtil::execMenuFor(&menu, this, event->globalPos()) == open)
        emit popOutRequested();
}

void LinePlanView::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), QColor(30, 32, 38));
    const double s = drawScale();
    QFont f = p.font();
    f.setPointSizeF(8.0 * s);
    p.setFont(f);
    p.setPen(QColor(120, 120, 130));
    p.drawText(rect().adjusted(6, 4, -6, -4), Qt::AlignTop | Qt::AlignLeft, tr("Plan (top)"));
    const bool raw = m_form.isRawPosition();
    const bool areaAim = isArea();
    m_gapsDrawn = 0;
    m_areasDrawn = 0;
    if (m_line.isEmpty() && !raw && !areaAim)
    {
        p.drawText(rect(), Qt::AlignCenter, tr("Not aimed at a line"));
        return;
    }
    if (raw && m_beams.isEmpty())
    {
        p.drawText(rect(), Qt::AlignCenter, tr("No light here has a stored pan or tilt to show"));
        return;
    }

    // Fit everything, the same scale both ways, at least 2 m each way.
    // A stored position is fitted to its lights and where they land, not
    // to the whole stage: the stage is drawn for reference, clipped.
    QRectF box(!m_line.isEmpty() ? m_line.first()
               : areaAim ? m_cover.area.topLeft() : m_beams.first().from, QSizeF(0, 0));
    if (areaAim)
        box = box.united(m_cover.area);
    auto grow = [&box](const QPointF &pt) {
        box = box.united(QRectF(pt, QSizeF(0.0001, 0.0001)));
    };
    for (const QPointF &pt : m_line)
        grow(pt);
    /* A stored position can land far out in the house: drawn to scale, the
       stage would shrink to a dot. Beams are drawn to where they leave a
       frame of the stage and 4 m round it (ending in the hollow ring that
       says they miss the stage). */
    QRectF frame;
    if (raw)
    {
        QRectF hung(m_beams.first().from, QSizeF(0.0001, 0.0001));
        for (const Beam &b : m_beams)
            hung = hung.united(QRectF(b.from, QSizeF(0.0001, 0.0001)));
        frame = m_stage.isValid() ? m_stage.adjusted(-4.0, -4.0, 4.0, 4.0).united(hung)
                                  : hung.adjusted(-10.0, -10.0, 10.0, 10.0);
    }
    auto shown = [&frame](const Beam &b) {
        if (!frame.isValid() || frame.contains(b.to))
            return b.to;
        // Where the segment from -> to leaves the frame.
        const QPointF d = b.to - b.from;
        double t = 1.0;
        if (d.x() > 0) t = qMin(t, (frame.right() - b.from.x()) / d.x());
        if (d.x() < 0) t = qMin(t, (frame.left() - b.from.x()) / d.x());
        if (d.y() > 0) t = qMin(t, (frame.bottom() - b.from.y()) / d.y());
        if (d.y() < 0) t = qMin(t, (frame.top() - b.from.y()) / d.y());
        return b.from + d * qMax(0.0, t);
    };
    for (const Beam &b : m_beams)
    {
        grow(b.from);
        grow(shown(b));
        if (b.hasPrevious)
            grow(b.previous);
    }
    const QPointF c = box.center();
    const double w = qMax(2.0, box.width()) * 1.15, h = qMax(2.0, box.height()) * 1.15;
    // Room at the foot for the caption, and for names when they show.
    const double foot = (s >= 1.6 ? 44.0 : 20.0) * s;
    const double head = (s >= 1.6 ? 40.0 : 16.0) * s;
    const QRectF area = QRectF(rect()).adjusted(12 * s, head, -12 * s, -foot);
    const double scale = qMin(area.width() / w, area.height() / h);
    auto toScreen = [&](const QPointF &pt) {
        return QPointF(area.center().x() + (pt.x() - c.x()) * scale,
                       area.center().y() + (pt.y() - c.y()) * scale);
    };

    // A stored position: the stage, its targets and lines, for reference.
    if (raw)
    {
        if (m_stage.isValid())
        {
            p.setPen(QPen(QColor(90, 92, 100), 1.0 * s, Qt::DashLine));
            p.setBrush(QColor(40, 42, 50));
            p.drawRect(QRectF(toScreen(m_stage.topLeft()), toScreen(m_stage.bottomRight()))
                       .intersected(QRectF(rect()).adjusted(-2, -2, 2, 2)));
        }
        p.setBrush(Qt::NoBrush);
        for (const QList<QPointF> &l : m_otherLines)
        {
            QPolygonF poly;
            for (const QPointF &pt : l)
                poly << toScreen(pt);
            p.setPen(QPen(QColor(255, 180, 0, 120), 1.5 * s));
            p.drawPolyline(poly);
        }
    }

    /* The area plan: the show's areas, for reference, as the stage is --
       each outlined and named, under everything else, clipped to the view. */
    if (m_areaPlan && !m_areas.isEmpty())
    {
        QFont af = p.font();
        af.setPointSizeF(7.0 * s);
        p.setFont(af);
        const QFontMetricsF afm(af);
        for (const QPair<QRectF, QString> &a : m_areas)
        {
            const QRectF r = QRectF(toScreen(a.first.topLeft()), toScreen(a.first.bottomRight())).normalized();
            if (!r.intersects(QRectF(rect())))
                continue;
            p.setPen(QPen(QColor(255, 180, 0, 110), 1.0 * s, Qt::DashLine));
            p.setBrush(QColor(255, 180, 0, 14));
            p.drawRect(r);
            // Its name inside its top-left corner, when it fits there.
            const QRectF inside = r.adjusted(3.0 * s, 2.0 * s, -3.0 * s, -2.0 * s);
            if (inside.width() >= afm.horizontalAdvance(a.second) && inside.height() >= afm.height())
            {
                p.setPen(QColor(200, 160, 90));
                p.drawText(inside, Qt::AlignTop | Qt::AlignLeft, a.second);
            }
            ++m_areasDrawn;
        }
        p.setBrush(Qt::NoBrush);
        p.setFont(f);
    }

    /* An area it covers: the area, each beam's footprint at subject
       height, the gaps hatched, then each light's zone, outlined. */
    if (areaAim)
    {
        const QRectF a(toScreen(m_cover.area.topLeft()), toScreen(m_cover.area.bottomRight()));
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 180, 0, 22));
        p.drawRect(a);
        /* Each beam's footprint inside the area: what it lights there. A
           low beam's cut through subject height runs far past the area,
           and drawn whole the fans hid everything. */
        p.save();
        p.setClipRect(a.adjusted(-1, -1, 1, 1));
        for (const AreaCover::Beam &b : m_cover.beams)
        {
            QPolygonF poly;
            for (const QPointF &pt : b.patch)
                poly << toScreen(pt);
            p.setPen(QPen(QColor(255, 230, 160, 120), 1.0 * s));
            p.setBrush(QColor(255, 230, 160, 40));
            p.drawPolygon(poly);
        }
        p.restore();
        /* The gaps, hatched two ways (Q213): the deck dark (what no beam
           reaches on the deck, riser or step) slants one way in red; head
           height dark slants the other in violet. Dark at both is crossed. */
        const QColor deckCol(255, 90, 80), headCol(190, 120, 255);
        QBrush deckHatch(QColor(deckCol.red(), deckCol.green(), deckCol.blue(), 210), Qt::BDiagPattern);
        QBrush headHatch(QColor(headCol.red(), headCol.green(), headCol.blue(), 210), Qt::FDiagPattern);
        deckHatch.setTransform(QTransform::fromScale(s, s));
        headHatch.setTransform(QTransform::fromScale(s, s));
        p.setPen(Qt::NoPen);
        const QList<QRectF> deckGaps = m_cover.deckGapRects(), headGaps = m_cover.headGapRects();
        for (const QRectF &g : deckGaps)
        {
            const QRectF r(toScreen(g.topLeft()), toScreen(g.bottomRight()));
            p.fillRect(r, QColor(deckCol.red(), deckCol.green(), deckCol.blue(), 40));
            p.fillRect(r, deckHatch);
            ++m_gapsDrawn;
        }
        for (const QRectF &g : headGaps)
        {
            const QRectF r(toScreen(g.topLeft()), toScreen(g.bottomRight()));
            p.fillRect(r, QColor(headCol.red(), headCol.green(), headCol.blue(), 40));
            p.fillRect(r, headHatch);
            ++m_gapsDrawn;
        }
        m_legendDeck = !deckGaps.isEmpty();
        m_legendHead = !headGaps.isEmpty();
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(255, 180, 0, 90), 0.8 * s, Qt::DotLine));
        // Pointed at the centre, every zone is the whole area: none to draw.
        if (!m_cover.centre)
            for (const AreaCover::Zone &z : m_cover.zones)
                p.drawRect(QRectF(toScreen(z.cell.topLeft()), toScreen(z.cell.bottomRight())));
        p.setPen(QPen(QColor(255, 180, 0), 1.5 * s, Qt::DashLine));
        p.drawRect(a);

        // Legend: only the hatches that are on the plan, on the title's row.
        if (m_legendDeck || m_legendHead)
        {
            const QFontMetricsF fm(p.font());
            const double sw = 14.0 * s, sh = sw * 0.6, gap = 5.0 * s, rowH = fm.height();
            double x = 6.0 + fm.horizontalAdvance(tr("Plan (top)")) + 16.0 * s;
            double y = 4.0;
            auto entry = [&](Qt::BrushStyle style, const QColor &col, const QString &text) {
                // Too narrow for another entry on the title's row: the next row.
                if (x + sw + gap + fm.horizontalAdvance(text) > double(width()) - 6.0)
                {
                    x = 6.0;
                    y += rowH + 2.0 * s;
                }
                const QRectF sq(x, y + (rowH - sh) / 2.0, sw, sh);
                QBrush b(QColor(col.red(), col.green(), col.blue(), 230), style);
                b.setTransform(QTransform::fromScale(s, s));
                p.fillRect(sq, QColor(col.red(), col.green(), col.blue(), 40));
                p.fillRect(sq, b);
                p.setBrush(Qt::NoBrush);
                p.setPen(QPen(col, 0.8 * s));
                p.drawRect(sq);
                p.setPen(QColor(150, 150, 160));
                p.drawText(QPointF(sq.right() + gap, y + fm.ascent()), text);
                x = sq.right() + gap + fm.horizontalAdvance(text) + 14.0 * s;
            };
            if (m_legendDeck)
                entry(Qt::BDiagPattern, deckCol, tr("deck dark"));
            if (m_legendHead)
                entry(Qt::FDiagPattern, headCol, tr("heads dark"));
        }
    }

    // The line, its ends A and B as the strip names them.
    if (!m_line.isEmpty())
    {
        QPolygonF poly;
        for (const QPointF &pt : m_line)
            poly << toScreen(pt);
        p.setPen(QPen(QColor(255, 180, 0), 2.0 * s));
        p.setBrush(Qt::NoBrush);
        p.drawPolyline(poly);
        p.setPen(QColor(150, 150, 160));
        p.drawText(QRectF(poly.first() - QPointF(14 * s, 14 * s), QSizeF(12 * s, 12 * s)), Qt::AlignCenter, QStringLiteral("A"));
        p.drawText(QRectF(poly.last() + QPointF(2 * s, -14 * s), QSizeF(12 * s, 12 * s)), Qt::AlignCenter, QStringLiteral("B"));
    }

    const double r = 6.0 * s;
    // The previous cue's points: rings, and the way each beam sweeps.
    for (const Beam &b : m_beams)
    {
        if (!b.hasPrevious)
            continue;
        const QPointF was = toScreen(b.previous), is = toScreen(b.to);
        p.setPen(QPen(QColor(140, 170, 255, 170), s, Qt::DashLine));
        if (QLineF(was, is).length() > 1.0)
        {
            const double sz = 4.5 * s;
            const QPointF tip = QLineF(was, is).length() > r + sz ? is - (is - was) / QLineF(was, is).length() * r : is;
            const QPolygonF head = LineFormation::arrowhead(was, tip, sz);
            p.drawLine(was, head.isEmpty() ? tip : LineFormation::arrowBase(was, tip, sz));
            if (!head.isEmpty())
            {
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(140, 170, 255, 200));
                p.drawPolygon(head);
                p.setBrush(Qt::NoBrush);
            }
        }
        p.setPen(QPen(QColor(140, 170, 255), 1.5 * s));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(was, r + 2, r + 2);
    }
    /* Their points. Points that land on top of each other are drawn once,
       a little bigger, "x N" -- numbers piled on one spot can't be read. */
    QList<QList<int>> clusters;
    QList<QPointF> clusterAt;
    for (int i = 0; i < m_beams.count(); ++i)
    {
        const QPointF at = toScreen(shown(m_beams.at(i)));
        int found = -1;
        for (int k = 0; k < clusters.count() && found < 0; ++k)
            if (QLineF(clusterAt.at(k), at).length() < 1.6 * r)
                found = k;
        if (found < 0)
        {
            clusters << QList<int>({ i });
            clusterAt << at;
        }
        else
            clusters[found] << i;
    }
    // Beams first, so every square and point sits on top of them: each from
    // where the light hangs to its point, in its group's colour -- lights
    // that swap or flip are seen crossing. Each ends in an arrowhead at its
    // point's edge (the ring, for a beam that leaves the stage), so which end
    // is the light and which the landing is never in doubt.
    const bool grouped = m_form.grouped();
    m_arrows.clear();
    for (int i = 0; i < m_beams.count(); ++i)
    {
        const Beam &b = m_beams.at(i);
        QColor c = grouped ? b.colour : QColor(255, 230, 160);
        c.setAlpha(grouped ? 200 : 110);
        const double width = (grouped ? 1.6 : 1.0) * s;
        p.setPen(QPen(c, width, b.lands ? Qt::SolidLine : Qt::DashLine));
        const QPointF tail = toScreen(b.from), centre = toScreen(shown(b));
        int k = 0;
        while (k < clusters.count() && !clusters.at(k).contains(i))
            ++k;
        const double dot = k < clusters.count() && clusters.at(k).count() > 1 ? r * 1.35 : r;
        const QLineF whole(tail, centre);
        const QPointF tip = whole.length() > dot ? centre - (centre - tail) / whole.length() * dot : centre;
        const double size = qMax(5.0 * s, 4.0 * width);
        const QPolygonF head = LineFormation::arrowhead(tail, tip, size);
        p.drawLine(tail, head.isEmpty() ? tip : LineFormation::arrowBase(tail, tip, size));
        if (!head.isEmpty())
        {
            c.setAlpha(grouped ? 220 : 170);
            p.setPen(Qt::NoPen);
            p.setBrush(c);
            p.drawPolygon(head);
            p.setBrush(Qt::NoBrush);
            m_arrows << head;
        }
    }
    // The lights where they hang.
    QList<QRectF> lightRects;
    for (const Beam &b : m_beams)
    {
        const QPointF from = toScreen(b.from);
        p.setPen(QPen(QColor(20, 20, 24), s));
        p.setBrush(grouped ? b.colour : QColor(170, 170, 180));
        const QRectF sq(from - QPointF(3 * s, 3 * s), QSizeF(6 * s, 6 * s));
        p.drawRect(sq);
        lightRects << sq.adjusted(-2 * s, -2 * s, 2 * s, 2 * s);
    }
    m_pointMarks.clear();
    for (int k = 0; k < clusters.count(); ++k)
    {
        const QList<int> &members = clusters.at(k);
        const Beam &b = m_beams.at(members.first());
        bool sameColour = true;
        for (int i : members)
            if (m_beams.at(i).colour != b.colour)
                sameColour = false;
        const QColor fill = sameColour && b.colour.isValid() ? b.colour : QColor(150, 150, 160);
        const double rr = members.count() > 1 ? r * 1.35 : r;
        const QPointF to = members.count() > 1 ? clusterAt.at(k) : toScreen(shown(b));
        // Off the stage or up in the air: a hollow ring where the beam goes.
        if (!b.lands)
        {
            p.setPen(QPen(fill, 1.5 * s));
            p.setBrush(QColor(30, 32, 38));
        }
        else
        {
            p.setPen(QPen(QColor(20, 20, 24), s));
            p.setBrush(fill);
        }
        p.drawEllipse(to, rr, rr);
        if (!b.lands)
            p.setPen(QColor(220, 220, 230));
        else
            p.setPen(grouped || !sameColour ? LineFormation::groupInk() : LineFormation::pointInk());
        const QString text = members.count() > 1 ? QStringLiteral("\u00d7%1").arg(members.count())
                                                 : QString::number(b.number);
        p.drawText(QRectF(to.x() - rr, to.y() - rr, 2 * rr, 2 * rr), Qt::AlignCenter, text);
        m_pointMarks << members.count();
        lightRects << QRectF(to.x() - rr, to.y() - rr, 2 * rr, 2 * rr);
    }

    // A stored position's targets, for reference: a cross, and its name
    // only where it is clear of every light and point.
    if (raw)
    {
        QFont mf = p.font();
        mf.setPointSizeF(7.0 * s);
        p.setFont(mf);
        const QFontMetricsF mfm(mf);
        for (const auto &m : m_marks)
        {
            const QPointF at = toScreen(m.first);
            if (!rect().contains(at.toPoint()))
                continue;
            p.setPen(QPen(QColor(255, 180, 0, 160), 1.2 * s));
            p.drawLine(at - QPointF(4 * s, 0), at + QPointF(4 * s, 0));
            p.drawLine(at - QPointF(0, 4 * s), at + QPointF(0, 4 * s));
            const double tw = mfm.horizontalAdvance(m.second) + 2.0, th = mfm.height();
            const QList<QRectF> tries { QRectF(at.x() + 5 * s, at.y() - th - 2 * s, tw, th),
                                        QRectF(at.x() - 5 * s - tw, at.y() - th - 2 * s, tw, th),
                                        QRectF(at.x() + 5 * s, at.y() + 2 * s, tw, th),
                                        QRectF(at.x() - 5 * s - tw, at.y() + 2 * s, tw, th) };
            for (const QRectF &t : tries)
            {
                bool clear = QRectF(rect()).contains(t);
                for (const QRectF &o : lightRects)
                    if (o.intersects(t))
                        clear = false;
                if (!clear)
                    continue;
                p.setPen(QColor(150, 150, 160));
                p.drawText(t, Qt::AlignLeft | Qt::AlignVCenter, m.second);
                lightRects << t;
                break;
            }
        }
        p.setFont(f);
    }

    // Big enough to read: each light's name where it hangs, laid out so no
    // two overlap -- a name that would sit on another drops a row, with a
    // leader to its light; one with no room is left out (the tooltip has it).
    m_labelRects.clear();
    if (s >= 1.6)
    {
        const QFontMetricsF fm(p.font());
        const double rowH = fm.height() + 1.0 * s;
        const double maxW = 110.0 * s;
        QList<int> order;
        for (int i = 0; i < m_beams.count(); ++i)
            if (!m_beams.at(i).name.isEmpty())
                order << i;
        std::sort(order.begin(), order.end(), [this](int a, int b) {
            return m_beams.at(a).from.x() < m_beams.at(b).from.x();
        });
        const QRectF room = QRectF(rect()).adjusted(2, 2, -2, -2);
        QList<QLineF> leaders;
        QStringList texts;
        // The title is taken.
        // The title, the lights, their points and the targets' names are taken.
        QList<QRectF> taken = lightRects;
        taken << QRectF(0, 0, 90.0 * s, 16.0 * s);
        for (int i : order)
        {
            const Beam &b = m_beams.at(i);
            const QPointF from = toScreen(b.from);
            const QString text = fm.elidedText(b.name, Qt::ElideMiddle, maxW);
            const double w = fm.horizontalAdvance(text) + 2.0 * s;
            // On the side away from its beam, so the name never sits on it.
            const bool up = toScreen(shown(b)).y() > from.y();
            for (int row = 0; row < 4; ++row)
            {
                QRectF box(from.x() - w / 2, up ? from.y() - 6.0 * s - (row + 1) * rowH
                                                : from.y() + 6.0 * s + row * rowH, w, rowH);
                if (box.left() < room.left())
                    box.moveLeft(room.left());
                if (box.right() > room.right())
                    box.moveRight(room.right());
                if (!room.contains(box))
                    break;
                bool clear = true;
                for (const QRectF &o : taken)
                    if (o.intersects(box))
                        clear = false;
                for (const QRectF &o : m_labelRects)
                    if (o.intersects(box))
                    {
                        clear = false;
                        break;
                    }
                if (!clear)
                    continue;
                if (row > 0)
                    leaders << (up ? QLineF(from - QPointF(0, 3.0 * s), QPointF(from.x(), box.bottom()))
                                   : QLineF(from + QPointF(0, 3.0 * s), QPointF(from.x(), box.top())));
                m_labelRects << box;
                texts << text;
                break;
            }
        }
        // Leaders first, then each name on its own patch of background, so
        // a leader passing a name on the row above never runs through it.
        p.setPen(QPen(QColor(110, 110, 120), 0.8 * s));
        for (const QLineF &l : leaders)
            p.drawLine(l);
        for (int i = 0; i < m_labelRects.count(); ++i)
        {
            p.fillRect(m_labelRects.at(i), QColor(30, 32, 38));
            p.setPen(QColor(190, 190, 200));
            p.drawText(m_labelRects.at(i), Qt::AlignCenter, texts.at(i));
        }
    }

    // What the colours and lines show (an area: how much of it is lit).
    const QString cap = caption();
    if (!cap.isEmpty())
    {
        QFont cf = p.font();
        cf.setPointSizeF(7.0 * s);
        p.setFont(cf);
        p.setPen(QColor(150, 150, 160));
        p.drawText(rect().adjusted(6, 4, -6, -3), Qt::AlignBottom | Qt::AlignLeft | Qt::TextWordWrap, cap);
    }
    if (m_dimmed)
        p.fillRect(rect(), QColor(30, 32, 38, 150));
}

// ---------------------------------------------------------------------------

QString LinePlanWindow::geometryKey()
{
    return QStringLiteral("showtree/linePlanWindow/geometry");
}

LinePlanWindow::LinePlanWindow(Doc *doc, QWidget *parent)
    : QWidget(parent, Qt::Window)
{
    setObjectName(QStringLiteral("linePlanWindow"));
    setWindowTitle(tr("Line aim: order and plan"));
    setAttribute(Qt::WA_DeleteOnClose);
    QVBoxLayout *v = new QVBoxLayout(this);
    v->setContentsMargins(8, 8, 8, 8);
    m_strip = new LineSpreadPreview(doc, this);
    m_strip->setObjectName(QStringLiteral("linePlanWindowStrip"));
    m_strip->setPoppable(false);
    m_strip->setMinimumSize(200, 56);
    m_strip->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_plan = new LinePlanView(doc, this);
    m_plan->setObjectName(QStringLiteral("linePlanWindowPlan"));
    m_plan->setPoppable(false);
    m_plan->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_note = new QLabel(this);
    m_note->setObjectName(QStringLiteral("linePlanWindowNote"));
    m_note->setWordWrap(true);
    m_note->hide();
    v->addWidget(m_note);
    v->addWidget(m_strip, 1);
    v->addWidget(m_plan, 3);

    new QShortcut(QKeySequence(Qt::Key_Escape), this, SLOT(close()));
    new QShortcut(QKeySequence::Close, this, SLOT(close()));

    resize(640, 560);
    const QByteArray geo = QSettings().value(geometryKey()).toByteArray();
    if (!geo.isEmpty())
        restoreGeometry(geo);
}

LinePlanWindow::~LinePlanWindow()
{
}

void LinePlanWindow::setFormation(const Scene *scene, const QLCPalette *look,
                                  const Scene *prevScene, const QLCPalette *prevLook)
{
    m_plan->setFormation(scene, look, prevScene, prevLook);
    // An area has no order to strip: the plan alone.
    m_strip->setLook(scene, look);
    m_strip->setVisible(!m_plan->isArea());
    m_strip->setDimmed(false);
    m_plan->setDimmed(false);
    m_note->hide();
}

void LinePlanWindow::setPositions(const QList<QList<quint32>> &groups, const QList<const QLCPalette *> &palettes)
{
    m_strip->hide();
    m_plan->setPositions(groups, palettes);
    m_plan->setDimmed(false);
    m_note->hide();
}

void LinePlanWindow::setNoAim()
{
    m_strip->setDimmed(true);
    m_plan->setDimmed(true);
    m_note->setText(tr("The selection has no line or area aim or stored position. Showing the last plan."));
    m_note->show();
}

QString LinePlanWindow::message() const
{
    return m_note->isVisible() ? m_note->text() : QString();
}

void LinePlanWindow::saveGeometryNow()
{
    QSettings().setValue(geometryKey(), saveGeometry());
}

void LinePlanWindow::hideEvent(QHideEvent *ev)
{
    saveGeometryNow();
    QWidget::hideEvent(ev);
}

void LinePlanWindow::closeEvent(QCloseEvent *ev)
{
    saveGeometryNow();
    QWidget::closeEvent(ev);
}
