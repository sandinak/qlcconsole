/*
  Q Light Controller Plus - Unit test
  voicelights_test.cpp

  Voices (docs/design/VOICES.md): whoever is singing is lit. Who sings and
  which light goes to whom, with made-up singers (VoiceLights), and the effect
  on a rig with the mics' levels coming in as a mixer sends them.

  Copyright (C) Branson Matheson

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QtTest>
#include <QRandomGenerator>
#include <QTemporaryDir>
#include <cmath>
#include <limits>

#include "voicelights_test.h"
#include "../common/steppedshow.h"
#include "effectscriptrunner.h"
#include "monitorproperties.h"
#include "qlcfixturedefcache.h"
#include "effectinstance.h"
#include "inputoutputmap.h"
#include "qlcfixturemode.h"
#include "qlcfixturehead.h"
#include "qlcfixturedef.h"
#include "effectruns.h"
#include "voicelights.h"
#include "mastertimer.h"
#include "stagetarget.h"
#include "liveinputs.h"
#include "qlcpalette.h"
#include "qlcchannel.h"
#include "stagebeams.h"
#include "aimsolver.h"
#include "universe.h"
#include "fixture.h"
#include "scene.h"
#include "truss.h"
#include "doc.h"

/****************************************************************************
 * Who sings, and where the lights go
 ****************************************************************************/

namespace
{
constexpr double kTick = 0.02;

/* People a metre apart, lights that can point at all of them; a hundredth of
   a turn between one person and the next. */
struct Stage
{
    VoiceLights voices;
    VoiceLights::Settings set;
    QVector<VoiceLights::Person> people;
    QVector<VoiceLights::Mover> movers;
    QVector<VoiceLights::Reach> reach;

    Stage(int persons, int lights)
    {
        set.swell = 0.0;
        for (int i = 0; i < persons; ++i)
            people << VoiceLights::Person{ quint32(i + 1), 0.1, true };
        for (int m = 0; m < lights; ++m)
            movers << VoiceLights::Mover{ quint64(100 + m), 450.0 };
        for (int m = 0; m < lights; ++m)
            for (int i = 0; i < persons; ++i)
                reach << VoiceLights::Reach{ true, float(180 + 10 * i), 40.0f };
    }
    VoiceLights::Reach &way(int mover, int person) { return reach[mover * people.size() + person]; }
    void sing(int i, double level = 0.9) { people[i].level = level; }
    void quiet(int i) { people[i].level = 0.1; }
    void run(double seconds)
    {
        for (int k = 0; k < int(std::lround(seconds / kTick)); ++k)
            voices.step(kTick, set, people, movers, reach);
    }
    /* Who light @p m has, and whether it is open there. */
    int on(int m) const { return voices.held(m).person; }
    int lightsOn(int person) const
    {
        int n = 0;
        for (int m = 0; m < movers.size(); ++m)
            n += on(m) == person && voices.held(m).open > 0.99 ? 1 : 0;
        return n;
    }
};
}

void VoiceLights_Test::init()
{
    m_doc = new Doc(this);
}

void VoiceLights_Test::cleanup()
{
    /* Not deleted: as LightCatch_Test, one Doc a test. */
    m_doc = nullptr;
}

void VoiceLights_Test::aSingerIsLitAndGoesOut()
{
    Stage s(2, 0);
    s.run(1.0);
    QCOMPARE(s.voices.lit(0), 0.0);
    s.sing(0);
    s.run(kTick);
    QVERIFY(s.voices.isSinging(0) && !s.voices.isSinging(1));
    QVERIFY(s.voices.lit(0) > 0.0 && s.voices.lit(0) < 0.5);        // on its way up
    s.run(0.2);
    QCOMPARE(s.voices.lit(0), 1.0);
    QCOMPARE(s.voices.lit(1), 0.0);
    // Stopped: the Hold, then the Fade Down.
    s.quiet(0);
    s.run(0.98);
    QCOMPARE(s.voices.lit(0), 1.0);
    s.run(0.4);
    QVERIFY(s.voices.lit(0) > 0.3 && s.voices.lit(0) < 0.7);
    s.run(0.6);
    QCOMPARE(s.voices.lit(0), 0.0);
    // At its first step it starts where it finds them: the cue does the fading.
    Stage t(1, 0);
    t.sing(0);
    t.run(kTick);
    QCOMPARE(t.voices.lit(0), 1.0);
}

void VoiceLights_Test::aBreathIsNotTheEnd()
{
    Stage s(1, 0);
    s.sing(0);
    s.run(1.0);
    for (int phrase = 0; phrase < 10; ++phrase)
    {
        s.quiet(0);
        for (int k = 0; k < 45; ++k)            // 0.9 s
        {
            s.run(kTick);
            QCOMPARE(s.voices.lit(0), 1.0);
        }
        s.sing(0);
        s.run(0.5);
    }
}

void VoiceLights_Test::aLevelOnTheLineDoesNotFlicker()
{
    Stage s(1, 0);
    s.set.hold = 0.0;               // only the two lines are left to steady it
    s.sing(0, s.set.above + 0.01);
    s.run(1.0);
    for (int k = 0; k < 200; ++k)
    {
        s.sing(0, s.set.above + (k % 2 == 0 ? 0.03 : -0.03));
        s.run(kTick);
        QVERIFY(s.voices.isSinging(0));
    }
    // From silence it isn't enough.
    Stage t(1, 0);
    t.run(0.1);
    t.sing(0, t.set.above - 0.03);
    t.run(1.0);
    QVERIFY(!t.voices.isSinging(0));
}

void VoiceLights_Test::aNeighboursMicIsNotASinger()
{
    Stage s(2, 0);
    s.run(0.1);
    s.sing(0, 0.95);
    s.sing(1, 0.65);                // 18 dB down, and well above the line
    s.run(2.0);
    QVERIFY(s.voices.isSinging(0) && !s.voices.isSinging(1));
    // A duet: 6 dB between them.
    s.sing(1, 0.85);
    s.run(0.2);
    QVERIFY(s.voices.isSinging(0) && s.voices.isSinging(1));
    // The first one stops; what is left in their mic is the other's voice.
    s.sing(0, 0.5);
    s.run(1.1);
    QVERIFY(!s.voices.isSinging(0) && s.voices.isSinging(1));
}

void VoiceLights_Test::louderIsBrighter()
{
    Stage s(1, 0);
    s.set.swell = 0.5;
    s.sing(0, 0.5);
    s.run(3.0);
    const double soft = s.voices.lit(0);
    s.sing(0, 0.7);
    s.run(3.0);
    const double mid = s.voices.lit(0);
    s.sing(0, 1.0);
    s.run(3.0);
    QVERIFY(soft >= 0.5 && soft < mid && mid < 1.0);
    QCOMPARE(s.voices.lit(0), 1.0);
}

void VoiceLights_Test::noNewsIsNotSilence()
{
    Stage s(3, 2);
    s.run(1.0);
    QCOMPARE(s.voices.whole(), 0.0);
    QVERIFY(!s.voices.noNews());
    // One mic gone among others: it is silent, no more.
    s.people[2].heard = false;
    s.sing(0);
    s.run(2.0);
    QCOMPARE(s.voices.whole(), 0.0);
    QCOMPARE(s.on(0), 0);
    // All of them: the layer comes up whole, and its lights go home.
    for (VoiceLights::Person &p : s.people)
        p.heard = false;
    s.run(0.2);
    QVERIFY(s.voices.noNews());
    QCOMPARE(s.voices.whole(), 1.0);
    s.run(1.0);
    for (int m = 0; m < 2; ++m)
    {
        QCOMPARE(s.on(m), -1);
        QCOMPARE(s.voices.held(m).open, 1.0);
    }
    // Whatever "All Singing" says.
    Stage t(2, 0);
    t.set.whole = VoiceLights::NeverWhole;
    for (VoiceLights::Person &p : t.people)
        p.heard = false;
    t.run(kTick);
    QCOMPARE(t.voices.whole(), 1.0);
    // And with nobody there at all.
    Stage u(0, 1);
    u.run(kTick);
    QCOMPARE(u.voices.whole(), 1.0);
    QCOMPARE(u.voices.held(0).open, 1.0);
    // Back again: singer by singer.
    for (VoiceLights::Person &p : s.people)
        p.heard = true;
    s.run(2.0);
    QCOMPARE(s.voices.whole(), 0.0);
}

void VoiceLights_Test::enoughVoicesAreEveryone()
{
    auto whole = [](int people, int singing, VoiceLights::Whole when) {
        Stage s(people, 0);
        s.set.whole = when;
        s.run(0.1);
        for (int i = 0; i < singing; ++i)
            s.sing(i);
        s.run(1.0);
        return s.voices.whole() > 0.99;
    };
    QVERIFY(!whole(2, 2, VoiceLights::MostSing));       // a duet is two singers
    QVERIFY(whole(3, 3, VoiceLights::MostSing));
    QVERIFY(!whole(9, 5, VoiceLights::MostSing));
    QVERIFY(whole(9, 6, VoiceLights::MostSing));
    QVERIFY(!whole(9, 8, VoiceLights::EveryoneSings));
    QVERIFY(whole(9, 9, VoiceLights::EveryoneSings));
    QVERIFY(whole(2, 2, VoiceLights::EveryoneSings));
    QVERIFY(!whole(1, 1, VoiceLights::EveryoneSings));  // one is a solo
    QVERIFY(!whole(9, 9, VoiceLights::NeverWhole));
}

void VoiceLights_Test::aLightGoesThereDark()
{
    Stage s(2, 1);
    s.way(0, 1).pan = 180.0f + 135.0f;          // 0.3 s away
    s.sing(0);
    s.run(2.0);
    QCOMPARE(s.on(0), 0);
    QCOMPARE(s.voices.held(0).open, 1.0);
    // The other one takes over: shut, there, and open again.
    s.quiet(0);
    s.run(1.1);
    s.sing(1);
    double shutAt = -1, goesAt = -1, opensAt = -1;
    int was = s.on(0);
    for (int k = 0; k < 100; ++k)
    {
        s.run(kTick);
        const VoiceLights::Held &h = s.voices.held(0);
        if (h.person != was)
        {
            QCOMPARE(h.open, 0.0);              // never turned with its light on
            goesAt = k * kTick;
            was = h.person;
        }
        if (shutAt < 0 && h.open <= 0.0)
            shutAt = k * kTick;
        if (goesAt >= 0 && opensAt < 0 && h.open > 0.0)
            opensAt = k * kTick;
    }
    QCOMPARE(was, 1);
    QVERIFY(shutAt >= 0 && goesAt >= shutAt);
    const double away = opensAt - goesAt, takes = 135.0 / 450.0 + VoiceLights::kSettleSeconds;
    QVERIFY2(away >= takes - kTick && away < takes + 0.05, qPrintable(QString::number(away)));
}

void VoiceLights_Test::aLightStaysWithItsSinger()
{
    Stage s(3, 4);
    s.set.each = 2;
    s.sing(0);
    s.run(2.0);
    QCOMPARE(s.lightsOn(0), 2);
    QVector<int> hers;
    for (int m = 0; m < 4; ++m)
        if (s.on(m) == 0)
            hers << m;
    // Somebody joins, somebody leaves: hers stay on her, never shut.
    s.sing(1);
    for (int k = 0; k < 200; ++k)
    {
        if (k == 100)
            s.quiet(1);
        s.run(kTick);
        for (int m : hers)
        {
            QCOMPARE(s.on(m), 0);
            QCOMPARE(s.voices.held(m).open, 1.0);
        }
    }
    // Silence: they stay where they are till somebody else sings.
    s.quiet(0);
    s.run(5.0);
    for (int m : hers)
        QCOMPARE(s.on(m), 0);
}

void VoiceLights_Test::everySingerGetsOneBeforeAnyGetsTwo()
{
    Stage s(3, 4);
    s.set.each = 0;                 // all of them, shared out
    s.sing(0);
    s.run(2.0);
    QCOMPARE(s.lightsOn(0), 4);
    s.sing(1);
    s.run(2.0);
    QCOMPARE(s.lightsOn(0), 2);
    QCOMPARE(s.lightsOn(1), 2);
    s.set.whole = VoiceLights::NeverWhole;
    s.sing(2);
    s.run(2.0);
    QCOMPARE(s.lightsOn(0), 2);     // who sang first has the odd one
    QCOMPARE(s.lightsOn(1), 1);
    QCOMPARE(s.lightsOn(2), 1);
    s.quiet(0);
    s.run(3.0);
    QCOMPARE(s.lightsOn(1), 2);
    QCOMPARE(s.lightsOn(2), 2);
}

void VoiceLights_Test::theNearestThatCanReach()
{
    // Light 0 has the first singer; 1 and 2 are free, 1 behind a wall.
    Stage s(3, 3);
    s.set.each = 1;
    s.sing(0);
    s.run(2.0);
    int has = -1;
    for (int m = 0; m < 3; ++m)
        if (s.on(m) == 0)
            has = m;
    QVERIFY(has >= 0);
    const int blocked = (has + 1) % 3, clear = (has + 2) % 3;
    s.way(blocked, 1).can = false;
    s.sing(1);
    s.run(2.0);
    QCOMPARE(s.on(clear), 1);
    QVERIFY(s.on(blocked) != 1);
    // Nobody can reach the third: no light goes, and none is lost.
    for (int m = 0; m < 3; ++m)
        s.way(m, 2).can = false;
    s.sing(2);
    s.set.whole = VoiceLights::NeverWhole;
    s.run(2.0);
    QCOMPARE(s.lightsOn(2), 0);
    QCOMPARE(s.lightsOn(0), 1);
    QCOMPARE(s.lightsOn(1), 1);
    // Of two free ones, the one with less way to go.
    Stage t(3, 2);
    t.set.each = 1;
    t.way(0, 0).pan = 100;
    t.way(0, 1).can = false;
    t.way(1, 0).can = false;
    t.way(1, 1).pan = 260;
    t.way(0, 2).pan = 120;          // 20 degrees from where it will be
    t.way(1, 2).pan = 120;          // 140
    t.sing(0);
    t.sing(1);
    t.run(2.0);
    QCOMPARE(t.on(0), 0);
    QCOMPARE(t.on(1), 1);
    t.quiet(0);
    t.quiet(1);
    t.run(2.0);
    t.sing(2);
    t.run(2.0);
    QCOMPARE(t.on(0), 2);
    QCOMPARE(t.on(1), 1);
}

void VoiceLights_Test::aLightThatLosesSightIsReplaced()
{
    Stage s(1, 2);
    s.set.each = 1;
    s.sing(0);
    s.run(2.0);
    const int has = s.on(0) == 0 ? 0 : 1;
    s.way(has, 0).can = false;      // she walked behind the drape, for that one
    s.run(2.0);
    QCOMPARE(s.on(1 - has), 0);
    QCOMPARE(s.voices.held(1 - has).open, 1.0);
}

void VoiceLights_Test::moreSingersThanLights()
{
    Stage s(5, 2);
    s.set.whole = VoiceLights::NeverWhole;
    s.run(0.1);
    for (int i = 0; i < 5; ++i)
    {
        s.sing(i);
        s.run(0.3);
    }
    s.run(2.0);
    // First come first served, and nobody's is taken to be given away again.
    QCOMPARE(s.lightsOn(0), 1);
    QCOMPARE(s.lightsOn(1), 1);
    s.quiet(0);
    s.run(3.0);
    QCOMPARE(s.lightsOn(1), 1);
    QCOMPARE(s.lightsOn(2), 1);
}

void VoiceLights_Test::settingsAreHeldToWhatMakesSense()
{
    QHash<QString, double> v;
    const VoiceLights::Settings d = VoiceLights::Settings::fromParams(v);
    QCOMPARE(d.above, 0.45);
    QCOMPARE(d.spill, 0.25);
    QCOMPARE(d.each, 2);
    const double nan = std::numeric_limits<double>::quiet_NaN(), inf = std::numeric_limits<double>::infinity();
    for (double bad : { nan, inf, -inf, 1e300, -1e300 })
    {
        for (const char *key : { "above", "hold", "fadeUp", "fadeDown", "swell", "spill", "whole", "each", "idle" })
            v.insert(QLatin1String(key), bad);
        Stage s(3, 3);
        s.set = VoiceLights::Settings::fromParams(v);
        s.sing(0);
        s.run(1.0);
        s.voices.step(bad, s.set, s.people, s.movers, s.reach);
        for (int i = 0; i < 3; ++i)
            QVERIFY(s.voices.lit(i) >= 0.0 && s.voices.lit(i) <= 1.0);
        for (int m = 0; m < 3; ++m)
            QVERIFY(s.voices.held(m).open >= 0.0 && s.voices.held(m).open <= 1.0);
        QVERIFY(s.set.level(1.0) <= 1.0 && s.set.level(0.0) >= 0.0);
    }
}

void VoiceLights_Test::anHourOfAChoirHoldsItsRules()
{
    /* Ten minutes of show time, six times: eight people who come and go, mics
       that spill, drop out and come back, lights that lose sight of them. */
    for (quint32 seed = 1; seed <= 6; ++seed)
    {
        QRandomGenerator dice(seed);
        Stage s(8, 6);
        s.set.each = int(seed % 5);
        s.set.swell = 0.3;
        QVector<bool> sings(8, false);
        QVector<int> was(6, -2);
        for (int k = 0; k < 30000; ++k)
        {
            if (dice.bounded(100) == 0)
                sings[dice.bounded(8)] ^= true;
            if (dice.bounded(400) == 0)
                s.people[dice.bounded(8)].heard ^= true;
            if (dice.bounded(300) == 0)
                s.reach[dice.bounded(int(s.reach.size()))].can ^= true;
            for (int i = 0; i < 8; ++i)
                s.people[i].level = sings.at(i) ? 0.6 + dice.bounded(0.4) : dice.bounded(0.5);
            s.voices.step(kTick, s.set, s.people, s.movers, s.reach);
            int most = 0;
            QVector<int> each(8, 0);
            for (int m = 0; m < 6; ++m)
            {
                const VoiceLights::Held &h = s.voices.held(m);
                QVERIFY(h.open >= 0.0 && h.open <= 1.0);
                QVERIFY(h.person >= -1 && h.person < 8);
                if (was.at(m) != -2 && h.person != was.at(m))
                    QVERIFY2(h.open <= kTick / VoiceLights::kCloseSeconds + 1e-9, "it turned with its light on");
                was[m] = h.person;
                if (h.person >= 0 && s.voices.isSinging(h.person))
                    most = qMax(most, ++each[h.person]);
            }
            for (int i = 0; i < 8; ++i)
                QVERIFY(s.voices.lit(i) >= 0.0 && s.voices.lit(i) <= 1.0);
        }
    }
}

/****************************************************************************
 * The effect
 ****************************************************************************/

namespace
{
const QString kScripts = QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/";

struct Ch
{
    const char *name;
    QLCChannel::Group group;
    QLCChannel::PrimaryColour colour = QLCChannel::NoColour;
};
const Ch kPan{ "Pan", QLCChannel::Pan }, kTilt{ "Tilt", QLCChannel::Tilt }, kDim{ "Dimmer", QLCChannel::Intensity };

Fixture *add(Doc *doc, const QString &model, const QList<Ch> &chans, quint32 address,
             QLCFixtureDef::FixtureType type = QLCFixtureDef::ColorChanger)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test");
    def->setModel(model);
    def->setType(type);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("std");
    for (int k = 0; k < chans.size(); ++k)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(QString("%1 %2").arg(chans[k].name).arg(k));
        ch->setGroup(chans[k].group);
        ch->setColour(chans[k].colour);
        ch->setControlByte(QLCChannel::MSB);
        def->addChannel(ch);
        mode->insertChannel(ch, quint32(k));
    }
    QLCPhysical ph;
    ph.setWidth(200);
    ph.setHeight(100);
    ph.setDepth(100);
    ph.setFocusPanMax(540);
    ph.setFocusTiltMax(270);
    mode->setPhysical(ph);
    mode->cacheHeads();
    def->addMode(mode);
    doc->fixtureDefCache()->addFixtureDef(def);
    Fixture *f = new Fixture(doc);
    f->setName(model);
    f->setFixtureDefinition(def, mode);
    f->setUniverse(0);
    f->setAddress(address);
    return doc->addFixture(f) ? f : nullptr;
}

/* Hung 5 m up at @p x, @p y (metres; downstage positive). */
Fixture *hung(Doc *doc, Fixture *f, float x, float y)
{
    MonitorProperties *mp = doc->monitorProperties();
    Truss *pipe = mp->addTruss();
    pipe->setType(Truss::Horizontal);
    pipe->setOrigin(QVector3D(-4.0f, y, 5.0f));
    pipe->setDirection(QPointF(1.0, 0.0));
    pipe->setLength(8.0f);
    FixtureRigProps rp;
    rp.trussId = pipe->id();
    rp.trussOffset = x + 4.0f;
    rp.mountingType = Truss::TopHung;
    mp->setFixtureRigProps(f->id(), rp);
    mp->setFixturePosition(f->id(), 0, 0, QVector3D());
    return f;
}
Fixture *par(Doc *doc, float x, quint32 address)
{ return hung(doc, add(doc, QString("Par %1").arg(address), { kDim }, address), x, 0); }
Fixture *spot(Doc *doc, float x, quint32 address)
{
    return hung(doc, add(doc, QString("Spot %1").arg(address), { kPan, kTilt, kDim }, address,
                         QLCFixtureDef::MovingHead), x, 3);
}

StageTarget *person(Doc *doc, const QString &name, float x, float y = 0)
{
    StageTarget *t = doc->monitorProperties()->addStageTarget();
    t->setName(name);
    t->setKind(StageTarget::Kind::Person);
    t->setPosition(QVector3D(x, y, 0));
    return t;
}

QLCPalette *effect(Doc *doc, const QString &path)
{
    QLCPalette *p = new QLCPalette(QLCPalette::Effect, doc);
    p->setName("Voices");
    p->setScriptPath(path);
    p->setEffectParamValue(EffectRuns::runsKey(), 0);        // Loop
    doc->addPalette(p);
    return p;
}
QLCPalette *voices(Doc *doc)
{
    QLCPalette *p = effect(doc, kScripts + "voices.js");
    // No easing where the test is not about it.
    p->setEffectParamValue("fadeUp", 0.0);
    p->setEffectParamValue("fadeDown", 0.0);
    p->setEffectParamValue("hold", 0.2);
    p->setEffectParamValue("swell", 0.0);
    return p;
}
QLCPalette *look(Doc *doc, QLCPalette::PaletteType type, const QVariant &value)
{
    QLCPalette *p = new QLCPalette(type, doc);
    p->setValue(value);
    doc->addPalette(p);
    return p;
}
QLCPalette *aimAt(Doc *doc, const StageTarget *t)
{
    QLCPalette *p = new QLCPalette(QLCPalette::Aim, doc);
    p->setStageTargetId(t->id());
    doc->addPalette(p);
    return p;
}

Scene *layer(Doc *doc, const QList<Fixture *> &fixtures, const QList<QLCPalette *> &palettes)
{
    Scene *s = new Scene(doc);
    s->setName("Layer");
    doc->addFunction(s);
    for (Fixture *f : fixtures)
        s->addFixture(f->id());
    for (QLCPalette *p : palettes)
        s->addPalette(p->id());
    return s;
}

int output(Doc *doc, const Fixture *f, int ch)
{ return uchar(doc->inputOutputMap()->universe(0)->postGMValues()->at(int(f->address()) + ch)); }

/* A mixer: a channel each, sent every tick, as its app does. */
struct Mixer
{
    Doc *doc;
    QStringList names;
    QHash<QString, double> levels;
    bool on = true;

    Mixer(Doc *d, const QList<StageTarget *> &people) : doc(d)
    {
        for (StageTarget *t : people)
        {
            LiveInputs::Input in;
            in.name = t->name();
            in.address = "/studiolive/line/" + QString::number(names.size() + 1);
            QVERIFY(d->liveInputs()->add(in) >= 0);
            t->setMics({ t->name() });
            names << t->name();
            levels.insert(t->name(), 0.05);
        }
    }
    void sing(const StageTarget *t, double level = 0.9) { levels[t->name()] = level; }
    void quiet(const StageTarget *t) { levels[t->name()] = 0.05; }
    void send() const
    {
        for (int i = 0; on && i < names.size(); ++i)
            doc->liveInputs()->hear("/studiolive/line/" + QString::number(i + 1), levels.value(names.at(i)),
                                    names.at(i), "127.0.0.1");
    }
};

/* The show, with the mixer sending all the while. */
struct Show
{
    SteppedShow stepped;
    Mixer *mixer;
    Show(Doc *doc, Mixer *m) : stepped(doc), mixer(m) {}
    void run(int ms, const std::function<void()> &each = {})
    {
        for (int t = 0; t < ms; t += int(MasterTimer::tick()))
        {
            if (mixer != nullptr)
                mixer->send();
            stepped.step();
            if (each)
                each();
        }
    }
};

/* Where @p f's DMX points on the way to @p at: the pan and tilt it takes. */
bool points(Doc *doc, Fixture *f, const StageTarget *t)
{
    const QVector3D to = AimSolver::aimPointFor(doc, f->id(), t, false);
    float pan = 0, tilt = 0;
    if (!AimSolver::aimDegrees(doc, f->id(), to, pan, tilt))
        return false;
    const QList<SceneValue> values = f->positionToValues(QLCChannel::Pan, pan)
                                     + f->positionToValues(QLCChannel::Tilt, tilt);
    for (const SceneValue &v : values)
        if (qAbs(output(doc, f, int(v.channel)) - int(v.value)) > 1)
            return false;
    return !values.isEmpty();
}

void go(Doc *doc, Scene *s) { s->start(doc->masterTimer(), FunctionParent::master()); }
void stop(Scene *s) { s->stop(FunctionParent::master()); }
}

void VoiceLights_Test::theParOverTheSingerComesUp()
{
    m_doc->setMode(Doc::Operate);
    Fixture *left = par(m_doc, -3, 0), *right = par(m_doc, 3, 1);
    StageTarget *elphaba = person(m_doc, "Elphaba", -3), *glinda = person(m_doc, "Glinda", 3);
    Mixer mixer(m_doc, { elphaba, glinda });
    Scene *pars = layer(m_doc, { left, right }, { look(m_doc, QLCPalette::Dimmer, 200), voices(m_doc) });
    Show show(m_doc, &mixer);
    mixer.send();
    go(m_doc, pars);
    show.run(200);
    QCOMPARE(output(m_doc, left, 0), 20);       // nobody sings: 10% of the layer's
    QCOMPARE(output(m_doc, right, 0), 20);
    mixer.sing(elphaba);
    show.run(100);
    QCOMPARE(output(m_doc, left, 0), 200);
    QCOMPARE(output(m_doc, right, 0), 20);
    mixer.quiet(elphaba);
    mixer.sing(glinda);
    show.run(600);
    QCOMPARE(output(m_doc, left, 0), 20);
    QCOMPARE(output(m_doc, right, 0), 200);
    // STOP: nothing is held up.
    stop(pars);
    show.run(200);
    QCOMPARE(output(m_doc, right, 0), 0);
}

void VoiceLights_Test::aMoverGoesToTheSinger()
{
    m_doc->setMode(Doc::Operate);
    Fixture *a = spot(m_doc, -1, 0), *b = spot(m_doc, 1, 10);
    StageTarget *elphaba = person(m_doc, "Elphaba", -3), *glinda = person(m_doc, "Glinda", 3);
    Mixer mixer(m_doc, { elphaba, glinda });
    QLCPalette *fx = voices(m_doc);
    fx->setEffectParamValue("each", 1);
    Scene *spots = layer(m_doc, { a, b }, { look(m_doc, QLCPalette::Dimmer, 255), fx });
    Show show(m_doc, &mixer);
    mixer.sing(elphaba);
    mixer.send();
    go(m_doc, spots);
    show.run(1500);
    Fixture *hers = points(m_doc, a, elphaba) ? a : b, *other = hers == a ? b : a;
    QVERIFY(points(m_doc, hers, elphaba));
    QCOMPARE(output(m_doc, hers, 2), 255);
    // The second singer: the free one goes, dark, and opens there.
    mixer.sing(glinda);
    bool lateral = false;
    show.run(1500, [&]() {
        lateral = lateral || (output(m_doc, other, 2) > 30 && !points(m_doc, other, glinda) && show.stepped.now() % 40 == 0
                              && output(m_doc, other, 0) != 0 && points(m_doc, other, elphaba));
        QCOMPARE(output(m_doc, hers, 2), 255);
        QVERIFY(points(m_doc, hers, elphaba));
    });
    QVERIFY(!lateral);
    QVERIFY(points(m_doc, other, glinda));
    QCOMPARE(output(m_doc, other, 2), 255);
}

void VoiceLights_Test::withoutAMixerTheLayerPlaysAsItIs()
{
    m_doc->setMode(Doc::Operate);
    Fixture *left = par(m_doc, -3, 0), *right = par(m_doc, 3, 1), *mover = spot(m_doc, 0, 10);
    StageTarget *elphaba = person(m_doc, "Elphaba", -3), *mark = person(m_doc, "Mark", 2, -1);
    Mixer mixer(m_doc, { elphaba });
    mixer.on = false;
    Scene *s = layer(m_doc, { left, right, mover },
                     { look(m_doc, QLCPalette::Dimmer, 200), aimAt(m_doc, mark), voices(m_doc) });
    Show show(m_doc, &mixer);
    go(m_doc, s);
    auto asItIs = [&]() {
        return output(m_doc, left, 0) == 200 && output(m_doc, right, 0) == 200 && output(m_doc, mover, 2) == 200
               && points(m_doc, mover, mark);
    };
    show.run(100);
    QVERIFY(asItIs());                          // never heard
    // It comes on: only who sings.
    mixer.on = true;
    mixer.sing(elphaba);
    show.run(2000);
    QCOMPARE(output(m_doc, left, 0), 200);
    QCOMPARE(output(m_doc, right, 0), 20);
    QVERIFY(points(m_doc, mover, elphaba));
    // The network goes, in the middle of the song. What sings now nobody knows.
    mixer.on = false;
    int least = 255;
    show.run(LiveInputs::quietMs() + 1500, [&]() { least = qMin(least, output(m_doc, left, 0)); });
    QVERIFY(asItIs());
    QCOMPARE(least, 200);                       // she was not dark for a frame
}

void VoiceLights_Test::withNobodyMicdTheLayerPlaysAsItIs()
{
    m_doc->setMode(Doc::Operate);
    Fixture *p = par(m_doc, 0, 0), *mover = spot(m_doc, 1, 10);
    StageTarget *mark = person(m_doc, "Mark", 3);
    QLCPalette *dimmer = look(m_doc, QLCPalette::Dimmer, 200), *aim = aimAt(m_doc, mark);
    QLCPalette *fx = voices(m_doc);
    // Frame by frame, from GO to dark: the layer with it is the layer without,
    // one frame later on the way up, as with any effect (it starts after its cue).
    auto play = [&](const QList<QLCPalette *> &palettes) {
        Scene *s = layer(m_doc, { p, mover }, palettes);
        s->setFadeInSpeed(200);
        s->setFadeOutSpeed(200);
        QVector<QVector<int>> frames;
        Show show(m_doc, nullptr);
        auto keep = [&]() {
            frames << QVector<int>{ output(m_doc, p, 0), output(m_doc, mover, 0), output(m_doc, mover, 1),
                                    output(m_doc, mover, 2) };
        };
        go(m_doc, s);
        show.run(400, keep);
        stop(s);
        show.run(400, keep);
        return frames;
    };
    play({ dimmer, aim });                      // the heads are where they go after it
    const QVector<QVector<int>> without = play({ dimmer, aim });
    QCOMPARE(without.at(19).at(0), 200);
    auto same = [&]() {
        const QVector<QVector<int>> with = play({ dimmer, aim, fx });
        QCOMPARE(with.size(), without.size());
        for (int i = 0; i < with.size(); ++i)
            QCOMPARE(with.at(i), i == 0 ? QVector<int>({ 0, without.at(0).at(1), without.at(0).at(2), 0 })
                                 : i < 20 ? without.at(i - 1) : without.at(i));
    };
    same();
    // A mic that is in no list is not heard either.
    mark->setMics({ "Gone" });
    same();
}

void VoiceLights_Test::anAimAtSomebodyIsOnlyForThem()
{
    m_doc->setMode(Doc::Operate);
    Fixture *left = par(m_doc, -3, 0), *right = par(m_doc, 3, 1), *mover = spot(m_doc, 0, 10);
    StageTarget *elphaba = person(m_doc, "Elphaba", -3), *glinda = person(m_doc, "Glinda", 3);
    Mixer mixer(m_doc, { elphaba, glinda });
    Scene *s = layer(m_doc, { left, right, mover },
                     { look(m_doc, QLCPalette::Dimmer, 200), aimAt(m_doc, elphaba), voices(m_doc) });
    Show show(m_doc, &mixer);
    mixer.sing(glinda);
    mixer.send();
    go(m_doc, s);
    show.run(1000);
    QCOMPARE(output(m_doc, right, 0), 20);      // she sings, and it isn't hers
    QCOMPARE(output(m_doc, mover, 2), 20);
    QVERIFY(points(m_doc, mover, elphaba));     // the layer's own aim
    mixer.sing(elphaba);
    show.run(1000);
    QCOMPARE(output(m_doc, left, 0), 200);
    QCOMPARE(output(m_doc, right, 0), 20);
    QCOMPARE(output(m_doc, mover, 2), 200);
}

void VoiceLights_Test::neverBrighterThanTheLayer()
{
    m_doc->setMode(Doc::Operate);
    Fixture *p = par(m_doc, 0, 0), *mover = spot(m_doc, 0, 10);
    StageTarget *elphaba = person(m_doc, "Elphaba", 0);
    Mixer mixer(m_doc, { elphaba });
    QLCPalette *fx = voices(m_doc);
    fx->setEffectParamValue("reach", 400);
    fx->setEffectParamValue("swell", 100);
    Scene *s = layer(m_doc, { p, mover }, { look(m_doc, QLCPalette::Dimmer, 77), fx });
    Show show(m_doc, &mixer);
    go(m_doc, s);
    for (double level : { 0.0, 0.5, 0.8, 1.0 })
    {
        mixer.sing(elphaba, level);
        show.run(600, [&]() {
            QVERIFY(output(m_doc, p, 0) <= 77);
            QVERIFY(output(m_doc, mover, 2) <= 77);
        });
    }
    QCOMPARE(output(m_doc, p, 0), 77);
    QCOMPARE(output(m_doc, mover, 2), 77);
}

void VoiceLights_Test::itFollowsWhoWalks()
{
    m_doc->setMode(Doc::Operate);
    Fixture *left = par(m_doc, -3, 0), *right = par(m_doc, 3, 1), *mover = spot(m_doc, 0, 10);
    StageTarget *elphaba = person(m_doc, "Elphaba", -3);
    Mixer mixer(m_doc, { elphaba });
    Scene *s = layer(m_doc, { left, right, mover }, { look(m_doc, QLCPalette::Dimmer, 200), voices(m_doc) });
    Show show(m_doc, &mixer);
    mixer.sing(elphaba);
    mixer.send();
    go(m_doc, s);
    show.run(1500);
    QCOMPARE(output(m_doc, left, 0), 200);
    // Across the stage in three seconds, singing: the spot stays on her, lit.
    float x = -3;
    show.run(3000, [&]() {
        QCOMPARE(output(m_doc, mover, 2), 200);
        QVERIFY(points(m_doc, mover, elphaba));
        x = qMin(3.0f, x + 0.04f);
        elphaba->setPosition(QVector3D(x, 0, 0));
        // The next frame has her new place: judged against that one.
        mixer.send();
        show.stepped.step();
    });
    show.run(100);
    QCOMPARE(output(m_doc, left, 0), 20);
    QCOMPARE(output(m_doc, right, 0), 200);
}

void VoiceLights_Test::itComesInAndGoesWithItsCue()
{
    m_doc->setMode(Doc::Operate);
    Fixture *left = par(m_doc, -3, 0), *right = par(m_doc, 3, 1), *mover = spot(m_doc, 0, 10);
    StageTarget *elphaba = person(m_doc, "Elphaba", -3);
    Mixer mixer(m_doc, { elphaba });
    QLCPalette *fx = voices(m_doc);
    fx->setEffectParamValue("idle", 0.0);
    Scene *s = layer(m_doc, { left, right, mover }, { look(m_doc, QLCPalette::Dimmer, 200), fx });
    s->setPaletteFade(fx->id(), Scene::FadeFollow, Scene::FadeFollow);
    s->setFadeInSpeed(600);
    s->setFadeOutSpeed(600);
    Show show(m_doc, &mixer);
    mixer.sing(elphaba);
    mixer.send();
    go(m_doc, s);
    int last = 0, step = 0;
    show.run(1000, [&]() {
        QCOMPARE(output(m_doc, right, 0), 0);   // nobody there: not for a frame
        const int now = output(m_doc, left, 0);
        QVERIFY(now >= last);
        step = qMax(step, now - last);
        last = now;
        // Lit only on her, not part of the way there.
        if (output(m_doc, mover, 2) > 0)
            QVERIFY(points(m_doc, mover, elphaba));
    });
    QCOMPARE(last, 200);
    QVERIFY2(step < 30, qPrintable(QString("a jump of %1").arg(step)));
    stop(s);
    show.run(1000, [&]() { QCOMPARE(output(m_doc, right, 0), 0); });
    QCOMPARE(output(m_doc, left, 0), 0);
    QCOMPARE(output(m_doc, mover, 2), 0);
}

void VoiceLights_Test::theNextCueTakesTheMoverBack()
{
    m_doc->setMode(Doc::Operate);
    Fixture *mover = spot(m_doc, 0, 10);
    StageTarget *elphaba = person(m_doc, "Elphaba", -3), *mark = person(m_doc, "Mark", 3);
    Mixer mixer(m_doc, { elphaba });
    QLCPalette *fx = voices(m_doc);
    Scene *one = layer(m_doc, { mover }, { look(m_doc, QLCPalette::Dimmer, 200), fx });
    one->setPaletteFade(fx->id(), Scene::FadeFollow, Scene::FadeFollow);
    Scene *two = layer(m_doc, { mover }, { look(m_doc, QLCPalette::Dimmer, 120), aimAt(m_doc, mark) });
    for (Scene *s : { one, two })
    {
        s->setFadeInSpeed(500);
        s->setFadeOutSpeed(500);
    }
    Show show(m_doc, &mixer);
    mixer.sing(elphaba);
    go(m_doc, one);
    show.run(2000);
    QVERIFY(points(m_doc, mover, elphaba));
    go(m_doc, two);
    stop(one);
    show.run(1000);
    QVERIFY(points(m_doc, mover, mark));
    QCOMPARE(output(m_doc, mover, 2), 120);
}

void VoiceLights_Test::neverAHazard()
{
    m_doc->setMode(Doc::Operate);
    Fixture *p = par(m_doc, 0, 0);
    Fixture *haze = hung(m_doc, add(m_doc, "Hazer", { kDim }, 20, QLCFixtureDef::Hazer), 0, 0);
    Fixture *laser = hung(m_doc, add(m_doc, "Laser", { kDim }, 30, QLCFixtureDef::Laser), 0, 0);
    Fixture *said = par(m_doc, 0, 40);
    said->setBehaviourSetting(Fixture::HazardBurstBehaviour);
    StageTarget *elphaba = person(m_doc, "Elphaba", 0);
    Mixer mixer(m_doc, { elphaba });
    mixer.sing(elphaba);

    // One that asks for the numbers and says it is for anything.
    QTemporaryDir dir;
    QFile js(dir.filePath("greedy.js"));
    QVERIFY(js.open(QIODevice::WriteOnly));
    js.write("(function() { var e = new Object; e.apiVersion = 1; e.name = 'Greedy'; e.dataChannels = ['live'];"
             "e.tick = function(f) { return f.map(function() { return { dimmer: 1 }; }); }; return e; })()");
    js.close();
    for (const QString &path : { kScripts + "voices.js", js.fileName() })
    {
        Scene *s = layer(m_doc, { p, haze, laser, said }, { effect(m_doc, path) });
        EffectInstance inst(m_doc, s->id(), s->palettes().first());
        QVERIFY(inst.isValid());
        StageBeams stage(m_doc);
        inst.setStageBeams(&stage);
        mixer.send();
        stage.begin(1000);
        inst.runTick();
        QCOMPARE(inst.effectiveFixtureIds(), QList<quint32>({ p->id() }));
        for (const EffectInstance::DmxWrite &w : inst.dmxWrites())
            QCOMPARE(w.fixtureId, p->id());
    }
    // What a light is said to be can change while it plays.
    Scene *s = layer(m_doc, { p }, { effect(m_doc, js.fileName()) });
    Show show(m_doc, &mixer);
    go(m_doc, s);
    show.run(100);
    QCOMPARE(output(m_doc, p, 0), 255);
    p->setBehaviourSetting(Fixture::HazardBurstBehaviour);
    show.run(1100);
    QCOMPARE(output(m_doc, p, 0), 0);
}

void VoiceLights_Test::answerInNumbers(EffectInstance &inst, bool on)
{
    inst.m_numberAnswers = on;
}

void VoiceLights_Test::theNumbersAreTheObjects()
{
    Fixture *p = par(m_doc, -3, 0), *mover = spot(m_doc, 0, 10);
    StageTarget *elphaba = person(m_doc, "Elphaba", -3), *glinda = person(m_doc, "Glinda", 3);
    Mixer mixer(m_doc, { elphaba, glinda });
    QVector<QVector<int>> frames[2];
    for (int numbers = 0; numbers < 2; ++numbers)
    {
        Scene *s = layer(m_doc, { p, mover }, { look(m_doc, QLCPalette::Dimmer, 200), voices(m_doc) });
        EffectInstance inst(m_doc, s->id(), s->palettes().last());
        QVERIFY(inst.isValid());
        answerInNumbers(inst, numbers == 1);
        StageBeams stage(m_doc);
        inst.setStageBeams(&stage);
        for (int k = 0; k < 150; ++k)
        {
            mixer.quiet(k < 75 ? glinda : elphaba);
            mixer.sing(k < 75 ? elphaba : glinda);
            mixer.send();
            stage.begin(1000 + k * 20);
            inst.setOffStageClock(k * 20);
            inst.runTick();
            QVector<int> now(4, -1);
            for (const EffectInstance::DmxWrite &w : inst.dmxWrites())
                now[w.fixtureId == p->id() ? 3 : int(w.channel)] = w.value;
            frames[numbers] << now;
        }
    }
    QCOMPARE(frames[0], frames[1]);
    QVERIFY(QSet<QVector<int>>(frames[0].constBegin(), frames[0].constEnd()).size() > 4);
}

void VoiceLights_Test::aScriptAsksForLiveInputs()
{
    m_doc->setMode(Doc::Operate);
    Fixture *p = par(m_doc, 0, 0);
    StageTarget *elphaba = person(m_doc, "Elphaba", 0);
    Mixer mixer(m_doc, { elphaba });
    QTemporaryDir dir;
    auto script = [&dir](const QString &name, const QByteArray &asks) {
        QFile js(dir.filePath(name));
        if (!js.open(QIODevice::WriteOnly))
            return QString();
        js.write("(function() { var e = new Object; e.apiVersion = 1; e.name = 'Meter';" + asks +
                 "e.tick = function(f, i, l, q, s, data) { var d = data.live; return f.map(function() {"
                 "  return { dimmer: d === undefined ? 0.5 : d.heard['Elphaba'] ? d.level['Elphaba'] : 0.25 }; }); };"
                 "return e; })()");
        js.close();
        return js.fileName();
    };
    Scene *asks = layer(m_doc, { p }, { effect(m_doc, script("asks.js", "e.dataChannels = ['live'];")) });
    Show show(m_doc, &mixer);
    mixer.sing(elphaba, 1.0);
    mixer.send();
    go(m_doc, asks);
    show.run(100);
    QCOMPARE(output(m_doc, p, 0), 255);
    // Not heard is not silent.
    mixer.on = false;
    show.run(LiveInputs::quietMs() + 100);
    QCOMPARE(output(m_doc, p, 0), 64);
    stop(asks);
    show.run(100);
    // One that didn't ask isn't told.
    mixer.on = true;
    Scene *not_ = layer(m_doc, { p }, { effect(m_doc, script("not.js", "")) });
    go(m_doc, not_);
    show.run(100);
    QCOMPARE(output(m_doc, p, 0), 128);
}

QTEST_MAIN(VoiceLights_Test)
