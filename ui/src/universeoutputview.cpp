/*
  Q Light Controller Plus
  universeoutputview.cpp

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

#include <QHelpEvent>
#include <QVBoxLayout>
#include <QPainter>
#include <QPaintEvent>
#include <algorithm>
#include <QToolTip>
#include <QLabel>
#include <QTimer>

#include "universeoutputview.h"
#include "inputoutputmap.h"
#include "qlcchannel.h"
#include "qlcfixturemode.h"
#include <QMouseEvent>
#include <QInputDialog>
#include <QApplication>
#include "testchannels.h"
#include "universe.h"
#include "outputpatch.h"
#include "fixture.h"
#include "doc.h"

static const int MAX_COLS = 16;
static const int MIN_COLS = 4;
static const int CELL_W = 34;
static const int LABEL_H = 10;         // a strip over each row: the fixtures' names
static const int CELL_H = 34 + LABEL_H; // the strip, then number, the value
static const int TOP = 34;          // under the header
static const int LEFT = 34;         // room for the row's first channel number
static const int LEGEND_ROW = 16;   // one line of the legend under the grid

UniverseOutputView::UniverseOutputView(Doc *doc, QWidget *parent)
    : QWidget(parent)
    , m_doc(doc)
    , m_universe(Universe::invalid())
{
    setObjectName("universeOutputView");
    setMouseTracking(true);
    m_header = new QLabel(this);
    // Within the grid's width: never past the view's own edge.
    m_header->setGeometry(6, 4, LEFT + m_cols * CELL_W - 4, 24);
    m_header->setStyleSheet("QLabel { color: #c8ccd6; font-weight: bold; }");

    /* Universes write up to the tick rate; the grid is repainted at most
       fifteen times a second, and only when something changed. */
    m_repaint = new QTimer(this);
    m_repaint->setInterval(66);
    connect(m_repaint, &QTimer::timeout, this, [this]() {
        if (m_dirty)
        {
            m_dirty = false;
            update();
        }
    });
    m_repaint->start();

    // Held channels are outlined; the map follows Test going on and off.
    connect(m_doc->testChannels(), &TestChannels::changed, this, [this]() {
        if (!m_doc->testChannels()->isOn())
            m_dragChannel = -1;
        update();
    });
    // A patch change redraws the groups; the runs are worked out once, then.
    connect(m_doc, &Doc::fixtureAdded, this, [this]() { invalidateRuns(); });
    connect(m_doc, &Doc::fixtureRemoved, this, [this]() { invalidateRuns(); });
    connect(m_doc, &Doc::fixtureChanged, this, [this]() { invalidateRuns(); });
    connect(m_doc, &Doc::fixturesPatched, this, [this]() { invalidateRuns(); });
    connect(m_doc->inputOutputMap(), &InputOutputMap::universeWritten,
            this, &UniverseOutputView::slotUniverseWritten);
    connect(m_doc->inputOutputMap(), &InputOutputMap::outputPatchChanged, this, [this](quint32 universe) {
        if (universe == m_universe)
            updateHeader();
    });
    updateHeader();
}

QSize UniverseOutputView::sizeHint() const
{
    return QSize(widthFor(m_cols), TOP + rows() * CELL_H + 8 + legendHeight());
}

QSize UniverseOutputView::minimumSizeHint() const
{
    return QSize(widthFor(m_cols), TOP + 8 * CELL_H);
}

int UniverseOutputView::widthFor(int columns)
{
    return LEFT + columns * CELL_W + 8;
}

int UniverseOutputView::rows() const
{
    return (512 + m_cols - 1) / m_cols;
}

void UniverseOutputView::fitWidth(int width)
{
    /* As many channels a row as the width holds, up to sixteen: a narrow
       window gives the grid fewer columns, never the settings beside it. */
    const int cols = qBound(MIN_COLS, (width - LEFT - 8) / CELL_W, MAX_COLS);
    if (cols == m_cols)
        return;
    m_cols = cols;
    invalidateRuns();
    m_header->setGeometry(6, 4, LEFT + m_cols * CELL_W - 4, 24);
    showHeader(m_headerText);
    resize(sizeHint());
    updateGeometry();
    update();
}

void UniverseOutputView::setUniverse(quint32 universe)
{
    m_universe = universe;
    m_hasSelected = false;
    invalidateRuns();
    m_values = QByteArray(512, char(0));
    // What it is sending now, not only once it next changes.
    InputOutputMap *io = m_doc->inputOutputMap();
    if (universe != Universe::invalid() && universe < io->universesCount())
    {
        QList<Universe *> ua = io->claimUniverses();
        if (int(universe) < ua.size() && ua.at(int(universe)) != nullptr)
        {
            const QByteArray *post = ua.at(int(universe))->postGMValues();
            if (post != nullptr)
                m_values.replace(0, qMin(512, post->size()), post->left(512));
        }
        io->releaseUniverses(false);
    }
    updateHeader();
    update();
}

void UniverseOutputView::slotUniverseWritten(quint32 index, const QByteArray &data)
{
    if (index != m_universe)
        return;
    if (m_values.size() != 512)
        m_values = QByteArray(512, char(0));
    // Only the channels in use are written; the rest stay as they were (0).
    m_values.replace(0, qMin(512, data.size()), data.left(512));
    m_dirty = true;
}

void UniverseOutputView::updateHeader()
{
    InputOutputMap *io = m_doc->inputOutputMap();
    if (m_universe == Universe::invalid() || m_universe >= io->universesCount())
    {
        showHeader(tr("Select a universe to see what it sends"));
        return;
    }
    QString name = io->getUniverseNameByIndex(int(m_universe));
    if (name.isEmpty())
        name = tr("Universe %1").arg(m_universe + 1);
    /* Off the network, or its device unplugged, is the footer's to say; with
       no output at all it never sends, and the map is what it would. */
    bool out = false, waiting = false;
    const QList<Universe *> all = io->universes();
    if (int(m_universe) < all.size() && all.at(int(m_universe)) != nullptr)
    {
        const Universe *u = all.at(int(m_universe));
        for (int i = 0; i < u->outputPatchesCount(); ++i)
        {
            const OutputPatch *op = u->outputPatch(i);
            if (op == nullptr)
                continue;
            waiting = waiting || op->isPending();
            out = out || (op->plugin() != nullptr && !op->isPending());
        }
    }
    showHeader(out ? tr("%1 — sending").arg(name)
               : waiting ? tr("%1 — its output isn't here: preview only").arg(name)
                         : tr("%1 — not patched: preview only").arg(name));
}

/* A universe's name can be longer than four columns are wide: the header
   then ends in "…" and its tooltip has the whole line. */
void UniverseOutputView::showHeader(const QString &text)
{
    m_headerText = text;
    const bool wasLit = hoveredRun() >= 0;
    m_hovered = -1;
    if (wasLit)
        update();
    const QString shown = m_header->fontMetrics().elidedText(text, Qt::ElideRight,
                                                             m_header->width());
    m_header->setText(shown);
    m_header->setToolTip(shown == text ? QString() : text);
}

QRect UniverseOutputView::cellRect(int channel) const
{
    return QRect(LEFT + (channel % m_cols) * CELL_W, TOP + (channel / m_cols) * CELL_H + LABEL_H,
                 CELL_W - 2, CELL_H - LABEL_H - 2);
}

int UniverseOutputView::channelAt(const QPoint &pos) const
{
    if (pos.x() < LEFT || pos.y() < TOP)
        return -1;
    const int c = (pos.x() - LEFT) / CELL_W, r = (pos.y() - TOP) / CELL_H;
    if (c >= m_cols)
        return -1;
    const int ch = r * m_cols + c;
    return (ch >= 0 && ch < 512) ? ch : -1;
}

/* What a channel is, from its definition's group and colour the way the
   Simple Desk reads them. */
UniverseOutputView::Kind UniverseOutputView::kindOf(const QLCChannel *qc)
{
    if (qc == nullptr)
        return Plain;
    const bool light = qc->group() == QLCChannel::Intensity || qc->group() == QLCChannel::Colour;
    if (light && qc->colour() != QLCChannel::NoColour)
    {
        switch (qc->colour())
        {
            case QLCChannel::Red: return Red;
            case QLCChannel::Green: return Green;
            case QLCChannel::Blue: return Blue;
            case QLCChannel::Amber: return Amber;
            case QLCChannel::White: return White;
            case QLCChannel::UV: return UV;
            case QLCChannel::Cyan: return Cyan;
            case QLCChannel::Magenta: return Magenta;
            case QLCChannel::Yellow: return Yellow;
            case QLCChannel::Lime: return Lime;
            case QLCChannel::Indigo: return Indigo;
            default: break;
        }
    }
    switch (qc->group())
    {
        case QLCChannel::Intensity: return Dimmer;
        case QLCChannel::Pan: return Pan;
        case QLCChannel::Tilt: return Tilt;
        case QLCChannel::Colour: return ColourWheel;
        case QLCChannel::Gobo: return Gobo;
        case QLCChannel::Shutter: return Shutter;
        case QLCChannel::Speed: return Speed;
        case QLCChannel::Prism: return PrismKind;
        case QLCChannel::Beam: return BeamKind;
        case QLCChannel::Effect: return EffectKind;
        default: return OtherKind;
    }
}

QColor UniverseOutputView::emitterColour(Kind kind)
{
    switch (kind)
    {
        case Red: return QColor(255, 40, 40);
        case Green: return QColor(40, 225, 70);
        case Blue: return QColor(70, 100, 255);
        case Amber: return QColor(255, 150, 0);
        case White: return QColor(240, 240, 240);
        case UV: return QColor(150, 40, 230);
        case Cyan: return QColor(0, 220, 230);
        case Magenta: return QColor(240, 40, 220);
        case Yellow: return QColor(250, 230, 30);
        case Lime: return QColor(170, 250, 50);
        case Indigo: return QColor(90, 40, 170);
        default: return QColor();
    }
}

/* The channel's block: a dull shade of its colour at 0 up to the bright one
   at 255; the dimmer a grey ramp. Pan, tilt and the rest are drawn as marks. */
QColor UniverseOutputView::fillFor(Kind kind, int v)
{
    const double t = v / 255.0;
    if (kind == Dimmer)
    {
        const int g = qRound(46 + t * 190);
        return QColor(g, g, g);
    }
    const QColor c = emitterColour(kind);
    if (!c.isValid())
        return QColor(44, 48, 58);
    const QColor dull(34, 36, 42);
    const double k = 0.22 + 0.78 * t;
    return QColor(qRound(dull.red() + (c.red() - dull.red()) * k),
                  qRound(dull.green() + (c.green() - dull.green()) * k),
                  qRound(dull.blue() + (c.blue() - dull.blue()) * k));
}

static const QColor kMark(120, 200, 255);

/* The mark of a channel that is not an emitter: an arrow for pan (left and
   right, placed by the value) and tilt (up and down), a small shape for the
   rest, brighter the higher the value. */
void UniverseOutputView::paintMark(QPainter &p, Kind kind, const QRect &cell, int v)
{
    const double t = v / 255.0;
    QColor c = kMark;
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    const QPoint mid = cell.center() + QPoint(0, 1);
    if (kind == Pan)
    {
        const int x = cell.left() + 8 + qRound(t * (cell.width() - 16));
        const int y = mid.y();
        p.setPen(QPen(c, 2));
        p.drawLine(x - 5, y, x + 5, y);
        p.setPen(Qt::NoPen);
        p.setBrush(c);
        p.drawPolygon(QPolygon({ QPoint(x - 8, y), QPoint(x - 4, y - 3), QPoint(x - 4, y + 3) }));
        p.drawPolygon(QPolygon({ QPoint(x + 8, y), QPoint(x + 4, y - 3), QPoint(x + 4, y + 3) }));
    }
    else if (kind == Tilt)
    {
        const int x = mid.x();
        const int y = cell.bottom() - 8 - qRound(t * (cell.height() - 16));
        p.setPen(QPen(c, 2));
        p.drawLine(x, y - 5, x, y + 5);
        p.setPen(Qt::NoPen);
        p.setBrush(c);
        p.drawPolygon(QPolygon({ QPoint(x, y - 8), QPoint(x - 3, y - 4), QPoint(x + 3, y - 4) }));
        p.drawPolygon(QPolygon({ QPoint(x, y + 8), QPoint(x - 3, y + 4), QPoint(x + 3, y + 4) }));
    }
    else
    {
        c.setAlpha(90 + qRound(165 * t));
        p.setPen(QPen(c, 1.5));
        p.setBrush(Qt::NoBrush);
        switch (kind)
        {
            case Gobo: p.drawEllipse(mid, 5, 5); break;
            case ColourWheel:
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(240, 180, 60, c.alpha()));
                p.drawPie(QRect(mid.x() - 5, mid.y() - 5, 10, 10), 0, 16 * 180);
                p.setBrush(QColor(80, 160, 240, c.alpha()));
                p.drawPie(QRect(mid.x() - 5, mid.y() - 5, 10, 10), 16 * 180, 16 * 180);
                break;
            case Shutter:
                p.drawLine(mid.x() - 5, mid.y() - 3, mid.x() + 5, mid.y() - 3);
                p.drawLine(mid.x() - 5, mid.y(), mid.x() + 5, mid.y());
                p.drawLine(mid.x() - 5, mid.y() + 3, mid.x() + 5, mid.y() + 3);
                break;
            case Speed:
                p.drawPolyline(QPolygon({ QPoint(mid.x() - 5, mid.y() - 4), QPoint(mid.x(), mid.y()),
                                          QPoint(mid.x() - 5, mid.y() + 4) }));
                p.drawPolyline(QPolygon({ QPoint(mid.x(), mid.y() - 4), QPoint(mid.x() + 5, mid.y()),
                                          QPoint(mid.x(), mid.y() + 4) }));
                break;
            case PrismKind:
                p.drawPolygon(QPolygon({ QPoint(mid.x(), mid.y() - 5), QPoint(mid.x() - 5, mid.y() + 4),
                                         QPoint(mid.x() + 5, mid.y() + 4) }));
                break;
            case BeamKind:
                p.drawPolygon(QPolygon({ QPoint(mid.x(), mid.y() - 5), QPoint(mid.x() + 5, mid.y()),
                                         QPoint(mid.x(), mid.y() + 5), QPoint(mid.x() - 5, mid.y()) }));
                break;
            case EffectKind:
                p.drawLine(mid.x() - 5, mid.y(), mid.x() + 5, mid.y());
                p.drawLine(mid.x(), mid.y() - 5, mid.x(), mid.y() + 5);
                break;
            default:
                p.drawLine(mid.x() - 4, mid.y(), mid.x() + 4, mid.y());
                break;
        }
    }
    p.restore();
}

/* What the colours mean: one small entry a kind, laid out in as many lines as
   the width needs. */
/** @a kind: a UniverseOutputView::Kind, or -1 the fixture's outline, -2 the overlap's */
struct LegendEntry { int kind; const char *text; };

static const LegendEntry *legendEntries(int *n)
{
    static const LegendEntry e[] = {
        { UniverseOutputView::Red, QT_TRANSLATE_NOOP("UniverseOutputView", "Red") },
        { UniverseOutputView::Green, QT_TRANSLATE_NOOP("UniverseOutputView", "Green") },
        { UniverseOutputView::Blue, QT_TRANSLATE_NOOP("UniverseOutputView", "Blue") },
        { UniverseOutputView::Amber, QT_TRANSLATE_NOOP("UniverseOutputView", "Amber") },
        { UniverseOutputView::White, QT_TRANSLATE_NOOP("UniverseOutputView", "White") },
        { UniverseOutputView::UV, QT_TRANSLATE_NOOP("UniverseOutputView", "UV") },
        { UniverseOutputView::Dimmer, QT_TRANSLATE_NOOP("UniverseOutputView", "Dimmer") },
        { UniverseOutputView::Pan, QT_TRANSLATE_NOOP("UniverseOutputView", "Pan") },
        { UniverseOutputView::Tilt, QT_TRANSLATE_NOOP("UniverseOutputView", "Tilt") },
        { UniverseOutputView::Gobo, QT_TRANSLATE_NOOP("UniverseOutputView", "Other (gobo, mode…)") },
        { -1, QT_TRANSLATE_NOOP("UniverseOutputView", "One fixture (outlined)") },
        { -2, QT_TRANSLATE_NOOP("UniverseOutputView", "Overlap (two fixtures)") },
    };
    *n = int(sizeof(e) / sizeof(e[0]));
    return e;
}

int UniverseOutputView::legendHeight() const
{
    int n = 0;
    const LegendEntry *e = legendEntries(&n);
    const QFontMetrics fm(font());
    int x = LEFT, lines = 1;
    for (int i = 0; i < n; ++i)
    {
        const int w = 16 + fm.horizontalAdvance(tr(e[i].text)) + 12;
        if (x + w > widthFor(m_cols) - 8 && x > LEFT)
        {
            x = LEFT;
            ++lines;
        }
        x += w;
    }
    return (lines + 1) * LEGEND_ROW + 6;          // + the note line
}

void UniverseOutputView::paintLegend(QPainter &p, int top)
{
    int n = 0;
    const LegendEntry *e = legendEntries(&n);
    QFont f = font();
    f.setPointSizeF(qMax(7.0, f.pointSizeF() - 2.0));
    p.setFont(f);
    const QFontMetrics fm(f);
    int x = LEFT, y = top;
    for (int i = 0; i < n; ++i)
    {
        const QString label = tr(e[i].text);
        const int w = 16 + fm.horizontalAdvance(label) + 12;
        if (x + w > widthFor(m_cols) - 8 && x > LEFT)
        {
            x = LEFT;
            y += LEGEND_ROW;
        }
        const QRect sw(x, y + 2, 12, 12);
        if (e[i].kind == -1)
        {
            // A fixture's outline round its run of channels.
            p.fillRect(sw, QColor(34, 36, 42));
            p.setPen(QPen(QColor(140, 170, 215), 1));
            p.setBrush(Qt::NoBrush);
            p.drawRect(sw.adjusted(0, 0, -1, -1));
        }
        else if (e[i].kind == -2)
        {
            p.fillRect(sw, QColor(235, 60, 60, 110));
            p.setPen(QPen(QColor(235, 60, 60), 2));
            p.setBrush(Qt::NoBrush);
            p.drawRect(sw.adjusted(1, 1, -1, -1));
        }
        else if (e[i].kind == Pan || e[i].kind == Tilt || e[i].kind == Gobo)
        {
            p.fillRect(sw, QColor(44, 48, 58));
            paintMark(p, e[i].kind == Gobo ? OtherKind : Kind(e[i].kind), sw, 128);
        }
        else
        {
            p.fillRect(sw, fillFor(Kind(e[i].kind), 255));
        }
        p.setPen(QColor(150, 154, 166));
        p.drawText(QRect(x + 16, y, w - 16, LEGEND_ROW), Qt::AlignLeft | Qt::AlignVCenter, label);
        x += w;
    }
    // What the shapes and shades mean.
    p.setPen(QColor(120, 124, 134));
    const QString note = fm.elidedText(tr("Arrows: pan (left-right) and tilt (up-down). The shade is the value. Click a fixture to light its run."),
                                       Qt::ElideRight, widthFor(m_cols) - LEFT - 8);
    p.drawText(QRect(LEFT, y + LEGEND_ROW, widthFor(m_cols) - LEFT - 8, LEGEND_ROW),
               Qt::AlignLeft | Qt::AlignVCenter, note);
}

QString UniverseOutputView::describe(int ch) const
{
    if (ch < 0 || ch >= 512 || m_universe == Universe::invalid())
        return QString();
    const int ri = runAt(ch);
    Fixture *fx = ri >= 0 ? m_doc->fixture(m_runs.at(ri).fixtureId) : nullptr;
    if (fx != nullptr)
    {
        const int off = ch - int(fx->address());
        const int a = int(fx->address()) + 1;
        const int last = qMin(512, a + int(fx->channels()) - 1);
        const QLCChannel *qc = fx->channel(quint32(off));
        QString what = tr("ch %1").arg(off + 1);
        if (qc != nullptr && !qc->name().isEmpty())
            what += QStringLiteral(" ") + qc->name();
        QString text = tr("%1 · %2 (%3-%4) · %5").arg(ch + 1).arg(fx->name()).arg(a).arg(last).arg(what);
        // And the mode it is in, as the Simple Desk names it.
        if (fx->fixtureMode() != nullptr && !fx->fixtureMode()->name().isEmpty())
            text += tr(" · mode %1").arg(fx->fixtureMode()->name());
        // Two fixtures on one address: say whose.
        if (overlapsAt(ch))
        {
            QStringList others;
            for (int i = 0; i < m_runs.size(); ++i)
                if (i != ri && m_runs.at(i).first <= ch && ch <= m_runs.at(i).last)
                    others << m_runs.at(i).name;
            text += tr(" · OVERLAPS %1").arg(others.join(QStringLiteral(", ")));
        }
        return text;
    }
    // The free run it sits in: what someone patching is looking for.
    int from = ch, to = ch;
    while (from > 0 && m_runOf.at(from - 1) < 0)
        --from;
    while (to < 511 && m_runOf.at(to + 1) < 0)
        ++to;
    const int n = to - from + 1;
    return tr("%1 · free %2-%3, %4").arg(ch + 1).arg(from + 1).arg(to + 1)
        .arg(n == 1 ? tr("1 channel") : tr("%1 channels").arg(n));
}

void UniverseOutputView::hoverChannel(int ch)
{
    if (ch == m_hovered)
        return;
    if (ch < 0)
    {
        showHeader(m_headerText);           // its own line back
        return;
    }
    const int before = hoveredRun();
    m_hovered = ch;
    if (hoveredRun() != before)
        update();
    const QString text = describe(ch);
    m_header->setText(m_header->fontMetrics().elidedText(text, Qt::ElideRight, m_header->width()));
    m_header->setToolTip(QString());
}

void UniverseOutputView::setTestMode(bool on)
{
    m_testMode = on;
    m_dragChannel = -1;
    setCursor(on ? Qt::PointingHandCursor : Qt::ArrowCursor);
    update();
}

int UniverseOutputView::valueAtY(const QRect &cell, int y)
{
    const double t = double(y - cell.top()) / qMax(1, cell.height() - 1);
    return qBound(0, qRound(255.0 * (1.0 - t)), 255);
}

/* Set @p channel from where the pointer is, through Test mode (the engine
   refuses when it is off or in Operate; the banner says why). */
void UniverseOutputView::applyTest(int channel, int y)
{
    if (!m_testMode || channel < 0 || m_universe == Universe::invalid())
        return;
    m_doc->testChannels()->setValue(m_universe, quint32(channel), uchar(valueAtY(cellRect(channel), y)));
}

void UniverseOutputView::mousePressEvent(QMouseEvent *e)
{
    const int ch = m_universe == Universe::invalid() ? -1 : channelAt(e->pos());
    if (m_testMode && ch >= 0 && e->button() == Qt::LeftButton)
    {
        /* A click waits out the double-click interval before it sets the value:
           a double-click (type a number) must not send its first click's value
           to the rig first. A drag sets it at once. */
        m_dragChannel = ch;
        m_pressY = e->pos().y();
        m_pendingClick = true;
        QTimer::singleShot(QApplication::doubleClickInterval(), this, [this, ch]() {
            if (m_pendingClick && m_testMode)
                applyTest(ch, m_pressY);
            m_pendingClick = false;
        });
        return;
    }
    if (m_testMode && ch >= 0 && e->button() == Qt::RightButton)
    {
        m_doc->testChannels()->release(m_universe, quint32(ch));
        return;
    }
    if (!m_testMode && e->button() == Qt::LeftButton)
    {
        const int ri = ch >= 0 ? runAt(ch) : -1;
        selectFixture(ri >= 0 ? m_runs.at(ri).fixtureId : quint32(0xffffffff));
    }
    QWidget::mousePressEvent(e);
}

void UniverseOutputView::mouseReleaseEvent(QMouseEvent *e)
{
    m_dragChannel = -1;
    QWidget::mouseReleaseEvent(e);
}

void UniverseOutputView::mouseDoubleClickEvent(QMouseEvent *e)
{
    const int ch = m_universe == Universe::invalid() ? -1 : channelAt(e->pos());
    if (!m_testMode || ch < 0 || e->button() != Qt::LeftButton)
    {
        QWidget::mouseDoubleClickEvent(e);
        return;
    }
    m_pendingClick = false;                // the first click's value is never sent
    bool ok = false;
    const int now = uchar(ch < m_values.size() ? m_values.at(ch) : char(0));
    const int v = QInputDialog::getInt(this, tr("Test channel"),
                                       tr("Value for channel %1 (0-255):").arg(ch + 1), now, 0, 255, 1, &ok);
    if (ok)
        m_doc->testChannels()->setValue(m_universe, quint32(ch), uchar(v));
}

void UniverseOutputView::mouseMoveEvent(QMouseEvent *e)
{
    if (m_testMode && m_dragChannel >= 0 && (e->buttons() & Qt::LeftButton))
    {
        m_pendingClick = false;
        applyTest(m_dragChannel, e->pos().y());
        return;
    }
    /* At once, on the header line: no wait for a tooltip ("show the
       address of the moused over block"). */
    hoverChannel(m_universe == Universe::invalid() ? -1 : channelAt(e->pos()));
    QWidget::mouseMoveEvent(e);
}

void UniverseOutputView::leaveEvent(QEvent *e)
{
    hoverChannel(-1);
    QWidget::leaveEvent(e);
}

bool UniverseOutputView::event(QEvent *e)
{
    if (e->type() == QEvent::ToolTip)
    {
        QHelpEvent *he = static_cast<QHelpEvent *>(e);
        const int ch = channelAt(he->pos());
        if (ch < 0 || m_universe == Universe::invalid())
        {
            QToolTip::hideText();
            return true;
        }
        const int v = uchar(ch < m_values.size() ? m_values.at(ch) : char(0));
        const QString text = describe(ch) + QStringLiteral("\n")
                             + tr("Sending %1 (%2%)").arg(v).arg(qRound(v * 100.0 / 255.0));
        QToolTip::showText(he->globalPos(), text, this);
        return true;
    }
    return QWidget::event(e);
}

/* ---- fixture runs: worked out once per universe / patch change ---- */

static QFont labelFont(const QFont &base)
{
    QFont f = base;
    f.setPointSizeF(qMax(6.5, f.pointSizeF() - 3.0));
    return f;
}

/* What a run's label says in @p width pixels: the name, else the name cut
   short with "…" (at least three letters), else "#id", else nothing. */
static QString fitLabel(const QString &name, quint32 id, int width, const QFontMetrics &fm)
{
    if (width <= 0)
        return QString();
    if (!name.isEmpty() && fm.horizontalAdvance(name) <= width)
        return name;
    const QString cut = fm.elidedText(name, Qt::ElideRight, width);
    if (cut.size() >= 4 && cut.endsWith(QChar(0x2026)))
        return cut;
    const QString tag = QStringLiteral("#%1").arg(id);
    return fm.horizontalAdvance(tag) <= width ? tag : QString();
}

void UniverseOutputView::invalidateRuns()
{
    m_runsDirty = true;
    update();
}

void UniverseOutputView::rebuildRuns() const
{
    if (!m_runsDirty)
        return;
    m_runsDirty = false;
    m_runs.clear();
    m_runOf = QVector<int>(512, -1);
    m_overlap = QVector<quint8>(512, 0);
    m_kind = QVector<quint8>(512, quint8(Plain));
    if (m_universe == Universe::invalid())
        return;
    QList<Fixture *> fixtures;
    foreach (Fixture *fx, m_doc->fixtures())
        if (fx->isPatched() && fx->universe() == m_universe && fx->channels() > 0 && fx->address() < 512)
            fixtures << fx;
    std::stable_sort(fixtures.begin(), fixtures.end(),
                     [](Fixture *a, Fixture *b) { return a->address() < b->address(); });
    const QFontMetrics fm(labelFont(font()));
    foreach (Fixture *fx, fixtures)
    {
        Run r;
        r.fixtureId = fx->id();
        r.name = fx->name();
        r.first = int(fx->address());
        r.last = qMin(511, r.first + int(fx->channels()) - 1);
        const int idx = m_runs.size();
        for (int ch = r.first; ch <= r.last; ++ch)
        {
            if (m_runOf.at(ch) >= 0)
            {
                // Two fixtures on this address.
                m_overlap[ch] = quint8(qMin(255, m_overlap.at(ch) + 1));
                r.overlaps = true;
                m_runs[m_runOf.at(ch)].overlaps = true;
            }
            m_runOf[ch] = idx;
            m_kind[ch] = quint8(kindOf(fx->channel(quint32(ch - r.first))));
        }
        // The label has the first row's share of the run to sit in.
        const int firstCol = r.first % m_cols;
        const int onRow = qMin(r.last - r.first + 1, m_cols - firstCol);
        r.label = fitLabel(r.name, r.fixtureId, onRow * CELL_W - 6, fm);
        m_runs.append(r);
    }
}

const QVector<UniverseOutputView::Run> &UniverseOutputView::runs() const
{
    rebuildRuns();
    return m_runs;
}

int UniverseOutputView::runAt(int channel) const
{
    rebuildRuns();
    return (channel >= 0 && channel < 512) ? m_runOf.at(channel) : -1;
}

bool UniverseOutputView::overlapsAt(int channel) const
{
    rebuildRuns();
    return channel >= 0 && channel < 512 && m_overlap.at(channel) > 0;
}

int UniverseOutputView::hoveredRun() const
{
    return m_hovered >= 0 ? runAt(m_hovered) : -1;
}

int UniverseOutputView::selectedRun() const
{
    rebuildRuns();
    if (!m_hasSelected)
        return -1;
    for (int i = 0; i < m_runs.size(); ++i)
        if (m_runs.at(i).fixtureId == m_selectedId)
            return i;
    return -1;
}

void UniverseOutputView::selectFixture(quint32 fixtureId)
{
    const bool same = m_hasSelected && m_selectedId == fixtureId;
    const int before = selectedRun();
    m_hasSelected = false;
    for (const Run &r : runs())
        if (r.fixtureId == fixtureId && !same)
        {
            m_hasSelected = true;
            m_selectedId = fixtureId;
        }
    if (selectedRun() != before)
        update();
}

bool UniverseOutputView::isHighlighted(int run) const
{
    return run >= 0 && (run == hoveredRun() || run == selectedRun());
}

QRect UniverseOutputView::segmentRect(int run, int row, bool *openLeft, bool *openRight) const
{
    rebuildRuns();
    if (run < 0 || run >= m_runs.size())
        return QRect();
    const Run &r = m_runs.at(run);
    const int rowFirst = r.first / m_cols, rowLast = r.last / m_cols;
    if (row < rowFirst || row > rowLast)
        return QRect();
    const int c0 = (row == rowFirst) ? r.first % m_cols : 0;
    const int c1 = (row == rowLast) ? r.last % m_cols : m_cols - 1;
    if (openLeft != nullptr)
        *openLeft = row > rowFirst;
    if (openRight != nullptr)
        *openRight = row < rowLast;
    return cellRect(row * m_cols + c0).united(cellRect(row * m_cols + c1));
}

QColor UniverseOutputView::outlineColour(int run) const
{
    rebuildRuns();
    if (run >= 0 && run < m_runs.size() && m_runs.at(run).overlaps)
        return QColor(235, 60, 60);
    return (run % 2) ? QColor(225, 185, 120) : QColor(140, 170, 215);
}

/* The grid sits on a dark canvas in both themes; what follows the app is the
   lit run's colour (the palette's highlight, brightened to stay visible). */
static QColor litColour(const QPalette &pal)
{
    QColor c = pal.color(QPalette::Highlight);
    if (c.lightness() < 170)
        c.setHsl(c.hslHue(), qMax(120, c.hslSaturation()), 170);
    return c;
}

/* Under the blocks: each fixture's tint (alternating, so neighbours are told
   apart); over them: the outline, an open-ended bracket where a run wraps, the
   lit run's veil, and its name in the strip above. */
void UniverseOutputView::paintRuns(QPainter &p, const QRect &clip, bool outlines) const
{
    rebuildRuns();
    if (m_runs.isEmpty())
        return;
    const int rowLo = qMax(0, (clip.top() - TOP) / CELL_H);
    const int rowHi = qMin(rows() - 1, (clip.bottom() - TOP) / CELL_H);
    const QFont lf = labelFont(font());
    const QFontMetrics fm(lf);
    const QColor lit = litColour(palette());
    if (outlines)
        p.setFont(lf);
    for (int i = 0; i < m_runs.size(); ++i)
    {
        const Run &r = m_runs.at(i);
        const int r0 = qMax(rowLo, r.first / m_cols), r1 = qMin(rowHi, r.last / m_cols);
        if (r0 > r1)
            continue;
        const bool on = isHighlighted(i);
        QColor edge = outlineColour(i);
        QColor tint = edge;
        tint.setAlpha(r.overlaps ? 70 : 38);
        for (int row = r0; row <= r1; ++row)
        {
            bool openL = false, openR = false;
            const QRect seg = segmentRect(i, row, &openL, &openR);
            const QRect outer = seg.adjusted(-1, -1, 1, 1);
            if (!outlines)
            {
                // The tint takes the name's strip too, so a tab reads as part of the run.
                p.fillRect(outer.adjusted(0, -LABEL_H + 1, 0, 0), tint);
                continue;
            }
            const int w = on ? 2 : 1;
            const QColor line = on ? lit : edge;
            if (on)
                p.fillRect(seg, QColor(lit.red(), lit.green(), lit.blue(), 40));
            p.fillRect(QRect(outer.left(), outer.top(), outer.width(), w), line);
            p.fillRect(QRect(outer.left(), outer.bottom() - w + 1, outer.width(), w), line);
            if (!openL)
                p.fillRect(QRect(outer.left(), outer.top(), w, outer.height()), line);
            if (!openR)
                p.fillRect(QRect(outer.right() - w + 1, outer.top(), w, outer.height()), line);
            // The name: the run's own at its start, repeated where it wraps.
            QString label = (row == r.first / m_cols) ? r.label
                                                      : fitLabel(r.name, r.fixtureId, seg.width() - 4, fm);
            if (label.isEmpty() && on)
                label = fitLabel(r.name, r.fixtureId, seg.width() - 4, fm);
            if (!label.isEmpty())
            {
                p.setPen(on ? lit : edge.lighter(120));
                p.drawText(QRect(seg.left() + 1, seg.top() - LABEL_H, seg.width() - 2, LABEL_H),
                           Qt::AlignLeft | Qt::AlignVCenter, label);
            }
        }
    }
}

void UniverseOutputView::paintEvent(QPaintEvent *ev)
{
    QPainter p(this);
    p.fillRect(ev->rect(), QColor(24, 26, 31));
    if (m_universe == Universe::invalid())
        return;
    rebuildRuns();
    const QRect clip = ev->rect();

    QFont tiny = labelFont(font());
    QFont val = font();
    val.setPointSizeF(qMax(7.5, val.pointSizeF() - 1.5));
    val.setBold(true);

    // Row numbers down the side.
    p.setFont(tiny);
    p.setPen(QColor(120, 124, 134));
    for (int r = 0; r < rows(); ++r)
    {
        const QRect lab(0, TOP + r * CELL_H + LABEL_H, LEFT - 4, CELL_H - LABEL_H);
        if (lab.intersects(clip))
            p.drawText(lab, Qt::AlignRight | Qt::AlignVCenter, QString::number(rowStart(r)));
    }

    paintRuns(p, clip, false);
    const int first = qMax(0, (clip.top() - TOP) / CELL_H * m_cols);
    const int lastCh = qMin(511, ((clip.bottom() - TOP) / CELL_H + 1) * m_cols - 1);
    for (int ch = first; ch <= lastCh; ++ch)
    {
        const QRect cell = cellRect(ch);
        if (!cell.intersects(clip))
            continue;
        const int o = m_runOf.at(ch);
        const int v = uchar(ch < m_values.size() ? m_values.at(ch) : char(0));
        const Kind kind = (o < 0) ? Plain : Kind(m_kind.at(ch));
        QColor bg = (o < 0) ? QColor(34, 36, 42) : fillFor(kind, v);
        if (o >= 0 && kind == Plain)
            bg = (o % 2) ? QColor(40, 54, 74) : QColor(52, 46, 70);
        p.fillRect(cell, bg);
        if (o < 0 && v > 0)
        {
            // Not patched: a bar as high as the value, as before.
            const int h = qMax(1, qRound(double(cell.height()) * v / 255.0));
            p.fillRect(QRect(cell.left(), cell.bottom() - h + 1, cell.width(), h), QColor(70, 170, 110, 150));
        }
        if (o >= 0 && (kind == Pan || kind == Tilt || kind >= ColourWheel))
            paintMark(p, kind, cell, v);
        if (m_doc->testChannels()->holds(m_universe, quint32(ch)))
        {
            // Held by Test mode: outlined in amber.
            p.setPen(QPen(QColor(255, 190, 60), 2));
            p.setBrush(Qt::NoBrush);
            p.drawRect(cell.adjusted(1, 1, -1, -1));
        }
        p.setFont(tiny);
        p.setPen(o >= 0 && bg.lightness() > 150 ? QColor(40, 44, 52) : QColor(130, 134, 146));
        p.drawText(cell.adjusted(2, 0, 0, 0), Qt::AlignLeft | Qt::AlignTop, QString::number(ch + 1));
        p.setFont(val);
        // On a bright block the number reads dark; elsewhere light.
        const bool bright = o >= 0 && bg.lightness() > 150;
        p.setPen(bright ? QColor(20, 22, 27) : (v > 0 ? QColor(235, 238, 244) : QColor(110, 114, 124)));
        p.drawText(cell.adjusted(0, 0, -2, 0), Qt::AlignRight | Qt::AlignBottom, QString::number(v));
        if (m_overlap.at(ch) > 0)
        {
            // Two fixtures on this address: red over the block.
            p.fillRect(cell, QColor(235, 60, 60, 110));
            p.setPen(QPen(QColor(235, 60, 60), 2));
            p.setBrush(Qt::NoBrush);
            p.drawRect(cell.adjusted(1, 1, -1, -1));
        }
    }
    paintRuns(p, clip, true);
    // What the colours mean, under the grid.
    paintLegend(p, TOP + rows() * CELL_H + 6);
}
