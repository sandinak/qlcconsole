/*
  Q Light Controller Plus
  cuelistclip.h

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

#ifndef CUELISTCLIP_H
#define CUELISTCLIP_H

#include <QString>
#include <QList>
#include "qlcengine_export.h"
#include "showtreemodel.h"

class ShowFunction;
class Track;
class Show;
class Doc;

/** @addtogroup engine Engine
 * @{
 */

/**
 * A cue list on a Show timeline track (docs/design/TIMELINE_SHOWTREE.md
 * P1): a ShowFunction marked CueTimes that points at the list's chaser.
 * It holds no times of its own. The Show Tree's cue times are the one
 * truth; the clip is drawn from them (layout()) and its edits are the
 * tree's own operations (setCueTimecode, setSectionStart, rippleTimecode),
 * each one undo step. It plays nothing: the ShowRunner skips it, and the
 * list fires through TimecodeCues, the timeline's playhead its clock.
 *
 * Timeline time = cue time - base(): a list on the timeline's clock is
 * timed in the Show's own ms (base 0); one on the incoming timecode is
 * drawn where that timecode meets the Show (its "Timeline 0 =" offset).
 */
namespace CueListClip
{
    /** Past the last cue, so its tick isn't on the clip's edge. */
    static const qint32 kTailMs = 2000;
    /** Between the cues of a list placed with no times. */
    static const qint32 kSpacingMs = 4000;
    /** A clip with nothing timed. */
    static const qint32 kEmptyMs = 10000;

    struct QLC_ENGINE_EXPORT Tick
    {
        quint32 cue = 0xFFFFFFFF;
        QString number;
        QString name;
        qint32 ms = -1;             //!< on the timeline
        bool anchor = false;        //!< an anchor cue (Cue::tcAnchor)
        bool fromBase = false;      //!< counts from its section or an anchor
        bool skip = false;          //!< skipped: drawn greyed
    };

    /** A cue with no time: it waits for GO. It has no place on the timeline
     *  of its own, only the stretch its neighbours leave it in cue order
     *  (for drawing; nothing fires from it). */
    struct QLC_ENGINE_EXPORT GoCue
    {
        quint32 cue = 0xFFFFFFFF;
        QString number;
        QString name;
        bool skip = false;          //!< skipped: drawn greyed
        qint32 from = -1;           //!< the timed cue before it, or its section's start (-1: neither)
        qint32 to = -1;             //!< the timed cue after it, or the next section's start (-1: neither)
    };

    struct QLC_ENGINE_EXPORT Band
    {
        int section = -1;           //!< index in ShowTreeController::sections()
        QString title;
        qint32 start = -1;          //!< on the timeline
        qint32 end = -1;
        bool hasStart = false;      //!< the section has a start of its own
    };

    struct QLC_ENGINE_EXPORT Layout
    {
        quint32 list = 0xFFFFFFFF;
        QString name;
        qint32 first = -1;          //!< the clip's span on the timeline
        qint32 last = -1;
        QList<Tick> ticks;          //!< timed main cues, in list order
        QList<GoCue> goCues;        //!< cues that wait for GO, in list order
        QList<Band> bands;
        int untimed = 0;            //!< how many wait for GO (goCues)
        bool timed() const { return first >= 0; }
    };

    /** The cue list chaser @a chaserId plays (invalid: none, a Looks
     *  section or sub-cues). */
    QLC_ENGINE_EXPORT quint32 listOfChaser(const Doc *doc, quint32 chaserId);
    /** What a cue time is less on @a show's timeline: its timecode offset
     *  for a list on the incoming timecode, else 0. */
    QLC_ENGINE_EXPORT qint32 base(const Show *show, const ShowTree::CueList &list);
    /** List @a listId as a clip, its times less @a baseMs. */
    QLC_ENGINE_EXPORT Layout layout(const Doc *doc, quint32 listId, qint32 baseMs);

    /** @a show's clip of the list chaser @a chaserId plays (one per Show;
     *  null: none), and its track. */
    QLC_ENGINE_EXPORT ShowFunction *clipOf(const Show *show, quint32 chaserId, Track **track = nullptr);
    /** Whether the list chaser @a chaserId plays takes its time from
     *  @a show: a list clipped in a Show follows only the Shows it is
     *  clipped in; a list in none follows any. */
    QLC_ENGINE_EXPORT bool listensTo(const Doc *doc, quint32 chaserId, const Show *show);

    /** A list dropped on @a show at @a dropMs: it follows timecode from
     *  the Show timeline (unless it already follows the incoming one), and
     *  with no cue timed its cues are spaced kSpacingMs apart from there.
     *  One undo step (none when nothing changed). @a said: what the
     *  status line says. */
    QLC_ENGINE_EXPORT bool place(Doc *doc, quint32 listId, const Show *show, quint32 dropMs, QString *said = nullptr);

    /** "1:23.4" (h:mm:ss.s past an hour). */
    QLC_ENGINE_EXPORT QString formatTime(qint64 ms);
}

/** @} */

#endif
