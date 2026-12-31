/*
  Q Light Controller Plus - qlcconsole
  phonesheet.h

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

#ifndef PHONESHEET_H
#define PHONESHEET_H

#include <QList>
#include <QString>
#include <QStringList>

#include "qlcengine_export.h"

class Doc;

/** @addtogroup engine Engine
 * @{
 */

/**
 * What one phone user does in the show, for the page they are handed
 * (Settings ▸ Crew & Phones ▸ Edit… ▸ Print Sheets…): a spotter's
 * hazards and the cues that fire them, or a crew station's calls. Worked
 * out from the show when asked for; only the words of job() are stored
 * (CrewCalls::setJob()).
 *
 * The cues are in the order GO plays them, over every playable cue list,
 * those skipped or in a song left out tonight not among them. Each says
 * what this person does in it, how it comes, the cue before it, and what
 * else goes on (other hazards, scenery that moves, other stations' calls).
 */
class QLC_ENGINE_EXPORT PhoneSheet final
{
public:
    /** The stage manager's (stageManager()) is never in build(): it has no
     *  part of its own, it sees everybody's */
    enum Role { Crew, Spotter, StageManager };

    struct Hazard
    {
        QString name;
        /** Fires while held (HOLD); else armed (ARM) */
        bool burst = false;
        /** Not a burst, and armed AND held or it is off (Must Hold) */
        bool mustHold = false;
        /** Its type's clearance, mm; 0: not said */
        double clearanceMm = 0.0;
        /** Its type's words for the crew */
        QString notes;
        /** Who else must clear it */
        QString others;
    };

    struct Cue
    {
        quint32 id = 0xFFFFFFFF;
        /** The cue list, only when the show has several */
        QString list;
        QString section;        //!< "1 — Everybody Scream"
        QString number;
        QString name;
        /** "GO", "Sub GO" or "by itself, 4s after 1.0.1" */
        QString comes;
        /** The cue before it: "1.0.1 Hit it" */
        QString after;
        /** This person's part, a line each */
        QStringList does;
        /** What else happens in it, a line each */
        QStringList also;
    };

    Role role = Crew;
    quint32 id = 0;
    QString name;
    QString job;
    QList<Hazard> hazards;      //!< a spotter's
    QList<Cue> cues;

    bool hasBurst() const;
    bool hasRunning() const;
    bool hasMustHold() const;

    /** Every crew station, then every named spotter, in the show's order */
    static QList<PhoneSheet> build(const Doc *doc);
    /** The sheet with the stage manager's view on it: no cues */
    static PhoneSheet stageManager();
    /** What CrewCalls keeps this person's job under (a stage manager's is
     *  never kept) */
    static QString key(Role role, quint32 id);
};

/** @} */

#endif
