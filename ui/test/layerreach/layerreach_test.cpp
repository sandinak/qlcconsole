/*
  Q Light Controller Plus
  layerreach_test.cpp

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

#include "showtreecontroller.h"
#include "monitorproperties.h"
#include "qlcfixturemode.h"
#include "layerreach_test.h"
#include "qlcfixturedef.h"
#include "beamlanding.h"
#include "stagetarget.h"
#include "fixturegroup.h"
#include "layerreach.h"
#include "qlcchannel.h"
#include "fixture.h"
#include "doc.h"

using namespace ShowTree;

void LayerReach_Test::init()
{
    m_doc = new Doc(this);
    m_doc->monitorProperties()->setGridSize(QVector3D(12, 6, 9));
}

void LayerReach_Test::cleanup()
{
    delete m_doc;
    m_doc = nullptr;
}

Fixture *LayerReach_Test::light(const QString &name, const QList<int> &groups, int type, const QStringList &names)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test");
    def->setModel(name);
    def->setType(QLCFixtureDef::FixtureType(type));
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("Mode");
    QLCFixtureHead head;
    for (int i = 0; i < groups.count(); ++i)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(names.value(i, QString("Ch %1").arg(i + 1)));
        ch->setGroup(QLCChannel::Group(groups.at(i)));
        ch->setControlByte(QLCChannel::MSB);
        def->addChannel(ch);
        mode->insertChannel(ch, i);
        head.addChannel(quint32(i));
    }
    mode->insertHead(-1, head);
    def->addMode(mode);
    Fixture *fxi = new Fixture(m_doc);
    fxi->setName(name);
    fxi->setFixtureDefinition(def, mode);
    fxi->setAddress(quint32(m_doc->fixtures().count()) * 20);
    m_doc->addFixture(fxi);
    return fxi;
}

void LayerReach_Test::hang(const Fixture *fixture, double x, double y, double bearing, double down)
{
    MonitorProperties *mp = m_doc->monitorProperties();
    mp->setFixturePosition(fixture->id(), 0, 0, QVector3D(float(x * 1000), float(y * 1000), 5.0f));
    FixtureRigProps rp = mp->fixtureRigProps(fixture->id());
    rp.fixedAim = true;
    rp.panZeroDir = float(bearing);
    rp.aimDown = float(down);
    mp->setFixtureRigProps(fixture->id(), rp);
}

static Target of(const QList<quint32> &fixtures)
{
    Target t;
    t.fixtures = fixtures;
    return t;
}

void LayerReach_Test::whatTheyLackIsOneSentence()
{
    QCOMPARE(LayerReach::noneOfThese({}, 4), QString());
    QCOMPARE(LayerReach::noneOfThese({ KeyGobo }, 4), QString("These lights have no gobo."));
    QCOMPARE(LayerReach::noneOfThese({ KeyGobo, KeyZoom }, 1), QString("This light has no gobo or zoom."));
    QCOMPARE(LayerReach::noneOfThese({ KeyGobo, KeyZoom, KeyBeam }, 4),
             QString("These lights have no gobo, zoom, focus, frost or iris."));
    QCOMPARE(LayerReach::noneOfThese({ KeyColour, KeyPosition }, 2),
             QString("These lights have no colour mixing, pan or tilt."));
    QCOMPARE(LayerReach::noneHere(KeyGobo), QString("no gobo"));
    QCOMPARE(LayerReach::noneHere(KeyPosition), QString("no pan or tilt"));
}

void LayerReach_Test::onlySomeAreNamedOrCounted()
{
    QList<quint32> pars, spots;
    for (int i = 0; i < 4; ++i)
        pars << light(QString("Par %1").arg(i + 1), { QLCChannel::Intensity }, QLCFixtureDef::ColorChanger)->id();
    for (int i = 0; i < 6; ++i)
        spots << light(QString("Spot %1").arg(i + 1), { QLCChannel::Pan, QLCChannel::Gobo }, QLCFixtureDef::MovingHead)->id();
    auto group = [this](const QString &name, const QList<quint32> &ids) {
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(name);
        m_doc->addFixtureGroup(g);
        for (quint32 id : ids)
            g->assignFixture(id);
        return g->id();
    };
    const quint32 gPars = group("Front Pars", pars), gSpots = group("Spots", spots);
    Target t;
    t.groups << gSpots << gPars;
    QCOMPARE(m_doc->showTree()->lookMisses(t, KeyGobo), pars);
    QCOMPARE(LayerReach::onlySome(m_doc, t, pars), QString("Spots only"));
    QCOMPARE(LayerReach::onlySome(m_doc, t, spots), QString("Front Pars only"));
    // Two names at the most, then a count: a list of lights is no help beside a value.
    QCOMPARE(LayerReach::onlySome(m_doc, t, pars + spots.mid(1)), QString("Spot 1 only"));
    QCOMPARE(LayerReach::onlySome(m_doc, t, pars + spots.mid(3)), QString("3 of 10 lights"));
    // One group of both: the smaller groups it is made of still name them.
    Target all;
    all.groups << group("Everything", pars + spots);
    QCOMPARE(LayerReach::onlySome(m_doc, all, pars), QString("Spots only"));
    // Too long for the row's one line: whose it isn't, and else how many.
    t.groups << group("Truss Moving Heads", { light("Head 1", { QLCChannel::Pan }, QLCFixtureDef::MovingHead)->id() });
    QCOMPARE(LayerReach::onlySome(m_doc, t, pars), QString("all but Front Pars"));
    QCOMPARE(LayerReach::onlySome(m_doc, t, pars + spots), QString("1 of 11 lights"));
}

void LayerReach_Test::aLightsOwnDefinitionSaysWhatItHas()
{
    const ShowTreeController *st = m_doc->showTree();
    auto has = [st](const Fixture *f, const QString &key) { return st->lookMisses(of({ f->id() }), key).isEmpty(); };
    // Named and nothing more, as older definitions are: still a zoom, not a focus.
    const Fixture *zoom = light("Wash", { QLCChannel::Beam }, QLCFixtureDef::MovingHead, { "Zoom" });
    QVERIFY(has(zoom, KeyZoom));
    QVERIFY(!has(zoom, KeyBeam));
    const Fixture *frost = light("Profile", { QLCChannel::Beam }, QLCFixtureDef::MovingHead, { "Frost" });
    QVERIFY(!has(frost, KeyZoom));
    QVERIFY(has(frost, KeyBeam));
    // A prism is neither, but an effect on the beam runs on all three.
    const Fixture *prism = light("Beam", { QLCChannel::Beam }, QLCFixtureDef::MovingHead, { "Prism" });
    QVERIFY(!has(prism, KeyZoom) && !has(prism, KeyBeam));
    for (const Fixture *f : { zoom, frost, prism })
        QVERIFY(has(f, effectKey("Beam")));
    // An iris among the shutter channels.
    Fixture *iris = light("Follow", { QLCChannel::Shutter }, QLCFixtureDef::Scanner, { "Iris" });
    const_cast<QLCChannel *>(iris->channel(0))->setPreset(QLCChannel::ShutterIrisMinToMax);
    QVERIFY(has(iris, KeyBeam));
}

void LayerReach_Test::fixedLightsPointSomewhere()
{
    const Fixture *a = light("Par 1", { QLCChannel::Intensity }, QLCFixtureDef::ColorChanger);
    const Fixture *b = light("Par 2", { QLCChannel::Intensity }, QLCFixtureDef::ColorChanger);
    const Fixture *c = light("Par 3", { QLCChannel::Intensity }, QLCFixtureDef::ColorChanger);
    const Fixture *mover = light("Spot", { QLCChannel::Pan, QLCChannel::Tilt }, QLCFixtureDef::MovingHead);
    for (const Fixture *f : { a, b, c })
        hang(f, 6, 3, 0, 90);                   // straight down on the middle
    hang(mover, 2, 3, 0, 90);
    QCOMPARE(BeamLanding::describe(m_doc, BeamLanding::landFixed(m_doc, a->id())), QString("centre stage"));
    QVERIFY(!BeamLanding::landFixed(m_doc, mover->id()).valid());

    QList<quint32> lights;
    auto where = [&](const QList<quint32> &all, const QList<quint32> &fixed) {
        return LayerReach::whereFixed(m_doc, of(all), fixed, &lights);
    };
    QCOMPARE(where({ a->id() }, { a->id() }), QString("Fixed: points centre stage."));
    QCOMPARE(where({ a->id(), b->id() }, { a->id(), b->id() }), QString("Fixed: both point centre stage."));
    const QList<quint32> three { a->id(), b->id(), c->id() };
    QCOMPARE(where(three, three), QString("Fixed: all 3 point centre stage."));
    QCOMPARE(lights, three);
    // Beside a light that moves: which ones, by name.
    QCOMPARE(where({ mover->id(), a->id() }, { a->id() }), QString("Par 1 is fixed: centre stage."));
    QCOMPARE(where(three + QList<quint32> { mover->id() }, three), QString("3 of them are fixed: centre stage."));
    // Beside one that can't move either and isn't on the plot.
    const quint32 stored = light("Par 9", { QLCChannel::Intensity }, QLCFixtureDef::ColorChanger)->id();
    QCOMPARE(where({ a->id(), stored }, { a->id(), stored }), QString("Fixed: Par 1 points centre stage."));
    QCOMPARE(where(three + QList<quint32> { stored }, three + QList<quint32> { stored }),
             QString("Fixed: 3 of them point centre stage."));

    // At a target: said by its name.
    StageTarget *singer = m_doc->monitorProperties()->addStageTarget();
    singer->setName("Singer");
    singer->setPosition(QVector3D(6, 3, 0));
    QCOMPARE(where({ a->id() }, { a->id() }), QString("Fixed: points near Singer."));
}

void LayerReach_Test::severalPlacesAreCounted()
{
    QList<quint32> ids;
    const QList<QPair<double, double>> at { { 2, 3 }, { 2, 3 }, { 10, 3 }, { 10, 3 }, { 10, 3 }, { 6, 0.5 }, { 2, 0.5 } };
    for (const auto &p : at)
    {
        const Fixture *f = light(QString("Par %1").arg(ids.count() + 1), { QLCChannel::Intensity }, QLCFixtureDef::ColorChanger);
        hang(f, p.first, p.second, 0, 90);
        ids << f->id();
    }
    // Most lights first, three places, then how many more.
    QCOMPARE(LayerReach::whereFixed(m_doc, of(ids.mid(0, 5)), ids.mid(0, 5)),
             QString("Fixed: CS left (3), CS right (2)."));
    QCOMPARE(LayerReach::whereFixed(m_doc, of(ids), ids),
             QString("Fixed: CS left (3), CS right (2), US centre (1), 1 more place."));
}

void LayerReach_Test::aBeamThatNeverComesDownSaysWhereItGoes()
{
    const Fixture *f = light("Laser", { QLCChannel::Intensity }, QLCFixtureDef::ColorChanger);
    auto where = [&]() { return LayerReach::whereFixed(m_doc, of({ f->id() }), { f->id() }); };
    hang(f, 6, 3, 0, 0);
    QCOMPARE(where(), QString("Fixed: points over the audience."));
    hang(f, 6, 3, 180, -10);
    QCOMPARE(where(), QString("Fixed: points upstage."));
    hang(f, 6, 3, 90, 0);
    QCOMPARE(where(), QString("Fixed: points across to stage right."));
    hang(f, 6, 3, 270, 0);
    QCOMPARE(where(), QString("Fixed: points across to stage left."));
    hang(f, 6, 3, 0, -80);
    QCOMPARE(where(), QString("Fixed: points up."));
}

void LayerReach_Test::whatHasNoBeamToPointSaysNothing()
{
    // Not on the plot; a hazer; an LED bar, which is seen and not pointed.
    const Fixture *loose = light("Par", { QLCChannel::Intensity }, QLCFixtureDef::ColorChanger);
    const Fixture *hazer = light("Hazer", { QLCChannel::Intensity }, QLCFixtureDef::Hazer);
    hang(hazer, 6, 3, 0, 90);
    Fixture *bar = light("Bar", { QLCChannel::Intensity }, QLCFixtureDef::LEDBarBeams);
    QLCPhysical wide = bar->fixtureMode()->physical();
    wide.setWidth(1000);
    wide.setHeight(100);
    wide.setDepth(100);
    bar->fixtureMode()->setPhysical(wide);
    hang(bar, 6, 3, 0, 90);
    for (const Fixture *f : { loose, hazer, static_cast<const Fixture *>(bar) })
    {
        QList<quint32> lights { 99 };
        QCOMPARE(LayerReach::whereFixed(m_doc, of({ f->id() }), { f->id() }, &lights), QString());
        QVERIFY(lights.isEmpty());
    }
}

QTEST_MAIN(LayerReach_Test)
