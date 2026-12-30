/*
  Q Light Controller Plus
  timelinecues.h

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

#ifndef TIMELINECUES_H
#define TIMELINECUES_H

#include <QObject>
#include <QPointer>
#include <QString>
#include <QHash>
#include <QSet>
#include <functional>

#include "qlcengine_export.h"
#include "showtreemodel.h"

class TimecodeCues;
class Chaser;
class Show;
class Doc;

/** @addtogroup engine Engine
 * @{
 */

/**
 * The hand-off between hand cues and the Show timeline
 * (docs/features/shows.md "Cues on the Show timeline"):
 *
 *  - A cue list that follows timecode can take its time from the Show
 *    timeline playing in this console (CueList::timecodeClock Timeline):
 *    its playhead is the timecode, with TimecodeCues' rules (a TimecodeCues
 *    of its own, fed here). Untimed cues wait for GO; when the timeline
 *    stops, the list just waits for GO.
 *  - A cue can Play the timeline (a Show, from a marker, song or time),
 *    Stop it, or Jump to a marker (Cue::timelineAction), done as the cue
 *    goes on, however it got there.
 *
 * Threads: the playhead is the runner's, on the MasterTimer's thread. It
 * reaches this object as the Shows tab gets it -- Show::timeChanged(),
 * queued to the main thread -- and only while a list follows the
 * timeline (no list: no connection, nothing per tick). A start, a stop
 * and each cue a list goes to arrive the same way (MasterTimer's
 * functionStarted / functionStopped, Chaser::currentStepChanged, queued),
 * so everything here runs on the main thread, in the order it happened.
 */
class QLC_ENGINE_EXPORT TimelineCues final : public QObject
{
    Q_OBJECT

public:
    explicit TimelineCues(Doc *doc);
    ~TimelineCues();

    /** The cues of the lists that follow the timeline. */
    TimecodeCues *clock() const { return m_clock; }

    /** The Show timeline the lists follow: the one playing, else the last
     *  that played (null: none yet). */
    Show *show() const;
    /** Whether it is playing now. */
    bool playing() const;
    /** Its playhead (ms), the last position reported; -1: none. */
    qint64 position() const;
    /** Whether the playhead reaches this object now (a list follows the
     *  timeline and a Show plays) -- else nothing is connected per tick. */
    bool feeding() const { return m_feeding; }

    /** Whether the cue list played by chaser @a chaserId follows the
     *  Show timeline. */
    bool follows(quint32 chaserId) const;

    /** What the Run tab shows under a list that follows the timeline:
     *  "Timeline: Song 1 ▸ 1:23 — next timed cue 12 in 8 s" while it plays,
     *  "Waiting for GO — the timeline is stopped" when it doesn't. Empty
     *  when the list does not follow it. */
    QString handOffText(quint32 chaserId) const;

    /** The name of what is at @a ms on @a show: the marker there, else
     *  the song (an audio item); empty: neither. */
    static QString placeAt(const Show *show, quint32 ms);
    /** "1:23" (m:ss; h:mm:ss past an hour). */
    static QString formatTime(qint64 ms);
    /** @a at on @a show: a marker's name, a song's (an audio item's), or a
     *  time ("1:23", "1:23.5", "83", "00:01:23:10"). Empty: its start.
     *  False with @a why when it is none of those. */
    static bool resolvePlace(const Show *show, const QString &at, quint32 *ms, QString *why = nullptr);

    /** The Show a cue's action names (@a showId; invalid: the one
     *  playing or last played, else the only Show). Null with @a why. */
    Show *showFor(quint32 showId, QString *why = nullptr) const;

    /** What @a cue does to the timeline, in words ("Plays the timeline
     *  from Song 1"); empty: nothing. */
    QString describe(const ShowTree::Cue &cue) const;

    /** Do @a cue's timeline action now (as it goes on). False with @a why
     *  when it can't (no Show, a place that isn't there). */
    bool perform(const ShowTree::Cue &cue, QString *why = nullptr);

    /** Play @a show from @a ms (a running one: its playhead moves there
     *  and it plays on). Stop: the timeline playing. Jump: the playhead
     *  to @a ms, playing on (a stopped one plays from there). */
    bool play(Show *show, quint32 ms);
    bool stop(Show *show = nullptr);
    bool jump(Show *show, quint32 ms);

    /** The console's player (the Shows tab): it starts @a show at @a ms as
     *  its Play does -- the count-in when one is set -- or stops it
     *  (@a ms < 0). True when it did; false: done here instead. */
    using Player = std::function<bool(Show *show, qint64 ms)>;
    void setPlayer(const Player &player) { m_player = player; }

    /** The timeline was played by hand: a go-ahead for the lists that
     *  follow it, whatever stopped them (ShowControl::timecodeWaits()). A
     *  Show not on Follow says so itself as it starts. */
    void playedByHand();

signals:
    /** A cue's action was done (or refused): its words, for the notices. */
    void acted(const QString &text, bool done);

private slots:
    void slotStarted(quint32 fid);
    void slotStopped(quint32 fid);
    void slotPlayhead(quint32 ms);
    void slotStep(quint32 chaserId, int step);
    void refreshFeed();

private:
    void watchChaser(Chaser *chaser);
    /** The playhead connected while wanted; @a partWay: joining a show
     *  already playing (else it was just started, and joins from there). */
    void connectFeed(bool partWay);
    void attach(Show *show);

    Doc *m_doc;
    TimecodeCues *m_clock = nullptr;
    QPointer<Show> m_show;
    QPointer<Show> m_pendingShow;   //!< started by play(), from m_pendingFrom
    quint32 m_pendingFrom = 0;
    QPointer<Show> m_fed;           //!< the show timeChanged() is connected from
    bool m_feeding = false;
    QSet<quint32> m_watched;        //!< chasers whose steps are watched
    QHash<quint32, quint32> m_lastCue;  //!< per list: the cue it last went to
    Player m_player;
};

/** @} */

#endif
