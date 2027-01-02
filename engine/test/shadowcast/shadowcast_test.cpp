/*
  Q Light Controller Plus
  shadowcast_test.cpp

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

#include <QtTest>
#include <QtMath>
#include <cmath>
#include <memory>

#include "shadowcast_test.h"
#include "../common/steppedshow.h"
#include "effectscriptrunner.h"
#include "effectscriptcache.h"
#include "monitorproperties.h"
#include "qlcfixturedefcache.h"
#include "inputoutputmap.h"
#include "measurementunits.h"
#include "effectinstance.h"
#include "qlcfixturemode.h"
#include "qlcfixturehead.h"
#include "qlcfixturedef.h"
#include "stageplatform.h"
#include "effectscript.h"
#include "mastertimer.h"
#include "stagetarget.h"
#include "shadowcast.h"
#include "effectruns.h"
#include "qlcpalette.h"
#include "qlcchannel.h"
#include "universe.h"
#include "righeads.h"
#include "scenery.h"
#include "fixture.h"
#include "scene.h"
#include "doc.h"

/* The stage of these tests: a cyc 12 m wide and 6 m high across the stage at
   y = 0 (its face to the house, downstage positive), lights on the deck at
   y = 6 pointing up it, and the person between them. */

namespace
{
const QString kScripts = QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/";
const float kLamp = 0.3f;       // how high the pars are
const float kFront = 6.0f;      // how far they are from the cyc

/* A fixture on universe 1: a dimmer (@p dimmer) and red, green, blue
   (@p colour) in each of @p heads, with pan and tilt (@p mover). */
Fixture *add(Doc *doc, const QString &name, quint32 address, bool dimmer = true, bool colour = true,
             int heads = 1, bool mover = false, double lens = 60.0,
             QLCFixtureDef::FixtureType type = QLCFixtureDef::ColorChanger)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test");
    def->setModel(name);
    def->setType(type);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("std");
    quint32 at = 0;
    auto channel = [&](QLCChannel::Group group, QLCChannel::PrimaryColour c) {
        QLCChannel *ch = new QLCChannel();
        ch->setName(QString("Channel %1").arg(at));
        ch->setGroup(group);
        ch->setColour(c);
        ch->setControlByte(QLCChannel::MSB);
        def->addChannel(ch);
        mode->insertChannel(ch, at++);
    };
    if (dimmer)
        channel(QLCChannel::Intensity, QLCChannel::NoColour);
    const quint32 first = at;
    for (int h = 0; h < heads && colour; ++h)
        for (QLCChannel::PrimaryColour c : { QLCChannel::Red, QLCChannel::Green, QLCChannel::Blue })
            channel(QLCChannel::Intensity, c);
    if (mover)
    {
        channel(QLCChannel::Pan, QLCChannel::NoColour);
        channel(QLCChannel::Tilt, QLCChannel::NoColour);
    }
    QLCPhysical ph;
    ph.setWidth(200);
    ph.setHeight(200);
    ph.setDepth(200);
    ph.setLensDegreesMin(lens);
    ph.setLensDegreesMax(lens);
    ph.setFocusPanMax(540);
    ph.setFocusTiltMax(270);
    mode->setPhysical(ph);
    for (int h = 0; heads > 1 && h < heads; ++h)
    {
        QLCFixtureHead head;
        for (quint32 k = 0; k < 3; ++k)
            head.addChannel(first + quint32(h) * 3 + k);
        mode->insertHead(-1, head);
    }
    mode->cacheHeads();
    def->addMode(mode);
    doc->fixtureDefCache()->addFixtureDef(def);
    Fixture *f = new Fixture(doc);
    f->setName(name);
    f->setFixtureDefinition(def, mode);
    f->setUniverse(0);
    f->setAddress(address);
    return doc->addFixture(f) ? f : nullptr;
}

/* Put @p f with its middle at @p at, throwing upstage, @p up degrees over
   level. */
void place(Doc *doc, const Fixture *f, const QVector3D &at, float up = 25.0f)
{
    MonitorProperties *mp = doc->monitorProperties();
    // The plot has a free light by the corner of its 200 mm icon.
    mp->setFixturePosition(f->id(), 0, 0, QVector3D(at.x() * 1000 - 100, at.y() * 1000 - 100, at.z()));
    FixtureRigProps rp = mp->fixtureRigProps(f->id());
    rp.fixedAim = true;
    rp.panZeroDir = 180.0f;
    rp.aimDown = -up;
    mp->setFixtureRigProps(f->id(), rp);
}

Fixture *par(Doc *doc, const QString &name, float x, quint32 address, float up = 25.0f, double lens = 60.0)
{
    Fixture *f = add(doc, name, address, true, true, 1, false, lens);
    place(doc, f, QVector3D(x, kFront, kLamp), up);
    return f;
}

Scenery *sheet(Doc *doc, Scenery::Kind kind, const QString &name, float y, float high, float wide = 12.0f, float x = 0.0f)
{
    Scenery *s = doc->monitorProperties()->addScenery();
    s->setKind(kind);
    s->setName(name);
    s->setOriginX(x);
    s->setOriginY(y);
    s->setWidth(wide);
    s->setHeight(high);
    if (kind == Scenery::Wall)
        s->setThickness(0.1f);
    return s;
}

Scenery *cyc(Doc *doc) { return sheet(doc, Scenery::Cyclorama, "Cyc", 0.0f, 6.0f); }

StageTarget *person(Doc *doc, float x, float y, float tall = 1.75f)
{
    StageTarget *t = doc->monitorProperties()->addStageTarget();
    t->setName("Ada");
    t->setKind(StageTarget::Kind::Person);
    t->setPersonHeight(tall);
    t->setX(x);
    t->setY(y);
    return t;
}

ShadowCast::Plan plan(Doc *doc, const QList<Fixture *> &lights, float height, const StageTarget *who,
                      int what = ShadowCast::OneGiant)
{
    QList<quint32> ids;
    for (const Fixture *f : lights)
        ids << f->id();
    return ShadowCast(doc).plan(ids, what, height, ShadowCast::personAt(doc->monitorProperties(), who));
}

/* How far from a light at kLamp someone @p head high has to be, @p thrown from
   it to the cyc, for a shadow @p height high: similar triangles. */
float distanceFor(float height, float head, float thrown = kFront)
{
    return thrown * (head - kLamp) / (height - kLamp);
}

#define NEAR(a, b, by) QVERIFY2(qAbs(double(a) - double(b)) <= by, \
                                qPrintable(QString("%1, not %2").arg(double(a)).arg(double(b))))

QLCPalette *effect(Doc *doc, const QMap<QString, double> &params = {})
{
    QLCPalette *p = new QLCPalette(QLCPalette::Effect, doc);
    p->setName("Shadow");
    p->setScriptPath(kScripts + "shadow.js");
    p->setEffectParamValue(EffectRuns::runsKey(), 0);        // Loop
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

/* The Shadow of layer @p scene, ticked by hand. */
struct Ticked
{
    std::unique_ptr<EffectInstance> inst;
    qint64 ms = 0;
    Ticked(Doc *doc, const Scene *scene, const QLCPalette *fx)
        : inst(new EffectInstance(doc, scene->id(), fx->id()))
    {
        inst->setOffStageClock(0);
    }
    /* Half a second of ticks, the show's clock too: what is on the stage is
       looked at a few times a second. */
    void run()
    {
        static qint64 clock = 1000;
        for (int k = 0; k < 25; ++k)
        {
            ms += 20;
            clock += 20;
            ShowClock::setTestMs(clock);
            inst->setOffStageClock(ms);
            inst->runTick();
        }
        ShowClock::setTestMs(-1);
    }
    /* What it writes to each channel of @p f; -1: nothing. */
    QVector<int> on(const Fixture *f) const
    {
        QVector<int> out(int(f->channels()), -1);
        for (const EffectInstance::DmxWrite &w : inst->dmxWrites())
            if (w.fixtureId == f->id())
                out[int(w.channel)] = w.value;
        return out;
    }
    quint32 light() const
    {
        EffectInstance::Shadow s;
        return inst->shadow(s) && !s.plan.lights.isEmpty() ? s.plan.lights.first().fixture : UINT_MAX;
    }
};

const QVector<int> kLeft(4, -1);                    // nothing written: the layer's own
const QVector<int> kOut({ 0, -1, -1, -1 });         // its dimmer at 0
}

void ShadowCast_Test::init()
{
    m_doc = new Doc(this);
}

void ShadowCast_Test::cleanup()
{
    /* Not deleted: as LightCatch_Test, one Doc a test. */
    m_doc = nullptr;
}

/*****************************************************************************
 * The mark, and which light
 *****************************************************************************/

void ShadowCast_Test::theMarkGivesTheHeightAskedFor()
{
    cyc(m_doc);
    Fixture *p = par(m_doc, "Par 1", 0, 0);
    NEAR(RigHeads::fixtureCentre(m_doc, p->id()).y(), kFront, 0.001);
    StageTarget *who = person(m_doc, 0.6f, 2.0f);
    float before = 1e9f;
    for (float high : { 2.5f, 3.0f, 4.0f, 5.0f, 6.0f })
    {
        const ShadowCast::Plan got = plan(m_doc, { p }, high, who);
        QVERIFY2(got.there(), qPrintable(QString("%1 m: %2").arg(high).arg(int(got.problem))));
        QCOMPARE(got.lights.size(), 1);
        QCOMPARE(got.lights.first().fixture, p->id());
        QCOMPARE(got.lights.first().part, int(ShadowCast::All));
        // By hand: how far from the light, up the stage.
        const float from = kFront - got.mark.y();
        NEAR(from, distanceFor(high, 1.75f), 0.02);
        // They keep their place side to side, as far as the beam lets them.
        if (high < 5.0f)
            NEAR(got.mark.x(), 0.6, 0.03);
        QVERIFY(from < before);                 // taller is nearer the light
        before = from;
        // And standing there it is that tall.
        const ShadowCast::Landing on = ShadowCast(m_doc).landing(p->id(), got.mark, 1.75f);
        QVERIFY(on.lands);
        NEAR(on.height, high, 0.02);
        NEAR(got.shadow.height, high, 0.02);
        NEAR(got.walk, std::hypot(got.mark.x() - 0.6f, got.mark.y() - 2.0f), 0.001);
        // Where they stand: 4 m from the light, 6 to the cyc.
        NEAR(got.here.height, kLamp + 1.45 * 6.0 / 4.0, 0.02);
    }
}

void ShadowCast_Test::theLightThatAsksForTheLeastWalking()
{
    cyc(m_doc);
    QList<Fixture *> row;
    for (int i = 0; i < 6; ++i)
        row << par(m_doc, QString("Par %1").arg(i + 1), -5.0f + 2.0f * float(i), quint32(i * 10));
    StageTarget *who = person(m_doc, 1.1f, 3.0f);
    QCOMPARE(plan(m_doc, row, 4.0f, who).lights.first().fixture, row.at(3)->id());      // at x = 1
    who->setX(-3.2f);
    QCOMPARE(plan(m_doc, row, 4.0f, who).lights.first().fixture, row.at(1)->id());      // at x = -3
    // One further upstage asks for more of a walk than one in line.
    place(m_doc, row.at(1), QVector3D(-3.0f, 5.0f, kLamp));
    who->setY(kFront - distanceFor(4.0f, 1.75f));
    const quint32 got = plan(m_doc, row, 4.0f, who).lights.first().fixture;
    QVERIFY2(got == row.at(0)->id() || got == row.at(2)->id(), qPrintable(m_doc->fixture(got)->name()));
}

void ShadowCast_Test::aRiserUnderTheirFeetCounts()
{
    cyc(m_doc);
    Fixture *p = par(m_doc, "Par", 0, 0);
    StageTarget *who = person(m_doc, 0, 3.0f);
    // A riser 40 cm high, right across where they'd stand for 4 m.
    StagePlatform *r = m_doc->monitorProperties()->addPlatform();
    r->setOriginX(-3.0f);
    r->setOriginY(2.0f);
    r->setWidth(6.0f);
    r->setDepth(2.4f);
    r->setHeight(0.4f);
    const ShadowCast::Plan got = plan(m_doc, { p }, 4.0f, who);
    QVERIFY(got.there());
    NEAR(got.mark.z(), 0.4, 0.001);
    NEAR(kFront - got.mark.y(), distanceFor(4.0f, 2.15f), 0.02);
    // In front of it, for 5.9 m, they stay on the deck: by their own height.
    who->setY(4.7f);
    const ShadowCast::Plan off = plan(m_doc, { p }, 5.9f, who);
    QVERIFY(off.there());
    NEAR(off.mark.z(), 0.0, 0.001);
    NEAR(kFront - off.mark.y(), distanceFor(5.9f, 1.75f), 0.03);
}

void ShadowCast_Test::theShadowFallsOnWhatIsThere()
{
    Scenery *back = cyc(m_doc);
    Fixture *p = par(m_doc, "Par", 0, 0);
    StageTarget *who = person(m_doc, 0, 4.5f);
    QCOMPARE(plan(m_doc, { p }, 4.0f, who).shadow.screen, back->id());
    // A traveler closed 2 m in front of the cyc.
    Scenery *trav = sheet(m_doc, Scenery::Traveler, "Traveler", 2.0f, 7.0f);
    trav->setState(Scenery::Closed);
    const ShadowCast::Plan on = plan(m_doc, { p }, 4.0f, who);
    QCOMPARE(on.shadow.screen, trav->id());
    NEAR(kFront - on.mark.y(), distanceFor(4.0f, 1.75f, 4.0f), 0.02);
    trav->setState(Scenery::Flown);
    QCOMPARE(plan(m_doc, { p }, 4.0f, who).shadow.screen, back->id());
    // A low wall is stepped over by the shadow, not stood in for the cyc.
    sheet(m_doc, Scenery::Wall, "Planter", 1.0f, 0.5f);
    const ShadowCast::Plan over = plan(m_doc, { p }, 4.0f, who);
    QVERIFY(over.there());
    QCOMPARE(over.shadow.screen, back->id());
}

void ShadowCast_Test::theBackOfADrapeIsNotSeen()
{
    // A light upstage throwing at the house: onto a closed main drape's back.
    Fixture *p = add(m_doc, "Back Par", 0);
    place(m_doc, p, QVector3D(0, 0, kLamp));
    FixtureRigProps rp = m_doc->monitorProperties()->fixtureRigProps(p->id());
    rp.panZeroDir = 0.0f;
    m_doc->monitorProperties()->setFixtureRigProps(p->id(), rp);
    StageTarget *who = person(m_doc, 0, 2.0f);
    Scenery *front = sheet(m_doc, Scenery::MainDrape, "Main", 6.0f, 6.0f);
    front->setState(Scenery::Closed);
    QCOMPARE(int(plan(m_doc, { p }, 4.0f, who).problem), int(ShadowCast::NoScreen));
    // A scrim lets it through: shadow play.
    front->setKind(Scenery::Scrim);
    const ShadowCast::Plan got = plan(m_doc, { p }, 4.0f, who);
    QVERIFY(got.there());
    NEAR(got.mark.y(), distanceFor(4.0f, 1.75f), 0.02);
}

void ShadowCast_Test::somethingInTheWay()
{
    cyc(m_doc);
    Fixture *a = par(m_doc, "Behind the wall", -3, 0), *b = par(m_doc, "Clear", 3, 10);
    // A wall right in front of the first, as high as they are.
    sheet(m_doc, Scenery::Wall, "Flat", 5.6f, 2.5f, 5.0f, -3.0f);
    StageTarget *who = person(m_doc, -3, 3.0f);
    QCOMPARE(int(plan(m_doc, { a }, 3.0f, who).problem), int(ShadowCast::InTheWay));
    QCOMPARE(plan(m_doc, { a, b }, 3.0f, who).lights.first().fixture, b->id());
}

void ShadowCast_Test::aLightWhoseBeamIsTooLow()
{
    cyc(m_doc);
    // 5 m: the head is about 38 degrees up from the light. Level, 20 wide.
    Fixture *low = par(m_doc, "Low", 0, 0, 0.0f, 20.0);
    StageTarget *who = person(m_doc, 0, 3.0f);
    const float d = distanceFor(5.0f, 1.75f);
    const double up = qRadiansToDegrees(std::atan2(1.45, double(d)));
    ShadowCast::Plan got = plan(m_doc, { low }, 5.0f, who);
    QVERIFY(got.there());
    QCOMPARE(int(got.aim), int(ShadowCast::Short));
    NEAR(got.tilt, up - 12.5, 0.6);             // 10 either side, and a quarter more
    // Tilted up by that, it covers them.
    place(m_doc, low, QVector3D(0, kFront, kLamp), got.tilt + 1.0f);
    QCOMPARE(int(plan(m_doc, { low }, 5.0f, who).aim), int(ShadowCast::Covers));
    // Pointing at the house; and one nobody pointed.
    place(m_doc, low, QVector3D(0, kFront, kLamp), 0.0f);
    FixtureRigProps rp = m_doc->monitorProperties()->fixtureRigProps(low->id());
    rp.panZeroDir = 0.0f;
    m_doc->monitorProperties()->setFixtureRigProps(low->id(), rp);
    QCOMPARE(int(plan(m_doc, { low }, 5.0f, who).aim), int(ShadowCast::Away));
    rp.fixedAim = false;
    m_doc->monitorProperties()->setFixtureRigProps(low->id(), rp);
    QCOMPARE(int(plan(m_doc, { low }, 5.0f, who).aim), int(ShadowCast::Unpointed));
    // One that covers them is used first, a longer walk or not.
    Fixture *wide = par(m_doc, "Wide", 4, 10);
    got = plan(m_doc, { low, wide }, 5.0f, who);
    QCOMPARE(got.lights.first().fixture, wide->id());
    QCOMPARE(int(got.aim), int(ShadowCast::Covers));
}

void ShadowCast_Test::aLightOverTheirHead()
{
    cyc(m_doc);
    Fixture *hung = add(m_doc, "Hung", 0);
    place(m_doc, hung, QVector3D(0, kFront, 5.0f), -30.0f);
    StageTarget *who = person(m_doc, 0, 1.0f);
    const ShadowCast::Plan no = plan(m_doc, { hung }, 4.0f, who);
    QCOMPARE(int(no.problem), int(ShadowCast::LightsAbove));
    QCOMPARE(no.lights.size(), 1);              // it still plays, alone
    // Shorter than they are: 1 m, close to the cyc.
    const ShadowCast::Plan got = plan(m_doc, { hung }, 1.0f, who);
    QVERIFY(got.there());
    NEAR(got.shadow.height, 1.0, 0.02);
    NEAR(kFront - got.mark.y(), 6.0 * (5.0 - 1.75) / (5.0 - 1.0), 0.02);
    // And a light on the floor can't do that.
    QCOMPARE(int(plan(m_doc, { par(m_doc, "Floor", 0, 10) }, 1.0f, who).problem), int(ShadowCast::LightsBelow));
}

void ShadowCast_Test::whenThereIsNoMark()
{
    Fixture *a = par(m_doc, "A", -4, 0), *b = par(m_doc, "B", 1, 10);
    StageTarget *who = person(m_doc, 1, 3.0f);
    ShadowCast::Plan got = plan(m_doc, { a, b }, 4.0f, who);
    QCOMPARE(int(got.problem), int(ShadowCast::NoScreen));
    QCOMPARE(got.lights.size(), 1);
    QCOMPARE(got.lights.first().fixture, b->id());      // the one that faces them
    cyc(m_doc);
    QVERIFY(plan(m_doc, { a, b }, 4.0f, who).there());
    // As tall as standing on the light would make it, and no taller.
    got = plan(m_doc, { b }, 40.0f, who);
    QCOMPARE(int(got.problem), int(ShadowCast::TooTall));
    // (Straight up the stage, and more toward a corner of the cyc, further off.)
    QVERIFY2(got.limit > kLamp + 1.45 * kFront / ShadowCast::nearLight() && got.limit < 23.0f,
             qPrintable(QString::number(got.limit)));
    QVERIFY(plan(m_doc, { b }, got.limit * 0.95f, who).there());
    got = plan(m_doc, { b }, 1.78f, who);
    QCOMPARE(int(got.problem), int(ShadowCast::TooShort));
    NEAR(got.limit, kLamp + 1.45 * kFront / (kFront - ShadowCast::nearScreen()), 0.03);
    QCOMPARE(int(plan(m_doc, {}, 4.0f, who).problem), int(ShadowCast::NoLights));
}

void ShadowCast_Test::tallerThanTheCyc()
{
    Scenery *back = cyc(m_doc);
    Fixture *p = par(m_doc, "Par", 0, 0, 40.0f);
    const ShadowCast::Plan got = plan(m_doc, { p }, 8.0f, person(m_doc, 0, 3.0f));
    QVERIFY(got.there());
    QVERIFY(got.shadow.overTop);
    QCOMPARE(got.shadow.screen, back->id());
    NEAR(got.shadow.screenTop, 6.0, 0.001);
    NEAR(got.shadow.height, 8.0, 0.02);
    NEAR(kFront - got.mark.y(), distanceFor(8.0f, 1.75f), 0.02);
}

void ShadowCast_Test::nobodyPickedIsSomeoneOfAUsualHeight()
{
    cyc(m_doc);
    Fixture *p = par(m_doc, "Par", 0, 0);
    const MonitorProperties *mp = m_doc->monitorProperties();
    const ShadowCast::Person nobody = ShadowCast::personAt(mp, nullptr);
    QVERIFY(!nobody.there);
    NEAR(nobody.tall, StageTarget::defaultPersonHeight(), 0.001);
    const ShadowCast::Plan got = plan(m_doc, { p }, 4.0f, nullptr);
    QVERIFY(got.there());
    NEAR(kFront - got.mark.y(), distanceFor(4.0f, 1.75f), 0.02);
    // A child stands nearer the light for the same shadow.
    const ShadowCast::Plan child = plan(m_doc, { p }, 4.0f, person(m_doc, 0, 3, 1.2f));
    NEAR(kFront - child.mark.y(), distanceFor(4.0f, 1.2f), 0.02);
    // A mark on the floor stands for someone of a usual height.
    StageTarget *mark = person(m_doc, 0, 3, 1.2f);
    mark->setKind(StageTarget::Kind::None);
    NEAR(ShadowCast::personAt(mp, mark).tall, StageTarget::defaultPersonHeight(), 0.001);
}

void ShadowCast_Test::whichLightsThrowOne()
{
    Fixture *p = par(m_doc, "Par", 0, 0), *bar = add(m_doc, "Bar", 10, true, true, 8),
            *mover = add(m_doc, "Mover", 50, true, true, 1, true),
            *laser = add(m_doc, "Laser", 60, true, true, 1, false, 5.0, QLCFixtureDef::Laser),
            *haze = add(m_doc, "Hazer", 70, true, false, 1, false, 0.0, QLCFixtureDef::Hazer),
            *white = add(m_doc, "White", 80, true, false);
    QVERIFY(ShadowCast::casts(p));
    QVERIFY(ShadowCast::casts(white));
    QVERIFY(!ShadowCast::casts(bar));
    QVERIFY(!ShadowCast::casts(mover));
    QVERIFY(!ShadowCast::casts(laser));
    QVERIFY(!ShadowCast::casts(haze));
    QVERIFY(!ShadowCast::casts(nullptr));
    QVERIFY(ShadowCast::mixes(p));
    QVERIFY(!ShadowCast::mixes(white));

    EffectScript script, other;
    QVERIFY2(script.load(kScripts + "shadow.js"), qPrintable(script.lastError()));
    QVERIFY(script.wantsShadow() && script.givesShare() && !script.wantsCaught());
    QCOMPARE(EffectScriptCache::categoryForTypes(script.fixtureTypes()), QString("Dimmer"));
    QVERIFY(other.load(kScripts + "strobe.js"));
    QVERIFY(!other.wantsShadow() && !other.givesShare());
}

void ShadowCast_Test::threeLightsShareTheColour()
{
    cyc(m_doc);
    QList<Fixture *> row;
    for (int i = 0; i < 5; ++i)
        row << par(m_doc, QString("Par %1").arg(i + 1), -2.0f + float(i), quint32(i * 10));
    StageTarget *who = person(m_doc, 0.1f, 3.5f);
    ShadowCast::Plan got = plan(m_doc, row, 3.0f, who, ShadowCast::InColor);
    QVERIFY(got.there());
    QCOMPARE(got.lights.size(), 3);
    // The one in front of them and the two beside it, one part each.
    QCOMPARE(got.lights.first().fixture, row.at(2)->id());
    int sum = 0;
    for (const ShadowCast::Light &l : std::as_const(got.lights))
    {
        QVERIFY(l.part == ShadowCast::Red || l.part == ShadowCast::Green || l.part == ShadowCast::Blue);
        QCOMPARE(sum & l.part, 0);
        sum |= l.part;
    }
    QCOMPARE(sum, int(ShadowCast::All));
    QCOMPARE(got.partOf(row.at(2)->id()), int(ShadowCast::Green));      // the middle one
    QCOMPARE(got.partOf(row.at(0)->id()), int(ShadowCast::Dark));
    // On the mark all three are as tall: the row is level with the cyc.
    for (const ShadowCast::Light &l : std::as_const(got.lights))
        NEAR(ShadowCast(m_doc).landing(l.fixture, got.mark, 1.75f).height, 3.0, 0.03);

    got = plan(m_doc, { row.at(1), row.at(2) }, 3.0f, who, ShadowCast::InColor);
    QCOMPARE(got.lights.size(), 2);
    QCOMPARE(got.lights.at(0).part + got.lights.at(1).part, int(ShadowCast::All));
    // Two in one place throw one shadow.
    Fixture *twin = par(m_doc, "Twin", 0.1f, 60);
    got = plan(m_doc, { row.at(2), twin }, 3.0f, who, ShadowCast::InColor);
    QCOMPARE(got.lights.size(), 1);
    QCOMPARE(got.lights.first().part, int(ShadowCast::All));
    // Lights with no colour of their own are not in it...
    Fixture *white = add(m_doc, "White", 70, true, false);
    place(m_doc, white, QVector3D(0.1f, kFront, kLamp));
    got = plan(m_doc, { white, row.at(1), row.at(2), row.at(3) }, 3.0f, who, ShadowCast::InColor);
    QCOMPARE(got.partOf(white->id()), int(ShadowCast::Dark));
    QCOMPARE(got.lights.size(), 3);
    // ... but alone it is still a shadow.
    got = plan(m_doc, { white }, 3.0f, who, ShadowCast::InColor);
    QCOMPARE(got.lights.size(), 1);
    QCOMPARE(got.lights.first().part, int(ShadowCast::All));
}

void ShadowCast_Test::inTheShowsUnits()
{
    const MeasurementUnits::LengthUnit was = MeasurementUnits::preferredLength();
    cyc(m_doc);
    Fixture *p = par(m_doc, "Par 7", 0, 0, 40.0f);
    StageTarget *who = person(m_doc, 0, 3.0f);
    const ShadowCast::Plan got = plan(m_doc, { p }, 8.0f, who);
    MeasurementUnits::setPreferredLength(MeasurementUnits::Feet);
    QStringList said = ShadowCast::remarks(m_doc, got, ShadowCast::OneGiant, 8.0f, "Ada");
    QCOMPARE(said.size(), 1);
    QVERIFY2(said.first().contains("Cyc") && said.first().contains(ShadowCast::about(6.0))
             && !said.first().contains(" m"), qPrintable(said.first()));
    MeasurementUnits::setPreferredLength(MeasurementUnits::Metres);
    said = ShadowCast::remarks(m_doc, got, ShadowCast::OneGiant, 8.0f, "Ada");
    QVERIFY2(said.first().contains(ShadowCast::about(6.0)), qPrintable(said.first()));
    // Asked for colour with one light: it says so, by why.
    said = ShadowCast::remarks(m_doc, plan(m_doc, { p }, 4.0f, who, ShadowCast::InColor), ShadowCast::InColor, 4.0f, "Ada");
    QCOMPARE(said.size(), 1);
    QVERIFY(said.first().contains("one shadow"));
    // Nothing to say of a plain one.
    QVERIFY(ShadowCast::remarks(m_doc, plan(m_doc, { p }, 4.0f, who), ShadowCast::OneGiant, 4.0f, "Ada").isEmpty());
    MeasurementUnits::setPreferredLength(was);
}

/*****************************************************************************
 * The effect
 *****************************************************************************/

void ShadowCast_Test::oneLightStaysTheRestGoDark()
{
    cyc(m_doc);
    Fixture *a = par(m_doc, "A", -3, 0), *b = par(m_doc, "B", 0, 10), *c = par(m_doc, "C", 3, 20);
    StageTarget *who = person(m_doc, 0.2f, 3.0f);
    QLCPalette *fx = effect(m_doc, { { "height", 400 } });
    Scene *s = layer(m_doc, { a, b, c }, { look(m_doc, QLCPalette::Color, QColor(255, 160, 40)),
                                          look(m_doc, QLCPalette::Dimmer, 200), aimAt(m_doc, who), fx });
    Ticked t(m_doc, s, fx);
    t.run();
    QCOMPARE(t.on(b), kLeft);
    QCOMPARE(t.on(a), kOut);
    QCOMPARE(t.on(c), kOut);
    // The others can keep a share of the layer's level: a fifth of 200.
    fx->setEffectParamValue("rest", 20);
    t.inst->reloadParamsFromPalette();
    t.run();
    QCOMPARE(t.on(a), QVector<int>({ 40, -1, -1, -1 }));
    QCOMPARE(t.on(b), kLeft);
}

void ShadowCast_Test::thePartsAddUpToTheLayersColour()
{
    cyc(m_doc);
    QList<Fixture *> row;
    for (int i = 0; i < 3; ++i)
        row << par(m_doc, QString("Par %1").arg(i + 1), -1.0f + float(i), quint32(i * 10));
    StageTarget *who = person(m_doc, 0, 3.5f);
    QLCPalette *fx = effect(m_doc, { { "height", 300 }, { "what", 1 } });
    QLCPalette *colour = look(m_doc, QLCPalette::Color, QColor(255, 160, 40));
    Scene *s = layer(m_doc, row, { colour, look(m_doc, QLCPalette::Dimmer, 200), aimAt(m_doc, who), fx });
    auto sum = [&row](const Ticked &t) {
        QVector<int> all(3, 0);
        for (const Fixture *f : row)
            for (int c = 0; c < 3; ++c)
                all[c] += qMax(0, t.on(f).at(1 + c));
        return all;
    };
    Ticked amber(m_doc, s, fx);
    amber.run();
    QCOMPARE(sum(amber), QVector<int>({ 255, 160, 40 }));
    for (const Fixture *f : std::as_const(row))
    {
        // One part each, and none of them brighter than the layer: no dimmer written.
        const QVector<int> v = amber.on(f);
        QCOMPARE(v.at(0), -1);
        QCOMPARE((v.at(1) > 0) + (v.at(2) > 0) + (v.at(3) > 0), 1);
    }
    // No colour in the layer: white, shared.
    s->removePalette(colour->id());
    Ticked white(m_doc, s, fx);
    white.run();
    QCOMPARE(sum(white), QVector<int>({ 255, 255, 255 }));
    // Pure red has one part: the other two lights are out, not left on.
    s->addPalette(look(m_doc, QLCPalette::Color, QColor(255, 0, 0))->id());
    Ticked red(m_doc, s, fx);
    red.run();
    QCOMPARE(sum(red), QVector<int>({ 255, 0, 0 }));
    int out = 0;
    for (const Fixture *f : std::as_const(row))
        out += red.on(f).at(0) == 0;
    QCOMPARE(out, 2);
}

void ShadowCast_Test::aBarInTheLayerGoesDarkToo()
{
    cyc(m_doc);
    Fixture *p = par(m_doc, "Par", 0, 0), *bar = add(m_doc, "Bar", 10, true, true, 4),
            *mover = add(m_doc, "Mover", 50, true, true, 1, true);
    place(m_doc, bar, QVector3D(2, kFront, kLamp));
    StageTarget *who = person(m_doc, 0, 3);
    QLCPalette *fx = effect(m_doc, { { "height", 400 } });
    Scene *s = layer(m_doc, { p, bar, mover }, { look(m_doc, QLCPalette::Color, QColor(200, 100, 50)),
                                                look(m_doc, QLCPalette::Dimmer, 255), aimAt(m_doc, who), fx });
    Ticked t(m_doc, s, fx);
    t.run();
    QCOMPARE(t.on(p), kLeft);
    // Its cells: each red, green and blue out.
    const QVector<int> cells = t.on(bar);
    for (int c = 1; c < cells.size(); ++c)
        QCOMPARE(cells.at(c), 0);
    QCOMPARE(t.on(mover), QVector<int>(6, -1));     // a moving light is not its business
}

void ShadowCast_Test::noLightThatCanLeavesTheLayerAlone()
{
    cyc(m_doc);
    Fixture *bar = add(m_doc, "Bar", 10, true, true, 4);
    place(m_doc, bar, QVector3D(2, kFront, kLamp));
    QLCPalette *fx = effect(m_doc);
    Scene *s = layer(m_doc, { bar }, { look(m_doc, QLCPalette::Dimmer, 255), fx });
    Ticked t(m_doc, s, fx);
    t.run();
    QCOMPARE(t.on(bar), QVector<int>(13, -1));
}

void ShadowCast_Test::theLightStaysWhileThePersonWalks()
{
    cyc(m_doc);
    Fixture *a = par(m_doc, "A", -3, 0), *b = par(m_doc, "B", 3, 10);
    StageTarget *who = person(m_doc, -3, 3);
    QLCPalette *fx = effect(m_doc, { { "height", 400 } });
    Scene *s = layer(m_doc, { a, b }, { look(m_doc, QLCPalette::Dimmer, 200), aimAt(m_doc, who), fx });
    Ticked t(m_doc, s, fx);
    t.run();
    QCOMPARE(t.light(), a->id());
    // Flown across by a follow spot, or walked there in a later cue.
    MonitorProperties *mp = m_doc->monitorProperties();
    who->fly(MonitorProperties::defaultBlocking(), QVector3D(3, 3, 0));
    t.run();
    QCOMPARE(t.light(), a->id());
    who->land();
    const quint32 set = mp->addBlockingSet("Chorus");
    mp->setTargetPositionIn(who, set, QVector3D(3, 3, 0));
    mp->setLiveBlocking(set);
    t.run();
    QCOMPARE(t.light(), a->id());
    // A new start there takes the one in front of them; and so does moving
    // their place in the cue it plays in.
    Ticked next(m_doc, s, fx);
    next.run();
    QCOMPARE(next.light(), b->id());
    mp->setTargetPositionIn(who, set, QVector3D(-3, 3, 0));
    next.run();
    QCOMPARE(next.light(), a->id());
    mp->setLiveBlocking(MonitorProperties::defaultBlocking());
}

void ShadowCast_Test::aCurtainThatClosesPicksAgain()
{
    cyc(m_doc);
    // A half traveler, 3 m wide, in front of the first light only.
    Fixture *a = par(m_doc, "A", -3, 0), *b = par(m_doc, "B", 3, 10);
    Scenery *trav = sheet(m_doc, Scenery::Traveler, "Traveler", 5.7f, 5.0f, 5.0f, -3.0f);
    trav->setState(Scenery::Flown);
    StageTarget *who = person(m_doc, -3, 3);
    QLCPalette *fx = effect(m_doc, { { "height", 400 } });
    Scene *s = layer(m_doc, { a, b }, { look(m_doc, QLCPalette::Dimmer, 200), aimAt(m_doc, who), fx });
    Ticked t(m_doc, s, fx);
    t.run();
    QCOMPARE(t.light(), a->id());
    trav->setState(Scenery::Closed);                // right over the light
    t.run();
    QCOMPARE(t.light(), b->id());
    trav->setState(Scenery::Flown);                 // out of the way again: it stays
    t.run();
    QCOMPARE(t.light(), b->id());
}

/*****************************************************************************
 * In the runner
 *****************************************************************************/

namespace
{
int output(Doc *doc, const Fixture *f, int ch)
{
    return uchar(doc->inputOutputMap()->universe(0)->postGMValues()->at(int(f->address()) + ch));
}
}

void ShadowCast_Test::aCueFadeNeverShowsTheOtherLights()
{
    m_doc->setMode(Doc::Operate);
    cyc(m_doc);
    Fixture *a = par(m_doc, "A", 0, 0), *b = par(m_doc, "B", 3, 10);
    StageTarget *who = person(m_doc, 0, 3);
    QLCPalette *fx = effect(m_doc, { { "height", 400 } });
    Scene *cue = layer(m_doc, { a, b }, { look(m_doc, QLCPalette::Dimmer, 200), aimAt(m_doc, who), fx });
    cue->setPaletteFade(fx->id(), Scene::FadeFollow, Scene::FadeFollow);
    cue->setFadeInSpeed(600);
    cue->setFadeOutSpeed(600);
    SteppedShow show(m_doc);
    show.step(3);
    int most = 0, last = 0;
    cue->start(m_doc->masterTimer(), FunctionParent::master());
    for (int k = 0; k < 50; ++k)
    {
        show.step();
        most = qMax(most, output(m_doc, b, 0));
        QVERIFY2(output(m_doc, a, 0) >= last, "the light went down as its cue came in");
        last = output(m_doc, a, 0);
    }
    QCOMPARE(last, 200);
    QVERIFY2(most == 0, qPrintable(QString("the other light up to %1 as the cue came in").arg(most)));
    cue->stop(FunctionParent::master());
    for (int k = 0; k < 50; ++k)
    {
        show.step();
        most = qMax(most, output(m_doc, b, 0));
        QVERIFY2(output(m_doc, a, 0) <= last, "the light came up as its cue went");
        last = output(m_doc, a, 0);
    }
    QCOMPARE(last, 0);
    QVERIFY2(most == 0, qPrintable(QString("the other light up to %1 as the cue went").arg(most)));
}

void ShadowCast_Test::theRunnerSaysWhichShadowsPlay()
{
    m_doc->setMode(Doc::Operate);
    cyc(m_doc);
    Fixture *a = par(m_doc, "A", 0, 0);
    StageTarget *who = person(m_doc, 0, 3);
    QLCPalette *fx = effect(m_doc, { { "height", 400 } });
    Scene *cue = layer(m_doc, { a }, { look(m_doc, QLCPalette::Dimmer, 200), aimAt(m_doc, who), fx });
    SteppedShow show(m_doc);
    QVERIFY(m_doc->effectScriptRunner()->shadows().isEmpty());
    cue->start(m_doc->masterTimer(), FunctionParent::master());
    show.step(5);
    const QList<EffectInstance::Shadow> playing = m_doc->effectScriptRunner()->shadows();
    QCOMPARE(playing.size(), 1);
    QCOMPARE(playing.first().palette, fx->id());
    QCOMPARE(playing.first().scenes, QList<quint32>({ cue->id() }));
    QCOMPARE(playing.first().target, who->id());
    NEAR(playing.first().height, 4.0, 0.001);
    QCOMPARE(playing.first().plan.lights.first().fixture, a->id());
    cue->stop(FunctionParent::master());
    show.step(50);
    QVERIFY(m_doc->effectScriptRunner()->shadows().isEmpty());
}

void ShadowCast_Test::nothingIsWorkedOutWithoutOne()
{
    m_doc->setMode(Doc::Operate);
    cyc(m_doc);
    Fixture *a = par(m_doc, "A", 0, 0);
    StageTarget *who = person(m_doc, 0, 3);
    QLCPalette *strobe = effect(m_doc);
    strobe->setScriptPath(kScripts + "strobe.js");
    Scene *plain = layer(m_doc, { a }, { look(m_doc, QLCPalette::Dimmer, 200), aimAt(m_doc, who), strobe });
    SteppedShow show(m_doc);
    const quint64 before = ShadowCast::workedOut();
    plain->start(m_doc->masterTimer(), FunctionParent::master());
    show.step(30);
    QCOMPARE(ShadowCast::workedOut(), before);
    // With one, once: not a tick.
    Scene *cue = layer(m_doc, { a }, { aimAt(m_doc, who), effect(m_doc) });
    cue->start(m_doc->masterTimer(), FunctionParent::master());
    show.step(100);
    QCOMPARE(ShadowCast::workedOut(), before + 1);
}

QTEST_MAIN(ShadowCast_Test)
