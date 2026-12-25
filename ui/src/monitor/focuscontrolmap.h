/*
  Q Light Controller Plus
  focuscontrolmap.h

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

#ifndef FOCUSCONTROLMAP_H
#define FOCUSCONTROLMAP_H

#include <QPainterPath>
#include <QPolygonF>
#include <QWidget>
#include <QHash>
#include <QMap>
#include <QSet>

#include "controllerscheme.h"
#include "gamepadrole.h"
#include "padnames.h"

/** @addtogroup ui UI
 * @{
 */

/**
 * Focus mode's map of its controls, drawn as the device itself: a gamepad
 * (a PlayStation pad in its own layout -- the D-pad high, both sticks low
 * either side of the middle -- and any other controller whose profile
 * gives roles in the Xbox one, with that profile's own names for its
 * buttons) or the keys of a
 * keyboard -- each labelled with what it does in Focus mode. What a control
 * does comes from its gamepad role (FocusSession::controlFor()), so a
 * controller is labelled by its own bindings; a control the profile does
 * not have is greyed. Controls light while they are pressed and the sticks
 * show their deflection, so the mapping can be checked on the hardware.
 * A click on a control does what pressing it would.
 *
 * The Controller Test draws the same pad with NameLabels: each control is
 * labelled with its own name on the pad in hand (A or Cross, LB or L1) and
 * what it reads now -- a trigger's pull, a stick's deflection -- with a
 * mark on every control that has answered since clearSeen(). Nothing there
 * is clickable: it only shows what the controller sends.
 *
 * Control Surfaces draws it with JobLabels: each control that does something
 * is labelled with what (setRoleNote()) over its own name; one that does
 * nothing has no label. It needs no controller connected.
 */
class FocusControlMap final : public QWidget
{
    Q_OBJECT

public:
    enum Mode { ControllerMap, KeyboardMap };
    enum Labels { ActionLabels, NameLabels, JobLabels };
    /** What the controller picture draws besides the gamepad roles (ids in
     *  partRects(), and LeftPaddle / RightPaddle for setControlValue()). */
    enum Part { LeftPaddle = 1000, RightPaddle, DpadHub, LightBar };

    explicit FocusControlMap(QWidget *parent = nullptr);

    Mode mode() const { return m_mode; }
    void setMode(Mode mode);

    /** What each control is labelled with: what it does in the tool
     *  (ActionLabels), or its own name and what it reads now (NameLabels,
     *  the Controller Test's picture: nothing on it can be clicked), or
     *  what setRoleNote() says it does (JobLabels, Control Surfaces': nor
     *  there). */
    Labels labels() const { return m_labels; }
    void setLabels(Labels labels);

    /** Which tool's words the controller is labelled with (Focus mode,
     *  Focus calls, Refine: one layout, ControllerScheme). */
    ControllerScheme::Tool tool() const { return m_tool; }
    void setTool(ControllerScheme::Tool tool);

    /** The controller's controls: GamepadRole::Role -> the profile's name
     *  for it (empty: named by role only). */
    void setControls(const QMap<int, QString> &controls);
    /** Which pad it is (board Q170): a PlayStation pad's controls are
     *  called by their own names (Cross, L1, Share, Options), drawn with
     *  their symbols and colours, with its touchpad and light bar. Each
     *  family is drawn in its own shape, traced from the real pad. */
    PadNames::Family family() const { return m_family; }
    void setFamily(PadNames::Family family);
    /** Draw the back paddles, M1 and M2, as chips on the grips: only for a
     *  pad that has sent one (the Controller Test, once it does). */
    bool paddles() const { return m_paddles; }
    void setPaddles(bool shown);
    /** The pad's light bar, as the status lamp sets it (invalid: off). */
    void setLightColour(const QColor &colour);
    QColor lightColour() const { return m_light; }

    /** The D-pad's and arrows' step, for their labels. */
    void setStepDegrees(float step);

    /** A control moved: 0 or 1 for a button, 0..1 (0.5 centred, Y 0 = up)
     *  for a stick axis. */
    void setControlValue(int role, float value);
    /** A key went down or up (Qt::Key; Return/Enter, Backspace/Delete,
     *  ]/Tab, [/Backtab and +/= are one key each here). */
    void setKeyDown(int key, bool down);
    /** Nothing held, sticks centred. */
    void clearInput();

    /** A trigger's pull as last read, 0..1. */
    float triggerLevel(bool right) const { return m_trigger[right ? 1 : 0]; }
    /** @p role was pressed (a trigger pulled half way, a stick pushed half
     *  way) since the last clearSeen(): its "seen" mark. A stick is seen by
     *  its X role (LeftX, RightX). */
    bool wasSeen(int role) const { return m_seen.contains(role); }
    QSet<int> seenControls() const { return m_seen; }
    void clearSeen();
    /** The control Check Mapping asks for, outlined (NameLabels only;
     *  GamepadRole::None: none). A stick by either of its axes. */
    void setPrompted(int role);
    int prompted() const { return m_prompted; }
    /** The second line under @p role's label with NameLabels ("pressed",
     *  "62 %", "x +0.31  y -0.80"...). */
    QString stateText(int role) const;
    /** What @p role does now, beside its name with NameLabels (the
     *  Controller Test): a hit button's "H1 Stab".
     *  Empty: its name only. With JobLabels it is the label itself, whole
     *  (the D-pad's under DpadUp, a stick's under its X role). */
    void setRoleNote(int role, const QString &note);
    QString roleNote(int role) const { return m_notes.value(role); }
    /** The first line of @p role's label as drawn with NameLabels: its
     *  name, and its note after it ("RT · Hit ▸ Stab"). */
    QString nameLine(int role) const { return nameLabel(role); }

    /* What it shows -- for the panel's tests. */
    /** What the map says @p role does ("Save", "Next head"...); empty for a
     *  control Focus mode does not use. */
    QString actionText(int role) const;
    /** The name the map gives @p role: the profile's, else the usual one. */
    QString controlName(int role) const;
    /** The controller has @p role (it is not greyed). */
    bool isMapped(int role) const;
    bool isLit(int role) const;
    /** A stick's deflection as drawn, -1..1 each way (Y -1 = up). */
    QPointF stickDeflection(bool fine) const;
    /** The action a key is labelled with; empty for a key not on the map. */
    QString keyAction(int key) const;
    bool isKeyLit(int key) const;
    /** The controls or keys the last paint drew to be clicked. */
    QList<int> clickable() const;
    /** The controller's outline as the last paint drew it, and the shape
     *  (and its box) of every part drawn on or above it (a role, or a
     *  Part; a stick is its well, under LeftX / RightX), in widget
     *  coordinates. Each layout puts every part on the face inside the
     *  outline, and the triggers and bumpers above it, clear of it. */
    QPainterPath bodyOutline() const { return m_bodyOutline; }
    QMap<int, QPainterPath> partShapes() const { return m_partShapes; }
    QMap<int, QRectF> partRects() const;
    /** The line from each labelled control to its label, by the (first)
     *  role it names, as the last paint drew them. */
    QMap<int, QPolygonF> calloutLines() const { return m_calloutLines; }

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    /** A control on the controller map was clicked (a GamepadRole::Role). */
    void controlClicked(int role);
    /** A key on the keyboard map was clicked (a Qt::Key). */
    void keyClicked(int key);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    struct Hit
    {
        QPainterPath shape;   ///< widget coordinates
        int id;               ///< a role, or a key
        QString tip;
    };

    void paintController(QPainter &p);
    /** @p role's name on the pad in hand ("Cross ✕", "L1", "D-pad"). */
    QString ownName(int role) const;
    /** ownName(), and its note after it. */
    QString nameLabel(int role) const;
    void paintKeyboard(QPainter &p);
    int hitAt(const QPointF &pos, QString *tip = nullptr) const;
    static int canonicalKey(int key);

private:
    Mode m_mode = ControllerMap;
    Labels m_labels = ActionLabels;
    ControllerScheme::Tool m_tool = ControllerScheme::FocusTool;
    PadNames::Family m_family = PadNames::Xbox;
    QColor m_light;
    QMap<int, QString> m_controls;
    QHash<int, QString> m_notes;  ///< setRoleNote()
    float m_step = 0.1f;
    QSet<int> m_lit;              ///< roles held
    float m_axis[4] = { 0.5f, 0.5f, 0.5f, 0.5f };   ///< LX LY RX RY
    float m_trigger[2] = { 0.0f, 0.0f };            ///< LT RT, 0..1
    QSet<int> m_seen;             ///< roles that answered (sticks by X)
    int m_prompted = 0;           ///< GamepadRole::None
    QSet<int> m_keys;             ///< keys held
    QList<Hit> m_hits;
    int m_hover = -1;
    bool m_paddles = false;
    QPainterPath m_bodyOutline;   ///< the last paint's, in widget coordinates
    QMap<int, QPainterPath> m_partShapes;
    QMap<int, QPolygonF> m_calloutLines;
};

/** @} */

#endif
