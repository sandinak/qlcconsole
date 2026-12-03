/*
  Q Light Controller Plus
  speedmasters_test.cpp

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

#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QtTest>
#include <QElapsedTimer>

#include <cmath>

#include "../common/stdprelude.h"
#define private public
#include "efxfixture.h"
#undef private

#include "mastertimer.h"
#include "qlcfixturemode.h"
#include "qlcfixturedef.h"
#include "qlcchannel.h"
#include "rgbmatrix.h"
#include "fixturegroup.h"
#include "fixture.h"
#include "efx.h"
#include "speedmasters.h"
#include "qlcpalette.h"
#include "chaserstep.h"
#include "collection.h"
#include "show.h"
#include "track.h"
#include "showfunction.h"
#include "chaser.h"
#include "scene.h"
#include "doc.h"
#include "faderpickup.h"
#include "inputoutputmap.h"

#include "speedmasters_test.h"

void SpeedMasters_Test::init()
{
    m_doc = new Doc(this);
    m_doc->masterTimer()->setBpm(120);
}

void SpeedMasters_Test::cleanup()
{
    delete m_doc;
    m_doc = nullptr;
}

void SpeedMasters_Test::freshMastersRunOnTheirOwnAt120()
{
    SpeedMasters *sm = m_doc->speedMasters();
    for (int i = 0; i < SpeedMasters::MaxCount; ++i)
    {
        QCOMPARE(sm->mode(i), SpeedMasters::Own);
        QCOMPARE(sm->bpm(i), 120.0);
        QCOMPARE(sm->name(i), QString("Speed %1").arg(i + 1));
    }
    QVERIFY(sm->isDefault());
    QCOMPARE(sm->assignmentName(SpeedMasters::Master1 + 2), QString("Speed 3"));
    QCOMPARE(sm->assignmentName(SpeedMasters::MainClock), QString("Main clock"));
}

void SpeedMasters_Test::anOwnMasterRunsAtItsTempoAndRate()
{
    SpeedMasters *sm = m_doc->speedMasters();
    sm->setBpm(0, 600);                         // ten beats a second
    const double from = sm->beatPosition(0);
    QTest::qWait(300);
    const double beats = sm->beatPosition(0) - from;
    QVERIFY2(beats > 2.5 && beats < 4.5, qPrintable(QString::number(beats)));

    sm->setRate(0, 0.5);
    QCOMPARE(sm->bpm(0), 300.0);
    QCOMPARE(sm->setBpm(0), 600.0);
    // A tempo or rate change carries on from where it is.
    const double before = sm->beatPosition(0);
    sm->setBpm(0, 60);
    QVERIFY(qAbs(sm->beatPosition(0) - before) < 0.05);
}

void SpeedMasters_Test::aFollowerIsLockedToWhatItFollows()
{
    SpeedMasters *sm = m_doc->speedMasters();
    MasterTimer *mt = m_doc->masterTimer();
    QVERIFY(sm->setFollow(1, SpeedMasters::MainClock, 2.0));
    QCOMPARE(sm->bpm(1), 240.0);
    QVERIFY(qAbs(sm->beatPosition(1) - 2.0 * mt->beatPosition()) < 0.02);

    // Half time off master 2: on every other one of its beats.
    QVERIFY(sm->setFollow(2, 1, 0.5));
    QCOMPARE(sm->bpm(2), 120.0);
    QVERIFY(qAbs(sm->beatPosition(2) - mt->beatPosition()) < 0.02);

    // A tap on the main clock moves every follower's beat with it.
    mt->tap();
    const double f = sm->beatPosition(1) - std::floor(sm->beatPosition(1));
    QVERIFY2(f < 0.05 || f > 0.95, qPrintable(QString::number(f)));
}

void SpeedMasters_Test::followLoopsAreRefused()
{
    SpeedMasters *sm = m_doc->speedMasters();
    QVERIFY(sm->setFollow(1, 0, 1.0));
    QVERIFY(sm->setFollow(2, 1, 1.0));
    QVERIFY(!sm->setFollow(0, 2, 1.0));          // 0 → 2 → 1 → 0
    QVERIFY(!sm->setFollow(3, 3, 1.0));          // itself
    QVERIFY(!sm->setFollow(3, 0, 0.0));          // no ratio
    QVERIFY(!sm->setFollow(3, 7, 1.0));          // no such master
    QCOMPARE(sm->mode(0), SpeedMasters::Own);
}

void SpeedMasters_Test::pauseFreezesAndResumes()
{
    SpeedMasters *sm = m_doc->speedMasters();
    sm->setBpm(0, 600);
    sm->setPaused(0, true);
    const double frozen = sm->beatPosition(0);
    QCOMPARE(sm->bpm(0), 0.0);
    QTest::qWait(100);
    QCOMPARE(sm->beatPosition(0), frozen);
    sm->setPaused(0, false);                     // carries on from there
    QVERIFY(sm->beatPosition(0) - frozen < 0.2);

    // A follower drops back onto what it follows.
    QVERIFY(sm->setFollow(1, 0, 1.0));
    sm->setPaused(1, true);
    QTest::qWait(200);
    QVERIFY(sm->beatPosition(0) - sm->beatPosition(1) > 1.0);
    sm->setPaused(1, false);
    QVERIFY(qAbs(sm->beatPosition(0) - sm->beatPosition(1)) < 0.05);
}

void SpeedMasters_Test::tapSetsAnOwnMasterNotAFollower()
{
    SpeedMasters *sm = m_doc->speedMasters();
    sm->setRate(0, 0.5);
    QElapsedTimer sinceTap, sinceFirst;
    qint64 firstNs = 0, lastNs = 0;
    sinceFirst.start();
    for (int i = 0; i < 5; ++i)
    {
        if (i)
            QTest::qWait(250);                   // ~240 BPM heard
        const qint64 before = sinceFirst.nsecsElapsed();
        QVERIFY(sm->tap(0));
        const qint64 after = sinceFirst.nsecsElapsed();
        (i ? lastNs : firstNs) = (before + after) / 2;
        sinceTap.start();
    }
    /* The tempo heard is the one actually tapped: a stalled runner stretches
       the 250 ms waits (199.5 BPM seen on CI), so compare against the taps'
       own spacing rather than a fixed 240. */
    const double tapped = 60e9 / (double(lastNs - firstNs) / 4);
    QVERIFY2(qAbs(sm->bpm(0) - tapped) < tapped * 0.05,
             qPrintable(QString("%1 BPM for taps at %2 BPM").arg(sm->bpm(0)).arg(tapped)));
    QCOMPARE(sm->rate(0), 0.5);                  // the fader stays put
    /* The last tap is on the beat: the phase is no more than the time since
       it has moved it on (a fixed 0.05 flaked on a stalled CI runner). */
    const double pos = sm->beatPosition(0);
    const double moved = sinceTap.nsecsElapsed() / 1e9 * sm->bpm(0) / 60.0;
    const double f = pos - std::floor(pos);
    QVERIFY2(f <= moved + 0.02 || f > 0.98,
             qPrintable(QString("phase %1 after %2 beats").arg(f).arg(moved)));

    QVERIFY(sm->setFollow(1, SpeedMasters::MainClock));
    QVERIFY(!sm->tap(1));
}

/* A test's own clock (setClock()): taps a quarter second apart on it are
   240 BPM to the hundredth, however slow the machine, and going onto it or
   back moves no beat and loses no tap. */
void SpeedMasters_Test::aSteppedClockTimesTheTaps()
{
    SpeedMasters *sm = m_doc->speedMasters();
    QVERIFY(sm->tap(0));                         // a tap on the real clock
    qint64 now = 5000000000LL;
    sm->setClock([&now]() { return now; });
    const double atSwitch = sm->beatPosition(0);
    now += 500000000;                            // half a second at 120: one beat
    QVERIFY(qAbs(sm->beatPosition(0) - atSwitch - 1.0) < 0.05);
    for (int i = 0; i < 4; ++i)
    {
        now += 250000000;
        QVERIFY(sm->tap(0));
    }
    /* The real-clock tap moved across with the switch: it sits 0.75 s before
       the first stepped one (and the moment before the switch it was made
       in), so five taps over a little more than 1.5 s: 160 BPM or just under. */
    QVERIFY2(sm->bpm(0) > 150.0 && sm->bpm(0) < 160.01, qPrintable(QString::number(sm->bpm(0))));
    now += 3000000000LL;                         // over 2 s: a new run of taps
    QVERIFY(sm->tap(0));
    now += 250000000;
    QVERIFY(sm->tap(0));
    QVERIFY2(qAbs(sm->bpm(0) - 240.0) < 0.01, qPrintable(QString::number(sm->bpm(0))));
    const double beforeBack = sm->beatPosition(0);
    sm->setClock({});
    QVERIFY(qAbs(sm->beatPosition(0) - beforeBack) < 0.05);   // no jump going back
}

void SpeedMasters_Test::goingOwnCarriesOnFromTheFollow()
{
    SpeedMasters *sm = m_doc->speedMasters();
    QVERIFY(sm->setFollow(0, SpeedMasters::MainClock, 2.0));
    const double before = sm->beatPosition(0);
    sm->setOwn(0);
    QCOMPARE(sm->mode(0), SpeedMasters::Own);
    QCOMPARE(sm->bpm(0), 240.0);
    QVERIFY(qAbs(sm->beatPosition(0) - before) < 0.05);
}

void SpeedMasters_Test::mastersAreSavedWithTheShow()
{
    SpeedMasters *sm = m_doc->speedMasters();
    QByteArray xml;
    {
        QXmlStreamWriter w(&xml);
        QVERIFY(sm->saveXML(&w));
    }
    QVERIFY(xml.isEmpty());                      // nothing set: nothing written

    sm->setName(0, "Strobes");
    sm->setBpm(0, 128.5);
    sm->setRate(0, 0.75);
    QVERIFY(sm->setFollow(1, 0, 0.5));
    QVERIFY(sm->setFollow(2, SpeedMasters::MainClock, 4));
    sm->setPaused(3, true);
    {
        QXmlStreamWriter w(&xml);
        QVERIFY(sm->saveXML(&w));
    }

    Doc other(this);
    QXmlStreamReader r(xml);
    r.readNextStartElement();
    QVERIFY(other.speedMasters()->loadXML(r));
    SpeedMasters *o = other.speedMasters();
    QCOMPARE(o->name(0), QString("Strobes"));
    QCOMPARE(o->setBpm(0), 128.5);
    QCOMPARE(o->rate(0), 0.75);
    QCOMPARE(o->mode(1), SpeedMasters::Follow);
    QCOMPARE(o->follows(1), 0);
    QCOMPARE(o->ratio(1), 0.5);
    QCOMPARE(o->follows(2), int(SpeedMasters::MainClock));
    QCOMPARE(o->ratio(2), 4.0);
    QVERIFY(o->isPaused(3));
    QCOMPARE(o->name(3), QString("Speed 4"));
}

void SpeedMasters_Test::assignmentsAreSavedOnFunctionsAndSteps()
{
    Scene *scene = new Scene(m_doc);
    scene->setName("Look");
    scene->setSpeedMaster(SpeedMasters::Master1 + 1);
    QVERIFY(m_doc->addFunction(scene));

    QByteArray xml;
    {
        QXmlStreamWriter w(&xml);
        QVERIFY(scene->saveXML(&w));
    }
    QVERIFY(xml.contains("SpeedMaster=\"2\""));
    Doc other(this);
    QXmlStreamReader r(xml);
    r.readNextStartElement();
    QVERIFY(Function::loader(r, &other));
    QCOMPARE(other.functions().first()->speedMaster(), int(SpeedMasters::Master1 + 1));

    ChaserStep step(scene->id());
    step.speedMaster = SpeedMasters::MainClock;
    QCOMPARE(ChaserStep::fromVariant(step.toVariant()).speedMaster, int(SpeedMasters::MainClock));
    ChaserStep copy(step);
    QCOMPARE(copy.speedMaster, int(SpeedMasters::MainClock));
    QByteArray sx;
    {
        QXmlStreamWriter w(&sx);
        QVERIFY(step.saveXML(&w, 0, false));
    }
    QVERIFY2(sx.contains("SpeedMaster=\"Main\""), sx.constData());
    QXmlStreamReader sr(sx);
    sr.readNextStartElement();
    ChaserStep back;
    int number = 0;
    QVERIFY(back.loadXML(sr, number, m_doc));
    QCOMPARE(back.speedMaster, int(SpeedMasters::MainClock));

    // A plain step says nothing about it.
    ChaserStep plain(scene->id());
    QByteArray px;
    {
        QXmlStreamWriter w(&px);
        plain.saveXML(&w, 0, false);
    }
    QVERIFY(!px.contains("SpeedMaster"));
}

void SpeedMasters_Test::theInnermostChoiceWins()
{
    Scene scene(m_doc);
    QCOMPARE(scene.effectiveSpeedMaster(), int(SpeedMasters::Inherit));
    scene.setInheritedSpeedMaster(SpeedMasters::Master1 + 2);
    QCOMPARE(scene.effectiveSpeedMaster(), int(SpeedMasters::Master1 + 2));
    scene.setSpeedMaster(SpeedMasters::Master1);
    QCOMPARE(scene.effectiveSpeedMaster(), int(SpeedMasters::Master1));
    scene.setSpeedMaster(SpeedMasters::Free);    // "not on a master", explicitly
    QCOMPARE(scene.effectiveSpeedMaster(), int(SpeedMasters::Free));
}

void SpeedMasters_Test::aChaseHandsItsMasterToItsSteps()
{
    MasterTimer *timer = m_doc->masterTimer();
    Scene *a = new Scene(m_doc);
    Scene *b = new Scene(m_doc);
    m_doc->addFunction(a);
    m_doc->addFunction(b);
    Chaser *chase = new Chaser(m_doc);
    chase->setSpeedMaster(SpeedMasters::Master1 + 1);
    ChaserStep sa(a->id(), 0, 1000, 0);
    ChaserStep sb(b->id(), 0, 1000, 0);
    sb.speedMaster = SpeedMasters::Master1 + 3;  // this step says otherwise
    chase->addStep(sa);
    chase->addStep(sb);
    m_doc->addFunction(chase);

    // What each step's look runs on, seen as it starts (an empty look stops
    // again at once, and stopping drops what it borrowed).
    int seenA = -100, seenB = -100;
    connect(a, &Function::running, this, [&]() { seenA = a->effectiveSpeedMaster(); });
    connect(b, &Function::running, this, [&]() { seenB = b->effectiveSpeedMaster(); });

    chase->start(timer, FunctionParent::master());
    for (int i = 0; i < 10 && seenA == -100; ++i)
        timer->timerTick();
    QCOMPARE(seenA, int(SpeedMasters::Master1 + 1));

    ChaserAction next;
    next.m_action = ChaserNextStep;
    next.m_masterIntensity = 1.0;
    next.m_stepIntensity = 1.0;
    next.m_fadeMode = Chaser::FromFunction;
    next.m_stepIndex = -1;
    chase->setAction(next);
    for (int i = 0; i < 10 && seenB == -100; ++i)
        timer->timerTick();
    QCOMPARE(seenB, int(SpeedMasters::Master1 + 3));

    chase->stop(FunctionParent::master());
    for (int i = 0; i < 10; ++i)
        timer->timerTick();
    // Stopped, the borrowed choice is dropped.
    QCOMPARE(a->effectiveSpeedMaster(), int(SpeedMasters::Inherit));
}

void SpeedMasters_Test::aCollectionHandsItsMasterToItsMembers()
{
    MasterTimer *timer = m_doc->masterTimer();
    Scene *a = new Scene(m_doc);
    Scene *own = new Scene(m_doc);
    own->setSpeedMaster(SpeedMasters::Free);
    m_doc->addFunction(a);
    m_doc->addFunction(own);
    Collection *col = new Collection(m_doc);
    col->addFunction(a->id());
    col->addFunction(own->id());
    col->setSpeedMaster(SpeedMasters::MainClock);
    m_doc->addFunction(col);

    int seenA = -100, seenOwn = -100;
    connect(a, &Function::running, this, [&]() { seenA = a->effectiveSpeedMaster(); });
    connect(own, &Function::running, this, [&]() { seenOwn = own->effectiveSpeedMaster(); });
    col->start(timer, FunctionParent::master());
    for (int i = 0; i < 10 && (seenA == -100 || seenOwn == -100); ++i)
        timer->timerTick();
    QCOMPARE(seenA, int(SpeedMasters::MainClock));
    QCOMPARE(seenOwn, int(SpeedMasters::Free));      // its own choice wins
    col->stop(FunctionParent::master());
    for (int i = 0; i < 10; ++i)
        timer->timerTick();
}

/* A collection on Speed 1 at 240 BPM: its EFX member's loop runs twice as
   fast as made (at 120), at 60 half as fast, and holds while the master is
   paused. Its RGB Matrix member is on the same rate. Before, both kept
   their own speed whatever the collection's Speed said (UX-68). */
void SpeedMasters_Test::anEfxInACollectionRunsAtItsMastersTempo()
{
    MasterTimer *timer = m_doc->masterTimer();
    SpeedMasters *sm = m_doc->speedMasters();

    // A mover: pan and tilt.
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test");
    def->setModel("Mover");
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("Std");
    QLCChannel *pan = new QLCChannel();
    pan->setName("Pan");
    pan->setGroup(QLCChannel::Pan);
    QLCChannel *tilt = new QLCChannel();
    tilt->setName("Tilt");
    tilt->setGroup(QLCChannel::Tilt);
    def->addChannel(pan);
    def->addChannel(tilt);
    mode->insertChannel(pan, 0);
    mode->insertChannel(tilt, 1);
    def->addMode(mode);
    mode->cacheHeads();
    Fixture *fx = new Fixture(m_doc);
    fx->setFixtureDefinition(def, mode);
    fx->setAddress(0);
    QVERIFY(m_doc->addFixture(fx));

    EFX *efx = new EFX(m_doc);
    efx->setDuration(20000);                 // a slow circle: never wraps here
    EFXFixture *ef = new EFXFixture(efx);
    ef->setHead(GroupHead(fx->id(), 0));
    QVERIFY(efx->addFixture(ef));
    m_doc->addFunction(efx);
    FixtureGroup *grp = new FixtureGroup(m_doc);
    QVERIFY(m_doc->addFixtureGroup(grp));
    grp->setSize(QSize(1, 1));
    QVERIFY(grp->assignFixture(fx->id()));
    RGBMatrix *matrix = new RGBMatrix(m_doc);
    matrix->setFixtureGroup(grp->id());
    m_doc->addFunction(matrix);
    Collection *col = new Collection(m_doc);
    col->addFunction(efx->id());
    col->addFunction(matrix->id());
    col->setSpeedMaster(SpeedMasters::Master1);
    m_doc->addFunction(col);
    sm->setBpm(0, 240);

    col->start(timer, FunctionParent::master());
    for (int i = 0; i < 10 && !(efx->isRunning() && ef->m_started); ++i)
        timer->timerTick();
    QVERIFY(efx->isRunning() && ef->m_started);
    QCOMPARE(matrix->speedMasterRate(), 2.0);

    auto run = [&](int ticks) {
        const uint from = ef->m_elapsed;
        for (int i = 0; i < ticks; ++i)
            timer->timerTick();
        return ef->m_elapsed - from;
    };
    const uint tick = MasterTimer::tick();
    QCOMPARE(run(10), 20 * tick);            // 240 BPM: twice as fast
    sm->setBpm(0, 60);
    QCOMPARE(matrix->speedMasterRate(), 0.5);
    QCOMPARE(run(10), 5 * tick);             // 60: half
    sm->setPaused(0, true);
    QCOMPARE(run(10), 0u);                   // paused: holds
    sm->setPaused(0, false);
    col->stop(FunctionParent::master());
    for (int i = 0; i < 10; ++i)
        timer->timerTick();

    // On its own (no master): as made.
    QCOMPARE(efx->speedMasterRate(), 1.0);
    efx->start(timer, FunctionParent::master());
    for (int i = 0; i < 10 && !ef->m_started; ++i)
        timer->timerTick();
    QCOMPARE(run(10), 10 * tick);
    efx->stop(FunctionParent::master());
    for (int i = 0; i < 10; ++i)
        timer->timerTick();
}

/* A chase that counts in beats, on a master, steps on that master's beats --
   its tap and rate move it, and it holds while the master is paused. */
void SpeedMasters_Test::aBeatChaseStepsOnItsMastersBeats()
{
    MasterTimer *timer = m_doc->masterTimer();
    QList<Scene *> looks;
    Chaser *chase = new Chaser(m_doc);
    for (int i = 0; i < 4; ++i)
    {
        Scene *s = new Scene(m_doc);
        m_doc->addFunction(s);
        looks << s;
        chase->addStep(ChaserStep(s->id(), 0, 1000, 0));    // one beat each
    }
    chase->setTempoType(Function::Beats);
    chase->setDurationMode(Chaser::PerStep);
    chase->setSpeedMaster(SpeedMasters::Master1);
    m_doc->addFunction(chase);
    // The main clock is off: only the master can step it.
    timer->setBeatSourceType(MasterTimer::None);
    SpeedMasters *sm = m_doc->speedMasters();
    sm->setBpm(0, 600);                                     // ten beats a second

    int steps = 0;
    connect(chase, &Chaser::currentStepChanged, this, [&steps](int) { steps++; });
    chase->start(timer, FunctionParent::master());
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < 600)
    {
        timer->timerTick();
        QTest::qWait(10);
    }
    QVERIFY2(steps >= 3, qPrintable(QString("%1 steps in 0.6 s at 600 BPM").arg(steps)));

    // Paused: it holds.
    sm->setPaused(0, true);
    for (int i = 0; i < 5; ++i)
        timer->timerTick();
    const int held = steps;
    t.restart();
    while (t.elapsed() < 400)
    {
        timer->timerTick();
        QTest::qWait(10);
    }
    QCOMPARE(steps, held);

    chase->stop(FunctionParent::master());
    for (int i = 0; i < 5; ++i)
        timer->timerTick();
}

/* docs/design/PLAYBACK_TIMING_DESIGN.md, P1. A chase of four manual steps (held until a
   GO), started; GOs asked for between beats. */
static Chaser *manualChase(Doc *doc, QList<Scene *> *looks = nullptr)
{
    Chaser *chase = new Chaser(doc);
    for (int i = 0; i < 4; ++i)
    {
        Scene *s = new Scene(doc);
        doc->addFunction(s);
        if (looks)
            *looks << s;
        chase->addStep(ChaserStep(s->id(), 0, Function::infiniteSpeed(), 0));
    }
    chase->setDurationMode(Chaser::PerStep);
    doc->addFunction(chase);
    return chase;
}

static void go(Chaser *chase)
{
    ChaserAction next;
    next.m_action = ChaserNextStep;
    next.m_masterIntensity = 1.0;
    next.m_stepIntensity = 1.0;
    next.m_fadeMode = Chaser::FromFunction;
    next.m_stepIndex = -1;
    chase->setAction(next);
}

void SpeedMasters_Test::aGoLandsOnTheNextBeat()
{
    MasterTimer *timer = m_doc->masterTimer();
    timer->setBpm(60);                               // a beat a second
    Chaser *chase = manualChase(m_doc);
    chase->setGoQuantize(Chaser::GoOnBeat);
    chase->start(timer, FunctionParent::master());
    for (int i = 0; i < 3; ++i)
        timer->timerTick();
    QCOMPARE(chase->currentStepIndex(), 0);

    // Just after a beat: the GO waits about a second.
    timer->alignBeat(1.0);
    QTest::qWait(150);
    go(chase);
    go(chase);                                       // twice in one beat: one step
    QElapsedTimer t;
    t.start();
    double pos = 0, prev = 0, before = 0;
    qint64 landed = 0;
    while (t.elapsed() < 2000)
    {
        before = prev;                               // the position at the tick before
        prev = timer->beatPosition();
        timer->timerTick();
        if (chase->currentStepIndex() != 0)
        {
            pos = timer->beatPosition();             // the moment it moved
            landed = t.elapsed();
            break;
        }
        QTest::qWait(10);
    }
    QCOMPARE(chase->currentStepIndex(), 1);
    QVERIFY2(landed > 650 && landed < 1500,
             qPrintable(QString("landed %1 ms after the GO, the beat was ~850 away").arg(landed)));
    // ...and on the beat: it moved on the first tick after the beat, whatever
    // stall (a loaded host) put that tick late -- a fixed 0.1-beat window after
    // the beat measured the host, not the quantize.
    QVERIFY2(std::floor(before) < std::floor(pos) && pos >= 1.0,
             qPrintable(QString("moved between beat position %1 and %2").arg(before).arg(pos)));
    for (int i = 0; i < 20; ++i)
        timer->timerTick();
    QCOMPARE(chase->currentStepIndex(), 1);          // not two steps

    // At once: as before.
    chase->setGoQuantize(Chaser::GoNow);
    go(chase);
    timer->timerTick();
    QCOMPARE(chase->currentStepIndex(), 2);

    chase->stop(FunctionParent::master());
    for (int i = 0; i < 5; ++i)
        timer->timerTick();
}

void SpeedMasters_Test::aGoOnTheBarWaitsForTheBar()
{
    MasterTimer *timer = m_doc->masterTimer();
    timer->setBpm(240);                              // a bar a second
    Chaser *chase = manualChase(m_doc);
    chase->setGoQuantize(Chaser::GoOnBar);
    chase->start(timer, FunctionParent::master());
    for (int i = 0; i < 3; ++i)
        timer->timerTick();
    QTest::qWait(30);
    go(chase);
    QElapsedTimer t;
    t.start();
    double bars = 0;
    while (t.elapsed() < 2500)
    {
        timer->timerTick();
        if (chase->currentStepIndex() != 0)
        {
            bars = timer->beatPosition() / 4.0;      // the moment it moved
            break;
        }
        QTest::qWait(10);
    }
    QCOMPARE(chase->currentStepIndex(), 1);
    // It landed on a bar line: a whole number of bars (4 beats).
    QVERIFY2(bars - std::floor(bars) < 0.1, qPrintable(QString::number(bars)));
    chase->stop(FunctionParent::master());
    for (int i = 0; i < 5; ++i)
        timer->timerTick();
}

void SpeedMasters_Test::goQuantizeIsSavedWithTheChase()
{
    Chaser *chase = manualChase(m_doc);
    QByteArray xml;
    {
        QXmlStreamWriter w(&xml);
        QVERIFY(chase->saveXML(&w));
    }
    QVERIFY(!xml.contains("GoQuantize"));            // at once: not written
    chase->setGoQuantize(Chaser::GoOnBar);
    xml.clear();
    {
        QXmlStreamWriter w(&xml);
        QVERIFY(chase->saveXML(&w));
    }
    QVERIFY(xml.contains("GoQuantize=\"Bar\""));
    Chaser back(m_doc);
    QXmlStreamReader r(xml);
    r.readNextStartElement();
    QVERIFY(back.loadXML(r));
    QCOMPARE(back.goQuantize(), Chaser::GoOnBar);
}

/* "yes .. 4-16 seems right" */
void SpeedMasters_Test::aShowUsesFourToSixteen()
{
    SpeedMasters *sm = m_doc->speedMasters();
    QCOMPARE(sm->count(), 4);
    sm->setCount(8);
    QCOMPARE(sm->count(), 8);
    sm->setCount(2);
    QCOMPARE(sm->count(), 4);                        // no fewer than four
    sm->setCount(40);
    QCOMPARE(sm->count(), 16);                       // no more than sixteen
    QVERIFY(!sm->isDefault());
    // Master 12 is a master like any other.
    QVERIFY(SpeedMasters::isMaster(SpeedMasters::Master1 + 11));
    sm->setBpm(11, 90);
    QCOMPARE(sm->bpm(11), 90.0);

    sm->setCount(6);
    sm->setName(5, "Six");
    QByteArray xml;
    {
        QXmlStreamWriter w(&xml);
        QVERIFY(sm->saveXML(&w));
    }
    QVERIFY(xml.contains("Count=\"6\""));
    QVERIFY(!xml.contains("Index=\"6\""));           // only the ones in use
    Doc other(this);
    QXmlStreamReader r(xml);
    r.readNextStartElement();
    QVERIFY(other.speedMasters()->loadXML(r));
    QCOMPARE(other.speedMasters()->count(), 6);
    QCOMPARE(other.speedMasters()->name(5), QString("Six"));
}

/* "I don't see timecode in there": a master can follow the show timeline --
   its BPM grid at its playhead -- so whatever drives the show (timecode)
   drives the master. */
void SpeedMasters_Test::aMasterFollowsTheShowTimeline()
{
    SpeedMasters *sm = m_doc->speedMasters();
    MasterTimer *timer = m_doc->masterTimer();
    QVERIFY(sm->setFollow(0, SpeedMasters::ShowTimeline, 1.0));
    // No show running: the main clock.
    QVERIFY(qAbs(sm->beatPosition(0) - timer->beatPosition()) < 0.02);
    QCOMPARE(sm->bpm(0), timer->bpm());

    // A show with something on it (an empty one stops at once).
    Scene *look = new Scene(m_doc);
    m_doc->addFunction(look);
    Show *show = new Show(m_doc);
    show->setTimeDivision(Show::BPM_4_4, 150);       // 400 ms a beat
    QVERIFY(m_doc->addFunction(show));
    Track *track = new Track(Function::invalidId(), show);
    ShowFunction *item = new ShowFunction(show->getLatestShowFunctionId());
    item->setFunctionID(look->id());
    item->setStartTime(0);
    item->setDuration(60000);
    track->addShowFunction(item);
    show->addTrack(track);
    show->start(timer, FunctionParent::master());
    for (int i = 0; i < 60; ++i)                     // 1.2 s of ticks
        timer->timerTick();
    QVERIFY(show->isRunning());
    const double expect = double(show->runningTime()) / 400.0;
    QVERIFY2(expect > 1.0, qPrintable(QString::number(show->runningTime())));
    QVERIFY2(qAbs(sm->beatPosition(0) - expect) < 0.01,
             qPrintable(QString("%1 vs %2").arg(sm->beatPosition(0)).arg(expect)));
    QCOMPARE(sm->bpm(0), 150.0);
    // Saved as following the timeline.
    QByteArray xml;
    {
        QXmlStreamWriter w(&xml);
        sm->saveXML(&w);
    }
    QVERIFY(xml.contains("Follows=\"Timeline\""));
    show->stop(FunctionParent::master());
    for (int i = 0; i < 5; ++i)
        timer->timerTick();
}

/* "I see Timeline is in speed masters, but it wouldn't start when I was
   playing a track": a master set to follow the timeline, with nothing on it
   yet, is in use (it shows, so its beat can be seen) and plays while a show
   does -- the footer's beat ("while playing") and the panel's light go. */
void SpeedMasters_Test::aTimelineMasterStartsWithTheSong()
{
    SpeedMasters *sm = m_doc->speedMasters();
    MasterTimer *timer = m_doc->masterTimer();
    QVERIFY(sm->setFollow(2, SpeedMasters::ShowTimeline, 1.0));
    sm->markUsageDirty();
    QVERIFY2(sm->isUsed(2), "set to follow the timeline: it shows");
    QVERIFY(!sm->timelineRunning());
    QVERIFY(!((sm->playingMask() >> 2) & 1u));

    Scene *look = new Scene(m_doc);
    m_doc->addFunction(look);
    Show *show = new Show(m_doc);
    show->setTimeDivision(Show::BPM_4_4, 120);
    QVERIFY(m_doc->addFunction(show));
    Track *track = new Track(Function::invalidId(), show);
    ShowFunction *item = new ShowFunction(show->getLatestShowFunctionId());
    item->setFunctionID(look->id());
    item->setStartTime(0);
    item->setDuration(60000);
    track->addShowFunction(item);
    show->addTrack(track);
    show->start(timer, FunctionParent::master());
    for (int i = 0; i < 10; ++i)
        timer->timerTick();
    QVERIFY(show->isRunning());
    QVERIFY(sm->timelineRunning());
    QVERIFY2((sm->playingMask() >> 2) & 1u, "the song plays: so does the master on its timeline");

    show->stop(FunctionParent::master());
    for (int i = 0; i < 5; ++i)
        timer->timerTick();
    QVERIFY(!show->isRunning());
    QVERIFY(!sm->timelineRunning());
    QVERIFY(!((sm->playingMask() >> 2) & 1u));
}

/* A song with its own tempo (Q400) drives a timeline master while the
   playhead is in it -- even in a show laid out in time, not bars -- on the
   song's downbeat; outside it, the show's grid (none here: the main clock). */
void SpeedMasters_Test::aTimelineMasterTakesTheSongsOwnTempo()
{
    SpeedMasters *sm = m_doc->speedMasters();
    MasterTimer *timer = m_doc->masterTimer();
    QVERIFY(sm->setFollow(0, SpeedMasters::ShowTimeline, 1.0));

    Scene *song = new Scene(m_doc);
    m_doc->addFunction(song);
    Show *show = new Show(m_doc);
    show->setTimeDivision(Show::Time, 120);
    QVERIFY(m_doc->addFunction(show));
    Track *track = new Track(Function::invalidId(), show);
    ShowFunction *item = new ShowFunction(show->getLatestShowFunctionId());
    item->setFunctionID(song->id());
    item->setStartTime(0);
    item->setDuration(60000);
    item->setTempo(100, 300, ShowFunction::TempoDetected);   // 600 ms a beat, bar 1 at 0.3 s
    track->addShowFunction(item);
    show->addTrack(track);
    show->start(timer, FunctionParent::master());
    for (int i = 0; i < 60; ++i)
        timer->timerTick();
    QVERIFY(show->isRunning());
    QCOMPARE(sm->bpm(0), 100.0);
    const double expect = (double(show->runningTime()) - 300.0) / 600.0;
    QVERIFY2(expect > 0.5, qPrintable(QString::number(show->runningTime())));
    QVERIFY2(qAbs(sm->beatPosition(0) - expect) < 0.01,
             qPrintable(QString("%1 vs %2").arg(sm->beatPosition(0)).arg(expect)));

    // A tempo set while it plays is followed at once.
    item->setTempo(150, 300, ShowFunction::TempoManual);
    show->songTemposChanged();
    QCOMPARE(sm->bpm(0), 150.0);

    show->stop(FunctionParent::master());
    for (int i = 0; i < 5; ++i)
        timer->timerTick();
    QCOMPARE(sm->bpm(0), timer->bpm());
}

/* Review S1: a song's tempo edited as a show stops (or after) never brings
   its timeline back -- the master would say "playing" on a frozen beat. */
void SpeedMasters_Test::aStoppedShowIsNeverTakenUpAgain()
{
    SpeedMasters *sm = m_doc->speedMasters();
    MasterTimer *timer = m_doc->masterTimer();
    QVERIFY(sm->setFollow(2, SpeedMasters::ShowTimeline, 1.0));
    Scene *look = new Scene(m_doc);
    m_doc->addFunction(look);
    Show *show = new Show(m_doc);
    show->setTimeDivision(Show::BPM_4_4, 120);
    QVERIFY(m_doc->addFunction(show));
    Track *track = new Track(Function::invalidId(), show);
    ShowFunction *item = new ShowFunction(show->getLatestShowFunctionId());
    item->setFunctionID(look->id());
    item->setStartTime(0);
    item->setDuration(60000);
    track->addShowFunction(item);
    show->addTrack(track);

    // Never started: an edit takes nothing up
    item->setTempo(100, 0, ShowFunction::TempoManual);
    show->songTemposChanged();
    QVERIFY(!sm->timelineRunning());

    show->start(timer, FunctionParent::master());
    for (int i = 0; i < 10; ++i)
        timer->timerTick();
    QVERIFY(sm->timelineRunning());
    show->stop(FunctionParent::master());
    for (int i = 0; i < 5; ++i)
        timer->timerTick();
    QVERIFY(!sm->timelineRunning());
    // An edit after the stop (the UI catching up): still not playing
    item->setTempo(140, 0, ShowFunction::TempoManual);
    show->songTemposChanged();
    QVERIFY(!sm->timelineRunning());
    QVERIFY(!((sm->playingMask() >> 2) & 1u));
    QCOMPARE(sm->bpm(2), timer->bpm());                 // the main clock again

    // The race itself: told it stopped, then an edit, then the last tick
    sm->timelineStarted(show, 120, 0, QList<ShowSongTempo>());
    sm->timelineStopped(show);
    show->songTemposChanged();
    QVERIFY(!sm->timelineRunning());
}

/* Review N2/N1: two shows at once -- the last started is followed; it
   stopping hands the timeline back to the other. A show starting part way
   in is where it starts from the first read. */
void SpeedMasters_Test::twoShowsHandTheTimelineBack()
{
    SpeedMasters *sm = m_doc->speedMasters();
    QVERIFY(sm->setFollow(0, SpeedMasters::ShowTimeline, 1.0));
    int a = 0, b = 0;
    sm->timelineStarted(&a, 120, 5000, QList<ShowSongTempo>());
    QCOMPARE(sm->bpm(0), 120.0);
    QVERIFY(qAbs(sm->beatPosition(0) - 10.0) < 1e-9);  // 5 s at 500 ms, before any tick
    sm->timelineStarted(&b, 90, 0, QList<ShowSongTempo>());
    QCOMPARE(sm->bpm(0), 90.0);
    sm->timelineAt(&a, 6000);                          // the other still ticks
    sm->timelineStopped(&b);
    QVERIFY(sm->timelineRunning());
    QCOMPARE(sm->bpm(0), 120.0);
    QVERIFY(qAbs(sm->beatPosition(0) - 12.0) < 1e-9);
    sm->timelineStopped(&a);
    QVERIFY(!sm->timelineRunning());
}

/* "once we get tempo right, we should be able to feed a speed master on
   the beat": a song whose tempo moves (its tempo map, Q400) moves a
   timeline master with it, beats counted on through the change. */
void SpeedMasters_Test::aTimelineMasterFollowsTheSongsTempoMap()
{
    SpeedMasters *sm = m_doc->speedMasters();
    MasterTimer *timer = m_doc->masterTimer();
    QVERIFY(sm->setFollow(0, SpeedMasters::ShowTimeline, 1.0));

    Scene *song = new Scene(m_doc);
    m_doc->addFunction(song);
    Show *show = new Show(m_doc);
    show->setTimeDivision(Show::Time, 120);
    QVERIFY(m_doc->addFunction(show));
    Track *track = new Track(Function::invalidId(), show);
    ShowFunction *item = new ShowFunction(show->getLatestShowFunctionId());
    item->setFunctionID(song->id());
    item->setStartTime(0);
    item->setDuration(60000);
    // 100 BPM from bar 1 at 0.3 s, 150 BPM from beat 10 (6.3 s)
    item->setTempo(100, 300, ShowFunction::TempoDetected);
    QVector<TempoPoint> pts;
    TempoPoint a, b;
    a.ms = 300; a.bpm = 100;
    b.ms = 6300; b.bpm = 150;
    pts << a << b;
    item->setTempoMap(pts, 300);
    track->addShowFunction(item);
    show->addTrack(track);

    show->start(timer, FunctionParent::master(), 5000);    // from 5 s: before the change
    for (int i = 0; i < 10; ++i)
        timer->timerTick();
    QVERIFY(show->isRunning());
    QCOMPARE(sm->bpm(0), 100.0);
    double rt = show->runningTime();
    QVERIFY2(rt < 6300, qPrintable(QString::number(rt)));
    QVERIFY2(qAbs(sm->beatPosition(0) - (rt - 300.0) / 600.0) < 0.01,
             qPrintable(QString("%1 at %2 ms").arg(sm->beatPosition(0)).arg(rt)));

    for (int i = 0; i < 80; ++i)                           // past 6.3 s
        timer->timerTick();
    rt = show->runningTime();
    QVERIFY2(rt > 6300, qPrintable(QString::number(rt)));
    QCOMPARE(sm->bpm(0), 150.0);
    QVERIFY2(qAbs(sm->beatPosition(0) - (10.0 + (rt - 6300.0) / 400.0)) < 0.01,
             qPrintable(QString("%1 at %2 ms").arg(sm->beatPosition(0)).arg(rt)));

    show->stop(FunctionParent::master());
    for (int i = 0; i < 5; ++i)
        timer->timerTick();
}

/* "in the window have mapping to midi targets": Tap, Rate and Pause, each
   from an input channel, saved with the show. */
void SpeedMasters_Test::aControlSurfaceDrivesAMaster()
{
    SpeedMasters *sm = m_doc->speedMasters();
    sm->setInput(1, SpeedMasters::TapControl, 0, 10);
    sm->setInput(1, SpeedMasters::RateControl, 0, 11);
    sm->setInput(1, SpeedMasters::PauseControl, 0, 12);
    quint32 u = 0, c = 0;
    QVERIFY(sm->input(1, SpeedMasters::RateControl, &u, &c));
    QCOMPARE(u, quint32(0));
    QCOMPARE(c, quint32(11));
    QVERIFY(!sm->input(0, SpeedMasters::RateControl, nullptr, nullptr));

    // The fader: top is 200 %, the middle 100 %, the bottom stopped. It has
    // to be picked up first: a fader that says where it is, near the rate.
    emit m_doc->inputOutputMap()->inputValueChanged(0, 11, 128);
    QCOMPARE(sm->rate(1), 1.0);
    emit m_doc->inputOutputMap()->inputValueChanged(0, 11, 255);
    QCOMPARE(sm->rate(1), 2.0);
    emit m_doc->inputOutputMap()->inputValueChanged(0, 11, 128);
    QCOMPARE(sm->rate(1), 1.0);
    emit m_doc->inputOutputMap()->inputValueChanged(0, 11, 0);
    QCOMPARE(sm->rate(1), 0.0);
    sm->setRate(1, 1.0);

    // Pause: a press toggles it, the release does nothing.
    emit m_doc->inputOutputMap()->inputValueChanged(0, 12, 127);
    QVERIFY(sm->isPaused(1));
    emit m_doc->inputOutputMap()->inputValueChanged(0, 12, 0);
    QVERIFY(sm->isPaused(1));
    emit m_doc->inputOutputMap()->inputValueChanged(0, 12, 127);
    emit m_doc->inputOutputMap()->inputValueChanged(0, 12, 0);
    QVERIFY(!sm->isPaused(1));

    // Tap: the tempo of the presses as they really came (a busy CI runner
    // stretches a qWait(500)); releases aren't taps. Each press is timed,
    // and the tempo expected is the one the master hears: the taps since
    // the last gap over 2 s (a pause that long starts a new count), the
    // last five. A host that stalls in a wait -- newaudio napped through
    // one, 2026-11-12: three presses 33 s apart end to end, of which the
    // master rightly kept the last two -- is then still measured right.
    sm->setBpm(1, 60);
    QElapsedTimer clock;
    clock.start();
    QList<qint64> pressedAt;
    const auto heard = [&pressedAt]()
    {
        int from = 0;
        for (int i = 1; i < pressedAt.size(); ++i)
            if (pressedAt.at(i) - pressedAt.at(i - 1) > 2000)
                from = i;
        QList<qint64> kept = pressedAt.mid(from);
        while (kept.size() > 5)
            kept.removeFirst();
        return kept;
    };
    // Three presses; more if a stall left the master fewer than two
    for (int i = 0; i < 3 || (heard().size() < 2 && i < 8); ++i)
    {
        if (i > 0)
            QTest::qWait(500);
        pressedAt << clock.elapsed();
        emit m_doc->inputOutputMap()->inputValueChanged(0, 10, 127);
        emit m_doc->inputOutputMap()->inputValueChanged(0, 10, 0);
    }
    const QList<qint64> kept = heard();
    QVERIFY(kept.size() >= 2);
    const double tapped = 60000.0 * (kept.size() - 1) / double(qMax<qint64>(1, kept.last() - kept.first()));
    QVERIFY2(qAbs(sm->setBpm(1) - tapped) < tapped * 0.05,
             qPrintable(QString("%1 for taps at %2").arg(sm->setBpm(1)).arg(tapped)));
    QCOMPARE(sm->isPaused(1), false);                // the tap channel only taps
    QCOMPARE(sm->rate(0), 1.0);                      // and only master 2 moved

    // Saved with the show.
    QByteArray xml;
    {
        QXmlStreamWriter w(&xml);
        QVERIFY(sm->saveXML(&w));
    }
    Doc other(this);
    QXmlStreamReader r(xml);
    r.readNextStartElement();
    QVERIFY(other.speedMasters()->loadXML(r));
    QVERIFY(other.speedMasters()->input(1, SpeedMasters::PauseControl, &u, &c));
    QCOMPARE(c, quint32(12));
    QVERIFY(other.speedMasters()->input(1, SpeedMasters::TapControl, &u, &c));
    QCOMPARE(c, quint32(10));

    sm->clearInput(1, SpeedMasters::TapControl);
    QVERIFY(!sm->input(1, SpeedMasters::TapControl, nullptr, nullptr));
}

/* "If the masters are not used .. they should not fire or be visible" */
void SpeedMasters_Test::onlyTheMastersSomethingIsOnAreUsed()
{
    SpeedMasters *sm = m_doc->speedMasters();
    QCOMPARE(sm->usedMask(), quint32(0));            // a fresh show: none

    Scene *look = new Scene(m_doc);
    m_doc->addFunction(look);
    look->setSpeedMaster(SpeedMasters::Master1);     // a look on Speed 1
    QCOMPARE(sm->usedMask(), quint32(0x1));
    look->setSpeedMaster(SpeedMasters::MainClock);   // the main clock isn't a master
    QCOMPARE(sm->usedMask(), quint32(0));

    Chaser *chase = new Chaser(m_doc);
    ChaserStep step(look->id());
    step.speedMaster = SpeedMasters::Master1 + 2;    // a chase step on Speed 3
    chase->addStep(step);
    m_doc->addFunction(chase);
    QCOMPARE(sm->usedMask(), quint32(0x4));

    QLCPalette *fx = new QLCPalette(QLCPalette::Effect, m_doc);
    fx->setEffectParamValue(QStringLiteral("__speedMaster"), SpeedMasters::Master1 + 1);
    QVERIFY(m_doc->addPalette(fx));                  // an effect on Speed 2
    QCOMPARE(sm->usedMask(), quint32(0x6));
    fx->setEffectParamValue(QStringLiteral("__speedMaster"), SpeedMasters::Inherit);
    QCOMPARE(sm->usedMask(), quint32(0x6));          // cached: no edit was signalled...
    m_doc->setModified();                            // ...as the look editor does
    QCOMPARE(sm->usedMask(), quint32(0x4));

    QVERIFY(sm->setFollow(2, 3, 2.0));               // Speed 3 follows Speed 4: both
    QCOMPARE(sm->usedMask(), quint32(0xC));
    QVERIFY(sm->setFollow(1, 0, 1.0));               // a follower nothing uses: neither
    QCOMPARE(sm->usedMask(), quint32(0xC));

    sm->setInput(1, SpeedMasters::TapControl, 0, 3); // a surface drives Speed 2
    QCOMPARE(sm->usedMask(), quint32(0xF));          // and so Speed 1, which it follows
    QVERIFY(sm->isUsed(0));

    look->setSpeedMaster(SpeedMasters::Master1 + 7); // Speed 8, with 4 in use: not counted
    QCOMPARE(sm->usedMask() & 0x80u, quint32(0));
    sm->setCount(8);
    QCOMPARE(sm->usedMask() & 0x80u, quint32(0x80));
}

QTEST_MAIN(SpeedMasters_Test)

/* Q299: an external fader is picked up (soft takeover), as a Virtual Console
   slider's "catch values" always did. */
void SpeedMasters_Test::aFaderIsPickedUpBeforeItFollows()
{
    FaderPickup p;
    QVERIFY(!p.accept(10, 100));            // the first value only says where it is
    QVERIFY(p.waiting(100));
    QCOMPARE(p.direction(100), 1);          // move it up
    QVERIFY(!p.accept(20, 100));            // still below
    QVERIFY(p.waiting(100));
    QVERIFY(!p.waiting(22));                // the control moved to where the fader is
    QVERIFY(p.accept(98, 100));             // within the threshold: picked up
    QVERIFY(!p.waiting(100));
    QCOMPARE(p.direction(100), 0);
    QVERIFY(p.accept(200, 100));            // and it follows from here
    p.reset();
    QVERIFY(!p.accept(250, 100));           // above: waits too
    QCOMPARE(p.direction(100), -1);
    QVERIFY(p.accept(90, 100));             // crossed through it

    // A first value already at the control is taken.
    p.reset();
    QVERIFY(p.accept(253, 255));

    // A fader that was somewhere else and is pulled further away waits:
    // the control never jumps to it (a VC slider on a new page at 200 with
    // the fader left at 100; a Rate fader parked below the rate; one parked
    // above and nudged up).
    p.reset();
    QVERIFY(!p.accept(99, 200));
    QVERIFY(!p.accept(94, 200));
    QVERIFY(!p.accept(60, 200));
    QVERIFY(p.waiting(200));
    p.reset();
    QVERIFY(!p.accept(204, 128));
    QVERIFY(!p.accept(206, 128));
    QVERIFY(!p.accept(210, 128));
    QVERIFY(!p.accept(214, 128));
    QVERIFY(p.waiting(128));

    // Left at the bottom and nudged up: it waits, and once it has moved
    // toward the control it keeps waiting, even when pulled back down.
    p.reset();
    QVERIFY(!p.accept(3, 255));
    QVERIFY(!p.accept(6, 255));
    QVERIFY(!p.accept(0, 255));
    QVERIFY(!p.accept(30, 255));
    QVERIFY(p.waiting(255));

    // A parked fader's jitter is no move.
    p.reset();
    QVERIFY(!p.accept(3, 255));
    QVERIFY(!p.accept(1, 255));
    QVERIFY(!p.accept(2, 255));

    // Another fader drives the control: the old one's place is no guide.
    p.setSource(0, 11);
    QVERIFY(!p.accept(10, 128));
    p.setSource(0, 11);                     // the same one: kept
    QCOMPARE(p.last(), 10);
    p.setSource(0, 12);
    QCOMPARE(p.last(), -1);
    QVERIFY(!p.accept(250, 128));           // not a crossing from 10
}

/* S2: the fader's declared fact (its surface type) sets the rule. A
   Relative one never waits; a Motorised one waits as a plain fader and asks
   for the value to be sent to it once, when the wait starts; Absolute and
   Unknown (every profile before surface types) wait as always. */
void SpeedMasters_Test::declaredFactsSetThePickUpRule()
{
    FaderPickup rel;
    rel.setFact(FaderFact::Relative);
    QVERIFY(!rel.picksUp());
    QVERIFY(rel.accept(10, 200));           // far from the control: taken
    QVERIFY(rel.accept(250, 10));
    QVERIFY(!rel.waiting(10));

    FaderPickup motor;
    motor.setFact(FaderFact::Motorised);
    bool sendBack = false;
    QVERIFY(!motor.accept(10, 200, &sendBack));
    QVERIFY(sendBack);                      // the wait starts: send it 200
    QVERIFY(!motor.accept(60, 200, &sendBack));
    QVERIFY(!sendBack);                     // once, not for every value on the way
    QVERIFY(motor.accept(198, 200, &sendBack)); // arrived: picked up
    QVERIFY(!sendBack);

    for (FaderFact f : { FaderFact::Absolute, FaderFact::Unknown })
    {
        FaderPickup p;
        p.setFact(f);
        bool sb = false;
        QVERIFY(!p.accept(10, 200, &sb));
        QVERIFY(!sb);                       // a plain fader is sent nothing
        QVERIFY(p.waiting(200));
        QVERIFY(p.accept(201, 200));
    }
}

/* Q313 / Q-R A: a master (the Grand Master, VC Grand / Sub / Group master
   sliders) follows at once unless its type declares it Absolute; then a
   raise waits, and a pull-down never does -- not on the first report after
   a start, not while it waits above, not in one big step. */
void SpeedMasters_Test::aMasterPullDownNeverWaits()
{
    for (FaderFact f : { FaderFact::Unknown, FaderFact::Motorised, FaderFact::Relative })
    {
        FaderPickup p;
        p.setMaster(true);
        p.setFact(f);
        QVERIFY(!p.picksUp());
        QVERIFY(p.accept(250, 100));        // up at once
        QVERIFY(p.accept(5, 250));          // down at once
    }

    FaderPickup gm;
    gm.setMaster(true);
    gm.setFact(FaderFact::Absolute);
    QVERIFY(gm.picksUp());
    // A start, the master at full: a first report anywhere below is taken
    QVERIFY(gm.accept(120, 255));
    gm.reset();
    QVERIFY(gm.accept(0, 255));             // thrown to 0
    // A raise waits to be picked up...
    gm.reset();
    QVERIFY(!gm.accept(200, 100));
    QVERIFY(gm.waiting(100));
    QVERIFY(!gm.accept(230, 100));
    // ...and a pull down from above it is taken the moment it is at or
    // below the master, however big the step
    QVERIFY(gm.accept(0, 100));
    QVERIFY(!gm.waiting(100));
    // following, it rises with the fader
    QVERIFY(gm.accept(30, 0));
    QVERIFY(gm.accept(90, 30));
    // The master raised on screen above the fader: pushing the fader up
    // toward it is no pull (it waits); its resting jitter is none either;
    // a pull of more than the jitter is taken, wherever the run began
    QVERIFY(!gm.accept(120, 200));
    QVERIFY(!gm.accept(118, 200));
    QVERIFY(!gm.accept(120, 200));
    QVERIFY(gm.accept(110, 200));
    QVERIFY(!gm.accept(150, 110 + 80));
    QVERIFY(gm.accept(140, 190));
}

void SpeedMasters_Test::aRateFaderWaitsToBePickedUp()
{
    SpeedMasters *sm = m_doc->speedMasters();
    sm->setInput(1, SpeedMasters::RateControl, 0, 11);
    sm->setRate(1, 1.0);
    QVERIFY(sm->pickupHint(1).isEmpty());

    // Below the rate: nothing happens, and the footer says where to go:
    // 100 % rate is the fader's middle, so 50 % of its travel.
    emit m_doc->inputOutputMap()->inputValueChanged(0, 11, 10);
    emit m_doc->inputOutputMap()->inputValueChanged(0, 11, 30);
    QCOMPARE(sm->rate(1), 1.0);
    QVERIFY2(sm->pickupHint(1).contains(QStringLiteral("move it to 50%")), qPrintable(sm->pickupHint(1)));
    QCOMPARE(sm->pickupDirection(1), 1);

    // Through it: it follows, and the hint clears.
    emit m_doc->inputOutputMap()->inputValueChanged(0, 11, 200);
    QVERIFY(qAbs(sm->rate(1) - 200 / 127.5) < 1e-9);
    QVERIFY(sm->pickupHint(1).isEmpty());
    QCOMPARE(sm->pickupDirection(1), 0);
    emit m_doc->inputOutputMap()->inputValueChanged(0, 11, 60);
    QVERIFY(qAbs(sm->rate(1) - 60 / 127.5) < 1e-9);

    // Rate 50 % is a quarter of the way up. (Another fader, so it starts
    // unknown; it comes down toward the rate.)
    sm->setRate(1, 0.5);
    sm->setInput(1, SpeedMasters::RateControl, 0, 13);
    emit m_doc->inputOutputMap()->inputValueChanged(0, 13, 210);
    emit m_doc->inputOutputMap()->inputValueChanged(0, 13, 200);
    QCOMPARE(sm->rate(1), 0.5);
    QVERIFY2(sm->pickupHint(1).contains(QStringLiteral("move it to 25%")), qPrintable(sm->pickupHint(1)));
    QCOMPARE(sm->pickupDirection(1), -1);

    // Re-learnt to another fader that sits high: its first value is not
    // taken as a crossing from where the old fader was (below).
    sm->setRate(1, 1.0);
    sm->setInput(1, SpeedMasters::RateControl, 0, 11);
    emit m_doc->inputOutputMap()->inputValueChanged(0, 11, 10);
    QCOMPARE(sm->rate(1), 1.0);
    sm->setInput(1, SpeedMasters::RateControl, 0, 12);
    emit m_doc->inputOutputMap()->inputValueChanged(0, 12, 250);
    QCOMPARE(sm->rate(1), 1.0);
    QVERIFY(!sm->pickupHint(1).isEmpty());
    sm->clearInput(1, SpeedMasters::RateControl);
    QVERIFY(sm->pickupHint(1).isEmpty());   // no fader, no wait

    // Learnt again, the same fader starts a fresh wait: its old position
    // is not a crossing
    sm->setRate(1, 1.0);
    sm->setInput(1, SpeedMasters::RateControl, 0, 12);
    emit m_doc->inputOutputMap()->inputValueChanged(0, 12, 250);
    QCOMPARE(sm->rate(1), 1.0);
    sm->clearInput(1, SpeedMasters::RateControl);
    sm->setInput(1, SpeedMasters::RateControl, 0, 12);
    emit m_doc->inputOutputMap()->inputValueChanged(0, 12, 10);
    QCOMPARE(sm->rate(1), 1.0);             // first sight, far: waits
    QVERIFY(!sm->pickupHint(1).isEmpty());
    sm->clearInput(1, SpeedMasters::RateControl);
}
