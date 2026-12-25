/*
  Q Light Controller Plus
  focuscontrolmap.cpp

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

#include <QRegularExpression>
#include <algorithm>
#include <QMouseEvent>
#include <QPainter>
#include <QtMath>

#include "focuscontrolmap.h"
#include "padrun.h"
#include "focussession.h"

namespace
{
using R = GamepadRole::Role;

/* The controller is drawn in its own coordinates: this box, scaled to fit
   between the two columns of labels. */
const QRectF kPad(240, 36, 320, 290);
/* The keyboard: one box, everything in it (labels too) scaled together. */
const QRectF kKeys(0, 0, 724, 290);

const qreal kStickTravel = 11.0;
const qreal kWell = 28.0;        // a stick's well (its cap, kWell - kStickTravel, stays in it)
const qreal kFace = 13.0;        // a face button's radius
const qreal kFaceSpacing = 28.0;
const qreal kArm = 17.0, kArmWidth = 16.0;   // the D-pad's arms
/* Room left between a part on the pad's face and its outline (pad units):
   every part is placed at least this far inside it. */
const qreal kBodyMargin = 6.0;

/* A callout from a control to its label: the control(s) it names, where
   its line starts, up to two turns ((0,0): none), and the label's row. */
struct CalloutSpec
{
    QList<int> roles;
    QPointF anchor;
    QPointF elbow;
    QPointF elbow2;
    qreal row;
    bool left;
};

/* The pad as it is drawn, in its own coordinates (kPad): its outline,
   every part's shape (by role, or FocusControlMap::Part; a stick is its
   well) and the callouts' routes. */
struct PadGeometry
{
    QPainterPath body;
    QPointF ls, rs, dpad, abxy, view, menu, guide;
    QRectF touchpad, lightBar;
    QMap<int, QPainterPath> parts;
    QList<CalloutSpec> callouts;
};

/* How far a part made of @p rects must move toward the middle of @p body
   for every one of them to sit inside it with @p margin to spare all
   round: (0,0) for one that already does. */
QPointF insideOffset(const QPainterPath &body, const QList<QRectF> &rects, qreal margin)
{
    QRectF all;
    for (const QRectF &r : rects)
        all = all.united(r);
    const QPointF mid = body.boundingRect().center();
    QPointF off;
    for (int i = 0; i < 800; ++i)
    {
        bool in = true;
        for (const QRectF &r : rects)
            in = in && body.contains(r.translated(off).adjusted(-margin, -margin, margin, margin));
        if (in)
            break;
        const QPointF d = mid - all.translated(off).center();
        const qreal len = qSqrt(d.x() * d.x() + d.y() * d.y());
        if (len < 0.5)
            break;
        off += d / len * 0.5;
    }
    return off;
}

QPainterPath roundRect(const QRectF &r, qreal radius)
{
    QPainterPath p;
    p.addRoundedRect(r, radius, radius);
    return p;
}

QPainterPath disc(const QPointF &c, qreal r)
{
    QPainterPath p;
    p.addEllipse(c, r, r);
    return p;
}

/* The pad's drawing: the Xbox layout (the left stick high, the D-pad and
   the right stick low, the guide button at the top) or the PlayStation
   one (the D-pad high, both sticks low either side of the middle, the
   touchpad at the top with Create and Options beside it, the PS button
   between the sticks), with the back paddles on the grips when @p
   paddles. Each part (a cluster: the D-pad's arms, the face buttons, the
   touchpad and its light bar) is pulled inside the outline with
   kBodyMargin to spare, so none crosses it whatever the numbers below
   say; the triggers and bumpers sit above the outline, clear of it. */
PadGeometry makeGeometry(bool ps, bool paddles)
{
    using R = GamepadRole::Role;
    PadGeometry g;
    QPainterPath body;
    body.addRoundedRect(QRectF(250, 96, 300, 160), 60, 60);
    for (int side = -1; side <= 1; side += 2)
    {
        QPainterPath grip;
        grip.addEllipse(QPointF(0, 0), 46, 70);
        QTransform gt;
        gt.translate(400 + side * 110, 256);
        gt.rotate(-side * 22);
        body = body.united(gt.map(grip));
    }
    g.body = body.simplified();

    g.abxy = QPointF(495, 160);
    if (ps)
    {
        g.dpad = QPointF(305, 172);
        g.ls = QPointF(350, 220);
        g.rs = QPointF(450, 220);
        g.view = QPointF(346, 126);      // Create
        g.menu = QPointF(454, 126);      // Options
        g.guide = QPointF(400, 184);     // PS, between the sticks
    }
    else
    {
        g.ls = QPointF(305, 160);
        g.dpad = QPointF(368, 220);
        g.rs = QPointF(432, 220);
        g.view = QPointF(372, 142);
        g.menu = QPointF(428, 142);
        g.guide = QPointF(400, 116);
    }
    g.touchpad = QRectF(364, 110, 72, 44);
    g.lightBar = QRectF(368, 103, 64, 3);

    QRectF trigger[2], bumper[2], paddle[2];
    for (int i = 0; i < 2; ++i)
    {
        const int side = i == 0 ? -1 : 1;
        trigger[i] = QRectF(400 + side * 107 - 30, 40, 60, 26);
        bumper[i] = QRectF(400 + side * 105 - 42, 72, 84, 16);
        paddle[i] = QRectF(400 + side * 117 - 14, 292, 28, 12);
    }

    QMap<int, QPainterPath> &parts = g.parts;
    parts[R::LeftTrigger] = roundRect(trigger[0], 9);
    parts[R::RightTrigger] = roundRect(trigger[1], 9);
    parts[R::LB] = roundRect(bumper[0], 8);
    parts[R::RB] = roundRect(bumper[1], 8);
    parts[R::Back] = roundRect(QRectF(g.view.x() - 11, g.view.y() - 6, 22, 12), 6);
    parts[R::Start] = roundRect(QRectF(g.menu.x() - 11, g.menu.y() - 6, 22, 12), 6);
    parts[R::Guide] = disc(g.guide, 12);
    const qreal fb = kFaceSpacing;
    parts[R::Y] = disc(g.abxy + QPointF(0, -fb), kFace);
    parts[R::X] = disc(g.abxy + QPointF(-fb, 0), kFace);
    parts[R::B] = disc(g.abxy + QPointF(fb, 0), kFace);
    parts[R::A] = disc(g.abxy + QPointF(0, fb), kFace);
    const qreal w = kArmWidth, arm = kArm;
    {
        const QPointF d = g.dpad;
        parts[R::DpadUp] = roundRect(QRectF(d.x() - w / 2, d.y() - w / 2 - arm, w, arm), 3);
        parts[R::DpadDown] = roundRect(QRectF(d.x() - w / 2, d.y() + w / 2, w, arm), 3);
        parts[R::DpadLeft] = roundRect(QRectF(d.x() - w / 2 - arm, d.y() - w / 2, arm, w), 3);
        parts[R::DpadRight] = roundRect(QRectF(d.x() + w / 2, d.y() - w / 2, arm, w), 3);
        QPainterPath hub;
        hub.addRect(QRectF(d.x() - w / 2, d.y() - w / 2, w, w));
        parts[FocusControlMap::DpadHub] = hub;
    }
    parts[R::LeftX] = disc(g.ls, kWell);
    parts[R::RightX] = disc(g.rs, kWell);
    if (ps)
    {
        parts[R::TouchClick] = roundRect(g.touchpad, 6);
        parts[FocusControlMap::LightBar] = roundRect(g.lightBar, 1.5);
    }
    if (paddles)
    {
        parts[FocusControlMap::LeftPaddle] = roundRect(paddle[0], 6);
        parts[FocusControlMap::RightPaddle] = roundRect(paddle[1], 6);
    }

    /* Inside the outline, by construction: each part, or cluster of parts
       (the D-pad, the face buttons, the touchpad and its light bar), moved
       in whole until every box of it sits kBodyMargin inside. The
       triggers and bumpers stay above it. */
    auto fit = [&g, &parts](const QList<int> &ids, QPointF *centre, QRectF *box = nullptr,
                            QRectF *box2 = nullptr) {
        QList<QRectF> rects;
        for (int id : ids)
            rects << parts.value(id).boundingRect();
        const QPointF off = insideOffset(g.body, rects, kBodyMargin);
        if (off.isNull())
            return;
        for (int id : ids)
            parts[id].translate(off);
        if (centre != nullptr)
            *centre += off;
        if (box != nullptr)
            box->translate(off);
        if (box2 != nullptr)
            box2->translate(off);
    };
    fit({ R::LeftX }, &g.ls);
    fit({ R::RightX }, &g.rs);
    fit({ R::DpadUp, R::DpadDown, R::DpadLeft, R::DpadRight, FocusControlMap::DpadHub }, &g.dpad);
    fit({ R::Y, R::X, R::B, R::A }, &g.abxy);
    fit({ R::Back }, &g.view);
    fit({ R::Start }, &g.menu);
    fit({ R::Guide }, &g.guide);
    if (ps)
        fit({ R::TouchClick, FocusControlMap::LightBar }, nullptr, &g.touchpad, &g.lightBar);
    if (paddles)
    {
        fit({ FocusControlMap::LeftPaddle }, nullptr, &paddle[0]);
        fit({ FocusControlMap::RightPaddle }, nullptr, &paddle[1]);
    }

    // The callouts: each line kept clear of the other controls.
    QList<CalloutSpec> &c = g.callouts;
    auto add = [&c](QList<int> roles, QPointF anchor, QPointF elbow, qreal row, bool left,
                    QPointF elbow2 = QPointF()) {
        c << CalloutSpec{ roles, anchor, elbow, elbow2, row, left };
    };
    add({ R::LeftTrigger }, QPointF(trigger[0].left() + 7, trigger[0].center().y()), QPointF(), 48, true);
    add({ R::LB }, QPointF(bumper[0].left() + 5, bumper[0].center().y()), QPointF(), 80, true);
    add({ R::RightTrigger }, QPointF(trigger[1].right() - 7, trigger[1].center().y()), QPointF(), 48, false);
    add({ R::RB }, QPointF(bumper[1].right() - 5, bumper[1].center().y()), QPointF(), 80, false);
    const QPointF abxy = g.abxy;
    if (ps)
    {
        // Left: the touchpad over Create, the D-pad, the left stick, L3.
        add({ R::TouchClick, R::TouchX }, QPointF(g.touchpad.left(), g.touchpad.top() + 8), QPointF(),
            108, true);
        add({ R::Back }, g.view - QPointF(11, 0), QPointF(), 136, true);
        add({ R::DpadUp, R::DpadDown, R::DpadLeft, R::DpadRight }, g.dpad - QPointF(arm + w / 2, 0),
            QPointF(), g.dpad.y(), true);
        add({ R::LeftX, R::LeftY }, g.ls - QPointF(kWell, 0), QPointF(), g.ls.y(), true);
        add({ R::LS }, g.ls + QPointF(0, 22), QPointF(g.ls.x(), g.ls.y() + 36), g.ls.y() + 36, true);
        // Right: Options, the face buttons (Square's line down between
        // Cross and the right stick), the right stick, R3.
        add({ R::Start }, g.menu + QPointF(11, 0), QPointF(), 108, false);
        add({ R::Y }, abxy + QPointF(13, -fb), QPointF(), 136, false);
        add({ R::B }, abxy + QPointF(fb + 13, 0), QPointF(), 166, false);
        add({ R::A }, abxy + QPointF(13, fb), QPointF(), 196, false);
        add({ R::X }, abxy + QPointF(-fb, 13), abxy + QPointF(-17, 40), abxy.y() + 68, false,
            abxy + QPointF(-9, 68));
        add({ R::RightX, R::RightY }, g.rs + QPointF(20, 16), QPointF(), g.rs.y() + 40, false);
        add({ R::RS }, g.rs + QPointF(0, 22), QPointF(g.rs.x(), g.rs.y() + 70), g.rs.y() + 70, false);
    }
    else
    {
        add({ R::Back }, g.view - QPointF(0, 6), QPointF(g.view.x(), 112), 112, true);
        add({ R::LeftX, R::LeftY }, g.ls - QPointF(kWell, 0), QPointF(), g.ls.y(), true);
        add({ R::LS }, g.ls + QPointF(0, 22), QPointF(g.ls.x(), g.ls.y() + 40), g.ls.y() + 40, true);
        add({ R::DpadUp, R::DpadDown, R::DpadLeft, R::DpadRight }, g.dpad - QPointF(arm + w / 2, 0),
            QPointF(), g.dpad.y() + 20, true);
        add({ R::Start }, g.menu - QPointF(0, 6), QPointF(g.menu.x(), 108), 108, false);
        add({ R::Y }, abxy + QPointF(13, -fb), QPointF(), 140, false);
        add({ R::B }, abxy + QPointF(fb + 13, 0), QPointF(), 172, false);
        add({ R::A }, abxy + QPointF(13, fb), QPointF(), 204, false);
        add({ R::X }, abxy + QPointF(-fb, 13), QPointF(abxy.x() - fb, 236), 236, false);
        add({ R::RightX, R::RightY }, g.rs + QPointF(20, 20), QPointF(), g.rs.y() + 48, false);
        add({ R::RS }, g.rs + QPointF(0, 22), QPointF(g.rs.x(), 300), 300, false);
    }
    if (paddles)
    {
        add({ FocusControlMap::LeftPaddle }, QPointF(paddle[0].left(), paddle[0].center().y()), QPointF(),
            paddle[0].center().y(), true);
        add({ FocusControlMap::RightPaddle }, QPointF(paddle[1].right(), paddle[1].center().y()), QPointF(),
            paddle[1].center().y(), false);
    }
    return g;
}

/* Made once for each layout: the outline is a union of curves. */
const PadGeometry &padGeometry(bool ps, bool paddles)
{
    static PadGeometry made[4];
    static bool done[4] = { false, false, false, false };
    const int i = (ps ? 2 : 0) + (paddles ? 1 : 0);
    if (!done[i])
    {
        made[i] = makeGeometry(ps, paddles);
        done[i] = true;
    }
    return made[i];
}

/* The usual name of a control, when the profile gives none. */
QString defaultName(int role, PadNames::Family family = PadNames::Xbox)
{
    if (PadNames::isPlayStation(family) || role == R::TouchClick)
    {
        const QString n = PadNames::name(GamepadRole::Role(role), family);
        if (!n.isEmpty())
            return n;
    }
    switch (role)
    {
        case R::A: return QStringLiteral("A");
        case R::B: return QStringLiteral("B");
        case R::X: return QStringLiteral("X");
        case R::Y: return QStringLiteral("Y");
        case R::LB: return QStringLiteral("LB");
        case R::RB: return QStringLiteral("RB");
        case R::Back: return QStringLiteral("View");
        case R::Start: return QStringLiteral("Menu");
        case R::LS: return QStringLiteral("LS");
        case R::RS: return QStringLiteral("RS");
        case R::Guide: return QStringLiteral("Guide");
        case R::DpadUp: return QStringLiteral("D-pad up");
        case R::DpadDown: return QStringLiteral("D-pad down");
        case R::DpadLeft: return QStringLiteral("D-pad left");
        case R::DpadRight: return QStringLiteral("D-pad right");
        case R::LeftX: case R::LeftY: return QStringLiteral("Left stick");
        case R::RightX: case R::RightY: return QStringLiteral("Right stick");
        case R::LeftTrigger: return QStringLiteral("LT");
        case R::RightTrigger: return QStringLiteral("RT");
        default: return QString();
    }
}

/* What fits on the control itself: the profile's name when it is short
   ("A", "L1"), a PlayStation shape by its name, else the place's usual
   letters for a shoulder button or the name's initial for a face button.
   A PlayStation pad: its own symbols, whatever the profile says. */
QString glyphText(int role, const QString &name, PadNames::Family family = PadNames::Xbox)
{
    if (PadNames::isPlayStation(family))
    {
        const QString g = PadNames::name(GamepadRole::Role(role), family, PadNames::Glyph);
        if (!g.isEmpty())
            return g;
    }
    if (!name.isEmpty() && name.size() <= 2)
        return name;
    QString squashed;
    for (const QChar c : name)
        if (c.isLetterOrNumber())
            squashed += c.toLower();
    if (squashed == QLatin1String("cross"))
        return QString::fromUtf8("\342\234\225");
    if (squashed == QLatin1String("circle"))
        return QString::fromUtf8("\342\227\213");
    if (squashed == QLatin1String("square"))
        return QString::fromUtf8("\342\226\241");
    if (squashed == QLatin1String("triangle"))
        return QString::fromUtf8("\342\226\263");
    switch (role)
    {
        case R::LB: case R::RB: case R::LeftTrigger: case R::RightTrigger:
            return defaultName(role);
        case R::A: case R::B: case R::X: case R::Y:
            return name.isEmpty() ? defaultName(role) : name.left(1).toUpper();
        default:
            return QString();
    }
}

QColor withAlpha(QColor c, int alpha)
{
    c.setAlpha(alpha);
    return c;
}

/* @p a, @p f of the way to @p b: the shades between text and background,
   which read in every theme where the palette's disabled roles may not. */
QColor blend(const QColor &a, const QColor &b, qreal f)
{
    return QColor::fromRgbF(float(a.redF() + (b.redF() - a.redF()) * f),
                            float(a.greenF() + (b.greenF() - a.greenF()) * f),
                            float(a.blueF() + (b.blueF() - a.blueF()) * f));
}

QString ctrlKeyName()
{
#if defined(Q_OS_MACOS)
    return QString::fromUtf8("\342\214\230");    // the command sign
#else
    return QStringLiteral("Ctrl");
#endif
}
}

FocusControlMap::FocusControlMap(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("focusControlMap"));
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void FocusControlMap::setMode(Mode mode)
{
    if (mode == m_mode)
        return;
    m_mode = mode;
    m_hover = -1;
    updateGeometry();
    update();
}

void FocusControlMap::setControls(const QMap<int, QString> &controls)
{
    m_controls = controls;
    update();
}

void FocusControlMap::setFamily(PadNames::Family family)
{
    if (family == m_family)
        return;
    m_family = family;
    update();
}

void FocusControlMap::setPaddles(bool shown)
{
    if (shown == m_paddles)
        return;
    m_paddles = shown;
    update();
}

void FocusControlMap::setLightColour(const QColor &colour)
{
    if (colour == m_light)
        return;
    m_light = colour;
    update();
}

void FocusControlMap::setStepDegrees(float step)
{
    m_step = step;
    update();
}

void FocusControlMap::setControlValue(int role, float value)
{
    // Seen: pressed, or pulled or pushed half way (a stick at rest jitters).
    const bool stick = role == R::LeftX || role == R::LeftY || role == R::RightX || role == R::RightY;
    if (stick ? qAbs(value - 0.5f) >= 0.25f
              : (role == R::LeftTrigger || role == R::RightTrigger) ? value >= 0.5f : value > 0.0f)
        m_seen.insert(role == R::LeftY ? int(R::LeftX) : role == R::RightY ? int(R::RightX) : role);
    if (role == R::LeftTrigger || role == R::RightTrigger)
        m_trigger[role == R::RightTrigger ? 1 : 0] = qBound(0.0f, value, 1.0f);
    switch (role)
    {
        case R::LeftX:  m_axis[0] = value; break;
        case R::LeftY:  m_axis[1] = value; break;
        case R::RightX: m_axis[2] = value; break;
        case R::RightY: m_axis[3] = value; break;
        default:
            if (value > 0.0f)
                m_lit.insert(role);
            else
                m_lit.remove(role);
            break;
    }
    update();
}

int FocusControlMap::canonicalKey(int key)
{
    switch (key)
    {
        case Qt::Key_Enter:     return Qt::Key_Return;
        case Qt::Key_Delete:    return Qt::Key_Backspace;
        case Qt::Key_Tab:       return Qt::Key_BracketRight;
        case Qt::Key_Backtab:   return Qt::Key_BracketLeft;
        case Qt::Key_Equal:     return Qt::Key_Plus;
        case Qt::Key_Underscore: return Qt::Key_Minus;
        case Qt::Key_T:         return Qt::Key_R;      // the target page, as R
        case Qt::Key_Less:      return Qt::Key_Comma;
        case Qt::Key_Greater:   return Qt::Key_Period;
        case Qt::Key_Colon:     return Qt::Key_Semicolon;
        case Qt::Key_QuoteDbl:  return Qt::Key_Apostrophe;
        default:                return key;
    }
}

void FocusControlMap::setKeyDown(int key, bool down)
{
    key = canonicalKey(key);
    if (down == m_keys.contains(key))
        return;
    if (down)
        m_keys.insert(key);
    else
        m_keys.remove(key);
    update();
}

void FocusControlMap::clearInput()
{
    m_lit.clear();
    m_keys.clear();
    for (float &a : m_axis)
        a = 0.5f;
    m_trigger[0] = m_trigger[1] = 0.0f;
    update();
}

void FocusControlMap::setLabels(Labels labels)
{
    if (labels == m_labels)
        return;
    m_labels = labels;
    m_hover = -1;
    updateGeometry();
    update();
}

void FocusControlMap::clearSeen()
{
    m_seen.clear();
    update();
}

void FocusControlMap::setPrompted(int role)
{
    if (role == m_prompted)
        return;
    m_prompted = role;
    update();
}

/* A control's own name on the pad in hand, for the Controller Test: the
   family's ("Cross", "L1", "Create"), with a PlayStation face button's
   symbol, else the profile's. */
QString FocusControlMap::ownName(int role) const
{
    switch (role)
    {
        case R::DpadUp: case R::DpadDown: case R::DpadLeft: case R::DpadRight:
            return tr("D-pad");
        case R::TouchClick: case R::TouchX:
            return tr("Touchpad");
        case LeftPaddle:
            return tr("M1 (left paddle)");
        case RightPaddle:
            return tr("M2 (right paddle)");
        default:
            break;
    }
    QString n = PadNames::name(GamepadRole::Role(role), m_family);
    if (n.isEmpty())
        n = controlName(role);
    if (PadNames::isPlayStation(m_family) && (role == R::A || role == R::B || role == R::X || role == R::Y))
        n += QStringLiteral(" ") + PadNames::name(GamepadRole::Role(role), m_family, PadNames::Glyph);
    return n;
}

QString FocusControlMap::nameLabel(int role) const
{
    const QString n = ownName(role);
    // The D-pad's label is all four arms': no one arm's hit on it.
    if (role == R::DpadUp || role == R::DpadDown || role == R::DpadLeft || role == R::DpadRight)
        return n;
    // What it does now (a hit button's hit), kept short: a long hit name never pushes the pad off.
    QString note = m_notes.value(role);
    if (note.size() > 28)
        note = note.left(27) + QString(QChar(0x2026));
    return note.isEmpty() ? n : tr("%1 \u00b7 %2").arg(n, note);
}

void FocusControlMap::setRoleNote(int role, const QString &note)
{
    if (m_notes.value(role) == note)
        return;
    if (note.isEmpty())
        m_notes.remove(role);
    else
        m_notes.insert(role, note);
    update();
}

QString FocusControlMap::stateText(int role) const
{
    const QString tick = QString::fromUtf8("\342\234\223 ");     // a check mark
    switch (role)
    {
        case R::LeftX: case R::LeftY: case R::RightX: case R::RightY:
        {
            const bool right = role == R::RightX || role == R::RightY;
            if (!isMapped(right ? R::RightX : R::LeftX) && !isMapped(right ? R::RightY : R::LeftY))
                return tr("not on this controller");
            // Y as a person reads it: up is +.
            const QPointF d = stickDeflection(right);
            return (wasSeen(right ? R::RightX : R::LeftX) ? tick : QString())
                   + tr("x %1  y %2").arg(QString::asprintf("%+.2f", d.x()),
                                          QString::asprintf("%+.2f", -d.y()));
        }
        case R::LeftTrigger: case R::RightTrigger:
        {
            if (!isMapped(role))
                return tr("not on this controller");
            const int pc = qRound(triggerLevel(role == R::RightTrigger) * 100.0f);
            return (wasSeen(role) ? tick : QString()) + tr("%1 %").arg(pc);
        }
        case R::DpadUp: case R::DpadDown: case R::DpadLeft: case R::DpadRight:
        {
            const struct { int role; const char *arrow; } arms[] = {
                { R::DpadUp, "\342\226\262" }, { R::DpadDown, "\342\226\274" },
                { R::DpadLeft, "\342\227\200" }, { R::DpadRight, "\342\226\266" } };
            QStringList held;
            int seen = 0, mapped = 0;
            for (const auto &a : arms)
            {
                if (isLit(a.role))
                    held << QString::fromUtf8(a.arrow);
                seen += wasSeen(a.role) ? 1 : 0;
                mapped += isMapped(a.role) ? 1 : 0;
            }
            if (mapped == 0)
                return tr("not on this controller");
            if (!held.isEmpty())
                return tr("pressed %1").arg(held.join(QLatin1Char(' ')));
            return seen == 0 ? tr("not pressed yet") : tick + tr("%1 of 4 seen").arg(seen);
        }
        default:
            break;
    }
    if (role == R::TouchX)
        role = R::TouchClick;
    if (!isMapped(role))
        return tr("not on this controller");
    if (m_lit.contains(role))
        return tr("pressed");
    if (role == R::TouchClick && isLit(role))
        return tr("touched");
    return wasSeen(role) ? tick + tr("seen") : tr("not pressed yet");
}

void FocusControlMap::setTool(ControllerScheme::Tool tool)
{
    if (tool == m_tool)
        return;
    m_tool = tool;
    update();
}

QString FocusControlMap::actionText(int role) const
{
    // The back paddles have no job in any tool: the Controller Test names them.
    if (role >= LeftPaddle)
        return QString();
    // The Run role has a map of its own (PadRun): only what it uses is named.
    if (m_tool == ControllerScheme::RunTool)
        return PadNames::expand(PadRun::label(PadRun::actionFor(GamepadRole::Role(role))), m_family);
    switch (role)
    {
        case R::LeftX: case R::LeftY:
            return ControllerScheme::stickLabel(m_tool, false);
        case R::RightX: case R::RightY:
            return ControllerScheme::stickLabel(m_tool, true);
        case R::DpadUp:
            // The D-pad's one callout reads its up arm: say all four.
            /* Up is in, down is out; right tightens the focus, left loosens
               (in Refine, LS's own label says the D-pad also pages through
               colour and gobo: here it would crowd the pad off the map). */
            return tr("\342\226\262Spot down \342\226\274Flood out  \342\227\200Softer Sharper\342\226\266");
        case R::DpadDown:
            return tr("Flood out");
        case R::DpadLeft:
            return tr("Softer");
        case R::DpadRight:
            return tr("Sharper");
        case R::TouchClick: case R::TouchX: case R::TouchY: case R::TouchDown:
        case R::Touch2X: case R::Touch2Y: case R::Touch2Down:
            // Board Q170: a trackpad's fine aim; two fingers zoom and focus.
            return tr("Fine nudge \302\267 2 fingers: zoom, focus");
        default:
            break;
    }
    // Everything else: the one layout, in this tool's words.
    return PadNames::expand(ControllerScheme::label(m_tool, ControllerScheme::verbFor(GamepadRole::Role(role))),
                            m_family);
}

QString FocusControlMap::controlName(int role) const
{
    // A PlayStation pad: its own names (Share on a DualShock 4, Create on a
    // DualSense), whatever its profile calls them.
    if (PadNames::isPlayStation(m_family))
    {
        const QString own = defaultName(role, m_family);
        if (!own.isEmpty())
            return own;
    }
    const QString n = m_controls.value(role);
    return n.isEmpty() ? defaultName(role, m_family) : n;
}

bool FocusControlMap::isMapped(int role) const
{
    if (role == LeftPaddle || role == RightPaddle)
        return m_paddles;
    return m_controls.contains(role);
}

bool FocusControlMap::isLit(int role) const
{
    // The touchpad lights while a finger is on it, as well as clicked.
    if (role == R::TouchClick && (m_lit.contains(R::TouchDown) || m_lit.contains(R::Touch2Down)))
        return true;
    return m_lit.contains(role);
}

QPointF FocusControlMap::stickDeflection(bool fine) const
{
    const int i = fine ? 2 : 0;
    return QPointF((m_axis[i] - 0.5) * 2.0, (m_axis[i + 1] - 0.5) * 2.0);
}

/* The keys that are a controller verb, so the keyboard map says what the
   controller map says, in the tool's words (ControllerScheme::label()). */
static ControllerScheme::Verb keyVerb(int key)
{
    using V = ControllerScheme::Verb;
    switch (key)
    {
        case Qt::Key_BracketLeft:  return V::PreviousItem;
        case Qt::Key_BracketRight: return V::NextItem;
        case Qt::Key_PageUp:       return V::PreviousGroup;
        case Qt::Key_PageDown:     return V::NextGroup;
        case Qt::Key_G:            return V::CycleScope;
        case Qt::Key_Return:       return V::Keep;
        case Qt::Key_Backspace:    return V::Revert;
        case Qt::Key_0:            return V::Reset;
        case Qt::Key_Control:
        case Qt::Key_Z:            return V::Undo;
        case Qt::Key_Escape:       return V::Exit;
        case Qt::Key_R:            return V::Alternate;
        case Qt::Key_W:            return V::WhereAmI;
        case Qt::Key_Comma:        return V::ZoomNarrower;
        case Qt::Key_Period:       return V::ZoomWider;
        case Qt::Key_Semicolon:    return V::FocusNearer;
        case Qt::Key_Apostrophe:   return V::FocusFarther;
        default:                   return V::NoVerb;
    }
}

QString FocusControlMap::keyAction(int key) const
{
    if (m_tool == ControllerScheme::RunTool)
        return QString();
    key = canonicalKey(key);
    const ControllerScheme::Verb verb = keyVerb(key);
    if (verb != ControllerScheme::NoVerb)
        return PadNames::expand(ControllerScheme::label(m_tool, verb), m_family);
    switch (key)
    {
        case Qt::Key_Minus:        return tr("Step \303\26710");
        case Qt::Key_Plus:         return tr("Step \303\22710");
        case Qt::Key_Shift:        return tr("With arrows: 1\302\260");
        case Qt::Key_D:            return tr("Mark dead");
        case Qt::Key_H:            return tr("Hold every light");
        case Qt::Key_U:            return tr("Next unsaved light");
        case Qt::Key_N:            return tr("Say how many are unsaved");
        case Qt::Key_Up:
        case Qt::Key_Down:
        case Qt::Key_Left:
        case Qt::Key_Right:
            return tr("Nudge %1\302\260").arg(double(m_step), 0, 'g', 3);
        default:
            return QString();
    }
}

QList<int> FocusControlMap::clickable() const
{
    QList<int> ids;
    for (const Hit &h : m_hits)
        if (h.id != -1)
            ids << h.id;
    return ids;
}

bool FocusControlMap::isKeyLit(int key) const
{
    return m_keys.contains(canonicalKey(key));
}

QSize FocusControlMap::sizeHint() const
{
    return m_mode == ControllerMap ? QSize(640, 340) : QSize(700, 280);
}

QSize FocusControlMap::minimumSizeHint() const
{
    // The Controller Test's labels are short: the pad can be drawn smaller.
    if (m_mode == ControllerMap && m_labels == NameLabels)
        return QSize(460, 220);
    return m_mode == ControllerMap ? QSize(520, 280) : QSize(470, 190);
}

void FocusControlMap::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::FontChange)
        update();
    QWidget::changeEvent(event);
}

void FocusControlMap::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    m_hits.clear();
    if (m_mode == ControllerMap)
        paintController(p);
    else
        paintKeyboard(p);
}

/*****************************************************************************
 * The controller
 *****************************************************************************/

void FocusControlMap::paintController(QPainter &p)
{
    const QPalette &pal = palette();
    const QColor text = pal.color(QPalette::WindowText);
    const QColor bg = pal.color(QPalette::Window);
    const QColor dim = blend(bg, text, 0.38);       // greyed: not on this controller
    const QColor nameCol = blend(bg, text, 0.62);   // a control's own name
    const QColor hi = pal.color(QPalette::Highlight);
    const QColor hiText = pal.color(QPalette::HighlightedText);
    const QColor bodyFill = blend(pal.color(QPalette::Button), text, 0.07);
    const QColor face = pal.color(QPalette::Base);

    QFont actionFont = font();
    actionFont.setBold(true);
    QFont nameFont = font();
    nameFont.setPointSizeF(font().pointSizeF() * 0.85);
    const QFontMetricsF afm(actionFont), nfm(nameFont);

    /* The labels: each control Focus mode uses, in a column either side,
       with a line to the control. Row is the label's height in the pad's
       coordinates; elbow, when set, is where the line turns. */
    struct Callout
    {
        QList<int> roles;          ///< the control(s) it names
        QPointF anchor;            ///< on the control
        QPointF elbow;             ///< (0,0): straight across
        QPointF elbow2;            ///< a second turn, (0,0): none
        qreal row;
        bool left;
        QString action;
        QString name;
        bool mapped;
    };
    auto callout = [this](QList<int> roles, QPointF anchor, QPointF elbow, qreal row,
                          bool left, const QString &name = QString()) {
        Callout c;
        c.roles = roles;
        c.anchor = anchor;
        c.elbow = elbow;
        c.row = row;
        c.left = left;
        c.action = actionText(roles.first());
        c.mapped = false;
        for (int r : roles)
            c.mapped = c.mapped || isMapped(r);
        // The Controller Test: the control's own name, and what it reads.
        if (m_labels == NameLabels)
        {
            c.action = nameLabel(roles.first());
            c.name = stateText(roles.first());
            return c;
        }
        // Control Surfaces: what it does, over its name; nothing to do, no label.
        if (m_labels == JobLabels)
        {
            c.action = m_notes.value(roles.first());
            c.name = ownName(roles.first());
            return c;
        }
        c.name = name.isEmpty() ? controlName(roles.first()) : name;
        if (!c.mapped)
            c.name = tr("%1 (not on this controller)").arg(c.name);
        return c;
    };
    // The D-pad's own name: the profile's for "up", without the direction.
    QString dpadName = m_controls.value(R::DpadUp);
    if (dpadName.isEmpty() || dpadName.compare(QLatin1String("Up"), Qt::CaseInsensitive) == 0)
        dpadName = tr("D-pad");
    else
        dpadName = dpadName.remove(QRegularExpression(QStringLiteral("\\s*up$"),
                                                      QRegularExpression::CaseInsensitiveOption));

    // A stick's name, without the axis ("Left Stick X" is the left stick).
    auto stickName = [this](int xRole, const QString &fallback) {
        QString n = m_controls.value(xRole);
        n.remove(QRegularExpression(QStringLiteral("[\\s_-]*[Xx]$")));
        return n.isEmpty() ? fallback : n;
    };
    const bool ps = PadNames::isPlayStation(m_family);
    // Each family in its own layout; every part inside the outline.
    const PadGeometry &g = padGeometry(ps, m_paddles);
    const QPointF ls = g.ls, rs = g.rs;

    QList<Callout> callouts;
    for (const CalloutSpec &spec : g.callouts)
    {
        QString name;
        if (spec.roles.first() == R::LeftX)
            name = stickName(R::LeftX, tr("Left stick"));
        else if (spec.roles.first() == R::RightX)
            name = stickName(R::RightX, tr("Right stick"));
        else if (spec.roles.first() == R::DpadUp)
            name = dpadName;
        Callout c = callout(spec.roles, spec.anchor, spec.elbow, spec.row, spec.left, name);
        c.elbow2 = spec.elbow2;
        callouts << c;
    }

    // Room for the label columns, then the pad as large as fits between.
    const bool names = m_labels == NameLabels;
    const qreal gap = 8, margin = 6, lineGap = 6;
    qreal leftW = 0, rightW = 0, s = 0, total = 0, x0 = 0, y0 = 0;
    bool oneLine = false;   // a control's name and what it reads on one line
    /* Two lines a label while the rows (28 pad units apart) stay clear of
       each other; when the pad is drawn too small for that (a short
       window) a label is one line, so nothing collides. */
    for (int pass = 0; pass < 2; ++pass)
    {
        leftW = rightW = 0;
        for (const Callout &c : callouts)
        {
            const qreal w = oneLine ? afm.horizontalAdvance(c.action) + lineGap + nfm.horizontalAdvance(c.name)
                                    : qMax(afm.horizontalAdvance(c.action), nfm.horizontalAdvance(c.name));
            (c.left ? leftW : rightW) = qMax(c.left ? leftW : rightW, w);
        }
        if (names)
        {
            /* What a control reads changes as it is pressed: both columns as
               wide as the widest it can say, so the pad holds still. */
            const QString tick = QString::fromUtf8("\342\234\223 ");
            const QStringList widest = {
                tr("not on this controller"), tr("not pressed yet"),
                tick + tr("x %1  y %2").arg(QStringLiteral("-0.00"), QStringLiteral("-0.00")),
                tr("pressed %1").arg(QString::fromUtf8("\342\226\262 \342\226\274 \342\227\200 \342\226\266")),
                tick + tr("%1 of 4 seen").arg(4), tick + tr("%1 %").arg(100) };
            qreal wide = 0;
            for (const QString &w : widest)
                wide = qMax(wide, nfm.horizontalAdvance(w));
            if (oneLine)
                wide += lineGap + afm.horizontalAdvance(QStringLiteral("Right stick"));
            leftW = rightW = qMax(qMax(leftW, rightW), wide);
        }
        const qreal availW = width() - leftW - rightW - 2 * (gap + margin);
        const qreal availH = height() - 2 * margin;
        s = qBound(0.3, qMin(availW / kPad.width(), availH / kPad.height()), 1.8);
        total = leftW + gap + kPad.width() * s + gap + rightW;
        x0 = (width() - total) / 2.0;
        y0 = (height() - kPad.height() * s) / 2.0;
        if (pass == 0 && names && 28.0 * s < afm.height() + nfm.height() + 2.0)
            oneLine = true;
        else
            break;
    }

    QTransform t;
    t.translate(x0 + leftW + gap, y0);
    t.scale(s, s);
    t.translate(-kPad.left(), -kPad.top());

    /* Where each label sits (centre of its text): its row on the pad, pushed
       down where two on a side would touch, so no two ever collide. */
    const qreal labelH = oneLine ? qMax(afm.height(), nfm.height()) + 1.0 : afm.height() + nfm.height();
    QList<qreal> labelY;
    for (const Callout &c : callouts)
        labelY << t.map(QPointF(0, c.row)).y();
    for (int side = 0; side < 2; ++side)
    {
        QList<int> order;
        for (int i = 0; i < callouts.size(); ++i)
            if (callouts.at(i).left == (side == 0))
                order << i;
        std::sort(order.begin(), order.end(), [&labelY](int a, int b) { return labelY.at(a) < labelY.at(b); });
        for (int k = 1; k < order.size(); ++k)
            labelY[order.at(k)] = qMax(labelY.at(order.at(k)), labelY.at(order.at(k - 1)) + labelH);
    }

    const bool acts = m_labels == ActionLabels;
    auto addHit = [this, &t, acts](const QPainterPath &shape, int role, const QString &tip) {
        if (acts)       // the other pictures only show
            m_hits << Hit{ t.map(shape), role, tip };
    };
    const QString hoverTip = tr("Click to do it");

    // The body: a slab with two grips. What was drawn where, for tests.
    p.setPen(QPen(withAlpha(text, 130), 1.5));
    p.setBrush(bodyFill);
    m_bodyOutline = t.map(g.body);
    p.drawPath(m_bodyOutline);
    m_partRects.clear();
    for (auto it = g.parts.constBegin(); it != g.parts.constEnd(); ++it)
        m_partRects.insert(it.key(), t.map(it.value()).boundingRect());

    // The lines, over the body and under the controls.
    p.save();
    for (int ci = 0; ci < callouts.size(); ++ci)
    {
        const Callout &c = callouts.at(ci);
        if (c.action.isEmpty())
            continue;
        QPen pen(withAlpha(c.mapped ? text : dim, c.mapped ? 120 : 90), 1.0);
        if (!c.mapped)
            pen.setStyle(Qt::DashLine);
        p.setPen(pen);
        const QPointF a = t.map(c.anchor);
        const QPointF end(c.left ? x0 + leftW + gap * 0.5 : x0 + total - rightW - gap * 0.5,
                          labelY.at(ci));
        QPolygonF line;
        line << a;
        if (!c.elbow.isNull())
            line << t.map(c.elbow);
        if (!c.elbow2.isNull())
            line << t.map(c.elbow2);
        else
            line << QPointF(a.x() + (c.left ? -6.0 : 6.0) * s, end.y());
        line << end;
        p.drawPolyline(line);
        p.setBrush(c.mapped ? text : dim);
        p.setPen(Qt::NoPen);
        p.drawEllipse(a, 2.0, 2.0);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
    }
    p.restore();

    auto stateColours = [&](int role, bool mapped, QColor &fill, QColor &pen, QColor &label) {
        if (isLit(role))
        {
            fill = hi;
            pen = hi.darker(130);
            label = hiText;
        }
        else if (mapped)
        {
            fill = face;
            pen = withAlpha(text, m_hover == role ? 230 : 160);
            label = text;
        }
        else
        {
            fill = bodyFill;
            pen = withAlpha(dim, 150);
            label = dim;
        }
    };
    /* The Controller Test's marks: a tick on a control that has answered,
       and a dashed ring round the one Check Mapping asks for. */
    auto drawSeen = [&](const QPointF &at) {
        const qreal r = qMax(4.5, 5.0 * s);
        p.setPen(QPen(bg, 1.0));
        p.setBrush(text);
        p.drawEllipse(at, r, r);
        QPainterPath tick;
        tick.moveTo(at + QPointF(-0.5 * r, 0.0));
        tick.lineTo(at + QPointF(-0.1 * r, 0.42 * r));
        tick.lineTo(at + QPointF(0.55 * r, -0.4 * r));
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(bg, qMax(1.4, 0.32 * r), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPath(tick);
    };
    auto drawPrompt = [&](const QPainterPath &shape) {
        const QRectF b = shape.boundingRect();
        QTransform grow;
        grow.translate(b.center().x(), b.center().y());
        grow.scale((b.width() + 10) / b.width(), (b.height() + 10) / b.height());
        grow.translate(-b.center().x(), -b.center().y());
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(text, 2.0, Qt::DashLine));
        p.drawPath(t.map(grow.map(shape)));
    };
    auto drawControl = [&](const QPainterPath &shape, int role, const QString &glyph,
                           const QColor &accent = QColor()) {
        const bool mapped = isMapped(role);
        QColor fill, pen, label;
        stateColours(role, mapped, fill, pen, label);
        const QPainterPath mappedShape = t.map(shape);
        if (names)
        {
            /* Held: filled, with a heavy outline (not by colour alone). A
               trigger fills from the bottom as far as it is pulled. */
            const bool trigger = role == R::LeftTrigger || role == R::RightTrigger;
            const float level = trigger ? triggerLevel(role == R::RightTrigger) : 0.0f;
            const bool held = trigger ? level > 0.02f : isLit(role);
            const QRectF box = mappedShape.boundingRect();
            QRectF bar = box;
            if (trigger)
                bar.setTop(box.bottom() - box.height() * level);
            p.setPen(Qt::NoPen);
            p.setBrush(trigger ? (mapped ? face : bodyFill) : fill);
            p.drawPath(mappedShape);
            if (trigger && level > 0.0f)
            {
                p.save();
                p.setClipPath(mappedShape);
                p.fillRect(bar, hi);
                p.restore();
            }
            p.setBrush(Qt::NoBrush);
            p.setPen(held ? QPen(text, 2.6) : QPen(pen, 1.2));
            p.drawPath(mappedShape);
            if (accent.isValid() && mapped && !held)
            {
                p.setPen(QPen(accent, 2.0));
                p.drawPath(mappedShape);
            }
            if (!glyph.isEmpty())
            {
                QFont f = font();
                f.setBold(true);
                f.setPixelSize(qMax(7, int(qMin(shape.boundingRect().height() * 0.62, 14.0) * s)));
                p.setFont(f);
                // Over a trigger's level the letters turn, so they read on both.
                p.save();
                if (trigger)
                {
                    QRectF above = box;
                    above.setBottom(bar.top());
                    p.setClipRect(above);
                    p.setPen(mapped ? text : dim);
                    p.drawText(box, Qt::AlignCenter, glyph);
                    p.setClipRect(bar);
                    p.setPen(hiText);
                }
                else
                    p.setPen(label);
                p.drawText(box, Qt::AlignCenter, glyph);
                p.restore();
            }
            if (wasSeen(role) && !held)
                drawSeen(box.topRight());
            if (m_prompted == role && m_prompted != R::None)
                drawPrompt(shape);
            return;
        }
        p.setBrush(fill);
        p.setPen(QPen(pen, 1.2));
        p.drawPath(mappedShape);
        if (accent.isValid() && mapped && !isLit(role))
        {
            p.setPen(QPen(accent, 2.0));
            p.setBrush(Qt::NoBrush);
            p.drawPath(mappedShape);
        }
        if (!glyph.isEmpty())
        {
            QFont f = font();
            f.setBold(true);
            f.setPixelSize(qMax(7, int(qMin(shape.boundingRect().height() * 0.62, 14.0) * s)));
            p.setFont(f);
            p.setPen(label);
            p.drawText(mappedShape.boundingRect(), Qt::AlignCenter, glyph);
        }
        if (!actionText(role).isEmpty())
            addHit(shape, role, QStringLiteral("%1: %2").arg(controlName(role), actionText(role)));
    };

    // Triggers and bumpers.
    for (int trig : { int(R::LeftTrigger), int(R::RightTrigger) })
        drawControl(g.parts.value(trig), trig, glyphText(trig, m_controls.value(trig), m_family));
    for (int bump : { int(R::LB), int(R::RB) })
        drawControl(g.parts.value(bump), bump, glyphText(bump, m_controls.value(bump), m_family));

    // View, Guide, Menu (Create, PS, Options).
    drawControl(g.parts.value(R::Back), R::Back, QString());
    drawControl(g.parts.value(R::Start), R::Start, QString());
    drawControl(g.parts.value(R::Guide), R::Guide, ps ? QStringLiteral("PS") : QString());

    /* A PlayStation pad's touchpad (the whole pad clicks), lit while a
       finger is on it, and its light bar along the top in the status
       lamp's colour (Q126). An Xbox pad has neither. */
    if (ps)
    {
        drawControl(g.parts.value(R::TouchClick), R::TouchClick, QString());
        p.setPen(Qt::NoPen);
        p.setBrush(m_light.isValid() ? m_light : withAlpha(dim, 120));
        p.drawPath(t.map(g.parts.value(LightBar)));
    }

    /* The back paddles (a DualSense Edge's M1 and M2), on the grips: only
       once the pad has sent one. */
    if (m_paddles)
    {
        drawControl(g.parts.value(LeftPaddle), LeftPaddle, QStringLiteral("M1"));
        drawControl(g.parts.value(RightPaddle), RightPaddle, QStringLiteral("M2"));
    }

    /* Face buttons in their own colours: the Xbox's when they carry the
       Xbox letters, a PlayStation's always. */
    for (int role : { int(R::Y), int(R::X), int(R::B), int(R::A) })
    {
        const QString glyph = glyphText(role, m_controls.value(role), m_family);
        const QString name = m_controls.value(role);
        const bool xbox = name.isEmpty() || name.compare(defaultName(role), Qt::CaseInsensitive) == 0;
        const QColor accent = PadNames::faceColour(GamepadRole::Role(role), m_family);
        drawControl(g.parts.value(role), role, glyph, ps || xbox ? accent : QColor());
    }

    // The D-pad: four arms round a hub.
    {
        const bool any = isMapped(R::DpadUp) || isMapped(R::DpadDown)
                         || isMapped(R::DpadLeft) || isMapped(R::DpadRight);
        p.setBrush(any ? face : bodyFill);
        p.setPen(Qt::NoPen);
        p.drawPath(t.map(g.parts.value(DpadHub)));
        for (int role : { int(R::DpadUp), int(R::DpadDown), int(R::DpadLeft), int(R::DpadRight) })
            drawControl(g.parts.value(role), role, QString());
    }

    // The sticks: a well, and the cap where the stick is.
    auto drawStick = [&](const QPointF &c, int xRole, int yRole, int clickRole, bool fine) {
        const bool mapped = isMapped(xRole) || isMapped(yRole);
        QPainterPath well;
        well.addEllipse(c, kWell, kWell);
        p.setBrush(mapped ? face.darker(108) : bodyFill);
        p.setPen(QPen(withAlpha(mapped ? text : dim, mapped ? 150 : 130), 1.2));
        p.drawPath(t.map(well));

        const QPointF d = stickDeflection(fine);
        const bool moved = qAbs(d.x()) > 0.1 || qAbs(d.y()) > 0.1;
        const QPointF capAt = c + QPointF(qBound(-1.0, d.x(), 1.0), qBound(-1.0, d.y(), 1.0)) * kStickTravel;
        QPainterPath cap;
        cap.addEllipse(capAt, kWell - kStickTravel, kWell - kStickTravel);
        QColor fill, pen, label;
        stateColours(clickRole, mapped, fill, pen, label);
        if (moved && mapped && !names)
        {
            fill = hi;
            pen = hi.darker(130);
        }
        p.setBrush(fill);
        // The Controller Test: a click is the fill and a heavy outline.
        p.setPen(names && isLit(clickRole) ? QPen(text, 2.6) : QPen(pen, 1.2));
        p.drawPath(t.map(cap));
        // The grip ring on the cap.
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(withAlpha(moved && mapped ? hiText : (mapped ? text : dim), 70), 1.0));
        QPainterPath ring;
        ring.addEllipse(capAt, 11, 11);
        p.drawPath(t.map(ring));
        if (names)
        {
            /* Where the stick is: a dot, on a line from the middle once it
               is off it. Ticks: the well's for a push, the cap's for a
               click. */
            const QPointF mid = t.map(c), dot = t.map(capAt);
            if (moved)
            {
                p.setPen(QPen(hi, qMax(1.5, 2.0 * s), Qt::SolidLine, Qt::RoundCap));
                p.drawLine(mid, dot);
            }
            const qreal r = qMax(3.5, 4.5 * s);
            p.setPen(QPen(text, 1.2));
            p.setBrush(moved ? hi : withAlpha(text, 160));
            p.drawEllipse(dot, r, r);
            const QRectF wb = t.map(well).boundingRect();
            if (wasSeen(xRole))
                drawSeen(QPointF(wb.right() - wb.width() * 0.12, wb.top() + wb.height() * 0.12));
            if (wasSeen(clickRole) && !isLit(clickRole))
                drawSeen(t.map(capAt + QPointF(0, -17)));
            if (m_prompted != R::None && (m_prompted == xRole || m_prompted == yRole))
                drawPrompt(well);
            else if (m_prompted != R::None && m_prompted == clickRole)
                drawPrompt(cap);
        }
        else if (mapped && acts)
            m_hits << Hit{ t.map(well), -1, tr("%1: %2").arg(controlName(xRole), actionText(xRole)) };
    };
    drawStick(ls, R::LeftX, R::LeftY, R::LS, false);
    drawStick(rs, R::RightX, R::RightY, R::RS, true);

    // The labels.
    for (int ci = 0; ci < callouts.size(); ++ci)
    {
        const Callout &c = callouts.at(ci);
        if (c.action.isEmpty())
            continue;
        const qreal y = labelY.at(ci);
        const qreal ah = afm.height(), nh = nfm.height();
        const qreal top = y - ah / 2.0;
        QRectF ar, nr;
        if (oneLine)
        {
            /* "Menu  not on this controller": the control's name, then what
               it reads, on the one line. */
            const qreal aw = afm.horizontalAdvance(c.action), nw = nfm.horizontalAdvance(c.name);
            const qreal h = qMax(ah, nh);
            if (c.left)
            {
                const qreal right = x0 + leftW;
                nr = QRectF(right - nw, y - h / 2.0, nw, h);
                ar = QRectF(right - nw - lineGap - aw, y - h / 2.0, aw, h);
            }
            else
            {
                const qreal x = x0 + total - rightW;
                ar = QRectF(x, y - h / 2.0, aw, h);
                nr = QRectF(x + aw + lineGap, y - h / 2.0, nw, h);
            }
        }
        else if (c.left)
        {
            ar = QRectF(x0, top, leftW, ah);
            nr = QRectF(x0, top + ah, leftW, nh);
        }
        else
        {
            const qreal x = x0 + total - rightW;
            ar = QRectF(x, top, rightW, ah);
            nr = QRectF(x, top + ah, rightW, nh);
        }
        const Qt::Alignment al = ((c.left && !oneLine) ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter;
        bool lit = false;
        for (int r : c.roles)
            lit = lit || isLit(r);
        if (c.roles.contains(R::LeftX))
            lit = qAbs(stickDeflection(false).x()) > 0.1 || qAbs(stickDeflection(false).y()) > 0.1;
        if (c.roles.contains(R::RightX))
            lit = qAbs(stickDeflection(true).x()) > 0.1 || qAbs(stickDeflection(true).y()) > 0.1;
        if (lit && c.mapped)
        {
            p.setPen(Qt::NoPen);
            p.setBrush(withAlpha(hi, 70));
            p.drawRoundedRect(ar.united(nr).adjusted(-4, -1, 4, 1), 4, 4);
        }
        // The control Check Mapping asks for: its label ringed too.
        bool asked = false;
        for (int r : c.roles)
            asked = asked || (names && m_prompted != R::None && r == m_prompted);
        if (c.roles.contains(R::LeftX) || c.roles.contains(R::RightX))
            asked = asked || (names && m_prompted != R::None
                              && m_prompted == (c.roles.contains(R::LeftX) ? R::LeftY : R::RightY));
        if (asked)
        {
            p.setPen(QPen(text, 1.5, Qt::DashLine));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(ar.united(nr).adjusted(-4, -1, 4, 1), 4, 4);
        }
        p.setFont(actionFont);
        p.setPen(c.mapped ? text : dim);
        p.drawText(ar, al, c.action);
        p.setFont(nameFont);
        p.setPen(c.mapped ? nameCol : dim);
        p.drawText(nr, al, c.name);
        if (c.mapped && c.roles.size() == 1 && acts)
        {
            QPainterPath hp;
            hp.addRect(ar.united(nr));
            m_hits << Hit{ hp, c.roles.first(), hoverTip };
        }
    }
}

/*****************************************************************************
 * The keyboard
 *****************************************************************************/

void FocusControlMap::paintKeyboard(QPainter &p)
{
    const QPalette &pal = palette();
    const QColor text = pal.color(QPalette::WindowText);
    const QColor dim = blend(pal.color(QPalette::Window), text, 0.62);
    const QColor hi = pal.color(QPalette::Highlight);
    const QColor hiText = pal.color(QPalette::HighlightedText);
    const QColor keyFill = blend(pal.color(QPalette::Button), text, 0.07);

    const qreal s = qBound(0.5, qMin((width() - 8) / kKeys.width(), (height() - 8) / kKeys.height()), 1.6);
    QTransform t;
    t.translate((width() - kKeys.width() * s) / 2.0, (height() - kKeys.height() * s) / 2.0);
    t.scale(s, s);
    p.setTransform(t);

    QFont capFont = font();
    capFont.setPixelSize(15);
    capFont.setBold(true);
    QFont smallCapFont = capFont;
    smallCapFont.setPixelSize(12);
    QFont labelFont = font();
    labelFont.setPixelSize(11);
    const QFontMetricsF lfm(labelFont);

    const qreal kh = 38;
    auto key = [&](qreal x, qreal y, qreal w, int k, const QString &cap) {
        const QRectF r(x, y, w, kh);
        const bool lit = isKeyLit(k);
        const bool used = !keyAction(k).isEmpty();
        // A keycap: a shadow edge under the face.
        p.setPen(Qt::NoPen);
        p.setBrush(withAlpha(text, 50));
        p.drawRoundedRect(r.translated(0, 2), 6, 6);
        p.setBrush(lit ? hi : keyFill);
        p.setPen(QPen(lit ? hi.darker(130) : withAlpha(used ? text : dim, m_hover == k ? 230 : 140), 1.2));
        p.drawRoundedRect(r, 6, 6);
        p.setFont(cap.size() > 2 ? smallCapFont : capFont);
        p.setPen(lit ? hiText : (used ? text : dim));
        p.drawText(r, Qt::AlignCenter, cap);
        if (used)
        {
            QPainterPath hp;
            hp.addRoundedRect(r, 6, 6);
            m_hits << Hit{ t.map(hp), k, keyAction(k) };
        }
        return r;
    };
    /* Under a key (or keys): what it does, wrapped to the room it has. */
    const qreal lh = 3 * lfm.height();
    auto label = [&](const QRectF &under, qreal room, const QString &txt, bool lit) {
        if (txt.isEmpty())
            return;
        const QRectF lr(under.center().x() - room / 2.0, under.bottom() + 4, room, lh);
        p.setFont(labelFont);
        const QRectF used = lfm.boundingRect(lr, Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, txt);
        if (lit)
        {
            p.setPen(Qt::NoPen);
            p.setBrush(withAlpha(hi, 70));
            p.drawRoundedRect(used.adjusted(-4, -1, 4, 1), 4, 4);
        }
        p.setPen(text);
        p.drawText(lr, Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, txt);
    };
    const qreal pitch = 70, room = pitch - 4;
    auto single = [&](qreal x, qreal y, qreal w, int k, const QString &cap) {
        const QRectF r = key(x, y, w, k, cap);
        label(r, qMax(room, w + 8), keyAction(k), isKeyLit(k));
        return r;
    };

    // The top row: leave, step through, the second reference, zero, step size, revert.
    const qreal y1 = 6;
    single(6, y1, 52, Qt::Key_Escape, tr("Esc"));
    single(6 + pitch, y1, 42, Qt::Key_BracketLeft, QStringLiteral("["));
    single(6 + 2 * pitch, y1, 42, Qt::Key_BracketRight, QStringLiteral("]"));
    single(6 + 3 * pitch, y1, 42, Qt::Key_R, tr("R / T"));
    single(6 + 4 * pitch, y1, 42, Qt::Key_0, QStringLiteral("0"));
    single(6 + 5 * pitch, y1, 42, Qt::Key_Minus, QString::fromUtf8("\342\210\222"));
    single(6 + 6 * pitch, y1, 42, Qt::Key_Plus, QStringLiteral("+"));
    single(6 + 7 * pitch, y1, 60, Qt::Key_Backspace, QString::fromUtf8("\342\214\253"));

    // The second: the calls and the scope, and the session's own keys.
    const qreal y2 = 94;
    single(6, y2, 54, Qt::Key_PageUp, tr("PgUp"));
    single(6 + pitch, y2, 54, Qt::Key_PageDown, tr("PgDn"));
    single(6 + 2 * pitch, y2, 42, Qt::Key_G, QStringLiteral("G"));
    single(6 + 3 * pitch, y2, 42, Qt::Key_W, QStringLiteral("W"));
    single(6 + 4 * pitch, y2, 42, Qt::Key_U, QStringLiteral("U"));
    single(6 + 5 * pitch, y2, 42, Qt::Key_N, QStringLiteral("N"));
    single(6 + 6 * pitch, y2, 42, Qt::Key_D, QStringLiteral("D"));
    single(6 + 7 * pitch, y2, 42, Qt::Key_H, QStringLiteral("H"));

    // The third: shift, undo, save; the beam and the focus.
    const qreal y3 = 182;
    single(6, y3, 66, Qt::Key_Shift, QString::fromUtf8("\342\207\247"));
    const QRectF ck = key(6 + pitch + 6, y3, 44, Qt::Key_Control, ctrlKeyName());
    const QRectF zz = key(6 + pitch + 54, y3, 40, Qt::Key_Z, QStringLiteral("Z"));
    label(ck.united(zz), 2 * room, keyAction(Qt::Key_Z), isKeyLit(Qt::Key_Control) && isKeyLit(Qt::Key_Z));
    const QRectF ret = key(6 + 3 * pitch - 6, y3, 80, Qt::Key_Return, QString::fromUtf8("\342\217\216"));
    label(ret, qMax(room, 88.0), keyAction(Qt::Key_Return), isKeyLit(Qt::Key_Return));
    single(6 + 4 * pitch + 12, y3, 40, Qt::Key_Comma, QStringLiteral(","));
    single(6 + 5 * pitch + 12, y3, 40, Qt::Key_Period, QStringLiteral("."));
    single(6 + 6 * pitch + 12, y3, 40, Qt::Key_Semicolon, QStringLiteral(";"));
    single(6 + 7 * pitch + 12, y3, 40, Qt::Key_Apostrophe, QStringLiteral("'"));

    // The arrows, as on a keyboard: an inverted T, at the right.
    const qreal ax = 600, aw = 38;
    key(ax + aw + 4, y3 - kh - 4, aw, Qt::Key_Up, QString::fromUtf8("\342\206\221"));
    const QRectF lf = key(ax, y3, aw, Qt::Key_Left, QString::fromUtf8("\342\206\220"));
    const QRectF dn = key(ax + aw + 4, y3, aw, Qt::Key_Down, QString::fromUtf8("\342\206\223"));
    const QRectF rt = key(ax + 2 * (aw + 4), y3, aw, Qt::Key_Right, QString::fromUtf8("\342\206\222"));
    label(lf.united(dn).united(rt), 3 * aw + 8, keyAction(Qt::Key_Up),
          isKeyLit(Qt::Key_Up) || isKeyLit(Qt::Key_Down) || isKeyLit(Qt::Key_Left) || isKeyLit(Qt::Key_Right));

    p.setFont(labelFont);
    p.setPen(dim);
    p.drawText(QRectF(6, kKeys.height() - 18, 600, 16), Qt::AlignLeft | Qt::AlignVCenter,
               tr("The keys work whichever device is chosen."));
    p.resetTransform();
}

/*****************************************************************************
 * Clicking
 *****************************************************************************/

int FocusControlMap::hitAt(const QPointF &pos, QString *tip) const
{
    for (const Hit &h : m_hits)
        if (h.id != -1 && h.shape.contains(pos))
        {
            if (tip != nullptr)
                *tip = h.tip;
            return h.id;
        }
    return -1;
}

void FocusControlMap::mousePressEvent(QMouseEvent *event)
{
    const int id = hitAt(event->position());
    if (id < 0 || event->button() != Qt::LeftButton)
    {
        QWidget::mousePressEvent(event);
        return;
    }
    if (m_mode == ControllerMap)
        emit controlClicked(id);
    else
        emit keyClicked(id);
    event->accept();
}

void FocusControlMap::mouseMoveEvent(QMouseEvent *event)
{
    QString tip;
    const int id = hitAt(event->position(), &tip);
    if (id != m_hover)
    {
        m_hover = id;
        setCursor(id >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
        setToolTip(tip);
        update();
    }
    QWidget::mouseMoveEvent(event);
}

void FocusControlMap::leaveEvent(QEvent *event)
{
    if (m_hover != -1)
    {
        m_hover = -1;
        update();
    }
    QWidget::leaveEvent(event);
}
