/*
  Q Light Controller Plus
  cuelistitem.cpp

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

#include <QGraphicsSceneMouseEvent>
#include <QGraphicsSceneHoverEvent>
#include <QApplication>
#include <QPainter>
#include <QPolygonF>
#include <algorithm>

#include "cuelistitem.h"
#include "headeritems.h"
#include "trackitem.h"
#include "showtreecontroller.h"
#include "showfunction.h"
#include "chaser.h"
#include "show.h"
#include "doc.h"

using namespace ShowTree;

/** Pixels either side of a tick or a band's edge that grab it. */
#define GRAB_PX 4

static QList<quint64> &timelineSteps()
{
    static QList<quint64> s_steps;
    return s_steps;
}

bool CueListItem::isTimelineStep(quint64 stamp)
{
    return stamp != 0 && timelineSteps().contains(stamp);
}

void CueListItem::noteTimelineStep(quint64 stamp)
{
    if (stamp == 0 || timelineSteps().contains(stamp))
        return;
    timelineSteps() << stamp;
    while (timelineSteps().count() > 200)
        timelineSteps().removeFirst();
}

CueListItem::CueListItem(Chaser *chaser, ShowFunction *func, Show *show)
    : ShowItem(func)
    , m_doc(chaser != nullptr ? chaser->doc() : nullptr)
    , m_chaserId(chaser != nullptr ? chaser->id() : Function::invalidId())
    , m_show(show)
{
    Q_ASSERT(chaser != NULL);
    setColor(func->color().isValid() ? func->color() : QColor(38, 92, 104));
    setIconResource(":/cuelist.png");
    m_start = func->startTime() == UINT_MAX ? 0 : func->startTime();
    if (m_doc != nullptr && m_doc->showTree() != nullptr)
        connect(m_doc->showTree(), &ShowTreeController::changed, this, &CueListItem::refresh);
    // Its chaser may go before the tree says so: kept by id, never a pointer.
    connect(chaser, &Function::nameChanged, this, [this]() { update(); });
    refresh();
}

qreal CueListItem::pxPerMs() const
{
    return double(HALF_SECOND_WIDTH) * 2.0 / double(qMax(1, m_timeScale)) / 1000.0;
}

qreal CueListItem::xOf(qint32 ms) const
{
    return double(qint64(ms) - qint64(m_start)) * pxPerMs();
}

qint32 CueListItem::msAt(qreal x) const
{
    return qint32(qMax<qint64>(0, qint64(m_start) + qRound64(x / pxPerMs())));
}

void CueListItem::refresh()
{
    const quint32 list = CueListClip::listOfChaser(m_doc, m_chaserId);
    const ShowTreeController *st = m_doc != nullptr ? m_doc->showTree() : nullptr;
    const CueList *l = st != nullptr ? st->cueList(list) : nullptr;
    if (l != nullptr)
    {
        m_base = CueListClip::base(m_show.data(), *l);
        m_layout = CueListClip::layout(m_doc, list, m_base);
    }
    else
        m_layout = CueListClip::Layout();

    quint32 dur = CueListClip::kEmptyMs;
    if (m_layout.timed())
    {
        m_start = quint32(qMax(0, m_layout.first));
        dur = quint32(qMax<qint64>(1000, qint64(m_layout.last) - qint64(m_start)));
    }
    // Straight to the ShowFunction: setStartTime() here is a move.
    m_function->setStartTime(m_start);
    m_function->setDuration(dur);
    prepareGeometryChange();
    setWidth(qMax(8, int(double(dur) * pxPerMs())));
    if (scene() != nullptr && m_drag == NoDrag)
        setPos(TRACK_WIDTH + double(m_start) * pxPerMs() + 2, y());
    // The labels now, not only at the next paint (a rename reads at once).
    QFont small = qApp->font();
    small.setPixelSize(10);
    const QFontMetrics fm(small);
    layoutLabels(fm);
    layoutGoMarkers(fm);
    updateTooltip();
    update();
}

void CueListItem::setTimeScale(int val)
{
    ShowItem::setTimeScale(val);
    refresh();
}

void CueListItem::setStartTime(quint32 time)
{
    if (!m_layout.timed())
    {
        m_start = time;
        ShowItem::setStartTime(time);
        return;
    }
    if (time != m_start)
        shiftTo(qint32(qMin<quint32>(time, 0x7FFFFFFF)));
    refresh();
}

void CueListItem::setDuration(quint32 msec, bool stretch)
{
    Q_UNUSED(msec)
    Q_UNUSED(stretch)
    emit said(tr("A cue-list clip is as long as its cues: drag a tick or a section's edge, "
                 "or stretch a section in the Show Tree"));
    refresh();
}

quint32 CueListItem::getDuration() const
{
    return m_function != nullptr ? m_function->duration() : 0;
}

QString CueListItem::functionName() const
{
    const Function *f = m_doc != nullptr ? m_doc->function(m_chaserId) : nullptr;
    QString name = m_layout.list != invalidId() ? m_layout.name : (f != nullptr ? f->name() : QString());
    if (m_layout.untimed > 0)
        name += tr("  ·  %n GO-only cue(s)", "", m_layout.untimed);
    return name;
}

QRectF CueListItem::nameRect() const
{
    return QRectF(4, 0, qMax(10, m_width - 24), kBandTop);
}

qreal CueListItem::tickX(quint32 cueId) const
{
    for (const CueListClip::Tick &t : m_layout.ticks)
        if (t.cue == cueId)
            return xOf(qMax(0, t.ms));
    return -1;
}

qreal CueListItem::bandX(int index) const
{
    if (index < 0 || index >= m_layout.bands.count())
        return -1;
    return xOf(qMax(0, m_layout.bands.at(index).start));
}

bool CueListItem::readOnly() const
{
    return m_locked || !m_editable || m_doc == nullptr || m_doc->mode() == Doc::Operate
           || m_layout.list == invalidId();
}

int CueListItem::tickAt(const QPointF &p) const
{
    if (p.y() < kTickTop - 2)
        return -1;
    int best = -1;
    qreal bestD = GRAB_PX + 0.5;
    for (int i = 0; i < m_layout.ticks.count(); ++i)
    {
        const qreal d = qAbs(xOf(qMax(0, m_layout.ticks.at(i).ms)) - p.x());
        if (d < bestD)
        {
            bestD = d;
            best = i;
        }
    }
    return best;
}

QString CueListItem::tickLabel(const QFontMetrics &fm, const QString &number,
                               const QString &name, qreal width)
{
    const QString full = name.isEmpty() ? number : number + QLatin1Char(' ') + name;
    if (fm.horizontalAdvance(full) <= width)
        return full;
    if (fm.horizontalAdvance(number) > width)
        return QString();               // no room: the tooltip says it
    // The number first, whole; then the name, cut with an ellipsis.
    const QString head = number + QLatin1Char(' ');
    const int room = int(width) - fm.horizontalAdvance(head);
    const QString cut = room > 0 ? fm.elidedText(name, Qt::ElideRight, room) : QString();
    if (cut.isEmpty() || cut == QStringLiteral("\u2026") || cut == QStringLiteral("..."))
        return number;
    return head + cut;
}

void CueListItem::layoutLabels(const QFontMetrics &fm)
{
    /* Each label starts just right of its tick and may run to the next
       tick to its right (or the clip's end). */
    const int h = TRACK_HEIGHT - 3;
    const int n = m_layout.ticks.count();
    QVector<qreal> xs(n);
    QVector<int> order(n);
    for (int i = 0; i < n; ++i)
    {
        const bool dragged = m_drag == TickDrag && m_dragIndex == i;
        xs[i] = dragged ? m_dragX : xOf(qMax(0, m_layout.ticks.at(i).ms));
        order[i] = i;
    }
    std::sort(order.begin(), order.end(), [&xs](int a, int b) { return xs[a] < xs[b]; });
    m_labels.clear();
    for (int i = 0; i < n; ++i)
        m_labels << qMakePair(QString(), QRectF());
    for (int k = 0; k < n; ++k)
    {
        const int i = order[k];
        const qreal x = xs[i];
        const qreal right = k + 1 < n ? xs[order[k + 1]] - 3 : qreal(m_width) - 2;
        const qreal width = right - (x + 3);
        const CueListClip::Tick &t = m_layout.ticks.at(i);
        const QString text = tickLabel(fm, t.number, t.name, width);
        m_labels[i] = qMakePair(text, QRectF(x + 3, h - fm.height() - 1,
                                              text.isEmpty() ? 0 : fm.horizontalAdvance(text), fm.height()));
    }
}

int CueListItem::labelAt(const QPointF &p) const
{
    for (int i = 0; i < m_labels.count(); ++i)
        if (!m_labels.at(i).first.isEmpty() && m_labels.at(i).second.adjusted(-1, -1, 1, 1).contains(p))
            return i;
    return -1;
}

void CueListItem::layoutGoMarkers(const QFontMetrics &fm)
{
    /* The cues that wait for GO share the stretch between their neighbours,
       spread evenly: where they stand says their order, not a time. */
    m_goMarkers.clear();
    if (!m_layout.timed())
        return;
    const QList<CueListClip::GoCue> &gos = m_layout.goCues;
    const qreal top = kTickTop + 7;
    const qreal height = fm.height() + 2;
    const qreal pad = 4;            // a pill's text to its edge
    const qreal clear = 6;          // a pill to a tick (half an anchor's diamond)
    const QString go = tr("GO", "a cue that waits for GO, on the timeline");
    qreal pinnedTo = 0;             // the right edge of those before the first timed cue
    for (int i = 0; i < gos.count();)
    {
        const qint32 from = gos.at(i).from;
        const qint32 to = gos.at(i).to;
        int n = 1;
        while (i + n < gos.count() && gos.at(i + n).from == from && gos.at(i + n).to == to)
            ++n;

        qreal left = from < 0 ? 0 : xOf(from);
        qreal right = to < 0 ? qreal(m_width) : xOf(to);
        QString head = go;
        const bool pinned = from < 0 && right < 1;
        if (pinned)
        {
            /* Before the first timed cue, where the clip starts: held at its
               left edge with an arrow, in at most half the first gap. */
            head = QStringLiteral("\u25c2 ") + go;
            left = 0;
            right = qreal(m_width);
            for (const CueListClip::Tick &t : m_layout.ticks)
                if (xOf(t.ms) > 1)
                    right = qMin(right, xOf(t.ms) / 2);
        }
        else
            left = qMax(left, pinnedTo);

        const qreal room = qMax<qreal>(0, right - left - 2 * clear);
        const qreal slot = room / n;
        bool each = true;
        for (int k = i; k < i + n; ++k)
            each = each && fm.horizontalAdvance(head + QLatin1Char(' ') + gos.at(k).number) + 2 * pad + 2 <= slot;
        if (each)
        {
            for (int k = 0; k < n; ++k)
            {
                GoMarker m;
                m.text = tickLabel(fm, head + QLatin1Char(' ') + gos.at(i + k).number, gos.at(i + k).name,
                                   slot - 2 * pad - 2);
                m.cues << i + k;
                const qreal w = fm.horizontalAdvance(m.text) + 2 * pad;
                const qreal x = pinned ? left + clear + k * slot : left + clear + k * slot + (slot - w) / 2;
                m.rect = QRectF(x, top, w, height);
                m_goMarkers << m;
            }
        }
        else
        {
            GoMarker m;
            for (int k = 0; k < n; ++k)
                m.cues << i + k;
            QStringList texts;
            if (n > 1)
                texts << head + QStringLiteral(" \u00d7%1").arg(n);
            texts << head << go;
            for (const QString &text : texts)
                if (m.text.isEmpty() && fm.horizontalAdvance(text) + 2 * pad <= room)
                    m.text = text;
            // No room for a word: a dot, never nothing.
            const qreal w = m.text.isEmpty() ? 6 : fm.horizontalAdvance(m.text) + 2 * pad;
            const qreal x = pinned ? left + clear : (left + qMax(left, right) - w) / 2;
            m.rect = m.text.isEmpty() ? QRectF(x, top + (height - w) / 2, w, w) : QRectF(x, top, w, height);
            m_goMarkers << m;
        }
        if (pinned)
            pinnedTo = m_goMarkers.last().rect.right();
        i += n;
    }
}

int CueListItem::goMarkerAt(const QPointF &p) const
{
    for (int i = 0; i < m_goMarkers.count(); ++i)
        if (m_goMarkers.at(i).rect.adjusted(-1, -1, 1, 1).contains(p))
            return i;
    return -1;
}

QString CueListItem::goMarkerTip(const GoMarker &marker) const
{
    QStringList lines;
    for (int i : marker.cues)
    {
        if (i < 0 || i >= m_layout.goCues.count())
            continue;
        if (lines.count() == 12)
        {
            lines << tr("... and %n more", "", marker.cues.count() - 12);
            break;
        }
        const CueListClip::GoCue &g = m_layout.goCues.at(i);
        lines << (g.skip ? tr("Cue %1 %2 (skipped)") : tr("Cue %1 %2")).arg(g.number, g.name).simplified();
    }
    lines << tr("No time: waits for GO. Drawn in cue order, not at a time.");
    return lines.join(QLatin1Char('\n'));
}

int CueListItem::bandEdgeAt(const QPointF &p) const
{
    if (p.y() < kBandTop || p.y() >= kTickTop - 2)
        return -1;
    for (int i = 0; i < m_layout.bands.count(); ++i)
        if (qAbs(bandX(i) - p.x()) <= GRAB_PX)
            return i;
    return -1;
}

void CueListItem::stepTaken(quint64 before, const QString &text)
{
    const ShowTreeController *st = m_doc->showTree();
    if (st->undoStamp() != before)
        noteTimelineStep(st->undoStamp());
    if (!text.isEmpty())
        emit said(text);
}

bool CueListItem::moveTick(quint32 cueId, qint32 timelineMs)
{
    if (readOnly())
        return false;
    ShowTreeController *st = m_doc->showTree();
    const quint64 before = st->undoStamp();
    const qint32 ms = qMax(0, timelineMs) + m_base;
    if (!st->setCueTimecode(cueId, ms))
        return false;
    QString number;
    for (const CueListClip::Tick &t : m_layout.ticks)
        if (t.cue == cueId)
            number = t.number;
    stepTaken(before, tr("Cue %1 at %2").arg(number, CueListClip::formatTime(qMax(0, timelineMs))));
    return true;
}

bool CueListItem::moveBand(int index, qint32 timelineMs, bool laterFollow)
{
    if (readOnly() || index < 0 || index >= m_layout.bands.count())
        return false;
    ShowTreeController *st = m_doc->showTree();
    const QList<Section> secs = st->sections(m_layout.list);
    const int s = m_layout.bands.at(index).section;
    if (s < 0 || s >= secs.count())
        return false;
    const quint64 before = st->undoStamp();
    if (!st->setSectionStart(m_layout.list, secs.at(s), qMax(0, timelineMs) + m_base, laterFollow))
        return false;
    stepTaken(before, laterFollow ? tr("%1 starts at %2; the sections after it follow")
                                        .arg(m_layout.bands.at(index).title, CueListClip::formatTime(timelineMs))
                                  : tr("%1 starts at %2")
                                        .arg(m_layout.bands.at(index).title, CueListClip::formatTime(timelineMs)));
    return true;
}

bool CueListItem::shiftTo(qint32 timelineMs)
{
    if (readOnly() || !m_layout.timed())
        return false;
    ShowTreeController *st = m_doc->showTree();
    const CueList *l = st->cueList(m_layout.list);
    if (l == nullptr || l->cues.isEmpty())
        return false;
    // Nothing goes before the timeline's 0 (nor the timecode's).
    const qint64 delta = qMax<qint64>(qint64(timelineMs) - qint64(m_start), -qint64(qMax(0, m_layout.first)));
    if (delta == 0)
        return false;
    const quint64 before = st->undoStamp();
    if (!st->rippleTimecode(l->cues.first().id, qint32(delta)))
        return false;
    stepTaken(before, tr("%1 moved to %2").arg(m_layout.name, CueListClip::formatTime(qint64(m_start) + delta)));
    return true;
}

/****************************************************************************
 * The mouse
 ****************************************************************************/

void CueListItem::mousePressEvent(QGraphicsSceneMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && !readOnly())
    {
        const int tick = tickAt(event->pos());
        const int band = tick < 0 ? bandEdgeAt(event->pos()) : -1;
        if (tick >= 0 || band >= 0)
        {
            m_drag = tick >= 0 ? TickDrag : BandDrag;
            m_dragIndex = tick >= 0 ? tick : band;
            m_dragX = event->pos().x();
            setFlag(QGraphicsItem::ItemIsMovable, false);
            setSelected(true);
            event->accept();
            update();
            return;
        }
        if (edgeAt(event->pos().x()) != NoEdge)
        {
            // No stretch: an edge moves the clip like its body.
            QGraphicsItem::mousePressEvent(event);
            m_pos = pos();
            m_pressed = true;
            setSelected(true);
            return;
        }
    }
    ShowItem::mousePressEvent(event);
}

void CueListItem::mouseMoveEvent(QGraphicsSceneMouseEvent *event)
{
    if (m_drag == NoDrag)
    {
        ShowItem::mouseMoveEvent(event);
        return;
    }
    // Not before the timeline's 0.
    m_dragX = qMax(xOf(0), event->pos().x());
    setToolTip(CueListClip::formatTime(msAt(m_dragX)));
    update();
}

void CueListItem::mouseReleaseEvent(QGraphicsSceneMouseEvent *event)
{
    if (m_drag == NoDrag)
    {
        ShowItem::mouseReleaseEvent(event);
        return;
    }
    const Drag drag = m_drag;
    const int index = m_dragIndex;
    const qint32 ms = msAt(m_dragX);
    const bool shift = event->modifiers() & Qt::ShiftModifier;
    m_drag = NoDrag;
    m_dragIndex = -1;
    updateMovable();
    if (drag == TickDrag && index < m_layout.ticks.count())
        moveTick(m_layout.ticks.at(index).cue, ms);
    else if (drag == BandDrag)
        moveBand(index, ms, shift);
    refresh();
    event->accept();
}

void CueListItem::hoverMoveEvent(QGraphicsSceneHoverEvent *event)
{
    int tick = tickAt(event->pos());
    const int go = tick < 0 ? goMarkerAt(event->pos()) : -1;
    if (tick < 0 && go < 0)
        tick = labelAt(event->pos());     // the label says it too
    const int band = tick < 0 ? bandEdgeAt(event->pos()) : -1;
    if (tick >= 0)
    {
        const CueListClip::Tick &t = m_layout.ticks.at(tick);
        QString tip = tr("Cue %1 %2 at %3").arg(t.number, t.name, CueListClip::formatTime(t.ms));
        QString from;
        qint32 baseMs = 0;
        if (m_doc->showTree()->cueTimecodeBase(t.cue, &from, &baseMs))
            tip += tr(" (%1 + %2)").arg(from, CueListClip::formatTime(t.ms + m_base - baseMs));
        if (!readOnly())
            tip += QLatin1Char('\n') + tr("Drag to set its time in the Show Tree");
        setToolTip(tip);
    }
    else if (go >= 0)
        setToolTip(goMarkerTip(m_goMarkers.at(go)));
    else if (band >= 0)
        setToolTip(tr("%1 starts at %2").arg(m_layout.bands.at(band).title,
                                               CueListClip::formatTime(m_layout.bands.at(band).start))
                   + (readOnly() ? QString()
                                 : QLatin1Char('\n') + tr("Drag to move the section's start; Shift: the sections "
                                                          "after it follow")));
    else
        updateTooltip();
    if (!readOnly() && (tick >= 0 || band >= 0))
        setCursor(Qt::SizeHorCursor);
    else
        setCursor(readOnly() ? Qt::ArrowCursor : Qt::OpenHandCursor);
    QGraphicsItem::hoverMoveEvent(event);
}

/****************************************************************************
 * Drawing
 ****************************************************************************/

void CueListItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
    ShowItem::paint(painter, option, widget);
    const int h = TRACK_HEIGHT - 3;
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    QFont small = qApp->font();
    small.setPixelSize(10);
    painter->setFont(small);
    const QFontMetrics fm(small);

    // Sections: a band each, its start a solid edge (dotted: none of its own).
    for (int i = 0; i < m_layout.bands.count(); ++i)
    {
        const CueListClip::Band &b = m_layout.bands.at(i);
        const qreal x0 = (m_drag == BandDrag && m_dragIndex == i) ? m_dragX : bandX(i);
        const qreal x1 = qMax(x0 + 2, xOf(b.end));
        const QRectF r(x0, kBandTop, x1 - x0, kBandHeight);
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(255, 255, 255, (i % 2) == 0 ? 46 : 26));
        painter->drawRect(r);
        painter->setPen(QPen(QColor(255, 255, 255, 200), b.hasStart ? 2 : 1, b.hasStart ? Qt::SolidLine : Qt::DotLine));
        painter->drawLine(QPointF(x0, kBandTop), QPointF(x0, h));
        painter->setPen(QColor(235, 235, 235));
        painter->drawText(r.adjusted(4, 0, -2, 0), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine,
                          fm.elidedText(b.title, Qt::ElideRight, int(qMax<qreal>(0, r.width() - 6))));
    }

    // Cues: a tick each, its number and name beside it where there is room
    // ("1.0.2 Ahhs", the name cut first, then the number alone).
    const int numY = h - fm.height() - 1;
    layoutLabels(fm);
    for (int i = 0; i < m_layout.ticks.count(); ++i)
    {
        const CueListClip::Tick &t = m_layout.ticks.at(i);
        const bool dragged = m_drag == TickDrag && m_dragIndex == i;
        const qreal x = dragged ? m_dragX : xOf(qMax(0, t.ms));
        QColor c = t.skip ? QColor(150, 150, 150) : QColor(255, 214, 102);
        if (dragged)
            c = QColor(255, 255, 255);
        painter->setPen(QPen(c, dragged ? 2.5 : 1.5, t.fromBase ? Qt::DashLine : Qt::SolidLine));
        painter->drawLine(QPointF(x, kTickTop), QPointF(x, numY));
        if (t.anchor)
        {
            QPolygonF d;
            d << QPointF(x, kTickTop - 1) << QPointF(x + 5, kTickTop + 4) << QPointF(x, kTickTop + 9)
              << QPointF(x - 5, kTickTop + 4);
            painter->setPen(QPen(QColor(30, 30, 30), 1));
            painter->setBrush(c);
            painter->drawPolygon(d);
        }
        painter->setPen(c);
        if (dragged)
        {
            const QString label = CueListClip::formatTime(msAt(m_dragX));
            const qreal w = fm.horizontalAdvance(label);
            painter->drawText(QPointF(qMax<qreal>(1, x - w / 2), h - 3), label);
        }
        else if (i < m_labels.count() && !m_labels.at(i).first.isEmpty())
            painter->drawText(QPointF(m_labels.at(i).second.left(), h - 3), m_labels.at(i).first);
    }

    // Cues that wait for GO: a pill, never a line, so it can't read as a time.
    layoutGoMarkers(fm);
    for (const GoMarker &m : m_goMarkers)
    {
        bool skipped = true;
        for (int i : m.cues)
            skipped = skipped && m_layout.goCues.at(i).skip;
        const QColor c = skipped ? QColor(150, 150, 150) : QColor(190, 235, 255);
        const qreal round = m.rect.height() / 2;
        painter->setPen(QPen(c, 1));
        painter->setBrush(m.text.isEmpty() ? c : QColor(16, 34, 44));
        painter->drawRoundedRect(m.rect, round, round);
        painter->setPen(c);
        painter->drawText(m.rect, Qt::AlignCenter | Qt::TextSingleLine, m.text);
    }

    if (!m_layout.timed())
    {
        painter->setPen(QColor(230, 230, 230));
        painter->drawText(QRectF(6, kTickTop, qMax(10, m_width - 12), h - kTickTop),
                          Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap,
                          m_layout.list == invalidId() ? tr("Not a Show Tree cue list now")
                                                       : tr("No cue has a time yet"));
    }
    painter->restore();

    // The name, badge and lock -- but no stretch handles: it doesn't stretch.
    const bool editable = m_editable;
    m_editable = false;
    postPaint(painter);
    m_editable = editable;
}
