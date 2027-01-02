/*
  Q Light Controller Plus
  scenery.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QVarLengthArray>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QtMath>

#include "scenery.h"
#include "qlcfixturemode.h"
#include "qlcchannel.h"
#include "fixture.h"
#include "qlcfile.h"

#define KXMLSceneryID       QStringLiteral("ID")
#define KXMLSceneryName     QStringLiteral("Name")
#define KXMLSceneryKind     QStringLiteral("Kind")
#define KXMLSceneryOriginX  QStringLiteral("OriginX")
#define KXMLSceneryOriginY  QStringLiteral("OriginY")
#define KXMLSceneryWidth    QStringLiteral("Width")
#define KXMLSceneryHeight   QStringLiteral("Height")
#define KXMLSceneryBottom   QStringLiteral("Bottom")
#define KXMLSceneryRotation QStringLiteral("Rotation")
#define KXMLSceneryBow      QStringLiteral("Bow")
#define KXMLSceneryOutline  QStringLiteral("Outline")
#define KXMLSceneryDepth    QStringLiteral("Depth")
#define KXMLSceneryThickness QStringLiteral("Thickness")
#define KXMLSceneryState    QStringLiteral("State")
#define KXMLSceneryOpenWidth  QStringLiteral("OpeningWidth")
#define KXMLSceneryOpenHeight QStringLiteral("OpeningHeight")
#define KXMLSceneryDoorWidth  QStringLiteral("DoorWidth")
#define KXMLSceneryDoorHeight QStringLiteral("DoorHeight")
#define KXMLSceneryDoorAt     QStringLiteral("DoorAt")
#define KXMLSceneryColor    QStringLiteral("Color")
#define KXMLSceneryLocked   QStringLiteral("Locked")
#define KXMLSceneryOnPurpose QStringLiteral("LightOnPurpose")
#define KXMLSceneryLayerId  QStringLiteral("LayerId")
#define KXMLSceneryGroupId  QStringLiteral("GroupId")
#define KXMLSceneryFixture  QStringLiteral("Fixture")

Scenery::Scenery(quint32 id, QObject *parent)
    : QObject(parent)
    , m_id(id)
    , m_color(defaultColor(Cyclorama))
{
}

QString Scenery::kindName(int kind)
{
    switch (kind)
    {
        case BackWall:  return tr("Back Wall");
        case MainDrape: return tr("Main Drape");
        case Leg:       return tr("Leg");
        case Border:    return tr("Border");
        case Traveler:  return tr("Traveler");
        case Scrim:     return tr("Scrim");
        case Wall:      return tr("Wall");
        case Proscenium: return tr("Proscenium");
        case Cyclorama:
        default:        return tr("Cyclorama");
    }
}

QString Scenery::stateName(int state)
{
    switch (state)
    {
        case Open:  return tr("Open");
        case Flown: return tr("Flown out");
        case Closed:
        default:    return tr("Closed");
    }
}

QList<int> Scenery::kinds()
{
    return QList<int>() << Cyclorama << BackWall << Proscenium << MainDrape << Traveler
                        << Leg << Border << Scrim << Wall;
}

QColor Scenery::defaultColor(int kind)
{
    switch (kind)
    {
        case BackWall:  return QColor(70, 70, 76);      // a painted black-ish wall
        case MainDrape: return QColor(118, 22, 34);     // house red
        case Leg:
        case Border:
        case Traveler:  return QColor(28, 28, 32);      // masking black
        case Scrim:     return QColor(200, 202, 210);
        case Wall:      return QColor(150, 142, 128);   // block
        case Proscenium: return QColor(46, 44, 50);     // a dark arch
        case Cyclorama:
        default:        return QColor(226, 228, 236);   // a cyc is pale: it is there to take colour
    }
}

QPointF Scenery::along() const
{
    const double r = qDegreesToRadians(double(m_rotation));
    return QPointF(qCos(r), qSin(r));
}

QPointF Scenery::facing() const
{
    // Downstage (+Y) at rotation 0, turning with the sheet.
    const double r = qDegreesToRadians(double(m_rotation));
    return QPointF(-qSin(r), qCos(r));
}

QVector3D Scenery::pointAt(double u, double z, double offset) const
{
    u = qBound(-1.0, u, 1.0);
    const QPointF a = along(), f = facing();
    double lx, ly;      // along the sheet, toward the audience
    if (m_outline == RoundedU)
    {
        /* From the end of the stage-right side, down it, round the front
           and back up the stage-left side. The open back is the origin. */
        const double r = double(m_width) / 2.0;
        const double side = qMax(0.0, double(m_depth) - r);
        const double len = 2.0 * side + M_PI * r;
        const double t = (u + 1.0) / 2.0 * len;
        if (t <= side)
        {
            lx = -r;
            ly = t;
        }
        else if (t <= side + M_PI * r)
        {
            const double th = M_PI - (t - side) / r;
            lx = r * qCos(th);
            ly = side + r * qSin(th);
        }
        else
        {
            lx = r;
            ly = side - (t - side - M_PI * r);
        }
    }
    else
    {
        // A parabola: the full bow at the middle, none at the ends.
        lx = u * double(m_width) / 2.0;
        ly = -double(m_bow) * (1.0 - u * u);
    }
    double x = double(m_originX) + a.x() * lx + f.x() * ly;
    double y = double(m_originY) + a.y() * lx + f.y() * ly;
    if (offset != 0.0)
    {
        const QPointF n = normalAt(u);
        x += n.x() * offset;
        y += n.y() * offset;
    }
    return QVector3D(float(x), float(y), float(z));
}

QPointF Scenery::normalAt(double u) const
{
    // The line's direction there, turned a quarter toward the front.
    const double e = 1e-4;
    const double u0 = qMax(-1.0, u - e), u1 = qMin(1.0, u + e);
    const QVector3D p0 = pointAt(u0, 0.0), p1 = pointAt(u1, 0.0);
    double tx = double(p1.x() - p0.x()), ty = double(p1.y() - p0.y());
    const double len = qSqrt(tx * tx + ty * ty);
    if (len < 1e-12)
        return facing();
    tx /= len;
    ty /= len;
    return QPointF(-ty, tx);
}

Scenery::Pose Scenery::staticPose() const
{
    Pose p;
    if (m_state == Open)
        p.open = 1.0;
    else if (m_state == Flown)
        p.fly = 1.0;
    return p;
}

int Scenery::curtainChannel(const QLCFixtureMode *mode, CurtainChannel which)
{
    if (mode == nullptr)
        return -1;
    const QVector<QLCChannel *> chans = mode->channels();
    for (int i = 0; i < chans.size(); ++i)
    {
        const QLCChannel *ch = chans.at(i);
        if (ch == nullptr)
            continue;
        const QString n = ch->name().toLower();
        const bool fine = n.contains(QLatin1String("fine"));
        const bool fly = n.contains(QLatin1String("fly"));
        const bool open = !fly && (n.contains(QLatin1String("open")) || n.contains(QLatin1String("position")));
        if ((which == OpenChannel && open && !fine) || (which == OpenFineChannel && open && fine)
            || (which == FlyChannel && fly && !fine))
            return i;
    }
    /* Something not made for it (a relay, a dimmer channel, a fixture marked
       Curtain): its master intensity opens it -- 0 closed, 255 open -- or,
       with none, its first channel. */
    if (which == OpenChannel && !chans.isEmpty())
    {
        const int fly = curtainChannel(mode, FlyChannel);
        for (int i = 0; i < chans.size(); ++i)
        {
            const QLCChannel *ch = chans.at(i);
            if (i != fly && ch != nullptr && ch->group() == QLCChannel::Intensity
                && ch->colour() == QLCChannel::NoColour)
                return i;
        }
        if (fly != 0)
            return 0;
    }
    return -1;
}

Scenery::Pose Scenery::poseFromValues(const QLCFixtureMode *mode, const QByteArray &values)
{
    Pose p;
    auto at = [&values](int ch) { return (ch >= 0 && ch < values.size()) ? int(uchar(values.at(ch))) : -1; };
    const int open = at(curtainChannel(mode, OpenChannel));
    const int fine = at(curtainChannel(mode, OpenFineChannel));
    const int fly = at(curtainChannel(mode, FlyChannel));
    if (open >= 0)
        p.open = (fine >= 0) ? double(open * 256 + fine) / 65535.0 : double(open) / 255.0;
    if (fly >= 0)
        p.fly = double(fly) / 255.0;
    return p;
}

bool Scenery::isCurtainFixture(const Fixture *fx)
{
    // The LD's word for it: whatever its definition says it is.
    if (fx != nullptr && fx->stageLook() == Fixture::CurtainLook)
        return true;
    return isCurtainByDefinition(fx);
}

bool Scenery::isCurtainByDefinition(const Fixture *fx)
{
    if (fx == nullptr || fx->fixtureMode() == nullptr)
        return false;
    const QLCFixtureMode *mode = fx->fixtureMode();
    if (mode->physical().emission() != QLCPhysical::NoEmission)
        return false;
    // Named for it, not the first-channel fallback.
    foreach (const QLCChannel *ch, mode->channels())
    {
        const QString n = (ch != nullptr) ? ch->name().toLower() : QString();
        if (n.contains(QLatin1String("open")) || n.contains(QLatin1String("position"))
            || n.contains(QLatin1String("fly")))
            return true;
    }
    return false;
}

QList<QPair<double, double> > Scenery::spans() const
{
    return spans(staticPose());
}

QList<QPair<double, double> > Scenery::spans(const Pose &pose) const
{
    QList<QPair<double, double> > out;
    if (hasState() && pose.fly >= 1.0)
        return out;
    if (hasState() && pose.open > 0.0)
    {
        /* Open by its opening, centred; each half gathered into what is left
           at its end. An opening as wide as the curtain (never set for it)
           leaves about a sixth of the width each side. Part open, the halves
           have drawn part of the way off from the middle. */
        const double gap = (m_openWidth < m_width) ? double(m_openWidth) : 0.68 * double(m_width);
        const double f = qBound(0.0, qMin(1.0, pose.open) * gap / double(m_width), 0.98);
        out << qMakePair(-1.0, -f) << qMakePair(f, 1.0);
        return out;
    }
    out << qMakePair(-1.0, 1.0);
    return out;
}

QList<Scenery::Piece> Scenery::pieces() const
{
    return pieces(staticPose());
}

QList<Scenery::Piece> Scenery::pieces(const Pose &pose) const
{
    QList<Piece> out;
    float lo = m_bottom, hi = m_bottom + m_height;
    // Flying out: going up by as much as it is high, until it is gone.
    if (hasState() && pose.fly > 0.0 && pose.fly < 1.0)
    {
        lo += float(pose.fly) * m_height;
        hi += float(pose.fly) * m_height;
    }
    if (m_kind == Proscenium)
    {
        // The opening, centred: the piers are what is left either side.
        const double f = qBound(0.0, double(m_openWidth) / double(m_width), 0.98);
        const float head = qMin(hi, lo + m_openHeight);
        out << Piece{ -1.0, -f, lo, hi } << Piece{ f, 1.0, lo, hi };
        if (head < hi)
            out << Piece{ -f, f, head, hi };
        return out;
    }
    typedef QPair<double, double> Span;
    if (hasDoor() && m_width > 0.0f)
    {
        /* The door: the wall either side of it, and above it what is left
           of the height. Across the width u runs -1..1. */
        const double half = double(m_width) / 2.0;
        const double c = double(m_doorAt) / half, hw = double(m_doorWidth) / 2.0 / half;
        const double a = qBound(-1.0, c - hw, 1.0), b = qBound(-1.0, c + hw, 1.0);
        const float head = qMin(hi, lo + m_doorHeight);
        foreach (const Span &sp, spans(pose))
        {
            if (sp.first < a)
                out << Piece{ sp.first, qMin(a, sp.second), lo, hi };
            if (sp.second > b)
                out << Piece{ qMax(b, sp.first), sp.second, lo, hi };
            if (head < hi && sp.second > a && sp.first < b)
                out << Piece{ qMax(a, sp.first), qMin(b, sp.second), head, hi };
        }
        return out;
    }
    foreach (const Span &sp, spans(pose))
        out << Piece{ sp.first, sp.second, lo, hi };
    return out;
}

int Scenery::segments() const
{
    if (m_outline == RoundedU)
        return 40;
    return (m_bow != 0.0f) ? 16 : 1;
}

QList<QPointF> Scenery::baseLine(int segments) const
{
    segments = qMax(1, segments);
    QList<QPointF> out;
    for (int i = 0; i <= segments; ++i)
    {
        const QVector3D p = pointAt(-1.0 + 2.0 * i / segments, m_bottom);
        out << QPointF(double(p.x()), double(p.y()));
    }
    return out;
}

Scenery::RayTarget::RayTarget(const Scenery &sc, int segments, const Pose *pose)
    : m_bottom(double(sc.m_bottom))
    , m_half(double(sc.m_thickness) / 2.0)
{
    const int own = sc.segments();
    const int full = (own == 1) ? 1 : qMax(segments, own);
    QVarLengthArray<double, 2> faces;
    if (m_half > 0.0)
    {
        faces.append(-m_half);
        faces.append(m_half);
    }
    else
        faces.append(0.0);

    const QList<Piece> parts = pose != nullptr ? sc.pieces(*pose) : sc.pieces();
    m_parts.reserve(parts.size());
    for (const Piece &pc : parts)
    {
        Part part;
        part.z0 = double(pc.z0);
        part.z1 = double(pc.z1);
        const int n = qMax(1, int(qCeil(full * (pc.u1 - pc.u0) / 2.0)));
        const auto line = [&](double off, QVector<Panel> *out) {
            out->reserve(out->size() + n);
            QVector3D a = sc.pointAt(pc.u0, 0.0, off);
            for (int i = 0; i < n; ++i)
            {
                // A vertical panel from one point on the line to the next.
                const QVector3D b = sc.pointAt(pc.u0 + (pc.u1 - pc.u0) * (i + 1) / n, 0.0, off);
                Panel pl;
                pl.x = double(a.x());
                pl.y = double(a.y());
                pl.ex = double(b.x()) - pl.x;
                pl.ey = double(b.y()) - pl.y;
                pl.len2 = pl.ex * pl.ex + pl.ey * pl.ey;
                a = b;
                if (pl.len2 >= 1e-18)
                    out->append(pl);
            }
        };
        for (double off : faces)
            line(off, &part.sides);
        if (m_half > 0.0)
            line(0.0, &part.tops);
        m_parts.append(part);

        for (const Panel &pl : std::as_const(part.sides))
            for (int end = 0; end < 2; ++end)
            {
                const double x = pl.x + end * pl.ex, y = pl.y + end * pl.ey;
                m_lo[0] = qMin(m_lo[0], x - m_half - 1e-3);
                m_hi[0] = qMax(m_hi[0], x + m_half + 1e-3);
                m_lo[1] = qMin(m_lo[1], y - m_half - 1e-3);
                m_hi[1] = qMax(m_hi[1], y + m_half + 1e-3);
            }
        m_lo[2] = qMin(m_lo[2], part.z0 - 1e-3);
        m_hi[2] = qMax(m_hi[2], part.z1 + 1e-3);
    }
}

bool Scenery::RayTarget::hit(const QVector3D &origin, const QVector3D &dir, double &t, double maxT,
                             QVector3D *normal) const
{
    const double ox = double(origin.x()), oy = double(origin.y()), oz = double(origin.z());
    const double dx = double(dir.x()), dy = double(dir.y()), dz = double(dir.z());
    // Past the box it all stands in: most rays, and nothing more to ask.
    {
        const double o[3] = { ox, oy, oz }, d[3] = { dx, dy, dz };
        double in = 0.0, out = maxT;
        for (int k = 0; k < 3; ++k)
        {
            if (qAbs(d[k]) < 1e-12)
            {
                if (o[k] < m_lo[k] || o[k] > m_hi[k])
                    return false;
                continue;
            }
            const double a = (m_lo[k] - o[k]) / d[k], b = (m_hi[k] - o[k]) / d[k];
            in = qMax(in, qMin(a, b));
            out = qMin(out, qMax(a, b));
        }
        if (in > out)
            return false;
    }

    bool found = false;
    double best = maxT;
    QVector3D bestN;
    for (const Part &pc : m_parts)
    {
        for (const Panel &pl : pc.sides)
        {
            // Its horizontal normal.
            const double nx = -pl.ey, ny = pl.ex;
            const double denom = nx * dx + ny * dy;
            if (qAbs(denom) < 1e-12)
                continue;                             // running parallel to it
            const double tt = (nx * (pl.x - ox) + ny * (pl.y - oy)) / denom;
            if (tt <= 1e-6 || tt >= best)
                continue;
            const double hz = oz + dz * tt;
            if (hz < pc.z0 || hz > pc.z1)
                continue;
            // Within the panel's length?
            const double s = ((ox + dx * tt - pl.x) * pl.ex + (oy + dy * tt - pl.y) * pl.ey) / pl.len2;
            if (s < 0.0 || s > 1.0)
                continue;
            best = tt;
            found = true;
            // Facing back along the ray, whichever side of the cloth it came from.
            bestN = QVector3D(float(nx), float(ny), 0.0f).normalized();
            if (denom > 0.0)
                bestN = -bestN;
        }

        /* A wall's top: light coming down on it lands there; and the
           underside of a header, for light coming up. Between the faces
           of each panel, a quad on that plane. */
        if (m_half <= 0.0 || qAbs(dz) < 1e-9)
            continue;
        const double capZ = (dz < 0.0) ? pc.z1 : pc.z0;
        if (dz > 0.0 && capZ <= m_bottom + 1e-4)
            continue;                                 // its foot is on the floor
        const double tt = (capZ - oz) / dz;
        if (tt <= 1e-6 || tt >= best)
            continue;
        const double hx = ox + dx * tt, hy = oy + dy * tt;
        for (const Panel &pl : pc.tops)
        {
            const double s = ((hx - pl.x) * pl.ex + (hy - pl.y) * pl.ey) / pl.len2;
            if (s < 0.0 || s > 1.0)
                continue;
            const double cx = pl.x + pl.ex * s - hx, cy = pl.y + pl.ey * s - hy;
            if (cx * cx + cy * cy > m_half * m_half)
                continue;
            best = tt;
            found = true;
            bestN = QVector3D(0.0f, 0.0f, dz < 0.0 ? 1.0f : -1.0f);
            break;
        }
    }
    if (found)
    {
        t = best;
        if (normal != nullptr)
            *normal = bestN;
    }
    return found;
}

bool Scenery::rayHit(const QVector3D &origin, const QVector3D &dir, double &t,
                     double maxT, int segments, QVector3D *normal, const Pose *pose) const
{
    return RayTarget(*this, segments, pose).hit(origin, dir, t, maxT, normal);
}

bool Scenery::loadXML(QXmlStreamReader &root)
{
    if (root.name() != KXMLScenery)
        return false;

    const QXmlStreamAttributes a = root.attributes();
    if (a.hasAttribute(KXMLSceneryID))       m_id = a.value(KXMLSceneryID).toUInt();
    if (a.hasAttribute(KXMLSceneryName))     m_name = a.value(KXMLSceneryName).toString();
    if (a.hasAttribute(KXMLSceneryKind))     m_kind = a.value(KXMLSceneryKind).toInt();
    if (a.hasAttribute(KXMLSceneryOriginX))  m_originX = float(QLCFile::number(a.value(KXMLSceneryOriginX)));
    if (a.hasAttribute(KXMLSceneryOriginY))  m_originY = float(QLCFile::number(a.value(KXMLSceneryOriginY)));
    if (a.hasAttribute(KXMLSceneryWidth))    setWidth(float(QLCFile::number(a.value(KXMLSceneryWidth))));
    if (a.hasAttribute(KXMLSceneryHeight))   setHeight(float(QLCFile::number(a.value(KXMLSceneryHeight))));
    if (a.hasAttribute(KXMLSceneryBottom))   setBottom(float(QLCFile::number(a.value(KXMLSceneryBottom))));
    if (a.hasAttribute(KXMLSceneryRotation)) m_rotation = float(QLCFile::number(a.value(KXMLSceneryRotation)));
    if (a.hasAttribute(KXMLSceneryBow))      setBow(float(QLCFile::number(a.value(KXMLSceneryBow))));
    if (a.hasAttribute(KXMLSceneryOutline))  setOutline(a.value(KXMLSceneryOutline).toString() == "U" ? RoundedU : SheetOutline);
    if (a.hasAttribute(KXMLSceneryDepth))    setDepth(float(QLCFile::number(a.value(KXMLSceneryDepth))));
    if (a.hasAttribute(KXMLSceneryThickness)) setThickness(float(QLCFile::number(a.value(KXMLSceneryThickness))));
    if (a.hasAttribute(KXMLSceneryOpenWidth)) setOpeningWidth(float(QLCFile::number(a.value(KXMLSceneryOpenWidth))));
    if (a.hasAttribute(KXMLSceneryOpenHeight)) setOpeningHeight(float(QLCFile::number(a.value(KXMLSceneryOpenHeight))));
    if (a.hasAttribute(KXMLSceneryDoorWidth))  setDoorWidth(float(QLCFile::number(a.value(KXMLSceneryDoorWidth))));
    if (a.hasAttribute(KXMLSceneryDoorHeight)) setDoorHeight(float(QLCFile::number(a.value(KXMLSceneryDoorHeight))));
    if (a.hasAttribute(KXMLSceneryDoorAt))     setDoorAt(float(QLCFile::number(a.value(KXMLSceneryDoorAt))));
    if (a.hasAttribute(KXMLSceneryState))
    {
        const QString st = a.value(KXMLSceneryState).toString();
        setState(st == "Open" ? Open : st == "Flown" ? Flown : Closed);
    }
    if (a.hasAttribute(KXMLSceneryColor))    m_color = QColor(a.value(KXMLSceneryColor).toString());
    if (a.hasAttribute(KXMLSceneryLocked))   m_locked = (a.value(KXMLSceneryLocked).toString() == "true");
    if (a.hasAttribute(KXMLSceneryOnPurpose))
        m_onPurpose = (a.value(KXMLSceneryOnPurpose).toString() == "true") ? 1 : 0;
    if (a.hasAttribute(KXMLSceneryLayerId))  m_layerId = a.value(KXMLSceneryLayerId).toUInt();
    if (a.hasAttribute(KXMLSceneryGroupId))  m_groupId = a.value(KXMLSceneryGroupId).toUInt();
    if (a.hasAttribute(KXMLSceneryFixture))  m_driver = a.value(KXMLSceneryFixture).toUInt();

    root.skipCurrentElement();
    return true;
}

bool Scenery::saveXML(QXmlStreamWriter *doc) const
{
    doc->writeStartElement(KXMLScenery);
    doc->writeAttribute(KXMLSceneryID,      QString::number(m_id));
    doc->writeAttribute(KXMLSceneryName,    m_name);
    doc->writeAttribute(KXMLSceneryKind,    QString::number(m_kind));
    doc->writeAttribute(KXMLSceneryOriginX, QString::number(double(m_originX), 'f', 3));
    doc->writeAttribute(KXMLSceneryOriginY, QString::number(double(m_originY), 'f', 3));
    doc->writeAttribute(KXMLSceneryWidth,   QString::number(double(m_width),   'f', 3));
    doc->writeAttribute(KXMLSceneryHeight,  QString::number(double(m_height),  'f', 3));
    if (m_bottom != 0.0f)
        doc->writeAttribute(KXMLSceneryBottom, QString::number(double(m_bottom), 'f', 3));
    if (m_rotation != 0.0f)
        doc->writeAttribute(KXMLSceneryRotation, QString::number(double(m_rotation), 'f', 1));
    if (m_bow != 0.0f)
        doc->writeAttribute(KXMLSceneryBow, QString::number(double(m_bow), 'f', 3));
    if (m_outline == RoundedU)
    {
        doc->writeAttribute(KXMLSceneryOutline, "U");
        doc->writeAttribute(KXMLSceneryDepth, QString::number(double(m_depth), 'f', 3));
    }
    if (m_thickness != 0.0f)
        doc->writeAttribute(KXMLSceneryThickness, QString::number(double(m_thickness), 'f', 3));
    if (m_state != Closed)
        doc->writeAttribute(KXMLSceneryState, m_state == Open ? "Open" : "Flown");
    if (m_kind == Proscenium)
    {
        doc->writeAttribute(KXMLSceneryOpenWidth, QString::number(double(m_openWidth), 'f', 3));
        doc->writeAttribute(KXMLSceneryOpenHeight, QString::number(double(m_openHeight), 'f', 3));
    }
    else if (hasState())
        doc->writeAttribute(KXMLSceneryOpenWidth, QString::number(double(m_openWidth), 'f', 3));
    if (hasDoor())
    {
        doc->writeAttribute(KXMLSceneryDoorWidth, QString::number(double(m_doorWidth), 'f', 3));
        doc->writeAttribute(KXMLSceneryDoorHeight, QString::number(double(m_doorHeight), 'f', 3));
        doc->writeAttribute(KXMLSceneryDoorAt, QString::number(double(m_doorAt), 'f', 3));
    }
    if (m_color.isValid())
        doc->writeAttribute(KXMLSceneryColor, m_color.name());
    if (m_locked)
        doc->writeAttribute(KXMLSceneryLocked, "true");
    // Written only when set apart from the kind's default (so a kind
    // change keeps meaning "the default" for one never touched).
    if (m_onPurpose >= 0)
        doc->writeAttribute(KXMLSceneryOnPurpose, m_onPurpose > 0 ? "true" : "false");
    if (m_layerId != 0)
        doc->writeAttribute(KXMLSceneryLayerId, QString::number(m_layerId));
    if (m_groupId != 0)
        doc->writeAttribute(KXMLSceneryGroupId, QString::number(m_groupId));
    if (isDriven())
        doc->writeAttribute(KXMLSceneryFixture, QString::number(m_driver));
    doc->writeEndElement();
    return true;
}

void Scenery::setDriverFixture(quint32 fid)
{
    m_driver = fid;
    Fixture::invalidateGuesses(parent());   // the driver of a drape is Machinery
}
