/*
  Q Light Controller Plus - qlcconsole
  webaccessspotter.h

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

#ifndef WEBACCESSSPOTTER_H
#define WEBACCESSSPOTTER_H

#include <QByteArray>
#include <QJsonArray>
#include <QHash>
#include <QSet>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>

#include <functional>

class Doc;

/**
 * The spotter's phone (board Q403 A; docs/features/fixture-manager.md,
 * "Spotters on phones"): a page served at /spotter, one per spotter. The
 * spotter picks who they are, sees the calls for their own hazards
 * (STANDBY, READY, REFUSED, GO, CUT) and the next cues that fire them, and
 * holds a big button: touched = held, lifted = let go.
 *
 * Fail-safe: the hold is only a permission to fire, never a fire. The page
 * says it is still there every OutputRuleKeeper::kSpotterBeatMs; a hold
 * with no word for kSpotterLeaseMs is let go (the output's own thread
 * closes it, FaderGate::lease), and so is a page closed or hidden, or a
 * phone off the Wi-Fi. One phone holds a spotter's hold at a time; a
 * second phone on the same spotter only watches.
 *
 * Hazard workflow H1 (board Q408-Q412): a hazard's list may name several
 * spotters, and fires only while all of them hold; each phone shows its
 * own part of the call (READY for them while the others still have to
 * press) and who else is on the list. A spotter on a Running hazard's
 * list arms it from the phone (ARM, kept by the same heartbeat; lost with
 * the phone). Every page has a KILL: every hazard off and disarmed. ARM
 * needs the show's PIN like HOLD; KILL does too, except on a phone paired
 * by its QR (board Q443 A: KILL only makes things safer). A page follows
 * its spotter by id, so a rename on the console keeps it.
 *
 * Hazard workflow H2 (board Q410): a spotter's QR opens
 * /spotter?w=<show>&s=<id>&t=<token>; the page sends them back (pair()) and the
 * phone is that spotter -- by id and the spotter's own secret, never by
 * name, and it cannot then pick another. Pairing is no PIN: a hold and an
 * ARM still need the PIN given; its KILL does not (board Q443 A), even
 * while the crew network's PIN count is locked out. With "Spotters use their
 * phones" on, a phone cannot pick a spotter by name at all, and with no
 * PIN set none of them can hold (the console refuses that plan too).
 *
 * It keeps no hazard state of its own: the OutputRuleKeeper has it. Each
 * page is a client (an opaque pointer: the WebSocket connection).
 */
class WebAccessSpotter final : public QObject
{
    Q_OBJECT

public:
    explicit WebAccessSpotter(Doc *doc, QObject *parent = nullptr);
    /** Web access torn down: no phone is there any more (the keeper is told) */
    ~WebAccessSpotter() override;

    /** The page itself: one self-contained HTML text (dark, phone first). */
    static QString html();

    /** What @p client's page shows, as JSON text:
     *  {api, spotters:[names], spotter, id, known, pin (the PIN is needed),
     *   kill (KILL works now: board Q443 A),
     *   held, mine, elsewhere, release (lift and press again), beat, lease,
     *   call ("GO", "REFUSED", "CUT", "READY", "STANDBY" or ""), say (the
     *   call in words), mode ("LIVE" / "DESIGN"), arms (a Running hazard
     *   is on their list), armed, armMine, armElsewhere,
     *   hazards:[{id, name, kind ("Burst" / "Running"), state, with:[the
     *   other spotters on its list], cues:[{num, name}]}]}, and while a
     *   ready check is on check {round, in (they have answered)}. */
    QByteArray stateJson(const void *client) const;

    /** A page says hello: it is watched, and told its state. */
    void addClient(const void *client);
    /** A page closed (or its connection lost): its hold let go at once. */
    void removeClient(const void *client);
    /** @p client picks spotter @p name (empty: back to the list). A hold it
     *  had on another spotter is let go. */
    void pick(const void *client, const QString &name);

    /** @p client gave the show's PIN (QLC+RUN|pin): it may hold. */
    void setUnlocked(const void *client);
    /** Whether @p pin is the crew PIN and lets a spotter's phone in: only
     *  with the show's phones on, where a QR alone makes a phone a spotter
     *  (nobody picks a name). It is what a printed sheet carries, so the
     *  show's PIN, which also works GO and opens Design, stays with the
     *  operator. */
    bool crewPinOpens(const QString &pin) const;
    /** @p client gave the crew PIN (crewPinOpens()): it may hold and arm,
     *  this page alone, until the crew PIN changes. */
    void setCrewUnlocked(const void *client);
    /** The card @p client is paired by now ("show|id|token"), empty when
     *  none: what makes a phone known to the crew network's PIN count
     *  (CrewPinGate), never its address. */
    QString pairingKey(const void *client) const;

    enum Result { Done, NoSpotter, HeldElsewhere, NeedsRelease, NeedPin, NothingToArm, BadPair, NotAsked, NotYet };
    /** @p client scans a spotter's QR: spotter @p id with their @p token
     *  (QLC+SPOT|pair|show|id|token): the card's show id too, so a card
     *  of another show never pairs here. BadPair for an id or token that is not
     *  one's now; NeedsRelease while the phone holds or arms another
     *  spotter; NotYet while no show is in (one is being opened): the page
     *  keeps its card and asks again. Never a PIN: that is asked at the
     *  first hold. */
    Result pair(const void *client, const QString &showId, quint32 id, const QString &token);
    /** @p client's hold button down or up. Down needs the show's PIN given,
     *  so a show that has one. Up from a phone that does not hold the spotter's
     *  hold changes nothing. */
    Result hold(const void *client, bool down);
    /** The page's heartbeat, saying whether its button is down: renews
     *  the lease of the hold it holds; "up" from the holder lets go (an
     *  up that was lost). @p leaseRenewed: the network thread renewed the
     *  leases as the beat came in (OutputRuleKeeper::phoneBeat()), so a
     *  beat that waited here renews nothing -- it would stretch the lease
     *  of a phone that has gone quiet since. */
    void beat(const void *client, bool down, bool leaseRenewed = false);
    /** @p client's KILL was taken on the network thread (the keeper
     *  finishes it): only what this side keeps */
    void killedFromPhone(const void *client);
    /** How a page's connection id is found (feat/053-phone-thread): the
     *  keeper records which phone holds and arms what by it, and lets the
     *  network thread renew, let go and kill by it alone. Without one (0),
     *  everything goes the main thread's way. */
    void setPhoneIds(std::function<quint64(const void *client)> idOf) { m_phoneId = std::move(idOf); }
    /** @p client's ARM (true) or DISARM: the Running hazards on its
     *  spotter's list armed from this phone. Needs the PIN like a hold;
     *  one phone arms a spotter at a time. After the show or its spotters
     *  changed, an arm counts only from a page that has seen the change:
     *  @p seen is the "seen" of the last state it drew (-1: an older page,
     *  which must lift HOLD once instead). So one tap arms, and a tap
     *  already on its way across the change arms nothing. */
    Result arm(const void *client, bool on, qint64 seen = -1);
    /** "Yes, I'm in place" for ready check @p round (ReadyCheck). It arms,
     *  holds and fires nothing. Needs the PIN like a hold; NotAsked when
     *  that check is over. */
    Result inPlace(const void *client, quint32 round);
    /** @p client's KILL: every hazard off at once and disarmed (as the
     *  desk's Hazard kill). Needs the PIN like a hold, unless the phone is
     *  paired by its QR (board Q443 A; mayKill()). */
    Result kill(const void *client);

    /** Hazard workflow H4: a phone counts as there while its page beat within
     *  this long (the page beats every OutputRuleKeeper::kSpotterBeatMs). */
    enum { PresenceMs = 1500 };
    /** Test hook: pretend @p client was last heard @p ms ago. */
    void setHeardAgo(const void *client, int ms);
    /** Whether a phone holds or arms a spotter now */
    bool holdsOrArms() const { return !m_holder.isEmpty() || !m_armer.isEmpty(); }
    /** How many pages say hello now */
    int clients() const { return m_spotterOf.size(); }
    /** How many times the next cues of a hazard were worked out (tests:
     *  only when the show moves or changes, never per poll) */
    int cueLookups() const { return m_cueLookups; }

signals:
    /** @p client's state changed: its JSON text. */
    void stateChanged(const void *client, const QByteArray &json);

private slots:
    void poll();

private:
    bool pinRequired() const;
    /** Whether @p client may not hold, arm or kill yet: the PIN not given,
     *  or the show's phones on with no PIN to give */
    bool locked(const void *client) const;
    /** Whether the show has a PIN */
    bool hasPin() const;
    /** Whether @p client may hold and arm: the PIN given. In a show with no
     *  PIN no phone may, paired or picked by name: anyone on the network
     *  could be that phone. KILL is asked of mayKill(). */
    bool mayHold(const void *client) const;
    /** Whether @p client is paired by its spotter's QR now (a valid token,
     *  on that spotter) */
    bool pairedNow(const void *client) const;
    /** Whether @p client may KILL now (board Q443 A): paired by its QR, PIN
     *  or not, lockout or not; or picked by name with the show's phones off
     *  and the PIN given */
    bool mayKill(const void *client) const;
    /** Let go of whatever @p client holds or armed for spotter @p id */
    void letGo(const void *client, quint32 id);
    /** The show's spotters changed: every phone's hold is dropped */
    void syncSpotters();
    /** Tell the keeper which named spotters have a phone answering now
     *  (their status lamps, the Run tab); it only keeps it. */
    void publishPresence();
    void heard(const void *client);
    /** @p client's connection id (0: none, or no resolver) */
    quint64 phoneId(const void *client) const { return m_phoneId ? m_phoneId(client) : 0; }
    std::function<quint64(const void *)> m_phoneId;
    /** Hazard @p hazard's next firing cues, from the cache */
    QJsonArray cuesOf(quint32 hazard) const;

private:
    Doc *m_doc;
    QTimer m_timer;
    /** Each page -> the spotter it picked, by id (kNoSpotter: none yet) */
    QHash<const void *, quint32> m_spotterOf;
    /** Each spotter -> the page that holds their hold */
    QHash<quint32, const void *> m_holder;
    /** Each spotter -> the page that armed for them */
    QHash<quint32, const void *> m_armer;
    QHash<const void *, QByteArray> m_last;
    /** The spotters with a hold, and their holds' order, as last seen */
    QList<quint32> m_spotters;
    /** The page's spotter, if it is one of the show's with a hold */
    quint32 spotterOf(const void *client) const;
    /** Another show opened: each page's spotter by name, found again in
     *  it (or back to the list) -- an id is the old show's */
    QHash<const void *, QString> m_pickAgain;
    /** Each spotter's name as last seen (for m_pickAgain) */
    QHash<quint32, QString> m_names;
    /** Each paired page -> the spotter it was paired to and their token
     *  (checked again at every change: a reissued token, a removed
     *  spotter, another show unpairs it) */
    struct Pairing { QString showId; quint32 id = 0; QString token; };
    QHash<const void *, Pairing> m_pairOf;
    /** Pages that must send an up before a down counts (S2) */
    QSet<const void *> m_mustLift;
    /** Counted up at every such change; each state says it ("seen") */
    qint64 m_changes = 0;
    void mustLift(const void *client);
    mutable QHash<quint32, QJsonArray> m_cues;
    mutable bool m_cuesValid = false;
    /** Where every running list stood when m_cues was worked out: a cue that
     *  comes by itself, and a sub-cue, say nothing else (showPlace()). */
    mutable QList<int> m_cuesPlace;
    QList<int> showPlace() const;
    mutable int m_cueLookups = 0;
    QString m_pinHash;
    /** Pages that gave the show's PIN */
    QSet<const void *> m_unlocked;
    /** Pages that gave the crew PIN -> its hash then: another one now, and
     *  the page is locked again */
    QHash<const void *, QString> m_crewUnlocked;
    /** Whether @p client gave the crew PIN and it still opens the page */
    bool crewUnlocked(const void *client) const;
    /** Each page -> when it was last heard (ms since the epoch) */
    QHash<const void *, qint64> m_heard;
};

#endif
