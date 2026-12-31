/*
  Q Light Controller Plus
  blocking_test.cpp

  Blocking (docs/design/BLOCKING.md, board Q211): named sets of where the
  stage targets stand, chosen per cue and tracked forward.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QtTest>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include "blocking_test.h"
#include "../common/stdprelude.h"       // every std header, before the define
#define private public                  // MasterTimer::timerTick()
#define protected public                // Universe::processFaders()
#include "mastertimer.h"
#include "universe.h"
#include "programmercontroller.h"     // its slots, as the stick drives them
#undef protected
#undef private
#include "showcontrol.h"
#include "showtreecontroller.h"
#include "monitorproperties.h"
#include "qlcfixturemode.h"
#include "qlcfixturehead.h"
#include "inputoutputmap.h"
#include "qlcfixturedef.h"
#include "fixturegroup.h"
#include "mastertimer.h"
#include "qlcphysical.h"
#include "stagetarget.h"
#include "stagepoints.h"
#include "qlcchannel.h"
#include "qlcpalette.h"
#include "chaseraction.h"
#include "markplanner.h"
#include "markeffect.h"
#include "collection.h"
#include "chaser.h"
#include "areacover.h"
#include "aimsolver.h"
#include "blocking.h"
#include "followspotmover.h"
#include "universe.h"
#include "fixture.h"
#include "truss.h"
#include "scene.h"
#include "doc.h"

using namespace ShowTree;

namespace
{
bool near3(const QVector3D &a, const QVector3D &b, float tol = 0.01f)
{
    return (a - b).length() <= tol;
}

QString str(const QVector3D &v)
{
    return QString("(%1, %2, %3)").arg(double(v.x()), 0, 'f', 3)
                                  .arg(double(v.y()), 0, 'f', 3)
                                  .arg(double(v.z()), 0, 'f', 3);
}

/* Two 16-bit spots hung 6 m up on a pipe across the stage, a target
   "Front Rank" 2 m downstage of the pipe, an Aim look at it and a scene
   of the spots playing it (the follow-spot test's rig). */
struct Rig
{
    QList<Fixture *> spots;
    StageTarget *rank = nullptr;
    QLCPalette *aim = nullptr;
    Scene *scene = nullptr;
    FixtureGroup *group = nullptr;
};

Rig makeRig(Doc *doc, StageTarget::Kind kind = StageTarget::Kind::None)
{
    Rig rig;
    MonitorProperties *props = doc->monitorProperties();
    Truss *pipe = props->addTruss();
    pipe->setType(Truss::Horizontal);
    pipe->setOrigin(QVector3D(-3.0f, 0.0f, 6.0f));
    pipe->setDirection(QPointF(1.0, 0.0));
    pipe->setLength(6.0f);
    pipe->setWidth(0.29f);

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

    rig.group = new FixtureGroup(doc);
    rig.group->setName("Spots");
    rig.group->setSize(QSize(2, 1));
    for (int i = 0; i < 2; ++i)
    {
        Fixture *spot = new Fixture(doc);
        spot->setName(QString("Spot %1").arg(i + 1));
        spot->setFixtureDefinition(def, mode);
        spot->setUniverse(0);
        spot->setAddress(100 + 10 * i);
        doc->addFixture(spot);
        FixtureRigProps rp;
        rp.trussId = pipe->id();
        rp.trussOffset = i == 0 ? 1.0f : 5.0f;
        rp.mountingType = Truss::TopHung;
        props->setFixtureRigProps(spot->id(), rp);
        rig.spots << spot;
        rig.group->assignFixture(spot->id());
    }
    doc->addFixtureGroup(rig.group);

    rig.rank = props->addStageTarget();
    rig.rank->setName("Front Rank");
    rig.rank->setKind(kind);
    rig.rank->setPosition(QVector3D(0.0f, 2.0f, 0.0f));

    rig.aim = new QLCPalette(QLCPalette::Aim, doc);
    rig.aim->setName("Front Rank warm");
    rig.aim->setStageTargetId(rig.rank->id());
    doc->addPalette(rig.aim);

    rig.scene = new Scene(doc);
    rig.scene->setName("Front Rank warm");
    doc->addFunction(rig.scene);
    for (Fixture *spot : rig.spots)
        rig.scene->addFixture(spot->id());
    rig.scene->addPalette(rig.aim->id());
    return rig;
}

void play(Doc *doc, MasterTimer &timer, int frames = 5)
{
    for (int k = 0; k < frames; ++k)
    {
        timer.timerTick();
        QList<Universe *> ua = doc->inputOutputMap()->claimUniverses();
        ua.first()->processFaders();
        doc->inputOutputMap()->releaseUniverses(false);
    }
}

QByteArray dmx(Doc *doc)
{
    QList<Universe *> ua = doc->inputOutputMap()->claimUniverses();
    const QByteArray out = ua.first()->preGMValues();
    doc->inputOutputMap()->releaseUniverses(false);
    return out;
}

/** How far (metres) a spot's beam, by its pan and tilt as DMX has them,
 *  passes from @p point. */
double missBy(Doc *doc, Fixture *spot, const QVector3D &point)
{
    const QByteArray d = dmx(doc);
    const int a = int(spot->address());
    const double pan16 = (uchar(d.at(a)) << 8) | uchar(d.at(a + 1));
    const double tilt16 = (uchar(d.at(a + 2)) << 8) | uchar(d.at(a + 3));
    const double pan = 540.0 * pan16 / 65535.0 - 270.0;
    const double tilt = 270.0 * tilt16 / 65535.0 - 135.0;
    AimSolver::Frame frame;
    if (!AimSolver::frameFor(doc, spot->id(), frame))
        return 1.0e9;
    QVector3D dir;
    if (!AimSolver::beamDirection(doc->monitorProperties()->fixtureRigProps(spot->id()), pan, tilt, dir))
        return 1.0e9;
    const QVector3D to = point - frame.position;
    const float along = QVector3D::dotProduct(to, dir);
    if (along <= 0.0f)
        return 1.0e9;
    return double((to - along * dir).length());
}

QString show(double d)
{
    return QString::number(d, 'f', 3);
}

/** A list of @p n cues, the first with a layer on the spots playing the
 *  Aim look (the rest track it). */
QList<quint32> makeCues(Doc *doc, const Rig &rig, int n, quint32 *listOut = nullptr)
{
    ShowTreeController *st = doc->showTree();
    const quint32 listId = st->addCueList(st->addProduction("P"), "Main", ListMode::Tracking);
    QList<quint32> cues;
    for (int i = 0; i < n; ++i)
        cues << st->addCue(listId, i - 1, QString("Cue %1").arg(i + 1));
    Target t;
    t.groups << rig.group->id();
    st->setLayerLook(cues.first(), st->addLayer(cues.first(), t), st->lookForPalette(rig.aim->id()));
    if (listOut != nullptr)
        *listOut = listId;
    return cues;
}
}

void Blocking_Test::init()
{
    m_doc = new Doc(this);
}

void Blocking_Test::cleanup()
{
    BlockingScope::clearThreadDefault();
    delete m_doc;
    m_doc = nullptr;
}

/* One reader: a target's place in a blocking is its Default place moved by
   the blocking's offset; a target the blocking leaves alone stays put; the
   live blocking, a scope and a thread's default pick which one is read. */
void Blocking_Test::aTargetStandsWhereItsBlockingSays()
{
    MonitorProperties *mp = m_doc->monitorProperties();
    StageTarget *rank = mp->addStageTarget();
    rank->setPosition(QVector3D(0, 2, 0));
    StageTarget *drums = mp->addStageTarget();
    drums->setPosition(QVector3D(-3, -1, 0.5f));

    QVERIFY(mp->blockingSets().isEmpty());
    QCOMPARE(mp->blockingName(0), QString("Default"));
    const quint32 apron = mp->addBlockingSet("Apron number");
    QVERIFY(apron != 0);
    QCOMPARE(mp->blockingName(apron), QString("Apron number"));
    // Names stay unique, and never "Default".
    const quint32 apron2 = mp->addBlockingSet("Apron number");
    QCOMPARE(mp->blockingName(apron2), QString("Apron number 2"));
    QVERIFY(!mp->renameBlockingSet(apron2, "Default"));
    QVERIFY(mp->renameBlockingSet(apron2, "Finale"));

    StageTarget::Blocked b;
    b.hasOffset = true;
    b.offset = QVector3D(0, 1.8f, 0);
    rank->setBlocked(apron, b);

    QVERIFY(near3(mp->targetPosition(rank, 0), QVector3D(0, 2, 0)));
    QVERIFY2(near3(mp->targetPosition(rank, apron), QVector3D(0, 3.8f, 0)),
             qPrintable(str(mp->targetPosition(rank, apron))));
    QVERIFY(near3(mp->targetPosition(drums, apron), QVector3D(-3, -1, 0.5f)));     // not in it: Default
    QVERIFY(near3(mp->targetAimPoint(rank, false, apron), QVector3D(0, 3.8f, 0)));

    // The live blocking is what an unscoped read gets.
    QCOMPARE(mp->liveBlocking(), quint32(0));
    QVERIFY(near3(mp->targetPosition(rank), QVector3D(0, 2, 0)));
    QSignalSpy live(mp, &MonitorProperties::liveBlockingChanged);
    QVERIFY(mp->setLiveBlocking(apron));
    QVERIFY(!mp->setLiveBlocking(apron));
    QCOMPARE(live.count(), 1);
    QVERIFY(near3(mp->targetPosition(rank), QVector3D(0, 3.8f, 0)));
    {
        // Blind, the Studio, Show Review: a scope on this thread only.
        BlockingScope scope(0);
        QVERIFY(near3(mp->targetPosition(rank), QVector3D(0, 2, 0)));
        {
            BlockingScope inner(apron);
            QVERIFY(near3(mp->targetPosition(rank), QVector3D(0, 3.8f, 0)));
        }
        QVERIFY(near3(mp->targetPosition(rank), QVector3D(0, 2, 0)));
    }
    QVERIFY(near3(mp->targetPosition(rank), QVector3D(0, 3.8f, 0)));
    // The UI's default for its thread (the blocking its views show).
    BlockingScope::setThreadDefault(0);
    QVERIFY(near3(mp->targetPosition(rank), QVector3D(0, 2, 0)));
    BlockingScope::clearThreadDefault();
    QVERIFY(near3(mp->targetPosition(rank), QVector3D(0, 3.8f, 0)));

    // Bound to a riser, a blocking moves it off the riser by its offset.
    StagePlatform *riser = mp->addPlatform();
    riser->setOriginX(4);
    riser->setOriginY(4);
    riser->setWidth(2);
    riser->setDepth(2);
    riser->setHeight(0.4f);
    rank->setBinding(QStringLiteral("platform"), riser->id());
    QVERIFY2(near3(mp->targetPosition(rank, 0), QVector3D(5, 5, 0.4f)), qPrintable(str(mp->targetPosition(rank, 0))));
    QVERIFY2(near3(mp->targetPosition(rank, apron), QVector3D(5, 6.8f, 0.4f)),
             qPrintable(str(mp->targetPosition(rank, apron))));
    rank->clearBinding();

    // A set removed takes its overrides, and the live blocking, with it.
    mp->removeBlockingSet(apron);
    QVERIFY(!rank->isBlockedIn(apron));
    QCOMPARE(mp->liveBlocking(), quint32(0));
    QVERIFY(near3(mp->targetPosition(rank), QVector3D(0, 2, 0)));
}

/* A venue moves a target's Default place (Q128). A blocking is an offset
   from it, so the apron mark stays "1.8 m downstage of where they stand"
   in every room. */
void Blocking_Test::aBlockingIsAnOffsetSoAVenueMovesIt()
{
    MonitorProperties *mp = m_doc->monitorProperties();
    StageTarget *rank = mp->addStageTarget();
    rank->setPosition(QVector3D(0, 2, 0));
    const quint32 apron = mp->addBlockingSet("Apron number");
    StageTarget::Blocked b;
    b.hasOffset = true;
    b.offset = QVector3D(0, 1.8f, 0);
    rank->setBlocked(apron, b);

    // What VenueCorrections does: the show's own held, the venue's on.
    rank->setBasePosition(rank->position());
    rank->setPosition(QVector3D(0.5f, 1.0f, 0));
    QVERIFY2(near3(mp->targetPosition(rank, apron), QVector3D(0.5f, 2.8f, 0)),
             qPrintable(str(mp->targetPosition(rank, apron))));

    // The show file keeps the show's place and the offset, not the venue's.
    QByteArray xml;
    {
        QXmlStreamWriter w(&xml);
        rank->saveXML(&w);
    }
    QVERIFY2(xml.contains("Y=\"2.000\""), xml.constData());
    QVERIFY2(xml.contains("<Blocked Set=\"1\" DX=\"0.000\" DY=\"1.800\" DZ=\"0.000\"/>"), xml.constData());
}

/* Unset, a cue keeps the cue before's blocking; the first starts from
   Default; a skipped cue passes nothing on; Default can be set on purpose. */
void Blocking_Test::aCueTracksItsBlockingForward()
{
    MonitorProperties *mp = m_doc->monitorProperties();
    const quint32 apron = mp->addBlockingSet("Apron number");
    ShowTreeController *st = m_doc->showTree();
    const quint32 listId = st->addCueList(st->addProduction("P"), "Main", ListMode::Tracking);
    QList<quint32> c;
    for (int i = 0; i < 5; ++i)
        c << st->addCue(listId, i - 1, QString("Cue %1").arg(i + 1));

    for (quint32 id : c)
        QCOMPARE(st->cueBlocking(id), quint32(0));
    QVERIFY(st->setCuesBlocking({ c[1] }, apron));
    QVERIFY(!st->setCuesBlocking({ c[1] }, apron));     // no change, no undo step
    QCOMPARE(st->cueOwnBlocking(c[1]), apron);
    QCOMPARE(st->cueOwnBlocking(c[2]), ShowTree::invalidId());
    QCOMPARE(st->cueBlocking(c[0]), quint32(0));
    QCOMPARE(st->cueBlocking(c[1]), apron);
    QCOMPARE(st->cueBlocking(c[2]), apron);             // tracks
    QCOMPARE(st->cueBlocking(c[4]), apron);
    QVERIFY(st->setCuesBlocking({ c[3] }, 0));          // back to Default on purpose
    QCOMPARE(st->cueBlocking(c[3]), quint32(0));
    QCOMPARE(st->cueBlocking(c[4]), quint32(0));

    // The tree's flag: where it changes, not where it tracks.
    QVERIFY(!st->cueChangesBlocking(c[0]));
    QVERIFY(st->cueChangesBlocking(c[1]));
    QVERIFY(!st->cueChangesBlocking(c[2]));
    QVERIFY(st->cueChangesBlocking(c[3]));

    // A skipped cue passes nothing on: cue 3 starts from cue 1.
    QVERIFY(st->setCuesSkipped({ c[1] }, true));
    QCOMPARE(st->cueBlocking(c[2]), quint32(0));
    QCOMPARE(st->cueBlocking(c[1]), apron);             // jumped to, it plays its own
    QVERIFY(st->setCuesSkipped({ c[1] }, false));

    // One undo step, and back.
    QVERIFY(st->undo());
    QVERIFY(st->undo());
    QVERIFY(st->undo());
    QCOMPARE(st->cueBlocking(c[4]), apron);
    QVERIFY(st->undo());
    QCOMPARE(st->cueBlocking(c[4]), quint32(0));
    QCOMPARE(st->cueOwnBlocking(c[1]), ShowTree::invalidId());
}

/* The look is aimed at a target; the cue moves the target. Cue 1 plays
   "Front Rank warm" where they usually stand, cue 2 tracks the same look
   with the Apron blocking: the heads land on the apron mark, and the next
   cue in Default brings them back. Nothing but the cue changed. */
void Blocking_Test::aimDmxFollowsTheCuesBlocking()
{
    Rig rig = makeRig(m_doc);
    MonitorProperties *mp = m_doc->monitorProperties();
    const quint32 apron = mp->addBlockingSet("Apron number");
    StageTarget::Blocked b;
    b.hasOffset = true;
    b.offset = QVector3D(0, 2.0f, 0);
    rig.rank->setBlocked(apron, b);

    QList<quint32> cues = makeCues(m_doc, rig, 3);
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(st->setCuesBlocking({ cues[1] }, apron));
    QVERIFY(st->setCuesBlocking({ cues[2] }, 0));
    QList<Collection *> colls;
    for (quint32 id : cues)
    {
        Collection *coll = qobject_cast<Collection *>(m_doc->function(st->cue(id)->collection));
        QVERIFY2(coll != nullptr, "the cue did not bake");
        colls << coll;
    }
    // The bake caches each cue's blocking on its Collection.
    QCOMPARE(colls[0]->blocking(), quint32(0));
    QCOMPARE(colls[1]->blocking(), apron);
    QCOMPARE(colls[2]->blocking(), quint32(0));

    const QVector3D home = mp->targetAimPoint(rig.rank, false, 0);
    const QVector3D onApron = mp->targetAimPoint(rig.rank, false, apron);
    QVERIFY(near3(onApron, home + QVector3D(0, 2, 0)));

    MasterTimer timer(m_doc);
    auto go = [&](int i) {
        if (i > 0)
            colls[i - 1]->stop(FunctionParent::master());
        colls[i]->start(&timer, FunctionParent::master());
        play(m_doc, timer);
        QCoreApplication::processEvents();      // what stays up re-aims (Doc, queued)
        play(m_doc, timer);
    };

    go(0);
    QVERIFY(colls[0]->isRunning());     // the tree's own scenes, baked from the layer
    QCOMPARE(mp->liveBlocking(), quint32(0));
    for (Fixture *spot : rig.spots)
        QVERIFY2(missBy(m_doc, spot, home) < 0.05,
                 qPrintable(QString("cue 1: %1 misses home by %2 m").arg(spot->name(), show(missBy(m_doc, spot, home)))));

    go(1);
    QCOMPARE(mp->liveBlocking(), apron);
    for (Fixture *spot : rig.spots)
        QVERIFY2(missBy(m_doc, spot, onApron) < 0.05,
                 qPrintable(QString("cue 2: %1 misses the apron mark by %2 m")
                            .arg(spot->name(), show(missBy(m_doc, spot, onApron)))));

    go(2);
    QCOMPARE(mp->liveBlocking(), quint32(0));
    for (Fixture *spot : rig.spots)
        QVERIFY2(missBy(m_doc, spot, home) < 0.05,
                 qPrintable(QString("cue 3: %1 misses home by %2 m").arg(spot->name(), show(missBy(m_doc, spot, home)))));

    // A look that stays up through a blocking change re-aims over the fade
    // it is given, from where the heads are.
    colls[2]->stop(FunctionParent::master());
    play(m_doc, timer);
    rig.scene->start(&timer, FunctionParent::master());
    play(m_doc, timer);
    QVERIFY(mp->setLiveBlocking(apron, 2000));
    QCoreApplication::processEvents();
    play(m_doc, timer, 3);
    double first = 0.0;
    for (Fixture *spot : rig.spots)
        first = qMax(first, missBy(m_doc, spot, onApron));
    QVERIFY2(first > 0.3, qPrintable(QString("snapped at once: %1 m off").arg(show(first))));
    play(m_doc, timer, 120);
    for (Fixture *spot : rig.spots)
        QVERIFY2(missBy(m_doc, spot, onApron) < 0.05,
                 qPrintable(QString("after the fade: %1 m off").arg(show(missBy(m_doc, spot, onApron)))));
    rig.scene->stop(FunctionParent::master());
    play(m_doc, timer);
}

/* A line's points and an area's footprint are part of a blocking: the
   chorus line bends round the apron, the dance area is wider there. */
void Blocking_Test::areaAndLineShapesChangePerBlocking()
{
    MonitorProperties *mp = m_doc->monitorProperties();
    const quint32 apron = mp->addBlockingSet("Apron number");

    StageTarget *area = mp->addStageTarget();
    area->setKind(StageTarget::Kind::Area);
    area->setPosition(QVector3D(0, 3, 0));
    area->setFootprint(QSizeF(2, 1));
    StageTarget::Blocked wide;
    wide.hasOffset = true;
    wide.offset = QVector3D(0, 2, 0);
    wide.hasFootprint = true;
    wide.footprint = QSizeF(6, 1.5);
    area->setBlocked(apron, wide);
    QCOMPARE(mp->targetFootprint(area, 0), QSizeF(2, 1));
    QCOMPARE(mp->targetFootprint(area, apron), QSizeF(6, 1.5));
    QCOMPARE(area->footprint(), QSizeF(2, 1));          // Default's own is untouched
    {
        BlockingScope scope(0);
        QCOMPARE(AreaCover::areaRect(mp, area), QRectF(-1, 2.5, 2, 1));
    }
    {
        BlockingScope scope(apron);
        QCOMPARE(AreaCover::areaRect(mp, area), QRectF(-3, 4.25, 6, 1.5));
    }

    StageTarget *line = mp->addStageTarget();
    line->setPosition(QVector3D(0, 2, 0));
    line->makeLine();       // -2..2 across
    StageTarget::Blocked arc;
    arc.hasLine = true;
    arc.linePoints = { QVector3D(-3, 0, 0), QVector3D(0, 1.5f, 0), QVector3D(3, 0, 0) };
    line->setBlocked(apron, arc);
    const QVector<QVector3D> home = mp->targetLinePoints(line, 0);
    const QVector<QVector3D> there = mp->targetLinePoints(line, apron);
    QCOMPARE(home.size(), 2);
    QCOMPARE(there.size(), 3);
    QVERIFY(near3(home.first(), QVector3D(-2, 2, 0)));
    QVERIFY(near3(there.at(1), QVector3D(0, 3.5f, 0)));
    QCOMPARE(line->linePoints().size(), 2);              // Default's own is untouched
    {
        BlockingScope scope(apron);
        QVERIFY(near3(AimSolver::linePoint(m_doc, line, 0.0), QVector3D(-3, 2, 0)));
    }
}

/* The follow spot aims where the person stands in the cue's blocking: its
   own aim point (a chest, AimSolver::aimPointFor in subject mode) and the
   heads on stage both follow the live blocking. */
void Blocking_Test::theFollowSpotFollowsTheBlockedPosition()
{
    Rig rig = makeRig(m_doc, StageTarget::Kind::Person);
    MonitorProperties *mp = m_doc->monitorProperties();
    const quint32 apron = mp->addBlockingSet("Apron number");
    StageTarget::Blocked b;
    b.hasOffset = true;
    b.offset = QVector3D(1.5f, 2.0f, 0);
    rig.rank->setBlocked(apron, b);

    const QVector3D chestHome = AimSolver::aimPointFor(m_doc, rig.spots[0]->id(), rig.rank, true);
    QVERIFY(mp->setLiveBlocking(apron));
    const QVector3D chestApron = AimSolver::aimPointFor(m_doc, rig.spots[0]->id(), rig.rank, true);
    QVERIFY2(near3(chestApron - chestHome, QVector3D(1.5f, 2.0f, 0), 0.02f),
             qPrintable(str(chestApron - chestHome)));

    MasterTimer timer(m_doc);
    rig.scene->start(&timer, FunctionParent::master());
    play(m_doc, timer);
    const QVector3D at = mp->targetAimPoint(rig.rank, false);
    QVERIFY(near3(at, QVector3D(1.5f, 4.0f, 0) + QVector3D(0, 0, at.z())));
    for (Fixture *spot : rig.spots)
    {
        const QVector3D p = AimSolver::aimPointFor(m_doc, spot->id(), rig.rank, false);
        QVERIFY2(missBy(m_doc, spot, p) < 0.05,
                 qPrintable(QString("%1 misses the blocked subject by %2 m").arg(spot->name(),
                                                                                 show(missBy(m_doc, spot, p)))));
    }
    rig.scene->stop(FunctionParent::master());
    play(m_doc, timer);
}

/* The follow-spot stick (BLOCKING.md): it flies the target from where the
   live cue's blocking has it -- the apron number's soloist on the apron --
   and neither that nor Default is written. When the cue ends the subject
   glides back where that blocking has it. */
void Blocking_Test::theFollowSpotStickMovesTheLiveBlocking()
{
    Rig rig = makeRig(m_doc, StageTarget::Kind::Person);
    MonitorProperties *mp = m_doc->monitorProperties();
    const quint32 apron = mp->addBlockingSet("Apron number");
    StageTarget::Blocked b;
    b.hasOffset = true;
    b.offset = QVector3D(0, 2.0f, 0);
    rig.rank->setBlocked(apron, b);
    const QVector3D home = rig.rank->position();
    const QVector3D onApron = rig.rank->positionIn(apron);

    QLCPalette *follow = new QLCPalette(QLCPalette::Effect, m_doc);
    follow->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/followspot.js");
    QVERIFY(m_doc->addPalette(follow));
    rig.scene->addPalette(follow->id());
    Collection *cue = new Collection(m_doc);
    cue->setName("Apron number");
    m_doc->addFunction(cue);
    QVERIFY(cue->addFunction(rig.scene->id()));
    cue->setBlocking(apron);

    MasterTimer timer(m_doc);
    ProgrammerController *pc = m_doc->programmer();
    auto tick = [&]() {
        pc->applyDesignJoystick();
        play(m_doc, timer, 1);
    };
    cue->start(&timer, FunctionParent::master());
    pc->slotProgrammerFunctionStarted(cue->id());
    for (int i = 0; i < 10; ++i)
        tick();
    QCOMPARE(mp->liveBlocking(), apron);

    pc->bindPanAxis();
    pc->slotControllerInputChanged(9, 0, 128, QString());
    pc->bindTiltAxis();
    pc->slotControllerInputChanged(9, 1, 128, QString());
    tick();
    pc->slotControllerInputChanged(9, 0, 230, QString());
    for (int i = 0; i < 30; ++i)
        tick();
    QVERIFY2(rig.rank->positionIn(apron).x() > onApron.x() + 0.5f,
             qPrintable(str(rig.rank->positionIn(apron))));
    QVERIFY2(near3(rig.rank->position(), home, 1e-4f), qPrintable(str(rig.rank->position())));
    QCOMPARE(rig.rank->blocked(apron).offset, b.offset);

    // The cue ends: back to the apron mark, Default untouched throughout.
    pc->slotControllerInputChanged(9, 0, 128, QString());
    cue->stop(FunctionParent::master());
    pc->slotProgrammerFunctionStopped(cue->id());
    for (int i = 0; i < 70; ++i)
        tick();
    QVERIFY2(near3(rig.rank->positionIn(apron), onApron, 1e-3f), qPrintable(str(rig.rank->positionIn(apron))));
    QVERIFY(near3(rig.rank->position(), home, 1e-4f));
    pc->clearAxisBindings();
}

/* A show's follow spot flown off its mark (Hold Last Position keeps where
   the beam was for the next cue), then another show: its first follow-spot
   cue starts on its own subject. The held beam was kept across the new
   show, so that subject jumped to where the old show's beam had been (CI,
   FollowSpotCue_Test::floorLightsChangedWhileTheCuePlays). */
void Blocking_Test::aNewShowsFollowSpotStartsOnItsOwnSubject()
{
    ProgrammerController *pc = m_doc->programmer();
    MasterTimer timer(m_doc);
    auto tick = [&]() {
        pc->applyDesignJoystick();
        play(m_doc, timer, 1);
    };
    auto followCue = [&](const Rig &rig) {
        QLCPalette *follow = new QLCPalette(QLCPalette::Effect, m_doc);
        follow->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/followspot.js");
        m_doc->addPalette(follow);
        rig.scene->addPalette(follow->id());
        Collection *cue = new Collection(m_doc);
        cue->setName("Solo");
        m_doc->addFunction(cue);
        cue->addFunction(rig.scene->id());
        return cue;
    };

    // The first show: its cue plays, the stick flies the subject stage left.
    {
        Rig rig = makeRig(m_doc, StageTarget::Kind::Person);
        const QVector3D home = rig.rank->position();
        Collection *cue = followCue(rig);
        cue->start(&timer, FunctionParent::master());
        pc->slotProgrammerFunctionStarted(cue->id());
        for (int i = 0; i < 10; ++i)
            tick();
        pc->bindPanAxis();
        pc->slotControllerInputChanged(9, 0, 128, QString());
        pc->bindTiltAxis();
        pc->slotControllerInputChanged(9, 1, 128, QString());
        tick();
        pc->slotControllerInputChanged(9, 0, 230, QString());
        for (int i = 0; i < 30; ++i)
            tick();
        pc->slotControllerInputChanged(9, 0, 128, QString());
        tick();
        QVERIFY2(rig.rank->positionIn(0).x() > home.x() + 0.5f, qPrintable(str(rig.rank->positionIn(0))));
        pc->clearAxisBindings();
        cue->stop(FunctionParent::master());
        pc->slotProgrammerFunctionStopped(cue->id());
        for (int i = 0; i < 70; ++i)
            tick();
    }

    // Another show, its subject where it stands; its cue plays.
    m_doc->clearContents();
    Rig rig = makeRig(m_doc, StageTarget::Kind::Person);
    rig.rank->setPosition(QVector3D(-1.5f, 3.0f, 0.0f));
    const QVector3D home = rig.rank->position();
    Collection *cue = followCue(rig);
    cue->start(&timer, FunctionParent::master());
    pc->slotProgrammerFunctionStarted(cue->id());
    for (int i = 0; i < 30; ++i)
        tick();
    QVERIFY(m_doc->programmer()->followSpotStatus().state != ProgrammerController::FollowSpotStatus::Off);
    QVERIFY2(near3(rig.rank->positionIn(0), home, 1e-4f), qPrintable(str(rig.rank->positionIn(0))));
    QVERIFY(near3(rig.rank->position(), home, 1e-4f));
    cue->stop(FunctionParent::master());
    pc->slotProgrammerFunctionStopped(cue->id());
    for (int i = 0; i < 70; ++i)
        tick();
    QVERIFY2(near3(rig.rank->position(), home, 1e-4f), qPrintable(str(rig.rank->position())));
}

/* The sets in the show, each target's place in them, a cue's blocking on
   the cue: all back as they were. */
void Blocking_Test::blockingSurvivesSaveAndLoad()
{
    Rig rig = makeRig(m_doc);
    MonitorProperties *mp = m_doc->monitorProperties();
    const quint32 apron = mp->addBlockingSet("Apron number");
    const quint32 finale = mp->addBlockingSet("Finale");
    StageTarget::Blocked b;
    b.hasOffset = true;
    b.offset = QVector3D(0.25f, 1.8f, 0);
    b.hasFootprint = true;
    b.footprint = QSizeF(3, 2);
    rig.rank->setBlocked(apron, b);
    StageTarget::Blocked l;
    l.hasLine = true;
    l.linePoints = { QVector3D(-1, 0, 0), QVector3D(1, 0, 0.5f) };
    rig.rank->setBlocked(finale, l);
    const QList<quint32> cues = makeCues(m_doc, rig, 3);
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(st->setCuesBlocking({ cues[1] }, apron));
    QVERIFY(st->setCuesBlocking({ cues[2] }, 0));

    QByteArray props, tree;
    {
        QXmlStreamWriter w(&props);
        w.writeStartDocument();
        QVERIFY(mp->saveXML(&w, m_doc));
        w.writeEndDocument();
    }
    {
        QXmlStreamWriter w(&tree);
        w.writeStartDocument();
        st->saveXML(&w);
        w.writeEndDocument();
    }
    QVERIFY(props.contains("<Blocking ID=\"1\" Name=\"Apron number\"/>"));
    QVERIFY(tree.contains("Blocking=\"1\""));
    QVERIFY(tree.contains("Blocking=\"0\""));

    Doc other(this);
    {
        QXmlStreamReader r(props);
        QVERIFY(r.readNextStartElement());
        QVERIFY(other.monitorProperties()->loadXML(r, &other));
    }
    {
        QXmlStreamReader r(tree);
        QVERIFY(r.readNextStartElement());
        QVERIFY(other.showTree()->loadXML(r));
    }
    MonitorProperties *mp2 = other.monitorProperties();
    QCOMPARE(mp2->blockingSets().size(), 2);
    QCOMPARE(mp2->blockingName(apron), QString("Apron number"));
    QCOMPARE(mp2->blockingName(finale), QString("Finale"));
    StageTarget *rank = mp2->stageTarget(rig.rank->id());
    QVERIFY(rank != nullptr);
    const StageTarget::Blocked back = rank->blocked(apron);
    QVERIFY(back.hasOffset && back.hasFootprint && !back.hasLine);
    QVERIFY(near3(back.offset, b.offset, 1e-3f));
    QCOMPARE(back.footprint, QSizeF(3, 2));
    const StageTarget::Blocked lineBack = rank->blocked(finale);
    QVERIFY(lineBack.hasLine && !lineBack.hasOffset);
    QCOMPARE(lineBack.linePoints.size(), 2);
    QVERIFY(near3(lineBack.linePoints.at(1), QVector3D(1, 0, 0.5f), 1e-3f));
    QCOMPARE(other.showTree()->cueOwnBlocking(cues[0]), ShowTree::invalidId());
    QCOMPARE(other.showTree()->cueBlocking(cues[1]), apron);
    QCOMPARE(other.showTree()->cueBlocking(cues[2]), quint32(0));
}

/* A show from before blocking: Default only, every cue in it, and what
   it plays byte for byte what it played -- a set it does not use changes
   nothing, and saving it again writes nothing new. */
void Blocking_Test::anOldShowLoadsWithDefaultAndPlaysTheSame()
{
    Rig rig = makeRig(m_doc);
    const QList<quint32> cues = makeCues(m_doc, rig, 2);
    MonitorProperties *mp = m_doc->monitorProperties();
    ShowTreeController *st = m_doc->showTree();

    // Save as it is: nothing about blocking in either file.
    QByteArray props, tree;
    {
        QXmlStreamWriter w(&props);
        QVERIFY(mp->saveXML(&w, m_doc));
    }
    {
        QXmlStreamWriter w(&tree);
        st->saveXML(&w);
    }
    QVERIFY(!props.contains("Blocking") && !props.contains("Blocked"));
    QVERIFY(!tree.contains("Blocking"));

    // Loaded: Default only, every cue in it.
    Doc other(this);
    {
        QXmlStreamReader r(props);
        QVERIFY(r.readNextStartElement());
        QVERIFY(other.monitorProperties()->loadXML(r, &other));
    }
    QVERIFY(other.monitorProperties()->blockingSets().isEmpty());
    for (quint32 c : cues)
        QCOMPARE(st->cueBlocking(c), quint32(0));

    // What it plays, before and after a set exists that no cue uses.
    QSignalSpy live(mp, &MonitorProperties::liveBlockingChanged);
    MasterTimer timer(m_doc);
    auto output = [&]() {
        Collection *coll = qobject_cast<Collection *>(m_doc->function(st->cue(cues[1])->collection));
        coll->start(&timer, FunctionParent::master());
        play(m_doc, timer);
        QCoreApplication::processEvents();
        play(m_doc, timer);
        const QByteArray out = dmx(m_doc);
        coll->stop(FunctionParent::master());
        play(m_doc, timer, 3);
        return out;
    };
    const QByteArray before = output();
    QVERIFY(before.mid(100, 4) != QByteArray(4, '\0'));    // the heads were aimed
    QCOMPARE(live.count(), 0);                              // and nothing changed blocking

    const quint32 apron = mp->addBlockingSet("Apron number");
    StageTarget::Blocked b;
    b.hasOffset = true;
    b.offset = QVector3D(0, 2, 0);
    rig.rank->setBlocked(apron, b);
    const QByteArray after = output();
    QCOMPARE(after, before);
    QCOMPARE(live.count(), 0);
}

/* BLK-01 lives in showreview_test (every check is fired and shown quiet
   there); here: the reach it reads changes with the blocking. */
void Blocking_Test::showReviewSaysWhenABlockingIsOutOfReach()
{
    Rig rig = makeRig(m_doc);
    MonitorProperties *mp = m_doc->monitorProperties();
    const quint32 up = mp->addBlockingSet("Flying");
    StageTarget::Blocked b;
    b.hasOffset = true;
    b.offset = QVector3D(0, -2, 14);        // straight over the pipe: no hung head tilts there
    rig.rank->setBlocked(up, b);
    auto reachable = [&]() {
        bool all = true;
        for (const AimSolver::SceneAim &a : AimSolver::sceneAims(m_doc, rig.scene))
            all = all && a.solution.reachable();
        return all;
    };
    {
        BlockingScope scope(0);
        QVERIFY(reachable());
    }
    {
        BlockingScope scope(up);
        QVERIFY(!reachable());
    }
}

namespace
{
    /* Cues 1 to 5, cue 3 with two sub-cues, and two people. */
    struct Moves
    {
        Moves(Doc *doc)
        {
            st = doc->showTree();
            mp = doc->monitorProperties();
            list = st->addCueList(st->addProduction("P"), "Main", ShowTree::ListMode::Tracking);
            for (int i = 0; i < 5; ++i)
                c << st->addCue(list, i - 1, QString("Cue %1").arg(i + 1));
            s1 = st->addSubCue(c[2], "Sub one");
            s2 = st->addSubCue(c[2], "Sub two");
            ann = mp->addStageTarget();
            ann->setName("Ann");
            ann->setPosition(QVector3D(2, 3, 0));
            bob = mp->addStageTarget();
            bob->setName("Bob");
            bob->setPosition(QVector3D(6, 3, 0));
        }
        QVector3D at(const StageTarget *t, quint32 cue) const { return t->positionIn(st->cueBlocking(cue)); }
        static StageTarget::Blocked by(float x, float y)
        {
            StageTarget::Blocked b;
            b.hasOffset = true;
            b.offset = QVector3D(x, y, 0);
            return b;
        }
        /** Where Ann is, cue by cue, sub-cues too: her x. */
        QList<int> annX() const
        {
            QList<int> out;
            for (quint32 id : QList<quint32>{ c[0], c[1], c[2], s1, s2, c[3], c[4] })
                out << qRound(at(ann, id).x());
            return out;
        }
        ShowTreeController *st;
        MonitorProperties *mp;
        quint32 list, s1, s2;
        QList<quint32> c;
        StageTarget *ann, *bob;
    };
}

void Blocking_Test::aRecordedMoveChangesThatCueAndTheOnesAfter()
{
    Moves m(m_doc);
    QCOMPARE(m.annX(), (QList<int>{ 2, 2, 2, 2, 2, 2, 2 }));
    QCOMPARE(m.st->targetMoveReach(m.c[1]).size(), 6);          // cue 2 on, with the sub-cues
    QCOMPARE(m.st->targetMoveReachText(m.c[1]), QString("changes 6 cues, 2 to 5"));
    QCOMPARE(m.st->targetMoveReachText(m.c[4]), QString("changes only this cue"));

    const int steps = m.st->undoDepth();
    QVERIFY(m.st->recordTargetMoves(m.c[1], { { m.ann->id(), Moves::by(3, 0) } }));
    QCOMPARE(m.st->undoDepth(), steps + 1);
    QCOMPARE(m.annX(), (QList<int>{ 2, 5, 5, 5, 5, 5, 5 }));
    QCOMPARE(m.ann->position(), QVector3D(2, 3, 0));

    // Its own row in cue 2, a tracked one in the rest, none in cue 1.
    QVERIFY(m.st->cueTargetMoves(m.c[0]).isEmpty());
    auto rows = m.st->cueTargetMoves(m.c[1]);
    QCOMPARE(rows.size(), 1);
    QVERIFY(rows[0].own && !rows[0].home && rows[0].target == m.ann->id());
    rows = m.st->cueTargetMoves(m.c[4]);
    QCOMPARE(rows.size(), 1);
    QVERIFY(!rows[0].own);
    QCOMPARE(rows[0].fromCue, m.c[1]);
    QCOMPARE(rows[0].cues, 3);
    rows = m.st->cueTargetMoves(m.s1);
    QVERIFY(rows.size() == 1 && !rows[0].own && rows[0].fromCue == m.c[1]);

    // Again in cue 4: cues 2 and 3 stay, and the change stops being cue 2's.
    QVERIFY(m.st->recordTargetMoves(m.c[3], { { m.ann->id(), Moves::by(5, 0) } }));
    QCOMPARE(m.annX(), (QList<int>{ 2, 5, 5, 5, 5, 7, 7 }));
    QCOMPARE(m.st->targetMoveReach(m.c[1], m.ann->id()).size(), 4);
    // Cue 2's changed: 4 and 5 keep their own.
    QVERIFY(m.st->recordTargetMoves(m.c[1], { { m.ann->id(), Moves::by(1, 0) } }));
    QCOMPARE(m.annX(), (QList<int>{ 2, 3, 3, 3, 3, 7, 7 }));
    // Bob, moved in cue 2 after that, tracks past Ann's cue 4.
    QVERIFY(m.st->recordTargetMoves(m.c[1], { { m.bob->id(), Moves::by(0, 2) } }));
    QCOMPARE(m.annX(), (QList<int>{ 2, 3, 3, 3, 3, 7, 7 }));
    for (int i = 1; i < 5; ++i)
        QCOMPARE(m.at(m.bob, m.c[i]).y(), 5.0f);
    QCOMPARE(m.at(m.bob, m.c[0]).y(), 3.0f);
    rows = m.st->cueTargetMoves(m.c[3]);
    QCOMPARE(rows.size(), 2);
    QVERIFY(rows[0].own && rows[0].target == m.ann->id());
    QVERIFY(!rows[1].own && rows[1].target == m.bob->id() && rows[1].fromCue == m.c[1]);

    // A sub-cue's move is that sub-cue's and the ones after it, not cue 4's.
    QVERIFY(m.st->recordTargetMoves(m.s2, { { m.ann->id(), Moves::by(-1, 0) } }));
    QCOMPARE(m.annX(), (QList<int>{ 2, 3, 3, 3, 1, 7, 7 }));

    // One step each, back to the start and forward again; saved and loaded.
    const QList<int> last = m.annX();
    const int sets = m.mp->blockingSets().size();
    while (m.st->undoDepth() > steps)
        QVERIFY(m.st->undo());
    QCOMPARE(m.annX(), (QList<int>{ 2, 2, 2, 2, 2, 2, 2 }));
    QVERIFY(m.mp->blockingSets().isEmpty());
    while (m.st->canRedo())
        QVERIFY(m.st->redo());
    QCOMPARE(m.annX(), last);
    QCOMPARE(m.mp->blockingSets().size(), sets);
    // Nothing moved is nothing to undo.
    const int depth = m.st->undoDepth();
    QVERIFY(!m.st->recordTargetMoves(m.c[3], { { m.ann->id(), Moves::by(5, 0) } }));
    QCOMPARE(m.st->undoDepth(), depth);
}

/* The show that asked for this: one set, "Post Announcer", named by a cue
   and again by a later one. Recording in the later one must not reach back. */
void Blocking_Test::aSharedSetIsCopiedForTheCueRecorded()
{
    Moves m(m_doc);
    const quint32 post = m.mp->addBlockingSet("Post Announcer");
    m.ann->setBlocked(post, Moves::by(-2, 0));
    QVERIFY(m.st->setCuesBlocking({ m.c[0], m.c[2] }, post));
    QCOMPARE(m.annX(), (QList<int>{ 0, 0, 0, 0, 0, 0, 0 }));
    // Cue 3 repeats what tracks in: not a move of its own.
    QVERIFY(m.st->cueTargetMoves(m.c[0]).first().own);
    QVERIFY(!m.st->cueTargetMoves(m.c[2]).first().own);
    // ... so a change in cue 1 goes on through it.
    QCOMPARE(m.st->targetMoveReach(m.c[0], m.ann->id()).size(), 7);

    QVERIFY(m.st->recordTargetMoves(m.c[2], { { m.ann->id(), Moves::by(4, 0) } }));
    QCOMPARE(m.annX(), (QList<int>{ 0, 0, 6, 6, 6, 6, 6 }));
    QCOMPARE(m.ann->positionIn(post).x(), 0.0f);
    QCOMPARE(m.mp->blockingSets().size(), 2);
    QVERIFY(m.st->undo());
    QCOMPARE(m.annX(), (QList<int>{ 0, 0, 0, 0, 0, 0, 0 }));
    QCOMPARE(m.mp->blockingSets().size(), 1);

    // Every cue that plays it changes: the set itself, no copy.
    QVERIFY(m.st->recordTargetMoves(m.c[0], { { m.ann->id(), Moves::by(1, 0) } }));
    QCOMPARE(m.annX(), (QList<int>{ 3, 3, 3, 3, 3, 3, 3 }));
    QCOMPARE(m.mp->blockingSets().size(), 1);
    QVERIFY(m.st->undo());
    QCOMPARE(m.ann->positionIn(post).x(), 0.0f);

    // A cue set to Default on purpose sends everyone home: nothing goes past it.
    QVERIFY(m.st->setCuesBlocking({ m.c[3] }, 0));
    QCOMPARE(m.st->targetMoveReach(m.c[0], m.ann->id()).size(), 5);
    QVERIFY(m.st->recordTargetMoves(m.c[0], { { m.ann->id(), Moves::by(1, 0) } }));
    QCOMPARE(m.annX(), (QList<int>{ 3, 3, 3, 3, 3, 2, 2 }));
}

void Blocking_Test::sendingHomeAndDeletingAMove()
{
    Moves m(m_doc);
    QVERIFY(m.st->recordTargetMoves(m.c[1], { { m.ann->id(), Moves::by(3, 0) }, { m.bob->id(), Moves::by(0, 1) } }));
    QVERIFY(m.st->sendTargetsHome(m.c[3], { m.ann->id() }));
    QCOMPARE(m.annX(), (QList<int>{ 2, 5, 5, 5, 5, 2, 2 }));
    QCOMPARE(m.at(m.bob, m.c[4]).y(), 4.0f);                    // Bob stays moved
    auto rows = m.st->cueTargetMoves(m.c[3]);
    QVERIFY(rows[0].own && rows[0].home && rows[0].target == m.ann->id());
    // Deleted: it stays where the cue before has it, and cue 4 tracks again.
    QVERIFY(m.st->deleteTargetMoves(m.c[3], { m.ann->id() }));
    QCOMPARE(m.annX(), (QList<int>{ 2, 5, 5, 5, 5, 5, 5 }));
    QCOMPARE(m.st->cue(m.c[3])->blocking, ShowTree::invalidId());
    QCOMPARE(m.mp->blockingSets().size(), 1);
    // The last moves deleted: the show is as it was, no set left behind.
    QVERIFY(m.st->deleteTargetMoves(m.c[1], { m.ann->id(), m.bob->id() }));
    QCOMPARE(m.annX(), (QList<int>{ 2, 2, 2, 2, 2, 2, 2 }));
    for (quint32 id : std::as_const(m.c))
        QVERIFY(m.st->cueTargetMoves(id).isEmpty());
    QVERIFY(m.st->undo() && m.st->undo());
    QCOMPARE(m.annX(), (QList<int>{ 2, 5, 5, 5, 5, 2, 2 }));
}

/* Ann goes to 5 in cue 2 and Bob to 9 in cue 4. A set holds them both, so
   cue 4's has Ann at 5 as well: taken elsewhere it must bring only Bob. */
void Blocking_Test::aCueTakesOnlyItsOwnMovesAlong_data()
{
    QTest::addColumn<QString>("what");
    QTest::addColumn<QString>("then");                  // cue by cue: Ann's x, Bob's x
    QTest::addColumn<int>("sets");
    QTest::newRow("paste Ann's cue at the end") << "paste 1 4" << "2,6 5,6 5,6 5,9 5,9 5,9" << 3;
    QTest::newRow("paste Bob's cue at the start") << "paste 3 0" << "2,6 2,9 5,9 5,9 5,9 5,9" << 3;
    QTest::newRow("duplicate Ann's cue") << "dup 1" << "2,6 5,6 5,6 5,6 5,9 5,9" << 2;
    QTest::newRow("Ann's cue to a number") << "number 1" << "2,6 5,6 5,6 5,9 5,9 5,9" << 3;
    QTest::newRow("Ann's cue onto the last") << "onto 1 4" << "2,6 5,6 5,6 5,9 5,9" << 3;
    QTest::newRow("Bob's cue onto the first") << "onto 3 0" << "2,9 5,9 5,9 5,9 5,9" << 3;
    QTest::newRow("Bob's cue to the start") << "move 3 0" << "2,9 2,9 5,9 5,9 5,9" << 2;
    QTest::newRow("Ann's cue to the end") << "move 1 4" << "2,6 2,6 2,9 2,9 5,9" << 2;
    QTest::newRow("Ann's cue by a new number") << "renumber 1" << "2,6 2,6 2,9 2,9 5,9" << 2;
    QTest::newRow("swap the two") << "swap 1 3" << "2,6 2,9 2,9 5,9 5,9" << 2;
    QTest::newRow("delete Ann's cue") << "delete 1" << "2,6 2,6 2,9 2,9" << 2;
    QTest::newRow("delete Bob's cue") << "delete 3" << "2,6 5,6 5,6 5,6" << 2;
    QTest::newRow("a cue between that moves nobody") << "delete 2" << "2,6 5,6 5,9 5,9" << 2;
    QTest::newRow("Ann's cue a sub-cue of the first") << "sub 1" << "2,6 2,6 2,9 2,9" << 2;
}

void Blocking_Test::aCueTakesOnlyItsOwnMovesAlong()
{
    QFETCH(QString, what);
    QFETCH(QString, then);
    QFETCH(int, sets);
    ShowTreeController *st = m_doc->showTree();
    MonitorProperties *mp = m_doc->monitorProperties();
    const quint32 list = st->addCueList(st->addProduction("P"), "Main", ShowTree::ListMode::Tracking);
    QList<quint32> c;
    for (int i = 0; i < 5; ++i)
        c << st->addCue(list, i - 1, QString("Cue %1").arg(i + 1));
    StageTarget *ann = mp->addStageTarget(), *bob = mp->addStageTarget();
    ann->setPosition(QVector3D(2, 3, 0));
    bob->setPosition(QVector3D(6, 3, 0));
    QVERIFY(st->recordTargetMoves(c[1], { { ann->id(), Moves::by(3, 0) } }));
    QVERIFY(st->recordTargetMoves(c[3], { { bob->id(), Moves::by(3, 0) } }));
    auto all = [&]() {
        QStringList out;
        for (const Cue &q : st->cueList(list)->cues)
        {
            const quint32 b = st->cueBlocking(q.id);
            out << QString("%1,%2").arg(qRound(ann->positionIn(b).x())).arg(qRound(bob->positionIn(b).x()));
        }
        return out.join(' ');
    };
    const QString was = all();
    QCOMPARE(was, QString("2,6 5,6 5,6 5,9 5,9"));

    const QString verb = what.section(' ', 0, 0);
    const quint32 one = c.value(what.section(' ', 1, 1).toInt()), two = c.value(what.section(' ', 2, 2).toInt());
    const int depth = st->undoDepth();
    if (verb == "paste")
        QCOMPARE(st->pasteCues({ one }, two).size(), 1);
    else if (verb == "dup")
        QVERIFY(st->duplicateCue(one) != ShowTree::invalidId());
    else if (verb == "number")
        QVERIFY(st->copyCueToNumber(one, list, "9") != ShowTree::invalidId());
    else if (verb == "onto")
        QVERIFY(st->copyCueOnto(one, { two }));
    else if (verb == "move")
        QVERIFY(st->moveCues({ one }, two, two == c[4]));
    else if (verb == "renumber")
    {
        Cue q = *st->cue(one);
        q.number = "9";
        QVERIFY(st->setCue(q));
    }
    else if (verb == "swap")
        QVERIFY(st->swapCues(one, two));
    else if (verb == "delete")
        QVERIFY(st->removeCue(one));
    else if (verb == "sub")
        QVERIFY(st->makeSubCues({ one }));
    QCOMPARE(all(), then);
    QCOMPARE(mp->blockingSets().size(), sets);
    QCOMPARE(st->undoDepth(), depth + 1);

    // One step: the places come back with the cues, and go again.
    QVERIFY(st->undo());
    QCOMPARE(all(), was);
    QCOMPARE(mp->blockingSets().size(), 2);
    QVERIFY(st->redo());
    QCOMPARE(all(), then);
    QCOMPARE(mp->blockingSets().size(), sets);
}

/* A set given to cues by its name, and Default given on purpose, say where
   everyone is: that goes along whole. */
void Blocking_Test::aSetNamedByCuesStaysWhole()
{
    Moves m(m_doc);
    const quint32 post = m.mp->addBlockingSet("Post Announcer");
    m.ann->setBlocked(post, Moves::by(-2, 0));
    m.bob->setBlocked(post, Moves::by(1, 0));
    QVERIFY(m.st->setCuesBlocking({ m.c[0], m.c[2] }, post));
    QVERIFY(m.st->setCuesBlocking({ m.c[3] }, 0));
    QCOMPARE(m.annX(), (QList<int>{ 0, 0, 0, 0, 0, 2, 2 }));
    // The first of the two gone: the second still names it.
    QVERIFY(m.st->removeCue(m.c[0]));
    QCOMPARE(m.st->cueOwnBlocking(m.c[2]), post);
    QCOMPARE(m.ann->positionIn(m.st->cueBlocking(m.c[1])).x(), 2.0f);
    QCOMPARE(m.ann->positionIn(m.st->cueBlocking(m.c[2])).x(), 0.0f);
    QCOMPARE(m.bob->positionIn(m.st->cueBlocking(m.c[2])).x(), 7.0f);
    QVERIFY(m.st->undo());
    // Default, moved up: everyone goes home there.
    QVERIFY(m.st->moveCues({ m.c[3] }, m.c[1], false));
    QCOMPARE(m.st->cueOwnBlocking(m.c[3]), quint32(0));
    QCOMPARE(m.annX(), (QList<int>{ 0, 2, 0, 0, 0, 2, 0 }));
    QCOMPARE(m.mp->blockingSets().size(), 1);
}

/* Duplicated beside its cue, a move says nothing new there. Dragged on from
   there, it is still that cue's move, and still the only one. */
void Blocking_Test::aMoveSaidAgainIsNotLost()
{
    Moves m(m_doc);
    QVERIFY(m.st->recordTargetMoves(m.c[0], { { m.bob->id(), Moves::by(1, 0) } }));
    QVERIFY(m.st->recordTargetMoves(m.c[2], { { m.ann->id(), Moves::by(3, 0) } }));
    QVERIFY(m.st->recordTargetMoves(m.c[4], { { m.ann->id(), StageTarget::Blocked() }, { m.bob->id(), StageTarget::Blocked() } }));
    const quint32 copy = m.st->duplicateCue(m.c[2]);
    QVERIFY(copy != ShowTree::invalidId());
    QCOMPARE(m.at(m.ann, copy).x(), 5.0f);
    QVERIFY(m.st->moveCues({ copy }, m.c[4], true));
    QCOMPARE(m.at(m.ann, m.c[4]).x(), 2.0f);
    QCOMPARE(m.at(m.ann, copy).x(), 5.0f);              // Ann, as copied
    QCOMPARE(m.at(m.bob, copy).x(), 6.0f);              // Bob stays home: not that cue's
}

void Blocking_Test::aSubCuesMoveComesWithItsCue()
{
    Moves m(m_doc);
    // Ann moves in a sub-cue of cue 1, Bob in cue 3 for good.
    const quint32 sub = m.st->addSubCue(m.c[0], "Ann walks");
    QVERIFY(m.st->recordTargetMoves(sub, { { m.ann->id(), Moves::by(3, 0) } }));
    QVERIFY(m.st->recordTargetMoves(m.c[2], { { m.bob->id(), Moves::by(1, 0) } }));
    QCOMPARE(m.at(m.ann, sub).x(), 5.0f);
    QCOMPARE(m.at(m.bob, sub).x(), 6.0f);
    const quint32 copy = m.st->pasteCues({ m.c[0] }, m.c[4]).value(0);
    const ShowTree::CueList *subs = m.st->cueList(m.st->subCueList(copy));
    QVERIFY(subs != nullptr);
    QCOMPARE(m.at(m.ann, copy).x(), 2.0f);
    QCOMPARE(m.at(m.ann, subs->cues.first().id).x(), 5.0f);
    QCOMPARE(m.at(m.bob, subs->cues.first().id).x(), 7.0f);    // where cue 3 left them
    QCOMPARE(m.at(m.bob, sub).x(), 6.0f);
}

/* A set on stage in Operate is not changed under it: the cue has another at
   its next GO. */
void Blocking_Test::inOperateWhatIsOnStageStays()
{
    Moves m(m_doc);
    QVERIFY(m.st->recordTargetMoves(m.c[1], { { m.ann->id(), Moves::by(3, 0) } }));
    QVERIFY(m.st->recordTargetMoves(m.c[3], { { m.bob->id(), Moves::by(3, 0) } }));
    const quint32 live = m.st->cueBlocking(m.c[3]);
    m_doc->setMode(Doc::Operate);
    m.mp->setLiveBlocking(live);
    QVERIFY(m.st->removeCue(m.c[1]));
    QCOMPARE(m.mp->liveBlocking(), live);
    QCOMPARE(m.ann->positionIn(live).x(), 5.0f);
    QCOMPARE(m.at(m.ann, m.c[3]).x(), 2.0f);
    QCOMPARE(m.at(m.bob, m.c[3]).x(), 9.0f);
}

void Blocking_Test::movingTheHomeLeavesRecordedPlaces()
{
    Moves m(m_doc);
    QVERIFY(m.st->recordTargetMoves(m.c[1], { { m.ann->id(), Moves::by(3, 0) } }));
    const quint32 set = m.st->cueBlocking(m.c[1]);
    m.bob->setBlocked(set, Moves::by(0, 0));                    // named, never moved
    m.ann->moveHome(QVector3D(1, 1, 0));
    m.bob->moveHome(QVector3D(9, 1, 0));
    QCOMPARE(m.at(m.ann, m.c[0]), QVector3D(1, 1, 0));
    QCOMPARE(m.at(m.ann, m.c[1]), QVector3D(5, 3, 0));          // recorded: stays
    QCOMPARE(m.at(m.bob, m.c[1]), QVector3D(9, 1, 0));          // not moved: at its home
}

void Blocking_Test::recordingEndsWithItsCueAndDesign()
{
    Moves m(m_doc);
    QSignalSpy spy(m.st, &ShowTreeController::recordingMovesChanged);
    QVERIFY(!m.st->setRecordingMoves(true));                    // no cue in edit
    m.st->pickCue(m.c[1]);
    QVERIFY(m.st->setRecordingMoves(true));
    QCOMPARE(m.st->movesCue(), m.c[1]);
    QCOMPARE(spy.count(), 1);
    m.st->pickCue(m.c[2]);
    QVERIFY(!m.st->isRecordingMoves());
    QVERIFY(m.st->setRecordingMoves(true));
    m_doc->setMode(Doc::Operate);
    QVERIFY(!m.st->isRecordingMoves());
    QVERIFY(!m.st->setRecordingMoves(true));
    m_doc->setMode(Doc::Design);
    QVERIFY(!m.st->isRecordingMoves());                         // not back by itself
}

/* The stick on an Aim look in Design, the cue in edit showing: the target's
   home; nothing when the cue moves it; the cue, while Record Moves in Cue is
   on, as one step once the stick rests. */
void Blocking_Test::theStickInDesignMovesTheHomeUnlessRecording()
{
    Rig rig = makeRig(m_doc, StageTarget::Kind::Person);
    Moves m(m_doc);
    ProgrammerController *pc = m_doc->programmer();
    MasterTimer timer(m_doc);
    auto run = [&](int stick, int ticks) {
        pc->slotControllerInputChanged(9, 0, uchar(stick), QString());
        for (int i = 0; i < ticks; ++i)
        {
            pc->applyDesignJoystick();
            play(m_doc, timer, 1);
        }
    };
    m.st->pickCue(m.c[1]);
    pc->setFocusedScene(rig.scene->id());
    rig.scene->start(&timer, FunctionParent::master());
    pc->bindPanAxis();
    pc->slotControllerInputChanged(9, 0, 128, QString());
    pc->bindTiltAxis();
    pc->slotControllerInputChanged(9, 1, 128, QString());
    run(128, 3);
    const QVector3D home = rig.rank->position();

    // Not recording, not moved in the cue: its home.
    run(230, 30);
    run(128, 40);
    QTest::qWait(450);
    run(128, 2);
    const QVector3D home2 = rig.rank->position();
    QVERIFY2(home2.x() > home.x() + 0.3f, qPrintable(str(home2)));
    QVERIFY(m.st->cueTargetMoves(m.c[1]).isEmpty());

    // Recording: the cue, one step, the home where it was.
    QVERIFY(m.st->setRecordingMoves(true));
    const int depth = m.st->undoDepth();
    run(230, 30);
    run(128, 40);
    QTest::qWait(450);
    run(128, 2);
    QCOMPARE(m.st->undoDepth(), depth + 1);
    QVERIFY2(near3(rig.rank->position(), home2, 1e-3f), qPrintable(str(rig.rank->position())));
    const quint32 set = m.st->cueBlocking(m.c[1]);
    const QVector3D there = rig.rank->positionIn(set);
    QVERIFY2(there.x() > home2.x() + 0.3f, qPrintable(str(there)));

    // Recording off, the cue moves it: the stick leaves it, and says why.
    m.st->setRecordingMoves(false);
    m.mp->setLiveBlocking(set);
    QSignalSpy said(pc, &ProgrammerController::operatorAnnounce);
    run(230, 20);
    run(128, 5);
    QVERIFY(near3(rig.rank->positionIn(set), there, 1e-3f));
    QVERIFY(near3(rig.rank->position(), home2, 1e-3f));
    bool told = false;
    for (const QList<QVariant> &a : std::as_const(said))
        told |= a.first().toString().contains("Record Moves in Cue");
    QVERIFY(told);
    pc->clearAxisBindings();
    rig.scene->stop(FunctionParent::master());
}

void Blocking_Test::aMoveIsTriedPartWayInThePreviewOnly()
{
    Moves m(m_doc);
    ShowTreeController *st = m.st;
    const quint32 ann = m.ann->id();
    QVERIFY(st->recordTargetMoves(m.c[1], { { ann, Moves::by(4, 0) } }));
    QVERIFY(st->recordTargetMoves(m.c[3], { { ann, StageTarget::Blocked() } }));   // home again
    const int depth = st->undoDepth();
    auto x = [&](int cue) { return m.at(m.ann, m.c[cue]).x(); };

    // Only the cue in preview, and only a move of its own.
    QVERIFY(!st->setPreviewTargetMove(m.c[1], ann, 0.5));
    st->pickCue(m.c[2]);
    QVERIFY(!st->setPreviewTargetMove(m.c[2], ann, 0.5));       // it tracks in
    st->pickCue(m.c[1]);
    QVERIFY(!st->setPreviewTargetMove(m.c[1], m.bob->id(), 0.5));

    QSignalSpy views(m.mp, &MonitorProperties::stageTargetsChanged);
    m_doc->resetModified();
    QVERIFY(st->setPreviewTargetMove(m.c[1], ann, 0.25));
    QCOMPARE(x(1), 3.0f);
    QCOMPARE(m.mp->targetPosition(m.ann, st->cueBlocking(m.c[1])).x(), 3.0f);
    QCOMPARE(st->previewTargetMove(m.c[1], ann), 0.25);
    QVERIFY(st->setPreviewTargetMove(m.c[1], ann, 0));          // MUTE
    QCOMPARE(x(1), 2.0f);
    QTRY_COMPARE(views.count(), 1);                             // the views hear once
    // The show doesn't know: its rows, its undo, a cue read on its own.
    QVERIFY(!m_doc->isModified());
    QCOMPARE(st->undoDepth(), depth);
    QCOMPARE(st->cueTargetMoves(m.c[1]).size(), 1);
    QCOMPARE(m.ann->blocked(st->cueBlocking(m.c[1])).offset.x(), 4.0f);
    {
        BlockingScope blind(st->cueBlocking(m.c[1]));
        QCOMPARE(m.mp->targetPosition(m.ann).x(), 6.0f);
    }
    QVERIFY(st->setPreviewTargetMove(m.c[1], ann, 1));
    QCOMPARE(x(1), 6.0f);
    QVERIFY(!m.ann->isPreviewing());

    // Another cue, Operate and a run taking the stage each let go of it.
    QVERIFY(st->setPreviewTargetMove(m.c[1], ann, 0.5));
    st->pickCue(m.c[3]);
    QCOMPARE(x(1), 6.0f);
    QCOMPARE(st->previewTargetMove(m.c[1], ann), 1.0);
    QVERIFY(st->setPreviewTargetMove(m.c[3], ann, 0));          // going home, tried: it stays
    QCOMPARE(x(3), 6.0f);
    m_doc->setMode(Doc::Operate);
    QCOMPARE(x(3), 2.0f);
    m_doc->setMode(Doc::Design);
    st->pickCue(m.c[1]);
    QVERIFY(st->setPreviewTargetMove(m.c[1], ann, 0.5));
    st->takeStageForRun();
    QCOMPARE(x(1), 6.0f);
    st->resumePreview();

    // Moved by hand while it shows part way: from there, for real.
    QVERIFY(st->setPreviewTargetMove(m.c[1], ann, 0.5));
    m.mp->setTargetPositionIn(m.ann, st->cueBlocking(m.c[1]), QVector3D(6, 3, 0));
    QCOMPARE(x(1), 6.0f);
    QCOMPARE(st->previewTargetMove(m.c[1], ann), 1.0);

    // ENTER: stored where it shows, one step; Undo puts the move back whole.
    QVERIFY(st->setPreviewTargetMove(m.c[1], ann, 0.5));
    QVERIFY(st->recordTargetMoves(m.c[1], { { ann, st->targetMoveAt(m.c[1], ann, 0.5) } }));
    QVERIFY(!m.ann->isPreviewing());
    QCOMPARE(m.annX(), (QList<int>{ 2, 4, 4, 4, 4, 2, 2 }));
    QCOMPARE(st->undoDepth(), depth + 1);
    QVERIFY(st->undo());
    QCOMPARE(m.annX(), (QList<int>{ 2, 6, 6, 6, 6, 2, 2 }));
    // Stored at the bottom, it is no move any more.
    QVERIFY(st->recordTargetMoves(m.c[1], { { ann, st->targetMoveAt(m.c[1], ann, 0) } }));
    QVERIFY(st->cueTargetMoves(m.c[1]).isEmpty());
}

/* A hit picked in Design plays over its cue: the targets stand where that
   cue recorded them, not where a move was being tried, and a hit has no move
   of its own to try. */
void Blocking_Test::aHitOverACueKeepsItsRecordedMoves()
{
    Rig rig = makeRig(m_doc, StageTarget::Kind::Person);
    Moves m(m_doc);
    ShowTree::Target spots;
    spots.groups << rig.group->id();
    QVERIFY(m.st->setLayerLook(m.c[1], m.st->addLayer(m.c[1], spots), m.st->lookForPalette(rig.aim->id())));
    const quint32 ann = m.ann->id();
    QVERIFY(m.st->recordTargetMoves(m.c[1], { { ann, Moves::by(4, 0) } }));
    const quint32 hit = m.st->addHit(ShowTree::HitScope::Cue, m.c[1], "Stab");
    m.st->pickCue(m.c[1]);
    QVERIFY(m.st->setPreviewTargetMove(m.c[1], ann, 0.5));
    QCOMPARE(m.ann->positionIn(m.mp->liveBlocking()).x(), 4.0f);
    m.st->pickCue(hit);
    QCOMPARE(m.st->previewUnderCue(), m.c[1]);
    QCOMPARE(m.mp->liveBlocking(), m.st->cueBlocking(m.c[1]));
    QCOMPARE(m.ann->positionIn(m.mp->liveBlocking()).x(), 6.0f);
    QVERIFY(!m.st->setPreviewTargetMove(hit, ann, 0.5));
    QVERIFY(!m.st->setPreviewTargetMove(m.c[1], ann, 0.5));
}

void Blocking_Test::theLayersAimedAtATarget()
{
    Rig rig = makeRig(m_doc, StageTarget::Kind::Person);
    Moves m(m_doc);
    ShowTree::Target spots;
    spots.groups << rig.group->id();
    const quint32 aimed = m.st->addLayer(m.c[1], spots);
    QVERIFY(m.st->setLayerLook(m.c[1], aimed, m.st->lookForPalette(rig.aim->id())));
    QCOMPARE(m.st->layersAimedAt(m.c[1], rig.rank->id()), QList<quint32>() << aimed);
    QVERIFY(m.st->layersAimedAt(m.c[1], m.ann->id()).isEmpty());
    QVERIFY(m.st->layersAimedAt(m.c[0], rig.rank->id()).isEmpty());

    // The lights go part way with the target.
    QVERIFY(m.st->recordTargetMoves(m.c[1], { { rig.rank->id(), Moves::by(3, 0) } }));
    m.st->pickCue(m.c[1]);
    MasterTimer *timer = m_doc->masterTimer();
    play(m_doc, *timer, 5);
    const QVector3D moved = m.mp->targetAimPoint(rig.rank, false, m.st->cueBlocking(m.c[1]));
    QVERIFY(missBy(m_doc, rig.spots[0], moved) < 0.1);
    QVERIFY(m.st->setPreviewTargetMove(m.c[1], rig.rank->id(), 0));
    play(m_doc, *timer, 5);
    QVERIFY(missBy(m_doc, rig.spots[0], m.mp->targetAimPoint(rig.rank, false, 0)) < 0.1);
    QVERIFY(missBy(m_doc, rig.spots[0], moved) > 1.0);
    m.st->stopPreview();
    QVERIFY(!rig.rank->isPreviewing());
}

void Blocking_Test::aMoveGoesToAPointByName()
{
    Moves m(m_doc);
    for (StageTarget *t : { m.ann, m.bob })
        t->setKind(StageTarget::Kind::Person);
    m.mp->setGridUnits(MonitorProperties::Meters);
    m.mp->setGridSize(QVector3D(12, 5, 9));
    const QRectF stage(0, 0, 12, double(m.mp->downstageEdgeY()));
    auto point = [&](const QString &name) {
        for (const StagePoints::Point &p : StagePoints::all(m.mp))
            if (p.name == name)
                return p;
        return StagePoints::Point();
    };
    // Nine areas, C on the centre line, SL to the audience's right; no people.
    QCOMPARE(StagePoints::all(m.mp).size(), 9);
    QCOMPARE(point("C").pos.x(), 6.0f);
    QCOMPARE(point("DSL").pos.x(), 10.0f);
    QCOMPARE(point("DSR").pos.x(), 2.0f);
    QVERIFY(qAbs(point("DSC").pos.y() - float(stage.height() * 5 / 6)) < 0.001f);
    QVERIFY(point("DSC").pos.y() > point("USC").pos.y());

    // The show's own: first, and its DSC is the DSC.
    StageTarget *podium = m.mp->addStageTarget();
    podium->setName("Podium");
    podium->setPosition(QVector3D(9, 2, 0));
    StageTarget *dsc = m.mp->addStageTarget();
    dsc->setName("dsc");
    dsc->setPosition(QVector3D(5, 4, 0));
    QCOMPARE(StagePoints::all(m.mp).size(), 10);
    QCOMPARE(StagePoints::all(m.mp).first().name, QString("dsc"));
    QVERIFY(point("DSC").name.isEmpty());
    QCOMPARE(StagePoints::placeText(m.mp, QVector3D(9.1f, 2, 1)), QString("Podium"));
    QCOMPARE(StagePoints::placeText(m.mp, QVector3D(9.3f, 2, 0)), m.mp->stagePositionText(QVector3D(9.3f, 2, 0)));

    // Ann goes there from cue 2, to a stage area from cue 4.
    const quint32 ann = m.ann->id();
    QVERIFY(m.st->moveTargetTo(m.c[1], ann, podium->position()));
    QVERIFY(m.st->moveTargetTo(m.c[3], ann, point("C").pos));
    QCOMPARE(m.annX(), (QList<int>{ 2, 9, 9, 9, 9, 6, 6 }));
    auto text = [&](int cue) {
        return m.st->targetMoveText(ann, ShowTreeController::targetState(m.ann, m.st->cueBlocking(m.c[cue])));
    };
    QCOMPARE(text(0), QString("Target Ann to home"));
    QCOMPARE(text(1), QString("Target Ann to Podium"));
    QCOMPARE(text(3), QString("Target Ann to C"));
    QCOMPARE(m.st->undoText(), QString("Target Ann to C"));
    QVERIFY(m.st->sendTargetOffStage(m.c[4], ann));
    QCOMPARE(text(4), QString("Target Ann to off stage"));
    QVERIFY(m.st->moveTargetTo(m.c[4], ann, point("SL").pos));      // back on
    QCOMPARE(text(4), QString("Target Ann to SL"));
    QVERIFY(!m.st->moveTargetTo(m.c[4], ann, point("SL").pos));     // there already

    // The mark goes: the move to it with it, and no other.
    const StagePoints::Moves moves = StagePoints::movesTo(m.mp, podium->id());
    QCOMPARE(m.st->cuesMoving(moves), QStringList{ "Ann in 2" });
    podium->moveHome(QVector3D(8, 3, 0));
    StagePoints::carry(m.mp, moves, QVector3D(-1, 1, 0));
    QCOMPARE(m.annX().at(1), 8);
    QCOMPARE(text(1), QString("Target Ann to Podium"));
    QCOMPARE(text(3), QString("Target Ann to C"));
    // Going home isn't going to the mark home is on.
    podium->moveHome(m.ann->position());
    QCOMPARE(StagePoints::movesTo(m.mp, podium->id()).size(), 0);

    // A prop put down from a hand stands at the point.
    StageTarget *cane = m.mp->addStageTarget();
    cane->setName("Cane");
    cane->setKind(StageTarget::Kind::Staff);
    StageTarget::Blocked held;
    held.hold = StageTarget::Hold::HeldBy;
    held.holder = ann;
    QVERIFY(m.st->recordTargetMoves(m.c[1], { { cane->id(), held } }));
    QCOMPARE(m.st->undoText(), QString("Target Cane to Ann's hand"));
    QVERIFY(m.st->moveTargetTo(m.c[2], cane->id(), point("C").pos));
    QCOMPARE(m.st->undoText(), QString("Target Cane to C"));
    QVERIFY(m.mp->targetHolder(cane, m.st->cueBlocking(m.c[2])) == nullptr);
    QCOMPARE(m.mp->targetPosition(cane, m.st->cueBlocking(m.c[2])).x(), 6.0f);
}

namespace
{
    /* How far (metres) the beams pass from the upright line through a
       subject standing at @p at, the worse of the two: a follow spot frames
       its subject, so the height is its own. */
    double missStanding(Doc *doc, const Rig &rig, const QVector3D &at)
    {
        double worst = 0.0;
        for (Fixture *spot : rig.spots)
        {
            double best = 1.0e9;
            for (int cm = 0; cm <= 200; cm += 2)
                best = qMin(best, missBy(doc, spot, at + QVector3D(0, 0, float(cm) / 100.0f)));
            worst = qMax(worst, best);
        }
        return worst;
    }

    /* Cues as the Show Tree plays them, each a Collection with its blocking:
       the spots on a subject, with a follow spot look or their Aim alone,
       and a stick to fly it with. */
    struct Spots
    {
        enum Look { Aimed, Follows, Persists, Snaps };

        explicit Spots(Doc *d)
            : doc(d), rig(makeRig(d, StageTarget::Kind::Person)), timer(d), pc(d->programmer()),
              mp(d->monitorProperties())
        {
            bob = mp->addStageTarget();
            bob->setName("Bob");
            bob->setKind(StageTarget::Kind::Person);
            bob->setPosition(QVector3D(-1.0f, 3.0f, 0.0f));
            pc->bindPanAxis();
            pc->slotControllerInputChanged(9, 0, 128, QString());
            pc->bindTiltAxis();
            pc->slotControllerInputChanged(9, 1, 128, QString());
        }
        ~Spots()
        {
            for (Collection *c : std::as_const(cues))
                c->stop(FunctionParent::master());
            if (levels != nullptr)
                levels->stop(FunctionParent::master());
            play(doc, timer, 5);
            pc->clearAxisBindings();
        }

        Collection *cue(quint32 blocking, StageTarget *who, Look look)
        {
            Scene *scene = new Scene(doc);
            doc->addFunction(scene);
            for (Fixture *spot : rig.spots)
                scene->addFixture(spot->id());
            QLCPalette *aim = new QLCPalette(QLCPalette::Aim, doc);
            aim->setStageTargetId(who->id());
            doc->addPalette(aim);
            scene->addPalette(aim->id());
            if (look != Aimed)
            {
                QLCPalette *follow = new QLCPalette(QLCPalette::Effect, doc);
                follow->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/followspot.js");
                follow->setPersistent(look == Persists);
                if (look == Snaps)
                    follow->setEffectParamValues({ { QStringLiteral("followMode"), 1.0 } });
                doc->addPalette(follow);
                scene->addPalette(follow->id());
            }
            Collection *c = new Collection(doc);
            doc->addFunction(c);
            c->addFunction(scene->id());
            c->setBlocking(blocking);
            cues << c;
            return c;
        }
        /* As the Show Tree bakes a list of them: each with the blocking the
           one before it leaves, so it knows whom it places. */
        void list(const QList<Collection *> &in)
        {
            quint32 before = 0;
            for (Collection *c : in)
            {
                c->setBlocking(c->blocking(), before);
                before = c->blocking();
            }
        }
        /* The lights' own level, from a scene of its own under every cue. */
        void light(uchar level)
        {
            if (levels == nullptr)
            {
                levels = new Scene(doc);
                doc->addFunction(levels);
            }
            levels->stop(FunctionParent::master());
            play(doc, timer, 2);
            for (Fixture *spot : rig.spots)
                levels->setValue(spot->id(), 4, level);
            levels->start(&timer, FunctionParent::master());
            play(doc, timer, 2);
        }
        /* GO: the cue starts, the one before it ends. */
        void go(Collection *c, int ticks, uint fadeMs = Function::defaultSpeed())
        {
            Collection *was = on;
            on = c;
            c->start(&timer, FunctionParent::master(), 0, fadeMs);
            pc->slotProgrammerFunctionStarted(c->id());
            tick(1);
            if (was != nullptr)
            {
                was->stop(FunctionParent::master());
                pc->slotProgrammerFunctionStopped(was->id());
            }
            tick(ticks);
        }
        void stop(int ticks)
        {
            on->stop(FunctionParent::master());
            pc->slotProgrammerFunctionStopped(on->id());
            on = nullptr;
            tick(ticks);
        }
        void tick(int n)
        {
            for (int i = 0; i < n; ++i)
            {
                pc->applyDesignJoystick();
                play(doc, timer, 1);
                // Doc re-aims what plays on when the blocking changes: queued.
                QCoreApplication::processEvents();
                if (wrote.isEmpty() && !kept.isEmpty() && saved() != kept)
                    wrote = str(rig.rank->position()) + " " + QString::fromUtf8(saved());
            }
        }
        /* The stick held right, then let go. */
        void fly(int ticks = 40)
        {
            stick(230);
            tick(ticks);
            stick(128);
            tick(30);
        }
        void stick(uchar x) { pc->slotControllerInputChanged(9, 0, x, QString()); }
        /* Where the first light's beam is at height @p z. */
        QVector3D beam(float z = 1.4f) const
        {
            Fixture *spot = rig.spots.first();
            AimSolver::Frame frame;
            QVector3D dir;
            if (!AimSolver::frameFor(doc, spot->id(), frame)
                || !AimSolver::headDirection(spot, dmx(doc).mid(int(spot->address()), int(spot->channels())), 0,
                                             mp->fixtureRigProps(spot->id()), dir))
                return QVector3D();
            const float down = z - frame.position.z();
            return frame.position + dir * (down / dir.z());
        }
        /* The same, and how far it went at most in one frame meanwhile. */
        float run(int ticks)
        {
            float most = 0.0f;
            QVector3D was = beam();
            for (int i = 0; i < ticks; ++i)
            {
                tick(1);
                most = qMax(most, (beam() - was).length());
                was = beam();
            }
            return most;
        }
        /* Every target as the show would be saved now. */
        QByteArray saved() const
        {
            QByteArray xml;
            QXmlStreamWriter w(&xml);
            w.writeStartElement("Targets");
            rig.rank->saveXML(&w);
            bob->saveXML(&w);
            w.writeEndElement();
            return xml;
        }
        QVector3D now(const StageTarget *t) const { return t->positionIn(mp->liveBlocking()); }
        double miss(const QVector3D &at) const { return missStanding(doc, rig, at); }

        Doc *doc;
        Rig rig;
        MasterTimer timer;
        ProgrammerController *pc;
        MonitorProperties *mp;
        StageTarget *bob = nullptr;
        QList<Collection *> cues;
        Collection *on = nullptr;
        Scene *levels = nullptr;
        QByteArray kept;            ///< saved() must stay this
        QString wrote;              ///< ...and the first that was not
    };

    StageTarget::Blocked offsetBy(float x, float y)
    {
        StageTarget::Blocked b;
        b.hasOffset = true;
        b.offset = QVector3D(x, y, 0.0f);
        return b;
    }
}

/* A cue that moves a target takes the lights there over its fade, each pan
   and tilt as one number. The first such move of a look counted the coarse
   byte's fade from both bytes together: every head swung end to end, over
   and over, until it was there. */
void Blocking_Test::aHeadGoesSteadilyWhereACueHasItsTarget()
{
    Rig rig = makeRig(m_doc);
    MonitorProperties *mp = m_doc->monitorProperties();
    const quint32 moved = mp->addBlockingSet("Moved"), again = mp->addBlockingSet("Moved again");
    StageTarget::Blocked b;
    b.hasOffset = true;
    b.offset = QVector3D(-3.0f, 2.0f, 0.0f);
    rig.rank->setBlocked(moved, b);
    b.offset = QVector3D(2.0f, 1.0f, 0.0f);
    rig.rank->setBlocked(again, b);
    MasterTimer timer(m_doc);
    rig.scene->start(&timer, FunctionParent::master());
    play(m_doc, timer, 5);
    auto at = [&](const Fixture *f, int coarse) {
        const QByteArray d = dmx(m_doc);
        const int a = int(f->address()) + coarse;
        return (int(uchar(d.at(a))) << 8) | int(uchar(d.at(a + 1)));
    };
    for (quint32 set : { moved, again })
    {
        QList<QList<int> > path;                    // each light's pan, then its tilt
        for (int k = 0; k < rig.spots.size() * 2; ++k)
            path << QList<int>{ at(rig.spots.at(k / 2), (k % 2) * 2) };
        QVERIFY(mp->setLiveBlocking(set, 1000));
        for (int i = 0; i < 60; ++i)
        {
            QCoreApplication::processEvents();
            play(m_doc, timer, 1);
            for (int k = 0; k < path.size(); ++k)
                path[k] << at(rig.spots.at(k / 2), (k % 2) * 2);
        }
        for (int k = 0; k < path.size(); ++k)
        {
            const QList<int> &on = path.at(k);
            const int whole = on.last() - on.first();
            QVERIFY(qAbs(whole) > 500);
            for (int i = 1; i < on.size(); ++i)
            {
                const int by = on.at(i) - on.at(i - 1);
                QVERIFY2(by == 0 || (by > 0) == (whole > 0), qPrintable(QString("back by %1 of %2").arg(by).arg(whole)));
                QVERIFY2(qAbs(by) <= qAbs(whole) / 40, qPrintable(QString("%1 of %2 in one frame").arg(by).arg(whole)));
            }
        }
        for (Fixture *spot : rig.spots)
            QVERIFY2(missBy(m_doc, spot, mp->targetAimPoint(rig.rank)) < 0.05,
                     qPrintable(show(missBy(m_doc, spot, mp->targetAimPoint(rig.rank)))));
    }
    rig.scene->stop(FunctionParent::master());
    play(m_doc, timer, 2);
}

/* The follow spot's end wrote its subject's place in ITS cue into whatever
   blocking was live by then: a move recorded in the next cue went, with no
   word and no undo; with that cue in Default, the target's home did. And a
   flight was in the show while it lasted, so a save in it kept it. Now
   nothing a stick, a hold, a glide or Persist does reaches the show. */
void Blocking_Test::flyingASpotNeverWritesTheShow_data()
{
    QTest::addColumn<int>("look");          // the first cue's
    QTest::addColumn<int>("next");          // the next cue's
    QTest::addColumn<bool>("someoneElse");  // ...on Bob
    QTest::addColumn<int>("sets");          // 0: home then moved, 1: moved then home, 2: moved twice, 3: a set that leaves it
    QTest::addColumn<bool>("stick");
    QTest::addColumn<bool>("operate");
    for (int mode = 0; mode < 2; ++mode)
        for (int sets = 0; sets < 4; ++sets)
            for (bool stick : { false, true })
                for (int look : { int(Spots::Follows), int(Spots::Persists) })
                    for (int next = 0; next < 4; ++next)
                    {
                        static const char *const names[] = { "not followed", "followed on", "another followed",
                                                             "snapped to" };
                        static const char *const places[] = { "home, then moved", "moved, then home",
                                                              "moved, then moved again", "a set that leaves it" };
                        QTest::newRow(qPrintable(QString("%1: %2; %3%4; next %5")
                                                 .arg(mode ? "Operate" : "Design", places[sets],
                                                      stick ? "flown" : "not touched",
                                                      look == Spots::Persists ? ", Persist" : "", names[next])))
                            << look << (next == 0 ? int(Spots::Aimed) : next == 3 ? int(Spots::Snaps) : int(Spots::Follows))
                            << (next == 2) << sets << stick << bool(mode);
                    }
}

void Blocking_Test::flyingASpotNeverWritesTheShow()
{
    QFETCH(int, look);
    QFETCH(int, next);
    QFETCH(bool, someoneElse);
    QFETCH(int, sets);
    QFETCH(bool, stick);
    QFETCH(bool, operate);
    Spots s(m_doc);
    const quint32 a = s.mp->addBlockingSet("A");
    const quint32 b = s.mp->addBlockingSet("B");
    if (sets == 2)
        s.rig.rank->setBlocked(a, offsetBy(-1.5f, 1.0f));
    if (sets != 3)
        s.rig.rank->setBlocked(b, offsetBy(1.0f, 2.5f));
    s.bob->setBlocked(b, offsetBy(0.5f, 0.5f));
    const quint32 first = sets == 0 ? 0 : sets == 1 ? b : a;
    const quint32 second = sets == 1 ? 0 : b;
    Collection *one = s.cue(first, s.rig.rank, Spots::Look(look));
    Collection *two = s.cue(second, someoneElse ? s.bob : s.rig.rank, Spots::Look(next));
    Collection *three = s.cue(first, s.rig.rank, Spots::Aimed);
    if (operate)
        m_doc->setMode(Doc::Operate);
    s.kept = s.saved();

    s.go(one, 12);
    if (stick)
    {
        const QVector3D from = s.now(s.rig.rank);
        s.fly();
        QVERIFY2(s.now(s.rig.rank).x() > from.x() + 0.5f, "the stick moved nothing (no control)");
    }
    s.go(two, 70);
    s.go(three, 70);
    // Again, the next GO before the glide back is over.
    s.go(one, 12);
    if (stick)
        s.fly();
    s.go(two, 8);
    s.go(one, 8);
    s.go(two, 70);
    s.stop(70);
    QVERIFY2(s.wrote.isEmpty(), qPrintable("the show was written: " + s.wrote + "\nit was " + s.kept));
    if (operate)
        m_doc->setMode(Doc::Design);
    s.tick(70);
    QCOMPARE(s.saved(), s.kept);
    // Nothing plays, nobody follows: every subject is where the show has it.
    QVERIFY2(near3(s.now(s.rig.rank), s.rig.rank->position()
                   + s.rig.rank->blocked(s.mp->liveBlocking()).offset, 1e-3f)
             || (!operate && look == Spots::Persists), qPrintable(str(s.now(s.rig.rank))));
}

/* As it was found: "target ES-Witch-Start to DSC" in 1.1.3, a click on
   1.1.2, whose spots follow her, and one back on 1.1.3 put her at her old
   place in all 15 cues. The same with GO in Operate. */
void Blocking_Test::aRecordedMoveOutlivesTheFollowSpotBefore_data()
{
    QTest::addColumn<bool>("operate");
    QTest::newRow("clicked in Design") << false;
    QTest::newRow("GO in Operate") << true;
}

void Blocking_Test::aRecordedMoveOutlivesTheFollowSpotBefore()
{
    QFETCH(bool, operate);
    Rig rig = makeRig(m_doc, StageTarget::Kind::Person);
    Moves m(m_doc);
    ProgrammerController *pc = m_doc->programmer();
    // Each frame from a thread of its own, as the app's are: a cue's effect
    // script waits for the universes when its scene ends.
    auto tick = [&](int n) {
        for (int i = 0; i < n; ++i)
        {
            pc->applyDesignJoystick();
            QScopedPointer<QThread> frame(QThread::create([&]() { play(m_doc, *m_doc->masterTimer(), 1); }));
            frame->start();
            frame->wait();
            QCoreApplication::processEvents();
        }
    };
    QLCPalette *follow = new QLCPalette(QLCPalette::Effect, m_doc);
    follow->setName("Followspot");
    follow->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/followspot.js");
    QVERIFY(m_doc->addPalette(follow));
    // Cue 2's spots follow her; cue 3 aims them at her, no more.
    ShowTree::Target spots;
    spots.groups << rig.group->id();
    const quint32 layer = m.st->addLayer(m.c[1], spots);
    QVERIFY(m.st->setLayerLook(m.c[1], layer, m.st->lookForPalette(rig.aim->id())));
    Look fx = m.st->lookForPalette(follow->id());
    fx.key = effectKey(QStringLiteral("Position"));
    QVERIFY(m.st->setLayerLook(m.c[1], layer, fx));
    fx.palettes.clear();
    fx.none = true;
    QVERIFY(m.st->setTargetLook(m.c[2], spots, fx));
    // An earlier move, as his show has: both cues are in sets of their own.
    QVERIFY(m.st->recordTargetMoves(m.c[0], { { m.bob->id(), Moves::by(1, 0) } }));

    QVERIFY(m.st->recordTargetMoves(m.c[2], { { rig.rank->id(), Moves::by(0, 2.5f) } }));
    const quint32 set2 = m.st->cueBlocking(m.c[1]), set3 = m.st->cueBlocking(m.c[2]);
    QVERIFY(set2 != set3);
    const QVector3D home = rig.rank->position();
    const QVector3D there = home + QVector3D(0, 2.5f, 0);
    const int steps = m.st->undoDepth();

    if (operate)
    {
        m_doc->setMode(Doc::Operate);
        ShowControl::Request go;
        go.command = ShowControl::Go;
        go.chaser = m.st->cueList(m.list)->chaser;
        for (int i = 1; i <= 2; ++i)
        {
            go.cue = m.st->cue(m.c[i])->number;
            QVERIFY(m_doc->showControl()->run(go, ShowControl::RouteKey));
            tick(150);
            QCOMPARE(m.mp->liveBlocking(), i == 1 ? set2 : set3);
        }
    }
    else
    {
        m.st->pickCue(m.c[1]);
        tick(100);
        QVERIFY(pc->followSpotStatus().state != ProgrammerController::FollowSpotStatus::Off);
        m.st->pickCue(m.c[2]);
        tick(150);
        QCOMPARE(m.mp->liveBlocking(), set3);
    }
    QCOMPARE(pc->followSpotStatus().state, ProgrammerController::FollowSpotStatus::Off);
    QVERIFY2(missStanding(m_doc, rig, there) < 0.05,
             qPrintable("the beams miss her by " + show(missStanding(m_doc, rig, there))));
    QCOMPARE(m.st->undoDepth(), steps);
    QVERIFY2(near3(rig.rank->position() + rig.rank->blocked(set3).offset, there, 1e-3f),
             qPrintable("recorded " + str(there) + ", now " + str(rig.rank->position()
                                                                + rig.rank->blocked(set3).offset)));
    QVERIFY2(near3(rig.rank->position(), home, 1e-4f), qPrintable(str(rig.rank->position())));
    if (operate)
    {
        for (Function *f : m_doc->functions())
            f->stop(FunctionParent::master());
        tick(5);
        m_doc->setMode(Doc::Design);
    }
}

/* The lights: flown in the cue before, the subject is where the next cue
   has it, not where the stick or the cue before left it -- and the stick
   goes on from there. */
void Blocking_Test::aFlownSubjectGoesWhereTheNextCuePutsIt()
{
    Spots s(m_doc);
    StageTarget *rank = s.rig.rank;
    const quint32 b = s.mp->addBlockingSet("B");
    rank->setBlocked(b, offsetBy(1.0f, 2.5f));
    const QVector3D home = rank->position();
    const QVector3D there = home + QVector3D(1.0f, 2.5f, 0.0f);
    Collection *one = s.cue(0, rank, Spots::Follows);
    Collection *aimed = s.cue(b, rank, Spots::Aimed);
    Collection *followed = s.cue(b, rank, Spots::Follows);
    for (Collection *next : { aimed, followed })
    {
        s.go(one, 12);
        s.fly();
        const QVector3D away = s.now(rank);
        QVERIFY2(away.x() > home.x() + 0.5f, qPrintable(str(away)));
        QVERIFY2(s.miss(away) < 0.05, qPrintable(show(s.miss(away))));
        s.go(next, 100);
        QVERIFY2(near3(s.now(rank), there, 1e-3f), qPrintable(str(s.now(rank))));
        QVERIFY2(s.miss(there) < 0.05, qPrintable(QString("the beams miss the cue's mark by %1 m")
                                                        .arg(show(s.miss(there)))));
    }
    // Followed there: flown from the cue's mark, and back to it at the end.
    s.fly();
    QVERIFY2(s.now(rank).x() > there.x() + 0.5f && qAbs(s.now(rank).y() - there.y()) < 0.01f,
             qPrintable(str(s.now(rank))));
    s.go(aimed, 100);
    QVERIFY2(near3(s.now(rank), there, 1e-3f), qPrintable(str(s.now(rank))));
    QVERIFY2(s.miss(there) < 0.05, qPrintable(show(s.miss(there))));
}

/* A cue that says nothing about the subject leaves it in the operator's
   hands: followed on, it stays where it was flown though the cue is in
   another blocking. With Persist it stays there not followed, and a cue
   that follows it goes on from there -- until a run starts, or a cue
   puts it somewhere. */
void Blocking_Test::aFlownSubjectCarriesOnWhereNoCueMovesIt()
{
    Spots s(m_doc);
    StageTarget *rank = s.rig.rank;
    const quint32 b = s.mp->addBlockingSet("Bob moves");
    const quint32 c = s.mp->addBlockingSet("Rank moves");
    s.bob->setBlocked(b, offsetBy(0.5f, 0.5f));
    rank->setBlocked(c, offsetBy(1.0f, 2.5f));
    const QVector3D home = rank->position();
    Collection *one = s.cue(0, rank, Spots::Follows);
    Collection *on = s.cue(b, rank, Spots::Follows);
    Collection *aimed = s.cue(0, rank, Spots::Aimed);
    Collection *keeps = s.cue(0, rank, Spots::Persists);
    Collection *moves = s.cue(c, rank, Spots::Aimed);
    Collection *snaps = s.cue(0, rank, Spots::Snaps);

    s.go(one, 12);
    s.fly();
    QVector3D away = s.now(rank);
    QVERIFY(away.x() > home.x() + 0.5f);
    s.go(on, 70);
    QVERIFY2(near3(s.now(rank), away, 0.01f), qPrintable(str(s.now(rank)) + " was " + str(away)));
    QVERIFY2(s.miss(away) < 0.05, qPrintable(show(s.miss(away))));
    // Not followed: it glides back where the show has it, not in one step.
    s.go(aimed, 10);
    QVERIFY(s.now(rank).x() > home.x() + 0.1f);
    s.tick(90);
    QVERIFY2(near3(s.now(rank), home, 1e-4f), qPrintable(str(s.now(rank))));
    QVERIFY2(s.miss(home) < 0.05, qPrintable(show(s.miss(home))));

    // Persist: there after its cue, till a cue that puts it somewhere.
    s.go(keeps, 12);
    s.fly();
    away = s.now(rank);
    s.go(aimed, 100);
    QVERIFY2(near3(s.now(rank), away, 1e-3f), qPrintable(str(s.now(rank)) + " was " + str(away)));
    s.go(moves, 100);
    QVERIFY(near3(s.now(rank), home + QVector3D(1.0f, 2.5f, 0.0f), 1e-3f));
    s.go(aimed, 100);
    QVERIFY2(near3(s.now(rank), home, 1e-4f), qPrintable(str(s.now(rank))));

    // ... or a follow spot that snaps to its target.
    s.go(keeps, 12);
    s.fly();
    s.go(aimed, 10);
    s.go(snaps, 70);
    QVERIFY2(near3(s.now(rank), home, 1e-4f), qPrintable(str(s.now(rank))));

    // ... or a run: Operate starts with everyone where the show has them.
    s.go(keeps, 12);
    s.fly();
    s.go(aimed, 10);
    QVERIFY(s.now(rank).x() > home.x() + 0.5f);
    m_doc->setMode(Doc::Operate);
    s.tick(5);
    QVERIFY2(near3(s.now(rank), home, 1e-4f), qPrintable(str(s.now(rank))));
    m_doc->setMode(Doc::Design);
    QCOMPARE(rank->position(), home);
}

/* Where a follow spot starts (the owner's rule, 2026-12-29): where the cue
   puts its subject; where the subject was last follow spotted when the cue
   says nothing about it -- never where a beam was left on someone else. A
   light that is out comes up there; one that is lit goes there from where it
   is, over the cue's fade. */
void Blocking_Test::aFollowSpotStartsWhereItsCueSays_data()
{
    enum { Same, Leaves, Moves, PutsBack };
    QTest::addColumn<int>("set");           // the third cue's blocking
    QTest::addColumn<int>("look");
    QTest::addColumn<QString>("who");       // it follows
    QTest::addColumn<QString>("starts");
    QTest::addColumn<bool>("lit");

    const struct { const char *name; int set; int look; const char *who; const char *starts; } rows[] = {
        { "says nothing", Same, Spots::Follows, "rank", "last" },
        { "says nothing, persists", Same, Spots::Persists, "rank", "last" },
        { "says nothing, snaps", Same, Spots::Snaps, "rank", "shown" },
        { "moves someone else", Leaves, Spots::Follows, "rank", "last" },
        { "moves them", Moves, Spots::Follows, "rank", "shown" },
        { "moves them, persists", Moves, Spots::Persists, "rank", "shown" },
        { "puts them back where they were", PutsBack, Spots::Follows, "rank", "shown" },
        { "follows someone not followed yet", Same, Spots::Follows, "bob", "shown" }
    };
    for (const auto &r : rows)
        for (bool lit : { false, true })
            QTest::addRow("%s, %s", r.name, lit ? "lit" : "out") << r.set << r.look << QString(r.who)
                                                                 << QString(r.starts) << lit;
}

void Blocking_Test::aFollowSpotStartsWhereItsCueSays()
{
    enum { Same, Leaves, Moves, PutsBack };
    QFETCH(int, set);
    QFETCH(int, look);
    QFETCH(QString, who);
    QFETCH(QString, starts);
    QFETCH(bool, lit);
    Spots s(m_doc);
    StageTarget *rank = s.rig.rank;
    const quint32 a = s.mp->addBlockingSet("Bob moves"), b = s.mp->addBlockingSet("Rank moves");
    s.bob->setBlocked(a, offsetBy(0.5f, 0.5f));
    rank->setBlocked(b, offsetBy(1.0f, 2.5f));

    // Followed and flown, then the lights on someone else, then the cue asked about.
    StageTarget *subject = who == "bob" ? s.bob : rank;
    Collection *one = s.cue(set == PutsBack ? b : 0, rank, Spots::Follows);
    Collection *gap = s.cue(set == PutsBack ? b : 0, s.bob, Spots::Aimed);
    Collection *third = s.cue(set == Leaves ? a : set == Moves ? b : 0, subject, Spots::Look(look));
    s.list({ one, gap, third });
    s.go(one, 12);
    if (set == PutsBack)
    {
        // Last followed in a cue that had them where this one puts them.
        Collection *early = s.cue(0, rank, Spots::Follows);
        s.go(early, 12);
        s.fly();
        QVERIFY(rank->heldIn(0));
        s.go(gap, 90);
        QVERIFY(!rank->heldIn(0));                  // the cue moved them: forgotten
    }
    else
        s.fly();
    const QVector3D last = s.now(rank);
    s.go(gap, 90);
    QVERIFY(s.miss(s.bob->position()) < 0.05);
    s.light(lit ? 200 : 0);
    const QVector3D shown = subject->recordedIn(third->blocking());
    const QVector3D to = starts == "last" ? last : shown;
    if (starts == "last")
        QVERIFY(!near3(last, shown, 0.5f));

    const QVector3D from = s.beam();
    s.go(third, 0, 1000);
    QVERIFY2(near3(s.now(subject), to, 1e-3f), qPrintable(str(s.now(subject)) + ", not " + str(to)));
    if (!lit)
        QVERIFY2(s.miss(to) < 0.05, qPrintable(show(s.miss(to))));
    else
    {
        // On its way, frame by frame, from where it was.
        QVERIFY((s.beam() - from).length() < 0.2f);
        const float most = s.run(24);
        QVERIFY2(most < 0.25f, qPrintable(QString("%1 m in one frame").arg(double(most))));
        const double half = s.miss(to);
        if (who != "bob")                           // the lights are on them already
            QVERIFY2(half > 0.2, qPrintable(show(half)));
        QVERIFY(s.run(30) < 0.25f);
    }
    s.tick(20);
    QVERIFY2(s.miss(to) < 0.05, qPrintable(show(s.miss(to))));
    QVERIFY2(near3(s.now(subject), to, 1e-3f), qPrintable(str(s.now(subject))));
    // The stick from there.
    s.fly(20);
    QVERIFY(s.now(subject).x() > to.x() + 0.2f);
    QVERIFY(qAbs(s.now(subject).y() - to.y()) < 0.01f);
    QVERIFY2(s.miss(s.now(subject)) < 0.05, qPrintable(show(s.miss(s.now(subject)))));
}

/* The lights follow their subject where the cue takes it, until the stick
   is pushed: then the spot goes on from where it is, without a jump. A stick
   that was held as the GO came waits for the cue's move, or to be moved. */
void Blocking_Test::aPushedStickTakesOverFromACuesMove_data()
{
    QTest::addColumn<QString>("hand");
    QTest::newRow("no hand on it") << "none";
    QTest::newRow("pushed part way") << "push";
    QTest::newRow("held since before the GO") << "held";
    QTest::newRow("held, let go and pushed") << "again";
    QTest::newRow("held, pushed the other way") << "turned";
}

void Blocking_Test::aPushedStickTakesOverFromACuesMove()
{
    QFETCH(QString, hand);
    Spots s(m_doc);
    StageTarget *rank = s.rig.rank;
    const quint32 b = s.mp->addBlockingSet("Rank moves");
    rank->setBlocked(b, offsetBy(-3.0f, 2.0f));
    const QVector3D there = rank->recordedIn(b);
    Collection *one = s.cue(0, rank, Spots::Follows), *two = s.cue(b, rank, Spots::Follows);
    s.list({ one, two });
    s.light(200);
    s.pc->followSpotMover()->setFixedDt(MasterTimer::tick() / 1000.0);
    s.go(one, 12);
    if (hand != "none" && hand != "push")
    {
        s.stick(230);
        s.tick(30);
    }
    const QVector3D from = s.beam();
    s.go(two, 0, 2000);
    QVERIFY2(near3(s.now(rank), there, 1e-3f), qPrintable(str(s.now(rank))));
    const float most = s.run(48);
    QVERIFY2(most < 0.12f, qPrintable(QString("%1 m in one frame").arg(double(most))));
    // At the height that light has on them.
    const float chest = AimSolver::aimPointFor(m_doc, s.rig.spots.first()->id(), rank, true, true).z();
    const QVector3D half = s.beam(chest);
    auto left = [&](const QVector3D &at) { return QVector2D(there - at).length(); };
    QVERIFY2(left(half) > 0.3f * left(from) && left(half) < 0.7f * left(from),
             qPrintable(str(from) + " to " + str(half)));
    QVERIFY(near3(s.now(rank), there, 1e-3f));

    if (hand == "again")
    {
        s.stick(128);
        s.run(3);
    }
    if (hand == "push" || hand == "again")
        s.stick(230);
    else if (hand == "turned")
        s.stick(20);
    const float taking = s.run(10);
    QVERIFY2(taking < 0.25f, qPrintable(QString("%1 m in one frame").arg(double(taking))));
    if (hand == "none" || hand == "held")
    {
        QVERIFY2(near3(s.now(rank), there, 1e-3f), qPrintable(str(s.now(rank))));
        s.run(45);
        if (hand == "held")         // there: the stick goes on with it
        {
            s.tick(30);
            QVERIFY2(s.now(rank).x() > there.x() + 0.4f, qPrintable(str(s.now(rank))));
        }
        else
            QVERIFY2(near3(s.now(rank), there, 1e-3f), qPrintable(str(s.now(rank))));
    }
    else
    {
        // From part way, the way it is pushed, the cue's move over.
        QVERIFY2(qAbs(s.now(rank).y() - half.y()) < 0.35f, qPrintable(str(s.now(rank)) + " from " + str(half)));
        QVERIFY(hand == "turned" ? s.now(rank).x() < half.x() : s.now(rank).x() > half.x() - 0.1f);
        s.stick(128);
        s.run(80);
        QVERIFY(!near3(s.now(rank), there, 0.5f));
    }
    s.stick(128);
    s.tick(40);
    QVERIFY2(s.miss(s.now(rank)) < 0.05, qPrintable(show(s.miss(s.now(rank)))));
}

/* In the show itself: cue 1 places them, cue 2 tracks it. Flown in cue 2,
   back to cue 1 they are where it places them, though that is where they
   stood; and cue 2 after that starts there too. */
void Blocking_Test::aCueThatPlacesTheSubjectAgainHasTheSay()
{
    Rig rig = makeRig(m_doc, StageTarget::Kind::Person);
    ShowTreeController *st = m_doc->showTree();
    MonitorProperties *mp = m_doc->monitorProperties();
    ProgrammerController *pc = m_doc->programmer();
    pc->bindPanAxis();
    pc->slotControllerInputChanged(9, 0, 128, QString());
    pc->bindTiltAxis();
    pc->slotControllerInputChanged(9, 1, 128, QString());
    pc->followSpotMover()->setFixedDt(MasterTimer::tick() / 1000.0);
    auto tick = [&](int n) {
        for (int i = 0; i < n; ++i)
        {
            pc->applyDesignJoystick();
            QScopedPointer<QThread> frame(QThread::create([&]() { play(m_doc, *m_doc->masterTimer(), 1); }));
            frame->start();
            frame->wait();
            QCoreApplication::processEvents();
        }
    };
    const quint32 list = st->addCueList(st->addProduction("P"), "Main", ShowTree::ListMode::Tracking);
    QList<quint32> c;
    for (int i = 0; i < 3; ++i)
        c << st->addCue(list, i - 1, QString("Cue %1").arg(i + 1));
    QLCPalette *follow = new QLCPalette(QLCPalette::Effect, m_doc);
    follow->setName("Followspot");
    follow->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/followspot.js");
    QVERIFY(m_doc->addPalette(follow));
    ShowTree::Target spots;
    spots.groups << rig.group->id();
    const quint32 layer = st->addLayer(c[0], spots);
    QVERIFY(st->setLayerLook(c[0], layer, st->lookForPalette(rig.aim->id())));
    Look fx = st->lookForPalette(follow->id());
    fx.key = effectKey(QStringLiteral("Position"));
    QVERIFY(st->setLayerLook(c[0], layer, fx));
    QVERIFY(st->recordTargetMoves(c[0], { { rig.rank->id(), offsetBy(0.5f, 1.0f) } }));
    const QVector3D placed = rig.rank->positionIn(st->cueBlocking(c[0]));

    auto cue = [&](int i) { return qobject_cast<Collection *>(m_doc->function(st->cue(c[i])->collection)); };
    QCOMPARE(cue(0)->blockingBefore(), quint32(0));
    QCOMPARE(cue(1)->blockingBefore(), cue(0)->blocking());
    auto now = [&]() { return rig.rank->positionIn(mp->liveBlocking()); };
    auto fly = [&]() {
        pc->slotControllerInputChanged(9, 0, 230, QString());
        tick(40);
        pc->slotControllerInputChanged(9, 0, 128, QString());
        tick(20);
    };
    auto go = [&](int i) {
        ShowControl::Request req;
        req.command = ShowControl::Go;
        req.chaser = st->cueList(list)->chaser;
        req.cue = st->cue(c[i])->number;
        const bool ok = m_doc->showControl()->run(req, ShowControl::RouteKey);
        tick(100);
        return ok;
    };
    m_doc->setMode(Doc::Operate);
    QVERIFY(go(0));
    QVERIFY2(near3(now(), placed, 1e-3f), qPrintable(str(now())));
    fly();
    QVERIFY(go(1));                                     // tracked: it carries on
    fly();
    const QVector3D away = now();
    QVERIFY2(away.x() > placed.x() + 1.0f, qPrintable(str(away) + " from " + str(placed)));
    QVERIFY(go(2));
    QVERIFY2(near3(now(), away, 1e-3f), qPrintable(str(now())));

    QVERIFY(go(0));                                     // cue 1 again: it places them
    QVERIFY2(near3(now(), placed, 1e-3f), qPrintable(str(now())));
    QVERIFY2(missStanding(m_doc, rig, placed) < 0.05, qPrintable(show(missStanding(m_doc, rig, placed))));
    QVERIFY(go(1));
    QVERIFY2(near3(now(), placed, 1e-3f), qPrintable(str(now())));
    for (Function *f : m_doc->functions())
        f->stop(FunctionParent::master());
    tick(5);
    m_doc->setMode(Doc::Design);
    pc->clearAxisBindings();
}

/* Two GOs in a row, faster than the follow is looked for: a subject the cue
   gone by started somewhere doesn't stay there. */
void Blocking_Test::aFollowSpotGoneByLeavesNoOneFlown()
{
    Spots s(m_doc);
    StageTarget *rank = s.rig.rank;
    const QVector3D home = rank->position();
    Collection *one = s.cue(0, rank, Spots::Follows), *gap = s.cue(0, s.bob, Spots::Aimed);
    Collection *brief = s.cue(0, rank, Spots::Follows), *after = s.cue(0, rank, Spots::Aimed);
    s.list({ one, gap, brief, after });
    s.go(one, 12);
    s.fly();
    s.go(gap, 90);
    QVERIFY(near3(s.now(rank), home, 1e-4f) && rank->heldIn(0));
    s.go(brief, 0);
    QVERIFY(!near3(s.now(rank), home, 0.5f));
    s.go(after, 120);
    QVERIFY2(near3(s.now(rank), home, 1e-4f), qPrintable(str(s.now(rank))));
    QVERIFY2(s.miss(home) < 0.05, qPrintable(show(s.miss(home))));
}

/* A place given while the subject is flown, or gliding back, is the show's
   and stays: the glide used to take it to where the show had it before. A
   move being tried isn't taken over by a glide either. */
void Blocking_Test::anEditOfItsPlaceEndsAFlight()
{
    Spots s(m_doc);
    StageTarget *rank = s.rig.rank;
    const QVector3D home = rank->position();
    Collection *one = s.cue(0, rank, Spots::Follows);
    Collection *aimed = s.cue(0, rank, Spots::Aimed);

    // Dragged while it plays: there at once, the stick on from there.
    s.go(one, 12);
    s.fly();
    const QVector3D first = home + QVector3D(-2.0f, 0.5f, 0.0f);
    rank->moveHome(first);
    s.tick(3);
    QVERIFY2(near3(s.now(rank), first, 1e-4f), qPrintable(str(s.now(rank))));
    s.fly();
    QVERIFY(s.now(rank).x() > first.x() + 0.5f);
    QCOMPARE(rank->position(), first);

    // Dragged while it glides back.
    s.go(aimed, 10);
    QVERIFY(!near3(s.now(rank), first, 0.05f));
    const QVector3D second = home + QVector3D(0.0f, 1.0f, 0.0f);
    rank->moveHome(second);
    s.tick(100);
    QCOMPARE(rank->position(), second);
    QVERIFY2(near3(s.now(rank), second, 1e-4f), qPrintable(str(s.now(rank))));

    // Put where the show had it all along: that is an edit too.
    s.go(one, 12);
    s.fly();
    s.mp->setTargetPositionIn(rank, 0, second);
    QCOMPARE(s.now(rank), second);
    s.stop(5);
}

/* An undo on the plot puts the whole rig back from a picture with no flight
   in it. What it took back isn't the subject's place: the subject stays with
   the spot, or goes on gliding, also when the target itself is another
   object after it. Its place is: the show's then. */
void Blocking_Test::anUndoOnThePlotLeavesAFlight()
{
    Spots s(m_doc);
    const quint32 id = s.rig.rank->id();
    const QVector3D home = s.rig.rank->position();
    Collection *one = s.cue(0, s.rig.rank, Spots::Follows);
    Collection *aimed = s.cue(0, s.rig.rank, Spots::Aimed);
    auto at = [&]() { return s.now(s.mp->stageTarget(id)); };
    auto undo = [&](const QByteArray &to) {
        const QByteArray was = s.mp->snapshot(m_doc);
        s.mp->restoreSnapshot(to, m_doc);
        s.rig.rank = s.mp->stageTarget(id);
        s.bob = s.mp->stageTarget(s.bob->id());
        return was;
    };

    s.go(one, 12);
    s.fly();
    const QVector3D away = at();
    QVERIFY(away.x() > home.x() + 0.5f);

    // Something else's edit, undone and done again.
    const QByteArray before = s.mp->snapshot(m_doc);
    s.bob->moveHome(QVector3D(2.0f, 1.0f, 0.0f));
    const QByteArray bobMoved = undo(before);
    QVERIFY2(near3(at(), away, 1e-4f), qPrintable(str(at())));
    undo(bobMoved);
    s.tick(30);
    QVERIFY2(near3(at(), away, 1e-4f), qPrintable(str(at())));

    // Its own, but not its place.
    const QByteArray named = s.mp->snapshot(m_doc);
    s.rig.rank->setName("Someone");
    const QByteArray renamed = undo(named);
    QVERIFY(s.rig.rank->name() != "Someone");
    QVERIFY2(near3(at(), away, 1e-4f), qPrintable(str(at())));
    s.tick(30);
    QVERIFY2(near3(at(), away, 1e-4f), qPrintable(str(at())));
    QVERIFY2(s.miss(away) < 0.05, qPrintable(show(s.miss(away))));
    undo(renamed);
    QCOMPARE(s.rig.rank->name(), QString("Someone"));
    QCOMPARE(s.rig.rank->position(), home);
    s.fly();                                    // the stick goes on from there
    QVERIFY2(at().x() > away.x() + 0.5f, qPrintable(str(at())));

    // Gliding back: no jump, and it gets there.
    s.go(aimed, 10);
    const QVector3D gliding = at();
    QVERIFY(gliding.x() > home.x() + 0.1f);
    undo(named);
    QVERIFY2(near3(at(), gliding, 1e-4f), qPrintable(str(at())));
    s.tick(100);
    QVERIFY2(near3(at(), home, 1e-4f), qPrintable(str(at())));

    // Its place: where the show has it, and the stick from there. (The plot
    // re-aims what plays: Monitor_Test::anUndonePlaceTakesTheLightsWithIt.)
    const QByteArray placed = s.mp->snapshot(m_doc);
    s.rig.rank->moveHome(home + QVector3D(0.0f, 1.0f, 0.0f));
    s.go(one, 70);
    s.fly();
    QVERIFY(!near3(at(), home, 0.5f));
    undo(placed);
    QVERIFY2(near3(at(), home, 1e-4f), qPrintable(str(at())));
    s.tick(30);
    QVERIFY2(near3(at(), home, 1e-4f), qPrintable(str(at())));
    s.stop(5);
}

/* Move in Black into @p list's step 2, then its GO: @p dark's pan and tilt
   before it are what the cue plays on its first frames. What isn't so. */
static QString waitsWhereItComesUp(Spots &s, Chaser *list, Fixture *dark)
{
    // Planned on the main thread, which reads what the plot shows; played on
    // the timer's, which doesn't.
    MarkEffect mark(s.doc);
    MarkPlanner planner(s.doc, &mark);
    planner.setEnabled(true);
    const bool marked = mark.isMarked(dark->id());
    const QHash<quint32, uchar> held = mark.markedValues(dark->id());
    planner.setEnabled(false);
    BlockingScope::clearThreadDefault();
    if (!marked)
        return "not moved in black";

    // GO: its first frame has it there already.
    ChaserAction go;
    go.m_action = ChaserNextStep;
    go.m_masterIntensity = 1.0;
    go.m_stepIntensity = 1.0;
    go.m_fadeMode = Chaser::FromFunction;
    list->setAction(go);
    for (int i = 0; i < 4 && list->currentStepIndex() != 1; ++i)
        play(s.doc, s.timer, 1);
    play(s.doc, s.timer, 3);
    if (list->currentStepIndex() != 1 || int(uchar(dmx(s.doc).at(int(dark->address()) + 4))) != 200)
        return "not lit by the GO";
    for (quint32 ch = 0; ch < 4; ++ch)
        if (held.value(ch) != uchar(dmx(s.doc).at(int(dark->address() + ch))))
            return QString("channel %1: held %2, played %3").arg(ch).arg(int(held.value(ch)))
                       .arg(int(uchar(dmx(s.doc).at(int(dark->address() + ch)))));
    return QString();
}

/* A follow spot comes on after a cue without it: the dark light waits where
   that will start, not where the show has the subject now. */
void Blocking_Test::aDarkLightWaitsWhereTheFollowSpotWillStart_data()
{
    QTest::addColumn<int>("look");
    QTest::addColumn<bool>("places");       // the next cue puts them where they stood
    QTest::newRow("where they were last followed") << int(Spots::Follows) << false;
    QTest::newRow("snaps") << int(Spots::Snaps) << false;
    QTest::newRow("the cue places them") << int(Spots::Follows) << true;
}

void Blocking_Test::aDarkLightWaitsWhereTheFollowSpotWillStart()
{
    QFETCH(int, look);
    QFETCH(bool, places);
    Spots s(m_doc);
    StageTarget *rank = s.rig.rank;
    const QVector3D home = rank->position();
    const quint32 b = s.mp->addBlockingSet("Rank moves");
    rank->setBlocked(b, offsetBy(1.0f, 2.5f));
    Fixture *dark = s.rig.spots.at(1);
    Collection *one = s.cue(0, rank, Spots::Follows);
    Collection *gap = s.cue(0, s.bob, Spots::Aimed);
    qobject_cast<Scene *>(m_doc->function(gap->functions().first()))->removeFixture(dark->id());
    Collection *next = s.cue(0, rank, Spots::Look(look));
    qobject_cast<Scene *>(m_doc->function(next->functions().first()))->setValue(dark->id(), 4, 200);
    if (places)
        next->setBlocking(0, b);
    s.go(one, 12);
    s.fly();
    const QVector3D last = s.now(rank);
    s.go(s.cue(0, s.bob, Spots::Aimed), 30);        // the dark light is elsewhere by now
    s.stop(90);
    QVERIFY(near3(s.now(rank), home, 1e-4f));
    Chaser *list = new Chaser(m_doc);
    list->setDurationMode(Chaser::Common);
    list->setDuration(Function::infiniteSpeed());
    list->addStep(gap->id());
    list->addStep(next->id());
    m_doc->addFunction(list);
    list->start(&s.timer, FunctionParent::master());
    s.tick(13);
    QCOMPARE(list->currentStepIndex(), 0);

    const QString wrong = waitsWhereItComesUp(s, list, dark);
    QVERIFY2(wrong.isEmpty(), qPrintable(wrong));
    const QVector3D at = look == Spots::Snaps || places ? home : last;
    QVERIFY2(near3(s.now(rank), at, 1e-3f), qPrintable(str(s.now(rank)) + ", not " + str(at)));
    double miss = 1.0e9;
    for (int cm = 0; cm <= 200; cm += 2)
        miss = qMin(miss, missBy(m_doc, dark, at + QVector3D(0, 0, float(cm) / 100.0f)));
    QVERIFY2(miss < 0.05, qPrintable(show(miss)));
    list->stop(FunctionParent::master());
    s.tick(5);
}

/* Move in Black pre-aimed a dark light where the target stood in the cue
   playing (or in whatever the plot showed), so when the next cue moved the
   target the light came up on the GO still turning to it. */
void Blocking_Test::aDarkLightWaitsWhereTheNextCueHasItsTarget_data()
{
    QTest::addColumn<bool>("movedNow");
    QTest::addColumn<bool>("movesNext");
    QTest::addColumn<bool>("flown");
    QTest::addColumn<int>("shown");         // what the plot shows: -1 the live one
    QTest::newRow("no move") << false << false << false << -1;
    QTest::newRow("the next cue moves it") << false << true << false << -1;
    QTest::newRow("moved in this cue, home in the next") << true << false << false << -1;
    QTest::newRow("both, differently") << true << true << false << -1;
    QTest::newRow("the plot shows the next cue, no move") << true << false << false << 1;
    QTest::newRow("the plot shows this cue") << true << true << false << 0;
    QTest::newRow("no move, the plot shows another") << false << false << false << 2;
    QTest::newRow("flown now, moved in the next") << false << true << true << -1;
    QTest::newRow("flown now, carried on") << false << false << true << -1;
}

void Blocking_Test::aDarkLightWaitsWhereTheNextCueHasItsTarget()
{
    QFETCH(bool, movedNow);
    QFETCH(bool, movesNext);
    QFETCH(bool, flown);
    QFETCH(int, shown);
    Spots s(m_doc);
    StageTarget *rank = s.rig.rank;
    const quint32 sets[3] = { s.mp->addBlockingSet("Now"), s.mp->addBlockingSet("Next"),
                              s.mp->addBlockingSet("Another") };
    if (movedNow)
        rank->setBlocked(sets[0], offsetBy(-1.5f, 1.0f));
    if (movesNext)
        rank->setBlocked(sets[1], offsetBy(1.0f, 2.5f));
    rank->setBlocked(sets[2], offsetBy(2.0f, -1.0f));

    // The first light follows them in the cue now; the second is dark, and
    // the next cue lights it on them.
    Fixture *dark = s.rig.spots.at(1);
    Collection *now = s.cue(sets[0], rank, flown ? Spots::Follows : Spots::Aimed);
    Scene *lit = qobject_cast<Scene *>(m_doc->function(now->functions().first()));
    lit->removeFixture(dark->id());
    Collection *next = s.cue(sets[1], rank, flown ? Spots::Follows : Spots::Aimed);
    qobject_cast<Scene *>(m_doc->function(next->functions().first()))->setValue(dark->id(), 4, 200);
    Chaser *list = new Chaser(m_doc);
    list->setDurationMode(Chaser::Common);
    list->setDuration(Function::infiniteSpeed());
    list->addStep(now->id());
    list->addStep(next->id());
    m_doc->addFunction(list);
    list->start(&s.timer, FunctionParent::master());
    s.tick(3);
    s.pc->slotProgrammerFunctionStarted(now->id());
    s.tick(10);
    QCOMPARE(list->currentStepIndex(), 0);
    if (flown)
        s.fly();

    if (shown >= 0)
        BlockingScope::setThreadDefault(sets[shown]);
    const QString wrong = waitsWhereItComesUp(s, list, dark);
    QVERIFY2(wrong.isEmpty(), qPrintable(wrong));
    const QVector3D at = flown && !movesNext ? s.now(rank)
                       : rank->position() + (movesNext ? QVector3D(1.0f, 2.5f, 0.0f) : QVector3D());
    double miss = 1.0e9;
    for (int cm = 0; cm <= 200; cm += 2)
        miss = qMin(miss, missBy(m_doc, dark, at + QVector3D(0, 0, float(cm) / 100.0f)));
    QVERIFY2(miss < 0.05, qPrintable(show(miss)));
    list->stop(FunctionParent::master());
    s.pc->slotProgrammerFunctionStopped(now->id());
    s.tick(5);
}

QTEST_MAIN(Blocking_Test)
