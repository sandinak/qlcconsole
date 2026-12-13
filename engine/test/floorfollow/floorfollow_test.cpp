/*
  Q Light Controller Plus - Unit test
  floorfollow_test.cpp

  The follow spot's floor lights (docs/design/FLOOR_FOLLOW.md): the lights
  in the floor under the subject come up as they walk -- the step bars cell
  by cell, an uplight by its dimmer -- and nothing else changes.

  Copyright (C) Branson Matheson

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QtTest>
#include <QHash>
#include <cmath>

#include "floorfollow_test.h"
#include "monitorproperties.h"
#include "effectinstance.h"
#include "effectscript.h"
#include "qlcfixturedefcache.h"
#include "qlcfixturemode.h"
#include "qlcfixturehead.h"
#include "qlcfixturedef.h"
#include "stageplatform.h"
#include "floorfollow.h"
#include "stagetarget.h"
#include "effectruns.h"
#include "qlcpalette.h"
#include "qlcchannel.h"
#include "fixture.h"
#include "scene.h"
#include "truss.h"
#include "doc.h"

namespace
{
const QString kScripts = QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/";
const QString kData = QString(FLOORFOLLOW_DATA);

QLCFixtureDef *loadDef(Doc *doc, const QString &path)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    if (def->loadXML(path) != QFile::NoError)
    {
        delete def;
        return nullptr;
    }
    QLCFixtureDef *known = doc->fixtureDefCache()->fixtureDef(def->manufacturer(), def->model());
    if (known != nullptr)
    {
        delete def;
        return known;
    }
    doc->fixtureDefCache()->addFixtureDef(def);
    return def;
}

/* A one-head light: a dimmer and red, green, blue -- with pan and tilt in
   front of them when @p mover. */
QLCFixtureDef *lightDef(Doc *doc, bool mover)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test");
    def->setModel(mover ? "Floor Mover" : "Uplight");
    def->setType(mover ? QLCFixtureDef::MovingHead : QLCFixtureDef::ColorChanger);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("std");
    struct Ch { const char *name; QLCChannel::Group group; QLCChannel::PrimaryColour colour; };
    QList<Ch> chans;
    if (mover)
        chans << Ch{ "Pan", QLCChannel::Pan, QLCChannel::NoColour }
              << Ch{ "Tilt", QLCChannel::Tilt, QLCChannel::NoColour };
    chans << Ch{ "Dimmer", QLCChannel::Intensity, QLCChannel::NoColour }
          << Ch{ "Red", QLCChannel::Intensity, QLCChannel::Red }
          << Ch{ "Green", QLCChannel::Intensity, QLCChannel::Green }
          << Ch{ "Blue", QLCChannel::Intensity, QLCChannel::Blue };
    /* One head: everything but the dimmer, which is the master. */
    QLCFixtureHead head;
    for (int k = 0; k < chans.size(); ++k)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(chans[k].name);
        ch->setGroup(chans[k].group);
        ch->setColour(chans[k].colour);
        def->addChannel(ch);
        mode->insertChannel(ch, quint32(k));
        if (QString(chans[k].name) != QLatin1String("Dimmer"))
            head.addChannel(quint32(k));
    }
    mode->insertHead(-1, head);
    def->addMode(mode);
    doc->fixtureDefCache()->addFixtureDef(def);
    return def;
}

Fixture *add(Doc *doc, QLCFixtureDef *def, const QString &mode, const QString &name,
             quint32 address, const QVector3D &mm)
{
    Fixture *f = new Fixture(doc);
    f->setFixtureDefinition(def, mode.isEmpty() ? def->modes().first() : def->mode(mode));
    f->setName(name);
    f->setUniverse(0);
    f->setAddress(address);
    if (!doc->addFixture(f))
        return nullptr;
    doc->monitorProperties()->setFixturePosition(f->id(), 0, 0, mm);
    return f;
}

QLCPalette *followPalette(Doc *doc, int mode, double radiusCm, double fadeMs)
{
    QLCPalette *p = new QLCPalette(QLCPalette::Effect, doc);
    p->setName("Followspot");
    p->setScriptPath(kScripts + "followspot.js");
    p->setEffectParamValue(FloorFollow::modeKey(), mode);
    p->setEffectParamValue(FloorFollow::radiusKey(), radiusCm);
    p->setEffectParamValue(FloorFollow::fadeKey(), fadeMs);
    p->setEffectParamValue(EffectRuns::runsKey(), 0);        // Loop
    doc->addPalette(p);
    return p;
}

struct Show
{
    StageTarget *subject = nullptr;
    QLCPalette *follow = nullptr;
    Scene *scene = nullptr;
};

/* A follow spot on @p fixtures: an Aim look at the subject (standing at
   @p at, metres), the followspot effect and a red colour -- the look's own
   (before the effect: the scene paints it), or with @p effectsColour the
   effect's (under it: the host puts it on the effect's heads). */
Show followShow(Doc *doc, const QList<Fixture *> &fixtures, const QVector3D &at,
                int mode, double radiusCm = 45.72, double fadeMs = 0, bool effectsColour = false)
{
    Show s;
    s.subject = doc->monitorProperties()->addStageTarget();
    s.subject->setName("Soloist");
    s.subject->setKind(StageTarget::Kind::Person);
    s.subject->setPosition(at);
    QLCPalette *aim = new QLCPalette(QLCPalette::Aim, doc);
    aim->setStageTargetId(s.subject->id());
    doc->addPalette(aim);
    s.follow = followPalette(doc, mode, radiusCm, fadeMs);
    QLCPalette *red = new QLCPalette(QLCPalette::Color, doc);
    red->setValue(QColor(200, 0, 0));
    doc->addPalette(red);
    s.scene = new Scene(doc);
    s.scene->setName("Follow Soloist");
    doc->addFunction(s.scene);
    for (Fixture *f : fixtures)
        s.scene->addFixture(f->id());
    s.scene->addPalette(aim->id());
    if (!effectsColour)
        s.scene->addPalette(red->id());
    s.scene->addPalette(s.follow->id());
    if (effectsColour)
        s.scene->addPalette(red->id());
    return s;
}

quint64 key(quint32 fid, quint32 ch) { return (quint64(fid) << 32) | ch; }

/* What a tick at clock @p ms scales each (fixture, channel) by; a channel
   it does not write is not in it. */
QHash<quint64, double> scalesAt(EffectInstance &inst, qint64 ms)
{
    inst.setOffStageClock(ms);
    inst.runTick();
    QHash<quint64, double> out;
    for (const EffectInstance::DmxWrite &w : inst.dmxWrites())
        out.insert(key(w.fixtureId, w.channel), double(w.scale));
    return out;
}

QSet<quint32> cellFixtures(const EffectInstance &inst)
{
    int cols = 0, rows = 0;
    QSet<quint32> out;
    for (const EffectInstance::EffectCell &c : inst.effectiveCells(cols, rows))
        out.insert(c.fixtureId);
    return out;
}
}

void FloorFollow_Test::init()
{
    m_doc = new Doc(this);
}

void FloorFollow_Test::cleanup()
{
    /* Not deleted: as SpreadEffects_Test, one Doc a test. */
    m_doc = nullptr;
}

void FloorFollow_Test::theLevelIsFullNearAndOutAtTwiceTheRadius()
{
    const double r = 0.5;
    QCOMPARE(FloorFollow::level(0.0, r), 1.0);
    QCOMPARE(FloorFollow::level(r, r), 1.0);
    QCOMPARE(FloorFollow::level(1.5 * r, r), 0.5);
    QCOMPARE(FloorFollow::level(2.0 * r, r), 0.0);
    QCOMPARE(FloorFollow::level(10.0, r), 0.0);
    // Not a floor cell.
    QCOMPARE(FloorFollow::level(-1.0, r), 0.0);
    // No radius is the least one, not a division by zero.
    QCOMPARE(FloorFollow::level(0.0, 0.0), 1.0);
    QCOMPARE(FloorFollow::level(FloorFollow::kLeastRadiusM * 1.5, 0.0), 0.5);
    // Falls evenly: never up as it goes out.
    double last = 1.0;
    for (double d = 0.0; d < 1.2; d += 0.01)
    {
        const double l = FloorFollow::level(d, r);
        QVERIFY(l <= last + 1e-12);
        last = l;
    }
}

void FloorFollow_Test::nearestTakesOneAndOffTakesNone()
{
    const QVector<double> dist = { 0.9, 0.3, -1.0, 0.2, 0.6 };
    FloorFollow::Settings s;
    s.radiusM = 0.5;

    s.mode = FloorFollow::Off;
    QCOMPARE(FloorFollow::levels(s, dist), QVector<double>(5, 0.0));

    s.mode = FloorFollow::WithinRadius;
    const QVector<double> within = FloorFollow::levels(s, dist);
    const QVector<double> want = { 0.2, 1.0, 0.0, 1.0, 0.8 };
    QCOMPARE(within.size(), want.size());
    for (int i = 0; i < want.size(); ++i)
        QVERIFY2(qAbs(within.at(i) - want.at(i)) < 1e-9, qPrintable(QString("%1: %2").arg(i).arg(within.at(i))));

    // Only the nearest (index 3), by its distance; the -1 is never it.
    s.mode = FloorFollow::Nearest;
    QCOMPARE(FloorFollow::levels(s, dist), (QVector<double>{ 0.0, 0.0, 0.0, 1.0, 0.0 }));
    // Nearest but out of reach: still dark.
    QCOMPARE(FloorFollow::levels(s, { 3.0, 2.0 }), (QVector<double>{ 0.0, 0.0 }));
    // A tie: the first.
    QCOMPARE(FloorFollow::levels(s, { 0.4, 0.4 }), (QVector<double>{ 1.0, 0.0 }));
    // No floor cells at all.
    QCOMPARE(FloorFollow::levels(s, { -1.0, -1.0 }), (QVector<double>{ 0.0, 0.0 }));
}

void FloorFollow_Test::theSettingsComeFromTheLook()
{
    // Every older look: off, 18 in.
    const FloorFollow::Settings none = FloorFollow::fromParams(QHash<QString, double>());
    QCOMPARE(none.mode, int(FloorFollow::Off));
    QCOMPARE(none.radiusM, FloorFollow::kDefaultRadiusM);

    QHash<QString, double> v;
    v.insert(FloorFollow::modeKey(), 2);
    v.insert(FloorFollow::radiusKey(), 61.0);      // cm, as the look keeps it
    const FloorFollow::Settings s = FloorFollow::fromParams(v);
    QCOMPARE(s.mode, int(FloorFollow::Nearest));
    QVERIFY(qAbs(s.radiusM - 0.61) < 1e-9);

    // A mode from a newer build: off. No radius: the default.
    v.insert(FloorFollow::modeKey(), 7);
    v.insert(FloorFollow::radiusKey(), 0.0);
    const FloorFollow::Settings odd = FloorFollow::fromParams(v);
    QCOMPARE(odd.mode, int(FloorFollow::Off));
    QCOMPARE(odd.radiusM, FloorFollow::kDefaultRadiusM);

    QCOMPARE(FloorFollow::modeName(FloorFollow::WithinRadius), QString("Within radius"));
}

void FloorFollow_Test::whatCountsAsAFloorLight()
{
    MonitorProperties *mp = m_doc->monitorProperties();
    QLCFixtureDef *upDef = lightDef(m_doc, false);
    QLCFixtureDef *moverDef = lightDef(m_doc, true);
    QLCFixtureDef *stepDef = loadDef(m_doc, kData + "PHS-Chorus-Step-Row-64.qxf");
    QVERIFY(stepDef != nullptr);

    StagePlatform *steps = mp->addPlatform();
    steps->setOriginX(-1.0f);
    steps->setOriginY(2.0f);
    steps->setSteps(3, 0.2f, 0.3f, 2.4f);
    Truss *pipe = mp->addTruss();
    pipe->setType(Truss::Horizontal);
    pipe->setOrigin(QVector3D(-3.0f, 0.0f, 6.0f));
    pipe->setDirection(QPointF(1.0, 0.0));
    pipe->setLength(6.0f);

    // On the deck, free: an uplight.
    Fixture *onFloor = add(m_doc, upDef, QString(), "Uplight", 1, QVector3D(0, 3000, 0));
    // Free, but up in the air (on a stand, 2 m): not on the floor.
    Fixture *high = add(m_doc, upDef, QString(), "Side light", 10, QVector3D(0, 3000, 2000));
    // A step bar on the steps' face.
    Fixture *bar = add(m_doc, stepDef, "ALL", "DS1 #1", 20, QVector3D());
    FixtureRigProps riser;
    riser.riserPlatformId = steps->id();
    riser.riserFace = 0;
    riser.riserU = 1.2f;
    riser.riserV = 0.1f;
    mp->setFixtureRigProps(bar->id(), riser);
    // Standing on the steps' top (a deck mount).
    Fixture *onDeck = add(m_doc, upDef, QString(), "Deck uplight", 300, QVector3D(-500, 2300, 0));
    FixtureRigProps deck;
    deck.deckPlatformId = steps->id();
    mp->setFixtureRigProps(onDeck->id(), deck);
    // On the pipe: overhead, never a floor light.
    Fixture *hung = add(m_doc, upDef, QString(), "Top light", 310, QVector3D());
    FixtureRigProps truss;
    truss.trussId = pipe->id();
    truss.trussOffset = 3.0f;
    mp->setFixtureRigProps(hung->id(), truss);
    // A mover on the floor points: the Aim look aims it, it is no floor light.
    Fixture *floorMover = add(m_doc, moverDef, QString(), "Floor mover", 320, QVector3D(1000, 3000, 0));
    // A fixture the plot has never had.
    Fixture *unplaced = new Fixture(m_doc);
    unplaced->setFixtureDefinition(upDef, upDef->modes().first());
    unplaced->setAddress(330);
    QVERIFY(m_doc->addFixture(unplaced));

    QVERIFY(FloorFollow::cannotPoint(onFloor));
    QVERIFY(!FloorFollow::cannotPoint(floorMover));
    QVERIFY(FloorFollow::cannotPoint(bar));
    QVERIFY(!FloorFollow::cannotPoint(nullptr));

    QVERIFY(FloorFollow::isFloorLight(m_doc, onFloor->id()));
    QVERIFY(!FloorFollow::isFloorLight(m_doc, high->id()));
    QVERIFY(FloorFollow::isFloorLight(m_doc, bar->id()));
    QVERIFY(FloorFollow::isFloorLight(m_doc, onDeck->id()));
    QVERIFY(!FloorFollow::isFloorLight(m_doc, hung->id()));
    QVERIFY(!FloorFollow::isFloorLight(m_doc, floorMover->id()));
    QVERIFY(!FloorFollow::isFloorLight(m_doc, unplaced->id()));
    QVERIFY(!FloorFollow::isFloorLight(m_doc, 9999));
    QVERIFY(!FloorFollow::isFloorLight(nullptr, onFloor->id()));

    // Cells: the bar by each head, along its length; the uplight by one.
    const QVector<QPointF> cells = FloorFollow::cellPoints(m_doc, bar->id());
    QCOMPARE(cells.size(), 64);
    for (int i = 1; i < cells.size(); ++i)
        QVERIFY(QLineF(cells.at(i - 1), cells.at(i)).length() > 0.01);
    QCOMPARE(FloorFollow::cellPoints(m_doc, onFloor->id()).size(), 1);
    QVERIFY(FloorFollow::cellPoints(m_doc, 9999).isEmpty());
}

void FloorFollow_Test::theScriptDeclaresTheFloor()
{
    EffectScript script;
    QVERIFY(script.load(kScripts + "followspot.js"));
    QVERIFY(script.wantsFloorFollow());
    QVERIFY(script.fixtureTypes().contains("moving"));
    QVERIFY(script.fixtureTypes().contains("floor"));
    // The parameters the host reads, with the defaults it uses.
    QHash<QString, double> defaults;
    for (const EffectScript::ParamDef &d : script.paramDefs())
        defaults.insert(d.name, double(d.defaultValue));
    QVERIFY(defaults.contains(FloorFollow::modeKey()));
    QVERIFY(defaults.contains(FloorFollow::radiusKey()));
    QVERIFY(defaults.contains(FloorFollow::fadeKey()));
    const FloorFollow::Settings s = FloorFollow::fromParams(defaults);
    QCOMPARE(s.mode, int(FloorFollow::Off));
    QVERIFY(qAbs(s.radiusM - FloorFollow::kDefaultRadiusM) < 1e-6);   // a float in the script's defs
    // Another script does not take the floor.
    EffectScript other;
    QVERIFY(other.load(kScripts + "spell-spread.js"));
    QVERIFY(!other.wantsFloorFollow());
}

void FloorFollow_Test::theStepBarFollowsTheSubjectCellByCell()
{
    QLCFixtureDef *stepDef = loadDef(m_doc, kData + "PHS-Chorus-Step-Row-64.qxf");
    QVERIFY(stepDef != nullptr);
    Fixture *bar = add(m_doc, stepDef, "ALL", "DS1 #1", 0, QVector3D(6000, 2000, 0));
    QVERIFY(bar != nullptr);
    QCOMPARE(bar->heads(), 64);
    const QVector<QPointF> pts = FloorFollow::cellPoints(m_doc, bar->id());
    QCOMPARE(pts.size(), 64);

    const double r = 0.4572;
    Show show = followShow(m_doc, { bar }, QVector3D(float(pts.at(20).x()), float(pts.at(20).y()), 0.0f),
                           FloorFollow::WithinRadius, r * 100.0);
    EffectInstance inst(m_doc, show.scene->id(), show.follow->id());
    QVERIFY2(inst.isValid(), qPrintable(inst.error()));
    QVERIFY(cellFixtures(inst).contains(bar->id()));

    auto check = [&](const QHash<quint64, double> &f, const QPointF &at) {
        for (int p = 0; p < 64; ++p)
        {
            const double want = FloorFollow::level(QLineF(pts.at(p), at).length(), r);
            for (int c = 0; c < 3; ++c)
            {
                const quint64 k = key(bar->id(), quint32(p * 3 + c));
                if (want >= 1.0)
                {
                    // Full: nothing written, the scene's own level.
                    QVERIFY2(!f.contains(k), qPrintable(QString("pixel %1 written by the subject").arg(p)));
                }
                else
                {
                    QVERIFY2(f.contains(k), qPrintable(QString("pixel %1 not written (want %2)").arg(p).arg(want)));
                    QVERIFY2(qAbs(f.value(k) - want) < 0.01,
                             qPrintable(QString("pixel %1 at %2, want %3").arg(p).arg(f.value(k)).arg(want)));
                }
            }
        }
    };
    const QHash<quint64, double> f = scalesAt(inst, 1000);
    check(f, pts.at(20));
    // Some full, some part way, the end of the bar out.
    QVERIFY(!f.contains(key(bar->id(), 20 * 3)));
    QCOMPARE(f.value(key(bar->id(), 63 * 3), -1.0), 0.0);

    // The subject walks along the step: the light walks with them.
    show.subject->setPosition(QVector3D(float(pts.at(50).x()), float(pts.at(50).y()), 0.0f));
    const QHash<quint64, double> g = scalesAt(inst, 1020);
    check(g, pts.at(50));
    QCOMPARE(g.value(key(bar->id(), 0), -1.0), 0.0);
    QVERIFY(!g.contains(key(bar->id(), 50 * 3)));

    // The colour the effect's own (under it in the look): the host puts it
    // on every cell, scaled by the cell's level -- a cell out of reach is
    // left dark, one by the subject full.
    {
        Show own = followShow(m_doc, { bar }, QVector3D(float(pts.at(20).x()), float(pts.at(20).y()), 0.0f),
                              FloorFollow::WithinRadius, r * 100.0, 0, true);
        EffectInstance oi(m_doc, own.scene->id(), own.follow->id());
        QVERIFY(oi.isValid());
        oi.setOffStageClock(1000);
        oi.runTick();
        QHash<quint64, int> red;
        for (const EffectInstance::DmxWrite &w : oi.dmxWrites())
            red.insert(key(w.fixtureId, w.channel), w.value);
        for (int p = 0; p < 64; ++p)
        {
            const double want = FloorFollow::level(QLineF(pts.at(p), pts.at(20)).length(), r);
            const int got = red.value(key(bar->id(), quint32(p * 3)), 0);
            QVERIFY2(qAbs(got - qRound(200 * want)) <= 1,
                     qPrintable(QString("pixel %1: red %2, want %3").arg(p).arg(got).arg(qRound(200 * want))));
            QCOMPARE(red.value(key(bar->id(), quint32(p * 3 + 1)), 0), 0);
        }
    }

    // Off the step (2 m downstage): the whole bar down.
    show.subject->setPosition(QVector3D(float(pts.at(50).x()), float(pts.at(50).y()) + 2.0f, 0.0f));
    const QHash<quint64, double> h = scalesAt(inst, 1040);
    for (int p = 0; p < 64; ++p)
        QCOMPARE(h.value(key(bar->id(), quint32(p * 3)), -1.0), 0.0);
}

void FloorFollow_Test::offLeavesTheFloorToTheScene()
{
    MonitorProperties *mp = m_doc->monitorProperties();
    QLCFixtureDef *upDef = lightDef(m_doc, false);
    QLCFixtureDef *moverDef = lightDef(m_doc, true);
    Truss *pipe = mp->addTruss();
    pipe->setType(Truss::Horizontal);
    pipe->setOrigin(QVector3D(-3.0f, 0.0f, 6.0f));
    pipe->setDirection(QPointF(1.0, 0.0));
    pipe->setLength(6.0f);
    Fixture *spot = add(m_doc, moverDef, QString(), "Spot", 0, QVector3D());
    FixtureRigProps hung;
    hung.trussId = pipe->id();
    hung.trussOffset = 3.0f;
    mp->setFixtureRigProps(spot->id(), hung);
    Fixture *wash = add(m_doc, upDef, QString(), "Top wash", 10, QVector3D());
    FixtureRigProps washRp = hung;
    washRp.trussOffset = 4.0f;
    mp->setFixtureRigProps(wash->id(), washRp);
    Fixture *uplight = add(m_doc, upDef, QString(), "Uplight", 20, QVector3D(0, 3000, 0));

    // Off: as it always was -- the mover only.
    {
        Show show = followShow(m_doc, { spot, wash, uplight }, QVector3D(0.0f, 3.0f, 0.0f), FloorFollow::Off);
        EffectInstance inst(m_doc, show.scene->id(), show.follow->id());
        QVERIFY(inst.isValid());
        QCOMPARE(cellFixtures(inst), QSet<quint32>({ spot->id() }));
        const QHash<quint64, double> f = scalesAt(inst, 1000);
        for (quint32 c = 0; c < uplight->channels(); ++c)
            QVERIFY(!f.contains(key(uplight->id(), c)));
    }
    // On: the uplight joins; the wash on the pipe never does.
    {
        Show show = followShow(m_doc, { spot, wash, uplight }, QVector3D(0.0f, 9.0f, 0.0f),
                               FloorFollow::WithinRadius);
        EffectInstance inst(m_doc, show.scene->id(), show.follow->id());
        QVERIFY(inst.isValid());
        QCOMPARE(cellFixtures(inst), QSet<quint32>({ spot->id(), uplight->id() }));
        // The subject 6 m away from it: down; the wash untouched.
        const QHash<quint64, double> f = scalesAt(inst, 1000);
        QCOMPARE(f.value(key(uplight->id(), 0), -1.0), 0.0);
        for (quint32 c = 0; c < wash->channels(); ++c)
            QVERIFY(!f.contains(key(wash->id(), c)));
    }
}

void FloorFollow_Test::aFloorLightEasesOverFloorFade()
{
    QLCFixtureDef *upDef = lightDef(m_doc, false);
    Fixture *uplight = add(m_doc, upDef, QString(), "Uplight", 0, QVector3D(0, 3000, 0));
    const QVector<QPointF> at = FloorFollow::cellPoints(m_doc, uplight->id());
    QCOMPARE(at.size(), 1);
    const QVector3D on(float(at.first().x()), float(at.first().y()), 0.0f);
    Show show = followShow(m_doc, { uplight }, on, FloorFollow::WithinRadius, 45.72, 1000);
    EffectInstance inst(m_doc, show.scene->id(), show.follow->id());
    QVERIFY(inst.isValid());

    // Standing on it from the start: full at once (no fade up from dark).
    QVERIFY(!scalesAt(inst, 1000).contains(key(uplight->id(), 0)));
    // They walk away: down a tenth for every 100 ms of a 1 s fade.
    show.subject->setPosition(on + QVector3D(0.0f, 3.0f, 0.0f));
    double last = 1.0;
    qint64 ms = 1000;
    for (int i = 1; i <= 10; ++i)
    {
        ms += 100;
        const double now = scalesAt(inst, ms).value(key(uplight->id(), 0), 1.0);
        QVERIFY2(qAbs(now - (1.0 - 0.1 * i)) < 0.02, qPrintable(QString("tick %1: %2").arg(i).arg(now)));
        QVERIFY(now < last);
        last = now;
    }
    QCOMPARE(scalesAt(inst, ms + 100).value(key(uplight->id(), 0), -1.0), 0.0);
    // Back on it: up again over the fade, then handed back to the scene.
    show.subject->setPosition(on);
    ms += 100;
    const double up = scalesAt(inst, ms + 100).value(key(uplight->id(), 0), -1.0);
    QVERIFY2(up > 0.0 && up < 0.5, qPrintable(QString("%1").arg(up)));
    for (int i = 0; i < 12; ++i)
        ms += 100, scalesAt(inst, ms + 100);
    QVERIFY(!scalesAt(inst, ms + 200).contains(key(uplight->id(), 0)));
}

void FloorFollow_Test::anUplightDimsByItsDimmer()
{
    QLCFixtureDef *upDef = lightDef(m_doc, false);
    Fixture *a = add(m_doc, upDef, QString(), "Uplight A", 0, QVector3D(-1000, 3000, 0));
    Fixture *b = add(m_doc, upDef, QString(), "Uplight B", 10, QVector3D(1000, 3000, 0));
    const QPointF pa = FloorFollow::cellPoints(m_doc, a->id()).first();
    const QPointF pb = FloorFollow::cellPoints(m_doc, b->id()).first();
    // Half a radius nearer A than B, both within the radius: Nearest
    // lights A only.
    const QPointF mid = (pa + pb) / 2.0;
    const QVector3D subject(float(mid.x() - 0.2), float(mid.y()), 0.0f);
    Show show = followShow(m_doc, { a, b }, subject, FloorFollow::Nearest, 150.0);
    EffectInstance inst(m_doc, show.scene->id(), show.follow->id());
    QVERIFY(inst.isValid());
    const QHash<quint64, double> f = scalesAt(inst, 1000);
    // A: full, nothing written. B: its dimmer (channel 0) down, its colour
    // left to the scene.
    for (quint32 c = 0; c < a->channels(); ++c)
        QVERIFY(!f.contains(key(a->id(), c)));
    QCOMPARE(f.value(key(b->id(), 0), -1.0), 0.0);
    for (quint32 c = 1; c < b->channels(); ++c)
        QVERIFY(!f.contains(key(b->id(), c)));

    // They step over to B: handed on.
    show.subject->setPosition(QVector3D(float(mid.x() + 0.2), float(mid.y()), 0.0f));
    const QHash<quint64, double> g = scalesAt(inst, 1020);
    QCOMPARE(g.value(key(a->id(), 0), -1.0), 0.0);
    QVERIFY(!g.contains(key(b->id(), 0)));
}

QTEST_MAIN(FloorFollow_Test)
