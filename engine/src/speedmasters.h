/*
  Q Light Controller Plus
  speedmasters.h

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

#ifndef SPEEDMASTERS_H
#define SPEEDMASTERS_H

#include <QElapsedTimer>
#include "qlcengine_export.h"
#include <QObject>
#include "faderpickup.h"
#include <QString>
#include <QMutex>
#include <QAtomicInt>
#include <QList>
#include <climits>
#include "showsongtempo.h"
#include <functional>

class QXmlStreamReader;
class QXmlStreamWriter;
class Doc;

/** @addtogroup engine Engine
 * @{
 */

#define KXMLQLCSpeedMasters QStringLiteral("SpeedMasters")

/**
 * The show's speed masters (docs/design/SPEED_SPREAD_DESIGN.md, S2): four tempo clocks
 * an effect, a look, a chase step, a chase or a collection can be put on, so
 * one tap or one fader moves everything on it.
 *
 * Each master either keeps its OWN tempo (a BPM, a tap, a rate fader) or
 * FOLLOWS the main beat clock (MasterTimer) or another master at a ratio --
 * ×2 and it plays two beats to the other's one, on the other's beats. A
 * master can be paused: its position stops and every effect on it freezes.
 *
 * What runs on a master reads its beatPosition() the way effects read the
 * main clock's. Readable from any thread.
 */
class QLC_ENGINE_EXPORT SpeedMasters final : public QObject
{
    Q_OBJECT

public:
    /** Sixteen are always there; a show uses -- lists, saves, offers --
     *  the first count() of them (4 to 16, 4 by default). */
    static const int MaxCount = 16;
    static const int DefaultCount = 4;
    int count() const;
    void setCount(int count);

    /** What a function, step or effect runs on. Stored as these numbers
     *  (an effect palette's "__speedMaster" param, the "SpeedMaster"
     *  attribute of functions and chase steps). */
    enum Assignment
    {
        Inherit = -1,   //!< whatever started it says (the default)
        Free = 0,       //!< no clock: its own speed, as before masters
        Master1 = 1,    //!< 1..Count: speed master N
        MainClock = 99, //!< the main beat clock (MasterTimer)
        /** A Follow source only: the running show's timeline -- its beat grid
         *  (the show's BPM) at its playhead, so a show following timecode
         *  takes everything on the master with it. No show running: the
         *  main clock. */
        ShowTimeline = 98
    };
    /** The tempo a function with a speed of its own (an EFX, an RGB
     *  Matrix, a WLED's effect) runs at as made: on a master at 240 BPM it
     *  runs twice as fast, at 60 half, paused it stops. */
    static constexpr double ReferenceBpm = 120.0;
    static bool isMaster(int assignment) { return assignment >= Master1 && assignment < Master1 + MaxCount; }
    /** "Inherit", "Free", "Main", "1".."4" (XML) and back. */
    static QString assignmentToString(int assignment);
    static int stringToAssignment(const QString &str);
    /** For people: "Speed master 2", "Main clock", "Own speed". */
    QString assignmentName(int assignment) const;

    enum Mode { Own, Follow };

    explicit SpeedMasters(Doc *doc, QObject *parent = nullptr);

    /** Back to four masters on their own at 120 BPM. */
    void reset();

    QString name(int index) const;
    void setName(int index, const QString &name);

    Mode mode(int index) const;
    /** What a Follow master follows: MainClock, ShowTimeline or 0..MaxCount-1. */
    int follows(int index) const;
    double ratio(int index) const;
    /** Follow @p source (MainClock or another master's index) at @p ratio.
     *  Refused (false) when it would make a loop or the ratio is not > 0. */
    bool setFollow(int index, int source, double ratio = 1.0);
    /** Back to its own tempo, carrying on from where it is. */
    void setOwn(int index);

    /** An Own master's set tempo (before the rate fader). */
    double setBpm(int index) const;
    void setBpm(int index, double bpm);
    /** An Own master's rate fader, 0..2 (1 = as set). */
    double rate(int index) const;
    void setRate(int index, double rate);
    bool isPaused(int index) const;
    void setPaused(int index, bool paused);

    /** Tap an Own master: tempo from its last four taps, beat on this one.
     *  A Follow master isn't tapped (false). */
    bool tap(int index);

    /** Tests: the clock (nanoseconds, any origin) that taps and beats are
     *  read on; an empty function goes back to the real one. What was
     *  anchored and tapped moves across with it, so no beat jumps and no
     *  tap is lost (tests that tap on a slow machine step this clock
     *  instead of waiting). It is called with this object's lock held: it
     *  must not call back into SpeedMasters. */
    void setClock(std::function<qint64()> clock);

    /** The tempo it is running at now (rate, ratio, what it follows), 0
     *  while paused. */
    double bpm(int index) const;
    /** Its running beat count (see MasterTimer::beatPosition()). */
    double beatPosition(int index) const;

    /** Beats of @p assignment (a master or MainClock) and its tempo; false
     *  for Free/Inherit. */
    bool clockFor(int assignment, double *beatPos, double *bpm) const;

    /** How many times a second an effect set to @p rate goes round: per beat
     *  of @p assignment when that is a clock, else at its own speed
     *  (@p ownRate, its __ownRate). 0 when it goes round three times or
     *  fewer in all (@p runs; 0 = it loops): too few to be a flicker. */
    double perSecond(double rate, int assignment, double ownRate, int runs) const;

    /** Which masters in use (bit N = master N+1) the show actually uses:
     *  an effect, look, chase, chase step or collection is on it, a control
     *  surface input drives it, or a used master follows it. One nothing
     *  uses has no business lighting up or taking footer room. */
    quint32 usedMask() const;
    /** Something in the show changed: usedMask() looks again, once, the
     *  next time it's asked (any thread). */
    void markUsageDirty() { m_usageDirty.storeRelaxed(1); }
    bool isUsed(int index) const { return (usedMask() >> index) & 1u; }
    /** A control outside the engine (a VC slider or speed dial on master
     *  @p index) counts as using it while held: hold(index, true) once,
     *  hold(index, false) when it lets go. */
    void hold(int index, bool on);
    /** Which masters something PLAYING now is on: a running function (its
     *  own choice or one handed down), an effect in a running look, and what
     *  those masters follow. Walks the running functions: ask it a few
     *  times a second, not every frame. */
    quint32 playingMask() const;

    /** What a control surface can drive on a master: Tap (a button),
     *  Rate (a fader, 0..200 %), Pause (a button: press to toggle). */
    enum Control { TapControl, RateControl, PauseControl, ControlCount };
    static QString controlToString(Control control);
    /** The input channel driving @p control of master @p index;
     *  universe UINT_MAX when none. */
    void setInput(int index, Control control, quint32 universe, quint32 channel);
    void clearInput(int index, Control control);
    bool input(int index, Control control, quint32 *universe, quint32 *channel) const;

    /** "Speed 1 fader: move it to 50% to take over" while the Rate fader
     *  driving master @p index waits to be picked up (FaderPickup); empty
     *  otherwise. The percent is where on the fader's travel: 100 % rate
     *  is its middle, so 50 %. */
    QString pickupHint(int index) const;

    /** Which way to move that waiting Rate fader: +1 up, -1 down, 0 when
     *  it is not waiting */
    int pickupDirection(int index) const;

    /** The running shows' timelines, told by each show itself (any thread,
     *  the timer's above all) so the masters that follow them never look
     *  for them. A show starts with its BPM grid (0: none, a Time show), its
     *  playhead and its songs' own tempos, and is the timeline until it
     *  stops or another starts (that one stopping hands it back). Its
     *  playhead each tick; its songs again when one's tempo changes
     *  (timelineSongs: only a show that is a timeline, never one that has
     *  stopped). */
    void timelineStarted(const void *show, double gridBpm, quint32 ms, const QList<ShowSongTempo> &songs);
    void timelineSongs(const void *show, double gridBpm, const QList<ShowSongTempo> &songs);
    void timelineAt(const void *show, quint32 ms);
    void timelineStopped(const void *show);
    /** A show is playing (its timeline drives what follows it) */
    bool timelineRunning() const;

public slots:
    /** A value from an input universe (InputOutputMap::inputValueChanged). */
    void slotInputValue(quint32 universe, quint32 channel, uchar value);

public:
    bool loadXML(QXmlStreamReader &root);
    bool saveXML(QXmlStreamWriter *doc) const;
    /** Nothing changed from reset(): not written to the file. */
    bool isDefault() const;

signals:
    void changed(int index);
    void countChanged(int count);

private:
    struct Master
    {
        QString name;
        Mode mode = Own;
        int follows = MainClock;
        double ratio = 1.0;
        double bpm = 120.0;
        double rate = 1.0;
        bool paused = false;
        qint64 anchorNs = 0;        //!< Own: clock time of the anchor
        double anchorBeats = 0;     //!< Own: position at the anchor; paused: the frozen position
        QList<qint64> taps;
        quint32 inUniverse[ControlCount] = { UINT_MAX, UINT_MAX, UINT_MAX };
        quint32 inChannel[ControlCount] = { UINT_MAX, UINT_MAX, UINT_MAX };
        uchar inLast[ControlCount] = { 0, 0, 0 };   //!< for a button's press
        FaderPickup ratePickup;     //!< the Rate fader's soft takeover
        int held = 0;               //!< hold(): VC widgets driving it
    };

    bool valid(int index) const { return index >= 0 && index < MaxCount; }
    double positionLocked(int index, qint64 now, double mainPos, int depth = 0) const;
    double bpmLocked(int index, double mainBpm, int depth = 0) const;
    /** Re-anchor an Own master at its current position (before a change). */
    void reanchorLocked(int index, qint64 now);
    /** The time now on the clock in use (m_mutex held). */
    qint64 nowLocked() const { return m_testClock ? m_testClock() : m_clock.nsecsElapsed(); }
    void mainClock(double *pos, double *bpm) const;
    /** The running show's beat position and tempo at its playhead: the
     *  song's own tempo under it, else the show's BPM grid; false (main
     *  clock values left alone) when no show runs or neither applies.
     *  m_mutex held. */
    bool timelineClockLocked(double *pos, double *bpm) const;
    /** Whether any master follows the timeline (only then is it read). */
    bool anyFollowsTimelineLocked() const;
    double m_timelinePos = 0, m_timelineBpm = 0;   //!< set by mainClock()
    /** The running shows' timelines (timelineStarted/Songs/At/Stopped), the
     *  last started the one followed; under m_mutex */
    struct Timeline
    {
        const void *show = nullptr;
        double gridBpm = 0;
        quint32 ms = 0;
        QList<ShowSongTempo> songs;     //!< by start, not overlapping
    };
    QList<Timeline> m_timelines;
    int timelineIndexLocked(const void *show) const;

    Doc *m_doc;
    mutable QAtomicInt m_usageDirty { 1 };
    mutable quint32 m_usedCache = 0;
    mutable int m_usedCount = 0;    //!< the count m_usedCache was made for
    mutable QMutex m_mutex;
    QElapsedTimer m_clock;
    std::function<qint64()> m_testClock;    //!< setClock(); read under m_mutex
    Master m_masters[MaxCount];
    int m_count = DefaultCount;
};

/** @} */

#endif
