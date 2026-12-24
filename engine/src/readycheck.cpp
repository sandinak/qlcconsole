/*
  Q Light Controller Plus - qlcconsole
  readycheck.cpp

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

#include "outputrulekeeper.h"
#include "readycheck.h"
#include "crewcalls.h"
#include "doc.h"

ReadyCheck::ReadyCheck(Doc *doc)
    : QObject(doc)
    , m_doc(doc)
{
    m_clock.start();
    m_timer.setInterval(250);
    connect(&m_timer, &QTimer::timeout, this, &ReadyCheck::look);
    if (CrewCalls *crew = m_doc->crewCalls())
    {
        connect(crew, &CrewCalls::liveChanged, this, &ReadyCheck::look);
        connect(crew, &CrewCalls::stationsChanged, this, &ReadyCheck::look);
    }
    if (OutputRuleKeeper *k = m_doc->outputRuleKeeper())
        connect(k, &OutputRuleKeeper::hazardsChanged, this, &ReadyCheck::look);
}

bool ReadyCheck::phoneHere(Kind kind, quint32 id) const
{
    if (kind == Crew)
        return m_doc->crewCalls() != nullptr && m_doc->crewCalls()->hasPhone(id);
    return m_doc->outputRuleKeeper() != nullptr && m_doc->outputRuleKeeper()->spotterPhoneHere(id);
}

ReadyCheck::State ReadyCheck::state(Kind kind, quint32 id) const
{
    if (!m_on)
        return NotAsked;
    const bool here = phoneHere(kind, id);
    const auto it = m_answers.constFind(Key(kind, id));
    if (it == m_answers.constEnd())
        return here ? NoAnswer : NoPhone;
    if (it->byHand)
        return ByHand;
    if (!here)
        return Left;
    // Back after too long: look() forgets the answer, and so does this until it has.
    return it->goneSince >= 0 && m_clock.elapsed() - it->goneSince > m_blinkMs ? NoAnswer : InPlace;
}

QList<ReadyCheck::Person> ReadyCheck::people() const
{
    QList<Person> out;
    if (const CrewCalls *crew = m_doc->crewCalls())
        for (const CrewStation &s : crew->stations())
            out << Person { Crew, s.id, s.name, state(Crew, s.id) };
    if (const OutputRuleKeeper *k = m_doc->outputRuleKeeper())
        for (const OutputRuleKeeper::Spotter &s : k->spotterPeople())
            if (s.id != OutputRuleKeeper::kBoardOperator)
                out << Person { Spotter, s.id, s.name, state(Spotter, s.id) };
    return out;
}

QString ReadyCheck::summary() const
{
    if (!m_on)
        return QString();
    const QList<Person> all = people();
    QStringList missing;
    for (const Person &p : all)
        if (!p.inPlace())
            missing << p.name;
    if (all.isEmpty())
        return tr("Nobody to ask");
    if (missing.isEmpty())
        return tr("Everyone's in place (%1)").arg(all.size());
    return tr("%1 of %2 in place. Missing: %3")
        .arg(QString::number(all.size() - missing.size()), QString::number(all.size()),
             missing.join(QStringLiteral(", ")));
}

void ReadyCheck::start()
{
    m_on = true;
    ++m_round;
    m_answers.clear();
    m_timer.start();
    m_said = people();
    emit changed();
}

void ReadyCheck::stop()
{
    if (!m_on)
        return;
    m_on = false;
    m_answers.clear();
    m_timer.stop();
    m_said = people();
    emit changed();
}

bool ReadyCheck::answer(Kind kind, quint32 id, quint32 round)
{
    if (!m_on || round != m_round || !phoneHere(kind, id))
        return false;
    m_answers.insert(Key(kind, id), Answer());
    look();
    return true;
}

void ReadyCheck::setByHand(Kind kind, quint32 id, bool inPlace)
{
    if (!m_on)
        return;
    if (inPlace)
    {
        Answer a;
        a.byHand = true;
        m_answers.insert(Key(kind, id), a);
    }
    else
        m_answers.remove(Key(kind, id));
    look();
}

void ReadyCheck::look()
{
    const qint64 now = m_clock.elapsed();
    for (auto it = m_answers.begin(); it != m_answers.end();)
    {
        Answer &a = it.value();
        const bool here = phoneHere(Kind(it.key().first), it.key().second);
        if (a.byHand)
        {
            ++it;
            continue;
        }
        if (!here && a.goneSince < 0)
            a.goneSince = now;
        else if (here && a.goneSince >= 0)
        {
            if (now - a.goneSince > m_blinkMs)
            {
                it = m_answers.erase(it);   // gone too long: they are asked again
                continue;
            }
            a.goneSince = -1;
        }
        ++it;
    }
    const QList<Person> all = people();
    if (all == m_said)
        return;
    m_said = all;
    emit changed();
}
