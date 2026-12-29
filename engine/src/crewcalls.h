/*
  Q Light Controller Plus - qlcconsole
  crewcalls.h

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

#ifndef CREWCALLS_H
#define CREWCALLS_H

#include <QObject>
#include <QString>
#include <QList>
#include <QHash>
#include <QSet>
#include <functional>

#include "qlcengine_export.h"
#include "stagemachines.h"
#include "showtreemodel.h"

class QXmlStreamReader;
class QXmlStreamWriter;
class Doc;

/** @addtogroup engine Engine
 * @{
 */

#define KXMLQLCCrewStations QStringLiteral("CrewStations")

/** A crew station: a named role of the show with its own phone */
struct CrewStation
{
    quint32 id = 0;
    QString name;
    /** The secret behind the station's QR (32 hex digits) */
    QString token;
    bool operator==(const CrewStation &o) const { return id == o.id && name == o.name && token == o.token; }
};

/** The show's stations, as Settings ▸ Crew & Phones edits them (applied on OK,
 *  CrewCalls::setPlan()). */
/** The most stations a show has */
enum { kMaxCrewStations = 24 };

struct QLC_ENGINE_EXPORT CrewPlan
{
    QList<CrewStation> stations;
    /** The id the next new station gets (ids are never reused) */
    quint32 nextId = 1;
    /** The show's id on every QR (16 hex digits): a card of another show
     *  never pairs here. Made with the first station. */
    QString showId;
    /** The crew PIN (ShowPin::hash(); empty: none). A station's phone
     *  shows nothing until it is given. Not the show's PIN: it unlocks
     *  /crew alone, never the Run page or a spotter's. */
    QString pinHash;

    int indexOf(quint32 id) const;
    /** Why @p name cannot be a station's (empty: it can): empty, taken (any
     *  case) by another than @p except, or past the most. */
    QString nameProblem(const QString &name, quint32 except = 0) const;
    /** Add @p name: its id, or 0 (nameProblem() says why). */
    quint32 add(const QString &name);
    bool rename(quint32 id, const QString &name);
    bool remove(quint32 id);
    /** A new QR for station @p id (a lost card): the old one stops working */
    bool reissue(quint32 id);
    bool operator==(const CrewPlan &o) const
    { return stations == o.stations && nextId == o.nextId && showId == o.showId && pinHash == o.pinHash; }
    bool operator!=(const CrewPlan &o) const { return !(*this == o); }
};

/**
 * Crew calls (docs/design/CREW_CALLS.md, roadmap phone-crew-calls): the
 * show's crew stations -- the house curtain, the house lights, a follow
 * spot, the fly rail -- each a named role with its own phone, paired by QR
 * as a spotter's is (hazard workflow H2). A cue carries calls for stations
 * (ShowTree::Cue::calls); the station's phone shows its standby as the cue
 * comes up in the Run's order and its GO when it fires, and the station
 * acknowledges ("Standing by"), which the Run tab shows beside the cue.
 *
 * A call fires nothing and holds nothing: a missing acknowledgement never
 * blocks GO. The stations are saved with the show (<CrewStations> under
 * the Engine; an older build skips it); who has a phone answering and who
 * stood by are live only.
 */
class QLC_ENGINE_EXPORT CrewCalls final : public QObject
{
    Q_OBJECT

public:
    explicit CrewCalls(Doc *doc);


    using Station = CrewStation;
    using Plan = CrewPlan;

    Plan plan() const { return m_plan; }
    /** Apply an edited plan: the show is modified, a phone of a removed
     *  station or a reissued QR is let go (the web page checks again). */
    void setPlan(const Plan &plan);

    QList<Station> stations() const { return m_plan.stations; }
    bool isEmpty() const { return m_plan.stations.isEmpty(); }
    QString stationName(quint32 id) const;
    QString showId() const { return m_plan.showId; }
    /** The crew PIN (docs/design/CREW_CALLS.md): its own, never the show's */
    bool hasPin() const { return !m_plan.pinHash.isEmpty(); }
    QString pinHash() const { return m_plan.pinHash; }
    /** Set (a valid 4-8 digit PIN) or, empty, remove it. False for an
     *  invalid one. Connected crew pages lock again. */
    bool setPin(const QString &pin);
    /** Whether @p pin is the crew PIN (never true with none set) */
    bool checkPin(const QString &pin) const;
    /** Shortcuts on the plan, applied at once (tests, scripts) */
    quint32 addStation(const QString &name);
    bool removeStation(quint32 id);

    /** What a phone user does, in the operator's words: printed on their
     *  sheet (PhoneSheet::key() says whose; a spotter's too). Its own, not
     *  the plan's: a change lets no phone go. */
    QString job(const QString &key) const { return m_jobs.value(key); }
    void setJob(const QString &key, const QString &text);

    /** Whether the card's @p showId, @p id and @p token are a station's of
     *  this show now (constant time over the secrets) */
    bool pairMatches(const QString &showId, quint32 id, const QString &token) const;

    /** One call of a station, where it is in the Run */
    struct Upcoming
    {
        quint32 cueId = 0xFFFFFFFF;
        QString number;
        QString name;
        QString standby;
        QString go;
    };
    /** A cue still to come, and who is called for it */
    struct Ahead
    {
        quint32 cueId = 0xFFFFFFFF;
        QList<ShowTree::CrewCall> calls;
    };
    /** The cues still to come in the list GO plays (the Run tab's pick, else
     *  the main list), in the Run's order from the one GO plays next,
     *  skipped ones left out, each with its calls and what its machinery
     *  moved by a person asks for from where everything is now. At most
     *  @p max (negative: every one). */
    QList<Ahead> ahead(int max = -1) const;
    /** Station @p id's calls on the cues still to come in the list GO
     *  plays (the Run tab's pick, else the main list), in the Run's order,
     *  from the cue GO plays next; skipped cues left out. At most @p max. */
    QList<Upcoming> upcoming(quint32 id, int max) const;
    /** The call of station @p id on the cue on now, if it has one */
    bool onNow(quint32 id, Upcoming *call) const;
    /** Cue @p cueId's calls: the ones typed on it, and those its machinery
     *  moved by a person makes (StageMachines::handMoves(), joined to a
     *  typed one of the same station that doesn't name the machine). For
     *  the cue GO plays next, from where everything is now. */
    QList<ShowTree::CrewCall> callsOf(quint32 cueId) const;
    /** The same with its list run from the top, whatever is on now: what
     *  goes on paper (the cue sheet, the phone users' sheets) */
    QList<ShowTree::CrewCall> callsOnPaper(quint32 cueId) const;
    /** By cue of list @p listId run from the top: the moves callsOnPaper()
     *  adds to its typed calls, one by one, and those nobody is called for
     *  (the machine has no station). What the Crew Calls window shows
     *  beside the typed ones. */
    QHash<quint32, StageMachines::HandMoves> movesOnPaper(quint32 listId) const;
    /** The cue GO plays next in that list (invalid: none) */
    quint32 nextCue() const;

    /*********************************************************************
     * Live (never saved)
     *********************************************************************/
    /** In setPhones() and hasPhone(), the stage manager's view: it is no
     *  station (their ids begin at 1), and nothing is called for it */
    static constexpr quint32 kStageManager = 0;
    /** The stations with a phone answering now (set by the web page) */
    void setPhones(const QSet<quint32> &ids);
    bool hasPhone(quint32 id) const { return m_phones.contains(id); }
    /** Station @p id stood by for cue @p cueId ("Standing by"). It holds
     *  only while that cue is the one GO plays next: any cue taken (GO,
     *  Back, a jump), a stop, or the next cue changing any other way
     *  (LOAD, an auto-follow) clears every acknowledgement, so a cue come
     *  round again (Back, then replayed) wants a fresh one. */
    void acknowledge(quint32 id, quint32 cueId);
    bool acknowledged(quint32 id, quint32 cueId) const;

    void reset();
    void saveXML(QXmlStreamWriter *doc) const;
    void loadXML(QXmlStreamReader &root);

signals:
    /** The stations changed (Hazards & Crew, a load) */
    void stationsChanged();
    /** A phone came or went, a station stood by */
    void liveChanged();

private:
    /** Whether @p typed says @p move in the caller's own words */
    static bool saysMove(const ShowTree::CrewCall &typed, const StageMachines::HandMove &move);
    /** @p typed with what @p moves ask for */
    static QList<ShowTree::CrewCall> withMoves(QList<ShowTree::CrewCall> typed,
                                               const StageMachines::HandMoves &moves);
    /** The cues still to come in the list GO plays, one by one into @p take
     *  with their calls, until it has enough (false): a long list is not read
     *  to its end for a phone's next four calls, asked for four times a second */
    void walkAhead(const std::function<bool(quint32 cueId, const QList<ShowTree::CrewCall> &calls)> &take) const;

    Doc *m_doc;
    Plan m_plan;
    QHash<QString, QString> m_jobs;
    QSet<quint32> m_phones;
    /** Clear every acknowledgement if the next cue is not the one they
     *  were given for (says liveChanged) */
    void sweepAcks() const;
    void clearAcks();
    /** Each station -> the cue it stood by for */
    mutable QHash<quint32, quint32> m_acks;
    /** The cue GO played next when the acks were last checked */
    mutable quint32 m_ackNext = 0xFFFFFFFF;
};

/** @} */

#endif
