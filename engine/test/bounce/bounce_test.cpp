/*
  Q Light Controller Plus - Unit test
  bounce_test.cpp

  The Bounce effect (docs/design/BOUNCE.md): one beam, passed from light to
  light -- which light can pass it to which and the way round them all
  (BounceRoute), and what the effect makes of that.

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

#include "bounce_test.h"
#include "../common/steppedshow.h"
#include "effectscriptrunner.h"
#include "inputoutputmap.h"
#include "mastertimer.h"
#include "universe.h"
#include "doc.h"
#include "monitorproperties.h"
#include "effectinstance.h"
#include "qlcfixturedefcache.h"
#include "qlcfixturemode.h"
#include "qlcfixturehead.h"
#include "qlccapability.h"
#include "qlcfixturedef.h"
#include "effectscript.h"
#include "blindeffects.h"
#include "bounceroute.h"
#include "effectruns.h"
#include "nolightzone.h"
#include "stagetarget.h"
#include "qlcpalette.h"
#include "qlcchannel.h"
#include "stagebeams.h"
#include "aimsolver.h"
#include "scenery.h"
#include "fixture.h"
#include "scene.h"
#include "truss.h"

namespace
{
const QString kScripts = QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/";

struct Ch
{
    const char *name;
    QLCChannel::Group group;
    QLCChannel::PrimaryColour colour = QLCChannel::NoColour;
};

const Ch kPan{ "Pan", QLCChannel::Pan }, kTilt{ "Tilt", QLCChannel::Tilt };
const Ch kDim{ "Dimmer", QLCChannel::Intensity };
const Ch kRed{ "Red", QLCChannel::Intensity, QLCChannel::Red };
const Ch kGreen{ "Green", QLCChannel::Intensity, QLCChannel::Green };
const Ch kBlue{ "Blue", QLCChannel::Intensity, QLCChannel::Blue };
const QList<Ch> kSpot{ kPan, kTilt, kDim, kRed, kGreen, kBlue };

/* A fixture of @p chans on universe 1; with @p arms, that many heads of them
   (a bar whose arms each point on their own), a metre wide. */
Fixture *add(Doc *doc, const QString &model, const QList<Ch> &chans, quint32 address, int arms = 0,
             QLCFixtureDef::FixtureType type = QLCFixtureDef::MovingHead, double lens = 4)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test");
    def->setModel(model);
    def->setType(type);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("std");
    quint32 at = 0;
    for (int a = 0; a < qMax(1, arms); ++a)
    {
        QLCFixtureHead head;
        for (const Ch &c : chans)
        {
            QLCChannel *ch = new QLCChannel();
            ch->setName(QString("%1 %2").arg(c.name).arg(a + 1));
            ch->setGroup(c.group);
            ch->setColour(c.colour);
            ch->setControlByte(QLCChannel::MSB);
            def->addChannel(ch);
            mode->insertChannel(ch, at);
            head.addChannel(at++);
        }
        if (arms > 0)
            mode->insertHead(-1, head);
    }
    QLCPhysical ph;
    ph.setWidth(arms > 0 ? 1000 : 200);
    ph.setHeight(200);
    ph.setDepth(200);
    ph.setFocusPanMax(540);
    ph.setFocusTiltMax(270);
    ph.setLensDegreesMin(lens);
    ph.setLensDegreesMax(lens);
    if (arms > 0)
        ph.setLayoutSize(QSize(arms, 1));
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

/* A pipe @p z metres up, across the stage at @p y (metres, downstage positive). */
Truss *pipeAt(Doc *doc, float y, float z = 5.0f)
{
    Truss *pipe = doc->monitorProperties()->addTruss();
    pipe->setType(Truss::Horizontal);
    pipe->setOrigin(QVector3D(-4.0f, y, z));
    pipe->setDirection(QPointF(1.0, 0.0));
    pipe->setLength(8.0f);
    return pipe;
}

void hang(Doc *doc, Fixture *f, Truss *pipe, float x)
{
    FixtureRigProps rp;
    rp.trussId = pipe->id();
    rp.trussOffset = x + 4.0f;
    rp.mountingType = Truss::TopHung;
    doc->monitorProperties()->setFixtureRigProps(f->id(), rp);
    doc->monitorProperties()->setFixturePosition(f->id(), 0, 0, QVector3D());
}

/* Standing on the floor at @p x, @p y (metres). */
void stand(Doc *doc, Fixture *f, float x, float y)
{
    FixtureRigProps rp;
    rp.mountingType = Truss::FloorMounted;
    doc->monitorProperties()->setFixtureRigProps(f->id(), rp);
    doc->monitorProperties()->setFixturePosition(f->id(), 0, 0, QVector3D(x * 1000.0f, y * 1000.0f, 0.2f));
}

/* A stage whose front is @p front metres down (the audience is past it). */
void stageOf(Doc *doc, float front)
{
    MonitorProperties *mp = doc->monitorProperties();
    mp->setGridUnits(MonitorProperties::Meters);
    mp->setGridSize(QVector3D(12, 6, front));
}

/* Four spots hung upstage and four on the floor in front of them: every one
   on the floor and every one hung can pass it to each other. */
struct Rig
{
    Doc *doc;
    QList<Fixture *> spots;
    explicit Rig(Doc *d)
        : doc(d)
    {
        stageOf(doc, 10.0f);
        Truss *pipe = pipeAt(doc, 2);
        const float hung[] = { -3.0f, -1.0f, 1.1f, 3.2f }, floor[] = { -3.4f, -1.3f, 0.9f, 3.0f };
        for (int i = 0; i < 4; ++i)
        {
            Fixture *f = add(doc, QString("Hung %1").arg(i + 1), kSpot, quint32(i * 10));
            hang(doc, f, pipe, hung[i]);
            spots << f;
        }
        for (int i = 0; i < 4; ++i)
        {
            Fixture *f = add(doc, QString("Floor %1").arg(i + 1), kSpot, quint32(40 + i * 10));
            stand(doc, f, floor[i], 5.0f + 0.3f * float(i));
            spots << f;
        }
    }
    QList<quint32> ids() const
    {
        QList<quint32> out;
        for (Fixture *f : spots)
            out << f->id();
        return out;
    }
    QVector<GroupHead> heads() const { return BounceRoute::headsOf(doc, ids()); }
};

QLCPalette *effect(Doc *doc, const QMap<QString, double> &params = {})
{
    QLCPalette *p = new QLCPalette(QLCPalette::Effect, doc);
    p->setName("Bounce");
    p->setScriptPath(kScripts + "bounce.js");
    p->setEffectParamValue(EffectRuns::runsKey(), 0);        // Loop
    p->setEffectParamValue("timing", 1);                     // free: the stepped clock's
    for (auto it = params.constBegin(); it != params.constEnd(); ++it)
        p->setEffectParamValue(it.key(), it.value());
    doc->addPalette(p);
    return p;
}

QLCPalette *look(Doc *doc, QLCPalette::PaletteType type, const QVariant &value)
{
    QLCPalette *p = new QLCPalette(type, doc);
    p->setValue(value);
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

Scenery *drape(Doc *doc, float y, int state)
{
    Scenery *d = doc->monitorProperties()->addScenery();
    d->setKind(Scenery::MainDrape);
    d->setName("Main drape");
    d->setOriginX(0.0f);
    d->setOriginY(y);
    d->setWidth(14.0f);
    d->setHeight(8.0f);
    d->setOpeningWidth(14.0f);
    d->setState(state);
    return d;
}

/* The layer played off the stage, 20 ms at a time: what it writes goes to the
   output, and the beams are read from there, with heads @p slower times
   slower than the app expects. */
struct Played
{
    /* A light that is up: its place in the rig, that of the light it is on,
       how bright and in what colour. */
    struct Up
    {
        int from = -1, on = -1;
        float level = 0.0f, r = 0.0f, g = 0.0f, b = 0.0f;
        double off = 0.0;           // (degrees off it)
    };
    Doc *doc;
    QList<Fixture *> spots;
    std::unique_ptr<EffectInstance> inst;
    std::unique_ptr<StageBeams> stage;
    BounceRoute route;
    double slower;
    qint64 ms = 0;

    Played(const Rig &rig, Scene *scene, QLCPalette *fx, double howSlow = 1.0)
        : doc(rig.doc), spots(rig.spots), route(rig.doc), slower(howSlow)
    {
        inst.reset(new EffectInstance(doc, scene->id(), fx->id()));
        stage.reset(new StageBeams(doc));
        inst->setStageBeams(stage.get());
        inst->setOffStageClock(0);
        QHash<QString, double> params;
        const QMap<QString, double> set = fx->effectParamValues();
        for (auto it = set.constBegin(); it != set.constEnd(); ++it)
            params.insert(it.key(), it.value());
        route.work(rig.heads(), BounceRoute::settingsFrom(params, fx->id()));
        // What the layer gives them under it: up at 200, in red.
        for (const Fixture *f : spots)
            for (auto [ch, v] : { std::pair(2, 200), std::pair(3, 255), std::pair(4, 0), std::pair(5, 0) })
                put(f, ch, v);
    }

    QVector<Up> tick()
    {
        ms += 20;
        stage->begin(qint64(double(ms) / slower));
        inst->setOffStageClock(ms);
        inst->runTick();
        /* As the runner lays it on the look: a share of what is there. */
        for (const EffectInstance::DmxWrite &w : EffectScriptRunner::composeWrites(inst->dmxWrites()))
        {
            const Fixture *f = doc->fixture(w.fixtureId);
            put(f, int(w.channel), w.value);
        }
        return up();
    }

    QVector<Up> up()
    {
        QVector<Up> out;
        for (int i = 0; i < spots.size(); ++i)
            for (const StageBeams::Beam &b : stage->beamsOf(spots.at(i)->id()))
            {
                Up u;
                StageBeams::light(spots.at(i), sent(spots.at(i)), b.head, u.level, u.r, u.g, u.b);
                if (u.level <= 0.005f)
                    continue;
                u.from = i;
                u.off = 180.0;
                for (int j = 0; j < spots.size(); ++j)
                {
                    if (j == i)
                        continue;
                    const double off = angle(b.dir, route.at(j) - route.at(i));
                    if (off < u.off)
                    {
                        u.off = off;
                        u.on = j;
                    }
                }
                out << u;
            }
        return out;
    }

    void put(const Fixture *f, int ch, int v)
    {
        doc->inputOutputMap()->universe(0)->write(int(f->address()) + ch, uchar(v), true);
    }

    QByteArray sent(const Fixture *f) const
    {
        return doc->inputOutputMap()->universe(0)->postGMValues()->mid(int(f->address()), int(f->channels()));
    }

    static double angle(const QVector3D &a, const QVector3D &b)
    {
        return double(qRadiansToDegrees(std::acos(qBound(-1.0f, QVector3D::dotProduct(a.normalized(), b.normalized()), 1.0f))));
    }
};
}

void Bounce_Test::init()
{
    m_doc = new Doc(this);
}

void Bounce_Test::cleanup()
{
    /* Not deleted: as LightCatch_Test, one Doc a test. */
    m_doc = nullptr;
}

/*****************************************************************************
 * The way round
 *****************************************************************************/

void Bounce_Test::whichLightsPassItOn()
{
    Fixture *spot = add(m_doc, "Spot", kSpot, 0), *bar = add(m_doc, "Bar", kSpot, 20, 2);
    Fixture *par = add(m_doc, "Par", { kDim, kRed, kGreen, kBlue }, 40, 0, QLCFixtureDef::ColorChanger);
    Fixture *laser = add(m_doc, "Laser", kSpot, 60, 0, QLCFixtureDef::Laser);
    Fixture *hazer = add(m_doc, "Hazer", kSpot, 80, 0, QLCFixtureDef::Hazer);
    // A flame jet that swings, and a moving light with nothing to light with.
    Fixture *flame = add(m_doc, "Flame", kSpot, 100, 0, QLCFixtureDef::Effect);
    flame->setBehaviourSetting(Fixture::HazardBurstBehaviour);
    Fixture *frame = add(m_doc, "Pan and tilt head", { kPan, kTilt }, 120);

    QVERIFY(BounceRoute::passes(spot));
    QVERIFY(BounceRoute::passes(bar));
    for (const Fixture *f : { par, laser, hazer, flame, frame })
        QVERIFY2(!BounceRoute::passes(f), qPrintable(f->name()));
    QVERIFY(!BounceRoute::passes(nullptr));

    // One a light, one an arm of a light whose arms point on their own.
    const QVector<GroupHead> heads = BounceRoute::headsOf(
        m_doc, { par->id(), spot->id(), laser->id(), bar->id(), 99999 });
    QCOMPARE(heads, QVector<GroupHead>({ GroupHead(spot->id(), -1), GroupHead(bar->id(), 0), GroupHead(bar->id(), 1) }));

    // And on a layer the effect drives those, whatever else is on it.
    Scene *s = layer(m_doc, { par, laser, spot, hazer, flame }, { look(m_doc, QLCPalette::Dimmer, 200) });
    QLCPalette *fx = effect(m_doc);
    s->addPalette(fx->id());
    stageOf(m_doc, 10);
    stand(m_doc, spot, 0, 3);
    for (Fixture *f : { par, laser, hazer, flame })
        stand(m_doc, f, 2, 3);
    EffectInstance inst(m_doc, s->id(), fx->id());
    inst.setOffStageClock(0);
    inst.runTick();
    for (const EffectInstance::DmxWrite &w : inst.dmxWrites())
        QCOMPARE(w.fixtureId, spot->id());
}

void Bounce_Test::eachLightShinesOnTheNext()
{
    Rig rig(m_doc);
    BounceRoute route(m_doc);
    const QVector<GroupHead> heads = rig.heads();
    QVERIFY(route.work(heads, BounceRoute::Settings()));
    QCOMPARE(route.round(), 8);
    const QVector<BounceRoute::Turn> &turns = route.turns();
    QVERIFY(turns.size() > 8 && turns.size() % 8 == 0);
    const BeamOcclusion::ModelPtr sight = m_doc->monitorProperties()->occlusionModel(m_doc);
    for (int k = 0; k < turns.size(); ++k)
    {
        const int from = turns.at(k).light, to = turns.at((k + 1) % turns.size()).light;
        const QString leg = QString("bounce %1: %2 to %3").arg(k).arg(from).arg(to);
        QVERIFY2(route.mayPass(from, to), qPrintable(leg));
        AimSolver::Solution way;
        QVERIFY2(AimSolver::reach(m_doc, heads.at(from), route.at(to), way) && way.reachable(), qPrintable(leg));
        QVERIFY(sight.isNull() || !sight->segment(route.at(from), route.at(to),
                                                  BeamOcclusion::ownMounts(m_doc->monitorProperties(), heads.at(from).fxi)
                                                  + BeamOcclusion::ownMounts(m_doc->monitorProperties(), heads.at(to).fxi)).blocked);
    }
    // Every light once a round.
    for (int r = 0; r < turns.size() / 8; ++r)
    {
        QSet<int> seen;
        for (int k = 0; k < 8; ++k)
            seen << turns.at(r * 8 + k).light;
        QCOMPARE(int(seen.size()), 8);
    }
}

void Bounce_Test::aDrapeInBetweenStopsIt()
{
    Rig rig(m_doc);
    Scenery *curtain = drape(m_doc, 3.5f, Scenery::Closed);
    BounceRoute route(m_doc);
    route.work(rig.heads(), BounceRoute::Settings());
    for (int hung = 0; hung < 4; ++hung)
        for (int floor = 4; floor < 8; ++floor)
            QVERIFY(!route.mayPass(hung, floor) && !route.mayPass(floor, hung));
    QVERIFY(route.mayPass(0, 2));
    QCOMPARE(route.round(), 4);                     // one side of it
    curtain->setState(Scenery::Open);
    BounceRoute open(m_doc);
    open.work(rig.heads(), BounceRoute::Settings());
    QCOMPARE(open.round(), 8);
}

void Bounce_Test::neverOnTheAudience()
{
    stageOf(m_doc, 10);
    Fixture *up = add(m_doc, "Upstage", kSpot, 0), *down = add(m_doc, "Downstage", kSpot, 10),
            *high = add(m_doc, "High", kSpot, 20);
    // Two metres up both: past the one downstage, the beam is in people's eyes.
    hang(m_doc, up, pipeAt(m_doc, 2, 2.0f), 0);
    hang(m_doc, down, pipeAt(m_doc, 9, 2.0f), 0.5f);
    // From under it, up over their heads.
    hang(m_doc, high, pipeAt(m_doc, 9, 7.0f), 0);
    const QVector<GroupHead> heads = BounceRoute::headsOf(m_doc, { up->id(), down->id(), high->id() });
    BounceRoute route(m_doc);
    BounceRoute::Settings settings;
    route.work(heads, settings);
    QVERIFY(!route.mayPass(0, 1));
    QVERIFY(route.mayPass(1, 0));
    QVERIFY(route.mayPass(0, 2));
    settings.intoHouse = true;
    route.work(heads, settings);
    QVERIFY(route.mayPass(0, 1));

    /* From above, onto one standing a metre from the front: a spot stays on
       the stage, the far side of a wash's beam is on the front row. */
    Fixture *spot = add(m_doc, "Spot", kSpot, 30), *floor = add(m_doc, "Floor", kSpot, 50),
            *wash = add(m_doc, "Wash", kSpot, 40, 0, QLCFixtureDef::MovingHead, 45);
    Truss *over = pipeAt(m_doc, 6);
    hang(m_doc, spot, over, -1);
    hang(m_doc, wash, over, 1);
    stand(m_doc, floor, 0, 9);
    settings.intoHouse = false;
    route.work(BounceRoute::headsOf(m_doc, { spot->id(), wash->id(), floor->id() }), settings);
    QVERIFY(route.mayPass(0, 2));
    QVERIFY(!route.mayPass(1, 2));
}

void Bounce_Test::aPlaceThatStaysDarkStaysDark()
{
    Rig rig(m_doc);
    BounceRoute route(m_doc);
    BounceRoute::Settings settings;
    settings.intoHouse = true;
    route.work(rig.heads(), settings);
    QVERIFY(route.mayPass(4, 7));                   // along the floor
    MonitorProperties *mp = m_doc->monitorProperties();
    NoLightZone z = mp->noLightZone(mp->addNoLightZone(-0.5f, 5.0f));
    z.width = 1.0f;
    z.depth = 1.5f;
    z.height = 1.0f;
    mp->setNoLightZone(z);
    QVERIFY(route.work(rig.heads(), settings));
    QVERIFY(!route.mayPass(4, 7));
    QVERIFY(!route.mayPass(7, 4));
    QVERIFY(route.mayPass(0, 3));                   // over it
}

void Bounce_Test::aLightLeftOutSaysWhy()
{
    Rig rig(m_doc);
    Fixture *nowhere = add(m_doc, "Not placed", kSpot, 100), *tower = add(m_doc, "Front tower", kSpot, 110);
    // In the house: its own beam goes to the stage, but one on it comes down on the seats.
    hang(m_doc, tower, pipeAt(m_doc, 14, 3.0f), 0);
    QList<quint32> ids = rig.ids();
    ids << nowhere->id() << tower->id();
    BounceRoute route(m_doc);
    route.work(BounceRoute::headsOf(m_doc, ids), BounceRoute::Settings());
    QCOMPARE(route.round(), 8);
    for (int i = 0; i < 8; ++i)
        QCOMPARE(int(route.why(i)), int(BounceRoute::HasTurn));
    QCOMPARE(int(route.why(8)), int(BounceRoute::NotOnPlot));
    QCOMPARE(int(route.why(9)), int(BounceRoute::NoWay));
    QVERIFY(route.mayPass(9, 0));
    QVERIFY(!route.mayPass(0, 9));

    // One light has nobody to pass it to.
    BounceRoute alone(m_doc);
    alone.work(BounceRoute::headsOf(m_doc, { rig.spots.first()->id() }), BounceRoute::Settings());
    QCOMPARE(alone.round(), 0);
    QVERIFY(alone.turns().isEmpty());
    QCOMPARE(alone.quickestMs(), 0.0);
}

void Bounce_Test::twoArmsPassNothingToEachOther()
{
    stageOf(m_doc, 10);
    Fixture *bar = add(m_doc, "Bar", kSpot, 0, 2), *a = add(m_doc, "A", kSpot, 20), *b = add(m_doc, "B", kSpot, 30);
    Truss *pipe = pipeAt(m_doc, 2);
    hang(m_doc, bar, pipe, 0);
    hang(m_doc, a, pipe, 3);
    stand(m_doc, b, -1, 5);
    BounceRoute route(m_doc);
    route.work(BounceRoute::headsOf(m_doc, { bar->id(), a->id(), b->id() }), BounceRoute::Settings());
    QVERIFY(!route.mayPass(0, 1));
    QVERIFY(!route.mayPass(1, 0));
    QVERIFY(route.mayPass(0, 2) && route.mayPass(1, 3));
    QCOMPARE(route.round(), 4);                     // each arm has its own turn
    QVERIFY(route.at(0) != route.at(1));
}

void Bounce_Test::theSameWayEveryTime()
{
    Rig rig(m_doc);
    auto way = [this, &rig](const BounceRoute::Settings &s) {
        BounceRoute r(m_doc);
        r.work(rig.heads(), s);
        QVector<int> out;
        for (const BounceRoute::Turn &t : r.turns())
            out << t.light;
        return out;
    };
    BounceRoute::Settings one, two;
    two.seed = 2;
    const QVector<int> first = way(one);
    QCOMPARE(way(one), first);
    QVERIFY(way(two) != first);
    QVERIFY(first.mid(0, 8) != first.mid(8, 8));    // another way each round
    one.newEachRound = false;
    QCOMPARE(int(way(one).size()), 8);              // or the one round

    // Two effects go two ways; Pattern picks one of a hundred.
    QCOMPARE(BounceRoute::settingsFrom({}, 7).seed, BounceRoute::settingsFrom({ { "pattern", 0.0 } }, 7).seed);
    QVERIFY(BounceRoute::settingsFrom({}, 7) != BounceRoute::settingsFrom({}, 8));
    QVERIFY(BounceRoute::settingsFrom({ { "pattern", 3.0 } }, 7) == BounceRoute::settingsFrom({ { "pattern", 3.0 } }, 8));
}

void Bounce_Test::everyHeadHasTimeToTurn()
{
    Rig rig(m_doc);
    BounceRoute route(m_doc);
    BounceRoute::Settings settings;
    route.work(rig.heads(), settings);
    const QVector<BounceRoute::Turn> &turns = route.turns();
    int least = 1000;
    for (int k = 0; k < turns.size(); ++k)
    {
        // Its rest is what it says: bounces since its last turn.
        int back = 1;
        while (turns.at((k - back + turns.size()) % turns.size()).light != turns.at(k).light)
            ++back;
        QCOMPARE(turns.at(k).rest, back);
        least = qMin(least, back);
        // What its head has to do: from the way it pointed then.
        const int last = (k - back + turns.size()) % turns.size();
        const double deg = Played::angle(route.at(turns.at((last + 1) % turns.size()).light) - route.at(turns.at(k).light),
                                         route.at(turns.at((k + 1) % turns.size()).light) - route.at(turns.at(k).light));
        // (450 degrees a second, and pan and tilt run together.)
        QVERIFY2(turns.at(k).travelMs * 0.45 * std::sqrt(2.0) > deg - 0.5,
                 qPrintable(QString("bounce %1: %2 ms for %3 degrees").arg(k).arg(turns.at(k).travelMs).arg(deg)));
    }
    QVERIFY2(least >= 4, qPrintable(QString("a light has %1 bounces to turn in").arg(least)));
    QVERIFY2(route.quickestMs() > 10.0 && route.quickestMs() < 300.0, qPrintable(QString::number(route.quickestMs())));
    QVERIFY(route.quickestMs(3) > route.quickestMs(1));

    // Always the same way: no head ever moves.
    settings.newEachRound = false;
    route.work(rig.heads(), settings);
    QCOMPARE(route.quickestMs(), 0.0);
    for (const BounceRoute::Turn &t : route.turns())
        QCOMPARE(t.travelMs, 0.0);
}

void Bounce_Test::aCurtainThatOpensLeavesTheWayAlone()
{
    Rig rig(m_doc);
    // Upstage of them all: in nobody's way, open or closed.
    Scenery *back = drape(m_doc, 0.5f, Scenery::Closed);
    BounceRoute route(m_doc);
    const QVector<GroupHead> heads = rig.heads();
    const BounceRoute::Settings settings;
    QVERIFY(route.work(heads, settings));
    QVERIFY(!route.work(heads, settings));
    back->setState(Scenery::Open);
    QVERIFY(!route.work(heads, settings));
    QCOMPARE(route.workedOut(), quint64(1));

    // One that comes down between them does stop it.
    Scenery *front = drape(m_doc, 3.5f, Scenery::Closed);
    QVERIFY(route.work(heads, settings));
    QCOMPARE(route.round(), 4);
    // It opens: the four go on, then, once it stands still, all eight.
    front->setState(Scenery::Open);
    QVERIFY(!route.work(heads, settings));
    QCOMPARE(route.round(), 4);
    QVERIFY(route.work(heads, settings));
    QCOMPARE(route.round(), 8);
    QVERIFY(!route.work(heads, settings));

    // A light moved on the plot is another way.
    stand(m_doc, rig.spots.last(), 2.0f, 6.5f);
    QVERIFY(route.work(heads, settings));
}

/*****************************************************************************
 * The effect
 *****************************************************************************/

/* The script on its own: four lights in a round, the beat clock by hand.
   Which light is up, -1 none. */
void Bounce_Test::aBounceABeat()
{
    EffectScript es;
    QVERIFY(es.load(kScripts + "bounce.js"));
    QVERIFY(es.wantsBounce() && es.sharesLevel() && !es.wantsCaught());
    QJSEngine *eng = es.engine();
    QJSValue fixtures = eng->evaluate("[0,1,2,3].map(function(i) { return { id: i, head: 0, heads: 1, hasDimmer: true, hasRGB: true }; })");
    QJSValue bounce = eng->evaluate("({ built: 1, of: [0,1,2,3], has: [true,true,true,true], turn: [0,1,2,3], "
                                    "travel: [0,0,0,0], at: [0,0,5, 3,0,5, 3,3,5, 0,3,5] })");
    auto play = [&](QJSValue &state, double beatPos, int division, double bpm = 120.0) {
        QJSValue inputs = eng->newObject(), params = eng->newObject(), palettes = eng->newObject();
        inputs.setProperty("_bounce", bounce);
        inputs.setProperty("_beatPos", beatPos);
        inputs.setProperty("_bpm", bpm);
        inputs.setProperty("_time", beatPos / 2.0);
        inputs.setProperty("_dt", 0.02);
        for (const EffectScript::ParamDef &d : es.paramDefs())
            params.setProperty(d.name, double(d.defaultValue));
        params.setProperty("division", division);
        params.setProperty("fade", 0);
        const QJSValue r = es.callTick(fixtures, inputs, palettes, params, state, eng->newObject());
        int up = -1, lit = 0;
        for (int i = 0; i < 4; ++i)
            if (r.property(uint(i)).property("dimmer").toNumber() > 0.0)
            {
                up = i;
                ++lit;
            }
        return lit > 1 ? 100 + lit : up;
    };
    auto run = [&](int division, const QList<double> &beats) {
        QJSValue state = es.newState();
        QString out;
        for (double b : beats)
            out += QString::number(play(state, b, division));
        return out;
    };
    // It opens on its first light wherever the beat is, and moves on the beat.
    QCOMPARE(run(2, { 17.4, 17.9, 18.0, 18.5, 19.0, 20.1, 21.0, 22.0 }), QString("00112301"));
    QCOMPARE(run(3, { 8.0, 8.4, 8.5, 9.0, 9.5, 10.0 }), QString("001230"));         // twice a beat
    QCOMPARE(run(0, { 8.0, 9.0, 11.9, 12.0, 15.0, 16.0 }), QString("000112"));      // every bar
    // A clock put somewhere else (a tap, another song) is one bounce, not a jump.
    QCOMPARE(run(2, { 8.0, 9.0, 40.0, 41.0, 3.0, 4.0 }), QString("012301"));
}

void Bounce_Test::oneBeamFromLightToLight()
{
    Rig rig(m_doc);
    QLCPalette *fx = effect(m_doc, { { "speed", 2.0 }, { "fade", 0.0 } });
    Scene *s = layer(m_doc, rig.spots, { look(m_doc, QLCPalette::Color, QColor(255, 0, 0)),
                                         look(m_doc, QLCPalette::Dimmer, 200), fx });
    Played play(rig, s, fx);
    QCOMPARE(play.route.round(), 8);
    // Half a second each, in the order of the route: past its first round.
    QList<int> order;
    int dark = 0, last = -1;
    for (int k = 0; k < 10 * 50; ++k)
    {
        const QVector<Played::Up> up = play.tick();
        QVERIFY2(up.size() <= 1, qPrintable(QString("%1 beams at once").arg(up.size())));
        if (up.isEmpty())
        {
            ++dark;
            continue;
        }
        QVERIFY2(up.first().off < 2.1, qPrintable(QString("%1 is %2 degrees off %3").arg(up.first().from)
                                                  .arg(up.first().off).arg(up.first().on)));
        if (up.first().from != last)
        {
            // It shone on the one that has it now.
            last = up.first().from;
            order << last;
        }
    }
    QVERIFY2(dark < 25, qPrintable(QString("dark for %1 of 500 ticks").arg(dark)));
    QVERIFY(order.size() >= 19);
    for (int k = 0; k < order.size(); ++k)
        QCOMPARE(order.at(k), play.route.turns().at(k).light);
}

void Bounce_Test::darkUntilItsBeamIsThere()
{
    /* Heads twelve times as slow as the app has them, at four a second: a
       light that is late stays dark, and nothing is ever seen on its way. */
    Rig rig(m_doc);
    QLCPalette *fx = effect(m_doc, { { "speed", 4.0 }, { "fade", 0.0 } });
    Scene *s = layer(m_doc, rig.spots, { look(m_doc, QLCPalette::Dimmer, 200), fx });
    Played play(rig, s, fx, 12.0);
    int lit = 0;
    for (int k = 0; k < 10 * 50; ++k)
        for (const Played::Up &u : play.tick())
        {
            ++lit;
            QVERIFY2(u.off < 2.6, qPrintable(QString("%1 is up %2 degrees off anything").arg(u.from).arg(u.off)));
        }
    QVERIFY2(lit > 20 && lit < 480, qPrintable(QString("up for %1 of 500 ticks").arg(lit)));

    // The same way every round: they are all there, however slow.
    fx->setEffectParamValue("path", 1);
    Played still(rig, s, fx, 12.0);
    for (int k = 0; k < 10 * 50; ++k)
        (void) still.tick();                        // once round, to get there
    for (int k = 0; k < 4 * 50; ++k)
        QCOMPARE(int(still.tick().size()), 1);
}

void Bounce_Test::neverBrighterThanTheLayer()
{
    Rig rig(m_doc);
    QLCPalette *fx = effect(m_doc, { { "speed", 4.0 } });
    Scene *s = layer(m_doc, rig.spots, { look(m_doc, QLCPalette::Color, QColor(255, 0, 0)),
                                         look(m_doc, QLCPalette::Dimmer, 200), fx });
    Played play(rig, s, fx);
    float most = 0.0f;
    for (int k = 0; k < 4 * 50; ++k)
        for (const Played::Up &u : play.tick())
            most = qMax(most, u.level);
    QCOMPARE(qRound(double(most) * 255.0), 200);
}

void Bounce_Test::heldBeamsAreAPath()
{
    Rig rig(m_doc);
    QLCPalette *fx = effect(m_doc, { { "speed", 2.0 }, { "fade", 0.0 }, { "held", 3.0 }, { "path", 1.0 } });
    Scene *s = layer(m_doc, rig.spots, { look(m_doc, QLCPalette::Dimmer, 200), fx });
    Played play(rig, s, fx);
    QVector<Played::Up> up;
    for (int k = 0; k < 6 * 50 + 10; ++k)
        up = play.tick();
    // Bounce 12 of the round of 8: 12, and 11 and 10 going down to 40%.
    const QVector<BounceRoute::Turn> &turns = play.route.turns();
    QHash<int, int> want{ { turns.at(4).light, 200 }, { turns.at(3).light, 140 }, { turns.at(2).light, 80 } };
    QCOMPARE(int(up.size()), 3);
    for (const Played::Up &u : up)
        QVERIFY2(qAbs(want.value(u.from, -10) - qRound(double(u.level) * 255.0)) <= 1,
                 qPrintable(QString("%1 at %2").arg(u.from).arg(double(u.level) * 255.0)));

    // Every light held: a web, all of them up.
    fx->setEffectParamValue("held", 24);
    Played web(rig, s, fx);
    for (int k = 0; k < 6 * 50; ++k)
        up = web.tick();
    QCOMPARE(int(up.size()), 8);
}

void Bounce_Test::aColorABounce()
{
    Rig rig(m_doc);
    QLCPalette *fx = effect(m_doc, { { "speed", 2.0 }, { "fade", 0.0 } });
    Scene *s = layer(m_doc, rig.spots, { look(m_doc, QLCPalette::Color, QColor(255, 0, 0)),
                                         look(m_doc, QLCPalette::Color, QColor(0, 0, 255)),
                                         look(m_doc, QLCPalette::Dimmer, 200), fx });
    Played play(rig, s, fx);
    QString colors;
    for (int k = 0; k < 6 * 50; ++k)
    {
        const QVector<Played::Up> up = play.tick();
        if (k % 25 == 20 && up.size() == 1)
            colors += up.first().r > 0.9f && up.first().b < 0.1f ? 'r'
                    : up.first().b > 0.9f && up.first().r < 0.1f ? 'b' : '?';
    }
    QCOMPARE(colors, QString("rbrbrbrbrbrb"));
}

void Bounce_Test::theLastBounceLandsOnTheAim()
{
    Rig rig(m_doc);
    StageTarget *singer = m_doc->monitorProperties()->addStageTarget();
    singer->setPosition(QVector3D(0.5f, 4.0f, 0.0f));
    QLCPalette *aim = look(m_doc, QLCPalette::Aim, QVariant());
    aim->setStageTargetId(singer->id());
    QLCPalette *fx = effect(m_doc, { { "speed", 2.0 }, { "fade", 0.0 } });
    fx->setEffectParamValue(EffectRuns::runsKey(), 3);
    fx->setEffectParamValue(EffectRuns::atEndKey(), 0);        // Hold
    Scene *s = layer(m_doc, rig.spots, { look(m_doc, QLCPalette::Dimmer, 200), aim, fx });
    Played play(rig, s, fx, 0.1);                   // (heads quick enough for the first beat)
    const QVector3D chest = m_doc->monitorProperties()->targetAimPoint(singer);
    QList<int> order;
    QVector<Played::Up> up;
    for (int k = 0; k < 4 * 50; ++k)
    {
        up = play.tick();
        for (const Played::Up &u : up)
            if (order.isEmpty() || order.last() != u.from)
                order << u.from;
    }
    // Three bounces, and the third stays up, on the singer.
    QCOMPARE(int(order.size()), 3);
    QCOMPARE(int(up.size()), 1);
    const Fixture *last = rig.spots.at(order.last());
    const double off = Played::angle(play.stage->beamsOf(last->id()).first().dir, chest - play.route.at(order.last()));
    QVERIFY2(off < 2.1, qPrintable(QString("%1 degrees off the singer").arg(off)));
    QVERIFY(up.first().off > 5.0);
}

void Bounce_Test::withNoWayRoundTheLayerPlaysAsItIs()
{
    // On no plot: nobody knows where to shine. The layer's look stays.
    QList<Fixture *> spots{ add(m_doc, "A", kSpot, 0), add(m_doc, "B", kSpot, 10) };
    QLCPalette *fx = effect(m_doc);
    Scene *s = layer(m_doc, spots, { look(m_doc, QLCPalette::Dimmer, 200), fx });
    EffectInstance inst(m_doc, s->id(), fx->id());
    for (int k = 0; k < 20; ++k)
    {
        inst.setOffStageClock(k * 20);
        inst.runTick();
        QVERIFY(inst.dmxWrites().isEmpty());
    }
}

/*****************************************************************************
 * In the runner, and in Blind
 *****************************************************************************/

/* The cue comes in over a second: the heads go to their first places dark,
   at once, and the beam comes up with the cue on the light it is for. */
void Bounce_Test::aCueFadeShowsNoBeamOnItsWay()
{
    m_doc->setMode(Doc::Operate);
    Rig rig(m_doc);
    QLCPalette *fx = effect(m_doc, { { "speed", 4.0 }, { "fade", 0.0 } });
    Scene *s = layer(m_doc, rig.spots, { look(m_doc, QLCPalette::Color, QColor(255, 0, 0)),
                                         look(m_doc, QLCPalette::Dimmer, 200), fx });
    s->setPaletteFade(fx->id(), Scene::FadeFollow, Scene::FadeFollow);
    s->setFadeInSpeed(1000);
    s->setFadeOutSpeed(1000);
    BounceRoute route(m_doc);
    route.work(rig.heads(), BounceRoute::settingsFrom({}, fx->id()));

    SteppedShow show(m_doc);
    StageBeams eye(m_doc);
    int lit = 0, most = 0, onTick = 0;
    auto watch = [&](int steps) {
        QString why;
        for (int k = 0; k < steps && why.isEmpty(); ++k)
        {
            show.step();
            eye.begin(show.now());
            int up = 0;
            for (int i = 0; i < rig.spots.size(); ++i)
                for (const StageBeams::Beam &b : eye.beamsOf(rig.spots.at(i)->id()))
                {
                    if (b.level < 0.01f)
                        continue;
                    ++up;
                    ++lit;
                    most = qMax(most, qRound(double(b.level) * 255.0));
                    double off = 180.0;
                    for (int j = 0; j < 8; ++j)
                        if (j != i)
                            off = qMin(off, Played::angle(b.dir, route.at(j) - route.at(i)));
                    if (off > 2.6)
                        why = QString("%1 is up %2 degrees off anything, %3 steps in").arg(i).arg(off).arg(k);
                }
            onTick = qMax(onTick, up);
        }
        return why;
    };
    QString why;
    s->start(m_doc->masterTimer(), FunctionParent::master());
    why = watch(100);
    QVERIFY2(why.isEmpty(), qPrintable("coming in: " + why));
    QVERIFY(lit > 60);
    QCOMPARE(most, 200);
    QVERIFY(onTick <= 2);                           // (the faders' last frame of the one before)
    s->stop(FunctionParent::master());
    why = watch(80);
    QVERIFY2(why.isEmpty(), qPrintable("going: " + why));
    for (Fixture *f : rig.spots)
        QCOMPARE(int(uchar(m_doc->inputOutputMap()->universe(0)->postGMValues()->at(int(f->address()) + 2))), 0);
}

/* The board's Effect size fader takes the beam down with the rest, and not
   its aim: a beam half way to the next light is on nothing. */
void Bounce_Test::theEffectSizeFaderLeavesTheAimAlone()
{
    m_doc->setMode(Doc::Operate);
    Rig rig(m_doc);
    QLCPalette *fx = effect(m_doc, { { "speed", 2.0 }, { "fade", 0.0 }, { "path", 1.0 } });
    Scene *s = layer(m_doc, rig.spots, { look(m_doc, QLCPalette::Dimmer, 200), fx });
    SteppedShow show(m_doc);
    auto pans = [this, &rig]() {
        QList<int> out;
        for (Fixture *f : rig.spots)
            for (int ch : { 0, 1 })
                out << uchar(m_doc->inputOutputMap()->universe(0)->postGMValues()->at(int(f->address()) + ch));
        return out;
    };
    s->start(m_doc->masterTimer(), FunctionParent::master());
    show.step(300);
    const QList<int> whole = pans();
    m_doc->effectScriptRunner()->setSizeMaster(0.5f);
    show.step(100);
    QCOMPARE(pans(), whole);
    s->stop(FunctionParent::master());
    show.step(5);
}

void Bounce_Test::nothingIsWorkedOutWithoutABounce()
{
    m_doc->setMode(Doc::Operate);
    Rig rig(m_doc);
    QLCPalette *fx = effect(m_doc);
    fx->setScriptPath(kScripts + "strobe.js");
    Scene *s = layer(m_doc, rig.spots, { look(m_doc, QLCPalette::Dimmer, 200), fx });
    Scene *more = layer(m_doc, rig.spots, { effect(m_doc) });
    SteppedShow show(m_doc);
    s->start(m_doc->masterTimer(), FunctionParent::master());
    show.step(10);
    QCOMPARE(m_doc->effectScriptRunner()->beamsWorkedOut(), quint64(0));
    more->start(m_doc->masterTimer(), FunctionParent::master());
    show.step(5);
    QVERIFY(m_doc->effectScriptRunner()->beamsWorkedOut() > 0);
    more->stop(FunctionParent::master());
    s->stop(FunctionParent::master());
    show.step(5);
}

void Bounce_Test::blindShowsOneBeamToo()
{
    Rig rig(m_doc);
    QLCPalette *fx = effect(m_doc, { { "speed", 2.0 }, { "fade", 0.0 } });
    Scene *cue = layer(m_doc, rig.spots, { look(m_doc, QLCPalette::Dimmer, 200), fx });
    QHash<quint32, QByteArray> levels;
    for (Fixture *f : rig.spots)
    {
        QByteArray v(6, '\0');
        for (int c = 2; c < 6; ++c)
            v[c] = char(c == 2 ? 200 : 255);
        levels.insert(f->id(), v);
    }
    BlindEffects blind(m_doc);
    blind.setScenes({ cue->id() });
    QSet<quint32> had;
    for (int k = 0; k < 5 * 50; ++k)
    {
        blind.advance(20);
        const QHash<quint32, QByteArray> now = blind.apply(levels);
        int up = 0;
        for (Fixture *f : rig.spots)
            if (const int v = uchar(now.value(f->id()).at(2)); v > 0)
            {
                QCOMPARE(v, 200);
                had << f->id();
                ++up;
            }
        QVERIFY2(up <= 1, qPrintable(QString("%1 beams at once").arg(up)));
    }
    QCOMPARE(int(had.size()), 8);
}

QTEST_MAIN(Bounce_Test)
