/*
  Q Light Controller Plus
  blackoutkeyguard.h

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

#ifndef BLACKOUTKEYGUARD_H
#define BLACKOUTKEYGUARD_H

#include <QHash>
#include <QObject>
#include <QString>

#include "qlcengine_export.h"

class QTimer;
class Doc;

/** @addtogroup engine Engine
 * @{
 */

/**
 * The Blackout key guard (board Q369; docs/features/control-surfaces.md,
 * "A Blackout key"): one rule for every board key that turns Blackout on
 * or off -- a Control Map Blackout job (any board, a computer key too),
 * the PMJ Black 1's O, a Virtual Console Blackout button played from a
 * board. Guarded, a press only arms it: the key held for holdMs() (about
 * a second) toggles Blackout, let go sooner it does nothing, and the
 * footer says which (arming(), said()). Not guarded, a press toggles it.
 *
 * When it is guarded is this computer's choice (Settings ▸ General ▸ Show
 * Controls, "Blackout key guard"; the App keeps it and hands it here):
 * in Operate only (the default: a show running is never blacked out by a
 * brush, and building in Design a key just works), always, or never.
 *
 * The emergency stop is not Blackout: it is never held here. The
 * toolbar's Blackout button and its shortcut are on the screen, not a
 * board key: they act at once, as ever. A board that goes away while its
 * key is held lets go of the arming (its release never comes).
 *
 * GUI thread only.
 */
class QLC_ENGINE_EXPORT BlackoutKeyGuard final : public QObject
{
    Q_OBJECT

public:
    explicit BlackoutKeyGuard(Doc *doc, QObject *parent = nullptr);
    ~BlackoutKeyGuard() override;

    enum Mode
    {
        GuardedInOperate = 0,   //!< held in Operate, a press in Design (the default)
        AlwaysGuarded,          //!< held in both modes
        NeverGuarded            //!< a press in both modes
    };
    Q_ENUM(Mode)

    static constexpr Mode defaultMode() { return GuardedInOperate; }
    /** How long a guarded key is held, ms. */
    static constexpr int kHoldMs = 1000;

    Mode mode() const { return m_mode; }
    /** Lets go of an arming in progress when it is no longer guarded. */
    void setMode(Mode mode);
    /** The choice in words, as Settings lists it. */
    static QString modeName(Mode mode);
    /** The setting's value ("operate", "always", "never") and back; an
     *  unknown one is the default. */
    static QString modeKey(Mode mode);
    static Mode modeFromKey(const QString &key);

    /** Test hook: the hold, in ms (kHoldMs unless set). */
    void setHoldMs(int ms) { m_holdMs = ms; }
    int holdMs() const { return m_holdMs; }

    /** Whether a Blackout key press is held now (the mode and the setting). */
    bool isGuardedNow() const;

    /** A Blackout key went down: @a source tells one key from another
     *  (its release names it), @a universe is its board's input (a
     *  computer key: none), @a keyName what the footer calls it ("O").
     *  Not guarded: Blackout toggles now. Guarded: it arms (arming()).
     *  A second key while one arms is ignored. */
    void press(const QString &source, quint32 universe, const QString &keyName);
    /** That key went up: an arming not yet done is let go of (said()). */
    void release(const QString &source);
    /** Lets go of an arming (the emergency stop, a mode change); @a why,
     *  when given, is said(). Keys held stay held: their resent values are
     *  no new press. */
    void cancel(const QString &why = QString());
    /** A show cleared or loaded: no arming, no key held. */
    void reset();
    /** Every computer key (no universe) let go, as its release: the app or
     *  the Virtual Console lost the keyboard, or the mode changed, and the
     *  real release may never come (an arming by one is let go, said). */
    void releaseComputerKeys();
    /** Whether @a source is down (pressed, not yet released). */
    bool isDown(const QString &source) const { return m_down.contains(source); }

    bool isArming() const { return !m_source.isEmpty(); }
    QString armingSource() const { return m_source; }
    /** The key whose press (or hold) toggled Blackout last. */
    QString lastSource() const { return m_lastSource; }

    /** The footer's line while a key arms, and after a release too soon. */
    QString armingText() const;
    QString tooSoonText() const;

signals:
    /** A guarded key went down: @a text for the footer while it is held. */
    void arming(const QString &text);
    /** The arming ended (done, let go, the board gone). */
    void armingEnded();
    /** Blackout was toggled by a key: on or off now. */
    void toggled(bool on);
    /** Something to tell the operator (let go too soon, the board went). */
    void said(const QString &text);

private slots:
    void slotHeld();
    void slotDeviceChanged(quint32 universe);
    /** The emergency stop lets go of an arming (it is never held by one). */
    void slotEmergencyStop();

private:
    /** Blackout to @a target (decided at the press); nothing when it is there already. */
    void toggle(const QString &source, bool target);
    void endArming();

    Doc *m_doc;
    Mode m_mode = defaultMode();
    int m_holdMs = kHoldMs;
    QTimer *m_timer;
    QString m_source;
    QString m_lastSource;
    QString m_keyName;
    quint32 m_universe = 0xFFFFFFFF;
    bool m_target = true;               //!< what the arming will set Blackout to
    QHash<QString, quint32> m_down;     //!< keys down, by source: their universe
};

/** @} */

#endif
