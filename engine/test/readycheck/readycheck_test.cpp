/*
  Q Light Controller Plus - Unit test
  readycheck_test.cpp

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

#include <QSignalSpy>
#include <QtTest>

#include "readycheck_test.h"
#include "outputrulekeeper.h"
#include "readycheck.h"
#include "crewcalls.h"
#include "fixture.h"
#include "doc.h"

using R = ReadyCheck;

void ReadyCheck_Test::init()
{
    m_doc = new Doc(this);
    m_house = m_doc->crewCalls()->addStation(QStringLiteral("House"));
    m_fly = m_doc->crewCalls()->addStation(QStringLiteral("Fly rail"));
    m_spotter = m_doc->outputRuleKeeper()->addSpotter(QStringLiteral("SL laser"));
}

void ReadyCheck_Test::cleanup()
{
    delete m_doc;
    m_doc = nullptr;
}

void ReadyCheck_Test::everyoneIsAskedAndTheLineSaysWhoIsMissing()
{
    R *check = m_doc->readyCheck();
    CrewCalls *crew = m_doc->crewCalls();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    QVERIFY(!check->isOn());
    QVERIFY(check->summary().isEmpty());
    // The stations, then the spotters; never the Board operator, who asks.
    QCOMPARE(check->people().size(), 3);
    QCOMPARE(check->people().at(0).name, QStringLiteral("House"));
    QCOMPARE(check->people().at(2).name, QStringLiteral("SL laser"));
    QCOMPARE(check->state(R::Crew, m_house), R::NotAsked);

    crew->setPhones({ m_house });
    k->setSpotterPhones({ m_spotter });
    check->start();
    QCOMPARE(check->state(R::Crew, m_house), R::NoAnswer);
    QCOMPARE(check->state(R::Crew, m_fly), R::NoPhone);
    QCOMPARE(check->state(R::Spotter, m_spotter), R::NoAnswer);
    QCOMPARE(check->summary(), QStringLiteral("0 of 3 in place. Missing: House, Fly rail, SL laser"));

    QSignalSpy spy(check, &R::changed);
    QVERIFY(check->answer(R::Crew, m_house, check->round()));
    QCOMPARE(spy.count(), 1);
    // A station and a spotter with the same number are two people.
    QCOMPARE(m_house, m_spotter);
    QCOMPARE(check->state(R::Spotter, m_spotter), R::NoAnswer);
    QCOMPARE(check->summary(), QStringLiteral("1 of 3 in place. Missing: Fly rail, SL laser"));
    // Nobody with no phone can answer on one.
    QVERIFY(!check->answer(R::Crew, m_fly, check->round()));
    QVERIFY(check->answer(R::Spotter, m_spotter, check->round()));
    check->setByHand(R::Crew, m_fly, true);
    QCOMPARE(check->summary(), QStringLiteral("Everyone's in place (3)"));

    check->stop();
    QCOMPARE(check->state(R::Crew, m_house), R::NotAsked);
    QVERIFY(check->summary().isEmpty());
}

void ReadyCheck_Test::anAnswerLastsOnlyWhileThePhoneIsThere()
{
    R *check = m_doc->readyCheck();
    CrewCalls *crew = m_doc->crewCalls();
    check->setBlinkMs(400);
    crew->setPhones({ m_house });
    check->start();
    QVERIFY(check->answer(R::Crew, m_house, check->round()));
    QCOMPARE(check->state(R::Crew, m_house), R::InPlace);
    QSignalSpy spy(check, &R::changed);
    // Gone: said at once.
    crew->setPhones({});
    QCOMPARE(check->state(R::Crew, m_house), R::Left);
    QCOMPARE(spy.count(), 1);
    QVERIFY(check->summary().contains(QStringLiteral("Missing: House")));
    // Back in a blink: they never moved.
    crew->setPhones({ m_house });
    QCOMPARE(check->state(R::Crew, m_house), R::InPlace);
    // Gone for longer: Left until they are back, and then asked again.
    crew->setPhones({});
    QTest::qWait(600);
    QCOMPARE(check->state(R::Crew, m_house), R::Left);
    crew->setPhones({ m_house });
    QCOMPARE(check->state(R::Crew, m_house), R::NoAnswer);
    QTest::qWait(300);
    QCOMPARE(check->state(R::Crew, m_house), R::NoAnswer);

    // A spotter's phone nobody speaks for lapses by itself: seen with no call from anyone.
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->setSpotterPhones({ m_spotter });
    QVERIFY(check->answer(R::Spotter, m_spotter, check->round()));
    spy.clear();
    QTRY_COMPARE_WITH_TIMEOUT(check->state(R::Spotter, m_spotter), R::Left, 10000);
    QTRY_VERIFY(spy.count() > 0);
}

void ReadyCheck_Test::aTickByHandNeedsNoPhoneAndStays()
{
    R *check = m_doc->readyCheck();
    CrewCalls *crew = m_doc->crewCalls();
    // No check on: nothing to tick.
    check->setByHand(R::Crew, m_fly, true);
    check->start();
    QCOMPARE(check->state(R::Crew, m_fly), R::NoPhone);
    check->setByHand(R::Crew, m_fly, true);
    QCOMPARE(check->state(R::Crew, m_fly), R::ByHand);
    crew->setPhones({ m_fly });
    crew->setPhones({});
    QCOMPARE(check->state(R::Crew, m_fly), R::ByHand);
    check->setByHand(R::Crew, m_fly, false);
    QCOMPARE(check->state(R::Crew, m_fly), R::NoPhone);
    // Taking a phone's answer back asks that phone again.
    crew->setPhones({ m_house });
    QVERIFY(check->answer(R::Crew, m_house, check->round()));
    check->setByHand(R::Crew, m_house, false);
    QCOMPARE(check->state(R::Crew, m_house), R::NoAnswer);
}

void ReadyCheck_Test::aLateTapAnswersNothing()
{
    R *check = m_doc->readyCheck();
    m_doc->crewCalls()->setPhones({ m_house });
    QVERIFY(!check->answer(R::Crew, m_house, check->round()));
    check->start();
    const quint32 first = check->round();
    check->start();
    QVERIFY(!check->answer(R::Crew, m_house, first));
    QCOMPARE(check->state(R::Crew, m_house), R::NoAnswer);
    const quint32 second = check->round();
    check->stop();
    QVERIFY(!check->answer(R::Crew, m_house, second));
    // Nobody the show doesn't have.
    check->start();
    QVERIFY(!check->answer(R::Crew, 99, check->round()));
}

void ReadyCheck_Test::askingAgainStartsOver()
{
    R *check = m_doc->readyCheck();
    m_doc->crewCalls()->setPhones({ m_house });
    check->start();
    QVERIFY(check->answer(R::Crew, m_house, check->round()));
    check->setByHand(R::Crew, m_fly, true);
    check->start();
    QCOMPARE(check->state(R::Crew, m_house), R::NoAnswer);
    QCOMPARE(check->state(R::Crew, m_fly), R::NoPhone);
}

void ReadyCheck_Test::aSpottersAnswerArmsNothing()
{
    Fixture *laser = new Fixture(m_doc);
    laser->setName(QStringLiteral("Hazer"));
    laser->setChannels(1);
    laser->setUniverse(0);
    laser->setAddress(0);
    m_doc->addFixture(laser);
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    QVERIFY(k->hazards().contains(laser->id()));
    k->setSpottersOf(laser->id(), { m_spotter });
    k->setSpotterPhones({ m_spotter });
    R *check = m_doc->readyCheck();
    check->start();
    QVERIFY(check->answer(R::Spotter, m_spotter, check->round()));
    check->setByHand(R::Spotter, m_spotter, true);
    QVERIFY(!k->isSpotterArmed(m_spotter));
    QVERIFY(!k->isSpotterHeld(m_spotter));
    QVERIFY(!k->armedFor(laser->id()));
}

void ReadyCheck_Test::anotherShowEndsIt()
{
    R *check = m_doc->readyCheck();
    m_doc->crewCalls()->setPhones({ m_house });
    check->start();
    QVERIFY(check->answer(R::Crew, m_house, check->round()));
    m_doc->clearContents();
    QVERIFY(!check->isOn());
    QVERIFY(check->people().isEmpty());
}

QTEST_MAIN(ReadyCheck_Test)
