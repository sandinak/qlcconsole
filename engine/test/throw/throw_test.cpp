/*
  Q Light Controller Plus - Unit test
  throw_test.cpp

  The Throw effect (docs/design/THROW.md): a ball of light that isn't
  there -- where it is at each moment (Flight), how much of each light is on
  it (LightCatch::point()), and what the lights make of it.

  Copyright (C) Branson Matheson

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QtTest>
#include <QHash>
#include <cmath>
#include <functional>
#include <memory>

#include "throw_test.h"
#include "../common/stagerig.h"
#include "../common/steppedshow.h"
#include "effectscriptrunner.h"
#include "effectscriptcache.h"
#include "effectscript.h"
#include "blindeffects.h"
#include "chaserstep.h"
#include "floorfollow.h"
#include "stagetarget.h"
#include "lightcatch.h"
#include "stagebeams.h"
#include "righeads.h"
#include "movespeed.h"
#include "chaser.h"
#include "flight.h"

using namespace StageRig;

namespace
{
StageTarget *target(Doc *doc, const QVector3D &at, StageTarget::Kind kind = StageTarget::Kind::None)
{
    StageTarget *t = doc->monitorProperties()->addStageTarget();
    t->setKind(kind);
    t->setPosition(at);
    return t;
}

QLCPalette *aimAt(Doc *doc, const StageTarget *t)
{
    QLCPalette *p = new QLCPalette(QLCPalette::Aim, doc);
    p->setStageTargetId(t->id());
    doc->addPalette(p);
    return p;
}

/* A Throw with a steady light, from @p from (null: out of the air). */
QLCPalette *thrown(Doc *doc, const StageTarget *from, const QMap<QString, double> &params = {})
{
    QLCPalette *p = effect(doc, "throw.js");
    p->setEffectParamValue(EffectRuns::runsKey(), 1);
    p->setEffectParamValue("flicker", 0);
    for (auto it = params.constBegin(); it != params.constEnd(); ++it)
        p->setEffectParamValue(it.key(), it.value());
    if (from != nullptr)
        p->setEffectTargetBinding(Flight::fromSlot(), from->id());
    return p;
}

float off(const QVector3D &a, const QVector3D &b) { return (a - b).length(); }

QString say(const QVector3D &v) { return QString("%1, %2, %3").arg(v.x()).arg(v.y()).arg(v.z()); }

/* A throw over three pars, ticked by hand on a stage: from 3 m stage right
   to 3 m stage left, and a second for the flight. */
struct Toss
{
    Doc *doc;
    StageTarget *from, *to;
    QList<Fixture *> pars;
    QLCPalette *fx;
    Scene *scene;
    std::unique_ptr<EffectInstance> inst;
    std::unique_ptr<StageBeams> stage;
    qint64 ms = 0;

    explicit Toss(Doc *d, const QMap<QString, double> &params = {}, const QList<Fixture *> &more = {},
                  const QList<QLCPalette *> &looks = {})
        : doc(d)
        , from(target(d, QVector3D(-3, 0, 1.5f)))
        , to(target(d, QVector3D(3, 0, 1.0f)))
    {
        Truss *pipe = pipeAt(doc, 0);
        for (int k = 0; k < 3; ++k)
            pars << par(doc, pipe, -3.0f + 3.0f * float(k), quint32(40 + 10 * k));
        QMap<QString, double> all{ { "flightTime", 1.0 }, { "trail", 0.2 } };
        for (auto it = params.constBegin(); it != params.constEnd(); ++it)
            all[it.key()] = it.value();
        fx = thrown(doc, from, all);
        scene = layer(doc, pars + more, QList<QLCPalette *>{ aimAt(doc, to) } + looks + QList<QLCPalette *>{ fx });
        inst.reset(new EffectInstance(doc, scene->id(), fx->id()));
        stage.reset(new StageBeams(doc));
        inst->setStageBeams(stage.get());
        inst->setOffStageClock(0);
    }
    void run(int forMs)
    {
        for (int t = 0; t < forMs; t += 20)
        {
            ms += 20;
            stage->begin(ms);
            inst->setOffStageClock(ms);
            inst->runTick();
        }
    }
};

/* How far over what is under it channel @p ch of @p f goes; 0: not at all. */
float over(const EffectInstance &inst, const Fixture *f, quint32 ch)
{
    for (const EffectInstance::DmxWrite &w : inst.dmxWrites())
        if (w.fixtureId == f->id() && w.channel == ch)
            return w.depth;
    return 0.0f;
}

QVector<int> frame(Doc *doc, const Fixture *f)
{
    QVector<int> out;
    for (int c = 0; c < int(f->channels()); ++c)
        out << output(doc, f, c);
    return out;
}
}

void Throw_Test::init()
{
    m_doc = new Doc(this);
}

void Throw_Test::cleanup()
{
    /* Not deleted: as FloorFollow_Test, one Doc a test. */
    m_doc = nullptr;
}

void Throw_Test::answerInNumbers(EffectInstance &inst, bool on)
{
    inst.m_numberAnswers = on;
}

/*****************************************************************************
 * Where the ball is
 *****************************************************************************/

void Throw_Test::thePlaceAtAnyTime()
{
    const QVector3D from(-3, 0, 1), to(3, 2, 3);
    Flight::Settings s;
    s.windUpS = 0.5;
    s.flightS = 2.0;
    s.arcM = 1.0f;
    QCOMPARE(Flight::at(from, to, s, -1.0).at, from);
    QCOMPARE(Flight::at(from, to, s, 0.4).at, from);
    QCOMPARE(Flight::at(from, to, s, 0.4).stage, int(Flight::WindUp));
    const Flight::Place middle = Flight::at(from, to, s, 1.5);
    QCOMPARE(middle.stage, int(Flight::Flying));
    QCOMPARE(middle.way, 0.5);
    QVERIFY2(off(middle.at, QVector3D(0, 1, 3)) < 1e-4f, qPrintable(say(middle.at)));   // the Arc over the middle
    const Flight::Place down = Flight::at(from, to, s, 2.75);
    QCOMPARE(down.stage, int(Flight::Landed));
    QCOMPARE(down.since, 0.25);
    QCOMPARE(down.at, to);
    // The path the plot draws is the way it goes.
    const QVector<QVector3D> path = Flight::path(from, to, s.arcM, 4);
    QCOMPARE(path.size(), 5);
    for (int k = 0; k <= 4; ++k)
        QVERIFY(off(path.at(k), Flight::at(from, to, s, 0.5 + 0.5 * k).at) < 1e-4f);
    // How long it goes on for.
    s.trailS = 0.4;
    s.lands = Flight::Bursts;
    QCOMPARE(s.endS(), 2.5 + Flight::burstS() + 0.4);
    s.lands = Flight::GoesOut;
    QCOMPARE(s.endS(), 2.9);
    s.lands = Flight::Stays;
    QCOMPARE(s.endS(), 2.5);
}

void Throw_Test::itsDefaultsAreTheScripts()
{
    EffectScript script;
    QVERIFY2(script.load(kScripts + "throw.js"), qPrintable(script.lastError()));
    QVERIFY(script.flies());
    QVERIFY(!script.wantsCaught());
    QMap<QString, double> own;
    for (const EffectScript::ParamDef &d : script.paramDefs())
        own.insert(d.name, d.defaultValue);
    const Flight::Settings none = Flight::fromParams(QMap<QString, double>()), all = Flight::fromParams(own);
    // (A script's own numbers are floats.)
    QCOMPARE(float(all.windUpS), float(none.windUpS));
    QCOMPARE(float(all.flightS), float(none.flightS));
    QCOMPARE(float(all.trailS), float(none.trailS));
    QCOMPARE(all.sizeM, none.sizeM);
    QCOMPARE(all.arcM, none.arcM);
    QCOMPARE(all.lands, none.lands);
    QCOMPARE(Flight::Settings().sizeM, none.sizeM);
    QCOMPARE(Flight::Settings().arcM, none.arcM);
    QCOMPARE(script.naturalDurationMs(), int(std::lround(none.endS() * 1000.0)));
    // Broken numbers from a file are the defaults, or the nearest that works.
    const Flight::Settings odd = Flight::fromParams(QMap<QString, double>{
        { "flightTime", std::nan("") }, { "size", -5.0 }, { "lands", 1e30 }, { "arc", std::nan("") } });
    QCOMPARE(odd.flightS, none.flightS);
    QVERIFY(odd.sizeM > 0.0f);
    QCOMPARE(odd.lands, int(Flight::GoesOut));
    QCOMPARE(odd.arcM, none.arcM);
    // What it is offered for, and beside what.
    QCOMPARE(EffectScriptCache::categoryForTypes(script.fixtureTypes()), QString("Dimmer"));
    // No other effect flies, and none of the rest take a look's color away.
    QLCPalette *mine = effect(m_doc, "throw.js"), *fire = effect(m_doc, "fire-spread.js");
    QVERIFY(QLCPalette::effectOwnsLook(mine));
    QVERIFY(!QLCPalette::effectOwnsLook(fire));
}

void Throw_Test::whereItIsThrownFrom()
{
    MonitorProperties *mp = m_doc->monitorProperties();
    StageTarget *to = target(m_doc, QVector3D(3, 1, 0), StageTarget::Kind::Person);
    StageTarget *witch = target(m_doc, QVector3D(-2, 0, 0), StageTarget::Kind::Person);
    StageTarget *staff = target(m_doc, QVector3D(0, 0, 0), StageTarget::Kind::Staff);
    StageTarget *candle = target(m_doc, QVector3D(1, 0, 0.9f), StageTarget::Kind::Candle);

    // A person: from their chest, to the chest of the one it is thrown at.
    Flight::Ends e = Flight::ends(mp, witch, to);
    QVERIFY(!e.above && e.aimed);
    QCOMPARE(e.from, mp->targetAimPoint(witch));
    QCOMPARE(e.to, mp->targetAimPoint(to));
    QVERIFY(e.to.z() > 1.0f && e.to.z() < 1.6f);

    // A staff: from its top, wherever its holder is. A candle: its flame.
    mp->setTargetHold(staff, 0, int(StageTarget::Hold::HeldBy), witch->id());
    e = Flight::ends(mp, staff, to);
    QVERIFY2(qAbs(e.from.z() - (staff->propLength() + 0.02f)) < 0.01f, qPrintable(say(e.from)));
    QVERIFY(std::hypot(e.from.x() - witch->position().x(), e.from.y() - witch->position().y()) < 0.8);
    e = Flight::ends(mp, candle, to);
    QVERIFY(qAbs(e.from.z() - (0.9f + candle->propLength())) < 0.01f);

    // Nobody, or somebody who is off stage: straight down onto it.
    for (StageTarget *who : { static_cast<StageTarget *>(nullptr), staff })
    {
        if (who == staff)
            mp->setTargetHold(staff, 0, int(StageTarget::Hold::OffStage));
        e = Flight::ends(mp, who, to);
        QVERIFY(e.above);
        QCOMPARE(e.from, e.to + QVector3D(0, 0, Flight::above()));
        QCOMPARE(Flight::between(e, Flight::Settings()).arcM, 0.0f);
    }
    // No Aim: centre stage.
    e = Flight::ends(mp, witch, nullptr);
    QVERIFY(!e.aimed);
    QCOMPARE(e.to, mp->stageCentre());
}

void Throw_Test::theSlowestLightSetsHowFastItCanGo()
{
    Truss *pipe = pipeAt(m_doc, 2);
    Fixture *head = spot(m_doc, pipe, 0, 0);
    Fixture *mirror = add(m_doc, "Mirror", { kPan, kTilt, kDim, kRed, kGreen, kBlue }, 20, 1, 200, QLCFixtureDef::Scanner);
    hang(m_doc, mirror, pipe, 0.5f);
    QVERIFY(MoveSpeed::degreesPerSecond(mirror) > MoveSpeed::degreesPerSecond(head));
    Flight::Ends e;
    e.from = QVector3D(-4, 0, 2);
    e.to = QVector3D(4, 0, 1);
    const Flight::Settings s;
    quint32 which = 0;
    const double both = Flight::slowestS(m_doc, { mirror->id(), head->id() }, e, s, &which);
    QCOMPARE(which, head->id());
    QVERIFY2(both >= Flight::leastS() && both < 2.0, qPrintable(QString::number(both)));
    QVERIFY(Flight::slowestS(m_doc, { mirror->id() }, e, s) <= both);
    // Right under the light it has to turn much faster than far from it.
    Flight::Ends downstage = e;
    downstage.from.setY(-12);
    downstage.to.setY(-12);
    QVERIFY(Flight::slowestS(m_doc, { head->id() }, downstage, s) <= both);
    QCOMPARE(Flight::slowestS(m_doc, {}, e, s), 0.0);
    // Over the roof, where a hung light can't point however slow it goes: that is said, not a long time.
    Flight::Ends roof;
    roof.from = QVector3D(-1, 2, 25);
    roof.to = QVector3D(1, 2, 25);
    QCOMPARE(Flight::slowestS(m_doc, { head->id() }, roof, s, &which), Flight::never());
    QCOMPARE(which, head->id());
}

/*****************************************************************************
 * How much of a light is on it
 *****************************************************************************/

void Throw_Test::aParAnswersInItsLightAndNotBesideIt()
{
    Fixture *p = par(m_doc, pipeAt(m_doc, 0), 0, 40);
    StageBeams stage(m_doc);
    settle(stage);
    LightCatch c(m_doc);
    c.setCells({ { p->id(), 0 } });
    // At any height in its light, not only a person's.
    for (float z : { 0.2f, 1.5f, 3.0f, 4.5f })
        QVERIFY2(levelOf(c.point(stage, QVector3D(0, 0, z), 0.6f)) > 0.99f, qPrintable(QString("%1 m up").arg(z)));
    QCOMPARE(c.point(stage, QVector3D(0, 0, 3), 0.6f).first().r, 1.0f);      // it has a place on the plot
    // Beside it: less, then nothing; over the light, nothing.
    const float part = levelOf(c.point(stage, QVector3D(0.8f, 0, 1.5f), 0.6f));
    QVERIFY2(part > 0.05f && part < 0.99f, qPrintable(QString::number(part)));
    QCOMPARE(levelOf(c.point(stage, QVector3D(3, 0, 1.5f), 0.6f)), 0.0f);
    QCOMPARE(levelOf(c.point(stage, QVector3D(0, 0, 8), 0.6f)), 0.0f);
    // A bigger ball reaches further.
    QVERIFY(levelOf(c.point(stage, QVector3D(0.8f, 0, 1.5f), 1.0f)) > part);
}

void Throw_Test::theStepsAnswerUnderItHoweverHighItIs()
{
    Fixture *bar = add(m_doc, "Step Bar", { kDim, kRed, kGreen, kBlue }, 40, 40, 4000);
    m_doc->monitorProperties()->setFixturePosition(bar->id(), 0, 0, QVector3D(-2000, 0, 0));
    QVERIFY(FloorFollow::isFloorLight(m_doc, bar->id()));
    StageBeams stage(m_doc);
    settle(stage);
    LightCatch c(m_doc);
    QVector<LightCatch::Cell> cells;
    for (int h = 0; h < 40; ++h)
        cells << LightCatch::Cell{ bar->id(), h };
    c.setCells(cells);
    const QVector<QPointF> at = FloorFollow::cellPoints(m_doc, bar->id());
    QVector<float> low;
    for (float z : { 0.5f, 2.75f })
    {
        const QVector<LightCatch::Caught> got = c.point(stage, QVector3D(1, float(at.first().y()), z), 0.6f);
        QVector<float> levels;
        for (int h = 0; h < 40; ++h)
        {
            const double d = qAbs(at.at(h).x() - 1.0);
            levels << levelOf(got, h);
            if (d < 0.5)
                QVERIFY2(levelOf(got, h) > 0.99f, qPrintable(QString("%1 m off: %2").arg(d).arg(levelOf(got, h))));
            if (d > 0.6 + FloorFollow::kDefaultRadiusM + 0.05)
                QCOMPARE(levelOf(got, h), 0.0f);
        }
        if (low.isEmpty())
            low = levels;
        QCOMPARE(levels, low);
    }
}

void Throw_Test::aBarInATrussAnswersAsTheHouseSeesIt()
{
    Truss *up = pipeAt(m_doc, 0);
    Fixture *bar = add(m_doc, "Truss Bar", { kDim, kRed, kGreen, kBlue }, 40, 40, 4000);
    hang(m_doc, bar, up, 0);
    FixtureRigProps rp = m_doc->monitorProperties()->fixtureRigProps(bar->id());
    rp.placement = FixtureRigProps::Inside;
    m_doc->monitorProperties()->setFixtureRigProps(bar->id(), rp);
    StageBeams stage(m_doc);
    settle(stage);
    LightCatch c(m_doc);
    QVector<LightCatch::Cell> cells;
    for (int h = 0; h < 40; ++h)
        cells << LightCatch::Cell{ bar->id(), h };
    c.setCells(cells);
    const QVector<QVector3D> at = RigHeads::headPositions(m_doc, bar->id());
    // A ball in front of one end of it, as high as it is: that end, however far downstage.
    for (float y : { 1.0f, 6.0f })
    {
        const QVector<LightCatch::Caught> got = c.point(stage, QVector3D(at.first().x(), y, at.first().z()), 0.6f);
        QVERIFY2(levelOf(got, 0) > 0.95f, qPrintable(QString::number(levelOf(got, 0))));
        QCOMPARE(levelOf(got, 39), 0.0f);
    }
    // One low over the deck passes under it, and one upstage is behind it.
    for (const QVector3D &where : { QVector3D(at.first().x(), 1, 0.5f), QVector3D(at.first().x(), -5, at.first().z()) })
        QCOMPARE(levelOf(c.point(stage, where, 0.6f), 0), 0.0f);
}

void Throw_Test::aDrapeStopsIt()
{
    Fixture *p = par(m_doc, pipeAt(m_doc, -0.4f), 0, 40);
    Scenery *drape = closedDrape(m_doc, 0);
    StageBeams stage(m_doc);
    LightCatch c(m_doc);
    c.setCells({ { p->id(), 0 } });
    settle(stage);
    QCOMPARE(levelOf(c.point(stage, QVector3D(0, 0.2f, 1.5f), 0.7f)), 0.0f);
    drape->setState(Scenery::Open);
    settle(stage);
    QVERIFY(levelOf(c.point(stage, QVector3D(0, 0.2f, 1.5f), 0.7f)) > 0.9f);
}

void Throw_Test::onlyLights()
{
    Truss *pipe = pipeAt(m_doc, 0);
    Fixture *s = spot(m_doc, pipe, 0, 0), *p = par(m_doc, pipe, 2, 40);
    Fixture *noDim = add(m_doc, "RGB only", { kRed, kGreen, kBlue }, 52);
    const QList<Fixture *> never{
        add(m_doc, "Hazer", { kDim }, 60, 1, 200, QLCFixtureDef::Hazer),
        add(m_doc, "Smoke", { kDim }, 61, 1, 200, QLCFixtureDef::Smoke),
        add(m_doc, "Laser", { kDim, kRed, kGreen, kBlue }, 62, 1, 200, QLCFixtureDef::Laser),
        add(m_doc, "Moving Laser", { kPan, kTilt, kDim, kRed, kGreen, kBlue }, 70, 1, 200, QLCFixtureDef::Laser),
        add(m_doc, "Relay", { kDim }, 80), add(m_doc, "Curtain", { kDim }, 81), add(m_doc, "Pyro", { kDim }, 82) };
    never.at(4)->setOutputRules(Fixture::Switch);
    never.at(5)->setBehaviourSetting(Fixture::MachineryBehaviour);
    never.at(6)->setBehaviourSetting(Fixture::HazardBurstBehaviour);
    Scene *sc = layer(m_doc, QList<Fixture *>{ s, p, noDim } + never, { thrown(m_doc, nullptr) });
    EffectInstance inst(m_doc, sc->id(), sc->palettes().first());
    int cols = 0, rows = 0;
    QSet<quint32> got;
    for (const EffectInstance::EffectCell &c : inst.effectiveCells(cols, rows))
        got.insert(c.fixtureId);
    QCOMPARE(got, QSet<quint32>({ s->id(), p->id(), noDim->id() }));
}

/*****************************************************************************
 * The effect
 *****************************************************************************/

void Throw_Test::fromIsReadAsItLeavesAndToAllTheWay()
{
    Toss t(m_doc);
    t.run(100);
    QCOMPARE(t.inst->ballNow().stage, int(Flight::WindUp));
    t.from->setPosition(QVector3D(-4, 1, 2));               // still in the hand
    t.run(200);
    QCOMPARE(t.inst->flightEnds().from, QVector3D(-4, 1, 2));
    t.run(100);
    QCOMPARE(t.inst->ballNow().stage, int(Flight::Flying));
    t.from->setPosition(QVector3D(0, 0, 0));                // out of it
    t.to->setPosition(QVector3D(2, 3, 1));
    t.run(100);
    QCOMPARE(t.inst->flightEnds().from, QVector3D(-4, 1, 2));
    QCOMPARE(t.inst->flightEnds().to, QVector3D(2, 3, 1));
    t.run(900);
    QCOMPARE(t.inst->ballNow().stage, int(Flight::Landed));
    QCOMPARE(t.inst->ballNow().at, QVector3D(2, 3, 1));
}

void Throw_Test::theParsComeUpInTurn()
{
    Toss t(m_doc);
    QVector<qint64> when(3, -1);
    QVector<float> most(3, 0.0f);
    for (int k = 0; k < 65; ++k)                            // to where it lands
    {
        t.run(20);
        for (int i = 0; i < 3; ++i)
        {
            const float now = over(*t.inst, t.pars.at(i), 0);
            if (now > most.at(i) + 0.001f)
            {
                most[i] = now;
                when[i] = t.ms;
            }
        }
        if (t.ms == 200)
            QCOMPARE(over(*t.inst, t.pars.at(1), 0), 0.0f);  // nothing near it yet: left alone
    }
    for (int i = 0; i < 3; ++i)
        QVERIFY2(most.at(i) > 0.99f, qPrintable(QString("par %1: %2").arg(i).arg(most.at(i))));
    QVERIFY2(when.at(0) <= 320 && qAbs(when.at(1) - 700) <= 140 && when.at(2) >= 1080,
             qPrintable(QString("%1 %2 %3 ms").arg(when.at(0)).arg(when.at(1)).arg(when.at(2))));
    // Gone from the first two, a Trail after it passed.
    QCOMPARE(over(*t.inst, t.pars.at(0), 0), 0.0f);
    QCOMPARE(over(*t.inst, t.pars.at(1), 0), 0.0f);
}

void Throw_Test::theLayersColorsAndDimmerAreTheBalls()
{
    /* Wherever they stand in the look: over the effect or under it, they are
       not painted on the lights (every light would be up before it came). */
    for (bool under : { false, true })
    {
        m_doc = new Doc(this);
        m_doc->setMode(Doc::Operate);
        QLCPalette *red = look(m_doc, QLCPalette::Color, QColor(255, 0, 0)),
                   *blue = look(m_doc, QLCPalette::Color, QColor(0, 0, 255)),
                   *half = look(m_doc, QLCPalette::Dimmer, 128);
        Toss t(m_doc, {}, {}, { red, blue, half });
        if (under)
        {
            const quint32 fx = t.fx->id();
            t.scene->removePalette(fx);
            for (QLCPalette *p : { red, blue, half })
                t.scene->removePalette(p->id());
            t.scene->addPalette(fx);
            for (QLCPalette *p : { red, blue, half })
                t.scene->addPalette(p->id());
        }
        for (QLCPalette *p : { red, blue, half })
            QVERIFY(QLCPalette::isEffectScoped(m_doc, t.scene->palettes(), p->id()));
        SteppedShow show(m_doc);
        t.scene->start(m_doc->masterTimer(), FunctionParent::master());
        show.wait(360);         // gathered (two frames on their way to the lights)
        QCOMPARE(frame(m_doc, t.pars.at(0)), QVector<int>({ 128, 255, 0, 0 }));     // The Light
        QCOMPARE(frame(m_doc, t.pars.at(1)), QVector<int>({ 0, 0, 0, 0 }));
        show.wait(1100);
        QCOMPARE(output(m_doc, t.pars.at(2), 1), 0);                                // The Landing
        QCOMPARE(output(m_doc, t.pars.at(2), 3), 255);
        const int up = output(m_doc, t.pars.at(2), 0);
        QVERIFY2(up > 40 && up <= 128, qPrintable(QString::number(up)));
        show.wait(1200);
        for (const Fixture *f : t.pars)
            QCOMPARE(output(m_doc, f, 0), 0);
    }
}

void Throw_Test::theRingRunsOutFromWhereItLands()
{
    /* Uplights 1, 2, 3 and 4 m from where it lands, off its way, and one 7 m off. */
    QList<Fixture *> ups;
    for (int k = 1; k <= 5; ++k)
    {
        Fixture *f = add(m_doc, QString("Up %1").arg(k), { kDim, kRed, kGreen, kBlue }, quint32(100 + 4 * k));
        m_doc->monitorProperties()->setFixturePosition(f->id(), 0, 0, QVector3D(3000, k < 5 ? 1000 * k : 7000, 0));
        ups << f;
    }
    Toss t(m_doc, {}, ups);
    t.run(1300);
    QVector<qint64> when(5, -1);
    QVector<float> most(5, 0.0f);
    for (int k = 0; k < 40; ++k)
    {
        t.run(20);
        for (int i = 0; i < 5; ++i)
            if (const float now = over(*t.inst, ups.at(i), 0); now > most.at(i) + 0.001f)
            {
                most[i] = now;
                when[i] = t.ms;
            }
    }
    for (int i = 1; i < 4; ++i)
    {
        QVERIFY2(when.at(i) > when.at(i - 1), qPrintable(QString("%1 m: %2, %3 m: %4").arg(i).arg(when.at(i - 1)).arg(i + 1).arg(when.at(i))));
        QVERIFY2(most.at(i) < most.at(i - 1) && most.at(i) > 0.3f, qPrintable(QString("%1 m: %2").arg(i + 1).arg(most.at(i))));
    }
    QCOMPARE(most.at(4), 0.0f);
}

void Throw_Test::eachWayItCanLand()
{
    for (int lands : { int(Flight::Bursts), int(Flight::Stays), int(Flight::GoesOut) })
    {
        m_doc = new Doc(this);
        Toss t(m_doc, { { "lands", double(lands) } });
        t.run(1300);
        QVERIFY(over(*t.inst, t.pars.at(2), 0) > 0.95f);
        t.run(400);
        const float then = over(*t.inst, t.pars.at(2), 0);
        if (lands == Flight::Stays)
            QVERIFY2(then > 0.99f, qPrintable(QString::number(then)));
        else if (lands == Flight::GoesOut)
            QCOMPARE(then, 0.0f);
        t.run(5000);
        QCOMPARE(over(*t.inst, t.pars.at(2), 0) > 0.99f, lands == Flight::Stays);
        QCOMPARE(t.inst->runDone(), lands != Flight::Stays);
        QCOMPARE(t.inst->endsByRuns(), lands != Flight::Stays);
        QCOMPARE(t.inst->dmxWrites().isEmpty(), lands != Flight::Stays);
        // Thrown again when its cue is.
        t.inst->sceneStarted();
        QVERIFY(!t.inst->runDone());
    }
}

void Throw_Test::theNumbersAreTheObjects()
{
    QList<QList<QVector<int>>> frames[2];
    for (int numbers = 0; numbers < 2; ++numbers)
    {
        m_doc = new Doc(this);
        Fixture *head = spot(m_doc, pipeAt(m_doc, 3), 0, 0);
        point(m_doc, head, QVector3D(-3, 0, 1.5f));
        Toss t(m_doc, { { "flicker", 60 } }, { head });
        answerInNumbers(*t.inst, numbers == 1);
        for (int k = 0; k < 120; ++k)
        {
            t.run(20);
            QList<QVector<int>> now;
            for (Fixture *f : t.pars + QList<Fixture *>{ head })
                now << written(*t.inst, f);
            frames[numbers] << now;
        }
    }
    QCOMPARE(frames[0], frames[1]);
}

/*****************************************************************************
 * In the runner, and in Blind
 *****************************************************************************/

void Throw_Test::aHeadIsDarkUntilItsBeamIsOnIt()
{
    m_doc->setMode(Doc::Operate);
    Fixture *head = spot(m_doc, pipeAt(m_doc, 3), 0, 0);
    // Lit, and pointing somewhere else, when it is thrown.
    Scene *before = moverLayer(m_doc, head, QVector3D(4, 5, 0));
    Toss t(m_doc, {}, { head });
    SteppedShow show(m_doc);
    StageBeams seen(m_doc);
    before->start(m_doc->masterTimer(), FunctionParent::master());
    auto step = [&]() {
        show.step();
        seen.begin(show.now());
        seen.beamsOf(head->id());
    };
    for (int k = 0; k < 50; ++k)
        step();
    QCOMPARE(output(m_doc, head, 2), 255);
    t.scene->start(m_doc->masterTimer(), FunctionParent::master());
    int litFlying = 0, darkFlying = 0, first = -1, lastPan = -1;
    for (int k = 0; k < 64; ++k)
    {
        step();
        EffectInstance *inst = m_doc->effectScriptRunner()->instanceForPalette(t.fx->id());
        if (inst == nullptr)
            continue;
        const QVector3D ball = inst->ballNow().at;
        const StageBeams::Beam &b = seen.beamsOf(head->id()).first();
        const float along = QVector3D::dotProduct(ball - b.origin, b.dir);
        const float apart = (ball - b.origin - b.dir * along).length();
        const bool lit = output(m_doc, head, 2) > 25;
        if (k > 1 && lit)       // (a frame behind the effect at most)
            QVERIFY2(apart < 1.6f, qPrintable(QString("lit %1 m off the ball, %2 ms in").arg(apart).arg(k * 20)));
        if (lit && first < 0 && k > 1)
            first = k;
        // The ball passes the seam of its pan on the way: it goes on past it.
        const int pan = output(m_doc, head, 0);
        if (lastPan >= 0)
            QVERIFY2(qAbs(pan - lastPan) < 20, qPrintable(QString("pan %1 to %2").arg(lastPan).arg(pan)));
        lastPan = inst->ballNow().stage == Flight::Flying ? pan : -1;
        if (inst->ballNow().stage == Flight::Flying)
            ++(output(m_doc, head, 2) > 200 ? litFlying : darkFlying);
    }
    QVERIFY2(first > 3, "it was lit before it could have turned");
    QVERIFY2(litFlying > 40 && darkFlying < 8, qPrintable(QString("%1 frames lit, %2 not").arg(litFlying).arg(darkFlying)));
    // Over: the light it had is back, where the layer's own Aim has it.
    for (int k = 0; k < 80; ++k)
        step();
    QCOMPARE(output(m_doc, head, 2), 255);
    QCOMPARE(output(m_doc, head, 0), aimed(m_doc, head, m_doc->monitorProperties()->targetAimPoint(t.to)).value(0));
}

void Throw_Test::leaveThemLeavesThem()
{
    Fixture *head = spot(m_doc, pipeAt(m_doc, 3), 0, 0);
    point(m_doc, head, QVector3D(0, 0, 1.5f));
    Toss t(m_doc, { { "movers", 1.0 } }, { head });
    for (int k = 0; k < 60; ++k)
    {
        t.run(20);
        QCOMPARE(written(*t.inst, head), QVector<int>(6, -1));
    }
}

void Throw_Test::aCueFadeDoesNotDimIt()
{
    m_doc->setMode(Doc::Operate);
    Toss t(m_doc);
    t.scene->setPaletteFade(t.fx->id(), Scene::FadeFollow, Scene::FadeFollow);
    t.scene->setFadeInSpeed(4000);
    t.scene->setFadeOutSpeed(1000);
    SteppedShow show(m_doc);
    t.scene->start(m_doc->masterTimer(), FunctionParent::master());
    show.wait(360);
    QCOMPARE(output(m_doc, t.pars.at(0), 0), 255);
    // Its fade out takes it down as any effect's.
    t.scene->stop(FunctionParent::master());
    show.wait(1200);
    for (const Fixture *f : t.pars)
        QCOMPARE(output(m_doc, f, 0), 0);
    QCOMPARE(m_doc->effectScriptRunner()->instanceForPalette(t.fx->id()), static_cast<EffectInstance *>(nullptr));
    // One of its own, set, is.
    t.scene->setPaletteFade(t.fx->id(), 4000, Scene::FadeFollow);
    t.scene->start(m_doc->masterTimer(), FunctionParent::master());
    show.wait(320);
    QVERIFY(output(m_doc, t.pars.at(0), 0) < 60);
}

void Throw_Test::aLitLightGoesOverAndComesBack()
{
    m_doc->setMode(Doc::Operate);
    Toss t(m_doc, { { "lands", double(Flight::GoesOut) } }, {}, { look(m_doc, QLCPalette::Color, QColor(255, 0, 0)) });
    Fixture *noDim = add(m_doc, "RGB only", { kRed, kGreen, kBlue }, 90);
    hang(m_doc, noDim, pipeAt(m_doc, 0), 0);
    t.scene->addFixture(noDim->id());
    // Under it: a blue at 100.
    Scene *under = new Scene(m_doc);
    m_doc->addFunction(under);
    for (const Fixture *f : t.pars)
    {
        under->setValue(f->id(), 0, 100);
        under->setValue(f->id(), 3, 255);
    }
    under->setValue(noDim->id(), 2, 100);
    SteppedShow show(m_doc);
    under->start(m_doc->masterTimer(), FunctionParent::master());
    show.step(5);
    const Fixture *mid = t.pars.at(1);
    QCOMPARE(frame(m_doc, mid), QVector<int>({ 100, 0, 0, 255 }));
    t.scene->start(m_doc->masterTimer(), FunctionParent::master());
    int least = 255, most = 0, jump = 0, red = 0, last = 100, lastNo = 0;
    for (int k = 0; k < 90; ++k)
    {
        show.step();
        const int d = output(m_doc, mid, 0), no = output(m_doc, noDim, 0);
        least = qMin(least, d);
        most = qMax(most, d);
        if (d > most - 1)
            red = output(m_doc, mid, 1);
        jump = qMax(jump, qMax(qAbs(d - last), qAbs(no - lastNo)));
        last = d;
        lastNo = no;
        // Never a hole on the way from one to the other.
        QVERIFY(output(m_doc, mid, 1) + output(m_doc, mid, 3) >= 200);
    }
    QCOMPARE(most, 255);
    QVERIFY(red > 250);
    QVERIFY2(least >= 98, qPrintable(QString("it dipped to %1").arg(least)));
    QVERIFY2(jump < 90, qPrintable(QString("a jump of %1").arg(jump)));
    QCOMPARE(frame(m_doc, mid), QVector<int>({ 100, 0, 0, 255 }));
    QCOMPARE(frame(m_doc, noDim), QVector<int>({ 0, 0, 100 }));
}

void Throw_Test::aBarWithOneDimmerIsDarkButForItsCells()
{
    m_doc->setMode(Doc::Operate);
    Fixture *bar = add(m_doc, "Step Bar", { kDim, kRed, kGreen, kBlue }, 100, 40, 4000);
    m_doc->monitorProperties()->setFixturePosition(bar->id(), 0, 0, QVector3D(-2000, 0, 0));
    Toss t(m_doc, { { "lands", double(Flight::GoesOut) } }, { bar }, { look(m_doc, QLCPalette::Color, QColor(255, 0, 0)) });
    Scene *under = new Scene(m_doc);
    m_doc->addFunction(under);
    under->setValue(bar->id(), 0, 255);
    for (int c = 0; c < 40; ++c)
        under->setValue(bar->id(), quint32(3 + 3 * c), 100);
    auto lit = [&](int channel) {
        QList<int> out;
        for (int c = 0; c < 40; ++c)
            if (output(m_doc, bar, channel + 3 * c) > 0)
                out << c;
        return out;
    };
    SteppedShow show(m_doc);
    // Dark under it: its dimmer comes up for the cells the ball is over, and the rest stay dark.
    t.scene->start(m_doc->masterTimer(), FunctionParent::master());
    show.wait(800);
    QCOMPARE(output(m_doc, bar, 0), 255);
    QList<int> red = lit(1);
    QVERIFY2(red.size() > 6 && red.size() < 30, qPrintable(QString::number(red.size())));
    QVERIFY(!red.contains(39));
    QVERIFY(lit(3).isEmpty());
    show.wait(1200);
    QCOMPARE(output(m_doc, bar, 0), 0);
    t.scene->stop(FunctionParent::master());
    show.wait(100);
    // Lit under it: it stays up, and the cells the ball is not over keep theirs.
    under->start(m_doc->masterTimer(), FunctionParent::master());
    show.wait(100);
    t.scene->start(m_doc->masterTimer(), FunctionParent::master());
    show.wait(800);
    QCOMPARE(output(m_doc, bar, 0), 255);
    QCOMPARE(lit(1), red);
    QCOMPARE(output(m_doc, bar, 3 + 3 * 39), 100);
    show.wait(1200);
    QVERIFY(lit(1).isEmpty());
    for (int c = 0; c < 40; ++c)
        QCOMPARE(output(m_doc, bar, 3 + 3 * c), 100);
    t.scene->stop(FunctionParent::master());
    under->stop(FunctionParent::master());
    show.wait(100);
    // Kept dark by its dimmer, with its cells blue: only the cells the ball is over light.
    Scene *down = new Scene(m_doc);
    m_doc->addFunction(down);
    down->setValue(bar->id(), 0, 0);
    for (int c = 0; c < 40; ++c)
        down->setValue(bar->id(), quint32(3 + 3 * c), 255);
    down->start(m_doc->masterTimer(), FunctionParent::master());
    show.wait(100);
    t.scene->start(m_doc->masterTimer(), FunctionParent::master());
    show.wait(800);
    QVERIFY(output(m_doc, bar, 0) > 200);
    QCOMPARE(lit(1), red);
    QVERIFY2(lit(3).isEmpty(), qPrintable(QString("%1 cells show the cue's blue").arg(lit(3).size())));
    show.wait(1200);
    QCOMPARE(output(m_doc, bar, 0), 0);
}

void Throw_Test::itIsOverByItselfAndStaysIsNot()
{
    m_doc->setMode(Doc::Operate);
    Toss t(m_doc);
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    QVERIFY(runner->hasOneShot(t.scene->id()));             // a hit is up for its run
    SteppedShow show(m_doc);
    const qint64 go = show.now();
    t.scene->start(m_doc->masterTimer(), FunctionParent::master());
    show.step(2);
    QCOMPARE(runner->oneShotState(t.scene->id()), 0);
    QVERIFY(show.until([&]() { return runner->oneShotState(t.scene->id()) == 1; }, 5000));
    const qint64 took = show.now() - go;                    // 0.3 + 1.0 + 0.6 + 0.2 s
    QVERIFY2(qAbs(took - 2100) <= 60, qPrintable(QString("%1 ms").arg(took)));

    t.scene->stop(FunctionParent::master());
    show.step(5);
    t.fx->setEffectParamValue(Flight::landsKey(), double(Flight::Stays));
    QVERIFY(!runner->hasOneShot(t.scene->id()));
    t.scene->start(m_doc->masterTimer(), FunctionParent::master());
    show.wait(8000);
    QCOMPARE(output(m_doc, t.pars.at(2), 0), 255);
    t.scene->stop(FunctionParent::master());
    show.step(5);
    QCOMPARE(output(m_doc, t.pars.at(2), 0), 0);
}

void Throw_Test::theCuesTimeIsWhenItLands()
{
    m_doc->setMode(Doc::Operate);
    Toss t(m_doc, { { "timedBy", 1.0 } });
    Chaser *cue = new Chaser(m_doc);
    m_doc->addFunction(cue);
    cue->setDurationMode(Chaser::Common);
    cue->setDuration(3000);
    cue->addStep(ChaserStep(t.scene->id()));
    SteppedShow show(m_doc);
    const qint64 go = show.now();
    cue->start(m_doc->masterTimer(), FunctionParent::master());
    // On its way until the very end of the cue, which is when it is down.
    double way = -1.0;
    while (show.now() - go < 2960)
    {
        show.step();
        const EffectInstance *inst = m_doc->effectScriptRunner()->instanceForPalette(t.fx->id());
        if (inst != nullptr)
        {
            QVERIFY(inst->ballNow().stage != Flight::Landed);
            way = inst->ballNow().way;
        }
    }
    QVERIFY2(way > 0.96, qPrintable(QString::number(way)));
    // With no cue's time it is the Flight Time: Toss without a chaser.
    Toss alone(m_doc = new Doc(this), { { "timedBy", 1.0 } });
    alone.run(1320);
    QCOMPARE(alone.inst->ballNow().stage, int(Flight::Landed));
}

void Throw_Test::nothingIsWorkedOutWithoutOne()
{
    m_doc->setMode(Doc::Operate);
    Fixture *head = spot(m_doc, pipeAt(m_doc, 3), 0, 0);
    Toss t(m_doc, {}, { head });
    Scene *on = moverLayer(m_doc, head, QVector3D(0, 0, 0));
    SteppedShow show(m_doc);
    on->start(m_doc->masterTimer(), FunctionParent::master());
    show.step(10);
    QCOMPARE(m_doc->effectScriptRunner()->beamsWorkedOut(), quint64(0));
    t.scene->start(m_doc->masterTimer(), FunctionParent::master());
    show.step(3);
    QVERIFY(m_doc->effectScriptRunner()->beamsWorkedOut() > 0);
}

void Throw_Test::blindReadsTheBlindLook()
{
    Fixture *head = spot(m_doc, pipeAt(m_doc, 3), 0, 0);
    Toss t(m_doc, { { "lands", double(Flight::Stays) } }, { head }, { look(m_doc, QLCPalette::Color, QColor(255, 0, 0)) });
    // The live stage has the par up; the blind look has a blue under it.
    lit(m_doc, head, 255, kWhite);
    QHash<quint32, QByteArray> blue{ { head->id(), QByteArray(6, '\0') } };
    for (const Fixture *f : t.pars)
    {
        QByteArray v(4, '\0');
        v[0] = char(100);
        v[3] = char(255);
        blue.insert(f->id(), v);
    }
    BlindEffects blind(m_doc);
    blind.setScenes({ t.scene->id() });
    QVERIFY(blind.wantsBeams());
    QHash<quint32, QByteArray> got = blind.apply(blue);
    auto on = [&got](const Fixture *f, int c) { return int(uchar(got.value(f->id()).at(c))); };
    QCOMPARE(on(t.pars.at(1), 0), 100);
    int most = 0;
    for (int k = 0; k < 200; ++k)
    {
        blind.advance(20);
        got = blind.apply(blue);
        most = qMax(most, on(t.pars.at(1), 0));
        if (on(t.pars.at(1), 0) == 100)
            QCOMPARE(on(t.pars.at(1), 3), 255);
    }
    QVERIFY2(most > 240, qPrintable(QString::number(most)));
    QCOMPARE(on(t.pars.at(1), 0), 100);                     // it has passed
    QCOMPARE(on(t.pars.at(2), 0), 255);                     // it is there, and so is the beam
    QCOMPARE(on(t.pars.at(2), 1), 255);
    QVERIFY2(on(head, 2) > 240, qPrintable(QString::number(on(head, 2))));
}

QTEST_MAIN(Throw_Test)
