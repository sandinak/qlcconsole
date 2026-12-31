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
#include "effectscriptrunner.h"
#include "effectscriptcache.h"
#include "qlcfixturedefcache.h"
#include "qlcfixturemode.h"
#include "qlcfixturehead.h"
#include "qlcfixturedef.h"
#include "stageplatform.h"
#include "floorfollow.h"
#include "focusobservation.h"
#include "focussession.h"
#include "focusreport.h"
#include "programmercontroller.h"
#include "aimsolver.h"
#include "qlcphysical.h"
#include "righeads.h"
#include <QTimeZone>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QBuffer>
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

/* Leaves a Trail (followspot.js's "floorTrail"). */
enum Trail { kTrailOff = 0, kTrailFades, kTrailStays };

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

/* A 540/270 spot (pan, tilt, dimmer) hung on a pipe 5 m up, @p x metres
   across. */
Fixture *hungSpot(Doc *doc, Truss *pipe, float along, quint32 address = 400)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test");
    def->setModel(QString("Focus Spot %1").arg(along));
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
        mode->insertChannel(ch, quint32(k));
    }
    QLCPhysical ph;
    ph.setFocusPanMax(540);
    ph.setFocusTiltMax(270);
    mode->setPhysical(ph);
    QLCFixtureHead head;
    head.addChannel(0); head.addChannel(1); head.addChannel(2);
    mode->insertHead(-1, head);
    def->addMode(mode);
    doc->fixtureDefCache()->addFixtureDef(def);
    Fixture *f = new Fixture(doc);
    f->setName("Spot");
    f->setFixtureDefinition(def, mode);
    f->setUniverse(0);
    f->setAddress(address);
    if (!doc->addFixture(f))
        return nullptr;
    FixtureRigProps rp;
    rp.trussId = pipe->id();
    rp.trussOffset = along;
    rp.mountingType = Truss::TopHung;
    doc->monitorProperties()->setFixtureRigProps(f->id(), rp);
    return f;
}

Truss *pipeAt(Doc *doc, float z)
{
    Truss *pipe = doc->monitorProperties()->addTruss();
    pipe->setType(Truss::Horizontal);
    pipe->setOrigin(QVector3D(-3.0f, 0.0f, z));
    pipe->setDirection(QPointF(1.0, 0.0));
    pipe->setLength(6.0f);
    return pipe;
}

/* An uplight 200 mm tall. */
QLCFixtureDef *tallUplightDef(Doc *doc)
{
    QLCFixtureDef *def = lightDef(doc, false);
    QLCPhysical ph = def->modes().first()->physical();
    ph.setWidth(150);
    ph.setHeight(200);
    ph.setDepth(150);
    def->modes().first()->setPhysical(ph);
    return def;
}

/* What focusing @p fid to @p point with the offsets it has now keeps: the
   pan and tilt it is sent, and the point. */
FocusObservation observe(Doc *doc, quint32 fid, const QVector3D &point, quint32 targetId)
{
    AimSolver::Frame frame;
    AimSolver::frameFor(doc, fid, frame);
    const AimSolver::Solution sol = AimSolver::solve(frame, point);
    const FixtureRigProps rp = doc->monitorProperties()->fixtureRigProps(fid);
    FocusObservation o;
    o.fixtureId = fid;
    o.targetId = targetId;
    o.point = point;
    o.panDeg = sol.panDeg;
    o.tiltDeg = sol.tiltDeg;
    o.panOffsetDeg = rp.panOffsetDeg;
    o.tiltOffsetDeg = rp.tiltOffsetDeg;
    o.when = QDateTime::currentDateTimeUtc();
    return o;
}

void setOffsets(Doc *doc, quint32 fid, float pan, float tilt)
{
    FixtureRigProps rp = doc->monitorProperties()->fixtureRigProps(fid);
    rp.panOffsetDeg = pan;
    rp.tiltOffsetDeg = tilt;
    doc->monitorProperties()->setFixtureRigProps(fid, rp);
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

void FloorFollow_Test::withinRadiusTakesEachAndOffTakesNone()
{
    const QVector<double> dist = { 0.9, 0.3, -1.0, 0.2, 0.6 };
    FloorFollow::Settings s;
    s.radiusM = 0.5;

    s.mode = FloorFollow::Off;
    QCOMPARE(FloorFollow::levels(s, dist), QVector<double>(5, 0.0));

    // Each cell by its own distance; the -1 (not a floor cell) never lit.
    s.mode = FloorFollow::WithinRadius;
    const QVector<double> within = FloorFollow::levels(s, dist);
    const QVector<double> want = { 0.2, 1.0, 0.0, 1.0, 0.8 };
    QCOMPARE(within.size(), want.size());
    for (int i = 0; i < want.size(); ++i)
        QVERIFY2(qAbs(within.at(i) - want.at(i)) < 1e-9, qPrintable(QString("%1: %2").arg(i).arg(within.at(i))));
    // A tie: both, not the first of them.
    QCOMPARE(FloorFollow::levels(s, { 0.4, 0.4 }), (QVector<double>{ 1.0, 1.0 }));
    // Out of reach, or no floor cells at all: dark.
    QCOMPARE(FloorFollow::levels(s, { 3.0, 2.0 }), (QVector<double>{ 0.0, 0.0 }));
    QCOMPARE(FloorFollow::levels(s, { -1.0, -1.0 }), (QVector<double>{ 0.0, 0.0 }));
}

void FloorFollow_Test::theSettingsComeFromTheLook()
{
    // Every older look: off, 18 in.
    const FloorFollow::Settings none = FloorFollow::fromParams(QHash<QString, double>());
    QCOMPARE(none.mode, int(FloorFollow::Off));
    QCOMPARE(none.radiusM, FloorFollow::kDefaultRadiusM);

    QHash<QString, double> v;
    v.insert(FloorFollow::modeKey(), 1);
    v.insert(FloorFollow::radiusKey(), 61.0);      // cm, as the look keeps it
    const FloorFollow::Settings s = FloorFollow::fromParams(v);
    QCOMPARE(s.mode, int(FloorFollow::WithinRadius));
    QVERIFY(qAbs(s.radiusM - 0.61) < 1e-9);

    // A mode from a newer build: off. No radius: the default.
    v.insert(FloorFollow::modeKey(), 7);
    v.insert(FloorFollow::radiusKey(), 0.0);
    const FloorFollow::Settings odd = FloorFollow::fromParams(v);
    QCOMPARE(odd.mode, int(FloorFollow::Off));
    QCOMPARE(odd.radiusM, FloorFollow::kDefaultRadiusM);

    QCOMPARE(FloorFollow::modeName(FloorFollow::WithinRadius), QString("Within radius"));
}

/* Floor Lights' third choice, Nearest (value 2 in a 0.7 pre-release), was
   dropped: the editor offers Off and Within Radius only, and a look saved
   with it reads back -- and plays -- as Within Radius, every cell near the
   subject, not one. */
void FloorFollow_Test::aSavedOneCellModeLoadsAsWithinRadius()
{
    // What the editor lists (the script's choices).
    EffectScript script;
    QVERIFY(script.load(kScripts + "followspot.js"));
    QStringList offered;
    for (const EffectScript::ParamDef &d : script.paramDefs())
        if (d.name == FloorFollow::modeKey())
            offered = d.enumValues;
    QCOMPARE(offered, QStringList({ "Off", "Within Radius" }));

    QLCFixtureDef *stepDef = loadDef(m_doc, kData + "PHS-Chorus-Step-Row-64.qxf");
    QVERIFY(stepDef != nullptr);
    Fixture *bar = add(m_doc, stepDef, "ALL", "DS1 #1", 0, QVector3D(6000, 2000, 0));
    QVERIFY(bar != nullptr);
    const QVector<QPointF> pts = FloorFollow::cellPoints(m_doc, bar->id());
    QCOMPARE(pts.size(), 64);
    Show show = followShow(m_doc, { bar }, QVector3D(float(pts.at(20).x()), float(pts.at(20).y()), 0.0f),
                           2, 45.72);

    // Saved with the show, then read back as a show's palettes are.
    const quint32 id = show.follow->id();
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    {
        QXmlStreamWriter w(&buf);
        QVERIFY(show.follow->saveXML(&w));
    }
    buf.close();
    QVERIFY(m_doc->deletePalette(id));
    // The script is saved by its name and found again in the show's
    // script directories, as when a show opens.
    QVERIFY(m_doc->effectScriptRunner() != nullptr);
    m_doc->effectScriptRunner()->cache()->addDirectory(QDir(kScripts));
    QXmlStreamReader r(buf.data());
    QVERIFY(r.readNextStartElement());
    QVERIFY(QLCPalette::loader(r, m_doc));
    QLCPalette *back = m_doc->palette(id);
    QVERIFY(back != nullptr);
    show.scene->addPalette(id);     // deleting it took it out of the look
    QCOMPARE(FloorFollow::fromParams(back->effectParamValues()).mode, int(FloorFollow::WithinRadius));
    QCOMPARE(FloorFollow::modeName(FloorFollow::fromParams(back->effectParamValues()).mode),
             QString("Within radius"));

    // It plays as Within Radius: the cells by the subject full (nothing
    // written), not only the one under them.
    EffectInstance inst(m_doc, show.scene->id(), id);
    QVERIFY2(inst.isValid(), qPrintable(inst.error()));
    const QHash<quint64, double> f = scalesAt(inst, 1000);
    QList<int> full;
    for (int p = 0; p < 64; ++p)
        if (!f.contains(key(bar->id(), quint32(p * 3))))
            full << p;
    QVERIFY2(full.contains(19) && full.contains(20) && full.contains(21),
             qPrintable(QString("full cells: %1").arg(full.size())));
    QCOMPARE(f.value(key(bar->id(), 63 * 3), -1.0), 0.0);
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
    // The trail: Off for every older show, and only with the floor lights.
    QCOMPARE(defaults.value("floorTrail", -1.0), double(kTrailOff));
    QCOMPARE(defaults.value("trailTime", -1.0), 4.0);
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

/* The bench (0.7.0, NF4/NF5): Floor Lights set Within Radius on a look
   that plays, the subject walking with it, then changed while it plays --
   as the Look Editor does it, the palette's value and the instance told
   -- to Off. The runner skips an effect that idles for input (canIdle())
   while its last frame drove nothing (lastFrameEmpty()): a floor frame
   with every cell out of reach is all zeros, so the follow spot froze
   there, and Off never got the tick that hands the floor back. */
void FloorFollow_Test::theModeChangedWhileItPlays()
{
    QLCFixtureDef *stepDef = loadDef(m_doc, kData + "PHS-Chorus-Step-Row-64.qxf");
    QVERIFY(stepDef != nullptr);
    Fixture *bar = add(m_doc, stepDef, "ALL", "DS1 #1", 0, QVector3D(6000, 2000, 0));
    QVERIFY(bar != nullptr);
    const QVector<QPointF> pts = FloorFollow::cellPoints(m_doc, bar->id());
    QCOMPARE(pts.size(), 64);
    const double r = 0.4572;
    Show show = followShow(m_doc, { bar }, QVector3D(float(pts.at(20).x()), float(pts.at(20).y()), 0.0f),
                           FloorFollow::WithinRadius, r * 100.0);
    EffectInstance inst(m_doc, show.scene->id(), show.follow->id());
    QVERIFY2(inst.isValid(), qPrintable(inst.error()));
    // What the runner's tick skips (EffectScriptRunner::slotTick()).
    auto skipped = [&inst]() { return inst.canIdle() && inst.lastFrameEmpty(); };
    auto lit = [&](const QHash<quint64, double> &f) {
        QList<int> on;
        for (int p = 0; p < 64; ++p)
            if (f.value(key(bar->id(), quint32(p * 3)), 1.0) > 0.0)
                on << p;
        return on;
    };
    const QList<int> within = lit(scalesAt(inst, 1000));
    QVERIFY2(within.size() > 1 && within.contains(20), qPrintable(QString::number(within.size())));
    QVERIFY(!skipped());

    // The subject walks with no input of the runner's (the pad's glide, a
    // drag on the plot): the cells by them come up, it keeps playing.
    show.subject->setPosition(QVector3D(float(pts.at(50).x()), float(pts.at(50).y()), 0.0f));
    const QList<int> walked = lit(scalesAt(inst, 1020));
    QVERIFY2(walked.contains(50) && !walked.contains(20), qPrintable(QString::number(walked.size())));
    QVERIFY2(!skipped(), "a floor frame idles until the pad is touched");
    // Nothing in reach: every cell down, still playing.
    show.subject->setPosition(QVector3D(float(pts.at(50).x()), float(pts.at(50).y()) + 3.0f, 0.0f));
    QCOMPARE(lit(scalesAt(inst, 1060)), QList<int>());
    QVERIFY(!skipped());

    // Off: the next tick is played, and leaves the bar to the scene.
    show.subject->setPosition(QVector3D(float(pts.at(50).x()), float(pts.at(50).y()), 0.0f));
    scalesAt(inst, 1080);
    show.follow->setEffectParamValue(FloorFollow::modeKey(), FloorFollow::Off);
    inst.reloadParamsFromPalette();
    QVERIFY2(!skipped(), "Off is never played: the last floor frame stays on");
    const QHash<quint64, double> off = scalesAt(inst, 1100);
    for (quint32 c = 0; c < bar->channels(); ++c)
        QVERIFY2(!off.contains(key(bar->id(), c)), qPrintable(QString("channel %1 written").arg(c)));
    // Off, it idles for input again as any follow spot does.
    QVERIFY(inst.canIdle());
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
    // On A, B 2 m off, out at twice the radius: A full, B down.
    const QVector3D subject(float(pa.x()), float(pa.y()), 0.0f);
    Show show = followShow(m_doc, { a, b }, subject, FloorFollow::WithinRadius, 50.0);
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

    // They step over to B: B up, A down.
    show.subject->setPosition(QVector3D(float(pb.x()), float(pb.y()), 0.0f));
    const QHash<quint64, double> g = scalesAt(inst, 1020);
    QCOMPARE(g.value(key(a->id(), 0), -1.0), 0.0);
    QVERIFY(!g.contains(key(b->id(), 0)));
}

/* Leaves a Trail, Fades: a light the subject has left goes out over the
   Trail Time and no other time -- not Floor Fade's, shorter or longer. */
void FloorFollow_Test::aTrailGoesOutOverTheTrailTime()
{
    QLCFixtureDef *upDef = lightDef(m_doc, false);
    Fixture *uplight = add(m_doc, upDef, QString(), "Uplight", 0, QVector3D(0, 3000, 0));
    const QPointF at = FloorFollow::cellPoints(m_doc, uplight->id()).first();
    const QVector3D on(float(at.x()), float(at.y()), 0.0f);
    for (double floorFade : { 0.0, 300.0, 5000.0 })
    {
        Show show = followShow(m_doc, { uplight }, on, FloorFollow::WithinRadius, 45.72, floorFade);
        show.follow->setEffectParamValue("floorTrail", kTrailFades);
        show.follow->setEffectParamValue("trailTime", 2);
        EffectInstance inst(m_doc, show.scene->id(), show.follow->id());
        QVERIFY2(inst.isValid(), qPrintable(inst.error()));
        QVERIFY(!scalesAt(inst, 1000).contains(key(uplight->id(), 0)));     // full
        show.subject->setPosition(on + QVector3D(0.0f, 3.0f, 0.0f));
        qint64 ms = 1000;
        for (int i = 1; i < 20; ++i)
        {
            ms += 100;
            const double now = scalesAt(inst, ms).value(key(uplight->id(), 0), 1.0);
            QVERIFY2(qAbs(now - (1.0 - 0.05 * i)) < 0.01,
                     qPrintable(QString("Floor Fade %1, tick %2: %3").arg(floorFade).arg(i).arg(now)));
        }
        for (int i = 0; i < 3; ++i)
            ms += 100, scalesAt(inst, ms);
        QCOMPARE(scalesAt(inst, ms + 100).value(key(uplight->id(), 0), -1.0), 0.0);
    }
}

/* Leaves a Trail, Stays: the subject walks from cell 10 of a step to cell
   50 and off it. Every cell they passed stays up, for good; one at the edge
   of the radius stays as far up as it came; the far ends stay down. The
   next run starts with a clean floor. */
void FloorFollow_Test::aTrailThatStaysPaintsTheStep()
{
    QLCFixtureDef *stepDef = loadDef(m_doc, kData + "PHS-Chorus-Step-Row-64.qxf");
    QVERIFY(stepDef != nullptr);
    Fixture *bar = add(m_doc, stepDef, "ALL", "DS1 #1", 0, QVector3D(6000, 2000, 0));
    QVERIFY(bar != nullptr);
    const QVector<QPointF> pts = FloorFollow::cellPoints(m_doc, bar->id());
    QCOMPARE(pts.size(), 64);
    const double r = 0.15;      // cells 33 mm apart: 4 or 5 each way full
    auto stand = [&](Show &show, double cell, double off = 0.0) {
        const QPointF p = pts.at(int(cell));
        show.subject->setPosition(QVector3D(float(p.x()), float(p.y() + off), 0.0f));
    };
    Show show = followShow(m_doc, { bar }, QVector3D(float(pts.at(10).x()), float(pts.at(10).y()), 0.0f),
                           FloorFollow::WithinRadius, r * 100.0);
    show.follow->setEffectParamValue("floorTrail", kTrailStays);
    qint64 ms = 1000;
    {
        EffectInstance inst(m_doc, show.scene->id(), show.follow->id());
        QVERIFY2(inst.isValid(), qPrintable(inst.error()));
        for (int cell = 10; cell <= 50; ++cell)
        {
            stand(show, cell);
            scalesAt(inst, ms += 20);
        }
        stand(show, 50, 3.0);       // off the step
        scalesAt(inst, ms += 20);
        const QHash<quint64, double> f = scalesAt(inst, ms += 60000);
        int part = 0;
        for (int p = 0; p < 64; ++p)
        {
            double want = 0.0;      // the nearest they came to it
            for (int cell = 10; cell <= 50; ++cell)
                want = qMax(want, FloorFollow::level(QLineF(pts.at(p), pts.at(cell)).length(), r));
            const double got = f.value(key(bar->id(), quint32(p * 3)), 1.0);
            QVERIFY2(qAbs(got - want) < 0.01, qPrintable(QString("cell %1 at %2, want %3").arg(p).arg(got).arg(want)));
            if (p >= 10 && p <= 50)
                QCOMPARE(got, 1.0);
            part += want > 0.0 && want < 1.0 ? 1 : 0;
        }
        QVERIFY(part > 0);
        QCOMPARE(f.value(key(bar->id(), 0), -1.0), 0.0);
        QCOMPARE(f.value(key(bar->id(), 63 * 3), -1.0), 0.0);
        // Still played with nobody near it: the trail is not a frozen frame.
        QVERIFY(!inst.canIdle());
    }
    // The cue again: only where they stand now.
    stand(show, 40);
    EffectInstance again(m_doc, show.scene->id(), show.follow->id());
    const QHash<quint64, double> g = scalesAt(again, 1000);
    QCOMPARE(g.value(key(bar->id(), 20 * 3), -1.0), 0.0);
    QVERIFY(!g.contains(key(bar->id(), 40 * 3)));

    /* Passed quicker than Floor Fade brings a cell up: it still comes all
       the way up behind them. */
    show.follow->setEffectParamValue(FloorFollow::fadeKey(), 1000);
    stand(show, 5);
    EffectInstance quick(m_doc, show.scene->id(), show.follow->id());
    scalesAt(quick, ms = 1000);
    stand(show, 40);
    const double soon = scalesAt(quick, ms += 20).value(key(bar->id(), 40 * 3), 1.0);
    QVERIFY2(soon < 0.1, qPrintable(QString::number(soon)));
    stand(show, 40, 3.0);
    for (int i = 0; i < 12; ++i)
        scalesAt(quick, ms += 100);
    QVERIFY(!scalesAt(quick, ms += 20).contains(key(bar->id(), 40 * 3)));
}

/* Leaves a Trail changed while the follow spot plays, as the layer page
   does it: Off as it always was, then on from where the lights are, then
   Off again wipes the floor over Floor Fade. */
void FloorFollow_Test::theTrailChangedWhileItPlays()
{
    QLCFixtureDef *upDef = lightDef(m_doc, false);
    Fixture *a = add(m_doc, upDef, QString(), "Uplight A", 0, QVector3D(-2000, 3000, 0));
    Fixture *b = add(m_doc, upDef, QString(), "Uplight B", 10, QVector3D(2000, 3000, 0));
    const QPointF pa = FloorFollow::cellPoints(m_doc, a->id()).first();
    const QPointF pb = FloorFollow::cellPoints(m_doc, b->id()).first();
    const QVector3D onA(float(pa.x()), float(pa.y()), 0.0f), onB(float(pb.x()), float(pb.y()), 0.0f);
    Show show = followShow(m_doc, { a, b }, onA, FloorFollow::WithinRadius, 45.72, 1000);
    EffectInstance inst(m_doc, show.scene->id(), show.follow->id());
    QVERIFY(inst.isValid());
    auto set = [&](int trail) {
        show.follow->setEffectParamValue("floorTrail", trail);
        inst.reloadParamsFromPalette();
    };
    auto level = [&](Fixture *f, qint64 ms) { return scalesAt(inst, ms).value(key(f->id(), 0), 1.0); };

    // No trail in the look: down over Floor Fade, as before there was one.
    QCOMPARE(level(a, 1000), 1.0);
    show.subject->setPosition(onB);
    QVERIFY(qAbs(level(a, 1100) - 0.9) < 0.01);
    QVERIFY(qAbs(level(a, 1200) - 0.8) < 0.01);
    // Stays, half way down: it stops there.
    set(kTrailStays);
    QVERIFY(qAbs(level(a, 1300) - 0.8) < 0.01);
    QVERIFY(qAbs(level(a, 9000) - 0.8) < 0.01);
    // Fades: from there, over the Trail Time (4 s when the look says nothing).
    set(kTrailFades);
    QVERIFY(qAbs(level(a, 9100) - 0.775) < 0.01);
    // Off: down at Floor Fade's pace again.
    set(kTrailOff);
    QVERIFY(qAbs(level(a, 9200) - 0.675) < 0.01);
    for (qint64 ms = 9300; ms < 10300; ms += 100)
        level(a, ms);
    QCOMPARE(level(a, 10300), 0.0);
    QCOMPARE(level(b, 10400), 1.0);     // under them: up
}

void FloorFollow_Test::aTargetOnALightStandsOnItsTop()
{
    MonitorProperties *mp = m_doc->monitorProperties();
    Fixture *up = add(m_doc, tallUplightDef(m_doc), QString(), "Uplight", 0, QVector3D(1000, 3000, 0));
    QVERIFY(up != nullptr);
    StageTarget *mark = mp->addStageTarget();
    mark->setName("On the uplight");
    mark->setPosition(QVector3D(-4.0f, 1.0f, 0.0f));
    mark->setBinding(QStringLiteral("fixture"), up->id());

    // The middle of the top of its body: its centre, raised half its 200 mm.
    QVector3D top;
    QVERIFY(FloorFollow::markPoint(m_doc, up->id(), top));
    const QVector3D centre = RigHeads::fixtureCentre(m_doc, up->id());
    QVERIFY(qAbs(top.x() - centre.x()) < 1e-5f && qAbs(top.y() - centre.y()) < 1e-5f);
    QVERIFY(qAbs(top.z() - (centre.z() + 0.1f)) < 1e-5f);
    QVERIFY(mp->targetPosition(mark).distanceToPoint(top) < 1e-5f);

    // The light moves on the plot: the target goes with it.
    mp->setFixturePosition(up->id(), 0, 0, QVector3D(-2000, 5000, 0));
    QVERIFY(FloorFollow::markPoint(m_doc, up->id(), top));
    QVERIFY(qAbs(top.y() - RigHeads::fixtureCentre(m_doc, up->id()).y()) < 1e-5f);
    QVERIFY(mp->targetPosition(mark).distanceToPoint(top) < 1e-5f);

    // A light that hangs: its centre, not raised.
    Truss *pipe = pipeAt(m_doc, 5.0f);
    Fixture *spot = hungSpot(m_doc, pipe, 3.0f);
    QVERIFY(FloorFollow::markPoint(m_doc, spot->id(), top));
    QVERIFY(top.distanceToPoint(RigHeads::fixtureCentre(m_doc, spot->id())) < 1e-5f);

    // The light gone: the target stays where it was put.
    QVERIFY(!FloorFollow::markPoint(m_doc, 9999, top));
    mark->setBinding(QStringLiteral("fixture"), 9999);
    QVERIFY(mp->targetPosition(mark).distanceToPoint(QVector3D(-4.0f, 1.0f, 0.0f)) < 1e-5f);

    // Saved and read back as a binding like any other.
    mark->setBinding(QStringLiteral("fixture"), up->id());
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    {
        QXmlStreamWriter w(&buf);
        mark->saveXML(&w);
    }
    buf.close();
    QXmlStreamReader r(buf.data());
    QVERIFY(r.readNextStartElement());
    StageTarget back(77);
    QVERIFY(back.loadXML(r));
    QCOMPARE(back.boundType(), QString("fixture"));
    QCOMPARE(back.boundId(), up->id());
}

void FloorFollow_Test::focusingToALightKeepsAnObservation()
{
    MonitorProperties *mp = m_doc->monitorProperties();
    m_doc->programmer()->focusSession()->setFlashEnabled(false);
    Truss *pipe = pipeAt(m_doc, 5.0f);
    Fixture *spot = hungSpot(m_doc, pipe, 3.0f);
    Fixture *up = add(m_doc, tallUplightDef(m_doc), QString(), "Uplight", 0, QVector3D(1000, 3000, 0));
    StageTarget *onUp = mp->addStageTarget();
    onUp->setName("On the uplight");
    onUp->setBinding(QStringLiteral("fixture"), up->id());
    StageTarget *byHand = mp->addStageTarget();
    byHand->setName("DSC");
    byHand->setPosition(QVector3D(0.0f, 5.0f, 0.0f));
    QVERIFY(mp->focusObservations().isEmpty());

    FocusSession *s = m_doc->programmer()->focusSession();
    FocusSession::Options o;
    o.fixtures = { spot->id() };
    o.first.kind = FocusSession::Reference::Target;
    o.first.id = onUp->id();
    o.second.kind = FocusSession::Reference::Target;
    o.second.id = byHand->id();
    QVERIFY(s->start(o));

    // Nudged onto the can and saved: what it was sent, where the can is.
    s->nudge(2.0f, -1.0f);
    s->save();
    QList<FocusObservation> obs = mp->focusObservations();
    QCOMPARE(obs.size(), 1);
    FocusObservation ob = obs.first();
    QCOMPARE(ob.fixtureId, spot->id());
    QCOMPARE(ob.targetId, onUp->id());
    QCOMPARE(ob.source, FocusObservation::Fixture);
    QVector3D top;
    QVERIFY(FloorFollow::markPoint(m_doc, up->id(), top));
    QVERIFY2(ob.point.distanceToPoint(top) < 1e-4f, qPrintable(QString("%1 %2 %3").arg(ob.point.x()).arg(ob.point.y()).arg(ob.point.z())));
    QCOMPARE(ob.panOffsetDeg, s->savedOffset(spot->id()).pan);
    QCOMPARE(ob.tiltOffsetDeg, s->savedOffset(spot->id()).tilt);
    AimSolver::Frame frame;
    QVERIFY(AimSolver::frameFor(m_doc, spot->id(), frame));
    const AimSolver::Solution sol = AimSolver::solve(frame, ob.point);
    QVERIFY(qAbs(ob.panDeg - sol.panDeg) < 1e-3f);
    QVERIFY(qAbs(ob.tiltDeg - sol.tiltDeg) < 1e-3f);
    QVERIFY(ob.when.isValid());

    // Saved again on the same target: the latest replaces it.
    s->nudge(0.5f, 0.0f);
    s->save();
    obs = mp->focusObservationsFor(spot->id());
    QCOMPARE(obs.size(), 1);
    QCOMPARE(obs.first().panOffsetDeg, s->savedOffset(spot->id()).pan);

    // To the mark placed by hand (the second reference): a second one, Manual.
    QVERIFY(s->toggleReference());
    s->nudge(0.0f, 0.5f);
    s->save();
    obs = mp->focusObservationsFor(spot->id());
    QCOMPARE(obs.size(), 2);
    QCOMPARE(obs.last().targetId, byHand->id());
    QCOMPARE(obs.last().source, FocusObservation::Manual);
    s->stop();

    // The light gone, its observations with it.
    QVERIFY(m_doc->deleteFixture(spot->id()));
    QVERIFY(mp->focusObservations().isEmpty());
}

void FloorFollow_Test::observationsAreKeptWithTheShow()
{
    FocusObservation o;
    o.fixtureId = 4;
    o.targetId = 2;
    o.point = QVector3D(1.234f, -3.5f, 0.2f);
    o.panDeg = 271.25f;
    o.tiltDeg = 40.5f;
    o.panOffsetDeg = 1.5f;
    o.tiltOffsetDeg = -0.75f;
    o.source = FocusObservation::Fixture;
    o.when = QDateTime(QDate(2026, 12, 14), QTime(15, 30, 0), QTimeZone::UTC);

    // Through the show's <Monitor>: written, and read into another show.
    m_doc->monitorProperties()->addFocusObservation(o);
    FocusObservation cam = o;
    cam.fixtureId = 5;
    cam.targetId = UINT_MAX;
    cam.source = FocusObservation::Camera;
    cam.panOffsetDeg = cam.tiltOffsetDeg = 0.0f;
    m_doc->monitorProperties()->addFocusObservation(cam);
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    {
        QXmlStreamWriter w(&buf);
        QVERIFY(m_doc->monitorProperties()->saveXML(&w, m_doc));
    }
    buf.close();
    QVERIFY(buf.data().contains("<FocusObservation Fixture=\"4\" Target=\"2\""));
    Doc *other = new Doc(this);
    QXmlStreamReader r(buf.data());
    QVERIFY(r.readNextStartElement());
    QVERIFY(other->monitorProperties()->loadXML(r, other));
    const QList<FocusObservation> back = other->monitorProperties()->focusObservations();
    QCOMPARE(back.size(), 2);
    QCOMPARE(back.at(0), o);
    QCOMPARE(back.at(1), cam);

    // A word from a newer build: Manual. No fixture: nothing kept.
    QXmlStreamReader odd("<FocusObservation Fixture=\"3\" X=\"1000\" Y=\"0\" Z=\"0\" Pan=\"10\" Tilt=\"20\" Source=\"Lidar\"/>");
    QVERIFY(odd.readNextStartElement());
    FocusObservation f;
    QVERIFY(f.loadXML(odd));
    QCOMPARE(f.source, FocusObservation::Manual);
    QCOMPARE(f.point, QVector3D(1.0f, 0.0f, 0.0f));
    QCOMPARE(f.targetId, UINT_MAX);
    QXmlStreamReader none("<FocusObservation X=\"1\"/>");
    QVERIFY(none.readNextStartElement());
    QVERIFY(!FocusObservation().loadXML(none));

    // A show with none writes none.
    m_doc->monitorProperties()->clearFocusObservations();
    QBuffer empty;
    empty.open(QIODevice::WriteOnly);
    {
        QXmlStreamWriter w(&empty);
        QVERIFY(m_doc->monitorProperties()->saveXML(&w, m_doc));
    }
    QVERIFY(!empty.data().contains("FocusObservation"));
}

void FloorFollow_Test::aFitFindsTheOffsetsThePointsAgreeOn()
{
    MonitorProperties *mp = m_doc->monitorProperties();
    Truss *pipe = pipeAt(m_doc, 5.0f);
    Fixture *spot = hungSpot(m_doc, pipe, 2.0f);
    // A floor mover too: standing on the deck, facing stage left, pan mirrored.
    Fixture *floor = hungSpot(m_doc, pipe, 4.0f, 410);
    FixtureRigProps frp;
    frp.panZeroDir = 90.0f;
    frp.panInvert = true;
    frp.mountingType = Truss::FloorMounted;
    mp->setFixtureRigProps(floor->id(), frp);
    mp->setFixturePosition(floor->id(), 0, 0, QVector3D(-2000, 4000, 0));
    AimSolver::Frame ff;
    QVERIFY(AimSolver::frameFor(m_doc, floor->id(), ff));
    QVERIFY(ff.floorMounted);

    const QList<QVector3D> points = { QVector3D(0.0f, 3.0f, 0.2f), QVector3D(-2.5f, 1.0f, 0.0f),
                                      QVector3D(1.5f, 6.0f, 0.5f) };
    // Focused with offsets the light really has; then the offsets are zeroed.
    setOffsets(m_doc, spot->id(), 2.0f, -1.5f);
    setOffsets(m_doc, floor->id(), -3.0f, 1.25f);
    for (int i = 0; i < points.size(); ++i)
    {
        mp->addFocusObservation(observe(m_doc, spot->id(), points.at(i), quint32(i)));
        mp->addFocusObservation(observe(m_doc, floor->id(), points.at(i), quint32(i)));
    }
    setOffsets(m_doc, spot->id(), 0.0f, 0.0f);
    setOffsets(m_doc, floor->id(), 0.0f, 0.0f);

    const FocusFit fit = FocusFit::fit(m_doc, spot->id());
    QCOMPARE(fit.points, 3);
    QVERIFY(fit.isFit());
    QVERIFY2(qAbs(fit.panOffsetDeg - 2.0f) < 0.01f && qAbs(fit.tiltOffsetDeg + 1.5f) < 0.01f,
             qPrintable(QString("%1 %2").arg(fit.panOffsetDeg).arg(fit.tiltOffsetDeg)));
    QCOMPARE(fit.nowPanOffsetDeg, 0.0f);
    QVERIFY(qAbs(fit.changeDeg() - 2.0f) < 0.01f);
    QCOMPARE(fit.missM.size(), 3);
    QVERIFY2(fit.worstMissM < 0.005f, qPrintable(QString::number(fit.worstMissM)));
    QVERIFY(fit.agrees());

    const FocusFit floorFit = FocusFit::fit(m_doc, floor->id());
    QCOMPARE(floorFit.points, 3);
    QVERIFY2(qAbs(floorFit.panOffsetDeg + 3.0f) < 0.01f && qAbs(floorFit.tiltOffsetDeg - 1.25f) < 0.01f,
             qPrintable(QString("%1 %2").arg(floorFit.panOffsetDeg).arg(floorFit.tiltOffsetDeg)));
    QVERIFY(floorFit.agrees());

    // Nothing on the rig changed: the fit only reads.
    QCOMPARE(mp->fixtureRigProps(spot->id()).panOffsetDeg, 0.0f);

    // One point is no fit; a light with none, or not there, has nothing.
    mp->clearFocusObservations(spot->id());
    mp->addFocusObservation(observe(m_doc, spot->id(), points.first(), 0));
    const FocusFit one = FocusFit::fit(m_doc, spot->id());
    QCOMPARE(one.points, 1);
    QVERIFY(!one.isFit());
    QVERIFY(!one.agrees());
    QCOMPARE(FocusFit::fit(m_doc, 12345).points, 0);
}

void FloorFollow_Test::pointsThatDisagreeSayTheLightMoved()
{
    MonitorProperties *mp = m_doc->monitorProperties();
    Truss *pipe = pipeAt(m_doc, 5.0f);
    Fixture *spot = hungSpot(m_doc, pipe, 2.0f);
    setOffsets(m_doc, spot->id(), 1.0f, 0.5f);
    const QList<QVector3D> points = { QVector3D(-2.0f, 2.0f, 0.0f), QVector3D(2.0f, 2.0f, 0.0f),
                                      QVector3D(0.0f, 6.0f, 0.0f) };
    for (int i = 0; i < points.size(); ++i)
        mp->addFocusObservation(observe(m_doc, spot->id(), points.at(i), quint32(i)));
    QVERIFY(FocusFit::fit(m_doc, spot->id()).agrees());

    // The light slid 60 cm along its pipe since: no pair of offsets lands it
    // on all three, and the fit says so.
    FixtureRigProps rp = mp->fixtureRigProps(spot->id());
    rp.trussOffset += 0.6f;
    mp->setFixtureRigProps(spot->id(), rp);
    const FocusFit moved = FocusFit::fit(m_doc, spot->id());
    QCOMPARE(moved.points, 3);
    QVERIFY2(moved.worstMissM > FocusFit::kAgreeM, qPrintable(QString::number(moved.worstMissM)));
    QVERIFY(!moved.agrees());
    QVERIFY(moved.meanMissM <= moved.worstMissM);
}

void FloorFollow_Test::theFocusReportListsTheMeasuredPoints()
{
    MonitorProperties *mp = m_doc->monitorProperties();
    QVERIFY(FocusReport::observationsHtml(m_doc).isEmpty());

    Truss *pipe = pipeAt(m_doc, 5.0f);
    Fixture *spot = hungSpot(m_doc, pipe, 2.0f);
    spot->setName("Spot 7");
    StageTarget *a = mp->addStageTarget();
    a->setName("Step 3 uplight");
    a->setPosition(QVector3D(-1.0f, 2.0f, 0.3f));
    StageTarget *b = mp->addStageTarget();
    b->setName("DSC");
    b->setPosition(QVector3D(0.0f, 5.0f, 0.0f));
    setOffsets(m_doc, spot->id(), 1.0f, -0.5f);
    FocusObservation oa = observe(m_doc, spot->id(), a->position(), a->id());
    oa.source = FocusObservation::Fixture;
    mp->addFocusObservation(oa);

    QString page = FocusReport::observationsHtml(m_doc);
    QVERIFY(page.contains(FocusReport::tr("Measured points")));
    QVERIFY(page.contains("Spot 7"));
    QVERIFY(page.contains("Step 3 uplight"));
    QVERIFY(page.contains(FocusReport::tr("one point: focus it to another to fit its offsets")));

    mp->addFocusObservation(observe(m_doc, spot->id(), b->position(), b->id()));
    setOffsets(m_doc, spot->id(), 0.0f, 0.0f);
    const FocusFit fit = FocusFit::fit(m_doc, spot->id());
    const QString words = FocusReport::fitText(fit);
    QVERIFY2(words.startsWith(FocusReport::tr("fit from %1 points").arg(2)), qPrintable(words));
    QVERIFY2(words.contains(QString::fromUtf8("+1.0° pan, −0.5° tilt (now +0.0°, +0.0°)")), qPrintable(words));
    QVERIFY(words.endsWith(FocusReport::tr("the points agree")));
    page = FocusReport::observationsHtml(m_doc);
    QVERIFY(page.contains(words.toHtmlEscaped()));
    QVERIFY(page.contains("DSC"));
    QVERIFY(!page.contains("class=\"flag\""));
}

void FloorFollow_Test::takingTheFitIsAskedForAndGuarded()
{
    MonitorProperties *mp = m_doc->monitorProperties();
    Truss *pipe = pipeAt(m_doc, 5.0f);
    Fixture *spot = hungSpot(m_doc, pipe, 2.0f);
    setOffsets(m_doc, spot->id(), 1.5f, -0.5f);
    mp->addFocusObservation(observe(m_doc, spot->id(), QVector3D(-1.0f, 2.0f, 0.0f), 1));
    mp->addFocusObservation(observe(m_doc, spot->id(), QVector3D(1.0f, 4.0f, 0.0f), 2));
    setOffsets(m_doc, spot->id(), 0.0f, 0.0f);
    m_doc->resetModified();

    // Fitting changes nothing; taking it sets the offsets and marks the show.
    FocusFit fit = FocusFit::fit(m_doc, spot->id());
    QVERIFY(fit.changesOffsets());
    QCOMPARE(mp->fixtureRigProps(spot->id()).panOffsetDeg, 0.0f);
    QVERIFY(!m_doc->isModified());

    // Not while the show runs.
    QString why;
    m_doc->setMode(Doc::Operate);
    QVERIFY(!fit.apply(m_doc, &why));
    QVERIFY(!why.isEmpty());
    QCOMPARE(mp->fixtureRigProps(spot->id()).panOffsetDeg, 0.0f);
    m_doc->setMode(Doc::Design);

    // Focused again since the fit (its offsets moved): fit it again.
    setOffsets(m_doc, spot->id(), 0.25f, 0.0f);
    why.clear();
    QVERIFY(!fit.apply(m_doc, &why));
    QVERIFY(!why.isEmpty());
    QCOMPARE(mp->fixtureRigProps(spot->id()).panOffsetDeg, 0.25f);
    setOffsets(m_doc, spot->id(), 0.0f, 0.0f);

    QVERIFY(fit.apply(m_doc, &why));
    QVERIFY(qAbs(mp->fixtureRigProps(spot->id()).panOffsetDeg - 1.5f) < 0.01f);
    QVERIFY(qAbs(mp->fixtureRigProps(spot->id()).tiltOffsetDeg + 0.5f) < 0.01f);
    QVERIFY(m_doc->isModified());

    // Taken, a fresh fit has nothing left to change, and refuses.
    const FocusFit again = FocusFit::fit(m_doc, spot->id());
    QVERIFY(again.agrees());
    QVERIFY(!again.changesOffsets());
    QVERIFY(!again.apply(m_doc, &why));

    // The undo's way back: the old offsets, the same way.
    FocusFit::setHeadOffsets(m_doc, spot->id(), fit.nowPanOffsetDeg, fit.nowTiltOffsetDeg);
    QCOMPARE(mp->fixtureRigProps(spot->id()).panOffsetDeg, 0.0f);
    QCOMPARE(mp->fixtureRigProps(spot->id()).tiltOffsetDeg, 0.0f);

    // One point is not a fit to take.
    mp->clearFocusObservations(spot->id());
    mp->addFocusObservation(observe(m_doc, spot->id(), QVector3D(0.0f, 3.0f, 0.0f), 1));
    QVERIFY(!FocusFit::fit(m_doc, spot->id()).apply(m_doc, &why));
}

QTEST_MAIN(FloorFollow_Test)
