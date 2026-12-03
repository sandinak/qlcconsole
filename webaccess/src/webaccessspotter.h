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
 * It keeps no hazard state of its own: the OutputRuleKeeper has it. Each
 * page is a client (an opaque pointer: the WebSocket connection).
 */
class WebAccessSpotter final : public QObject
{
    Q_OBJECT

public:
    explicit WebAccessSpotter(Doc *doc, QObject *parent = nullptr);

    /** The page itself: one self-contained HTML text (dark, phone first). */
    static QString html();

    /** What @p client's page shows, as JSON text:
     *  {api, spotters:[names], spotter, known, pin (the PIN is needed),
     *   held, mine, elsewhere, release (lift and press again), beat, lease,
     *   call ("GO", "REFUSED", "CUT", "READY", "STANDBY" or ""), say (the
     *   call in words), mode ("LIVE" / "DESIGN"),
     *   hazards:[{id, name, state, cues:[{num, name}]}]}. */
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

    enum Result { Done, NoSpotter, HeldElsewhere, NeedsRelease, NeedPin };
    /** @p client's hold button down or up. Down needs the show's PIN given
     *  when it has one. Up from a phone that does not hold the spotter's
     *  hold changes nothing. */
    Result hold(const void *client, bool down);
    /** The page's heartbeat, saying whether its button is down: renews
     *  the lease of the hold it holds; "up" from the holder lets go (an
     *  up that was lost). */
    void beat(const void *client, bool down);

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
    /** The show's spotters changed: every phone's hold is dropped */
    void syncSpotters();
    /** Hazard @p hazard's next firing cues, from the cache */
    QJsonArray cuesOf(quint32 hazard) const;

private:
    Doc *m_doc;
    QTimer m_timer;
    /** Each page -> the spotter it picked (empty: none yet) */
    QHash<const void *, QString> m_spotterOf;
    /** Each spotter -> the page that holds their hold */
    QHash<QString, const void *> m_holder;
    QHash<const void *, QByteArray> m_last;
    QStringList m_spotters;
    /** Pages that must send an up before a down counts (S2) */
    QSet<const void *> m_mustLift;
    mutable QHash<quint32, QJsonArray> m_cues;
    mutable bool m_cuesValid = false;
    mutable int m_cueLookups = 0;
    QString m_pinHash;
    /** Pages that gave the show's PIN */
    QSet<const void *> m_unlocked;
};

#endif
