/*
  Q Light Controller Plus - qlcconsole
  webaccesscalls.h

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

#ifndef WEBACCESSCALLS_H
#define WEBACCESSCALLS_H

#include <QByteArray>
#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QString>
#include <QTimer>

#include "showtreemodel.h"

class Doc;

/**
 * The stage manager's view (docs/design/CREW_CALLS.md): a page served at
 * /calls that shows the calls and cues as they come up, on a phone or an
 * iPad -- the cue on stage, the one GO plays next with what every station
 * and hazard spotter has answered, what comes after, and beside them the
 * calling script or every cue of the list. It follows the console and
 * only looks: nothing on it fires, holds or answers anything.
 *
 * What it says is worked out here; who may see it (the crew PIN), and when
 * it is told, is WebAccessCrew's, as for a station's phone.
 */
class WebAccessCalls final : public QObject
{
    Q_OBJECT

public:
    explicit WebAccessCalls(Doc *doc, QObject *parent = nullptr);

    /** The page itself: one self-contained HTML text (dark, phone and iPad). */
    static QString html();

    /** How many cues COMING UP has after the next */
    enum { kComing = 12 };

    /** What changes as the show runs: {api, mode, beat, calls:true, list
     *  (only when the production has several), song, on {id, num, name,
     *  did:[{who, say, move}], sub {num, name, rows} (what Sub GO plays
     *  next)}, held (a deleted cue is on), moves:[{who,
     *  say, cue}] (asked for in an earlier cue, not said done), next {id,
     *  num, name, note, auto, rows:[{who, say, st, word}]}, wait, later:[
     *  {id, num, name, note, song, auto, line}]}; or {.., none: why} with no
     *  cue list. move: 0 no move by hand, 1 not said done, 2 done. st:
     *  "ok" (a station stands by), "armed" (a spotter has cleared it),
     *  "wait", "later" (nothing to do before this GO), "none" (nobody to
     *  answer), "safe" (locked out), "bad". */
    QJsonObject state() const;

    /** What does not: {script {title, lines:[[text, heading, [[cue id, go,
     *  number, name]...]]...]}, cues:[{id, num, name, note, song, auto,
     *  line}]}, as JSON text. Worked out again when the list GO plays is
     *  another one, or the show has been left alone kBookQuietMs after a
     *  change: it reads every cue. */
    const QByteArray &book();
    /** Counts each book() that says something new */
    int bookRevision() const { return m_bookRevision; }

    enum { kBookQuietMs = 700 };

signals:
    /** The show has changed, and is quiet: ask again */
    void stale();

private:
    /** What one spotter clears in a cue; nobody: hazards with no spotter */
    struct Watch
    {
        bool nobody = false;
        quint32 spotter = 0;
        QList<quint32> hazards;
    };
    /** Which hazards cue @p cueId sets above off: kept until the show
     *  changes (state() is asked for four times a second, and a cue's
     *  levels are not cheap to work out) */
    QList<quint32> hazardsIn(quint32 cueId) const;
    /** The hazards sub-cue @p index of @p subs sets above off that were not
     *  on before it: in the sub-cue before, or the cue itself */
    QList<quint32> subFires(const ShowTree::CueList &subs, int index) const;
    QList<Watch> watchesOf(const QList<quint32> &hazards) const;
    QString hazardNames(const QList<quint32> &ids) const;
    /** Their names, "in 4.S2" after them when sub-cue @p sub fires them */
    QString hazardsSaid(const QList<quint32> &ids, const QString &sub) const;
    /** @p sub: the number of the sub-cue that fires them, when it is a
     *  sub-cue still to come of the cue the row is under */
    QJsonObject hazardRow(const Watch &watch, const QString &sub = QString()) const;
    /** "House: House to half · Lasers: SL spotter" */
    QString callsLine(quint32 cueId, const QList<ShowTree::CrewCall> &calls) const;
    /** Who clears which hazard now, in one text: another mode or an edited
     *  list changes it */
    QString spottersSaid() const;

private:
    Doc *m_doc;
    QTimer m_quiet;
    mutable QHash<quint32, QList<quint32>> m_cueHazards;
    mutable QList<quint32> m_cueHazardsOf;
    QByteArray m_book;
    int m_bookRevision = 0;
    quint32 m_bookList = 0xFFFFFFFF;
    QString m_bookSpotters;
    bool m_bookStale = true;
};

#endif
