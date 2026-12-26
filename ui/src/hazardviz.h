/*
  Q Light Controller Plus
  hazardviz.h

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

#ifndef HAZARDVIZ_H
#define HAZARDVIZ_H

#include <QElapsedTimer>
#include <QColor>
#include <QHash>
#include <QList>
#include <QObject>
#include <QPointF>
#include <QSet>

#include "qlcui_export.h"

class QPainter;
class QTimer;
class Doc;
class OutputRuleKeeper;

/** What a rig view shows of the show's hazards (fog, haze, CO2, flame,
 *  confetti), so an operator can SEE them without reading a list:
 *
 *   Idle    drawn as it is;
 *   Next    YELLOW: ready (a Burst READY -- its Hold pressed after its
 *           standby call and still held, not REFUSED or CUT -- or a
 *           Running hazard armed by every spotter on its list) and the NEXT cue -- the one GO plays --
 *           fires it;
 *   Firing  RED: its output is live now (OutputRuleKeeper::hazardLive());
 *   Preview GREEN, dashed, tagged SAFE: Design, where the cue picked (or
 *           played) sets it above off. Drawn as it would look; the real
 *           unit is held safe (OutputRuleKeeper::PicturePreview);
 *   Skipped an outline tagged SKIPPED: Rehearsal, where the cue playing sets
 *           it above off and it was not cleared, or is locked out;
 *   Dry     GREEN, dashed, tagged DRY RUN: Rehearsal or Operate, cleared and
 *           its cue up, drawn as it would look, while the real unit stays
 *           off (OutputRuleKeeper::PictureDry).
 *
 *  One per view. It only READS the keeper and the cue runner's list; it
 *  polls on a timer that runs while the view is shown (setActive()), 5 Hz
 *  while quiet and 25 Hz while something is out, and tells the view when a
 *  state changed or a plume is animating. Nothing is allocated in the
 *  drawing calls. */
class QLC_UI_EXPORT HazardViz : public QObject
{
    Q_OBJECT

public:
    enum State { Idle = 0, Next, Firing, Preview, Skipped, Dry };

    explicit HazardViz(Doc *doc, QObject *parent = nullptr);

    /** The hazards the NEXT cue (what GO plays on the Run tab's list)
     *  sets above off. Empty when there is no next cue. Main thread. */
    static QSet<quint32> nextCueHazards(Doc *doc);
    /** The state of @p fixtureId given what the next cue fires. */
    static State stateOf(const OutputRuleKeeper *keeper, quint32 fixtureId,
                         const QSet<quint32> &nextCue);

    /** Ready to fire when its cue comes: a Burst's Hold is down, every
     *  spotter on a Running hazard's list has armed it. The only keeper read behind the yellow. */
    static bool readyToFire(const OutputRuleKeeper *keeper, quint32 fixtureId);

    /** The fills a hazard's state word sits on, wherever it is a badge (the
     *  Run tab's spotters, the Simple Desk's faders): SAFE green, ARMED
     *  yellow (HOLD DOWN too), ACTIVE dark red. Always with the word. */
    static QColor safeFill() { return QColor(0x8f, 0xc4, 0x9a); }
    static QColor armedFill() { return QColor(0xff, 0xc9, 0x3c); }
    static QColor firingFill() { return QColor(0xa3, 0x0f, 0x0f); }
    /** SAFE's diagonal hashes, where there is room for them */
    static QColor safeHatch() { return QColor(0x2e, 0x7d, 0x46, 150); }
    /** The text on safeFill() and armedFill(), and on firingFill() */
    static QColor onSafeOrArmed() { return QColor(0x1c, 0x1c, 0x1c); }
    static QColor onFiring() { return QColor(0xff, 0xff, 0xff); }

    /** The words for a hazard's or a spotter's state and the badge each sits
     *  on: one table for the Run tab, the footer and the Virtual Console, so
     *  a word and its colour mean the same everywhere. Green is only ever
     *  "nothing can come out"; yellow is cleared to fire; red is coming out
     *  now, or refused. */
    enum Look
    {
        LookSafe = 0,       ///< nothing can come out
        LookNoSpotter,      ///< nobody is ticked: it never fires
        LookWaiting,        ///< cleared by some of its spotters, not all
        LookStandby,        ///< the next cue fires it: press and hold now
        LookArmed,          ///< everyone has cleared it
        LookReady,          ///< the same, for one held down
        LookHoldDown,       ///< a spotter holds the button
        LookActive,         ///< coming out now
        LookSkipped,        ///< its cue played, and it wasn't cleared
        LookRefused,        ///< down before the call: let go, press again
        LookCut,            ///< let go mid-cue, or cut at its limit
        LookLockedOut,      ///< turned off at the desk until unlocked
        LookDryRun,         ///< it would come out, and the real one stays off
        LookFiresForReal,   ///< Live in a rehearsal where it would start dry
        LookCount
    };
    static QString lookWord(Look look);
    /** Its fill and text (the theme's own, asked again on
     *  StateColours::changed()); an invalid fill: an outline. */
    static QColor lookFill(Look look);
    static QColor lookInk(Look look);
    /** The two as a stylesheet fragment for a QLabel's badge */
    static QString lookStyle(Look look);

    static QColor stateColour(State s);
    static QString stateName(State s);

    /** Poll while true (the view is shown), not otherwise. */
    void setActive(bool on);
    bool active() const { return m_active; }
    /** Poll now. */
    void refresh();

    bool hasHazards() const { return !m_hazards.isEmpty(); }
    QList<quint32> hazards() const { return m_hazards; }
    State state(quint32 fixtureId) const { return State(m_state.value(fixtureId, Idle)); }
    bool isBurst(quint32 fixtureId) const { return m_burst.contains(fixtureId); }
    /** Nobody is on its spotter list: it never fires, and its tag says so */
    bool hasNoSpotter(quint32 fixtureId) const { return m_noSpotter.contains(fixtureId); }
    /** A laser: its own light is its effect, so no haze is drawn round it */
    bool isLaser(quint32 fixtureId) const { return m_lasers.contains(fixtureId); }
    /** Seconds since @p fixtureId went out; negative when it is not. */
    qreal age(quint32 fixtureId) const;
    /** Something is out: the view keeps repainting. */
    bool animating() const { return m_firing > 0; }

    /** A state ring and tint at @p c (pixels) for @p s; nothing for Idle. */
    static void drawState(QPainter &p, const QPointF &c, State s, qreal radius = kRingRadius);
    static constexpr qreal kRingRadius = 20.0;
    /** The state's word in a tag under a ring at @p c (@p p's coordinates)
     *  of @p radius: SAFE on green hashes with "preview only", SKIPPED in an
     *  outline. With @p noSpotter, NO SPOTTER in red in
     *  any state, for nothing fires it. Its size is the screen's, whatever @p p's zoom. Nothing for
     *  the other states. Returns its rectangle on the screen. */
    static QRectF drawTag(QPainter &p, const QPointF &c, State s, qreal radius = kRingRadius,
                          bool noSpotter = false);
    /** Skipped: the outline of what would have come out, nothing filled: a
     *  cone along @p along (a Burst), or with no @p along a circle. */
    static void drawSkippedOutline(QPainter &p, const QPointF &c, const QPointF &along, qreal radius);
    /** The age a preview's effect is drawn at: a still picture, so a cue
     *  picked in Design costs no repaints */
    static constexpr qreal kStillAge = 0.6;
    /** The flat views' effect: rings opening out from @p c while the hazard
     *  is out (@p burst), or a soft haze (running). @p age in seconds. */
    static void drawMark(QPainter &p, const QPointF &c, bool burst, qreal age, qreal scale = 1.0);
    /** The angled view's burst: a cone of particles from @p c along the
     *  screen vector @p along (its tip, in pixels). */
    static void drawPlume(QPainter &p, const QPointF &c, const QPointF &along, qreal age);
    /** The angled view's haze: a soft cloud about @p c. */
    static void drawHaze(QPainter &p, const QPointF &c, qreal radius, qreal age);

signals:
    /** A state changed (or a plume is moving): repaint. */
    void changed();

private:
    void poll();

    Doc *m_doc;
    QTimer *m_timer = nullptr;
    bool m_active = false;
    QList<quint32> m_hazards;
    QSet<quint32> m_burst;
    QSet<quint32> m_lasers;
    QSet<quint32> m_noSpotter;
    QHash<quint32, int> m_state;
    QHash<quint32, qint64> m_since;     ///< when each went out (m_clock ms)
    QElapsedTimer m_clock;
    int m_firing = 0;

    // The next cue is looked up about once a second, not at every poll.
    QSet<quint32> m_next;
    qint64 m_nextAt = -1000000;
};

#endif
