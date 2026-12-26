/*
  Q Light Controller Plus - qlcconsole
  hazardsenttoday.h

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

#ifndef HAZARDSENTTODAY_H
#define HAZARDSENTTODAY_H

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QObject>
#include <QSet>
#include <QString>
#include "qlcengine_export.h"

class Doc;
class QTimer;

/** @addtogroup engine Engine
 * @{
 */

/**
 * When each hazard was last sent today: the time, the cue, the mode and who
 * cleared it, and, when a later cue left it out, why. What a crew asks before
 * the house opens ("has the left laser been on yet?").
 *
 * "Sent" is what it says and no more: a frame with the hazard on in it went to
 * the universe's output. Blind, a Blackout, the Grand Master at 0, a universe
 * with no output and channels the house desk keeps are not sent. Whether the
 * device lit is nothing this computer can know.
 *
 * Kept beside the application's settings, by show file, so it is there after a
 * restart the same day. It starts again the next day, and for a unit that is
 * patched somewhere else or as another fixture: that one hasn't been sent.
 *
 * Main thread only. It looks at the output only while a hazard is on and not
 * yet seen in it, never otherwise.
 */
class QLC_ENGINE_EXPORT HazardSentToday final : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY(HazardSentToday)

public:
    explicit HazardSentToday(Doc *doc, QObject *parent = nullptr);
    ~HazardSentToday() override;

    static QString settingsGroup();

    struct Entry
    {
        QDateTime at;           //!< last sent; invalid: not today
        QString cue;            //!< "1.2.1 Chorus"
        QString mode;           //!< "Rehearsal"
        QString clearedBy;      //!< "SL-SP1 and SL-SP2"
        QDateTime skippedAt;    //!< a cue left it out after that; invalid: none did
        QString skippedCue;
        QString skippedWhy;     //!< "not armed"
        QString patch;          //!< which unit it was: patchOf()
    };

    /** Today's word on @a fixtureId as it is patched now. */
    Entry entry(quint32 fixtureId) const;
    /** "Last sent 7:02 PM in 1.2.1 Chorus (Rehearsal), cleared by SL-SP1",
     *  "Not sent today"; then " · 7:05 PM in 1.3 left it out: not armed". */
    QString text(quint32 fixtureId) const;

    /** The show's file (opened, saved as; empty: not saved yet). */
    void setShowFile(const QString &file);
    /** The show is going away: what it knew goes from memory, not from disk. */
    void clear();

    /** The hazards on now that should be noted once the output has them: newly
     *  on, or still on in a cue just reached. */
    void on(const QList<quint32> &fixtures);
    /** The cue just reached left @a fixtureId out. */
    void skipped(quint32 fixtureId, const QString &why);

signals:
    void changed();

private slots:
    void look();

private:
    /** The unit it is: its fixture type and where it is patched. */
    QString patchOf(quint32 fixtureId) const;
    /** A frame with it on goes out now. */
    bool reachesOutput(quint32 fixtureId) const;
    /** The cues playing that set it (else every cue playing). */
    QString cueFor(quint32 fixtureId) const;
    QString modeWord() const;
    QString group() const;
    /** To disk in a moment, never while a GO is being taken. */
    void writeSoon();
    void write();

    Doc *m_doc;
    QString m_file;
    QHash<quint32, Entry> m_entries;
    QSet<quint32> m_waiting;        //!< on, not yet seen in the output
    int m_looks = 0;
    QTimer *m_timer;
    QTimer *m_writeTimer;
};

/** @} */

#endif
