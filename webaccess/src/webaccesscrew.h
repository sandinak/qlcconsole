/*
  Q Light Controller Plus - qlcconsole
  webaccesscrew.h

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

#ifndef WEBACCESSCREW_H
#define WEBACCESSCREW_H

#include <QByteArray>
#include <QHash>
#include <QSet>
#include <QObject>
#include <QString>
#include <QTimer>

class WebAccessCalls;
class Doc;

/**
 * A crew station's phone (docs/design/CREW_CALLS.md): a page served at
 * /crew, paired to one station of the show by its QR (show id, station id
 * and the station's own secret, as a spotter's, hazard workflow H2). It
 * shows nothing until the show's PIN is given (QLC+RUN|pin); then the
 * station's calls as their cues come up in the Run's order -- STANDBY on
 * the cue GO plays next, GO for a moment when that cue fires -- and a
 * "Standing by" button whose acknowledgement the Run tab shows.
 *
 * The stage manager's view (/calls, WebAccessCalls) is a client too, by the
 * same PIN: it is shown every station's calls and answers none.
 *
 * A call fires nothing: no lease, no hold, nothing a lost phone could keep.
 * Each page is a client (an opaque pointer: the WebSocket connection).
 */
class WebAccessCrew final : public QObject
{
    Q_OBJECT

public:
    explicit WebAccessCrew(Doc *doc, QObject *parent = nullptr);
    /** Web access torn down: no phone is there any more */
    ~WebAccessCrew() override;

    /** The page itself: one self-contained HTML text (dark, phone first). */
    static QString html();

    /** What @p client's page shows, as JSON text: {locked:true} and
     *  nothing else until the show's PIN is given (or while the show has
     *  none); then {api, mode, beat, known (paired), station, call
     *   ("GO", "STANDBY" or ""), cue {id, num, name}, text, acked,
     *   upcoming:[{num, name, standby}], moves:[{fixture, serial, text,
     *   cue}]} -- moves: what it was asked to move and hasn't said done --
     *   and while a ready check is on check {round, in (they have
     *   answered)}. */
    QByteArray stateJson(const void *client) const;

    void addClient(const void *client);
    void removeClient(const void *client);
    /** @p client gave the crew PIN (QLC+CREW|pin|...): it alone unlocks
     *  a crew page, and unlocks nothing else -- not the Run page, not a
     *  spotter's. After kMaxTries wrong in a row none is taken for
     *  kLockoutMs. */
    enum PinResult { PinOk, PinBad, PinLocked };
    PinResult unlock(const void *client, const QString &pin);
    /** @p client gave the crew PIN, checked elsewhere (the crew network's
     *  own count, WebAccess): unlocked, as unlock() does on a right one */
    void setUnlocked(const void *client);
    /** The card @p client is paired by now ("show|id|token"), empty when
     *  none: what makes a phone known to the crew network's PIN count
     *  (CrewPinGate), never its address. */
    QString pairingKey(const void *client) const;
    enum { kMaxTries = 5, kLockoutMs = 30000 };

    enum Result { Done, BadPair, NoStation, NeedPin, NoCall };
    /** @p client scanned a station's QR: QLC+CREW|pair|show|id|token */
    Result pair(const void *client, const QString &showId, quint32 id, const QString &token);
    /** @p client's page is the stage manager's view: QLC+CREW|calls|show,
     *  @p showId from its QR (empty: the address was typed). The PIN alone
     *  lets it see: the id only makes it known to the PIN count. */
    void watchCalls(const void *client, const QString &showId);
    /** The page's heartbeat: it is there */
    void beat(const void *client);
    /** "Standing by" for cue @p cueId: only the cue the station is on
     *  standby for now, and only with the PIN given */
    Result acknowledge(const void *client, quint32 cueId);

    /** "Yes, I'm in place" for ready check @p round (ReadyCheck): needs the
     *  PIN as "Standing by" does; NoCall when that check is over */
    Result inPlace(const void *client, quint32 round);
    /** "Done": the move call @p serial of @p fixture asked this station for
     *  is made (StageMachines::confirmHandMove()); NoCall when it is
     *  another station's, an older one, or was done already. */
    Result moveDone(const void *client, quint32 fixture, quint32 serial);

    /** A phone counts as there while its page beat within this long */
    enum { PresenceMs = 1500 };
    /** How long GO shows after its cue fired (ms) */
    static int goShowMs();
    /** Test hook: GO shows this long (0: the default) */
    static void setGoShowMs(int ms);
    /** Test hook: pretend @p client was last heard @p ms ago */
    void setHeardAgo(const void *client, int ms);
    int clients() const { return m_clients.size(); }

signals:
    void stateChanged(const void *client, const QByteArray &json);
    /** The stage manager's script and cues (WebAccessCalls::book()), to a
     *  view that has not had them as they are now */
    void bookChanged(const void *client, const QByteArray &json);

private slots:
    void poll();

private:
    void pollOnce();
    bool hasPin() const;
    bool locked(const void *client) const;
    /** The station @p client is paired to now (0: none) */
    quint32 stationOf(const void *client) const;
    void checkPairings();
    void publishPresence();

private:
    Doc *m_doc;
    QTimer m_timer;
    QSet<const void *> m_clients;
    struct Pairing { QString showId; quint32 id = 0; QString token; };
    QHash<const void *, Pairing> m_pairOf;
    /** The stage manager's views, each with the show id its QR gave */
    QHash<const void *, QString> m_callers;
    /** ... and the book each was last sent */
    QHash<const void *, int> m_bookSent;
    WebAccessCalls *m_calls;
    QSet<const void *> m_unlocked;
    QHash<const void *, qint64> m_heard;
    QHash<const void *, QByteArray> m_last;
    /** The crew PIN as last seen: a change locks every page again */
    QString m_pinHash;
    int m_failures = 0;
    qint64 m_lockedUntil = 0;
    /** The cue on now, as last seen, and when it came on (steady ms) */
    quint32 m_onCue = 0xFFFFFFFF;
    /** poll() is running (a signal it causes asks for another, run after) */
    bool m_polling = false;
    bool m_pollAgain = false;
    qint64 m_onSince = 0;
};

#endif
