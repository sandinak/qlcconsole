/*
  Q Light Controller Plus
  monitorfixtureitem.cpp

  Copyright (C) Massimo Callegari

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

#include <QGraphicsSceneMouseEvent>
#include <QGraphicsSceneHoverEvent>
#include <QGraphicsEllipseItem>
#include <QGraphicsRectItem>
#include <QApplication>
#include <QPainter>
#include <QPainterPath>
#include <QFontMetrics>
#include <QRadialGradient>
#include <QPolygonF>
#include <qmath.h>
#include <QCursor>
#include <QDebug>
#include <QTimer>

#include <QGraphicsSceneContextMenuEvent>
#include <QMenu>

#include <QPixmap>

#include <QtMath>
#include "headlayout.h"
#include "apputil.h"
#include "pickmark.h"
#include "monitorfixtureitem.h"
#include "monitorgraphicsview.h"
#include "outputrulekeeper.h"
#include "fixturevisualtraits.h"
#include "uprighttext.h"
#include "lengthinputdialog.h"
#include "measurementunits.h"
#include "contextmenus.h"
#include <QGraphicsScene>
#include "monitor.h"
#include "whyonpanel.h"

// Returns a 16×16 open-hand cursor — much smaller than the macOS system hand.
static QCursor smallOpenHandCursor()
{
    QPixmap pm(16, 16);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    const QColor fg(255, 255, 255, 230);
    const QColor bg(0, 0, 0, 200);
    auto finger = [&](int x, int y, int w, int h) {
        p.setPen(QPen(bg, 1));
        p.setBrush(fg);
        p.drawRoundedRect(x, y, w, h, 1, 1);
    };
    finger(2, 2, 2, 6);   // index
    finger(5, 0, 2, 7);   // middle (tallest) — hotspot here
    finger(8, 1, 2, 6);   // ring
    finger(11, 2, 2, 5);  // pinky
    finger(0, 7, 2, 5);   // thumb
    p.setPen(QPen(bg, 1));
    p.setBrush(fg);
    p.drawRoundedRect(0, 8, 13, 6, 2, 2); // palm
    p.end();
    return QCursor(pm, 5, 0); // hotspot = tip of middle finger
}
#include "monitorproperties.h"
#include "rigowner.h"
#include "qlcfixturemode.h"
#include "aimsolver.h"
#include "qlcfixturehead.h"
#include "qlcfixturemode.h"
#include "qlcphysical.h"
#include "qlccapability.h"
#include "fixture.h"
#include "qlcfixturedef.h"
#include "truss.h"
#include "doc.h"
#include "showembedding.h"
#include "programmercontroller.h"

#define MOVEMENT_THICKNESS    3
#define STROBE_PERIOD kStrobeHalfPeriodMs // 0.5s, shared with the Rig Overview (fixturevisualtraits.h)

// A fixture with more heads than this is drawn as tiled rectangles (pixel
// array, e.g. RGB tape) rather than round heads, for tight density.
#define DENSE_HEAD_THRESHOLD 16

// Geometry helpers: m_item/m_back are QGraphicsEllipseItem OR QGraphicsRectItem
// (both QAbstractGraphicsShapeItem), so setRect/rect() must dispatch on type.
static void setShapeRect(QAbstractGraphicsShapeItem *s, const QRectF &r)
{
    if (QGraphicsEllipseItem *e = qgraphicsitem_cast<QGraphicsEllipseItem*>(s))
        e->setRect(r);
    else if (QGraphicsRectItem *re = qgraphicsitem_cast<QGraphicsRectItem*>(s))
        re->setRect(r);
}

static QRectF shapeRect(QAbstractGraphicsShapeItem *s)
{
    if (QGraphicsEllipseItem *e = qgraphicsitem_cast<QGraphicsEllipseItem*>(s))
        return e->rect();
    if (QGraphicsRectItem *re = qgraphicsitem_cast<QGraphicsRectItem*>(s))
        return re->rect();
    return QRectF();
}

/* A stage look's lens hint (stageLookLensHint()): translucent dark marks
   over the head, so a lens of one colour still reads as a gobo, a grid of
   LEDs or two strobe cells. The head's colour and level show through. */
class LensHintGraphic final : public QGraphicsItem
{
public:
    explicit LensHintGraphic(QGraphicsItem *parent) : QGraphicsItem(parent)
    {
        setAcceptedMouseButtons(Qt::NoButton);
    }
    QPainterPath path;
    int alpha = 90;
    void setPath(const QPainterPath &p) { prepareGeometryChange(); path = p; }
    QRectF boundingRect() const override { return path.boundingRect().adjusted(-1, -1, 1, 1); }
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *, QWidget *) override
    {
        if (path.isEmpty())
            return;
        painter->setPen(QPen(QColor(0, 0, 0, 150), 0));
        painter->setBrush(QColor(0, 0, 0, alpha));
        painter->drawPath(path);
    }
};

/* A mover's colour ring: a band of segments just inside its head's
   outline, over the head (the lens shows through the middle). */
class ColourRingGraphic final : public QGraphicsItem
{
public:
    explicit ColourRingGraphic(QGraphicsItem *parent) : QGraphicsItem(parent) {}
    QRectF rect;
    QVector<QColor> segments;
    void setRect(const QRectF &r) { prepareGeometryChange(); rect = r; }
    QRectF boundingRect() const override { return rect.adjusted(-2, -2, 2, 2); }
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *, QWidget *) override
    {
        if (rect.isEmpty() || segments.isEmpty())
            return;
        const qreal w = qMax(1.2, qMin(rect.width(), rect.height()) * 0.16);
        const QRectF band = rect.adjusted(w / 2, w / 2, -w / 2, -w / 2);
        const int n = segments.size();
        const int span = 5760 / n;
        for (int i = 0; i < n; ++i)
        {
            const QColor c = segments.at(i);
            const QColor draw = (c.isValid() && c.value() >= 16) ? c : QColor(46, 46, 50);
            QPen pen(draw, w);
            pen.setCapStyle(Qt::FlatCap);
            painter->setPen(pen);
            painter->setBrush(Qt::NoBrush);
            // A hair short of a full segment: the gaps read as separate LEDs.
            painter->drawArc(band, 90 * 16 - i * span, -(span - qMin(span / 4, 40)));
        }
    }
};

MonitorFixtureItem::MonitorFixtureItem(Doc *doc, quint32 fid)
    : m_doc(doc)
    , m_fid(fid)
    , m_gelColor(QColor())
    , m_snapDivisions(0)
    , m_snapCellPixels(0)
    , m_snapXOffset(0)
    , m_snapYOffset(0)
    , m_labelVisibility(false)
{
    Q_ASSERT(doc != NULL);

    setCursor(smallOpenHandCursor());
    setAcceptHoverEvents(true);         // the facing arrow's head shows its own cursor
    setFlag(QGraphicsItem::ItemIsMovable, true);
    setFlag(QGraphicsItem::ItemIsSelectable, true);
    setFlag(QGraphicsItem::ItemSendsGeometryChanges, true);

    Fixture *fxi = m_doc->fixture(fid);
    Q_ASSERT(fxi != NULL);

    m_name = fxi->name();
    setToolTip(baseToolTip());

    m_font = qApp->font();
    m_font.setPixelSize(8);

    makeHeads(fxi);
    slotUpdateValues();
    connect(fxi, SIGNAL(valuesChanged()), this, SLOT(slotValuesChanged()));
}

bool MonitorFixtureItem::headsAreOf(const Fixture *fxi) const
{
    return fxi->fixtureMode() == m_headsMode && int(fxi->channels()) == m_headsChannels
           && fxi->heads() == m_headsOfMode;
}

bool MonitorFixtureItem::followMode()
{
    Fixture *fxi = m_doc->fixture(m_fid);
    if (fxi == NULL || headsAreOf(fxi))
        return false;
    prepareGeometryChange();
    dropHeads();
    makeHeads(fxi);
    slotUpdateValues();
    return true;
}

void MonitorFixtureItem::makeHeads(Fixture *fxi)
{
    m_headsMode = fxi->fixtureMode();
    m_headsChannels = int(fxi->channels());
    m_headsOfMode = fxi->heads();
    m_traits = classifyFixture(fxi);
    m_hasPan = false;

    // Dense fixtures (RGB tape / pixel arrays) draw heads as tiled rectangles
    // so the colour packs with no gaps; sparse fixtures keep round heads.
    const bool denseHeads = fxi->heads() > DENSE_HEAD_THRESHOLD;
    m_denseHeads = denseHeads;
    // A square lens (a square wash, a staff, a bar...) draws square heads.
    const bool rectHeads = denseHeads || stageLookSquareLens(m_traits.look);

    for (int i = 0; i < fxi->heads(); i++)
    {
        // A colour ring of its own is drawn round the mover's head, not as
        // a head beside it.
        if (i == m_traits.ringHead && fxi->heads() > 1)
            continue;
        FixtureHead *fxiItem = new FixtureHead;
        fxiItem->m_index = i;
        fxiItem->m_item = rectHeads
            ? static_cast<QAbstractGraphicsShapeItem*>(new QGraphicsRectItem(this))
            : static_cast<QAbstractGraphicsShapeItem*>(new QGraphicsEllipseItem(this));
        // Width 0 = cosmetic: the outline stays 1px at any zoom so it doesn't
        // grow and wash out the head's colour fill when zoomed in.
        fxiItem->m_item->setPen(QPen(Qt::white, 0));
        fxiItem->m_item->setBrush(QBrush(Qt::black));

        QLCFixtureHead head = fxi->head(i);
        foreach (quint32 rgbComp, head.rgbChannels())
        {
            fxiItem->m_rgb.append(rgbComp);
            //qDebug() << "Add RGB comp at address:" << rgbComp;
        }
        // White/Amber emitters aren't part of rgbChannels(); cache them so the
        // rendered colour reflects them (an RGBW fixture blasting white should
        // read white, not black).
        foreach (quint32 chIdx, head.channels())
        {
            const QLCChannel *ch = (fxi->fixtureMode() != NULL)
                ? fxi->fixtureMode()->channel(chIdx) : NULL;
            if (ch == NULL)
                continue;
            if (ch->colour() == QLCChannel::White)
                fxiItem->m_white.append(chIdx);
            else if (ch->colour() == QLCChannel::Amber)
                fxiItem->m_amber.append(chIdx);
        }
        foreach (quint32 cmyComp, head.cmyChannels())
        {
            fxiItem->m_cmy.append(cmyComp);
            //qDebug() << "Add CMY comp at address:" << cmyComp;
        }

        fxiItem->m_dimmer = head.channelNumber(QLCChannel::Intensity, QLCChannel::MSB);
        // Only treat White as the master dimmer for fixtures with NO RGB. On an
        // RGBW fixture (e.g. Betopper LM70) White is a colour emitter already
        // folded into computeColor(); using it as the alpha/dimmer makes any
        // saturated non-white colour (white=0, e.g. pure blue) go invisible.
        if (fxiItem->m_dimmer == QLCChannel::invalid() && fxiItem->m_rgb.isEmpty())
            fxiItem->m_dimmer = head.channelNumber(QLCChannel::White, QLCChannel::MSB);
        fxiItem->m_dimmerCeiling = 255;
        if (fxiItem->m_dimmer != QLCChannel::invalid())
        {
            const QLCChannel *dch = fxi->channel(fxiItem->m_dimmer);
            if (dch != NULL)
                fxiItem->m_dimmerCeiling = dch->dimmerCeiling();
            qDebug() << "Set dimmer to:" << fxiItem->m_dimmer;
        }

        fxiItem->m_masterDimmer = fxi->masterIntensityChannel();
        fxiItem->m_masterDimmerCeiling = 255;
        if (fxiItem->m_masterDimmer != QLCChannel::invalid())
        {
            const QLCChannel *mch = fxi->channel(fxiItem->m_masterDimmer);
            if (mch != NULL)
                fxiItem->m_masterDimmerCeiling = mch->dimmerCeiling();
            qDebug() << "Set master dimmer to:" << fxiItem->m_masterDimmer;
        }

        if ((fxiItem->m_dimmer != QLCChannel::invalid()) || (fxiItem->m_masterDimmer != QLCChannel::invalid()))
        {
            fxiItem->m_back = rectHeads
                ? static_cast<QAbstractGraphicsShapeItem*>(new QGraphicsRectItem(this))
                : static_cast<QAbstractGraphicsShapeItem*>(new QGraphicsEllipseItem(this));
            fxiItem->m_back->setPen(QPen(Qt::white, 0)); // cosmetic (1px at any zoom)
            fxiItem->m_back->setBrush(QBrush(Qt::black));
        }
        else
        {
            fxiItem->m_back = NULL;
        }

        fxiItem->m_panChannel = head.channelNumber(QLCChannel::Pan, QLCChannel::MSB);
        if (fxiItem->m_panChannel != QLCChannel::invalid())
        {
            m_hasPan = true; // moving head: gets a facing arrow / Alt-drag rotate
            // retrieve the PAN max degrees from the fixture mode
            fxiItem->m_panMaxDegrees = 360; // fallback. Very unprecise
            QLCFixtureMode *mode = fxi->fixtureMode();
            if (mode != NULL)
            {
                const double pm = fxi->effectiveBeam().panMax;
                if (pm > 0)
                    fxiItem->m_panMaxDegrees = pm;
                Fixture::positionBand(mode->channel(fxiItem->m_panChannel),
                                      fxiItem->m_panBandLo, fxiItem->m_panBandHi);
            }
            fxiItem->m_panDegrees = 0;
            qDebug() << "Pan channel on" << fxiItem->m_panChannel << "max degrees:" << fxiItem->m_panMaxDegrees;
        }

        fxiItem->m_tiltChannel = head.channelNumber(QLCChannel::Tilt, QLCChannel::MSB);
        if (fxiItem->m_tiltChannel != QLCChannel::invalid())
        {
            // retrieve the TILT max degrees from the fixture mode
            fxiItem->m_tiltMaxDegrees = 270; // fallback. Very unprecise
            QLCFixtureMode *mode = fxi->fixtureMode();
            if (mode != NULL)
            {
                const double tm = fxi->effectiveBeam().tiltMax;
                if (tm > 0)
                    fxiItem->m_tiltMaxDegrees = tm;
                Fixture::positionBand(mode->channel(fxiItem->m_tiltChannel),
                                      fxiItem->m_tiltBandLo, fxiItem->m_tiltBandHi);
            }
            fxiItem->m_tiltDegrees = 0;
            qDebug() << "Tilt channel on" << fxiItem->m_tiltChannel << "max degrees:" << fxiItem->m_tiltMaxDegrees;
        }

        QLCFixtureMode *mode = fxi->fixtureMode();
        if (mode != NULL)
        {
            foreach (quint32 wheel, head.colorWheels())
            {
               if (int(wheel) == m_traits.ringChannel)
                   continue;            // the ring, not the beam's colour
               QList<QColor> values;
               QLCChannel *ch = mode->channel(wheel);
               if (ch == NULL)
                   continue;
               if (fxiItem->m_rgb.isEmpty() && !fxiItem->m_cmy.isEmpty() && !isColourSlotChannel(ch))
                   continue;            // a CMY head's flag, not a slot

               bool containsColor = false;
               for (quint32 v = 0; v < 256; ++v)
               {
                   QLCCapability *cap = ch->searchCapability(v);
                   QColor c;
                   if (cap != NULL)
                   {
                       // Prefer an explicit resource colour; otherwise derive
                       // it from the capability name (e.g. "Blue", "Red").
                       c = cap->resource(0).value<QColor>();
                       if (c.isValid() == false)
                       {
                           const QColor named(cap->name().trimmed());
                           if (named.isValid())
                               c = named;
                       }
                   }
                   values << c;
                   if (c.isValid())
                       containsColor = true;
               }

               if (containsColor)
               {
                   fxiItem->m_colorValues[wheel] = values;
                   fxiItem->m_colorWheels << wheel;
               }
            }

            foreach (quint32 shutter, head.shutterChannels())
            {
               QList<FixtureHead::ShutterState> values;
               QLCChannel *ch = mode->channel(shutter);
               if (ch == NULL)
                   continue;

               bool containsShutter = false;

               switch (ch->preset())
               {
                   case QLCChannel::ShutterStrobeFastSlow:
                   case QLCChannel::ShutterStrobeSlowFast:
                   {
                       // handle case when the channel has only one capability 0-255 strobe:
                       // make 0 Open to avoid blinking
                       values << FixtureHead::Open;
                       for (int v = 1; v < 256; v++)
                           values << FixtureHead::Strobe;
                       containsShutter = true;
                   }
                   break;
                   case QLCChannel::Custom:
                   {
                       // A value the definition says nothing about: open.
                       values = QList<FixtureHead::ShutterState>(256, FixtureHead::Open);
                       foreach (QLCCapability *cap, ch->capabilities())
                       {
                           for (int v = cap->min(); v <= cap->max(); v++)
                           {
                               switch (cap->preset())
                               {
                                   case QLCCapability::Custom:
                                   break;
                                   case QLCCapability::ShutterOpen:
                                       containsShutter = true;
                                   break;
                                   case QLCCapability::ShutterClose:
                                       values[v] = FixtureHead::Closed;
                                       containsShutter = true;
                                   break;
                                   default:
                                       values[v] = FixtureHead::Strobe;
                                       containsShutter = true;
                                   break;
                               }
                           }
                       }
                   }
                   break;
                   default:
                   break;
               }

               if (containsShutter)
               {
                   fxiItem->m_shutterValues[shutter] = values;
                   fxiItem->m_shutterChannels << shutter;
               }
            }
        }

        if (!fxiItem->m_shutterChannels.isEmpty())
        {
            fxiItem->m_strobeTimer = new QTimer(this);
            connect(fxiItem->m_strobeTimer, SIGNAL(timeout()), this, SLOT(slotStrobeTimer()));
        }
        else
        {
            fxiItem->m_strobeTimer = 0;
        }

        m_heads.append(fxiItem);
    }

    // Seed the facing arrow from the stored rig facing (panZeroDir).
    if (m_hasPan && m_doc->monitorProperties() != NULL)
        m_facingDeg = m_doc->monitorProperties()->fixtureRigProps(m_fid).panZeroDir;

    if (m_traits.ringChannel >= 0 && !m_heads.isEmpty())
    {
        m_ringItem = new ColourRingGraphic(this);
        m_ringItem->setZValue(3);
        m_ringItem->segments.fill(QColor(Qt::black), 12);
        m_ringClock.start();
        m_ringTimer = new QTimer(this);
        m_ringTimer->setInterval(125);      // a chase steps four times a second
        connect(m_ringTimer, SIGNAL(timeout()), this, SLOT(slotUpdateValues()));
    }
}

void MonitorFixtureItem::dropHeads()
{
    foreach (FixtureHead *head, m_heads)
    {
        delete head->m_strobeTimer;
        delete head->m_back;
        delete head->m_item;
        delete head;
    }
    m_heads.clear();
    delete m_ringTimer;
    m_ringTimer = nullptr;
    delete m_ringItem;
    m_ringItem = nullptr;
}

/* A head shape of the other kind (round <-> square), with everything the
   old one had; the old one is deleted. */
static QAbstractGraphicsShapeItem *reshapeHead(QAbstractGraphicsShapeItem *old, bool rect,
                                               QGraphicsItem *parent)
{
    if (old == nullptr)
        return nullptr;
    const bool isRect = qgraphicsitem_cast<QGraphicsRectItem *>(old) != nullptr;
    if (isRect == rect)
        return old;
    QAbstractGraphicsShapeItem *now = rect
        ? static_cast<QAbstractGraphicsShapeItem *>(new QGraphicsRectItem(parent))
        : static_cast<QAbstractGraphicsShapeItem *>(new QGraphicsEllipseItem(parent));
    now->setPen(old->pen());
    now->setBrush(old->brush());
    now->setZValue(old->zValue());
    now->setVisible(old->isVisible());
    now->setOpacity(old->opacity());
    setShapeRect(now, shapeRect(old));
    delete old;
    return now;
}

void MonitorFixtureItem::refreshStageLook()
{
    Fixture *fxi = m_doc->fixture(m_fid);
    if (fxi == NULL || drawnStageLook(fxi) == m_traits.look)
        return;
    m_traits = classifyFixture(fxi);
    const bool rectHeads = m_denseHeads || stageLookSquareLens(m_traits.look);
    foreach (FixtureHead *h, m_heads)
    {
        h->m_item = reshapeHead(h->m_item, rectHeads, this);
        h->m_back = reshapeHead(h->m_back, rectHeads, this);
    }
    if (m_width > 0 && m_height > 0)
        setSize(QSize(m_width, m_height));       // re-lays the heads in its lens
    slotUpdateValues();
    update();
}

void MonitorFixtureItem::updateLensHint()
{
    QPainterPath hint;
    if (!m_heads.isEmpty() && !m_denseHeads && m_traits.look != Fixture::AutoLook)
        hint = stageLookLensHint(m_traits.look, shapeRect(m_heads.first()->m_item));
    if (hint.isEmpty())
    {
        delete m_hintItem;
        m_hintItem = nullptr;
        return;
    }
    if (m_hintItem == nullptr)
    {
        m_hintItem = new LensHintGraphic(this);
        m_hintItem->setZValue(2.5);             // over the head, under a ring
    }
    m_hintItem->alpha = stageLookLensHintAlpha(m_traits.look);
    m_hintItem->setPath(hint);
}

QPainterPath MonitorFixtureItem::lensHintPath() const
{
    return m_hintItem != nullptr ? m_hintItem->path : QPainterPath();
}

QVector<QColor> MonitorFixtureItem::ringSegments() const
{
    return m_ringItem != nullptr ? m_ringItem->segments : QVector<QColor>();
}

MonitorFixtureItem::~MonitorFixtureItem()
{
    if (m_fid != Fixture::invalidId())
    {
        Fixture* fxi = m_doc->fixture(m_fid);
        if (fxi != NULL)
            disconnect(fxi, SIGNAL(valuesChanged()), this, SLOT(slotValuesChanged()));
    }

    dropHeads();
}

void MonitorFixtureItem::setSize(QSize size)
{
    prepareGeometryChange();
    m_width = size.width();
    m_height = size.height();

    if (m_width <= 0 || m_height <= 0 || m_heads.isEmpty())
        return;

    /* A stage look says where its light comes out -- the front of a
       followspot's barrel, the length of a staff: its heads go there. */
    const QRectF lens = stageLookLensRect(m_traits.look, QRectF(0, 0, m_width, m_height),
                                          m_elevationView);
    const QRectF area = lens.isValid() && lens.width() >= 1.0 && lens.height() >= 1.0
                        ? lens : QRectF(0, 0, m_width, m_height);
    int headsWidth = qMax(1, qRound(area.width()));
    int headsHeight = qMax(1, qRound(area.height()));

    const int n = m_heads.count();
    int columns = 0, rows = 0;

    /* The model's LED map, when the show or the library has one (the LED
       Layout editor): its grid, and each head in its cell -- an XL-450's
       white heads are its 2nd and 4th rows, not the last two. */
    QVector<QPoint> mapped;
    if (Fixture *fxi = m_doc->fixture(m_fid))
    {
        MonitorProperties *props = m_doc->monitorProperties();
        if (n > 1 && props != nullptr && props->hasHeadLayout(fxi))
        {
            const HeadLayout map = props->headLayoutFor(fxi);
            if (map.isValid() && map.cells.size() >= fxi->heads())
            {
                columns = map.size.width();
                rows = map.size.height();
                mapped = map.cells;
            }
        }
    }
    /* Else the fixture definition may DECLARE its pixel layout (the Physical tab's
       "Layout (Columns x Rows)" -- an XL-450 says 15 x 5). That is the real
       arrangement of the LEDs in the housing, so honour it rather than
       re-deriving a guess: the guess below infers a grid from head count and
       aspect ratio, which for a 15x5 matrix produced the wrong number of rows
       and drew a fixture that looks nothing like the actual product.
       Only trust it when it can actually hold the heads this mode has --
       layoutSize() defaults to 1x1 and some definitions declare a layout for a
       different mode's head count. */
    if (Fixture *fxi = (columns == 0) ? m_doc->fixture(m_fid) : nullptr)
    {
        if (const QLCFixtureMode *mode = fxi->fixtureMode())
        {
            const QSize declared = HeadLayout::declaredGrid(mode);
            if (declared.isValid() && declared.width() * declared.height() >= n)
            {
                columns = declared.width();
                rows    = declared.height();
            }
        }
    }

    // No usable declaration: choose the head grid from the HEAD COUNT and the
    // fixture's ASPECT RATIO, not from the pixel area (stable at any size, no
    // degenerate wrapping).
    //  - clearly elongated fixtures (tape / battens / pixel bars) -> a single
    //    line: one row when wide, one column when tall;
    //  - otherwise a grid matching the shape (cols ~ sqrt(N*AR)).
    if (columns == 0)
    {
        const double aspect = double(headsWidth) / double(headsHeight); // w/h
        const double kLineAspect = 3.0; // beyond this, treat as a single strip
        if (aspect >= kLineAspect)        { columns = n; rows = 1; }     // wide strip
        else if (aspect <= 1.0 / kLineAspect) { columns = 1; rows = n; } // tall strip
        else
        {
            columns = qRound(sqrt(double(n) * aspect));
            if (columns < 1)
                columns = 1;
            if (columns > n)
                columns = n;
            rows = (n + columns - 1) / columns; // ceil(n/columns)
        }
    }

    if (rows < 1)
        rows = 1;
    if (columns < 1)
        columns = 1;

    // Floating-point division: when columns/rows exceed the pixel size (dense
    // strip), integer division would give 0-size cells (invisible at any zoom).
    double cellWidth = area.width() / columns;
    double cellHeight = area.height() / rows;
    double headDiam = (cellWidth < cellHeight) ? cellWidth : cellHeight;

    // Dense fixtures (many heads, or tiny cells — e.g. RGB tape/pixel strips)
    // pack badly as centred circles with gaps. Tile the cell instead so the
    // colour fills the space, like pixels.
    const bool dense = (m_heads.count() > 16) || (headDiam < 8.0);

    for (int index = 0; index < m_heads.size(); index++)
    {
        int i = index / columns, j = index % columns;
        if (!mapped.isEmpty())
        {
            const QPoint cell = mapped.value(m_heads.at(index)->m_index, QPoint(-1, -1));
            if (cell.x() < 0 || cell.y() < 0 || cell.x() >= columns || cell.y() >= rows)
                continue;
            i = cell.y();
            j = cell.x();
        }
        if (i < rows)
        {
            {
                const double cellLeft = area.left() + j * cellWidth;
                const double cellTop  = area.top() + i * cellHeight;

                FixtureHead * h = m_heads.at(index);
                QAbstractGraphicsShapeItem *head = h->m_item;
                if (dense || (n == 1 && area != QRectF(0, 0, m_width, m_height)))
                {
                    // Fill the whole cell (no centring gap) so heads tile --
                    // or, one head, the look's whole lens.
                    setShapeRect(head, QRectF(cellLeft, cellTop, cellWidth, cellHeight));
                }
                else
                {
                    setShapeRect(head, QRectF(cellLeft + (cellWidth - headDiam) / 2,
                                              cellTop  + (cellHeight - headDiam) / 2,
                                              headDiam, headDiam));
                }

                if (h->m_panChannel != QLCChannel::invalid())
                    setShapeRect(head, shapeRect(head).adjusted(MOVEMENT_THICKNESS + 1, MOVEMENT_THICKNESS + 1,
                                                                -MOVEMENT_THICKNESS - 1, -MOVEMENT_THICKNESS - 1));
                if (h->m_tiltChannel != QLCChannel::invalid())
                    setShapeRect(head, shapeRect(head).adjusted(MOVEMENT_THICKNESS + 1, MOVEMENT_THICKNESS + 1,
                                                                -MOVEMENT_THICKNESS - 1, -MOVEMENT_THICKNESS - 1));

                head->setZValue(2);
                if (index == 0 && m_ringItem != nullptr)
                    m_ringItem->setRect(shapeRect(head));
                QAbstractGraphicsShapeItem *back = m_heads.at(index)->m_back;
                if (back != NULL)
                {
                    setShapeRect(back, shapeRect(head));
                    back->setZValue(1);
                }
            }
        }
    }

    updateLensHint();

    refreshLabel();

    setTransformOriginPoint(m_width / 2, m_height / 2);
    update();
}

void MonitorFixtureItem::refreshName()
{
    /* The name was read once, when the item was made: renamed anywhere else
       (the edit dialog, Layers, the Fixture Manager) the plot kept the old
       label and tooltip. */
    Fixture *fxi = m_doc->fixture(m_fid);
    if (fxi == NULL)
        return;
    if (fxi->name() != m_name)
    {
        prepareGeometryChange();
        m_name = fxi->name();
        setToolTip(baseToolTip());
    }
    refreshLabel();
}

void MonitorFixtureItem::labelTexts(Doc *doc, quint32 fid, int fields, QString *above, QString *below)
{
    QStringList ids, words;
    Fixture *fx = doc != nullptr ? doc->fixture(fid) : nullptr;
    MonitorProperties *props = doc != nullptr ? doc->monitorProperties() : nullptr;
    if (fx != nullptr && props != nullptr)
    {
        if ((fields & MonitorProperties::LabelUnit) && props->fixtureUnit(fid) > 0)
            ids << QObject::tr("U%1").arg(props->fixtureUnit(fid));
        if ((fields & MonitorProperties::LabelChannel) && props->fixtureChannel(fid) > 0)
            ids << QObject::tr("Ch %1").arg(props->fixtureChannel(fid));
        if (fields & MonitorProperties::LabelAddress)
            ids << (fx->isPatched() ? QStringLiteral("%1.%2").arg(fx->universe() + 1).arg(fx->address() + 1)
                                    : QObject::tr("unpatched"));
        if (fields & MonitorProperties::LabelName)
            words << fx->name();
        if ((fields & MonitorProperties::LabelPurpose) && !props->fixturePurpose(fid).isEmpty())
            words << props->fixturePurpose(fid);
        if (fields & MonitorProperties::LabelGel)
        {
            const QColor gel = props->fixtureGelColor(fid, 0, 0);
            if (gel.isValid())
                words << QObject::tr("Gel %1").arg(gel.name().toUpper());
        }
        if ((fields & MonitorProperties::LabelMode) && fx->fixtureMode() != nullptr)
            words << fx->fixtureMode()->name();
        if (fields & MonitorProperties::LabelOwner)
            words << RigOwner::displayName(RigOwner::effective(doc, fid));
    }
    if (above != nullptr)
        *above = ids.join(QStringLiteral(" · "));
    if (below != nullptr)
        *below = words.join(QLatin1Char('\n'));
}

void MonitorFixtureItem::refreshLabel()
{
    const int fields = m_doc->monitorProperties()->labelFields();
    QString above, below;
    labelTexts(m_doc, m_fid, fields, &above, &below);
    // The icon-less rule from before: a fixture the doc lost keeps its name.
    if (below.isEmpty() && above.isEmpty() && (fields & MonitorProperties::LabelName))
        below = m_name;
    QFontMetrics fm(m_font);
    // Below: each field on its own lines, broken only between words.
    const QStringList laid = below.isEmpty() ? QStringList() : labelLines(below, fm, int(m_width) + 20);
    const QString belowDrawn = laid.join(QLatin1Char('\n'));
    const QRect belowRect = belowDrawn.isEmpty() ? QRect()
        : fm.boundingRect(QRect(-10, m_height + 2, m_width + 20, 30), Qt::AlignHCenter, belowDrawn);
    // Above: the box's bottom edge sits just over the icon.
    QRect aboveRect;
    if (!above.isEmpty())
    {
        // One line, never broken in the middle of "Ch 101": centred on the icon.
        aboveRect = fm.boundingRect(QRect(-200, 0, int(m_width) + 400, 30), Qt::AlignHCenter, above);
        aboveRect.moveCenter(QPoint(int(m_width) / 2, aboveRect.center().y()));
        aboveRect.moveBottom(-3);
    }
    if (belowRect == m_labelRect && aboveRect == m_labelRectAbove && below == m_labelTextBelow
        && above == m_labelTextAbove && laid == m_labelLinesBelow)
        return;
    prepareGeometryChange();
    m_labelTextBelow = below;
    m_labelLinesBelow = laid;
    m_labelTextAbove = above;
    m_labelRect = belowRect;
    m_labelRectAbove = aboveRect;
    // Laid out here, once: a frame only draws them.
    auto prep = [this](QStaticText &st, const QRect &box, const QString &text, QTextOption::WrapMode wrap) {
        st.setText(text);
        st.setTextFormat(Qt::PlainText);
        st.setPerformanceHint(QStaticText::AggressiveCaching);
        QTextOption opt(Qt::AlignHCenter);
        opt.setWrapMode(wrap);
        st.setTextOption(opt);
        st.setTextWidth(box.width());
        st.prepare(QTransform(), m_font);
    };
    prep(m_labelStaticBelow, belowRect, belowDrawn, QTextOption::NoWrap);
    prep(m_labelStaticAbove, aboveRect, above, QTextOption::NoWrap);
    update();
}

/* The words below the icon as drawn, @p width wide: a field that fits is one
   line; a longer one breaks between its words ("In the" / "box", never "In
   the b" / "ox"), and a single word too long for the width is cut short with
   an ellipsis rather than broken a letter or two to a line. */
QStringList MonitorFixtureItem::labelLines(const QString &text, const QFontMetrics &fm, int width)
{
    QStringList out;
    auto put = [&](const QString &line) {
        const QString fit = fm.horizontalAdvance(line) <= width ? line
                                                                : fm.elidedText(line, Qt::ElideRight, width);
        if (!fit.isEmpty())
            out << fit;
    };
    for (const QString &field : text.split(QLatin1Char('\n')))
    {
        if (fm.horizontalAdvance(field) <= width)
        {
            out << field;
            continue;
        }
        QString cur;
        for (const QString &word : field.split(QLatin1Char(' '), Qt::SkipEmptyParts))
        {
            const QString next = cur.isEmpty() ? word : cur + QLatin1Char(' ') + word;
            if (cur.isEmpty() || fm.horizontalAdvance(next) <= width)
                cur = next;
            else
            {
                put(cur);
                cur = word;
            }
        }
        if (!cur.isEmpty())
            put(cur);
    }
    return out;
}

QPolygonF MonitorFixtureItem::labelPolygonAbove() const
{
    if (m_labelRectAbove.isEmpty())
        return QPolygonF();
    const QRectF r(m_labelRectAbove);
    const qreal turn = std::fmod(m_viewTurn + rotation(), 360.0);
    if (qAbs(turn) < 0.5 || qAbs(qAbs(turn) - 360.0) < 0.5)
        return QPolygonF(r);
    QTransform t;
    t.translate(r.center().x(), r.center().y());
    t.rotate(-turn);
    t.translate(-r.center().x(), -r.center().y());
    return t.map(QPolygonF(r));
}

QList<QRectF> MonitorFixtureItem::labelSceneRects() const
{
    QList<QRectF> out;
    if (!m_labelVisibility)
        return out;
    for (const QPolygonF &poly : { labelPolygon(), labelPolygonAbove() })
        if (!poly.isEmpty())
            out << mapToScene(poly).boundingRect();
    return out;
}

void MonitorFixtureItem::setPatchClash(const QColor &colour, const QString &reason)
{
    if (m_clashColour == colour && m_clashReason == reason)
        return;
    m_clashColour = colour;
    m_clashReason = colour.isValid() ? reason : QString();
    update();
}

void MonitorFixtureItem::setViewTint(const QColor &color)
{
    m_viewTint = color;
    foreach (FixtureHead *head, m_heads)
    {
        if (color.isValid())
            head->m_item->setBrush(QBrush(color));
        else
        {
            // Restore the last live/gel colour.
            QColor col = head->m_color;
            col.setAlpha(head->m_dimmerValue);
            head->m_item->setBrush(QBrush(col));
        }
    }
    update();
}

QColor MonitorFixtureItem::computeColor(const FixtureHead *head, const QByteArray & values)
{
    /* CMY flags and colour wheels filter the same white beam, so both count.
       The wheel alone used to win, and its open slot is white: a mover mixed
       to cyan was drawn white. */
    if (head->m_rgb.isEmpty() && head->m_cmy.count() > 0)
    {
        QColor light = QColor::fromCmyk(uchar(values.at(head->m_cmy.at(0))),
                                        uchar(values.at(head->m_cmy.at(1))),
                                        uchar(values.at(head->m_cmy.at(2))), 0).toRgb();
        foreach (quint32 c, head->m_colorWheels)
            light = lightThroughSlot(light, head->m_colorValues[c].at(uchar(values.at(c))));
        return light;
    }

    foreach (quint32 c, head->m_colorWheels)
    {
        const uchar val = static_cast<uchar>(values.at(c));
        QColor col = head->m_colorValues[c].at(val);
        if (col.isValid() && col != Qt::black)
            return col;
    }

    if (head->m_rgb.count() > 0)
    {
        // uchar cast is essential: QByteArray::at() returns a signed char, so
        // any DMX value > 127 would become negative and QColor would clamp the
        // whole colour to black (fixtures went dark past ~50% intensity).
        int r = uchar(values.at(head->m_rgb.at(0)));
        int g = uchar(values.at(head->m_rgb.at(1)));
        int b = uchar(values.at(head->m_rgb.at(2)));
        // Fold in white (adds to all primaries) and amber (warm: R + ~0.5·G)
        // so RGBW/RGBA emitters contribute to the rendered colour.
        foreach (quint32 w, head->m_white)
        {
            int v = uchar(values.at(w));
            r += v; g += v; b += v;
        }
        foreach (quint32 a, head->m_amber)
        {
            int v = uchar(values.at(a));
            r += v; g += qRound(v * 0.494);
        }
        return QColor(qMin(r, 255), qMin(g, 255), qMin(b, 255));
    }

    if (m_gelColor.isValid())
    {
        return m_gelColor;
    }

    return QColor(255,255,255);
}
uchar MonitorFixtureItem::computeAlpha(const FixtureHead *head, const QByteArray & values)
{
    // postpone division as late as possible to improve accuracy
    unsigned mul = 255U;
    unsigned div = 1U;

    if (head->m_masterDimmer != UINT_MAX /*QLCChannel::invalid()*/)
    {
        mul *= static_cast<uchar>(values.at(head->m_masterDimmer));
        // Scale by the dimmer ceiling, not 255, so a fixture driven to full
        // dimmer reads full-bright even when that value sits below a strobe band.
        div *= (head->m_masterDimmerCeiling > 0 ? head->m_masterDimmerCeiling : 255U);
    }

    if (head->m_dimmer != UINT_MAX /*QLCChannel::invalid()*/)
    {
        mul *= static_cast<uchar>(values.at(head->m_dimmer));
        div *= (head->m_dimmerCeiling > 0 ? head->m_dimmerCeiling : 255U);
    }

    //qDebug() << mul << "/" << div << "=" << (mul /div);
    unsigned alpha = mul / div;
    return alpha > 255U ? 255 : uchar(alpha);
}

FixtureHead::ShutterState MonitorFixtureItem::computeShutter(const FixtureHead *head, const QByteArray & values)
{
    FixtureHead::ShutterState result = FixtureHead::Open;

    foreach (quint32 c, head->m_shutterChannels)
    {
        const uchar val = static_cast<uchar>(values.at(c));
        FixtureHead::ShutterState state = head->m_shutterValues[c].at(val);
        if (state == FixtureHead::Closed)
        {
            return state;
        }
        else if (state == FixtureHead::Strobe)
        {
            result = state;
        }
    }

    return result;
}

void MonitorFixtureItem::slotValuesChanged()
{
    if (!m_valuesLive)
    {
        m_valuesStale = true;
        return;
    }
    if (scene() != nullptr)
        for (QGraphicsView *v : scene()->views())
            if (MonitorGraphicsView *plot = qobject_cast<MonitorGraphicsView *>(v))
                if (plot->isVisible())          // on screen: at its live pace
                {
                    plot->paceValues(this);
                    return;
                }
    slotUpdateValues();
}

void MonitorFixtureItem::slotUpdateValues()
{
    /* Check that this MonitorFixture represents a fixture */
    if (m_fid == Fixture::invalidId())
        return;

    /* Off screen: caught up when the plot shows again (setValuesLive()) */
    if (!m_valuesLive)
    {
        m_valuesStale = true;
        return;
    }
    m_valuesStale = false;

    /* Check that this MonitorFixture's fixture really exists */
    Fixture* fxi = m_doc->fixture(m_fid);
    if (fxi == NULL)
        return;

    /* Its mode changed and followMode() hasn't come round yet: these heads
       name channels the light may not have any more. */
    if (!headsAreOf(fxi))
        return;

    // What goes out; in Design a hazard as its cue sets it (tagged SAFE).
    QByteArray fxValues = m_doc->outputRuleKeeper() != nullptr ? m_doc->outputRuleKeeper()->drawnValues(fxi)
                                                               : fxi->channelValues();
    /* Q350: held where it is while a cue is picked in Design -- drawn
       where that cue puts it (where it is, if the cue never sends it). */
    if (m_editHeld && m_doc->outputRuleKeeper() != nullptr)
    {
        QByteArray drawn;
        if (m_doc->outputRuleKeeper()->heldForEdit(m_fid, &drawn) && drawn.size() == fxValues.size())
            fxValues = drawn;
    }

    bool needUpdate = false;

    if (m_ringItem != nullptr)
    {
        bool chasing = false;
        QVector<QColor> segs = colourRingLive(fxi, fxValues, m_ringClock.elapsed() / 1000.0, 12, &chasing);
        if (segs.isEmpty())
            segs.fill(QColor(Qt::black), 12);
        if (segs != m_ringItem->segments)
        {
            m_ringItem->segments = segs;
            m_ringItem->update();
        }
        if (chasing && !m_ringTimer->isActive())
            m_ringTimer->start();
        else if (!chasing && m_ringTimer->isActive())
            m_ringTimer->stop();
    }

    foreach (FixtureHead *head, m_heads)
    {
        head->m_color = computeColor(head, fxValues);
        head->m_dimmerValue = computeAlpha(head, fxValues);
        head->m_shutterState = computeShutter(head, fxValues);

        QColor col = head->m_color;
        col.setAlpha(head->m_dimmerValue);

        if (head->m_dimmerValue > 0)
        {
            if (head->m_shutterState == FixtureHead::Closed)
            {
                col.setAlpha(0);
            }

            if (head->m_shutterState == FixtureHead::Strobe)
            {
                if (head->m_strobeTimer != 0 && !head->m_strobeTimer->isActive())
                {
                    head->m_strobePhase = 0;
                    head->m_strobeTimer->start(STROBE_PERIOD);
                }
                else if (head->m_strobePhase != 0)
                {
                    col.setAlpha(0);
                }
            }
            else if (head->m_strobeTimer != 0)
            {
                head->m_strobeTimer->stop();
            }
        }
        else if (head->m_strobeTimer != 0)
        {
            head->m_strobeTimer->stop();
        }

        // A 2D-map view overlay (Power/DMX/...) takes precedence over the live
        // fill so the plot stays colour-coded regardless of DMX output.
        head->m_item->setBrush(QBrush(m_viewTint.isValid() ? m_viewTint : col));

        if (head->m_panChannel != UINT_MAX /*QLCChannel::invalid()*/)
        {
            computePanPosition(head, fxValues.at(head->m_panChannel));
            needUpdate = true;
        }

        if (head->m_tiltChannel != UINT_MAX /*QLCChannel::invalid()*/)
        {
            computeTiltPosition(head, fxValues.at(head->m_tiltChannel));
            needUpdate = true;
        }
    }
    /* A practical lantern glows all round: its glow follows its first
       head (colour and level), painted by the item itself. */
    if (m_traits.look == Fixture::LanternLook && !m_heads.isEmpty())
    {
        const QColor glow = m_heads.first()->m_item->brush().color();
        if (glow != m_lanternGlow)
        {
            m_lanternGlow = glow;
            needUpdate = true;
        }
    }
    if (!m_pathPixels.isEmpty())
        needUpdate = true;     // its path's LEDs show the heads' colours
    if (needUpdate)
        update();
}

void MonitorFixtureItem::slotStrobeTimer()
{
    QTimer* timer = qobject_cast<QTimer*>(sender());
    foreach (FixtureHead *head, m_heads)
    {
        if (head->m_strobeTimer != timer)
            continue;

        if (head->m_dimmerValue == 0 || head->m_shutterState != FixtureHead::Strobe)
            return;

        head->m_strobePhase = (head->m_strobePhase + 1) % 2;

        QColor col = head->m_color;
        col.setAlpha(head->m_dimmerValue);
        if (head->m_strobePhase != 0)
            col.setAlpha(0);
        head->m_item->setBrush(QBrush(col));
        update();
        return;
    }
}

void MonitorFixtureItem::showLabel(bool visible)
{
    prepareGeometryChange();
    m_labelVisibility = visible;
    update();
}

QString MonitorFixtureItem::baseToolTip() const
{
    Fixture *fx = m_doc->fixture(m_fid);
    if (fx == NULL)
        return m_name;
    QString tip = fx->name();
    QLCFixtureDef *def = fx->fixtureDef();
    if (def != NULL && !def->manufacturer().isEmpty())
        tip += QStringLiteral("\n%1 %2").arg(def->manufacturer(), def->model());
    tip += QObject::tr("\nUniverse %1 · A %2–%3")
               .arg(fx->universe() + 1)
               .arg(fx->address() + 1)
               .arg(fx->address() + fx->channels());
    /* A definition that says 0 for its beam angle or pan/tilt range: the rig
       view and aims use a default for its type -- said here. */
    const Fixture::EffectiveBeam eb = fx->effectiveBeam();
    if (eb.lensAssumed)
        tip += QObject::tr("\nBeam angle: %1").arg(Fixture::assumedText(eb.lensMax, true));
    if (eb.panAssumed || eb.tiltAssumed)
        tip += QObject::tr("\nPan/tilt: %1 × %2")
                   .arg(Fixture::assumedText(eb.panMax, eb.panAssumed),
                        Fixture::assumedText(eb.tiltMax, eb.tiltAssumed));
    /* RC8: drawn from the show's own copy of its definition while this
       computer has another -- said here, never switched by itself. */
    ShowEmbedding::Newer newer = ShowEmbedding::NewerUnknown;
    if (def != NULL && m_doc->showEmbedding() != nullptr
        && m_doc->showEmbedding()->definitionDiffers(def->manufacturer(), def->model(), &newer))
        tip += newer == ShowEmbedding::ComputerNewer
               ? QObject::tr("\nDefinition: the show's copy — this computer has a newer one. "
                             "Review… ▸ Use This Computer's to switch.")
               : QObject::tr("\nDefinition: the show's copy — this computer has a different one. "
                             "Review… ▸ Use This Computer's to switch.");
    return tip;
}

void MonitorFixtureItem::restoreBaseToolTip()
{
    setToolTip(baseToolTip());
}

qreal MonitorFixtureItem::facingReach() const
{
    return qMax(m_width, m_height) / 2.0 + 10.0;
}

/* The facing's way on the plan, screen down = downstage: the beam's bearing
   (AimSolver::beamDirection(): 0 downstage, 90 stage right = -X, which the
   plot draws on its left). This used to be (sin f, cos f), which put 90 on
   the plot's right -- stage left -- the mirror of where the beam goes. */
static QPointF facingDir(float deg)
{
    const qreal f = qDegreesToRadians(qreal(deg));
    return QPointF(-qSin(f), qCos(f));
}

/* The arrow is drawn out of the icon rotation (stage frame) about the
   centre: item coordinates are the stage's turned by -rotation(). */
static QPointF unIconRotate(const QPointF &v, qreal iconRot)
{
    const qreal r = qDegreesToRadians(-iconRot);
    return QPointF(v.x() * qCos(r) - v.y() * qSin(r), v.x() * qSin(r) + v.y() * qCos(r));
}

QPointF MonitorFixtureItem::facingTip() const
{
    const QPointF c(m_width / 2.0, m_height / 2.0);
    return c + unIconRotate(facingDir(m_facingDeg) * facingReach(), rotation());
}

bool MonitorFixtureItem::facingHandleShown() const
{
    return facingTurnable() && isSelected();
}

bool MonitorFixtureItem::onFacingHandle(const QPointF &itemPos) const
{
    if (!facingHandleShown())
        return false;
    // Never the body: a press there moves the fixture.
    if (QRectF(0, 0, m_width, m_height).contains(itemPos))
        return false;
    const QPointF c(m_width / 2.0, m_height / 2.0);
    const QPointF head = c + unIconRotate(facingDir(m_facingDeg) * (facingReach() - 3.5), rotation());
    // A generous grip: about 9 screen pixels round the head at any zoom.
    const qreal r = qMax(7.0, 9.0 / m_viewScale);
    return QLineF(itemPos, head).length() <= r;
}

float MonitorFixtureItem::facingFor(const QPointF &itemPos, bool steps) const
{
    const QPointF c(m_width / 2.0, m_height / 2.0);
    // Back into the stage frame, then the inverse of facingDir().
    const QPointF d = unIconRotate(itemPos - c, -rotation());
    if (d.isNull())
        return m_facingDeg;
    qreal deg = qRadiansToDegrees(qAtan2(-d.x(), d.y()));
    if (steps)
        deg = qRound(deg / 15.0) * 15.0;
    deg = std::fmod(deg + 720.0, 360.0);
    if (deg >= 359.95)
        deg = 0.0;
    return float(deg);
}

void MonitorFixtureItem::setViewHint(qreal scale, qreal turnDeg)
{
    if (scale <= 0.0)
        scale = 1.0;
    if (qFuzzyCompare(scale, m_viewScale) && qFuzzyCompare(turnDeg + 1000.0, m_viewTurn + 1000.0))
        return;
    prepareGeometryChange();
    m_viewScale = scale;
    m_viewTurn = turnDeg;
}

QPolygonF MonitorFixtureItem::labelPolygon() const
{
    /* paint() turns the label back by the whole turn it is drawn under --
       the view's and the item's own -- about its centre, so it reads
       upright. At a quarter turn that is a tall rectangle in item terms,
       not the wide one m_labelRect is. */
    if (m_labelRect.isEmpty())
        return QPolygonF();
    const QRectF r(m_labelRect);
    const qreal turn = std::fmod(m_viewTurn + rotation(), 360.0);
    if (qAbs(turn) < 0.5 || qAbs(qAbs(turn) - 360.0) < 0.5)
        return QPolygonF(r);
    QTransform t;
    t.translate(r.center().x(), r.center().y());
    t.rotate(-turn);
    t.translate(-r.center().x(), -r.center().y());
    return t.map(QPolygonF(r));
}

QRectF MonitorFixtureItem::boundingRect() const
{
    // Arc strokes reach MOVEMENT_THICKNESS px outside the cell rectangle and
    // the selection halo reaches 3 px plus half its 6 px pen -- a SCREEN-wide
    // pen, so 3 / zoom scene px: zoomed out, more than the 3 it is at 1:1.
    // The margin covers the larger, or Qt's dirty-region clipping leaves
    // stale halo fragments on the canvas when the selection changes.
    const qreal m = qMax(qreal(MOVEMENT_THICKNESS), 3.0 + 3.0 / m_viewScale) + 1;
    QRectF rect(-m, -m, m_width + 2 * m, m_height + 2 * m);
    if (m_showOnlyHeld || m_editHeld)
        rect |= QRectF(-16.0, m_height / 2.0 - 7.0, 16.0, 14.0);   // the "held" badge
    if (m_parked)
        rect |= QRectF(m_width, -8.0, 16.0, 16.0);                 // the "P" badge
    if (m_labelVisibility)
    {
        if (!m_labelRect.isEmpty())
        {
            rect |= QRectF(-10, m_height, m_width + 20, m_labelRect.height() + 2);
            rect |= labelPolygon().boundingRect().adjusted(-1, -1, 1, 1);
        }
        if (!m_labelRectAbove.isEmpty())
            rect |= labelPolygonAbove().boundingRect().adjusted(-1, -1, 1, 1);
    }

    // Its pixels along a path, a wand's staff, a flame's outline.
    if (!m_pathPixels.isEmpty() || !m_staffLine.isNull() || !m_flameOutline.isEmpty())
    {
        QRectF r = m_flameOutline.boundingRect();
        foreach (const QPointF &p, m_pathPixels)
            r |= QRectF(p.x() - 8, p.y() - 8, 16, 16);
        if (!m_staffLine.isNull())
            r |= QRectF(m_staffLine.p1(), m_staffLine.p2()).normalized().adjusted(-4, -4, 4, 4);
        rect |= r.adjusted(-2, -2, 2, 2);
    }

    // The facing arrow sweeps a circle of facingReach() around the centre at any
    // facing angle; union that in so rotating it never clips.
    if (m_hasPan)
    {
        // The readout of the angle while it turns sits just past the tip.
        const qreal r = facingReach() + (m_rotating ? 6.0 + 34.0 / m_viewScale : 6.0);
        const QPointF c(m_width / 2.0, m_height / 2.0);
        rect = rect.united(QRectF(c.x() - r, c.y() - r, 2 * r, 2 * r));
    }
    return rect;
}

qreal MonitorFixtureItem::clickMargin() const
{
    return (MOVEMENT_THICKNESS + 1) / qMax(qreal(1.0), m_viewScale);
}

QPainterPath MonitorFixtureItem::shape() const
{
    // Hit-test / selection area = the fixture body (+ movement margin and
    // label), deliberately EXCLUDING the facing arrow's reach. boundingRect()
    // is enlarged to fit the arrow for repaint, but the arrow must never steal
    // clicks from fixtures it overlaps.
    /* Zoomed in, the margin stays its few pixels on SCREEN: grown with the
       plot, it took clicks well inside the light next to it. */
    const qreal m = clickMargin();
    QPainterPath path;
    path.setFillRule(Qt::WindingFill);     // a turned label may overlap the body
    path.addRect(QRectF(-m, -m, m_width + 2 * m, m_height + 2 * m));
    if (m_labelVisibility)
    {
        path.addPolygon(labelPolygon());      // as painted: upright at any turn
        path.addPolygon(labelPolygonAbove());
    }
    /* Selected and unlocked, the arrow's HEAD is a handle that turns it --
       the head only, outside the body, so it never takes a fixture it
       overlaps from anyone not reaching for it. */
    if (facingHandleShown())
    {
        const QPointF c(m_width / 2.0, m_height / 2.0);
        const QPointF head = c + unIconRotate(facingDir(m_facingDeg) * (facingReach() - 3.5), rotation());
        const qreal r = qMax(7.0, 9.0 / m_viewScale);
        path.addEllipse(head, r, r);
    }
    return path;
}

void MonitorFixtureItem::drawBody(QPainter *painter, const QRectF &r) const
{
    if (m_traits.look != Fixture::AutoLook)
    {
        /* The LD's look: the same shape the studio draws. A staff or bar wash
           that is already a bar keeps the plain strip its pixels tile. */
        if (m_traits.kind != FixtureSilhouette::Bar || m_traits.headCount <= 1)
        {
            painter->drawPath(stageLookBodyPath(m_traits.look, r, m_elevationView,
                                                qMax(1, m_traits.headCount)));
            return;
        }
    }
    if (m_traits.kind == FixtureSilhouette::Mover)
    {
        // Shared with the Structure Studio elevation editor (fixturevisualtraits.h)
        // so the same fixture reads as the same shape in both places, and
        // switches with the canvas's own POV like the studio editor's plane.
        // headCount > 1 (a genuine multi-head fixture) draws one full unit
        // per head, each centred in its own slice of the cell width.
        const int units = qMax(1, m_traits.headCount);
        painter->drawPath(m_elevationView ? moverElevationPath(r, false, units)
                                           : moverPlanPath(r, units));
        return;
    }
    switch (m_traits.kind)
    {
        case FixtureSilhouette::Par:
        {
            // A can/wash unit: rounded, but still clearly rectangular.
            const qreal rad = qMin(r.width(), r.height()) * 0.25;
            painter->drawRoundedRect(r, rad, rad);
            break;
        }
        case FixtureSilhouette::Lantern:
        {
            // A lantern: a rounded cage, its glowing core in the middle.
            const qreal rad = qMin(r.width(), r.height()) * 0.45;
            painter->drawRoundedRect(r, rad, rad);
            break;
        }
        case FixtureSilhouette::Bar:
        case FixtureSilhouette::Generic:
        default:
            // Unchanged original body shape for bars/pixel strips and anything
            // this classifier doesn't have a dedicated silhouette for.
            painter->drawRect(r);
            break;
    }
}

void MonitorFixtureItem::setPathDecor(const QVector<QPointF> &pixels, const QLineF &staff,
                                      const QPainterPath &flame)
{
    if (pixels == m_pathPixels && staff == m_staffLine && flame == m_flameOutline)
        return;
    prepareGeometryChange();
    m_pathPixels = pixels;
    m_staffLine = staff;
    m_flameOutline = flame;
    // Its LEDs are along the path: the strip on its body is not drawn too.
    foreach (FixtureHead *h, m_heads)
    {
        h->m_item->setVisible(pixels.isEmpty());
        if (h->m_back != nullptr)
            h->m_back->setVisible(pixels.isEmpty());
    }
    update();
}

QColor MonitorFixtureItem::pathPixelColour(int i) const
{
    if (m_heads.isEmpty())
        return QColor(0, 0, 0, 0);
    const FixtureHead *h = (m_heads.size() > 1 && i < m_heads.size()) ? m_heads.at(i) : m_heads.first();
    return h->m_item->brush().color();
}

void MonitorFixtureItem::paintPathDecor(QPainter *painter)
{
    if (!m_flameOutline.isEmpty())
    {
        painter->setPen(QPen(QColor(255, 150, 60), 1.2, Qt::DashLine));
        painter->setBrush(Qt::NoBrush);
        painter->drawPath(m_flameOutline);
    }
    if (!m_staffLine.isNull())
    {
        painter->setPen(QPen(QColor(70, 66, 60), 3.0, Qt::SolidLine, Qt::RoundCap));
        painter->drawLine(m_staffLine);
    }
    if (m_pathPixels.isEmpty())
        return;
    /* Each LED: a dark point when off; lit, its colour with a glow as big
       as it is bright. */
    painter->setPen(Qt::NoPen);
    const qreal dot = m_pathPixels.size() > 60 ? 1.0 : 1.5;
    for (int i = 0; i < m_pathPixels.size(); ++i)
    {
        const QPointF p = m_pathPixels.at(i);
        QColor c = pathPixelColour(i);
        const qreal level = (qMax(c.redF(), qMax(c.greenF(), c.blueF()))) * c.alphaF();
        if (level > 0.02)
        {
            QColor in = c;
            in.setAlpha(255);
            const qreal r = dot * (1.5 + 2.0 * level);
            QRadialGradient g(p, r);
            QColor gi = in;
            gi.setAlphaF(float(0.55 * level));
            QColor go = in;
            go.setAlpha(0);
            g.setColorAt(0.0, gi);
            g.setColorAt(1.0, go);
            painter->setBrush(g);
            painter->drawEllipse(p, r, r);
            painter->setBrush(in);
        }
        else
            painter->setBrush(QColor(40, 40, 44));
        painter->drawEllipse(p, dot, dot);
    }
}

void MonitorFixtureItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
    Q_UNUSED(option);
    Q_UNUSED(widget);
    QColor defColor = Qt::darkGray;

    // Picked, while designing: the rig view's mark (PickMark).
    const bool marked = m_highlighted && m_doc != nullptr && m_doc->mode() == Doc::Design;
    if (marked)
        defColor = PickMark::line();
    else if (m_highlighted)
        defColor = QColor(255, 140, 0);   // orange — picked, in Operate
    else if (m_hinted)
        defColor = QColor(80, 170, 255);  // blue — the selection chip's likely miss
    else if (this->isSelected() == true)
    {
        if (m_isolated)
            defColor = QColor(0, 220, 255);   // cyan — drilled-in
        else if (m_trussGroupSelected)
            defColor = QColor(255, 180, 0);   // amber — selected as part of its truss's assembly
        else
            defColor = Qt::yellow;
    }

    {
        QPen bodyPen(defColor, 0); // cosmetic: 1px border at any zoom level
        // Isolated (drilled-in) selection: a bright dashed border so it's clear
        // we've grabbed this ONE sub-fixture, not the whole group.
        if (m_isolated && this->isSelected())
        {
            bodyPen.setWidthF(2.0);
            bodyPen.setStyle(Qt::DashLine);
            bodyPen.setCosmetic(true);
        }
        else if (m_beneath && !this->isSelected() && !m_highlighted)
        {
            bodyPen.setStyle(Qt::DashLine);    // under a structure (setBeneath())
            bodyPen.setColor(QColor(170, 170, 170));
        }
        else if (this->isSelected() || m_highlighted)
        {
            /* A one-pixel outline disappears on a multi-head bar: the LED
               heads are bright child items covering the whole interior, so the
               only selected-ness on screen was a hairline around a 300 px
               strip. Selection has to survive being next to its own light. */
            bodyPen.setWidthF(2.5);
            bodyPen.setCosmetic(true);
        }
        painter->setPen(bodyPen);
    }

    /* Halo just OUTSIDE the body for selection/highlight, where no head can
       cover it. Drawn by the parent, so it wraps the fixture's full laid-out
       extent whatever grid the heads use -- "all the LEDs", not a few. */
    if ((this->isSelected() || m_highlighted) && !m_isolated)
    {
        QColor halo = defColor;
        halo.setAlpha(110);
        QPen haloPen(marked ? PickMark::underLine() : halo, marked ? 5.0 : 6.0);
        haloPen.setCosmetic(true);
        haloPen.setJoinStyle(Qt::MiterJoin);
        painter->setBrush(Qt::NoBrush);
        const QPen keep = painter->pen();
        painter->setPen(haloPen);
        drawBody(painter, QRectF(-3.0, -3.0, m_width + 6.0, m_height + 6.0));
        if (marked)
        {
            haloPen.setColor(PickMark::line());
            haloPen.setWidthF(2.0);
            painter->setPen(haloPen);
            drawBody(painter, QRectF(-3.0, -3.0, m_width + 6.0, m_height + 6.0));
        }
        painter->setPen(keep);
    }

    /* Focus mode: changes on this light not yet saved. A dashed yellow ring
       where the halo goes (the head being focused keeps its own), and a
       badge on its corner that shows on that one too. */
    if (m_unsaved)
    {
        const QPen keep = painter->pen();
        const QColor pending(240, 200, 40);
        if (!m_highlighted)
        {
            QPen ring(pending, 3.0, Qt::DashLine);
            ring.setCosmetic(true);
            painter->setPen(ring);
            painter->setBrush(Qt::NoBrush);
            drawBody(painter, QRectF(-3.0, -3.0, m_width + 6.0, m_height + 6.0));
        }
        QPen edge(QColor(40, 30, 0), 1.0);
        edge.setCosmetic(true);
        painter->setPen(edge);
        painter->setBrush(pending);
        painter->drawEllipse(QPointF(m_width, 0.0), 4.0, 4.0);
        painter->setPen(keep);
    }

    /* Buried in the stage (FIX-15): a red ring and a red "!" on the upper
       corner -- a ring and a shape, so it reads without colour vision. */
    if (m_buried)
    {
        const QPen keep = painter->pen();
        const QFont keepFont = painter->font();
        QPen ring(QColor(230, 40, 40), 3.0, Qt::DashLine);
        ring.setCosmetic(true);
        painter->setPen(ring);
        painter->setBrush(Qt::NoBrush);
        drawBody(painter, QRectF(-3.0, -3.0, m_width + 6.0, m_height + 6.0));
        QPen edge(QColor(70, 0, 0), 1.0);
        edge.setCosmetic(true);
        painter->setPen(edge);
        painter->setBrush(QColor(230, 40, 40));
        const QPointF at(m_width, 0.0);
        painter->drawEllipse(at, 6.0, 6.0);
        QFont f = keepFont;
        f.setPixelSize(10);
        f.setBold(true);
        painter->setFont(f);
        painter->setPen(QColor(255, 255, 255));
        UprightText::draw(painter, QRectF(at.x() - 6.0, at.y() - 6.0, 12.0, 12.0), Qt::AlignCenter, QStringLiteral("!"));
        painter->setFont(keepFont);
        painter->setPen(keep);
    }

    /* On the floor while its row is on a deck (FIX-16): an amber dashed ring
       and an amber triangle on the upper corner -- a warning, so amber and
       not FIX-15's red, and a triangle so it also reads without colour. */
    if (m_offRow && !m_buried)
    {
        const QPen keep = painter->pen();
        QPen ring(QColor(245, 180, 20), 3.0, Qt::DashLine);
        ring.setCosmetic(true);
        painter->setPen(ring);
        painter->setBrush(Qt::NoBrush);
        drawBody(painter, QRectF(-3.0, -3.0, m_width + 6.0, m_height + 6.0));
        QPen edge(QColor(80, 50, 0), 1.0);
        edge.setCosmetic(true);
        painter->setPen(edge);
        painter->setBrush(QColor(245, 180, 20));
        const QPointF at(m_width, 0.0);
        QPolygonF tri;
        tri << QPointF(at.x(), at.y() - 7.0) << QPointF(at.x() + 7.0, at.y() + 5.0)
            << QPointF(at.x() - 7.0, at.y() + 5.0);
        painter->drawPolygon(tri);
        painter->setPen(QPen(QColor(80, 50, 0), 1.6));
        painter->drawLine(QPointF(at.x(), at.y() - 2.5), QPointF(at.x(), at.y() + 1.0));
        painter->drawPoint(QPointF(at.x(), at.y() + 3.0));
        painter->setPen(keep);
    }

    /* Needs focus here (Q133): an orange "!" on the lower corner. Orange
       and a shape, so it reads without colour vision too. */
    if (m_needsFocus)
    {
        const QPen keep = painter->pen();
        const QFont keepFont = painter->font();
        QPen edge(QColor(60, 30, 0), 1.0);
        edge.setCosmetic(true);
        painter->setPen(edge);
        painter->setBrush(QColor(240, 140, 30));
        const QPointF at(m_width, m_height);
        painter->drawEllipse(at, 6.0, 6.0);
        QFont f = keepFont;
        f.setPixelSize(10);
        f.setBold(true);
        painter->setFont(f);
        painter->setPen(QColor(30, 15, 0));
        UprightText::draw(painter, QRectF(at.x() - 6.0, at.y() - 6.0, 12.0, 12.0), Qt::AlignCenter, QStringLiteral("!"));
        painter->setFont(keepFont);
        painter->setPen(keep);
    }

    /* Show only, held (Design, Blind): drawn doing what it would, but its
       output is kept safe -- an amber dashed outline and a pause badge
       ("held") beside its left edge: a shape, so it reads without colour
       vision too. */
    if (m_showOnlyHeld || m_editHeld)
    {
        const QPen keep = painter->pen();
        const QColor amber(240, 170, 30);
        if (!m_offRow && !m_buried && !m_unsaved)
        {
            QPen ring(amber, 2.0, Qt::DashLine);
            ring.setCosmetic(true);
            painter->setPen(ring);
            painter->setBrush(Qt::NoBrush);
            drawBody(painter, QRectF(-3.0, -3.0, m_width + 6.0, m_height + 6.0));
        }
        QPen edge(QColor(70, 40, 0), 1.0);
        edge.setCosmetic(true);
        painter->setPen(edge);
        painter->setBrush(amber);
        // Off the body's left edge, so its heads and label never cover it.
        const QPointF at(-9.0, m_height / 2.0);
        painter->drawRoundedRect(QRectF(at.x() - 6.0, at.y() - 6.0, 12.0, 12.0), 2.5, 2.5);
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(50, 28, 0));
        painter->drawRect(QRectF(at.x() - 3.5, at.y() - 3.5, 2.5, 7.0));
        painter->drawRect(QRectF(at.x() + 1.0, at.y() - 3.5, 2.5, 7.0));
        painter->setPen(keep);
    }

    /* Parked: a "P" in a blue square off its top right corner -- a
       letter, so it reads without colour vision too. */
    if (m_parked)
    {
        const QPen keep = painter->pen();
        const QFont keepFont = painter->font();
        QPen edge(QColor(10, 30, 60), 1.0);
        edge.setCosmetic(true);
        painter->setPen(edge);
        painter->setBrush(QColor(70, 140, 230));
        const QRectF box(m_width + 1.0, -7.0, 13.0, 13.0);
        painter->drawRoundedRect(box, 2.5, 2.5);
        QFont f = painter->font();
        f.setPixelSize(10);
        f.setBold(true);
        painter->setFont(f);
        painter->setPen(Qt::white);
        UprightText::draw(painter, box, Qt::AlignCenter, QStringLiteral("P"));
        painter->setFont(keepFont);
        painter->setPen(keep);
    }

    // draw item background
    painter->setBrush(QBrush(QColor(33, 33, 33)));
    drawBody(painter, QRectF(0, 0, m_width, m_height));
    paintPathDecor(painter);

    /* A practical lantern lights all round, not in a beam: a soft glow in
       its colour over its body, centred on its glass, as bright as it is. */
    if (m_traits.look == Fixture::LanternLook && m_lanternGlow.isValid()
        && m_lanternGlow.alpha() > 8 && !m_heads.isEmpty())
    {
        const QRectF glass = shapeRect(m_heads.first()->m_item);
        const qreal radius = qMax(m_width, m_height) * 0.6;
        QRadialGradient g(glass.center(), radius);
        QColor in = m_lanternGlow;
        in.setAlpha(qMin(200, m_lanternGlow.alpha()));
        QColor out = m_lanternGlow;
        out.setAlpha(0);
        g.setColorAt(0.0, in);
        g.setColorAt(1.0, out);
        const QPen keep = painter->pen();
        painter->setPen(Qt::NoPen);
        painter->setBrush(g);
        drawBody(painter, QRectF(0, 0, m_width, m_height));
        painter->setPen(keep);
    }

    /* Truss-bind indicator, inner border ring:
         cyan  = bound to a truss and staying that way
         red   = bound, but far enough off that releasing will DETACH it
         green = not bound, but over a truss, so releasing will ATTACH it
       The two mid-drag colours answer "what happens if I let go" while there
       is still time to change your mind. */
    if (m_escapeMode || m_attachMode || m_boundToTruss)
    {
        QColor ring = m_escapeMode ? QColor(220, 60, 60)
                    : m_attachMode ? QColor(60, 200, 90)
                                   : QColor(0, 180, 255);
        painter->setPen(QPen(ring, 2.0));
        painter->setBrush(Qt::NoBrush);
        drawBody(painter, QRectF(1.5, 1.5, m_width - 3, m_height - 3));
    }

    // A patch problem on the DMX overlay: a thick outline, a step outside the body.
    if (m_clashColour.isValid())
    {
        QPen clashPen(m_clashColour, 3.0);
        clashPen.setCosmetic(true);
        painter->setPen(clashPen);
        painter->setBrush(Qt::NoBrush);
        drawBody(painter, QRectF(-2.0, -2.0, m_width + 4.0, m_height + 4.0));
    }

    // Marked (move-in-black): a thin dashed violet outline so a pre-positioned-
    // but-dark fixture reads distinctly from a live one. Outline only — the
    // fixture's fill still shows whatever (dark) output it has.
    if (m_doc->programmer() != NULL && m_doc->programmer()->isFixtureMarked(m_fid))
    {
        QPen markPen(QColor(200, 90, 255), 1.5);
        markPen.setStyle(Qt::DashLine);
        markPen.setCosmetic(true);
        painter->setPen(markPen);
        painter->setBrush(Qt::NoBrush);
        drawBody(painter, QRectF(0.75, 0.75, m_width - 1.5, m_height - 1.5));
    }
    // The pan/tilt indicators are drawn around screen-down (Qt angle 270°),
    // which represents the home/centre pointing = downstage. Rotating the
    // fixture's facing (panZeroDir) swings that home direction with the base:
    // Qt_zero = 270° - facing (facing 90 -> Qt 180° = the plot's left = stage
    // right, where AimSolver::beamDirection() puts it).
    //
    // These movement indicators and the facing arrow are FUNCTIONAL (they show
    // where the head actually aims), so they live in STAGE frame — driven by the
    // pan-zero facing only.  The item itself is rotated by the VISUAL icon
    // rotation (QGraphicsItem::rotation()); we counter-rotate these by
    // -rotation() so the icon spin never drags them.  Pivoting on each head's own
    // centre keeps the cluster at the head's icon-rotated position.
    const int facing16 = qRound(m_facingDeg * 16.0);
    const qreal iconRot = rotation();   // visual icon rotation (degrees)
    /* The gauges say where the head is AIMED, so the calibration offsets come
       out (and the invert mirrors are undone) the same way every other view
       turns DMX back into a direction: AimSolver::intendedAngles(). */
    FixtureRigProps rigProps = m_doc->monitorProperties() != NULL
        ? m_doc->monitorProperties()->fixtureRigProps(m_fid) : FixtureRigProps();
    // Practice: where the scrambled light really points.
    practiceViewProps(m_doc, m_fid, rigProps);
    /* The head Focus mode is aiming reads where it is MEANT to point, not its
       nudged DMX, the same as its beam (focusIntentAngles()). */
    double focusPan = 0.0, focusTilt = 0.0;
    const bool focused = focusIntentAngles(m_doc, m_fid, focusPan, focusTilt);
    foreach (FixtureHead *head, m_heads)
    {
        double panShown = focusPan, tiltShown = focusTilt;
        if (!focused)
            AimSolver::intendedAngles(rigProps, head->m_panDegrees, head->m_tiltDegrees,
                                      panShown, tiltShown);
        QRectF rect = shapeRect(head->m_item);
        const QPointF rc = rect.center();

        painter->save();
        painter->translate(rc);
        painter->rotate(-iconRot);      // out of the icon rotation → stage frame
        painter->translate(-rc);

        if (head->m_tiltChannel != UINT_MAX /*QLCChannel::invalid()*/)
        {
            rect.adjust(-MOVEMENT_THICKNESS, -MOVEMENT_THICKNESS, MOVEMENT_THICKNESS, MOVEMENT_THICKNESS);

            painter->setPen(QPen(defColor, MOVEMENT_THICKNESS));
            painter->drawArc(rect, 270 * 16 - facing16 - head->m_tiltMaxDegrees * 16 / 2 - 8, 16);
            painter->drawArc(rect, 270 * 16 - facing16 + head->m_tiltMaxDegrees * 16 / 2 - 8, 16);
            painter->setPen(QPen(QColor("turquoise"), MOVEMENT_THICKNESS));
            painter->drawArc(rect, 270 * 16 - facing16, - qRound(tiltShown * 16));
        }

        if (head->m_panChannel != UINT_MAX /*QLCChannel::invalid()*/)
        {
            rect.adjust(-MOVEMENT_THICKNESS, -MOVEMENT_THICKNESS, MOVEMENT_THICKNESS, MOVEMENT_THICKNESS);

            painter->setPen(QPen(defColor, MOVEMENT_THICKNESS));
            painter->drawArc(rect, 270 * 16 - facing16 - head->m_panMaxDegrees * 16 / 2 - 8, 16);
            painter->drawArc(rect, 270 * 16 - facing16 + head->m_panMaxDegrees * 16 / 2 - 8, 16);
            painter->setPen(QPen(QColor("purple"), MOVEMENT_THICKNESS));
            painter->drawArc(rect, 270 * 16 - facing16, - qRound(panShown * 16));
        }

        painter->restore();
    }

    // Facing arrow: an editing affordance, shown on every mover while the
    // layout is unlocked and on a locked one while it is selected. It points the way a moving head's pan-zero
    // faces relative to the stage (downstage = screen-down). Direction =
    // facingDir(f) = (-sin f, cos f) so f=0 -> downstage, 90 -> stage right
    // (the plot's left), 180 -> upstage, 270 -> stage left, the aim solver's
    // azimuth convention. Selected, its head is a handle that turns it.
    // Counter-rotated by -rotation() (pivot = item centre) so the VISUAL icon
    // rotation never moves the GREEN aim arrow.
    if (m_hasPan && (m_editable || facingHandleShown()))
    {
        const QPointF c(m_width / 2.0, m_height / 2.0);
        painter->save();
        painter->translate(c);
        painter->rotate(-iconRot);      // out of the icon rotation → stage frame

        const QPointF dir = facingDir(m_facingDeg);
        const QPointF tip = dir * facingReach();
        const QPointF perp(-dir.y(), dir.x());
        const QPointF base = tip - dir * 7.0;

        const QColor arrowCol = m_rotating ? QColor(120, 240, 160) : QColor(80, 200, 120);
        QPolygonF headTri;
        headTri << tip << (base + perp * 4.0) << (base - perp * 4.0);

        painter->setPen(QPen(arrowCol, 0)); // cosmetic line, 1px at any zoom
        painter->drawLine(QPointF(0, 0), tip);
        painter->setBrush(arrowCol);
        painter->drawPolygon(headTri);
        /* Selected: the head is a handle -- a ring round it, drawn in the
           plot's ink under the arrow's colour so it reads on either theme
           and by its shape, not only its colour. */
        if (facingHandleShown() || m_rotating)
        {
            const qreal hr = qMax(5.0, 6.0 / m_viewScale);
            const QPointF hc = tip - dir * 3.5;
            painter->setBrush(Qt::NoBrush);
            painter->setPen(QPen(QColor(0, 0, 0, 170), 2.5 / m_viewScale));
            painter->drawEllipse(hc, hr, hr);
            painter->setPen(QPen(arrowCol, 1.2 / m_viewScale));
            painter->drawEllipse(hc, hr, hr);
        }
        // Turning: the angle, in degrees, just past the tip.
        if (m_rotating)
        {
            QFont rf = painter->font();
            rf.setPixelSize(qMax(6, qRound(11.0 / m_viewScale)));
            rf.setBold(true);
            painter->setFont(rf);
            const QString txt = QString::fromUtf8("%1°").arg(double(m_facingDeg), 0, 'f', 0);
            const qreal tw = 34.0 / m_viewScale, th = 15.0 / m_viewScale;
            const QPointF at = tip + dir * (tw * 0.6);
            const QRectF box(at.x() - tw / 2.0, at.y() - th / 2.0, tw, th);
            const double viewTurn = qRadiansToDegrees(qAtan2(painter->transform().m12(),
                                                             painter->transform().m11()));
            painter->translate(box.center());
            painter->rotate(-viewTurn);           // upright on the screen
            painter->translate(-box.center());
            painter->setPen(Qt::NoPen);
            painter->setBrush(QColor(20, 20, 20, 220));
            painter->drawRoundedRect(box, 3.0 / m_viewScale, 3.0 / m_viewScale);
            painter->setPen(QColor(235, 235, 235));
            painter->drawText(box, Qt::AlignCenter, txt);
        }
        painter->restore();
    }

    if (m_labelVisibility)
    {
        /* Undo any view rotation for the label alone: the plot can be turned in
           quarter steps, and a name is the one thing that must stay upright
           however the page is read. The item's own geometry SHOULD turn -- only
           the text is pinned. */
        const double viewTurn = qRadiansToDegrees(qAtan2(painter->transform().m12(),
                                                         painter->transform().m11()));
        auto drawLabel = [&](const QRect &box, const QString &text, const QStaticText &st) {
            if (box.isEmpty() || text.isEmpty())
                return;
            painter->save();
            if (qAbs(viewTurn) > 0.5)
            {
                painter->translate(box.center());
                painter->rotate(-viewTurn);
                painter->translate(-box.center());
            }
            painter->setFont(m_font);
            painter->setPen(QPen(Qt::NoPen));
            painter->setBrush(QBrush(QColor(33, 33, 33)));
            painter->drawRoundedRect(box, 2, 2);
            painter->setPen(QPen(Qt::white, 1));
            painter->drawStaticText(box.topLeft(), st);
            painter->restore();
        };
        drawLabel(m_labelRect, m_labelTextBelow, m_labelStaticBelow);
        drawLabel(m_labelRectAbove, m_labelTextAbove, m_labelStaticAbove);
    }
}

void MonitorFixtureItem::setMovable(bool movable, bool editable, bool aimable)
{
    setFlag(QGraphicsItem::ItemIsMovable, movable);
    setCursor(movable ? smallOpenHandCursor() : Qt::ArrowCursor);
    // Locking the layout (editable=false) also hides the facing arrows of
    // what isn't selected, and disables rig editing.
    m_editable = editable;
    m_aimable = aimable;
    if (!m_aimable)
        m_rotating = false;
    update();
}

void MonitorFixtureItem::setSnap(int divisions, qreal cellPixels, qreal xOffset, qreal yOffset)
{
    m_snapDivisions = divisions;
    m_snapCellPixels = cellPixels;
    m_snapXOffset = xOffset;
    m_snapYOffset = yOffset;
}

QVariant MonitorFixtureItem::itemChange(GraphicsItemChange change, const QVariant &value)
{
    // A drill-in (isolated) selection is transient: as soon as this fixture is
    // deselected, drop the isolated state so it doesn't linger.
    if (change == ItemSelectedHasChanged && !value.toBool())
        m_isolated = false;

    /* Bring a selected fixture to the front of its own kind.
     *
     *  An orthographic view flattens one axis away, so items that differ only
     *  along it land on exactly the same point -- in Side view every fixture on
     *  a left-right truss stacks up, and the mouse can only ever reach whichever
     *  one happens to be on top. Selecting one (from the layers tree, say) and
     *  then finding the drag grabs a different fixture is the same trap from the
     *  other side. Raising the selected one puts the thing you just chose under
     *  the pointer. Half a z-step, so it clears its peers without jumping above
     *  targets (3.0) or anything else with a deliberate layer. */
    if (change == ItemSelectedHasChanged)
        setZValue(value.toBool() ? 2.5 : 0.0);

    // Snapping is intentionally NOT done per-item here: quantising each
    // selected fixture independently during a drag scrambles a multi-
    // selection's relative layout. The view snaps the whole move as a group on
    // drop instead (MonitorGraphicsView::slotFixtureMoved).
    return QGraphicsItem::itemChange(change, value);
}

void MonitorFixtureItem::mousePressEvent(QGraphicsSceneMouseEvent *event)
{
    // Alt-drag on a moving head rotates its facing (panZeroDir) instead of
    // moving the item. Swallow the press so the base class doesn't start a move.
    // A lock leaves it alone: it holds where the light hangs, not its focus.
    m_dragMoved = false;   // a drag only counts once the pointer actually moves
    /* Or on the arrow's head, selected, with no modifier needed: the head is
       a handle. */
    const bool onHandle = event->button() == Qt::LeftButton && onFacingHandle(event->pos());
    if (onHandle || (facingTurnable() && event->button() == Qt::LeftButton && (event->modifiers() & Qt::AltModifier)))
    {
        prepareGeometryChange();          // room for the readout
        m_rotating = true;
        m_handleTurn = onHandle;
        m_facingAtPress = m_facingDeg;
        emit facingTurnStarted(m_fid);
        update();
        event->accept();
        return;
    }
    QGraphicsItem::mousePressEvent(event);
}

void MonitorFixtureItem::mouseMoveEvent(QGraphicsSceneMouseEvent *event)
{
    if (m_rotating)
    {
        /* In 15-degree steps, as the plot's other turns go; Shift turns it
           freely (as Alt-drag always has), and so does Alt on the handle
           (the turn knob's "no 15-degree steps"). */
        const bool free = (event->modifiers() & Qt::ShiftModifier)
                          || (m_handleTurn && (event->modifiers() & Qt::AltModifier));
        if (event->pos() != QPointF(m_width / 2.0, m_height / 2.0))
        {
            m_facingDeg = facingFor(event->pos(), !free);
            update();
        }
        event->accept();
        return;
    }
    m_dragMoved = true;   // real movement (only reaches here for a movable item)
    QGraphicsItem::mouseMoveEvent(event);
}

void MonitorFixtureItem::mouseReleaseEvent(QGraphicsSceneMouseEvent *event)
{
    if (m_rotating)
    {
        prepareGeometryChange();
        m_rotating = false;
        m_handleTurn = false;
        if (!qFuzzyCompare(1.0f + m_facingDeg, 1.0f + m_facingAtPress))
            commitFacing();
        emit facingTurnFinished(m_fid);
        update();
        event->accept();
        return;
    }
    QGraphicsItem::mouseReleaseEvent(event);
    setCursor((flags() & ItemIsMovable) ? smallOpenHandCursor() : Qt::ArrowCursor);
    // Only commit (and re-snap) a fixture that was actually DRAGGED while editable.
    // A plain click (select / double-click), or any interaction while the layout
    // is locked, must not move the fixture.
    if ((flags() & ItemIsMovable) && m_dragMoved)
        emit itemDropped(this);
    m_dragMoved = false;
}

void MonitorFixtureItem::hoverMoveEvent(QGraphicsSceneHoverEvent *event)
{
    const bool over = onFacingHandle(event->pos());
    if (over != m_overHandle)
    {
        m_overHandle = over;
        if (over)
            setCursor(Qt::PointingHandCursor);
        else
            setCursor((flags() & ItemIsMovable) ? smallOpenHandCursor() : Qt::ArrowCursor);
    }
    QGraphicsItem::hoverMoveEvent(event);
}

void MonitorFixtureItem::hoverLeaveEvent(QGraphicsSceneHoverEvent *event)
{
    if (m_overHandle)
    {
        m_overHandle = false;
        setCursor((flags() & ItemIsMovable) ? smallOpenHandCursor() : Qt::ArrowCursor);
    }
    QGraphicsItem::hoverLeaveEvent(event);
}

void MonitorFixtureItem::commitFacing()
{
    MonitorProperties *props = m_doc->monitorProperties();
    if (props == NULL)
        return;

    FixtureRigProps rp = props->fixtureRigProps(m_fid);
    rp.panZeroDir = m_facingDeg;
    props->setFixtureRigProps(m_fid, rp);
    m_doc->setModified();
}

void MonitorFixtureItem::contextMenuEvent(QGraphicsSceneContextMenuEvent *event)
{
    MonitorProperties *props = m_doc->monitorProperties();
    if (props == NULL)
    {
        event->ignore();
        return;
    }
    FixtureRigProps rp = props->fixtureRigProps(m_fid);

    QMenu menu;
    // Facing (pan-zero direction) quick-set for moving heads, locked or not.
    QAction *faceDS = NULL, *faceSR = NULL, *faceUS = NULL, *faceSL = NULL;
    if (facingTurnable())
    {
        QMenu *fm = menu.addMenu(tr("Facing (Pan Zero)"));
        faceDS = fm->addAction(tr("Downstage (0°)"));
        faceSR = fm->addAction(tr("Stage Right (90°)"));
        faceUS = fm->addAction(tr("Upstage (180°)"));
        faceSL = fm->addAction(tr("Stage Left (270°)"));
        fm->addSeparator();
        QAction *hint = fm->addAction(tr("…or drag its arrow's head, or Alt-drag"));
        hint->setEnabled(false);
    }

    // Truss unbind (only when assigned, and only while unlocked).
    QAction *removeAct = NULL;
    if (m_editable && rp.trussId != Truss::invalidId())
    {
        Truss *t = props->truss(rp.trussId);
        QString trussName = t ? t->name() : tr("truss");
        removeAct = menu.addAction(tr("Unmount from “%1”").arg(trussName));
    }

    // Mounting height (Z) — used by the elevation views.
    QAction *heightAct = NULL;
    if (m_editable)
    {
        heightAct = menu.addAction(mountingHeightText(props, m_fid));
    }

    /* The canon (docs/design/CONTEXT_MENUS.md): this editor's own -- facing,
       the truss, the height -- on top, then the fixture's own menu, as
       everywhere (ContextMenus::rig): Locate and Why Is This On? whether or
       not the rig is unlocked, for the whole selection. */
    ContextMenu::fileAsPlace(&menu);
    {
        QList<quint32> ids;
        if (scene() != NULL)
        {
            foreach (QGraphicsItem *gi, scene()->selectedItems())
            {
                MonitorFixtureItem *fi = dynamic_cast<MonitorFixtureItem *>(gi);
                if (fi != NULL && !ids.contains(fi->fixtureID()))
                    ids << fi->fixtureID();
            }
        }
        if (!ids.contains(m_fid))
            ids = { m_fid };
        ContextMenu cm(&menu);
        ContextMenus::RigPlace rig;
        rig.editable = m_editable;
        rig.offerNumber = true;
        const quint32 fid = m_fid;
        rig.changed = [this, fid]() { emit mountingChanged(fid); };
        ContextMenus::rig(cm, m_doc, QList<quint32>(), ids, rig);
    }

    if (menu.isEmpty())
    {
        event->ignore();
        return;
    }

    QAction *chosen = AppUtil::execMenuFor(&menu, this, event->screenPos());
    if (chosen == NULL)
    {
        event->accept();
        return;
    }

    if (chosen == removeAct)
    {
        FixtureRigProps cleared;  // trussId defaults to Truss::invalidId()
        props->setFixtureRigProps(m_fid, cleared);
        m_doc->setModified();
    }
    else if (chosen == faceDS) { m_facingDeg = 0.0f;   commitFacing(); update(); }
    else if (chosen == faceSR) { m_facingDeg = 90.0f;  commitFacing(); update(); }
    else if (chosen == faceUS) { m_facingDeg = 180.0f; commitFacing(); update(); }
    else if (chosen == faceSL) { m_facingDeg = 270.0f; commitFacing(); update(); }
    else if (chosen == heightAct)
    {
        if (askMountingHeight(nullptr, props, m_fid))
        {
            m_doc->setModified();
            emit mountingChanged(m_fid);
        }
    }
    event->accept();
}

QString MonitorFixtureItem::mountingHeightText(const MonitorProperties *props, quint32 fid)
{
    // In Settings > Units, never the grid's: "(12' 6\")", "(3.81 m)".
    const double mm = double(props->fixturePosition(fid, 0, 0).z());
    return tr("Set Mounting Height… (%1)").arg(MeasurementUnits::formatLength(mm));
}

bool MonitorFixtureItem::askMountingHeight(QWidget *parent, MonitorProperties *props, quint32 fid)
{
    const QVector3D cur = props->fixturePosition(fid, 0, 0);
    bool ok = false;
    // From the stage deck (0); below it only as far as a house floor goes.
    const double mm = LengthInputDialog::getMillimetres(parent, tr("Mounting Height"),
                                                        tr("Height above the stage deck:"),
                                                        double(cur.z()), double(props->lowestGround()) * 1000.0,
                                                        100000.0, &ok);
    if (!ok)
        return false;
    QVector3D np = cur;
    np.setZ(float(mm));
    props->setFixturePosition(fid, 0, 0, np);
    return true;
}

/* DMX to degrees, centred. Over the channel's pointing band when it has one
   (Fixture::positionBand()): a head whose 128-255 spins it points with 0-127
   only, so its centre is 64, not 128. Without one, the stock mapping. */
static qreal bandDegrees(uchar value, uchar lo, uchar hi, int maxDegrees)
{
    if (lo == 0 && hi == 255)
        return ((double)value * maxDegrees) / 256.0 - (maxDegrees / 2);
    const double frac = hi > lo ? qBound(0.0, double(int(value) - lo) / double(hi - lo), 1.0) : 0.0;
    return frac * maxDegrees - (maxDegrees / 2.0);
}

void MonitorFixtureItem::computeTiltPosition(FixtureHead *h, uchar value)
{
    h->m_tiltDegrees = bandDegrees(value, h->m_tiltBandLo, h->m_tiltBandHi, h->m_tiltMaxDegrees);
}

void MonitorFixtureItem::computePanPosition(FixtureHead *h, uchar value)
{
    h->m_panDegrees = bandDegrees(value, h->m_panBandLo, h->m_panBandHi, h->m_panMaxDegrees);
}
