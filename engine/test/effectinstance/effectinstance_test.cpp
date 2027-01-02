/*
  Q Light Controller Plus - Unit test
  effectinstance_test.cpp

  Verifies that an Effect look drives ONLY its explicitly-assigned fixtures.
  Regression guard for the removed "no targets -> run on the whole rig"
  fallback, which could fire an always-on effect (e.g. Confetti) across an
  entire — possibly power-constrained — rig before any fixtures were chosen.

  Licensed under the Apache License, Version 2.0 (the "License");
*/

#include <QSet>
#include <QtTest>
#include <QScopeGuard>
#include <QElapsedTimer>
#include <QTemporaryDir>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QBuffer>
#include <QCryptographicHash>
#include <QImage>
#include <QSemaphore>
#include <QThread>
#include <cstdio>
#include <cstdlib>
#include <functional>
#if defined(Q_OS_UNIX)
#include <time.h>
#endif

#include "effectinstance_test.h"
#include "mirrorpairs.h"
#include "fadeshape.h"
#include "../common/stdprelude.h"
#define private public                  // MasterTimer::timerTick(), and the instance's insides
#define protected public                // Universe::processFaders()
#include "doc.h"
#include "fixture.h"
#include "fixturegroup.h"
#include "channelmodifier.h"
#include "scene.h"
#include "scenetransition.h"
#include "mastertimer.h"
#include "speedmasters.h"
#include "qlcpalette.h"
#include "effectruns.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "qlcchannel.h"
#include "qlcfixturehead.h"
#include "effectinstance.h"
#include "effectscriptrunner.h"
#include "qlccapability.h"
#include "fixturerest.h"
#include "effectscript.h"
#include "effectscriptcache.h"
#include "wledfixture.h"
#include "matriximage.h"
#include "universe.h"
#include "inputoutputmap.h"
#include "genericfader.h"
#include "fadechannel.h"
#include "programmercontroller.h"
#include "collection.h"
#include "showtreecontroller.h"
#undef protected
#undef private
#include "monitorproperties.h"
#include "righeads.h"
#include "qlcphysical.h"
#include "stagetarget.h"
#include "truss.h"
#include "scenery.h"
#include "aimsolver.h"
#include "followspotframing.h"
#include <tuple>
#include <QtMath>
#include <cmath>
#include <QVector2D>

void EffectInstance_Test::init()
{
    m_doc = new Doc(this);
    m_fixtureIds.clear();

    // Three plain fixtures, all placed in ONE group — the exact set the old
    // fallback would have blasted when a look had no targets.
    for (int i = 0; i < 3; i++)
    {
        Fixture *fx = new Fixture(m_doc);
        fx->setName(QString("Fix%1").arg(i));
        fx->setUniverse(0);
        fx->setAddress(i * 4);
        fx->setChannels(4);
        m_doc->addFixture(fx);
        m_fixtureIds << fx->id();
    }
    m_group = new FixtureGroup(m_doc);
    for (quint32 id : m_fixtureIds)
        m_group->assignFixture(id);
    m_doc->addFixtureGroup(m_group);

    // Scriptless Effect palette: with no script there is no fixtureType filter,
    // so effectiveFixtureIds() exercises the raw targeting logic directly.
    m_palette = new QLCPalette(QLCPalette::Effect, m_doc);
    m_doc->addPalette(m_palette);
}

void EffectInstance_Test::cleanup()
{
    delete m_doc;
    m_doc = nullptr;
}

void EffectInstance_Test::emptyLookDrivesNothing()
{
    Scene *scene = new Scene(m_doc);
    scene->setName("EmptyLook");
    m_doc->addFunction(scene);

    EffectInstance inst(m_doc, scene->id(), m_palette->id());

    // Precondition: the fixtures really exist and are grouped, so an empty
    // result below is the fallback being gone — not an empty rig.
    QCOMPARE(m_group->fixtureList().size(), 3);

    QVERIFY2(inst.effectiveFixtureIds().isEmpty(),
             "an Effect look with no targets must drive zero fixtures");
}

void EffectInstance_Test::groupTargetDrivesItsFixtures()
{
    Scene *scene = new Scene(m_doc);
    scene->setName("GroupLook");
    m_doc->addFunction(scene);
    scene->addFixtureGroup(m_group->id());

    EffectInstance inst(m_doc, scene->id(), m_palette->id());
    QCOMPARE(inst.effectiveFixtureIds().size(), 3);
}

/* "_beat" was the time since THIS effect started, modulo a beat: two effects
   started a third of a beat apart stayed a third of a beat apart for ever,
   and a tap never brought them together. Now both read the one beat clock. */
void EffectInstance_Test::effectsStartedApartAreOnTheSameBeat()
{
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixtureGroup(m_group->id());
    MasterTimer *mt = m_doc->masterTimer();
    mt->setBpm(120);                                // half a second a beat

    EffectInstance first(m_doc, scene->id(), m_palette->id());
    QTest::qWait(170);                              // a third of a beat
    EffectInstance second(m_doc, scene->id(), m_palette->id());

    const QJSValue a = first.buildInputsObject();
    const QJSValue b = second.buildInputsObject();
    const double beatA = a.property("_beat").toNumber(), beatB = b.property("_beat").toNumber();
    double gap = qAbs(beatA - beatB);
    gap = qMin(gap, 1.0 - gap);                     // across the wrap
    QVERIFY2(gap < 0.02, qPrintable(QString("_beat %1 vs %2").arg(beatA).arg(beatB)));
    QCOMPARE(a.property("_bpm").toNumber(), 120.0);
    QVERIFY(qAbs(a.property("_beatPos").toNumber() - b.property("_beatPos").toNumber()) < 0.02);

    // A tap puts the beat now, for both.
    mt->tap();
    const double after = first.buildInputsObject().property("_beat").toNumber();
    QVERIFY2(after < 0.03 || after > 0.97, qPrintable(QString::number(after)));
}

/* On a speed master an effect's _time counts the master's beats (so a speed of
   1 is a cycle a beat), follows its tempo and stops when it's paused; the
   look's master is used unless the effect names its own. */
void EffectInstance_Test::anEffectOnASpeedMasterCountsItsBeats()
{
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixtureGroup(m_group->id());
    SpeedMasters *sm = m_doc->speedMasters();
    sm->setBpm(0, 600);
    sm->setBpm(1, 60);

    // A real (if empty) script, so the instance is running -- a scriptless
    // one never starts its clock.
    QTemporaryDir dir;
    QFile js(dir.filePath("idle.js"));
    QVERIFY(js.open(QIODevice::WriteOnly));
    js.write("(function() { var e = {}; e.apiVersion = 1; e.name = 'Idle';"
             " e.tick = function(fixtures) { return []; }; return e; })()");
    js.close();
    m_palette->setScriptPath(js.fileName());

    EffectInstance inst(m_doc, scene->id(), m_palette->id());
    QVERIFY(inst.isValid());
    auto time = [&]() { return inst.buildInputsObject().property("_time").toNumber(); };
    /* The effect's time is the master's beat position. Read the master just
       before and just after it, so it is bracketed however long the machine
       stalls in between (CI's runners do: a fixed tolerance of a few
       milliseconds flaked). */
    auto onMaster = [&](int master) {
        const double before = sm->beatPosition(master);
        const double t = time();
        const double after = sm->beatPosition(master);
        return t >= before - 1e-6 && t <= after + 1e-6;
    };

    // Free: seconds since it started, as ever.
    QVERIFY(time() < 1.0);

    // On its look's master: that master's beats.
    scene->setSpeedMaster(SpeedMasters::Master1 + 1);
    QVERIFY(onMaster(1));
    QCOMPARE(inst.buildInputsObject().property("_bpm").toNumber(), 60.0);

    // Its own choice wins over the look's.
    m_palette->setEffectParamValue("__speedMaster", SpeedMasters::Master1);
    QVERIFY(onMaster(0));
    QCOMPARE(inst.buildInputsObject().property("_bpm").toNumber(), 600.0);

    // Paused: it stands still.
    sm->setPaused(0, true);
    const double frozen = time();
    QTest::qWait(60);
    QCOMPARE(time(), frozen);
    QCOMPARE(inst.buildInputsObject().property("_bpm").toNumber(), 0.0);
    m_palette->setEffectParamValue("__speedMaster", SpeedMasters::Inherit);
}

/* Own speed (Look editor, "Own speed: ×"): off a master, the effect's
   _time runs at its "__ownRate"; changing it never jumps the time. */
void EffectInstance_Test::ownSpeedScalesTheEffectsTime()
{
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixtureGroup(m_group->id());
    QTemporaryDir dir;
    QFile js(dir.filePath("idle.js"));
    QVERIFY(js.open(QIODevice::WriteOnly));
    js.write("(function() { var e = {}; e.apiVersion = 1; e.name = 'Idle';"
             " e.tick = function(fixtures) { return []; }; return e; })()");
    js.close();
    m_palette->setScriptPath(js.fileName());
    m_palette->setEffectParamValue("__speedMaster", SpeedMasters::Free);

    EffectInstance inst(m_doc, scene->id(), m_palette->id());
    QVERIFY(inst.isValid());
    auto time = [&]() { return inst.buildInputsObject().property("_time").toNumber(); };

    // ×4: four seconds of effect a second, bracketed by a wall clock.
    m_palette->setEffectParamValue("__ownRate", 4.0);
    const double t0 = time();
    QElapsedTimer wall;
    wall.start();
    QTest::qWait(120);
    const qint64 waited = wall.elapsed();
    const double t1 = time();
    QVERIFY2(t1 - t0 >= 4.0 * waited / 1000.0 * 0.99, qPrintable(QString::number(t1 - t0)));
    QVERIFY2(t1 - t0 <= 4.0 * (waited + 2000) / 1000.0, qPrintable(QString::number(t1 - t0)));

    // Back to ×1: no jump, it carries on from where it was.
    m_palette->setEffectParamValue("__ownRate", 1.0);
    const double t2 = time();
    QVERIFY(t2 >= t1);
    QVERIFY2(t2 - t1 < 0.5, qPrintable(QString::number(t2 - t1)));

    // On a master the master sets the pace: the rate is ignored.
    m_palette->setEffectParamValue("__ownRate", 8.0);
    m_palette->setEffectParamValue("__speedMaster", SpeedMasters::Master1);
    const double before = m_doc->speedMasters()->beatPosition(0);
    const double onMaster = time();
    QVERIFY(onMaster >= before - 1e-6 && onMaster <= m_doc->speedMasters()->beatPosition(0) + 1e-6);
    m_palette->setEffectParamValue("__speedMaster", SpeedMasters::Inherit);
    m_palette->setEffectParamValue("__ownRate", 1.0);
}

/* "One-shot for ANY effect": a loop effect told to run once, or a number of
   times, stops ticking at the end and holds its last frame or lets go. The
   script alternates its dimmer every tick, so a frozen frame shows. */
void EffectInstance_Test::anyEffectRunsOnceOrNTimesThenHoldsOrReleases()
{
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixtureGroup(m_group->id());
    QTemporaryDir dir;
    QFile js(dir.filePath("blink.js"));
    QVERIFY(js.open(QIODevice::WriteOnly));
    js.write("(function() { var e = {}; e.apiVersion = 1; e.name = 'Blink';"
             " e.tick = function(fixtures, inputs, palettes, params, state) {"
             "   state.n = (state.n || 0) + 1;"
             "   return fixtures.map(function() { return { dimmer: state.n % 2 ? 1.0 : 0.2 }; }); };"
             " return e; })()");
    js.close();
    m_palette->setScriptPath(js.fileName());
    m_palette->setEffectParamValue("__durationMs", 300);   // one run
    MasterTimer timer(m_doc);                              // playing: at full
    scene->start(&timer, FunctionParent::master());
    timer.timerTick();

    auto frame = [](EffectInstance &inst) {
        QList<int> v;
        for (const EffectInstance::DmxWrite &w : inst.dmxWrites())
            v << int(w.value);
        return v;
    };
    auto running = [&](EffectInstance &inst) {
        inst.runTick();
        const QList<int> a = frame(inst);
        inst.runTick();
        return !a.isEmpty() && a != frame(inst);
    };

    // Nothing said: it loops, past any length.
    {
        EffectInstance inst(m_doc, scene->id(), m_palette->id());
        QVERIFY(inst.isValid());
        QVERIFY(running(inst));
        QTest::qWait(400);
        QVERIFY(running(inst));
    }
    // Once, then Release: it lets go.
    m_palette->setEffectParamValue("__runs", 1);
    m_palette->setEffectParamValue("__atEnd", 1);
    {
        EffectInstance inst(m_doc, scene->id(), m_palette->id());
        QVERIFY(running(inst));
        QTest::qWait(400);
        inst.runTick();
        QVERIFY2(inst.dmxWrites().isEmpty(), "a released run still drove the rig");
    }
    // Once, then Hold: the last frame stays, and nothing ticks any more.
    m_palette->setEffectParamValue("__atEnd", 0);
    {
        EffectInstance inst(m_doc, scene->id(), m_palette->id());
        QVERIFY(running(inst));
        QTest::qWait(400);
        inst.runTick();
        const QList<int> held = frame(inst);
        QVERIFY(!held.isEmpty());
        inst.runTick();
        QCOMPARE(frame(inst), held);
    }
    // Three times: still going after one run, done after three.
    m_palette->setEffectParamValue("__runs", 3);
    m_palette->setEffectParamValue("__atEnd", 1);
    {
        EffectInstance inst(m_doc, scene->id(), m_palette->id());
        QTest::qWait(350);
        QVERIFY2(running(inst), "three runs stopped after the first");
        QTest::qWait(700);
        inst.runTick();
        QVERIFY(inst.dmxWrites().isEmpty());
    }
    scene->stop(FunctionParent::master());
    timer.timerTick();
    for (const char *k : { "__runs", "__atEnd", "__durationMs" })
        m_palette->removeEffectParamValue(k);
}

/* A one-shot script (a wand sweep) is given its run as phase 0..1. Left as
   it is it runs once; told to loop, each run goes 0..1 again. */
void EffectInstance_Test::aOneShotScriptCanLoop()
{
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixtureGroup(m_group->id());
    QTemporaryDir dir;
    QFile js(dir.filePath("sweep.js"));
    QVERIFY(js.open(QIODevice::WriteOnly));
    js.write("(function() { var e = {}; e.apiVersion = 1; e.name = 'Sweep';"
             " e.lifecycle = 'oneshot'; e.onFinish = 'hold';"
             " e.tick = function(fixtures, inputs) {"
             "   return fixtures.map(function() { return { dimmer: inputs.phase }; }); };"
             " return e; })()");
    js.close();
    m_palette->setScriptPath(js.fileName());
    m_palette->setEffectParamValue("__durationMs", 300);
    MasterTimer timer(m_doc);
    scene->start(&timer, FunctionParent::master());
    timer.timerTick();

    {
        EffectInstance inst(m_doc, scene->id(), m_palette->id());
        inst.runTick();
        QVERIFY(!inst.dmxWrites().isEmpty());
        QTest::qWait(450);
        inst.runTick();
        QCOMPARE(inst.buildInputsObject().property("phase").toNumber(), 1.0);   // once: over
    }
    m_palette->setEffectParamValue("__runs", 0);                                // Loop
    {
        EffectInstance inst(m_doc, scene->id(), m_palette->id());
        QTest::qWait(450);
        inst.runTick();
        const double phase = inst.buildInputsObject().property("phase").toNumber();
        QVERIFY2(phase < 0.99, qPrintable(QString::number(phase)));             // a second run
        QVERIFY(!inst.dmxWrites().isEmpty());
        QTest::qWait(50);
        inst.runTick();
        QVERIFY(!inst.dmxWrites().isEmpty());                                     // still going
    }
    scene->stop(FunctionParent::master());
    timer.timerTick();
    m_palette->removeEffectParamValue("__runs");
    m_palette->removeEffectParamValue("__durationMs");
}

void EffectInstance_Test::anAnswerLongerThanItIsIsNotRead()
{
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixtureGroup(m_group->id());
    QTemporaryDir dir;
    QFile js(dir.filePath("steady.js"));
    QVERIFY(js.open(QIODevice::WriteOnly));
    js.write("(function() { return { apiVersion: 1, name: 'Steady', tick: function(fixtures) {"
             " return fixtures.map(function() { return { dimmer: 1 }; }); } }; })()");
    js.close();
    m_palette->setScriptPath(js.fileName());
    EffectInstance inst(m_doc, scene->id(), m_palette->id());
    inst.runTick();
    QJSEngine *engine = inst.m_script.engine();
    QVERIFY(engine != nullptr);

    const QJSValue good = engine->evaluate("({ keys: ['dimmer'], values: new Float64Array([1, 0.5, 0]) })");
    QVERIFY(inst.packedAnswers(good).valid);
    QCOMPARE(inst.packedAnswers(good).rows, 3);
    const QJSValue later = engine->evaluate(
        "({ keys: ['dimmer'], values: new Float64Array(new ArrayBuffer(32), 16, 2) })");
    QVERIFY(inst.packedAnswers(later).valid);
    QCOMPARE(inst.packedAnswers(later).rows, 2);
    for (const char *words : { "0, 4", "16, 2", "32, 1", "-8, 1", "4, 1", "0, -1", "0, NaN", "NaN, 1",
                               "0, Infinity", "Infinity, 0", "0, 2305843009213693953", "0, 1e300" })
    {
        const QStringList w = QString::fromLatin1(words).split(", ");
        const QJSValue bad = engine->evaluate(
            QStringLiteral("({ keys: ['dimmer'], values: { BYTES_PER_ELEMENT: 8, buffer: new ArrayBuffer(24),"
                           " byteOffset: %1, length: %2 } })").arg(w.at(0), w.at(1)));
        QVERIFY2(!inst.packedAnswers(bad).valid, words);
    }
}

/* "when selecting an effect .. sometimes it doesn't apply on selection": a
   look with a Fade Out kept its old engine releasing through syncScene, and
   the create after took it back -- the old script played on. */
void EffectInstance_Test::anotherEffectPickedPlaysAtOnceDespiteARelease()
{
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixtureGroup(m_group->id());
    QTemporaryDir dir;
    auto script = [&](const QString &name) {
        QFile js(dir.filePath(name + ".js"));
        if (!js.open(QIODevice::WriteOnly))
            return QString();
        js.write(QString("(function() { var e = {}; e.apiVersion = 1; e.name = '%1';"
                         " e.tick = function(fixtures) { return []; }; return e; })()").arg(name).toUtf8());
        js.close();
        return js.fileName();
    };
    m_palette->setScriptPath(script("First"));
    scene->addPalette(m_palette->id());
    scene->setPaletteFade(m_palette->id(), -1, 2000);   // a release

    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    QVERIFY(runner != nullptr);
    runner->createInstancesForScene(scene->id());
    EffectInstance *first = runner->instanceForPalette(m_palette->id());
    QVERIFY(first != nullptr);
    QCOMPARE(first->m_script.name(), QString("First"));

    m_palette->setScriptPath(script("Second"));
    runner->syncScene(scene->id());
    EffectInstance *now = runner->instanceForPalette(m_palette->id());
    QVERIFY(now != nullptr);
    QCOMPARE(now->m_script.name(), QString("Second"));
    QVERIFY(!now->isFadingOut());
    int forPalette = 0;
    for (EffectInstance *i : runner->m_instances)
        if (i->effectPaletteId() == m_palette->id())
            ++forPalette;
    QCOMPARE(forPalette, 1);
    runner->destroyInstancesForScene(scene->id(), false);
}

void EffectInstance_Test::singleFixtureTargetOnly()
{
    Scene *scene = new Scene(m_doc);
    scene->setName("OneFixLook");
    m_doc->addFunction(scene);
    scene->addFixture(m_fixtureIds.first());

    EffectInstance inst(m_doc, scene->id(), m_palette->id());
    QList<quint32> got = inst.effectiveFixtureIds();
    QCOMPARE(got.size(), 1);
    QCOMPARE(got.first(), m_fixtureIds.first());
}

void EffectInstance_Test::multiHeadYieldsPerHeadCells()
{
    // A 4-head RGB fixture (12 channels) in a 4x1 group.
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test"); def->setModel("Pixel4");
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    QLCChannel::PrimaryColour pc[3] = { QLCChannel::Red, QLCChannel::Green, QLCChannel::Blue };
    for (int h = 0; h < 4; h++)
        for (int c = 0; c < 3; c++)
        {
            QLCChannel *ch = new QLCChannel();
            ch->setName(QString("H%1c%2").arg(h).arg(c));
            ch->setGroup(QLCChannel::Intensity);
            ch->setColour(pc[c]);
            def->addChannel(ch);
            mode->insertChannel(ch, h * 3 + c);
        }
    for (int h = 0; h < 4; h++)
    {
        QLCFixtureHead head;
        head.addChannel(h * 3 + 0); head.addChannel(h * 3 + 1); head.addChannel(h * 3 + 2);
        mode->insertHead(-1, head);
    }
    mode->cacheHeads();
    def->addMode(mode);

    Fixture *fx = new Fixture(m_doc);
    fx->setFixtureDefinition(def, mode);
    fx->setUniverse(1); fx->setAddress(0);   // clear of the init() fixtures on uni 0
    m_doc->addFixture(fx);
    QCOMPARE(fx->heads(), 4);

    FixtureGroup *grp = new FixtureGroup(m_doc);
    grp->setSize(QSize(4, 1));
    grp->assignFixture(fx->id());
    m_doc->addFixtureGroup(grp);

    Scene *scene = new Scene(m_doc);
    scene->setName("PixelLook");
    m_doc->addFunction(scene);
    scene->addFixtureGroup(grp->id());

    EffectInstance inst(m_doc, scene->id(), m_palette->id());
    int cols = 0, rows = 0;
    QList<EffectInstance::EffectCell> cells = inst.effectiveCells(cols, rows);

    QCOMPARE(cells.size(), 4);   // one cell PER HEAD, not one per fixture
    QCOMPARE(cols, 4);
    QCOMPARE(rows, 1);
    QList<int> heads;
    for (const EffectInstance::EffectCell &c : cells) heads << c.head;
    std::sort(heads.begin(), heads.end());
    QCOMPARE(heads, (QList<int>() << 0 << 1 << 2 << 3));
}

/* One laid-out group's cells are kept, not laid out again every tick (a
   group of 6,144 pixel heads did that 50 times a second): asked again, the
   same list comes back -- the same buffer, so the tick's "same cells" check
   is a pointer compare. A change to which fixtures it covers is seen at
   once; a head moved in the layout once the kept cells are a second old. */
void EffectInstance_Test::oneGroupsCellsAreKeptNotLaidOutEveryTick()
{
    FixtureGroup *grp = new FixtureGroup(m_doc);
    grp->setSize(QSize(m_fixtureIds.size(), 1));
    for (int i = 0; i < m_fixtureIds.size(); ++i)
        grp->assignHead(QLCPoint(i, 0), GroupHead(m_fixtureIds.at(i), 0));
    m_doc->addFixtureGroup(grp);
    Scene *scene = new Scene(m_doc);
    scene->setName("OneGroup");
    m_doc->addFunction(scene);
    scene->addFixtureGroup(grp->id());

    EffectInstance inst(m_doc, scene->id(), m_palette->id());
    int cols = 0, rows = 0;
    const QList<EffectInstance::EffectCell> first = inst.effectiveCells(cols, rows);
    QCOMPARE(first.size(), m_fixtureIds.size());
    QCOMPARE(cols, m_fixtureIds.size());
    QCOMPARE(rows, 1);
    int cols2 = 0, rows2 = 0;
    const QList<EffectInstance::EffectCell> again = inst.effectiveCells(cols2, rows2);
    QVERIFY2(again.constData() == first.constData(), "the group's cells were laid out again");
    QCOMPARE(cols2, cols);
    QCOMPARE(rows2, rows);

    // A head moved in the layout: the kept cells stand for up to a second,
    // then the new place is read.
    grp->resignHead(QLCPoint(0, 0));
    grp->setSize(QSize(m_fixtureIds.size(), 2));
    grp->assignHead(QLCPoint(0, 1), GroupHead(m_fixtureIds.at(0), 0));
    inst.m_stageAge.invalidate();               // as if a second had passed
    const QList<EffectInstance::EffectCell> moved = inst.effectiveCells(cols, rows);
    QCOMPARE(rows, 2);
    bool found = false;
    for (const EffectInstance::EffectCell &c : moved)
        if (c.fixtureId == m_fixtureIds.at(0))
        {
            QCOMPARE(c.row, 1);
            found = true;
        }
    QVERIFY(found);
}

/* Groups on one look are laid out as the rig stands: towers with bars hung
   between them and a step below run tower, bars, tower across, and the step
   sits under them -- not one whole group after the other, each with its own
   idea of "up". To scale: heads in one spot share a cell. */
void EffectInstance_Test::groupsAreLaidAcrossTheStageWhereTheyStand()
{
    QList<quint32> ids = m_fixtureIds;
    for (int i = 0; i < 2; ++i)
    {
        Fixture *extra = new Fixture(m_doc);
        extra->setName(QString("Fix%1").arg(3 + i));
        extra->setUniverse(0);
        extra->setAddress(12 + i * 4);
        extra->setChannels(4);
        m_doc->addFixture(extra);
        ids << extra->id();
    }
    const quint32 t1 = ids.at(0), t2 = ids.at(1), b1 = ids.at(2), b2 = ids.at(3), step = ids.at(4);

    MonitorProperties *mp = m_doc->monitorProperties();
    mp->setFixturePosition(t1, 0, 0, QVector3D(1000, 0, 3000));
    mp->setFixturePosition(t2, 0, 0, QVector3D(5000, 0, 3000));
    mp->setFixturePosition(b1, 0, 0, QVector3D(3000, 0, 3000));   // the bars share
    mp->setFixturePosition(b2, 0, 0, QVector3D(3000, 0, 3000));   // one spot
    mp->setFixturePosition(step, 0, 0, QVector3D(2000, 0, 500));  // low, downstage

    auto oneHeadEach = [this](const QList<quint32> &fids) {
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setSize(QSize(fids.size(), 1));
        for (int i = 0; i < fids.size(); ++i)
            g->assignHead(QLCPoint(i, 0), GroupHead(fids.at(i), 0));
        m_doc->addFixtureGroup(g);
        return g->id();
    };
    Scene *scene = new Scene(m_doc);
    scene->setName("TowersBarsAndAStep");
    m_doc->addFunction(scene);
    scene->addFixtureGroup(oneHeadEach({ t1, t2 }));   // towers first, as in the show
    scene->addFixtureGroup(oneHeadEach({ b1, b2 }));
    scene->addFixtureGroup(oneHeadEach({ step }));

    EffectInstance inst(m_doc, scene->id(), m_palette->id());
    int cols = 0, rows = 0;
    const QList<EffectInstance::EffectCell> cells = inst.effectiveCells(cols, rows);

    QHash<quint32, QPoint> at;
    for (const EffectInstance::EffectCell &c : cells)
        at.insert(c.fixtureId, QPoint(c.col, c.row));
    QCOMPARE(cells.size(), 5);
    // Across: in stage order, to scale.
    QCOMPARE(at.value(t1).x(), 0);
    QVERIFY(at.value(t1).x() < at.value(step).x());
    QVERIFY(at.value(step).x() < at.value(b1).x());
    QCOMPARE(at.value(b1), at.value(b2));                 // one spot, one cell
    QVERIFY(at.value(b1).x() < at.value(t2).x());
    QCOMPARE(at.value(t2).x(), cols - 1);
    QCOMPARE(qAbs(at.value(b1).x() - at.value(t1).x()), qAbs(at.value(t2).x() - at.value(b1).x()));
    // Up: by height, top row first; the step is the bottom row.
    QCOMPARE(at.value(t1).y(), 0);
    QCOMPARE(at.value(b1).y(), 0);
    QCOMPARE(at.value(step).y(), rows - 1);
    QVERIFY(rows > 1);
}

/* One group runs by its own head grid, unless its grid follows the plot:
   then as the rig stands, seen the way the group says. */
void EffectInstance_Test::oneGroupFollowsThePlotTheWayItIsSeen()
{
    MonitorProperties *mp = m_doc->monitorProperties();
    // 0 low upstage right, 1 high downstage left, 2 mid-stage between them.
    mp->setFixturePosition(m_fixtureIds.at(0), 0, 0, QVector3D(1000, 0, 500));
    mp->setFixturePosition(m_fixtureIds.at(1), 0, 0, QVector3D(5000, 4000, 3000));
    mp->setFixturePosition(m_fixtureIds.at(2), 0, 0, QVector3D(3000, 2000, 1500));

    // By hand: picked in another order, one row.
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setSize(QSize(3, 1));
    g->assignHead(QLCPoint(0, 0), GroupHead(m_fixtureIds.at(1), 0));
    g->assignHead(QLCPoint(1, 0), GroupHead(m_fixtureIds.at(0), 0));
    g->assignHead(QLCPoint(2, 0), GroupHead(m_fixtureIds.at(2), 0));
    m_doc->addFixtureGroup(g);
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixtureGroup(g->id());

    auto cells = [&](int &rows) {
        int cols = 0;
        EffectInstance inst(m_doc, scene->id(), m_palette->id());
        QHash<quint32, QPoint> at;
        for (const EffectInstance::EffectCell &c : inst.effectiveCells(cols, rows))
            at.insert(c.fixtureId, QPoint(c.col, c.row));
        return at;
    };
    int rows = 0;
    QHash<quint32, QPoint> at = cells(rows);
    QCOMPARE(at.value(m_fixtureIds.at(1)), QPoint(0, 0));
    QCOMPARE(at.value(m_fixtureIds.at(0)), QPoint(1, 0));

    const quint32 low = m_fixtureIds.at(0), high = m_fixtureIds.at(1), mid = m_fixtureIds.at(2);
    g->setPlotView(FixtureGroup::PlotFront);
    at = cells(rows);
    QVERIFY(at.value(low).x() < at.value(mid).x() && at.value(mid).x() < at.value(high).x());
    QCOMPARE(at.value(high).y(), 0);                 // highest on top
    QCOMPARE(at.value(low).y(), rows - 1);

    g->setPlotView(FixtureGroup::PlotAbove);
    at = cells(rows);
    QVERIFY(at.value(low).x() < at.value(mid).x() && at.value(mid).x() < at.value(high).x());
    QCOMPARE(at.value(low).y(), 0);                  // furthest upstage on top
    QCOMPARE(at.value(high).y(), rows - 1);

    // Moved on the plot: the next run has it, nothing re-laid by hand.
    mp->setFixturePosition(low, 0, 0, QVector3D(6000, 0, 500));
    at = cells(rows);
    QVERIFY(at.value(low).x() > at.value(high).x());
}

/* A cue's layer on a Stage Group has loose lights and no head grid: an
   effect runs across them where they stand, not in patch order. */
void EffectInstance_Test::aStageGroupsLightsRunAsTheRigStands()
{
    MonitorProperties *mp = m_doc->monitorProperties();
    const quint32 a = m_fixtureIds.at(0), b = m_fixtureIds.at(1), c = m_fixtureIds.at(2);
    mp->setFixturePosition(a, 0, 0, QVector3D(5000, 0, 1000));
    mp->setFixturePosition(b, 0, 0, QVector3D(1000, 3000, 1000));
    mp->setFixturePosition(c, 0, 0, QVector3D(3000, 0, 1000));
    Scene *scene = new Scene(m_doc);
    for (quint32 f : { a, b, c })
        scene->addFixture(f);
    m_doc->addFunction(scene);

    auto cells = [&](int &cols, int &rows) {
        EffectInstance inst(m_doc, scene->id(), m_palette->id());
        QHash<quint32, QPoint> at;
        for (const EffectInstance::EffectCell &cell : inst.effectiveCells(cols, rows))
            at.insert(cell.fixtureId, QPoint(cell.col, cell.row));
        return at;
    };
    int cols = 0, rows = 0;
    QHash<quint32, QPoint> at = cells(cols, rows);
    QCOMPARE(rows, 1);                                  // a strip, wherever they stand
    QVERIFY(!(at.value(b).x() < at.value(c).x() && at.value(c).x() < at.value(a).x()));

    scene->setPlotView(FixtureGroup::PlotAbove);
    at = cells(cols, rows);
    QCOMPARE(at.size(), 3);
    QVERIFY(at.value(b).x() < at.value(c).x() && at.value(c).x() < at.value(a).x());
    QCOMPARE(at.value(a).y(), 0);                       // upstage on top
    QCOMPARE(at.value(b).y(), rows - 1);
    QVERIFY(rows > 1);

    // A copy and the file have it too.
    Scene copy(m_doc);
    QVERIFY(copy.copyFrom(scene));
    QCOMPARE(int(copy.plotView()), int(FixtureGroup::PlotAbove));
}

/* A pixel bar's heads are where the rig view paints them: spread end to end
   along its length, in head order (RigHeads::headPositions()). */
void EffectInstance_Test::aBarsHeadsAreAlongItsLength()
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test"); def->setModel("Bar4");
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    for (int h = 0; h < 4; h++)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(QString("H%1").arg(h));
        ch->setGroup(QLCChannel::Intensity);
        def->addChannel(ch);
        mode->insertChannel(ch, h);
        QLCFixtureHead head;
        head.addChannel(h);
        mode->insertHead(-1, head);
    }
    mode->cacheHeads();
    QLCPhysical phys = mode->physical();
    phys.setWidth(900);
    phys.setHeight(50);
    mode->setPhysical(phys);
    def->addMode(mode);

    Fixture *fx = new Fixture(m_doc);
    fx->setFixtureDefinition(def, mode);
    fx->setUniverse(1); fx->setAddress(0);
    m_doc->addFixture(fx);
    m_doc->monitorProperties()->setFixturePosition(fx->id(), 0, 0, QVector3D(2000, 0, 1000));

    const QVector<QVector3D> at = RigHeads::headPositions(m_doc, fx->id());
    QCOMPARE(at.size(), 4);
    const QVector3D c = RigHeads::fixtureCentre(m_doc, fx->id());
    QVERIFY(qAbs(at.at(0).x() - (c.x() - 0.45f)) < 1e-3f);
    QVERIFY(qAbs(at.at(3).x() - (c.x() + 0.45f)) < 1e-3f);
    for (int h = 1; h < 4; ++h)
    {
        QVERIFY(qAbs((at.at(h).x() - at.at(h - 1).x()) - 0.3f) < 1e-3f);   // evenly, in order
        QVERIFY(qAbs(at.at(h).z() - at.at(0).z()) < 1e-4f);
    }
}

/* A lantern of sixteen LEDs on a wire: how many there are (its own build,
   then what the device says, then the definition) and where each is. */
void EffectInstance_Test::aLanternIsBuiltOfItsLeds()
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test"); def->setModel("Lantern");
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    QLCChannel *ch = new QLCChannel();
    ch->setName("Dimmer");
    ch->setGroup(QLCChannel::Intensity);
    def->addChannel(ch);
    mode->insertChannel(ch, 0);
    QLCPhysical phys = mode->physical();
    phys.setWidth(150); phys.setHeight(250); phys.setDepth(150);
    phys.setBodyShape(QLCPhysical::LanternBody);
    phys.setEmission(QLCPhysical::OmniEmission);
    phys.setLeds(16);
    mode->setPhysical(phys);
    def->addMode(mode);

    Fixture *fx = new Fixture(m_doc);
    fx->setFixtureDefinition(def, mode);
    fx->setUniverse(1); fx->setAddress(0);
    m_doc->addFixture(fx);
    const quint32 fid = fx->id();
    MonitorProperties *props = m_doc->monitorProperties();
    props->setFixturePosition(fid, 0, 0, QVector3D(2000, 0, 3000));

    int layout = -1;
    QCOMPARE(RigHeads::lightLeds(m_doc, fid, 0, &layout), 16);       // the definition
    QCOMPARE(layout, int(QLCPhysical::ClusterLeds));
    QCOMPARE(RigHeads::lightLeds(m_doc, fid, 20), 20);               // the device knows better
    FixtureRigProps rp = props->fixtureRigProps(fid);
    rp.lightLeds = 0;
    props->setFixtureRigProps(fid, rp);
    QCOMPARE(RigHeads::lightLeds(m_doc, fid, 20), 0);                // this one is a bulb
    QVERIFY(RigHeads::lightPoints(m_doc, fid).isEmpty());
    rp.lightLeds = 8;
    props->setFixtureRigProps(fid, rp);
    QCOMPARE(RigHeads::lightLeds(m_doc, fid, 20), 8);                // and this one has eight
    rp.lightLeds = -1;
    props->setFixtureRigProps(fid, rp);

    // A cluster: in the middle of the body, the first at the top.
    const QVector3D c = RigHeads::fixtureCentre(m_doc, fid);
    QVector<QVector3D> at = RigHeads::lightPoints(m_doc, fid);
    QCOMPARE(at.size(), 16);
    QVector3D mean;
    foreach (const QVector3D &p, at)
    {
        mean += p;
        QVERIFY(qAbs(p.x() - c.x()) < 0.075f);
        QVERIFY(qAbs(p.z() - c.z()) < 0.125f);
    }
    QVERIFY(at.first().z() > at.last().z());
    mean /= 16.0f;
    QVERIFY(qAbs(mean.x() - c.x()) < 0.02f);

    // LED tape, wound round a core: tighter than the hanging cluster, and
    // still from the top down.
    auto spread = [](const QVector<QVector3D> &pts) {
        QVector3D mid;
        foreach (const QVector3D &p, pts)
            mid += p;
        mid /= float(pts.size());
        double s = 0.0;
        foreach (const QVector3D &p, pts)
            s += double(QVector2D(p.x() - mid.x(), p.y() - mid.y()).length());
        return s / pts.size();
    };
    const double clusterSpread = spread(at);
    rp.lightLayout = QLCPhysical::TapeLeds;
    props->setFixtureRigProps(fid, rp);
    at = RigHeads::lightPoints(m_doc, fid);
    QCOMPARE(at.size(), 16);
    QVERIFY(spread(at) < clusterSpread * 0.5);
    for (int i = 1; i < at.size(); ++i)
        QVERIFY(at.at(i).z() < at.at(i - 1).z());

    // Glass: diffusing unless the definition or the fixture says clear.
    QVERIFY(!RigHeads::clearGlass(m_doc, fid));
    rp.lightGlass = 1;
    props->setFixtureRigProps(fid, rp);
    QVERIFY(RigHeads::clearGlass(m_doc, fid));
    phys.setClearGlass(true);
    mode->setPhysical(phys);
    rp.lightGlass = 0;
    props->setFixtureRigProps(fid, rp);
    QVERIFY(!RigHeads::clearGlass(m_doc, fid));                     // its own wins
    rp.lightGlass = -1;
    props->setFixtureRigProps(fid, rp);
    QVERIFY(RigHeads::clearGlass(m_doc, fid));                      // else the definition
}

/* The ports of WLED's effects run as WLED's own code does: its integer
   maths, its colours, its mirror and reverse -- the numbers below are worked
   from FX.cpp by hand. */
void EffectInstance_Test::wledPortsRunAsWledDoes()
{
    const QString dir = QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/";
    EffectScriptCache cache;
    cache.addDirectory(QDir(dir));
    QVERIFY(cache.scriptPathForWled("chase").endsWith("wled-chase.js"));
    QVERIFY(cache.scriptPathForWled("Breathe").endsWith("wled-breathe.js"));
    QVERIFY(cache.scriptPathForWled("Game Of Life").isEmpty());   // 2D: not ported

    auto run = [](EffectScript &es, int n, double t, int speed, int intensity, int option,
                  const QList<QColor> &cols) {
        QJSEngine *eng = es.engine();
        QJSValue fixtures = eng->newArray(uint(n));
        for (int i = 0; i < n; ++i)
        {
            QJSValue o = eng->newObject();
            o.setProperty("head", i);
            fixtures.setProperty(uint(i), o);
        }
        QJSValue inputs = eng->newObject();
        inputs.setProperty("_time", t);
        QJSValue colours = eng->newArray(uint(cols.size()));
        for (int k = 0; k < cols.size(); ++k)
        {
            QJSValue c = eng->newObject();
            c.setProperty("r", cols.at(k).red());
            c.setProperty("g", cols.at(k).green());
            c.setProperty("b", cols.at(k).blue());
            colours.setProperty(uint(k), c);
        }
        QJSValue look = eng->newObject();
        look.setProperty("colors", colours);
        QJSValue palettes = eng->newObject();
        palettes.setProperty("look", look);
        QJSValue params = eng->newObject();
        params.setProperty("speed", speed);
        params.setProperty("intensity", intensity);
        params.setProperty("palette", 0);
        params.setProperty("option", option);
        QJSValue state = es.newState();
        const QJSValue r = es.callTick(fixtures, inputs, palettes, params, state, eng->newObject());
        QList<QColor> out;
        for (int i = 0; i < n; ++i)
        {
            const QJSValue o = r.property(uint(i));
            out << QColor(o.property("r").toInt(), o.property("g").toInt(), o.property("b").toInt());
        }
        return out;
    };
    const QColor red(255, 0, 0), blue(0, 0, 255);

    EffectScript chase;
    QVERIFY(chase.load(dir + "wled-chase.js"));            // lib/wled.js came with it
    QCOMPARE(chase.wled(), QString("Chase"));
    QCOMPARE(chase.paramDefs().size(), 4);

    /* Written from what WLED's Chase does (not its code): a block of colour 3
       runs round over the palette (colour 1 with none), a block of colour 1
       behind it -- so on the strip, one block of blue in the red. */
    const QColor bg(0, 0, 40);
    auto count = [](const QList<QColor> &px, const QColor &c) {
        int n = 0;
        for (const QColor &p : px) n += (p == c) ? 1 : 0;
        return n;
    };
    QList<QColor> px = run(chase, 20, 0.3, 128, 128, 0, { red, bg, blue });
    const int block = count(px, blue);
    QVERIFY2(block >= 1, "a block of colour 3");
    QCOMPARE(count(px, red), 20 - block);                  // the rest colour 1
    // One block, all together (round the end, too).
    int starts = 0;
    for (int i = 0; i < 20; ++i)
        if (px.at(i) == blue && px.at((i + 19) % 20) != blue)
            starts++;
    QCOMPARE(starts, 1);
    // It moves.
    QVERIFY(run(chase, 20, 0.6, 128, 128, 0, { red, bg, blue }) != px);
    // Wider at a higher intensity.
    QVERIFY(count(run(chase, 20, 0.3, 128, 255, 0, { red, bg, blue }), blue) > block);
    // Mirrored: the same both sides of the middle.
    px = run(chase, 20, 0.3, 128, 128, 64, { red, bg, blue });
    for (int i = 0; i < 10; ++i)
        QCOMPARE(px.at(i), px.at(19 - i));
    // Reversed: the other way round.
    const QList<QColor> fwd = run(chase, 20, 0.3, 128, 128, 0, { red, bg, blue });
    const QList<QColor> rev = run(chase, 20, 0.3, 128, 128, 128, { red, bg, blue });
    for (int i = 0; i < 20; ++i)
        QCOMPARE(rev.at(i), fwd.at(19 - i));

    EffectScript breathe;
    QVERIFY(breathe.load(dir + "wled-breathe.js"));
    QCOMPARE(breathe.wled(), QString("Breathe"));
    // A breath: dim at its start, the full colour at the top.
    const double period = 9000.0 * std::pow(900.0 / 9000.0, 128.0 / 255.0) / 1000.0;   // speed 128
    px = run(breathe, 4, 0.0, 128, 128, 0, { red, QColor(Qt::black), QColor(Qt::black) });
    foreach (const QColor &c, px)
        QVERIFY2(c.red() < 20, qPrintable(c.name()));
    px = run(breathe, 4, period / 2, 128, 128, 0, { red, QColor(Qt::black), QColor(Qt::black) });
    QVERIFY2(px.first().red() > 240, qPrintable(px.first().name()));

    /* Percent lights a share of the strip from its start -- intensity is the
       share -- in colour 1, the rest colour 2. */
    EffectScript percent;
    QVERIFY(percent.load(dir + "wled-percent.js"));
    QCOMPARE(percent.wled(), QString("Percent"));
    QCOMPARE(count(run(percent, 20, 1.0, 128, 0, 0, { red, bg, blue }), red), 0);
    px = run(percent, 20, 1.0, 128, 128, 0, { red, bg, blue });
    QCOMPARE(count(px, red), 10);
    for (int i = 0; i < 10; ++i)
        QCOMPARE(px.at(i), red);                       // from the start
    QCOMPARE(count(px, bg), 10);
    QCOMPARE(count(run(percent, 20, 1.0, 128, 64, 0, { red, bg, blue }), red), 5);
    QCOMPARE(count(run(percent, 20, 1.0, 128, 255, 0, { red, bg, blue }), red), 20);
    // Reversed, it fills from the other end.
    px = run(percent, 20, 1.0, 128, 64, 128, { red, bg, blue });
    for (int i = 15; i < 20; ++i)
        QCOMPARE(px.at(i), red);

    /* Solid Pattern: speed is how many lit, intensity how many not, over and
       over -- speed 8 is two, intensity 24 three. */
    EffectScript pattern;
    QVERIFY(pattern.load(dir + "wled-solid-pattern.js"));
    px = run(pattern, 20, 1.0, 8, 24, 0, { red, bg, blue });
    for (int i = 0; i < 20; ++i)
        QCOMPARE(px.at(i), (i % 5) < 2 ? red : bg);
    // Solid Pattern Tri: the three colours in runs of the intensity's size.
    EffectScript tri;
    QVERIFY(tri.load(dir + "wled-solid-pattern-tri.js"));
    px = run(tri, 12, 1.0, 128, 32, 0, { red, bg, blue });
    const QList<QColor> threes = { red, red, red, bg, bg, bg, blue, blue, blue, red, red, red };
    QCOMPARE(px, threes);

    /* Found by the names a WLED device lists them under -- "Sparkle+" is what
       WLED now calls its hyper sparkle. */
    EffectScriptCache all;
    all.addDirectory(QDir(dir));
    QVERIFY(all.scriptPathForWled("Sparkle+").endsWith("wled-sparkle-plus.js"));
    QVERIFY(all.scriptPathForWled("Fireworks Starburst").endsWith("wled-fireworks-starburst.js"));
    QVERIFY(all.scriptPathForWled("PS Fire 1D").endsWith("wled-ps-fire-1d.js"));
    QVERIFY(all.scriptPathForWled("Gravimeter").endsWith("wled-gravimeter.js"));
}

/* Every WLED effect written for qlcconsole loads, paints every pixel with a
   real colour, gives the same frame for the same moment, and (all but the
   still ones) moves. The look's colours, thirty pixels, a few moments. The
   sound-reactive ones hear a made-up song -- and rest, dark, with none. */
void EffectInstance_Test::everyWledPortRuns()
{
    const QString dir = QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/";
    // Still patterns: the same frame at every moment, as on a device.
    const QStringList still = { "Solid", "Solid Pattern", "Solid Pattern Tri", "Percent" };
    int ports = 0, heard = 0;
    foreach (const QString &file, QDir(dir).entryList({ "wled-*.js" }, QDir::Files))
    {
        EffectScript es;
        QVERIFY2(es.load(dir + file), qPrintable(file));
        if (es.wled().isEmpty())
            continue;                               // the device itself, not a port
        const bool listens = es.dataChannelKeys().contains(QStringLiteral("audio"));
        QJSEngine *eng = es.engine();
        auto frame = [&](double t, bool song = true) {
            QJSValue fixtures = eng->newArray(30);
            for (int i = 0; i < 30; ++i)
            {
                QJSValue o = eng->newObject();
                o.setProperty("head", 0);
                fixtures.setProperty(uint(i), o);
            }
            QJSValue inputs = eng->newObject();
            inputs.setProperty("_time", t);
            QJSValue colours = eng->newArray(3);
            const int rgb[3][3] = { { 255, 0, 0 }, { 0, 0, 40 }, { 0, 255, 0 } };
            for (int k = 0; k < 3; ++k)
            {
                QJSValue c = eng->newObject();
                c.setProperty("r", rgb[k][0]); c.setProperty("g", rgb[k][1]); c.setProperty("b", rgb[k][2]);
                colours.setProperty(uint(k), c);
            }
            QJSValue look = eng->newObject();
            look.setProperty("colors", colours);
            QJSValue palettes = eng->newObject();
            palettes.setProperty("look", look);
            QJSValue state = es.newState();
            QJSValue data = eng->newObject();
            if (listens && song)
            {
                // A song: sixteen bands rising and falling out of step.
                QJSValue bands = eng->newArray(16);
                double peak = 0;
                for (int k = 0; k < 16; ++k)
                {
                    const double v = qBound(0.0, 0.45 + 0.45 * std::sin(t * 3.0 + k * 0.9), 1.0);
                    bands.setProperty(uint(k), v);
                    peak = qMax(peak, v);
                }
                QJSValue audio = eng->newObject();
                audio.setProperty("bands", bands);
                audio.setProperty("level", 0.3 + 0.3 * std::sin(t * 2.1));
                audio.setProperty("peak", peak);
                audio.setProperty("maxHz", 5000);
                data.setProperty("audio", audio);
            }
            const QJSValue r = es.callTick(fixtures, inputs, palettes, eng->newObject(), state, data);
            QStringList px;
            for (int i = 0; i < 30; ++i)
            {
                const QJSValue o = r.property(uint(i));
                const int cr = o.property("r").toInt(), cg = o.property("g").toInt(), cb = o.property("b").toInt();
                if (o.isUndefined() || cr < 0 || cr > 255 || cg < 0 || cg > 255 || cb < 0 || cb > 255)
                    return QStringList();
                px << QString("%1,%2,%3").arg(cr).arg(cg).arg(cb);
            }
            return px;
        };
        QSet<QString> seen;
        for (double t : { 0.0, 0.41, 1.17, 2.3, 3.9 })
        {
            const QStringList f = frame(t);
            QVERIFY2(f.size() == 30, qPrintable(file + ": not a colour on every pixel"));
            seen.insert(f.join(QLatin1Char(' ')));
        }
        QCOMPARE(frame(1.17), frame(1.17));          // the same moment, the same frame
        if (!still.contains(es.wled()))
            QVERIFY2(seen.size() > 1, qPrintable(file + ": never moves"));
        else
            QVERIFY2(seen.size() == 1, qPrintable(file + ": should hold still"));
        if (listens)
        {
            // No audio input: it rests, dark, rather than making something up.
            const QStringList quiet = frame(1.17, false);
            QVERIFY2(quiet.size() == 30, qPrintable(file));
            for (const QString &p : quiet)
                QVERIFY2(p == QLatin1String("0,0,0"), qPrintable(file + ": lit with no audio"));
            heard++;
        }
        ports++;
    }
    QVERIFY2(ports >= 160, qPrintable(QString("only %1 WLED ports").arg(ports)));
    QVERIFY2(heard >= 23, qPrintable(QString("only %1 sound-reactive WLED ports").arg(heard)));
}

/* "for WLED based fixtures we should be selecting WLED effects": a look set
   to WLED's Chase sends a WLED lantern the effect and the look's settings --
   the lantern runs it -- while an ordinary RGB fixture in the same look runs
   the port of Chase, computed here. */
void EffectInstance_Test::aWledLookRunsOnTheDeviceAndThePortElsewhere()
{
    QLCFixtureDef *def = new QLCFixtureDef();
    QCOMPARE(def->loadXML(QString(QLC_TEST_RESOURCE_ROOT) + "fixtures/WLED/WLED-Lantern.qxf"),
             QFile::NoError);
    QLCFixtureMode *mode = def->mode("Effect (15ch)");
    QVERIFY(mode != nullptr);
    Fixture *lantern = new Fixture(m_doc);
    lantern->setFixtureDefinition(def, mode);
    lantern->setUniverse(0); lantern->setAddress(100);
    QVERIFY(m_doc->addFixture(lantern));
    QVERIFY(WledFixture::runsEffects(lantern));
    QCOMPARE(WledFixture::effectValue(lantern, "chase"), 28);
    QVERIFY(WledFixture::effectNames(lantern).size() > 100);

    // An ordinary RGB par beside it.
    QLCFixtureDef *parDef = new QLCFixtureDef();
    parDef->setManufacturer("Test"); parDef->setModel("RGB");
    QLCFixtureMode *parMode = new QLCFixtureMode(parDef);
    const QLCChannel::Preset rgb[3] = { QLCChannel::IntensityRed, QLCChannel::IntensityGreen,
                                        QLCChannel::IntensityBlue };
    for (int i = 0; i < 3; ++i)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(QString("c%1").arg(i));
        ch->setPreset(rgb[i]);
        parDef->addChannel(ch);
        parMode->insertChannel(ch, quint32(i));
    }
    QLCFixtureHead parHead;
    for (int i = 0; i < 3; ++i)
        parHead.addChannel(quint32(i));
    parMode->insertHead(-1, parHead);
    parMode->cacheHeads();
    parDef->addMode(parMode);
    Fixture *par = new Fixture(m_doc);
    par->setFixtureDefinition(parDef, parMode);
    par->setUniverse(0); par->setAddress(300);
    QVERIFY(m_doc->addFixture(par));
    QVERIFY(!WledFixture::runsEffects(par));

    QLCPalette *chase = new QLCPalette(QLCPalette::Effect, m_doc);
    chase->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/wled-chase.js");
    chase->setWledEffect("Chase");
    chase->setEffectParamValue("speed", 200);
    chase->setEffectParamValue("intensity", 64);
    chase->setEffectParamValue("palette", 6);
    QVERIFY(m_doc->addPalette(chase));
    QLCPalette *red = new QLCPalette(QLCPalette::Color, m_doc);
    red->setValue(QColor(255, 0, 0));
    QVERIFY(m_doc->addPalette(red));
    QLCPalette *blue = new QLCPalette(QLCPalette::Color, m_doc);
    blue->setValue(QColor(0, 0, 255));
    QVERIFY(m_doc->addPalette(blue));

    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixture(lantern->id());
    scene->addFixture(par->id());
    scene->addPalette(chase->id());
    scene->addPalette(red->id());
    scene->addPalette(blue->id());

    EffectInstance inst(m_doc, scene->id(), chase->id());
    QVERIFY(inst.isValid());
    inst.runTick();
    QHash<quint32, uchar> sent;                 // lantern channel -> value
    bool parDriven = false;
    foreach (const EffectInstance::DmxWrite &w, inst.dmxWrites())
    {
        if (w.fixtureId == lantern->id())
        {
            sent.insert(w.channel, w.value);
            QCOMPARE(w.addr, 100 + int(w.channel));
        }
        if (w.fixtureId == par->id())
            parDriven = true;
    }
    QCOMPARE(int(sent.value(1)), 28);           // Effect: Chase
    QCOMPARE(int(sent.value(2)), 200);          // speed
    QCOMPARE(int(sent.value(3)), 64);           // intensity
    QCOMPARE(int(sent.value(4)), 6);            // palette
    QCOMPARE(int(sent.value(6)), 255);          // colour 1: red
    QCOMPARE(int(sent.value(8)), 0);
    QCOMPARE(int(sent.value(11)), 255);         // colour 2: blue
    QVERIFY(sent.contains(0));                  // its master dimmer, a level
    // The port runs on the par, never on the lantern. (Its colours go out
    // scaled by the scene's envelope: 0 here, with the scene not running.)
    Q_UNUSED(parDriven)
    QCOMPARE(inst.effectiveFixtureIds(), QList<quint32>() << par->id());

    // Saved and read back with its WLED effect.
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    QXmlStreamWriter writer(&buf);
    chase->saveXML(&writer);
    writer.writeEndDocument();
    buf.close();
    QVERIFY(buf.data().contains("<WledEffect>Chase</WledEffect>"));
    buf.open(QIODevice::ReadOnly);
    QXmlStreamReader reader(&buf);
    reader.readNextStartElement();
    QLCPalette back(QLCPalette::Effect, m_doc);
    QVERIFY(back.loadXML(reader));
    QCOMPARE(back.wledEffect(), QString("Chase"));
}

namespace
{
/* A WLED lantern in Effect mode at @p address, driven by WLED's API
   (Network (WLED)) or over Art-Net / E1.31. */
Fixture *aWledLantern(Doc *doc, Fixture::Transport transport, quint32 address)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    if (def->loadXML(QString(QLC_TEST_RESOURCE_ROOT) + "fixtures/WLED/WLED-Lantern.qxf") != QFile::NoError)
        return nullptr;
    Fixture *fx = new Fixture(doc);
    fx->setFixtureDefinition(def, def->mode("Effect (15ch)"));
    fx->setUniverse(0);
    fx->setAddress(address);
    fx->setTransport(transport);
    doc->addFixture(fx);
    return fx;
}

/* WLED's Fireworks Starburst on @p fixtures, run @p runs times of one
   second each (0 = Loop), held or released at the end. */
QLCPalette *aStarburst(Doc *doc, Scene *scene, int runs, bool release)
{
    QLCPalette *look = new QLCPalette(QLCPalette::Effect, doc);
    look->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/wled-fireworks-starburst.js");
    look->setWledEffect("Fireworks Starburst");
    look->setEffectParamValue("option", 128);           // Reverse
    look->setEffectParamValue(EffectRuns::runsKey(), runs);
    look->setEffectParamValue(EffectRuns::atEndKey(), release ? 1.0 : 0.0);
    look->setEffectParamValue(EffectRuns::lengthKey(), 1000);
    doc->addPalette(look);
    scene->addPalette(look->id());
    return look;
}

/* What @p inst sends @p fx, by channel: -1 for a channel it does not. */
QHash<quint32, int> sentTo(const EffectInstance &inst, const Fixture *fx)
{
    QHash<quint32, int> out;
    for (const EffectInstance::DmxWrite &w : inst.dmxWrites())
        if (w.fixtureId == fx->id())
            out.insert(w.channel, w.value);
    return out;
}

const quint32 kOption = 5;     // the Effect Option channel of the 15
}

void EffectInstance_Test::aWledRunOnceThatReleasesLetsGoOfTheDevice()
{
    Fixture *lantern = aWledLantern(m_doc, Fixture::WledTransport, 100);
    QVERIFY(lantern != nullptr);
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixture(lantern->id());
    QLCPalette *look = aStarburst(m_doc, scene, 1, true);

    EffectInstance inst(m_doc, scene->id(), look->id());
    QVERIFY(inst.isValid());
    inst.setOffStageClock(500);                         // half way through its one run
    inst.runTick();
    QHash<quint32, int> sent = sentTo(inst, lantern);
    QCOMPARE(sent.value(1), WledFixture::effectValue(lantern, "Fireworks Starburst"));
    QCOMPARE(sent.value(kOption), 128);
    QVERIFY(!inst.runDone());

    inst.setOffStageClock(1000);                        // the run is over: it lets go
    inst.runTick();
    QVERIFY(inst.runDone());
    QVERIFY(sentTo(inst, lantern).isEmpty());
    inst.setOffStageClock(5000);                        // and stays let go
    inst.runTick();
    QVERIFY(sentTo(inst, lantern).isEmpty());
}

void EffectInstance_Test::aWledRunOnceThatHoldsFreezesItOnItsOwnApiOnly()
{
    Fixture *api = aWledLantern(m_doc, Fixture::WledTransport, 100);
    QVERIFY(api != nullptr);
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixture(api->id());
    // A setting that happens to carry the freeze bit does not freeze it.
    QLCPalette *look = aStarburst(m_doc, scene, 1, false);
    look->setEffectParamValue("option", 128 + 40);

    EffectInstance inst(m_doc, scene->id(), look->id());
    inst.setOffStageClock(200);
    inst.runTick();
    QCOMPARE(sentTo(inst, api).value(kOption), 128 + 8);
    QVERIFY(!WledFixture::freezes(sentTo(inst, api).value(kOption)));

    // The run is over: everything it was sent stays, and it freezes.
    const QHash<quint32, int> running = sentTo(inst, api);
    inst.setOffStageClock(1200);
    inst.runTick();
    QVERIFY(inst.runDone());
    QHash<quint32, int> held = sentTo(inst, api);
    QVERIFY(WledFixture::freezes(held.value(kOption)));
    QCOMPARE(held.value(kOption) & 0xC0, 128);          // still Reverse
    QCOMPARE(held.value(kOption) & ~WledFixture::kFreezeOption, running.value(kOption));
    held.remove(kOption);
    QHash<quint32, int> was = running;
    was.remove(kOption);
    QCOMPARE(held, was);

    // Over DMX: WLED has no freeze. It keeps its settings and runs on.
    Fixture *dmx = aWledLantern(m_doc, Fixture::ArtNetTransport, 200);
    QVERIFY(dmx != nullptr);
    QVERIFY(!WledFixture::canFreeze(dmx) && WledFixture::canFreeze(api));
    Scene *scene2 = new Scene(m_doc);
    m_doc->addFunction(scene2);
    scene2->addFixture(dmx->id());
    QLCPalette *look2 = aStarburst(m_doc, scene2, 1, false);
    EffectInstance inst2(m_doc, scene2->id(), look2->id());
    inst2.setOffStageClock(1200);
    inst2.runTick();
    QVERIFY(inst2.runDone());
    const QHash<quint32, int> kept = sentTo(inst2, dmx);
    QCOMPARE(kept.value(1), WledFixture::effectValue(dmx, "Fireworks Starburst"));
    QCOMPARE(kept.value(kOption), 128);
}

void EffectInstance_Test::aWledRunThreeTimesEndsAfterThreeRunLengths()
{
    Fixture *lantern = aWledLantern(m_doc, Fixture::WledTransport, 100);
    QVERIFY(lantern != nullptr);
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixture(lantern->id());
    QLCPalette *look = aStarburst(m_doc, scene, 3, false);

    EffectInstance inst(m_doc, scene->id(), look->id());
    for (qint64 ms : { 0, 1000, 2000, 2999 })
    {
        inst.setOffStageClock(ms);
        inst.runTick();
        QVERIFY2(!inst.runDone(), qPrintable(QString("done at %1 ms").arg(ms)));
        QVERIFY(!WledFixture::freezes(sentTo(inst, lantern).value(kOption)));
    }
    inst.setOffStageClock(3000);
    inst.runTick();
    QVERIFY(inst.runDone());
    QVERIFY(WledFixture::freezes(sentTo(inst, lantern).value(kOption)));
}

void EffectInstance_Test::aWledBesideOtherFixturesEndsItsRunWithThem()
{
    Fixture *lantern = aWledLantern(m_doc, Fixture::WledTransport, 100);
    QVERIFY(lantern != nullptr);
    // An RGB par beside it, which runs the port.
    QLCFixtureDef *parDef = new QLCFixtureDef();
    parDef->setManufacturer("Test"); parDef->setModel("RGB");
    QLCFixtureMode *parMode = new QLCFixtureMode(parDef);
    const QLCChannel::Preset rgb[3] = { QLCChannel::IntensityRed, QLCChannel::IntensityGreen,
                                        QLCChannel::IntensityBlue };
    QLCFixtureHead parHead;
    for (int i = 0; i < 3; ++i)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(QString("c%1").arg(i));
        ch->setPreset(rgb[i]);
        parDef->addChannel(ch);
        parMode->insertChannel(ch, quint32(i));
        parHead.addChannel(quint32(i));
    }
    parMode->insertHead(-1, parHead);
    parMode->cacheHeads();
    parDef->addMode(parMode);
    Fixture *par = new Fixture(m_doc);
    par->setFixtureDefinition(parDef, parMode);
    par->setUniverse(0);
    par->setAddress(300);
    QVERIFY(m_doc->addFixture(par));
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixture(lantern->id());
    scene->addFixture(par->id());
    QLCPalette *look = aStarburst(m_doc, scene, 1, true);

    EffectInstance inst(m_doc, scene->id(), look->id());
    QCOMPARE(inst.effectiveFixtureIds(), QList<quint32>() << par->id());
    inst.setOffStageClock(500);
    inst.runTick();
    QVERIFY(!sentTo(inst, lantern).isEmpty());
    QVERIFY(!sentTo(inst, par).isEmpty());
    inst.setOffStageClock(1000);
    inst.runTick();
    QVERIFY(inst.runDone());
    // Both let go: the par's port and the lantern's own effect.
    QVERIFY(inst.dmxWrites().isEmpty());
}

void EffectInstance_Test::startingTheLookAgainUnfreezesTheWled()
{
    Fixture *lantern = aWledLantern(m_doc, Fixture::WledTransport, 100);
    QVERIFY(lantern != nullptr);
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixture(lantern->id());
    QLCPalette *look = aStarburst(m_doc, scene, 1, false);

    EffectInstance inst(m_doc, scene->id(), look->id());
    inst.setOffStageClock(1500);
    inst.runTick();
    QVERIFY(inst.runDone());
    QVERIFY(WledFixture::freezes(sentTo(inst, lantern).value(kOption)));

    // The cue fired again: the run starts over, running.
    inst.sceneStarted();
    inst.setOffStageClock(0);
    inst.runTick();
    QVERIFY(!inst.runDone());
    QCOMPARE(sentTo(inst, lantern).value(kOption), 128);
    // ...and ends again, a run later.
    inst.setOffStageClock(1000);
    inst.runTick();
    QVERIFY(inst.runDone());
    QVERIFY(WledFixture::freezes(sentTo(inst, lantern).value(kOption)));
}

void EffectInstance_Test::aLoopingWledLookIsNeverFrozen()
{
    Fixture *lantern = aWledLantern(m_doc, Fixture::WledTransport, 100);
    QVERIFY(lantern != nullptr);
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixture(lantern->id());
    QLCPalette *look = aStarburst(m_doc, scene, 0, false);

    EffectInstance inst(m_doc, scene->id(), look->id());
    for (qint64 ms : { 0, 999, 1000, 60000, 3600000 })
    {
        inst.setOffStageClock(ms);
        inst.runTick();
        QVERIFY(!inst.runDone());
        QCOMPARE(sentTo(inst, lantern).value(kOption), 128);
        QCOMPARE(sentTo(inst, lantern).value(1), WledFixture::effectValue(lantern, "Fireworks Starburst"));
    }
}

/* What a scene sets under its own values on a WLED in effect mode, so
   the last effect sent never latches on: each setting at its default,
   Solid. A WLED in a colour mode, or anything else, none. */
void EffectInstance_Test::aWledsEffectSettingsAtRestAreSolid()
{
    Fixture *lantern = aWledLantern(m_doc, Fixture::WledTransport, 100);
    QVERIFY(lantern != nullptr);
    const QList<QPair<int, int> > rest = WledFixture::settingsAtRest(lantern);
    // Each at its default (what an untouched universe holds): Solid.
    QCOMPARE(rest, (QList<QPair<int, int> >{ { 1, 0 }, { 2, 0 }, { 3, 0 }, { 4, 0 }, { 5, 0 } }));
    QVERIFY(WledFixture::settingsAtRest(m_doc->fixture(m_fixtureIds.first())).isEmpty());
    lantern->setFixtureDefinition(lantern->fixtureDef(), lantern->fixtureDef()->mode("Single DRGB (4ch)"));
    QVERIFY(WledFixture::settingsAtRest(lantern).isEmpty());
}

/* "Do we have a fire effect that goes from the bottom up?" We did -- the RGB
   Matrix Fire -- but an effect script called Fire hid it, and both are
   fire.js, so a look saved with one could come back as the other. */
void EffectInstance_Test::bothFiresAreOfferedAndEachComesBackAsItself()
{
    // Only the shipped libraries: not whatever is in this machine's home.
    QTemporaryDir home;
    const QByteArray realHome = qgetenv("HOME");
    qputenv("HOME", home.path().toUtf8());
#ifdef Q_OS_WIN
    // Windows takes the home folder from USERPROFILE, not HOME.
    const QByteArray realProfile = qgetenv("USERPROFILE");
    qputenv("USERPROFILE", home.path().toUtf8());
#endif
    EffectScriptCache cache;
    cache.addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    cache.addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "rgbscripts"), true);
    qputenv("HOME", realHome);
#ifdef Q_OS_WIN
    qputenv("USERPROFILE", realProfile);
#endif

    // Both listed: the flicker by its new name, the rising flame as Fire.
    const QStringList names = cache.scriptNames();
    QVERIFY(names.contains("Firelight"));
    QVERIFY(names.contains("Fire"));
    const QString flicker = cache.scriptPath("Firelight");
    const QString rising = cache.scriptPath("Fire");
    QVERIFY2(flicker.contains("effectscripts", Qt::CaseInsensitive), qPrintable(flicker));
    QVERIFY(EffectScriptCache::isRgbScriptPath(rising));
    QVERIFY(!EffectScriptCache::isRgbScriptPath(flicker));

    // The others both libraries have are listed twice, the RGB Matrix one so named.
    QVERIFY(names.contains("Plasma") && names.contains("Plasma (RGB Matrix)"));
    QVERIFY(names.contains("Meteor (RGB Matrix)"));

    // A look saves each under a name that brings back that one.
    QCOMPARE(EffectScriptCache::portableName(flicker), QString("fire"));
    QCOMPARE(EffectScriptCache::portableName(rising), QString("rgb:fire"));
    QCOMPARE(cache.scriptPath("fire"), flicker);         // older looks: the flicker, as before
    QCOMPARE(cache.scriptPath("rgb:fire"), rising);
    QCOMPARE(cache.scriptPath("rgb:plasma"), cache.scriptPath("Plasma (RGB Matrix)"));

    // And the rising one rises: on a column of lights, the bottom is lit
    // before the top ever is.
    // On a wall of lights eight wide, and on one bar standing up a tower (one
    // column: it was black, all of it feathered away as "edge").
    for (const int cols : { 8, 1 })
    {
    EffectScript fire;
    QVERIFY(fire.load(rising));
    QJSEngine *eng = fire.engine();
    const int rows = 16;
    QJSValue fixtures = eng->newArray(rows * cols);
    for (int i = 0; i < rows * cols; ++i)
    {
        QJSValue o = eng->newObject();
        o.setProperty("id", i);
        o.setProperty("head", 0);
        o.setProperty("hasRGB", true);
        QJSValue grid = eng->newObject();
        grid.setProperty("col", i % cols);
        grid.setProperty("row", i / cols);      // 0 is the top
        grid.setProperty("cols", cols);
        grid.setProperty("rows", rows);
        o.setProperty("grid", grid);
        fixtures.setProperty(quint32(i), o);
    }
    QJSValue state = fire.newState();
    double top = 0.0, bottom = 0.0;
    for (int tick = 0; tick < 120; ++tick)
    {
        QJSValue inputs = eng->newObject();
        inputs.setProperty("_time", tick * 0.05);
        QJSValue params = eng->newObject();
        for (const EffectScript::ParamDef &d : fire.paramDefs())
            params.setProperty(d.name, double(d.defaultValue));
        const QJSValue out = fire.callTick(fixtures, inputs, eng->newObject(), params, state, eng->newObject());
        QVERIFY(out.isArray());
        for (int i = 0; i < rows * cols; ++i)
        {
            const QJSValue o = out.property(quint32(i));
            const double lum = o.property("r").toNumber() + o.property("g").toNumber() + o.property("b").toNumber();
            (i / cols < rows / 2 ? top : bottom) += std::isfinite(lum) ? lum : 0.0;
        }
    }
    QVERIFY2(bottom > 0.0 && bottom > top * 1.5,
             qPrintable(QString("%1 wide: bottom %2 top %3").arg(cols).arg(bottom).arg(top)));
    }
}

/* A look arriving by a wipe brings its effect in by the same wipe: the
   cell the wipe has reached is lit, one it has not is dark. */
void EffectInstance_Test::anEffectArrivesByItsScenesTransition()
{
    MasterTimer timer(m_doc);
    QList<Fixture *> pars;
    for (int i = 0; i < 3; ++i)
    {
        QLCFixtureDef *def = new QLCFixtureDef();
        def->setManufacturer("Test"); def->setModel(QString("RGB %1").arg(i));
        QLCFixtureMode *mode = new QLCFixtureMode(def);
        const QLCChannel::Preset rgb[3] = { QLCChannel::IntensityRed, QLCChannel::IntensityGreen,
                                            QLCChannel::IntensityBlue };
        QLCFixtureHead head;
        for (int c = 0; c < 3; ++c)
        {
            QLCChannel *ch = new QLCChannel();
            ch->setName(QString("c%1").arg(c));
            ch->setPreset(rgb[c]);
            def->addChannel(ch);
            mode->insertChannel(ch, quint32(c));
            head.addChannel(quint32(c));
        }
        mode->insertHead(-1, head);
        mode->cacheHeads();
        def->addMode(mode);
        Fixture *fx = new Fixture(m_doc);
        fx->setFixtureDefinition(def, mode);
        fx->setUniverse(0); fx->setAddress(quint32(400 + i * 3));
        QVERIFY(m_doc->addFixture(fx));
        m_doc->monitorProperties()->setFixturePosition(fx->id(), 0, 0, QVector3D(3000.0f * i, 0.0f, 1.0f));
        pars << fx;
    }
    QLCPalette *rainbow = new QLCPalette(QLCPalette::Effect, m_doc);
    rainbow->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/rainbow.js");
    QVERIFY(m_doc->addPalette(rainbow));
    Scene *scene = new Scene(m_doc);
    for (Fixture *fx : pars)
        scene->addFixture(fx->id());
    scene->addPalette(rainbow->id());
    SceneTransition wipe;
    wipe.shape = SceneTransition::WipeToStageLeft;
    wipe.time = 2000;
    wipe.softness = 0.2;
    scene->setTransitionIn(wipe);
    m_doc->addFunction(scene);

    scene->start(&timer, FunctionParent::master());
    for (int k = 0; k < 20; ++k)            // 400 ms of the 2 s
        timer.timerTick();
    QVERIFY(scene->isRunning());

    EffectInstance inst(m_doc, scene->id(), rainbow->id());
    QVERIFY(inst.isValid());
    inst.runTick();
    QHash<quint32, int> lit;                 // fixture -> its brightest channel
    foreach (const EffectInstance::DmxWrite &w, inst.dmxWrites())
        lit[w.fixtureId] = qMax(lit.value(w.fixtureId), int(w.value));
    // 400 ms in, a 0.4 s edge: the stage-right par well up, the stage-left one not reached.
    QVERIFY2(lit.value(pars[0]->id()) > 100,
             qPrintable(QString("first %1").arg(lit.value(pars[0]->id()))));
    QCOMPARE(lit.value(pars[2]->id()), 0);
    scene->stop(FunctionParent::master());
    timer.timerTick();
}

void EffectInstance_Test::followSpotFadesAHeadThatCannotReach()
{
    MonitorProperties *props = m_doc->monitorProperties();
    Truss *tower = props->addTruss();
    tower->setType(Truss::Vertical);
    tower->setOrigin(QVector3D(1.67f, 1.372f, 0.0f));
    tower->setLength(3.048f);
    tower->setWidth(0.29f);

    // A 540/270 spot: pan and tilt in its head, the dimmer fixture-wide.
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test"); def->setModel("Spot 540/270");
    def->setType(QLCFixtureDef::MovingHead);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("3ch");
    const QLCChannel::Group groups[] = { QLCChannel::Pan, QLCChannel::Tilt, QLCChannel::Intensity };
    const char *names[] = { "Pan", "Tilt", "Dimmer" };
    for (int k = 0; k < 3; ++k)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(names[k]);
        ch->setGroup(groups[k]);
        ch->setControlByte(QLCChannel::MSB);
        def->addChannel(ch);
        mode->insertChannel(ch, k);
    }
    QLCPhysical ph;
    ph.setFocusPanMax(540);
    ph.setFocusTiltMax(270);
    mode->setPhysical(ph);
    QLCFixtureHead head;
    head.addChannel(0); head.addChannel(1);
    mode->insertHead(-1, head);
    def->addMode(mode);

    Fixture *spot = new Fixture(m_doc);
    spot->setName("SR Spot");
    spot->setFixtureDefinition(def, mode);
    spot->setAddress(100);
    QVERIFY(m_doc->addFixture(spot));
    const quint32 dimmer = spot->masterIntensityChannel();
    QCOMPARE(dimmer, quint32(2));

    // Standing on top of the tower: blind within 45 degrees of straight down.
    FixtureRigProps rp;
    rp.trussId = tower->id();
    rp.trussOffset = 3.048f;
    rp.mountingType = Truss::FloorMounted;
    props->setFixtureRigProps(spot->id(), rp);

    StageTarget *who = props->addStageTarget();
    who->setName("Vocalist");
    who->setKind(StageTarget::Kind::Person);

    QLCPalette *aim = new QLCPalette(QLCPalette::Aim, m_doc);
    aim->setStageTargetId(who->id());
    QVERIFY(m_doc->addPalette(aim));
    QLCPalette *follow = new QLCPalette(QLCPalette::Effect, m_doc);
    follow->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/followspot.js");
    follow->setEffectParamValue("fadeNearLimit", 15.0);
    QVERIFY(m_doc->addPalette(follow));

    Scene *scene = new Scene(m_doc);
    scene->setName("Solo");
    m_doc->addFunction(scene);
    scene->addFixture(spot->id());
    scene->addPalette(aim->id());
    scene->addPalette(follow->id());

    EffectInstance inst(m_doc, scene->id(), follow->id());
    QVERIFY2(inst.isValid(), "followspot.js did not load");
    inst.setParamValue("fadeNearLimit", 15.0);

    auto dimmerWrites = [&]() {
        int n = 0;
        foreach (const EffectInstance::DmxWrite &w, inst.dmxWrites())
            if (w.fixtureId == spot->id() && w.channel == dimmer)
                ++n;
        return n;
    };

    // Half a metre in front of the tower: out of reach, so it fades.
    who->setPosition(QVector3D(1.67f, 1.872f, 0.0f));
    inst.runTick();
    QVERIFY2(dimmerWrites() == 1,
             "a head aimed where it cannot reach was left lit at its limit");

    // Three metres out: 20-odd degrees to spare, past the 15 of the fade.
    who->setPosition(QVector3D(1.67f, 4.372f, 0.0f));
    inst.runTick();
    QVERIFY2(dimmerWrites() == 0,
             "a head well within reach still had its dimmer taken from the scene");

    // Fade off: never touches the dimmer, reachable or not.
    inst.setParamValue("fadeNearLimit", 0.0);
    who->setPosition(QVector3D(1.67f, 1.872f, 0.0f));
    inst.runTick();
    QCOMPARE(dimmerWrites(), 0);
}

/* A spot on a downstage pipe, the main drape across the stage, and a person
   who walks from behind it to in front of it. */
static Fixture *drapeStageSpot(Doc *doc, Scenery *&drape, StageTarget *&who)
{
    MonitorProperties *props = doc->monitorProperties();
    drape = props->addScenery();
    drape->setKind(Scenery::MainDrape);
    drape->setName("Main drape");
    drape->setWidth(10.0f);
    drape->setHeight(6.0f);
    drape->setOpeningWidth(8.0f);

    Truss *pipe = props->addTruss();
    pipe->setType(Truss::Horizontal);
    pipe->setOrigin(QVector3D(-3.0f, 4.0f, 6.0f));
    pipe->setDirection(QPointF(1.0, 0.0));
    pipe->setLength(6.0f);
    pipe->setWidth(0.29f);

    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test"); def->setModel("Spot behind the drape");
    def->setType(QLCFixtureDef::MovingHead);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("3ch");
    const QLCChannel::Group groups[] = { QLCChannel::Pan, QLCChannel::Tilt, QLCChannel::Intensity };
    const char *names[] = { "Pan", "Tilt", "Dimmer" };
    for (int k = 0; k < 3; ++k)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(names[k]);
        ch->setGroup(groups[k]);
        ch->setControlByte(QLCChannel::MSB);
        def->addChannel(ch);
        mode->insertChannel(ch, k);
    }
    QLCPhysical ph;
    ph.setFocusPanMax(540);
    ph.setFocusTiltMax(270);
    mode->setPhysical(ph);
    QLCFixtureHead head;
    head.addChannel(0); head.addChannel(1);
    mode->insertHead(-1, head);
    def->addMode(mode);

    Fixture *spot = new Fixture(doc);
    spot->setName("FOH spot");
    spot->setFixtureDefinition(def, mode);
    spot->setAddress(300);
    if (!doc->addFixture(spot))
        return nullptr;
    FixtureRigProps rp;
    rp.trussId = pipe->id();
    rp.trussOffset = 3.0f;
    rp.mountingType = Truss::TopHung;
    props->setFixtureRigProps(spot->id(), rp);

    who = props->addStageTarget();
    who->setName("Vocalist");
    who->setKind(StageTarget::Kind::Person);
    who->setPosition(QVector3D(0.0f, -3.0f, 0.0f));     // behind the drape
    return spot;
}

void EffectInstance_Test::followSpotFadesAHeadThatCannotSeeTheSubject()
{
    Scenery *drape = nullptr;
    StageTarget *who = nullptr;
    Fixture *spot = drapeStageSpot(m_doc, drape, who);
    QVERIFY(spot != nullptr);
    const quint32 dimmer = spot->masterIntensityChannel();

    QLCPalette *aim = new QLCPalette(QLCPalette::Aim, m_doc);
    aim->setStageTargetId(who->id());
    QVERIFY(m_doc->addPalette(aim));
    QLCPalette *follow = new QLCPalette(QLCPalette::Effect, m_doc);
    follow->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/followspot.js");
    QVERIFY(m_doc->addPalette(follow));

    Scene *scene = new Scene(m_doc);
    scene->setName("Solo");
    m_doc->addFunction(scene);
    scene->addFixture(spot->id());
    scene->addPalette(aim->id());
    scene->addPalette(follow->id());
    MasterTimer timer(m_doc);
    scene->start(&timer, FunctionParent::master());
    timer.timerTick();
    QVERIFY(scene->isRunning());

    EffectInstance inst(m_doc, scene->id(), follow->id());
    QVERIFY2(inst.isValid(), "followspot.js did not load");

    // The dimmer this tick wrote, as a fraction of full; -1 when it wrote none.
    auto level = [&]() {
        inst.runTick();
        foreach (const EffectInstance::DmxWrite &w, inst.dmxWrites())
            if (w.fixtureId == spot->id() && w.channel == dimmer)
                return int(w.value);
        return -1;
    };

    // Off (the default): behind the drape or not, it never touches the dimmer.
    QCOMPARE(level(), -1);
    QCOMPARE(level(), -1);

    // 100 ms: five ticks from full to dark.
    inst.setParamValue("fadeWhenBlocked", 100.0);
    int v = level();
    QVERIFY2(v > 0 && v < 255, qPrintable(QString("first blocked tick wrote %1").arg(v)));
    int prev = v;
    for (int i = 0; i < 6; ++i)
    {
        v = level();
        QVERIFY2(v <= prev, "went up while blocked");
        prev = v;
    }
    QCOMPARE(v, 0);

    // The drape flies out: it comes back up, and once full hands the dimmer back.
    drape->setState(Scenery::Flown);
    v = level();
    QVERIFY2(v > 0, "still dark with nothing in the way");
    for (int i = 0; i < 6; ++i)
        v = level();
    QCOMPARE(v, -1);

    // Down again, then the subject walks out in front of the drape.
    drape->setState(Scenery::Closed);
    for (int i = 0; i < 6; ++i)
        v = level();
    QCOMPARE(v, 0);
    who->setPosition(QVector3D(0.0f, 2.0f, 0.0f));
    for (int i = 0; i < 6; ++i)
        v = level();
    QCOMPARE(v, -1);

    // Turned off while dark: hands the dimmer straight back.
    who->setPosition(QVector3D(0.0f, -3.0f, 0.0f));
    for (int i = 0; i < 6; ++i)
        v = level();
    QCOMPARE(v, 0);
    inst.setParamValue("fadeWhenBlocked", 0.0);
    QCOMPARE(level(), -1);
    scene->stop(FunctionParent::master());
    timer.timerTick();
}

void EffectInstance_Test::aScriptIsToldWhatIsInTheWay()
{
    Scenery *drape = nullptr;
    StageTarget *who = nullptr;
    Fixture *spot = drapeStageSpot(m_doc, drape, who);
    QVERIFY(spot != nullptr);
    const quint32 dimmer = spot->masterIntensityChannel();

    // A script that reports what it is told through the dimmer.
    QTemporaryDir dir;
    QFile js(dir.filePath("sight.js"));
    QVERIFY(js.open(QIODevice::WriteOnly));
    js.write("(function() { var e = {}; e.apiVersion = 1; e.name = 'Sight';"
             " e.tick = function(fixtures) { return fixtures.map(function(f) {"
             "   var t = f.sceneTarget; if (!t) return { dimmer: 0.1 };"
             "   if (t.blocked === true && t.blockedBy === 'Main drape' && t.blockedKind === 'drape'"
             "       && t.blockedAt > 3 && t.blockedAt < 7 && t.clearance <= 0) return { dimmer: 0.25 };"
             "   if (t.blocked === false && t.blockedBy === '' && t.blockedKind === ''"
             "       && t.clearance > 0) return { dimmer: 0.75 };"
             "   return { dimmer: 0.5 }; }); }; return e; })()");
    js.close();

    QLCPalette *aim = new QLCPalette(QLCPalette::Aim, m_doc);
    aim->setStageTargetId(who->id());
    QVERIFY(m_doc->addPalette(aim));
    QLCPalette *eff = new QLCPalette(QLCPalette::Effect, m_doc);
    eff->setScriptPath(js.fileName());
    QVERIFY(m_doc->addPalette(eff));
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixture(spot->id());
    scene->addPalette(aim->id());
    scene->addPalette(eff->id());
    MasterTimer timer(m_doc);
    scene->start(&timer, FunctionParent::master());
    timer.timerTick();

    EffectInstance inst(m_doc, scene->id(), eff->id());
    QVERIFY(inst.isValid());
    auto told = [&]() {
        inst.runTick();
        foreach (const EffectInstance::DmxWrite &w, inst.dmxWrites())
            if (w.fixtureId == spot->id() && w.channel == dimmer)
                return int(w.value);
        return -1;
    };
    QCOMPARE(told(), int(qRound(255 * 0.25)));
    drape->setState(Scenery::Open);
    QCOMPARE(told(), int(qRound(255 * 0.75)));
    scene->stop(FunctionParent::master());
    timer.timerTick();
}

void EffectInstance_Test::eachArmAimsFromWhereItIs()
{
    // Two arms, each its own 16-bit pan and a tilt, on a 1 m bar.
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test"); def->setModel("Two Arm Bar");
    def->setType(QLCFixtureDef::MovingHead);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("6ch");
    for (int a = 0; a < 2; ++a)
    {
        QLCFixtureHead head;
        for (int k = 0; k < 3; ++k)
        {
            QLCChannel *ch = new QLCChannel();
            ch->setName(QString("%1 %2").arg(k == 2 ? "Tilt" : k == 1 ? "Pan fine" : "Pan").arg(a + 1));
            ch->setGroup(k == 2 ? QLCChannel::Tilt : QLCChannel::Pan);
            ch->setControlByte(k == 1 ? QLCChannel::LSB : QLCChannel::MSB);
            def->addChannel(ch);
            mode->insertChannel(ch, quint32(a * 3 + k));
            head.addChannel(quint32(a * 3 + k));
        }
        mode->insertHead(-1, head);
    }
    QLCPhysical ph;
    ph.setFocusPanMax(540);
    ph.setFocusTiltMax(270);
    ph.setWidth(1000);
    ph.setLayoutSize(QSize(2, 1));
    mode->setPhysical(ph);
    def->addMode(mode);
    Fixture *bar = new Fixture(m_doc);
    bar->setName("Bar");
    bar->setFixtureDefinition(def, mode);
    bar->setAddress(400);
    QVERIFY(m_doc->addFixture(bar));

    // Hung 3 m up; the subject just in front of it, nearer the left arm.
    MonitorProperties *props = m_doc->monitorProperties();
    props->setFixturePosition(bar->id(), 0, 0, QVector3D(0, 0, 3));
    FixtureRigProps rp;
    rp.mountingType = Truss::TopHung;
    props->setFixtureRigProps(bar->id(), rp);
    StageTarget *who = props->addStageTarget();
    who->setPosition(QVector3D(0.0f, 1.5f, 0.0f));
    QCOMPARE(AimSolver::arms(bar), QVector<int>({ 0, 1 }));

    // Each cell sends what it is told: the scene target's pan, then a point.
    QTemporaryDir dir;
    QFile js(dir.filePath("arms.js"));
    QVERIFY(js.open(QIODevice::WriteOnly));
    js.write("(function() { var e = {}; e.apiVersion = 1; e.name = 'Arms';"
             " e.params = [ { name: 'point', type: 'float', default: 0, min: 0, max: 1 } ];"
             " e.tick = function(fixtures, t, p) { return fixtures.map(function(f) {"
             "   if (p.point > 0.5) return { aimX: 0.0, aimY: 1.5, aimZ: 0.0 };"
             "   var s = f.sceneTarget; return s ? { pan: s.pan, tilt: s.tilt } : {}; }); };"
             " return e; })()");
    js.close();

    QLCPalette *aim = new QLCPalette(QLCPalette::Aim, m_doc);
    aim->setStageTargetId(who->id());
    QVERIFY(m_doc->addPalette(aim));
    QLCPalette *eff = new QLCPalette(QLCPalette::Effect, m_doc);
    eff->setScriptPath(js.fileName());
    QVERIFY(m_doc->addPalette(eff));
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixture(bar->id());
    scene->addPalette(aim->id());
    scene->addPalette(eff->id());

    EffectInstance inst(m_doc, scene->id(), eff->id());
    QVERIFY(inst.isValid());
    auto pans = [&]() {
        inst.runTick();
        QHash<quint32, int> out;     // pan channel -> its 16-bit value
        foreach (const EffectInstance::DmxWrite &w, inst.dmxWrites())
            if (w.fixtureId == bar->id())
                out[w.channel] = out.value(w.channel) + int(w.value);
        return out;
    };
    for (double point : { 0.0, 1.0 })
    {
        inst.setParamValue("point", point);
        const QHash<quint32, int> v = pans();
        QVERIFY2(v.contains(0) && v.contains(3), "both arms' pans written");
        const double pan1 = (v.value(0) * 256 + v.value(1)) / 65535.0 * 540.0;
        const double pan2 = (v.value(3) * 256 + v.value(4)) / 65535.0 * 540.0;
        // Each arm's bearing to the subject from where it is: 0.5 m apart.
        AimSolver::Frame f1, f2;
        QVERIFY(AimSolver::frameFor(m_doc, GroupHead(bar->id(), 0), f1));
        QVERIFY(AimSolver::frameFor(m_doc, GroupHead(bar->id(), 1), f2));
        QVERIFY(qAbs((f2.position - f1.position).length() - 0.5f) < 1e-3f);
        auto bearing = [](const QVector3D &from) {
            return qRadiansToDegrees(qAtan2(double(from.x()), 1.5 - double(from.y())));
        };
        const double want = qAbs(bearing(f1.position) - bearing(f2.position));
        QVERIFY2(qAbs(qAbs(pan1 - pan2) - want) < 0.5,
                 qPrintable(QString("point %1: arms at %2 and %3 degrees, want %4 apart")
                            .arg(point).arg(pan1).arg(pan2).arg(want)));
    }
}

void EffectInstance_Test::followSpotZoomsToHoldSizeOnSubject()
{
    MonitorProperties *props = m_doc->monitorProperties();
    Truss *pipe = props->addTruss();
    pipe->setType(Truss::Horizontal);
    pipe->setOrigin(QVector3D(-3.0f, 0.0f, 6.0f));
    pipe->setDirection(QPointF(1.0, 0.0));
    pipe->setLength(6.0f);
    pipe->setWidth(0.29f);

    // Pan, Tilt in the head; Dimmer and a 10-40 degree zoom fixture-wide.
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test"); def->setModel("Zoom Spot");
    def->setType(QLCFixtureDef::MovingHead);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("4ch");
    const char *names[] = { "Pan", "Tilt", "Dimmer", "Zoom" };
    for (int k = 0; k < 4; ++k)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(names[k]);
        ch->setControlByte(QLCChannel::MSB);
        if (k == 0) ch->setGroup(QLCChannel::Pan);
        else if (k == 1) ch->setGroup(QLCChannel::Tilt);
        else if (k == 2) ch->setGroup(QLCChannel::Intensity);
        else { ch->setGroup(QLCChannel::Beam); ch->setPreset(QLCChannel::BeamZoomSmallBig); }
        def->addChannel(ch);
        mode->insertChannel(ch, k);
    }
    QLCPhysical ph;
    ph.setFocusPanMax(540);
    ph.setFocusTiltMax(270);
    ph.setLensDegreesMin(10);
    ph.setLensDegreesMax(40);
    mode->setPhysical(ph);
    QLCFixtureHead head;
    head.addChannel(0); head.addChannel(1);
    mode->insertHead(-1, head);
    def->addMode(mode);

    Fixture *spot = new Fixture(m_doc);
    spot->setName("FOH Spot");
    spot->setFixtureDefinition(def, mode);
    spot->setAddress(200);
    QVERIFY(m_doc->addFixture(spot));
    const quint32 zoomCh = 3;

    FixtureRigProps rp;
    rp.trussId = pipe->id();
    rp.trussOffset = 3.0f;
    rp.mountingType = Truss::TopHung;
    props->setFixtureRigProps(spot->id(), rp);

    StageTarget *who = props->addStageTarget();
    who->setName("Vocalist");
    who->setKind(StageTarget::Kind::Person);

    QLCPalette *aim = new QLCPalette(QLCPalette::Aim, m_doc);
    aim->setStageTargetId(who->id());
    QVERIFY(m_doc->addPalette(aim));
    QLCPalette *follow = new QLCPalette(QLCPalette::Effect, m_doc);
    follow->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/followspot.js");
    QVERIFY(m_doc->addPalette(follow));

    Scene *scene = new Scene(m_doc);
    scene->setName("Solo");
    m_doc->addFunction(scene);
    scene->addFixture(spot->id());
    scene->addPalette(aim->id());
    scene->addPalette(follow->id());

    EffectInstance inst(m_doc, scene->id(), follow->id());
    QVERIFY2(inst.isValid(), "followspot.js did not load");
    inst.setParamValue("sizeOnSubject", 150.0);

    auto zoomWrite = [&](int &value) {
        int n = 0;
        foreach (const EffectInstance::DmxWrite &w, inst.dmxWrites())
            if (w.fixtureId == spot->id() && w.channel == zoomCh)
            {
                value = w.value;
                ++n;
            }
        return n;
    };
    // What the lens has to do for a 1.5 m beam at the subject, 10..40 degrees.
    auto expected = [&]() {
        AimSolver::Frame frame;
        AimSolver::frameFor(m_doc, spot->id(), frame);
        const double dist = double((props->targetAimPoint(who, true) - frame.position).length());
        const double want = 2.0 * qRadiansToDegrees(qAtan(0.75 / dist));
        return int(qBound(0.0, (want - 10.0) / 30.0, 1.0) * 255);
    };

    int value = -1;
    who->setPosition(QVector3D(0.0f, 1.0f, 0.0f));      // under the pipe: short throw
    inst.runTick();
    QCOMPARE(zoomWrite(value), 1);
    const int nearValue = value;
    QVERIFY2(qAbs(value - expected()) <= 1,
             qPrintable(QString("near: zoom %1, expected %2").arg(value).arg(expected())));
    QVERIFY2(nearValue > 0, "a close subject should need more than the narrowest beam");

    who->setPosition(QVector3D(0.0f, 5.0f, 0.0f));      // further out: zoom in
    inst.runTick();
    QCOMPARE(zoomWrite(value), 1);
    QVERIFY2(qAbs(value - expected()) <= 1,
             qPrintable(QString("far: zoom %1, expected %2").arg(value).arg(expected())));
    QVERIFY2(value < nearValue,
             qPrintable(QString("further away the beam must narrow: %1 near, %2 far")
                        .arg(nearValue).arg(value)));

    // Off: the zoom stays wherever the scene put it.
    inst.setParamValue("sizeOnSubject", 0.0);
    inst.runTick();
    QCOMPARE(zoomWrite(value), 0);
}

namespace
{
/* A follow spot on a Person from a front-of-house pipe 6 m up: one head
   with a 4-50 degree zoom (channel 3), its Aim look and the followspot. */
struct FramingRig
{
    Fixture *spot = nullptr;
    Fixture *spot2 = nullptr;   ///< framingRig(doc, true): a second head, 2.5 m stage right of it
    StageTarget *who = nullptr;
    QLCPalette *follow = nullptr;
    Scene *scene = nullptr;
};

FramingRig framingRig(Doc *doc, bool two = false)
{
    FramingRig r;
    MonitorProperties *props = doc->monitorProperties();
    Truss *pipe = props->addTruss();
    pipe->setType(Truss::Horizontal);
    pipe->setOrigin(QVector3D(-3.0f, 0.0f, 6.0f));
    pipe->setDirection(QPointF(1.0, 0.0));
    pipe->setLength(6.0f);
    pipe->setWidth(0.29f);

    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test"); def->setModel("Framing Spot");
    def->setType(QLCFixtureDef::MovingHead);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("4ch");
    const char *names[] = { "Pan", "Tilt", "Dimmer", "Zoom" };
    for (int k = 0; k < 4; ++k)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(names[k]);
        ch->setControlByte(QLCChannel::MSB);
        if (k == 0) ch->setGroup(QLCChannel::Pan);
        else if (k == 1) ch->setGroup(QLCChannel::Tilt);
        else if (k == 2) ch->setGroup(QLCChannel::Intensity);
        else { ch->setGroup(QLCChannel::Beam); ch->setPreset(QLCChannel::BeamZoomSmallBig); }
        def->addChannel(ch);
        mode->insertChannel(ch, k);
    }
    QLCPhysical ph;
    ph.setFocusPanMax(540);
    ph.setFocusTiltMax(270);
    ph.setLensDegreesMin(4);
    ph.setLensDegreesMax(50);
    mode->setPhysical(ph);
    QLCFixtureHead head;
    head.addChannel(0); head.addChannel(1);
    mode->insertHead(-1, head);
    def->addMode(mode);

    r.spot = new Fixture(doc);
    r.spot->setName("FOH Spot");
    r.spot->setFixtureDefinition(def, mode);
    r.spot->setAddress(200);
    doc->addFixture(r.spot);
    FixtureRigProps rp;
    rp.trussId = pipe->id();
    rp.trussOffset = 3.0f;
    rp.mountingType = Truss::TopHung;
    props->setFixtureRigProps(r.spot->id(), rp);
    if (two)
    {
        r.spot2 = new Fixture(doc);
        r.spot2->setName("FOH Spot 2");
        r.spot2->setFixtureDefinition(def, mode);
        r.spot2->setAddress(220);
        doc->addFixture(r.spot2);
        FixtureRigProps rp2 = rp;
        rp2.trussOffset = 0.5f;
        props->setFixtureRigProps(r.spot2->id(), rp2);
    }

    r.who = props->addStageTarget();
    r.who->setName("Lead");
    r.who->setKind(StageTarget::Kind::Person);
    r.who->setPersonHeight(1.80f);

    QLCPalette *aim = new QLCPalette(QLCPalette::Aim, doc);
    aim->setStageTargetId(r.who->id());
    doc->addPalette(aim);
    r.follow = new QLCPalette(QLCPalette::Effect, doc);
    r.follow->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/followspot.js");
    doc->addPalette(r.follow);

    r.scene = new Scene(doc);
    r.scene->setName("Follow Lead");
    doc->addFunction(r.scene);
    r.scene->addFixture(r.spot->id());
    if (r.spot2 != nullptr)
        r.scene->addFixture(r.spot2->id());
    r.scene->addPalette(aim->id());
    r.scene->addPalette(r.follow->id());
    return r;
}

int zoomWritten(EffectInstance &inst, quint32 fid)
{
    int value = -1;
    foreach (const EffectInstance::DmxWrite &w, inst.dmxWrites())
        if (w.fixtureId == fid && w.channel == 3)
            value = w.value;
    return value;
}
}

namespace
{
/* The width the Framing wants, written out here on its own (not through
   FollowSpotFraming), so the test checks the rule, not the code. */
double framedWidth(double span, double h, double level, double scale = 1.0)
{
    const double lvl = qBound(0.25, level, 1.0);
    return qMax(0.30 * h, span * h * lvl) * scale;
}

/* Where the scene aims head @p fid now -- AimSolver::sceneAims(), what
   Scene::write resolves -- with its zoom channel at @p zoom. */
QVector3D sceneAimPoint(Doc *doc, Scene *scene, Fixture *spot, int zoom)
{
    QByteArray own(4, 0);
    own[3] = char(zoom);
    spot->setOwnChannelValues(own);
    for (const AimSolver::SceneAim &a : AimSolver::sceneAims(doc, scene))
        if (a.fixtureId == spot->id())
            return a.point;
    return QVector3D(-99, -99, -99);
}
}

void EffectInstance_Test::followSpotFramesThePerson_data()
{
    QTest::addColumn<int>("framing");
    QTest::addColumn<float>("throwY");
    QTest::addColumn<double>("span");
    // The share of the height from just over the head down.
    for (const auto &f : { std::make_tuple(1, "head & shoulders", 0.40), std::make_tuple(2, "waist up", 0.60),
                           std::make_tuple(3, "full body", 1.10) })
    {
        QTest::newRow(qPrintable(QString("%1, near").arg(std::get<1>(f)))) << std::get<0>(f) << 4.0f << std::get<2>(f);
        QTest::newRow(qPrintable(QString("%1, far").arg(std::get<1>(f)))) << std::get<0>(f) << 12.0f << std::get<2>(f);
        // Almost under the pipe: the throw comes in steeper than 0.25 level.
        QTest::newRow(qPrintable(QString("%1, steep").arg(std::get<1>(f)))) << std::get<0>(f) << 0.6f << std::get<2>(f);
    }
}

void EffectInstance_Test::followSpotFramesThePerson()
{
    QFETCH(int, framing);
    QFETCH(float, throwY);
    QFETCH(double, span);
    const FramingRig r = framingRig(m_doc);
    MonitorProperties *props = m_doc->monitorProperties();
    r.who->setPosition(QVector3D(0.0f, throwY, 0.0f));
    r.follow->setEffectParamValue("framing", framing);
    QVERIFY(AimSolver::sceneFramesSubject(m_doc, r.scene));    // from the look itself, playing or not

    EffectInstance inst(m_doc, r.scene->id(), r.follow->id());
    QVERIFY2(inst.isValid(), "followspot.js did not load");
    inst.runTick();

    AimSolver::Frame frame;
    QVERIFY(AimSolver::frameFor(m_doc, r.spot->id(), frame));
    const QVector3D chest = props->targetAimPoint(r.who, true);
    const QVector3D to = chest - frame.position;
    const double dist = double(to.length());
    const double level = std::hypot(double(to.x()), double(to.y())) / dist;
    if (throwY < 1.0f)
        QVERIFY2(level < 0.25, qPrintable(QString::number(level)));
    const double h = 1.80;
    const double width = framedWidth(span, h, level);
    const double want = 2.0 * qRadiansToDegrees(qAtan(width / 2.0 / dist));
    const int expected = int(qBound(0.0, (want - 4.0) / 46.0, 1.0) * 255);
    const int zoom = zoomWritten(inst, r.spot->id());
    qInfo().noquote() << QString("framing %1 at %2 m, level %3: width %4 m, %5 deg, zoom %6 (expected %7)")
                         .arg(framing).arg(dist, 0, 'f', 2).arg(level, 0, 'f', 2).arg(width, 0, 'f', 2)
                         .arg(want, 0, 'f', 1).arg(zoom).arg(expected);
    QVERIFY2(qAbs(zoom - expected) <= 1, qPrintable(QString("zoom %1, expected %2").arg(zoom).arg(expected)));

    // The aim the scene resolves, with the zoom the effect wrote: the top
    // of the beam just over the head (1.05 of the height), whatever the
    // size, no lower than the waist.
    const double beamDeg = 4.0 + 46.0 * zoom / 255.0;
    const QVector3D aimed = sceneAimPoint(m_doc, r.scene, r.spot, zoom);
    const double radius = dist * qTan(qDegreesToRadians(beamDeg * 0.5));
    const double top = double(aimed.z()) + radius / qMax(0.25, level);
    const double waist = 0.5 * h;
    QVERIFY2(double(aimed.z()) >= waist - 0.01, qPrintable(QString::number(aimed.z())));
    if (double(aimed.z()) > waist + 0.01)
        QVERIFY2(qAbs(top - 1.05 * h) < 0.02,
                 qPrintable(QString("top of the beam at %1 m, wanted %2").arg(top).arg(1.05 * h)));
    else
        QVERIFY2(top >= 1.05 * h - 0.02, qPrintable(QString("top of the beam at %1 m").arg(top)));
    // Head and shoulders is a tight beam: it rises over the chest to keep
    // the head in (where the lens can make it that tight).
    const double chestTop = double(chest.z()) + radius / qMax(0.25, level);
    if (framing == 1 && chestTop < 1.05 * h - 0.02)
        QVERIFY2(aimed.z() > chest.z() + 0.01f,
                 qPrintable(QString("aimed %1, chest %2").arg(aimed.z()).arg(chest.z())));
}

void EffectInstance_Test::followSpotLiveSizeAndBeamAngle()
{
    const FramingRig r = framingRig(m_doc);
    MonitorProperties *props = m_doc->monitorProperties();
    r.who->setPosition(QVector3D(0.0f, 8.0f, 0.0f));
    EffectInstance inst(m_doc, r.scene->id(), r.follow->id());
    QVERIFY(inst.isValid());
    AimSolver::Frame frame;
    QVERIFY(AimSolver::frameFor(m_doc, r.spot->id(), frame));
    const QVector3D to = props->targetAimPoint(r.who, true) - frame.position;
    const double dist = double(to.length());
    const double level = std::hypot(double(to.x()), double(to.y())) / dist;
    auto forWidth = [&](double w) {
        return int(qBound(0.0, (2.0 * qRadiansToDegrees(qAtan(w / 2.0 / dist)) - 4.0) / 46.0, 1.0) * 255);
    };

    // Nothing set: the zoom is the scene's, and the aim the old rule's.
    inst.runTick();
    QCOMPARE(zoomWritten(inst, r.spot->id()), -1);
    QVERIFY(!AimSolver::sceneFramesSubject(m_doc, r.scene));

    // The pad's scale on a Framing: that much wider, from this head's own throw.
    inst.setParamValue("framing", 2);
    r.follow->setEffectParamValue("framing", 2);
    FollowSpotFraming::Pad pad;
    pad.scale = 1.2;
    inst.setFollowSpotPad(pad);
    inst.runTick();
    QVERIFY(qAbs(zoomWritten(inst, r.spot->id()) - forWidth(framedWidth(0.60, 1.80, level, 1.2))) <= 1);
    // ...and the look's own Framing Size times it.
    inst.setParamValue("framingSize", 50.0);
    inst.runTick();
    QVERIFY(qAbs(zoomWritten(inst, r.spot->id()) - forWidth(framedWidth(0.60, 1.80, level, 0.6))) <= 1);

    // A Custom width: the pad's width over the look's. Custom follows the
    // person the same way (the beam top over the head).
    inst.setParamValue("framing", 0);
    r.follow->setEffectParamValue("framing", 0);
    r.follow->setEffectParamValue("sizeOnSubject", 150.0);
    QVERIFY(AimSolver::sceneFramesSubject(m_doc, r.scene));
    inst.setParamValue("sizeOnSubject", 150.0);
    inst.setFollowSpotPad(FollowSpotFraming::Pad());
    inst.runTick();
    QVERIFY(qAbs(zoomWritten(inst, r.spot->id()) - forWidth(1.50)) <= 1);
    pad = FollowSpotFraming::Pad();
    pad.widthCm = 120.0;
    inst.setFollowSpotPad(pad);
    inst.runTick();
    QVERIFY(qAbs(zoomWritten(inst, r.spot->id()) - forWidth(1.20)) <= 1);

    // No size at all: the beam angle -- the look's, then the pad's over it.
    inst.setParamValue("sizeOnSubject", 0.0);
    inst.setParamValue("beamAngle", 20.0);
    inst.setFollowSpotPad(FollowSpotFraming::Pad());
    inst.runTick();
    QVERIFY(qAbs(zoomWritten(inst, r.spot->id()) - int((20.0 - 4.0) / 46.0 * 255)) <= 1);
    pad = FollowSpotFraming::Pad();
    pad.beamDeg = 30.0;
    inst.setFollowSpotPad(pad);
    inst.runTick();
    QVERIFY(qAbs(zoomWritten(inst, r.spot->id()) - int((30.0 - 4.0) / 46.0 * 255)) <= 1);
    // The pad's values are not the look's, nor an override (a VC store
    // never takes them).
    QVERIFY(!r.follow->effectParamValues().contains("liveBeam"));
    QVERIFY(inst.overrides().isEmpty());

    // A framed look read back from the show aims framed at once -- before
    // its effect ever plays (Edit, preview and Run the same).
    r.follow->setEffectParamValue("framing", 1);
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    {
        QXmlStreamWriter w(&buf);
        w.writeStartDocument();
        QVERIFY(r.follow->saveXML(&w));
        w.writeEndDocument();
    }
    buf.close();
    QLCPalette *loaded = new QLCPalette(QLCPalette::Effect, m_doc);
    buf.open(QIODevice::ReadOnly);
    QXmlStreamReader rd(&buf);
    rd.readNextStartElement();
    QVERIFY(loaded->loadXML(rd));
    QVERIFY(loaded->followSizesBeam());
    // Two follow-spot looks in one scene, one framed: the scene aims framed,
    // the same answer every time it is asked (no flag for them to fight over).
    QLCPalette *second = new QLCPalette(QLCPalette::Effect, m_doc);
    second->setScriptPath(r.follow->scriptPath());
    QVERIFY(m_doc->addPalette(second));
    r.scene->addPalette(second->id());
    EffectInstance other(m_doc, r.scene->id(), second->id());
    for (int k = 0; k < 5; ++k)
    {
        inst.runTick();
        other.runTick();
        QVERIFY(AimSolver::sceneFramesSubject(m_doc, r.scene));
    }
    delete loaded;
}

namespace
{
/* The MasterTimer and universe round a scene plays in, one tick at a time. */
struct Player
{
    Doc *doc;
    MasterTimer timer;
    explicit Player(Doc *d) : doc(d), timer(d) {}
    void play(int ticks)
    {
        for (int k = 0; k < ticks; ++k)
        {
            timer.timerTick();
            QList<Universe *> ua = doc->inputOutputMap()->claimUniverses();
            ua.first()->processFaders();
            doc->inputOutputMap()->releaseUniverses(false);
        }
    }
    int dmx(quint32 address)
    {
        QList<Universe *> ua = doc->inputOutputMap()->claimUniverses();
        const int v = uchar(ua.first()->preGMValues().at(int(address)));
        doc->inputOutputMap()->releaseUniverses(false);
        return v;
    }
    /* The heads lit already, by a look that stays under the cue: a follow
       spot's dark light is on its subject as the cue starts, not fading there. */
    void light(const QList<Fixture *> &heads)
    {
        Scene *up = new Scene(doc);
        doc->addFunction(up);
        for (Fixture *f : heads)
            up->setValue(f->id(), 2, 200);
        up->start(&timer, FunctionParent::master());
        play(2);
    }
};
}

void EffectInstance_Test::followSpotSizeReaimKeepsARunningFade()
{
    /* A follow-spot cue fading its heads in over 3 s, and the beam opening
       wide part way in (the zoom published to the head, as a running
       effect's is): the effect's re-aim takes the heads to the aim for the
       new beam -- lower on the person -- and the cue's fade keeps its time,
       neither cut short nor started again. */
    const FramingRig r = framingRig(m_doc);
    r.who->setPosition(QVector3D(1.5f, 8.0f, 0.0f));
    r.follow->setEffectParamValue("framing", 2);
    r.scene->setFadeInSpeed(3000);
    const quint32 tiltAt = r.spot->address() + 1;
    auto zoom = [&](int v) {
        QByteArray own(4, 0);
        own[3] = char(v);
        r.spot->setOwnChannelValues(own);
    };

    zoom(0);
    const QVector3D tightAim = AimSolver::aimPointFor(m_doc, r.spot->id(), r.who, true, true);

    Player p(m_doc);
    p.light({ r.spot });
    r.scene->start(&p.timer, FunctionParent::master());
    p.play(10);                                     // 0.2 s in
    const int early = p.dmx(tiltAt);
    zoom(255);                                      // the beam wide open (50 degrees)
    const QVector3D wideAim = AimSolver::aimPointFor(m_doc, r.spot->id(), r.who, true, true);
    QVERIFY2(wideAim.z() < tightAim.z() - 0.05f, "a wide beam aims lower on the person");
    EffectInstance inst(m_doc, r.scene->id(), r.follow->id());
    QVERIFY(inst.isValid());
    inst.runTick();                                 // the effect's own re-aim request
    p.play(15);                                     // 0.5 s in
    const int mid = p.dmx(tiltAt);
    p.play(int(2600 / MasterTimer::tick()));        // 3.1 s in: the cue's fade is over
    const int atEnd = p.dmx(tiltAt);
    p.play(200);
    const int settled = p.dmx(tiltAt);
    // The aim it went to is the wide beam's: back to the tight beam, the
    // head goes elsewhere.
    zoom(0);
    r.scene->requestReaim();
    p.play(5);
    const int tightTilt = p.dmx(tiltAt);
    qInfo() << "tilt: 0.2 s" << early << "0.5 s" << mid << "3.1 s" << atEnd << "settled" << settled
            << "| the tight beam's" << tightTilt;
    QVERIFY2(settled != early, "the heads should move in the fade");
    QVERIFY2(qAbs(settled - tightTilt) >= 1,
             qPrintable(QString("the wide beam's aim is the tight one's (%1)").arg(settled)));
    QVERIFY2(qAbs(mid - settled) > 2, qPrintable(QString("the re-aim cut the cue's fade: %1 already").arg(mid)));
    QVERIFY2(qAbs(atEnd - settled) <= 1,
             qPrintable(QString("the fade started again: %1 at 3.1 s, %2 settled").arg(atEnd).arg(settled)));
    r.scene->stop(FunctionParent::master());
    p.timer.timerTick();
}

void EffectInstance_Test::followSpotReaimsUntilTheZoomSettles()
{
    /* A framed follow spot whose zoom is still travelling after the
       effect's own few re-aim ticks (a slow lens, a depth fade-in, a slow
       tick): the heads keep re-aiming while the beam moves, so they end on
       the aim for the beam they settle on, not an in-between one. */
    const FramingRig r = framingRig(m_doc);
    r.who->setPosition(QVector3D(1.5f, 8.0f, 0.0f));
    r.follow->setEffectParamValue("framing", 2);
    const quint32 tiltAt = r.spot->address() + 1;
    auto zoom = [&](int v) {
        QByteArray own(4, 0);
        own[3] = char(v);
        r.spot->setOwnChannelValues(own);
    };
    zoom(0);
    const QVector3D tightAim = AimSolver::aimPointFor(m_doc, r.spot->id(), r.who, true, true);
    zoom(255);
    const QVector3D wideAim = AimSolver::aimPointFor(m_doc, r.spot->id(), r.who, true, true);
    QVERIFY2(wideAim.z() < tightAim.z() - 0.05f, "a wide beam aims lower on the person");
    zoom(0);

    Player p(m_doc);
    r.scene->start(&p.timer, FunctionParent::master());
    EffectInstance inst(m_doc, r.scene->id(), r.follow->id());
    QVERIFY(inst.isValid());
    for (int k = 0; k < 8; ++k)                     // its own re-aim ticks are over
    {
        inst.runTick();
        p.play(1);
    }
    p.play(100);
    const int tight = p.dmx(tiltAt);
    // The zoom opens a step a tick after that, then stops.
    for (int v = 32; v < 255; v += 32)
    {
        zoom(v);
        inst.runTick();
        p.play(1);
    }
    zoom(255);
    for (int k = 0; k < 4; ++k)
    {
        inst.runTick();
        p.play(1);
    }
    p.play(100);
    const int settled = p.dmx(tiltAt);
    // The wide beam's own aim, asked for afresh.
    r.scene->requestReaim();
    p.play(100);
    const int wide = p.dmx(tiltAt);
    qInfo() << "tilt: tight" << tight << "| after the zoom settled" << settled << "| the wide beam's" << wide;
    QVERIFY2(qAbs(wide - tight) >= 2, "the wide beam should aim elsewhere than the tight one");
    QVERIFY2(qAbs(settled - wide) <= 1,
             qPrintable(QString("the heads stayed on an in-between beam's aim: %1, the wide beam's %2")
                            .arg(settled).arg(wide)));
    r.scene->stop(FunctionParent::master());
    p.timer.timerTick();
}

void EffectInstance_Test::followSpotSizeReaimKeepsAWipe()
{
    /* A follow-spot cue arriving by a wipe: each head waits its turn. The
       effect's re-aim keeps the wait -- the late head does not start early. */
    const FramingRig r = framingRig(m_doc, true);
    r.who->setPosition(QVector3D(0.0f, 8.0f, 0.0f));
    r.follow->setEffectParamValue("framing", 2);
    SceneTransition wipe;
    wipe.shape = SceneTransition::WipeToStageLeft;
    wipe.time = 3000;
    wipe.softness = 0.2;
    r.scene->setTransitionIn(wipe);
    Player p(m_doc);
    p.light({ r.spot, r.spot2 });
    r.scene->start(&p.timer, FunctionParent::master());
    p.play(3);
    EffectInstance inst(m_doc, r.scene->id(), r.follow->id());
    QVERIFY(inst.isValid());
    for (int k = 0; k < 4; ++k)
    {
        inst.runTick();
        p.play(1);
    }
    p.play(5);                                      // ~0.25 s in
    const int a = p.dmx(r.spot->address()), b = p.dmx(r.spot2->address());
    p.play(300);
    const int aEnd = p.dmx(r.spot->address()), bEnd = p.dmx(r.spot2->address());
    qInfo() << "0.25 s in: head 1" << a << "->" << aEnd << ", head 2" << b << "->" << bEnd;
    // One head is on its way, the other still waiting where it started.
    const bool aWaits = a == 0 && aEnd != 0, bWaits = b == 0 && bEnd != 0;
    QVERIFY2(aWaits != bWaits, qPrintable(QString("the wipe's order is gone: %1 and %2").arg(a).arg(b)));
    r.scene->stop(FunctionParent::master());
    p.timer.timerTick();
}

void EffectInstance_Test::followSpotSizeReaimKeepsACrossfade()
{
    /* A follow spot as a step crossfaded by hand (a blend scene, the
       intensity half way): the re-aim keeps the morph, not a jump. */
    const FramingRig r = framingRig(m_doc);
    r.who->setPosition(QVector3D(1.5f, 8.0f, 0.0f));
    r.follow->setEffectParamValue("framing", 2);
    Scene *from = new Scene(m_doc);
    m_doc->addFunction(from);
    from->setValue(r.spot->id(), 0, 0);             // pan at 0 there
    r.scene->setBlendFunctionID(from->id());
    r.scene->adjustAttribute(0.5, Function::Intensity);
    Player p(m_doc);
    r.scene->start(&p.timer, FunctionParent::master());
    p.play(5);
    const int before = p.dmx(r.spot->address());
    EffectInstance inst(m_doc, r.scene->id(), r.follow->id());
    QVERIFY(inst.isValid());
    inst.runTick();
    p.play(5);
    const int after = p.dmx(r.spot->address());
    r.scene->adjustAttribute(1.0, Function::Intensity);
    p.play(5);
    const int full = p.dmx(r.spot->address());
    qInfo() << "crossfade half way: pan" << before << "-> after the re-aim" << after << ", at full" << full;
    QVERIFY2(before > 0 && before < full, "the crossfade should be half way");
    QVERIFY2(qAbs(after - before) <= 2, qPrintable(QString("the re-aim jumped the crossfade: %1 -> %2").arg(before).arg(after)));
    r.scene->stop(FunctionParent::master());
    p.timer.timerTick();
}

void EffectInstance_Test::aBlockingReaimStillTakesTheNewCuesFade()
{
    /* No follow spot: a GO into a new blocking re-aims a scene still in an
       older 10 s fade over the new cue's 1 s (BLOCKING.md), not the old
       fade's time left. */
    const FramingRig r = framingRig(m_doc);
    r.scene->removePalette(r.follow->id());
    r.who->setPosition(QVector3D(1.5f, 8.0f, 0.0f));
    r.scene->setFadeInSpeed(10000);
    Player p(m_doc);
    r.scene->start(&p.timer, FunctionParent::master());
    p.play(10);
    r.who->setPosition(QVector3D(-1.5f, 6.0f, 0.0f));
    r.scene->requestReaim(1000);                    // Blocking::reaimRunning
    p.play(int(1100 / MasterTimer::tick()));
    const int atOne = p.dmx(r.spot->address());
    p.play(600);
    const int settled = p.dmx(r.spot->address());
    qInfo() << "blocking re-aim: pan at 1.1 s" << atOne << ", settled" << settled;
    QVERIFY2(qAbs(atOne - settled) <= 1,
             qPrintable(QString("the move took the old fade's time: %1 at 1.1 s, %2 settled").arg(atOne).arg(settled)));
    r.scene->stop(FunctionParent::master());
    p.timer.timerTick();
}

void EffectInstance_Test::followSpotLiveFramingAimsFramed()
{
    /* A live control (a VC Effect Control: an override on the playing
       effect) on a follow spot's Framing: the Aim looks aim for what it
       plays -- set and cleared, the look edited under it, the effect
       fading out and brought back -- and the look's own once it is gone. */
    const FramingRig r = framingRig(m_doc);
    r.who->setPosition(QVector3D(0.0f, 8.0f, 0.0f));      // a long, flat-ish throw
    MonitorProperties *props = m_doc->monitorProperties();
    const float chest = props->targetAimPoint(r.who, true).z();
    // Where the scene aims the head with its tightest beam (zoom 0, 4 degrees).
    auto aimedZ = [&]() { return sceneAimPoint(m_doc, r.scene, r.spot, 0).z(); };
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    const quint32 pid = r.follow->id();

    runner->createInstancesForScene(r.scene->id());
    QVERIFY(runner->isPlaying(pid));
    QVERIFY(!r.follow->followSizesBeam());              // Custom, no width
    QCOMPARE(aimedZ(), chest);                          // a tight beam aims at the chest

    // Framed live: over the chest, the top of the beam over the head.
    QVERIFY(runner->setParamOverride(pid, "framing", 1));
    QVERIFY(r.follow->followSizesBeam());
    QVERIFY2(aimedZ() > chest + 0.01f, qPrintable(QString("%1 vs chest %2").arg(aimedZ()).arg(chest)));
    runner->clearParamOverride(pid, "framing");
    QVERIFY(!r.follow->followSizesBeam());
    QCOMPARE(aimedZ(), chest);

    // The look edited while a live control holds another of its settings:
    // what it plays now (Width on Subject held at 0, the look turned to
    // Waist Up: framed).
    QVERIFY(runner->setParamOverride(pid, "sizeOnSubject", 0.0));
    QVERIFY(!r.follow->followSizesBeam());
    r.follow->setEffectParamValue("framing", 2);
    runner->updateEffectParams(pid);
    QVERIFY(r.follow->followSizesBeam());
    r.follow->setEffectParamValue("framing", 0);
    runner->updateEffectParams(pid);
    QVERIFY(!r.follow->followSizesBeam());
    runner->clearParamOverride(pid, "sizeOnSubject");

    // Fading out it still plays its live control; GO again in the fade
    // brings it back with it, still framed.
    QVERIFY(runner->setParamOverride(pid, "framing", 3));
    r.scene->setPaletteFade(pid, 0, 2000);
    runner->destroyInstancesForScene(r.scene->id(), true);
    QVERIFY(runner->instanceForPalette(pid) != nullptr && runner->instanceForPalette(pid)->isFadingOut());
    QVERIFY(r.follow->followSizesBeam());
    runner->createInstancesForScene(r.scene->id());
    QVERIFY(runner->isPlaying(pid));
    QVERIFY(r.follow->followSizesBeam());
    QVERIFY(aimedZ() > chest + 0.01f);

    // Stopped for good (no fade): its live control goes, the look's own again.
    r.scene->setPaletteFade(pid, 0, 0);
    runner->destroyInstancesForScene(r.scene->id(), false);
    QVERIFY(runner->instanceForPalette(pid) == nullptr);
    QVERIFY(!r.follow->followSizesBeam());
    QCOMPARE(aimedZ(), chest);
}

void EffectInstance_Test::framingStraightDownIsTheSteepest()
{
    // A head straight over the person (level 0) frames as the steepest
    // throw does (0.25), never as a level one (the full span).
    FollowSpotFraming::Look l;
    l.framing = FollowSpotFraming::FullBody;
    const FollowSpotFraming::Pad pad;
    QCOMPARE(FollowSpotFraming::widthM(l, pad, 1.8, 0.0), FollowSpotFraming::widthM(l, pad, 1.8, 0.25));
    QVERIFY(FollowSpotFraming::widthM(l, pad, 1.8, 0.0) < FollowSpotFraming::widthM(l, pad, 1.8, 1.0));
    QCOMPARE(FollowSpotFraming::widthM(l, pad, 1.8, -1.0), FollowSpotFraming::widthM(l, pad, 1.8, 1.0));
}

void EffectInstance_Test::followSpotMovesEveryHeadToTheSamePoint()
{
    MonitorProperties *props = m_doc->monitorProperties();
    Truss *pipe = props->addTruss();
    pipe->setType(Truss::Horizontal);
    pipe->setOrigin(QVector3D(-3.0f, 0.0f, 6.0f));
    pipe->setDirection(QPointF(1.0, 0.0));
    pipe->setLength(6.0f);
    pipe->setWidth(0.29f);

    // 16-bit pan and tilt in the head, so where a beam lands reads to a
    // centimetre or so; the dimmer fixture-wide.
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test"); def->setModel("Spot 16bit");
    def->setType(QLCFixtureDef::MovingHead);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("5ch");
    const struct { const char *name; QLCChannel::Group group; QLCChannel::ControlByte byte; } chans[] = {
        { "Pan", QLCChannel::Pan, QLCChannel::MSB }, { "Pan fine", QLCChannel::Pan, QLCChannel::LSB },
        { "Tilt", QLCChannel::Tilt, QLCChannel::MSB }, { "Tilt fine", QLCChannel::Tilt, QLCChannel::LSB },
        { "Dimmer", QLCChannel::Intensity, QLCChannel::MSB } };
    for (int k = 0; k < 5; ++k)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(chans[k].name);
        ch->setGroup(chans[k].group);
        ch->setControlByte(chans[k].byte);
        def->addChannel(ch);
        mode->insertChannel(ch, k);
    }
    QLCPhysical ph;
    ph.setFocusPanMax(540);
    ph.setFocusTiltMax(270);
    mode->setPhysical(ph);
    QLCFixtureHead head;
    for (int k = 0; k < 4; ++k)
        head.addChannel(k);
    mode->insertHead(-1, head);
    def->addMode(mode);

    // Two of them, four metres apart on the pipe.
    QList<Fixture *> spots;
    for (int i = 0; i < 2; ++i)
    {
        Fixture *spot = new Fixture(m_doc);
        spot->setName(QString("Spot %1").arg(i + 1));
        spot->setFixtureDefinition(def, mode);
        spot->setUniverse(0);
        spot->setAddress(100 + 10 * i);
        QVERIFY(m_doc->addFixture(spot));
        FixtureRigProps rp;
        rp.trussId = pipe->id();
        rp.trussOffset = i == 0 ? 1.0f : 5.0f;
        rp.mountingType = Truss::TopHung;
        props->setFixtureRigProps(spot->id(), rp);
        spots << spot;
    }

    StageTarget *who = props->addStageTarget();
    who->setName("Vocalist");
    who->setKind(StageTarget::Kind::Person);
    who->setPosition(QVector3D(0.0f, 2.0f, 0.0f));

    QLCPalette *aim = new QLCPalette(QLCPalette::Aim, m_doc);
    aim->setStageTargetId(who->id());
    QVERIFY(m_doc->addPalette(aim));
    QLCPalette *follow = new QLCPalette(QLCPalette::Effect, m_doc);
    follow->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/followspot.js");
    QVERIFY(m_doc->addPalette(follow));
    Scene *scene = new Scene(m_doc);
    scene->setName("Solo");
    m_doc->addFunction(scene);
    for (Fixture *spot : spots)
        scene->addFixture(spot->id());
    scene->addPalette(aim->id());
    scene->addPalette(follow->id());

    MasterTimer timer(m_doc);
    auto play = [&]() {
        for (int k = 0; k < 5; ++k)
        {
            timer.timerTick();
            QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
            ua.first()->processFaders();
            m_doc->inputOutputMap()->releaseUniverses(false);
        }
    };
    // Where a head's beam passes nearest @p point, by its pan and tilt as DMX
    // has them: metres off.
    auto missBy = [&](Fixture *spot, const QVector3D &point) {
        QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
        const QByteArray dmx = ua.first()->preGMValues();
        m_doc->inputOutputMap()->releaseUniverses(false);
        const int a = int(spot->address());
        const double pan16 = (uchar(dmx.at(a)) << 8) | uchar(dmx.at(a + 1));
        const double tilt16 = (uchar(dmx.at(a + 2)) << 8) | uchar(dmx.at(a + 3));
        const double pan = 540.0 * pan16 / 65535.0 - 270.0;     // centred
        const double tilt = 270.0 * tilt16 / 65535.0 - 135.0;
        AimSolver::Frame frame;
        if (!AimSolver::frameFor(m_doc, spot->id(), frame))
            return 1.0e9;
        QVector3D dir;
        if (!AimSolver::beamDirection(props->fixtureRigProps(spot->id()), pan, tilt, dir))
            return 1.0e9;
        const QVector3D to = point - frame.position;
        const float along = QVector3D::dotProduct(to, dir);
        if (along <= 0.0f)
            return 1.0e9;                                       // pointing away
        return double((to - along * dir).length());
    };
    // The one point both heads should be on (a person: the same for both).
    auto spotPoint = [&]() {
        const QVector3D p0 = AimSolver::aimPointFor(m_doc, spots[0]->id(), who, true);
        const QVector3D p1 = AimSolver::aimPointFor(m_doc, spots[1]->id(), who, true);
        return (p0 - p1).length() < 0.001f ? p0 : QVector3D(1.0e6f, 0.0f, 0.0f);
    };
    auto show = [](double d) { return QString::number(d, 'f', 3); };

    scene->start(&timer, FunctionParent::master());
    play();
    QVERIFY(scene->isRunning());
    const QVector3D first = spotPoint();
    QVERIFY(first.x() < 1.0e5f);
    for (Fixture *spot : spots)
        QVERIFY2(missBy(spot, first) < 0.05,
                 qPrintable(QString("%1 misses the spot by %2 m").arg(spot->name(), show(missBy(spot, first)))));

    // The effect itself leaves pan and tilt to the Aim look.
    EffectInstance inst(m_doc, scene->id(), follow->id());
    QVERIFY2(inst.isValid(), "followspot.js did not load");
    inst.runTick();
    foreach (const EffectInstance::DmxWrite &w, inst.dmxWrites())
        QVERIFY2(w.channel > 3, qPrintable(QString("the effect wrote channel %1").arg(w.channel)));

    // The follow-spot point moves (what the stick does: the target moves and
    // the look re-aims): both heads move onto the same new point.
    who->setPosition(QVector3D(1.5f, 4.0f, 0.0f));
    scene->requestReaim();
    play();
    const QVector3D moved = spotPoint();
    QVERIFY(moved.x() < 1.0e5f);
    QVERIFY((moved - first).length() > 2.0f);
    for (Fixture *spot : spots)
    {
        QVERIFY2(missBy(spot, moved) < 0.05,
                 qPrintable(QString("%1 misses the moved spot by %2 m").arg(spot->name(), show(missBy(spot, moved)))));
        QVERIFY2(missBy(spot, first) > 1.0,
                 qPrintable(QString("%1 is still on the old spot").arg(spot->name())));
    }
    inst.runTick();
    foreach (const EffectInstance::DmxWrite &w, inst.dmxWrites())
        QVERIFY2(w.channel > 3, qPrintable(QString("the effect wrote channel %1").arg(w.channel)));

    scene->stop(FunctionParent::master());
    timer.timerTick();
}

void EffectInstance_Test::followSpotInARunningCueMovesWithTheStick_data()
{
    QTest::addColumn<bool>("twoArms");
    QTest::addColumn<bool>("benchBusy");
    QTest::newRow("one head") << false << false;
    QTest::newRow("two arms") << true << false;
    // Some other scene open in the Workbench, as there nearly always is:
    // before 0.4.0 it kept the stick, and the cue's follow spot never moved.
    QTest::newRow("a scene open in the Workbench") << true << true;
}

void EffectInstance_Test::followSpotInARunningCueMovesWithTheStick()
{
    QFETCH(bool, twoArms);
    QFETCH(bool, benchBusy);

    // A mover with 16-bit pan and a tilt per arm (one arm, or two on a 1 m bar).
    const int arms = twoArms ? 2 : 1;
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test"); def->setModel(twoArms ? "Two Arm Bar" : "Spot");
    def->setType(QLCFixtureDef::MovingHead);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("ch");
    for (int a = 0; a < arms; ++a)
    {
        QLCFixtureHead head;
        for (int k = 0; k < 3; ++k)
        {
            QLCChannel *ch = new QLCChannel();
            ch->setName(QString("%1 %2").arg(k == 2 ? "Tilt" : k == 1 ? "Pan fine" : "Pan").arg(a + 1));
            ch->setGroup(k == 2 ? QLCChannel::Tilt : QLCChannel::Pan);
            ch->setControlByte(k == 1 ? QLCChannel::LSB : QLCChannel::MSB);
            def->addChannel(ch);
            mode->insertChannel(ch, quint32(a * 3 + k));
            head.addChannel(quint32(a * 3 + k));
        }
        mode->insertHead(-1, head);
    }
    QLCPhysical ph;
    ph.setFocusPanMax(540);
    ph.setFocusTiltMax(270);
    if (twoArms)
    {
        ph.setWidth(1000);
        ph.setLayoutSize(QSize(2, 1));
    }
    mode->setPhysical(ph);
    def->addMode(mode);
    Fixture *spot = new Fixture(m_doc);
    spot->setName("Spot");
    spot->setFixtureDefinition(def, mode);
    spot->setUniverse(0);
    spot->setAddress(400);
    QVERIFY(m_doc->addFixture(spot));

    // Hung 4 m up; the subject (a Person, standing still) in front of it.
    MonitorProperties *props = m_doc->monitorProperties();
    props->setFixturePosition(spot->id(), 0, 0, QVector3D(0, 0, 4));
    FixtureRigProps rp;
    rp.mountingType = Truss::TopHung;
    props->setFixtureRigProps(spot->id(), rp);
    StageTarget *who = props->addStageTarget();
    who->setName("Witch");
    who->setKind(StageTarget::Kind::Person);
    const QVector3D home(0.0f, 3.0f, benchBusy ? 0.61f : 0.0f);   // on a riser, or the floor
    who->setPosition(home);

    // The cue: a group layer with an Aim look on the subject and the follow
    // spot, played as the Show Tree plays a cue -- a collection.
    FixtureGroup *grp = new FixtureGroup(m_doc);
    grp->setName("Spots");
    QVERIFY(m_doc->addFixtureGroup(grp));
    grp->assignFixture(spot->id());
    QLCPalette *aim = new QLCPalette(QLCPalette::Aim, m_doc);
    aim->setStageTargetId(who->id());
    QVERIFY(m_doc->addPalette(aim));
    QLCPalette *follow = new QLCPalette(QLCPalette::Effect, m_doc);
    follow->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/followspot.js");
    QVERIFY(m_doc->addPalette(follow));
    Scene *scene = new Scene(m_doc);
    scene->setName("1.1.2 · Spots");
    m_doc->addFunction(scene);
    scene->addFixtureGroup(grp->id());
    scene->addPalette(aim->id());
    scene->addPalette(follow->id());
    Collection *cue = new Collection(m_doc);
    cue->setName("1.1.2");
    m_doc->addFunction(cue);
    QVERIFY(cue->addFunction(scene->id()));

    /* Its own timer, as the other tests here: the Doc's would run the
       effect runner on this thread (it is the main thread's in the app). The
       programmer is told the cue started as the Doc's timer tells it. */
    MasterTimer ownTimer(m_doc);
    MasterTimer *timer = &ownTimer;
    ProgrammerController *pc = m_doc->programmer();
    Scene *bench = nullptr;
    if (benchBusy)
    {
        // A plain scene on the same spots, open in the Workbench.
        bench = new Scene(m_doc);
        bench->setName("Wash");
        m_doc->addFunction(bench);
        bench->addFixtureGroup(grp->id());
        pc->setFocusedScene(bench->id());
    }
    else
        QVERIFY(pc->m_focusedSceneId == Function::invalidId());     // nothing open in the Workbench
    auto tick = [&]() {
        pc->applyDesignJoystick();
        timer->timerTick();
        QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
        ua.first()->processFaders();
        m_doc->inputOutputMap()->releaseUniverses(false);
    };
    auto pans = [&]() {
        QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
        const QByteArray dmx = ua.first()->preGMValues();
        m_doc->inputOutputMap()->releaseUniverses(false);
        QList<int> out;
        for (int a = 0; a < arms; ++a)
            out << ((uchar(dmx.at(400 + a * 3)) << 8) | uchar(dmx.at(400 + a * 3 + 1)));
        return out;
    };

    cue->start(timer, FunctionParent::master());
    pc->slotProgrammerFunctionStarted(cue->id());
    for (int i = 0; i < 10; ++i)
        tick();
    QVERIFY(scene->isRunning());

    // No stick: on, following the subject, which nothing moves -- said so.
    ProgrammerController::FollowSpotStatus st = pc->followSpotStatus();
    QCOMPARE(int(st.state), int(ProgrammerController::FollowSpotStatus::NoStick));
    QCOMPARE(st.sceneId, scene->id());
    QCOMPARE(st.targetId, who->id());
    QVERIFY(st.live);
    QVERIFY2(pc->followSpotStatusText().contains("doesn't move"), qPrintable(pc->followSpotStatusText()));
    const QList<int> still = pans();
    for (int i = 0; i < 10; ++i)
        tick();
    QCOMPARE(pans(), still);

    // A stick, held right: every arm's pan moves on every tick.
    pc->bindPanAxis();
    pc->slotControllerInputChanged(9, 0, 128, QString());
    pc->bindTiltAxis();
    pc->slotControllerInputChanged(9, 1, 128, QString());
    tick();
    QCOMPARE(int(pc->followSpotStatus().state), int(ProgrammerController::FollowSpotStatus::Holding));
    pc->slotControllerInputChanged(9, 0, 230, QString());
    tick();
    tick();
    QList<int> last = pans();
    for (int i = 0; i < 40; ++i)
    {
        tick();
        const QList<int> now = pans();
        for (int a = 0; a < arms; ++a)
            QVERIFY2(now.at(a) != last.at(a),
                     qPrintable(QString("arm %1 did not move on tick %2 (%3)").arg(a + 1).arg(i).arg(now.at(a))));
        last = now;
    }
    QVERIFY(who->positionIn(0).x() > home.x() + 0.5f);
    QCOMPARE(who->positionIn(0).z(), home.z());       // walked at her own height
    QCOMPARE(who->position(), home);                  // the show has her where it had her
    QCOMPARE(int(pc->followSpotStatus().state), int(ProgrammerController::FollowSpotStatus::Moving));
    QVERIFY2(pc->followSpotStatusText().contains("Witch"), qPrintable(pc->followSpotStatusText()));

    // The cue ends: the subject glides back where the show has it -- flying
    // a spot in a running cue never edits the show -- and the follow is off.
    pc->slotControllerInputChanged(9, 0, 128, QString());
    cue->stop(FunctionParent::master());
    pc->slotProgrammerFunctionStopped(cue->id());
    for (int i = 0; i < 70; ++i)
        tick();
    QVERIFY((who->positionIn(0) - home).length() < 1e-4f);
    if (benchBusy)
    {
        // The Workbench's scene has the stick again (it has no follow spot,
        // so it says nothing); closing it gives nothing back.
        QCOMPARE(int(pc->followSpotStatus().state), int(ProgrammerController::FollowSpotStatus::Off));
        pc->setFocusedScene(Function::invalidId());
    }
    QCOMPARE(int(pc->followSpotStatus().state), int(ProgrammerController::FollowSpotStatus::Off));
    pc->clearAxisBindings();
}

void EffectInstance_Test::followSpotKeepsItsSubjectAcrossCues_data()
{
    QTest::addColumn<QString>("how");
    QTest::newRow("Persist on: the cue ends") << "persist";
    QTest::newRow("the layer tracks into the next cue") << "tracks";
    QTest::newRow("released, Persist off") << "release";
}

/* "the target should NOT jump if persist is set on the followspot effect ..
   or if that is tracking": a subject flown in a cue stays where it was driven
   with Persist on, carries on untouched into a cue that follows it too, and
   otherwise glides back over the fade -- never in one step. */
void EffectInstance_Test::followSpotKeepsItsSubjectAcrossCues()
{
    QFETCH(QString, how);

    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test"); def->setModel("Spot");
    def->setType(QLCFixtureDef::MovingHead);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("3ch");
    QLCFixtureHead head;
    for (int k = 0; k < 3; ++k)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(k == 2 ? "Tilt" : k == 1 ? "Pan fine" : "Pan");
        ch->setGroup(k == 2 ? QLCChannel::Tilt : QLCChannel::Pan);
        ch->setControlByte(k == 1 ? QLCChannel::LSB : QLCChannel::MSB);
        def->addChannel(ch);
        mode->insertChannel(ch, quint32(k));
        head.addChannel(quint32(k));
    }
    mode->insertHead(-1, head);
    QLCPhysical ph;
    ph.setFocusPanMax(540);
    ph.setFocusTiltMax(270);
    mode->setPhysical(ph);
    def->addMode(mode);
    Fixture *spot = new Fixture(m_doc);
    spot->setFixtureDefinition(def, mode);
    spot->setUniverse(0);
    spot->setAddress(400);
    QVERIFY(m_doc->addFixture(spot));
    MonitorProperties *props = m_doc->monitorProperties();
    props->setFixturePosition(spot->id(), 0, 0, QVector3D(0, 0, 4));
    FixtureRigProps rp;
    rp.mountingType = Truss::TopHung;
    props->setFixtureRigProps(spot->id(), rp);
    StageTarget *who = props->addStageTarget();
    who->setName("Witch");
    who->setKind(StageTarget::Kind::Person);
    const QVector3D home(0.0f, 3.0f, 0.0f);
    who->setPosition(home);

    FixtureGroup *grp = new FixtureGroup(m_doc);
    QVERIFY(m_doc->addFixtureGroup(grp));
    grp->assignFixture(spot->id());
    QLCPalette *aim = new QLCPalette(QLCPalette::Aim, m_doc);
    aim->setStageTargetId(who->id());
    QVERIFY(m_doc->addPalette(aim));
    QLCPalette *follow = new QLCPalette(QLCPalette::Effect, m_doc);
    follow->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/followspot.js");
    follow->setPersistent(how == "persist");
    QVERIFY(m_doc->addPalette(follow));
    // Cue A, and cue B as the Show Tree plays a layer tracked into it: the
    // same group, the same Aim and follow spot.
    auto makeCue = [&](const QString &name) {
        Scene *sc = new Scene(m_doc);
        sc->setName(name);
        m_doc->addFunction(sc);
        sc->addFixtureGroup(grp->id());
        sc->addPalette(aim->id());
        sc->addPalette(follow->id());
        Collection *c = new Collection(m_doc);
        c->setName(name);
        m_doc->addFunction(c);
        c->addFunction(sc->id());
        return c;
    };
    Collection *cueA = makeCue("1.1.2");
    Collection *cueB = makeCue("1.1.3");

    MasterTimer ownTimer(m_doc);
    ProgrammerController *pc = m_doc->programmer();
    auto tick = [&]() {
        pc->applyDesignJoystick();
        ownTimer.timerTick();
        QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
        ua.first()->processFaders();
        m_doc->inputOutputMap()->releaseUniverses(false);
    };
    auto pan = [&]() {
        QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
        const QByteArray dmx = ua.first()->preGMValues();
        m_doc->inputOutputMap()->releaseUniverses(false);
        return (uchar(dmx.at(400)) << 8) | uchar(dmx.at(401));
    };
    auto start = [&](Collection *c) {
        c->start(&ownTimer, FunctionParent::master());
        pc->slotProgrammerFunctionStarted(c->id());
    };
    auto stop = [&](Collection *c) {
        c->stop(FunctionParent::master());
        pc->slotProgrammerFunctionStopped(c->id());
    };

    // Cue A: the stick flies the subject a good way off, then lets go.
    pc->bindPanAxis();
    pc->slotControllerInputChanged(9, 0, 128, QString());
    pc->bindTiltAxis();
    pc->slotControllerInputChanged(9, 1, 128, QString());
    start(cueA);
    for (int i = 0; i < 10; ++i)
        tick();
    pc->slotControllerInputChanged(9, 0, 250, QString());
    for (int i = 0; i < 40; ++i)
        tick();
    pc->slotControllerInputChanged(9, 0, 128, QString());
    /* Let go: it eases to a stop (0.4.2), then holds. 31 ticks keeps the
       cue change below off the tick the running cues are looked over on
       (every fifth): this test's stop() and start() are a tick apart, which
       a chaser's step never is. */
    for (int i = 0; i < 31; ++i)
        tick();
    const QVector3D driven = who->positionIn(0);
    QVERIFY((driven - home).length() > 1.0f);
    const int lastPan = pan();
    if (how == "persist")
        QVERIFY2(pc->followSpotStatusText().contains("persists"), qPrintable(pc->followSpotStatusText()));

    if (how == "tracks")
    {
        // A to B in one tick: the subject and the beam stay put.
        stop(cueA);
        start(cueB);
        tick();
        QVERIFY2(qAbs(pan() - lastPan) <= 256,
                 qPrintable(QString("the pan jumped from %1 to %2 across the cue change").arg(lastPan).arg(pan())));
        for (int i = 0; i < 70; ++i)
        {
            tick();
            QVERIFY((who->positionIn(0) - driven).length() < 1e-4f);
            QVERIFY2(qAbs(pan() - lastPan) <= 256, qPrintable(QString("pan %1, was %2").arg(pan()).arg(lastPan)));
        }
        QCOMPARE(pc->followSpotStatus().sceneId, cueB->functions().first());
        stop(cueB);
    }
    else if (how == "persist")
    {
        // The cue ends: the subject stays where it was driven, and the next
        // cue that follows it starts from there.
        stop(cueA);
        for (int i = 0; i < 70; ++i)
            tick();
        QVERIFY((who->positionIn(0) - driven).length() < 1e-4f);
        start(cueA);
        for (int i = 0; i < 20; ++i)
            tick();
        QVERIFY((who->positionIn(0) - driven).length() < 1e-4f);
        stop(cueA);
        for (int i = 0; i < 10; ++i)
            tick();
        QVERIFY((who->positionIn(0) - driven).length() < 1e-4f);
    }
    else
    {
        // Released, Persist off: back where the show has it -- over the fade
        // (1 s with no cue going on), not in one step.
        stop(cueA);
        float last = (who->positionIn(0) - home).length();
        const float span = (driven - home).length();
        int steps = 0;
        for (int i = 0; i < 70; ++i)
        {
            tick();
            const float now = (who->positionIn(0) - home).length();
            QVERIFY2(last - now <= span * 0.06f,
                     qPrintable(QString("the subject jumped %1 m in one tick").arg(last - now)));
            if (now < last - 1e-5f)
                ++steps;
            last = now;
        }
        QVERIFY2(steps >= 30, qPrintable(QString("it went back in %1 steps").arg(steps)));
        QVERIFY((who->positionIn(0) - home).length() < 1e-4f);
    }
    QCOMPARE(who->position(), home);        // whichever: the show never moved
    pc->clearAxisBindings();
}

/* "is it possible to visualize w/o patching?": an effect on a look whose
   targets are in the inventory still works out what they would do -- their
   channels are inert, so it reaches the rig view and not DMX. It skipped
   unpatched fixtures outright, so the FART bars (all unpatched) stayed dark
   under a spatial gradient that lit the patched step fronts. */
void EffectInstance_Test::anEffectRunsOnUnpatchedFixturesToo()
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test"); def->setModel("RGB1");
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    const QLCChannel::Preset pr[3] = { QLCChannel::IntensityRed, QLCChannel::IntensityGreen,
                                       QLCChannel::IntensityBlue };
    for (int c = 0; c < 3; c++)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(QString("C%1").arg(c));
        ch->setPreset(pr[c]);
        def->addChannel(ch);
        mode->insertChannel(ch, c);
    }
    QLCFixtureHead head;
    head.addChannel(0); head.addChannel(1); head.addChannel(2);
    mode->insertHead(-1, head);
    mode->cacheHeads();
    def->addMode(mode);

    Fixture *patched = new Fixture(m_doc);
    patched->setFixtureDefinition(def, mode);
    patched->setUniverse(1); patched->setAddress(0);
    QVERIFY(m_doc->addFixture(patched));
    Fixture *staged = new Fixture(m_doc);
    staged->setFixtureDefinition(def, mode);
    staged->setPatched(false);
    QVERIFY(m_doc->addFixture(staged));

    QLCPalette *red = new QLCPalette(QLCPalette::Color, m_doc);
    red->setValue(QColor(255, 0, 0));
    QVERIFY(m_doc->addPalette(red));
    QLCPalette *blue = new QLCPalette(QLCPalette::Color, m_doc);
    blue->setValue(QColor(0, 0, 255));
    QVERIFY(m_doc->addPalette(blue));
    QLCPalette *grad = new QLCPalette(QLCPalette::Effect, m_doc);
    grad->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/spatial-gradient.js");
    QVERIFY(m_doc->addPalette(grad));

    Scene *scene = new Scene(m_doc);
    scene->setName("Gradient");
    m_doc->addFunction(scene);
    scene->addFixture(patched->id());
    scene->addFixture(staged->id());
    scene->addPalette(grad->id());
    scene->addPalette(red->id());
    scene->addPalette(blue->id());

    EffectInstance inst(m_doc, scene->id(), grad->id());
    QVERIFY2(inst.isValid(), "spatial-gradient.js did not load");
    /* What the script hands back, per cell -- each lit red -- turned into
       writes: the unpatched fixture's cell is not dropped. */
    int cols = 0, rows = 0;
    const QList<EffectInstance::EffectCell> cells = inst.effectiveCells(cols, rows);
    QCOMPARE(cells.size(), 2);
    QJSEngine *js = inst.m_script.engine();
    QJSValue intents = js->newArray(quint32(cells.size()));
    for (int i = 0; i < cells.size(); ++i)
    {
        QJSValue o = js->newObject();
        o.setProperty("r", 255); o.setProperty("g", 0); o.setProperty("b", 0);
        intents.setProperty(quint32(i), o);
    }
    int forPatched = 0, forStaged = 0;
    foreach (const EffectInstance::DmxWrite &w, inst.parseIntents(intents, cells))
    {
        forPatched += (w.fixtureId == patched->id());
        forStaged += (w.fixtureId == staged->id());
    }
    QVERIFY2(forPatched > 0, "no writes at all: the intent shape is wrong");
    QVERIFY2(forStaged > 0, "the effect skipped the unpatched fixture");
}

/* "expected the rainbow chase ... only had white" -- an RGBW wash with no
   master dimmer (the Cobra Wash in 13-channel mode): Rainbow's intent brings
   a hue and dimmer 1, and the dimmer put R, G, B and W all at full. */
void EffectInstance_Test::aRainbowOnRgbwWithNoDimmerIsAHueNotWhite()
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test"); def->setModel("RGBW1");
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    const QLCChannel::Preset pr[4] = { QLCChannel::IntensityRed, QLCChannel::IntensityGreen,
                                       QLCChannel::IntensityBlue, QLCChannel::IntensityWhite };
    for (int c = 0; c < 4; c++)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(QString("C%1").arg(c));
        ch->setPreset(pr[c]);
        def->addChannel(ch);
        mode->insertChannel(ch, c);
    }
    QLCFixtureHead head;
    for (int c = 0; c < 4; c++)
        head.addChannel(quint32(c));
    mode->insertHead(-1, head);
    mode->cacheHeads();
    def->addMode(mode);
    Fixture *wash = new Fixture(m_doc);
    wash->setFixtureDefinition(def, mode);
    wash->setUniverse(1); wash->setAddress(0);
    QVERIFY(m_doc->addFixture(wash));
    QCOMPARE(wash->masterIntensityChannel(), QLCChannel::invalid());

    QLCPalette *rainbow = new QLCPalette(QLCPalette::Effect, m_doc);
    rainbow->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/rainbow.js");
    QVERIFY(m_doc->addPalette(rainbow));
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixture(wash->id());
    scene->addPalette(rainbow->id());

    EffectInstance inst(m_doc, scene->id(), rainbow->id());
    QVERIFY(inst.isValid());
    int cols = 0, rows = 0;
    const QList<EffectInstance::EffectCell> cells = inst.effectiveCells(cols, rows);
    QCOMPARE(cells.size(), 1);
    QJSEngine *js = inst.m_script.engine();
    QJSValue intents = js->newArray(1);
    QJSValue o = js->newObject();                    // what rainbow.js sends: a hue, and dimmer 1
    o.setProperty("r", 0); o.setProperty("g", 120); o.setProperty("b", 255);
    o.setProperty("dimmer", 1.0);
    intents.setProperty(0, o);
    QMap<quint32, int> out;                          // channel -> highest value written
    foreach (const EffectInstance::DmxWrite &w, inst.parseIntents(intents, cells))
        out[w.channel] = qMax(out.value(w.channel), int(w.value));
    QCOMPARE(out.value(0), 0);                       // red stays dark
    QCOMPARE(out.value(1), 120);
    QCOMPARE(out.value(2), 255);
    QCOMPARE(out.value(3), 0);                       // and white is not lit

    o.setProperty("dimmer", 0.5);                    // the dimmer dims the hue
    out.clear();
    foreach (const EffectInstance::DmxWrite &w, inst.parseIntents(intents, cells))
        out[w.channel] = qMax(out.value(w.channel), int(w.value));
    QCOMPARE(out.value(1), 60);
    QCOMPARE(out.value(2), 128);
    QCOMPARE(out.value(3), 0);

    // The colour is the effect's: written over the look's, dark channels too.
    bool redWritten = false;
    foreach (const EffectInstance::DmxWrite &w, inst.parseIntents(intents, cells))
    {
        if (w.channel <= 2)
            QVERIFY2(w.replace, "a colour effect's colour merged with the look's");
        redWritten = redWritten || w.channel == 0;
    }
    QVERIFY2(redWritten, "red at 0 left to the look");
}

/* Deleting a scene that is playing, whose look holds the only running JS
   effect (Function Manager > Delete, Build > delete, an Undo). The delete is on
   the main thread: MasterTimer::removeFunction() stopped the scene and emitted
   functionStopped while it still held the universes, the runner's stop slot
   was called directly, and tearing down its last effect claimed the universes
   again -- a non-recursive mutex, so the app froze for good (and the DMX
   output with it). A watchdog turns that hang into a failure. */
void EffectInstance_Test::deletingAPlayingSceneWithTheOnlyEffectDoesNotHang()
{
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixtureGroup(m_group->id());
    QTemporaryDir dir;
    QFile js(dir.filePath("glow.js"));
    QVERIFY(js.open(QIODevice::WriteOnly));
    js.write("(function() { var e = {}; e.apiVersion = 1; e.name = 'Glow';"
             " e.tick = function(fixtures) {"
             "   return fixtures.map(function() { return { dimmer: 1.0 }; }); };"
             " return e; })()");
    js.close();
    m_palette->setScriptPath(js.fileName());
    scene->addPalette(m_palette->id());

    // Ticked once on this (the runner's) thread: the scene plays, and its
    // start reaches the runner, which starts the effect.
    MasterTimer *timer = m_doc->masterTimer();
    scene->start(timer, FunctionParent::master());
    timer->timerTick();
    QVERIFY(scene->isRunning());
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    QVERIFY(runner->instanceForPalette(m_palette->id()) != nullptr);
    QCOMPARE(runner->m_instances.size(), 1);
    QVERIFY(runner->m_registered);

    // No stop and no tick before the delete: removeFunction() stops it.
    QSemaphore done;
    QThread *watchdog = QThread::create([&done]() {
        if (!done.tryAcquire(1, 10000))
        {
            std::fprintf(stderr, "FAIL!  : EffectInstance_Test::"
                         "deletingAPlayingSceneWithTheOnlyEffectDoesNotHang() "
                         "Doc::deleteFunction() hung (universe mutex deadlock)\n");
            std::fflush(stderr);
            std::_Exit(1);
        }
    });
    watchdog->start();
    const bool deleted = m_doc->deleteFunction(scene->id());
    done.release();
    watchdog->wait();
    delete watchdog;

    QVERIFY(deleted);
    QVERIFY(runner->m_instances.isEmpty());
    QVERIFY(!runner->m_registered);
    // The universes are free: the next tick runs.
    timer->timerTick();
}

/* "If I set a color on the entire set I see the color sweep but no rainbow" */
void EffectInstance_Test::aRainbowWithALookColourSweepsThatColour()
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test"); def->setModel("RGB3");
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    const QLCChannel::Preset pr[3] = { QLCChannel::IntensityRed, QLCChannel::IntensityGreen,
                                       QLCChannel::IntensityBlue };
    for (int c = 0; c < 3; c++)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(QString("C%1").arg(c));
        ch->setPreset(pr[c]);
        def->addChannel(ch);
        mode->insertChannel(ch, c);
    }
    QLCFixtureHead head;
    head.addChannel(0); head.addChannel(1); head.addChannel(2);
    mode->insertHead(-1, head);
    mode->cacheHeads();
    def->addMode(mode);
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    for (int i = 0; i < 4; ++i)
    {
        Fixture *fx = new Fixture(m_doc);
        fx->setFixtureDefinition(def, mode);
        fx->setUniverse(2); fx->setAddress(quint32(i * 3));
        QVERIFY(m_doc->addFixture(fx));
        scene->addFixture(fx->id());
    }
    QLCPalette *rainbow = new QLCPalette(QLCPalette::Effect, m_doc);
    rainbow->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/rainbow.js");
    QVERIFY(m_doc->addPalette(rainbow));
    scene->addPalette(rainbow->id());

    auto sample = [&](QList<QColor> &heads) {
        EffectInstance inst(m_doc, scene->id(), rainbow->id());
        QVERIFY(inst.isValid());
        inst.runTick();
        QMap<int, QColor> byHead;
        foreach (const EffectInstance::DmxWrite &w, inst.dmxWrites())
        {
            if (!byHead.contains(w.addr / 3))
                byHead.insert(w.addr / 3, QColor(0, 0, 0));
            QColor &c = byHead[w.addr / 3];
            if (w.addr % 3 == 0) c.setRed(w.value);
            else if (w.addr % 3 == 1) c.setGreen(w.value);
            else c.setBlue(w.value);
        }
        heads = byHead.values();
    };

    // The look playing: an effect owns its heads' colour only while it's on.
    scene->start(m_doc->masterTimer(), FunctionParent::master());
    for (int i = 0; i < 3; ++i)
        m_doc->masterTimer()->timerTick();
    QVERIFY(scene->isRunning());

    QList<QColor> heads;
    sample(heads);                                   // no colour: the wheel
    QCOMPARE(heads.size(), 4);
    QSet<int> hues;
    foreach (const QColor &c, heads)
        hues << c.hue() / 30;
    QString seen;
    foreach (const QColor &c, heads)
        seen += QString(" (%1 %2 %3)").arg(c.red()).arg(c.green()).arg(c.blue());
    QVERIFY2(hues.size() >= 3, qPrintable("no colour in the look: a rainbow across the heads:" + seen));

    QLCPalette *cyan = new QLCPalette(QLCPalette::Color, m_doc);
    cyan->setValue(QColor(0, 220, 255));
    QVERIFY(m_doc->addPalette(cyan));
    scene->addPalette(cyan->id());
    sample(heads);                                   // cyan: a sweep of cyan
    int brightest = 0, dimmest = 255;
    foreach (const QColor &c, heads)
    {
        QCOMPARE(c.red(), 0);
        QVERIFY2(qAbs(c.green() - c.blue() * 220 / 255) <= 2,
                 qPrintable(QString("not cyan: %1 %2 %3").arg(c.red()).arg(c.green()).arg(c.blue())));
        brightest = qMax(brightest, c.blue());
        dimmest = qMin(dimmest, c.blue());
    }
    QVERIFY2(brightest - dimmest > 100, "the cyan should sweep, bright to dark across the heads");

    // Not playing: it writes nothing -- no holding the heads black. (The
    // same look, never started; stopping this one from a timerTick() on the
    // test's thread would deadlock on the universes the tick holds.)
    Scene *idle = new Scene(m_doc);
    m_doc->addFunction(idle);
    foreach (quint32 fid, scene->fixtures())
        idle->addFixture(fid);
    idle->addPalette(rainbow->id());
    idle->addPalette(cyan->id());
    QVERIFY(!idle->isRunning());
    EffectInstance after(m_doc, idle->id(), rainbow->id());
    after.runTick();
    foreach (const EffectInstance::DmxWrite &w, after.dmxWrites())
        QVERIFY2(!(w.replace && w.value == 0), "a stopped effect holds a channel at 0");
}

/* "should I expect the lights to ballyhoo over the point of target 2? cause
   it seems to ballyhoo pointing straight down" -- a movement effect moves
   round where the look's Aim or Pan/Tilt points each head. */
void EffectInstance_Test::aMovementEffectMovesRoundWhereTheLookPoints()
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test"); def->setModel("Mover");
    def->setType(QLCFixtureDef::MovingHead);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    const QLCChannel::Preset pr[2] = { QLCChannel::PositionPan, QLCChannel::PositionTilt };
    for (int c = 0; c < 2; c++)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(c == 0 ? "Pan" : "Tilt");
        ch->setPreset(pr[c]);
        def->addChannel(ch);
        mode->insertChannel(ch, c);
    }
    QLCFixtureHead head;
    head.addChannel(0); head.addChannel(1);
    mode->insertHead(-1, head);
    mode->cacheHeads();
    def->addMode(mode);
    Fixture *mover = new Fixture(m_doc);
    mover->setFixtureDefinition(def, mode);
    mover->setUniverse(3); mover->setAddress(0);
    QVERIFY(m_doc->addFixture(mover));

    QLCPalette *bally = new QLCPalette(QLCPalette::Effect, m_doc);
    bally->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/ballyhoo.js");
    bally->setEffectParamValue("panSize", 0.0);      // no sweep: just its centre
    bally->setEffectParamValue("tiltSize", 0.0);
    QVERIFY(m_doc->addPalette(bally));

    auto centre = [&](Scene *scene, int &pan, int &tilt) {
        EffectInstance inst(m_doc, scene->id(), bally->id());
        QVERIFY(inst.isValid());
        inst.runTick();
        pan = tilt = -1;
        foreach (const EffectInstance::DmxWrite &w, inst.dmxWrites())
        {
            if (w.fixtureId != mover->id()) continue;
            if (w.channel == 0) pan = w.value;
            if (w.channel == 1) tilt = w.value;
        }
    };

    // Nothing pointing it: the middle of its range, as before.
    Scene *free = new Scene(m_doc);
    m_doc->addFunction(free);
    free->addFixture(mover->id());
    free->addPalette(bally->id());
    int pan = -1, tilt = -1;
    centre(free, pan, tilt);
    QVERIFY2(qAbs(pan - 128) <= 1 && qAbs(tilt - 128) <= 1,
             qPrintable(QString("pan %1 tilt %2").arg(pan).arg(tilt)));

    // The look points it a quarter of the way round, near the top of its tilt.
    Scene *aimed = new Scene(m_doc);
    m_doc->addFunction(aimed);
    aimed->addFixture(mover->id());
    aimed->setValue(mover->id(), 0, 64);
    aimed->setValue(mover->id(), 1, 40);
    aimed->addPalette(bally->id());
    centre(aimed, pan, tilt);
    QVERIFY2(qAbs(pan - 64) <= 1 && qAbs(tilt - 40) <= 1,
             qPrintable(QString("pan %1 tilt %2, the look points it at 64 / 40").arg(pan).arg(tilt)));
}

/* "breathe isn't applying to this set": a mover whose definition puts its
   Dimmer in its head (no master dimmer) and colours by a wheel. Breathe's
   dimmer goes to that Dimmer; its dimmed blue keeps the wheel on blue. */
void EffectInstance_Test::aDimmerInTheHeadBreathesAndTheWheelHoldsItsColour()
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test"); def->setModel("WheelSpot");
    def->setType(QLCFixtureDef::MovingHead);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    QLCChannel *pan = new QLCChannel(); pan->setName("Pan"); pan->setPreset(QLCChannel::PositionPan);
    QLCChannel *wheel = new QLCChannel(); wheel->setName("Color wheel"); wheel->setGroup(QLCChannel::Colour);
    const struct { int lo, hi; QColor c; const char *n; } wheelSlots[] = {
        { 0, 9, QColor(0, 0, 0), "Off" }, { 10, 19, QColor(255, 0, 0), "Red" },
        { 20, 29, QColor(0, 0, 255), "Blue" }, { 30, 39, QColor(255, 255, 255), "White" } };
    for (const auto &sl : wheelSlots)
    {
        QLCCapability *cap = new QLCCapability(uchar(sl.lo), uchar(sl.hi), sl.n);
        cap->setResource(0, sl.c);
        wheel->addCapability(cap);
    }
    QLCChannel *dim = new QLCChannel(); dim->setName("Dimmer"); dim->setPreset(QLCChannel::IntensityDimmer);
    QList<QLCChannel *> chans = { pan, wheel, dim };
    for (int c = 0; c < chans.size(); c++)
    {
        def->addChannel(chans.at(c));
        mode->insertChannel(chans.at(c), c);
    }
    QLCFixtureHead head;
    head.addChannel(0); head.addChannel(1); head.addChannel(2);   // the dimmer is the head's
    mode->insertHead(-1, head);
    mode->cacheHeads();
    def->addMode(mode);
    Fixture *spot = new Fixture(m_doc);
    spot->setFixtureDefinition(def, mode);
    spot->setUniverse(3); spot->setAddress(100);
    QVERIFY(m_doc->addFixture(spot));
    QCOMPARE(spot->masterIntensityChannel(), QLCChannel::invalid());

    QLCPalette *breathe = new QLCPalette(QLCPalette::Effect, m_doc);
    breathe->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/dimmer-phaser.js");
    QVERIFY(m_doc->addPalette(breathe));
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixture(spot->id());
    scene->addPalette(breathe->id());
    EffectInstance inst(m_doc, scene->id(), breathe->id());
    QVERIFY(inst.isValid());
    int cols = 0, rows = 0;
    const QList<EffectInstance::EffectCell> cells = inst.effectiveCells(cols, rows);
    QCOMPARE(cells.size(), 1);

    QJSEngine *js = inst.m_script.engine();
    QJSValue intents = js->newArray(1);
    QJSValue o = js->newObject();                    // what Breathe sends at 30 %: the look's
    o.setProperty("dimmer", 0.3);                    // blue, dimmed, and the dimmer
    o.setProperty("r", 0); o.setProperty("g", 0); o.setProperty("b", 76);
    intents.setProperty(0, o);
    int dimOut = -1, wheelOut = -1;
    foreach (const EffectInstance::DmxWrite &w, inst.parseIntents(intents, cells))
    {
        if (w.channel == 2) dimOut = w.value;
        if (w.channel == 1) wheelOut = w.value;
    }
    QVERIFY2(qAbs(dimOut - 77) <= 1, qPrintable(QString("the head's dimmer got %1").arg(dimOut)));
    QVERIFY2(wheelOut >= 20 && wheelOut <= 29,
             qPrintable(QString("a dim blue should keep the wheel on blue, not %1").arg(wheelOut)));
}

namespace
{
/* A one-head fixture of @p chans (made here), patched at @p address. */
Fixture *handBuilt(Doc *doc, const QString &model, const QList<QLCChannel *> &chans, int address)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test"); def->setModel(model);
    def->setType(QLCFixtureDef::MovingHead);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    QLCFixtureHead head;
    for (int c = 0; c < chans.size(); c++)
    {
        def->addChannel(chans.at(c));
        mode->insertChannel(chans.at(c), c);
        head.addChannel(quint32(c));
    }
    mode->insertHead(-1, head);
    mode->cacheHeads();
    def->addMode(mode);
    Fixture *f = new Fixture(doc);
    f->setFixtureDefinition(def, mode);
    f->setUniverse(3); f->setAddress(address);
    return doc->addFixture(f) ? f : nullptr;
}

QLCChannel *presetChannel(const QString &name, QLCChannel::Preset p)
{
    QLCChannel *ch = new QLCChannel();
    ch->setName(name);
    ch->setPreset(p);
    return ch;
}

QJSValue rgbIntent(QJSEngine *js, int r, int g, int b)
{
    QJSValue intents = js->newArray(1);
    QJSValue o = js->newObject();
    o.setProperty("r", r); o.setProperty("g", g); o.setProperty("b", b);
    intents.setProperty(0, o);
    return intents;
}
}

void EffectInstance_Test::aRainbowMixesOnCmy()
{
    // Pan, a master dimmer, cyan (+ fine), magenta, yellow: no red, green or blue.
    Fixture *cmy = handBuilt(m_doc, "CmySpot", {
        presetChannel("Pan", QLCChannel::PositionPan),
        presetChannel("Dimmer", QLCChannel::IntensityMasterDimmer),
        presetChannel("Cyan", QLCChannel::IntensityCyan),
        presetChannel("Cyan fine", QLCChannel::IntensityCyanFine),
        presetChannel("Magenta", QLCChannel::IntensityMagenta),
        presetChannel("Yellow", QLCChannel::IntensityYellow) }, 100);
    QVERIFY(cmy != nullptr);
    Fixture *par = handBuilt(m_doc, "RgbPar", {
        presetChannel("Red", QLCChannel::IntensityRed),
        presetChannel("Green", QLCChannel::IntensityGreen),
        presetChannel("Blue", QLCChannel::IntensityBlue) }, 120);
    QVERIFY(par != nullptr);

    QLCPalette *rainbow = new QLCPalette(QLCPalette::Effect, m_doc);
    rainbow->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/rainbow.js");
    QVERIFY(m_doc->addPalette(rainbow));
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixture(cmy->id());
    scene->addFixture(par->id());
    scene->addPalette(rainbow->id());
    EffectInstance inst(m_doc, scene->id(), rainbow->id());
    QVERIFY(inst.isValid());
    QVERIFY(inst.m_script.fixtureTypes().contains("rgb"));

    // The CMY spot is one of its fixtures now (it was left out: "rgb" only).
    QVERIFY(inst.effectiveFixtureIds().contains(cmy->id()));
    QVERIFY(inst.effectiveFixtureIds().contains(par->id()));

    int cols = 0, rows = 0;
    QList<EffectInstance::EffectCell> cells = inst.effectiveCells(cols, rows);
    QList<EffectInstance::EffectCell> spotCells, parCells;
    for (const EffectInstance::EffectCell &c : cells)
        (c.fixtureId == cmy->id() ? spotCells : parCells) << c;
    QCOMPARE(spotCells.size(), 1);
    QCOMPARE(parCells.size(), 1);

    QJSEngine *js = inst.m_script.engine();
    bool merged = false;                    // a filter is set, not merged highest-wins
    auto written = [&](const QList<EffectInstance::EffectCell> &on, int r, int g, int b) {
        QMap<quint32, int> out;
        for (const EffectInstance::DmxWrite &w : inst.parseIntents(rgbIntent(js, r, g, b), on))
        {
            out.insert(w.channel, w.value);
            if (w.channel >= 2 && w.fixtureId == cmy->id() && !w.replace)
                merged = true;
        }
        return out;
    };

    QMap<quint32, int> out = written(spotCells, 255, 0, 0);           // red
    QCOMPARE(out.value(2, -1), 0);          // no cyan
    QCOMPARE(out.value(4, -1), 255);        // all the magenta
    QCOMPARE(out.value(5, -1), 255);        // all the yellow
    QVERIFY2(!out.contains(3), "the cyan fine channel took a coarse value");
    QVERIFY(!out.contains(0) && !out.contains(1));

    out = written(spotCells, 0, 128, 255);                            // azure
    QCOMPARE(out.value(2, -1), 255);
    QCOMPARE(out.value(4, -1), 127);
    QCOMPARE(out.value(5, -1), 0);
    QVERIFY(!merged);

    // Black says nothing: the filters are the look's.
    QVERIFY(written(spotCells, 0, 0, 0).isEmpty());

    // The effect at half: the filters half in, toward open white.
    inst.m_envelope = 0.5f;
    out = written(spotCells, 255, 0, 0);
    QCOMPARE(out.value(2, -1), 0);
    QCOMPARE(out.value(4, -1), 128);
    inst.m_envelope = 1.0f;

    // The RGB par: red, green and blue as they always were, nothing else.
    out = written(parCells, 255, 40, 7);
    QCOMPARE(out.size(), 3);
    QCOMPARE(out.value(0), 255);
    QCOMPARE(out.value(1), 40);
    QCOMPARE(out.value(2), 7);

    /* The real script, a tick of it: a full-saturation hue on the spot is
       one filter out and one all the way in. */
    inst.m_depthFade = true;                // envelope full, not the scene's
    inst.runTick();
    QMap<quint32, int> tick;
    for (const EffectInstance::DmxWrite &w : inst.dmxWrites())
        if (w.fixtureId == cmy->id())
            tick.insert(w.channel, w.value);
    QVERIFY2(tick.contains(2) && tick.contains(4) && tick.contains(5),
             qPrintable(QString("CMY written: %1").arg(tick.size())));
    const int lo = qMin(tick.value(2), qMin(tick.value(4), tick.value(5)));
    const int hi = qMax(tick.value(2), qMax(tick.value(4), tick.value(5)));
    QCOMPARE(lo, 0);
    QCOMPARE(hi, 255);
}

void EffectInstance_Test::aRainbowStepsAWheelToTheNearestSlot()
{
    QLCChannel *wheel = new QLCChannel();
    wheel->setName("Color wheel");
    wheel->setGroup(QLCChannel::Colour);
    const struct { int lo, hi; QColor c; const char *n; } wheelSlots[] = {
        { 0, 9, QColor(255, 255, 255), "Open" }, { 10, 19, QColor(255, 0, 0), "Red" },
        { 20, 29, QColor(255, 255, 0), "Yellow" }, { 30, 39, QColor(0, 255, 0), "Green" },
        { 40, 49, QColor(0, 0, 255), "Blue" } };
    for (const auto &sl : wheelSlots)
    {
        QLCCapability *cap = new QLCCapability(uchar(sl.lo), uchar(sl.hi), sl.n);
        cap->setResource(0, sl.c);
        wheel->addCapability(cap);
    }
    Fixture *spot = handBuilt(m_doc, "WheelSpot", {
        presetChannel("Pan", QLCChannel::PositionPan),
        presetChannel("Dimmer", QLCChannel::IntensityMasterDimmer), wheel }, 100);
    QVERIFY(spot != nullptr);

    QLCPalette *rainbow = new QLCPalette(QLCPalette::Effect, m_doc);
    rainbow->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/rainbow.js");
    QVERIFY(m_doc->addPalette(rainbow));
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixture(spot->id());
    scene->addPalette(rainbow->id());
    EffectInstance inst(m_doc, scene->id(), rainbow->id());
    QVERIFY(inst.isValid());
    int cols = 0, rows = 0;
    const QList<EffectInstance::EffectCell> cells = inst.effectiveCells(cols, rows);
    QCOMPARE(cells.size(), 1);              // a wheel-only mover runs it now

    QJSEngine *js = inst.m_script.engine();
    auto slotFor = [&](int r, int g, int b) {
        int v = -1, n = 0;
        for (const EffectInstance::DmxWrite &w : inst.parseIntents(rgbIntent(js, r, g, b), cells))
            if (w.channel == 2)
            {
                v = w.value;
                ++n;
                if (!w.snap)
                    return -2;              // a slot is written whole
            }
        return n == 1 ? v : -3;
    };
    // The hue running from red to green: red, then yellow once it crosses.
    QCOMPARE(slotFor(255, 0, 0), 14);
    QCOMPARE(slotFor(255, 100, 0), 14);
    QCOMPARE(slotFor(255, 180, 0), 24);     // crossed: nearer yellow
    QCOMPARE(slotFor(255, 255, 0), 24);
    QCOMPARE(slotFor(100, 255, 0), 34);     // and on to green
    QCOMPARE(slotFor(0, 0, 90), 44);        // a dim blue is blue, not open
    QCOMPARE(slotFor(0, 0, 0), -3);         // black leaves the wheel be

    // The slots are read once for the fixture's mode.
    QCOMPARE(inst.m_wheelSlots.size(), 1);
    QCOMPARE(inst.m_wheelSlots.value(spot->id()).second.size(), 1);
    QCOMPARE(inst.m_wheelSlots.value(spot->id()).second.first().slotList.size(), 5);
}

void EffectInstance_Test::aRainbowRunsOnTheRivaleProfile()
{
    QLCFixtureDef *def = new QLCFixtureDef();
    QCOMPARE(def->loadXML(QString(QLC_TEST_RESOURCE_ROOT) + "fixtures/Ayrton/Ayrton-Rivale-Profile.qxf"),
             QFile::NoError);
    QLCFixtureMode *mode = def->mode("Standard");
    QVERIFY(mode != nullptr);
    Fixture *rivale = new Fixture(m_doc);
    rivale->setFixtureDefinition(def, mode);
    rivale->setUniverse(3);
    rivale->setAddress(100);
    QVERIFY(m_doc->addFixture(rivale));
    int cyan = -1, magenta = -1, yellow = -1, wheel = -1;
    for (quint32 c = 0; c < rivale->channels(); ++c)
    {
        const QString n = rivale->channel(c)->name();
        if (n == "Cyan") cyan = int(c);
        else if (n == "Magenta") magenta = int(c);
        else if (n == "Yellow") yellow = int(c);
        else if (n == "Color Wheel") wheel = int(c);
    }
    QVERIFY(cyan >= 0 && magenta >= 0 && yellow >= 0 && wheel >= 0);

    QLCPalette *rainbow = new QLCPalette(QLCPalette::Effect, m_doc);
    rainbow->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/rainbow.js");
    QVERIFY(m_doc->addPalette(rainbow));
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixture(rivale->id());
    scene->addPalette(rainbow->id());
    EffectInstance inst(m_doc, scene->id(), rainbow->id());
    int cols = 0, rows = 0;
    const QList<EffectInstance::EffectCell> cells = inst.effectiveCells(cols, rows);
    QCOMPARE(cells.size(), 1);

    QMap<int, int> out;
    for (const EffectInstance::DmxWrite &w :
         inst.parseIntents(rgbIntent(inst.m_script.engine(), 0, 255, 0), cells))
        out.insert(int(w.channel), w.value);
    QCOMPARE(out.value(cyan, -1), 255);
    QCOMPARE(out.value(magenta, -1), 0);
    QCOMPARE(out.value(yellow, -1), 255);
    QVERIFY2(!out.contains(wheel), "CMY mixes it: the wheel is the look's");
}

void EffectInstance_Test::aSharedDimmerTakesItsBrightestHead()
{
    /* A two-arm beam: one master dimmer outside its heads, an RGB set in
       each. Confetti lights one arm and leaves the other dark: the dimmer is
       the lit arm's, not the lit arm's times the dark one's (which was 0, and
       the fixture stayed black). */
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test"); def->setModel("TwoArmBeam");
    def->setType(QLCFixtureDef::MovingHead);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    QLCChannel *dim = new QLCChannel(); dim->setName("Intensity"); dim->setPreset(QLCChannel::IntensityMasterDimmer);
    QList<QLCChannel *> chans = { dim };
    const QLCChannel::Preset rgb[] = { QLCChannel::IntensityRed, QLCChannel::IntensityGreen,
                                       QLCChannel::IntensityBlue };
    for (int h = 0; h < 2; h++)
        for (int k = 0; k < 3; k++)
        {
            QLCChannel *c = new QLCChannel();
            c->setName(QString("Colour %1.%2").arg(h).arg(k));
            c->setPreset(rgb[k]);
            chans << c;
        }
    for (int c = 0; c < chans.size(); c++)
    {
        def->addChannel(chans.at(c));
        mode->insertChannel(chans.at(c), c);
    }
    for (int h = 0; h < 2; h++)
    {
        QLCFixtureHead head;
        for (int k = 0; k < 3; k++)
            head.addChannel(quint32(1 + h * 3 + k));
        mode->insertHead(-1, head);
    }
    mode->cacheHeads();
    def->addMode(mode);
    Fixture *beam = new Fixture(m_doc);
    beam->setFixtureDefinition(def, mode);
    beam->setUniverse(0); beam->setAddress(20);
    QVERIFY(m_doc->addFixture(beam));
    QCOMPARE(beam->masterIntensityChannel(), quint32(0));
    QCOMPARE(beam->heads(), 2);

    QLCPalette *confetti = new QLCPalette(QLCPalette::Effect, m_doc);
    confetti->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/confetti.js");
    QVERIFY(m_doc->addPalette(confetti));
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixture(beam->id());
    scene->addPalette(confetti->id());
    EffectInstance inst(m_doc, scene->id(), confetti->id());
    QVERIFY(inst.isValid());
    int cols = 0, rows = 0;
    const QList<EffectInstance::EffectCell> cells = inst.effectiveCells(cols, rows);
    QCOMPARE(cells.size(), 2);

    QJSEngine *js = inst.m_script.engine();
    for (int lit = 0; lit < 2; lit++)          // the lit arm first, then last
    {
        QJSValue intents = js->newArray(2);
        for (int h = 0; h < 2; h++)
        {
            const int i = (cells.at(h).head == lit) ? 200 : 0;
            QJSValue o = js->newObject();
            o.setProperty("r", i); o.setProperty("g", i); o.setProperty("b", i);
            o.setProperty("dimmer", i / 255.0);
            intents.setProperty(quint32(h), o);
        }
        const QList<EffectInstance::DmxWrite> out =
            EffectScriptRunner::composeWrites(inst.parseIntents(intents, cells));
        int n = 0, dimOut = -1;
        foreach (const EffectInstance::DmxWrite &w, out)
            if (w.fixtureId == beam->id() && w.channel == 0) { ++n; dimOut = w.value; }
        QCOMPARE(n, 1);
        QVERIFY2(qAbs(dimOut - 200) <= 1,
                 qPrintable(QString("arm %1 lit: the shared dimmer got %2").arg(lit).arg(dimOut)));
    }
}

/* A wave on its way out on a pixel strip plays each pixel's red: it holds
   that pixel's green and blue at the look's, once, with that red. */
void EffectInstance_Test::aTailHoldsEachPixelsOwnColourOnce()
{
    const int pixels = 170;
    Fixture *strip = new Fixture(m_doc);
    QLCFixtureDef *def = strip->genericRGBPanelDef(pixels, Fixture::RGB, false);
    strip->setFixtureDefinition(def, strip->genericRGBPanelMode(def, Fixture::RGB, false, 1000, 100));
    strip->setUniverse(3);
    QVERIFY(m_doc->addFixture(strip));
    QCOMPARE(strip->heads(), pixels);
    QCOMPARE(strip->channels(), quint32(pixels * 3));
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    EffectInstance inst(m_doc, scene->id(), m_palette->id());
    inst.ensureSceneBaseValues();
    inst.m_sceneBaseValues.clear();
    for (quint32 c = 0; c < strip->channels(); ++c)
        inst.m_sceneBaseValues.insert((quint64(strip->id()) << 32) | c, uchar(c % 251));

    QList<EffectInstance::DmxWrite> writes;
    for (int h = 0; h < pixels; ++h)
        writes << EffectInstance::DmxWrite { 3, h * 3, 200, strip->id(), quint32(h * 3) };
    inst.holdLookUnderTail(writes);
    QCOMPARE(int(writes.size()), pixels * 3);
    QSet<quint32> seen;
    for (const EffectInstance::DmxWrite &w : std::as_const(writes))
    {
        QVERIFY(!seen.contains(w.channel));
        seen << w.channel;
        QCOMPARE(w.addr, int(w.channel));
        QCOMPARE(w.heldWith, w.channel % 3 == 0 ? -1 : int(w.channel / 3 * 3));
        QCOMPARE(int(w.value), w.channel % 3 == 0 ? 200 : int(w.channel % 251));
    }
}

void EffectInstance_Test::anEffectsDepthRampsInAndOut()
{
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixtureGroup(m_group->id());
    scene->addPalette(m_palette->id());
    EffectInstance inst(m_doc, scene->id(), m_palette->id());
    QVERIFY(!inst.hasDepthFade());
    QCOMPARE(inst.depth(), 1.0f);                   // no depth fade: full, as before

    inst.setDepthClock(0);
    inst.fadeDepthIn(1000, 0, true);
    QVERIFY(inst.hasDepthFade());
    const struct { qint64 at; float depth; } in[] = {
        { 0, 0.0f }, { 100, 0.1f }, { 250, 0.25f }, { 500, 0.5f }, { 900, 0.9f }, { 1000, 1.0f }, { 3000, 1.0f } };
    for (const auto &f : in)
    {
        inst.setDepthClock(f.at);
        QVERIFY2(qAbs(inst.depth() - f.depth) < 0.001f,
                 qPrintable(QString("at %1 ms: %2").arg(f.at).arg(inst.depth())));
    }
    QVERIFY(!inst.depthMoving());
    // Off the stage (the Blind view's own clock): as if its cue were up.
    inst.setDepthClock(250);
    inst.setOffStageClock(0);
    QCOMPARE(inst.depth(), 1.0f);
    inst.setOffStageClock(-1);
    QVERIFY(qAbs(inst.depth() - 0.25f) < 0.001f);

    inst.setDepthClock(3000);
    inst.startFadeOut(2000);
    QVERIFY(inst.isFadingOut());
    const struct { qint64 at; float depth; } out[] = {
        { 3000, 1.0f }, { 3500, 0.75f }, { 4000, 0.5f }, { 4600, 0.2f }, { 5000, 0.0f } };
    for (const auto &f : out)
    {
        inst.setDepthClock(f.at);
        QVERIFY2(qAbs(inst.depth() - f.depth) < 0.001f,
                 qPrintable(QString("at %1 ms: %2").arg(f.at).arg(inst.depth())));
        QCOMPARE(inst.fadeOutDone(), f.at >= 5000);
    }

    // The envelope stays full: the depth carries it.
    inst.setDepthClock(3500);
    inst.runTick();
    QCOMPARE(inst.m_envelope, 1.0f);

    // Started when its scene had been up a while: that much of the fade
    // has gone already.
    EffectInstance late(m_doc, scene->id(), m_palette->id());
    late.setDepthClock(10000);
    late.fadeDepthIn(1000, 400, true);
    QVERIFY(qAbs(late.depth() - 0.4f) < 0.001f);
    // No fade in: at full at once.
    EffectInstance snap(m_doc, scene->id(), m_palette->id());
    snap.fadeDepthIn(0, 0, true);
    QCOMPARE(snap.depth(), 1.0f);
}

void EffectInstance_Test::aReleaseMidFadeInFadesOutFromWhereItWas()
{
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixtureGroup(m_group->id());
    scene->addPalette(m_palette->id());
    EffectInstance inst(m_doc, scene->id(), m_palette->id());
    inst.setDepthClock(0);
    inst.fadeDepthIn(1000, 0, true);
    inst.setDepthClock(400);
    QVERIFY(qAbs(inst.depth() - 0.4f) < 0.001f);
    inst.startFadeOut(1000);                        // let go 40% of the way in
    for (const auto &f : { qMakePair(400, 0.4f), qMakePair(650, 0.3f), qMakePair(900, 0.2f),
                           qMakePair(1150, 0.1f), qMakePair(1400, 0.0f) })
    {
        inst.setDepthClock(f.first);
        QVERIFY2(qAbs(inst.depth() - f.second) < 0.001f,
                 qPrintable(QString("at %1 ms: %2, never back up to full").arg(f.first).arg(inst.depth())));
    }
    QVERIFY(inst.fadeOutDone());

    // Brought back while going: up again from where it had got to.
    EffectInstance back(m_doc, scene->id(), m_palette->id());
    back.setDepthClock(0);
    back.fadeDepthIn(0, 0, true);
    back.startFadeOut(1000);
    back.setDepthClock(700);
    QVERIFY(qAbs(back.depth() - 0.3f) < 0.001f);
    back.cancelFadeOut();
    back.fadeDepthIn(700, 0, false);
    QVERIFY(qAbs(back.depth() - 0.3f) < 0.001f);   // no dip to 0
    back.setDepthClock(1400);
    QCOMPARE(back.depth(), 1.0f);
}

/* A fixture with one Dimmer channel, a script that holds every fixture
   at half, and the runner that plays it: what the universe gets. */
static Fixture *oneDimmerFixture(Doc *doc, quint32 address)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test"); def->setModel("Dimmer");
    def->setType(QLCFixtureDef::Dimmer);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    QLCChannel *dim = new QLCChannel(); dim->setName("Dimmer"); dim->setPreset(QLCChannel::IntensityDimmer);
    def->addChannel(dim);
    mode->insertChannel(dim, 0);
    QLCFixtureHead head;
    head.addChannel(0);
    mode->insertHead(-1, head);
    mode->cacheHeads();
    def->addMode(mode);
    Fixture *fx = new Fixture(doc);
    fx->setFixtureDefinition(def, mode);
    fx->setUniverse(0);
    fx->setAddress(address);
    doc->addFixture(fx);
    return fx;
}

static QString halfDimmerScript(const QTemporaryDir &dir)
{
    QFile js(dir.filePath("half.js"));
    if (!js.open(QIODevice::WriteOnly))
        return QString();
    js.write("(function() { var e = {}; e.apiVersion = 1; e.name = 'Half';"
             " e.tick = function(fixtures) { var out = [];"
             " for (var i = 0; i < fixtures.length; i++) out.push({ dimmer: 0.5 });"
             " return out; }; return e; })()");
    js.close();
    return js.fileName();
}

void EffectInstance_Test::aDimmerEffectFadesInAndOutFrameByFrame()
{
    Fixture *fx = oneDimmerFixture(m_doc, 100);
    QTemporaryDir dir;
    m_palette->setScriptPath(halfDimmerScript(dir));
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixture(fx->id());
    scene->addPalette(m_palette->id());
    scene->setPaletteFade(m_palette->id(), 1000, 1000);

    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    runner->createInstancesForScene(scene->id());
    EffectInstance *inst = runner->instanceForPalette(m_palette->id());
    QVERIFY(inst != nullptr);
    QVERIFY(inst->hasDepthFade());
    QCOMPARE(inst->m_depthMs, 1000u);
    // Its clock pinned: the fade began at 0.
    inst->setDepthClock(0);
    inst->m_depthStartMs = 0;

    /* What is under it: the look's own level, as the scene's fader would
       put it there (an Auto fader, before the effect's Override one). */
    MasterTimer timer(m_doc);
    QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
    QSharedPointer<GenericFader> look = ua.first()->requestFader(Universe::Auto);
    m_doc->inputOutputMap()->releaseUniverses(false);
    auto setUnder = [&](int v) {
        FadeChannel fc(m_doc, fx->id(), 0);
        fc.setTarget(uint(v));
        fc.setCurrent(uint(v));
        fc.setFadeTime(0);
        look->replaceAll({ fc });
    };
    auto frame = [&](qint64 ms) {
        inst->setDepthClock(ms);
        inst->runTick();
        runner->publishWrites();
        QList<Universe *> u = m_doc->inputOutputMap()->claimUniverses();
        runner->writeDMX(&timer, u);
        u.first()->processFaders();
        const int v = uchar(u.first()->preGMValues().at(100));
        m_doc->inputOutputMap()->releaseUniverses(false);
        return v;
    };
    /* The look gives no level of its own (full, 255, the effect's base);
       at half the effect is 128. Part way in at depth d it is d of the
       way from what is under it to the look's level, times its dimmer at
       d of its depth: (u + d * (255 - u)) * (1 - d / 2). */
    auto expect = [](int under, float d) {
        return qRound((under + d * (255 - under)) * (1.0f - 0.5f * d));
    };
    setUnder(100);
    int last = -1;
    for (int ms = 0; ms <= 1000; ms += 100)
    {
        const float d = ms / 1000.0f;
        const int v = frame(ms);
        QVERIFY2(qAbs(v - expect(100, d)) <= 1,
                 qPrintable(QString("in, %1 ms: %2, wanted %3").arg(ms).arg(v).arg(expect(100, d))));
        last = v;
    }
    QCOMPARE(last, 128);                            // in: the effect alone, as without a fade
    QCOMPARE(frame(1500), 128);
    QCOMPARE(frame(0), 100);                        // depth 0: what is under it, untouched

    // Released: the look under it goes (its scene faded out), the effect
    // goes over the same time, down to nothing.
    frame(2000);
    runner->destroyInstancesForScene(scene->id(), true);
    QVERIFY(inst->isFadingOut());
    inst->m_depthStartMs = 2000;
    setUnder(0);
    for (int ms = 2000; ms <= 3000; ms += 100)
    {
        const float d = 1.0f - (ms - 2000) / 1000.0f;
        const int v = frame(ms);
        QVERIFY2(qAbs(v - expect(0, d)) <= 1,
                 qPrintable(QString("out, %1 ms: %2, wanted %3").arg(ms).arg(v).arg(expect(0, d))));
    }
    QVERIFY(inst->fadeOutDone());
    runner->slotTick();                             // reaped
    QVERIFY(runner->instanceForPalette(m_palette->id()) == nullptr);
    ua = m_doc->inputOutputMap()->claimUniverses();
    ua.first()->dismissFader(look);
    m_doc->inputOutputMap()->releaseUniverses(false);
}

void EffectInstance_Test::anEffectFollowsItsScenesFades()
{
    QTemporaryDir dir;
    m_palette->setScriptPath(halfDimmerScript(dir));
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixtureGroup(m_group->id());
    scene->addPalette(m_palette->id());
    scene->setPaletteFade(m_palette->id(), Scene::FadeFollow, Scene::FadeFollow);
    QCOMPARE(scene->paletteFadeIn(m_palette->id()), Scene::FadeFollow);
    QVERIFY(!scene->paletteFades().isEmpty());
    // As a cue starts it: its fade in and out.
    scene->m_overrideFadeInSpeed = 1500;
    scene->m_overrideFadeOutSpeed = 600;

    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    runner->createInstancesForScene(scene->id());
    EffectInstance *inst = runner->instanceForPalette(m_palette->id());
    QVERIFY(inst != nullptr);
    QVERIFY(inst->hasDepthFade());
    QCOMPARE(inst->m_depthMs, 1500u);
    QCOMPARE(inst->m_depthFrom, 0.0f);
    inst->setDepthClock(5000);                      // all the way in
    runner->destroyInstancesForScene(scene->id(), true);
    QVERIFY(inst->isFadingOut());
    QCOMPARE(inst->m_depthMs, 600u);
    QCOMPARE(inst->m_depthTo, 0.0f);

    // Back before it has gone: it comes up again from where it was.
    inst->setDepthClock(5150);
    runner->createInstancesForScene(scene->id());
    QCOMPARE(runner->instanceForPalette(m_palette->id()), inst);
    QVERIFY(!inst->isFadingOut());
    QCOMPARE(inst->m_depthTo, 1.0f);
    QVERIFY(qAbs(inst->m_depthFrom - 0.75f) < 0.001f);
    runner->destroyInstancesForScene(scene->id(), false);

    // Saved and loaded with the scene.
    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&buffer);
    scene->saveXML(&w);
    buffer.close();
    QXmlStreamReader r(buffer.data());
    r.readNextStartElement();
    Scene back(m_doc);
    QVERIFY(back.loadXML(r));
    QCOMPARE(back.paletteFadeIn(m_palette->id()), Scene::FadeFollow);
    QCOMPARE(back.paletteFadeOut(m_palette->id()), Scene::FadeFollow);
}

static constexpr int kNoEffectFades = -100;   // At Once: no fades on the scene

static QString dimmerAtScript(const QTemporaryDir &dir, const char *level)
{
    QFile js(dir.filePath(QString("dim%1.js").arg(level)));
    if (!js.open(QIODevice::WriteOnly))
        return QString();
    js.write(QByteArray("(function() { var e = {}; e.apiVersion = 1; e.name = 'At';"
             " e.tick = function(fixtures) { var out = [];"
             " for (var i = 0; i < fixtures.length; i++) out.push({ dimmer: ") + level + " });"
             " return out; }; return e; })()");
    js.close();
    return js.fileName();
}

/* The two cues of a removal: @p from plays the effect at @p level over
   its own @p fromLevel (its cue's fades in 1 s, out 0 -- as the user's
   show resolved it), @p next takes over the head at @p nextLevel with its
   cue's @p nextIn / @p nextOut and no effect. Returns the frame reader
   (ms on the depth clock -> the head's DMX), the release at @p releaseMs. */
struct RemovalRig
{
    Doc *doc;
    Fixture *fx;
    Scene *from;
    Scene *next;
    EffectInstance *inst = nullptr;
    QSharedPointer<GenericFader> look;
    MasterTimer *timer;
    void setUnder(int v)
    {
        FadeChannel fc(doc, fx->id(), 0);
        fc.setTarget(uint(v));
        fc.setCurrent(uint(v));
        fc.setFadeTime(0);
        look->replaceAll({ fc });
    }
    int frame(qint64 ms)
    {
        EffectScriptRunner *runner = doc->effectScriptRunner();
        if (runner->instanceForPalette(inst->effectPaletteId()) == inst)
        {
            inst->setDepthClock(ms);
            inst->runTick();
        }
        runner->publishWrites();
        QList<Universe *> u = doc->inputOutputMap()->claimUniverses();
        runner->writeDMX(timer, u);
        u.first()->processFaders();
        const int v = uchar(u.first()->preGMValues().at(fx->address()));
        doc->inputOutputMap()->releaseUniverses(false);
        return v;
    }
    void done()
    {
        QList<Universe *> ua = doc->inputOutputMap()->claimUniverses();
        ua.first()->dismissFader(look);
        doc->inputOutputMap()->releaseUniverses(false);
    }
};

static void setUpRemoval(RemovalRig &r, Doc *doc, QLCPalette *pal, MasterTimer *timer,
                         int fromLevel, int nextLevel, uint nextIn, uint nextOut,
                         int effIn = Scene::FadeFollow, int effOut = Scene::FadeFollow)
{
    r.doc = doc;
    r.timer = timer;
    r.fx = oneDimmerFixture(doc, 300);
    r.from = new Scene(doc);
    doc->addFunction(r.from);
    r.from->addFixture(r.fx->id());
    r.from->setValue(r.fx->id(), 0, uchar(fromLevel));
    r.from->addPalette(pal->id());
    if (effIn != kNoEffectFades)
        r.from->setPaletteFade(pal->id(), effIn, effOut);
    r.from->m_overrideFadeInSpeed = 1000;
    r.from->m_overrideFadeOutSpeed = 0;
    r.from->m_running = true;
    r.from->m_elapsed.store(10000);
    r.from->m_startOrder.store(1);

    r.next = new Scene(doc);
    doc->addFunction(r.next);
    r.next->addFixture(r.fx->id());
    r.next->setValue(r.fx->id(), 0, uchar(nextLevel));
    r.next->m_overrideFadeInSpeed = nextIn;
    r.next->m_overrideFadeOutSpeed = nextOut;
    r.next->m_running = true;
    r.next->m_elapsed.store(0);
    r.next->m_startOrder.store(2);

    EffectScriptRunner *runner = doc->effectScriptRunner();
    runner->createInstancesForScene(r.from->id());
    r.inst = runner->instanceForPalette(pal->id());
    if (r.inst != nullptr && r.inst->hasDepthFade())
    {
        r.inst->setDepthClock(0);
        r.inst->m_depthStartMs = -100000;               // all the way in
    }
    QList<Universe *> ua = doc->inputOutputMap()->claimUniverses();
    r.look = ua.first()->requestFader(Universe::Auto);
    doc->inputOutputMap()->releaseUniverses(false);
}

void EffectInstance_Test::aRemovedEffectGoesUpOnTheNextCuesFadeIn()
{
    // The user's "Third Ahhs" -> "Final": a breath held at its 5% floor
    // over a level of 250; the next cue the same level, in 3 s, out 0.
    QTemporaryDir dir;
    m_palette->setScriptPath(dimmerAtScript(dir, "0.05"));
    MasterTimer timer(m_doc);
    RemovalRig r;
    setUpRemoval(r, m_doc, m_palette, &timer, 250, 250, 3000, 0);
    QVERIFY(r.inst != nullptr);
    r.setUnder(250);
    const int held = r.frame(1000);
    QVERIFY2(qAbs(held - 13) <= 1, qPrintable(QString::number(held)));

    r.from->m_running = false;
    m_doc->effectScriptRunner()->destroyInstancesForScene(r.from->id(), true);
    // It stays, going up over the next cue's fade in: no jump.
    QCOMPARE(m_doc->effectScriptRunner()->instanceForPalette(m_palette->id()), r.inst);
    QVERIFY(r.inst->isFadingOut());
    QVERIFY(r.inst->splitRelease());
    r.inst->m_depthStartMs = 1000;
    int last = r.frame(1000);
    QVERIFY2(qAbs(last - held) <= 1, qPrintable(QString("first frame %1").arg(last)));
    for (int ms = 1100; ms <= 4000; ms += 100)
    {
        const int v = r.frame(ms);
        const float d = 1.0f - (ms - 1000) / 3000.0f;
        const int want = qRound(250 * (1.0f - d) + 12.5f * d);
        QVERIFY2(qAbs(v - want) <= 2, qPrintable(QString("%1 ms: %2, wanted %3").arg(ms).arg(v).arg(want)));
        QVERIFY2(v >= last && v - last <= 10, qPrintable(QString("%1 ms: %2 after %3").arg(ms).arg(v).arg(last)));
        last = v;
    }
    QCOMPARE(last, 250);
    QVERIFY(r.inst->fadeOutDone());
    m_doc->effectScriptRunner()->slotTick();
    QVERIFY(m_doc->effectScriptRunner()->instanceForPalette(m_palette->id()) == nullptr);
    r.done();
}

/* The same removal through the real path: both cues started by the timer,
   the first stopped by it, its stop reaching the runner as it does live.
   Function::postRun() resets the stopped scene's elapsed() before it says
   it stopped, so the scene taking over (which has ticked) was never found
   by elapsed time: the release went at the old cue's own fade out (none). */
void EffectInstance_Test::aRemovedEffectFindsTheNextCueThroughTheTimer()
{
    QTemporaryDir dir;
    m_palette->setScriptPath(dimmerAtScript(dir, "0.05"));
    Fixture *fx = oneDimmerFixture(m_doc, 300);
    Scene *from = new Scene(m_doc);
    m_doc->addFunction(from);
    from->addFixture(fx->id());
    from->setValue(fx->id(), 0, 250);
    from->addPalette(m_palette->id());
    from->setPaletteFade(m_palette->id(), Scene::FadeFollow, Scene::FadeFollow);
    Scene *next = new Scene(m_doc);
    m_doc->addFunction(next);
    next->addFixture(fx->id());
    next->setValue(fx->id(), 0, 250);

    MasterTimer *timer = m_doc->masterTimer();
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    from->start(timer, FunctionParent::master(), 0, 1000, 0);
    for (int i = 0; i < 3; ++i)
        timer->timerTick();
    QCoreApplication::processEvents();
    EffectInstance *inst = runner->instanceForPalette(m_palette->id());
    QVERIFY(inst != nullptr);
    QVERIFY(inst->hasDepthFade());
    inst->setDepthClock(0);
    inst->m_depthStartMs = -100000;                 // all the way in
    inst->runTick();                                // held at its floor

    // GO: the next cue in 3 s, out 0; the first one stops.
    next->start(timer, FunctionParent::master(), 0, 3000, 0);
    for (int i = 0; i < 3; ++i)
        timer->timerTick();
    QVERIFY(next->isRunning());
    QVERIFY(next->elapsed() > 0);
    from->stop(FunctionParent::master());
    timer->timerTick();
    QCoreApplication::processEvents();
    QVERIFY(!from->isRunning());
    QCOMPARE(from->elapsed(), 0u);                  // what hid it

    // The release goes up on the next cue's 3 s, not out at once.
    QCOMPARE(runner->instanceForPalette(m_palette->id()), inst);
    QVERIFY(inst->isFadingOut());
    QVERIFY(inst->splitRelease());
    QCOMPARE(inst->m_depthUpMs, 3000u);

    inst->setDepthClock(100000);
    runner->slotTick();
    QVERIFY(runner->instanceForPalette(m_palette->id()) == nullptr);
    next->stop(FunctionParent::master());
    timer->timerTick();
}

/* A hit fired on the same head after the GO is not the cue taking over:
   the next cue's layer is, though the hit started later. */
void EffectInstance_Test::aRemovedEffectPrefersTheNextCuesLayerToAHit()
{
    QTemporaryDir dir;
    m_palette->setScriptPath(dimmerAtScript(dir, "0.05"));
    MasterTimer timer(m_doc);
    RemovalRig r;
    setUpRemoval(r, m_doc, m_palette, &timer, 250, 250, 3000, 0);
    QVERIFY(r.inst != nullptr);
    Scene *hit = new Scene(m_doc);
    m_doc->addFunction(hit);
    hit->addFixture(r.fx->id());
    hit->setValue(r.fx->id(), 0, 255);
    hit->m_overrideFadeInSpeed = 0;
    hit->m_overrideFadeOutSpeed = 0;
    hit->m_running = true;
    hit->m_startOrder.store(3);                     // after the cue's layer
    ShowTreeController *tree = m_doc->showTree();
    tree->m_layerScenes.insert(QStringLiteral("test-layer"), r.next->id());
    tree->m_layerScenesKnown = true;
    QVERIFY(tree->isLayerScene(r.next->id()));
    QVERIFY(!tree->isLayerScene(hit->id()));

    r.setUnder(250);
    r.frame(1000);
    r.from->m_running = false;
    m_doc->effectScriptRunner()->destroyInstancesForScene(r.from->id(), true);
    QVERIFY(r.inst->isFadingOut());
    QVERIFY(r.inst->splitRelease());
    QCOMPARE(r.inst->m_depthUpMs, 3000u);           // the layer's, not the hit's 0
    r.inst->setDepthClock(100000);
    m_doc->effectScriptRunner()->slotTick();
    hit->m_running = false;
    r.done();
}

void EffectInstance_Test::aRemovedEffectGoesDownOnTheNextCuesFadeOut()
{
    // At 80% of 250 (200); the next cue at 100, in 3 s, out 1 s: down.
    QTemporaryDir dir;
    m_palette->setScriptPath(dimmerAtScript(dir, "0.8"));
    MasterTimer timer(m_doc);
    RemovalRig r;
    setUpRemoval(r, m_doc, m_palette, &timer, 250, 100, 3000, 1000);
    QVERIFY(r.inst != nullptr);
    r.setUnder(100);
    QCOMPARE(r.frame(0), 200);
    r.from->m_running = false;
    m_doc->effectScriptRunner()->destroyInstancesForScene(r.from->id(), true);
    QVERIFY(r.inst->isFadingOut());
    QVERIFY(!r.inst->splitRelease());
    QCOMPARE(r.inst->m_depthMs, 1000u);
    r.inst->m_depthStartMs = 0;
    QCOMPARE(r.frame(0), 200);
    // Half way: half way from what is under it to the look, at half its
    // dimmer (as a depth fade mixes: aDimmerEffectFadesInAndOutFrameByFrame).
    const int half = r.frame(500);
    QVERIFY2(qAbs(half - qRound((100 + 0.5f * 150) * (1.0f - 0.5f * 0.2f))) <= 2,
             qPrintable(QString::number(half)));
    QCOMPARE(r.frame(1000), 100);
    QVERIFY(r.inst->fadeOutDone());
    m_doc->effectScriptRunner()->slotTick();
    r.done();
}

void EffectInstance_Test::aRemovedLoopFadesFromItsCurrentValue()
{
    // A loop caught at 40% (100 of 250), the next cue at 250 in 2 s.
    QTemporaryDir dir;
    m_palette->setScriptPath(dimmerAtScript(dir, "0.4"));
    MasterTimer timer(m_doc);
    RemovalRig r;
    setUpRemoval(r, m_doc, m_palette, &timer, 250, 250, 2000, 0);
    QVERIFY(r.inst != nullptr);
    r.setUnder(250);
    QCOMPARE(r.frame(0), 100);
    r.from->m_running = false;
    m_doc->effectScriptRunner()->destroyInstancesForScene(r.from->id(), true);
    QVERIFY(r.inst->isFadingOut());
    r.inst->m_depthStartMs = 0;
    QCOMPARE(r.frame(0), 100);
    QVERIFY(qAbs(r.frame(1000) - 175) <= 2);
    QCOMPARE(r.frame(2000), 250);
    m_doc->effectScriptRunner()->slotTick();
    r.done();
}

void EffectInstance_Test::aRemovedEffectWithOwnTimesOrAtOnceKeepsThem()
{
    QTemporaryDir dir;
    m_palette->setScriptPath(dimmerAtScript(dir, "0.05"));
    MasterTimer timer(m_doc);
    {
        // Own Times: in 0.5 s, out 2 s -- out over its 2 s, whatever the next cue's.
        RemovalRig r;
        setUpRemoval(r, m_doc, m_palette, &timer, 250, 250, 3000, 0, 500, 2000);
        QVERIFY(r.inst != nullptr);
        r.from->m_running = false;
        m_doc->effectScriptRunner()->destroyInstancesForScene(r.from->id(), true);
        QVERIFY(r.inst->isFadingOut());
        QVERIFY(!r.inst->splitRelease());
        QCOMPARE(r.inst->m_depthMs, 2000u);
        r.inst->setDepthClock(100000);
        m_doc->effectScriptRunner()->slotTick();
        QVERIFY(m_doc->effectScriptRunner()->instanceForPalette(m_palette->id()) == nullptr);
        r.done();
    }
    {
        // At Once: no fades on its scene -- gone at once, as before.
        RemovalRig r;
        setUpRemoval(r, m_doc, m_palette, &timer, 250, 250, 3000, 0, kNoEffectFades, kNoEffectFades);
        QVERIFY(r.inst != nullptr);
        QVERIFY(!r.inst->hasDepthFade());
        r.from->m_running = false;
        m_doc->effectScriptRunner()->destroyInstancesForScene(r.from->id(), true);
        QVERIFY(m_doc->effectScriptRunner()->instanceForPalette(m_palette->id()) == nullptr);
        r.done();
    }
}

void EffectInstance_Test::anEffectWithNoFadeTimesPlaysAsBefore()
{
    Fixture *fx = oneDimmerFixture(m_doc, 200);
    QTemporaryDir dir;
    m_palette->setScriptPath(halfDimmerScript(dir));
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    MasterTimer timer(m_doc);
    auto play = [&](Scene *scene) {
        scene->m_running = true;                    // as if a cue had started it
        runner->createInstancesForScene(scene->id());
        EffectInstance *inst = runner->instanceForPalette(m_palette->id());
        if (inst == nullptr)
            return -1;
        inst->runTick();
        runner->publishWrites();
        for (const EffectInstance::DmxWrite &w : runner->m_publishedWrites)
            if (w.depth != 1.0f)
                return -2;
        QList<Universe *> u = m_doc->inputOutputMap()->claimUniverses();
        runner->writeDMX(&timer, u);
        u.first()->processFaders();
        const int v = uchar(u.first()->preGMValues().at(200));
        m_doc->inputOutputMap()->releaseUniverses(false);
        return v;
    };
    // A cue with no fade times: its effect follows them -- at once.
    Scene *follow = new Scene(m_doc);
    m_doc->addFunction(follow);
    follow->addFixture(fx->id());
    follow->addPalette(m_palette->id());
    follow->setPaletteFade(m_palette->id(), Scene::FadeFollow, Scene::FadeFollow);
    QCOMPARE(play(follow), 128);
    QCOMPARE(runner->instanceForPalette(m_palette->id())->depth(), 1.0f);
    runner->destroyInstancesForScene(follow->id(), true);
    follow->m_running = false;
    QVERIFY(runner->instanceForPalette(m_palette->id()) == nullptr);   // gone at once

    // An effect from before effect fades (none on its scene): the same.
    Scene *old = new Scene(m_doc);
    m_doc->addFunction(old);
    old->addFixture(fx->id());
    old->addPalette(m_palette->id());
    QVERIFY(old->paletteFades().isEmpty());
    QCOMPARE(play(old), 128);
    QVERIFY(!runner->instanceForPalette(m_palette->id())->hasDepthFade());
    runner->destroyInstancesForScene(old->id(), true);
    old->m_running = false;
    QVERIFY(runner->instanceForPalette(m_palette->id()) == nullptr);
}

void EffectInstance_Test::anEffectOfASceneHeldOffStageDrawsNothing()
{
    Fixture *fx = oneDimmerFixture(m_doc, 300);
    QTemporaryDir dir;
    m_palette->setScriptPath(halfDimmerScript(dir));
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    MasterTimer timer(m_doc);
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixture(fx->id());
    scene->addPalette(m_palette->id());
    scene->m_running = true;                        // as if a cue had started it
    runner->createInstancesForScene(scene->id());
    EffectInstance *inst = runner->instanceForPalette(m_palette->id());
    QVERIFY(inst != nullptr);
    auto frame = [&]() {
        inst->runTick();
        runner->publishWrites();
        QList<Universe *> u = m_doc->inputOutputMap()->claimUniverses();
        runner->writeDMX(&timer, u);
        u.first()->processFaders();
        const int v = uchar(u.first()->preGMValues().at(300));
        m_doc->inputOutputMap()->releaseUniverses(false);
        return v;
    };
    QCOMPARE(frame(), 128);

    // Held off stage: nothing drawn, at once -- the instance keeps running.
    runner->setScenesOffStage(QSet<quint32>() << scene->id());
    QVERIFY(runner->m_publishedWrites.isEmpty());
    QCOMPARE(frame(), 0);
    QCOMPARE(runner->instanceForPalette(m_palette->id()), inst);
    // Another scene held changes nothing for this one.
    runner->setScenesOffStage(QSet<quint32>() << scene->id() + 1000);
    QCOMPARE(frame(), 128);
    // Let go of: it draws again.
    runner->setScenesOffStage(QSet<quint32>());
    QCOMPARE(frame(), 128);

    runner->destroyInstancesForScene(scene->id(), false);
    scene->m_running = false;
}

void EffectInstance_Test::effectsPartWayInOrOutCompose()
{
    auto w = [](int value, bool replace, float depth, float scale = -1.0f, int base = 0) {
        EffectInstance::DmxWrite d;
        d.universeId = 0; d.addr = 1; d.value = uchar(value); d.fixtureId = 0;
        d.channel = 1; d.replace = replace; d.scale = scale; d.base = uchar(base); d.depth = depth;
        return d;
    };
    // At full depth: as before (depth 1, no mix).
    QList<EffectInstance::DmxWrite> out = EffectScriptRunner::composeWrites({ w(110, true, 1.0f, 0.5f, 220) });
    QCOMPARE(out.size(), 1);
    QCOMPARE(int(out.first().value), 110);
    QCOMPARE(out.first().depth, 1.0f);
    // A dimmer half in: half of its own depth, the channel half over what
    // is under it (the fader scales that by the same).
    out = EffectScriptRunner::composeWrites({ w(110, true, 0.5f, 0.5f, 220) });
    QCOMPARE(out.first().depth, 0.5f);
    QCOMPARE(out.first().scale, 0.75f);
    QCOMPARE(int(out.first().value), 165);
    // One dimmer going, another coming: each by as much of itself as is
    // in; the channel as far over what is under it as the most of them.
    out = EffectScriptRunner::composeWrites({ w(110, true, 0.25f, 0.5f, 220), w(55, true, 0.75f, 0.25f, 220) });
    QCOMPARE(out.size(), 1);
    QCOMPARE(out.first().depth, 0.75f);
    QVERIFY(qAbs(out.first().scale - 0.875f * 0.4375f) < 0.0001f);
    // One colour going, another coming: the later that far over the first.
    out = EffectScriptRunner::composeWrites({ w(200, true, 0.5f), w(40, true, 0.5f) });
    QCOMPARE(out.first().depth, 0.75f);
    QCOMPARE(int(out.first().value), qRound((200 * 0.5f * 0.5f + 40 * 0.5f) / 0.75f));
}

/* A light with a dimmer, then two arms of red, green and blue. */
static Fixture *twoArms(Doc *doc)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test"); def->setModel("TwoArms");
    def->setType(QLCFixtureDef::ColorChanger);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    const QLCChannel::Preset kinds[] = { QLCChannel::IntensityMasterDimmer,
        QLCChannel::IntensityRed, QLCChannel::IntensityGreen, QLCChannel::IntensityBlue,
        QLCChannel::IntensityRed, QLCChannel::IntensityGreen, QLCChannel::IntensityBlue };
    for (int c = 0; c < 7; ++c)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(QString("Channel %1").arg(c));
        ch->setPreset(kinds[c]);
        def->addChannel(ch);
        mode->insertChannel(ch, c);
    }
    for (int h = 0; h < 2; ++h)
    {
        QLCFixtureHead head;
        for (int k = 0; k < 3; ++k)
            head.addChannel(quint32(1 + h * 3 + k));
        mode->insertHead(-1, head);
    }
    mode->cacheHeads();
    def->addMode(mode);
    Fixture *light = new Fixture(doc);
    light->setFixtureDefinition(def, mode);
    light->setUniverse(0); light->setAddress(20);
    return doc->addFixture(light) ? light : nullptr;
}

void EffectInstance_Test::anAnswerWithMixGoesThatFarOver()
{
    Fixture *light = twoArms(m_doc);
    QVERIFY(light != nullptr);

    QLCPalette *ring = new QLCPalette(QLCPalette::Effect, m_doc);
    ring->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/ring.js");
    QVERIFY(m_doc->addPalette(ring));
    QLCPalette *half = new QLCPalette(QLCPalette::Dimmer, m_doc);
    half->setValue(128);
    QVERIFY(m_doc->addPalette(half));
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixture(light->id());
    scene->addPalette(half->id());
    scene->addPalette(ring->id());
    EffectInstance inst(m_doc, scene->id(), ring->id());
    QVERIFY(inst.isValid());
    int cols = 0, rows = 0;
    const QList<EffectInstance::EffectCell> cells = inst.effectiveCells(cols, rows);
    QCOMPARE(cells.size(), 2);
    inst.buildFixturesArray(cells, cols, rows);     // what it knows of the light

    QJSEngine *js = inst.m_script.engine();
    auto answer = [&](double mix0, double mix1) {
        QJSValue intents = js->newArray(2);
        for (int i = 0; i < 2; ++i)
        {
            const double mix = cells.at(i).head == 0 ? mix0 : mix1;
            QJSValue o = js->newObject();
            if (mix >= 0)
            {
                o.setProperty("r", 200); o.setProperty("g", 0); o.setProperty("b", 0);
                o.setProperty("dimmer", 1.0);
                o.setProperty("mix", mix);
            }
            intents.setProperty(quint32(i), o);
        }
        QHash<quint32, EffectInstance::DmxWrite> out;
        for (const EffectInstance::DmxWrite &w : inst.parseIntents(intents, cells))
            out.insert(w.channel, w);
        return out;
    };
    // Half way over the first arm; nothing said of the second.
    QHash<quint32, EffectInstance::DmxWrite> f = answer(0.5, -1);
    QCOMPARE(f.size(), 4);
    QCOMPARE(int(f.value(0).value), 255);           // full, whatever the look's level is
    QVERIFY(f.value(0).mixed && f.value(0).scale < 0.0f);
    QVERIFY(qAbs(f.value(0).mix - 0.5f) < 1e-4f);
    QCOMPARE(int(f.value(1).value), 200);
    QVERIFY(f.value(0).shared && !f.value(1).shared);
    QVERIFY(qAbs(f.value(1).mix - 0.5f) < 1e-4f);   // with its level (SharedDimmer)
    QVERIFY(!f.contains(4));
    // The one dimmer they share: as far as the further of them.
    f = answer(0.3, 0.9);
    QVERIFY(qAbs(f.value(0).mix - 0.9f) < 1e-4f);
    QVERIFY(f.value(1).mix < f.value(4).mix);
    // None of it: nothing written.
    QVERIFY(answer(0.0, 0.0).isEmpty());
}

void EffectInstance_Test::anAnswerWithMixComposesWithLevels()
{
    auto ring = [](int value, float mix) {
        EffectInstance::DmxWrite d;
        d.universeId = 0; d.addr = 1; d.value = uchar(value); d.fixtureId = 0;
        d.channel = 1; d.replace = true; d.mixed = true; d.mix = d.depth = mix;
        return d;
    };
    auto level = [](float scale, int base) {
        EffectInstance::DmxWrite d;
        d.universeId = 0; d.addr = 1; d.value = uchar(qRound(base * scale)); d.fixtureId = 0;
        d.channel = 1; d.replace = true; d.scale = scale; d.base = uchar(base);
        return d;
    };
    // What the fader makes of it over @p under (GenericFader's mix).
    auto over = [](const EffectInstance::DmxWrite &c, int under) {
        const float from = under * (c.scale >= 0.0f ? c.scale : 1.0f);
        return qRound(from + (c.value - from) * c.depth);
    };
    // Alone: half way from what is there.
    QList<EffectInstance::DmxWrite> out = EffectScriptRunner::composeWrites({ ring(255, 0.5f) });
    QCOMPARE(out.size(), 1);
    QCOMPARE(over(out.first(), 55), 155);
    // Over a dimmer effect that has the light at 100 (half of 200): from
    // there, and at 0 that dimmer's own.
    out = EffectScriptRunner::composeWrites({ level(0.5f, 200), ring(255, 0.5f) });
    QCOMPARE(out.size(), 1);
    QVERIFY2(qAbs(over(out.first(), 0) - 178) <= 1, qPrintable(QString::number(over(out.first(), 0))));
    // Under one: the light with the ring on it, at half.
    out = EffectScriptRunner::composeWrites({ ring(255, 1.0f), level(0.5f, 200) });
    QVERIFY2(qAbs(over(out.first(), 0) - 128) <= 1, qPrintable(QString::number(over(out.first(), 0))));
    // Two rings on it: the later over the first.
    out = EffectScriptRunner::composeWrites({ ring(200, 0.5f), ring(40, 0.5f) });
    QCOMPARE(over(out.first(), 0), 70);
}

void EffectInstance_Test::aRingOnCellsWithOneDimmerKeepsTheLightOfTheRest()
{
    Fixture *light = twoArms(m_doc);
    QVERIFY(light != nullptr);
    typedef EffectInstance::DmxWrite Write;
    auto write = [light](int channel, int value, float mix) {
        Write d;
        d.universeId = 0; d.fixtureId = light->id(); d.channel = quint32(channel);
        d.addr = int(light->address()) + channel;
        d.value = uchar(value); d.replace = true; d.mixed = true; d.mix = d.depth = mix;
        d.shared = channel == 0;
        return d;
    };
    // A ring of red, at @p level, that far over arm 0 or 1.
    auto ring = [&write](int arm, int level, float mix) {
        return QList<Write>() << write(0, level, mix) << write(1 + 3 * arm, 200, mix)
                              << write(2 + 3 * arm, 0, mix) << write(3 + 3 * arm, 0, mix);
    };
    // A pulse that has the light at half.
    Write half = write(0, 0, 1.0f);
    half.mixed = half.shared = false;
    half.scale = 0.5f;
    half.multiply = true;
    // What is under them: the dimmer at @p dimmer, both arms blue.
    auto shown = [this, light](const QList<Write> &writes, int dimmer) {
        QVector<SharedDimmer> bars;
        EffectScriptRunner::composeWrites(writes, m_doc, &bars);
        const QVector<int> under{ dimmer, 0, 0, 255, 0, 0, 255 };
        QVector<int> out = under;
        if (bars.size() != 1 || bars.first().fixture != light->id() || bars.first().cells.size() != 6)
            return QVector<int>();
        bars.first().lay([&under](int c) { return uchar(under.at(c)); }, [&out](int c, uchar v) { out[c] = v; });
        return out;
    };
    typedef QVector<int> Dmx;
    // Half way over one arm: the other gives the blue it did, 100 of 255.
    QCOMPARE(shown(ring(0, 255, 0.5f), 100), Dmx({ 178, 143, 0, 72, 0, 0, 143 }));
    // The cue keeps them dark: only the ring is seen.
    QCOMPARE(shown(ring(0, 255, 0.5f), 0), Dmx({ 128, 199, 0, 0, 0, 0, 0 }));
    // A ring that is not as bright as the cue: the dimmer stays up for the other arm.
    QCOMPARE(shown(ring(0, 50, 0.5f), 100), Dmx({ 100, 50, 0, 128, 0, 0, 255 }));
    // A pulse above it has the cue at half, one below it the ring as well.
    QCOMPARE(shown(QList<Write>() << half << ring(0, 255, 0.5f), 100), Dmx({ 153, 167, 0, 42, 0, 0, 83 }));
    QCOMPARE(shown(ring(0, 255, 0.5f) << half, 100), Dmx({ 89, 143, 0, 72, 0, 0, 143 }));
    // Two rings, an arm each: as much of the blue as each leaves.
    const Dmx two = shown(ring(0, 255, 0.5f) + ring(1, 255, 0.25f), 100);
    QCOMPARE(two.size(), 7);
    QVERIFY2(two.at(0) >= 178 && qAbs(two.at(3) * two.at(0) - 100 * 128) <= two.at(0)
                 && qAbs(two.at(6) * two.at(0) - 100 * 191) <= two.at(0),
             qPrintable(QString("%1: %2, %3").arg(two.at(0)).arg(two.at(3)).arg(two.at(6))));
    // No address: shown in the rig view, and never sent to where it was.
    light->setPatched(false);
    QVector<SharedDimmer> none;
    EffectScriptRunner::composeWrites(ring(0, 255, 0.5f), m_doc, &none);
    QVERIFY(none.isEmpty());
}

void EffectInstance_Test::effectsOnOneChannelLayerAsADeskDoes()
{
    auto w = [](int addr, int value, bool replace, float scale = -1.0f, int base = 0) {
        EffectInstance::DmxWrite d;
        d.universeId = 0; d.addr = addr; d.value = uchar(value); d.fixtureId = 0;
        d.channel = quint32(addr); d.replace = replace; d.scale = scale; d.base = uchar(base);
        return d;
    };
    auto valueAt = [](const QList<EffectInstance::DmxWrite> &out, int addr) {
        int n = 0, v = -1;
        foreach (const EffectInstance::DmxWrite &d, out)
            if (d.addr == addr) { ++n; v = d.value; }
        return n == 1 ? v : -100 - n;                // exactly one write per channel
    };
    // A colour, then a dimmer at half on a no-dimmer head: half the colour,
    // not half the look's (cyan's) value.
    QList<EffectInstance::DmxWrite> out = EffectScriptRunner::composeWrites(
        { w(1, 200, true), w(1, 110, true, 0.5f, 220) });
    QCOMPARE(valueAt(out, 1), 100);
    QVERIFY(out.first().replace);
    // The dimmer first, the colour after: the same.
    out = EffectScriptRunner::composeWrites({ w(1, 110, true, 0.5f, 220), w(1, 200, true) });
    QCOMPARE(valueAt(out, 1), 100);
    // A dimmer alone: the look's own value, scaled.
    out = EffectScriptRunner::composeWrites({ w(2, 110, true, 0.5f, 220) });
    QCOMPARE(valueAt(out, 2), 110);
    // Two dimmers: both.
    out = EffectScriptRunner::composeWrites({ w(2, 110, true, 0.5f, 220), w(2, 55, true, 0.25f, 220) });
    QCOMPARE(valueAt(out, 2), 28);
    // Two colours owning it: the later.
    out = EffectScriptRunner::composeWrites({ w(3, 200, true), w(3, 40, true) });
    QCOMPARE(valueAt(out, 3), 40);
    // Two that only add (a sparkle over a pulse): the higher.
    out = EffectScriptRunner::composeWrites({ w(4, 40, false), w(4, 90, false), w(5, 7, false) });
    QCOMPARE(valueAt(out, 4), 90);
    QCOMPARE(valueAt(out, 5), 7);
}

void EffectInstance_Test::aScriptsMissingTextIsEmptyNotUndefined()
{
    QTemporaryDir dir;
    QFile f(dir.filePath("bare.js"));
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("(function() { var e = {}; e.apiVersion = 1; e.name = 'Bare';"
            " e.tick = function(f) { return f.map(function() { return {}; }); };"
            " return e; })()");
    f.close();
    EffectScript script;
    QVERIFY(script.load(f.fileName()));
    QCOMPARE(script.name(), QString("Bare"));
    QVERIFY2(script.notes().isEmpty(), qPrintable(script.notes()));
    QVERIFY(script.description().isEmpty());
    QCOMPARE(script.syncTo(), QString("span"));
    QCOMPARE(script.lifecycle(), QString("loop"));
    QCOMPARE(script.onFinish(), QString("hold"));
}

/* A pixel fixture: @p rgbHeads heads of red, green and blue, then
   @p whiteHeads heads of white alone -- an LED strip, or a bar with both. */
static QLCFixtureDef *makePixelDef(const QString &model, int rgbHeads, int whiteHeads)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test"); def->setModel(model);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("px");
    int n = 0;
    auto add = [&](QLCChannel::Preset preset) {
        QLCChannel *ch = new QLCChannel();
        ch->setName(QString("c%1").arg(n));
        ch->setPreset(preset);
        def->addChannel(ch);
        mode->insertChannel(ch, quint32(n));
        return quint32(n++);
    };
    for (int h = 0; h < rgbHeads; ++h)
    {
        QLCFixtureHead head;
        head.addChannel(add(QLCChannel::IntensityRed));
        head.addChannel(add(QLCChannel::IntensityGreen));
        head.addChannel(add(QLCChannel::IntensityBlue));
        mode->insertHead(-1, head);
    }
    for (int h = 0; h < whiteHeads; ++h)
    {
        QLCFixtureHead head;
        head.addChannel(add(QLCChannel::IntensityWhite));
        mode->insertHead(-1, head);
    }
    mode->cacheHeads();
    def->addMode(mode);
    return def;
}

/* The step test card: each strip of a step counted and its last LED lit,
   the step's number as lines in its section's colour, its name in the
   middle; a dot running on the top bars. Worked out from the fixtures' names. */
void EffectInstance_Test::theStepTestPatternCountsNumbersAndNamesTheSteps()
{
    MasterTimer timer(m_doc);
    // A 64-pixel RGB strip, and a top bar of 16 RGB pixels then 16 white ones.
    QLCFixtureDef *stripDef = makePixelDef("Strip", 64, 0);
    QLCFixtureDef *topDef = makePixelDef("Top", 16, 16);
    m_doc->fixtureDefCache()->addFixtureDef(stripDef);
    m_doc->fixtureDefCache()->addFixtureDef(topDef);
    QList<Fixture *> fx;
    auto add = [&](QLCFixtureDef *def, const QString &name, quint32 uni, quint32 addr, float z) {
        Fixture *f = new Fixture(m_doc);
        f->setFixtureDefinition(def, def->modes().first());
        f->setName(name);
        f->setUniverse(uni);
        f->setAddress(addr);
        m_doc->addFixture(f);
        m_doc->monitorProperties()->setFixturePosition(f->id(), 0, 0, QVector3D(2000.0f, 1000.0f, z));
        fx << f;
        return f;
    };
    Fixture *s1 = add(stripDef, "CS3 #1", 1, 0, 0.6f);      // the higher strip: the top row
    Fixture *s2 = add(stripDef, "CS3 #2", 1, 192, 0.3f);
    Fixture *top = add(topDef, "CS3t1", 2, 0, 0.8f);

    QLCPalette *card = new QLCPalette(QLCPalette::Effect, m_doc);
    card->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/step-test-pattern.js");
    QVERIFY(m_doc->addPalette(card));
    Scene *scene = new Scene(m_doc);
    for (Fixture *f : fx)
        scene->addFixture(f->id());
    scene->addPalette(card->id());
    m_doc->addFunction(scene);
    scene->start(&timer, FunctionParent::master());
    timer.timerTick();

    EffectInstance inst(m_doc, scene->id(), card->id());
    QVERIFY(inst.isValid());
    inst.runTick();
    QHash<quint64, int> v;              // (fixture, channel) -> value
    foreach (const EffectInstance::DmxWrite &w, inst.dmxWrites())
        v[(quint64(w.fixtureId) << 32) | w.channel] = w.value;
    auto rgb = [&](Fixture *f, int head) {
        const quint64 k = quint64(f->id()) << 32;
        return QList<int>() << v.value(k | quint32(head * 3)) << v.value(k | quint32(head * 3 + 1))
                            << v.value(k | quint32(head * 3 + 2));
    };
    auto isWhite = [&](Fixture *f, int head) { QList<int> c = rgb(f, head); return c[0] > 0 && c[0] == c[1] && c[1] == c[2]; };
    auto isOff = [&](Fixture *f, int head) { return rgb(f, head) == QList<int>({ 0, 0, 0 }); };
    auto isGreen = [&](Fixture *f, int head) { QList<int> c = rgb(f, head); return c[0] == 0 && c[1] > 0 && c[2] == 0; };

    // Strip 1: its first LED; strip 2: its first two. Every strip's last.
    QVERIFY(isWhite(s1, 0) && isOff(s1, 1));
    QVERIFY(isWhite(s2, 0) && isWhite(s2, 1) && isOff(s2, 2));
    QVERIFY(isWhite(s1, 63) && isWhite(s2, 63));
    // CS3: three green lines from the 10th LED, every other one.
    for (Fixture *f : { s1, s2 })
    {
        QVERIFY(isGreen(f, 9) && isGreen(f, 11) && isGreen(f, 13));
        QVERIFY(isOff(f, 10) && isOff(f, 12) && !isGreen(f, 15));
    }
    // "CS3" in the middle (17 wide from LED 24): C's top row is .###. -- on the top strip.
    QVERIFY(isOff(s1, 23) && isWhite(s1, 24) && isWhite(s1, 26) && isOff(s1, 27));
    // C's second row is #...# -- the second strip.
    QVERIFY(isWhite(s2, 23) && isOff(s2, 24) && isWhite(s2, 27));
    // The top: blue on its colour pixels only, never its white ones.
    int dots = 0;
    for (int h = 0; h < 16; ++h)
    {
        QList<int> c = rgb(top, h);
        QVERIFY(c[0] == 0 && c[1] == 0);
        if (c[2] > 0)
            ++dots;
    }
    QVERIFY(dots >= 1 && dots <= 3);
    for (int h = 0; h < 16; ++h)
        QCOMPARE(v.value((quint64(top->id()) << 32) | quint32(48 + h)), 0);
    scene->stop(FunctionParent::master());
    timer.timerTick();
}

/* What the script is handed is kept between ticks -- but a fixture renamed
   or moved is seen the next tick, and a script that reorders the list it is
   given does not reorder it for the next one. */
void EffectInstance_Test::theFixturesAScriptSeesFollowTheRig()
{
    MasterTimer timer(m_doc);
    QLCFixtureDef *def = makePixelDef("Probe strip", 4, 0);
    m_doc->fixtureDefCache()->addFixtureDef(def);
    Fixture *fx = new Fixture(m_doc);
    fx->setFixtureDefinition(def, def->modes().first());
    fx->setName("Strip");
    fx->setUniverse(3);
    fx->setAddress(0);
    QVERIFY(m_doc->addFixture(fx));
    m_doc->monitorProperties()->setFixturePosition(fx->id(), 0, 0, QVector3D(500.0f, 0, 0));

    // Each head's red is its number; green says its name, blue where it is.
    // The list is reversed in place and the answers put back in its order.
    QTemporaryDir dir;
    QFile js(dir.filePath("probe.js"));
    QVERIFY(js.open(QIODevice::WriteOnly));
    js.write("(function() { var e = {}; e.apiVersion = 1; e.name = 'Probe';"
             " e.fixtureTypes = ['rgb'];"
             " e.tick = function(fixtures) { var n = fixtures.length; fixtures.reverse();"
             "  var out = new Array(n);"
             "  for (var i = 0; i < n; i++) { var f = fixtures[i];"
             "   out[n - 1 - i] = { r: f.head * 10 + 1, g: f.name === 'Moved' ? 200 : 100,"
             "                      b: f.pos.x > 1 ? 200 : 100 }; }"
             "  return out; };"
             " return e; })()");
    js.close();

    QLCPalette *probe = new QLCPalette(QLCPalette::Effect, m_doc);
    probe->setScriptPath(js.fileName());
    QVERIFY(m_doc->addPalette(probe));
    Scene *scene = new Scene(m_doc);
    scene->addFixture(fx->id());
    scene->addPalette(probe->id());
    m_doc->addFunction(scene);
    scene->start(&timer, FunctionParent::master());
    timer.timerTick();

    EffectInstance inst(m_doc, scene->id(), probe->id());
    QVERIFY(inst.isValid());
    auto frame = [&]() {
        inst.runTick();
        QHash<quint32, int> v;
        foreach (const EffectInstance::DmxWrite &w, inst.dmxWrites())
            v[w.channel] = w.value;
        return v;
    };
    for (int tick = 0; tick < 3; ++tick)
    {
        QHash<quint32, int> v = frame();
        for (int h = 0; h < 4; ++h)
            QVERIFY2(v.value(quint32(h * 3)) == h * 10 + 1,
                     qPrintable(QString("tick %1 head %2: red %3").arg(tick).arg(h).arg(v.value(quint32(h * 3)))));
        QCOMPARE(v.value(1), 100);
        QCOMPARE(v.value(2), 100);
    }

    fx->setName("Moved");
    m_doc->monitorProperties()->setFixturePosition(fx->id(), 0, 0, QVector3D(3000.0f, 0, 0));
    QHash<quint32, int> v = frame();
    QCOMPARE(v.value(1), 200);           // the new name
    QCOMPARE(v.value(2), 200);           // where it is now
    QCOMPARE(v.value(9), 31);            // still in its own order

    scene->stop(FunctionParent::master());
    timer.timerTick();
}

/* A rig the size of a real one -- 96 strips of 64 pixels -- run tick after
   tick: the same picture each time, and how long a tick takes (reported, not
   checked: it is the number to watch when making this faster). */
void EffectInstance_Test::aWholeRigOfPixelsTicksQuickly()
{
    MasterTimer timer(m_doc);
    QLCFixtureDef *stripDef = makePixelDef("Rig strip", 64, 0);
    m_doc->fixtureDefCache()->addFixtureDef(stripDef);
    Scene *scene = new Scene(m_doc);
    static const char *sections[] = { "US", "CS", "DS" };
    for (int s = 0; s < 3; ++s)
        for (int step = 1; step <= 4; ++step)
            for (int strip = 1; strip <= 8; ++strip)
            {
                Fixture *f = new Fixture(m_doc);
                f->setFixtureDefinition(stripDef, stripDef->modes().first());
                f->setName(QString("%1%2 #%3").arg(sections[s]).arg(step).arg(strip));
                f->setUniverse(quint32((s * 4 + step - 1) * 4 + (strip - 1) / 2));
                f->setAddress((strip - 1) % 2 ? 192 : 0);
                m_doc->addFixture(f);
                m_doc->monitorProperties()->setFixturePosition(f->id(), 0, 0,
                    QVector3D(1000.0f * step, 2000.0f * s, 1000.0f - 100.0f * strip));
                scene->addFixture(f->id());
            }

    QLCPalette *card = new QLCPalette(QLCPalette::Effect, m_doc);
    card->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/step-test-pattern.js");
    QVERIFY(m_doc->addPalette(card));
    scene->addPalette(card->id());
    m_doc->addFunction(scene);
    scene->start(&timer, FunctionParent::master());
    timer.timerTick();

    EffectInstance inst(m_doc, scene->id(), card->id());
    QVERIFY(inst.isValid());
    inst.runTick();
    const QList<EffectInstance::DmxWrite> first = inst.dmxWrites();
    QVERIFY(first.size() > 96 * 3);

    const int ticks = qMax(20, qEnvironmentVariableIntValue("QLC_RIG_TICKS"));
    QElapsedTimer clock;
    clock.start();
    for (int i = 0; i < ticks; ++i)
        inst.runTick();
    const double ms = double(clock.nsecsElapsed()) / 1e6 / ticks;
    qInfo().noquote() << QString("96 strips x 64 pixels: %1 ms a tick").arg(ms, 0, 'f', 2);

    // The same picture -- but for the spinner beside each name (LEDs 42-49,
    // all 8 strips), which goes round: on every step, its dot and its tail.
    auto still = [](const QList<EffectInstance::DmxWrite> &writes) {
        QList<QPair<quint64, int>> out;
        for (const EffectInstance::DmxWrite &w : writes)
            if (w.channel < 42 * 3 || w.channel >= 50 * 3)
                out << qMakePair((quint64(w.fixtureId) << 32) | w.channel, int(w.value));
        return out;
    };
    const QList<EffectInstance::DmxWrite> last = inst.dmxWrites();
    QCOMPARE(still(last), still(first));
    QSet<QPair<quint32, quint32>> lit;
    for (const EffectInstance::DmxWrite &w : last)
        if (w.channel >= 42 * 3 && w.channel < 50 * 3 && w.value > 0)
            lit.insert(qMakePair(w.fixtureId, w.channel / 3));
    QHash<QString, int> perStep;
    for (const auto &c : lit)
        perStep[m_doc->fixture(c.first)->name().section(' ', 0, 0)]++;
    QCOMPARE(perStep.size(), 12);
    for (auto it = perStep.cbegin(); it != perStep.cend(); ++it)
        QVERIFY2(it.value() == 4, qPrintable(QString("%1: %2 spinner cells").arg(it.key()).arg(it.value())));
    scene->stop(FunctionParent::master());
    timer.timerTick();
}

/* The Text effect on a grid of 8 strips of 24: "HI" held still in the
   middle, dot for dot; scrolling, it starts off the right edge. */
void EffectInstance_Test::theTextEffectSpellsOnAGrid()
{
    MasterTimer timer(m_doc);
    QLCFixtureDef *stripDef = makePixelDef("Text strip", 24, 0);
    m_doc->fixtureDefCache()->addFixtureDef(stripDef);
    FixtureGroup *grp = new FixtureGroup(m_doc);
    grp->setSize(QSize(24, 8));
    QList<Fixture *> strips;
    for (int s = 0; s < 8; ++s)
    {
        Fixture *f = new Fixture(m_doc);
        f->setFixtureDefinition(stripDef, stripDef->modes().first());
        f->setName(QString("Sign #%1").arg(s + 1));
        f->setUniverse(4 + quint32(s / 4));
        f->setAddress(quint32((s % 4) * 72));
        QVERIFY(m_doc->addFixture(f));
        strips << f;
        for (int h = 0; h < 24; ++h)
            grp->assignHead(QLCPoint(h, s), GroupHead(f->id(), h));
    }
    m_doc->addFixtureGroup(grp);

    QLCPalette *text = new QLCPalette(QLCPalette::Effect, m_doc);
    text->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/text.js");
    text->setEffectStringParam("text", "HI");
    text->setEffectParamValue("style", 1);          // Still
    QVERIFY(m_doc->addPalette(text));
    Scene *scene = new Scene(m_doc);
    for (Fixture *f : strips)
        scene->addFixture(f->id());
    scene->addFixtureGroup(grp->id());
    scene->addPalette(text->id());
    m_doc->addFunction(scene);
    scene->start(&timer, FunctionParent::master());
    timer.timerTick();

    auto lit = [&](EffectInstance &inst) {
        inst.runTick();
        QSet<QPair<int, int>> on;            // (column, row)
        foreach (const EffectInstance::DmxWrite &w, inst.dmxWrites())
            if (w.channel % 3 == 0 && w.value > 0)
                on.insert(qMakePair(int(w.channel / 3), strips.indexOf(m_doc->fixture(w.fixtureId))));
        return on;
    };

    EffectInstance still(m_doc, scene->id(), text->id());
    QVERIFY2(still.isValid(), qPrintable(still.error()));
    const QSet<QPair<int, int>> on = lit(still);
    // "HI" is 11 dots wide: from column 6. H's uprights, its bar on row 3.
    for (int row = 0; row < 7; ++row)
    {
        QVERIFY2(on.contains(qMakePair(6, row)), qPrintable(QString("H left, row %1").arg(row)));
        QVERIFY(on.contains(qMakePair(10, row)));
        QVERIFY(on.contains(qMakePair(14, row)));       // I's stem
    }
    QVERIFY(on.contains(qMakePair(8, 3)));
    QVERIFY(!on.contains(qMakePair(8, 2)));
    QVERIFY(on.contains(qMakePair(13, 0)) && on.contains(qMakePair(13, 6)) && !on.contains(qMakePair(13, 3)));
    QVERIFY(!on.contains(qMakePair(5, 3)) && !on.contains(qMakePair(17, 3)));
    for (int col = 0; col < 24; ++col)
        QVERIFY(!on.contains(qMakePair(col, 7)));        // 7 rows tall: the 8th is clear
    QCOMPARE(on.size(), (7 + 3 + 7) + (2 + 7 + 2));      // H, I

    // Scrolling, slowly: it comes in from the right, so nothing shows yet.
    text->setEffectParamValue("style", 0);
    text->setEffectParamValue("speed", 1);
    EffectInstance scroll(m_doc, scene->id(), text->id());
    QVERIFY(lit(scroll).isEmpty());

    scene->stop(FunctionParent::master());
    timer.timerTick();
}

/* Crackle: each fixture rests, pulses up at random and fades back; it never
   goes below rest, never writes a colour (so the pulse is the look's own),
   pulses at about the rate asked for, and the same seed gives the same
   crackle. */
void EffectInstance_Test::crackleRestsPulsesUpAndFadesBack()
{
    EffectScript crackle;
    QVERIFY(crackle.load(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/crackle.js"));
    QCOMPARE(crackle.name(), QString("Crackle"));
    QJSEngine *eng = crackle.engine();
    const int n = 8;
    QJSValue fixtures = eng->newArray(n);
    for (int i = 0; i < n; ++i)
    {
        QJSValue o = eng->newObject();
        o.setProperty("id", i);
        o.setProperty("head", 0);
        o.setProperty("hasRGB", true);
        fixtures.setProperty(quint32(i), o);
    }

    auto run = [&](double seed, double rate, double decay, double seconds) -> QList<QList<double>> {
        QList<QList<double>> frames;       // [tick][fixture] dimmer
        QJSValue state = crackle.newState();
        for (int tick = 0; tick < int(seconds * 50); ++tick)
        {
            QJSValue inputs = eng->newObject();
            inputs.setProperty("_time", tick * 0.02);
            QJSValue params = eng->newObject();
            for (const EffectScript::ParamDef &d : crackle.paramDefs())
                params.setProperty(d.name, double(d.defaultValue));
            params.setProperty("seed", seed);
            params.setProperty("rate", rate);
            params.setProperty("decay", decay);
            const QJSValue out = crackle.callTick(fixtures, inputs, eng->newObject(), params, state, eng->newObject());
            if (!out.isArray())
                return QList<QList<double>>();
            QList<double> row;
            for (int i = 0; i < n; ++i)
            {
                const QJSValue o = out.property(quint32(i));
                // Intensity only: the look's colour is left alone.
                if (!o.property("r").isUndefined() || !o.property("g").isUndefined()
                    || !o.property("b").isUndefined() || !o.property("w").isUndefined())
                    return QList<QList<double>>();
                row << o.property("dimmer").toNumber();
            }
            frames << row;
        }
        return frames;
    };

    const double rest = double(0.35f);   // the default, as the float it is stored in
    const auto a = run(1, 3, 0.7, 60);
    QVERIFY2(!a.isEmpty(), "Crackle wrote a colour");
    // Same seed, same crackle; another seed, another.
    QCOMPARE(run(1, 3, 0.7, 60), a);
    QVERIFY(run(2, 3, 0.7, 60) != a);

    int rises = 0;
    double top = 0.0;
    for (int i = 0; i < n; ++i)
    {
        bool up = false;
        for (int t = 0; t < a.size(); ++t)
        {
            const double v = a[t][i];
            QVERIFY2(v >= rest - 1e-6 && v <= 1.0 + 1e-6, qPrintable(QString("fixture %1 tick %2: %3").arg(i).arg(t).arg(v)));
            top = qMax(top, v);
            // A pulse counts when it leaves rest.
            if (!up && v > rest + 0.5) { ++rises; up = true; }
            if (up && v < rest + 0.01) up = false;
        }
    }
    // About 3 a second across the group over 60 s = 180 (overlaps and the
    // clipped ends shave a few off).
    QVERIFY2(rises > 120 && rises < 240, qPrintable(QString("%1 pulses").arg(rises)));
    QVERIFY2(top > 0.99, "a pulse reaches the look's level");

    // Returns to rest once the decay is over: every fixture is at rest at
    // some time and not stuck up.
    int atRest = 0;
    for (const QList<double> &row : a)
        for (double v : row)
            if (qAbs(v - rest) < 1e-6) ++atRest;
    QVERIFY2(atRest > a.size() * n / 2, qPrintable(QString("%1 of %2 at rest").arg(atRest).arg(a.size() * n)));

    // A single slow fixture's pulse in isolation: a snap up then a fade
    // down, never rising again before the next pulse.
    const auto sparse = run(5, 0.1, 0.5, 60);
    bool sawPulse = false;
    for (int i = 0; i < n && !sawPulse; ++i)
        for (int t = 1; t < sparse.size() - 40; ++t)
            if (sparse[t][i] > 0.9 && sparse[t - 1][i] < sparse[t][i])
            {
                // Fading a quarter second on, and back at rest by 0.8 s.
                QVERIFY2(sparse[t + 12][i] > rest + 0.01 && sparse[t + 12][i] < sparse[t][i], "not fading");
                QVERIFY(qAbs(sparse[t + 40][i] - rest) < 1e-6);
                sawPulse = true;
                break;
            }
    QVERIFY(sawPulse);
}

/* Firelight before its flame moved to lib/fire.js, written out: what it
   gave fixture @p i at time @p t. Since 0.5.3 each head's seed is a hash
   of the head (it was i * 1.618: waves along the heads, not flames). */
static void firelightAsItWas(double t, int i, double speed, double inten, double cool,
                             int &r, int &g, int &b, double &flame)
{
    const double h = std::sin((i + 1) * 127.1 + 77.925) * 43758.5453;
    const double seed = 997 * (h - std::floor(h));
    flame = 0.5 + 0.25 * std::sin(t * speed * 1.0 + seed * 7.3)
                + 0.15 * std::sin(t * speed * 2.3 + seed * 3.1)
                + 0.10 * std::sin(t * speed * 5.7 + seed * 11.9);
    flame = std::max(0.0, std::min(1.0, flame));
    // JS Math.round: halves go up.
    auto jsRound = [](double v) { return int(std::floor(v + 0.5)); };
    double rr, gg, bb;
    if (flame < 0.5)
    {
        const double f01 = flame * 2;
        rr = jsRound(64 + f01 * (255 - 64));
        gg = jsRound(0 + f01 * 60);
        bb = 0;
    }
    else
    {
        const double f01 = (flame - 0.5) * 2;
        rr = 255;
        gg = jsRound(60 + f01 * (200 - 60));
        bb = jsRound(0 + f01 * 20);
    }
    rr = jsRound(rr * (1 - cool) + 200 * cool);
    gg = jsRound(gg * (1 - cool) + 220 * cool);
    bb = jsRound(bb * (1 - cool) + 255 * cool);
    r = jsRound(rr * inten);
    g = jsRound(gg * inten);
    b = jsRound(bb * inten);
}

void EffectInstance_Test::firelightIsUnchangedOnTheSharedFlame()
{
    EffectScript fire;
    QVERIFY(fire.load(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/fire.js"));
    QCOMPARE(fire.name(), QString("Firelight"));
    QJSEngine *eng = fire.engine();
    const int n = 6;
    QJSValue fixtures = eng->newArray(n);
    for (int i = 0; i < n; ++i)
    {
        QJSValue o = eng->newObject();
        o.setProperty("hasDimmer", i % 2 == 0);
        fixtures.setProperty(quint32(i), o);
    }
    struct P { double speed, inten, cool; };
    const P sets[] = { { 1.0, 1.0, 0.0 }, { 2.5, 0.7, 0.3 }, { 0.1, 0.0, 1.0 } };
    int compared = 0;
    for (const P &p : sets)
        for (double t = 0; t < 30; t += 0.37)
        {
            QJSValue inputs = eng->newObject();
            inputs.setProperty("_time", t);
            QJSValue params = eng->newObject();
            params.setProperty("speed", p.speed);
            params.setProperty("intensity", p.inten);
            params.setProperty("coolness", p.cool);
            QJSValue state = fire.newState();
            const QJSValue out = fire.callTick(fixtures, inputs, eng->newObject(), params,
                                               state, eng->newObject());
            QVERIFY(out.isArray());
            for (int i = 0; i < n; ++i)
            {
                int r, g, b;
                double flame;
                firelightAsItWas(t, i, p.speed, p.inten, p.cool, r, g, b, flame);
                const QJSValue o = out.property(quint32(i));
                QCOMPARE(o.property("r").toInt(), r);
                QCOMPARE(o.property("g").toInt(), g);
                QCOMPARE(o.property("b").toInt(), b);
                if (i % 2 == 0)
                    QCOMPARE(o.property("dimmer").toNumber(), flame * p.inten);
                else
                    QVERIFY(o.property("dimmer").isUndefined());
                ++compared;
            }
        }
    QVERIFY(compared > 400);
}

namespace
{
/* What Fire Spread gives each head of @p heads (each a head of its own,
   at its distance from the point) at time @p t. */
struct FireHead
{
    double dist;
    bool rgb, dimmer, wheel;
};

QList<QVariantMap> fireSpreadFrame(EffectScript &script, const QList<FireHead> &heads, double t,
                                   const QVariantMap &set)
{
    QJSEngine *eng = script.engine();
    QJSValue fixtures = eng->newArray(uint(heads.size()));
    double farthest = 0;
    for (int i = 0; i < heads.size(); ++i)
    {
        QJSValue o = eng->newObject();
        o.setProperty("heads", 1);
        o.setProperty("hasRGB", heads.at(i).rgb);
        o.setProperty("hasDimmer", heads.at(i).dimmer);
        o.setProperty("hasColorWheel", heads.at(i).wheel);
        o.setProperty("fromTarget", heads.at(i).dist);
        farthest = qMax(farthest, heads.at(i).dist);
        fixtures.setProperty(quint32(i), o);
    }
    QJSValue inputs = eng->newObject();
    inputs.setProperty("_time", t);
    inputs.setProperty("_fromTargetFar", farthest);
    QJSValue params = eng->newObject();
    for (const EffectScript::ParamDef &d : script.paramDefs())
        params.setProperty(d.name, double(d.defaultValue));
    for (auto it = set.constBegin(); it != set.constEnd(); ++it)
        params.setProperty(it.key(), it.value().toDouble());
    QJSValue state = script.newState();
    const QJSValue out = script.callTick(fixtures, inputs, eng->newObject(), params,
                                         state, eng->newObject());
    QList<QVariantMap> frame;
    for (int i = 0; i < heads.size(); ++i)
        frame << out.property(quint32(i)).toVariant().toMap();
    return frame;
}

/* Lit: a dimmer above nothing; with no dimmer, any colour. */
bool fireLit(const QVariantMap &o)
{
    if (o.contains("dimmer"))
        return o.value("dimmer").toDouble() > 0;
    return o.value("r").toInt() > 0 || o.value("g").toInt() > 0 || o.value("b").toInt() > 0;
}
}

void EffectInstance_Test::fireSpreadCatchesOutwardFromThePoint()
{
    EffectScript fs;
    QVERIFY(fs.load(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/fire-spread.js"));
    QCOMPARE(fs.name(), QString("Fire Spread"));
    QVERIFY(fs.wantsTargetDistance());
    QVERIFY(fs.wantsCueTime());
    QCOMPARE(EffectScriptCache::categoryForTypes(fs.fixtureTypes()), QString("Dimmer"));

    // An RGB par with a dimmer at the point, a dimmer 1 m out, a colour-only
    // par 2 m out, a colour-wheel mover 4 m out.
    const QList<FireHead> rig = { { 0.0, true, true, false }, { 1.0, false, true, false },
                                  { 2.0, true, false, false }, { 4.0, false, true, true } };
    const QVariantMap hard = { { "edge", 0.0 }, { "spreadTime", 8.0 } };

    // When each catches, to a frame (20 ms): in proportion to its distance.
    const double expect[] = { 0.0, 2.0, 4.0, 8.0 };
    QVector<double> caught(rig.size(), -1);
    for (int tick = 0; tick <= 500; ++tick)
    {
        const double t = tick * 0.02;
        const QList<QVariantMap> f = fireSpreadFrame(fs, rig, t, hard);
        for (int i = 0; i < rig.size(); ++i)
        {
            if (caught[i] < 0 && fireLit(f.at(i)))
                caught[i] = t;
            if (t < expect[i] - 1e-6)
            {
                // Nothing before the front: left to what is under it (Q259).
                QVERIFY2(f.at(i).isEmpty(), qPrintable(QString("head %1 written at %2").arg(i).arg(t)));
            }
        }
    }
    for (int i = 0; i < rig.size(); ++i)
        QVERIFY2(caught[i] >= expect[i] && caught[i] <= expect[i] + 0.041,
                 qPrintable(QString("head %1 caught at %2, not %3").arg(i).arg(caught[i]).arg(expect[i])));
    // Twice as far, twice as late.
    QVERIFY(qAbs(caught[3] - 2 * caught[2]) < 0.1);

    // The flare: hotter and brighter than the settled flame just after the
    // catch, and gone within a second -- then it is the flame alone.
    const QVariantMap noFlare = { { "edge", 0.0 }, { "spreadTime", 8.0 }, { "flare", 0.0 } };
    QVariantMap full = hard;
    full["flare"] = 1.0;
    const QVariantMap flaring = fireSpreadFrame(fs, rig, 2.1, full).at(1);
    const QVariantMap plain = fireSpreadFrame(fs, rig, 2.1, noFlare).at(1);
    QVERIFY2(flaring.value("dimmer").toDouble() > plain.value("dimmer").toDouble() + 0.1,
             qPrintable(QString("%1 vs %2").arg(flaring.value("dimmer").toDouble()).arg(plain.value("dimmer").toDouble())));
    QVERIFY(flaring.value("g").toInt() > plain.value("g").toInt());       // whiter
    QVERIFY(flaring.value("b").toInt() > plain.value("b").toInt());
    QCOMPARE(fireSpreadFrame(fs, rig, 3.1, full).at(1), fireSpreadFrame(fs, rig, 3.1, noFlare).at(1));
    // The colour-only par flares in its colour.
    QVERIFY(fireSpreadFrame(fs, rig, 4.15, full).at(2).value("b").toInt()
            > fireSpreadFrame(fs, rig, 4.15, noFlare).at(2).value("b").toInt());

    // All burning after the spread, and long after still flickering.
    for (double t : { 8.5, 60.0, 600.0 })
        for (const QVariantMap &o : fireSpreadFrame(fs, rig, t, hard))
            QVERIFY2(fireLit(o), qPrintable(QString("dark at %1").arg(t)));
    QVERIFY(fireSpreadFrame(fs, rig, 60.0, hard) != fireSpreadFrame(fs, rig, 60.5, hard));

    // Each kind of head: the dimmer one flickers in level...
    QSet<int> levels;
    for (double t = 10; t < 20; t += 0.5)
        levels.insert(qRound(fireSpreadFrame(fs, rig, t, hard).at(1).value("dimmer").toDouble() * 100));
    QVERIFY(levels.size() > 5);
    // ...the colour-only par burns in fire colours, red over green over blue,
    // with no dimmer (it has none: its colour is its level)...
    for (double t = 10; t < 20; t += 0.5)
    {
        const QVariantMap o = fireSpreadFrame(fs, rig, t, hard).at(2);
        QVERIFY(!o.contains("dimmer"));
        QVERIFY(o.value("r").toInt() >= o.value("g").toInt());
        QVERIFY(o.value("g").toInt() >= o.value("b").toInt());
        QVERIFY(o.value("r").toInt() > 0);
    }
    // ...and the colour wheel keeps one colour (its wheel never chases) and
    // flickers on its dimmer. No pan or tilt from anything.
    QSet<int> wheelLevels;
    for (double t = 10; t < 20; t += 0.5)
    {
        const QList<QVariantMap> f = fireSpreadFrame(fs, rig, t, hard);
        const QVariantMap o = f.at(3);
        QCOMPARE(o.value("r").toInt(), 255);
        QCOMPARE(o.value("g").toInt(), 60);
        QCOMPARE(o.value("b").toInt(), 0);
        wheelLevels.insert(qRound(o.value("dimmer").toDouble() * 100));
        for (const QVariantMap &h : f)
            QVERIFY(!h.contains("pan") && !h.contains("tilt"));
    }
    QVERIFY(wheelLevels.size() > 5);

    // A ragged edge: the same seed, the same fire; another seed, another.
    // Heads still never light before the front's ragged reach.
    const QVariantMap ragged = { { "edge", 1.0 }, { "spreadTime", 8.0 }, { "seed", 3.0 } };
    QVariantMap other = ragged;
    other["seed"] = 4.0;
    bool differs = false;
    for (double t = 0; t < 10; t += 0.25)
    {
        QCOMPARE(fireSpreadFrame(fs, rig, t, ragged), fireSpreadFrame(fs, rig, t, ragged));
        differs = differs || fireSpreadFrame(fs, rig, t, ragged) != fireSpreadFrame(fs, rig, t, other);
    }
    QVERIFY(differs);
    // Edge 1: up to a quarter of the spread early, kindling 0.6 s before.
    for (double t = 0; t < 8.0 * 0.75 - 0.6; t += 0.1)
        QVERIFY(!fireLit(fireSpreadFrame(fs, rig, t, ragged).at(3)));
    for (const QVariantMap &o : fireSpreadFrame(fs, rig, 8.01, ragged))
        QVERIFY(fireLit(o));

    // Spread over the cue's time: the host's _cueTime times it.
    {
        QJSEngine *eng = fs.engine();
        QJSValue fixtures = eng->newArray(2);
        for (int i = 0; i < 2; ++i)
        {
            QJSValue o = eng->newObject();
            o.setProperty("heads", 1);
            o.setProperty("hasDimmer", true);
            o.setProperty("fromTarget", i * 4.0);
            fixtures.setProperty(quint32(i), o);
        }
        auto farLit = [&](double t) {
            QJSValue inputs = eng->newObject();
            inputs.setProperty("_time", t);
            inputs.setProperty("_fromTargetFar", 4.0);
            inputs.setProperty("_cueTime", 2.0);
            QJSValue params = eng->newObject();
            params.setProperty("spreadOver", 1);
            params.setProperty("spreadTime", 30);
            params.setProperty("edge", 0);
            QJSValue state = fs.newState();
            const QJSValue out = fs.callTick(fixtures, inputs, eng->newObject(), params,
                                             state, eng->newObject());
            return out.property(1u).property("dimmer").toNumber() > 0;
        };
        QVERIFY(!farLit(1.9));
        QVERIFY(farLit(2.2));
    }

    /* Pixels not yet reached: every kind left to what is under it (Q259)
       -- one with only a level, an RGB pixel of a bar with no dimmer (the
       show's step bars), one of a bar whose one dimmer serves every
       pixel. */
    {
        QJSEngine *eng = fs.engine();
        QJSValue fixtures = eng->newArray(3);
        for (int i = 0; i < 3; ++i)
        {
            QJSValue o = eng->newObject();
            o.setProperty("heads", 4);
            o.setProperty("headRGB", i >= 1);
            o.setProperty("headWhite", false);
            o.setProperty("hasDimmer", i == 2);
            o.setProperty("fromTarget", 4.0);
            fixtures.setProperty(quint32(i), o);
        }
        QJSValue inputs = eng->newObject();
        inputs.setProperty("_time", 0.5);
        inputs.setProperty("_fromTargetFar", 4.0);
        QJSValue params = eng->newObject();
        params.setProperty("spreadTime", 8);
        params.setProperty("edge", 0);
        QJSValue state = fs.newState();
        const QJSValue out = fs.callTick(fixtures, inputs, eng->newObject(), params, state, eng->newObject());
        QVERIFY(out.property(0u).property("dimmer").isUndefined());
        QVERIFY(out.property(1u).property("dimmer").isUndefined());
        QVERIFY(out.property(1u).property("r").isUndefined());
        QVERIFY(out.property(2u).property("dimmer").isUndefined());
        QVERIFY(out.property(2u).property("r").isUndefined());
    }

    // Everything at the point (an unplaced rig): it all catches at once.
    const QList<FireHead> heap = { { 0.0, true, true, false }, { 0.0, false, true, false } };
    for (const QVariantMap &o : fireSpreadFrame(fs, heap, 0.1, hard))
        QVERIFY(fireLit(o));
}

void EffectInstance_Test::fireSpreadBurnsTheRigFromTheAimTarget()
{
    MonitorProperties *props = m_doc->monitorProperties();
    // A dimmer standing on the point, and a 2 m strip of 8 RGB pixels
    // running away from it, 4 to 6 m out.
    Fixture *dim = oneDimmerFixture(m_doc, 100);
    props->setFixturePosition(dim->id(), 0, 0, QVector3D(1000.0f, 1000.0f, 0));
    QLCFixtureDef *stripDef = makePixelDef("Fire strip", 8, 0);
    {
        QLCFixtureMode *mode = stripDef->modes().first();
        QLCPhysical ph = mode->physical();
        ph.setWidth(2000);
        ph.setHeight(50);
        mode->setPhysical(ph);
    }
    m_doc->fixtureDefCache()->addFixtureDef(stripDef);
    Fixture *strip = new Fixture(m_doc);
    strip->setFixtureDefinition(stripDef, stripDef->modes().first());
    strip->setName("Strip");
    strip->setUniverse(0);
    strip->setAddress(200);
    QVERIFY(m_doc->addFixture(strip));
    props->setFixturePosition(strip->id(), 0, 0, QVector3D(5000.0f, 975.0f, 0));

    StageTarget *point = props->addStageTarget();
    point->setName("Ignition");
    point->setPosition(QVector3D(1.0f, 1.0f, 0));
    QLCPalette *aim = new QLCPalette(QLCPalette::Aim, m_doc);
    aim->setStageTargetId(point->id());
    QVERIFY(m_doc->addPalette(aim));

    QLCPalette *fire = new QLCPalette(QLCPalette::Effect, m_doc);
    fire->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/fire-spread.js");
    fire->setEffectParamValue("spreadTime", 10.0);
    fire->setEffectParamValue("edge", 0.0);
    fire->setEffectParamValue(EffectRuns::runsKey(), 0);      // Loop
    QVERIFY(m_doc->addPalette(fire));

    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixture(dim->id());
    scene->addFixture(strip->id());
    scene->addPalette(aim->id());
    scene->addPalette(fire->id());

    EffectInstance inst(m_doc, scene->id(), fire->id());
    QVERIFY2(inst.isValid(), "fire-spread.js did not load");

    // Each pixel lit (any of its three channels above 0) at clock @p ms.
    auto at = [&](qint64 ms, int &dimmer) {
        inst.setOffStageClock(ms);
        inst.runTick();
        QVector<bool> px(8, false);
        dimmer = -1;
        for (const EffectInstance::DmxWrite &w : inst.dmxWrites())
        {
            if (w.fixtureId == dim->id())
                dimmer = w.value;
            else if (w.fixtureId == strip->id() && w.value > 0 && w.channel < 24)
                px[int(w.channel / 3)] = true;
        }
        return px;
    };

    // The strip's pixels are 4..6 m from the point, each by its own place.
    {
        int cols = 0, rows = 0;
        const QList<EffectInstance::EffectCell> cells = inst.effectiveCells(cols, rows);
        const QJSValue arr = inst.buildFixturesArray(cells, cols, rows);
        QCOMPARE(cells.size(), 9);
        QVector<double> d;
        for (int i = 0; i < cells.size(); ++i)
            if (cells.at(i).fixtureId == strip->id())
                d << arr.property(quint32(i)).property("fromTarget").toNumber();
            else
                QCOMPARE(arr.property(quint32(i)).property("fromTarget").toNumber(), 0.0);
        QCOMPARE(d.size(), 8);
        QVERIFY2(qAbs(d.first() - 4.0) < 0.01 && qAbs(d.last() - 6.0) < 0.01,
                 qPrintable(QString("%1 .. %2").arg(d.first()).arg(d.last())));
        for (int i = 1; i < d.size(); ++i)
            QVERIFY(d.at(i) > d.at(i - 1));
        QCOMPARE(inst.buildInputsObject().property("_fromTargetFar").toNumber(), d.last());
        QVERIFY(inst.buildInputsObject().property("_targetAimed").toBool());
    }

    int dimmer = -1;
    // Half a second in: the dimmer on the point burns, the strip is dark.
    QVector<bool> px = at(500, dimmer);
    QVERIFY2(dimmer > 0, qPrintable(QString("dimmer %1").arg(dimmer)));
    QCOMPARE(px, QVector<bool>(8, false));
    // 8.5 s: the front is 5.1 m out -- the strip's near pixels burn, its far ones not yet.
    px = at(8500, dimmer);
    QVERIFY(px.first());
    QVERIFY(!px.last());
    // 10.5 s on: all of it.
    px = at(10500, dimmer);
    QCOMPARE(px, QVector<bool>(8, true));

    // On Loop it keeps burning and never starts again from the point: well
    // past several Spread times every pixel burns, and it still flickers.
    QList<int> levels;
    for (qint64 ms : { 25000, 40000, 40400, 95000 })
    {
        px = at(ms, dimmer);
        QCOMPARE(px, QVector<bool>(8, true));
        QVERIFY(dimmer > 0);
        levels << dimmer;
    }
    QVERIFY(QSet<int>(levels.begin(), levels.end()).size() > 1);
    QVERIFY(!inst.runDone());

    // No Aim look: it starts at centre stage.
    scene->removePalette(aim->id());
    {
        int cols = 0, rows = 0;
        const QList<EffectInstance::EffectCell> cells = inst.effectiveCells(cols, rows);
        const QJSValue arr = inst.buildFixturesArray(cells, cols, rows);
        const QVector3D c = props->stageCentre();
        const double want = std::hypot(1.0 - c.x(), 1.0 - c.y());
        for (int i = 0; i < cells.size(); ++i)
            if (cells.at(i).fixtureId == dim->id())
                QVERIFY2(qAbs(arr.property(quint32(i)).property("fromTarget").toNumber() - want) < 1e-4,
                         qPrintable(QString("%1, not %2").arg(arr.property(quint32(i)).property("fromTarget").toNumber()).arg(want)));
        QVERIFY(!inst.buildInputsObject().property("_targetAimed").toBool());
    }

    // An effect that does not ask is not given it.
    QLCPalette *flicker = new QLCPalette(QLCPalette::Effect, m_doc);
    flicker->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/fire.js");
    QVERIFY(m_doc->addPalette(flicker));
    scene->addPalette(flicker->id());
    EffectInstance plain(m_doc, scene->id(), flicker->id());
    QVERIFY(plain.isValid());
    {
        int cols = 0, rows = 0;
        const QList<EffectInstance::EffectCell> cells = plain.effectiveCells(cols, rows);
        const QJSValue arr = plain.buildFixturesArray(cells, cols, rows);
        QVERIFY(cells.size() > 0);
        QVERIFY(arr.property(0u).property("fromTarget").isUndefined());
        QVERIFY(plain.buildInputsObject().property("_fromTargetFar").isUndefined());
    }
}

/* Two lights the same way out from the target catch together, one in a framed
   group (its stored place is its middle) and one placed on its own (its
   stored place is its plot icon's corner): two fountains either side of the
   centre line, reported 2026-12-24. */
void EffectInstance_Test::fireSpreadMeasuresALightFromItsMiddle()
{
    MonitorProperties *props = m_doc->monitorProperties();
    QLCFixtureDef *def = makePixelDef("Fountain par", 1, 0);
    {
        QLCFixtureMode *mode = def->modes().first();
        QLCPhysical ph = mode->physical();
        ph.setWidth(400);
        ph.setHeight(200);
        mode->setPhysical(ph);
    }
    m_doc->fixtureDefCache()->addFixtureDef(def);
    auto add = [&](const QString &name, quint32 address, const QVector3D &at) {
        Fixture *f = new Fixture(m_doc);
        f->setFixtureDefinition(def, def->modes().first());
        f->setName(name);
        f->setUniverse(0);
        f->setAddress(address);
        m_doc->addFixture(f);
        props->setFixturePosition(f->id(), 0, 0, at);
        return f;
    };
    // Middles at (1, 5) and (9, 5); the target on (5, 1), between them.
    Fixture *framed = add("SR", 100, QVector3D(1000.0f, 5000.0f, 0));
    Fixture *loose = add("SL", 110, QVector3D(8800.0f, 4900.0f, 0));
    const quint32 group = 7;
    props->createGroup(group, "Fountain", MonitorProperties::defaultLayerId);
    props->setGroupHasFrame(group, true);
    props->setFixtureGroup(framed->id(), group);
    FixtureRigProps rp = props->fixtureRigProps(framed->id());
    rp.groupLocal = QVector3D(1.0f, 5.0f, 0);       // the frame stands on the origin
    props->setFixtureRigProps(framed->id(), rp);
    QCOMPARE(props->fixtureFrameGroup(framed->id()), group);
    QCOMPARE(props->fixtureFrameGroup(loose->id()), quint32(0));

    StageTarget *point = props->addStageTarget();
    point->setPosition(QVector3D(5.0f, 1.0f, 0));
    QLCPalette *aim = new QLCPalette(QLCPalette::Aim, m_doc);
    aim->setStageTargetId(point->id());
    QVERIFY(m_doc->addPalette(aim));
    QLCPalette *fire = new QLCPalette(QLCPalette::Effect, m_doc);
    fire->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/fire-spread.js");
    fire->setEffectParamValue("edge", 0.0);
    QVERIFY(m_doc->addPalette(fire));
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixture(framed->id());
    scene->addFixture(loose->id());
    scene->addPalette(aim->id());
    scene->addPalette(fire->id());

    EffectInstance inst(m_doc, scene->id(), fire->id());
    QVERIFY2(inst.isValid(), "fire-spread.js did not load");
    int cols = 0, rows = 0;
    const QList<EffectInstance::EffectCell> cells = inst.effectiveCells(cols, rows);
    const QJSValue arr = inst.buildFixturesArray(cells, cols, rows);
    QCOMPARE(cells.size(), 2);
    const double want = std::hypot(4.0, 4.0);
    for (int i = 0; i < cells.size(); ++i)
    {
        const double d = arr.property(quint32(i)).property("fromTarget").toNumber();
        QVERIFY2(qAbs(d - want) < 1e-3,
                 qPrintable(QString("%1: %2, not %3").arg(m_doc->fixture(cells.at(i).fixtureId)->name())
                            .arg(d).arg(want)));
    }
}

void EffectInstance_Test::mirrorPairsFindTheHeadAcrossTheLine()
{
    auto head = [](float x, float y, int kind = 0, float z = 0) {
        return MirrorPairs::Head{ QVector3D(x, y, z), kind, true };
    };
    // Across x = 5: 0 and 1 are 10 cm out of true; 2 is another kind; 3 is
    // on the line; 4 and 5 stand on one side; 6 has nobody within reach.
    QVector<MirrorPairs::Head> heads;
    heads << head(1.0f, 4.0f) << head(9.1f, 4.0f) << head(9.0f, 4.0f, 1)
          << head(5.0f, 4.0f) << head(5.3f, 8.0f) << head(5.4f, 8.0f) << head(0.5f, 0.0f);
    QCOMPARE(MirrorPairs::find(heads, 5.0), QVector<int>({ 1, 0, -1, -1, -1, -1, -1 }));

    // One above the other: the one at its height, not the first found.
    heads.clear();
    heads << head(4.0f, 2.0f, 0, 3.0f) << head(6.0f, 2.0f, 0, 2.5f) << head(6.0f, 2.0f, 0, 3.0f);
    QCOMPARE(MirrorPairs::find(heads, 5.0), QVector<int>({ 2, -1, 0 }));

    // The nearest go together first; the two left over still find each other.
    heads.clear();
    heads << head(4.0f, 2.0f) << head(4.0f, 2.3f) << head(6.0f, 2.25f) << head(6.0f, 1.6f);
    QCOMPARE(MirrorPairs::find(heads, 5.0), QVector<int>({ 3, 2, 1, 0 }));

    // One that isn't placed is left out; nothing at all is nothing.
    heads[2].placed = false;
    QCOMPARE(MirrorPairs::find(heads, 5.0), QVector<int>({ 3, -1, -1, 0 }));
    QVERIFY(MirrorPairs::find(QVector<MirrorPairs::Head>(), 5.0).isEmpty());
}

/* Edge Match: two rings of lights either side of the target, one 8 cm out of
   true, catch pair by pair at the same moment however ragged the Edge, and
   without it they don't (asked for 2026-12-24, his fountains). */
void EffectInstance_Test::fireSpreadEdgeMatchesLeftAndRight()
{
    MonitorProperties *props = m_doc->monitorProperties();
    QLCFixtureDef *def = makePixelDef("Match par", 1, 0);
    m_doc->fixtureDefCache()->addFixtureDef(def);
    QList<quint32> right, left;
    for (int i = 0; i < 12; ++i)
    {
        const bool sl = i >= 6;
        const double a = (i % 6) * M_PI / 3.0 + 0.2;
        const double x = 4.0 + 0.45 * std::cos(a);          // out from the line
        Fixture *f = new Fixture(m_doc);
        f->setFixtureDefinition(def, def->modes().first());
        f->setName(QString("%1 %2").arg(sl ? "SL" : "SR").arg(i % 6));
        f->setUniverse(0);
        f->setAddress(quint32(100 + i * 3));
        QVERIFY(m_doc->addFixture(f));
        props->setFixturePosition(f->id(), 0, 0,
            QVector3D(float(1000.0 * (sl ? 5.0 + x + 0.08 : 5.0 - x)), float(1000.0 * (5.0 + 0.45 * std::sin(a))), 0));
        (sl ? left : right) << f->id();
    }
    StageTarget *point = props->addStageTarget();
    point->setPosition(QVector3D(5.0f, 1.0f, 0));
    QLCPalette *aim = new QLCPalette(QLCPalette::Aim, m_doc);
    aim->setStageTargetId(point->id());
    QVERIFY(m_doc->addPalette(aim));

    // When each light is reached, ms: its flash, past the faint glow before
    // it, which flickers on its own in each light.
    auto caught = [&](const QString &script, const QMap<QString, double> &set) {
        QLCPalette *pal = new QLCPalette(QLCPalette::Effect, m_doc);
        pal->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/" + script);
        for (auto it = set.constBegin(); it != set.constEnd(); ++it)
            pal->setEffectParamValue(it.key(), it.value());
        pal->setEffectParamValue(EffectRuns::runsKey(), 0);
        m_doc->addPalette(pal);
        Scene *scene = new Scene(m_doc);
        m_doc->addFunction(scene);
        for (quint32 fid : right + left)
            scene->addFixture(fid);
        scene->addPalette(aim->id());
        scene->addPalette(pal->id());
        EffectInstance inst(m_doc, scene->id(), pal->id());
        QHash<quint32, qint64> at;
        for (qint64 ms = 0; ms <= 9000 && at.size() < 12; ms += 20)
        {
            inst.setOffStageClock(ms);
            inst.runTick();
            for (const EffectInstance::DmxWrite &w : inst.dmxWrites())
                if (w.value > 100 && !at.contains(w.fixtureId))
                    at.insert(w.fixtureId, ms);
        }
        return at;
    };
    auto apart = [&](const QHash<quint32, qint64> &at) {
        qint64 worst = 0;
        for (int i = 0; i < 6; ++i)
            worst = qMax(worst, qAbs(at.value(right.at(i)) - at.value(left.at(i))));
        return worst;
    };

    for (const QString &script : { QString("fire-spread.js"), QString("spell-spread.js") })
    {
        const QMap<QString, double> ragged({ { "spreadTime", 8.0 }, { "edge", 0.6 } });
        const auto off = caught(script, ragged);
        QCOMPARE(off.size(), 12);
        QVERIFY2(apart(off) > 200, qPrintable(QString("%1 off: %2 ms apart").arg(script).arg(apart(off))));

        QMap<QString, double> matched = ragged;
        matched.insert("edgeMatch", 1.0);
        const auto on = caught(script, matched);
        QCOMPARE(on.size(), 12);
        QVERIFY2(apart(on) <= 20, qPrintable(QString("%1 matched: %2 ms apart").arg(script).arg(apart(on))));
        // Still ragged: not all the lights of one side in the order they stand.
        QMap<QString, double> clean = matched;
        clean.insert("edge", 0.0);
        QVERIFY(on != caught(script, clean));
    }

    // Spell Spread in from stage left reaches the two sides apart, matched or not.
    const auto swept = caught("spell-spread.js", { { "spreadTime", 8.0 }, { "edge", 0.0 },
                                                   { "from", 3.0 }, { "edgeMatch", 1.0 } });
    QVERIFY(swept.value(right.first()) - swept.value(left.first()) > 4000);
}

void EffectInstance_Test::fireSpreadFrontAndBehindTakesItsOwnColours()
{
    MonitorProperties *props = m_doc->monitorProperties();
    // An RGB par (no dimmer) on the point, a dimmer 2 m out, a colour-wheel
    // mover (its dimmer in its head) 4 m out.
    QLCFixtureDef *parDef = makePixelDef("Front par", 1, 0);
    m_doc->fixtureDefCache()->addFixtureDef(parDef);
    Fixture *par = new Fixture(m_doc);
    par->setFixtureDefinition(parDef, parDef->modes().first());
    par->setUniverse(0);
    par->setAddress(300);
    QVERIFY(m_doc->addFixture(par));
    props->setFixturePosition(par->id(), 0, 0, QVector3D(1000.0f, 1000.0f, 0));
    Fixture *dim = oneDimmerFixture(m_doc, 100);
    props->setFixturePosition(dim->id(), 0, 0, QVector3D(3000.0f, 1000.0f, 0));

    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test"); def->setModel("FireWheelSpot");
    def->setType(QLCFixtureDef::MovingHead);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    QLCChannel *pan = new QLCChannel(); pan->setName("Pan"); pan->setPreset(QLCChannel::PositionPan);
    QLCChannel *wheel = new QLCChannel(); wheel->setName("Color wheel"); wheel->setGroup(QLCChannel::Colour);
    const struct { int lo, hi; QColor c; const char *n; } wheelSlots[] = {
        { 0, 9, QColor(255, 255, 255), "Open" }, { 10, 19, QColor(255, 0, 0), "Red" },
        { 20, 29, QColor(0, 0, 255), "Blue" }, { 30, 39, QColor(255, 140, 0), "Orange" } };
    for (const auto &sl : wheelSlots)
    {
        QLCCapability *cap = new QLCCapability(uchar(sl.lo), uchar(sl.hi), sl.n);
        cap->setResource(0, sl.c);
        wheel->addCapability(cap);
    }
    QLCChannel *wdim = new QLCChannel(); wdim->setName("Dimmer"); wdim->setPreset(QLCChannel::IntensityDimmer);
    QList<QLCChannel *> chans = { pan, wheel, wdim };
    for (int c = 0; c < chans.size(); c++)
    {
        def->addChannel(chans.at(c));
        mode->insertChannel(chans.at(c), c);
    }
    QLCFixtureHead head;
    head.addChannel(0); head.addChannel(1); head.addChannel(2);
    mode->insertHead(-1, head);
    mode->cacheHeads();
    def->addMode(mode);
    m_doc->fixtureDefCache()->addFixtureDef(def);
    Fixture *spot = new Fixture(m_doc);
    spot->setFixtureDefinition(def, mode);
    spot->setUniverse(0);
    spot->setAddress(400);
    QVERIFY(m_doc->addFixture(spot));
    props->setFixturePosition(spot->id(), 0, 0, QVector3D(5000.0f, 1000.0f, 0));

    StageTarget *point = props->addStageTarget();
    point->setName("Ignition");
    point->setPosition(QVector3D(1.0f, 1.0f, 0));
    QLCPalette *aim = new QLCPalette(QLCPalette::Aim, m_doc);
    aim->setStageTargetId(point->id());
    QVERIFY(m_doc->addPalette(aim));

    // Front and Behind, a hard edge, no flare: the front 2 s wide.
    QLCPalette *fire = new QLCPalette(QLCPalette::Effect, m_doc);
    fire->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/fire-spread.js");
    fire->setEffectParamValue("colours", 1);
    fire->setEffectParamValue("spreadTime", 8.0);
    fire->setEffectParamValue("edge", 0.0);
    fire->setEffectParamValue("flare", 0.0);
    fire->setEffectParamValue("frontWidth", 2.0);
    fire->setEffectParamValue(EffectRuns::runsKey(), 0);      // Loop
    QVERIFY(m_doc->addPalette(fire));
    // The effect's own colours, under it: blue the front, red behind.
    QLCPalette *blue = new QLCPalette(QLCPalette::Color, m_doc);
    blue->setValue(QColor(0, 0, 255));
    QVERIFY(m_doc->addPalette(blue));
    QLCPalette *red = new QLCPalette(QLCPalette::Color, m_doc);
    red->setValue(QColor(255, 0, 0));
    QVERIFY(m_doc->addPalette(red));
    QVERIFY(QLCPalette::effectUsesLookColours(fire));          // they are its own, not painted on

    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    for (Fixture *fx : { par, dim, spot })
        scene->addFixture(fx->id());
    for (QLCPalette *p : { aim, fire, blue, red })
        scene->addPalette(p->id());
    EffectInstance inst(m_doc, scene->id(), fire->id());
    QVERIFY2(inst.isValid(), "fire-spread.js did not load");

    // What each channel gets at clock @p ms: (fixture, channel) -> value.
    auto at = [&](qint64 ms) {
        inst.setOffStageClock(ms);
        inst.runTick();
        QHash<QPair<quint32, quint32>, int> out;
        for (const EffectInstance::DmxWrite &w : inst.dmxWrites())
            out.insert(qMakePair(w.fixtureId, w.channel), w.value);
        return out;
    };
    auto v = [](const QHash<QPair<quint32, quint32>, int> &f, Fixture *fx, quint32 ch) {
        return f.value(qMakePair(fx->id(), ch), -1);
    };

    // 1 s: the par, reached, is the front's blue; the dimmer and the
    // mover not yet reached are not written (left to what is under them).
    QHash<QPair<quint32, quint32>, int> f = at(1000);
    QVERIFY2(qAbs(inst.buildInputsObject().property("_fromTargetFar").toNumber() - 4.0) < 1e-3,
             qPrintable(QString::number(inst.buildInputsObject().property("_fromTargetFar").toNumber())));
    QCOMPARE(v(f, par, 0), 0);
    QCOMPARE(v(f, par, 1), 0);
    QCOMPARE(v(f, par, 2), 255);
    QCOMPARE(v(f, dim, 0), -1);
    QCOMPARE(v(f, spot, 2), -1);
    // 3 s: the backfill has reached the par: red, burning.
    QSet<int> reds;
    for (qint64 ms = 3000; ms < 8000; ms += 250)
    {
        f = at(ms);
        QVERIFY2(v(f, par, 0) > 0, qPrintable(QString("par dark at %1 ms").arg(ms)));
        QCOMPARE(v(f, par, 1), 0);
        QCOMPARE(v(f, par, 2), 0);
        reds.insert(v(f, par, 0));
        if (ms >= 4100)
            QVERIFY(v(f, dim, 0) > 0);                          // the dimmer burns as Fire's
        QCOMPARE(v(f, spot, 2), -1);                            // the mover, 4 m out: not yet
    }
    QVERIFY2(reds.size() > 4, "the backfill does not flicker");
    // 9 s: the mover is reached: its wheel on blue, its dimmer full.
    f = at(9000);
    QVERIFY2(v(f, spot, 1) >= 20 && v(f, spot, 1) <= 29, qPrintable(QString("wheel at %1").arg(v(f, spot, 1))));
    QCOMPARE(v(f, spot, 2), 255);
    // 11 s on: the backfill: the wheel on red, the flicker on its dimmer.
    // It never moves (no pan).
    QSet<int> levels;
    for (qint64 ms = 11000; ms < 16000; ms += 250)
    {
        f = at(ms);
        QVERIFY2(v(f, spot, 1) >= 10 && v(f, spot, 1) <= 19, qPrintable(QString("wheel at %1").arg(v(f, spot, 1))));
        levels.insert(v(f, spot, 2));
        QVERIFY(!f.contains(qMakePair(spot->id(), quint32(0))));
    }
    QVERIFY(levels.size() > 4);
}

namespace
{
/* An RGBW wash with no dimmer channel: one head of red, green, blue and
   white (an RGBW par, the show's XL-450 rows in one). */
Fixture *rgbwWash(Doc *doc, const QString &name, quint32 address, quint32 universe = 1, bool white = true)
{
    const QString model = white ? QStringLiteral("RGBW wash") : QStringLiteral("RGB wash");
    QLCFixtureDef *def = doc->fixtureDefCache()->fixtureDef("Test", model);
    if (def == nullptr)
    {
        def = new QLCFixtureDef();
        def->setManufacturer("Test"); def->setModel(model);
        def->setType(QLCFixtureDef::ColorChanger);
        QLCFixtureMode *mode = new QLCFixtureMode(def);
        mode->setName(white ? "4ch" : "3ch");
        const QLCChannel::Preset presets[] = { QLCChannel::IntensityRed, QLCChannel::IntensityGreen,
                                               QLCChannel::IntensityBlue, QLCChannel::IntensityWhite };
        for (int c = 0; c < (white ? 4 : 3); ++c)
        {
            QLCChannel *ch = new QLCChannel();
            ch->setName(QString("c%1").arg(c));
            ch->setPreset(presets[c]);
            def->addChannel(ch);
            mode->insertChannel(ch, quint32(c));
        }
        def->addMode(mode);
        doc->fixtureDefCache()->addFixtureDef(def);
    }
    Fixture *fx = new Fixture(doc);
    fx->setFixtureDefinition(def, def->modes().first());
    fx->setName(name);
    fx->setUniverse(universe);
    fx->setAddress(address);
    if (!doc->addFixture(fx))
        return nullptr;
    return fx;
}

QLCPalette *effectOn(Doc *doc, const QString &script, const QVariantMap &set)
{
    QLCPalette *p = new QLCPalette(QLCPalette::Effect, doc);
    p->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/" + script);
    for (auto it = set.constBegin(); it != set.constEnd(); ++it)
        p->setEffectParamValue(it.key(), it.value().toDouble());
    p->setEffectParamValue(EffectRuns::runsKey(), 0);      // Loop
    doc->addPalette(p);
    return p;
}

QLCPalette *colourLook(Doc *doc, const QColor &c)
{
    QLCPalette *p = new QLCPalette(QLCPalette::Color, doc);
    p->setValue(c);
    doc->addPalette(p);
    return p;
}

/* (fixture, channel) -> value the effect writes at clock @p ms. */
QHash<QPair<quint32, quint32>, int> writesAt(EffectInstance &inst, qint64 ms)
{
    inst.setOffStageClock(ms);
    inst.runTick();
    QHash<QPair<quint32, quint32>, int> out;
    for (const EffectInstance::DmxWrite &w : inst.dmxWrites())
        out.insert(qMakePair(w.fixtureId, w.channel), w.value);
    return out;
}
}

void EffectInstance_Test::baseValuesKeptUntilTheLookChanges()
{
    // A par with a master dimmer on channel 0, and an effect at half.
    QLCFixtureDef *dimDef = new QLCFixtureDef();
    dimDef->setManufacturer("Test"); dimDef->setModel("Kept base par");
    {
        QLCFixtureMode *mode = new QLCFixtureMode(dimDef);
        mode->setName("4ch");
        const QLCChannel::Preset presets[] = { QLCChannel::IntensityMasterDimmer, QLCChannel::IntensityRed,
                                               QLCChannel::IntensityGreen, QLCChannel::IntensityBlue };
        for (int c = 0; c < 4; ++c)
        {
            QLCChannel *ch = new QLCChannel();
            ch->setName(QString("k%1").arg(c));
            ch->setPreset(presets[c]);
            dimDef->addChannel(ch);
            mode->insertChannel(ch, quint32(c));
        }
        QLCFixtureHead head;
        head.addChannel(1); head.addChannel(2); head.addChannel(3);
        mode->insertHead(-1, head);
        mode->cacheHeads();
        dimDef->addMode(mode);
    }
    m_doc->fixtureDefCache()->addFixtureDef(dimDef);
    Fixture *par = new Fixture(m_doc);
    par->setFixtureDefinition(dimDef, dimDef->modes().first());
    par->setUniverse(0);
    par->setAddress(100);
    QVERIFY(m_doc->addFixture(par));
    QCOMPARE(par->masterIntensityChannel(), 0u);

    QTemporaryDir dir;
    QFile js(dir.filePath("half.js"));
    QVERIFY(js.open(QIODevice::WriteOnly));
    js.write("(function() { var e = {}; e.apiVersion = 1; e.name = 'Half';"
             " e.tick = function(fixtures) { return fixtures.map(function() { return { dimmer: 0.5 }; }); };"
             " return e; })()");
    js.close();
    m_palette->setScriptPath(js.fileName());

    QLCPalette *dim = new QLCPalette(QLCPalette::Dimmer, m_doc);
    dim->setValue(200);
    QVERIFY(m_doc->addPalette(dim));
    Scene *scene = new Scene(m_doc);
    QVERIFY(m_doc->addFunction(scene));
    scene->addFixture(par->id());
    scene->addPalette(dim->id());
    scene->addPalette(m_palette->id());

    EffectInstance inst(m_doc, scene->id(), m_palette->id());
    QVERIFY(inst.isValid());
    const auto key = qMakePair(par->id(), 0u);
    qint64 at = 1000;
    auto level = [&]() { return writesAt(inst, at += 20).value(key, -1); };

    QCOMPARE(level(), 100);                 // half of the look's 200
    // Kept: the next ticks do not work them out again.
    QVERIFY(inst.m_sceneBaseBuilt);
    const quint32 rev = inst.m_sceneBaseRevision;
    for (int i = 0; i < 5; ++i)
    {
        QCOMPARE(level(), 100);
        QCOMPARE(inst.m_sceneBaseRevision, rev);
        QVERIFY(inst.m_sceneBaseAge > 0);
    }

    // The palette changes: the very next tick has it.
    dim->setValue(100);
    QCOMPARE(level(), 50);

    // Its list changes (a Dimmer at full put on after it): the next tick.
    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer, m_doc);
    full->setValue(255);
    QVERIFY(m_doc->addPalette(full));
    const quint32 before = QLCPalette::lookRevision();
    {
        // As a runtime layer change does: no revision of its own.
        QMutexLocker l(&scene->m_bindingsMutex);
        scene->m_palettes.insert(1, full->id());
    }
    QCOMPARE(QLCPalette::lookRevision(), before);
    QCOMPARE(level(), 128);                 // half of 255, the later Dimmer

    // At most kSceneBaseMaxAge ticks: a change nothing announced shows.
    {
        QMutexLocker l(&scene->m_bindingsMutex);
        scene->m_palettes.removeAll(full->id());
    }
    QCOMPARE(level(), 50);                  // the list back as it was
    dim->m_values = QVariantList() << 40;   // untold: no setter, no revision
    int ticks = 0;
    while (level() != 20 && ticks < EffectInstance::kSceneBaseMaxAge + 2)
        ++ticks;
    QVERIFY2(ticks <= EffectInstance::kSceneBaseMaxAge,
             qPrintable(QString("an untold change took %1 ticks to show").arg(ticks)));

    // Under a still Aim, kept too: the aim's own values are rechecked each
    // tick, and only a change there rebuilds the base.
    QLCPalette *aim = new QLCPalette(QLCPalette::Aim, m_doc);
    QVERIFY(m_doc->addPalette(aim));
    scene->addPalette(aim->id());
    const int underAim = level();
    QCOMPARE(level(), underAim);
    QVERIFY(inst.m_sceneBaseAge > 0);
    QCOMPARE(level(), underAim);
}

void EffectInstance_Test::everyAnswerKeyHasItsOwnPlace()
{
    // Every key EFFECTSCRIPT_API.md lets an answer carry, each in a place of
    // its own: a name read by its letters (not a hash) that missed one would
    // drop that key from every effect without a word.
    const QStringList keys = {
        "r", "g", "b", "w", "a", "uv", "dimmer", "level", "pan", "tilt",
        "panSpin", "tiltSpin", "aimX", "aimY", "aimZ", "zoom", "focus", "iris",
        "frost", "gobo", "pattern", "shutterOpen", "strobeRate", "strobe", "mix",
        "tape", "echo", "echoEvery" };
    QCOMPARE(keys.size(), EffectInstance::intentKeyCount());
    QSet<int> places;
    for (const QString &k : keys)
    {
        const int at = EffectInstance::intentKeyPlace(k);
        QVERIFY2(at >= 0 && at < EffectInstance::intentKeyCount(), qPrintable(k));
        places.insert(at);
    }
    QCOMPARE(places.size(), keys.size());
    // Near misses and the host's own names are not keys.
    const QStringList notKeys = { "", "R", "Pan", "pa", "tilts", "aimx", "Dimmer",
                                  "Strobe", "shutter", "x", "phase", "id" };
    for (const QString &k : notKeys)
        QCOMPARE(EffectInstance::intentKeyPlace(k), -1);
}

void EffectInstance_Test::fireSpreadTakesItsOwnDimmer()
{
    // An RGB par with no dimmer, and a par with a master dimmer, side by side.
    QLCFixtureDef *parDef = makePixelDef("Dimmed par", 1, 0);
    m_doc->fixtureDefCache()->addFixtureDef(parDef);
    Fixture *par = new Fixture(m_doc);
    par->setFixtureDefinition(parDef, parDef->modes().first());
    par->setUniverse(1);
    par->setAddress(0);
    QVERIFY(m_doc->addFixture(par));
    QLCFixtureDef *dimDef = new QLCFixtureDef();
    dimDef->setManufacturer("Test"); dimDef->setModel("Dimmer par");
    {
        QLCFixtureMode *mode = new QLCFixtureMode(dimDef);
        mode->setName("4ch");
        const QLCChannel::Preset presets[] = { QLCChannel::IntensityMasterDimmer, QLCChannel::IntensityRed,
                                               QLCChannel::IntensityGreen, QLCChannel::IntensityBlue };
        for (int c = 0; c < 4; ++c)
        {
            QLCChannel *ch = new QLCChannel();
            ch->setName(QString("d%1").arg(c));
            ch->setPreset(presets[c]);
            dimDef->addChannel(ch);
            mode->insertChannel(ch, quint32(c));
        }
        QLCFixtureHead head;                  // the colours; the dimmer is the master
        head.addChannel(1); head.addChannel(2); head.addChannel(3);
        mode->insertHead(-1, head);
        mode->cacheHeads();
        dimDef->addMode(mode);
    }
    m_doc->fixtureDefCache()->addFixtureDef(dimDef);
    Fixture *dimPar = new Fixture(m_doc);
    dimPar->setFixtureDefinition(dimDef, dimDef->modes().first());
    dimPar->setUniverse(1);
    dimPar->setAddress(10);
    QVERIFY(m_doc->addFixture(dimPar));
    QVERIFY(dimPar->masterIntensityChannel() == 0);

    auto dimmerLook = [&]() {
        QLCPalette *half = new QLCPalette(QLCPalette::Dimmer, m_doc);
        half->setValue(128);
        m_doc->addPalette(half);
        return half->id();
    };
    for (int colours = 0; colours <= 1; ++colours)
    {
        /* The same fire three times: by itself; with a Dimmer at 50% under
           it (its own); with the look's own Dimmer at 50% above it as well
           -- each applied once: a quarter, not an eighth. */
        auto look = [&](bool own, bool lookDimmer) {
            QLCPalette *fire = effectOn(m_doc, "fire-spread.js",
                                        { { "colours", colours }, { "edge", 0.0 }, { "flare", 0.0 } });
            Scene *scene = new Scene(m_doc);
            m_doc->addFunction(scene);
            scene->addFixture(par->id());
            scene->addFixture(dimPar->id());
            if (lookDimmer)
                scene->addPalette(dimmerLook());
            scene->addPalette(fire->id());
            if (colours == 1)
            {
                scene->addPalette(colourLook(m_doc, QColor(0, 0, 255))->id());
                scene->addPalette(colourLook(m_doc, QColor(255, 0, 0))->id());
            }
            if (own)
                scene->addPalette(dimmerLook());
            return qMakePair(scene, fire);
        };
        const auto plain = look(false, false);
        const auto owned = look(true, false);
        const auto both = look(true, true);
        EffectInstance a(m_doc, plain.first->id(), plain.second->id());
        EffectInstance b(m_doc, owned.first->id(), owned.second->id());
        EffectInstance c(m_doc, both.first->id(), both.second->id());
        QVERIFY(a.isValid() && b.isValid() && c.isValid());
        int compared = 0;
        for (qint64 ms = 10000; ms < 20000; ms += 500)
        {
            const auto full = writesAt(a, ms);
            const auto half = writesAt(b, ms);
            const auto quarter = writesAt(c, ms);
            // What carries the level: the RGB par's colour, the other's dimmer.
            const QList<QPair<quint32, quint32>> levels = {
                qMakePair(par->id(), 0u), qMakePair(par->id(), 1u), qMakePair(par->id(), 2u),
                qMakePair(dimPar->id(), 0u) };
            for (const auto &k : levels)
            {
                const int f = full.value(k, 0);
                const int h = half.value(k, 0);
                const int q = quarter.value(k, 0);
                QVERIFY2(qAbs(h - qRound(f * 128.0 / 255.0)) <= 1,
                         qPrintable(QString("colours %1, %2 ms, fixture %3 channel %4: %5 with its own Dimmer at 50%, %6 without")
                                    .arg(colours).arg(ms).arg(k.first).arg(k.second).arg(h).arg(f)));
                QVERIFY2(qAbs(q - qRound(f * (128.0 / 255.0) * (128.0 / 255.0))) <= 2,
                         qPrintable(QString("colours %1, %2 ms, fixture %3 channel %4: %5 with the look's and its own Dimmer at 50%, %6 without")
                                    .arg(colours).arg(ms).arg(k.first).arg(k.second).arg(q).arg(f)));
                if (f > 20)
                    ++compared;
            }
            // The dimmer par's colour is the fire's, not dimmed again.
            QCOMPARE(half.value(qMakePair(dimPar->id(), 1u), 0), full.value(qMakePair(dimPar->id(), 1u), 0));
        }
        QVERIFY(compared > 20);
    }
}

void EffectInstance_Test::fireSpreadIntensityScalesTheFire()
{
    {
        EffectScript fs;
        QVERIFY(fs.load(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/fire-spread.js"));
        bool found = false;
        for (const EffectScript::ParamDef &d : fs.paramDefs())
            if (d.name == QLatin1String("fireIntensity"))
            {
                found = true;
                QCOMPARE(d.displayLabel(), QString("Intensity"));
                QCOMPARE(d.unit, QString("%"));
                QCOMPARE(d.min, 0.0f);
                QCOMPARE(d.max, 100.0f);
                QCOMPARE(d.defaultValue, 100.0f);
            }
        QVERIFY2(found, "Fire Spread has no Intensity setting");
    }

    // An RGB par with no dimmer, a par with a master dimmer, a relay.
    QLCFixtureDef *parDef = makePixelDef("Intensity par", 1, 0);
    m_doc->fixtureDefCache()->addFixtureDef(parDef);
    Fixture *par = new Fixture(m_doc);
    par->setFixtureDefinition(parDef, parDef->modes().first());
    par->setUniverse(1);
    par->setAddress(0);
    QVERIFY(m_doc->addFixture(par));
    QLCFixtureDef *dimDef = new QLCFixtureDef();
    dimDef->setManufacturer("Test"); dimDef->setModel("Intensity dimmer par");
    {
        QLCFixtureMode *mode = new QLCFixtureMode(dimDef);
        mode->setName("4ch");
        const QLCChannel::Preset presets[] = { QLCChannel::IntensityMasterDimmer, QLCChannel::IntensityRed,
                                               QLCChannel::IntensityGreen, QLCChannel::IntensityBlue };
        for (int c = 0; c < 4; ++c)
        {
            QLCChannel *ch = new QLCChannel();
            ch->setName(QString("d%1").arg(c));
            ch->setPreset(presets[c]);
            dimDef->addChannel(ch);
            mode->insertChannel(ch, quint32(c));
        }
        QLCFixtureHead head;
        head.addChannel(1); head.addChannel(2); head.addChannel(3);
        mode->insertHead(-1, head);
        mode->cacheHeads();
        dimDef->addMode(mode);
    }
    m_doc->fixtureDefCache()->addFixtureDef(dimDef);
    Fixture *dimPar = new Fixture(m_doc);
    dimPar->setFixtureDefinition(dimDef, dimDef->modes().first());
    dimPar->setUniverse(1);
    dimPar->setAddress(10);
    QVERIFY(m_doc->addFixture(dimPar));

    for (int colours = 0; colours <= 1; ++colours)
    {
        auto look = [&](double intensity) {
            QVariantMap set = { { "colours", colours }, { "edge", 0.0 }, { "flare", 0.0 } };
            if (intensity >= 0)
                set.insert("fireIntensity", intensity);
            QLCPalette *fire = effectOn(m_doc, "fire-spread.js", set);
            Scene *scene = new Scene(m_doc);
            m_doc->addFunction(scene);
            scene->addFixture(par->id());
            scene->addFixture(dimPar->id());
            scene->addPalette(fire->id());
            if (colours == 1)
            {
                scene->addPalette(colourLook(m_doc, QColor(0, 0, 255))->id());
                scene->addPalette(colourLook(m_doc, QColor(255, 0, 0))->id());
            }
            return qMakePair(scene, fire);
        };
        const auto asItWas = look(-1);          // never set: 100 %
        const auto full = look(100);
        const auto half = look(50);
        /* A look saved before Intensity, with the old 0-1 "intensity" at
           0.5: loaded, it is Intensity 50 % and the old key is gone. */
        const auto old = look(-1);
        {
            QLCPalette src(QLCPalette::Effect, m_doc);
            src.setID(old.second->id());
            src.setScriptPath(old.second->scriptPath());
            for (auto it = old.second->effectParamValues().constBegin();
                 it != old.second->effectParamValues().constEnd(); ++it)
                src.setEffectParamValue(it.key(), it.value());
            src.setEffectParamValue("intensity", 0.5);
            QBuffer buf;
            buf.open(QIODevice::WriteOnly);
            QXmlStreamWriter w(&buf);
            QVERIFY(src.saveXML(&w));
            buf.close();
            buf.open(QIODevice::ReadOnly);
            QXmlStreamReader r(&buf);
            r.readNextStartElement();
            old.second->clearEffectParamValues();
            const QString path = old.second->scriptPath();
            QVERIFY(old.second->loadXML(r));
            old.second->setScriptPath(path);     // saved by name; a show's load finds the file
            QCOMPARE(old.second->effectParamValues().value("fireIntensity"), 50.0);
            QVERIFY(!old.second->effectParamValues().contains("intensity"));
        }
        EffectInstance a(m_doc, asItWas.first->id(), asItWas.second->id());
        EffectInstance b(m_doc, full.first->id(), full.second->id());
        EffectInstance c(m_doc, half.first->id(), half.second->id());
        EffectInstance d(m_doc, old.first->id(), old.second->id());
        QVERIFY(a.isValid() && b.isValid() && c.isValid() && d.isValid());
        int compared = 0;
        for (qint64 ms = 10000; ms < 20000; ms += 500)
        {
            const auto unset = writesAt(a, ms);
            const auto f100 = writesAt(b, ms);
            const auto f50 = writesAt(c, ms);
            QCOMPARE(unset, f100);
            QCOMPARE(writesAt(d, ms), f50);       // the old 0.5 plays as 50 %
            // What carries the level: the RGB par's colour, the other's dimmer.
            const QList<QPair<quint32, quint32>> levels = {
                qMakePair(par->id(), 0u), qMakePair(par->id(), 1u), qMakePair(par->id(), 2u),
                qMakePair(dimPar->id(), 0u) };
            for (const auto &k : levels)
            {
                const int f = f100.value(k, 0);
                const int h = f50.value(k, 0);
                QVERIFY2(qAbs(h - qRound(f * 0.5)) <= 1,
                         qPrintable(QString("colours %1, %2 ms, fixture %3 channel %4: %5 at Intensity 50%, %6 at 100%")
                                    .arg(colours).arg(ms).arg(k.first).arg(k.second).arg(h).arg(f)));
                if (f > 20)
                    ++compared;
            }
            // The dimmer par's colour is the fire's, not dimmed again.
            for (quint32 ch : { 1u, 2u, 3u })
                QCOMPARE(f50.value(qMakePair(dimPar->id(), ch), 0), f100.value(qMakePair(dimPar->id(), ch), 0));
        }
        QVERIFY(compared > 20);
    }
}

void EffectInstance_Test::spotlightChaseBrightensTheColourUnderIt()
{
    /* Washes with no dimmer and no colour of the chase's own: the cue's red
       under them (a layer before the effect). The hot spot is that red at
       the chase's level, the trail dims it; green, blue and white stay 0 --
       never white, never an emitter the cue has at 0. An RGB wash and an
       RGBW one. */
    for (int white = 0; white <= 1; ++white)
    {
        cleanup();
        init();
        const int width = white ? 4 : 3;
        QList<Fixture *> washes;
        for (int i = 0; i < 4; ++i)
        {
            washes << rgbwWash(m_doc, QString("Wash %1").arg(i + 1), quint32(100 + i * 8), 0, white == 1);
            QVERIFY(washes.last() != nullptr);
        }
        QLCPalette *chase = effectOn(m_doc, "spotlight-chase.js", {});
        Scene *scene = new Scene(m_doc);
        m_doc->addFunction(scene);
        for (Fixture *f : washes)
            scene->addFixture(f->id());
        scene->addPalette(chase->id());
        EffectScriptRunner *runner = m_doc->effectScriptRunner();
        runner->createInstancesForScene(scene->id());
        EffectInstance *inst = runner->instanceForPalette(chase->id());
        QVERIFY(inst != nullptr);

        // The cue under them: red, as a scene's fader would put it there.
        MasterTimer timer(m_doc);
        QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
        QSharedPointer<GenericFader> under = ua.first()->requestFader(Universe::Auto);
        m_doc->inputOutputMap()->releaseUniverses(false);
        QList<FadeChannel> red;
        for (Fixture *f : washes)
        {
            FadeChannel fc(m_doc, f->id(), 0);
            fc.setTarget(255);
            fc.setCurrent(255);
            fc.setFadeTime(0);
            red << fc;
        }
        under->replaceAll(red);

        QVector<int> top(4, 0), low(4, 255);
        for (qint64 ms = 0; ms < 8000; ms += 100)
        {
            inst->setOffStageClock(ms);
            inst->runTick();
            runner->publishWrites();
            QList<Universe *> u = m_doc->inputOutputMap()->claimUniverses();
            runner->writeDMX(&timer, u);
            u.first()->processFaders();
            const QByteArray dmx = u.first()->preGMValues();
            m_doc->inputOutputMap()->releaseUniverses(false);
            for (int i = 0; i < 4; ++i)
            {
                const int a = int(washes.at(i)->address());
                const int r = uchar(dmx.at(a));
                top[i] = qMax(top[i], r);
                low[i] = qMin(low[i], r);
                for (int c = 1; c < width; ++c)
                    QVERIFY2(uchar(dmx.at(a + c)) == 0,
                             qPrintable(QString("%1 wash %2 channel %3 at %4 ms: %5")
                                        .arg(white ? "RGBW" : "RGB").arg(i + 1).arg(c).arg(ms).arg(uchar(dmx.at(a + c)))));
            }
        }
        for (int i = 0; i < 4; ++i)
            QVERIFY2(top[i] > 200 && low[i] < 100,
                     qPrintable(QString("%1 wash %2's red between %3 and %4")
                                .arg(white ? "RGBW" : "RGB").arg(i + 1).arg(low[i]).arg(top[i])));
        ua = m_doc->inputOutputMap()->claimUniverses();
        ua.first()->dismissFader(under);
        m_doc->inputOutputMap()->releaseUniverses(false);
    }
}

namespace
{
/* A red cue under @p washes, as a scene's fader puts it there: an Auto
   fader, before the effects' Override one. Red at @p red on each wash's
   channel 0, nothing on the others. */
QSharedPointer<GenericFader> redUnder(Doc *doc, const QList<Fixture *> &washes, uint red)
{
    QList<Universe *> ua = doc->inputOutputMap()->claimUniverses();
    QSharedPointer<GenericFader> under = ua.first()->requestFader(Universe::Auto);
    doc->inputOutputMap()->releaseUniverses(false);
    QList<FadeChannel> chans;
    for (Fixture *f : washes)
    {
        FadeChannel fc(doc, f->id(), 0);
        fc.setTarget(red);
        fc.setCurrent(red);
        fc.setFadeTime(0);
        chans << fc;
    }
    under->replaceAll(chans);
    return under;
}

void dismiss(Doc *doc, const QSharedPointer<GenericFader> &f)
{
    QList<Universe *> ua = doc->inputOutputMap()->claimUniverses();
    ua.first()->dismissFader(f);
    doc->inputOutputMap()->releaseUniverses(false);
}

/* The runner's frame at its instances' clocks: universe 0's values. */
QByteArray runnerFrame(Doc *doc, EffectScriptRunner *runner, MasterTimer *timer)
{
    runner->publishWrites();
    QList<Universe *> u = doc->inputOutputMap()->claimUniverses();
    runner->writeDMX(timer, u);
    u.first()->processFaders();
    const QByteArray dmx = u.first()->preGMValues();
    doc->inputOutputMap()->releaseUniverses(false);
    return dmx;
}
}

void EffectInstance_Test::aLevelLeavesAnLtpChannelItsValue()
{
    /* An RGB wash whose emitters are forced LTP: they keep their last value
       when nothing writes them. A level read "under" from that last value
       -- its own output once the cue let go -- and ran it down to 0 a tick
       at a time. There it scales only the look's own colour (none here), so
       the cue's red stays as it is, and is kept when the cue and the chase
       both stop. */
    Fixture *wash = nullptr;
    {
        QLCFixtureDef *def = new QLCFixtureDef();
        def->setManufacturer("Test"); def->setModel("LTP wash");
        QLCFixtureMode *mode = new QLCFixtureMode(def);
        mode->setName("3ch");
        const QLCChannel::Preset presets[] = { QLCChannel::IntensityRed, QLCChannel::IntensityGreen,
                                               QLCChannel::IntensityBlue };
        for (int c = 0; c < 3; ++c)
        {
            QLCChannel *ch = new QLCChannel();
            ch->setName(QString("c%1").arg(c));
            ch->setPreset(presets[c]);
            def->addChannel(ch);
            mode->insertChannel(ch, quint32(c));
        }
        def->addMode(mode);
        m_doc->fixtureDefCache()->addFixtureDef(def);
        wash = new Fixture(m_doc);
        wash->setFixtureDefinition(def, mode);
        wash->setName("LTP wash");
        wash->setUniverse(0);
        wash->setAddress(100);
        wash->setForcedLTPChannels({ 0, 1, 2 });
        QVERIFY(m_doc->addFixture(wash));
    }
    QLCPalette *chase = effectOn(m_doc, "spotlight-chase.js", {});
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixture(wash->id());
    scene->addPalette(chase->id());
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    runner->createInstancesForScene(scene->id());
    EffectInstance *inst = runner->instanceForPalette(chase->id());
    QVERIFY(inst != nullptr);
    MasterTimer timer(m_doc);
    QSharedPointer<GenericFader> under = redUnder(m_doc, { wash }, 200);

    // The cue and the chase together, then the cue let go: the red is 200
    // throughout.
    for (int i = 0; i < 40; ++i)
    {
        if (i == 20)
            dismiss(m_doc, under);
        inst->setOffStageClock(i * 100);
        inst->runTick();
        const QByteArray dmx = runnerFrame(m_doc, runner, &timer);
        QVERIFY2(uchar(dmx.at(100)) == 200, qPrintable(QString("tick %1: red %2").arg(i).arg(uchar(dmx.at(100)))));
    }
    // The chase stopped too: the last value is kept.
    runner->destroyInstancesForScene(scene->id(), false);
    for (int i = 0; i < 10; ++i)
    {
        const QByteArray dmx = runnerFrame(m_doc, runner, &timer);
        QCOMPARE(int(uchar(dmx.at(100))), 200);
    }
}

void EffectInstance_Test::aLevelAndADimmerScaleTheCueInEitherOrder()
{
    /* Spotlight Chase and a dimmer effect (a candle at half) on one RGB wash
       with no dimmer, the cue's red under them: both scale the red, in
       either order in the look -- the dimmer's own base (full white, the
       look setting no colour) made it white, or dark, by order. */
    QTemporaryDir dir;
    const QString half = halfDimmerScript(dir);
    QVERIFY(!half.isEmpty());
    QVector<QVector<int>> reds(2);
    for (int order = 0; order <= 1; ++order)
    {
        cleanup();
        init();
        Fixture *wash = rgbwWash(m_doc, "Wash", 100, 0, false);
        QVERIFY(wash != nullptr);
        QLCPalette *chase = effectOn(m_doc, "spotlight-chase.js", {});
        QLCPalette *candle = new QLCPalette(QLCPalette::Effect, m_doc);
        candle->setScriptPath(half);
        m_doc->addPalette(candle);
        Scene *scene = new Scene(m_doc);
        m_doc->addFunction(scene);
        scene->addFixture(wash->id());
        scene->addPalette(order == 0 ? chase->id() : candle->id());
        scene->addPalette(order == 0 ? candle->id() : chase->id());
        EffectScriptRunner *runner = m_doc->effectScriptRunner();
        runner->createInstancesForScene(scene->id());
        EffectInstance *a = runner->instanceForPalette(chase->id());
        EffectInstance *b = runner->instanceForPalette(candle->id());
        QVERIFY(a != nullptr && b != nullptr);
        MasterTimer timer(m_doc);
        QSharedPointer<GenericFader> under = redUnder(m_doc, { wash }, 255);
        for (qint64 ms = 0; ms < 3000; ms += 100)
        {
            a->setOffStageClock(ms);
            a->runTick();
            b->setOffStageClock(ms);
            b->runTick();
            const QByteArray dmx = runnerFrame(m_doc, runner, &timer);
            const int r = uchar(dmx.at(100));
            QVERIFY2(r <= 128, qPrintable(QString("order %1, %2 ms: red %3 over half").arg(order).arg(ms).arg(r)));
            QCOMPARE(int(uchar(dmx.at(101))), 0);
            QCOMPARE(int(uchar(dmx.at(102))), 0);
            reds[order] << r;
        }
        int top = 0;
        for (int r : reds[order])
            top = qMax(top, r);
        QVERIFY2(top > 60, qPrintable(QString("order %1: the red peaks at %2").arg(order).arg(top)));
        runner->destroyInstancesForScene(scene->id(), false);
        dismiss(m_doc, under);
    }
    QCOMPARE(reds[0], reds[1]);
}

void EffectInstance_Test::aLevelLetsGoWhenTheEffectStopsOrFadesOut()
{
    /* A level of 20% (as a chase's trail) on the cue's red: when the
       effect stops, the wash is the red again at once; released over its
       1 s fade, it goes back up to the red, all the way by the end. */
    Fixture *wash = rgbwWash(m_doc, "Wash", 100, 0, false);
    QVERIFY(wash != nullptr);
    QTemporaryDir dir;
    QFile js(dir.filePath("level.js"));
    QVERIFY(js.open(QIODevice::WriteOnly));
    js.write("(function() { var e = {}; e.apiVersion = 1; e.name = 'Level';"
             " e.tick = function(fixtures) { return fixtures.map(function() { return { level: 0.2 }; }); };"
             " return e; })()");
    js.close();
    QLCPalette *dim = new QLCPalette(QLCPalette::Effect, m_doc);
    dim->setScriptPath(js.fileName());
    m_doc->addPalette(dim);
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixture(wash->id());
    scene->addPalette(dim->id());
    scene->setPaletteFade(dim->id(), 1000, 1000);
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    MasterTimer timer(m_doc);
    QSharedPointer<GenericFader> under = redUnder(m_doc, { wash }, 255);
    auto red = [&](EffectInstance *inst) {
        if (inst != nullptr)
            inst->runTick();
        return int(uchar(runnerFrame(m_doc, runner, &timer).at(100)));
    };

    // In: a fifth of the red. Stopped at once: the red, untouched.
    runner->createInstancesForScene(scene->id());
    EffectInstance *inst = runner->instanceForPalette(dim->id());
    QVERIFY(inst != nullptr);
    QVERIFY(inst->hasDepthFade());
    inst->m_depthStartMs = 0;
    inst->setDepthClock(5000);                  // all the way in
    QCOMPARE(red(inst), 51);
    runner->destroyInstancesForScene(scene->id(), false);
    QCOMPARE(red(nullptr), 255);

    // Again, released over its fade: up from a fifth to the red.
    runner->createInstancesForScene(scene->id());
    inst = runner->instanceForPalette(dim->id());
    QVERIFY(inst != nullptr);
    inst->m_depthStartMs = 0;
    inst->setDepthClock(5000);
    QCOMPARE(red(inst), 51);
    runner->destroyInstancesForScene(scene->id(), true);
    QVERIFY(inst->isFadingOut());
    inst->m_depthStartMs = 5000;
    int last = 51;
    for (int ms = 5100; ms <= 6000; ms += 100)
    {
        inst->setDepthClock(ms);
        const int r = red(inst);
        const int want = qRound(255.0 * (0.2 + 0.8 * (ms - 5000) / 1000.0));
        QVERIFY2(qAbs(r - want) <= 2 && r >= last,
                 qPrintable(QString("%1 ms into the fade: %2, wanted %3").arg(ms - 5000).arg(r).arg(want)));
        last = r;
    }
    QCOMPARE(last, 255);
    QVERIFY(inst->fadeOutDone());
    runner->slotTick();                         // reaped
    QCOMPARE(red(nullptr), 255);
    dismiss(m_doc, under);
}

void EffectInstance_Test::colorChasePeakDimmerOnAWashWithNoDimmer()
{
    QList<Fixture *> washes;
    for (int i = 0; i < 4; ++i)
    {
        washes << rgbwWash(m_doc, QString("Wash %1").arg(i + 1), quint32(i * 8));
        QVERIFY(washes.last() != nullptr);
    }
    QLCPalette *chase = effectOn(m_doc, "color-chase.js", { { "dimmer", 0.5 } });
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    for (Fixture *f : washes)
        scene->addFixture(f->id());
    scene->addPalette(chase->id());
    scene->addPalette(colourLook(m_doc, QColor(255, 0, 0))->id());   // the chase
    scene->addPalette(colourLook(m_doc, QColor(0, 0, 255))->id());   // the background
    EffectInstance inst(m_doc, scene->id(), chase->id());
    QVERIFY(inst.isValid());
    // Peak at 50%: the chase never above half, the background at half.
    int topRed = 0, backgrounds = 0;
    for (qint64 ms = 0; ms < 8000; ms += 100)
    {
        const auto f = writesAt(inst, ms);
        for (Fixture *w : washes)
        {
            const int r = f.value(qMakePair(w->id(), 0u), 0);
            const int b = f.value(qMakePair(w->id(), 2u), 0);
            topRed = qMax(topRed, r);
            if (r == 0 && b > 0)
            {
                QVERIFY2(qAbs(b - 128) <= 1, qPrintable(QString("%1's background at %2 at %3 ms").arg(w->name()).arg(b).arg(ms)));
                ++backgrounds;
            }
        }
    }
    QVERIFY2(topRed > 40 && topRed <= 128, qPrintable(QString("the chase peaks at %1").arg(topRed)));
    QVERIFY(backgrounds > 20);
}

void EffectInstance_Test::aWashWithNoDimmerFadesInAStraightLine()
{
    /* A mid-level on an RGBW wash with no dimmer channel: half the level
       is half the light, as on an RGB-only wash. Taken to have a dimmer,
       it was a quarter (the level in its colour, and again as a dimmer). */
    Fixture *wash = rgbwWash(m_doc, "Wash", 0);
    QVERIFY(wash != nullptr);
    QLCPalette *rainbow = effectOn(m_doc, "rainbow.js", { { "dimmer", 0.5 } });
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixture(wash->id());
    scene->addPalette(rainbow->id());
    EffectInstance inst(m_doc, scene->id(), rainbow->id());
    QVERIFY(inst.isValid());
    for (qint64 ms = 0; ms < 5000; ms += 250)
    {
        const auto f = writesAt(inst, ms);
        int top = 0;
        for (quint32 c = 0; c < 3; ++c)
            top = qMax(top, f.value(qMakePair(wash->id(), c), 0));
        QVERIFY2(top >= 126 && top <= 129, qPrintable(QString("at %1 ms the brightest emitter is %2, not half").arg(ms).arg(top)));
    }
}

/*****************************************************************************
 * Matrix effects
 *****************************************************************************/

namespace
{
const QStringList kMatrixScripts = {
    "matrix-bars.js", "matrix-box-chase.js", "matrix-checker.js", "matrix-chevrons.js",
    "matrix-eq.js", "matrix-iris.js", "matrix-noise.js", "matrix-radar.js", "matrix-rain.js",
    "matrix-ripple.js", "matrix-snake.js", "matrix-sparkle.js", "matrix-strobe.js", "matrix-wipe.js",
    // The second set
    "matrix-balls.js", "matrix-dissolve.js", "matrix-fire.js", "matrix-fireworks.js",
    "matrix-gradient.js", "matrix-image.js", "matrix-kaleidoscope.js", "matrix-lissajous.js",
    "matrix-scanner.js", "matrix-spiral.js", "matrix-starfield.js", "matrix-veins.js", "matrix-vu.js",
    // Concert effects (2026-12-21)
    "matrix-zips.js", "step-climb.js"
};
/* The matrix effects with a scope: Whole canvas, Each box, Each box staggered. */
const QStringList kScopedMatrixScripts = {
    "matrix-bars.js", "matrix-checker.js", "matrix-chevrons.js", "matrix-eq.js", "matrix-iris.js",
    "matrix-radar.js", "matrix-ripple.js", "matrix-snake.js", "matrix-wipe.js",
    "matrix-balls.js", "matrix-dissolve.js", "matrix-fire.js", "matrix-fireworks.js",
    "matrix-gradient.js", "matrix-image.js", "matrix-kaleidoscope.js", "matrix-lissajous.js",
    "matrix-scanner.js", "matrix-spiral.js", "matrix-starfield.js", "matrix-veins.js", "matrix-vu.js",
    "matrix-zips.js"
};

/* The Warmdance XL-450 in its 165ch mode: 45 RGB heads, then 30 white, on a
   bar built in rows of fifteen, RGB / W / RGB / W / RGB. */
QPoint xl165Cell(int head)
{
    if (head < 45)
        return QPoint(head % 15, (head / 15) * 2);
    const int w = head - 45;
    return QPoint(w % 15, 1 + (w / 15) * 2);
}

/* One head as a script sees it, for the frame-by-frame checks. */
struct MatrixHead
{
    int id = 0, head = 0, col = 0, row = 0;
    bool rgb = true, white = false, dimmer = false;
};
struct MatrixLayout
{
    QString name;
    int cols = 0, rows = 0;
    QList<MatrixHead> heads;
};

MatrixLayout matrixLayout(const QString &name)
{
    MatrixLayout l;
    l.name = name;
    auto box = [&l](int id, int x0, int mode) {
        const int n = mode == 165 ? 75 : mode == 135 ? 45 : 30;
        for (int h = 0; h < n; ++h)
        {
            MatrixHead m;
            m.id = id;
            m.head = h;
            QPoint at = mode == 165 ? xl165Cell(h) : QPoint(h % 15, h / 15);
            m.col = x0 + at.x();
            m.row = at.y();
            m.rgb = mode == 135 || (mode == 165 && h < 45);
            m.white = mode == 30 || (mode == 165 && h >= 45);
            m.dimmer = mode != 135;         // a white channel reads as a dimmer
            l.heads << m;
        }
    };
    if (name == "box")        { box(1, 0, 165); l.cols = 15; l.rows = 5; }
    else if (name == "rig")   { for (int b = 0; b < 8; ++b) box(10 + b, b * 15, 165); l.cols = 120; l.rows = 5; }
    else if (name == "rgb")   { box(1, 0, 135); l.cols = 15; l.rows = 3; }
    else if (name == "white") { box(1, 0, 30); l.cols = 15; l.rows = 2; }
    else if (name == "matrix")
    {
        // A plain RGB matrix: eight strips of sixteen.
        for (int r = 0; r < 8; ++r)
            for (int c = 0; c < 16; ++c)
            {
                MatrixHead m;
                m.id = 100 + r; m.head = c; m.col = c; m.row = r;
                l.heads << m;
            }
        l.cols = 16; l.rows = 8;
    }
    else if (name == "ragged")
    {
        // Cells past the grid the heads claim: a 15 x 2 box on a 10 x 1
        // grid (a layout edited under a running effect, or a host's slip).
        for (int h = 0; h < 30; ++h)
        {
            MatrixHead m;
            m.id = 1; m.head = h; m.col = h % 15; m.row = h / 15;
            l.heads << m;
        }
        l.cols = 10; l.rows = 1;
    }
    else
    {
        // Sixteen single-head lights in a row: the effect browser's preview.
        for (int c = 0; c < 16; ++c)
        {
            MatrixHead m;
            m.id = c; m.col = c; m.dimmer = true;
            l.heads << m;
        }
        l.cols = 16; l.rows = 1;
    }
    return l;
}

/* One frame of @p es on @p l at @p t: each head's intent as "r,g,b,w,d"
   (a dash for a key it leaves out), or an empty list if any is out of range
   or the script failed. */
/* Changes to one frame's inputs, settings and palettes before the tick. */
using FrameTweak = std::function<void(QJSEngine *, QJSValue &inputs, QJSValue &params, QJSValue &palettes)>;

QStringList matrixFrame(EffectScript &es, const MatrixLayout &l, double t, int white,
                        const QMap<QString, double> &extra = QMap<QString, double>(),
                        const FrameTweak &tweak = FrameTweak())
{
    QJSEngine *eng = es.engine();
    QJSValue fixtures = eng->newArray(uint(l.heads.size()));
    for (int i = 0; i < l.heads.size(); ++i)
    {
        const MatrixHead &m = l.heads.at(i);
        QJSValue o = eng->newObject();
        o.setProperty("id", m.id);
        o.setProperty("head", m.head);
        o.setProperty("hasRGB", m.rgb || m.white);      // the fixture's, not the head's
        o.setProperty("hasDimmer", m.dimmer);
        o.setProperty("headRGB", m.rgb);
        o.setProperty("headWhite", m.white);
        o.setProperty("phase", 0);
        QJSValue g = eng->newObject();
        g.setProperty("col", m.col); g.setProperty("row", m.row);
        g.setProperty("cols", l.cols); g.setProperty("rows", l.rows);
        o.setProperty("grid", g);
        fixtures.setProperty(uint(i), o);
    }
    QJSValue inputs = eng->newObject();
    inputs.setProperty("_time", t);
    inputs.setProperty("_bpm", 120);
    inputs.setProperty("_beatPos", t * 2);
    inputs.setProperty("_beat", t * 2 - std::floor(t * 2));
    inputs.setProperty("_beatCount", int(std::floor(t * 2)));
    QJSValue params = eng->newObject();
    for (const EffectScript::ParamDef &d : es.paramDefs())
        params.setProperty(d.name, double(d.defaultValue));
    params.setProperty("white", white);
    for (auto it = extra.constBegin(); it != extra.constEnd(); ++it)
        params.setProperty(it.key(), it.value());
    QJSValue palettes = eng->newObject();
    QJSValue look = eng->newObject();
    look.setProperty("colors", eng->newArray(0));
    palettes.setProperty("look", look);
    if (tweak)
        tweak(eng, inputs, params, palettes);
    QJSValue state = es.newState();
    const QJSValue r = es.callTick(fixtures, inputs, palettes, params, state, eng->newObject());
    if (!r.isArray() || r.property("length").toInt() != l.heads.size())
        return QStringList();
    QStringList out;
    for (int i = 0; i < l.heads.size(); ++i)
    {
        const QJSValue o = r.property(uint(i));
        QStringList parts;
        for (const char *k : { "r", "g", "b", "w" })
        {
            const QJSValue v = o.property(k);
            if (v.isUndefined()) { parts << "-"; continue; }
            const double n = v.toNumber();
            if (!(n >= 0 && n <= 255) || n != std::floor(n))
                return QStringList();
            parts << QString::number(int(n));
        }
        const QJSValue d = o.property("dimmer");
        if (!d.isUndefined() && !(d.toNumber() >= 0 && d.toNumber() <= 1))
            return QStringList();
        parts << (d.isUndefined() ? QString("-") : QString::number(d.toNumber(), 'f', 3));
        out << parts.join(',');
    }
    return out;
}

bool headLit(const QString &intent)
{
    const QStringList p = intent.split(',');
    for (int k = 0; k < 4; ++k)
        if (p.at(k) != "-" && p.at(k).toInt() > 0)
            return true;
    return p.at(4) != "-" && p.at(4).toDouble() > 0;
}
}

/* Heads past the grid they claim: every matrix effect, in every scope,
   still answers each head (Lissajous threw on them: "Cannot read property
   'r' of undefined"), and Lissajous lights the ones its figure crosses. */
void EffectInstance_Test::matrixEffectsTakeCellsOffTheGrid()
{
    const QString dir = QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/";
    const MatrixLayout l = matrixLayout("ragged");
    const QList<double> times = { 0.0, 0.37, 0.71, 1.1, 1.9, 2.6, 3.3, 4.05 };
    for (const QString &file : kMatrixScripts)
    {
        EffectScript es;
        QVERIFY2(es.load(dir + file), qPrintable(file + ": " + es.lastError()));
        bool offGridLit = false;
        for (int scope = 0; scope < 3; ++scope)
            for (double t : times)
            {
                const QStringList f = matrixFrame(es, l, t, 0, { { "scope", scope } });
                QVERIFY2(f.size() == l.heads.size(),
                         qPrintable(QString("%1 scope %2 t %3: no frame").arg(file).arg(scope).arg(t)));
                for (int i = 0; i < l.heads.size(); ++i)
                    if (l.heads.at(i).col >= l.cols || l.heads.at(i).row >= l.rows)
                        offGridLit = offGridLit || headLit(f.at(i));
            }
        if (file == "matrix-lissajous.js")
            QVERIFY2(offGridLit, "Lissajous: no head off the grid ever lit");
    }
}

void EffectInstance_Test::matrixEffectsAreRepeatableAndKeepTheirWhites()
{
    const QString dir = QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/";
    const QStringList layouts = { "box", "rig", "rgb", "white", "matrix", "strip" };
    const QList<double> times = { 0.0, 0.13, 0.37, 0.71, 1.1, 1.9, 2.6, 4.05 };
    QHash<QString, MatrixLayout> built;
    for (const QString &n : layouts)
        built.insert(n, matrixLayout(n));

    for (const QString &file : kMatrixScripts)
    {
        EffectScript es;
        QVERIFY2(es.load(dir + file), qPrintable(file + ": " + es.lastError()));
        QVERIFY2(es.fixtureTypes().contains("matrix"), qPrintable(file));
        QVERIFY2(EffectScriptCache::categoryForTypes(es.fixtureTypes()) == "Matrix", qPrintable(file));
        bool hasWhite = false;
        for (const EffectScript::ParamDef &d : es.paramDefs())
            hasWhite = hasWhite || (d.name == "white" && d.enumValues.size() == 5);
        QVERIFY2(hasWhite, qPrintable(file + ": no white setting"));

        for (const QString &ln : layouts)
        {
            const MatrixLayout &l = built.value(ln);
            for (int white = 0; white < 5; ++white)
            {
                QSet<QString> seen;
                bool whiteLit = false, anyLit = false;
                for (double t : times)
                {
                    const QStringList f = matrixFrame(es, l, t, white);
                    const QString where = QString("%1 on %2, white %3, t %4").arg(file, ln).arg(white).arg(t);
                    QVERIFY2(f.size() == l.heads.size(), qPrintable(where + ": failed or out of range"));
                    seen.insert(f.join(' '));
                    for (int i = 0; i < f.size(); ++i)
                    {
                        const MatrixHead &m = l.heads.at(i);
                        const QStringList p = f.at(i).split(',');
                        anyLit = anyLit || headLit(f.at(i));
                        if (!m.rgb && m.white)
                        {
                            // A white pixel is only ever told white.
                            QVERIFY2(p.at(0) == "-" && p.at(1) == "-" && p.at(2) == "-", qPrintable(where));
                            if (p.at(3) != "-" && p.at(3).toInt() > 0)
                                whiteLit = true;
                            if (white == 3 && ln == "box")
                                QVERIFY2(p.at(3) == "-", qPrintable(where + ": RGB only, white lit"));
                        }
                        if (m.rgb && !m.white)
                        {
                            // An RGB pixel never gets white (it would black its colour out).
                            QVERIFY2(p.at(3) == "-", qPrintable(where + ": w on an RGB pixel"));
                            if (white == 4 && (ln == "box" || ln == "rig"))
                                QVERIFY2(f.at(i) == "-,-,-,-,-", qPrintable(where + ": White only, RGB lit"));
                            if (white == 4 && ln == "rgb" && headLit(f.at(i)))
                                QVERIFY2(p.at(0) == p.at(1) && p.at(1) == p.at(2),
                                         qPrintable(where + ": White only with no white pixels is grey"));
                        }
                    }
                    // The same moment, the same frame.
                    QCOMPARE(matrixFrame(es, l, t, white), f);
                }
                const QString where = QString("%1 on %2, white %3").arg(file, ln).arg(white);
                QVERIFY2(seen.size() > 1, qPrintable(where + ": never moves"));
                if (white != 4 || ln == "rgb" || ln == "white")
                    QVERIFY2(anyLit, qPrintable(where + ": dark"));
                // A box in its white-only mode still shows the picture.
                if (ln == "white" && white != 2)
                    QVERIFY2(whiteLit, qPrintable(where + ": white-only box stays dark"));
                if ((ln == "box" || ln == "rig") && (white == 1 || white == 4))
                    QVERIFY2(whiteLit, qPrintable(where + ": white pixels never lit"));
            }
        }
    }

    /* Still frames of the effects with no randomness, at their defaults on
       one box: a change to one of these is a change in what it draws. */
    const QList<QPair<QString, QString>> stills = {
        { "matrix-bars.js",     "837b8c514b9c" },
        { "matrix-chevrons.js", "e004b4669ea3" },
        { "matrix-checker.js",  "1bf4d3b3de4d" },
        { "matrix-snake.js",    "5e9f31b83655" },
        { "matrix-wipe.js",     "4f878342656b" }
    };
    const MatrixLayout box = built.value("box");
    QStringList drifted;
    for (const auto &st : stills)
    {
        EffectScript es;
        QVERIFY(es.load(dir + st.first));
        QStringList all;
        for (double t : { 0.37, 1.1, 2.6 })
            all << matrixFrame(es, box, t, 0);
        const QString sum = QString::fromLatin1(
            QCryptographicHash::hash(all.join('|').toUtf8(), QCryptographicHash::Md5).toHex().left(12));
        if (sum != st.second)
            drifted << QString("%1 is %2, was %3").arg(st.first, sum, st.second);
    }
    QVERIFY2(drifted.isEmpty(), qPrintable(drifted.join("; ")));
}

void EffectInstance_Test::matrixEffectsRunOnBoxesAndTheirModes()
{
    MasterTimer timer(m_doc);
    QLCFixtureDef *def165 = makePixelDef("XL 165", 45, 30);
    QLCFixtureDef *def135 = makePixelDef("XL 135", 45, 0);
    QLCFixtureDef *def30 = makePixelDef("XL 30", 0, 30);
    QLCFixtureDef *strip = makePixelDef("Strip 16", 16, 0);
    for (QLCFixtureDef *d : { def165, def135, def30, strip })
        m_doc->fixtureDefCache()->addFixtureDef(d);

    struct Rig
    {
        QString name;
        QLCFixtureDef *def;
        int count;
        QSize size;
    };
    const QList<Rig> rigs = {
        { "box", def165, 1, QSize(15, 5) },
        { "rig", def165, 8, QSize(120, 5) },
        { "rgb", def135, 1, QSize(15, 3) },
        { "white", def30, 1, QSize(15, 2) },
        { "matrix", strip, 8, QSize(16, 8) }
    };
    quint32 uni = 1;
    for (const Rig &rig : rigs)
    {
        FixtureGroup *grp = new FixtureGroup(m_doc);
        grp->setSize(rig.size);
        QList<Fixture *> fx;
        const int chans = rig.def->modes().first()->channels().size();
        int addr = 0;
        for (int b = 0; b < rig.count; ++b)
        {
            if (addr + chans > 512) { ++uni; addr = 0; }
            Fixture *f = new Fixture(m_doc);
            f->setFixtureDefinition(rig.def, rig.def->modes().first());
            f->setName(QString("%1 #%2").arg(rig.name).arg(b + 1));
            f->setUniverse(uni);
            f->setAddress(quint32(addr));
            addr += chans;
            QVERIFY(m_doc->addFixture(f));
            fx << f;
            for (int h = 0; h < f->heads(); ++h)
            {
                QPoint at;
                if (rig.name == "matrix") at = QPoint(h, b);
                else if (rig.def == def165) at = xl165Cell(h) + QPoint(b * 15, 0);
                else at = QPoint(h % 15, h / 15);
                grp->assignHead(QLCPoint(at.x(), at.y()), GroupHead(f->id(), h));
            }
        }
        ++uni;
        m_doc->addFixtureGroup(grp);
        Scene *scene = new Scene(m_doc);
        scene->setName(rig.name);
        scene->addFixtureGroup(grp->id());
        for (Fixture *f : fx)
            scene->addFixture(f->id());
        m_doc->addFunction(scene);

        for (const QString &file : kMatrixScripts)
        {
            QLCPalette *pal = new QLCPalette(QLCPalette::Effect, m_doc);
            pal->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/" + file);
            QVERIFY(m_doc->addPalette(pal));
            scene->addPalette(pal->id());
            const QString where = rig.name + ": " + file;

            EffectInstance inst(m_doc, scene->id(), pal->id());
            QVERIFY2(inst.isValid(), qPrintable(where + ": " + inst.error()));
            int cols = 0, rows = 0;
            const QList<EffectInstance::EffectCell> cells = inst.effectiveCells(cols, rows);
            QCOMPARE(cells.size(), rig.count * fx.first()->heads());
            QCOMPARE(QSize(cols, rows), rig.size);
            QJSValue fixtures = inst.buildFixturesArray(cells, cols, rows);
            // Each head says what it is.
            for (int i = 0; i < cells.size(); ++i)
            {
                const QJSValue o = fixtures.property(uint(i));
                const bool white = rig.def == def30 || (rig.def == def165 && cells.at(i).head >= 45);
                QCOMPARE(o.property("headWhite").toBool(), white);
                QCOMPARE(o.property("headRGB").toBool(), !white);
            }
            int lit = 0;
            for (double t : { 0.02, 0.4, 0.9, 1.6, 3.3 })
            {
                QJSValue inputs = inst.buildInputsObject();
                inputs.setProperty("_time", t);
                inputs.setProperty("_bpm", 0);
                QJSValue r = inst.m_script.callTick(fixtures, inputs, inst.buildPalettesObject(),
                                                    inst.buildParamsObject(), inst.m_state,
                                                    inst.buildDataChannelsObject());
                QVERIFY2(r.isArray(), qPrintable(where + ": its tick failed"));
                QCOMPARE(r.property("length").toInt(), cells.size());
                for (int i = 0; i < cells.size(); ++i)
                {
                    const QJSValue o = r.property(uint(i));
                    for (const char *k : { "r", "g", "b", "w" })
                        if (!o.property(k).isUndefined())
                        {
                            const double v = o.property(k).toNumber();
                            QVERIFY2(v >= 0 && v <= 255, qPrintable(where));
                            if (v > 0) ++lit;
                        }
                }
            }
            QVERIFY2(lit > 0, qPrintable(where + ": dark"));
            scene->removePalette(pal->id());
        }

        /* Through to DMX: a strobe hit, free running and just started, is
           full white on every emitter -- the RGB pixels' three and the white
           pixels' one -- and on nothing else. */
        QLCPalette *strobe = new QLCPalette(QLCPalette::Effect, m_doc);
        strobe->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/matrix-strobe.js");
        strobe->setEffectParamValue("timing", 1);
        strobe->setEffectParamValue("speed", 0.5);
        strobe->setEffectParamValue("length", 0.9);
        strobe->setEffectParamValue("decay", 0);
        QVERIFY(m_doc->addPalette(strobe));
        scene->addPalette(strobe->id());
        scene->start(&timer, FunctionParent::master());
        timer.timerTick();
        EffectInstance inst(m_doc, scene->id(), strobe->id());
        inst.runTick();
        QSet<QPair<quint32, quint32>> full;
        foreach (const EffectInstance::DmxWrite &w, inst.dmxWrites())
            if (w.value == 255)
                full.insert(qMakePair(w.fixtureId, w.channel));
        QCOMPARE(full.size(), rig.count * fx.first()->channels());
        scene->stop(FunctionParent::master());
        timer.timerTick();
    }
}

namespace
{
/* The new matrix effects. */
const QStringList kSecondMatrixScripts = {
    "matrix-balls.js", "matrix-dissolve.js", "matrix-fire.js", "matrix-fireworks.js",
    "matrix-gradient.js", "matrix-image.js", "matrix-kaleidoscope.js", "matrix-lissajous.js",
    "matrix-scanner.js", "matrix-spiral.js", "matrix-starfield.js", "matrix-veins.js", "matrix-vu.js"
};

/* A tiny animated GIF: three 4 x 2 frames, red for 100ms, green for 200ms,
   blue for 300ms. */
const char *kTinyGif =
    "R0lGODlhBAACAIEAAP8AAAAAAAAAAAAAACH/C05FVFNDQVBFMi4wAwEAAAAh+QQACgAAACwAAAAABAACAAAIBwABCBwoMCAAIfkEARQAAQAs"
    "AAAAAAQAAgCBAP8AAAAAAAAAAAAACAcAAQgcKDAgACH5BAEeAAEALAAAAAAEAAIAgQAA/wAAAAAAAAAAAAgHAAEIHCgwIAA7";

QString tinyGifSetting()
{
    QString why;
    const QString v = MatrixImage::fromBytes(QByteArray::fromBase64(kTinyGif), "tiny.gif", &why);
    return v;
}

/* Box @p b's heads' intents (in head order) from a frame on the rig. */
QStringList boxOf(const MatrixLayout &l, const QStringList &frame, int b)
{
    QStringList out;
    for (int i = 0; i < l.heads.size(); ++i)
        if (l.heads.at(i).id == 10 + b)
            out << frame.at(i);
    return out;
}

FrameTweak lookColours(const QList<QColor> &cols)
{
    return [cols](QJSEngine *eng, QJSValue &, QJSValue &, QJSValue &palettes) {
        QJSValue arr = eng->newArray(uint(cols.size()));
        for (int i = 0; i < cols.size(); ++i)
        {
            QJSValue c = eng->newObject();
            c.setProperty("r", cols.at(i).red());
            c.setProperty("g", cols.at(i).green());
            c.setProperty("b", cols.at(i).blue());
            arr.setProperty(uint(i), c);
        }
        QJSValue look = eng->newObject();
        look.setProperty("colors", arr);
        palettes.setProperty("look", look);
    };
}

FrameTweak withImage(const QString &setting)
{
    return [setting](QJSEngine *eng, QJSValue &, QJSValue &params, QJSValue &) {
        QSharedPointer<const MatrixImage::Frames> f = MatrixImage::decode(setting);
        params.setProperty("image", f.isNull() ? QJSValue(QJSValue::NullValue) : MatrixImage::toScript(eng, *f));
    };
}

/* An RGB head's "r,g,b" as numbers. */
QColor rgbOf(const QString &intent)
{
    const QStringList p = intent.split(',');
    auto v = [&p](int k) { return p.at(k) == "-" ? 0 : p.at(k).toInt(); };
    return QColor(v(0), v(1), v(2));
}
}

void EffectInstance_Test::matrixEffectsTakeTheLooksColoursAndKeepTime()
{
    const QString dir = QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/";
    const MatrixLayout box = matrixLayout("box");
    const QList<double> times = { 0.1, 0.45, 0.8, 1.3, 2.2, 3.7 };

    for (const QString &file : kSecondMatrixScripts)
    {
        EffectScript es;
        QVERIFY2(es.load(dir + file), qPrintable(file + ": " + es.lastError()));
        bool scoped = false;
        for (const EffectScript::ParamDef &d : es.paramDefs())
            if (d.name == "scope")
                scoped = d.enumValues.size() == 3;
        QVERIFY2(scoped, qPrintable(file + ": no Each box, staggered"));

        /* The look's red and green: every RGB pixel some mix of the two
           (the accents go to the white pixels); both of them seen. */
        QMap<QString, double> extra;
        if (file == "matrix-vu.js") { extra["colours"] = 1; extra["gain"] = 2; }   // the look's colours up a full meter
        if (file == "matrix-scanner.js") extra["count"] = 2;        // a bar a colour
        bool red = false, green = false;               // a pixel more red than green, and one more green
        for (double t : times)
        {
            const QStringList f = matrixFrame(es, box, t, 0, extra,
                                              lookColours({ QColor(255, 0, 0), QColor(0, 255, 0) }));
            QVERIFY2(f.size() == box.heads.size(), qPrintable(file));
            for (int i = 0; i < f.size(); ++i)
            {
                if (!box.heads.at(i).rgb)
                    continue;
                const QColor c = rgbOf(f.at(i));
                QVERIFY2(c.blue() == 0, qPrintable(QString("%1 at %2: blue in a red and green look (%3)")
                                                   .arg(file).arg(t).arg(f.at(i))));
                red = red || c.red() > c.green() + 20;
                green = green || c.green() > c.red() + 20;
            }
        }
        if (file != "matrix-image.js")                 // the heart is the first colour only
            QVERIFY2(red && green, qPrintable(file + ": not both of the look's colours"));
        else
            QVERIFY2(red, qPrintable(file + ": not the look's colour"));
    }

    /* Speed: twice the speed, half the time -- the same frame. */
    const QMap<QString, QMap<QString, double>> scaled = {
        { "matrix-balls.js", {} }, { "matrix-fire.js", {} }, { "matrix-starfield.js", {} },
        { "matrix-spiral.js", {} }, { "matrix-lissajous.js", {} }, { "matrix-kaleidoscope.js", { { "spin", 0 } } },
        { "matrix-scanner.js", {} }, { "matrix-dissolve.js", { { "timing", 1 } } }, { "matrix-gradient.js", {} },
        { "matrix-fireworks.js", { { "timing", 1 }, { "rise", 0 }, { "fade", 1 } } },
        { "matrix-veins.js", {} }
    };
    for (auto it = scaled.constBegin(); it != scaled.constEnd(); ++it)
    {
        EffectScript es;
        QVERIFY(es.load(dir + it.key()));
        double sp = 0.5;
        for (const EffectScript::ParamDef &d : es.paramDefs())
            if (d.name == "speed")
                sp = qMax(double(d.min), 0.4);
        for (double t : { 0.7, 1.9 })
        {
            QMap<QString, double> slow = it.value(), fast = it.value();
            slow["speed"] = sp;
            fast["speed"] = sp * 2;
            if (it.key() == "matrix-fireworks.js")
            {
                // Its rise and fade are seconds: halve them with the time.
                fast["fade"] = 0.5;
            }
            const QStringList a = matrixFrame(es, box, t * 2, 0, slow);
            const QStringList b = matrixFrame(es, box, t, 0, fast);
            QVERIFY2(!a.isEmpty() && a == b, qPrintable(it.key() + ": speed doesn't scale its time"));
        }
    }

    /* On the beat: the beat clock, not the time, says where it is; and a
       firework bursts on the beat -- its flash lights the white pixels. */
    for (const QString &file : { QString("matrix-dissolve.js"), QString("matrix-fireworks.js") })
    {
        EffectScript es;
        QVERIFY(es.load(dir + file));
        auto atBeat = [](double beatPos, double time) {
            return [beatPos, time](QJSEngine *, QJSValue &inputs, QJSValue &, QJSValue &) {
                inputs.setProperty("_time", time);
                inputs.setProperty("_beatPos", beatPos);
                inputs.setProperty("_beat", beatPos - std::floor(beatPos));
                inputs.setProperty("_beatCount", int(std::floor(beatPos)));
            };
        };
        const QMap<QString, double> beat = { { "timing", 0 } };
        QCOMPARE(matrixFrame(es, box, 0, 0, beat, atBeat(3.3, 1.0)),
                 matrixFrame(es, box, 0, 0, beat, atBeat(3.3, 7.0)));
        QVERIFY(matrixFrame(es, box, 0, 0, beat, atBeat(3.3, 1.0)) != matrixFrame(es, box, 0, 0, beat, atBeat(3.6, 1.0)));
        if (file == "matrix-fireworks.js")
        {
            auto whites = [&](double bp) {
                int n = 0;
                const QStringList f = matrixFrame(es, box, 0, 2, beat, atBeat(bp, 0));   // accents only
                for (int i = 0; i < f.size(); ++i)
                    if (box.heads.at(i).white && f.at(i).split(',').at(3).toInt() > 0)
                        ++n;
                return n;
            };
            // Every 2 beats: a burst on beat 4, nothing on 3.
            QVERIFY2(whites(4.03) > whites(3.0), qPrintable(QString("%1 vs %2").arg(whites(4.03)).arg(whites(3.0))));
        }
    }
}

/* G2 Palette Steps: the look's colours in order, any number of them (six
   here, past Color Alternate's old four); Step snaps, Fade holds then
   crossfades, Wave rolls them across the group; Spread puts each light that
   many steps on; Back and Forth, Shuffle (never one colour twice running)
   and Backwards. Its Tune settings say so (tune), the rest don't. */
void EffectInstance_Test::paletteStepsStepThroughEveryColour()
{
    const QString dir = QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/";
    EffectScript es;
    QVERIFY2(es.load(dir + "palette-steps.js"), qPrintable(es.lastError()));
    QStringList tune, shape;
    for (const EffectScript::ParamDef &d : es.paramDefs())
        (d.tune ? tune : shape) << d.name;
    QCOMPARE(shape, QStringList({ "how", "stepTime", "spread" }));
    QCOMPARE(tune, QStringList({ "fade", "order", "reverse" }));

    const QList<QColor> cols = { QColor(255, 0, 0), QColor(0, 0, 255), QColor(255, 128, 0),
                                 QColor(0, 255, 0), QColor(255, 255, 255), QColor(128, 0, 255) };
    auto run = [&es, &cols](int n, double t, const QMap<QString, double> &params) {
        QJSEngine *eng = es.engine();
        QJSValue fixtures = eng->newArray(uint(n));
        for (int i = 0; i < n; ++i)
            fixtures.setProperty(uint(i), eng->newObject());
        QJSValue inputs = eng->newObject();
        inputs.setProperty("_time", t);
        QJSValue colours = eng->newArray(uint(cols.size()));
        for (int k = 0; k < cols.size(); ++k)
        {
            QJSValue c = eng->newObject();
            c.setProperty("r", cols.at(k).red());
            c.setProperty("g", cols.at(k).green());
            c.setProperty("b", cols.at(k).blue());
            colours.setProperty(uint(k), c);
        }
        QJSValue look = eng->newObject();
        look.setProperty("colors", colours);
        QJSValue palettes = eng->newObject();
        palettes.setProperty("look", look);
        QJSValue p = eng->newObject();
        for (auto it = params.constBegin(); it != params.constEnd(); ++it)
            p.setProperty(it.key(), it.value());
        QJSValue state = es.newState();
        const QJSValue r = es.callTick(fixtures, inputs, palettes, p, state, eng->newObject());
        QList<QColor> out;
        for (int i = 0; i < n; ++i)
        {
            const QJSValue o = r.property(uint(i));
            out << QColor(o.property("r").toInt(), o.property("g").toInt(), o.property("b").toInt());
        }
        return out;
    };

    // Step, the defaults: a second each, each light a step on; all six, then round again.
    for (int s = 0; s < 8; ++s)
    {
        const QList<QColor> f = run(4, s + 0.5, {});
        for (int i = 0; i < 4; ++i)
            QCOMPARE(f.at(i), cols.at((s + i) % 6));
    }
    // Step Time 2: the colour holds two seconds. Spread 0: all together.
    QCOMPARE(run(3, 1.9, { { "stepTime", 2 }, { "spread", 0 } }), QList<QColor>(3, cols.at(0)));
    QCOMPARE(run(3, 2.1, { { "stepTime", 2 }, { "spread", 0 } }), QList<QColor>(3, cols.at(1)));

    // Fade 0.5: holds the first half, then halfway to the next at 3/4.
    const QMap<QString, double> fade = { { "how", 1 }, { "fade", 0.5 }, { "spread", 0 } };
    QCOMPARE(run(1, 0.4, fade).first(), cols.at(0));
    const QColor mid = run(1, 0.75, fade).first();
    QVERIFY2(qAbs(mid.red() - 128) <= 1 && mid.green() == 0 && qAbs(mid.blue() - 128) <= 1, qPrintable(mid.name()));

    // Wave: the six colours across six lights at once, rolling on.
    const QList<QColor> wave = run(6, 0.0, { { "how", 2 } });
    QCOMPARE(wave, cols);
    QCOMPARE(run(6, 1.0, { { "how", 2 } }).first(), cols.at(1));

    // Backwards: red, then the last colour.
    QCOMPARE(run(1, 1.5, { { "reverse", 1 } }).first(), cols.at(5));
    // Back and Forth: 0 1 2 3 4 5 4 3 ...
    const QList<int> bounce = { 0, 1, 2, 3, 4, 5, 4, 3, 2, 1, 0, 1 };
    for (int s = 0; s < bounce.size(); ++s)
        QCOMPARE(run(1, s + 0.5, { { "order", 1 } }).first(), cols.at(bounce.at(s)));
    // Shuffle: every colour once a round, never the same twice running.
    QColor last;
    for (int round = 0; round < 20; ++round)
    {
        QSet<QRgb> seen;
        for (int s = 0; s < 6; ++s)
        {
            const QColor c = run(1, round * 6 + s + 0.5, { { "order", 2 } }).first();
            QVERIFY2(c != last, qPrintable(QString("round %1 step %2 repeats %3").arg(round).arg(s).arg(c.name())));
            last = c;
            seen.insert(c.rgb());
        }
        QCOMPARE(seen.size(), 6);
    }
}

/* Step Between "loses white, amber and UV": red to white on RGBW lights
   showed the layer's own orange, with the white LED off. Each step is its
   palette as the same light shows it as a layer's Colour -- every emitter,
   a gel by the light's own ones -- and Black is dark. */
void EffectInstance_Test::paletteStepsShowEachPaletteAsALayersColour()
{
    typedef QLCChannel C;
    auto light = [this](const QString &model, const QList<QList<C::Preset>> &heads, quint32 address) {
        QLCFixtureDef *def = new QLCFixtureDef();
        def->setManufacturer("Test");
        def->setModel(model);
        def->setType(QLCFixtureDef::ColorChanger);
        QLCFixtureMode *mode = new QLCFixtureMode(def);
        mode->setName("m");
        quint32 at = 0;
        QList<QLCFixtureHead> hs;
        for (const QList<C::Preset> &h : heads)
        {
            QLCFixtureHead head;
            for (C::Preset pr : h)
            {
                QLCChannel *ch = new QLCChannel();
                ch->setName(QString("c%1").arg(at));
                ch->setPreset(pr);
                def->addChannel(ch);
                mode->insertChannel(ch, at);
                head.addChannel(at++);
            }
            hs << head;
        }
        for (const QLCFixtureHead &h : hs)
            mode->insertHead(-1, h);
        mode->cacheHeads();
        def->addMode(mode);
        Fixture *fx = new Fixture(m_doc);
        fx->setFixtureDefinition(def, mode);
        fx->setName(model);
        fx->setUniverse(1);
        fx->setAddress(address);
        return m_doc->addFixture(fx) ? fx : nullptr;
    };
    const QList<C::Preset> rgb = { C::IntensityRed, C::IntensityGreen, C::IntensityBlue };
    const QList<Fixture *> lights = {
        light("RGBW", { rgb + QList<C::Preset>{ C::IntensityWhite } }, 0),
        light("RGBWAUV", { rgb + QList<C::Preset>{ C::IntensityWhite, C::IntensityAmber, C::IntensityUV } }, 10),
        light("RGBA with a dimmer", { QList<C::Preset>{ C::IntensityMasterDimmer } + rgb
                                      + QList<C::Preset>{ C::IntensityAmber } }, 20),
        light("RGB", { rgb }, 30),
        light("RGB and a white pixel", { rgb, { C::IntensityWhite } }, 40)
    };
    Fixture *cmy = light("CMY", { { C::IntensityMasterDimmer, C::IntensityCyan, C::IntensityMagenta,
                                    C::IntensityYellow } }, 50);
    QVERIFY(!lights.contains(nullptr) && cmy != nullptr);

    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    for (Fixture *fx : lights)
        scene->addFixture(fx->id());
    scene->addFixture(cmy->id());
    auto colour = [&](const QString &value, const QString &source = QString()) {
        QLCPalette *p = new QLCPalette(QLCPalette::Color, m_doc);
        p->setValue(value);
        p->setColourSource(source);
        m_doc->addPalette(p);
        scene->addPalette(p->id());
        return p;
    };
    colour("#ff8000000000");                                    // the layer's own: orange
    QLCPalette *steps = effectOn(m_doc, "palette-steps.js", { { "spread", 0 } });
    scene->addPalette(steps->id());
    QList<QLCPalette *> mine = {
        colour("#ff0000000000"),                                // red
        colour("#000000ff0000"),                                // the white LED alone
        colour("#ffffff000000"),                                // white of red, green and blue
        colour("#ffffff"),                                      // white, no word on the LED
        colour("#80402000ff00"),                                // amber LED
        colour("#2000400000ff"),                                // UV
        colour("#000000000000"),                                // black
        colour("#ffa757000000", "3200K"),                       // a temperature
        colour("#4080ff000000", "L201")                         // a gel
    };

    EffectInstance inst(m_doc, scene->id(), steps->id());
    QVERIFY(inst.isValid());
    auto check = [&](int k, qint64 ms) {
        const auto out = writesAt(inst, ms);
        for (Fixture *fx : lights)
        {
            QHash<quint32, int> want;
            for (const SceneValue &sv : mine.at(k)->valuesFromFixtures(m_doc, { fx->id() }))
                want.insert(sv.channel, sv.value);
            QVERIFY2(!want.isEmpty(), qPrintable(fx->name()));
            for (auto it = want.constBegin(); it != want.constEnd(); ++it)
                QVERIFY2(out.value(qMakePair(fx->id(), it.key()), -1) == it.value(),
                         qPrintable(QString("step %1 (%2 %3) on %4, channel %5: %6, as a Colour %7")
                                    .arg(k + 1).arg(mine.at(k)->strValue1(), mine.at(k)->colourSource(), fx->name())
                                    .arg(it.key()).arg(out.value(qMakePair(fx->id(), it.key()), -1)).arg(it.value())));
        }
    };
    for (int k = 0; k < mine.size(); ++k)
    {
        check(k, k * 1000 + 500);
        if (QTest::currentTestFailed())
            return;
    }

    // On cyan, magenta and yellow filters: red, a white LED's white (open), black.
    auto filters = [&](qint64 ms) {
        const auto out = writesAt(inst, ms);
        QList<int> v;
        for (quint32 c = 1; c <= 3; ++c)
            v << out.value(qMakePair(cmy->id(), c), -1);
        return v;
    };
    QCOMPARE(filters(500), QList<int>({ 0, 255, 255 }));
    QCOMPARE(filters(1500), QList<int>({ 0, 0, 0 }));
    QCOMPARE(filters(6500), QList<int>({ 255, 255, 255 }));

    // The layer's orange is not under the white step: every channel is the step's.
    writesAt(inst, 1500);
    int whole = 0;
    for (const EffectInstance::DmxWrite &w : inst.dmxWrites())
        if (w.fixtureId == lights.first()->id())
        {
            QVERIFY2(w.replace, "merged with the layer's own colour");
            ++whole;
        }
    QCOMPARE(whole, 4);

    // A palette changed while it plays: its step follows.
    mine.at(1)->setValue(QStringLiteral("#00400080ff10"));
    check(1, 9000 + 1500);
    if (QTest::currentTestFailed())
        return;
    mine.at(1)->setValue(QStringLiteral("#000000ff0000"));

    // Fade, red to the white LED: halfway is half of each.
    steps->setEffectParamValue("how", 1);
    EffectInstance fade(m_doc, scene->id(), steps->id());
    const auto mid = writesAt(fade, 500);
    const quint32 rgbw = lights.first()->id();
    QVERIFY(qAbs(mid.value(qMakePair(rgbw, quint32(0))) - 128) <= 1);
    QCOMPARE(mid.value(qMakePair(rgbw, quint32(1))), 0);
    QVERIFY(qAbs(mid.value(qMakePair(rgbw, quint32(3))) - 128) <= 1);
}

void EffectInstance_Test::matrixVeinsRiseWithDepthAndHaze()
{
    const QString dir = QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/";
    const MatrixLayout m = matrixLayout("matrix");           // a 16 x 8 RGB matrix
    EffectScript es;
    QVERIFY2(es.load(dir + "matrix-veins.js"), qPrintable(es.lastError()));
    auto at = [&m](const QStringList &f, int x, int y) { return rgbOf(f.at(y * m.cols + x)); };
    auto litCount = [&m, &at](const QStringList &f) {
        int n = 0;
        for (int y = 0; y < m.rows; ++y)
            for (int x = 0; x < m.cols; ++x)
            {
                const QColor c = at(f, x, y);
                n += qMax(c.red(), qMax(c.green(), c.blue())) > 60 ? 1 : 0;
            }
        return n;
    };

    /* Rising: still veins (no sway, no far layer, no haze), size 10, speed 1
       -- the near veins climb 0.35 of a cell a second, a pixel every
       1/3.5 s. A pixel then shows what the one below it showed. */
    const QMap<QString, double> still = { { "speed", 1 }, { "size", 10 }, { "sway", 0 },
                                          { "depth", 0 }, { "haze", 0 } };
    bool moved = false;
    for (double t : { 0.4, 2.3, 7.9 })
    {
        const QStringList a = matrixFrame(es, m, t, 0, still);
        const QStringList b = matrixFrame(es, m, t + 1 / 3.5, 0, still);
        QVERIFY(!a.isEmpty() && !b.isEmpty());
        QVERIFY2(litCount(a) > 0, qPrintable(QString("no veins at %1").arg(t)));
        moved = moved || a != b;
        for (int y = 0; y + 1 < m.rows; ++y)
            for (int x = 0; x < m.cols; ++x)
            {
                const QColor was = at(a, x, y + 1), now = at(b, x, y);
                QVERIFY2(qAbs(was.red() - now.red()) <= 1 && qAbs(was.green() - now.green()) <= 1
                         && qAbs(was.blue() - now.blue()) <= 1,
                         qPrintable(QString("at %1, (%2, %3) is %4, the pixel below was %5")
                                    .arg(t).arg(x).arg(y).arg(now.name(), was.name())));
            }
    }
    QVERIFY(moved);

    /* Minus speed sinks them: a pixel then shows what the one above showed. */
    QMap<QString, double> sink = still;
    sink["speed"] = -1;
    {
        const QStringList a = matrixFrame(es, m, 3.0, 0, sink);
        const QStringList b = matrixFrame(es, m, 3.0 + 1 / 3.5, 0, sink);
        for (int y = 1; y < m.rows; ++y)
            for (int x = 0; x < m.cols; ++x)
                QVERIFY(qAbs(at(a, x, y - 1).red() - at(b, x, y).red()) <= 1);
    }

    /* Depth: the far layer adds veins of its own; haze: with none it's
       black between the veins, with it nothing is. */
    int nearOnly = 0, withFar = 0;
    bool black = false, anyBlackInHaze = false;
    for (double t : { 0.5, 1.7, 3.1, 4.6 })
    {
        QMap<QString, double> o = still, f = still, h = still;
        f["depth"] = 1;
        h["haze"] = 0.5;
        const QStringList a = matrixFrame(es, m, t, 0, o), b = matrixFrame(es, m, t, 0, f);
        const QStringList c = matrixFrame(es, m, t, 0, h);
        nearOnly += litCount(a);
        withFar += litCount(b);
        for (int i = 0; i < a.size(); ++i)
        {
            black = black || rgbOf(a.at(i)) == QColor(0, 0, 0);
            anyBlackInHaze = anyBlackInHaze || rgbOf(c.at(i)) == QColor(0, 0, 0);
        }
    }
    QVERIFY2(withFar > nearOnly, qPrintable(QString("far layer: %1 lit, near only %2").arg(withFar).arg(nearOnly)));
    QVERIFY(black);
    QVERIFY(!anyBlackInHaze);

    /* Direction: Down, Left and Right move the picture that way, a pixel
       each 1/3.5 s -- a pixel shows what its neighbour against the way
       showed. Up on a slant moves it. */
    struct Way { int direction, dx, dy; const char *name; };
    for (const Way &way : { Way { 1, 0, 1, "down" }, Way { 2, -1, 0, "left" }, Way { 3, 1, 0, "right" } })
    {
        QMap<QString, double> o = still;
        o["direction"] = way.direction;
        const QStringList a = matrixFrame(es, m, 2.3, 0, o);
        const QStringList b = matrixFrame(es, m, 2.3 + 1 / 3.5, 0, o);
        QVERIFY2(litCount(a) > 0, way.name);
        for (int y = 0; y < m.rows; ++y)
            for (int x = 0; x < m.cols; ++x)
            {
                const int sx = x - way.dx, sy = y - way.dy;
                if (sx < 0 || sy < 0 || sx >= m.cols || sy >= m.rows)
                    continue;
                QVERIFY2(qAbs(at(a, sx, sy).red() - at(b, x, y).red()) <= 1
                         && qAbs(at(a, sx, sy).blue() - at(b, x, y).blue()) <= 1,
                         qPrintable(QString("%1: (%2, %3)").arg(way.name).arg(x).arg(y)));
            }
    }
    {
        QMap<QString, double> o = still;
        o["direction"] = 5;
        QVERIFY(matrixFrame(es, m, 2.3, 0, o) != matrixFrame(es, m, 3.3, 0, o));
        QVERIFY(matrixFrame(es, m, 2.3, 0, o) != matrixFrame(es, m, 2.3, 0, still));
    }

    /* Pattern: 0 is the effect's own, from the host's _seed (its palette),
       so two looks' veins differ; a number is the same veins whatever the
       effect, and another number other veins. */
    auto seeded = [](double seed) {
        return FrameTweak([seed](QJSEngine *, QJSValue &inputs, QJSValue &, QJSValue &) {
            inputs.setProperty("_seed", seed);
        });
    };
    const QMap<QString, double> own;
    QCOMPARE(matrixFrame(es, m, 1.5, 0, own, seeded(3)), matrixFrame(es, m, 1.5, 0, own, seeded(3)));
    QVERIFY(matrixFrame(es, m, 1.5, 0, own, seeded(3)) != matrixFrame(es, m, 1.5, 0, own, seeded(4)));
    const QMap<QString, double> seven = { { "pattern", 7 } }, eight = { { "pattern", 8 } };
    QCOMPARE(matrixFrame(es, m, 1.5, 0, seven, seeded(3)), matrixFrame(es, m, 1.5, 0, seven, seeded(4)));
    QVERIFY(matrixFrame(es, m, 1.5, 0, seven) != matrixFrame(es, m, 1.5, 0, eight));

    // The host's seed is the effect's palette: one per look's effect.
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixtureGroup(m_group->id());
    EffectInstance inst(m_doc, scene->id(), m_palette->id());
    QCOMPARE(inst.buildInputsObject().property("_seed").toNumber(), double(m_palette->id()));
}

void EffectInstance_Test::matrixEffectsStaggerBoxToBox()
{
    const QString dir = QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/";
    const MatrixLayout rig = matrixLayout("rig");
    const QString gif = tinyGifSetting();
    QVERIFY(!gif.isEmpty());

    for (const QString &file : kScopedMatrixScripts)
    {
        EffectScript es;
        QVERIFY2(es.load(dir + file), qPrintable(file));
        const FrameTweak tw = file == "matrix-image.js" ? withImage(gif) : FrameTweak();
        for (double t : { 0.9, 2.35 })
        {
            const QString where = QString("%1 at %2").arg(file).arg(t);
            QMap<QString, double> each = { { "scope", 1 } };
            const QStringList eachF = matrixFrame(es, rig, t, 0, each, tw);
            // No stagger is the same as Each box.
            QMap<QString, double> none = { { "scope", 2 }, { "stagger", 0 } };
            QCOMPARE(matrixFrame(es, rig, t, 0, none, tw), eachF);

            auto staggered = [&](int order, double off) {
                QMap<QString, double> m = { { "scope", 2 }, { "staggerOrder", order }, { "stagger", off } };
                return matrixFrame(es, rig, t, 0, m, tw);
            };
            const QStringList l2r = staggered(0, 0.3), r2l = staggered(1, 0.3);
            const QStringList mid = staggered(2, 0.3), rnd = staggered(3, 0.3);
            QVERIFY2(l2r.size() == rig.heads.size(), qPrintable(where));
            // The first box goes as it would on its own; the last, right to left.
            QVERIFY2(boxOf(rig, l2r, 0) == boxOf(rig, eachF, 0), qPrintable(where + ": first box lags"));
            QVERIFY2(boxOf(rig, r2l, 7) == boxOf(rig, eachF, 7), qPrintable(where + ": right to left"));
            // Out from the middle: the middle two lead, and mirror boxes go together.
            QVERIFY2(boxOf(rig, mid, 3) == boxOf(rig, eachF, 3), qPrintable(where + ": middle"));
            QVERIFY2(boxOf(rig, mid, 4) == boxOf(rig, eachF, 4), qPrintable(where + ": middle"));

            bool alike = true;                         // Each box: every box the same?
            for (int b = 1; b < 8; ++b)
                alike = alike && boxOf(rig, eachF, b) == boxOf(rig, eachF, 0);
            if (!alike)
                continue;                              // boxes of their own (a meter a band)
            QVERIFY2(boxOf(rig, mid, 2) == boxOf(rig, mid, 5), qPrintable(where + ": mirror boxes"));
            QVERIFY2(boxOf(rig, l2r, 1) == boxOf(rig, r2l, 6), qPrintable(where + ": second from each end"));
            // Random: the same pictures, shuffled.
            QStringList a, b;
            for (int k = 0; k < 8; ++k)
            {
                a << boxOf(rig, l2r, k).join(' ');
                b << boxOf(rig, rnd, k).join(' ');
            }
            QSet<QString> sa(a.begin(), a.end()), sb(b.begin(), b.end());
            QVERIFY2(sa == sb, qPrintable(where + ": random isn't the same pictures"));
            if (sa.size() > 2)
                QVERIFY2(a != b, qPrintable(where + ": random is left to right"));
        }
    }

    /* The lag itself: a free ripple, a ring a second, a quarter of a ring
       a box -- box 3 shows now what box 0 showed three quarters of a
       second ago. A radar at half a turn a second: an eighth of a turn,
       a quarter second, a box. */
    struct Lag { QString file; QMap<QString, double> set; double secondsPerBox; };
    const QList<Lag> lags = {
        { "matrix-ripple.js", { { "timing", 1 }, { "speed", 1 }, { "stagger", 0.25 } }, 0.25 },
        { "matrix-radar.js", { { "speed", 0.5 }, { "stagger", 0.125 } }, 0.25 },
        { "matrix-fire.js", { { "speed", 2 }, { "stagger", 0.5 } }, 0.25 },
        { "matrix-spiral.js", { { "speed", 0.25 }, { "stagger", 0.25 } }, 1.0 }
    };
    for (const Lag &lag : lags)
    {
        EffectScript es;
        QVERIFY(es.load(dir + lag.file));
        QMap<QString, double> st = lag.set, each = lag.set;
        st["scope"] = 2;
        st["staggerOrder"] = 0;
        each["scope"] = 1;
        const double t = 5.0;
        const QStringList f = matrixFrame(es, rig, t, 0, st);
        for (int b = 0; b < 8; ++b)
            QVERIFY2(boxOf(rig, f, b) == boxOf(rig, matrixFrame(es, rig, t - b * lag.secondsPerBox, 0, each), b),
                     qPrintable(QString("%1: box %2").arg(lag.file).arg(b)));
    }
}

void EffectInstance_Test::matrixImagePlaysAGifKeptInTheShow()
{
    MatrixImage::clearCache();
    const QString dir = QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/";
    const QString gif = tinyGifSetting();
    QVERIFY(MatrixImage::isImage(gif));
    QVERIFY(gif.startsWith("data:image/gif;name=tiny.gif;base64,"));

    // Its frames: three, 4 x 2, at their own times.
    QSharedPointer<const MatrixImage::Frames> f = MatrixImage::decode(gif);
    QVERIFY(!f.isNull());
    QCOMPARE(f->rgba.size(), 3);
    QCOMPARE(QSize(f->width, f->height), QSize(4, 2));
    QCOMPARE(f->delaysMs, QVector<int>({ 100, 200, 300 }));
    QCOMPARE(f->totalMs, 600);
    QCOMPARE(f->rgba.at(1).size(), 4 * 2 * 4);
    QCOMPARE(quint8(f->rgba.at(1).at(1)), quint8(255));            // frame 2 is green
    QVERIFY(MatrixImage::describe(gif).contains("3 frames"));
    QCOMPARE(MatrixImage::decode(gif).data(), f.data());           // decoded once

    // What it won't take.
    QString why;
    QVERIFY(MatrixImage::fromBytes(QByteArray(MatrixImage::kMaxFileBytes + 1, 'x'), "big.gif", &why).isEmpty());
    QVERIFY(why.contains("KB"));
    QVERIFY(MatrixImage::fromBytes("not a picture", "x.png", &why).isEmpty());
    QVERIFY(MatrixImage::decode("hello").isNull());

    // A big picture comes down to kMaxSide.
    QImage big(800, 400, QImage::Format_RGB32);
    big.fill(Qt::blue);
    QByteArray png;
    QBuffer pb(&png);
    pb.open(QIODevice::WriteOnly);
    big.save(&pb, "PNG");
    QSharedPointer<const MatrixImage::Frames> bf = MatrixImage::decode(MatrixImage::fromBytes(png, "big.png"));
    QVERIFY(!bf.isNull());
    QCOMPARE(QSize(bf->width, bf->height), QSize(MatrixImage::kMaxSide, MatrixImage::kMaxSide / 2));
    QCOMPARE(bf->rgba.size(), 1);

    /* Played on a box: red, green, blue at their own times, round again;
       twice as fast, twice as soon; a frame a beat on the beat. */
    EffectScript es;
    QVERIFY(es.load(dir + "matrix-image.js"));
    const MatrixLayout box = matrixLayout("box");
    auto colourAt = [&](double t, const QMap<QString, double> &set) {
        const QStringList fr = matrixFrame(es, box, t, 0, set, withImage(gif));
        // The middle RGB head: row 2, column 7.
        for (int i = 0; i < box.heads.size(); ++i)
            if (box.heads.at(i).rgb && box.heads.at(i).col == 7 && box.heads.at(i).row == 2)
                return rgbOf(fr.at(i));
        return QColor();
    };
    const QMap<QString, double> own = { { "fit", 2 } };
    QCOMPARE(colourAt(0.05, own), QColor(255, 0, 0));
    QCOMPARE(colourAt(0.15, own), QColor(0, 255, 0));
    QCOMPARE(colourAt(0.35, own), QColor(0, 0, 255));
    QCOMPARE(colourAt(0.65, own), QColor(255, 0, 0));
    QCOMPARE(colourAt(0.075, { { "fit", 2 }, { "speed", 2 } }), QColor(0, 255, 0));
    // On the beat (120bpm, a frame a beat): beat 4 is the second frame of the round.
    QCOMPARE(colourAt(2.1, { { "fit", 2 }, { "timing", 1 }, { "division", 2 } }), QColor(0, 255, 0));

    // Fit letterboxes (4 x 2 into 15 x 5 is 10 x 5, in the middle); fill and stretch fill.
    auto edgeLit = [&](int fit) {
        const QStringList fr = matrixFrame(es, box, 0.05, 0, { { "fit", fit } }, withImage(gif));
        for (int i = 0; i < box.heads.size(); ++i)
            if (box.heads.at(i).rgb && box.heads.at(i).col == 0 && box.heads.at(i).row == 0)
                return headLit(fr.at(i));
        return false;
    };
    QVERIFY(!edgeLit(0));
    QVERIFY(edgeLit(1));
    QVERIFY(edgeLit(2));

    /* Kept in the show: through a look's save and load, and out on DMX. */
    MasterTimer timer(m_doc);
    QLCFixtureDef *def = makePixelDef("XL image", 45, 30);
    m_doc->fixtureDefCache()->addFixtureDef(def);
    FixtureGroup *grp = new FixtureGroup(m_doc);
    grp->setSize(QSize(15, 5));
    Fixture *fx = new Fixture(m_doc);
    fx->setFixtureDefinition(def, def->modes().first());
    fx->setUniverse(1);
    fx->setAddress(0);
    QVERIFY(m_doc->addFixture(fx));
    for (int h = 0; h < fx->heads(); ++h)
    {
        const QPoint at = xl165Cell(h);
        grp->assignHead(QLCPoint(at.x(), at.y()), GroupHead(fx->id(), h));
    }
    m_doc->addFixtureGroup(grp);

    QLCPalette *pal = new QLCPalette(QLCPalette::Effect, m_doc);
    pal->setScriptPath(dir + "matrix-image.js");
    pal->setEffectStringParam("image", gif);
    pal->setEffectParamValue("fit", 2);
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&buf);
    w.writeStartDocument();
    QVERIFY(pal->saveXML(&w));
    w.writeEndDocument();
    buf.close();
    QXmlStreamReader r(buf.data());
    r.readNextStartElement();
    m_doc->effectScriptRunner()->cache()->addDirectory(QDir(dir));
    delete pal;
    QVERIFY(QLCPalette::loader(r, m_doc));            // as a show loads it: the script by name
    QLCPalette *back = nullptr;
    for (QLCPalette *pp : m_doc->palettes())
        if (pp->type() == QLCPalette::Effect && pp->scriptPath().endsWith("matrix-image.js"))
            back = pp;
    QVERIFY(back != nullptr);
    QCOMPARE(back->effectStringParam("image"), gif);

    Scene *scene = new Scene(m_doc);
    scene->addFixtureGroup(grp->id());
    scene->addFixture(fx->id());
    scene->addPalette(back->id());
    m_doc->addFunction(scene);
    scene->start(&timer, FunctionParent::master());
    timer.timerTick();
    EffectInstance inst(m_doc, scene->id(), back->id());
    QVERIFY(inst.isValid());
    inst.runTick();
    // Just started: the red frame -- every RGB head's red full, its green none.
    int reds = 0, greens = 0;
    for (const EffectInstance::DmxWrite &dw : inst.dmxWrites())
    {
        if (dw.channel >= 45 * 3)
            continue;
        if (dw.channel % 3 == 0 && dw.value == 255) ++reds;
        if (dw.channel % 3 == 1 && dw.value > 0) ++greens;
    }
    QCOMPARE(reds, 45);
    QCOMPARE(greens, 0);
    scene->stop(FunctionParent::master());
    timer.timerTick();
}

/* How long each matrix effect takes a tick on a rig of eight XL-450s
   (600 pixels): each scope it has, through the host. The engine ticks
   at 50 a second, every effect on the one thread: an effect taking a
   good part of the 20ms would starve the rest. */
/* This thread's CPU time, in ns: what a tick of an effect costs itself,
   whatever else the machine is doing (a gate's other builds and tests made
   wall-clock time fail the budget at a high load). Where there is no
   per-thread clock: wall-clock time, as before. */
static qint64 threadCpuNs(const QElapsedTimer &wall)
{
#if defined(Q_OS_UNIX) && defined(CLOCK_THREAD_CPUTIME_ID)
    struct timespec ts;
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts) == 0)
        return qint64(ts.tv_sec) * 1000000000LL + qint64(ts.tv_nsec);
#endif
    return wall.nsecsElapsed();
}

void EffectInstance_Test::matrixEffectsKeepTimeOnEightBoxes()
{
    MasterTimer timer(m_doc);
    QLCFixtureDef *def = makePixelDef("XL timing", 45, 30);
    m_doc->fixtureDefCache()->addFixtureDef(def);
    FixtureGroup *grp = new FixtureGroup(m_doc);
    grp->setSize(QSize(120, 5));
    QList<Fixture *> fx;
    for (int b = 0; b < 8; ++b)
    {
        Fixture *f = new Fixture(m_doc);
        f->setFixtureDefinition(def, def->modes().first());
        f->setUniverse(quint32(b + 1));
        f->setAddress(0);
        QVERIFY(m_doc->addFixture(f));
        fx << f;
        for (int h = 0; h < f->heads(); ++h)
        {
            const QPoint at = xl165Cell(h) + QPoint(b * 15, 0);
            grp->assignHead(QLCPoint(at.x(), at.y()), GroupHead(f->id(), h));
        }
    }
    m_doc->addFixtureGroup(grp);
    Scene *scene = new Scene(m_doc);
    scene->addFixtureGroup(grp->id());
    for (Fixture *f : fx)
        scene->addFixture(f->id());
    m_doc->addFunction(scene);
    scene->start(&timer, FunctionParent::master());
    timer.timerTick();

    // A big picture for the image: the most it has to average.
    QImage pic(MatrixImage::kMaxSide, MatrixImage::kMaxSide, QImage::Format_RGB32);
    for (int y = 0; y < pic.height(); ++y)
        for (int x = 0; x < pic.width(); ++x)
            pic.setPixel(x, y, qRgb(x * 255 / pic.width(), y * 255 / pic.height(), (x ^ y) & 255));
    QByteArray png;
    QBuffer pb(&png);
    pb.open(QIODevice::WriteOnly);
    pic.save(&pb, "PNG");
    const QString picture = MatrixImage::fromBytes(png, "timing.png");
    QVERIFY(!picture.isEmpty());

    const int ticks = qMax(30, qEnvironmentVariableIntValue("QLC_MATRIX_TICKS"));
    // 12 ms in an optimised build, what plays a show. Unoptimised (Debug,
    // and CI's coverage build, which also counts every line) gets twice
    // that: there matrix-lissajous measured 12.4 ms on a GitHub runner.
#ifdef __OPTIMIZE__
    const double defaultBudget = 12.0;
#else
    const double defaultBudget = 24.0;
#endif
    // QLC_SLOW_BUILD (CI's gcov leg) triples the default; real limits stay elsewhere.
    const double budget = qEnvironmentVariableIsSet("QLC_MATRIX_BUDGET_MS")
        ? qEnvironmentVariable("QLC_MATRIX_BUDGET_MS").toDouble()
        : defaultBudget * (qEnvironmentVariableIsSet("QLC_SLOW_BUILD") ? 3.0 : 1.0);
    QStringList slow, table;
    double worst = 0;
    for (const QString &file : kMatrixScripts)
    {
        const int scopes = kScopedMatrixScripts.contains(file) ? 3 : 1;
        QStringList row;
        for (int scope = 0; scope < scopes; ++scope)
        {
            QLCPalette *pal = new QLCPalette(QLCPalette::Effect, m_doc);
            pal->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/" + file);
            if (scopes > 1)
                pal->setEffectParamValue("scope", scope);
            if (file == "matrix-image.js")
                pal->setEffectStringParam("image", picture);
            QVERIFY(m_doc->addPalette(pal));
            scene->addPalette(pal->id());
            EffectInstance inst(m_doc, scene->id(), pal->id());
            QVERIFY2(inst.isValid(), qPrintable(file));
            inst.runTick();                            // the first: the canvas, the picture
            if (file != "matrix-strobe.js" && file != "matrix-zips.js")   // between hits, rightly dark
                QVERIFY2(!inst.dmxWrites().isEmpty(), qPrintable(file + ": nothing out"));
            QElapsedTimer clock;
            clock.start();
            /* CPU time still swells when the machine is busy (shared caches,
               hyperthreads: on the Intel gate host val a scanner tick that
               takes 9-10 ms measured 12.61 ms next to a loaded desktop). A
               script over budget is measured again, up to three times more,
               and the least counts: a script that really is slow stays slow
               in every run. */
            double ms = 0;
            for (int attempt = 0; attempt < 4; ++attempt)
            {
                const qint64 from = threadCpuNs(clock);
                for (int i = 0; i < ticks; ++i)
                    inst.runTick();
                const double run = double(threadCpuNs(clock) - from) / 1e6 / ticks;
                ms = attempt == 0 ? run : qMin(ms, run);
                if (budget <= 0 || ms <= budget)
                    break;
            }
            worst = qMax(worst, ms);
            row << QString::number(ms, 'f', 2);
            if (budget > 0 && ms > budget)
                slow << QString("%1 (scope %2): %3 ms").arg(file).arg(scope).arg(ms, 0, 'f', 2);
            scene->removePalette(pal->id());
        }
        table << QString("%1 %2").arg(file, -26).arg(row.join(" / "));
    }
    qInfo().noquote() << "8 x XL-450, CPU ms a tick (whole canvas / each box / staggered):\n  "
                         + table.join("\n  ");
    QVERIFY2(slow.isEmpty(), qPrintable(slow.join("; ")));
    scene->stop(FunctionParent::master());
    timer.timerTick();
}

/* Not a check: with QLC_MATRIX_PREVIEW_DIR set, a few seconds of each new
   matrix effect on eight XL-450s, frame by frame, as PNGs to look at. */
void EffectInstance_Test::matrixEffectPreviews()
{
    const QString out = qEnvironmentVariable("QLC_MATRIX_PREVIEW_DIR");
    if (out.isEmpty())
        QSKIP("QLC_MATRIX_PREVIEW_DIR not set");
    const QString dir = QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/";
    const MatrixLayout rig = matrixLayout("rig");
    QString gif = tinyGifSetting();
    const QString wheel = qEnvironmentVariable("QLC_MATRIX_PREVIEW_GIF");
    if (!wheel.isEmpty())
        gif = MatrixImage::fromFile(wheel);

    struct Show { QString name, file; QMap<QString, double> set; QList<QColor> look; };
    const QList<QColor> pinkBlue = { QColor(255, 0, 140), QColor(0, 120, 255) };
    const QList<Show> shows = {
        { "fire", "matrix-fire.js", {}, {} },
        { "fire-blue-each-box", "matrix-fire.js", { { "palette", 2 }, { "scope", 1 } }, {} },
        { "veins", "matrix-veins.js", {}, {} },
        { "veins-pink-on-red", "matrix-veins.js", { { "size", 6 } }, { QColor(255, 60, 150), QColor(200, 16, 0) } },
        { "starfield", "matrix-starfield.js", {}, {} },
        { "starfield-warp-whole", "matrix-starfield.js", { { "scope", 0 }, { "trails", 1 }, { "speed", 1.2 } }, {} },
        { "spiral", "matrix-spiral.js", {}, pinkBlue },
        { "lissajous", "matrix-lissajous.js", {}, {} },
        { "kaleidoscope", "matrix-kaleidoscope.js", {}, {} },
        { "kaleidoscope-bars", "matrix-kaleidoscope.js", { { "pattern", 1 }, { "folds", 3 } }, pinkBlue },
        { "balls", "matrix-balls.js", {}, {} },
        { "fireworks", "matrix-fireworks.js", {}, {} },
        { "scanner", "matrix-scanner.js", {}, {} },
        { "scanner-whole-3", "matrix-scanner.js", { { "scope", 0 }, { "count", 3 } }, pinkBlue },
        { "dissolve", "matrix-dissolve.js", { { "speed", 0.7 } }, {} },
        { "image-gif-fill", "matrix-image.js", { { "fit", 1 } }, {} },
        { "image-gif-each-box-fit", "matrix-image.js", { { "fit", 0 }, { "scope", 1 } }, {} },
        { "image-no-picture", "matrix-image.js", { { "scope", 1 } }, {} },
        { "gradient", "matrix-gradient.js", { { "angle", 20 } }, {} },
        { "vu", "matrix-vu.js", {}, {} },
        { "vu-staggered", "matrix-vu.js", { { "scope", 2 }, { "band", 0 } }, {} },
        { "ripple-staggered", "matrix-ripple.js", { { "scope", 2 }, { "timing", 1 }, { "speed", 0.6 } }, {} },
        { "ripple-staggered-middle", "matrix-ripple.js", { { "scope", 2 }, { "timing", 1 }, { "speed", 0.6 }, { "staggerOrder", 2 } }, {} },
        { "radar-staggered", "matrix-radar.js", { { "scope", 2 } }, {} },
        { "spiral-staggered-random", "matrix-spiral.js", { { "scope", 2 }, { "staggerOrder", 3 } }, pinkBlue },
        { "scanner-staggered", "matrix-scanner.js", { { "scope", 2 } }, {} },
        { "iris-staggered", "matrix-iris.js", { { "scope", 2 } }, {} }
    };
    const int cell = 9, gap = 1, boxGap = 6;
    const int W = rig.cols * (cell + gap) + 7 * boxGap + gap, H = rig.rows * (cell + gap) + gap;
    for (const Show &sh : shows)
    {
        EffectScript es;
        QVERIFY(es.load(dir + sh.file));
        QDir().mkpath(out + "/" + sh.name);
        FrameTweak tw = [&](QJSEngine *eng, QJSValue &in, QJSValue &pa, QJSValue &pal) {
            if (!sh.look.isEmpty())
                lookColours(sh.look)(eng, in, pa, pal);
            if (sh.file == "matrix-image.js" && sh.name != "image-no-picture")
                withImage(gif)(eng, in, pa, pal);
        };
        // State carried frame to frame, as the host does.
        QJSEngine *eng = es.engine();
        QJSValue state = es.newState();
        for (int i = 0; i < 100; ++i)
        {
            const double t = 1.0 + i * 0.04;
            QJSValue fixtures = eng->newArray(uint(rig.heads.size()));
            for (int h = 0; h < rig.heads.size(); ++h)
            {
                const MatrixHead &m = rig.heads.at(h);
                QJSValue o = eng->newObject();
                o.setProperty("id", m.id); o.setProperty("head", m.head);
                o.setProperty("hasRGB", true); o.setProperty("hasDimmer", m.dimmer);
                o.setProperty("headRGB", m.rgb); o.setProperty("headWhite", m.white);
                QJSValue g = eng->newObject();
                g.setProperty("col", m.col); g.setProperty("row", m.row);
                g.setProperty("cols", rig.cols); g.setProperty("rows", rig.rows);
                o.setProperty("grid", g);
                fixtures.setProperty(uint(h), o);
            }
            QJSValue inputs = eng->newObject();
            inputs.setProperty("_time", t);
            inputs.setProperty("_bpm", 120);
            inputs.setProperty("_beatPos", t * 2);
            inputs.setProperty("_beat", t * 2 - std::floor(t * 2));
            inputs.setProperty("_beatCount", int(std::floor(t * 2)));
            QJSValue params = eng->newObject();
            for (const EffectScript::ParamDef &d : es.paramDefs())
                if (d.type.isEmpty() || d.type == "direction")
                    params.setProperty(d.name, double(d.defaultValue));
            for (auto it = sh.set.constBegin(); it != sh.set.constEnd(); ++it)
                params.setProperty(it.key(), it.value());
            QJSValue palettes = eng->newObject();
            QJSValue look = eng->newObject();
            look.setProperty("colors", eng->newArray(0));
            palettes.setProperty("look", look);
            tw(eng, inputs, params, palettes);
            const QJSValue r = es.callTick(fixtures, inputs, palettes, params, state, eng->newObject());
            QVERIFY2(r.isArray(), qPrintable(sh.name));
            QImage img(W, H, QImage::Format_RGB32);
            img.fill(QColor(18, 18, 18));
            for (int h = 0; h < rig.heads.size(); ++h)
            {
                const MatrixHead &m = rig.heads.at(h);
                const QJSValue o = r.property(uint(h));
                auto v = [&o](const char *k) { return o.property(k).isUndefined() ? 0 : o.property(k).toInt(); };
                QColor c = m.rgb ? QColor(v("r"), v("g"), v("b"))
                                 : QColor(v("w"), v("w"), qMin(255, int(v("w") * 0.92)));
                const int x0 = gap + m.col * (cell + gap) + (m.col / 15) * boxGap;
                const int y0 = gap + m.row * (cell + gap);
                for (int yy = 0; yy < cell; ++yy)
                    for (int xx = 0; xx < cell; ++xx)
                        img.setPixel(x0 + xx, y0 + yy, c.rgb());
            }
            img.save(QString("%1/%2/%3.png").arg(out, sh.name).arg(i, 3, 10, QChar('0')));
        }
    }
}

void EffectInstance_Test::aLooseBoxIsItsOwnGrid()
{
    QLCFixtureDef *def = makePixelDef("XL loose", 45, 30);
    QLCFixtureMode *mode = def->modes().first();
    QLCPhysical phys = mode->physical();
    phys.setLayoutSize(QSize(15, 5));
    mode->setPhysical(phys);
    m_doc->fixtureDefCache()->addFixtureDef(def);
    QList<Fixture *> fx;
    for (int b = 0; b < 2; ++b)
    {
        Fixture *f = new Fixture(m_doc);
        f->setFixtureDefinition(def, mode);
        f->setUniverse(1 + quint32(b));
        f->setAddress(0);
        QVERIFY(m_doc->addFixture(f));
        fx << f;
    }
    // Its rows as the bar is built: RGB, W, RGB, W, RGB.
    m_doc->monitorProperties()->setHeadLayout(
        HeadLayout::fromRowPattern(fx.first(), { "RGB", "W", "RGB", "W", "RGB" }));

    Scene *scene = new Scene(m_doc);
    for (Fixture *f : fx)
        scene->addFixture(f->id());
    m_doc->addFunction(scene);
    QLCPalette *pal = new QLCPalette(QLCPalette::Effect, m_doc);
    pal->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/matrix-bars.js");
    QVERIFY(m_doc->addPalette(pal));
    scene->addPalette(pal->id());

    EffectInstance inst(m_doc, scene->id(), pal->id());
    int cols = 0, rows = 0;
    const QList<EffectInstance::EffectCell> cells = inst.effectiveCells(cols, rows);
    QCOMPARE(cells.size(), 150);
    QCOMPARE(QSize(cols, rows), QSize(30, 5));          // side by side, each its grid
    for (const EffectInstance::EffectCell &c : cells)
    {
        const QPoint want = xl165Cell(c.head) + QPoint(c.fixtureId == fx.at(1)->id() ? 15 : 0, 0);
        QCOMPARE(QPoint(c.col, c.row), want);
    }
}

void EffectInstance_Test::midiDataIsPublishedOncePerTick()
{
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    QVERIFY(runner != nullptr);
    QVERIFY(runner->dataChannel(QStringLiteral("midi")).isEmpty());

    // A burst of values on the note range (channels 128-255), as one frame
    // of a busy input brings: note 2 struck, many others moving.
    for (int round = 0; round < 20; round++)
        for (quint32 ch = 128; ch < 256; ch++)
            runner->slotInputValueChanged(0, ch, uchar((ch + round) % 200), QString());
    runner->slotInputValueChanged(0, 130, 200, QString());

    // Nothing is rebuilt until the tick that reads it.
    QVERIFY(runner->dataChannel(QStringLiteral("midi")).isEmpty());

    QVERIFY(QMetaObject::invokeMethod(runner, "slotTick", Qt::DirectConnection));
    const QVariantMap midi = runner->dataChannel(QStringLiteral("midi"));
    QVERIFY(!midi.isEmpty());
    QCOMPARE(midi.value(QStringLiteral("held")).toList().at(2).toBool(), true);
    QCOMPARE(midi.value(QStringLiteral("velocity")).toList().at(2).toInt(), 100);
    QVERIFY(midi.value(QStringLiteral("universes")).toMap().contains(QStringLiteral("1")));
}

void EffectInstance_Test::deskControlsNeverReachScripts()
{
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    QVERIFY(runner != nullptr);
    InputOutputMap *iom = m_doc->inputOutputMap();
    // Note 2 (channel 130) is this computer's (its GO, say); note 3 is not.
    iom->setStaticControls({ (quint64(5) << 32) | 130 });
    auto restore = qScopeGuard([iom]() { iom->setStaticControls({}); });
    emit iom->inputValueChanged(5, 130, 200);
    emit iom->inputValueChanged(5, 131, 200);
    QCoreApplication::processEvents();
    QVERIFY(QMetaObject::invokeMethod(runner, "slotTick", Qt::DirectConnection));
    const QVariantMap all = runner->dataChannel(QStringLiteral("midi"));
    const QVariantMap midi = all.value(QStringLiteral("universes")).toMap().value(QStringLiteral("6")).toMap();
    QVERIFY2(!midi.isEmpty(), "the show's note never reached the runner");
    QCOMPARE(midi.value(QStringLiteral("held")).toList().at(3).toBool(), true);
    QVERIFY2(!midi.value(QStringLiteral("held")).toList().at(2).toBool(),
             "this computer's desk control reached a MIDI-reactive script");
    emit iom->inputValueChanged(5, 131, 0);
}

void EffectInstance_Test::outOfRangeRunSettingsAreClamped()
{
    QMap<QString, double> p;
    p[EffectRuns::runsKey()] = 1e30;
    p[EffectRuns::lengthKey()] = 1e30;
    EffectRuns::Settings s = EffectRuns::resolve(p, false, false);
    QCOMPARE(s.runs, EffectRuns::kMaxRuns);
    QCOMPARE(s.lengthMs, INT_MAX);

    p[EffectRuns::runsKey()] = -1e30;
    p[EffectRuns::lengthKey()] = -1e30;
    s = EffectRuns::resolve(p, false, false);
    QCOMPARE(s.runs, 0);
    QCOMPARE(s.lengthMs, 0);

    p[EffectRuns::runsKey()] = qQNaN();
    p[EffectRuns::lengthKey()] = qQNaN();
    s = EffectRuns::resolve(p, true, false);
    QCOMPARE(s.runs, 0);
    QCOMPARE(s.lengthMs, 0);

    // In range: as before (rounded runs, truncated length).
    p[EffectRuns::runsKey()] = 2.6;
    p[EffectRuns::lengthKey()] = 1500.9;
    s = EffectRuns::resolve(p, false, false);
    QCOMPARE(s.runs, 3);
    QCOMPARE(s.lengthMs, 1500);
}

/* An effect look's delay and curve (0.7): nothing of it until its delay is
   over, then its depth comes up on the curve. */
void EffectInstance_Test::anEffectWaitsThenComesInOnItsCurve()
{
    Fixture *fx = oneDimmerFixture(m_doc, 100);
    QTemporaryDir dir;
    m_palette->setScriptPath(halfDimmerScript(dir));
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixture(fx->id());
    scene->addPalette(m_palette->id());
    Scene::PaletteFade fade;
    fade.fadeInMs = 1000;
    fade.fadeOutMs = 1000;
    fade.delayMs = 500;
    fade.shape = FadeShape::EaseIn;
    scene->setPaletteFade(m_palette->id(), fade);

    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    runner->createInstancesForScene(scene->id());
    EffectInstance *inst = runner->instanceForPalette(m_palette->id());
    QVERIFY(inst != nullptr);
    QCOMPARE(inst->depthShape(), int(FadeShape::EaseIn));
    // Its clock pinned: GO at 0, so its fade begins at 500.
    const qint64 start = inst->m_depthStartMs;
    auto depth = [&](qint64 sinceFade) {
        inst->setDepthClock(start + sinceFade);
        inst->runTick();
        return inst->depth();
    };
    QCOMPARE(depth(-400), 0.0f);
    QCOMPARE(depth(0), 0.0f);
    QVERIFY(qAbs(depth(500) - 0.25f) < 0.01f);
    QCOMPARE(depth(1000), 1.0f);
    runner->destroyInstancesForScene(scene->id(), false);
}

QTEST_GUILESS_MAIN(EffectInstance_Test)

void EffectInstance_Test::theEditorAndTheInstanceShareTheLooksColours()
{
    QLCPalette *a = new QLCPalette(QLCPalette::Effect, m_doc);
    QVERIFY(m_doc->addPalette(a));
    QLCPalette *red = new QLCPalette(QLCPalette::Color, m_doc);
    red->setValue(QColor(255, 0, 0));
    QVERIFY(m_doc->addPalette(red));
    QLCPalette *b = new QLCPalette(QLCPalette::Effect, m_doc);
    QVERIFY(m_doc->addPalette(b));
    QLCPalette *blue = new QLCPalette(QLCPalette::Color, m_doc);
    blue->setValue(QColor(0, 0, 255));
    QVERIFY(m_doc->addPalette(blue));
    QLCPalette *dim = new QLCPalette(QLCPalette::Dimmer, m_doc);
    dim->setValue(128);
    QVERIFY(m_doc->addPalette(dim));
    Scene *scene = new Scene(m_doc);
    QVERIFY(m_doc->addFunction(scene));
    scene->addPalette(a->id());
    scene->addPalette(red->id());
    scene->addPalette(b->id());
    scene->addPalette(blue->id());
    scene->addPalette(dim->id());

    for (QLCPalette *eff : { a, b })
    {
        EffectInstance inst(m_doc, scene->id(), eff->id());
        QList<QColor> own, shared;
        double ownDim = 0, sharedDim = 0;
        bool ownHave = false, sharedHave = false;
        inst.lookColours(own, ownDim, &ownHave);
        EffectInstance::sceneLookColours(m_doc, scene->id(), eff->id(), shared, sharedDim, &sharedHave);
        QVERIFY(!shared.isEmpty());
        QCOMPARE(own, shared);
        QCOMPARE(ownDim, sharedDim);
        QCOMPARE(ownHave, sharedHave);
    }
}

void EffectInstance_Test::everyBundledParamHasAShortReadableLabel()
{
    const QDir dir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/");
    const QStringList files = dir.entryList(QStringList() << "*.js", QDir::Files);
    QVERIFY(files.size() > 20);
    // an identifier: a lower-case letter followed by a capital ("followTarget")
    const QRegularExpression camel(QStringLiteral("[a-z][A-Z]"));
    QStringList bad;
    int checked = 0;
    for (const QString &f : files)
    {
        EffectScript es;
        if (!es.load(dir.filePath(f)))
            continue;       // helpers without a tick are not effects
        for (const EffectScript::ParamDef &pd : es.paramDefs())
        {
            ++checked;
            const QString l = pd.displayLabel();
            if (pd.label.isEmpty() && l != pd.description.section(QRegularExpression(QStringLiteral("\\(| -- |:")), 0, 0).trimmed())
                bad << QStringLiteral("%1 %2: a long description needs a `label`").arg(f, pd.name);
            if (l.isEmpty() || l.size() > EffectScript::ParamDef::maxLabelLength || camel.match(l).hasMatch()
                || l.contains(QLatin1Char('(')))
                bad << QStringLiteral("%1 %2: label \"%3\"").arg(f, pd.name, l);
            for (const QString &v : pd.enumValues)
                if (v.isEmpty() || camel.match(v).hasMatch())
                    bad << QStringLiteral("%1 %2: value \"%3\"").arg(f, pd.name, v);
        }
    }
    QVERIFY(checked > 100);
    QVERIFY2(bad.isEmpty(), qPrintable(bad.join(QLatin1Char('\n'))));

    // The script's own label wins; the long description stays the tooltip.
    EffectScript fs;
    QVERIFY(fs.load(dir.filePath("followspot.js")));
    bool sawMode = false;
    for (const EffectScript::ParamDef &pd : fs.paramDefs())
        if (pd.name == QLatin1String("followMode"))
        {
            sawMode = true;
            QCOMPARE(pd.displayLabel(), QStringLiteral("Follow Mode"));
            QVERIFY(pd.description.size() > 40);
            QCOMPARE(pd.enumValues.value(0), QStringLiteral("Hold Last Position"));
        }
    QVERIFY(sawMode);
}

/*****************************************************************************
 * Concert effects: Matrix Zips, Beam Shapes, Laser Pattern Chase, Step Climb
 *****************************************************************************/

namespace
{
/* The red of each head of a frame from matrixFrame(). */
QList<int> redsOf(const QStringList &frame)
{
    QList<int> out;
    for (const QString &h : frame)
    {
        const QString r = h.section(',', 0, 0);
        out << (r == "-" ? 0 : r.toInt());
    }
    return out;
}
}

/* A zip runs left to right with its tail behind it and is gone before the
   step is out; right to left is its mirror; a burst hits everything and
   fades. */
void EffectInstance_Test::matrixZipsRunAlongAndFade()
{
    EffectScript es;
    QVERIFY2(es.load(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/matrix-zips.js"), qPrintable(es.lastError()));
    const MatrixLayout l = matrixLayout("matrix");          // 16 x 8, RGB
    const QMap<QString, double> free = { { "timing", 1 }, { "speed", 1 }, { "travel", 0.5 },
                                         { "width", 2 }, { "tail", 0.35 } };
    auto columnOf = [&l](int head) { return l.heads.at(head).col; };
    auto row0 = [&](const QStringList &f) {
        QVector<int> by(l.cols, 0);
        const QList<int> reds = redsOf(f);
        for (int i = 0; i < l.heads.size(); ++i)
            if (l.heads.at(i).row == 0)
                by[columnOf(i)] = reds.at(i);
        return by;
    };
    // A fifth of the way across: lit near the front, dark ahead, a tail behind.
    const QVector<int> a = row0(matrixFrame(es, l, 0.1, 0, free));
    int brightest = 0;
    for (int c = 1; c < l.cols; ++c)
        if (a[c] > a[brightest]) brightest = c;
    QVERIFY2(brightest >= 2 && brightest <= 5, qPrintable(QString("brightest at column %1").arg(brightest)));
    QCOMPARE(a[brightest], 255);
    QCOMPARE(a[12], 0);                         // ahead of it: dark
    QVERIFY(a[0] > 0 && a[0] < 255);            // the tail
    // Later in the step it is further along, and then gone.
    const QVector<int> b = row0(matrixFrame(es, l, 0.3, 0, free));
    int b2 = 0;
    for (int c = 1; c < l.cols; ++c)
        if (b[c] > b[b2]) b2 = c;
    QVERIFY(b2 > brightest);
    for (int v : row0(matrixFrame(es, l, 0.7, 0, free)))
        QCOMPARE(v, 0);
    // Right to left: the mirror.
    QMap<QString, double> back = free;
    back["direction"] = 1;
    const QVector<int> m = row0(matrixFrame(es, l, 0.1, 0, back));
    for (int c = 0; c < l.cols; ++c)
        QCOMPARE(m[c], a[l.cols - 1 - c]);
    // Every row zips together on the whole canvas.
    const QList<int> all = redsOf(matrixFrame(es, l, 0.1, 0, free));
    for (int i = 0; i < l.heads.size(); ++i)
        QCOMPARE(all.at(i), a[columnOf(i)]);
    // A burst: everything at full as it hits, fading, dark by the end.
    QMap<QString, double> burst = free;
    burst["pattern"] = 4;
    for (int v : redsOf(matrixFrame(es, l, 0.02, 0, burst)))
        QCOMPARE(v, 255);
    const QList<int> fading = redsOf(matrixFrame(es, l, 0.2, 0, burst));
    QVERIFY(fading.first() > 0 && fading.first() < 255);
    for (int v : redsOf(matrixFrame(es, l, 0.6, 0, burst)))
        QCOMPARE(v, 0);
    // A white core over the look's colour: the tail is the colour, the core white.
    const FrameTweak blue = [](QJSEngine *eng, QJSValue &, QJSValue &, QJSValue &palettes) {
        QJSValue c = eng->newObject();
        c.setProperty("r", 0); c.setProperty("g", 0); c.setProperty("b", 255);
        QJSValue list = eng->newArray(1);
        list.setProperty(0, c);
        QJSValue look = eng->newObject();
        look.setProperty("colors", list);
        palettes.setProperty("look", look);
    };
    QMap<QString, double> plate = free;
    plate["colour"] = 2;
    const QStringList pf = matrixFrame(es, l, 0.1, 0, plate, blue);
    bool whiteCore = false, blueTail = false;
    for (int i = 0; i < l.heads.size(); ++i)
    {
        const QStringList p = pf.at(i).split(',');
        if (p.at(0).toInt() > 200 && p.at(2).toInt() > 200) whiteCore = true;
        if (p.at(0).toInt() == 0 && p.at(2).toInt() > 0) blueTail = true;
    }
    QVERIFY(whiteCore);
    QVERIFY(blueTail);
}

void EffectInstance_Test::aRunOnceZipZipsOnce_data()
{
    QTest::addColumn<QString>("script");
    QTest::addColumn<bool>("onBeat");
    QTest::addColumn<int>("runs");
    QTest::addColumn<int>("lengthMs");
    QTest::addColumn<double>("stagger");
    QTest::addColumn<int>("plays");
    const QString zips = QStringLiteral("matrix-zips.js"), strobe = QStringLiteral("matrix-strobe.js");
    // Two a second: the owner's 3.0.3.H3, which zipped four times (2 s).
    QTest::newRow("zip, once, free") << zips << false << 1 << 0 << 0.0 << 1;
    QTest::newRow("zip, 3 times, free") << zips << false << 3 << 0 << 0.0 << 3;
    QTest::newRow("zip, once, on the beat") << zips << true << 1 << 0 << 0.0 << 1;
    QTest::newRow("zip, 3 times, on the beat") << zips << true << 3 << 0 << 0.0 << 3;
    // Box after box: the last one's zip is whole, and none zips early.
    QTest::newRow("zip, once, boxes staggered") << zips << false << 1 << 0 << 0.75 << 1;
    QTest::newRow("strobe, once, free") << strobe << false << 1 << 0 << 0.0 << 1;
    QTest::newRow("strobe, once, on the beat") << strobe << true << 1 << 0 << 0.0 << 1;
    // A Length somebody set is still how long it plays.
    QTest::newRow("zip, once, 1.4 s long") << zips << false << 1 << 1400 << 0.0 << 3;
}

/* Runs Once is one zip (one flash), N times is N, on each box, dark after:
   not as many as fit in the cue's time or the 2 s that stand in for it. */
void EffectInstance_Test::aRunOnceZipZipsOnce()
{
    QFETCH(QString, script);
    QFETCH(bool, onBeat);
    QFETCH(int, runs);
    QFETCH(int, lengthMs);
    QFETCH(double, stagger);
    QFETCH(int, plays);

    // Two boxes of 2 x 2 RGB pixels, side by side.
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test"); def->setModel("Box"); def->setType(QLCFixtureDef::LEDBarPixels);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("12ch");
    const QLCChannel::PrimaryColour rgb[] = { QLCChannel::Red, QLCChannel::Green, QLCChannel::Blue };
    for (int i = 0; i < 12; ++i)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(QString("Ch%1").arg(i));
        ch->setGroup(QLCChannel::Intensity);
        ch->setColour(rgb[i % 3]);
        def->addChannel(ch);
        mode->insertChannel(ch, i);
    }
    for (int h = 0; h < 4; ++h)
    {
        QLCFixtureHead head;
        for (int c = 0; c < 3; ++c)
            head.addChannel(h * 3 + c);
        mode->insertHead(-1, head);
    }
    mode->cacheHeads();
    def->addMode(mode);
    FixtureGroup *grp = new FixtureGroup(m_doc);
    grp->setSize(QSize(4, 2));
    QList<quint32> boxes;
    for (int b = 0; b < 2; ++b)
    {
        Fixture *fx = new Fixture(m_doc);
        fx->setFixtureDefinition(def, mode);
        fx->setUniverse(0);
        fx->setAddress(100 + b * 12);
        QVERIFY(m_doc->addFixture(fx));
        boxes << fx->id();
        for (int h = 0; h < 4; ++h)
            QVERIFY(grp->assignHead(QLCPoint(b * 2 + h % 2, h / 2), GroupHead(fx->id(), h)));
    }
    m_doc->addFixtureGroup(grp);
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixtureGroup(grp->id());

    m_palette->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/" + script);
    m_palette->setEffectParamValue("timing", onBeat ? 0 : 1);
    m_palette->setEffectParamValue("speed", 2);
    m_palette->setEffectParamValue("travel", 0.5);
    m_palette->setEffectParamValue("tail", 0);
    m_palette->setEffectParamValue("scope", stagger > 0 ? 2 : 0);
    m_palette->setEffectParamValue("stagger", stagger);
    m_palette->setEffectParamValue("__runs", runs);
    if (lengthMs > 0)
        m_palette->setEffectParamValue("__durationMs", lengthMs);
    // Ten beats in 3 s; begun part way through one, as a press does
    m_doc->masterTimer()->requestBpmNumber(200);
    if (onBeat)
        QTest::qWait(130);
    MasterTimer timer(m_doc);                       // playing: at full
    scene->start(&timer, FunctionParent::master());
    timer.timerTick();

    EffectInstance inst(m_doc, scene->id(), m_palette->id());
    QVERIFY(inst.isValid());
    QMap<quint32, bool> lit;
    QMap<quint32, int> count;
    const auto look = [&]() {
        inst.runTick();
        QMap<quint32, bool> now;
        for (const EffectInstance::DmxWrite &w : inst.dmxWrites())
            now[w.fixtureId] = now.value(w.fixtureId) || w.value > 0;
        for (quint32 id : boxes)
        {
            if (now.value(id) && !lit.value(id))
                ++count[id];
            lit[id] = now.value(id);
        }
    };
    if (onBeat)     // the beat is the real clock's
    {
        QElapsedTimer t;
        t.start();
        while (t.elapsed() < 1800)
        {
            look();
            QTest::qWait(5);
        }
    }
    else
        for (qint64 ms = 0; ms <= 3000; ms += 10)
        {
            inst.setOffStageClock(ms);
            look();
        }
    for (quint32 id : boxes)
    {
        QCOMPARE(count.value(id), plays);
        QVERIFY2(!lit.value(id), "it did not end dark");
    }
    QVERIFY(inst.runDone());
    scene->stop(FunctionParent::master());
    timer.timerTick();
}

namespace
{
/* Beam Shapes' answer for heads at @p xs (metres across, at the deck), each
   {id, head}, at @p t: each head's aim point. */
QList<QVector3D> shapeAims(EffectScript &es, const QList<QPair<int, int>> &heads, const QList<double> &xs,
                           double t, const QMap<QString, double> &set)
{
    QJSEngine *eng = es.engine();
    QJSValue fixtures = eng->newArray(uint(heads.size()));
    for (int i = 0; i < heads.size(); ++i)
    {
        QJSValue o = eng->newObject();
        o.setProperty("id", heads.at(i).first);
        o.setProperty("head", heads.at(i).second);
        o.setProperty("hasPanTilt", true);
        o.setProperty("panRange", 540);
        o.setProperty("tiltRange", 270);
        QJSValue p = eng->newObject();
        p.setProperty("x", xs.at(i)); p.setProperty("y", 0.0); p.setProperty("z", 0.0);
        o.setProperty("pos", p);
        fixtures.setProperty(uint(i), o);
    }
    QJSValue inputs = eng->newObject();
    inputs.setProperty("_time", t);
    QJSValue params = eng->newObject();
    for (const EffectScript::ParamDef &d : es.paramDefs())
        params.setProperty(d.name, double(d.defaultValue));
    params.setProperty("timing", 1);            // free: no beat in these
    for (auto it = set.constBegin(); it != set.constEnd(); ++it)
        params.setProperty(it.key(), it.value());
    QJSValue state = es.newState();
    const QJSValue r = es.callTick(fixtures, inputs, eng->newObject(), params, state, eng->newObject());
    QList<QVector3D> out;
    for (int i = 0; i < heads.size(); ++i)
    {
        const QJSValue a = r.property(uint(i));
        out << QVector3D(float(a.property("aimX").toNumber()), float(a.property("aimY").toNumber()),
                         float(a.property("aimZ").toNumber()));
    }
    return out;
}
}

/* Four lights in a line: a curtain points them all the same way, a fan opens
   them out, a tent brings them to one point over the middle, a cross sends
   each side to the other; a two-arm light's arms open as a V in Scissors;
   snapping between two shapes passes half way at half the move. */
void EffectInstance_Test::beamShapesOpenCloseAndMorph()
{
    EffectScript es;
    QVERIFY2(es.load(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/beam-shapes.js"), qPrintable(es.lastError()));
    const QList<QPair<int, int>> four = { { 1, 0 }, { 2, 0 }, { 3, 0 }, { 4, 0 } };
    const QList<double> xs = { -3, -1, 1, 3 };
    const QMap<QString, double> hold = { { "then", 0 }, { "height", 600 }, { "lean", 200 }, { "width", 600 } };
    auto with = [&hold](int shape) { QMap<QString, double> m = hold; m["shape"] = shape; return m; };

    const QList<QVector3D> curtain = shapeAims(es, four, xs, 0.3, with(0));
    for (int i = 0; i < 4; ++i)
        QCOMPARE(curtain.at(i), QVector3D(float(xs.at(i)), -2.0f, 6.0f));
    const QList<QVector3D> fan = shapeAims(es, four, xs, 0.3, with(1));
    QCOMPARE(fan.first().x(), -9.0f);           // -3 out by the whole width
    QCOMPARE(fan.last().x(), 9.0f);
    QVERIFY(fan.at(1).x() < -1.0f && fan.at(2).x() > 1.0f);
    for (const QVector3D &a : shapeAims(es, four, xs, 0.3, with(2)))
        QCOMPARE(a, QVector3D(0.0f, -2.0f, 6.0f));
    const QList<QVector3D> cross = shapeAims(es, four, xs, 0.3, with(3));
    QVERIFY(cross.first().x() > 3.0f);          // the left one over to the right
    QVERIFY(cross.last().x() < -3.0f);

    // Two two-arm lights: each light's arms open as a V, not the same way.
    const QList<QPair<int, int>> arms = { { 7, 0 }, { 7, 1 }, { 8, 0 }, { 8, 1 } };
    const QList<QVector3D> v = shapeAims(es, arms, { -1, -1, 1, 1 }, 0.3, with(4));
    QCOMPARE(v.at(0).x(), -4.0f);
    QCOMPARE(v.at(1).x(), 2.0f);
    QCOMPARE(v.at(2).x(), -2.0f);
    QCOMPARE(v.at(3).x(), 4.0f);

    // Fan, then Tent: at a step's start still a fan; half way through the
    // move, half way there; after it, a tent.
    QMap<QString, double> morph = with(1);
    morph["then"] = 3;                          // "Hold" is 0: Tent is 2 + 1
    morph["speed"] = 1;
    morph["move"] = 0.4;
    const QList<QVector3D> start = shapeAims(es, four, xs, 1.0, morph);
    QCOMPARE(start.first().x(), -9.0f);
    const QList<QVector3D> mid = shapeAims(es, four, xs, 1.2, morph);
    QVERIFY(qAbs(mid.first().x() - (-4.5f)) < 0.01f);
    const QList<QVector3D> tent = shapeAims(es, four, xs, 1.6, morph);
    QCOMPARE(tent.first().x(), 0.0f);
    // And back to the fan on the next step.
    QCOMPARE(shapeAims(es, four, xs, 2.6, morph).first().x(), -9.0f);

    // A light with no pan and tilt is left alone.
    QJSEngine *eng = es.engine();
    QJSValue fixtures = eng->newArray(1);
    QJSValue par = eng->newObject();
    par.setProperty("id", 9); par.setProperty("hasPanTilt", false);
    fixtures.setProperty(0, par);
    QJSValue params = eng->newObject();
    for (const EffectScript::ParamDef &d : es.paramDefs())
        params.setProperty(d.name, double(d.defaultValue));
    QJSValue state = es.newState();
    const QJSValue r = es.callTick(fixtures, eng->newObject(), eng->newObject(), params, state, eng->newObject());
    QVERIFY(r.property(0).property("aimX").isUndefined());
}

/* A laser steps through its patterns -- the pattern channel's, skipping
   "off" and "sound" -- one a step, round again; a par beside it in the look
   is not a laser and is not written. */
void EffectInstance_Test::laserPatternChaseStepsThePatterns()
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test"); def->setModel("Pattern laser");
    def->setType(QLCFixtureDef::Laser);
    {
        QLCFixtureMode *mode = new QLCFixtureMode(def);
        mode->setName("3ch");
        QLCChannel *on = new QLCChannel();
        on->setName("Mode");
        on->setGroup(QLCChannel::Maintenance);
        QLCChannel *pat = new QLCChannel();
        pat->setName("Pattern");
        pat->setGroup(QLCChannel::Effect);
        const struct { int lo, hi; const char *n; } caps[] = {
            { 0, 9, "Off" }, { 10, 19, "Circle" }, { 20, 29, "Line" },
            { 30, 39, "Sound active" }, { 40, 49, "Wave" }, { 50, 255, "Auto" } };
        for (const auto &c : caps)
            pat->addCapability(new QLCCapability(uchar(c.lo), uchar(c.hi), c.n));
        QLCChannel *size = new QLCChannel();
        size->setName("Size");
        size->setGroup(QLCChannel::Beam);
        int at = 0;
        for (QLCChannel *ch : { on, pat, size })
        {
            def->addChannel(ch);
            mode->insertChannel(ch, quint32(at++));
        }
        def->addMode(mode);
        quint32 pc = 99;
        const QList<uchar> slots_ = EffectInstance::patternSlots(mode, pc);
        QCOMPARE(pc, 1u);
        QCOMPARE(slots_, QList<uchar>({ 14, 24, 44 }));
    }
    m_doc->fixtureDefCache()->addFixtureDef(def);
    Fixture *laser = new Fixture(m_doc);
    laser->setFixtureDefinition(def, def->modes().first());
    laser->setUniverse(0);
    laser->setAddress(100);
    QVERIFY(m_doc->addFixture(laser));
    QVERIFY(FixtureRest::drivesAsLaser(laser));
    QLCFixtureDef *parDef = makePixelDef("Plain par", 1, 0);
    m_doc->fixtureDefCache()->addFixtureDef(parDef);
    Fixture *par = new Fixture(m_doc);
    par->setFixtureDefinition(parDef, parDef->modes().first());
    par->setUniverse(0);
    par->setAddress(120);
    QVERIFY(m_doc->addFixture(par));
    QVERIFY(!FixtureRest::drivesAsLaser(par));
    QVERIFY(FixtureRest::hasLaserPatterns(laser));
    // A laser with no patterns to step (shaped like the show's Starry Laser
    // Sky Light: dimming, strobe, prism, colour macros): left out, since the
    // chase would change nothing on it.
    QLCFixtureDef *skyDef = new QLCFixtureDef();
    skyDef->setManufacturer("Test"); skyDef->setModel("Sky laser");
    skyDef->setType(QLCFixtureDef::Laser);
    {
        QLCFixtureMode *mode = new QLCFixtureMode(skyDef);
        mode->setName("3ch");
        QLCChannel *dim = new QLCChannel();
        dim->setName("Intensity");
        dim->setGroup(QLCChannel::Intensity);
        QLCChannel *prism = new QLCChannel();
        prism->setName("Prisim Rotation");
        prism->setGroup(QLCChannel::Prism);
        prism->addCapability(new QLCCapability(0, 255, "Rotation slow to fast"));
        QLCChannel *macro = new QLCChannel();
        macro->setName("Channel Validity/Colors");
        macro->setGroup(QLCChannel::Colour);
        macro->addCapability(new QLCCapability(0, 127, "Red"));
        macro->addCapability(new QLCCapability(128, 255, "Green"));
        int at = 0;
        for (QLCChannel *ch : { dim, prism, macro })
        {
            skyDef->addChannel(ch);
            mode->insertChannel(ch, quint32(at++));
        }
        skyDef->addMode(mode);
    }
    m_doc->fixtureDefCache()->addFixtureDef(skyDef);
    Fixture *sky = new Fixture(m_doc);
    sky->setFixtureDefinition(skyDef, skyDef->modes().first());
    sky->setUniverse(0);
    sky->setAddress(140);
    QVERIFY(m_doc->addFixture(sky));
    QVERIFY(FixtureRest::drivesAsLaser(sky));
    QVERIFY(!FixtureRest::hasLaserPatterns(sky));

    QLCPalette *chase = effectOn(m_doc, "laser-pattern-chase.js",
                                 { { "timing", 1 }, { "speed", 1 }, { "count", 8 } });
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixture(laser->id());
    scene->addFixture(par->id());
    scene->addFixture(sky->id());
    scene->addPalette(chase->id());
    EffectInstance inst(m_doc, scene->id(), chase->id());
    QVERIFY(inst.isValid());
    QCOMPARE(inst.effectiveFixtureIds(), QList<quint32>() << laser->id());
    const QList<int> want = { 14, 24, 44, 14, 24 };
    for (int s = 0; s < want.size(); ++s)
    {
        const auto w = writesAt(inst, qint64(s) * 1000 + 300);
        QCOMPARE(w.value(qMakePair(laser->id(), 1u), -1), want.at(s));
        QVERIFY(!w.contains(qMakePair(laser->id(), 0u)));       // never its on/off
        for (quint32 c = 0; c < par->channels(); ++c)
            QVERIFY(!w.contains(qMakePair(par->id(), c)));
    }

    // Back and forth over three, and two lights a step apart.
    EffectScript es;
    QVERIFY(es.load(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/laser-pattern-chase.js"));
    QJSEngine *eng = es.engine();
    auto places = [&](double t, int order, int lights) {
        QJSValue fixtures = eng->newArray(2);
        for (int i = 0; i < 2; ++i)
        {
            QJSValue o = eng->newObject();
            o.setProperty("id", i + 1);
            fixtures.setProperty(uint(i), o);
        }
        QJSValue inputs = eng->newObject();
        inputs.setProperty("_time", t);
        QJSValue params = eng->newObject();
        params.setProperty("timing", 1); params.setProperty("speed", 1);
        params.setProperty("count", 3); params.setProperty("order", order);
        params.setProperty("lights", lights); params.setProperty("first", 2);
        QJSValue state = es.newState();
        const QJSValue r = es.callTick(fixtures, inputs, eng->newObject(), params, state, eng->newObject());
        return qMakePair(r.property(0).property("pattern").toInt(), r.property(1).property("pattern").toInt());
    };
    QList<int> bounce;
    for (int s = 0; s < 6; ++s)
        bounce << places(s + 0.5, 1, 0).first;
    QCOMPARE(bounce, QList<int>({ 1, 2, 3, 2, 1, 2 }));     // "First" 2 is index 1
    QCOMPARE(places(0.5, 0, 1), qMakePair(1, 2));
}

/* Three steps of lights at three heights: one step lit at a time, bottom
   first, a tail behind it; filling up; and the plot's order whatever the
   order of the list. */
void EffectInstance_Test::stepClimbClimbsTheSteps()
{
    EffectScript es;
    QVERIFY2(es.load(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/step-climb.js"), qPrintable(es.lastError()));
    QJSEngine *eng = es.engine();
    // Six heads: two on each step, listed top step first.
    const QList<double> heights = { 1.2, 1.2, 0.0, 0.0, 0.6, 0.6 };
    auto frame = [&](double t, const QMap<QString, double> &set) {
        QJSValue fixtures = eng->newArray(uint(heights.size()));
        for (int i = 0; i < heights.size(); ++i)
        {
            QJSValue o = eng->newObject();
            o.setProperty("id", i + 1);
            o.setProperty("headRGB", true);
            QJSValue p = eng->newObject();
            p.setProperty("x", double(i % 2)); p.setProperty("y", heights.at(i) * 2);
            p.setProperty("z", heights.at(i));
            o.setProperty("pos", p);
            QJSValue g = eng->newObject();
            g.setProperty("col", i); g.setProperty("row", 0);
            g.setProperty("cols", int(heights.size())); g.setProperty("rows", 1);
            o.setProperty("grid", g);
            fixtures.setProperty(uint(i), o);
        }
        QJSValue inputs = eng->newObject();
        inputs.setProperty("_time", t);
        QJSValue params = eng->newObject();
        for (const EffectScript::ParamDef &d : es.paramDefs())
            params.setProperty(d.name, double(d.defaultValue));
        params.setProperty("timing", 1);
        params.setProperty("speed", 1);
        for (auto it = set.constBegin(); it != set.constEnd(); ++it)
            params.setProperty(it.key(), it.value());
        QJSValue palettes = eng->newObject();
        QJSValue look = eng->newObject();
        look.setProperty("colors", eng->newArray(0));
        palettes.setProperty("look", look);
        QJSValue state = es.newState();
        const QJSValue r = es.callTick(fixtures, inputs, palettes, params, state, eng->newObject());
        QList<int> reds;
        for (int i = 0; i < heights.size(); ++i)
            reds << r.property(uint(i)).property("r").toInt();
        return reds;
    };
    // One step and a tail of one: four places in a climb (three steps + the tail).
    const QMap<QString, double> tail1 = { { "tail", 1 } };
    QCOMPARE(frame(0.1, tail1), QList<int>({ 0, 0, 255, 255, 0, 0 }));        // the bottom step
    const QList<int> second = frame(0.3, tail1);
    QCOMPARE(second.at(4), 255);                                             // the middle one
    QVERIFY(second.at(2) > 0 && second.at(2) < 255);                        // the tail on the bottom
    QCOMPARE(second.at(0), 0);
    QCOMPARE(frame(0.6, tail1).at(0), 255);                                  // the top
    // Fill up: the bottom, then the bottom two, then all three.
    const QMap<QString, double> fill = { { "pattern", 1 } };
    QCOMPARE(frame(0.3, fill), QList<int>({ 0, 0, 255, 255, 0, 0 }));
    QCOMPARE(frame(0.55, fill), QList<int>({ 0, 0, 255, 255, 255, 255 }));
    QCOMPARE(frame(0.8, fill), QList<int>({ 255, 255, 255, 255, 255, 255 }));
    // Down: the top step first.
    QMap<QString, double> down = tail1;
    down["direction"] = 1;
    QCOMPARE(frame(0.1, down), QList<int>({ 255, 255, 0, 0, 0, 0 }));
}

/* The effect browser files an effect by what it does, not by the first kind
   of fixture it names: gobo, iris and zoom effects under Beam, the test
   patterns last under Tests, the RGB Matrix library in a tab of its own,
   and every shipped effect in one of the tabs the browser knows. What kind
   of look an effect covers is unchanged (categoryForTypes()). */
void EffectInstance_Test::browserFilesEffectsByWhatTheyDo()
{
    QTemporaryDir home;
    const QByteArray realHome = qgetenv("HOME");
    qputenv("HOME", home.path().toUtf8());
#ifdef Q_OS_WIN
    const QByteArray realProfile = qgetenv("USERPROFILE");
    qputenv("USERPROFILE", home.path().toUtf8());
#endif
    EffectScriptCache cache;
    cache.addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    cache.addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "rgbscripts"), true);
    qputenv("HOME", realHome);
#ifdef Q_OS_WIN
    qputenv("USERPROFILE", realProfile);
#endif

    auto tabOf = [&cache](const QString &name) { return EffectScriptCache::browserTab(cache.scriptMeta(name)); };
    const QStringList order = EffectScriptCache::browserTabOrder();
    QCOMPARE(order.last(), QString("Tests"));
    QHash<QString, int> perTab;
    for (const QString &n : cache.scriptNames())
    {
        const QString t = tabOf(n);
        QVERIFY2(order.contains(t), qPrintable(n + ": " + t));
        perTab[t]++;
    }
    const QList<QPair<QString, QString>> want = {
        { "Gobo Chase", "Beam" }, { "Iris Pulse", "Beam" }, { "Zoom Pulse", "Beam" },
        { "Grid Probe", "Tests" }, { "Firelight", "Nature" }, { "Lightning", "Nature" },
        { "Spell Spread", "Spread" }, { "Fire Spread", "Spread" }, { "MIDI Keys", "Sound & MIDI" },
        { "Audio VU", "Sound & MIDI" }, { "Matrix Zips", "Pixels" }, { "Step Climb", "Pixels" },
        { "Beam Shapes", "Movement" }, { "Fan", "Movement" }, { "Laser Pattern Chase", "Lasers" },
        { "Color Chase", "Color" }, { "Dimmer Phaser", "Intensity" }, { "Strobe", "Intensity" } };
    for (const auto &w : want)
        QVERIFY2(tabOf(w.first) == w.second, qPrintable(w.first + ": " + tabOf(w.first)));
    // Native Strobe is not offered any more, but the looks that use it play.
    QVERIFY(!cache.scriptNames().contains("Native Strobe"));
    QVERIFY(QFile::exists(cache.scriptPath("Native Strobe")));
    // The RGB Matrix library has its own tab, and nothing of ours is in it.
    QVERIFY(perTab.value("RGB Matrix") > 20);
    for (const QString &n : cache.scriptNames())
        QCOMPARE(tabOf(n) == QLatin1String("RGB Matrix"), cache.scriptMeta(n).rgb);
    // Only the two test patterns are tests.
    QCOMPARE(perTab.value("Tests"), 2);
    // The look kinds are unchanged: a gobo chase still covers position.
    QCOMPARE(EffectScriptCache::categoryForTypes(cache.scriptMeta("Gobo Chase").fixtureTypes), QString("Position"));
}

/* A light with a master dimmer (channel 0) and, when @p strobe, a shutter
   (channel 1): 0-9 open, 10-255 strobes 1 to 20 a second. */
static Fixture *strobeLight(Doc *doc, const QString &model, bool strobe, quint32 address,
                            QLCFixtureDef::FixtureType type = QLCFixtureDef::MovingHead)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test");
    def->setModel(model);
    def->setType(type);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("m");
    QLCChannel *dimmer = new QLCChannel();
    dimmer->setName("Dimmer");
    dimmer->setPreset(QLCChannel::IntensityMasterDimmer);
    def->addChannel(dimmer);
    mode->insertChannel(dimmer, 0);
    if (strobe)
    {
        QLCChannel *shutter = new QLCChannel();
        shutter->setName("Shutter");
        shutter->setGroup(QLCChannel::Shutter);
        QLCCapability *open = new QLCCapability(0, 9, "Open");
        open->setPreset(QLCCapability::ShutterOpen);
        shutter->addCapability(open);
        QLCCapability *range = new QLCCapability(10, 255, "Strobe 1-20 Hz");
        range->setPreset(QLCCapability::StrobeFreqRange);
        range->setResource(0, 1.0);
        range->setResource(1, 20.0);
        shutter->addCapability(range);
        def->addChannel(shutter);
        mode->insertChannel(shutter, 1);
    }
    def->addMode(mode);
    doc->fixtureDefCache()->addFixtureDef(def);
    Fixture *fx = new Fixture(doc);
    fx->setFixtureDefinition(def, mode);
    fx->setName(model);
    fx->setUniverse(0);
    fx->setAddress(address);
    doc->addFixture(fx);
    return fx;
}

static QString shippedEffect(const char *file)
{
    return QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/" + file;
}

/* What @p inst writes to a channel now, or -1. */
static int wrote(const EffectInstance &inst, const Fixture *fx, quint32 channel)
{
    int v = -1;
    for (const EffectInstance::DmxWrite &w : inst.dmxWrites())
        if (w.addr == int(fx->address() + channel))
            v = int(w.value);
    return v;
}

/* A mixed set: the light with a strobe is told the speed and stays lit, the
   one without flashes by level. A laser is left out until Lasers says so, and
   is then only strobed: its level is never written. A relay is never driven. */
void EffectInstance_Test::strobeUsesEachLightsOwn()
{
    Fixture *own = strobeLight(m_doc, "Own strobe", true, 100);
    Fixture *plain = strobeLight(m_doc, "No strobe", false, 110);
    Fixture *laser = strobeLight(m_doc, "Sky Laser", true, 120, QLCFixtureDef::Laser);
    Fixture *relay = strobeLight(m_doc, "Relay", false, 130);
    relay->setOutputRules(Fixture::Switch);
    m_palette->setScriptPath(shippedEffect("strobe.js"));
    m_palette->setEffectParamValue("rate", 5);
    m_palette->setEffectParamValue("length", 30);
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    for (Fixture *fx : { own, plain, laser, relay })
        scene->addFixture(fx->id());
    MasterTimer timer(m_doc);
    scene->start(&timer, FunctionParent::master());
    timer.timerTick();
    {
        EffectInstance inst(m_doc, scene->id(), m_palette->id());
        QVERIFY(inst.isValid());
        QSet<int> ownLevels, plainLevels, speeds;
        for (int ms = 0; ms < 1000; ms += 20)
        {
            inst.setOffStageClock(ms);
            inst.runTick();
            ownLevels << wrote(inst, own, 0);
            plainLevels << wrote(inst, plain, 0);
            speeds << wrote(inst, own, 1);
            QCOMPARE(wrote(inst, laser, 0), -1);
            QCOMPARE(wrote(inst, laser, 1), -1);
            QCOMPARE(wrote(inst, relay, 0), -1);
        }
        QCOMPARE(ownLevels, QSet<int>({ 255 }));
        QCOMPARE(plainLevels, QSet<int>({ 0, 255 }));
        QCOMPARE(speeds, QSet<int>({ 10 + qRound(245 * 4 / 19.0) }));   // 5 of 1-20 a second
    }
    m_palette->setEffectParamValue("lasers", 1);
    {
        EffectInstance inst(m_doc, scene->id(), m_palette->id());
        inst.setOffStageClock(0);
        inst.runTick();
        QCOMPARE(wrote(inst, laser, 1), 10 + qRound(245 * 4 / 19.0));
        QCOMPARE(wrote(inst, laser, 0), -1);
        QCOMPARE(wrote(inst, relay, 0), -1);
    }
    // A modifier that keeps its strobe channel from strobing: by level.
    {
        ChannelModifier noStrobe;
        noStrobe.setModifierMap({ { 0, 0 }, { 255, 9 } });
        own->setChannelModifier(1, &noStrobe);
        EffectInstance inst(m_doc, scene->id(), m_palette->id());
        QSet<int> levels;
        for (int ms = 0; ms < 1000; ms += 20)
        {
            inst.setOffStageClock(ms);
            inst.runTick();
            levels << wrote(inst, own, 0);
            QCOMPARE(wrote(inst, own, 1), -1);
        }
        QCOMPARE(levels, QSet<int>({ 0, 255 }));
        own->setChannelModifier(1, nullptr);
    }
    // Use: By level -- the shutter is left alone and both flash together.
    m_palette->setEffectParamValue("use", 1);
    {
        EffectInstance inst(m_doc, scene->id(), m_palette->id());
        for (int ms = 0; ms < 400; ms += 20)
        {
            inst.setOffStageClock(ms);
            inst.runTick();
            QCOMPARE(wrote(inst, own, 1), -1);
            QCOMPARE(wrote(inst, own, 0), wrote(inst, plain, 0));
        }
    }
    scene->stop(FunctionParent::master());
    timer.timerTick();
}

/* Runs Once is one flash and N times is N, on every light in step (a light's
   own strobe can't count), and Hold then keeps them dark. So does the Strobe
   preset's Square wave, which came back on at full on its last frame. */
void EffectInstance_Test::strobeFlashesACountedNumberOfTimes()
{
    Fixture *own = strobeLight(m_doc, "Own strobe", true, 100);
    Fixture *plain = strobeLight(m_doc, "No strobe", false, 110);
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixture(own->id());
    scene->addFixture(plain->id());
    MasterTimer timer(m_doc);
    scene->start(&timer, FunctionParent::master());
    timer.timerTick();
    // Flashes seen on each light, and what it is left at.
    auto play = [&](int offsetMs) {
        EffectInstance inst(m_doc, scene->id(), m_palette->id());
        int flashes[2] = { 0, 0 }, last[2] = { 0, 0 };
        for (int ms = offsetMs; ms < 2000; ms += 20)
        {
            inst.setOffStageClock(ms);
            inst.runTick();
            const int now[2] = { wrote(inst, own, 0), wrote(inst, plain, 0) };
            if (wrote(inst, own, 1) >= 0)
                return QList<int>();
            for (int i = 0; i < 2; ++i)
            {
                flashes[i] += now[i] == 255 && last[i] != 255 ? 1 : 0;
                last[i] = now[i];
            }
        }
        return QList<int>({ flashes[0], last[0], flashes[1], last[1] });
    };
    m_palette->setEffectParamValue("__atEnd", 0);       // Hold
    m_palette->setScriptPath(shippedEffect("strobe.js"));
    m_palette->setEffectParamValue("rate", 5);
    for (int runs : { 1, 2, 4 })
    {
        m_palette->setEffectParamValue("__runs", runs);
        for (int offset : { 0, 7, 19 })
            QCOMPARE(play(offset), QList<int>({ runs, 0, runs, 0 }));
    }
    // The Strobe preset as a hit uses it: 8 a second, a tenth of it lit.
    m_palette->setScriptPath(shippedEffect("dimmer-phaser.js"));
    m_palette->setEffectParamValue("waveform", 4);
    m_palette->setEffectParamValue("rate", 8);
    m_palette->setEffectParamValue("width", 0.1);
    for (int runs : { 1, 3 })
    {
        m_palette->setEffectParamValue("__runs", runs);
        for (int offset : { 0, 7, 19 })
            QCOMPARE(play(offset), QList<int>({ runs, 0, runs, 0 }));
    }
    scene->stop(FunctionParent::master());
    timer.timerTick();
}

/* A strobe channel keeps what it was last sent. When the effect goes it is
   put to steady at once, and never passes through another speed. */
void EffectInstance_Test::strobeStopsWhenTheEffectGoes()
{
    Fixture *own = strobeLight(m_doc, "Own strobe", true, 100);
    m_palette->setScriptPath(shippedEffect("strobe.js"));
    m_palette->setEffectParamValue("rate", 5);
    MasterTimer timer(m_doc);
    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);
    scene->addFixture(own->id());
    scene->addPalette(m_palette->id());
    scene->m_overrideFadeOutSpeed = 500;
    scene->m_running = true;
    scene->m_elapsed.store(10000);
    scene->m_startOrder.store(1);
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    runner->createInstancesForScene(scene->id());
    EffectInstance *inst = runner->instanceForPalette(m_palette->id());
    QVERIFY(inst != nullptr);
    if (inst->hasDepthFade())
    {
        inst->setDepthClock(0);
        inst->m_depthStartMs = -100000;
    }
    auto shutter = [&](qint64 ms) {
        if (runner->instanceForPalette(m_palette->id()) == inst)
        {
            inst->setDepthClock(ms);
            inst->runTick();
        }
        runner->publishWrites();
        QList<Universe *> u = m_doc->inputOutputMap()->claimUniverses();
        runner->writeDMX(&timer, u);
        u.first()->processFaders();
        const int v = uchar(u.first()->preGMValues().at(int(own->address()) + 1));
        m_doc->inputOutputMap()->releaseUniverses(false);
        return v;
    };
    const int strobing = 10 + qRound(245 * 4 / 19.0);
    QCOMPARE(shutter(100), strobing);
    scene->m_running = false;
    runner->destroyInstancesForScene(scene->id(), false);
    for (int ms = 200; ms < 1500; ms += 100)
    {
        const int v = shutter(ms);
        QVERIFY2(v == strobing || v <= 9, qPrintable(QString("%1 ms: %2").arg(ms).arg(v)));
    }
    QVERIFY(shutter(1500) <= 9);
}

/* Which value a light's own strobe takes for a speed. */
void EffectInstance_Test::strobeRangeReadsTheDefinition()
{
    auto ranges = [](QLCChannel::Preset chPreset, QLCCapability::Preset preset, const char *name) {
        QLCFixtureDef def;
        QLCFixtureMode *mode = new QLCFixtureMode(&def);
        QLCChannel *ch = new QLCChannel();
        ch->setName("Strobe");
        ch->setGroup(QLCChannel::Shutter);
        if (chPreset != QLCChannel::Custom)
            ch->setPreset(chPreset);
        else
        {
            ch->addCapability(new QLCCapability(0, 9, "Open"));
            QLCCapability *cap = new QLCCapability(10, 255, name);
            cap->setPreset(preset);
            ch->addCapability(cap);
        }
        def.addChannel(ch);
        mode->insertChannel(ch, 0);
        def.addMode(mode);
        return StrobeRange::ofMode(mode);
    };
    // Slow to fast, no numbers: 1 to 20 a second. Backwards runs down.
    QVector<StrobeRange> r = ranges(QLCChannel::Custom, QLCCapability::StrobeSlowToFast, "Strobe");
    QCOMPARE(r.size(), 1);
    QCOMPARE(int(r.first().valueFor(1)), 10);
    QCOMPARE(int(r.first().valueFor(20)), 255);
    QCOMPARE(int(r.first().valueFor(99)), 255);
    QVERIFY(r.first().steady <= 9);
    r = ranges(QLCChannel::Custom, QLCCapability::StrobeFastToSlow, "Strobe");
    QCOMPARE(int(r.first().valueFor(1)), 255);
    QCOMPARE(int(r.first().valueFor(20)), 10);
    // Never tagged: by name, when the name says which way it runs.
    QCOMPARE(ranges(QLCChannel::Custom, QLCCapability::Custom, "Strobe slow to fast").size(), 1);
    QCOMPARE(ranges(QLCChannel::Custom, QLCCapability::Custom, "Strobe sound slow to fast").size(), 0);
    // Random and pulse are not a speed.
    QCOMPARE(ranges(QLCChannel::Custom, QLCCapability::StrobeRandom, "Random").size(), 0);
    // A plain strobe channel.
    r = ranges(QLCChannel::ShutterStrobeSlowFast, QLCCapability::Custom, "");
    QCOMPARE(r.size(), 1);
    QCOMPARE(int(r.first().steady), 0);
    QCOMPARE(int(r.first().valueFor(20)), 255);
}

void EffectInstance_Test::onlyAScriptFileIsReadAsOne_data()
{
    QTest::addColumn<QString>("file");
    QTest::addColumn<QString>("why");       // empty: it is read

    QTest::newRow("a script") << "script.js" << "";
    QTest::newRow("a folder") << "folder.js" << "its script is not a script file";
    QTest::newRow("too big") << "big.js" << "its script is larger than 2 MB";
    QTest::newRow("not there") << "none.js" << "its script cannot be opened";
    QTest::newRow("a big helper") << "helped.js" << "it needs huge.js, which is not installed";
}

void EffectInstance_Test::onlyAScriptFileIsReadAsOne()
{
    QFETCH(QString, file);
    QFETCH(QString, why);

    QTemporaryDir dir;
    const auto write = [&dir](const QString &name, const QByteArray &text) {
        QFile f(dir.filePath(name));
        return f.open(QIODevice::WriteOnly) && f.write(text) == text.size();
    };
    const auto script = [](const QByteArray &name) -> QByteArray {
        return "(function() { var effect = {}; effect.apiVersion = 1; effect.name = \"" + name + "\";\n"
               " effect.fixtureTypes = [\"dimmer\"];\n"
               " effect.tick = function(fixtures, p, palettes) { palettes.look; return []; };\n"
               " return effect; })()\n";
    };
    const QByteArray filler(3 * 1024 * 1024, ' ');
    QVERIFY(write("script.js", script("script")));
    QVERIFY(write("big.js", script("big") + filler));
    QVERIFY(write("helped.js", "// effect.requires = ['huge']\n" + script("helped")));
    QVERIFY(QDir(dir.path()).mkdir("lib"));
    QVERIFY(write("lib/huge.js", filler));
    QVERIFY(QDir(dir.path()).mkdir("folder.js"));

    const QString path = dir.filePath(file);
    EffectScript effect;
    QCOMPARE(effect.load(path), why.isEmpty());
    QCOMPARE(effect.lastError(), why);

    // The other readers of a look's script: does it take the look's colours,
    // and what the effect list says of it.
    const bool itself = why.isEmpty() || file == "helped.js";
    m_palette->setScriptPath(path);
    QCOMPARE(QLCPalette::effectUsesLookColours(m_palette), itself);
    EffectScriptCache cache;
    cache.addDirectory(QDir(dir.path()));
    QCOMPARE(cache.scriptMeta(QFileInfo(file).completeBaseName()).fixtureTypes,
             itself ? QStringList("dimmer") : QStringList());
}
