/*
  Q Light Controller Plus - Test Unit
  showrunner_test.cpp

  Copyright (c) Massimo Callegari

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

#include <QtTest>
#include "../common/stdprelude.h"
#define private public
#define protected public                // Universe::processFaders()
#include "mastertimer.h"                // MasterTimer::timerTick()
#include "universe.h"
#include "showrunner.h"
#include "show.h"
#undef protected
#undef private
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "qlcchannel.h"
#include "inputoutputmap.h"
#include "functionparent.h"
#include "lastlookeffect.h"
#include "parkeffect.h"
#include "highlighteffect.h"
#include "programmerflasher.h"
#include "ioplugincache.h"
#include "qlcfile.h"
#include "../iopluginstub/iopluginstub.h"
#include "fixture.h"
#include "track.h"
#include "scene.h"
#include "chaser.h"
#include "chaserstep.h"
#include "video.h"
#include "doc.h"
#include "showrunner_test.h"

void ShowRunner_Test::initTestCase()
{
    m_doc = new Doc(this);
    m_show = new Show(m_doc);
    m_doc->addFunction(m_show);
    m_scene = new Scene(m_doc);
    m_doc->addFunction(m_scene);
    m_track = new Track(m_scene->id());
    ShowFunction *sf = new ShowFunction(m_show->getLatestShowFunctionId());
    sf->setFunctionID(m_scene->id());
    sf->setStartTime(0);
    sf->setDuration(1000);
    m_track->addShowFunction(sf);
    m_show->addTrack(m_track);
}

void ShowRunner_Test::cleanupTestCase()
{
    delete m_doc;
}

void ShowRunner_Test::initRunner()
{
    ShowRunner runner(m_doc, m_show->id());
    QCOMPARE(runner.m_timeFunctions.count(), 1);
    QCOMPARE(runner.m_totalRunTime, quint32(1000));
}

void ShowRunner_Test::intensity()
{
    ShowRunner runner(m_doc, m_show->id());
    // adjustIntensity() now QUEUES the change (thread-safe vs the timer thread);
    // the timer thread applies it via applyPendingIntensity() in write().
    runner.adjustIntensity(0.5, m_track);
    runner.applyPendingIntensity();
    QCOMPARE(runner.m_intensityMap[m_track->id()], 0.5);
}

void ShowRunner_Test::stopRunner()
{
    ShowRunner runner(m_doc, m_show->id());
    runner.m_elapsedTime = 500;
    runner.m_runningQueue.append(QPair<Function*,quint32>(m_scene,1000));
    runner.stop();
    QCOMPARE(runner.m_elapsedTime, quint32(0));
    QCOMPARE(runner.m_runningQueue.count(), 0);
}

void ShowRunner_Test::timecodeFollow()
{
    ShowRunner runner(m_doc, m_show->id());

    // Off by default.
    QCOMPARE(runner.m_timecodeFollow, false);

    runner.setTimecodeFollow(true);
    QCOMPARE(runner.m_timecodeFollow, true);
    QCOMPARE(runner.m_externalTimeSet, false);

    runner.setExternalTime(5000);
    QCOMPARE(runner.m_externalTime, quint32(5000));
    QCOMPARE(runner.m_externalTimeSet, true);

    // Seek past the only function (start 0, dur 1000): it is skipped so the
    // start phase would not restart it.
    runner.seekTo(5000);
    QCOMPARE(runner.m_elapsedTime, quint32(5000));
    QCOMPARE(runner.m_currentTimeFunctionIndex, runner.m_timeFunctions.count());

    // Seek into the middle of the function: it stays active (index 0).
    runner.seekTo(500);
    QCOMPARE(runner.m_elapsedTime, quint32(500));
    QCOMPARE(runner.m_currentTimeFunctionIndex, 0);

    // Disabling follow clears the external-time latch.
    runner.setTimecodeFollow(false);
    QCOMPARE(runner.m_externalTimeSet, false);
}

// Drives the actual write()-based timecode chase → freeze → thaw (the MTC drive
// that was previously only exercised end-to-end on a rig).
void ShowRunner_Test::timecodeDriveAndFreeze()
{
    ShowRunner runner(m_doc, m_show->id());
    runner.setTimecodeFollow(true);
    MasterTimer *mt = m_doc->masterTimer();
    QList<Universe*> unis = m_doc->inputOutputMap()->universes();

    // Fresh code + a tick: the clock resyncs toward it and we are NOT holding.
    runner.setExternalTime(400);
    runner.write(mt, unis);
    QVERIFY(runner.m_elapsedTime > 0);       // chasing the external position
    QCOMPARE(runner.m_tcHolding, false);

    // Keep feeding fresh code: stays live.
    for (int i = 0; i < 5; i++) { runner.setExternalTime(400 + i * 20); runner.write(mt, unis); }
    QCOMPARE(runner.m_tcHolding, false);

    // Stop feeding (transport stops): after SHOW_TC_HOLD_MS of silence it FREEZES.
    int guard = 0;
    while (runner.m_tcHolding == false && guard++ < 1000)
        runner.write(mt, unis);
    QCOMPARE(runner.m_tcHolding, true);      // held on TC-stop

    // Fresh code again thaws it (resume chasing).
    runner.setExternalTime(600);
    runner.write(mt, unis);
    QCOMPARE(runner.m_tcHolding, false);

    runner.stop();
}

/****************************************************************************
 * Track flags at playback (docs/features/shows.md, "A track's flags")
 ****************************************************************************/

namespace
{
/* A show of its own, on a Doc of its own: four dimmers at 0..3 (HTP) and a
   mover's pan at 10 (LTP), so what each track plays reads straight off the
   universe. Ticked by hand: no wall clock anywhere. */
struct Rig
{
    Doc *doc = nullptr;
    Show *show = nullptr;
    QList<quint32> dims;
    quint32 pan = Fixture::invalidId();

    explicit Rig(QObject *parent)
    {
        doc = new Doc(parent);
        for (int i = 0; i < 4; ++i)
        {
            Fixture *fx = new Fixture(doc);
            fx->setChannels(1);
            fx->setUniverse(0);
            fx->setAddress(quint32(i));
            doc->addFixture(fx);
            dims << fx->id();
        }
        QLCFixtureDef *def = new QLCFixtureDef();
        def->setManufacturer("Test");
        def->setModel("Pan only");
        QLCFixtureMode *mode = new QLCFixtureMode(def);
        mode->setName("1ch");
        QLCChannel *ch = new QLCChannel();
        ch->setName("Pan");
        ch->setGroup(QLCChannel::Pan);
        ch->setControlByte(QLCChannel::MSB);
        def->addChannel(ch);
        mode->insertChannel(ch, 0);
        def->addMode(mode);
        Fixture *mover = new Fixture(doc);
        mover->setFixtureDefinition(def, mode);
        mover->setUniverse(0);
        mover->setAddress(10);
        doc->addFixture(mover);
        pan = mover->id();

        show = new Show(doc);
        doc->addFunction(show);
    }

    ~Rig()
    {
        if (show->isRunning())
            show->stop(FunctionParent::master());
        foreach (Function *f, doc->functions())
            if (f->isRunning())
                f->stop(FunctionParent::master());
        tick(5);
        delete doc;
    }

    /** A scene putting @a value on channel 0 of @a fixture. */
    Scene *scene(quint32 fixture, uchar value)
    {
        Scene *s = new Scene(doc);
        s->setValue(fixture, 0, value);
        doc->addFunction(s);
        return s;
    }

    /** A chase of one scene a dimmer, each at 200, held this long (ms) */
    Chaser *chase(const QList<uint> &times, uint fadeIn = 0)
    {
        Chaser *c = new Chaser(doc);
        c->setDurationMode(Chaser::PerStep);
        c->setFadeInMode(Chaser::PerStep);
        c->setFadeOutMode(Chaser::PerStep);
        for (int i = 0; i < times.size(); ++i)
            c->addStep(ChaserStep(scene(dims[i], 200)->id(), fadeIn, times.at(i) > fadeIn ? times.at(i) - fadeIn : 0, 0));
        doc->addFunction(c);
        return c;
    }

    /** The four dimmers */
    QList<int> levels() { return { at(0), at(1), at(2), at(3) }; }

    /** A new track, playing @a s from @a start for @a duration ms. */
    Track *track(Function *s, quint32 start, quint32 duration)
    {
        Track *t = new Track(s->type() == Function::SceneType ? s->id() : Function::invalidId(), show);
        show->addTrack(t);
        item(t, s, start, duration);
        return t;
    }

    void item(Track *t, Function *s, quint32 start, quint32 duration)
    {
        ShowFunction *sf = new ShowFunction(show->getLatestShowFunctionId());
        sf->setFunctionID(s->id());
        sf->setStartTime(start);
        sf->setDuration(duration);
        t->addShowFunction(sf);
    }

    void tick(int n)
    {
        for (int i = 0; i < n; ++i)
        {
            doc->masterTimer()->timerTick();
            QList<Universe *> ua = doc->inputOutputMap()->claimUniverses();
            ua.first()->processFaders();
            doc->inputOutputMap()->releaseUniverses(false);
        }
    }

    /** Ticks until the show has played @a ms (it starts on the first). */
    void playTo(quint32 ms)
    {
        tick(int(ms / MasterTimer::tick()) + 1);
    }

    int at(int address)
    {
        QList<Universe *> ua = doc->inputOutputMap()->claimUniverses();
        const int v = uchar(ua.first()->preGMValues().at(address));
        doc->inputOutputMap()->releaseUniverses(false);
        return v;
    }

    void start()
    {
        show->start(doc->masterTimer(), FunctionParent::master());
    }

    /** The test output plugin on universe 1: what goes out on the wire. */
    IOPluginStub *patchStub()
    {
        QDir dir(QStringLiteral("../iopluginstub"));
        dir.setFilter(QDir::Files);
        dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
        doc->ioPluginCache()->load(dir);
        if (doc->ioPluginCache()->plugins().isEmpty())
            return nullptr;
        IOPluginStub *stub = static_cast<IOPluginStub *>(doc->ioPluginCache()->plugins().at(0));
        if (!doc->inputOutputMap()->setOutputPatch(0, stub->name(), QString(), 0))
            return nullptr;
        return stub;
    }
};
}

void ShowRunner_Test::aSoloTrackPlaysAndTheOthersOnlyIfSoloSafe()
{
    Rig rig(this);
    Track *solo = rig.track(rig.scene(rig.dims[0], 200), 0, 2000);
    Track *other = rig.track(rig.scene(rig.dims[1], 150), 0, 2000);
    Track *safe = rig.track(rig.scene(rig.dims[2], 100), 0, 2000);
    solo->setSolo(true);
    safe->setSoloSafe(true);
    QVERIFY(!other->isSolo() && !other->isSoloSafe());

    rig.start();
    rig.playTo(200);
    QCOMPARE(rig.at(0), 200);                   // soloed: plays
    QCOMPARE(rig.at(1), 0);                     // not soloed: silent
    QCOMPARE(rig.at(2), 100);                   // solo-safe: plays anyway

    // Solo off mid-run: the other track comes in where the show is.
    solo->setSolo(false);
    rig.tick(3);
    QCOMPARE(rig.at(0), 200);
    QCOMPARE(rig.at(1), 150);
    QCOMPARE(rig.at(2), 100);
}

void ShowRunner_Test::videoTrackMuteCutsSoundAndDisableStopsIt()
{
    Rig rig(this);
    Video *video = new Video(rig.doc);
    rig.doc->addFunction(video);
    Track *vt = new Track(Function::invalidId(), rig.show);
    rig.show->addTrack(vt);
    ShowFunction *sf = new ShowFunction(rig.show->getLatestShowFunctionId());
    sf->setFunctionID(video->id());
    sf->setStartTime(0);
    sf->setDuration(5000);
    vt->addShowFunction(sf);
    Track *light = rig.track(rig.scene(rig.dims[0], 200), 0, 5000);

    rig.start();
    rig.playTo(200);
    QVERIFY(video->isRunning());
    QVERIFY(!video->isSoundMuted());
    QCOMPARE(rig.at(0), 200);

    // Muted mid-run: the video keeps going with the show, its sound cut;
    // the lighting track stops as it always has.
    vt->setMute(true);
    light->setMute(true);
    rig.tick(3);
    QVERIFY(video->isRunning());
    QVERIFY(video->isSoundMuted());
    QCOMPARE(rig.at(0), 0);
    const quint32 before = video->elapsed();
    rig.playTo(400);
    QVERIFY(video->elapsed() >= before + 400);

    // Unmuted: heard again, never restarted (its elapsed carries on).
    const quint32 kept = video->elapsed();
    vt->setMute(false);
    rig.tick(2);
    QVERIFY(video->isRunning());
    QVERIFY(!video->isSoundMuted());
    QVERIFY(video->elapsed() >= kept);

    // Another track soloed: the video's sound is cut, the picture runs.
    light->setMute(false);
    light->setSolo(true);
    rig.tick(2);
    QVERIFY(video->isRunning());
    QVERIFY(video->isSoundMuted());
    QCOMPARE(rig.at(0), 200);
    light->setSolo(false);
    rig.tick(2);
    QVERIFY(!video->isSoundMuted());

    // Disabled: it stops. Enabled again: it starts where the show is.
    vt->setDisabled(true);
    rig.tick(3);
    QVERIFY(!video->isRunning());
    const quint32 at = video->elapsed();
    Q_UNUSED(at)
    rig.playTo(200);
    vt->setDisabled(false);
    rig.tick(3);
    QVERIFY(video->isRunning());
    QVERIFY(video->elapsed() >= 500);            // not from the top

    // Muted before the show starts: plays from the start with no sound;
    // stopping the show lets go of the mute (a standalone run is heard).
    rig.show->stop(FunctionParent::master());
    rig.tick(3);
    QVERIFY(!video->isRunning());
    QVERIFY(!video->isSoundMuted());
    vt->setMute(true);
    rig.start();
    rig.playTo(100);
    QVERIFY(video->isRunning());
    QVERIFY(video->isSoundMuted());
    rig.show->stop(FunctionParent::master());
    rig.tick(3);
    QVERIFY(!video->isSoundMuted());

    // Disabled before the show starts: never started.
    vt->setMute(false);
    vt->setDisabled(true);
    rig.start();
    rig.playTo(200);
    QVERIFY(!video->isRunning());
}

void ShowRunner_Test::aDisabledTrackPlaysNothingAndIsSaved()
{
    Rig rig(this);
    Track *off = rig.track(rig.scene(rig.dims[0], 200), 0, 2000);
    Track *on = rig.track(rig.scene(rig.dims[1], 150), 0, 2000);
    QVERIFY(!off->isDisabled());
    off->setDisabled(true);
    off->setSoloSafe(true);                      // solo-safe doesn't bring it back
    rig.start();
    rig.playTo(200);
    QCOMPARE(rig.at(0), 0);
    QCOMPARE(rig.at(1), 150);
    Q_UNUSED(on)

    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly | QIODevice::Text);
    QXmlStreamWriter xmlWriter(&buffer);
    QVERIFY(off->saveXML(&xmlWriter));
    xmlWriter.setDevice(NULL);
    buffer.close();
    QVERIFY(buffer.data().contains("Disabled=\"1\""));

    buffer.open(QIODevice::ReadOnly | QIODevice::Text);
    QXmlStreamReader xmlReader(&buffer);
    xmlReader.readNextStartElement();
    Track loaded(Function::invalidId(), rig.show);
    QVERIFY(loaded.loadXML(xmlReader));
    QVERIFY(loaded.isDisabled());

    // Not saved when off (shows from before it read the same).
    QBuffer plain;
    plain.open(QIODevice::WriteOnly | QIODevice::Text);
    QXmlStreamWriter w2(&plain);
    QVERIFY(on->saveXML(&w2));
    QVERIFY(!plain.data().contains("Disabled"));
}

void ShowRunner_Test::holdLastKeepsTheLookThroughAGap()
{
    Rig rig(this);
    rig.doc->setMode(Doc::Operate);             // the hold is a show-time thing
    QVERIFY(rig.doc->lastLookEnabled());
    Track *held = rig.track(rig.scene(rig.dims[0], 200), 0, 400);
    rig.item(held, rig.scene(rig.dims[0], 60), 1200, 400);
    held->setHoldLast(true);
    rig.track(rig.scene(rig.dims[1], 180), 0, 400);     // a plain track
    rig.track(rig.scene(rig.dims[2], 90), 0, 2000);      // keeps the show running

    rig.start();
    rig.playTo(200);
    QCOMPARE(rig.at(0), 200);
    QCOMPARE(rig.at(1), 180);

    // In the gap (400..1200): the hold-last track's look stays up, the
    // other track's goes dark.
    rig.playTo(400);                            // to 800
    QVERIFY(rig.doc->lastLook()->isActive());   // its look was captured
    QCOMPARE(rig.at(1), 0);
    QCOMPARE(rig.at(0), 200);

    // Its next item takes the fixture back.
    rig.playTo(600);                            // to 1400
    QCOMPARE(rig.at(0), 60);
    rig.doc->setMode(Doc::Design);
}

void ShowRunner_Test::anOverrideTrackWinsAndABackgroundTrackYields()
{
    // Control: two Normal tracks -- the later item wins (LTP), which is what
    // the Override below has to beat.
    {
        Rig rig(this);
        rig.track(rig.scene(rig.pan, 100), 0, 2000);
        rig.track(rig.scene(rig.pan, 200), 200, 1800);
        rig.start();
        rig.playTo(100);
        QCOMPARE(rig.at(10), 100);
        rig.playTo(300);
        QCOMPARE(rig.at(10), 200);
    }
    // Override, started first, still wins over a Normal item that starts later.
    {
        Rig rig(this);
        Track *over = rig.track(rig.scene(rig.pan, 100), 0, 2000);
        over->setPriority(Track::Override);
        rig.track(rig.scene(rig.pan, 200), 200, 1800);
        rig.start();
        rig.playTo(400);
        QCOMPARE(rig.at(10), 100);
    }
    // Background, started later, yields to the Normal item already up.
    {
        Rig rig(this);
        rig.track(rig.scene(rig.pan, 200), 0, 2000);
        Track *back = rig.track(rig.scene(rig.pan, 50), 200, 1800);
        back->setPriority(Track::Background);
        rig.start();
        rig.playTo(400);
        QCOMPARE(rig.at(10), 200);
    }
    // "Override (this track wins)" -- on an intensity channel too, even at a
    // lower level than the Normal track's.
    {
        Rig rig(this);
        Track *over = rig.track(rig.scene(rig.dims[0], 100), 0, 2000);
        over->setPriority(Track::Override);
        rig.track(rig.scene(rig.dims[0], 200), 0, 2000);
        rig.start();
        rig.playTo(200);
        QCOMPARE(rig.at(0), 100);
    }
}

void ShowRunner_Test::anOverrideTrackPullsADimmerBelowANormalTrack()
{
    Rig rig(this);
    // The Normal track at full, added (and so started) after the Override one.
    Track *over = rig.track(rig.scene(rig.dims[0], 60), 0, 2000);
    over->setPriority(Track::Override);
    rig.track(rig.scene(rig.dims[0], 255), 0, 2000);
    rig.track(rig.scene(rig.dims[1], 255), 0, 2000);    // a channel it doesn't touch
    rig.start();
    rig.playTo(200);
    QCOMPARE(rig.at(0), 60);
    QCOMPARE(rig.at(1), 255);

    // Its intensity submaster scales it below that, still winning.
    rig.show->setTrackIntensity(over->id(), 0.5);
    rig.tick(3);
    QVERIFY2(qAbs(rig.at(0) - 30) <= 1, qPrintable(QString("half of 60 is %1").arg(rig.at(0))));

    // The Grand Master still applies to it.
    rig.show->setTrackIntensity(over->id(), 1.0);
    rig.doc->inputOutputMap()->setGrandMasterValue(127);
    rig.tick(3);
    QCOMPARE(rig.at(0), 60);
    {
        QList<Universe *> ua = rig.doc->inputOutputMap()->claimUniverses();
        const int post = uchar(ua.first()->postGMValues()->at(0));
        rig.doc->inputOutputMap()->releaseUniverses(false);
        QVERIFY2(qAbs(post - 30) <= 1, qPrintable(QString("60 at half GM is %1").arg(post)));
    }
    rig.doc->inputOutputMap()->setGrandMasterValue(255);
}

void ShowRunner_Test::aParkBeatsAnOverrideTrack()
{
    Rig rig(this);
    Track *over = rig.track(rig.scene(rig.dims[0], 60), 0, 2000);
    over->setPriority(Track::Override);
    rig.track(rig.scene(rig.dims[0], 255), 0, 2000);
    rig.start();
    rig.playTo(200);
    QCOMPARE(rig.at(0), 60);

    {
        ParkEffect park(rig.doc);
        park.parkFixture(rig.dims[0], { { 0, 150 } });
        rig.tick(2);
        QCOMPARE(rig.at(0), 150);           // parked: over the Override track
        park.unparkFixture(rig.dims[0]);
        rig.tick(2);
        QCOMPARE(rig.at(0), 60);            // unparked: the Override track again
    }
}

void ShowRunner_Test::theNormalTrackReturnsWhenTheOverrideItemEnds()
{
    Rig rig(this);
    Track *over = rig.track(rig.scene(rig.dims[0], 60), 0, 600);
    over->setPriority(Track::Override);
    rig.track(rig.scene(rig.dims[0], 200), 0, 2000);
    Track *back = rig.track(rig.scene(rig.dims[1], 220), 0, 2000);
    back->setPriority(Track::Background);
    Track *overBack = rig.track(rig.scene(rig.dims[1], 40), 0, 600);
    overBack->setPriority(Track::Override);
    rig.start();
    rig.playTo(300);
    QCOMPARE(rig.at(0), 60);                // the Override item, over Normal
    QCOMPARE(rig.at(1), 40);                // ...and over Background

    rig.playTo(600);                        // past the Override items' end
    QCOMPARE(rig.at(0), 200);               // the Normal track's level is back
    QCOMPARE(rig.at(1), 220);               // and the Background's

    // The show stopped with an Override track running: nothing is left over.
    Rig rig2(this);
    Track *o2 = rig2.track(rig2.scene(rig2.dims[0], 60), 0, 2000);
    o2->setPriority(Track::Override);
    Scene *normal = rig2.scene(rig2.dims[0], 200);
    rig2.start();
    rig2.playTo(200);
    QCOMPARE(rig2.at(0), 60);
    rig2.show->stop(FunctionParent::master());
    normal->start(rig2.doc->masterTimer(), FunctionParent::master());
    rig2.tick(5);
    QCOMPARE(rig2.at(0), 200);              // a plain cue: no Override stuck to it
    QCOMPARE(normal->fadePriority(), int(Universe::Auto));
}

/* An Override track is the show's own top layer: Blackout still takes it
   out (it is not exempt, and not past the Grand Master either). */
void ShowRunner_Test::blackoutTakesAnOverrideTrackOut()
{
    Rig rig(this);
    IOPluginStub *stub = rig.patchStub();
    QVERIFY(stub != nullptr);
    Track *over = rig.track(rig.scene(rig.dims[0], 60), 0, 2000);
    over->setPriority(Track::Override);
    rig.track(rig.scene(rig.dims[0], 255), 0, 2000);
    rig.start();
    rig.playTo(200);
    QCOMPARE(rig.at(0), 60);
    QCOMPARE(int(uchar(stub->m_universe.at(0))), 60);

    rig.doc->inputOutputMap()->setBlackout(true);
    rig.tick(2);
    QCOMPARE(rig.at(0), 60);                // still played...
    QCOMPARE(int(uchar(stub->m_universe.at(0))), 0);     // ...but not sent
    rig.doc->inputOutputMap()->setBlackout(false);
    rig.tick(2);
    QCOMPARE(int(uchar(stub->m_universe.at(0))), 60);
}

/* "Override (this track wins)": over a cue at full that runs outside the
   show -- started before the show or while it plays -- on an intensity
   channel, at a lower level. The show stopped, the cue has it again. */
void ShowRunner_Test::anOverrideTrackBeatsACueOutsideTheShow()
{
    for (bool cueFirst : { true, false })
    {
        Rig rig(this);
        Scene *cue = rig.scene(rig.dims[0], 255);
        Track *over = rig.track(rig.scene(rig.dims[0], 60), 0, 2000);
        over->setPriority(Track::Override);
        if (cueFirst)
        {
            cue->start(rig.doc->masterTimer(), FunctionParent::master());
            rig.tick(3);
            QCOMPARE(rig.at(0), 255);
        }
        rig.start();
        rig.playTo(200);
        if (!cueFirst)
        {
            cue->start(rig.doc->masterTimer(), FunctionParent::master());
            rig.tick(3);
        }
        QVERIFY(cue->isRunning());
        QCOMPARE(rig.at(0), 60);

        rig.show->stop(FunctionParent::master());
        rig.tick(4);
        QCOMPARE(rig.at(0), 255);
    }
}

/* Highlight and a Flash are over everything that runs, the show's Override
   tracks too; let go, the track has the light again. */
void ShowRunner_Test::highlightAndFlashBeatAnOverrideTrack()
{
    Rig rig(this);
    Track *over = rig.track(rig.scene(rig.dims[0], 60), 0, 4000);
    over->setPriority(Track::Override);
    rig.track(rig.scene(rig.dims[0], 255), 0, 4000);
    rig.start();
    rig.playTo(200);
    QCOMPARE(rig.at(0), 60);

    {
        HighlightEffect highlight(rig.doc);
        highlight.setFixtures({ rig.dims[0] });
        rig.tick(2);
        QCOMPARE(rig.at(0), 255);
        highlight.setFixtures({});
        rig.tick(2);
        QCOMPARE(rig.at(0), 60);
    }
    {
        // Long enough never to end by the clock here: let go by going away.
        ProgrammerFlasher flash(rig.doc);
        flash.flashFixture(rig.dims[0], 600000);
        rig.tick(2);
        QCOMPARE(rig.at(0), 255);           // the track's 60 is dim: flashed up
    }
    rig.tick(2);
    QCOMPARE(rig.at(0), 60);
}

void ShowRunner_Test::aTrackAtHalfIntensityPlaysAtHalf()
{
    Rig rig(this);
    Track *half = rig.track(rig.scene(rig.dims[0], 200), 0, 2000);
    rig.track(rig.scene(rig.dims[1], 200), 0, 2000);
    rig.show->setTrackIntensity(half->id(), 0.5);   // the track header's fader
    QCOMPARE(half->intensity(), 0.5);

    rig.start();
    rig.playTo(200);
    QCOMPARE(rig.at(1), 200);                   // the other track: untouched
    QVERIFY2(qAbs(rig.at(0) - 100) <= 2, qPrintable(QString("half of 200 is %1").arg(rig.at(0))));

    // Moved while it plays: the submaster scales it at once.
    rig.show->setTrackIntensity(half->id(), 0.25);
    rig.tick(3);
    QVERIFY2(qAbs(rig.at(0) - 50) <= 2, qPrintable(QString("a quarter of 200 is %1").arg(rig.at(0))));
    rig.show->setTrackIntensity(half->id(), 0.5);
    rig.tick(3);
    QVERIFY2(qAbs(rig.at(0) - 100) <= 2, qPrintable(QString("half of 200 is %1").arg(rig.at(0))));
    QCOMPARE(rig.at(1), 200);
}

void ShowRunner_Test::theTrackFaderAndItsAttributeAreOneValue()
{
    Rig rig(this);
    Track *a = rig.track(rig.scene(rig.dims[0], 200), 0, 2000);
    Track *b = rig.track(rig.scene(rig.dims[1], 200), 0, 2000);
    const int ia = rig.show->tracks().indexOf(a);
    const int ib = rig.show->tracks().indexOf(b);

    // The fader moves the attribute...
    rig.show->setTrackIntensity(a->id(), 0.5);
    QCOMPARE(rig.show->getAttributeValue(ia), 0.5);
    // ...and the attribute moves the fader; the last one set wins.
    rig.show->adjustAttribute(0.25, ia);
    QCOMPARE(a->intensity(), 0.25);
    rig.show->setTrackIntensity(b->id(), 0.75);
    rig.show->adjustAttribute(0.5, ib);
    QCOMPARE(b->intensity(), 0.5);

    rig.start();
    rig.playTo(200);
    QVERIFY2(qAbs(rig.at(0) - 50) <= 2, qPrintable(QString("a quarter of 200 is %1").arg(rig.at(0))));
    QVERIFY2(qAbs(rig.at(1) - 100) <= 2, qPrintable(QString("half of 200 is %1").arg(rig.at(1))));
}

void ShowRunner_Test::aTrackIntensityIsSavedAndPlaysAfterLoad()
{
    Rig rig(this);
    Track *half = rig.track(rig.scene(rig.dims[0], 200), 0, 2000);
    rig.show->setTrackIntensity(half->id(), 0.5);

    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly | QIODevice::Text);
    QXmlStreamWriter xmlWriter(&buffer);
    QVERIFY(rig.show->saveXML(&xmlWriter));
    xmlWriter.setDevice(NULL);
    buffer.close();

    // Loaded into a fresh show on the same rig (the scene is still there).
    buffer.open(QIODevice::ReadOnly | QIODevice::Text);
    QXmlStreamReader xmlReader(&buffer);
    xmlReader.readNextStartElement();
    Show *loaded = new Show(rig.doc);
    QVERIFY(loaded->loadXML(xmlReader));
    rig.doc->deleteFunction(rig.show->id());
    rig.show = loaded;
    rig.doc->addFunction(loaded);

    QCOMPARE(loaded->tracks().count(), 1);
    Track *t = loaded->tracks().first();
    QCOMPARE(t->intensity(), 0.5);
    QCOMPARE(loaded->getAttributeValue(0), 0.5);

    rig.start();
    rig.playTo(200);
    QVERIFY2(qAbs(rig.at(0) - 100) <= 2, qPrintable(QString("half of 200 is %1").arg(rig.at(0))));
}

void ShowRunner_Test::theShowStopsAtItsConfiguredEnd()
{
    Rig rig(this);
    rig.doc->setMode(Doc::Operate);             // parking is the last look
    Scene *s = rig.scene(rig.dims[0], 200);
    rig.track(s, 0, 3000);                      // authored past the end
    Scene *late = rig.scene(rig.dims[1], 150);
    rig.track(late, 800, 1000);                 // starts after the end: never
    rig.show->setConfiguredDuration(600);
    QSignalSpy finished(rig.show, SIGNAL(showFinished()));

    rig.start();
    rig.playTo(500);
    QVERIFY(rig.show->isRunning());
    QCOMPARE(rig.at(0), 200);
    QCOMPARE(finished.count(), 0);

    rig.playTo(300);                            // to 800, past the end
    QCOMPARE(finished.count(), 1);
    QVERIFY(!rig.show->isRunning());
    QVERIFY(!s->isRunning());
    QVERIFY(!late->isRunning());                // clamped: never started
    QCOMPARE(rig.at(1), 0);
    QVERIFY(rig.doc->lastLook()->isActive());   // parked: the look is held...
    QCOMPARE(rig.at(0), 200);                   // ...and stays up
    rig.doc->setMode(Doc::Design);
}

void ShowRunner_Test::aStopHereMarkerStopsTheShowOnIt()
{
    Rig rig(this);
    Scene *s = rig.scene(rig.dims[0], 200);
    rig.track(s, 0, 3000);
    rig.show->setMarker(500, 1500, QStringLiteral("Break"));
    rig.show->setMarker(2000, 2500, QStringLiteral("Plain"));     // not a stop
    rig.show->setMarkerStopHere(500, true);
    QSignalSpy here(rig.show, SIGNAL(stoppedHere(quint32)));
    QSignalSpy finished(rig.show, SIGNAL(showFinished()));

    rig.start();
    rig.playTo(400);
    QVERIFY(rig.show->isRunning());
    QCOMPARE(here.count(), 0);
    // Within the next tick: stopped, its clock on the marker, not past it.
    QList<quint32> seen;
    QObject::connect(rig.show, &Show::timeChanged, rig.show, [&seen](quint32 t) { seen << t; },
                     Qt::DirectConnection);
    rig.playTo(200);
    QCOMPARE(here.count(), 1);
    QCOMPARE(here.first().first().toUInt(), quint32(500));
    QCOMPARE(finished.count(), 0);                  // a stop, not the end
    QVERIFY(!rig.show->isRunning());
    QVERIFY(!seen.isEmpty());
    for (quint32 t : seen)
        QVERIFY2(t <= 500, qPrintable(QString::number(t)));
    QCOMPARE(seen.last(), quint32(500));

    // Started again on the marker (Play from the playhead), it plays on.
    rig.show->start(rig.doc->masterTimer(), FunctionParent::master(), 500);
    rig.playTo(400);
    QVERIFY(rig.show->isRunning());
    QCOMPARE(here.count(), 1);
    QVERIFY(rig.show->runningTime() > 500);
    rig.show->stop(FunctionParent::master());
    rig.tick(2);

    // Inside a running cycle the cycle wins: it loops over the marker.
    rig.show->setCycle(true, 300, 800);
    rig.start();
    rig.playTo(2000);
    QVERIFY(rig.show->isRunning());
    QCOMPARE(here.count(), 1);
    rig.show->setCycle(false, 300, 800);
    rig.show->stop(FunctionParent::master());
    rig.tick(2);
}

void ShowRunner_Test::clipsDeletedAsItPlays()
{
    Rig rig(this);
    rig.doc->setLastLookEnabled(false);
    Track *t = rig.track(rig.scene(rig.dims[0], 200), 0, 400);
    rig.item(t, rig.scene(rig.dims[1], 200), 400, 400);
    rig.item(t, rig.scene(rig.dims[2], 200), 800, 400);
    Track *other = rig.track(rig.scene(rig.dims[3], 200), 600, 1000);
    rig.start();
    rig.playTo(200);
    QCOMPARE(rig.levels(), (QList<int> { 200, 0, 0, 0 }));

    /* The one that plays, the one after it and the other track go. The run
       had them in its list: it read them there after they were deleted. */
    QVERIFY(t->removeShowFunction(t->showFunctions().at(1)));
    QVERIFY(t->removeShowFunction(t->showFunctions().at(0)));
    QVERIFY(rig.show->removeTrack(other->id()));
    QCOMPARE(rig.show->m_runner->m_timeFunctions, t->showFunctions());
    rig.tick(100 / MasterTimer::tick());
    QCOMPARE(rig.levels(), (QList<int> { 200, 0, 0, 0 }));      // to its end
    rig.tick(300 / MasterTimer::tick());
    QCOMPARE(rig.levels(), (QList<int> { 0, 0, 0, 0 }));
    rig.tick(300 / MasterTimer::tick());
    QCOMPARE(rig.levels(), (QList<int> { 0, 0, 200, 0 }));      // at its own time
}

void ShowRunner_Test::aLookDeletedAsItsClipPlays()
{
    struct Peek : public QObject
    {
        static int listeners(const Doc *doc)
        {
            return (doc->*(&Peek::receivers))(SIGNAL(functionRemoved(quint32)));
        }
    };
    Rig rig(this);
    rig.doc->setLastLookEnabled(false);
    Scene *look = rig.scene(rig.dims[0], 200);
    rig.track(look, 0, 1000);
    rig.track(rig.scene(rig.dims[1], 200), 0, 1000);
    const int before = Peek::listeners(rig.doc);
    rig.start();
    rig.playTo(200);
    QCOMPARE(rig.levels(), (QList<int> { 200, 200, 0, 0 }));
    /* One more here was the run's own, called on this thread while the
       timer's deleted the run: freed memory, once in a long while. */
    QCOMPARE(Peek::listeners(rig.doc), before);

    ShowRunner *run = rig.show->m_runner;
    QCOMPARE(run->m_runningQueue.count(), 2);
    QVERIFY(rig.doc->deleteFunction(look->id()));
    rig.tick(2);
    QCOMPARE(rig.show->m_runner, run);
    QCOMPARE(run->m_runningQueue.count(), 1);
    QCOMPARE(rig.levels(), (QList<int> { 0, 200, 0, 0 }));
}

QTEST_GUILESS_MAIN(ShowRunner_Test)

void ShowRunner_Test::aChaseOnATrackFollowsTheShowsClock()
{
    const QList<int> one { 200, 0, 0, 0 }, two { 0, 200, 0, 0 }, three { 0, 0, 200, 0 };
    Rig rig(this);
    Chaser *c = rig.chase({ 400, 0, 1000 });    // the second has no time: 3 s
    rig.track(c, 200, 6000);
    rig.start();
    rig.playTo(100);
    QCOMPARE(rig.levels(), (QList<int> { 0, 0, 0, 0 }));
    rig.tick(150 / MasterTimer::tick());        // 250 ms: its first cue
    QCOMPARE(rig.levels(), one);
    rig.tick(300 / MasterTimer::tick());        // 550
    QCOMPARE(rig.levels(), one);
    rig.tick(150 / MasterTimer::tick());        // 700: past 200 + 400
    QCOMPARE(rig.levels(), two);
    rig.tick(2700 / MasterTimer::tick());       // 3400: still inside its 3 s
    QCOMPARE(rig.levels(), two);
    rig.tick(400 / MasterTimer::tick());        // 3800
    QCOMPARE(rig.levels(), three);
    rig.tick(1800 / MasterTimer::tick());       // 5600: the last one holds to
    QCOMPARE(rig.levels(), three);              // the end of its block

    // Back on the timeline, as a timecode locate or a cycle does
    rig.show->seekRunning(300);
    rig.tick(4);
    QCOMPARE(rig.levels(), one);
    rig.tick(400 / MasterTimer::tick());
    QCOMPARE(rig.levels(), two);

    // Started from the middle: on the cue of that moment, the first never seen
    rig.show->stop(FunctionParent::master());
    rig.tick(3);
    QCOMPARE(rig.levels(), (QList<int> { 0, 0, 0, 0 }));
    rig.show->start(rig.doc->masterTimer(), FunctionParent::master(), 3800);
    for (int i = 0; i < 6; i++)
    {
        rig.tick(1);
        QCOMPARE(rig.at(0), 0);
        QCOMPARE(rig.at(1), 0);
    }
    QCOMPARE(rig.levels(), three);
}

void ShowRunner_Test::aChaseOnAHalfTrackStaysAtHalf()
{
    Rig rig(this);
    Track *half = rig.track(rig.chase({ 300, 300, 300 }), 0, 900);
    rig.show->setTrackIntensity(half->id(), 0.5);
    rig.start();
    rig.playTo(100);
    QCOMPARE(rig.levels(), (QList<int> { 100, 0, 0, 0 }));
    rig.tick(300 / MasterTimer::tick());
    QCOMPARE(rig.levels(), (QList<int> { 0, 100, 0, 0 }));
    rig.show->setTrackIntensity(half->id(), 0.25);
    rig.tick(3);
    QCOMPARE(rig.levels(), (QList<int> { 0, 50, 0, 0 }));
    rig.tick(300 / MasterTimer::tick());
    QCOMPARE(rig.levels(), (QList<int> { 0, 0, 50, 0 }));
}

void ShowRunner_Test::pauseStopsAFadeAndPlayCarriesOn()
{
    Rig rig(this);
    rig.track(rig.chase({ 1000, 1000 }, 800), 0, 2000);
    Scene *plain = rig.scene(rig.dims[3], 200);
    plain->setFadeInSpeed(800);
    rig.track(plain, 0, 2000);
    Scene *outside = rig.scene(rig.dims[2], 200);       // not the show's
    outside->setFadeInSpeed(800);
    rig.start();
    rig.playTo(400);
    outside->start(rig.doc->masterTimer(), FunctionParent::master());
    rig.show->setPause(true);
    rig.tick(2);
    const quint32 clock = rig.show->runningTime();
    const int chase = rig.at(0), scene = rig.at(3);
    QVERIFY2(chase > 60 && chase < 140, qPrintable(QString("half way: %1").arg(chase)));
    QVERIFY2(scene > 60 && scene < 140, qPrintable(QString("half way: %1").arg(scene)));
    rig.tick(1000 / MasterTimer::tick());
    QCOMPARE(rig.show->runningTime(), clock);
    QCOMPARE(rig.at(0), chase);
    QCOMPARE(rig.at(3), scene);
    QCOMPARE(rig.at(2), 200);                           // carried on

    rig.show->setPause(false);
    rig.tick(3);
    QVERIFY2(rig.at(0) >= chase && rig.at(0) < chase + 40, "the fade jumped when it carried on");
    QVERIFY2(rig.at(3) >= scene && rig.at(3) < scene + 40, "the fade jumped when it carried on");
    rig.tick(460 / MasterTimer::tick());
    QCOMPARE(rig.at(0), 200);
    QCOMPARE(rig.at(3), 200);
    QCOMPARE(rig.at(1), 0);                             // not yet: 1 s on the clock

    // Stopped while paused, then played: it isn't still paused
    rig.show->setPause(true);
    rig.tick(3);
    rig.show->stop(FunctionParent::master());
    rig.tick(3);
    QCOMPARE(rig.at(0), 0);
    rig.start();
    rig.playTo(900);
    QCOMPARE(rig.at(0), 200);
    QCOMPARE(rig.at(3), 200);
}

void ShowRunner_Test::aSuspendedTimelineLetsGoAndComesBackInPlace()
{
    Rig rig(this);
    rig.doc->setLastLookEnabled(false);
    rig.track(rig.chase({ 400, 400, 400 }), 0, 1200);
    rig.track(rig.scene(rig.dims[3], 150), 0, 600);     // over by the time it is back
    rig.start();
    rig.playTo(200);
    QCOMPARE(rig.levels(), (QList<int> { 200, 0, 0, 150 }));

    rig.show->setTimelineSuspended(true);
    rig.tick(3);
    QVERIFY(rig.show->isTimelineSuspended());
    QCOMPARE(rig.levels(), (QList<int> { 0, 0, 0, 0 }));
    // On its own clock it waits there...
    const quint32 clock = rig.show->runningTime();
    rig.tick(500 / MasterTimer::tick());
    QCOMPARE(rig.levels(), (QList<int> { 0, 0, 0, 0 }));
    QCOMPARE(rig.show->runningTime(), clock);
    rig.show->setTimelineSuspended(false);
    rig.tick(4);
    QCOMPARE(rig.levels(), (QList<int> { 200, 0, 0, 150 }));

    // ...on timecode the clock runs on, and it comes back where that is
    rig.show->setTimecodeFollow(true);
    rig.show->setTimelineSuspended(true);
    for (quint32 ms = rig.show->runningTime(); ms < 700; ms += MasterTimer::tick())
    {
        rig.show->setExternalTime(ms);
        rig.tick(1);
    }
    QCOMPARE(rig.levels(), (QList<int> { 0, 0, 0, 0 }));
    QVERIFY(rig.show->runningTime() > 650);
    rig.show->setTimelineSuspended(false);
    for (quint32 ms = 700; ms < 760; ms += MasterTimer::tick())
    {
        rig.show->setExternalTime(ms);
        rig.tick(1);
    }
    QCOMPARE(rig.levels(), (QList<int> { 0, 200, 0, 0 }));
}
