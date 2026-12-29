/*
  Q Light Controller Plus - Unit test
  lightcatch_test.cpp

  The Catch effects (docs/design/CATCH.md): lights that cannot point
  answer the beams of the ones that can -- where every beam is on stage
  (StageBeams), how much of each fixed light it is in (LightCatch), and
  what the two effects make of that.

  Copyright (C) Branson Matheson

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QtTest>
#include <QHash>
#include <cmath>

#include "lightcatch_test.h"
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
#include "stageplatform.h"
#include "effectscript.h"
#include "blindeffects.h"
#include "floorfollow.h"
#include "stagetarget.h"
#include "effectruns.h"
#include "lightcatch.h"
#include "qlcpalette.h"
#include "qlcchannel.h"
#include "stagebeams.h"
#include "aimsolver.h"
#include "righeads.h"
#include "movespeed.h"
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

/* A fixture of @p chans on universe 1: one head, or @p cells of them after
   the dimmer, red green blue each (a step bar, @p wideMm across). */
Fixture *add(Doc *doc, const QString &model, const QList<Ch> &chans, quint32 address, int cells = 1,
             int wideMm = 200, QLCFixtureDef::FixtureType type = QLCFixtureDef::ColorChanger)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test");
    def->setModel(model);
    def->setType(type);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("std");
    QList<Ch> all = chans;
    for (int c = 1; c < cells; ++c)
        all << kRed << kGreen << kBlue;
    for (int k = 0; k < all.size(); ++k)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(QString("%1 %2").arg(all[k].name).arg(k));
        ch->setGroup(all[k].group);
        ch->setColour(all[k].colour);
        ch->setControlByte(QLCChannel::MSB);
        if (all[k].group == QLCChannel::Shutter)
        {
            ch->addCapability(new QLCCapability(0, 9, "Closed"));
            ch->addCapability(new QLCCapability(10, 255, "Open"));
        }
        if (all[k].group == QLCChannel::Colour && all[k].colour == QLCChannel::NoColour)
        {
            ch->addCapability(new QLCCapability(0, 9, "White"));
            QLCCapability *red = new QLCCapability(10, 19, "Red");
            red->setResource(0, QColor(255, 0, 0));
            ch->addCapability(red);
        }
        def->addChannel(ch);
        mode->insertChannel(ch, quint32(k));
    }
    QLCPhysical ph;
    ph.setWidth(wideMm);
    ph.setHeight(100);
    ph.setDepth(100);
    ph.setFocusPanMax(540);
    ph.setFocusTiltMax(270);
    mode->setPhysical(ph);
    if (cells > 1)
    {
        // The first channel is the bar's dimmer, then three a cell.
        for (int c = 0; c < cells; ++c)
        {
            QLCFixtureHead head;
            for (int k = 0; k < 3; ++k)
                head.addChannel(quint32(1 + c * 3 + k));
            mode->insertHead(-1, head);
        }
    }
    // (One head: none given, as in a definition's file.)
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

/* A pipe 5 m up, across the stage at @p y (metres, downstage positive). */
Truss *pipeAt(Doc *doc, float y)
{
    Truss *pipe = doc->monitorProperties()->addTruss();
    pipe->setType(Truss::Horizontal);
    pipe->setOrigin(QVector3D(-4.0f, y, 5.0f));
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

/* A moving spot with a dimmer and red, green, blue, hung at @p x. */
Fixture *spot(Doc *doc, Truss *pipe, float x, quint32 address)
{
    Fixture *f = add(doc, QString("Spot %1").arg(address), { kPan, kTilt, kDim, kRed, kGreen, kBlue }, address, 1,
                     200, QLCFixtureDef::MovingHead);
    hang(doc, f, pipe, x);
    return f;
}

/* A par with a dimmer and red, green, blue, hung at @p x: straight down. */
Fixture *par(Doc *doc, Truss *pipe, float x, quint32 address)
{
    Fixture *f = add(doc, QString("Par %1").arg(address), { kDim, kRed, kGreen, kBlue }, address);
    hang(doc, f, pipe, x);
    return f;
}

/* What the output has for channel @p ch of @p f: a universe's finished frame. */
void put(Doc *doc, const Fixture *f, quint32 ch, int value)
{
    doc->inputOutputMap()->universe(f->universe())->write(int(f->address() + ch), uchar(value), true);
}

/* Pan and tilt values that point @p f at @p at. */
QHash<quint32, int> aimed(Doc *doc, Fixture *f, const QVector3D &at)
{
    QHash<quint32, int> out;
    float pan = 0, tilt = 0;
    if (!AimSolver::aimDegrees(doc, f->id(), at, pan, tilt))
        return out;
    const QList<SceneValue> values = f->positionToValues(QLCChannel::Pan, pan)
                                     + f->positionToValues(QLCChannel::Tilt, tilt);
    for (const SceneValue &v : values)
        out.insert(v.channel, v.value);
    return out;
}

void point(Doc *doc, Fixture *f, const QVector3D &at)
{
    const QHash<quint32, int> to = aimed(doc, f, at);
    QVERIFY2(!to.isEmpty(), "the spot has nothing to point with");
    for (auto it = to.constBegin(); it != to.constEnd(); ++it)
        put(doc, f, it.key(), it.value());
}

void lit(Doc *doc, Fixture *f, int dimmer, const QColor &c)
{
    put(doc, f, 2, dimmer);
    put(doc, f, 3, c.red());
    put(doc, f, 4, c.green());
    put(doc, f, 5, c.blue());
}

/* The next tick of @p stage, later than any head takes to get anywhere. */
void settle(StageBeams &stage)
{
    static qint64 now = 0;
    now += 60000;
    stage.begin(now);
}

float levelOf(const QVector<LightCatch::Caught> &c, int i = 0) { return c.at(i).level; }

Scenery *closedDrape(Doc *doc, float y)
{
    Scenery *d = doc->monitorProperties()->addScenery();
    d->setKind(Scenery::MainDrape);
    d->setName("Main drape");
    d->setOriginX(0.0f);
    d->setOriginY(y);
    d->setWidth(12.0f);
    d->setHeight(8.0f);
    d->setOpeningWidth(12.0f);
    d->setState(Scenery::Closed);
    return d;
}

QLCPalette *effect(Doc *doc, const QString &script)
{
    QLCPalette *p = new QLCPalette(QLCPalette::Effect, doc);
    p->setName(script);
    p->setScriptPath(kScripts + script);
    p->setEffectParamValue(EffectRuns::runsKey(), 0);        // Loop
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

/* What a tick of @p inst at @p ms writes to each channel of @p f; -1: nothing. */
QVector<int> written(EffectInstance &inst, const Fixture *f)
{
    QVector<int> out(int(f->channels()), -1);
    for (const EffectInstance::DmxWrite &w : inst.dmxWrites())
        if (w.fixtureId == f->id())
            out[int(w.channel)] = w.value;
    return out;
}

const QColor kWhite(255, 255, 255);
}

void LightCatch_Test::init()
{
    m_doc = new Doc(this);
}

void LightCatch_Test::cleanup()
{
    /* Not deleted: as FloorFollow_Test, one Doc a test. */
    m_doc = nullptr;
}

/*****************************************************************************
 * Where the beams are
 *****************************************************************************/

void LightCatch_Test::howLitAHeadIsAndInWhatColour()
{
    auto of = [](const Fixture *f, const QList<int> &v) {
        QByteArray bytes;
        for (int b : v)
            bytes.append(char(b));
        float l = -1, r = -1, g = -1, b = -1;
        StageBeams::light(f, bytes, -1, l, r, g, b);
        return QString("%1 %2 %3 %4").arg(double(l), 0, 'f', 2).arg(double(r), 0, 'f', 2)
                                     .arg(double(g), 0, 'f', 2).arg(double(b), 0, 'f', 2);
    };
    const Fixture *rgb = add(m_doc, "RGB", { kPan, kTilt, kDim, kRed, kGreen, kBlue }, 0);
    QCOMPARE(of(rgb, { 0, 0, 255, 255, 0, 0 }), QString("1.00 1.00 0.00 0.00"));
    QCOMPARE(of(rgb, { 0, 0, 0, 255, 0, 0 }), QString("0.00 1.00 0.00 0.00"));       // its dimmer down
    QCOMPARE(of(rgb, { 0, 0, 255, 0, 0, 0 }), QString("0.00 1.00 1.00 1.00"));       // no emitter up
    QCOMPARE(of(rgb, { 0, 0, 102, 0, 0, 255 }), QString("0.40 0.00 0.00 1.00"));
    QCOMPARE(of(rgb, { 0, 0, 255, 51, 51, 0 }), QString("0.20 1.00 1.00 0.00"));     // dim by its colour

    const Ch shutter{ "Shutter", QLCChannel::Shutter }, wheel{ "Colour Wheel", QLCChannel::Colour };
    const Fixture *lamp = add(m_doc, "Lamp", { kPan, kTilt, kDim, shutter, wheel }, 40);
    QCOMPARE(of(lamp, { 0, 0, 255, 200, 0 }), QString("1.00 1.00 1.00 1.00"));
    QCOMPARE(of(lamp, { 0, 0, 255, 200, 15 }), QString("1.00 1.00 0.00 0.00"));      // the red slot
    QCOMPARE(of(lamp, { 0, 0, 255, 0, 15 }), QString("0.00 1.00 1.00 1.00"));        // its shutter shut

    const Ch c{ "Cyan", QLCChannel::Intensity, QLCChannel::Cyan }, m{ "Magenta", QLCChannel::Intensity, QLCChannel::Magenta },
             y{ "Yellow", QLCChannel::Intensity, QLCChannel::Yellow };
    const Fixture *cmy = add(m_doc, "CMY", { kPan, kTilt, kDim, c, m, y }, 80);
    QCOMPARE(of(cmy, { 0, 0, 255, 0, 0, 0 }), QString("1.00 1.00 1.00 1.00"));
    QCOMPARE(of(cmy, { 0, 0, 255, 255, 0, 0 }), QString("1.00 0.00 1.00 1.00"));
}

void LightCatch_Test::theGrandMasterIsNotCountedTwice()
{
    Fixture *f = spot(m_doc, pipeAt(m_doc, 0), 0, 0);
    point(m_doc, f, QVector3D(1, 1, 0));
    lit(m_doc, f, 255, kWhite);
    m_doc->inputOutputMap()->setGrandMasterValue(127);
    StageBeams stage(m_doc);
    settle(stage);
    QCOMPARE(stage.beamsOf(f->id()).size(), 1);
    // What answers it goes through the Grand Master itself.
    QCOMPARE(stage.beamsOf(f->id()).first().level, 1.0f);
    const QVector3D at = stage.beamsOf(f->id()).first().at;
    QVERIFY2((at - QVector3D(1, 1, 0)).length() < 0.25f, qPrintable(QString("it lands at %1, %2, %3")
                                                                     .arg(at.x()).arg(at.y()).arg(at.z())));
    QVERIFY(stage.beamsOf(f->id()).first().onFloor);
    m_doc->inputOutputMap()->setGrandMasterValue(255);
}

void LightCatch_Test::aHeadIsWhereItCanHaveGotTo()
{
    Fixture *f = spot(m_doc, pipeAt(m_doc, 0), 0, 0);
    const QVector3D a(-3, 1.5f, 0), b(3, 1.5f, 0);
    lit(m_doc, f, 255, kWhite);
    point(m_doc, f, a);
    StageBeams stage(m_doc);
    stage.begin(1000);
    // (Eight bits of 540 degrees: about 2 degrees a step.)
    QVERIFY((stage.beamsOf(f->id()).first().at - a).length() < 0.25f);
    // Its DMX snaps across; the head has only just set off.
    point(m_doc, f, b);
    stage.begin(1020);
    const QVector3D off = stage.beamsOf(f->id()).first().at;
    QVERIFY2(off.x() < -2.0f, qPrintable(QString("20 ms after a snap it lands at x = %1").arg(off.x())));
    // There once the time it takes is up.
    const double takes = MoveSpeed::secondsPer180(f) * 1000.0 * 2.0;
    for (qint64 t = 1040; t < 1040 + qint64(takes) + 40; t += 20)
    {
        stage.begin(t);
        stage.beamsOf(f->id());
    }
    QVERIFY((stage.beamsOf(f->id()).first().at - b).length() < 0.25f);
}

void LightCatch_Test::aClosedDrapeStopsTheBeam()
{
    Fixture *f = spot(m_doc, pipeAt(m_doc, 4), 0, 0);
    Scenery *drape = closedDrape(m_doc, 0);
    lit(m_doc, f, 255, kWhite);
    const QVector3D mark(0, -3, 0);
    point(m_doc, f, mark);
    StageBeams stage(m_doc);
    settle(stage);
    QVERIFY(stage.beamsOf(f->id()).first().lands);
    QVERIFY(!stage.beamsOf(f->id()).first().onFloor);
    QVERIFY2(qAbs(stage.beamsOf(f->id()).first().at.y()) < 0.3f, "it went through a closed drape");
    drape->setState(Scenery::Open);
    settle(stage);
    QVERIFY(stage.beamsOf(f->id()).first().onFloor);
    QVERIFY((stage.beamsOf(f->id()).first().at - mark).length() < 0.25f);
}

void LightCatch_Test::whatHasABeam()
{
    Truss *pipe = pipeAt(m_doc, 0);
    Fixture *s = spot(m_doc, pipe, 0, 0);
    Fixture *p = par(m_doc, pipe, 2, 40);
    Fixture *l = add(m_doc, "Moving Laser", { kPan, kTilt, kDim, kRed, kGreen, kBlue }, 60, 1, 200, QLCFixtureDef::Laser);
    hang(m_doc, l, pipe, -2);
    lit(m_doc, s, 255, kWhite);
    lit(m_doc, l, 255, kWhite);
    StageBeams stage(m_doc);
    settle(stage);
    QCOMPARE(stage.movers(), QList<quint32>({ s->id() }));      // not the par, not the laser
    QCOMPARE(stage.beamsOf(s->id()).size(), 1);
    QCOMPARE(stage.beamsOf(p->id()).size(), 0);
    QCOMPARE(stage.beamsOf(l->id()).size(), 0);
    QCOMPARE(stage.beamsOf(4711).size(), 0);
    // Worked out once a tick, however often it is asked for.
    const quint64 before = stage.workedOut();
    settle(stage);
    stage.beamsOf(s->id());
    stage.beamsOf(s->id());
    QCOMPARE(stage.workedOut(), before + 1);
}

/*****************************************************************************
 * What each light has caught
 *****************************************************************************/

void LightCatch_Test::theShareIsFullInTheMiddleAndNoneApart()
{
    QCOMPARE(LightCatch::share(0.0f, 0.3f, 1.0f), 1.0f);
    QCOMPARE(LightCatch::share(0.3f, 0.3f, 1.0f), 1.0f);
    QCOMPARE(LightCatch::share(0.8f, 0.3f, 1.0f), 0.5f);
    QCOMPARE(LightCatch::share(1.3f, 0.3f, 1.0f), 0.0f);
    QCOMPARE(LightCatch::share(9.0f, 0.3f, 1.0f), 0.0f);
    float last = 1.0f;
    for (float d = 0.0f; d < 1.5f; d += 0.01f)
    {
        const float s = LightCatch::share(d, 0.3f, 1.0f);
        QVERIFY(s <= last && s >= 0.0f);
        last = s;
    }
}

void LightCatch_Test::aParCatchesABeamThatLandsInItsLight()
{
    // The mover upstage of the pars, so its beam only meets a par's light on the deck.
    Fixture *s = spot(m_doc, pipeAt(m_doc, -3), 0, 0);
    Truss *front = pipeAt(m_doc, 1);
    Fixture *left = par(m_doc, front, -3, 40), *right = par(m_doc, front, 3, 60);
    lit(m_doc, s, 255, kWhite);
    StageBeams stage(m_doc);
    LightCatch c(m_doc);
    c.setCells({ { left->id(), 0 }, { right->id(), 0 } });

    point(m_doc, s, QVector3D(-3, 1, 0));
    settle(stage);
    const QVector<LightCatch::Caught> onLeft = c.beams(stage, LightCatch::LayerBeams, { s->id() }, 1.0);
    QVERIFY2(levelOf(onLeft, 0) > 0.99f, qPrintable(QString::number(levelOf(onLeft, 0))));
    QCOMPARE(levelOf(onLeft, 1), 0.0f);

    point(m_doc, s, QVector3D(0, 1, 0));            // between the two: neither
    settle(stage);
    const QVector<LightCatch::Caught> middle = c.beams(stage, LightCatch::LayerBeams, { s->id() }, 1.0);
    QCOMPARE(levelOf(middle, 0), 0.0f);
    QCOMPARE(levelOf(middle, 1), 0.0f);
    // Unless they reach further out.
    const QVector<LightCatch::Caught> wider = c.beams(stage, LightCatch::LayerBeams, { s->id() }, 4.0);
    QVERIFY(levelOf(wider, 0) > 0.2f && levelOf(wider, 1) > 0.2f);
    QVERIFY(qAbs(levelOf(wider, 0) - levelOf(wider, 1)) < 0.15f);

    // A sweep across: up as it comes in, down as it goes.
    float top = 0.0f;
    bool falling = false;
    float last = 0.0f;
    for (float x = 0.0f; x < 6.6f; x += 0.25f)
    {
        point(m_doc, s, QVector3D(x, 1, 0));
        settle(stage);
        const float now = levelOf(c.beams(stage, LightCatch::LayerBeams, { s->id() }, 1.0), 1);
        falling = falling || now < last - 0.02f;
        QVERIFY2(!falling || now <= last + 0.02f, "it came up twice in one pass");
        last = now;
        top = qMax(top, now);
    }
    QVERIFY(top > 0.99f);
    QVERIFY(last < 0.01f);

    // Moved on the plot: from where it is now.
    point(m_doc, s, QVector3D(0, 1, 0));
    settle(stage);
    QCOMPARE(levelOf(c.beams(stage, LightCatch::LayerBeams, { s->id() }, 1.0), 1), 0.0f);
    hang(m_doc, right, front, 0);
    c.moved();
    QVERIFY(levelOf(c.beams(stage, LightCatch::LayerBeams, { s->id() }, 1.0), 1) > 0.99f);
}

void LightCatch_Test::aParCatchesABeamThatCrossesItAtHeadHeight()
{
    /* A backlight and a par straight down on one singer: the backlight is on
       their face at 1.6 m and lands two metres in front of the par's pool. */
    Fixture *s = spot(m_doc, pipeAt(m_doc, -4), 0, 0);
    Fixture *p = par(m_doc, pipeAt(m_doc, 0), 0, 40);
    lit(m_doc, s, 255, kWhite);
    point(m_doc, s, QVector3D(0, 0, 1.6f));
    StageBeams stage(m_doc);
    settle(stage);
    QVERIFY2(stage.beamsOf(s->id()).first().at.y() > 1.7f, "the beam should land well in front of the pool");
    LightCatch c(m_doc);
    c.setCells({ { p->id(), 0 } });
    QVERIFY(levelOf(c.beams(stage, LightCatch::LayerBeams, { s->id() }, 1.0)) > 0.95f);
    // Three metres up it is over everyone's head: not in the par's light on them.
    point(m_doc, s, QVector3D(0, 0, 3.4f));
    settle(stage);
    QCOMPARE(levelOf(c.beams(stage, LightCatch::LayerBeams, { s->id() }, 1.0)), 0.0f);
}

void LightCatch_Test::halfABeamBringsHalf()
{
    Fixture *s = spot(m_doc, pipeAt(m_doc, -3), 0, 0);
    Fixture *p = par(m_doc, pipeAt(m_doc, 0), 0, 40);
    point(m_doc, s, QVector3D(0, 0, 0));
    StageBeams stage(m_doc);
    LightCatch c(m_doc);
    c.setCells({ { p->id(), 0 } });
    for (int dimmer : { 0, 51, 128, 255 })
    {
        lit(m_doc, s, dimmer, kWhite);
        settle(stage);
        const float got = levelOf(c.beams(stage, LightCatch::LayerBeams, { s->id() }, 1.0));
        QVERIFY2(qAbs(got - dimmer / 255.0f) < 0.02f,
                 qPrintable(QString("a beam at %1: %2").arg(dimmer).arg(got)));
    }
}

void LightCatch_Test::aStepBarCatchesCellByCell()
{
    // A bar of 40 cells, 4 m long, lying on the deck across the stage.
    Fixture *s = spot(m_doc, pipeAt(m_doc, 3), 0, 0);
    Fixture *bar = add(m_doc, "Step Bar", { kDim, kRed, kGreen, kBlue }, 40, 40, 4000);
    m_doc->monitorProperties()->setFixturePosition(bar->id(), 0, 0, QVector3D(-2000, 0, 0));
    QVERIFY(FloorFollow::isFloorLight(m_doc, bar->id()));
    lit(m_doc, s, 255, kWhite);
    StageBeams stage(m_doc);
    LightCatch c(m_doc);
    QVector<LightCatch::Cell> cells;
    for (int h = 0; h < 40; ++h)
        cells << LightCatch::Cell{ bar->id(), h };
    c.setCells(cells);
    const QVector<QPointF> at = FloorFollow::cellPoints(m_doc, bar->id());
    QCOMPARE(at.size(), 40);
    for (float x : { -1.5f, 0.0f, 1.2f })
    {
        point(m_doc, s, QVector3D(x, float(at.first().y()), 0));
        settle(stage);
        const QVector<LightCatch::Caught> got = c.beams(stage, LightCatch::LayerBeams, { s->id() }, 1.0);
        int up = 0;
        for (int h = 0; h < 40; ++h)
        {
            const float d = qAbs(float(at.at(h).x()) - x);
            if (d < 0.3f)
                QVERIFY2(levelOf(got, h) > 0.95f, qPrintable(QString("cell %1, %2 m off: %3").arg(h).arg(d).arg(levelOf(got, h))));
            if (d > 1.6f)
                QCOMPARE(levelOf(got, h), 0.0f);
            up += levelOf(got, h) > 0.0f;
        }
        QVERIFY2(up > 5 && up < 32, qPrintable(QString("%1 of 40 cells").arg(up)));
    }
}

void LightCatch_Test::aWideLightCountsFromItsMiddle()
{
    /* A strip with no lens (180 degrees in its definition) and a wide wash
       light the whole stage: they are not in a beam wherever it lands. */
    Fixture *s = spot(m_doc, pipeAt(m_doc, -3), 0, 0);
    Truss *front = pipeAt(m_doc, 1);
    for (double degrees : { 180.0, 120.0 })
    {
        Fixture *wide = par(m_doc, front, -3, degrees > 150 ? 40 : 60);
        QLCPhysical ph = wide->fixtureMode()->physical();
        ph.setLensDegreesMin(degrees);
        ph.setLensDegreesMax(degrees);
        wide->fixtureMode()->setPhysical(ph);
        lit(m_doc, s, 255, kWhite);
        StageBeams stage(m_doc);
        LightCatch c(m_doc);
        c.setCells({ { wide->id(), 0 } });
        point(m_doc, s, QVector3D(-3, 1, 0));
        settle(stage);
        QVERIFY(levelOf(c.beams(stage, LightCatch::LayerBeams, { s->id() }, 1.0)) > 0.99f);
        point(m_doc, s, QVector3D(0, 1, 0));
        settle(stage);
        QCOMPARE(levelOf(c.beams(stage, LightCatch::LayerBeams, { s->id() }, 1.0)), 0.0f);
        QVERIFY(levelOf(c.beams(stage, LightCatch::LayerBeams, { s->id() }, 4.0)) > 0.2f);
        // A person the same: three metres off is not in it.
        QVERIFY(levelOf(c.person(stage, true, QVector3D(-3, 1, 0), 1.0)) > 0.99f);
        QCOMPARE(levelOf(c.person(stage, true, QVector3D(0, 1, 0), 1.0)), 0.0f);
    }
}

void LightCatch_Test::aLightInATrussAnswersOverTheFloorUnderIt()
{
    /* A pixel bar inside a truss lights the truss, not the stage: it counts
       from the floor under it, cell by cell. */
    Fixture *s = spot(m_doc, pipeAt(m_doc, 3), 0, 0);
    Truss *over = pipeAt(m_doc, 0);
    Fixture *bar = add(m_doc, "Truss Bar", { kDim, kRed, kGreen, kBlue }, 40, 40, 4000);
    hang(m_doc, bar, over, 0);
    FixtureRigProps rp = m_doc->monitorProperties()->fixtureRigProps(bar->id());
    rp.placement = FixtureRigProps::Inside;
    m_doc->monitorProperties()->setFixtureRigProps(bar->id(), rp);
    QVector3D dir;
    QVERIFY(!RigHeads::fixedThrow(m_doc, bar->id(), dir));
    lit(m_doc, s, 255, kWhite);
    StageBeams stage(m_doc);
    LightCatch c(m_doc);
    QVector<LightCatch::Cell> cells;
    for (int h = 0; h < 40; ++h)
        cells << LightCatch::Cell{ bar->id(), h };
    c.setCells(cells);
    const QVector<QVector3D> at = RigHeads::headPositions(m_doc, bar->id());
    QCOMPARE(at.size(), 40);
    const float left = at.first().x(), right = at.last().x();
    QVERIFY(qAbs(right - left) > 3.0f);
    point(m_doc, s, QVector3D(left, at.first().y(), 0));
    settle(stage);
    const QVector<LightCatch::Caught> got = c.beams(stage, LightCatch::LayerBeams, { s->id() }, 1.0);
    QVERIFY2(levelOf(got, 0) > 0.95f, qPrintable(QString::number(levelOf(got, 0))));
    QCOMPARE(levelOf(got, 39), 0.0f);
    // The beam away from under it: nothing, though it leaves right beside it.
    point(m_doc, s, QVector3D(0, 6, 0));
    settle(stage);
    const QVector<LightCatch::Caught> none = c.beams(stage, LightCatch::LayerBeams, { s->id() }, 1.0);
    for (int h = 0; h < 40; ++h)
        QCOMPARE(levelOf(none, h), 0.0f);
}

void LightCatch_Test::aParkedWashIsNotAMovingBeam()
{
    /* Washes stand on the stage cue after cue. Any Moving Beam is the ones
       that move: with the parked ones counted, what they cover is held up. */
    Fixture *wash = spot(m_doc, pipeAt(m_doc, 3), 0, 0), *mover = spot(m_doc, pipeAt(m_doc, -3), 0, 20);
    Fixture *p = par(m_doc, pipeAt(m_doc, 1), -3, 40);
    const QVector3D mark(-3, 1, 0), off(2, 1, 0);
    lit(m_doc, wash, 128, kWhite);
    lit(m_doc, mover, 255, kWhite);
    point(m_doc, wash, mark);
    point(m_doc, mover, off);
    StageBeams stage(m_doc);
    LightCatch c(m_doc);
    c.setCells({ { p->id(), 0 } });
    qint64 now = 1000;
    float top = 0.0f;
    auto run = [&](int ms, int source, const QList<quint32> &movers) {
        float level = 0.0f;
        top = 0.0f;
        for (int k = 0; k < ms / 20; ++k)
        {
            stage.begin(now += 20);
            level = levelOf(c.beams(stage, source, movers, 1.0));
            top = qMax(top, level);
        }
        return level;
    };
    run(2000, LightCatch::AnyBeam, {});
    QCOMPARE(top, 0.0f);
    // The layer's own beam counts, still or not.
    QVERIFY(qAbs(run(200, LightCatch::LayerBeams, { wash->id() }) - 0.5f) < 0.02f);
    // The other one arrives: up, for as long as it moves and a moment after.
    point(m_doc, mover, mark);
    QVERIFY(run(2500, LightCatch::AnyBeam, {}) > 0.99f);
    QCOMPARE(run(6000, LightCatch::AnyBeam, {}), 0.0f);
    // A slow swing about it, two degrees each way in 12 seconds: never parked.
    float least = 1.0f;
    for (int k = 0; k < 24 * 50; ++k)
    {
        point(m_doc, mover, mark + QVector3D(0.6f * float(qSin(k / 50.0 * 2.0 * M_PI / 12.0)), 0, 0));
        stage.begin(now += 20);
        const float level = levelOf(c.beams(stage, LightCatch::AnyBeam, {}, 1.0));
        if (k > 100)
            least = qMin(least, level);
    }
    QVERIFY2(least > 0.6f, qPrintable(QString::number(least)));
    // Not asked for a while, and turned meanwhile: met where it is, parked.
    point(m_doc, mover, off);
    run(8000, LightCatch::AnyBeam, {});
    point(m_doc, mover, mark);
    now += 60000;
    run(1000, LightCatch::AnyBeam, {});
    QCOMPARE(top, 0.0f);
}

void LightCatch_Test::aLightBehindTheDrapeDoesNotCatch()
{
    // The beam lands just in front of the drape, the par's light just behind it.
    Fixture *s = spot(m_doc, pipeAt(m_doc, 4), 0, 0);
    Fixture *p = par(m_doc, pipeAt(m_doc, -0.4f), 0, 40);
    Scenery *drape = closedDrape(m_doc, 0);
    lit(m_doc, s, 255, kWhite);
    point(m_doc, s, QVector3D(0, 0.3f, 0));
    StageBeams stage(m_doc);
    LightCatch c(m_doc);
    c.setCells({ { p->id(), 0 } });
    settle(stage);
    QCOMPARE(levelOf(c.beams(stage, LightCatch::LayerBeams, { s->id() }, 1.0)), 0.0f);
    drape->setState(Scenery::Open);
    settle(stage);
    QVERIFY(levelOf(c.beams(stage, LightCatch::LayerBeams, { s->id() }, 1.0)) > 0.5f);
}

void LightCatch_Test::twoBeamsMixTheirColours()
{
    Truss *back = pipeAt(m_doc, -3);
    Fixture *a = spot(m_doc, back, -1, 0), *b = spot(m_doc, back, 1, 20);
    Fixture *p = par(m_doc, pipeAt(m_doc, 0), 0, 40);
    lit(m_doc, a, 255, QColor(255, 0, 0));
    lit(m_doc, b, 255, QColor(0, 0, 255));
    point(m_doc, a, QVector3D(0, 0, 0));
    point(m_doc, b, QVector3D(3.9f, 0, 0));         // elsewhere
    StageBeams stage(m_doc);
    LightCatch c(m_doc);
    c.setCells({ { p->id(), 0 } });
    settle(stage);
    LightCatch::Caught got = c.beams(stage, LightCatch::LayerBeams, { a->id(), b->id() }, 1.0).first();
    QCOMPARE(QVector3D(got.r, got.g, got.b), QVector3D(1, 0, 0));
    point(m_doc, b, QVector3D(0, 0, 0));
    settle(stage);
    got = c.beams(stage, LightCatch::LayerBeams, { a->id(), b->id() }, 1.0).first();
    QVERIFY(got.r > 0.95f && got.b > 0.95f && got.g < 0.01f);
    QVERIFY2(got.level <= 1.0f && got.level > 0.95f, "two beams are not twice as bright");
}

void LightCatch_Test::aPersonBringsUpWhatTheyWalkThrough()
{
    Fixture *p = par(m_doc, pipeAt(m_doc, 0), 0, 40);
    Fixture *up = add(m_doc, "Uplight", { kDim, kRed, kGreen, kBlue }, 60);
    m_doc->monitorProperties()->setFixturePosition(up->id(), 0, 0, QVector3D(3000, 0, 0));
    QVERIFY(FloorFollow::isFloorLight(m_doc, up->id()));
    const QPointF upAt = FloorFollow::cellPoints(m_doc, up->id()).first();
    StageBeams stage(m_doc);
    settle(stage);
    LightCatch c(m_doc);
    c.setCells({ { p->id(), 0 }, { up->id(), 0 } });
    QVector<LightCatch::Caught> got = c.person(stage, true, QVector3D(0, 0, 1.5f), 1.0);
    QVERIFY(levelOf(got, 0) > 0.99f);
    QCOMPARE(levelOf(got, 1), 0.0f);
    /* A floor light: what the follow spot's Floor Lights give it. (An uplight
       on the deck throws straight up from nothing known here: it only stands.) */
    for (double off : { 0.0, 0.3, 0.6, 0.8, 1.2 })
    {
        got = c.person(stage, true, QVector3D(float(upAt.x() + off), float(upAt.y()), 1.5f), 1.0);
        QVERIFY2(qAbs(double(levelOf(got, 1)) - FloorFollow::level(off, FloorFollow::kDefaultRadiusM)) < 1e-3,
                 qPrintable(QString("%1 m off: %2").arg(off).arg(levelOf(got, 1))));
    }
    got = c.person(stage, false, QVector3D(), 1.0);
    QCOMPARE(levelOf(got, 0), 0.0f);
    QCOMPARE(levelOf(got, 1), 0.0f);
}

/*****************************************************************************
 * The effects
 *****************************************************************************/

void LightCatch_Test::whichLightsCatch()
{
    Truss *pipe = pipeAt(m_doc, 0);
    Fixture *s = spot(m_doc, pipe, 0, 0);
    Fixture *p = par(m_doc, pipe, 2, 40);
    Fixture *white = add(m_doc, "Dimmer", { kDim }, 50, 1, 200, QLCFixtureDef::Dimmer);
    Fixture *noDim = add(m_doc, "RGB only", { kRed, kGreen, kBlue }, 52);
    Fixture *haze = add(m_doc, "Hazer", { kDim }, 60, 1, 200, QLCFixtureDef::Hazer);
    Fixture *laser = add(m_doc, "Laser", { kDim, kRed, kGreen, kBlue }, 62, 1, 200, QLCFixtureDef::Laser);
    QVERIFY(LightCatch::catches(p));
    QVERIFY(LightCatch::catches(noDim));
    QVERIFY(!LightCatch::catches(s));
    QVERIFY(!LightCatch::catches(haze));
    QVERIFY(!LightCatch::catches(laser));

    Scene *both = layer(m_doc, { s, p, white, noDim, haze, laser },
                        { effect(m_doc, "catch.js"), effect(m_doc, "catch-color.js") });
    auto cells = [this, both](int which) {
        EffectInstance inst(m_doc, both->id(), both->palettes().at(which));
        int cols = 0, rows = 0;
        QSet<quint32> out;
        for (const EffectInstance::EffectCell &c : inst.effectiveCells(cols, rows))
            out.insert(c.fixtureId);
        return out;
    };
    QCOMPARE(cells(0), QSet<quint32>({ p->id(), white->id(), noDim->id() }));
    QCOMPARE(cells(1), QSet<quint32>({ p->id(), noDim->id() }));    // the ones that make colours

    EffectScript script, strobe, colour;
    QVERIFY2(script.load(kScripts + "catch.js"), qPrintable(script.lastError()));
    QVERIFY(script.wantsCaught());
    QVERIFY(strobe.load(kScripts + "strobe.js"));
    QVERIFY(!strobe.wantsCaught());
    QCOMPARE(EffectScriptCache::categoryForTypes(script.fixtureTypes()), QString("Dimmer"));
    QVERIFY2(colour.load(kScripts + "catch-color.js"), qPrintable(colour.lastError()));
    QCOMPARE(EffectScriptCache::categoryForTypes(colour.fixtureTypes()), QString("Color"));
}

namespace
{
/* A sweep over one par: a mover and a par in a layer with a colour and a
   Dimmer of 200, and Catch; the instance ticked by hand on a stage. */
struct Sweep
{
    Doc *doc;
    Fixture *spotF, *parF;
    QLCPalette *fx;
    Scene *scene;
    std::unique_ptr<EffectInstance> inst;
    std::unique_ptr<StageBeams> stage;
    qint64 ms = 0;

    Sweep(Doc *d, const QString &script, const QMap<QString, double> &params, bool layerDimmer = true)
        : doc(d)
    {
        spotF = spot(doc, pipeAt(doc, -3), 0, 0);
        parF = par(doc, pipeAt(doc, 0), 0, 40);
        lit(doc, spotF, 255, QColor(0, 0, 255));
        fx = effect(doc, script);
        for (auto it = params.constBegin(); it != params.constEnd(); ++it)
            fx->setEffectParamValue(it.key(), it.value());
        QList<QLCPalette *> pals{ look(doc, QLCPalette::Color, QColor(255, 0, 0)) };
        if (layerDimmer)
            pals << look(doc, QLCPalette::Dimmer, 200);
        scene = layer(doc, { spotF, parF }, pals << fx);
        inst.reset(new EffectInstance(doc, scene->id(), fx->id()));
        stage.reset(new StageBeams(doc));
        inst->setStageBeams(stage.get());
        inst->setOffStageClock(0);
        aim(false);
    }
    void aim(bool on) { point(doc, spotF, on ? QVector3D(0, 0, 0) : QVector3D(3.5f, 0, 0)); }
    /* Ticks for @p forMs, 20 ms at a time; what the last one writes the par. */
    QVector<int> run(int forMs)
    {
        for (int t = 0; t < forMs; t += 20)
        {
            ms += 20;
            stage->begin(ms);
            inst->setOffStageClock(ms);
            inst->runTick();
        }
        return written(*inst, parF);
    }
};
}

void LightCatch_Test::theParComesUpAsTheSweepPassesAndTrailsOff()
{
    Sweep s(m_doc, "catch.js", { { "trail", 1.0 }, { "fadeUp", 0.2 } });
    QCOMPARE(s.run(200).at(0), 0);                      // nothing on it: down
    s.aim(true);
    s.run(1000);                                        // the head there, and the fade up
    QCOMPARE(s.run(20).at(0), -1);                      // up: the layer's own level, nothing written
    s.aim(false);
    const int half = s.run(900).at(0);                  // the head off it, about half the trail
    QVERIFY2(half > 20 && half < 140, qPrintable(QString::number(half)));
    int last = half;
    for (int k = 0; k < 10; ++k)
    {
        const int now = s.run(100).at(0);
        QVERIFY(now <= last);
        last = now;
    }
    QCOMPARE(last, 0);
    // Its colour is never touched.
    QCOMPARE(s.run(20).mid(1), QVector<int>({ -1, -1, -1 }));
    // Nor is the light that moves.
    QCOMPARE(written(*s.inst, s.spotF), QVector<int>(6, -1));
}

void LightCatch_Test::duckGoesTheOtherWay()
{
    Sweep s(m_doc, "catch.js", { { "arrive", 1.0 }, { "under", 25.0 }, { "fadeUp", 0.1 }, { "trail", 0.1 } });
    QCOMPARE(s.run(200).at(0), -1);                     // the layer's own
    s.aim(true);
    QCOMPARE(s.run(1500).at(0), 50);                    // a quarter of 200
    s.aim(false);
    QCOMPARE(s.run(1500).at(0), -1);
}

void LightCatch_Test::neverBrighterThanTheLayer()
{
    Sweep s(m_doc, "catch.js", { { "away", 40.0 }, { "fadeUp", 0.5 }, { "trail", 0.5 } });
    QCOMPARE(s.run(200).at(0), 80);                     // 40% of the layer's 200
    for (bool on : { true, false, true, false })
    {
        s.aim(on);
        for (int k = 0; k < 40; ++k)
        {
            const int v = s.run(20).at(0);
            QVERIFY2(v >= -1 && v <= 200, qPrintable(QString::number(v)));
        }
    }
}

void LightCatch_Test::aLayerWithNoMoversCatchesAny()
{
    Sweep s(m_doc, "catch.js", { { "trail", 0.0 }, { "fadeUp", 0.0 } });
    // The par alone in a layer, the mover in another.
    s.scene->removeFixture(s.spotF->id());
    QCOMPARE(s.run(200).at(0), 0);
    s.aim(true);
    QCOMPARE(s.run(1000).at(0), -1);
    // A dark mover of its own: that is what it listens to, and it is dark.
    Fixture *dark = spot(m_doc, pipeAt(m_doc, -3), 2, 100);
    s.scene->addFixture(dark->id());
    QCOMPARE(s.run(1000).at(0), 0);
    // Any Moving Beam: the other layer's again.
    s.fx->setEffectParamValue("catches", 1);
    s.inst->reloadParamsFromPalette();
    s.aim(false);
    QCOMPARE(s.run(1000).at(0), 0);
    s.aim(true);
    QCOMPARE(s.run(1000).at(0), -1);
}

void LightCatch_Test::theParTakesTheBeamsColour()
{
    Sweep s(m_doc, "catch-color.js", { { "trail", 0.5 }, { "fadeUp", 0.0 } });
    QCOMPARE(s.run(200), QVector<int>(4, -1));          // the layer's red, as the layer shows it
    s.aim(true);
    QVector<int> got = s.run(1500);
    QCOMPARE(got.mid(1), QVector<int>({ 0, 0, 255 }));  // the beam's blue
    QCOMPARE(got.at(0), -1);                            // its level stays the layer's
    s.aim(false);
    bool between = false;
    for (int k = 0; k < 80; ++k)
    {
        got = s.run(20);
        between = between || (got.at(1) > 40 && got.at(3) > 40);
    }
    QVERIFY2(between, "it jumped back instead of fading");
    QCOMPARE(got, QVector<int>(4, -1));
}

void LightCatch_Test::answerInNumbers(EffectInstance &inst, bool on)
{
    inst.m_numberAnswers = on;
}

void LightCatch_Test::theNumbersAreTheObjects()
{
    // The same answers as numbers and as objects.
    for (const QString &script : { QString("catch.js"), QString("catch-color.js") })
    {
        QList<QVector<int>> frames[2];
        for (int numbers = 0; numbers < 2; ++numbers)
        {
            m_doc = new Doc(this);
            Sweep s(m_doc, script, { { "trail", 0.6 }, { "fadeUp", 0.3 } });
            answerInNumbers(*s.inst, numbers == 1);
            s.aim(true);
            for (int k = 0; k < 30; ++k)
                frames[numbers] << s.run(20);
            s.aim(false);
            for (int k = 0; k < 60; ++k)
                frames[numbers] << s.run(20);
        }
        QCOMPARE(frames[0], frames[1]);
        QVERIFY(QSet<QVector<int>>(frames[0].constBegin(), frames[0].constEnd()).size() > 10);
    }
}

/*****************************************************************************
 * In the runner, and in Blind
 *****************************************************************************/

namespace
{
int output(Doc *doc, const Fixture *f, int ch)
{
    return uchar(doc->inputOutputMap()->universe(0)->postGMValues()->at(int(f->address()) + ch));
}
/* A layer that puts @p f at @p at, lit blue. */
Scene *moverLayer(Doc *doc, Fixture *f, const QVector3D &at)
{
    Scene *s = new Scene(doc);
    s->setName("Spots");
    doc->addFunction(s);
    s->addFixture(f->id());
    const QHash<quint32, int> to = aimed(doc, f, at);
    for (auto it = to.constBegin(); it != to.constEnd(); ++it)
        s->setValue(f->id(), it.key(), uchar(it.value()));
    s->setValue(f->id(), 2, 255);
    s->setValue(f->id(), 5, 255);
    return s;
}
}

void LightCatch_Test::onStageFromTheOutput()
{
    m_doc->setMode(Doc::Operate);
    Fixture *s = spot(m_doc, pipeAt(m_doc, -3), 0, 0);
    Fixture *p = par(m_doc, pipeAt(m_doc, 0), 0, 40);
    QLCPalette *fx = effect(m_doc, "catch.js");
    fx->setEffectParamValue("trail", 0.0);
    fx->setEffectParamValue("fadeUp", 0.0);
    fx->setEffectParamValue("away", 10.0);
    Scene *pars = layer(m_doc, { p }, { look(m_doc, QLCPalette::Dimmer, 200), fx });
    Scene *on = moverLayer(m_doc, s, QVector3D(0, 0, 0)), *off = moverLayer(m_doc, s, QVector3D(3.5f, 0, 0));

    SteppedShow show(m_doc);
    off->start(m_doc->masterTimer(), FunctionParent::master());
    pars->start(m_doc->masterTimer(), FunctionParent::master());
    show.step(5);
    QCOMPARE(output(m_doc, p, 0), 20);              // the spot is elsewhere: 10%
    off->stop(FunctionParent::master());
    on->start(m_doc->masterTimer(), FunctionParent::master());
    const qint64 go = show.now();
    show.until([this, p]() { return output(m_doc, p, 0) == 200; }, 3000);
    QCOMPARE(output(m_doc, p, 0), 200);
    QVERIFY2(show.now() - go >= 100, qPrintable(QString("up %1 ms after GO: before the head could be there")
                                                .arg(show.now() - go)));
    // STOP: both let go, the par is not held up.
    on->stop(FunctionParent::master());
    pars->stop(FunctionParent::master());
    show.step(5);
    QCOMPARE(output(m_doc, p, 0), 0);
}

void LightCatch_Test::aSnapIsFollowedFromWhereTheHeadWas()
{
    /* One cue: the spot snaps onto the par and Catch starts, together. The
       head is still across the stage on the first frames. */
    m_doc->setMode(Doc::Operate);
    Fixture *s = spot(m_doc, pipeAt(m_doc, -3), 0, 0);
    Fixture *p = par(m_doc, pipeAt(m_doc, 0), 0, 40);
    QLCPalette *fx = effect(m_doc, "catch.js");
    fx->setEffectParamValue("trail", 0.0);
    fx->setEffectParamValue("fadeUp", 0.0);
    Scene *pars = layer(m_doc, { p }, { look(m_doc, QLCPalette::Dimmer, 200), fx });
    Scene *off = moverLayer(m_doc, s, QVector3D(-4, 0, 0)), *on = moverLayer(m_doc, s, QVector3D(0, 0, 0));
    SteppedShow show(m_doc);
    off->start(m_doc->masterTimer(), FunctionParent::master());
    show.step(5);
    off->stop(FunctionParent::master());
    on->start(m_doc->masterTimer(), FunctionParent::master());
    pars->start(m_doc->masterTimer(), FunctionParent::master());
    show.step(3);
    QCOMPARE(output(m_doc, s, 0), aimed(m_doc, s, QVector3D(0, 0, 0)).value(0));    // its DMX is there...
    QCOMPARE(output(m_doc, p, 0), 0);               // ...the head is not, so the par is not up
}

/* A Show Tree cue's effects fade in and out with it (Scene::FadeFollow).
   Catch part way in would let through a part of the layer's level: the pars
   glowed for the length of the cue's fade, with no beam near them. */
void LightCatch_Test::aCueFadeNeverShowsALightWithNoBeam()
{
    m_doc->setMode(Doc::Operate);
    Fixture *s = spot(m_doc, pipeAt(m_doc, -3), 0, 0);
    Fixture *p = par(m_doc, pipeAt(m_doc, 0), 0, 40);
    QLCPalette *fx = effect(m_doc, "catch.js");
    fx->setEffectParamValue("trail", 0.0);
    fx->setEffectParamValue("fadeUp", 0.0);
    // (The spot on its layer too: its beam counts parked.)
    Scene *pars = layer(m_doc, { s, p }, { look(m_doc, QLCPalette::Dimmer, 200), fx });
    pars->setPaletteFade(fx->id(), Scene::FadeFollow, Scene::FadeFollow);
    pars->setFadeInSpeed(600);
    pars->setFadeOutSpeed(600);
    Scene *on = moverLayer(m_doc, s, QVector3D(0, 0, 0)), *off = moverLayer(m_doc, s, QVector3D(3.5f, 0, 0));
    SteppedShow show(m_doc);

    off->start(m_doc->masterTimer(), FunctionParent::master());
    show.step(5);
    int most = 0;
    auto watch = [&](int steps) {
        for (int k = 0; k < steps; ++k)
        {
            show.step();
            most = qMax(most, output(m_doc, p, 0));
        }
    };
    pars->start(m_doc->masterTimer(), FunctionParent::master());
    watch(50);
    QVERIFY2(most == 0, qPrintable(QString("up to %1 as the cue came in").arg(most)));
    pars->stop(FunctionParent::master());
    watch(50);
    QVERIFY2(most == 0, qPrintable(QString("up to %1 as the cue went").arg(most)));

    // In the beam it comes in and goes out with the cue, the layer's level all the way.
    off->stop(FunctionParent::master());
    on->start(m_doc->masterTimer(), FunctionParent::master());
    show.step(100);
    int last = 0, step = 0;
    pars->start(m_doc->masterTimer(), FunctionParent::master());
    for (int k = 0; k < 50; ++k)
    {
        show.step();
        const int now = output(m_doc, p, 0);
        QVERIFY2(now >= last, "it went down as its cue came in");
        step = qMax(step, now - last);
        last = now;
    }
    QCOMPARE(last, 200);
    QVERIFY2(step < 30, qPrintable(QString("a jump of %1 as it came in").arg(step)));
    pars->stop(FunctionParent::master());
    step = 0;
    for (int k = 0; k < 50; ++k)
    {
        show.step();
        const int now = output(m_doc, p, 0);
        QVERIFY2(now <= last, "it came up as its cue went");
        step = qMax(step, last - now);
        last = now;
    }
    QCOMPARE(last, 0);
    QVERIFY2(step < 30, qPrintable(QString("a jump of %1 as it went").arg(step)));
}

/* A par already up when the cue adds Catch goes down to what it catches
   over the cue's fade, and back up when a later cue leaves it out. */
void LightCatch_Test::aLightThatWasUpEasesIntoItAndOut()
{
    m_doc->setMode(Doc::Operate);
    Fixture *s = spot(m_doc, pipeAt(m_doc, -3), 0, 0);
    Fixture *p = par(m_doc, pipeAt(m_doc, 0), 0, 40);
    QLCPalette *level = look(m_doc, QLCPalette::Dimmer, 200), *fx = effect(m_doc, "catch.js");
    fx->setEffectParamValue("trail", 0.0);
    fx->setEffectParamValue("fadeUp", 0.0);
    Scene *before = layer(m_doc, { p }, { level }), *with = layer(m_doc, { p }, { level, fx }),
          *after = layer(m_doc, { p }, { level });
    with->setPaletteFade(fx->id(), Scene::FadeFollow, Scene::FadeFollow);
    for (Scene *sc : { before, with, after })
    {
        sc->setFadeInSpeed(600);
        sc->setFadeOutSpeed(600);
    }
    Scene *off = moverLayer(m_doc, s, QVector3D(3.5f, 0, 0));
    SteppedShow show(m_doc);
    off->start(m_doc->masterTimer(), FunctionParent::master());
    before->start(m_doc->masterTimer(), FunctionParent::master());
    show.step(50);
    QCOMPARE(output(m_doc, p, 0), 200);

    auto go = [&](Scene *from, Scene *to, int want) {
        to->start(m_doc->masterTimer(), FunctionParent::master());
        from->stop(FunctionParent::master());
        int last = output(m_doc, p, 0), most = 0, wrong = 0;
        const bool up = want > last;
        for (int k = 0; k < 50; ++k)
        {
            show.step();
            const int now = output(m_doc, p, 0);
            most = qMax(most, qAbs(now - last));
            wrong = qMax(wrong, up ? last - now : now - last);
            last = now;
        }
        return last != want ? QString("ended at %1, not %2").arg(last).arg(want)
             : most > 30 ? QString("a jump of %1").arg(most)
             : wrong > 2 ? QString("the wrong way by %1").arg(wrong) : QString();
    };
    QString why = go(before, with, 0);
    QVERIFY2(why.isEmpty(), qPrintable("into it: " + why));
    why = go(with, after, 200);
    QVERIFY2(why.isEmpty(), qPrintable("out of it: " + why));
}

void LightCatch_Test::nothingIsWorkedOutWithoutACatch()
{
    m_doc->setMode(Doc::Operate);
    Fixture *s = spot(m_doc, pipeAt(m_doc, -3), 0, 0);
    Fixture *p = par(m_doc, pipeAt(m_doc, 0), 0, 40);
    Scene *on = moverLayer(m_doc, s, QVector3D(0, 0, 0));
    Scene *pars = layer(m_doc, { p }, { look(m_doc, QLCPalette::Dimmer, 200), effect(m_doc, "strobe.js") });
    SteppedShow show(m_doc);
    on->start(m_doc->masterTimer(), FunctionParent::master());
    pars->start(m_doc->masterTimer(), FunctionParent::master());
    show.step(10);
    QCOMPARE(m_doc->effectScriptRunner()->beamsWorkedOut(), quint64(0));
    Scene *more = layer(m_doc, { p }, { effect(m_doc, "catch.js") });
    more->start(m_doc->masterTimer(), FunctionParent::master());
    show.step(3);
    QVERIFY(m_doc->effectScriptRunner()->beamsWorkedOut() > 0);
}

void LightCatch_Test::blindReadsTheBlindLook()
{
    Fixture *s = spot(m_doc, pipeAt(m_doc, -3), 0, 0);
    Fixture *p = par(m_doc, pipeAt(m_doc, 0), 0, 40);
    QLCPalette *fx = effect(m_doc, "catch.js");
    fx->setEffectParamValue("trail", 0.0);
    fx->setEffectParamValue("fadeUp", 0.0);
    Scene *cue = layer(m_doc, { s, p }, { look(m_doc, QLCPalette::Dimmer, 200), fx });
    // The live stage: the spot is on the par. The blind look: it is not.
    lit(m_doc, s, 255, kWhite);
    point(m_doc, s, QVector3D(0, 0, 0));
    auto blindLook = [this, s, p](const QVector3D &at) {
        QByteArray spotV(6, '\0'), parV(4, '\0');
        const QHash<quint32, int> to = aimed(m_doc, s, at);
        for (auto it = to.constBegin(); it != to.constEnd(); ++it)
            spotV[int(it.key())] = char(it.value());
        for (int c = 2; c < 6; ++c)
            spotV[c] = char(255);
        parV[0] = char(200);
        return QHash<quint32, QByteArray>{ { s->id(), spotV }, { p->id(), parV } };
    };
    BlindEffects blind(m_doc);
    blind.setScenes({ cue->id() });
    QVERIFY(blind.wantsBeams());
    int got = -1;
    for (int k = 0; k < 5; ++k)
    {
        blind.advance(20);
        got = uchar(blind.apply(blindLook(QVector3D(3.5f, 0, 0))).value(p->id()).at(0));
    }
    QCOMPARE(got, 0);
    for (int k = 0; k < 100; ++k)
    {
        blind.advance(20);
        got = uchar(blind.apply(blindLook(QVector3D(0, 0, 0))).value(p->id()).at(0));
    }
    QCOMPARE(got, 200);
}

QTEST_MAIN(LightCatch_Test)
