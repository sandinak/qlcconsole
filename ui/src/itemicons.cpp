/*
  Q Light Controller Plus
  itemicons.cpp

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

#include <QGuiApplication>
#include <QLinearGradient>
#include <QPainterPath>
#include <QIconEngine>
#include <QPalette>
#include <QtMath>
#include <QPainter>
#include <QPixmap>
#include <QHash>
#include <QSet>
#include <functional>
#include <QtMath>
#include <cmath>

#include "showtreecontroller.h"
#include "monitorproperties.h"
#include "showtreemodel.h"
#include "function.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "qlccapability.h"
#include "fixturegroup.h"
#include "stagetarget.h"
#include "qlcpalette.h"
#include "qlcchannel.h"
#include "scenery.h"
#include "fadeshape.h"
#include "itemicons.h"
#include "monitor/fixturevisualtraits.h"
#include "fixture.h"
#include "fixturerest.h"
#include "programmercontroller.h"
#include "doc.h"

namespace
{

/* Every icon is drawn on a 32x32 canvas, scaled to the size asked for. */
typedef std::function<void(QPainter &, const QColor &ink)> Draw;

const QColor kLight(255, 204, 51);      // the beam, the level, the target
const QColor kAmber(150, 105, 0);       // their edge: reads on light and dark
const QColor kBody(122, 127, 135);      // a fixture's body: mid grey

/** Paints its icon on demand, at the size and pixel ratio asked for, with
 *  the theme's text colour as "ink" at that moment (a theme change needs
 *  no rebuild). Disabled: the same, faded. */
class PaintedIconEngine : public QIconEngine
{
public:
    PaintedIconEngine(const QString &key, const Draw &draw)
        : m_key(key), m_draw(draw) {}

    void paint(QPainter *p, const QRect &rect, QIcon::Mode mode, QIcon::State state) override
    {
        const qreal side = qMin(rect.width(), rect.height());
        if (side <= 0)
            return;
        if (mode == QIcon::Disabled)
        {
            // Faded as a whole (not each stroke, which stacks up).
            const qreal dpr = p->device() != nullptr ? p->device()->devicePixelRatioF() : 1.0;
            const QPixmap pm = scaledPixmap(rect.size(), QIcon::Normal, state, dpr);
            p->save();
            p->setOpacity(p->opacity() * 0.4);
            p->drawPixmap(rect.topLeft(), pm);
            p->restore();
            return;
        }
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        p->translate(rect.x() + (rect.width() - side) / 2.0, rect.y() + (rect.height() - side) / 2.0);
        p->scale(side / 32.0, side / 32.0);
        m_draw(*p, QGuiApplication::palette().color(QPalette::Text));
        p->restore();
    }

    QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State state) override
    {
        return scaledPixmap(size, mode, state, 1.0);
    }

    QPixmap scaledPixmap(const QSize &size, QIcon::Mode mode, QIcon::State state, qreal scale) override
    {
        QPixmap pm(size * scale);
        pm.setDevicePixelRatio(scale);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        paint(&p, QRect(QPoint(0, 0), size), mode, state);
        return pm;
    }

    QSize actualSize(const QSize &size, QIcon::Mode, QIcon::State) override { return size; }
    QIconEngine *clone() const override { return new PaintedIconEngine(m_key, m_draw); }
    QString key() const override { return QStringLiteral("ItemIcons"); }
    QString iconName() override { return m_key; }

private:
    QString m_key;
    Draw m_draw;
};

/** @p base with a small amber power badge in its lower right corner: a
 *  fixture with output rules (a relay, a house light Blackout leaves on). */
class BadgedIconEngine : public QIconEngine
{
public:
    explicit BadgedIconEngine(const QIcon &base) : m_base(base) {}

    void paint(QPainter *p, const QRect &rect, QIcon::Mode mode, QIcon::State state) override
    {
        m_base.paint(p, rect, Qt::AlignCenter, mode, state);
        const qreal side = qMin(rect.width(), rect.height());
        if (side <= 0)
            return;
        const qreal d = side * 0.5;
        const QRectF dot(rect.right() + 1 - d, rect.bottom() + 1 - d, d, d);
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        if (mode == QIcon::Disabled)
            p->setOpacity(p->opacity() * 0.4);
        p->setPen(QPen(QColor(60, 40, 0), qMax(1.0, d / 10.0)));
        p->setBrush(QColor(255, 176, 0));
        p->drawEllipse(dot.adjusted(0.5, 0.5, -0.5, -0.5));
        // A lightning bolt: on the power side of things.
        QPainterPath bolt;
        const qreal x = dot.x(), y = dot.y();
        bolt.moveTo(x + d * 0.58, y + d * 0.14);
        bolt.lineTo(x + d * 0.30, y + d * 0.56);
        bolt.lineTo(x + d * 0.50, y + d * 0.56);
        bolt.lineTo(x + d * 0.40, y + d * 0.88);
        bolt.lineTo(x + d * 0.72, y + d * 0.42);
        bolt.lineTo(x + d * 0.52, y + d * 0.42);
        bolt.closeSubpath();
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(60, 40, 0));
        p->drawPath(bolt);
        p->restore();
    }

    QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State state) override
    {
        return scaledPixmap(size, mode, state, 1.0);
    }

    QPixmap scaledPixmap(const QSize &size, QIcon::Mode mode, QIcon::State state, qreal scale) override
    {
        QPixmap pm(size * scale);
        pm.setDevicePixelRatio(scale);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        paint(&p, QRect(QPoint(0, 0), size), mode, state);
        return pm;
    }

    QSize actualSize(const QSize &size, QIcon::Mode, QIcon::State) override { return size; }
    QIconEngine *clone() const override { return new BadgedIconEngine(m_base); }
    QString key() const override { return QStringLiteral("ItemIconsBadged"); }

private:
    QIcon m_base;
};

/** The hazard's H, on an icon and on a cue's row */
const QColor kHazardFill(200, 50, 40);

/** A fixture's behaviour (board Q351) and Park, as letters on its icon:
 *  M (machinery), 1 (one-shot), S (switch), H (hazard) in a square at the
 *  bottom left; P (parked) at the top right. Letters, so they read without
 *  colour vision too. */
class LetterBadgeEngine : public QIconEngine
{
public:
    LetterBadgeEngine(const QIcon &base, QChar letter, const QColor &fill, bool parked)
        : m_base(base), m_letter(letter), m_fill(fill), m_parked(parked) {}

    static void badge(QPainter *p, const QRectF &box, QChar letter, const QColor &fill)
    {
        p->setPen(QPen(QColor(20, 20, 20), qMax(1.0, box.width() / 12.0)));
        p->setBrush(fill);
        p->drawRoundedRect(box.adjusted(0.5, 0.5, -0.5, -0.5), box.width() / 5.0, box.width() / 5.0);
        QFont f = p->font();
        f.setBold(true);
        f.setPixelSize(qMax(6, int(box.height() * 0.78)));
        p->setFont(f);
        p->setPen(Qt::white);
        p->drawText(box, Qt::AlignCenter, QString(letter));
    }

    void paint(QPainter *p, const QRect &rect, QIcon::Mode mode, QIcon::State state) override
    {
        m_base.paint(p, rect, Qt::AlignCenter, mode, state);
        const qreal side = qMin(rect.width(), rect.height());
        if (side <= 0)
            return;
        const qreal d = side * 0.46;
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        if (mode == QIcon::Disabled)
            p->setOpacity(p->opacity() * 0.4);
        if (!m_letter.isNull())
            badge(p, QRectF(rect.left(), rect.bottom() + 1 - d, d, d), m_letter, m_fill);
        if (m_parked)
            badge(p, QRectF(rect.right() + 1 - d, rect.top(), d, d), QLatin1Char('P'), QColor(50, 110, 200));
        p->restore();
    }

    QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State state) override
    {
        return scaledPixmap(size, mode, state, 1.0);
    }

    QPixmap scaledPixmap(const QSize &size, QIcon::Mode mode, QIcon::State state, qreal scale) override
    {
        QPixmap pm(size * scale);
        pm.setDevicePixelRatio(scale);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        paint(&p, QRect(QPoint(0, 0), size), mode, state);
        return pm;
    }

    QSize actualSize(const QSize &size, QIcon::Mode, QIcon::State) override { return size; }
    QIconEngine *clone() const override { return new LetterBadgeEngine(m_base, m_letter, m_fill, m_parked); }
    QString key() const override { return QStringLiteral("ItemIconsLetterBadged"); }

private:
    QIcon m_base;
    QChar m_letter;
    QColor m_fill;
    bool m_parked;
};

/** The one icon for @p key, drawn by @p draw the first time it is asked for. */
QIcon cached(const QString &key, const Draw &draw)
{
    static QHash<QString, QIcon> cache;
    auto it = cache.constFind(key);
    if (it != cache.constEnd())
        return *it;
    QIcon icon(new PaintedIconEngine(key, draw));
    cache.insert(key, icon);
    return icon;
}

QColor alpha(QColor c, int a)
{
    c.setAlpha(a);
    return c;
}

/* A fixture's beam, from a lens at (16, lensY), @p half wide at the top:
   solid enough to read at 16 px, fading toward its end. */
void drawBeam(QPainter &p, qreal lensY, qreal lensHalf, qreal half)
{
    QPolygonF beam;
    beam << QPointF(16 - lensHalf, lensY) << QPointF(16 - half, 0)
         << QPointF(16 + half, 0) << QPointF(16 + lensHalf, lensY);
    QLinearGradient g(0, lensY, 0, 0);
    g.setColorAt(0, kLight);
    g.setColorAt(1, alpha(kLight, 150));
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawPolygon(beam);
}

/* The fixtures, bottom half the body, top half the beam -- the beam's
   shape is what tells them apart at 16 px. */
void drawKind(QPainter &p, const QColor &ink, ItemIcons::FixtureKind kind)
{
    const QPen edge(alpha(ink, 230), 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    if (kind == ItemIcons::FixedWash)
    {
        // A PAR can pointing up, a wide beam; no yoke.
        drawBeam(p, 15, 8, 16);
        p.setPen(edge);
        p.setBrush(kBody);
        QPolygonF can;
        can << QPointF(11, 31) << QPointF(21, 31) << QPointF(25, 16) << QPointF(7, 16);
        p.drawPolygon(can);
        return;
    }

    // A moving head: a yoke on a base, the head in it, and its beam.
    if (kind == ItemIcons::MovingWash)
        drawBeam(p, 14, 6, 16);
    else if (kind == ItemIcons::MovingHead)
        drawBeam(p, 14, 4, 8);
    else
        drawBeam(p, 14, 3, 3);
    p.setPen(edge);
    p.setBrush(Qt::NoBrush);
    QPainterPath yoke;
    yoke.moveTo(5, 16);
    yoke.lineTo(5, 27);
    yoke.lineTo(27, 27);
    yoke.lineTo(27, 16);
    p.setPen(QPen(alpha(ink, 230), 3.5, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin));
    p.drawPath(yoke);
    p.setPen(edge);
    p.setBrush(kBody);
    p.drawEllipse(QPointF(16, 19.5), 7.5, 6.5);
    p.drawRect(QRectF(10, 28.5, 12, 2.5));
    if (kind == ItemIcons::MovingSpot)
    {
        // The gobo it projects: a disc at the beam's end with its pattern.
        p.setPen(QPen(kAmber, 2));
        p.setBrush(kLight);
        p.drawEllipse(QPointF(16, 6), 5.5, 5.5);
        p.setBrush(kAmber);
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(16, 6), 1.8, 1.8);
    }
}

/** The app's folder, or (a Stage Group's) the same in @p colour. */
QImage folderImage(const QColor &colour)
{
    QImage im = QPixmap(QStringLiteral(":/folder.png")).toImage().convertToFormat(QImage::Format_ARGB32);
    if (!colour.isValid())
        return im;
    for (int y = 0; y < im.height(); ++y)
        for (int x = 0; x < im.width(); ++x)
        {
            const QColor c = im.pixelColor(x, y);
            if (c.hsvSaturation() > 40)         // not its grey shadow
                im.setPixelColor(x, y, QColor::fromHsv(colour.hsvHue(),
                                                       c.hsvSaturation() * colour.hsvSaturation() / 255,
                                                       c.value() * colour.value() / 255, c.alpha()));
        }
    return im;
}

/* A group: the app's folder with @p thing in front, bottom right, in a
   32x32 canvas of its own. @p rim sets it off from the folder at 16 px (none:
   the list's background). Kept per size and theme: lists paint these a lot. */
void drawFolderWith(QPainter &p, const QString &key, const QColor &ink,
                    const std::function<void(QPainter &)> &thing,
                    const QColor &colour = QColor(), const QColor &rimColour = QColor())
{
    const QColor base = rimColour.isValid() ? rimColour : QGuiApplication::palette().color(QPalette::Base);
    const int side = qMax(1, qRound(32.0 * p.deviceTransform().m11()));
    static QHash<QString, QImage> kept;
    const QString id = QStringLiteral("%1:%2:%3:%4").arg(key).arg(side).arg(ink.rgba()).arg(base.rgba());
    auto it = kept.constFind(id);
    if (it == kept.constEnd())
    {
        const int over = side * 4;
        auto canvas = [over](const std::function<void(QPainter &)> &draw) {
            QImage im(over, over, QImage::Format_ARGB32_Premultiplied);
            im.fill(Qt::transparent);
            QPainter q(&im);
            q.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
            q.scale(over / 32.0, over / 32.0);
            draw(q);
            return im;
        };
        const QImage front = canvas(thing);
        QImage rim = front;
        {
            QPainter q(&rim);
            q.setCompositionMode(QPainter::CompositionMode_SourceIn);
            q.fillRect(rim.rect(), base);
        }
        const QImage folder = folderImage(colour);
        const QImage whole = canvas([&front, &rim, &folder](QPainter &q) {
            q.drawImage(QRectF(0, -1, 30, 30), folder, QRectF(folder.rect()));
            for (int step = 0; step < 16; ++step)
            {
                const qreal a = step * M_PI / 8;
                q.drawImage(QRectF(1.4 * std::cos(a), 1.4 * std::sin(a), 32, 32), rim);
            }
            q.drawImage(QRectF(0, 0, 32, 32), front);
        });
        if (kept.size() > 500)
            kept.clear();       // many sizes and themes later
        it = kept.insert(id, whole.scaled(side, side, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
    }
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(QRectF(0, 0, 32, 32), *it);
}

/** A fountain, whole. */
void drawFountain(QPainter &p)
{
    QPainterPath flame(QPointF(16, 4));
    flame.cubicTo(QPointF(21, 9), QPointF(21, 12), QPointF(16, 17));
    flame.cubicTo(QPointF(11, 12), QPointF(11, 9), QPointF(16, 4));
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(245, 145, 45));
    p.drawPath(flame);
    p.setBrush(QColor(150, 157, 167));
    p.drawRect(QRectF(5, 17, 22, 5));
    p.setBrush(kBody);
    p.drawRect(QRectF(2, 23, 28, 5));
}

/** Where a group's fixture sits on its folder. */
void toFolderFront(QPainter &q)
{
    q.translate(12, 11.5);
    q.scale(20 / 32.0, 20 / 32.0);
}

QColor shutterRing(const QColor &ink) { return alpha(ink, 210); }

/** A curtain the LD has given no look of its own: drawn as a curtain,
 *  whatever its definition's type is closest to. */
bool isAutoCurtain(const Fixture *fx)
{
    return fx != nullptr && fx->stageLook() == Fixture::AutoLook && Scenery::isCurtainByDefinition(fx);
}

/** Shown as a curtain: one on Auto that is one, or one marked Curtain. */
bool isShownAsCurtain(const Fixture *fx)
{
    return isAutoCurtain(fx) || (fx != nullptr && fx->stageLook() == Fixture::CurtainLook);
}

/** The Classic QLC+ view shows QLC+'s own fixture group icon (the box),
 *  whatever is in the group. True: drawn, nothing more to draw. */
bool s_classicView = false;
bool drawClassicGroup(QPainter &p)
{
    if (!s_classicView)
        return false;
    const QPixmap box = QIcon(QStringLiteral(":/group.png")).pixmap(64, 64);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawPixmap(QRectF(0, 0, 32, 32), box, QRectF(box.rect()));
    return true;
}

/** A resource icon as a group's: on the folder, as a kind's group. */
QIcon resourceGroupIcon(const QString &key, const QString &res)
{
    return cached(key, [key, res](QPainter &p, const QColor &ink) {
        if (drawClassicGroup(p))
            return;
        drawFolderWith(p, key, ink, [&res](QPainter &q) {
            toFolderFront(q);
            const QPixmap pm = QIcon(res).pixmap(64, 64);
            q.drawPixmap(QRectF(0, 0, 32, 32), pm, QRectF(pm.rect()));
        });
    });
}

using namespace ItemIcons;

/** What a fixture is when no look decides: a curtain, its kind, its type. */
QIcon unlookedIcon(const Fixture *fx)
{
    if (Scenery::isCurtainByDefinition(fx))
        return curtainIcon();
    const FixtureKind kind = fixtureKind(fx);
    return kind == OtherKind ? QIcon(fx->typeIconResource()) : kindIcon(kind);
}

/** The one look @p fids are all shown as, while the show shows Auto
 *  fixtures as their closest look (a curtain on Auto has none). */
Fixture::StageLook sharedStageLook(Doc *doc, const QList<quint32> &fids)
{
    if (doc == nullptr || doc->monitorProperties() == nullptr
        || !doc->monitorProperties()->autoStageLooks())
        return Fixture::AutoLook;
    Fixture::StageLook shared = Fixture::AutoLook;
    bool first = true;
    for (quint32 fid : fids)
    {
        const Fixture *fx = doc->fixture(fid);
        const Fixture::StageLook look = isAutoCurtain(fx) ? Fixture::AutoLook : drawnStageLook(fx);
        if (look == Fixture::AutoLook || (!first && look != shared))
            return Fixture::AutoLook;
        shared = look;
        first = false;
    }
    return shared;
}

/** @p fids as a group: all curtains, the curtain group; all one look (the
 *  show says so), that look's; all one kind, that kind's; all one definition
 *  type, that type's; else a fixture's. */
QIcon fixturesIcon(Doc *doc, const QList<quint32> &fids)
{
    bool curtains = !fids.isEmpty();
    for (quint32 fid : fids)
        if (!isShownAsCurtain(doc->fixture(fid)))
        {
            curtains = false;
            break;
        }
    if (curtains)
        return curtainIcon(true);
    const Fixture::StageLook look = sharedStageLook(doc, fids);
    if (look != Fixture::AutoLook)
        return lookGroupIcon(look);
    bool first = true;
    FixtureKind kind = OtherKind;
    for (quint32 fid : fids)
    {
        const FixtureKind k = fixtureKind(doc->fixture(fid));
        if (!first && k != kind)
            return kindIcon(OtherKind, true);
        kind = k;
        first = false;
    }
    if (kind == OtherKind && !fids.isEmpty())
    {
        // LED bars, dimmers, hazers...: their definition type's own icon.
        QString res;
        for (quint32 fid : fids)
        {
            const Fixture *fx = doc->fixture(fid);
            const QString one = fx != nullptr ? fx->typeIconResource() : QString();
            if (one.isEmpty() || (!res.isEmpty() && one != res))
                return kindIcon(OtherKind, true);
            res = one;
        }
        return resourceGroupIcon(QStringLiteral("typegroup:") + res, res);
    }
    return kindIcon(kind, true);
}

} // namespace

namespace ItemIcons
{

/*********************************************************************
 * What a thing is
 *********************************************************************/

FixtureKind fixtureKind(const Fixture *fixture)
{
    if (fixture == nullptr || fixture->fixtureDef() == nullptr)
        return OtherKind;
    switch (fixture->type())
    {
        case QLCFixtureDef::ColorChanger:
        case QLCFixtureDef::MovingHead:
        case QLCFixtureDef::Other:
            break;
        default:
            return OtherKind;     // a dimmer, a bar, a hazer...: its own icon
    }

    bool pan = false, gobo = false, zoom = false, rgb = false, colour = false;
    for (quint32 i = 0; i < fixture->channels(); ++i)
    {
        const QLCChannel *ch = fixture->channel(i);
        if (ch == nullptr)
            continue;
        const QLCChannel::Preset preset = ch->preset();
        const QString name = ch->name().toLower();
        switch (ch->group())
        {
            case QLCChannel::Pan:
            case QLCChannel::Tilt:   pan = true; break;
            case QLCChannel::Gobo:
            case QLCChannel::Prism:  gobo = true; break;
            case QLCChannel::Colour: colour = true; break;
            default: break;
        }
        if (preset == QLCChannel::ShutterIrisMinToMax || preset == QLCChannel::ShutterIrisMaxToMin
            || preset == QLCChannel::ShutterIrisFine || name.contains(QLatin1String("iris"))
            || name.contains(QLatin1String("prism")) || name.contains(QLatin1String("gobo")))
            gobo = true;
        if (preset == QLCChannel::BeamZoomSmallBig || preset == QLCChannel::BeamZoomBigSmall
            || preset == QLCChannel::BeamZoomFine || name.contains(QLatin1String("zoom")))
            zoom = true;
        if (preset >= QLCChannel::IntensityRed && preset <= QLCChannel::IntensityHueFine)
            rgb = colour = true;
    }

    if (pan)
        return gobo ? MovingSpot : (zoom || rgb) ? MovingWash : MovingHead;
    if (fixture->type() == QLCFixtureDef::ColorChanger || colour)
        return FixedWash;
    return OtherKind;
}

FixtureKind groupKind(Doc *doc, const FixtureGroup *group)
{
    if (doc == nullptr || group == nullptr)
        return OtherKind;
    bool first = true;
    FixtureKind kind = OtherKind;
    for (quint32 fid : group->fixtureList())
    {
        const FixtureKind k = fixtureKind(doc->fixture(fid));
        if (first)
            kind = k;
        else if (k != kind)
            return OtherKind;
        first = false;
    }
    return kind;
}

ShutterState shutterState(Doc *doc, const QLCPalette *palette)
{
    if (palette != nullptr && palette->type() == QLCPalette::Strobe)
        return ShutterStrobe;
    if (palette == nullptr || doc == nullptr)
        return ShutterOpen;

    /* What the engine puts out for it (QLCPalette::valuesFromFixtures):
       the look's meaning read over the rig (shutterIntent()), then the
       value it sends to the fixture that decided it -- or, when none did,
       to the first with a shutter -- read back on that fixture. A Closed
       look shows closed; an open one on a shutter that cannot open shows
       what it gets instead. */
    QList<quint32> ids;
    const QLCChannel *first = nullptr;
    for (const Fixture *f : doc->fixtures())
    {
        if (f == nullptr)
            continue;
        ids << f->id();
        const quint32 shCh = QLCPalette::shutterChannel(f);
        if (first == nullptr && shCh != QLCChannel::invalid())
            first = f->channel(shCh);
    }
    const QLCChannel *reference = nullptr;
    const QLCPalette::ShutterIntent intent = palette->shutterIntent(doc, ids, &reference);
    const QLCChannel *ch = reference != nullptr ? reference : first;
    if (ch == nullptr)
        return ShutterOpen;
    const int sent = palette->shutterValueFor(ch, intent, reference);
    switch (QLCPalette::channelShutterIntent(ch, sent))
    {
        case QLCPalette::ShutterIntentClosed: return ShutterClosed;
        case QLCPalette::ShutterIntentStrobe: return ShutterStrobe;
        default: return ShutterOpen;
    }
}

int intensityPercent(const QLCPalette *palette)
{
    if (palette == nullptr || palette->values().isEmpty())
        return 0;
    return qBound(0, qRound(palette->value().toInt() * 100.0 / 255.0), 100);
}

/*********************************************************************
 * The icons, one function per kind
 *********************************************************************/

QIcon intensityIcon(int percent)
{
    percent = qBound(0, percent, 100);
    return cached(QStringLiteral("pie:%1").arg(percent), [percent](QPainter &p, const QColor &ink) {
        // The whole: an empty dial; the level: its lit share, from 12 o'clock.
        const QRectF r(3, 3, 26, 26);
        p.setPen(Qt::NoPen);
        p.setBrush(alpha(ink, 45));
        p.drawEllipse(r);
        p.setBrush(kLight);
        if (percent >= 100)
            p.drawEllipse(r);
        else if (percent > 0)
            p.drawPie(r, 90 * 16, -qRound(percent * 3.6 * 16));
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(alpha(ink, 210), 2));
        p.drawEllipse(r);
        if (percent > 0 && percent < 100)
        {
            p.setPen(QPen(kAmber, 1.2));
            p.drawLine(QPointF(16, 16), QPointF(16, 4));
        }
    });
}

QIcon shutterIcon(ShutterState state, int ratePercent)
{
    ratePercent = state == ShutterStrobe ? qBound(-1, ratePercent, 100) : -1;
    const QString key = QStringLiteral("shutter:%1:%2").arg(int(state)).arg(ratePercent);
    return cached(key, [state, ratePercent](QPainter &p, const QColor &ink) {
        const QRectF outer(3, 3, 26, 26);
        if (state == ShutterOpen)
        {
            // The gate wide open: light through it, the blades drawn back
            // to its rim.
            p.setPen(Qt::NoPen);
            p.setBrush(kLight);
            p.drawEllipse(QRectF(6, 6, 20, 20));
            p.setPen(QPen(alpha(ink, 200), 1.6));
            for (int i = 0; i < 6; ++i)
            {
                const qreal a = qDegreesToRadians(i * 60.0);
                const qreal b = qDegreesToRadians(i * 60.0 + 35.0);
                p.drawLine(QPointF(16 + 8 * qCos(a), 16 + 8 * qSin(a)),
                           QPointF(16 + 12.5 * qCos(b), 16 + 12.5 * qSin(b)));
            }
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(shutterRing(ink), 2.5));
            p.drawEllipse(outer.adjusted(0.5, 0.5, -0.5, -0.5));
        }
        else if (state == ShutterClosed)
        {
            // The blades shut: no light, a dark disc with its blades.
            p.setPen(Qt::NoPen);
            p.setBrush(alpha(ink, 120));
            p.drawEllipse(outer);
            p.setPen(QPen(alpha(ink, 230), 1.4));
            for (int i = 0; i < 6; ++i)
            {
                const qreal a = qDegreesToRadians(i * 60.0);
                const qreal b = qDegreesToRadians(i * 60.0 + 70.0);
                p.drawLine(QPointF(16 + 2.5 * qCos(a), 16 + 2.5 * qSin(a)),
                           QPointF(16 + 12.5 * qCos(b), 16 + 12.5 * qSin(b)));
            }
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(shutterRing(ink), 2));
            p.drawEllipse(outer);
        }
        else
        {
            // A flash; its rate (when it has one) as the share of the ring lit.
            p.setPen(QPen(alpha(ink, 90), 3));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(outer.adjusted(1, 1, -1, -1));
            if (ratePercent >= 0)
            {
                p.setPen(QPen(kLight, 3, Qt::SolidLine, Qt::FlatCap));
                p.drawArc(outer.adjusted(1, 1, -1, -1), 90 * 16,
                          -qRound(qMax(8, ratePercent) * 3.6 * 16));
            }
            QPolygonF bolt;
            bolt << QPointF(18.5, 5) << QPointF(9.5, 18) << QPointF(15.5, 18)
                 << QPointF(13, 27.5) << QPointF(22.5, 13.5) << QPointF(16.5, 13.5);
            p.setPen(QPen(kAmber, 1.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.setBrush(kLight);
            p.drawPolygon(bolt);
        }
    });
}

QIcon pointTargetIcon()
{
    return cached(QStringLiteral("target:point"), [](QPainter &p, const QColor &) {
        // A yellow bullseye with a crosshair.
        p.setPen(QPen(kAmber, 1.6));
        p.setBrush(kLight);
        p.drawEllipse(QPointF(16, 16), 11, 11);
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QPointF(16, 16), 6.5, 6.5);
        p.setBrush(kAmber);
        p.drawEllipse(QPointF(16, 16), 2.2, 2.2);
        p.setPen(QPen(kAmber, 2.2, Qt::SolidLine, Qt::FlatCap));
        p.drawLine(QPointF(16, 0.5), QPointF(16, 8));
        p.drawLine(QPointF(16, 24), QPointF(16, 31.5));
        p.drawLine(QPointF(0.5, 16), QPointF(8, 16));
        p.drawLine(QPointF(24, 16), QPointF(31.5, 16));
    });
}

QIcon lineTargetIcon()
{
    return cached(QStringLiteral("target:line"), [](QPainter &p, const QColor &) {
        // A line with a square handle at each end (as it is drawn on the
        // stage; here only a picture).
        const QPointF a(6.5, 25.5), b(25.5, 6.5);
        p.setPen(QPen(kAmber, 5.5, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(a, b);
        p.setPen(QPen(kLight, 3, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(a, b);
        p.setPen(QPen(kAmber, 1.6));
        p.setBrush(kLight);
        p.drawRect(QRectF(a.x() - 4.5, a.y() - 4.5, 9, 9));
        p.drawRect(QRectF(b.x() - 4.5, b.y() - 4.5, 9, 9));
    });
}

QIcon beamIcon()
{
    return cached(QStringLiteral("section:beam"), [](QPainter &p, const QColor &ink) {
        // The cone first, from the lens down and wider at the floor, then
        // the lamp's body over its top: the ink's, so it reads on any theme.
        QPolygonF cone;
        cone << QPointF(12.5, 11) << QPointF(19.5, 11) << QPointF(29, 29) << QPointF(3, 29);
        QLinearGradient g(QPointF(16, 11), QPointF(16, 29));
        g.setColorAt(0, kLight);
        g.setColorAt(1, alpha(kLight, 110));
        p.setPen(QPen(kAmber, 1.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(g);
        p.drawPolygon(cone);
        p.setPen(QPen(alpha(ink, 230), 1.4));
        p.setBrush(alpha(ink, 150));
        p.drawRoundedRect(QRectF(10, 2.5, 12, 9), 2, 2);
        p.setPen(Qt::NoPen);
        p.setBrush(kLight);
        p.drawEllipse(QRectF(13, 9, 6, 3.5));
    });
}

QIcon buildIcon()
{
    return cached(QStringLiteral("tab:build"), [](QPainter &p, const QColor &) {
        // A yellow hard hat, side on: the dome, its ridge and the brim, each
        // edged in amber so it reads on a light or a dark theme.
        p.setPen(QPen(kAmber, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(kLight);
        QPainterPath dome;
        dome.moveTo(5.5, 22);
        dome.arcTo(QRectF(5.5, 6, 21, 32), 180, -180);
        dome.closeSubpath();
        p.drawPath(dome);
        p.drawRoundedRect(QRectF(13.5, 4.5, 5, 17.5), 2.2, 2.2);   // the ridge
        p.drawRoundedRect(QRectF(1.5, 20.5, 29, 5.5), 2.6, 2.6);   // the brim
    });
}

QIcon showTreeIcon()
{
    return cached(QStringLiteral("tab:showtree"), [](QPainter &p, const QColor &ink) {
        // A show branching into its cues: one node on the left, a spine and
        // three cue nodes, the middle one lit (the cue that's live).
        p.setPen(QPen(ink, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawLine(QPointF(8, 9.5), QPointF(8, 25));
        p.drawLine(QPointF(8, 17), QPointF(15, 17));
        p.drawLine(QPointF(8, 25), QPointF(15, 25));
        p.setBrush(alpha(ink, 60));
        p.drawRoundedRect(QRectF(3, 4, 11, 8), 2, 2);              // the show
        p.drawRoundedRect(QRectF(15.5, 21, 14, 8), 2, 2);          // a cue
        p.setPen(QPen(kAmber, 1.6));
        p.setBrush(kLight);
        p.drawRoundedRect(QRectF(15.5, 13, 14, 8), 2, 2);          // the live cue
    });
}

QIcon runIcon()
{
    return cached(QStringLiteral("tab:run"), [](QPainter &p, const QColor &) {
        // The GO button: green, edged darker so it reads on any theme, with
        // a white play triangle.
        p.setPen(QPen(QColor(24, 110, 52), 1.6));
        p.setBrush(QColor(46, 174, 82));
        p.drawEllipse(QRectF(2.5, 2.5, 27, 27));
        QPolygonF play;
        play << QPointF(12.5, 9) << QPointF(23, 16) << QPointF(12.5, 23);
        p.setPen(QPen(Qt::white, 1.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::white);
        p.drawPolygon(play);
    });
}

QIcon hitIcon()
{
    return cached(QStringLiteral("row:hit"), [](QPainter &p, const QColor &) {
        // A lightning bolt, yellow with an amber edge so it reads on a light
        // or a dark theme: a one-shot strike.
        QPolygonF bolt;
        bolt << QPointF(19.5, 2) << QPointF(7, 18) << QPointF(14, 18) << QPointF(11.5, 30)
             << QPointF(25, 12.5) << QPointF(17.5, 12.5);
        p.setPen(QPen(kAmber, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(kLight);
        p.drawPolygon(bolt);
    });
}

QIcon fadeCurveIcon(int shape)
{
    return cached(QStringLiteral("row:fadeCurve:%1").arg(shape), [shape](QPainter &p, const QColor &ink) {
        // Its two axes, faint: a level over a time, not a slash.
        p.setPen(QPen(alpha(ink, 90), 1.6, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin));
        p.drawPolyline(QPolygonF({ QPointF(3, 3), QPointF(3, 29), QPointF(30, 29) }));
        /* The shape the fade itself follows. Smooth's is taken twice: once is
           a pixel off straight at this size, and the two looked the same. */
        QPainterPath line;
        for (int i = 0; i <= 32; ++i)
        {
            const qreal t = i / 32.0;
            const qreal level = FadeShape::at(shape, shape == FadeShape::SCurve ? FadeShape::at(shape, t) : t);
            const QPointF at(6 + 22 * t, 26 - 21 * level);
            if (i == 0)
                line.moveTo(at);
            else
                line.lineTo(at);
        }
        QPen pen(shape == FadeShape::Inherit ? alpha(ink, 170) : ink, 2.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        if (shape == FadeShape::Inherit)
        {
            pen.setCapStyle(Qt::FlatCap);
            pen.setDashPattern({ 1.6, 1.2 });
        }
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        p.drawPath(line);
    });
}

QIcon swatchIcon(const QColor &color)
{
    return cached(QStringLiteral("swatch:%1").arg(color.name(QColor::HexArgb)),
                  [color](QPainter &p, const QColor &ink) {
        p.setPen(QPen(alpha(ink, 150), 1.5));
        p.setBrush(color);
        p.drawRoundedRect(QRectF(3.5, 3.5, 25, 25), 4, 4);
    });
}

void setClassicView(bool classic)
{
    s_classicView = classic;
}

/* What a Stage Group holds, drawn for its folder: whole units of 2 where it
   can be, so its lines fall on pixels at 16 px. */
static void drawStageThing(QPainter &q, const QString &what)
{
    const QColor colour(250, 250, 245);
    q.setPen(Qt::NoPen);
    q.setBrush(colour);
    if (what == QLatin1String("fountain"))
    {
        QPainterPath flame(QPointF(21, 11));
        flame.cubicTo(QPointF(25, 15), QPointF(25, 18), QPointF(21, 21));
        flame.cubicTo(QPointF(17, 18), QPointF(17, 15), QPointF(21, 11));
        q.fillPath(flame, QColor(255, 170, 60));
        q.drawRect(QRectF(14, 21, 14, 4));
        q.drawRect(QRectF(11, 26, 20, 4));
    }
    else if (what == QLatin1String("truss"))
    {
        // Two chords, the lacing kept between them.
        q.drawRect(QRectF(6, 16, 24, 4));
        q.drawRect(QRectF(6, 26, 24, 4));
        q.save();
        q.setClipRect(QRectF(6, 16, 24, 14));
        q.setPen(QPen(colour, 2.4, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin));
        q.setBrush(Qt::NoBrush);
        q.drawPolyline(QPolygonF() << QPointF(6, 28) << QPointF(12, 18) << QPointF(18, 28)
                                   << QPointF(24, 18) << QPointF(30, 28));
        q.restore();
    }
    else if (what == QLatin1String("tower"))
    {
        for (qreal x : { 16.0, 26.0 })
            q.drawRect(QRectF(x, 10, 4, 21));
        for (qreal y : { 10.0, 18.0, 26.0 })
            q.drawRect(QRectF(16, y, 14, 3));
    }
    else if (what == QLatin1String("boom"))
    {
        // A pole on its foot, two lights out to one side.
        q.drawRect(QRectF(18, 8, 4, 22));
        q.drawRect(QRectF(12, 28, 16, 3));
        for (qreal y : { 10.0, 18.0 })
            q.drawRect(QRectF(22, y, 8, 5));
    }
    else if (what == QLatin1String("scenery"))
    {
        q.drawRect(QRectF(12, 13, 20, 18));
        q.setBrush(QColor(150, 165, 170));
        for (qreal y : { 14.0, 20.0, 26.0 })
            for (qreal x : { 14.0, 23.0 })
                q.drawRect(QRectF(x, y + 1, 7, 3));
    }
    else
    {
        // A riser and its steps, from the side.
        q.drawPolygon(QPolygonF() << QPointF(12, 31) << QPointF(12, 25) << QPointF(18, 25)
                                  << QPointF(18, 19) << QPointF(24, 19) << QPointF(24, 13)
                                  << QPointF(31, 13) << QPointF(31, 31));
    }
}

QIcon stageGroupIcon(const QString &what)
{
    static const QStringList drawn = { QStringLiteral("fountain"), QStringLiteral("truss"),
                                       QStringLiteral("tower"), QStringLiteral("boom"),
                                       QStringLiteral("scenery") };
    const QString key = drawn.contains(what) ? QStringLiteral("stagegroup:") + what
                                             : QStringLiteral("stagegroup");
    return cached(key, [key, what](QPainter &p, const QColor &ink) {
        /* Teal: green is "live" (StateColours), blue "tracked" on a board;
           yellow is a fixture group. What is on it tells them apart too. */
        drawFolderWith(p, key, ink, [&what](QPainter &q) { drawStageThing(q, what); },
                       QColor::fromHsv(182, 217, 179), QColor(25, 40, 45));
    });
}

QIcon fountainIcon()
{
    return cached(QStringLiteral("fountain"), [](QPainter &p, const QColor &) { drawFountain(p); });
}

QIcon kindIcon(FixtureKind kind, bool group)
{
    if (kind == OtherKind)
        return group ? resourceGroupIcon(QStringLiteral("fixturegroup"), QStringLiteral(":/fixture.png"))
                     : QIcon(QStringLiteral(":/fixture.png"));
    const QString key = QStringLiteral("kind:%1:%2").arg(int(kind)).arg(group ? 1 : 0);
    return cached(key, [key, kind, group](QPainter &p, const QColor &ink) {
        if (!group)
        {
            drawKind(p, ink, kind);
            return;
        }
        // A group of them: the kind, on the folder.
        if (drawClassicGroup(p))
            return;
        drawFolderWith(p, key, ink, [&ink, kind](QPainter &q) {
            toFolderFront(q);
            drawKind(q, ink, kind);
        });
    });
}

/*********************************************************************
 * Which icon a thing gets
 *********************************************************************/

QIcon targetIcon(const StageTarget *target)
{
    return target != nullptr && target->isLine() ? lineTargetIcon() : pointTargetIcon();
}

QIcon paletteIcon(Doc *doc, const QLCPalette *palette)
{
    if (palette == nullptr)
        return QIcon();
    switch (palette->type())
    {
        case QLCPalette::Color:
            return swatchIcon(palette->rgbValue());
        case QLCPalette::Dimmer:
            return intensityIcon(intensityPercent(palette));
        case QLCPalette::Shutter:
            return shutterIcon(shutterState(doc, palette));
        case QLCPalette::Strobe:
            return shutterIcon(ShutterStrobe, palette->values().isEmpty() ? -1
                               : qRound(palette->value().toFloat() * 100.0f));
        case QLCPalette::Aim:
        {
            MonitorProperties *mp = doc == nullptr ? nullptr : doc->monitorProperties();
            return targetIcon(mp == nullptr ? nullptr : mp->stageTarget(palette->stageTargetId()));
        }
        default:
            break;
    }
    const QString res = palette->iconResource();
    return res.isEmpty() ? QIcon() : QIcon(res);
}

QIcon fixtureIcon(const Fixture *fixture)
{
    if (fixture == nullptr)
        return QIcon(QStringLiteral(":/fixture.png"));
    /* The LD's own word for what it looks like wins over what is guessed;
       a curtain is a curtain (the plot draws it as its drape); on Auto, its
       closest look when the show shows Auto fixtures so -- one decision
       with the plot and the studio: drawnStageLook(). */
    QIcon icon;
    const Fixture::StageLook look = isAutoCurtain(fixture) ? Fixture::AutoLook
                                                           : drawnStageLook(fixture);
    if (look != Fixture::AutoLook)
        icon = QIcon(Fixture::stageLookIconResource(look));
    else
        icon = unlookedIcon(fixture);
    if (fixture->outputRules() != Fixture::OutputRules())
        icon = outputRulesBadged(icon);
    return behaviourBadged(icon, fixture);
}

QIcon behaviourBadged(const QIcon &base, const Fixture *fixture)
{
    if (fixture == nullptr)
        return base;
    QChar letter;
    QColor fill;
    switch (FixtureRest::behaviour(fixture))
    {
        case Fixture::MachineryBehaviour:
            // A curtain's own icon says it already.
            if (!Scenery::isCurtainFixture(fixture))
            {
                letter = QLatin1Char('M');
                fill = QColor(110, 110, 130);
            }
            break;
        case Fixture::OneShotBehaviour:   letter = QLatin1Char('1'); fill = QColor(140, 70, 170); break;
        case Fixture::SwitchBehaviour:    letter = QLatin1Char('S'); fill = QColor(40, 140, 80); break;
        case Fixture::HazardBurstBehaviour:
        case Fixture::HazardRunningBehaviour:
            // A hazer or fogger too: its icon says what it is, the H that
            // it stays off until the spotter lets it fire (053p review).
            letter = QLatin1Char('H');
            fill = kHazardFill;
            break;
        case Fixture::LightBehaviour:
        default: break;
    }
    const Doc *doc = qobject_cast<const Doc *>(fixture->parent());
    const bool parked = doc != nullptr && doc->programmer() != nullptr
                        && doc->programmer()->isFixtureParked(fixture->id());
    if (letter.isNull() && !parked)
        return base;
    return QIcon(new LetterBadgeEngine(base, letter, fill, parked));
}

void paintHazardMark(QPainter *painter, const QRectF &box)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    LetterBadgeEngine::badge(painter, box, QLatin1Char('H'), kHazardFill);
    painter->restore();
}

QIcon autoLookIcon(const Fixture *fixture)
{
    if (fixture == nullptr)
        return QIcon();
    if (!Scenery::isCurtainByDefinition(fixture) && fixture->autoStageLook() != Fixture::AutoLook)
        return QIcon(Fixture::stageLookIconResource(fixture->autoStageLook()));
    return unlookedIcon(fixture);
}

QIcon curtainIcon(bool group)
{
    const QString res = QStringLiteral(":/curtain.png");
    return group ? resourceGroupIcon(QStringLiteral("curtaingroup"), res) : QIcon(res);
}

QIcon outputRulesBadged(const QIcon &base)
{
    return QIcon(new BadgedIconEngine(base));
}

QIcon groupIcon(Doc *doc, const FixtureGroup *group)
{
    if (doc == nullptr || group == nullptr)
        return kindIcon(OtherKind, true);
    return fixturesIcon(doc, group->fixtureList());
}

Fixture::StageLook groupStageLook(Doc *doc, const FixtureGroup *group)
{
    if (doc == nullptr || group == nullptr)
        return Fixture::AutoLook;
    return sharedStageLook(doc, group->fixtureList());
}

QIcon lookGroupIcon(Fixture::StageLook look)
{
    const QString res = Fixture::stageLookIconResource(look);
    if (res.isEmpty())
        return kindIcon(OtherKind, true);
    return resourceGroupIcon(QStringLiteral("lookgroup:%1").arg(int(look)), res);
}

QIcon targetsIcon(Doc *doc, const QList<quint32> &groups, const QList<quint32> &fixtures)
{
    if (doc == nullptr)
        return kindIcon(OtherKind, true);
    if (groups.isEmpty() && fixtures.size() == 1)
        return fixtureIcon(doc->fixture(fixtures.first()));
    QList<quint32> all;
    QSet<quint32> seen;
    auto add = [&all, &seen](quint32 fid) {
        if (!seen.contains(fid))
        {
            seen.insert(fid);
            all << fid;
        }
    };
    for (quint32 fid : fixtures)
        add(fid);
    for (quint32 gid : groups)
        if (const FixtureGroup *g = doc->fixtureGroup(gid))
            for (quint32 fid : g->fixtureList())
                add(fid);
    /* One group (or what comes to the same fixtures): exactly its icon in
       every other list. Several things: as a group of all of them. */
    return fixturesIcon(doc, all);
}

QIcon signatureIcon(Doc *doc, const QString &signature)
{
    if (doc == nullptr)
        return kindIcon(OtherKind, true);
    QList<quint32> groups, fixtures;
    for (const QString &part : signature.split(QLatin1Char('|')))
    {
        const QString ids = part.mid(2);
        if (part.startsWith(QLatin1String("x:")))
        {
            const Function *f = doc->function(ids.toUInt());
            return f != nullptr ? f->getIcon() : QIcon();
        }
        if (part.startsWith(QLatin1String("g:")))
            groups += ShowTree::stringToIds(ids);
        else if (part.startsWith(QLatin1String("f:")))
            fixtures += ShowTree::stringToIds(ids);
        else if (part.startsWith(QLatin1String("s:")) && doc->showTree() != nullptr)
            for (quint32 id : ShowTree::stringToIds(ids))
                if (const ShowTree::GroupSet *gs = doc->showTree()->groupSet(id))
                {
                    groups += gs->groups;
                    fixtures += gs->fixtures;
                }
    }
    return targetsIcon(doc, groups, fixtures);
}

} // namespace ItemIcons
