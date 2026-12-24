/*
  Q Light Controller Plus - qlcconsole
  readycheck.h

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

#ifndef READYCHECK_H
#define READYCHECK_H

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QHash>
#include <QList>

#include "qlcengine_export.h"

class Doc;

/** @addtogroup engine Engine
 * @{
 */

/**
 * The ready check (docs/design/CREW_CALLS.md, "Ready check"; the owner,
 * 2026-12-23: 'a ping "are you ready" button as people get into position').
 * One press on the Run tab asks every crew station (CrewCalls) and every
 * named hazard spotter (OutputRuleKeeper) at once; each answers on the phone
 * they already have, or the operator ticks them by hand (a radio, a shout).
 *
 * It only asks. It never holds GO, and an answer arms, holds and fires
 * nothing: "in place" is a person, ARMED is a hazard.
 *
 * An answer from a phone lasts only while that phone is there. Gone, the
 * person is Left at once; back within kBlinkMs (a Wi-Fi blink) their answer
 * stands, later they are asked again. A tick by hand stays until it is
 * taken back. Live only, never saved. Main thread.
 */
class QLC_ENGINE_EXPORT ReadyCheck final : public QObject
{
    Q_OBJECT

public:
    explicit ReadyCheck(Doc *doc);

    enum Kind { Crew, Spotter };
    enum State
    {
        NotAsked,   ///< no check is on
        NoAnswer,   ///< asked on their phone, no answer yet
        NoPhone,    ///< no phone to ask on
        InPlace,    ///< answered on their phone, which is still there
        ByHand,     ///< ticked by the operator
        Left        ///< answered, and their phone has gone since
    };
    struct Person
    {
        Kind kind = Crew;
        quint32 id = 0;
        QString name;
        State state = NotAsked;
        bool inPlace() const { return state == InPlace || state == ByHand; }
        bool operator==(const Person &o) const
        { return kind == o.kind && id == o.id && name == o.name && state == o.state; }
    };

    /** Everybody a check asks: the crew stations, then the named spotters,
     *  each in the show's order. Not the Board operator: they press it. */
    QList<Person> people() const;
    State state(Kind kind, quint32 id) const;
    /** Everyone's in place, or who is missing, in one line; empty with no
     *  check on. */
    QString summary() const;

    /** Whether a check is on */
    bool isOn() const { return m_on; }
    /** Which check this is: an answer names it, so a tap for the last one
     *  never answers this one */
    quint32 round() const { return m_round; }
    /** Ask everybody. Again while one is on: everyone is asked afresh, the
     *  ticks by hand too. */
    void start();
    void stop();

    /** The phone of @p kind / @p id says they are in place, for check
     *  @p round. False: that check is over, or no such phone is there. */
    bool answer(Kind kind, quint32 id, quint32 round);
    /** The operator ticks (or takes back) somebody. Taking back a phone's
     *  answer asks that phone again. */
    void setByHand(Kind kind, quint32 id, bool inPlace);

    /** How long a phone may be gone and keep its answer */
    enum { kBlinkMs = 3000 };
    /** Test hook: another length (0: the default) */
    void setBlinkMs(int ms) { m_blinkMs = ms > 0 ? ms : int(kBlinkMs); }

signals:
    /** A check started or stopped, or somebody's state or name changed */
    void changed();

private slots:
    void look();

private:
    struct Answer
    {
        bool byHand = false;
        /** Since when their phone has been gone (m_clock ms; -1: it's there) */
        qint64 goneSince = -1;
    };
    using Key = QPair<int, quint32>;
    bool phoneHere(Kind kind, quint32 id) const;

    Doc *m_doc;
    bool m_on = false;
    quint32 m_round = 0;
    int m_blinkMs = kBlinkMs;
    QHash<Key, Answer> m_answers;
    /** Who was said last, so changed() is only said for a change */
    QList<Person> m_said;
    QElapsedTimer m_clock;
    QTimer m_timer;
};

/** @} */

#endif
