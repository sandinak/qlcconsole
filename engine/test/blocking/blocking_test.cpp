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
#include "collection.h"
#include "areacover.h"
#include "aimsolver.h"
#include "blocking.h"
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

/* The follow-spot stick (decided, BLOCKING.md): it moves the target in the
   live cue's blocking, as a Studio drag in that set would -- the apron
   number's soloist is flown on the apron, and Default stays where it was.
   When the cue ends the subject glides back where that blocking has it. */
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

QTEST_MAIN(Blocking_Test)
