/*
  Q Light Controller Plus
  hazardviz.cpp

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

#include <QtMath>
#include <QFontMetricsF>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QTimer>

#include "outputrulekeeper.h"
#include "showtreecontroller.h"
#include "fixturerest.h"
#include "statecolours.h"
#include "showcontrol.h"
#include "cuerunner.h"
#include "hazardviz.h"
#include "chaser.h"
#include "doc.h"

namespace
{
const int kQuietMs = 200;       // 5 Hz while nothing is out
const int kFiringMs = 40;       // 25 Hz while something is
const qint64 kNextLookupMs = 300;
}

HazardViz::HazardViz(Doc *doc, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
{
    m_clock.start();
    m_timer = new QTimer(this);
    m_timer->setInterval(kQuietMs);
    connect(m_timer, &QTimer::timeout, this, &HazardViz::poll);
    if (doc != nullptr && doc->outputRuleKeeper() != nullptr)
        connect(doc->outputRuleKeeper(), &OutputRuleKeeper::hazardPictureChanged, this, [this]() {
            if (!m_active)
                return;
            poll();
            emit changed();         // another level of the same state
        });
}

QString HazardViz::lookWord(Look look)
{
    switch (look)
    {
        case LookSafe: return tr("SAFE");
        case LookNoSpotter: return tr("NO SPOTTER");
        case LookWaiting: return tr("WAITING");
        case LookStandby: return tr("STANDBY");
        case LookArmed: return tr("ARMED");
        case LookReady: return tr("READY");
        case LookHoldDown: return tr("HOLD DOWN");
        case LookActive: return tr("ACTIVE");
        case LookSkipped: return tr("SKIPPED");
        case LookRefused: return tr("REFUSED");
        case LookCut: return tr("CUT");
        case LookLockedOut: return tr("LOCKED OUT");
        case LookDryRun: return tr("DRY RUN");
        case LookFiresForReal: return tr("FIRES FOR REAL");
        case LookCount: break;
    }
    return QString();
}

QColor HazardViz::lookFill(Look look)
{
    switch (look)
    {
        case LookSafe:
        case LookLockedOut: return safeFill();
        case LookStandby:
        case LookCut: return StateColours::fill(StateColours::Warn);
        case LookArmed:
        case LookReady:
        case LookHoldDown: return armedFill();
        case LookActive: return firingFill();
        case LookRefused:
        case LookFiresForReal: return StateColours::fill(StateColours::Risk);
        case LookNoSpotter:
        case LookWaiting:
        case LookSkipped:
        case LookDryRun:
        case LookCount: break;
    }
    return QColor();
}

QColor HazardViz::lookInk(Look look)
{
    switch (look)
    {
        case LookStandby:
        case LookCut: return StateColours::onFill(StateColours::Warn);
        case LookActive: return onFiring();
        case LookRefused:
        case LookFiresForReal: return StateColours::onFill(StateColours::Risk);
        case LookNoSpotter: return StateColours::text(StateColours::Risk);
        case LookWaiting:
        case LookSkipped:       // its cue went without it: not something to miss
        case LookDryRun: return StateColours::text(StateColours::Warn);
        default: return onSafeOrArmed();
    }
}

QString HazardViz::lookStyle(Look look)
{
    const QColor fill = lookFill(look), ink = lookInk(look);
    // The border is on every one, so a badge keeps its size as it changes.
    return QStringLiteral("background-color: %1; color: %2; border: 1px solid %3; border-radius: 3px; "
                          "padding: 1px 6px; font-weight: bold;")
        .arg(fill.isValid() ? fill.name() : QStringLiteral("transparent"), ink.name(),
             (fill.isValid() ? fill : ink).name());
}

QSet<quint32> HazardViz::nextCueHazards(Doc *doc)
{
    QSet<quint32> out;
    OutputRuleKeeper *k = doc != nullptr ? doc->outputRuleKeeper() : nullptr;
    ShowTreeController *st = doc != nullptr ? doc->showTree() : nullptr;
    if (k == nullptr || st == nullptr || k->hazards().isEmpty())
        return out;
    const Chaser *ch = CueRunner::runTabChaser(doc);
    if (ch == nullptr)
        return out;
    ShowControl *sc = doc->showControl();
    const int standby = sc->standbyStep(ch);
    if (standby < 0)
        return out;
    quint32 lid = Function::invalidId();
    st->productionOfChaser(ch->id(), &lid);
    // GO into a cue with sub-cues plays the cue's own look (0.7; an older
    // show's kept cue, its first sub-cue), as the Run tab says.
    const bool loaded = sc->loadedStep(ch->id()) >= 0;
    int toSub = loaded ? sc->loadedSubCue(ch->id()) : -1;
    if (toSub < 0 && ch->goPlaysFirstSubCue(standby))
        toSub = 0;
    const quint32 cue = st->cueOfStep(lid, standby, toSub);
    if (cue == Function::invalidId())
        return out;
    const QList<quint32> hazards = k->hazards();
    const QHash<quint32, QByteArray> levels = st->cueLevels(cue, QSet<quint32>(hazards.cbegin(), hazards.cend()));
    for (quint32 id : hazards)
    {
        const QByteArray v = levels.value(id);
        for (char c : v)
            if (c != 0)
            {
                out.insert(id);
                break;
            }
    }
    return out;
}

HazardViz::State HazardViz::stateOf(const OutputRuleKeeper *keeper, quint32 fixtureId,
                                    const QSet<quint32> &nextCue)
{
    if (keeper == nullptr)
        return Idle;
    if (keeper->hazardLive(fixtureId))
        return Firing;
    switch (keeper->hazardPicture(fixtureId))
    {
        case OutputRuleKeeper::PicturePreview: return Preview;
        case OutputRuleKeeper::PictureSkipped:    return Skipped;
        case OutputRuleKeeper::PictureDry:     return Dry;
        case OutputRuleKeeper::PictureOutput:  break;
    }
    if (!nextCue.contains(fixtureId) || keeper->isParkedHazard(fixtureId))
        return Idle;
    return readyToFire(keeper, fixtureId) ? Next : Idle;
}

bool HazardViz::readyToFire(const OutputRuleKeeper *keeper, quint32 fixtureId)
{
    // The one place "ready" is read from the keeper. A Burst is ready only
    // as the Run tab's READY: its Hazard hold pressed after its own cue's
    // standby call and still held (board Q402) -- not one held down before
    // the call (REFUSED), nor one its spotter or its Burst limit cut.
    if (keeper->isBurstHazard(fixtureId))
        return !keeper->hazardCutBySpotter(fixtureId)
               && keeper->hazardHoldCall(fixtureId) == OutputRuleKeeper::CallReady;
    // A Running one once every spotter on its list has armed it, not the first.
    return keeper->armedFor(fixtureId);
}

QColor HazardViz::stateColour(State s)
{
    switch (s)
    {
        case Next:   return QColor(255, 204, 0);
        case Firing: return QColor(230, 32, 32);
        case Preview:
        case Dry:    return StateColours::fill(StateColours::Safe);
        // Not a colour of its own: green is for what can't come out.
        case Skipped: return QColor(168, 174, 184);
        default:     return QColor();
    }
}

QString HazardViz::stateName(State s)
{
    switch (s)
    {
        case Next:   return tr("next cue fires it");
        case Firing: return tr("firing");
        case Preview: return tr("preview only, held safe");
        case Skipped:  return tr("skipped: its cue fired, but it was not cleared, so nothing came out");
        case Dry:    return tr("dry run: it would be firing, nothing comes out");
        default:     return tr("idle");
    }
}

void HazardViz::setActive(bool on)
{
    if (m_active == on)
        return;
    m_active = on;
    if (on)
    {
        poll();
        m_timer->start();
    }
    else
        m_timer->stop();
}

void HazardViz::refresh()
{
    m_nextAt = -1000000;      // look at the next cue again, now
    poll();
}

qreal HazardViz::age(quint32 fixtureId) const
{
    auto it = m_since.constFind(fixtureId);
    if (it == m_since.constEnd() || (state(fixtureId) != Firing && state(fixtureId) != Dry))
        return -1.0;
    return qreal(m_clock.elapsed() - it.value()) / 1000.0;
}

void HazardViz::poll()
{
    OutputRuleKeeper *k = m_doc != nullptr ? m_doc->outputRuleKeeper() : nullptr;
    const QList<quint32> hazards = k != nullptr ? k->hazards() : QList<quint32>();
    bool changed = hazards != m_hazards;
    if (changed)
    {
        m_hazards = hazards;
        m_burst.clear();
        m_lasers.clear();
        for (quint32 id : hazards)
        {
            if (k->isBurstHazard(id))
                m_burst.insert(id);
            if (FixtureRest::isLaser(m_doc->fixture(id)))
                m_lasers.insert(id);
        }
        for (auto it = m_state.begin(); it != m_state.end(); )
            it = m_hazards.contains(it.key()) ? std::next(it) : m_state.erase(it);
    }
    const qint64 now = m_clock.elapsed();
    if (m_hazards.isEmpty())
    {
        m_next.clear();
        m_firing = 0;
        if (changed)
            emit this->changed();
        return;
    }
    if (now - m_nextAt >= kNextLookupMs || changed)
    {
        m_nextAt = now;
        // Design: no cue fires one, so none is next; the picture instead.
        const bool design = m_doc->mode() == Doc::Design;
        m_next = design ? QSet<quint32>() : nextCueHazards(m_doc);
        if (design || m_doc->isRehearsalMode())
            k->updateHazardPicture();
    }
    QSet<quint32> alone;
    for (quint32 id : std::as_const(m_hazards))
        if (k->hasNoSpotter(id))
            alone.insert(id);
    if (alone != m_noSpotter)
    {
        m_noSpotter = alone;
        changed = true;
    }
    int firing = 0;
    for (quint32 id : std::as_const(m_hazards))
    {
        const State s = stateOf(k, id, m_next);
        const int before = m_state.value(id, Idle);
        if (int(s) != before)
        {
            changed = true;
            m_state.insert(id, int(s));
            if (s == Firing || s == Dry)
                m_since.insert(id, now);
        }
        // What moves: a plume, a haze. A laser is its own beams, drawn as they change.
        if ((s == Firing || s == Dry) && (m_burst.contains(id) || !m_lasers.contains(id)))
            ++firing;
    }
    // Running hazards stay out: a haze animates for as long as it runs.
    if (firing != m_firing)
    {
        m_firing = firing;
        m_timer->setInterval(firing > 0 ? kFiringMs : kQuietMs);
    }
    if (changed || firing > 0)
        emit this->changed();
}

/*****************************************************************************
 * Drawing: cheap, no allocation (a painter's own calls only)
 *****************************************************************************/

void HazardViz::drawState(QPainter &p, const QPointF &c, State s, qreal radius)
{
    const QColor col = stateColour(s);
    if (!col.isValid())
        return;
    // Nothing comes out: a dashed ring, no tint.
    const bool safe = s == Preview || s == Skipped || s == Dry;
    QColor fill = col;
    fill.setAlpha(90);
    p.save();
    p.setBrush(safe ? QBrush(Qt::NoBrush) : QBrush(fill));
    QPen ring(col, safe ? 3.0 : 3.5, safe ? Qt::DashLine : Qt::SolidLine);
    ring.setCosmetic(true);         // 3 px whatever the plot's zoom
    p.setPen(ring);
    p.drawEllipse(c, radius, radius);
    p.restore();
}

QRectF HazardViz::drawTag(QPainter &p, const QPointF &c, State s, qreal radius, bool noSpotter)
{
    if (!noSpotter && s != Preview && s != Skipped && s != Dry)
        return QRectF();
    const QTransform world = p.worldTransform();
    const QPointF at = world.map(c);
    const qreal r = QLineF(at, world.map(c + QPointF(radius, 0))).length();
    p.save();
    p.setWorldTransform(QTransform());
    p.setRenderHint(QPainter::Antialiasing, true);
    QFont font(QStringLiteral("Arial"));
    font.setPixelSize(11);
    QFont bold = font;
    bold.setBold(true);
    const bool safe = s == Preview && !noSpotter;
    const QString word = noSpotter ? tr("NO SPOTTER") : safe ? tr("SAFE") : s == Dry ? tr("DRY RUN") : tr("SKIPPED");
    const QString more = noSpotter ? tr("never fires") : safe ? tr("preview only") : s == Dry ? tr("nothing comes out")
                                                                                                     : QString();
    const qreal wordW = QFontMetricsF(bold).horizontalAdvance(word) + 10;
    const qreal moreW = more.isEmpty() ? 0 : QFontMetricsF(font).horizontalAdvance(more) + 8;
    const QRectF box(at.x() - (wordW + moreW + 4) / 2, at.y() + r + 5, wordW + moreW + 4, 19);
    const QColor col = noSpotter ? stateColour(Firing) : stateColour(s);
    p.setPen(QPen(col, 1.2));
    p.setBrush(QColor(18, 20, 26, 225));
    p.drawRoundedRect(box, 4, 4);
    const QRectF pill(box.x() + 2, box.y() + 2, wordW, 15);
    p.setFont(bold);
    if (noSpotter)
    {
        QPainterPath fill;
        fill.addRoundedRect(pill, 3, 3);
        p.fillPath(fill, col);
        p.setPen(Qt::white);
    }
    else if (safe)
    {
        // The Simple Desk's SAFE: green, with hashes, the word on plain green.
        QPainterPath clip;
        clip.addRoundedRect(pill, 3, 3);
        p.save();
        p.setClipPath(clip, Qt::IntersectClip);
        p.fillRect(pill, col);
        p.setPen(QPen(col.darker(125), 3));
        for (qreal x = pill.left() - pill.height(); x < pill.right(); x += 8)
            p.drawLine(QPointF(x, pill.bottom()), QPointF(x + pill.height(), pill.top()));
        p.fillRect(pill.adjusted(4, 1, -4, -1), col);
        p.restore();
        p.setPen(StateColours::onFill(StateColours::Safe));
    }
    else
        p.setPen(col);
    p.drawText(pill, Qt::AlignCenter, word);
    if (!more.isEmpty())
    {
        p.setFont(font);
        p.setPen(QColor(225, 228, 235));
        p.drawText(QRectF(pill.right(), box.y(), moreW, box.height()), Qt::AlignCenter, more);
    }
    p.restore();
    return box;
}

void HazardViz::drawSkippedOutline(QPainter &p, const QPointF &c, const QPointF &along, qreal radius)
{
    p.save();
    QPen pen(stateColour(Skipped), 2.0, Qt::DashLine);
    pen.setCosmetic(true);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    if (along.isNull())
        p.drawEllipse(c, radius, radius);
    else
    {
        // drawPlume()'s cone.
        const QPointF across(-along.y(), along.x());
        const QPointF tri[3] = { c, c + along + across * 0.42, c + along - across * 0.42 };
        p.drawPolygon(tri, 3);
    }
    p.restore();
}

void HazardViz::drawMark(QPainter &p, const QPointF &c, bool burst, qreal age, qreal scale)
{
    if (age < 0.0)
        return;
    p.save();
    p.setBrush(Qt::NoBrush);
    if (burst)
    {
        // Three rings opening out, one after another, over and over.
        for (int i = 0; i < 3; ++i)
        {
            const qreal t = std::fmod(age * 1.6 + i / 3.0, 1.0);
            QColor col(235, 245, 255, int(210 * (1.0 - t)));
            QPen pen(col, 2.5);
            pen.setCosmetic(true);
            p.setPen(pen);
            const qreal r = (10.0 + 34.0 * t) * scale;
            p.drawEllipse(c, r, r);
        }
    }
    else
    {
        QColor core(210, 220, 230, 90);
        const qreal r = (26.0 + 5.0 * std::sin(age * 1.5)) * scale;
        QRadialGradient g(c, r);
        g.setColorAt(0.0, core);
        core.setAlpha(0);
        g.setColorAt(1.0, core);
        p.setPen(Qt::NoPen);
        p.setBrush(g);
        p.drawEllipse(c, r, r);
    }
    p.restore();
}

void HazardViz::drawPlume(QPainter &p, const QPointF &c, const QPointF &along, qreal age)
{
    if (age < 0.0)
        return;
    // Fixed scatter across the plume (the same every frame): 36 puffs.
    static const qreal kSpread[] = { -0.9, 0.35, -0.3, 0.8, 0.0, -0.6, 0.55, -0.15, 0.95, -0.75, 0.2, 0.65,
                                     -0.45, 0.1, -0.85, 0.7, -0.05, 0.45, -0.65, 0.3, 0.9, -0.25, 0.6, -0.5,
                                     0.15, -0.95, 0.4, -0.1, 0.75, -0.7, 0.05, 0.5, -0.35, 0.85, -0.2, 0.25 };
    const int n = int(sizeof(kSpread) / sizeof(kSpread[0]));
    const QPointF across(-along.y(), along.x());
    const qreal born = qMin<qreal>(1.0, age * 5.0);          // swells up in the first moments
    p.save();
    p.setPen(Qt::NoPen);
    // The cone it fills: narrow at the nozzle, wide at its far end, bright at the root.
    {
        const QPointF tip = c + along;
        const QPointF tri[3] = { c, tip + across * 0.42, tip - across * 0.42 };
        p.setBrush(QColor(200, 240, 255, int(46 * born)));
        p.drawPolygon(tri, 3);
        const QPointF mid = c + along * 0.55;
        const QPointF tri2[3] = { c, mid + across * 0.22, mid - across * 0.22 };
        p.setBrush(QColor(235, 250, 255, int(70 * born)));
        p.drawPolygon(tri2, 3);
    }
    for (int i = 0; i < n; ++i)
    {
        // Each puff flies out along the aim, spreading, growing and fading.
        const qreal t = std::fmod(age * 1.5 + qreal(i) * 0.618034, 1.0);
        const QPointF at = c + along * t + across * (kSpread[i] * 0.42 * t);
        const qreal r = 4.0 + 16.0 * t;
        const qreal fade = std::pow(1.0 - t, 1.3) * born;
        p.setBrush(QColor(170, 230, 255, int(70 * fade)));          // the soft glow
        p.drawEllipse(at, r * 1.7, r * 1.7);
        p.setBrush(QColor(245, 252, 255, int(235 * fade)));         // the puff
        p.drawEllipse(at, r, r);
    }
    // The nozzle's flash.
    p.setBrush(QColor(255, 255, 255, int(230 * born)));
    p.drawEllipse(c, 6.0, 6.0);
    p.restore();
}

void HazardViz::drawHaze(QPainter &p, const QPointF &c, qreal radius, qreal age)
{
    if (age < 0.0)
        return;
    p.save();
    const qreal r = radius * (1.0 + 0.08 * std::sin(age * 1.3));
    QColor core(205, 215, 228, 95);
    QRadialGradient g(c, r);
    g.setColorAt(0.0, core);
    core.setAlpha(0);
    g.setColorAt(1.0, core);
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawEllipse(c, r, r);
    p.restore();
}
