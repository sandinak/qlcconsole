/*
  Q Light Controller Plus - Test Unit
  monitorproperties_test.cpp

  Copyright (c) Massimo Callegari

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
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <functional>
#include <QSignalSpy>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QTemporaryDir>
#include <QBuffer>
#include <atomic>
#include <thread>
#include "../common/stdprelude.h"
#define private public
#include "monitorproperties.h"
#include "righeads.h"
#include "pixelpath.h"
#include "fountain.h"
#include "scenery.h"
#include "stagetarget.h"
#include "stageplatform.h"
#include "hanger.h"
#include "qlcphysical.h"
#include "qlcchannel.h"
#include "qlccapability.h"
#include "qlcfixturehead.h"
#include "qlcfixturemode.h"
#include "qlcfixturedef.h"
#include "headlayout.h"
#undef private
#include "stageplatform.h"
#include "truss.h"
#include "pipe.h"
#include "stand.h"
#include "tower.h"
#include "stagetarget.h"
#include "scenery.h"
#include "powerdistribution.h"
#include "networktopology.h"
#include "doc.h"
#include "fixture.h"
#include "gobolibrary.h"
#include "monitorproperties_test.h"

void MonitorProperties_Test::defaults()
{
    MonitorProperties mp;

    QCOMPARE(mp.displayMode(), MonitorProperties::DMX);
    QCOMPARE(mp.channelStyle(), MonitorProperties::DMXChannels);
    QCOMPARE(mp.valueStyle(), MonitorProperties::DMXValues);
    QCOMPARE(mp.gridSize(), QVector3D(5, 3, 5));
    QCOMPARE(mp.gridUnits(), MonitorProperties::Meters);
    QCOMPARE(mp.pointOfView(), MonitorProperties::Undefined);
    QCOMPARE(mp.stageType(), MonitorProperties::StageSimple);
    QCOMPARE(mp.labelsVisible(), true);
    QVERIFY(mp.commonBackgroundImage().isEmpty());
}

void MonitorProperties_Test::fixtureItems()
{
    MonitorProperties mp;

    mp.setFixturePosition(10, 0, 0, QVector3D(1, 2, 3));
    mp.setFixtureRotation(10, 0, 0, QVector3D(0, 90, 0));
    mp.setFixtureGelColor(10, 0, 0, QColor(Qt::red));
    mp.setFixtureName(10, 0, 0, "Main");
    mp.setFixtureFlags(10, 0, 0, MonitorProperties::HiddenFlag);

    QCOMPARE(mp.fixturePosition(10,0,0), QVector3D(1,2,3));
    QCOMPARE(mp.fixtureRotation(10,0,0), QVector3D(0,90,0));
    QCOMPARE(mp.fixtureGelColor(10,0,0), QColor(Qt::red));
    QCOMPARE(mp.fixtureName(10,0,0), QString("Main"));
    QCOMPARE(mp.fixtureFlags(10,0,0), quint32(MonitorProperties::HiddenFlag));

    mp.removeFixture(10);
    QCOMPARE(mp.containsFixture(10), false);
}

void MonitorProperties_Test::genericItems()
{
    MonitorProperties mp;

    quint32 id = 100;
    mp.setItemName(id, "Item");
    mp.setItemResource(id, "path");
    mp.setItemPosition(id, QVector3D(1,1,1));
    mp.setItemRotation(id, QVector3D(0,0,90));
    mp.setItemScale(id, QVector3D(2,2,2));
    mp.setItemFlags(id, MonitorProperties::InvertedPanFlag);

    QList<quint32> ids = mp.genericItemsID();
    QCOMPARE(ids.count(), 1);
    QCOMPARE(ids.first(), id);
    QCOMPARE(mp.itemName(id), QString("Item"));
    QCOMPARE(mp.itemResource(id), QString("path"));
    QCOMPARE(mp.itemPosition(id), QVector3D(1,1,1));
    QCOMPARE(mp.itemRotation(id), QVector3D(0,0,90));
    QCOMPARE(mp.itemScale(id), QVector3D(2,2,2));
    QCOMPARE(mp.itemFlags(id), quint32(MonitorProperties::InvertedPanFlag));

    mp.removeItem(id);
    QCOMPARE(mp.containsItem(id), false);
}

void MonitorProperties_Test::layers()
{
    MonitorProperties mp;

    // A pristine object always has exactly the Default layer, active.
    QCOMPARE(mp.layers().count(), 1);
    QCOMPARE(mp.layer(MonitorProperties::defaultLayerId).name, QString("Default"));
    QCOMPARE(mp.activeLayerId(), MonitorProperties::defaultLayerId);

    quint32 a = mp.addLayer("Movers");
    quint32 b = mp.addLayer("Wash");
    QVERIFY(a != MonitorProperties::defaultLayerId);
    QVERIFY(b != a);
    QCOMPARE(mp.layers().count(), 3);

    mp.setLayerLocked(a, true);
    mp.setLayerVisible(b, false);
    QVERIFY(mp.layer(a).locked);
    QVERIFY(!mp.layer(b).visible);

    // Unknown ids resolve to Default so orphaned items still render.
    QCOMPARE(mp.layer(999).id, MonitorProperties::defaultLayerId);

    // Active-layer setter rejects unknown ids.
    mp.setActiveLayerId(a);
    QCOMPARE(mp.activeLayerId(), a);
    mp.setActiveLayerId(999);
    QCOMPARE(mp.activeLayerId(), MonitorProperties::defaultLayerId);

    // Default is permanent; removing the active layer falls back to Default.
    mp.setActiveLayerId(a);
    mp.removeLayer(MonitorProperties::defaultLayerId);
    QVERIFY(mp.hasLayer(MonitorProperties::defaultLayerId));
    mp.removeLayer(a);
    QVERIFY(!mp.hasLayer(a));
    QCOMPARE(mp.activeLayerId(), MonitorProperties::defaultLayerId);
}

void MonitorProperties_Test::layersXmlRoundTrip()
{
    MonitorProperties mp;
    quint32 a = mp.addLayer("Movers");
    quint32 b = mp.addLayer("Wash");
    mp.setLayerLocked(a, true);
    mp.setLayerVisible(b, false);
    mp.setLayerOrder(b, 5);
    mp.setActiveLayerId(a);

    // A fixture carries its layer id, group id, mounting height (Z) and the
    // vertical-strip flag through the round-trip too.
    mp.setFixturePosition(10, 0, 0, QVector3D(1, 2, 3));
    mp.setFixtureLayer(10, b);
    mp.setFixtureGroup(10, 7);
    mp.setFixtureFlags(10, 0, 0, MonitorProperties::VerticalStripFlag);

    QByteArray buf;
    QXmlStreamWriter writer(&buf);
    writer.writeStartDocument();
    mp.saveXML(&writer, nullptr);
    writer.writeEndDocument();

    MonitorProperties mp2;
    QXmlStreamReader reader(buf);
    while (reader.readNextStartElement())
    {
        if (reader.name() == QStringLiteral("Monitor"))
            QVERIFY(mp2.loadXML(reader, nullptr));
    }

    QCOMPARE(mp2.layers().count(), 3);
    QVERIFY(mp2.hasLayer(a));
    QVERIFY(mp2.hasLayer(b));
    QCOMPARE(mp2.layer(a).name, QString("Movers"));
    QVERIFY(mp2.layer(a).locked);
    QVERIFY(!mp2.layer(b).visible);
    QCOMPARE(mp2.layer(b).order, 5);
    QCOMPARE(mp2.activeLayerId(), a);
    QCOMPARE(mp2.fixtureLayer(10), b);
    QCOMPARE(mp2.fixtureGroup(10), quint32(7));
    QCOMPARE(mp2.fixturePosition(10, 0, 0), QVector3D(1, 2, 3));   // Z persists
    QVERIFY(mp2.fixtureFlags(10, 0, 0) & MonitorProperties::VerticalStripFlag);
}

void MonitorProperties_Test::groupRegistry()
{
    MonitorProperties mp;
    QCOMPARE(mp.groups().count(), 0);
    QCOMPARE(mp.nextGroupId(), quint32(1));

    mp.createGroup(1, "Stage Left", 0, 0);
    mp.createGroup(2, "Uplighters", 0, 1);   // nested under group 1
    QVERIFY(mp.hasGroup(1));
    QVERIFY(mp.hasGroup(2));
    QCOMPARE(mp.group(2).parentGroupId, quint32(1));
    QCOMPARE(mp.childGroups(1).count(), 1);
    QCOMPARE(mp.childGroups(1).first().id, quint32(2));
    QCOMPARE(mp.childGroups(0).count(), 1);  // group 1 is top-level
    QCOMPARE(mp.nextGroupId(), quint32(3));

    // ensureGroup is a no-op on an existing id, creates otherwise.
    mp.ensureGroup(1, 5);
    QCOMPARE(mp.group(1).layerId, quint32(0)); // unchanged
    mp.ensureGroup(9, 3);
    QVERIFY(mp.hasGroup(9));
    QCOMPARE(mp.group(9).layerId, quint32(3));

    mp.removeGroup(2);
    QVERIFY(!mp.hasGroup(2));
    QCOMPARE(mp.childGroups(1).count(), 0);
}

void MonitorProperties_Test::groupsXmlRoundTrip()
{
    MonitorProperties mp;
    mp.createGroup(1, "Stage Left", 2, 0);
    mp.createGroup(2, "Uplighters", 2, 1);   // nested under 1

    QByteArray buf;
    QXmlStreamWriter writer(&buf);
    writer.writeStartDocument();
    mp.saveXML(&writer, nullptr);
    writer.writeEndDocument();

    MonitorProperties mp2;
    QXmlStreamReader reader(buf);
    while (reader.readNextStartElement())
        if (reader.name() == QStringLiteral("Monitor"))
            QVERIFY(mp2.loadXML(reader, nullptr));

    QCOMPARE(mp2.groups().count(), 2);
    QVERIFY(mp2.hasGroup(1));
    QVERIFY(mp2.hasGroup(2));
    QCOMPARE(mp2.group(1).name, QString("Stage Left"));
    QCOMPARE(mp2.group(1).layerId, quint32(2));
    QCOMPARE(mp2.group(2).parentGroupId, quint32(1));
}

void MonitorProperties_Test::riserMount()
{
    MonitorProperties mp;
    StagePlatform *p = mp.addPlatform();
    p->setOriginX(2); p->setOriginY(3); p->setWidth(4); p->setDepth(1); p->setHeight(0.8f);

    mp.setFixturePosition(5, 0, 0, QVector3D(0, 0, 0));   // fixture must exist
    FixtureRigProps rp;
    rp.riserPlatformId = p->id();
    rp.riserFace = FixtureRigProps::RiserFront;
    rp.riserU = 1.0f; rp.riserV = 0.5f;
    mp.setFixtureRigProps(5, rp);

    QVERIFY(mp.fixtureRigProps(5).onRiser());
    // Front (downstage) face → (originX+U, originY+depth, V) = (2+1, 3+1, 0.5)
    QCOMPARE(mp.fixtureRigPosition(5), QVector3D(3.0f, 4.0f, 0.5f));

    // Top face → (originX+U, originY+V, height)
    rp.riserFace = FixtureRigProps::RiserTop; rp.riserV = 0.4f;
    mp.setFixtureRigProps(5, rp);
    QCOMPARE(mp.fixtureRigPosition(5), QVector3D(3.0f, 3.4f, 0.8f));

    // XML round-trip of the mount.
    QByteArray buf;
    QXmlStreamWriter writer(&buf);
    writer.writeStartDocument();
    mp.saveXML(&writer, nullptr);
    writer.writeEndDocument();

    MonitorProperties mp2;
    QXmlStreamReader reader(buf);
    while (reader.readNextStartElement())
        if (reader.name() == QStringLiteral("Monitor"))
            mp2.loadXML(reader, nullptr);

    const FixtureRigProps rp2 = mp2.fixtureRigProps(5);
    QVERIFY(rp2.onRiser());
    QCOMPARE(rp2.riserPlatformId, p->id());
    QCOMPARE(rp2.riserFace, int(FixtureRigProps::RiserTop));
    QCOMPARE(rp2.riserV, 0.4f);

    // Removing the platform un-mounts the fixture.
    mp.removePlatform(p->id());
    QVERIFY(!mp.fixtureRigProps(5).onRiser());
}

/* DS3's eight strips in stage-structures-demo.qxw were positioned along the
   step's front nosing (RiserFace = front) while being DRAWN flat on its tread
   (studioMount = top), which is why that one step looked unlike its ten
   identical neighbours. Nothing in the renderer was wrong; the fixture was
   telling the position resolver and the geometry builder two different things. */
/* A fixture can be given a structural mount without ever having had a position
   on the plot -- mount it from a structure editor and nothing creates one. Both
   the rig view and the Layers tree enumerate fixtureItemsID(), so such a
   fixture is listed by the editor that mounted it and invisible everywhere
   else: "put bars in T1 .. they're not visible on the rig display" and "the
   added fixtures aren't showing up in the tree under the truss".

   repairOrphanedMounts() has always fixed this, but only on LOAD -- which is no
   help in the session where you are building the rig. */
void MonitorProperties_Test::mountingAFixtureGivesItAPlotItem()
{
    MonitorProperties mp;
    Truss *t = mp.addTruss();
    t->setType(Truss::Vertical);
    t->setOrigin(QVector3D(3.0f, 3.0f, 0.0f));
    t->setLength(3.0f);

    // No setFixturePosition(): this fixture has never been on the plot.
    QVERIFY(mp.fixtureItemsID().contains(7) == false);

    FixtureRigProps rp;
    rp.trussId = t->id();
    rp.trussOffset = 1.5f;
    mp.setFixtureRigProps(7, rp);

    QVERIFY2(mp.fixtureItemsID().contains(7),
             "a mounted fixture has no plot item, so it is invisible in the rig "
             "view and absent from the Layers tree");

    // ...and it is placed where the mount says, not at the origin.
    const QVector3D w = mp.fixtureRigPosition(7);
    QVERIFY2(w.z() > 1.0f,
             qPrintable(QString("the rebuilt item sits at z=%1, not on the truss")
                        .arg(double(w.z()))));

    // An UNMOUNTED fixture must not gain an item -- nothing to derive from.
    FixtureRigProps none;
    mp.setFixtureRigProps(8, none);
    QVERIFY2(mp.fixtureItemsID().contains(8) == false,
             "an unmounted fixture was given a plot item out of nowhere");
}

void MonitorProperties_Test::riserFaceAndDrawingPlaneCannotDisagree()
{
    MonitorProperties mp;
    StagePlatform *p = mp.addPlatform();
    p->setOriginX(2); p->setOriginY(3); p->setWidth(4); p->setDepth(1); p->setHeight(0.8f);

    // 5: the DS3 shape -- bolted to the front face, drawn lying on the top.
    mp.setFixturePosition(5, 0, 0, QVector3D(0, 0, 0));
    FixtureRigProps bad;
    bad.riserPlatformId = p->id();
    bad.riserFace = FixtureRigProps::RiserFront;
    bad.studioMount = 0;                       // Top -- contradicts the face
    mp.setFixtureRigProps(5, bad);

    // 6: on a riser's top, drawn on its SIDE. Not a contradiction the riser
    // model can resolve (it has no side), so it must be left exactly as it is.
    mp.setFixturePosition(6, 0, 0, QVector3D(0, 0, 0));
    FixtureRigProps side;
    side.riserPlatformId = p->id();
    side.riserFace = FixtureRigProps::RiserTop;
    side.studioMount = 2;
    mp.setFixtureRigProps(6, side);

    // 7: NOT riser-mounted. A bar standing on a deck may legitimately lie in
    // any plane -- riserFace means nothing here and must not drive anything.
    mp.setFixturePosition(7, 0, 0, QVector3D(1000, 1000, 0));
    FixtureRigProps deck;
    deck.deckPlatformId = p->id();
    deck.riserFace = FixtureRigProps::RiserFront;  // leftover, meaningless
    deck.studioMount = 0;                          // deliberately Top
    mp.setFixtureRigProps(7, deck);

    // 8: on nothing at all, running vertically. The face and run angle are
    // properties of the fixture; they used to be written only for fixtures in
    // a studio frame, so for everything else both controls silently did
    // nothing -- set them, save, reopen, back to Front at 0 degrees.
    mp.setFixturePosition(8, 0, 0, QVector3D(2000, 2000, 0));
    FixtureRigProps loose;
    loose.studioMount = 2;
    loose.studioAngle = 90.0f;
    mp.setFixtureRigProps(8, loose);

    QByteArray buf;
    QXmlStreamWriter writer(&buf);
    writer.writeStartDocument();
    mp.saveXML(&writer, nullptr);
    writer.writeEndDocument();

    MonitorProperties mp2;
    QXmlStreamReader reader(buf);
    while (reader.readNextStartElement())
        if (reader.name() == QStringLiteral("Monitor"))
            mp2.loadXML(reader, nullptr);

    // The contradiction is gone, and the face -- the half the position is
    // derived from, and the half that was observably right -- is what won.
    QCOMPARE(mp2.fixtureRigProps(5).studioMount, 1);
    QCOMPARE(mp2.fixtureRigProps(5).riserFace, int(FixtureRigProps::RiserFront));
    // Front face → (originX+U, originY+depth, V), i.e. it did not move.
    QCOMPARE(mp2.fixtureRigPosition(5), mp.fixtureRigPosition(5));

    QCOMPARE(mp2.fixtureRigProps(6).studioMount, 2);        // Side: untouched
    QCOMPARE(mp2.fixtureRigProps(7).studioMount, 0);        // not on a riser: untouched
    QCOMPARE(mp2.fixtureRigProps(8).studioMount, 2);        // survives the file
    QCOMPARE(mp2.fixtureRigProps(8).studioAngle, 90.0f);
}

void MonitorProperties_Test::deckMountAlwaysDrawsOnTop()
{
    /* "front view of UST1 is STILL putting it off the platform .. when the
       top view shows it's clearly entirely on the platform." Deck mounting
       (deckPlatformId, not the riser's face+U/V) never gets a repair pass the
       way riser mounts do, so a fixture dropped onto a deck through any path
       that does not touch the Face combo keeps studioMount at its general
       default of 1 (Front/face). fixtureBoxCorners() then builds its box on
       the front-face axes -- seated along world Y, not lifted along Z -- so
       Top (X-Y) still looks right while Front (X-Z) shows it straddling the
       deck instead of standing on it. */
    MonitorProperties mp;
    StagePlatform *p = mp.addPlatform();
    p->setOriginX(2); p->setOriginY(3); p->setWidth(4); p->setDepth(1); p->setHeight(0.8f);

    // UST1: dropped on the deck, never walked through the Face combo -- left
    // at FixtureRigProps' general default (1, Front/face).
    mp.setFixturePosition(10, 0, 0, QVector3D(3000, 3000, 0));
    FixtureRigProps ust1;
    ust1.deckPlatformId = p->id();
    QCOMPARE(ust1.studioMount, 1);              // the default this bug relies on
    mp.setFixtureRigProps(10, ust1);

    // A second deck fixture, deliberately drawn on its Side (2) -- a genuine
    // choice, not the stray default, and must survive unlike Top vs Front.
    mp.setFixturePosition(11, 0, 0, QVector3D(3200, 3000, 0));
    FixtureRigProps sideDeck;
    sideDeck.deckPlatformId = p->id();
    sideDeck.studioMount = 2;
    mp.setFixtureRigProps(11, sideDeck);

    QByteArray buf;
    QXmlStreamWriter writer(&buf);
    writer.writeStartDocument();
    mp.saveXML(&writer, nullptr);
    writer.writeEndDocument();

    MonitorProperties mp2;
    QXmlStreamReader reader(buf);
    while (reader.readNextStartElement())
        if (reader.name() == QStringLiteral("Monitor"))
            mp2.loadXML(reader, nullptr);

    QCOMPARE(mp2.fixtureRigProps(10).studioMount, 0);   // corrected to Top
    QCOMPARE(mp2.fixtureRigProps(11).studioMount, 2);   // a real choice: untouched
}

void MonitorProperties_Test::trussMountPlaneMatchesWhichWayItRuns()
{
    /* "fixture set as underhung .. visually upright": a mover/PAR mounted on
       a horizontal bar has no Face control anywhere in the UI to ever move
       studioMount off its stray default of 1 (Front/face), so
       fixtureFrame() keeps building it on the front-face axes no matter
       what Orientation (mountingType) says -- the sign-flip that
       Underhung/On-top apply on top of that frame can't fix an already
       wrong base frame. */
    MonitorProperties mp;
    Truss *bar = mp.addTruss();
    bar->setType(Truss::Horizontal);

    Truss *tower = mp.addTruss();
    tower->setType(Truss::Vertical);

    // Underhung on the bar, never walked through a Face combo -- left at the
    // general default.
    mp.setFixturePosition(20, 0, 0, QVector3D(0, 0, 0));
    FixtureRigProps hung;
    hung.trussId = bar->id();
    hung.mountingType = Truss::TopHung;
    QCOMPARE(hung.studioMount, 1);              // the default this bug relies on
    mp.setFixtureRigProps(20, hung);

    // A second bar fixture, deliberately drawn on its Side (2) -- a genuine
    // choice, must survive.
    mp.setFixturePosition(21, 0, 0, QVector3D(0, 0, 0));
    FixtureRigProps sideBar;
    sideBar.trussId = bar->id();
    sideBar.studioMount = 2;
    mp.setFixtureRigProps(21, sideBar);

    // Mounted straight on a VERTICAL tower/truss instead: the default is
    // already the right plane (this is why T1-B1/T1-B2-style direct tower
    // mounts render correctly with no repair at all) -- must be untouched.
    mp.setFixturePosition(22, 0, 0, QVector3D(0, 0, 0));
    FixtureRigProps onTower;
    onTower.trussId = tower->id();
    onTower.mountingType = Truss::SideArm;
    QCOMPARE(onTower.studioMount, 1);
    mp.setFixtureRigProps(22, onTower);

    QByteArray buf;
    QXmlStreamWriter writer(&buf);
    writer.writeStartDocument();
    mp.saveXML(&writer, nullptr);
    writer.writeEndDocument();

    MonitorProperties mp2;
    QXmlStreamReader reader(buf);
    while (reader.readNextStartElement())
        if (reader.name() == QStringLiteral("Monitor"))
            mp2.loadXML(reader, nullptr);

    QCOMPARE(mp2.fixtureRigProps(20).studioMount, 0);   // corrected to Top
    QCOMPARE(mp2.fixtureRigProps(21).studioMount, 2);   // a real choice: untouched
    QCOMPARE(mp2.fixtureRigProps(22).studioMount, 1);   // vertical: already right

    // The live, no-reload path: a dialog committing a fresh mount onto the
    // horizontal bar must get the same correction applied immediately
    // (repairMountPlane(), the single-fixture half of the load-time pass),
    // not only after the next save/load round-trip.
    FixtureRigProps live;
    live.trussId = bar->id();
    live.mountingType = Truss::TopHung;
    QCOMPARE(live.studioMount, 1);
    mp.repairMountPlane(live);
    QCOMPARE(live.studioMount, 0);
}

/* "why do the lanterns not all look the same": three of six lanterns on
   hangers kept the Top face of what they hung from before and were drawn on
   their side. A fixture on a hanger hangs straight -- on load, and when it is
   hung. */
void MonitorProperties_Test::aFixtureOnAHangerHangsStraight()
{
    MonitorProperties mp;
    FixtureRigProps rp;
    rp.hangerId = 2;
    rp.mountingType = Truss::TopHung;
    rp.studioMount = 0;            // left from a truss mount
    rp.studioAngle = 90.0f;
    rp.trussOffset = 0.111f;
    mp.repairMountPlane(rp);
    QCOMPARE(rp.studioMount, 1);
    QCOMPARE(rp.studioAngle, 0.0f);

    // And when a show loads with it so.
    rp.studioMount = 0;
    mp.setFixtureRigProps(7, rp);
    mp.repairMountPlanes();
    QCOMPARE(mp.fixtureRigProps(7).studioMount, 1);
}

/* "a truss can be horizontal on 2 stands": its ends on the two stands'
   tops, its run and length following them; a stand removed leaves it where
   it was; it saves and loads; a vertical truss doesn't span. */
void MonitorProperties_Test::aTrussSpansTwoStands()
{
    MonitorProperties mp;
    Stand *a = mp.addStand();
    a->setOriginX(1.0f); a->setOriginY(2.0f); a->setHeight(3.0f);
    Stand *b = mp.addStand();
    b->setOriginX(5.0f); b->setOriginY(2.0f); b->setHeight(3.0f);
    Truss *t = mp.addTruss();
    t->setType(Truss::Horizontal);
    t->setLength(1.0f);
    t->setStandId(a->id());
    t->setEndStandId(b->id());
    QVERIFY(t->spansStands());
    mp.recomputeStandMounts();
    QCOMPARE(t->origin(), QVector3D(1.0f, 2.0f, 3.0f));
    QVERIFY(qAbs(t->length() - 4.0f) < 0.001f);
    QVERIFY((t->positionAt(t->length()) - QVector3D(5.0f, 2.0f, 3.0f)).length() < 0.001f);

    // The other stand moves: the truss follows.
    b->setOriginX(1.0f); b->setOriginY(8.0f);
    mp.recomputeStandMounts();
    QVERIFY(qAbs(t->length() - 6.0f) < 0.001f);
    QVERIFY((t->positionAt(t->length()) - QVector3D(1.0f, 8.0f, 3.0f)).length() < 0.001f);

    // Saved and loaded.
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&buf);
    t->saveXML(&w);
    buf.close();
    QVERIFY(buf.data().contains("EndStand="));

    // Vertical: no span.
    t->setType(Truss::Vertical);
    QVERIFY(!t->spansStands());
    t->setType(Truss::Horizontal);

    // The other stand removed: the truss keeps where it was, on the first.
    mp.removeStand(b->id());
    QCOMPARE(t->endStandId(), Stand::invalidId());
    QCOMPARE(t->standId(), a->id());
    QVERIFY(qAbs(t->length() - 6.0f) < 0.001f);
}

void MonitorProperties_Test::settingAFaceTakesTheRiserFaceWithIt()
{
    MonitorProperties mp;
    StagePlatform *p = mp.addPlatform();
    p->setOriginX(2); p->setOriginY(3); p->setWidth(4); p->setDepth(1); p->setHeight(0.8f);

    mp.setFixturePosition(5, 0, 0, QVector3D(0, 0, 0));
    FixtureRigProps rp;
    rp.riserPlatformId = p->id();
    rp.riserFace = FixtureRigProps::RiserFront;
    rp.riserU = 1.0f; rp.riserV = 0.5f;
    mp.setFixtureRigProps(5, rp);
    QCOMPARE(mp.fixtureRigPosition(5), QVector3D(3.0f, 4.0f, 0.5f));   // front face

    /* Laying it on the top plane must MOVE it onto the top, not just redraw it
       there -- otherwise the load-time repair would spend its life undoing a
       perfectly deliberate edit. */
    rp = mp.fixtureRigProps(5);
    rp.setStudioMount(0);
    QCOMPARE(rp.riserFace, int(FixtureRigProps::RiserTop));
    mp.setFixtureRigProps(5, rp);
    QCOMPARE(mp.fixtureRigPosition(5), QVector3D(3.0f, 3.5f, 0.8f));   // top surface

    // Side has no riser equivalent: leave the face as it was rather than
    // inventing one and teleporting the fixture.
    rp.setStudioMount(2);
    QCOMPARE(rp.studioMount, 2);
    QCOMPARE(rp.riserFace, int(FixtureRigProps::RiserTop));

    // Off a riser the face is inert, so the plane is free.
    FixtureRigProps free_;
    free_.riserFace = FixtureRigProps::RiserFront;
    free_.setStudioMount(0);
    QCOMPARE(free_.studioMount, 0);
    QCOMPARE(free_.riserFace, int(FixtureRigProps::RiserFront));
}

void MonitorProperties_Test::stageOrigin()
{
    MonitorProperties mp;
    // Default is 0,0.
    QCOMPARE(mp.stageOrigin(), QPointF(0, 0));

    mp.setStageOrigin(QPointF(2.5, -1.25));
    QCOMPARE(mp.stageOrigin(), QPointF(2.5, -1.25));

    QByteArray buf;
    QXmlStreamWriter writer(&buf);
    writer.writeStartDocument();
    mp.saveXML(&writer, nullptr);
    writer.writeEndDocument();

    MonitorProperties mp2;
    QXmlStreamReader reader(buf);
    while (reader.readNextStartElement())
    {
        if (reader.name() == QStringLiteral("Monitor"))
            QVERIFY(mp2.loadXML(reader, nullptr));
    }
    QCOMPARE(mp2.stageOrigin(), QPointF(2.5, -1.25));

    // A zero origin is omitted from XML but still loads as 0,0.
    MonitorProperties mp3;
    QByteArray buf2;
    QXmlStreamWriter w2(&buf2);
    w2.writeStartDocument();
    mp3.saveXML(&w2, nullptr);
    w2.writeEndDocument();
    QVERIFY(!buf2.contains("OriginX"));
}

void MonitorProperties_Test::imagesXmlRoundTrip()
{
    MonitorProperties mp;
    const quint32 id = mp.addImage("/tmp/backdrop.png");
    MonitorProperties::MonitorImage img = mp.image(id);
    img.name    = "Cyc";
    img.plane   = MonitorProperties::MonitorImage::FrontBackdrop;
    img.originX = 1.5f;
    img.originY = 0.25f;
    img.originZ = 0.75f;
    img.width   = 6.0f;
    img.height  = 3.0f;
    img.rotation = 37.5f;
    img.layerId = 4;
    img.groupId = 9;
    img.locked  = true;
    mp.setImage(img);

    QByteArray buf;
    QXmlStreamWriter writer(&buf);
    writer.writeStartDocument();
    mp.saveXML(&writer, nullptr);
    writer.writeEndDocument();

    MonitorProperties mp2;
    QXmlStreamReader reader(buf);
    while (reader.readNextStartElement())
        if (reader.name() == QStringLiteral("Monitor"))
            QVERIFY(mp2.loadXML(reader, nullptr));

    QCOMPARE(mp2.images().count(), 1);
    QVERIFY(mp2.hasImage(id));
    const MonitorProperties::MonitorImage r = mp2.image(id);
    QCOMPARE(r.name, QString("Cyc"));
    QCOMPARE(r.source, QString("/tmp/backdrop.png"));
    QCOMPARE(r.plane, int(MonitorProperties::MonitorImage::FrontBackdrop));
    QCOMPARE(r.originX, 1.5f);
    QCOMPARE(r.originZ, 0.75f);
    QCOMPARE(r.width, 6.0f);
    QCOMPARE(r.height, 3.0f);
    QCOMPARE(r.rotation, 37.5f);
    QCOMPARE(r.layerId, quint32(4));
    QCOMPARE(r.groupId, quint32(9));
    QVERIFY(r.locked);
}

void MonitorProperties_Test::childBarFollowsParent()
{
    MonitorProperties mp;
    Truss *parent = mp.addTruss();
    parent->setType(Truss::Horizontal);
    parent->setOrigin(QVector3D(1, 2, 4));    // 4 m high
    parent->setDirection(QPointF(1, 0));      // runs +X
    parent->setLength(6);
    parent->setWidth(0.0f);                   // zero half-thickness → clean math

    Truss *bar = mp.addTruss();
    bar->setLength(2);
    bar->setParentTrussId(parent->id());
    bar->setParentOffset(3.0f);               // Along = 3 m
    bar->setBarFace(Truss::FaceBottom);
    bar->setBarStandoff(1.0f);                // 1 m below the bottom face
    bar->setBarRun(Truss::RunAlong);

    mp.recomputeChildTrusses();
    // attach (4,2,4); Bottom standoff 1 → base (4,2,3); Along dir (1,0), centred
    // on a length-2 bar → origin (3,2,3).
    QCOMPARE(bar->type(), Truss::Horizontal);
    QCOMPARE(bar->origin(), QVector3D(3, 2, 3));

    // Downstage face pushes the base +Y.
    bar->setBarFace(Truss::FaceDownstage);
    mp.recomputeChildTrusses();
    QCOMPARE(bar->origin(), QVector3D(3, 3, 4));   // base (4,3,4) - dir*1

    // Drop run → a Vertical hanging bar, base kept (no centring).
    bar->setBarFace(Truss::FaceBottom);
    bar->setBarRun(Truss::RunDrop);
    mp.recomputeChildTrusses();
    QCOMPARE(bar->type(), Truss::Vertical);
    QCOMPARE(bar->origin(), QVector3D(4, 2, 3));

    // Move the parent → the bar follows.
    parent->setOrigin(QVector3D(0, 0, 5));
    mp.recomputeChildTrusses();
    QCOMPARE(bar->origin(), QVector3D(3, 0, 4));

    // XML round-trip keeps the mount params + re-derives on load.
    bar->setBarFace(Truss::FaceStageRight);
    bar->setBarStandoff(0.5f);
    bar->setBarRun(Truss::RunAcross);
    QByteArray buf;
    QXmlStreamWriter w(&buf);
    w.writeStartDocument();
    mp.saveXML(&w, nullptr);
    w.writeEndDocument();
    MonitorProperties mp2;
    QXmlStreamReader r(buf);
    while (r.readNextStartElement())
        if (r.name() == QStringLiteral("Monitor"))
            QVERIFY(mp2.loadXML(r, nullptr));
    Truss *bar2 = mp2.truss(bar->id());
    QVERIFY(bar2 != nullptr);
    QCOMPARE(bar2->parentTrussId(), parent->id());
    QCOMPARE(bar2->parentOffset(), 3.0f);
    QCOMPARE(bar2->barFace(), int(Truss::FaceStageRight));
    QCOMPARE(bar2->barStandoff(), 0.5f);
    QCOMPARE(bar2->barRun(), int(Truss::RunAcross));
}

void MonitorProperties_Test::studioFrameDerivation()
{
    MonitorProperties mp;

    // A studio group with a local frame, and a fixture placed in it.
    mp.createGroup(1, "Pod", MonitorProperties::defaultLayerId, 0);
    mp.setGroupHasFrame(1, true);
    mp.setGroupFrame(1, QVector3D(5, 5, 0), 0.0f);

    mp.setFixturePosition(7, 0, 0, QVector3D(0, 0, 0));   // fixture must exist
    mp.setFixtureGroup(7, 1);
    QCOMPARE(mp.fixtureFrameGroup(7), quint32(1));

    FixtureRigProps rp;
    rp.groupLocal = QVector3D(1, 2, 0.5f);
    mp.setFixtureRigProps(7, rp);

    // rotation 0 → world = origin + local, exactly.
    QCOMPARE(mp.fixtureRigPosition(7), QVector3D(6, 7, 0.5f));

    // rotate the frame 90°: local (1,0,0) about Z → world (origin.x, origin.y+1).
    mp.setFixtureRigProps(7, [] { FixtureRigProps r; r.groupLocal = QVector3D(2, 0, 0); return r; }());
    mp.setGroupRotation(1, 90.0f);
    const QVector3D w = mp.fixtureRigPosition(7);
    QVERIFY(qAbs(w.x() - 5.0f) < 1e-4f);
    QVERIFY(qAbs(w.y() - 7.0f) < 1e-4f);

    // world<->local inverse round-trips.
    const QVector3D local = mp.worldToGroupLocal(1, w);
    QVERIFY(qAbs(local.x() - 2.0f) < 1e-4f);
    QVERIFY(qAbs(local.y() - 0.0f) < 1e-4f);

    // Nested: a frameless child under a frame parent resolves to the parent.
    mp.createGroup(2, "Sub", MonitorProperties::defaultLayerId, 1);   // parent = 1
    mp.setFixturePosition(8, 0, 0, QVector3D(0, 0, 0));
    mp.setFixtureGroup(8, 2);
    QCOMPARE(mp.fixtureFrameGroup(8), quint32(1));   // walks up to the framed group

    // A frameless group derives nothing (fixtureFrameGroup == 0).
    mp.setGroupHasFrame(1, false);
    QCOMPARE(mp.fixtureFrameGroup(7), quint32(0));
}

/* A Stage Group arranged in the Studio has a frame of its own that places its
   lights. A light that joins one, leaves it, or whose group is filed
   elsewhere or dissolved stays where it stands: only the filing changed. */
void MonitorProperties_Test::aLightStaysPutWhenItsFrameGroupChanges()
{
    MonitorProperties mp;
    mp.createGroup(1, "Pod", MonitorProperties::defaultLayerId, 0);
    mp.setGroupFrame(1, QVector3D(5, 5, 0), 30.0f);
    mp.setGroupHasFrame(1, true);
    mp.createGroup(2, "Other", MonitorProperties::defaultLayerId, 0);
    mp.setGroupFrame(2, QVector3D(1, 9, 1), -45.0f);
    mp.setGroupHasFrame(2, true);
    mp.createGroup(3, "Plain", MonitorProperties::defaultLayerId, 0);

    mp.setFixturePosition(7, 0, 0, QVector3D(3000, 4000, 2.5f));
    const QVector3D at = mp.fixtureRigPosition(7);
    auto stays = [&mp, &at](const char *what) {
        const QVector3D now = mp.fixtureRigPosition(7);
        QVERIFY2((now - at).length() < 1e-3f, qPrintable(QString("%1: %2 %3 %4, was %5 %6 %7").arg(what)
                 .arg(now.x()).arg(now.y()).arg(now.z()).arg(at.x()).arg(at.y()).arg(at.z())));
    };
    mp.setFixtureGroup(7, 1);
    QCOMPARE(mp.fixtureFrameGroup(7), quint32(1));
    stays("joined");
    mp.setFixtureGroup(7, 2);
    stays("moved to another");
    mp.setFixtureGroup(7, 0);
    QCOMPARE(mp.fixtureFrameGroup(7), quint32(0));
    stays("left");
    mp.setFixtureGroup(7, 3);
    mp.setGroupParent(3, 1);
    QCOMPARE(mp.fixtureFrameGroup(7), quint32(1));
    stays("its group filed in one");
    mp.setGroupParent(3, 0);
    stays("its group taken out");
    mp.setFixtureGroup(7, 2);
    mp.removeGroup(2);
    stays("its group dissolved");
}

void MonitorProperties_Test::studioFrameXmlRoundTrip()
{
    MonitorProperties mp;
    mp.createGroup(3, "Step", MonitorProperties::defaultLayerId, 0);
    mp.setGroupHasFrame(3, true);
    mp.setGroupFrame(3, QVector3D(1.5f, 2.5f, 0.25f), 30.0f);
    mp.setGroupBinding(3, 42, 0.2f, 0.3f);

    mp.setFixturePosition(9, 0, 0, QVector3D(0, 0, 0));
    mp.setFixtureGroup(9, 3);
    FixtureRigProps rp; rp.groupLocal = QVector3D(0.4f, -0.6f, 1.2f);
    mp.setFixtureRigProps(9, rp);

    QByteArray buf;
    QXmlStreamWriter writer(&buf);
    writer.writeStartDocument();
    mp.saveXML(&writer, nullptr);
    writer.writeEndDocument();

    MonitorProperties mp2;
    QXmlStreamReader reader(buf);
    while (reader.readNextStartElement())
        if (reader.name() == QStringLiteral("Monitor"))
            QVERIFY(mp2.loadXML(reader, nullptr));

    const MonitorProperties::MonitorGroup g = mp2.group(3);
    QVERIFY(g.hasFrame);
    QCOMPARE(g.origin, QVector3D(1.5f, 2.5f, 0.25f));
    QCOMPARE(g.rotation, 30.0f);
    QCOMPARE(g.boundFxGroup, quint32(42));
    QCOMPARE(g.pitchX, 0.2f);
    QCOMPARE(g.pitchY, 0.3f);
    QCOMPARE(mp2.fixtureRigProps(9).groupLocal, QVector3D(0.4f, -0.6f, 1.2f));
}

void MonitorProperties_Test::studioFrameSlavedToPlatform()
{
    MonitorProperties mp;
    StagePlatform *pl = mp.addPlatform();
    pl->setOriginX(2); pl->setOriginY(3); pl->setWidth(4); pl->setDepth(1); pl->setHeight(0.8f);

    // A studio group anchored to the platform: its frame is slaved to it.
    const quint32 gid = 5;
    mp.createGroup(gid, "US-1", MonitorProperties::defaultLayerId, 0);
    mp.setGroupAnchor(gid, "platform", pl->id());
    mp.setGroupHasFrame(gid, true);
    mp.recomputeAnchoredFrames();
    QCOMPARE(mp.group(gid).origin, QVector3D(2, 3, 0));

    // A member placed in the frame derives origin + local.
    mp.setFixturePosition(9, 0, 0, QVector3D(0, 0, 0));
    mp.setFixtureGroup(9, gid);
    FixtureRigProps rp; rp.groupLocal = QVector3D(1.0f, 1.0f, 0.5f);
    mp.setFixtureRigProps(9, rp);
    QCOMPARE(mp.fixtureRigPosition(9), QVector3D(3, 4, 0.5f));

    // Move the platform: the slaved frame AND the member follow.
    pl->setOriginX(5); pl->setOriginY(6);
    mp.recomputeAnchoredFrames();
    QCOMPARE(mp.group(gid).origin, QVector3D(5, 6, 0));
    QCOMPARE(mp.fixtureRigPosition(9), QVector3D(6, 7, 0.5f));
}

void MonitorProperties_Test::gridUnitsConvertExactly()
{
    QCOMPARE(MonitorProperties::gridUnitsFor(MeasurementUnits::Millimetres), MonitorProperties::Meters);
    QCOMPARE(MonitorProperties::gridUnitsFor(MeasurementUnits::Centimetres), MonitorProperties::Meters);
    QCOMPARE(MonitorProperties::gridUnitsFor(MeasurementUnits::Metres), MonitorProperties::Meters);
    QCOMPARE(MonitorProperties::gridUnitsFor(MeasurementUnits::Inches), MonitorProperties::Feet);
    QCOMPARE(MonitorProperties::gridUnitsFor(MeasurementUnits::Feet), MonitorProperties::Feet);

    MonitorProperties mp;
    mp.setGridSize(QVector3D(10, 4, 8));
    mp.setFixturePosition(1, 0, 0, QVector3D(1000, 2000, 3));
    mp.convertGridUnits(MonitorProperties::Feet);
    QCOMPARE(mp.gridUnits(), MonitorProperties::Feet);
    QVERIFY(qAbs(mp.gridSize().x() - 32.8084f) < 1e-3f);
    QVERIFY(qAbs(mp.gridSize().z() - 26.2467f) < 1e-3f);
    QCOMPARE(mp.stageCentre(), QVector3D(5.0f, 4.0f, 0.0f));          // same stage
    QCOMPARE(mp.fixturePosition(1, 0, 0), QVector3D(1000, 2000, 3));   // mm, untouched

    mp.convertGridUnits(MonitorProperties::Feet);   // already: nothing
    QVERIFY(qAbs(mp.gridSize().x() - 32.8084f) < 1e-3f);
    mp.convertGridUnits(MonitorProperties::Meters);  // and back, not grown
    QVERIFY(qAbs(mp.gridSize().x() - 10.0f) < 1e-4f);
    QVERIFY(qAbs(mp.gridSize().y() - 4.0f) < 1e-4f);
}

void MonitorProperties_Test::gridSizeSavedWholeAndExact()
{
    MonitorProperties mp;
    mp.setGridSize(QVector3D(10, 4, 8));
    mp.convertGridUnits(MonitorProperties::Feet);

    QByteArray buf;
    QXmlStreamWriter writer(&buf);
    writer.writeStartDocument();
    mp.saveXML(&writer, nullptr);
    writer.writeEndDocument();

    // Whole feet where an older reader (toInt) looks, the exact extent
    // beside them, the unit as the person has it.
    QVERIFY2(buf.contains("Width=\"33\""), buf.constData());
    QVERIFY(buf.contains("Depth=\"26\""));
    QVERIFY(buf.contains("ExactWidth=\"32.8084"));
    QVERIFY(buf.contains("Units=\"1\""));

    MonitorProperties mp2;
    QXmlStreamReader reader(buf);
    while (reader.readNextStartElement())
        if (reader.name() == QStringLiteral("Monitor"))
            QVERIFY(mp2.loadXML(reader, nullptr));
    QCOMPARE(mp2.gridUnits(), MonitorProperties::Feet);
    QVERIFY(qAbs(mp2.gridSize().x() - 32.8084f) < 1e-3f);
    QVERIFY(qAbs(mp2.gridSize().z() - 26.2467f) < 1e-3f);

    // A whole stage writes no Exact* at all, as before.
    MonitorProperties whole;
    whole.setGridSize(QVector3D(12, 3, 9));
    QByteArray buf2;
    QXmlStreamWriter w2(&buf2);
    w2.writeStartDocument();
    whole.saveXML(&w2, nullptr);
    w2.writeEndDocument();
    QVERIFY(!buf2.contains("Exact"));
    QVERIFY(buf2.contains("Width=\"12\""));
    QVERIFY(buf2.contains("Units=\"0\""));

    // A show this fork wrote before Exact* ("32.8084" in Width) is read as
    // the number, not as 0.
    QByteArray old = buf2;
    old.replace("Width=\"12\"", "Width=\"32.8084\"");
    MonitorProperties mp3;
    QXmlStreamReader r3(old);
    while (r3.readNextStartElement())
        if (r3.name() == QStringLiteral("Monitor"))
            QVERIFY(mp3.loadXML(r3, nullptr));
    QVERIFY(qAbs(mp3.gridSize().x() - 32.8084f) < 1e-3f);

    // A size no stage has, from a damaged file: the default, and it saves.
    for (const char *size : { "99999999999999999999", "nan", "inf", "-4", "1e400" })
    {
        old = buf2;
        old.replace("Width=\"12\"", QByteArray("Width=\"") + size + '"');
        MonitorProperties damaged;
        QXmlStreamReader r4(old);
        while (r4.readNextStartElement())
            if (r4.name() == QStringLiteral("Monitor"))
                QVERIFY(damaged.loadXML(r4, nullptr));
        QCOMPARE(damaged.gridSize(), QVector3D(5, 3, 9));
        QByteArray again;
        QXmlStreamWriter w4(&again);
        w4.writeStartDocument();
        damaged.saveXML(&w4, nullptr);
        QVERIFY(again.contains("Height=\"3\""));
    }
}

void MonitorProperties_Test::reset()
{
    MonitorProperties mp;
    mp.setGridSize(QVector3D(10,10,10));
    mp.setGridUnits(MonitorProperties::Feet);
    mp.setPointOfView(MonitorProperties::FrontView);
    mp.setStageType(MonitorProperties::StageBox);
    mp.setLabelsVisible(true);
    mp.setFixturePosition(1,0,0,QVector3D(1,2,3));
    mp.setItemName(2,"foo");
    mp.setCommonBackgroundImage("img.png");
    mp.setStageOrigin(QPointF(3, 4));
    quint32 lyr = mp.addLayer("Extra");
    mp.setActiveLayerId(lyr);
    mp.createGroup(1, "G", lyr, 0);

    mp.reset();

    QCOMPARE(mp.gridSize(), QVector3D(5,3,5));
    QCOMPARE(mp.gridUnits(), MonitorProperties::Meters);
    QCOMPARE(mp.pointOfView(), MonitorProperties::Undefined);
    QCOMPARE(mp.stageType(), MonitorProperties::StageSimple);
    QCOMPARE(mp.labelsVisible(), true);
    QCOMPARE(mp.fixtureItemsID().count(), 0);
    QCOMPARE(mp.genericItemsID().count(), 0);
    QVERIFY(mp.commonBackgroundImage().isEmpty());
    // reset() clears custom layers back to just the Default (active).
    QCOMPARE(mp.layers().count(), 1);
    QVERIFY(mp.hasLayer(MonitorProperties::defaultLayerId));
    QCOMPARE(mp.activeLayerId(), MonitorProperties::defaultLayerId);
    QCOMPARE(mp.groups().count(), 0);
    QCOMPARE(mp.stageOrigin(), QPointF(0, 0));
}

void MonitorProperties_Test::stageStructureAddRemove()
{
    // Truss add already covered elsewhere (riserMount/childBarFollowsParent);
    // remove was never exercised.
    {
        MonitorProperties mp;
        Truss *a = mp.addTruss();
        Truss *b = mp.addTruss();
        QVERIFY(a->id() != b->id());
        QCOMPARE(mp.trusses().count(), 2);
        const quint32 aId = a->id();  // a is deleted by the remove
        mp.removeTruss(aId);
        QCOMPARE(mp.trusses().count(), 1);
        QCOMPARE(mp.trusses().first()->id(), b->id());
        // Removing an id that's already gone is a safe no-op.
        mp.removeTruss(aId);
        QCOMPARE(mp.trusses().count(), 1);
    }

    // Pipe (Boom/Bar/House-electric — all the same object).
    {
        MonitorProperties mp;
        QCOMPARE(mp.pipes().count(), 0);
        Pipe *a = mp.addPipe();
        a->setName("Boom 1");
        Pipe *b = mp.addPipe();
        QVERIFY(a->id() != b->id());
        QCOMPARE(mp.pipes().count(), 2);
        const quint32 aId = a->id();  // a is deleted by the remove
        mp.removePipe(aId);
        QCOMPARE(mp.pipes().count(), 1);
        QCOMPARE(mp.pipes().first()->id(), b->id());
        mp.removePipe(aId);
        QCOMPARE(mp.pipes().count(), 1);
    }

    // Stand.
    {
        MonitorProperties mp;
        QCOMPARE(mp.stands().count(), 0);
        Stand *a = mp.addStand();
        a->setName("Stand 1");
        Stand *b = mp.addStand();
        QVERIFY(a->id() != b->id());
        QCOMPARE(mp.stands().count(), 2);
        const quint32 aId = a->id();  // a is deleted by the remove
        mp.removeStand(aId);
        QCOMPARE(mp.stands().count(), 1);
        QCOMPARE(mp.stands().first()->id(), b->id());
        mp.removeStand(aId);
        QCOMPARE(mp.stands().count(), 1);
    }

    // Tower.
    {
        MonitorProperties mp;
        QCOMPARE(mp.towers().count(), 0);
        Tower *a = mp.addTower();
        a->setName("Tower 1");
        Tower *b = mp.addTower();
        QVERIFY(a->id() != b->id());
        QCOMPARE(mp.towers().count(), 2);
        const quint32 aId = a->id();  // a is deleted by the remove
        mp.removeTower(aId);
        QCOMPARE(mp.towers().count(), 1);
        QCOMPARE(mp.towers().first()->id(), b->id());
        mp.removeTower(aId);
        QCOMPARE(mp.towers().count(), 1);
    }

    // StageTarget.
    {
        MonitorProperties mp;
        QCOMPARE(mp.stageTargets().count(), 0);
        StageTarget *a = mp.addStageTarget();
        a->setName("Target 1");
        StageTarget *b = mp.addStageTarget();
        QVERIFY(a->id() != b->id());
        QCOMPARE(mp.stageTargets().count(), 2);
        const quint32 aId = a->id();  // a is deleted by the remove
        mp.removeStageTarget(aId);
        QCOMPARE(mp.stageTargets().count(), 1);
        QCOMPARE(mp.stageTargets().first()->id(), b->id());
        mp.removeStageTarget(aId);
        QCOMPARE(mp.stageTargets().count(), 1);
    }
}

void MonitorProperties_Test::stageStructuresXmlRoundTrip()
{
    // One of each — Platform already covered by riserMount — survives a
    // save/load cycle: the actual guarantee that matters (a Look built in
    // Construction still has its rig on disk after a reload).
    MonitorProperties mp;
    Truss *truss = mp.addTruss();
    truss->setName("US Truss");
    Pipe *pipe = mp.addPipe();
    pipe->setName("Boom SL");
    Stand *stand = mp.addStand();
    stand->setName("Stand 1");
    Tower *tower = mp.addTower();
    tower->setName("Tower 1");
    StageTarget *target = mp.addStageTarget();
    target->setName("Centre Stage");
    target->setPosition(QVector3D(1.0f, 2.0f, 0.0f));

    QByteArray buf;
    QXmlStreamWriter writer(&buf);
    writer.writeStartDocument();
    mp.saveXML(&writer, nullptr);
    writer.writeEndDocument();

    MonitorProperties mp2;
    QXmlStreamReader reader(buf);
    while (reader.readNextStartElement())
        if (reader.name() == QStringLiteral("Monitor"))
            QVERIFY(mp2.loadXML(reader, nullptr));

    QCOMPARE(mp2.trusses().count(), 1);
    QCOMPARE(mp2.trusses().first()->name(), QString("US Truss"));
    QCOMPARE(mp2.pipes().count(), 1);
    QCOMPARE(mp2.pipes().first()->name(), QString("Boom SL"));
    QCOMPARE(mp2.stands().count(), 1);
    QCOMPARE(mp2.stands().first()->name(), QString("Stand 1"));
    QCOMPARE(mp2.towers().count(), 1);
    QCOMPARE(mp2.towers().first()->name(), QString("Tower 1"));
    QCOMPARE(mp2.stageTargets().count(), 1);
    QCOMPARE(mp2.stageTargets().first()->name(), QString("Centre Stage"));
    QCOMPARE(mp2.stageTargets().first()->position(), QVector3D(1.0f, 2.0f, 0.0f));
}

void MonitorProperties_Test::aNewlyPlacedFixtureSavesNoJunk()
{
    MonitorProperties mp;

    // Exactly what placing a fixture on the plot does: a position, nothing else.
    mp.setFixturePosition(42, 0, 0, QVector3D(1, 2, 0));

    QByteArray buf;
    QXmlStreamWriter writer(&buf);
    writer.writeStartDocument();
    mp.saveXML(&writer, nullptr);
    writer.writeEndDocument();

    const QString xml = QString::fromUtf8(buf);
    QVERIFY2(xml.contains("FixedZoom") == false, qPrintable(xml));
    QVERIFY2(xml.contains("Hidden") == false, qPrintable(xml));
}

/* Save @p doc and load it back into @p into; @p edit may change the XML
   between (to make it look like an older show). */
static bool roundTrip(Doc &doc, Doc &into, const std::function<void(QByteArray &)> &edit = nullptr)
{
    QByteArray ws;
    QXmlStreamWriter ww(&ws);
    ww.writeStartDocument();
    if (!doc.saveXML(&ww))
        return false;
    ww.writeEndDocument();
    if (edit)
        edit(ws);
    QXmlStreamReader rr(ws);
    while (rr.readNextStartElement() && rr.name() != QStringLiteral("Engine"))
        ;
    return into.loadXML(rr);
}

void MonitorProperties_Test::anObjectsLockIsItsOwn()
{
    Doc doc(this);
    MonitorProperties *mp = doc.monitorProperties();
    const quint32 rig = mp->addLayer("Rig");
    Truss *pinned = mp->addTruss();
    pinned->setName("Pinned");
    pinned->setLayerId(rig);
    pinned->setLocked(true);
    Truss *loose = mp->addTruss();
    loose->setName("Loose");
    loose->setLayerId(rig);
    Stand *onDefault = mp->addStand();
    onDefault->setLocked(true);
    mp->setLayerLocked(rig, true);

    // Saved and loaded: the layer's lock and each object's own, apart.
    Doc reloaded(this);
    QVERIFY(roundTrip(doc, reloaded));
    MonitorProperties *rp = reloaded.monitorProperties();
    QVERIFY(rp->itemLocksAreOwn());
    QVERIFY(rp->layer(rig).locked);
    QVERIFY(rp->truss(pinned->id())->locked());
    QVERIFY(!rp->truss(loose->id())->locked());
    QVERIFY(rp->stand(onDefault->id())->locked());
    QCOMPARE(rp->stand(onDefault->id())->layerId(), quint32(MonitorProperties::defaultLayerId));
    // No layer is made for a lock: an object stays where it is.
    QCOMPARE(rp->layers().size(), mp->layers().size());

    // Unlocking the layer leaves the pinned one pinned.
    rp->setLayerLocked(rig, false);
    QVERIFY(rp->truss(pinned->id())->locked());
    QCOMPARE(rp->migrateLegacyLocks(nullptr, nullptr), 0);   // nothing to do
    QVERIFY(rp->truss(pinned->id())->locked());
}

/* A Stage Group has no lock of its own: it locks what is in it, at every
   level, and a 0.6 show's group lock becomes that. A mounted light has none. */
void MonitorProperties_Test::aGroupsLockIsItsMembers()
{
    Doc doc(this);
    MonitorProperties *mp = doc.monitorProperties();
    const quint32 outer = mp->nextGroupId();
    mp->createGroup(outer, "Group 27", MonitorProperties::defaultLayerId, 0);
    const quint32 inner = mp->nextGroupId();
    mp->createGroup(inner, "Risers", MonitorProperties::defaultLayerId, outer);
    StagePlatform *deck = mp->addPlatform();
    deck->setGroupId(inner);
    Truss *truss = mp->addTruss();
    truss->setGroupId(outer);
    QList<Fixture *> lights;
    for (int i = 0; i < 2; ++i)         // a free one, and one on the truss
    {
        Fixture *f = new Fixture(&doc);
        f->setChannels(1);
        f->setAddress(quint32(i));
        QVERIFY(doc.addFixture(f));
        mp->setFixturePosition(f->id(), 0, 0, QVector3D(1000, 1000, 0));
        mp->setFixtureGroup(f->id(), outer);
        lights << f;
    }
    FixtureRigProps on;
    on.trussId = truss->id();
    mp->setFixtureRigProps(lights.at(1)->id(), on);
    QVERIFY(mp->fixtureRigProps(lights.at(1)->id()).isMounted());

    // Its icon says what is in it: one kind of thing, or mixed. Lights don't count.
    QCOMPARE(mp->groupContents(inner), QString("platform"));
    QCOMPARE(mp->groupContents(outer), QString());
    deck->setGroupId(0);
    QCOMPARE(mp->groupContents(outer), QString("truss"));
    truss->setType(Truss::Vertical);
    QCOMPARE(mp->groupContents(outer), QString("tower"));
    truss->setType(Truss::Horizontal);
    deck->setGroupId(inner);

    mp->setGroupLocked(outer, true);
    QVERIFY(deck->locked());
    QVERIFY(truss->locked());
    QVERIFY(mp->fixtureLocked(lights.at(0)->id()));
    QVERIFY(!mp->fixtureLocked(lights.at(1)->id()));
    mp->setFixtureLocked(lights.at(1)->id(), true);
    QVERIFY(!mp->fixtureLocked(lights.at(1)->id()));
    QVERIFY(mp->groupLocks(outer).all());
    QCOMPARE(mp->groupLocks(outer).total, 3);       // the mounted one isn't counted

    // Saved and loaded; then one let go: some, not all.
    Doc reloaded(this);
    QVERIFY(roundTrip(doc, reloaded));
    MonitorProperties *rp = reloaded.monitorProperties();
    QVERIFY(rp->groupLocks(outer).all());
    QVERIFY(rp->fixtureLocked(lights.at(0)->id()));
    rp->platform(deck->id())->setLocked(false);
    QVERIFY(!rp->groupLocks(outer).all());
    QVERIFY(rp->groupLocks(outer).some());
    QVERIFY(!rp->groupLocks(inner).some());

    // A thing locked on its own goes with its group's Unlock.
    rp->setGroupLocked(outer, false);
    QVERIFY(!rp->groupLocks(outer).some());
    QVERIFY(!rp->truss(truss->id())->locked());

    // A 0.6 show: the lock is on the group alone. Opened, it is its members'.
    mp->setGroupLocked(outer, false);
    Doc old(this);
    QVERIFY(roundTrip(doc, old, [](QByteArray &xml) {
        const int at = xml.indexOf("Group 27");
        const int open = xml.lastIndexOf('<', at);
        const int space = xml.indexOf(' ', open);
        xml.insert(space, " Locked=\"1\"");
    }));
    old.monitorProperties()->migrateLegacyLocks(nullptr, nullptr);
    QVERIFY(old.monitorProperties()->groupLocks(outer).all());
    QVERIFY(old.monitorProperties()->platform(deck->id())->locked());
}

void MonitorProperties_Test::legacyLockedLayerIsTakenApart()
{
    Doc doc(this);
    MonitorProperties *mp = doc.monitorProperties();
    PowerDistribution *pd = doc.powerDistribution();
    const quint32 rig = mp->addLayer("Trusses");
    const quint32 held = mp->addLayer("Stage Lights");
    mp->setLayerLocked(held, true);
    const quint32 locked = mp->addLayer("Locked");
    mp->setLayerLocked(locked, true);

    // T-1's folder stayed on Trusses when the old load moved T-1 alone.
    Truss *t1 = mp->addTruss();
    t1->setName("T-1");
    const quint32 gid = mp->nextGroupId();
    mp->createGroup(gid, "T-1", rig, 0);
    t1->setGroupId(gid);
    t1->setLayerId(locked);
    t1->setLocked(true);
    // Its bar has no folder: it goes where its truss goes.
    Truss *bar = mp->addTruss();
    bar->setName("Bar 1");
    bar->setParentTrussId(t1->id());
    bar->setLayerId(locked);
    bar->setLocked(true);
    // A hanger on T-1 follows it.
    Hanger *hanger = mp->addHanger(Hanger::OnTruss, t1->id());
    hanger->setLayerId(locked);
    // A boom whose fixture is on Trusses.
    Pipe *boom = mp->addPipe();
    boom->setLayerId(locked);
    boom->setLocked(true);
    Fixture *onBoom = new Fixture(&doc);
    onBoom->setChannels(4);
    QVERIFY(doc.addFixture(onBoom));
    mp->setFixturePosition(onBoom->id(), 0, 0, QVector3D(1, 1, 0));
    mp->setFixtureLayer(onBoom->id(), rig);
    FixtureRigProps rpBoom;
    rpBoom.pipeId = boom->id();
    mp->setFixtureRigProps(onBoom->id(), rpBoom);
    // T-3 and its folder both on "Locked", one of its fixtures on Trusses:
    // the folder and everything in it go there with it.
    Truss *t3 = mp->addTruss();
    t3->setName("T-3");
    const quint32 g3 = mp->nextGroupId();
    mp->createGroup(g3, "T-3", locked, 0);
    mp->setGroupAnchor(g3, QStringLiteral("truss"), t3->id());
    t3->setGroupId(g3);
    t3->setLayerId(locked);
    Fixture *onT3 = new Fixture(&doc);
    onT3->setChannels(4);
    onT3->setAddress(20);
    QVERIFY(doc.addFixture(onT3));
    mp->setFixturePosition(onT3->id(), 0, 0, QVector3D(2, 1, 0));
    mp->setFixtureLayer(onT3->id(), rig);
    FixtureRigProps rpT3;
    rpT3.trussId = t3->id();
    mp->setFixtureRigProps(onT3->id(), rpT3);
    Fixture *alsoOnT3 = new Fixture(&doc);
    alsoOnT3->setChannels(4);
    alsoOnT3->setAddress(30);
    QVERIFY(doc.addFixture(alsoOnT3));
    mp->setFixturePosition(alsoOnT3->id(), 0, 0, QVector3D(3, 1, 0));
    mp->setFixtureLayer(alsoOnT3->id(), locked);
    mp->setFixtureGroup(alsoOnT3->id(), g3);
    // Nothing says where this stand was: it stays, still held.
    Stand *stand = mp->addStand();
    stand->setLayerId(locked);
    stand->setLocked(true);
    // Mirrored locks on a locked layer, from when an object's lock was a copy.
    StagePlatform *deck = mp->addPlatform();
    deck->setLayerId(held);
    deck->setLocked(true);
    PowerSource ps;
    ps.layerId = held;
    ps.locked = true;
    pd->sources() << ps;
    // Locked on its own on an unlocked layer (an old show): stays as it is.
    Tower *tower = mp->addTower();
    tower->setLocked(true);

    // As a show saved before 0.3: no ItemLocks mark.
    auto older = [](QByteArray &xml) {
        xml.replace(" ItemLocks=\"1\"", "");
        QVERIFY(!xml.contains("ItemLocks"));
    };
    Doc reloaded(this);
    QVERIFY(roundTrip(doc, reloaded, older));
    MonitorProperties *r = reloaded.monitorProperties();
    QVERIFY(r->itemLocksAreOwn());

    QCOMPARE(r->truss(t1->id())->layerId(), rig);
    QVERIFY(r->truss(t1->id())->locked());
    QCOMPARE(r->truss(bar->id())->layerId(), rig);
    QVERIFY(r->truss(bar->id())->locked());
    QCOMPARE(r->hanger(hanger->id())->layerId(), rig);
    QCOMPARE(r->pipe(boom->id())->layerId(), rig);
    QVERIFY(r->pipe(boom->id())->locked());
    QCOMPARE(r->truss(t3->id())->layerId(), rig);
    QCOMPARE(r->group(g3).layerId, rig);
    QCOMPARE(r->fixtureLayer(alsoOnT3->id()), rig);
    QCOMPARE(r->stand(stand->id())->layerId(), locked);
    QVERIFY(r->stand(stand->id())->locked());
    // The layer stays for the stand, unlocked: the stand's lock is its own.
    QVERIFY(r->hasLayer(locked));
    QVERIFY(!r->layer(locked).locked);
    // The mirrored locks are gone; the layer still holds them.
    QVERIFY(!r->platform(deck->id())->locked());
    QVERIFY(!reloaded.powerDistribution()->sources().first().locked);
    QVERIFY(r->layer(held).locked);
    QVERIFY(r->tower(tower->id())->locked());
    QCOMPARE(r->tower(tower->id())->layerId(), quint32(MonitorProperties::defaultLayerId));

    // Once put right and saved, it is not done again.
    Doc again(this);
    QVERIFY(roundTrip(reloaded, again));
    QVERIFY(again.monitorProperties()->hasLayer(locked));
    QCOMPARE(again.monitorProperties()->stand(stand->id())->layerId(), locked);

    // With the stand placed too, nothing is left on it and it goes.
    stand->setLayerId(rig);
    Doc emptied(this);
    QVERIFY(roundTrip(doc, emptied, older));
    QVERIFY(!emptied.monitorProperties()->hasLayer(locked));
    QCOMPARE(emptied.monitorProperties()->truss(t1->id())->layerId(), rig);

    // A show that already has own locks keeps a layer named "Locked" as is.
    Doc current(this);
    QVERIFY(roundTrip(doc, current));
    QVERIFY(current.monitorProperties()->hasLayer(locked));
    QVERIFY(current.monitorProperties()->layer(locked).locked);
    QCOMPARE(current.monitorProperties()->truss(t1->id())->layerId(), locked);
    QVERIFY(current.monitorProperties()->platform(deck->id())->locked());
}

void MonitorProperties_Test::goboSwapsAreKeptPerFixtureAndSaved()
{
    Doc doc(this);
    Fixture *a = new Fixture(&doc);
    a->setChannels(4);
    QVERIFY(doc.addFixture(a));
    Fixture *b = new Fixture(&doc);
    b->setChannels(4);
    b->setAddress(10);
    QVERIFY(doc.addFixture(b));
    MonitorProperties *mp = doc.monitorProperties();

    QVERIFY(mp->goboSwap(a->id(), 3, 16).isEmpty());
    mp->setGoboSwap(a->id(), 3, 16, "logo.png");
    mp->setGoboSwap(a->id(), 3, 73, "logo.png");      // its shake
    mp->setGoboSwap(a->id(), 4, 28, "/abs/breakup.svg");
    QCOMPARE(mp->goboSwap(a->id(), 3, 16), QString("logo.png"));
    QCOMPARE(mp->goboSwaps(a->id()).size(), 3);
    QVERIFY(mp->goboSwaps(b->id()).isEmpty());
    QVERIFY(mp->goboSwap(a->id(), 3, 17).isEmpty());   // another slot
    mp->setGoboSwap(a->id(), 3, 73, QString());         // restored
    QCOMPARE(mp->goboSwaps(a->id()).size(), 2);
    mp->setGoboSwap(b->id(), 9, 9, QString());          // nothing to restore
    QVERIFY(mp->goboSwaps(b->id()).isEmpty());

    // Taking it off the plot keeps the glass; it is still the same unit.
    mp->removeFixture(a->id());
    QCOMPARE(mp->goboSwaps(a->id()).size(), 2);

    // Saved and loaded with the workspace.
    QByteArray ws;
    QXmlStreamWriter ww(&ws);
    ww.writeStartDocument();
    QVERIFY(doc.saveXML(&ww));
    ww.writeEndDocument();
    QVERIFY(ws.contains("<GoboSwap"));
    Doc back(this);
    QXmlStreamReader rr(ws);
    while (rr.readNextStartElement() && rr.name() != QStringLiteral("Engine"))
        ;
    QVERIFY(back.loadXML(rr));
    QCOMPARE(back.monitorProperties()->goboSwap(a->id(), 3, 16), QString("logo.png"));
    QCOMPARE(back.monitorProperties()->goboSwap(a->id(), 4, 28), QString("/abs/breakup.svg"));
    QCOMPARE(back.monitorProperties()->goboSwaps(a->id()).size(), 2);

    // Deleting the fixture takes its glass: a reused id starts with none.
    const quint32 aId = a->id();  // deleteFixture() deletes a
    QVERIFY(doc.deleteFixture(aId));
    QVERIFY(mp->goboSwaps(aId).isEmpty());

    // A cleared workspace has none.
    back.monitorProperties()->reset();
    QVERIFY(back.monitorProperties()->goboSwaps(aId).isEmpty());
}

void MonitorProperties_Test::loadedGlassNamesAreKeptAndSaved()
{
    // "the moon in AT-2 3": a name for one unit's slot, with or without a
    // picture, saved beside the picture and read back.
    Doc doc(this);
    Fixture *a = new Fixture(&doc);
    a->setChannels(4);
    QVERIFY(doc.addFixture(a));
    Fixture *b = new Fixture(&doc);
    b->setChannels(4);
    b->setAddress(10);
    QVERIFY(doc.addFixture(b));
    MonitorProperties *mp = doc.monitorProperties();

    mp->setGoboName(a->id(), 0, 30, "  Moon ");          // trimmed
    mp->setGoboSwap(a->id(), 0, 40, "logo.png");
    mp->setGoboName(a->id(), 0, 40, "Our Logo");          // a picture and a name
    QCOMPARE(mp->goboName(a->id(), 0, 30), QString("Moon"));
    QVERIFY(mp->goboSwap(a->id(), 0, 30).isEmpty());      // a name alone: no picture
    QCOMPARE(mp->goboNames(a->id()).size(), 2);
    QVERIFY(mp->goboNames(b->id()).isEmpty());
    QVERIFY(mp->goboName(b->id(), 0, 30).isEmpty());       // only that unit

    QByteArray ws;
    QXmlStreamWriter ww(&ws);
    ww.writeStartDocument();
    QVERIFY(doc.saveXML(&ww));
    ww.writeEndDocument();
    QVERIFY(ws.contains("Name=\"Moon\""));
    Doc back(this);
    QXmlStreamReader rr(ws);
    while (rr.readNextStartElement() && rr.name() != QStringLiteral("Engine"))
        ;
    QVERIFY(back.loadXML(rr));
    MonitorProperties *bp = back.monitorProperties();
    QCOMPARE(bp->goboName(a->id(), 0, 30), QString("Moon"));
    QVERIFY(bp->goboSwap(a->id(), 0, 30).isEmpty());
    QCOMPARE(bp->goboName(a->id(), 0, 40), QString("Our Logo"));
    QCOMPARE(bp->goboSwap(a->id(), 0, 40), QString("logo.png"));

    // An older show's swap (no Name) loads as it did.
    {
        Doc old(this);
        QByteArray x("<Monitor DisplayMode=\"0\"><GoboSwap Fixture=\"0\" Channel=\"0\" Slot=\"10\" Image=\"logo.png\"/></Monitor>");
        QXmlStreamReader r(x);
        r.readNextStartElement();
        QVERIFY(old.monitorProperties()->loadXML(r, &old));
        QCOMPARE(old.monitorProperties()->goboSwap(0, 0, 10), QString("logo.png"));
        QVERIFY(old.monitorProperties()->goboNames(0).isEmpty());
    }

    // An empty name forgets it; deleting the unit takes its names.
    mp->setGoboName(a->id(), 0, 40, QString());
    QCOMPARE(mp->goboNames(a->id()).size(), 1);
    const quint32 aId = a->id();
    QVERIFY(doc.deleteFixture(aId));
    QVERIFY(mp->goboNames(aId).isEmpty());
    bp->reset();
    QVERIFY(bp->goboNames(aId).isEmpty());
}

/* GoboLibrary caches a channel's stand-in slots by its address. A channel
   destroyed and another made at the same address (the allocator hands it
   back: one show's definitions freed, the next show's loaded) must get its
   own answer, not the old one's (ShowReviewShows' FIX-17 came and went with
   the build). Each round frees a gobo channel and makes a rotation channel,
   then the reverse; the pointers often repeat, and whether they do or not
   each must read right. */
void MonitorProperties_Test::aChannelAtAFreedOnesAddressGetsItsOwnStandIns()
{
    auto make = [](bool rotation) {
        QLCChannel *ch = new QLCChannel();
        ch->setName(rotation ? QStringLiteral("Gobo Rotation") : QStringLiteral("Gobo"));
        ch->setGroup(QLCChannel::Gobo);
        ch->addCapability(new QLCCapability(0, 9, QStringLiteral("Open")));
        ch->addCapability(new QLCCapability(10, 19, QStringLiteral("Flower")));
        ch->addCapability(new QLCCapability(20, 29, QStringLiteral("Spots")));
        return ch;
    };
    int same = 0;
    for (int round = 0; round < 8; ++round)
    {
        const bool firstIsRotation = (round % 2) == 1;
        QLCChannel *a = make(firstIsRotation);
        QCOMPARE(GoboLibrary::standInCaps(a).size(), firstIsRotation ? 0 : 2);
        const void *was = a;
        delete a;
        QLCChannel *b = make(!firstIsRotation);
        same += (static_cast<const void *>(b) == was) ? 1 : 0;
        QCOMPARE(GoboLibrary::standInCaps(b).size(), firstIsRotation ? 2 : 0);
        QCOMPARE(GoboLibrary::standInGlass(b).size(), firstIsRotation ? 2 : 0);
        delete b;
    }
    qDebug() << "a channel came back at a freed one's address in" << same << "of 8 rounds";
}

void MonitorProperties_Test::theGoboLibraryImportsAndResolves()
{
    QTemporaryDir home;
    QVERIFY(home.isValid());
    const QString userDir = home.filePath("Gobos");
    GoboLibrary::setUserDirectoryOverride(userDir);

    QVERIFY(GoboLibrary::userDirectory().exists());
    QVERIFY(GoboLibrary::userGobos().isEmpty());
    QVERIFY(GoboLibrary::imageFilters().contains("*.svg"));
    QVERIFY(GoboLibrary::imageFilters().contains("*.png"));

    auto write = [&](const QString &path, const QByteArray &data) {
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(data);
    };
    QDir(home.path()).mkpath("elsewhere");
    const QString logo = home.filePath("elsewhere/logo.png");
    write(logo, "picture one");

    // Imported: copied in under its own name.
    QCOMPARE(GoboLibrary::import(logo), QString("logo.png"));
    QVERIFY(QFile::exists(userDir + "/logo.png"));
    QCOMPARE(GoboLibrary::userGobos(), QStringList() << "logo.png");
    // The same picture again: the same name, no second copy.
    QCOMPARE(GoboLibrary::import(logo), QString("logo.png"));
    QCOMPARE(GoboLibrary::userGobos().size(), 1);
    // A DIFFERENT picture with that name: a free name, the first kept.
    QDir(home.path()).mkpath("other");
    const QString other = home.filePath("other/logo.png");
    write(other, "picture two");
    QCOMPARE(GoboLibrary::import(other), QString("logo-2.png"));
    QFile first(userDir + "/logo.png");
    QVERIFY(first.open(QIODevice::ReadOnly));
    QCOMPARE(first.readAll(), QByteArray("picture one"));
    // Already in the folder: nothing copied.
    QCOMPARE(GoboLibrary::import(userDir + "/logo-2.png"), QString("logo-2.png"));
    QVERIFY(GoboLibrary::import(home.filePath("nope.png")).isEmpty());
    QVERIFY(GoboLibrary::import(home.path()).isEmpty());    // a folder

    // Resolved: a bare name from the folder, an absolute path as it is.
    QCOMPARE(GoboLibrary::resolve("logo.png"), QDir(userDir).absoluteFilePath("logo.png"));
    QCOMPARE(GoboLibrary::resolve(logo), logo);
    QVERIFY(GoboLibrary::resolve("gone.png").isEmpty());
    QVERIFY(GoboLibrary::resolve(home.filePath("gone.png")).isEmpty());
    QVERIFY(GoboLibrary::resolve(QString()).isEmpty());

    GoboLibrary::setUserDirectoryOverride(QString());
}

void MonitorProperties_Test::patternPicturesAreKeptWithTheShow()
{
    QTemporaryDir show, downloads;
    QVERIFY(show.isValid() && downloads.isValid());
    auto writeFile = [](const QString &path, const QByteArray &bytes) {
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(bytes);
    };
    const QString picked = downloads.filePath("stones.jpg");
    writeFile(picked, "stones");

    Doc doc(this);
    MonitorProperties *mp = doc.monitorProperties();
    Truss *t = mp->addTruss();
    t->setSock(true);
    t->setSockPattern(picked);
    Tower *tw = mp->addTower();
    tw->setFaces(true);
    tw->setFacesPattern(picked);

    auto save = [&doc]() {
        QByteArray out;
        QXmlStreamWriter w(&out);
        doc.monitorProperties()->keepPatternsWithShow(&doc);
        doc.monitorProperties()->saveXML(&w, &doc);
        return out;
    };

    // An unsaved show has no folder yet: the picture stays where it is.
    doc.setWorkspacePath(QString());
    QVERIFY(save().contains(picked.toUtf8()));
    QCOMPARE(t->sockPattern(), picked);

    // ...and stays absolute whatever the current directory is (it used to
    // come back relative to it when the picture lay under it).
    const QString cwd = QDir::currentPath();
    QDir::setCurrent(downloads.path());
    const QByteArray unsaved = save();
    QDir::setCurrent(cwd);
    QVERIFY(unsaved.contains(QFileInfo(picked).absoluteFilePath().toUtf8()));
    QCOMPARE(doc.normalizeComponentPath(picked), QFileInfo(picked).absoluteFilePath());

    // Saved into a folder: copied into images/, written relative, used from there.
    doc.setWorkspacePath(show.path());
    QByteArray xml = save();
    const QString copy = QDir(show.path()).absoluteFilePath("images/stones.jpg");
    QVERIFY(QFile::exists(copy));
    QVERIFY(xml.contains("SockPattern=\"images/stones.jpg\""));
    QVERIFY(xml.contains("FacesPattern=\"images/stones.jpg\""));
    QVERIFY(!xml.contains(downloads.path().toUtf8()));
    QCOMPARE(QFileInfo(t->sockPattern()).canonicalFilePath(), QFileInfo(copy).canonicalFilePath());

    // Saving again copies nothing more.
    save();
    QCOMPARE(QDir(show.filePath("images")).entryList(QDir::Files).count(), 1);

    // A different picture of the same name doesn't overwrite it.
    QTemporaryDir other;
    writeFile(other.filePath("stones.jpg"), "other stones");
    t->setSockPattern(other.filePath("stones.jpg"));
    xml = save();
    QVERIFY(xml.contains("SockPattern=\"images/stones-2.jpg\""));
    QVERIFY(xml.contains("FacesPattern=\"images/stones.jpg\""));

    // Loading resolves them against the show's folder.
    MonitorProperties back;
    QXmlStreamReader reader(xml);
    while (reader.readNextStartElement())
        if (reader.name() == QStringLiteral("Monitor"))
            QVERIFY(back.loadXML(reader, &doc));
    QCOMPARE(back.trusses().count(), 1);
    QCOMPARE(QFileInfo(back.trusses().first()->sockPattern()).canonicalFilePath(),
             QFileInfo(show.filePath("images/stones-2.jpg")).canonicalFilePath());

    // Only a picture is copied.
    for (const char *name : { "notes", "notes.txt" })
    {
        writeFile(other.filePath(name), "text");
        t->setSockPattern(other.filePath(name));
        QVERIFY(!save().contains("images/" + QByteArray(name)));
        QVERIFY2(!QFile::exists(show.filePath("images/" + QString::fromLatin1(name))), name);
    }
    // One with no ending is one by what is in it.
    QVERIFY(QImage(2, 2, QImage::Format_RGB32).save(other.filePath("backdrop"), "PNG"));
    t->setSockPattern(other.filePath("backdrop"));
    QVERIFY(save().contains("SockPattern=\"images/backdrop\""));
}

void MonitorProperties_Test::savingTheShowKeepsItsPatternPictures()
{
    QTemporaryDir show, downloads;
    QVERIFY(show.isValid() && downloads.isValid());
    const QString picked = downloads.filePath("velour.jpg");
    {
        QFile f(picked);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("velour");
    }

    Doc doc(this);
    doc.setWorkspacePath(show.path());
    MonitorProperties *mp = doc.monitorProperties();
    Truss *t = mp->addTruss();
    t->setSock(true);
    t->setSockPattern(picked);
    Tower *tw = mp->addTower();
    tw->setFaces(true);
    tw->setFacesPattern(picked);

    const QString copy = QDir(show.path()).absoluteFilePath("images/velour.jpg");

    // An undo snapshot is not a save: nothing is copied, the path is kept.
    const QByteArray snap = mp->snapshot(&doc);
    QVERIFY(!QFile::exists(copy));
    QVERIFY(!QDir(show.path()).exists("images"));
    QCOMPARE(t->sockPattern(), picked);
    QCOMPARE(tw->facesPattern(), picked);
    QVERIFY(!snap.contains("images/velour.jpg"));

    // Saving the show copies the picture beside it and writes it relative.
    QByteArray xml;
    QXmlStreamWriter w(&xml);
    w.writeStartDocument();
    QVERIFY(doc.saveXML(&w));
    w.writeEndDocument();
    QVERIFY(QFile::exists(copy));
    QVERIFY2(xml.contains("SockPattern=\"images/velour.jpg\""), xml.constData());
    QVERIFY2(xml.contains("FacesPattern=\"images/velour.jpg\""), xml.constData());
    QVERIFY(!xml.contains(downloads.path().toUtf8()));
    QCOMPARE(QFileInfo(t->sockPattern()).canonicalFilePath(), QFileInfo(copy).canonicalFilePath());
    QCOMPARE(QFileInfo(tw->facesPattern()).canonicalFilePath(), QFileInfo(copy).canonicalFilePath());
}

void MonitorProperties_Test::aLensSetByHandIsSavedWithTheLight()
{
    MonitorProperties mp;
    mp.setFixturePosition(3, 0, 0, QVector3D(1, 1, 0));
    mp.setFixturePosition(4, 0, 0, QVector3D(2, 1, 0));
    FixtureRigProps zoomed = mp.fixtureRigProps(3);
    zoomed.lensDeg = 26.0f;
    mp.setFixtureRigProps(3, zoomed);
    FixtureRigProps plain = mp.fixtureRigProps(4);
    plain.panZeroDir = 90.0f;                  // a rig entry, but no lens
    mp.setFixtureRigProps(4, plain);

    QByteArray buf;
    QXmlStreamWriter writer(&buf);
    writer.writeStartDocument();
    mp.saveXML(&writer, nullptr);
    writer.writeEndDocument();

    // Exactly one Lens, on the light set by hand.
    const QString xml = QString::fromUtf8(buf);
    QCOMPARE(xml.count(QStringLiteral("Lens=")), 1);
    QRegularExpression rig(QStringLiteral("<FixtureRig [^>]*FID=\"3\"[^>]*>"));
    const QRegularExpressionMatch m = rig.match(xml);
    QVERIFY2(m.hasMatch(), qPrintable(xml));
    QVERIFY2(m.captured(0).contains(QStringLiteral("Lens=\"26.0\"")), qPrintable(m.captured(0)));

    MonitorProperties back;
    QXmlStreamReader reader(buf);
    while (reader.readNextStartElement())
        if (reader.name() == QStringLiteral("Monitor"))
            QVERIFY(back.loadXML(reader, nullptr));
    QCOMPARE(back.fixtureRigProps(3).lensDeg, 26.0f);
    QCOMPARE(back.fixtureRigProps(4).lensDeg, 0.0f);
    QCOMPARE(back.fixtureRigProps(4).panZeroDir, 90.0f);
}

void MonitorProperties_Test::aFixedLightIsAimedByPanAndTilt()
{
    FixtureRigProps rp;
    QVector3D dir;
    QVERIFY(!rp.fixedAimDirection(dir));            // not aimed: as its mount says

    rp.fixedAim = true;
    rp.panZeroDir = 0.0f;                            // downstage
    rp.aimDown = 40.0f;
    QVERIFY(rp.fixedAimDirection(dir));
    QVERIFY(qAbs(dir.x()) < 1e-4f);
    QVERIFY(qAbs(dir.y() - float(qCos(qDegreesToRadians(40.0)))) < 1e-4f);   // toward the house
    QVERIFY(qAbs(dir.z() + float(qSin(qDegreesToRadians(40.0)))) < 1e-4f);   // and down
    rp.panZeroDir = 90.0f;                           // stage right is -X
    rp.aimDown = 0.0f;
    QVERIFY(rp.fixedAimDirection(dir));
    QVERIFY(qAbs(dir.x() + 1.0f) < 1e-4f && qAbs(dir.z()) < 1e-4f);
    rp.aimDown = 90.0f;                              // straight down
    QVERIFY(rp.fixedAimDirection(dir));
    QVERIFY(qAbs(dir.z() + 1.0f) < 1e-4f);

    // Saved and loaded; an unaimed fixture writes nothing new.
    MonitorProperties mp;
    FixtureRigProps aimed;
    aimed.fixedAim = true;
    aimed.panZeroDir = 30.0f;
    aimed.aimDown = 45.0f;
    mp.setFixtureRigProps(1, aimed);
    mp.setFixtureRigProps(2, FixtureRigProps());
    QByteArray out;
    {
        QXmlStreamWriter w(&out);
        QVERIFY(mp.saveXML(&w, nullptr));
    }
    QVERIFY(out.contains("AimDown=\"45.0\""));
    QCOMPARE(out.count("AimDown"), 1);
    MonitorProperties back;
    QXmlStreamReader r(out);
    while (r.readNextStartElement())
        if (r.name() == QStringLiteral("Monitor"))
            QVERIFY(back.loadXML(r, nullptr));
    QVERIFY(back.fixtureRigProps(1).fixedAim);
    QCOMPARE(back.fixtureRigProps(1).aimDown, 45.0f);
    QCOMPARE(back.fixtureRigProps(1).panZeroDir, 30.0f);
    QVERIFY(!back.fixtureRigProps(2).fixedAim);
}

void MonitorProperties_Test::aTiltUpIsUpOnEitherFace()
{
    MonitorProperties mp;
    // A bar running stage left-right on each upright face, then along the
    // stage on a side face, tipped +10: its light goes UP on all of them.
    const FixtureRigProps::Face upright[] = { FixtureRigProps::FaceFront, FixtureRigProps::FaceBack,
                                              FixtureRigProps::FaceStageLeft, FixtureRigProps::FaceStageRight };
    for (FixtureRigProps::Face f : upright)
        for (float angle : { 0.0f, 30.0f, 180.0f })
        {
            FixtureRigProps rp;
            mp.setFixtureFace(rp, f);
            rp.studioAngle = angle;
            rp.studioTilt = 10.0f;
            QVector3D L, N, H;
            RigHeads::frame(rp, L, N, H);
            QVERIFY2(N.z() > 0.1f, qPrintable(QString("face %1 angle %2: N.z %3")
                                               .arg(int(f)).arg(angle).arg(N.z())));
        }
    // A Top face keeps its sense: a bar across the stage tips upstage.
    FixtureRigProps top;
    mp.setFixtureFace(top, FixtureRigProps::FaceTop);
    top.studioTilt = 20.0f;
    QVector3D L, N, H;
    RigHeads::frame(top, L, N, H);
    QVERIFY2(N.y() < -0.3f, qPrintable(QString::number(N.y())));
    QCOMPARE(RigHeads::tiltSign(top), 1.0f);

    // Saved in the file's (old) sense, read back in the new: a Back bar
    // tipped up 10 saves ST="-10.0" and comes back up 10.
    mp.setFixturePosition(10, 0, 0, QVector3D(1, 2, 3));
    FixtureRigProps back;
    mp.setFixtureFace(back, FixtureRigProps::FaceBack);
    back.studioTilt = 10.0f;
    mp.setFixtureRigProps(10, back);
    QByteArray buf;
    {
        QXmlStreamWriter writer(&buf);
        writer.writeStartDocument();
        mp.saveXML(&writer, nullptr);
        writer.writeEndDocument();
    }
    QVERIFY2(buf.contains("ST=\"-10.0\""), buf.constData());
    auto load = [](const QByteArray &xml, MonitorProperties &into) {
        QXmlStreamReader reader(xml);
        while (reader.readNextStartElement())
            if (reader.name() == QStringLiteral("Monitor"))
                return into.loadXML(reader, nullptr);
        return false;
    };
    {
        MonitorProperties mp2;
        QVERIFY(load(buf, mp2));
        QCOMPARE(mp2.fixtureRigProps(10).studioTilt, 10.0f);
    }
    // A show saved before 0.3.1 with ST="10" on the Back: its bar pointed
    // down, and still does -- read as "10 down", not flipped up.
    QByteArray old = buf;
    old.replace("ST=\"-10.0\"", "ST=\"10\"");
    MonitorProperties mp3;
    QVERIFY(load(old, mp3));
    const FixtureRigProps was = mp3.fixtureRigProps(10);
    QCOMPARE(was.studioTilt, -10.0f);
    RigHeads::frame(was, L, N, H);
    QVERIFY2(N.z() < -0.1f, qPrintable(QString::number(N.z())));
}

void MonitorProperties_Test::aFaceAimsAFixedLight()
{
    MonitorProperties mp;
    // Each face aims it out of that side, level; Bottom straight down.
    const struct { FixtureRigProps::Face face; float bearing; float down; } faces[] = {
        { FixtureRigProps::FaceFront, 0.0f, 0.0f },
        { FixtureRigProps::FaceBack, 180.0f, 0.0f },
        { FixtureRigProps::FaceStageLeft, 270.0f, 0.0f },
        { FixtureRigProps::FaceStageRight, 90.0f, 0.0f },
    };
    for (const auto &c : faces)
    {
        FixtureRigProps rp;
        mp.setFixtureFace(rp, c.face);
        RigHeads::aimAtFace(rp);
        QVERIFY(rp.fixedAim);
        QVERIFY2(qAbs(rp.panZeroDir - c.bearing) < 0.05f, qPrintable(QString::number(rp.panZeroDir)));
        QVERIFY2(qAbs(rp.aimDown - c.down) < 0.05f, qPrintable(QString::number(rp.aimDown)));
        QVector3D d;
        QVERIFY(rp.fixedAimDirection(d));
        QCOMPARE(RigHeads::nearestFace(d), int(c.face));
    }
    // A yoke tilt set by hand stays when it is turned to another side.
    FixtureRigProps rp;
    mp.setFixtureFace(rp, FixtureRigProps::FaceBack);
    RigHeads::aimAtFace(rp);
    rp.aimDown = -12.0f;                                  // 12 up
    mp.setFixtureFace(rp, FixtureRigProps::FaceFront);
    RigHeads::aimAtFace(rp);
    QCOMPARE(rp.panZeroDir, 0.0f);
    QCOMPARE(rp.aimDown, -12.0f);
    QVector3D d;
    QVERIFY(rp.fixedAimDirection(d));
    QCOMPARE(RigHeads::nearestFace(d), int(FixtureRigProps::FaceFront));   // 12 up is still Front
    mp.setFixtureFace(rp, FixtureRigProps::FaceBottom);
    RigHeads::aimAtFace(rp);
    QCOMPARE(rp.aimDown, 90.0f);
    rp.aimDown = 45.0f;                                   // in between: no face
    QVERIFY(rp.fixedAimDirection(d));
    QCOMPARE(RigHeads::nearestFace(d), -1);

    // The chord of a stage left-right truss it sits on names its side.
    Truss *t = mp.addTruss();
    t->setOrigin(QVector3D(2.0f, 6.0f, 5.0f));
    t->setDirection(QPointF(1.0, 0.0));
    t->setLength(6.0f);
    t->setWidth(0.3f);
    FixtureRigProps on;
    on.trussId = t->id();
    FixtureRigProps::Face side;
    on.trussCross = 0.0f;
    QVERIFY(!mp.trussSideFace(on, side));                 // the centreline: hung under it
    on.trussCross = -0.15f;
    QVERIFY(mp.trussSideFace(on, side));
    QCOMPARE(side, FixtureRigProps::FaceBack);
    on.trussCross = 0.15f;
    QVERIFY(mp.trussSideFace(on, side));
    QCOMPARE(side, FixtureRigProps::FaceFront);
    // And it agrees with where setFixtureFace() puts it.
    FixtureRigProps put;
    put.trussId = t->id();
    mp.setFixtureFace(put, FixtureRigProps::FaceBack);
    QVERIFY(mp.trussSideFace(put, side));
    QCOMPARE(side, FixtureRigProps::FaceBack);
    on.placement = FixtureRigProps::Inside;
    QVERIFY(!mp.trussSideFace(on, side));
    // A run up and down stage: its chords face stage left and right.
    t->setDirection(QPointF(0.0, 1.0));
    put = FixtureRigProps();
    put.trussId = t->id();
    mp.setFixtureFace(put, FixtureRigProps::FaceStageRight);
    QVERIFY(mp.trussSideFace(put, side));
    QCOMPARE(side, FixtureRigProps::FaceStageRight);
}

void MonitorProperties_Test::anOldBackgroundStaysRelativeToTheShow()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    {
        QFile pic(folder.filePath("Stage Layout.jpg"));
        QVERIFY(pic.open(QIODevice::WriteOnly));
        pic.write("jpg");
    }
    Doc doc(nullptr);
    doc.setWorkspacePath(folder.path());

    const QByteArray old = "<Monitor DisplayMode=\"0\" ShowLabels=\"0\">"
                           "<Background>Stage Layout.jpg</Background></Monitor>";
    MonitorProperties mp;
    QXmlStreamReader reader(old);
    QVERIFY(reader.readNextStartElement());
    QVERIFY(mp.loadXML(reader, &doc));
    QCOMPARE(mp.images().count(), 1);
    QCOMPARE(QFileInfo(mp.images().first().source).absoluteFilePath(),
             QFileInfo(folder.filePath("Stage Layout.jpg")).absoluteFilePath());

    QByteArray buf;
    QXmlStreamWriter writer(&buf);
    mp.saveXML(&writer, &doc);
    QVERIFY2(buf.contains("Source=\"Stage Layout.jpg\""), buf.constData());
    QVERIFY(!buf.contains(folder.path().toUtf8()));
}

/*********************************************************************
 * Free string (anchors)
 *********************************************************************/

namespace
{
StringAnchor anchorAt(float x, float y, float z, int pin = 0, bool rev = false)
{
    StringAnchor a;
    a.x = x; a.y = y; a.z = z; a.pin = pin; a.reverse = rev;
    return a;
}
}

void MonitorProperties_Test::aFreeStringSpreadsItsLedsAlongItsAnchors()
{
    // 50 fairy LEDs on 16 ft (4.877 m): 49 gaps, LED 1 at the first anchor.
    FixtureRigProps rp;
    rp.pixelPath = PixelPath::FreeString;
    rp.wandStripLength = 4.877f;
    const double gap = PixelPath::freeStringSpacing(rp, 50);
    QVERIFY(qAbs(gap - 4.877 / 49.0) < 1e-7);
    QVERIFY(qAbs(PixelPath::freeStringLength(rp, 50) - 4.877) < 1e-6);
    // Unset: LED tape.
    FixtureRigProps tape;
    QCOMPARE(PixelPath::freeStringSpacing(tape, 50), PixelPath::kLedSpacing);

    // An L: 3 m across, then 1.877 m up a pole -- exactly as long as the string.
    const QVector<StringAnchor> el = { anchorAt(0, 0, 1), anchorAt(3, 0, 1), anchorAt(3, 0, 2.877f) };
    QVERIFY(qAbs(PixelPath::anchorLineLength(el) - 4.877) < 1e-5);
    const QVector<QVector3D> leds = PixelPath::freeStringPositions(el, 50, gap);
    QCOMPARE(leds.size(), 50);
    QVERIFY((leds.first() - QVector3D(0, 0, 1)).length() < 1e-4f);
    QVERIFY((leds.last() - QVector3D(3, 0, 2.877f)).length() < 1e-3f);
    for (int i = 1; i < leds.size(); ++i)                    // even along the line
    {
        const double d = double((leds.at(i) - leds.at(i - 1)).length());
        QVERIFY2(d <= gap + 1e-4, qPrintable(QString::number(d)));
    }
    // Heights follow the anchors: flat along the first leg, rising up the pole.
    QVERIFY(qAbs(leds.at(20).z() - 1.0f) < 1e-4f);
    QVERIFY(leds.at(45).z() > 1.5f && qAbs(leds.at(45).x() - 3.0f) < 1e-4f);

    // A string shorter than its anchors stops where it runs out ...
    const QVector<StringAnchor> wide = { anchorAt(0, 0, 0), anchorAt(10, 0, 0) };
    const QVector<QVector3D> shortRun = PixelPath::freeStringPositions(wide, 50, gap);
    QVERIFY(qAbs(shortRun.last().x() - 4.877f) < 1e-3f);
    // ... and one longer runs on straight past the last anchor.
    const QVector<StringAnchor> tight = { anchorAt(0, 0, 0), anchorAt(0, 2, 0) };
    const QVector<QVector3D> longRun = PixelPath::freeStringPositions(tight, 50, gap);
    QVERIFY(qAbs(longRun.last().y() - 4.877f) < 1e-3f && qAbs(longRun.last().x()) < 1e-5f);

    // Through a doc's fixture: positions() lays it on its anchors.
    MonitorProperties mp;
    mp.setFixturePosition(4, 0, 0, QVector3D(500, 500, 0));
    rp.stringAnchors = el;
    mp.setFixtureRigProps(4, rp);
    QCOMPARE(PixelPath::positions(nullptr, &mp, 4, 50), leds);
    QVERIFY(!PixelPath::needsFountain(PixelPath::FreeString));
    QCOMPARE(PixelPath::name(PixelPath::FreeString), QString("Free string (anchors)"));
}

void MonitorProperties_Test::pinnedLedsHoldAFreeStringAtItsAnchors()
{
    // 0 -> 2 m -> 3 m along X; LED 30 tied at the middle anchor.
    QVector<StringAnchor> a = { anchorAt(0, 0, 0), anchorAt(2, 0, 0, 30), anchorAt(3, 0, 0) };
    const double gap = 0.05;
    QVector<QVector3D> leds = PixelPath::freeStringPositions(a, 60, gap);
    QCOMPARE(leds.size(), 60);
    QVERIFY(qAbs(leds.at(0).x()) < 1e-5f);                   // LED 1 at the first
    QVERIFY(qAbs(leds.at(29).x() - 2.0f) < 1e-5f);           // LED 30 at the pin
    QVERIFY(qAbs(leds.at(14).x() - 2.0f * 14 / 29) < 1e-4f); // even between them
    QVERIFY(qAbs(leds.at(59).x() - (2.0f + 30 * 0.05f)) < 1e-4f);   // its gap after the last pin

    // Two pins: the LEDs between them shared out evenly, whatever the gap says.
    a[2].pin = 40;
    leds = PixelPath::freeStringPositions(a, 60, gap);
    QVERIFY(qAbs(leds.at(39).x() - 3.0f) < 1e-5f);
    QVERIFY(qAbs(leds.at(34).x() - 2.5f) < 1e-4f);
    QVERIFY(qAbs(leds.at(59).x() - (3.0f + 20 * 0.05f)) < 1e-4f);   // runs on past the end

    // A first anchor that pins LED 5: LEDs 1 to 4 hang back before it.
    QVector<StringAnchor> b = { anchorAt(1, 0, 0, 5), anchorAt(2, 0, 0) };
    leds = PixelPath::freeStringPositions(b, 10, 0.1);
    QVERIFY(qAbs(leds.at(4).x() - 1.0f) < 1e-5f);
    QVERIFY(qAbs(leds.at(0).x() - 0.6f) < 1e-4f);

    // Pins that go backwards are refused in words, and ignored when laid.
    a[2].pin = 20;
    QVERIFY(PixelPath::checkStringAnchors(a, 60).contains("count up"));
    leds = PixelPath::freeStringPositions(a, 60, gap);
    QVERIFY(qAbs(leds.at(29).x() - 2.0f) < 1e-5f);
    a[2].pin = 70;
    QVERIFY(PixelPath::checkStringAnchors(a, 60).contains("past the last LED (60)"));
    a[2].pin = 0;
    QVERIFY(PixelPath::checkStringAnchors(a, 60).isEmpty());
}

void MonitorProperties_Test::aFreeStringWithoutAnchorsStartsInFrontOfItsFixture()
{
    MonitorProperties mp;
    mp.setFixturePosition(9, 0, 0, QVector3D(2000, 1000, 0));
    FixtureRigProps rp;
    rp.pixelPath = PixelPath::FreeString;
    rp.wandStripLength = 3.0f;
    mp.setFixtureRigProps(9, rp);
    const QVector3D at = mp.fixtureRigPosition(9);
    const QVector<StringAnchor> two = PixelPath::freeStringAnchors(rp, at, 31);
    QCOMPARE(two.size(), 2);
    QVERIFY(two.at(0).y > at.y());                            // in front: downstage
    QVERIFY(qAbs(two.at(0).z - at.z()) < 1e-5f);              // at its own height
    QVERIFY(qAbs(PixelPath::anchorLineLength(two) - 3.0) < 1e-5);
    const QVector<QVector3D> leds = PixelPath::positions(nullptr, &mp, 9, 31);
    QCOMPARE(leds.size(), 31);
    QVERIFY((leds.last() - two.at(1).pos()).length() < 1e-4f);
    // One anchor: from it, a string length on.
    rp.stringAnchors = { anchorAt(5, 5, 1.5f) };
    const QVector<StringAnchor> one = PixelPath::freeStringAnchors(rp, at, 31);
    QCOMPARE(one.size(), 2);
    QCOMPARE(one.at(0), rp.stringAnchors.first());
    QVERIFY(qAbs(one.at(1).z - 1.5f) < 1e-5f && qAbs(one.at(1).x - 8.0f) < 1e-4f);
}

void MonitorProperties_Test::aFreeStringsAnchorsRoundTrip()
{
    const QVector<StringAnchor> a = { anchorAt(1.25f, -0.5f, 2.0f), anchorAt(3.0f, 0.75f, 0.3f, 25, true),
                                      anchorAt(4.5f, 1.0f, 0.0f) };
    QCOMPARE(PixelPath::stringAnchorsFromString(PixelPath::stringAnchorsToString(a)), a);
    // A short or broken entry is skipped; pin and reverse may be left off.
    const QVector<StringAnchor> loose = PixelPath::stringAnchorsFromString("1,2,3;oops;4,5");
    QCOMPARE(loose.size(), 1);
    QCOMPARE(loose.first().pin, 0);
    QVERIFY(!loose.first().reverse);

    MonitorProperties mp;
    FixtureRigProps rp;
    rp.pixelPath = PixelPath::FreeString;
    rp.wandStripLength = 4.877f;
    rp.stringAnchors = a;
    mp.setFixturePosition(7, 0, 0, QVector3D(1, 2, 0));
    mp.setFixtureRigProps(7, rp);
    mp.setFixturePosition(8, 0, 0, QVector3D(1, 2, 0));
    mp.setFixtureRigProps(8, FixtureRigProps());
    QByteArray buf;
    QXmlStreamWriter writer(&buf);
    writer.writeStartDocument();
    mp.saveXML(&writer, nullptr);
    writer.writeEndDocument();
    QCOMPARE(buf.count("StrAnchors="), 1);                   // only the one that has them
    MonitorProperties mp2;
    QXmlStreamReader reader(buf);
    while (reader.readNextStartElement())
        if (reader.name() == QStringLiteral("Monitor"))
            QVERIFY(mp2.loadXML(reader, nullptr));
    const FixtureRigProps r2 = mp2.fixtureRigProps(7);
    QCOMPARE(r2.pixelPath, int(PixelPath::FreeString));
    QCOMPARE(r2.stringAnchors, a);
    QVERIFY(qAbs(r2.wandStripLength - 4.877f) < 1e-4f);
    QVERIFY(mp2.fixtureRigProps(8).stringAnchors.isEmpty());
}

void MonitorProperties_Test::aFreeStringsSpansBecomeSegmentsWithTheirOwnReverse()
{
    // Three anchors 1 m apart, LED 21 pinned at the middle one; the second span reversed.
    const QVector<StringAnchor> a = { anchorAt(0, 0, 0), anchorAt(1, 0, 0, 21, true), anchorAt(2, 0, 0) };
    const QVector<PixelPath::FreeSpan> spans = PixelPath::freeStringSpans(a, 40, 0.05);
    QCOMPARE(spans.size(), 2);
    QCOMPARE(spans.at(0).firstLed, 1);
    QCOMPARE(spans.at(0).lastLed, 20);
    QVERIFY(!spans.at(0).reverse);
    QCOMPARE(spans.at(1).anchor, 1);
    QCOMPARE(spans.at(1).firstLed, 21);
    QCOMPARE(spans.at(1).lastLed, 40);
    QVERIFY(spans.at(1).reverse);

    // No pins: by the even spread. 0.1 m apart over 1 m spans: 10 + the rest.
    const QVector<StringAnchor> even = { anchorAt(0, 0, 0), anchorAt(1, 0, 0), anchorAt(2, 0, 0) };
    const QVector<PixelPath::FreeSpan> e = PixelPath::freeStringSpans(even, 15, 0.1);
    QCOMPARE(e.size(), 2);
    QCOMPARE(e.at(0).lastLed, 10);
    QCOMPARE(e.at(1).firstLed, 11);
    QCOMPARE(e.at(1).lastLed, 15);
    // A string that never reaches a span: that span is left out.
    QCOMPARE(PixelPath::freeStringSpans(even, 5, 0.1).size(), 1);

    // As segments: one a span, each with its own Reverse, and read back the same.
    QVector<SprinkleSpan> segs;
    QVector<bool> rev;
    PixelPath::freeSpansAsSegments(spans, segs, rev);
    QCOMPARE(rev, QVector<bool>({ false, true }));
    QJsonObject req;
    QVERIFY(PixelPath::sprinkleSpansToWled(segs, R"({"seg":[{"id":0,"start":0,"stop":40}]})", 32, 40,
                                           req, nullptr, rev));
    const QJsonArray seg = req.value("seg").toArray();
    QCOMPARE(seg.size(), 2);
    QCOMPARE(seg.at(0).toObject().value("rev").toBool(), false);
    QCOMPARE(seg.at(1).toObject().value("start").toInt(), 20);
    QCOMPARE(seg.at(1).toObject().value("stop").toInt(), 40);
    QCOMPARE(seg.at(1).toObject().value("rev").toBool(), true);
    QVERIFY(PixelPath::wledSegmentsDiffer(segs, QJsonDocument(QJsonObject{ { "seg", seg } }).toJson(), rev).isEmpty());
    // Both the same way: the second now reads back "not reversed".
    const QVector<bool> same = { false, false };
    QCOMPARE(PixelPath::wledSegmentsDiffer(segs, QJsonDocument(QJsonObject{ { "seg", seg } }).toJson(), same),
             QStringList({ "Segment 2 is reversed." }));
}

QTEST_GUILESS_MAIN(MonitorProperties_Test)

/* A hanger is rigging, like a bar: put on a tower truss part way up, its
   bracket is clamped to the tower's face, its arm reaches out, its chain
   drops to a hook -- and a lantern mounted on it hangs from that hook. It
   follows its tower; it is saved; removing the tower takes its hangers with
   it and leaves the lantern where it was, unmounted. On a Tower structure it
   clamps to the tower's side. */
void MonitorProperties_Test::aTrussSockIsSavedWithItsColourAndStretch()
{
    Truss t(4);
    t.setLength(6.0f);
    QVERIFY(!t.hasSock());
    QCOMPARE(t.sockColour(), QColor(Qt::white));
    QCOMPARE(t.sockFrom(), 0.0f);
    QCOMPARE(t.sockTo(), 6.0f);                         // the whole truss
    QVERIFY(!t.sockCovers(1.0f));                       // none: covers nothing

    auto roundTrip = [](const Truss &in, QByteArray *xml) {
        QBuffer buf;
        buf.open(QIODevice::WriteOnly);
        QXmlStreamWriter w(&buf);
        in.saveXML(&w);
        w.writeEndDocument();
        buf.close();
        *xml = buf.data();
        buf.open(QIODevice::ReadOnly);
        QXmlStreamReader r(&buf);
        r.readNextStartElement();
        Truss *out = new Truss(in.id());
        out->loadXML(r);
        return out;
    };
    QByteArray xml;
    delete roundTrip(t, &xml);
    QVERIFY(!xml.contains("Sock"));                     // no sock, nothing said

    t.setSock(true);
    t.setSockColour(QColor("#ff8000"));
    t.setSockRange(1.5f, 4.0f);
    QVERIFY(t.sockCovers(2.0f));
    QVERIFY(!t.sockCovers(1.0f) && !t.sockCovers(5.0f));
    Truss *back = roundTrip(t, &xml);
    QVERIFY(back->hasSock());
    QCOMPARE(back->sockColour(), QColor("#ff8000"));
    QCOMPARE(back->sockFrom(), 1.5f);
    QCOMPARE(back->sockTo(), 4.0f);
    delete back;

    // To its end: it follows the truss when the truss grows.
    t.setSockRange(0.0f, -1.0f);
    back = roundTrip(t, &xml);
    back->setLength(8.0f);
    QCOMPARE(back->sockTo(), 8.0f);
    delete back;

    // Out of range is held to the truss.
    t.setSockRange(2.0f, 20.0f);
    QCOMPARE(t.sockTo(), 6.0f);
}

void MonitorProperties_Test::aTowersFacesAreSavedWithTheirSidesAndPrint()
{
    Tower t(2);
    t.setHeight(2.4f);
    QVERIFY(!t.hasFaces());
    QCOMPARE(t.facesSides(), int(Tower::AllSides));
    QCOMPARE(t.facesTo(), 2.4f);                        // the whole tower

    auto roundTrip = [](const Tower &in, QByteArray *xml) {
        QBuffer buf;
        buf.open(QIODevice::WriteOnly);
        QXmlStreamWriter w(&buf);
        in.saveXML(&w);
        w.writeEndDocument();
        buf.close();
        *xml = buf.data();
        buf.open(QIODevice::ReadOnly);
        QXmlStreamReader r(&buf);
        r.readNextStartElement();
        Tower *out = new Tower(in.id());
        out->loadXML(r);
        return out;
    };
    QByteArray xml;
    delete roundTrip(t, &xml);
    QVERIFY(!xml.contains("Faces"));

    t.setFaces(true);
    t.setFacesSides(Tower::FrontSide | Tower::LeftSide);
    t.setFacesColour(QColor("#101010"));
    t.setFacesRange(0.3f, 2.0f);
    t.setFacesPattern("/shows/art/tower-wrap.png");
    QCOMPARE(t.facesPatternOpacity(), 1.0f);            // the print as it is
    delete roundTrip(t, &xml);
    QVERIFY(!xml.contains("FacesPatternOpacity"));
    t.setFacesPatternOpacity(0.4f);
    Tower *back = roundTrip(t, &xml);
    QCOMPARE(back->facesPatternOpacity(), 0.4f);
    QVERIFY(back->hasFaces());
    QCOMPARE(back->facesSides(), int(Tower::FrontSide | Tower::LeftSide));
    QCOMPARE(back->facesColour(), QColor("#101010"));
    QCOMPARE(back->facesFrom(), 0.3f);
    QCOMPARE(back->facesTo(), 2.0f);
    QCOMPARE(back->facesPattern(), QString("/shows/art/tower-wrap.png"));
    delete back;

    // The sock takes a print too.
    Truss truss(5);
    truss.setLength(3.0f);
    truss.setSock(true);
    truss.setSockPattern("/shows/art/sock.png");
    truss.setSockPatternOpacity(0.25f);
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&buf);
    truss.saveXML(&w);
    w.writeEndDocument();
    buf.close();
    buf.open(QIODevice::ReadOnly);
    QXmlStreamReader r(&buf);
    r.readNextStartElement();
    Truss in(5);
    in.loadXML(r);
    QCOMPARE(in.sockPattern(), QString("/shows/art/sock.png"));
    QCOMPARE(in.sockPatternOpacity(), 0.25f);
    truss.setSockPatternOpacity(3.0f);
    QCOMPARE(truss.sockPatternOpacity(), 1.0f);         // held to 0..1
}

void MonitorProperties_Test::aLanternHangsOnItsHanger()
{
    MonitorProperties mp;
    Truss *tower = mp.addTruss();
    tower->setType(Truss::Vertical);
    tower->setOrigin(QVector3D(2.0f, 1.0f, 0.0f));
    tower->setLength(3.0f);
    tower->setWidth(0.29f);

    Hanger *h = mp.addHanger(Hanger::OnTruss, tower->id());
    h->setAlong(2.5f);
    h->setAngle(90.0f);                                        // stage left, +X
    h->setArm(0.4f);
    h->setDrop(0.6f);
    mp.recomputeHangers();
    QVERIFY(qAbs(h->fastened().x() - (2.0f + 0.145f)) < 1e-4f); // the face, not the axis
    QVERIFY(qAbs(h->fastened().z() - 2.5f) < 1e-4f);
    QVERIFY(qAbs(h->hook().x() - (2.0f + 0.145f + 0.4f)) < 1e-4f);
    QVERIFY(qAbs(h->hook().z() - (2.5f - 0.6f)) < 1e-4f);

    FixtureRigProps rp;
    rp.hangerId = h->id();
    mp.setFixtureRigProps(7, rp);
    QCOMPARE(mp.fixtureRigProps(7).primaryMount(), FixtureRigProps::HangerMount);
    QCOMPARE(mp.fixtureRigPosition(7), h->hook());
    QCOMPARE(mp.fixtureOnHanger(h->id()), quint32(7));

    // Downstage is +Y.
    h->setAngle(0.0f);
    mp.recomputeHangers();
    QVERIFY(qAbs(mp.fixtureRigPosition(7).y() - (1.0f + 0.145f + 0.4f)) < 1e-4f);

    // It follows its tower.
    tower->setOrigin(QVector3D(5.0f, 1.0f, 0.0f));
    mp.recomputeChildTrusses();
    QVERIFY(qAbs(mp.fixtureRigPosition(7).x() - 5.0f) < 1e-4f);

    // Saved and read back, with what hangs on it.
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    QXmlStreamWriter writer(&buf);
    writer.writeStartDocument();
    mp.saveXML(&writer, nullptr);
    writer.writeEndDocument();
    buf.close();
    MonitorProperties mp2;
    buf.open(QIODevice::ReadOnly);
    QXmlStreamReader reader(&buf);
    while (reader.readNextStartElement())
        if (reader.name() == QStringLiteral("Monitor"))
            QVERIFY(mp2.loadXML(reader, nullptr));
    QCOMPARE(mp2.hangers().size(), 1);
    const Hanger *back = mp2.hangers().first();
    QCOMPARE(back->parentKind(), Hanger::OnTruss);
    QCOMPARE(back->arm(), 0.4f);
    QCOMPARE(back->drop(), 0.6f);
    QCOMPARE(mp2.fixtureRigProps(7).hangerId, back->id());
    QVERIFY((mp2.fixtureRigPosition(7) - mp.fixtureRigPosition(7)).length() < 1e-3f);

    // The tower goes: so do its hangers; the lantern stays, unmounted.
    mp.removeTruss(tower->id());
    QVERIFY(mp.hangers().isEmpty());
    QVERIFY(!mp.fixtureRigProps(7).onHanger());

    // On a Tower structure: clamped to its side.
    Tower *tw = mp.addTower();
    tw->setOriginX(1.0f);
    tw->setOriginY(1.0f);
    tw->setWidth(0.4f);
    tw->setDepth(0.4f);
    Hanger *th = mp.addHanger(Hanger::OnTower, tw->id());
    th->setAlong(2.0f);
    th->setAngle(270.0f);                                      // stage right, -X
    mp.recomputeHangers();
    QVERIFY(qAbs(th->fastened().x() - 1.0f) < 1e-4f);          // the tower's stage-right side
    QVERIFY(qAbs(th->fastened().y() - 1.2f) < 1e-4f);
}

void MonitorProperties_Test::aTowerOffsetIsTheHeight()
{
    MonitorProperties mp;

    Truss *tower = mp.addTruss();
    tower->setType(Truss::Vertical);
    tower->setOrigin(QVector3D(1.67f, 1.372f, 0.0f));
    tower->setLength(3.048f);
    tower->setWidth(0.29f);

    Truss *pipe = mp.addTruss();
    pipe->setType(Truss::Horizontal);
    pipe->setOrigin(QVector3D(0.0f, 2.0f, 5.0f));
    pipe->setDirection(QPointF(1.0, 0.0));
    pipe->setLength(6.0f);
    pipe->setWidth(0.29f);

    /* T1-Spot from the show: on top of T-1, attached top-mounted. */
    FixtureRigProps rp;
    rp.trussId = tower->id();
    rp.trussOffset = 3.048f;
    rp.trussMountSide = FixtureRigProps::TopMounted;
    mp.setFixtureRigProps(0, rp);
    QVERIFY2(qAbs(double(mp.fixtureRigPosition(0).z()) - 3.048) < 1e-4,
             qPrintable(QString("a fixture on top of a 3.048 m tower sits at %1 m")
                        .arg(double(mp.fixtureRigPosition(0).z()))));

    // The default side, part way up: the height its properties show.
    rp.trussOffset = 2.654f;
    rp.trussMountSide = FixtureRigProps::UnderHung;
    mp.setFixtureRigProps(1, rp);
    QVERIFY(qAbs(double(mp.fixtureRigPosition(1).z()) - 2.654) < 1e-4);

    // A horizontal run still takes the nudge: top chord above, bottom below.
    rp.trussId = pipe->id();
    rp.trussOffset = 3.0f;
    rp.trussMountSide = FixtureRigProps::TopMounted;
    mp.setFixtureRigProps(2, rp);
    QVERIFY(qAbs(double(mp.fixtureRigPosition(2).z()) - 5.145) < 1e-4);
    rp.trussMountSide = FixtureRigProps::UnderHung;
    mp.setFixtureRigProps(3, rp);
    QVERIFY(qAbs(double(mp.fixtureRigPosition(3).z()) - 4.855) < 1e-4);
}

void MonitorProperties_Test::targetKindsAndAimPoint()
{
    /* A target kind only earns its place if it changes where light is aimed or
       what is drawn. These test the first. */
    QCOMPARE(StageTarget::defaultAimHeight(StageTarget::Kind::None), 0.0f);
    QVERIFY(StageTarget::defaultAimHeight(StageTarget::Kind::Person) > 1.2f);
    QVERIFY(StageTarget::defaultAimHeight(StageTarget::Kind::DrumKit)
            < StageTarget::defaultAimHeight(StageTarget::Kind::Person));

    MonitorProperties mp;
    mp.setAimSubjectHeight(1.4f);

    StagePlatform *deck = mp.addPlatform();
    deck->setOriginX(2.0f); deck->setOriginY(2.0f);
    deck->setWidth(4.0f); deck->setDepth(2.0f); deck->setHeight(0.5f);

    StageTarget *t = mp.addStageTarget();
    t->setPosition(QVector3D(3.0f, 3.0f, 0.0f));        // standing on the deck

    /* A plain target is exactly where it says it is... */
    QCOMPARE(double(mp.targetAimPoint(t).z()), 0.0);

    /* ...unless the caller says this is a follow-spot aim, which is how every
       show built before kinds existed behaves. */
    QVERIFY(qAbs(double(mp.targetAimPoint(t, true).z()) - 1.9) < 0.01);

    /* A target that knows what it is does not need telling. */
    t->setKind(StageTarget::Kind::Person);
    QVERIFY2(qAbs(double(mp.targetAimPoint(t).z()) - 1.9) < 0.01,
             "a Person should be aimed at chest height above what it stands on "
             "without the caller having to ask");

    /* ...and that chest is 80% of the person's own height: the follow-spot
       aim height does not size them ("the target is 5'4 .. I STILL see Z for
       the top of that head at 8.7 feet"). */
    mp.setAimSubjectHeight(1.6f);
    QVERIFY2(qAbs(double(mp.targetAimPoint(t).z()) - 1.9) < 0.01,
             "the follow-spot aim height moved a Person");
    QVERIFY(qAbs(double(mp.targetFigureHeight(t)) - 1.75) < 0.01);
    t->setPersonHeight(1.626f);                                    // 5'4"
    QVERIFY(qAbs(double(mp.targetFigureHeight(t)) - 1.626) < 0.001);
    QVERIFY(qAbs(double(mp.targetAimPoint(t).z()) - (0.5 + 1.626 * 0.8)) < 0.01);
    t->setPersonHeight(-1.0f);
    mp.setAimSubjectHeight(1.4f);

    /* A drum kit is lower than a vocalist -- the whole point of having kinds
       rather than one global height for everything on the stage. */
    t->setKind(StageTarget::Kind::DrumKit);
    const double kit = double(mp.targetAimPoint(t).z());
    t->setKind(StageTarget::Kind::Person);
    QVERIFY2(kit < double(mp.targetAimPoint(t).z()),
             "a drum kit is being aimed at the same height as a person");

    /* And one override beats any kind, which is what stops the kind list
       growing a new entry for every one-off. */
    t->setAimHeightOverride(0.25f);
    QVERIFY(qAbs(double(mp.targetAimPoint(t).z()) - 0.75) < 0.01);
}

void MonitorProperties_Test::targetFollowsWhatItIsBoundTo()
{
    /* A bound target is a RELATIONSHIP, not a coordinate. Steps get moved,
       restacked and re-heighted between load-ins, and a target that remembers
       where the step used to be is worse than no target at all. */
    MonitorProperties mp;

    StagePlatform *deck = mp.addPlatform();
    deck->setOriginX(1.0f); deck->setOriginY(1.0f);
    deck->setWidth(2.0f); deck->setDepth(2.0f); deck->setHeight(0.4f);

    StageTarget *t = mp.addStageTarget();
    t->setPosition(QVector3D(99.0f, 99.0f, 99.0f));     // deliberately nonsense
    t->setKind(StageTarget::Kind::Structure);
    t->setBinding(QStringLiteral("platform"), deck->id());
    QVERIFY(t->isBound());

    QVector3D p = mp.targetAimPoint(t);
    QVERIFY2(qAbs(double(p.x()) - 2.0) < 0.01 && qAbs(double(p.y()) - 2.0) < 0.01,
             "a bound target should sit on the structure, not at its own stored "
             "position");
    QVERIFY(qAbs(double(p.z()) - 0.4) < 0.01);          // the deck's top

    // Move the step: the target goes with it, with no re-binding.
    deck->setOriginX(6.0f);
    deck->setHeight(1.2f);
    p = mp.targetAimPoint(t);
    QVERIFY2(qAbs(double(p.x()) - 7.0) < 0.01,
             "the target did not follow the step when it moved");
    QVERIFY2(qAbs(double(p.z()) - 1.2) < 0.01,
             "the target did not follow the step when its height changed");

    // A binding to something that no longer exists falls back to its own position.
    t->setBinding(QStringLiteral("platform"), 4242);
    p = mp.targetAimPoint(t);
    QVERIFY2(qAbs(double(p.x()) - 99.0) < 0.01,
             "a dangling binding should fall back to the stored position, not "
             "collapse to the origin");
}

void MonitorProperties_Test::targetXmlRoundTrip()
{
    /* Kinds are persisted by NAME. An ordinal can never be reordered or removed
       without silently re-meaning every saved file -- and an unknown name from
       a newer build has to degrade to None rather than becoming whatever now
       sits at that index. */
    QByteArray buf;
    quint32 savedId = 0;
    {
        MonitorProperties mp;
        StageTarget *t = mp.addStageTarget();
        savedId = t->id();
        t->setName("Lead Vocal");
        t->setPosition(QVector3D(1.5f, 2.5f, 0.0f));
        t->setKind(StageTarget::Kind::DrumKit);
        t->setAimHeightOverride(0.85f);
        t->setBinding(QStringLiteral("truss"), 7);
        t->setFootprint(QSizeF(1.6, 1.2));

        QXmlStreamWriter w(&buf);
        w.writeStartDocument();
        t->saveXML(&w);
        w.writeEndDocument();
    }

    MonitorProperties mp2;
    StageTarget *t2 = mp2.addStageTarget();
    QXmlStreamReader r(buf);
    QVERIFY(r.readNextStartElement());
    QVERIFY(t2->loadXML(r));

    QCOMPARE(t2->id(), savedId);
    QCOMPARE(t2->name(), QString("Lead Vocal"));
    QCOMPARE(int(t2->kind()), int(StageTarget::Kind::DrumKit));
    QVERIFY(qAbs(double(t2->aimHeightOverride()) - 0.85) < 0.001);
    QCOMPARE(t2->boundType(), QString("truss"));
    QCOMPARE(t2->boundId(), quint32(7));
    QVERIFY(qAbs(t2->footprint().width() - 1.6) < 0.001);
    QVERIFY(qAbs(t2->footprint().height() - 1.2) < 0.001);

    /* A kind this build has never heard of must not become one it has. */
    QCOMPARE(int(StageTarget::stringToKind("holographic-unicorn")),
             int(StageTarget::Kind::None));
    QCOMPARE(int(StageTarget::stringToKind("PERSON")),
             int(StageTarget::Kind::Person));

    /* And a plain target writes none of this, so an older build sees exactly
       the target it always did. */
    QByteArray plainBuf;
    {
        MonitorProperties mp3;
        StageTarget *p = mp3.addStageTarget();
        p->setPosition(QVector3D(1, 2, 0));
        QXmlStreamWriter w(&plainBuf);
        p->saveXML(&w);
    }
    QVERIFY2(plainBuf.contains("Kind=") == false,
             "a target with no kind is writing Kind= into every show file");
    QVERIFY2(plainBuf.contains("BoundType=") == false,
             "an unbound target is writing a binding into every show file");
}

void MonitorProperties_Test::stepsAreAFlightOfTreads()
{
    // The default: two steps, 8" rise and run, 3' wide, climbing upstage.
    MonitorProperties mp;
    StagePlatform *st = mp.addPlatform();
    st->setOriginX(1.0f);
    st->setOriginY(2.0f);
    st->setSteps(2, 0.2032f, 0.2032f, 0.9144f);
    QVERIFY(st->isSteps());
    QCOMPARE(st->width(), 0.9144f);                 // across stage
    QCOMPARE(st->depth(), 0.4064f);                 // 16"
    QCOMPARE(st->height(), 0.4064f);                // 16"
    QCOMPARE(st->stepWidth(), 0.9144f);

    // +Y is downstage, so the bottom step is the high-Y strip.
    const float x = 1.4f;
    QCOMPARE(st->topAt(x, 2.0f + 0.35f), 0.2032f);  // bottom tread
    QCOMPARE(st->topAt(x, 2.0f + 0.05f), 0.4064f);  // top tread
    QCOMPARE(st->topAt(x, 9.0f), 0.2032f);          // off the downstage edge: the bottom one
    QCOMPARE(mp.platformHeightAt(x, 2.35f), 0.2032f);
    QCOMPARE(mp.platformHeightAt(x, 2.05f), 0.4064f);

    const QList<StagePlatform::Block> b = st->blocks();
    QCOMPARE(b.size(), 2);
    QCOMPARE(b[0].height, 0.2032f);
    QCOMPARE(b[0].y1, 2.4064f);                     // the downstage strip
    QCOMPARE(b[1].height, 0.4064f);
    QCOMPARE(b[1].y0, 2.0f);

    // A plain platform is one block at its own height, everywhere.
    StagePlatform *box = mp.addPlatform();
    box->setHeight(0.5f);
    QCOMPARE(box->blocks().size(), 1);
    QCOMPARE(box->topAt(0.3f, 0.3f), 0.5f);
}

void MonitorProperties_Test::stepsClimbEveryWay()
{
    MonitorProperties mp;
    StagePlatform *st = mp.addPlatform();
    st->setOriginX(0.0f);
    st->setOriginY(0.0f);

    st->setSteps(3, 0.2f, 0.3f, 1.0f, StagePlatform::ClimbDownstage);
    QCOMPARE(st->depth(), 0.9f);
    QCOMPARE(st->topAt(0.5f, 0.1f), 0.2f);         // upstage edge is the bottom
    QCOMPARE(st->topAt(0.5f, 0.8f), 0.6f);

    st->setSteps(3, 0.2f, 0.3f, 1.0f, StagePlatform::ClimbStageLeft);   // toward +X
    QCOMPARE(st->width(), 0.9f);
    QCOMPARE(st->depth(), 1.0f);
    QCOMPARE(st->stepWidth(), 1.0f);
    QCOMPARE(st->topAt(0.1f, 0.5f), 0.2f);
    QCOMPARE(st->topAt(0.8f, 0.5f), 0.6f);

    st->setSteps(3, 0.2f, 0.3f, 1.0f, StagePlatform::ClimbStageRight);
    QCOMPARE(st->topAt(0.8f, 0.5f), 0.2f);
    QCOMPARE(st->topAt(0.1f, 0.5f), 0.6f);
}

void MonitorProperties_Test::stepsRoundTripInXml()
{
    StagePlatform st(4);
    st.setName("House steps");
    st.setSteps(4, 0.18f, 0.28f, 1.2f, StagePlatform::ClimbStageRight);
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&buf);
    st.saveXML(&w);
    buf.close();
    QVERIFY(buf.data().contains("Steps=\"4\""));

    QXmlStreamReader r(buf.data());
    r.readNextStartElement();
    StagePlatform back(0);
    QVERIFY(back.loadXML(r));
    QVERIFY(back.isSteps());
    QCOMPARE(back.stepCount(), 4);
    QCOMPARE(back.stepRise(), 0.18f);
    QCOMPARE(back.stepRun(), 0.28f);
    QCOMPARE(back.stepsClimb(), StagePlatform::ClimbStageRight);
    QCOMPARE(back.width(), st.width());
    QCOMPARE(back.depth(), 1.2f);
    QCOMPARE(back.height(), st.height());

    // A plain platform writes nothing new.
    StagePlatform box(5);
    QBuffer b2;
    b2.open(QIODevice::WriteOnly);
    QXmlStreamWriter w2(&b2);
    box.saveXML(&w2);
    QVERIFY(!b2.data().contains("Step"));
}

/* A Box ("a new prop like step .. called box. that we can put leds on the
   front and it will have a clear top"): a platform that says Prop="Box",
   its top clear. An older build, which does not know the attribute, reads
   it as a plain platform with a clear top -- fails soft, nothing lost. */
void MonitorProperties_Test::aBoxIsSavedAsABoxAndAnOlderBuildReadsAClearPlatform()
{
    StagePlatform box(7);
    box.setName("Box 8");
    box.setWidth(0.6096f);
    box.setDepth(0.6096f);
    box.setHeight(0.4572f);
    box.setFrontCurve(0.2f);
    box.setPropBox(true);
    QVERIFY(box.isPropBox());
    QCOMPARE(box.shape(), StagePlatform::BoxShape);
    QCOMPARE(box.topMaterial(), StagePlatform::ClearTop);
    QCOMPARE(box.frontCurve(), 0.0f);             // a box's front is flat
    box.setRotation(30.0f);

    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&buf);
    box.saveXML(&w);
    buf.close();
    QVERIFY(buf.data().contains("Prop=\"Box\""));
    QVERIFY(buf.data().contains("TopMaterial=\"1\""));

    QXmlStreamReader r(buf.data());
    r.readNextStartElement();
    StagePlatform back(0);
    QVERIFY(back.loadXML(r));
    QVERIFY(back.isPropBox());
    QCOMPARE(back.id(), 7u);
    // The file keeps millimetres (three decimals of a metre).
    QVERIFY(qAbs(back.width() - 0.6096f) < 1e-3f);
    QVERIFY(qAbs(back.height() - 0.4572f) < 1e-3f);
    QCOMPARE(back.rotation(), 30.0f);
    QCOMPARE(back.topMaterial(), StagePlatform::ClearTop);

    // An older build reads every attribute but Prop: a clear-topped platform.
    QByteArray old = buf.data();
    old.replace("Prop=\"Box\"", "");
    QXmlStreamReader r2(old);
    r2.readNextStartElement();
    StagePlatform before(0);
    QVERIFY(before.loadXML(r2));
    QVERIFY(!before.isPropBox());
    QVERIFY(!before.isSteps());
    QCOMPARE(before.topMaterial(), StagePlatform::ClearTop);
    QVERIFY(qAbs(before.width() - 0.6096f) < 1e-3f);

    // Undone, a plain platform writes nothing new.
    back.setPropBox(false);
    QBuffer b2;
    b2.open(QIODevice::WriteOnly);
    QXmlStreamWriter w2(&b2);
    back.saveXML(&w2);
    QVERIFY(!b2.data().contains("Prop"));

    // Through the show's MonitorProperties too.
    MonitorProperties mp;
    StagePlatform *p = mp.addPlatform();
    p->setPropBox(true);
    const quint32 id = p->id();
    QByteArray b3;
    QXmlStreamWriter w3(&b3);
    w3.writeStartDocument();
    mp.saveXML(&w3, nullptr);
    w3.writeEndDocument();
    MonitorProperties mp2;
    QXmlStreamReader r3(b3);
    while (r3.readNextStartElement())
        if (r3.name() == QStringLiteral("Monitor"))
            QVERIFY(mp2.loadXML(r3, nullptr));
    QVERIFY(mp2.platform(id) != nullptr && mp2.platform(id)->isPropBox());
}

/* A WLED string on a Box's front: its LEDs in rows across the face, zigzag,
   LED 1 at the top on the house's left (the box's stage-right end), a hair
   proud of the face; turned and moved with the box, raised with a deck it
   stands on. */
void MonitorProperties_Test::aStringAcrossABoxFrontLiesInRowsAndTurnsWithIt()
{
    MonitorProperties mp;
    StagePlatform *box = mp.addPlatform();
    box->setOriginX(1.0f);
    box->setOriginY(2.0f);
    box->setWidth(0.6f);
    box->setDepth(0.6f);
    box->setHeight(0.4f);
    box->setPropBox(true);
    const quint32 fid = 4;
    mp.setFixturePosition(fid, 0, 0, QVector3D(1300, 2300, 0));
    FixtureRigProps rp;
    rp.deckPlatformId = box->id();
    rp.pixelPath = PixelPath::BoxFront;
    rp.pixelTurns = 2;                        // two rows
    mp.setFixtureRigProps(fid, rp);
    QVERIFY(PixelPath::boxOf(&mp, fid) == box);
    QCOMPARE(PixelPath::name(PixelPath::BoxFront), QString("Across a box's front"));
    QVERIFY(!PixelPath::needsFountain(PixelPath::BoxFront));

    auto closeTo = [](const QVector3D &a, const QVector3D &b) { return (a - b).length() < 1e-4f; };
    QVector<QVector3D> leds = PixelPath::positions(nullptr, &mp, fid, 10);
    QCOMPARE(leds.size(), 10);
    // Row 1 at three quarters up, left to right as the house sees it ...
    QVERIFY(closeTo(leds.at(0), QVector3D(1.06f, 2.605f, 0.3f)));
    QVERIFY(closeTo(leds.at(4), QVector3D(1.54f, 2.605f, 0.3f)));
    // ... row 2 a quarter up, back the other way.
    QVERIFY(closeTo(leds.at(5), QVector3D(1.54f, 2.605f, 0.1f)));
    QVERIFY(closeTo(leds.at(9), QVector3D(1.06f, 2.605f, 0.1f)));
    foreach (const QVector3D &l, leds)
        QVERIFY(qAbs(l.y() - 2.605f) < 1e-4f);    // all on the front face

    // Auto rows: LED tape (2 cm apart) across 0.6 m and back -- 60 LEDs, 2 rows.
    rp.pixelTurns = 0;
    mp.setFixtureRigProps(fid, rp);
    QCOMPARE(PixelPath::boxFrontRows(rp, 60, 0.6), 2);
    QCOMPARE(PixelPath::boxFrontRows(rp, 20, 0.6), 1);   // fits in one run
    QCOMPARE(PixelPath::positions(nullptr, &mp, fid, 60).size(), 60);

    // Turned 90 degrees, its front faces stage right (-X), LED 1 upstage.
    rp.pixelTurns = 2;
    mp.setFixtureRigProps(fid, rp);
    box->setRotation(90.0f);
    leds = PixelPath::positions(nullptr, &mp, fid, 10);
    QVERIFY2(closeTo(leds.at(0), QVector3D(0.995f, 2.06f, 0.3f)),
             qPrintable(QString("%1 %2 %3").arg(leds.at(0).x()).arg(leds.at(0).y()).arg(leds.at(0).z())));
    QVERIFY(closeTo(leds.at(4), QVector3D(0.995f, 2.54f, 0.3f)));
    foreach (const QVector3D &l, leds)
        QVERIFY(qAbs(l.x() - 0.995f) < 1e-4f);

    // Moved, the LEDs go with it.
    box->setRotation(0.0f);
    box->setOriginX(3.0f);
    leds = PixelPath::positions(nullptr, &mp, fid, 10);
    QVERIFY(closeTo(leds.at(0), QVector3D(3.06f, 2.605f, 0.3f)));

    // On a 0.5 m deck, it rises from the deck.
    StagePlatform *deck = mp.addPlatform();
    deck->setOriginX(2.0f);
    deck->setOriginY(1.0f);
    deck->setWidth(4.0f);
    deck->setDepth(4.0f);
    deck->setHeight(0.5f);
    QCOMPARE(mp.platformBaseZ(box->id()), 0.5f);
    leds = PixelPath::positions(nullptr, &mp, fid, 10);
    QVERIFY(closeTo(leds.at(0), QVector3D(3.06f, 2.605f, 0.8f)));

    // Not mounted, but standing in it: still its box. On no box: no LEDs here.
    rp.deckPlatformId = FixtureRigProps::invalidPlatformId();
    mp.setFixtureRigProps(fid, rp);
    mp.setFixturePosition(fid, 0, 0, QVector3D(3300, 2300, 0));
    QVERIFY(PixelPath::boxOf(&mp, fid) == box);
    mp.setFixturePosition(fid, 0, 0, QVector3D(9000, 9000, 0));
    QVERIFY(PixelPath::boxOf(&mp, fid) == nullptr);
    QVERIFY(PixelPath::positions(nullptr, &mp, fid, 10).isEmpty());
    // A plain platform is not a box.
    QVERIFY(!deck->isPropBox());
}

void MonitorProperties_Test::aRoundedFrontCutsTheCorners()
{
    // A 10 m stage, 6 m deep at the middle, its front 1 m further out there.
    StagePlatform st(1);
    st.setOriginX(0.0f);
    st.setOriginY(0.0f);
    st.setWidth(10.0f);
    st.setDepth(6.0f);
    QVERIFY(!st.hasRoundedFront());
    QCOMPARE(st.frontEdgeAt(0.0f), 6.0f);
    st.setFrontCurve(1.0f);
    QVERIFY(st.hasRoundedFront());
    QVERIFY(qAbs(st.frontEdgeAt(5.0f) - 6.0f) < 1e-4f);    // the middle: the full depth
    QVERIFY(qAbs(st.frontEdgeAt(0.0f) - 5.0f) < 1e-4f);    // the corners, cut back
    QVERIFY(qAbs(st.frontEdgeAt(10.0f) - 5.0f) < 1e-4f);
    QVERIFY(st.frontEdgeAt(2.5f) > 5.0f && st.frontEdgeAt(2.5f) < 6.0f);
    QVERIFY(st.containsPoint(5.0f, 5.9f));
    QVERIFY(!st.containsPoint(0.2f, 5.9f));                 // off the cut corner
    QVERIFY(st.containsPoint(0.2f, 4.9f));
    // The outline runs corner to corner round the front.
    const QList<QPointF> fp = st.footprint(10);
    QCOMPARE(fp.size(), 2 + 11);
    QVERIFY(qAbs(fp.at(7).y() - 6.0) < 1e-3);               // the middle of the arc
    // No more than a half circle; steps are square.
    st.setFrontCurve(9.0f);
    QCOMPARE(st.frontCurve(), 5.0f);
    QVERIFY(qAbs(st.frontEdgeAt(0.0f) - 1.0f) < 1e-3f);
    st.setSteps(3, 0.2f, 0.3f, 2.0f);
    QVERIFY(!st.hasRoundedFront());

    // Saved, and only when it has one.
    StagePlatform box(2);
    box.setFrontCurve(0.75f);
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&buf);
    box.saveXML(&w);
    buf.close();
    QXmlStreamReader r(buf.data());
    r.readNextStartElement();
    StagePlatform back(0);
    QVERIFY(back.loadXML(r));
    QCOMPARE(back.frontCurve(), 0.75f);
    StagePlatform square(3);
    QBuffer b2;
    b2.open(QIODevice::WriteOnly);
    QXmlStreamWriter w2(&b2);
    square.saveXML(&w2);
    QVERIFY(!b2.data().contains("FrontCurve"));
}

void MonitorProperties_Test::aPlatformTurnsAboutItsMiddle()
{
    // 4 m wide, 2 m deep, its middle at (5, 3); turned a quarter.
    StagePlatform st(1);
    st.setOriginX(3.0f);
    st.setOriginY(2.0f);
    st.setWidth(4.0f);
    st.setDepth(2.0f);
    QVERIFY(st.containsPoint(6.5f, 3.0f));
    QVERIFY(!st.containsPoint(5.0f, 4.5f));
    st.setRotation(90.0f);
    QVERIFY(st.isRotated());
    QCOMPARE(st.centre(), QPointF(5.0, 3.0));
    // Now 2 m across and 4 m up and down stage.
    QVERIFY(!st.containsPoint(6.5f, 3.0f));
    QVERIFY(st.containsPoint(5.0f, 4.5f));
    const QList<QPointF> fp = st.footprint();
    QCOMPARE(fp.size(), 4);
    // Its upstage-left corner (3, 2) goes round to (6, 1).
    QVERIFY(qAbs(fp.at(0).x() - 6.0) < 1e-4 && qAbs(fp.at(0).y() - 1.0) < 1e-4);
    // Local and world go back and forth.
    const QPointF w(6.2, 4.1);
    QVERIFY(QLineF(st.toWorld(st.toLocal(w)), w).length() < 1e-9);
    // Kept between -180 and 180; saved, and only when turned.
    st.setRotation(270.0f);
    QCOMPARE(st.rotation(), -90.0f);
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    QXmlStreamWriter wr(&buf);
    st.saveXML(&wr);
    buf.close();
    QXmlStreamReader r(buf.data());
    r.readNextStartElement();
    StagePlatform back(0);
    QVERIFY(back.loadXML(r));
    QCOMPARE(back.rotation(), -90.0f);

    // Steps turned: the tread under a point is found in the flight's own axes.
    StagePlatform steps(2);
    steps.setOriginX(0.0f);
    steps.setOriginY(0.0f);
    steps.setSteps(2, 0.2f, 0.5f, 1.0f, StagePlatform::ClimbUpstage);   // 1 m x 1 m
    const float lowAt = steps.topAt(0.5f, 0.9f);                      // downstage: bottom step
    QCOMPARE(lowAt, 0.2f);
    steps.setRotation(180.0f);                                         // now it climbs downstage
    QCOMPARE(steps.topAt(0.5f, 0.9f), 0.4f);
}

void MonitorProperties_Test::whatIsOnAPlatformOrTowerTurnsWithIt()
{
    Doc doc(this);
    MonitorProperties *props = doc.monitorProperties();
    StagePlatform *pl = props->addPlatform();
    pl->setOriginX(0.0f);
    pl->setOriginY(0.0f);
    pl->setWidth(2.0f);
    pl->setDepth(2.0f);
    pl->setHeight(0.5f);

    // On its front face, at its middle; and standing on its deck, off-centre.
    Fixture *face = new Fixture(&doc);
    face->setChannels(1);
    QVERIFY(doc.addFixture(face));
    FixtureRigProps rf;
    rf.riserPlatformId = pl->id();
    rf.riserFace = FixtureRigProps::RiserFront;
    rf.riserU = 1.0f;
    rf.riserV = 0.25f;
    props->setFixtureRigProps(face->id(), rf);
    QVERIFY(qAbs(props->fixtureRigPosition(face->id()).y() - 2.0f) < 1e-4f);

    Fixture *deck = new Fixture(&doc);
    deck->setChannels(1);
    deck->setAddress(10);
    QVERIFY(doc.addFixture(deck));
    props->setFixturePosition(deck->id(), 0, 0, QVector3D(1500.0f, 1000.0f, 0.0f));
    FixtureRigProps rd;
    rd.deckPlatformId = pl->id();
    props->setFixtureRigProps(deck->id(), rd);

    props->turnPlatform(pl->id(), 90.0f);
    // The front face now looks stage right: (1, 2) went round the middle (1, 1) to (0, 1).
    const QVector3D f = props->fixtureRigPosition(face->id());
    QVERIFY2(qAbs(f.x() - 0.0f) < 1e-4f && qAbs(f.y() - 1.0f) < 1e-4f,
             qPrintable(QString("%1, %2").arg(f.x()).arg(f.y())));
    QCOMPARE(props->fixtureRigProps(face->id()).studioYaw, 90.0f);
    QCOMPARE(props->fixtureRigProps(face->id()).panZeroDir, 90.0f);
    // The deck one: (1.5, 1) round to (1, 1.5), still on top.
    const QVector3D d = props->fixtureRigPosition(deck->id());
    QVERIFY2(qAbs(d.x() - 1.0f) < 1e-3f && qAbs(d.y() - 1.5f) < 1e-3f && qAbs(d.z() - 0.5f) < 1e-3f,
             qPrintable(QString("%1, %2, %3").arg(d.x()).arg(d.y()).arg(d.z())));

    // Its facing: a front-face fixture's depth looks upstage (+Y); turned a
    // quarter, toward stage right (-X).
    QVector3D L, N, H;
    RigHeads::frame(props->fixtureRigProps(face->id()), L, N, H);
    QVERIFY2(qAbs(N.x() + 1.0f) < 1e-4f && qAbs(N.y()) < 1e-4f,
             qPrintable(QString("%1, %2, %3").arg(N.x()).arg(N.y()).arg(N.z())));
    QVERIFY(qAbs(RigHeads::axis(props->fixtureRigProps(face->id())).y() - 1.0f) < 1e-4f);

    // A tower: its shelf fixture goes round, and a hanger on its side with it.
    Tower *tw = props->addTower();
    tw->setOriginX(10.0f);
    tw->setOriginY(10.0f);
    tw->setWidth(0.4f);
    tw->setDepth(0.4f);
    tw->addShelf(1.0f);
    Fixture *shelf = new Fixture(&doc);
    shelf->setChannels(1);
    shelf->setAddress(20);
    QVERIFY(doc.addFixture(shelf));
    FixtureRigProps rs;
    rs.towerId = tw->id();
    rs.towerShelf = 0;
    rs.towerU = 0.4f;           // its stage-left edge, middle depth
    rs.towerV = 0.2f;
    props->setFixtureRigProps(shelf->id(), rs);
    Hanger *h = props->addHanger(Hanger::OnTower, tw->id());
    h->setAngle(90.0f);         // out of its stage-left side
    props->turnTower(tw->id(), 90.0f);
    const QVector3D sp = props->fixtureRigPosition(shelf->id());
    QVERIFY2(qAbs(sp.x() - 10.2f) < 1e-4f && qAbs(sp.y() - 10.4f) < 1e-4f,
             qPrintable(QString("%1, %2").arg(sp.x()).arg(sp.y())));
    QCOMPARE(props->fixtureRigProps(shelf->id()).studioYaw, 90.0f);
    QCOMPARE(h->angle(), 0.0f);                       // now out of its downstage side

    // Saved with the fixture.
    QByteArray ws;
    QXmlStreamWriter ww(&ws);
    ww.writeStartDocument();
    QVERIFY(doc.saveXML(&ww));
    ww.writeEndDocument();
    Doc other(this);
    QXmlStreamReader rr(ws);
    while (rr.readNextStartElement() && rr.name() != QStringLiteral("Engine"))
        ;
    QVERIFY(other.loadXML(rr));
    QCOMPARE(other.monitorProperties()->fixtureRigProps(face->id()).studioYaw, 90.0f);
    QCOMPARE(other.monitorProperties()->platform(pl->id())->rotation(), 90.0f);
    QCOMPARE(other.monitorProperties()->tower(tw->id())->rotation(), 90.0f);
}

void MonitorProperties_Test::aFixtureOnStepsStandsOnItsTread()
{
    MonitorProperties mp;
    StagePlatform *st = mp.addPlatform();
    st->setSteps(2, 0.2032f, 0.2032f, 0.9144f);     // y 0..0.4064, bottom tread downstage

    // Standing on the bottom tread (y = 0.3 m, in mm on the plot).
    mp.setFixturePosition(7, 0, 0, QVector3D(400.0f, 300.0f, 0.0f));
    FixtureRigProps rp;
    rp.deckPlatformId = st->id();
    mp.setFixtureRigProps(7, rp);
    QCOMPARE(mp.fixtureRigPosition(7).z(), 0.2032f);

    // On the top one.
    mp.setFixturePosition(7, 0, 0, QVector3D(400.0f, 100.0f, 0.0f));
    QCOMPARE(mp.fixtureRigPosition(7).z(), 0.4064f);
}

void MonitorProperties_Test::aFixtureFacesEachOfSixWays()
{
    MonitorProperties mp;
    const FixtureRigProps::Face all[6] = {
        FixtureRigProps::FaceTop, FixtureRigProps::FaceBottom, FixtureRigProps::FaceFront,
        FixtureRigProps::FaceBack, FixtureRigProps::FaceStageLeft, FixtureRigProps::FaceStageRight };
    const int plane[6] = { 0, 0, 1, 1, 2, 2 };
    for (int i = 0; i < 6; ++i)
    {
        FixtureRigProps rp;
        mp.setFixtureFace(rp, all[i]);
        QCOMPARE(rp.studioMount, plane[i]);
        QCOMPARE(rp.studioFlip, (i % 2) == 1);
        QCOMPARE(rp.face(), all[i]);
        QVERIFY(rp.studioFaceChosen);
    }
    // The default is Front, facing downstage, and not a choice.
    FixtureRigProps def;
    QCOMPARE(def.face(), FixtureRigProps::FaceFront);
    QVERIFY(!def.studioFaceChosen);
}

void MonitorProperties_Test::aFaceOnATrussIsThatSideOfIt()
{
    MonitorProperties mp;
    Truss *tower = mp.addTruss();
    tower->setType(Truss::Vertical);
    tower->setOrigin(QVector3D(2.0f, 3.0f, 0.0f));
    tower->setLength(3.0f);
    tower->setWidth(0.3f);
    mp.setFixturePosition(1, 0, 0, QVector3D(0, 0, 0));
    FixtureRigProps rp;
    rp.trussId = tower->id();
    rp.trussOffset = 1.5f;

    // On the back of a tower: its upstage side (+Y is downstage).
    mp.setFixtureFace(rp, FixtureRigProps::FaceBack);
    QCOMPARE(rp.trussCrossY, -0.15f);
    mp.setFixtureRigProps(1, rp);
    QVERIFY(mp.fixtureRigPosition(1).y() < 3.0f);
    mp.setFixtureFace(rp, FixtureRigProps::FaceStageRight);
    QCOMPARE(rp.trussCross, -0.15f);                // stage right is -X
    QCOMPARE(rp.trussCrossY, -0.15f);               // the other axis is left alone

    // A horizontal run across stage: Front/Back are its downstage/upstage
    // chords, Top/Bottom on and under it; it has no stage-left chord.
    Truss *pipe = mp.addTruss();
    pipe->setType(Truss::Horizontal);
    pipe->setOrigin(QVector3D(0.0f, 5.0f, 4.0f));
    pipe->setDirection(QPointF(1.0, 0.0));
    pipe->setLength(6.0f);
    pipe->setWidth(0.3f);
    FixtureRigProps h;
    h.trussId = pipe->id();
    mp.setFixtureFace(h, FixtureRigProps::FaceFront);
    QCOMPARE(h.trussCross, 0.15f);
    QCOMPARE(h.trussMountSide, int(FixtureRigProps::Centered));
    mp.setFixtureFace(h, FixtureRigProps::FaceBack);
    QCOMPARE(h.trussCross, -0.15f);
    mp.setFixtureFace(h, FixtureRigProps::FaceTop);
    QCOMPARE(h.trussMountSide, int(FixtureRigProps::TopMounted));
    QCOMPARE(h.trussCross, 0.0f);
    mp.setFixtureFace(h, FixtureRigProps::FaceStageLeft);
    QCOMPARE(h.trussCross, 0.0f);                   // unchanged: no such chord
    QCOMPARE(h.face(), FixtureRigProps::FaceStageLeft);

    // Inside a truss it only turns.
    FixtureRigProps in;
    in.trussId = tower->id();
    in.placement = FixtureRigProps::Inside;
    mp.setFixtureFace(in, FixtureRigProps::FaceBack);
    QCOMPARE(in.trussCrossY, 0.0f);
    QCOMPARE(in.face(), FixtureRigProps::FaceBack);
}

void MonitorProperties_Test::aChosenFaceSurvivesSaveAndRepair()
{
    MonitorProperties mp;
    Truss *pipe = mp.addTruss();
    pipe->setType(Truss::Horizontal);
    pipe->setDirection(QPointF(1.0, 0.0));
    pipe->setLength(6.0f);
    mp.setFixturePosition(1, 0, 0, QVector3D(0, 0, 0));
    mp.setFixturePosition(2, 0, 0, QVector3D(0, 0, 0));
    FixtureRigProps back;
    back.trussId = pipe->id();
    mp.setFixtureFace(back, FixtureRigProps::FaceBack);
    mp.setFixtureRigProps(1, back);
    FixtureRigProps front;
    front.trussId = pipe->id();
    mp.setFixtureFace(front, FixtureRigProps::FaceFront);
    mp.setFixtureRigProps(2, front);

    QByteArray buf;
    QXmlStreamWriter writer(&buf);
    writer.writeStartDocument();
    mp.saveXML(&writer, nullptr);
    writer.writeEndDocument();
    QVERIFY(buf.contains("SF=\"1\""));

    MonitorProperties mp2;
    QXmlStreamReader reader(buf);
    while (reader.readNextStartElement())
        if (reader.name() == QStringLiteral("Monitor"))
            QVERIFY(mp2.loadXML(reader, nullptr));
    // The load-time repair moves a STRAY default Front on a horizontal truss
    // to Top. A chosen Front or Back stays.
    mp2.repairMountPlanes();
    QCOMPARE(mp2.fixtureRigProps(1).face(), FixtureRigProps::FaceBack);
    QCOMPARE(mp2.fixtureRigProps(2).face(), FixtureRigProps::FaceFront);

    FixtureRigProps stray;
    stray.trussId = pipe->id();
    mp2.repairMountPlane(stray);
    QCOMPARE(stray.studioMount, 0);
}

/* An XL-450 as its 165-channel mode is defined: 45 RGB heads, then 30 white
   ones, on a declared 15 x 5 grid. */
static QLCFixtureDef *xl450(QLCFixtureMode **modeOut)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Warmdance");
    def->setModel("XL-450");
    def->setType(QLCFixtureDef::LEDBarPixels);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("165ch");
    auto add = [&](const QString &name, QLCChannel::Preset preset) {
        QLCChannel *ch = new QLCChannel();
        ch->setName(name);
        ch->setPreset(preset);
        def->addChannel(ch);
        mode->insertChannel(ch, mode->channels().size());
        return quint32(mode->channels().size() - 1);
    };
    for (int i = 0; i < 45; ++i)
    {
        QLCFixtureHead h;
        h.addChannel(add(QString("Red %1").arg(i + 1), QLCChannel::IntensityRed));
        h.addChannel(add(QString("Green %1").arg(i + 1), QLCChannel::IntensityGreen));
        h.addChannel(add(QString("Blue %1").arg(i + 1), QLCChannel::IntensityBlue));
        mode->insertHead(-1, h);
    }
    for (int i = 0; i < 30; ++i)
    {
        QLCFixtureHead h;
        h.addChannel(add(QString("White %1").arg(i + 1), QLCChannel::IntensityWhite));
        mode->insertHead(-1, h);
    }
    QLCPhysical ph;
    ph.setLayoutSize(QSize(15, 5));
    ph.setWidth(401); ph.setHeight(180); ph.setDepth(100);
    mode->setPhysical(ph);
    def->addMode(mode);
    *modeOut = mode;
    return def;
}

void MonitorProperties_Test::headKindsAreReadFromTheChannels()
{
    QLCFixtureMode *mode = nullptr;
    QLCFixtureDef *def = xl450(&mode);
    Fixture fx(this);
    fx.setFixtureDefinition(def, mode);
    QCOMPARE(HeadKinds::kindOf(mode, 0), QString("RGB"));
    QCOMPARE(HeadKinds::kindOf(mode, 44), QString("RGB"));
    QCOMPARE(HeadKinds::kindOf(mode, 45), QString("W"));
    QCOMPARE(HeadKinds::kindsOf(&fx), QStringList({ "RGB", "W" }));
    QVERIFY(HeadKinds::isMixed(&fx));
    QCOMPARE(HeadLayout::keyFor(&fx), QString("Warmdance|XL-450|165ch"));
    fx.setFixtureDefinition(nullptr, nullptr);
    delete def;
}

void MonitorProperties_Test::aRowPatternMapsEachKindToItsRows()
{
    QLCFixtureMode *mode = nullptr;
    QLCFixtureDef *def = xl450(&mode);
    Fixture fx(this);
    fx.setFixtureDefinition(def, mode);

    // What everything assumed: head order, row by row -- RGB in rows 0-2.
    const HeadLayout order = HeadLayout::headOrder(&fx);
    QCOMPARE(order.size, QSize(15, 5));
    QCOMPARE(order.cellOf(45), QPoint(0, 3));
    QCOMPARE(order.rowKinds(&fx), QStringList({ "RGB", "RGB", "RGB", "W", "W" }));

    // As built.
    const HeadLayout built = HeadLayout::fromRowPattern(&fx, { "RGB", "W", "RGB", "W", "RGB" });
    QVERIFY(built.isValid());
    QCOMPARE(built.cellOf(0), QPoint(0, 0));        // RGB 1
    QCOMPARE(built.cellOf(14), QPoint(14, 0));
    QCOMPARE(built.cellOf(15), QPoint(0, 2));       // RGB 16 starts the 2nd RGB row
    QCOMPARE(built.cellOf(30), QPoint(0, 4));
    QCOMPARE(built.cellOf(45), QPoint(0, 1));       // W 1
    QCOMPARE(built.cellOf(60), QPoint(0, 3));       // W 16
    QCOMPARE(built.rowKinds(&fx), QStringList({ "RGB", "W", "RGB", "W", "RGB" }));

    // Rows that cannot hold the heads there are: refused, not guessed.
    QVERIFY(!HeadLayout::fromRowPattern(&fx, { "RGB", "RGB", "RGB", "RGB", "W" }).isValid());
    fx.setFixtureDefinition(nullptr, nullptr);
    delete def;
}

void MonitorProperties_Test::anLedMapLivesInTheLibraryAndTheShow()
{
    QTemporaryDir lib;
    HeadLayoutLibrary::setUserDirectoryOverride(lib.path());
    QLCFixtureMode *mode = nullptr;
    QLCFixtureDef *def = xl450(&mode);
    Fixture fx(this);
    fx.setFixtureDefinition(def, mode);
    const HeadLayout built = HeadLayout::fromRowPattern(&fx, { "RGB", "W", "RGB", "W", "RGB" });

    MonitorProperties mp;
    QVERIFY(!mp.hasHeadLayout(&fx));
    QCOMPARE(mp.headLayoutFor(&fx), HeadLayout::headOrder(&fx));   // nothing known: head order

    // In the library: every show sees it.
    QVERIFY(HeadLayoutLibrary::save(built));
    QCOMPARE(HeadLayoutLibrary::load(built.key), built);
    QVERIFY(mp.hasHeadLayout(&fx));
    QCOMPARE(mp.headLayoutFor(&fx), built);

    // A show's own copy wins, and travels with the file.
    HeadLayout mine = built;
    mine.cells[0] = QPoint(1, 0);
    mine.cells[1] = QPoint(0, 0);
    mp.setHeadLayout(mine);
    QCOMPARE(mp.headLayoutFor(&fx), mine);
    QByteArray buf;
    QXmlStreamWriter writer(&buf);
    writer.writeStartDocument();
    mp.saveXML(&writer, nullptr);
    writer.writeEndDocument();
    MonitorProperties mp2;
    QXmlStreamReader reader(buf);
    while (reader.readNextStartElement())
        if (reader.name() == QStringLiteral("Monitor"))
            QVERIFY(mp2.loadXML(reader, nullptr));
    QCOMPARE(mp2.headLayoutFor(&fx), mine);

    HeadLayoutLibrary::setUserDirectoryOverride(QString());
    fx.setFixtureDefinition(nullptr, nullptr);
    delete def;
}

void MonitorProperties_Test::anLedMapReadWhileItIsSetIsWhole()
{
    QTemporaryDir lib;
    HeadLayoutLibrary::setUserDirectoryOverride(lib.path());   // no library copy
    QLCFixtureMode *mode = nullptr;
    QLCFixtureDef *def = xl450(&mode);
    Fixture fx(this);
    fx.setFixtureDefinition(def, mode);

    const HeadLayout rows = HeadLayout::fromRowPattern(&fx, { "RGB", "W", "RGB", "W", "RGB" });
    QVERIFY(rows.isValid());
    HeadLayout swapped = rows;
    std::swap(swapped.cells[0], swapped.cells[1]);
    const HeadLayout order = HeadLayout::headOrder(&fx);

    MonitorProperties mp;
    std::atomic<bool> stop(false);
    std::atomic<int> reads(0), torn(0);
    std::thread dmx([&]() {                  // the matrix effect's tick
        while (!stop.load())
        {
            const HeadLayout got = mp.headLayoutFor(&fx);
            if (!(got == rows || got == swapped || got == order))
                torn.fetch_add(1);
            reads.fetch_add(1);
        }
    });
    QElapsedTimer clock;
    clock.start();
    int sets = 0;
    // The editor, and File > New, for as long as the reader is reading.
    while ((reads.load() < 20000 || sets < 3000) && clock.elapsed() < 10000)
    {
        mp.setHeadLayout(sets % 2 ? rows : swapped);
        if (sets % 7 == 0)
            mp.reset();
        ++sets;
    }
    stop.store(true);
    dmx.join();
    QVERIFY2(reads.load() >= 20000, qPrintable(QString::number(reads.load())));
    QCOMPARE(torn.load(), 0);

    HeadLayoutLibrary::setUserDirectoryOverride(QString());
    fx.setFixtureDefinition(nullptr, nullptr);
    delete def;
}

void MonitorProperties_Test::aSnapshotPutsTheRigBack()
{
    MonitorProperties mp;
    mp.setGridUnits(MonitorProperties::Feet);
    Truss *pipe = mp.addTruss();
    pipe->setLength(6.0f);
    pipe->setOrigin(QVector3D(1.0f, 2.0f, 4.0f));
    StageTarget *target = mp.addStageTarget();
    target->setName("DSC");
    const quint32 targetId = target->id();
    mp.setFixturePosition(1, 0, 0, QVector3D(1000, 2000, 3));
    FixtureRigProps rp;
    rp.trussId = pipe->id();
    mp.setFixtureRigProps(1, rp);

    const QByteArray before = mp.snapshot(nullptr);
    QVERIFY(!before.isEmpty());

    // A run of edits: the pipe moved, the target deleted, a tower added,
    // the fixture moved and taken off the pipe.
    pipe->setOrigin(QVector3D(5.0f, 5.0f, 5.0f));
    mp.removeStageTarget(targetId);
    mp.addTower();
    mp.setFixturePosition(1, 0, 0, QVector3D(0, 0, 0));
    mp.setFixtureRigProps(1, FixtureRigProps());
    QVERIFY(mp.snapshot(nullptr) != before);

    QSignalSpy targets(&mp, &MonitorProperties::stageTargetsChanged);
    QSignalSpy rig(&mp, &MonitorProperties::rigPropsChanged);
    QVERIFY(mp.restoreSnapshot(before, nullptr));
    // As it was -- as loading a saved show has it (a load writes a
    // default mount out in full), and a second restore changes nothing.
    const QByteArray restored = mp.snapshot(nullptr);
    QVERIFY(mp.restoreSnapshot(restored, nullptr));
    QCOMPARE(mp.snapshot(nullptr), restored);
    QCOMPARE(mp.truss(rp.trussId)->origin(), QVector3D(1.0f, 2.0f, 4.0f));
    QCOMPARE(mp.fixtureItem(1, 0, 0).m_position, QVector3D(1000, 2000, 3));
    QCOMPARE(mp.towers().count(), 0);
    QVERIFY(mp.stageTarget(targetId) != nullptr);
    QCOMPARE(mp.stageTarget(targetId)->name(), QString("DSC"));
    QCOMPARE(mp.fixtureRigProps(1).trussId, rp.trussId);
    QCOMPARE(mp.gridUnits(), MonitorProperties::Feet);
    QVERIFY(targets.count() >= 1);
    QVERIFY(rig.count() >= 1);

    // The pipe object the edits held is retired, not freed: still readable.
    QCOMPARE(pipe->length(), 6.0f);
    QVERIFY(mp.truss(rp.trussId) != pipe);               // a fresh one stands in

    // What the snapshot has just as it is stays the same object -- an
    // editor still open around a cancelled one keeps editing the real thing.
    Truss *kept = mp.truss(rp.trussId);
    StageTarget *changed = mp.stageTarget(targetId);
    const QByteArray now = mp.snapshot(nullptr);
    changed->setName("Moved");
    QVERIFY(mp.restoreSnapshot(now, nullptr));
    QCOMPARE(mp.truss(rp.trussId), kept);
    QVERIFY(mp.stageTarget(targetId) != changed);
    QCOMPARE(mp.stageTarget(targetId)->name(), QString("DSC"));
}

void MonitorProperties_Test::aPersonIsAsTallAsTheirHeight()
{
    MonitorProperties mp;
    mp.setAimSubjectHeight(1.524f);                     // 5'0"
    StagePlatform *riser = mp.addPlatform();
    riser->setOriginX(0.0f); riser->setOriginY(0.0f);
    riser->setWidth(2.438f); riser->setDepth(1.219f); riser->setHeight(0.610f);   // 2'
    StageTarget *t = mp.addStageTarget();
    t->setKind(StageTarget::Kind::Person);
    t->setX(1.0f); t->setY(0.5f); t->setZ(0.610f);

    // No height given: a usual one (5'9"), aimed at its chest -- the follow-
    // spot aim height (5'0" here) never sizes a person.
    QCOMPARE(mp.targetFigureHeight(t), 1.75f);
    QVERIFY(qAbs(mp.targetAimHeight(t, true) - 1.4f) < 0.001f);

    // 5'4": drawn 5'4", aimed at the chest, the deck under them.
    t->setPersonHeight(1.626f);
    QCOMPARE(mp.targetFigureHeight(t), 1.626f);
    QVERIFY(qAbs(mp.targetAimHeight(t, true) - 1.626f * 0.8f) < 0.001f);
    const QVector3D aim = mp.targetAimPoint(t, true);
    QVERIFY(qAbs(aim.z() - (0.610f + 1.626f * 0.8f)) < 0.001f);
    // Head 2' + 5'4" = 7'4"; a 10' truss tops out 2'8" above it.
    QVERIFY(qAbs(3.048f - (0.610f + mp.targetFigureHeight(t)) - 0.812f) < 0.01f);

    // An aim override still wins the aim, not the height.
    t->setAimHeightOverride(1.0f);
    QCOMPARE(mp.targetAimHeight(t, true), 1.0f);
    QCOMPARE(mp.targetFigureHeight(t), 1.626f);

    // Saved and read back.
    QByteArray buf;
    QXmlStreamWriter w(&buf);
    t->saveXML(&w);
    QVERIFY(buf.contains("PersonHeight=\"1.626\""));
    StageTarget back(t->id());
    QXmlStreamReader r(buf);
    r.readNextStartElement();
    QVERIFY(back.loadXML(r));
    QCOMPARE(back.personHeight(), 1.626f);
}

static QByteArray autoLooksSaved(const MonitorProperties &mp)
{
    QByteArray buf;
    QXmlStreamWriter writer(&buf);
    writer.writeStartDocument();
    mp.saveXML(&writer, nullptr);
    writer.writeEndDocument();
    return buf;
}

void MonitorProperties_Test::autoStageLooksIsSavedWithTheShow()
{
    MonitorProperties mp;
    QVERIFY(!mp.autoStageLooks());
    // Off: nothing written, a show saves as it always has.
    QVERIFY(!autoLooksSaved(mp).contains("AutoStageLooks"));

    QSignalSpy spy(&mp, &MonitorProperties::autoStageLooksChanged);
    mp.setAutoStageLooks(true);
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toBool(), true);
    mp.setAutoStageLooks(true);                 // the same again: quiet
    QCOMPARE(spy.count(), 1);

    const QByteArray on = autoLooksSaved(mp);
    QVERIFY(on.contains("AutoStageLooks=\"1\""));
    {
        MonitorProperties back;
        QXmlStreamReader reader(on);
        while (reader.readNextStartElement())
            if (reader.name() == QStringLiteral("Monitor"))
                QVERIFY(back.loadXML(reader, nullptr));
        QVERIFY(back.autoStageLooks());
        QCOMPARE(autoLooksSaved(back), on);
    }

    // A snapshot from before it was turned on turns it off, and says so.
    MonitorProperties other;
    const QByteArray offSnap = other.snapshot(nullptr);
    QVERIFY(mp.restoreSnapshot(offSnap, nullptr));
    QVERIFY(!mp.autoStageLooks());
    QCOMPARE(spy.last().at(0).toBool(), false);
    // ...and one with it on turns it back on.
    QVERIFY(mp.restoreSnapshot(on, nullptr));
    QVERIFY(mp.autoStageLooks());
    QCOMPARE(spy.last().at(0).toBool(), true);

    // A new show starts with it off.
    mp.reset();
    QVERIFY(!mp.autoStageLooks());
}


static QByteArray stageMarksXml(const MonitorProperties &mp)
{
    QByteArray buf;
    QXmlStreamWriter writer(&buf);
    writer.writeStartDocument();
    mp.saveXML(&writer, nullptr);
    writer.writeEndDocument();
    return buf;
}

static void loadStageMarksXml(MonitorProperties &mp, const QByteArray &buf)
{
    QXmlStreamReader reader(buf);
    while (reader.readNextStartElement())
    {
        if (reader.name() == QStringLiteral("Monitor"))
            QVERIFY(mp.loadXML(reader, nullptr));
    }
}

void MonitorProperties_Test::stageMarksAreSavedWithTheShow()
{
    MonitorProperties mp;
    QCOMPARE(mp.stageMarks(), int(MonitorProperties::NoStageMarks));
    QVERIFY(mp.curtainLineIsAuto());
    QVERIFY(mp.numberLineIsAuto());

    // Unused, nothing is written: an older reader sees what it always did.
    const QByteArray plain = stageMarksXml(mp);
    QVERIFY(!plain.contains("StageMarks"));
    QVERIFY(!plain.contains("CurtainLineY"));
    QVERIFY(!plain.contains("NumberLineY"));

    mp.setStageMarkVisible(MonitorProperties::CentreMarkFlag, true);
    mp.setStageMarkVisible(MonitorProperties::NumberLineFlag, true);
    mp.setStageMarkVisible(MonitorProperties::CurtainLineFlag, true);
    mp.setStageMarkVisible(MonitorProperties::CurtainLineFlag, false);
    QVERIFY(mp.stageMarkVisible(MonitorProperties::CentreMarkFlag));
    QVERIFY(!mp.stageMarkVisible(MonitorProperties::CentreLineFlag));
    QVERIFY(!mp.stageMarkVisible(MonitorProperties::CurtainLineFlag));
    mp.setCurtainLineY(3.25f);
    QVERIFY(!mp.curtainLineIsAuto());
    QCOMPARE(mp.curtainLineY(), 3.25f);

    MonitorProperties back;
    loadStageMarksXml(back, stageMarksXml(mp));
    QCOMPARE(back.stageMarks(), int(MonitorProperties::CentreMarkFlag | MonitorProperties::NumberLineFlag));
    QVERIFY(!back.curtainLineIsAuto());
    QCOMPARE(back.curtainLineY(), 3.25f);
    QVERIFY(back.numberLineIsAuto());

    // A show from before: off and automatic, whatever was there before it.
    loadStageMarksXml(back, plain);
    back.reset();
    loadStageMarksXml(back, plain);
    QCOMPARE(back.stageMarks(), int(MonitorProperties::NoStageMarks));
    QVERIFY(back.curtainLineIsAuto());

    // Back to automatic is saved as automatic; a stray bit is not kept.
    mp.setCurtainLineAuto();
    mp.setNumberLineY(-1.5f);
    mp.setStageMarks(0xFF);
    QCOMPARE(mp.stageMarks(), 0x3F);
    MonitorProperties again;
    loadStageMarksXml(again, stageMarksXml(mp));
    QVERIFY(again.curtainLineIsAuto());
    QCOMPARE(again.numberLineY(), -1.5f);
    QCOMPARE(again.stageMarks(), 0x3F);
}

void MonitorProperties_Test::stageMarksFollowTheStage()
{
    MonitorProperties mp;
    mp.setGridUnits(MonitorProperties::Meters);
    mp.setGridSize(QVector3D(10, 6, 8));

    // A bare floor: the grid's front edge; the curtain a typical apron behind.
    QCOMPARE(mp.stageCentre().x(), 5.0f);
    QCOMPARE(mp.downstageEdgeY(), 8.0f);
    QCOMPARE(mp.numberLineY(), 8.0f);
    QVERIFY(qAbs(mp.curtainLineY() - 6.8f) < 1e-4f);
    QCOMPARE(mp.numberLineReach(), 5);

    // The deck across centre stage...
    StagePlatform *deck = mp.addPlatform();
    deck->setOriginX(1.0f); deck->setOriginY(1.0f);
    deck->setWidth(8.0f); deck->setDepth(5.0f);
    QCOMPARE(mp.downstageEdgeY(), 6.0f);
    // ...not a riser on it, nor a platform off to one side.
    StagePlatform *riser = mp.addPlatform();
    riser->setOriginX(4.0f); riser->setOriginY(5.5f);
    riser->setWidth(2.0f); riser->setDepth(1.5f);
    riser->setStackable(true);
    StagePlatform *side = mp.addPlatform();
    side->setOriginX(0.0f); side->setOriginY(6.0f);
    side->setWidth(2.0f); side->setDepth(1.8f);
    QCOMPARE(mp.downstageEdgeY(), 6.0f);
    // An apron built as its own piece, butted against the front, rounded.
    StagePlatform *apron = mp.addPlatform();
    apron->setOriginX(2.0f); apron->setOriginY(6.0f);
    apron->setWidth(6.0f); apron->setDepth(1.5f);
    apron->setFrontCurve(0.5f);
    QCOMPARE(mp.downstageEdgeY(), 7.5f);
    QCOMPARE(mp.numberLineY(), 7.5f);
    QVERIFY(qAbs(mp.autoCurtainLineY() - 6.3f) < 1e-4f);
    QVERIFY(mp.curtainLineScenery() == nullptr);

    // The proscenium gives the curtain line, and a main drape before it.
    Scenery *pros = mp.addScenery();
    pros->setKind(Scenery::Proscenium);
    pros->setOriginX(5.0f); pros->setOriginY(5.0f); pros->setWidth(10.0f);
    QCOMPARE(mp.curtainLineScenery(), pros);
    QCOMPARE(mp.curtainLineY(), 5.0f);
    Scenery *offCentre = mp.addScenery();      // a drape not across centre
    offCentre->setKind(Scenery::MainDrape);
    offCentre->setOriginX(1.0f); offCentre->setOriginY(5.5f); offCentre->setWidth(1.0f);
    QCOMPARE(mp.curtainLineScenery(), pros);
    Scenery *main = mp.addScenery();
    main->setKind(Scenery::MainDrape);
    main->setOriginX(5.0f); main->setOriginY(4.8f); main->setWidth(9.0f);
    main->setRotation(180.0f);                  // a sheet turned round is still across
    QCOMPARE(mp.curtainLineScenery(), main);
    QCOMPARE(mp.curtainLineY(), 4.8f);

    // Moved, a line stays put; back to automatic, it follows again.
    mp.setCurtainLineY(4.0f);
    mp.setNumberLineY(7.0f);
    main->setOriginY(4.6f);
    QCOMPARE(mp.curtainLineY(), 4.0f);
    QCOMPARE(mp.numberLineY(), 7.0f);
    mp.setCurtainLineAuto();
    mp.setNumberLineAuto();
    QCOMPARE(mp.curtainLineY(), 4.6f);
    QCOMPARE(mp.numberLineY(), 7.5f);

    // In feet the number line counts feet, and the fallback apron is 4 ft.
    MonitorProperties ft;
    ft.setGridUnits(MonitorProperties::Feet);
    ft.setGridSize(QVector3D(41, 20, 30));
    QCOMPARE(ft.gridUnitMetres(), 0.3048f);
    QCOMPARE(ft.numberLineReach(), 20);
    QVERIFY(qAbs(ft.downstageEdgeY() - 30.0f * 0.3048f) < 1e-4f);
    QVERIFY(qAbs(ft.curtainLineY() - 26.0f * 0.3048f) < 1e-4f);
}

void MonitorProperties_Test::aPositionIsWrittenAgainstTheStageMarks()
{
    typedef MonitorProperties MP;
    MP::StageOffset o;
    o.across = 2.44f;
    o.upstage = 3.06f;
    QCOMPARE(MP::formatStageOffset(o, MeasurementUnits::Metres), QString::fromUtf8("SL 2.4 · US 3.1 m"));
    QCOMPARE(MP::formatStageOffset(o, MeasurementUnits::Metres, MP::SpokenOffset), QStringLiteral("SL 2, US 3"));

    // Stage right and downstage; a hair off centre is centre.
    o.across = -1.0f;
    o.upstage = -0.5f;
    QCOMPARE(MP::formatStageOffset(o, MeasurementUnits::Metres), QString::fromUtf8("SR 1.0 · DS 0.5 m"));
    o.across = 0.04f;
    o.upstage = 0.0f;
    QCOMPARE(MP::formatStageOffset(o, MeasurementUnits::Metres), QString::fromUtf8("CL · on line"));
    QCOMPARE(MP::formatStageOffset(o, MeasurementUnits::Metres, MP::SpokenOffset),
             QStringLiteral("CL, on the number line"));
    o.fromCurtainLine = true;
    QCOMPARE(MP::formatStageOffset(o, MeasurementUnits::Metres, MP::SpokenOffset),
             QStringLiteral("CL, on the curtain line"));
    o.fromCurtainLine = false;

    // Rounding is to what is written: 0.05 m rounds up, spoken to the unit.
    o.across = 0.06f;
    o.upstage = 1.49f;
    QCOMPARE(MP::formatStageOffset(o, MeasurementUnits::Metres), QString::fromUtf8("SL 0.1 · US 1.5 m"));
    QCOMPARE(MP::formatStageOffset(o, MeasurementUnits::Metres, MP::SpokenOffset), QStringLiteral("CL, US 1"));

    // Off the floor: its height, with the unit after the last number.
    o.across = 2.0f;
    o.upstage = 0.0f;
    o.height = 0.6f;
    QCOMPARE(MP::formatStageOffset(o, MeasurementUnits::Metres),
             QString::fromUtf8("SL 2.0 · on line · ↑ 0.6 m"));
    QCOMPARE(MP::formatStageOffset(o, MeasurementUnits::Metres, MP::SpokenOffset), QStringLiteral("SL 2, on the number line, 1 up"));

    // Feet: to the inch, in feet and inches; spoken in whole feet.
    o.across = -7.0f * 0.3048f - 0.0254f * 11.0f;    // 7' 11"
    o.upstage = 10.0f * 0.3048f;
    o.height = 0.0f;
    QCOMPARE(MP::formatStageOffset(o, MeasurementUnits::Feet), QString::fromUtf8("SR 7' 11\" · US 10'"));
    QCOMPARE(MP::formatStageOffset(o, MeasurementUnits::Feet, MP::SpokenOffset), QStringLiteral("SR 8, US 10"));

    // Against the show: from centre and the number line, else the curtain line.
    MonitorProperties mp;
    mp.setGridUnits(MP::Meters);
    mp.setGridSize(QVector3D(10, 6, 8));         // centre x 5, front edge y 8
    const QVector3D spot(7.4f, 4.9f, 0.0f);
    const MeasurementUnits::LengthUnit unitWas = MeasurementUnits::preferredLength();
    MeasurementUnits::setPreferredLength(MeasurementUnits::Metres);   // the text's unit; not the grid's
    QCOMPARE(mp.stagePositionText(spot), QString::fromUtf8("SL 2.4 · US 3.1 m"));
    mp.setCurtainLineY(6.0f);
    QCOMPARE(mp.stagePositionText(spot), QString::fromUtf8("SL 2.4 · US 3.1 m"));  // marks off: number line
    mp.setStageMarkVisible(MP::CurtainLineFlag, true);
    QVERIFY(mp.stageOffset(spot).fromCurtainLine);
    QCOMPARE(mp.stagePositionText(spot), QString::fromUtf8("SL 2.4 · US 1.1 m"));
    mp.setStageMarkVisible(MP::NumberLineFlag, true);
    QCOMPARE(mp.stagePositionText(spot), QString::fromUtf8("SL 2.4 · US 3.1 m"));
    mp.setGridUnits(MP::Feet);
    mp.setGridSize(QVector3D(10 / 0.3048f, 6, 8 / 0.3048f));
    QCOMPARE(mp.stagePositionText(spot, MP::SpokenOffset), QStringLiteral("SL 2, US 3"));   // still metres
    MeasurementUnits::setPreferredLength(MeasurementUnits::Feet);
    QCOMPARE(mp.stagePositionText(spot, MP::SpokenOffset), QStringLiteral("SL 8, US 10"));
    MeasurementUnits::setPreferredLength(unitWas);

    // A damaged show's place, not a number or nowhere near: written somehow
    o.across = o.upstage = o.height = float(qQNaN());
    for (MeasurementUnits::LengthUnit u : { MeasurementUnits::Metres, MeasurementUnits::Feet, MeasurementUnits::Millimetres })
    {
        QVERIFY(MP::formatStageOffset(o, u).startsWith(QStringLiteral("CL")));
        MP::StageOffset farSide;
        farSide.across = farSide.upstage = farSide.height = std::numeric_limits<float>::infinity();
        MP::StageOffset edge;
        edge.across = edge.upstage = edge.height = 2.0e6f;
        for (auto style : { MP::CompactOffset, MP::SpokenOffset })
            QCOMPARE(MP::formatStageOffset(farSide, u, style), MP::formatStageOffset(edge, u, style));
    }
}

void MonitorProperties_Test::stageLinesAreSetFromTheFrontAndTheCurtainLine()
{
    MonitorProperties mp;
    mp.setGridUnits(MonitorProperties::Meters);
    mp.setGridSize(QVector3D(10, 6, 8));
    StagePlatform *deck = mp.addPlatform();
    deck->setOriginX(1.0f); deck->setOriginY(1.0f);
    deck->setWidth(8.0f); deck->setDepth(5.0f);
    QCOMPARE(mp.downstageEdgeY(), 6.0f);

    // Automatic, they read as distances too: the curtain a typical apron
    // upstage of the front, the number line on the front -- downstage of
    // the curtain line by as much.
    QVERIFY(qAbs(mp.curtainLineUpstage() - 1.2f) < 1e-4f);
    QVERIFY(qAbs(mp.numberLineDownstageOfCurtain() - 1.2f) < 1e-4f);

    // The curtain line upstage of the front; the number line downstage of
    // the curtain line (negative: upstage of it).
    mp.setCurtainLineUpstage(2.5f);
    mp.setNumberLineDownstageOfCurtain(1.5f);
    QVERIFY(!mp.curtainLineIsAuto());
    QVERIFY(!mp.numberLineIsAuto());
    QCOMPARE(mp.curtainLineY(), 3.5f);
    QCOMPARE(mp.numberLineY(), 5.0f);
    QCOMPARE(mp.curtainLineUpstage(), 2.5f);
    QCOMPARE(mp.numberLineDownstageOfCurtain(), 1.5f);

    // Saved as the plan's Y, as before; back as the same distances.
    const QByteArray xml = stageMarksXml(mp);
    QVERIFY(xml.contains("Kind=\"Curtain\" Visible=\"0\" Y=\"3.5\""));
    QVERIFY(xml.contains("Kind=\"Number\" Visible=\"0\" Y=\"5\""));
    MonitorProperties back;
    loadStageMarksXml(back, xml);
    StagePlatform *deck2 = back.addPlatform();
    deck2->setOriginX(1.0f); deck2->setOriginY(1.0f);
    deck2->setWidth(8.0f); deck2->setDepth(5.0f);
    QCOMPARE(back.curtainLineUpstage(), 2.5f);
    QCOMPARE(back.numberLineDownstageOfCurtain(), 1.5f);

    // Each set line stays where it is: the curtain line moved, the number
    // line doesn't follow (its distance changes); an apron added, the
    // curtain line stays and is further from the new front.
    mp.setCurtainLineUpstage(2.0f);
    QCOMPARE(mp.numberLineY(), 5.0f);
    QCOMPARE(mp.numberLineDownstageOfCurtain(), 1.0f);
    StagePlatform *apron = mp.addPlatform();
    apron->setOriginX(2.0f); apron->setOriginY(6.0f);
    apron->setWidth(6.0f); apron->setDepth(1.0f);
    QCOMPARE(mp.downstageEdgeY(), 7.0f);
    QCOMPARE(mp.curtainLineY(), 4.0f);
    QCOMPARE(mp.curtainLineUpstage(), 3.0f);

    // A show saved before this (a plan Y, written the same way) reads as it
    // did: the same lines, shown as their distances.
    const QByteArray old("<?xml version=\"1.0\"?><Monitor DisplayMode=\"0\" ShowLabels=\"1\" "
                         "StageMarks=\"12\" CurtainLineY=\"4.2\" NumberLineY=\"6\"/>");
    MonitorProperties older;
    loadStageMarksXml(older, old);
    older.setGridUnits(MonitorProperties::Meters);
    older.setGridSize(QVector3D(10, 6, 8));      // no deck: the grid's front, 8
    QCOMPARE(older.curtainLineY(), 4.2f);
    QCOMPARE(older.numberLineY(), 6.0f);
    QVERIFY(qAbs(older.curtainLineUpstage() - 3.8f) < 1e-4f);
    QVERIFY(qAbs(older.numberLineDownstageOfCurtain() - 1.8f) < 1e-4f);
    QVERIFY(older.targetPositionsVisible());

    // In feet the distance is still metres in the model; the menu shows feet.
    MonitorProperties ft;
    ft.setGridUnits(MonitorProperties::Feet);
    ft.setGridSize(QVector3D(40, 20, 30));
    ft.setCurtainLineUpstage(4.0f * 0.3048f);
    QVERIFY(qAbs(ft.curtainLineY() - 26.0f * 0.3048f) < 1e-4f);
}

void MonitorProperties_Test::theApronIsMeasuredFromTheCurtainLine()
{
    typedef MonitorProperties MP;
    MonitorProperties mp;
    mp.setGridUnits(MP::Meters);
    mp.setGridSize(QVector3D(10, 6, 8));
    QVERIFY(mp.mainDeck() == nullptr);

    StagePlatform *deck = mp.addPlatform();
    deck->setOriginX(1.0f); deck->setOriginY(1.0f);
    deck->setWidth(8.0f); deck->setDepth(5.0f);
    deck->setHeight(1.0f);
    deck->setColor(QColor(120, 40, 40));
    QCOMPARE(mp.mainDeck(), deck);
    QVERIFY(mp.apronAuto());
    QVERIFY(qAbs(mp.apronDepth() - 1.2f) < 1e-4f);  // the automatic curtain line to the front
    QVERIFY(mp.apronPlatform() == nullptr);         // hidden: no deck of its own

    // Shown: its own deck, from the curtain line to the deck's front, like it.
    const int count = mp.platforms().size();
    mp.setStagePieceVisible(MP::ApronPiece, true);
    StagePlatform *apron = mp.apronPlatform();
    QVERIFY(apron != nullptr);
    QVERIFY(apron != deck);
    QCOMPARE(mp.platforms().size(), count + 1);
    QVERIFY(mp.isApronPlatform(apron->id()));
    QCOMPARE(apron->originX(), 1.0f);
    QVERIFY(qAbs(apron->originY() - 4.8f) < 1e-4f);
    QCOMPARE(apron->width(), 8.0f);
    QCOMPARE(apron->height(), 1.0f);
    QCOMPARE(apron->color(), QColor(120, 40, 40));
    QCOMPARE(apron->layerId(), deck->layerId());     // deck too: on the deck's layer
    QCOMPARE(mp.platformBaseZ(apron->id()), 0.0f);  // deck, not a riser on it
    QCOMPARE(mp.mainDeck(), deck);                  // never the stage's own deck
    QCOMPARE(mp.downstageEdgeY(), 6.0f);

    // Deeper: its front moves; the curtain line, the deck, the count don't.
    QVERIFY(mp.setApronDepth(2.0f));
    QVERIFY(!mp.apronAuto());
    QVERIFY(mp.curtainLineIsAuto());
    QCOMPARE(mp.platforms().size(), count + 1);
    QVERIFY(qAbs(mp.downstageEdgeY() - 6.8f) < 1e-4f);
    QVERIFY(qAbs(mp.apronDepth() - 2.0f) < 1e-4f);
    QCOMPARE(deck->depth(), 5.0f);
    QCOMPARE(mp.deckFrontY(), 6.0f);
    QVERIFY(qAbs(mp.curtainLineUpstage() - 1.2f) < 1e-4f);  // from the deck's front
    QVERIFY(!mp.setApronDepth(-1.0f));

    // Its front curve, right at its front.
    mp.setApronFrontCurve(0.5f);
    QCOMPARE(apron->frontCurve(), 0.5f);
    QVERIFY(qAbs(apron->frontEdgeAt(5.0f) - 6.8f) < 1e-4f);

    // The curtain line moved: the apron starts there, its depth kept.
    mp.setCurtainLineY(4.0f);
    QCOMPARE(apron->originY(), 4.0f);
    QVERIFY(qAbs(mp.downstageEdgeY() - 6.0f) < 1e-4f);

    // Back to Auto: to the deck's front again, the deck's front curve.
    mp.setApronAuto(true);
    QVERIFY(qAbs(mp.apronDepth() - 2.0f) < 1e-4f);
    QCOMPARE(apron->frontCurve(), 0.0f);

    // Saved with the apron, not as a platform of the show's: back the same.
    const QByteArray xml = stageMarksXml(mp);
    QCOMPARE(xml.count("<StagePlatform "), count);
    QVERIFY(xml.contains("Kind=\"Apron\" Visible=\"1\" Auto=\"1\""));
    MonitorProperties back;
    loadStageMarksXml(back, xml);
    QCOMPARE(back.platforms().size(), count + 1);
    QVERIFY(back.apronPlatform() != nullptr);
    QCOMPARE(back.apronPlatform()->id(), apron->id());
    QCOMPARE(back.apronPlatform()->originY(), 4.0f);
    QVERIFY(qAbs(back.apronDepth() - 2.0f) < 1e-4f);

    // Hidden (Q155-2): only how it looks -- the deck stays, the same one,
    // not counted as the stage's front; a new platform does not take its id.
    const quint32 apronId = apron->id();
    mp.setStagePieceVisible(MP::ApronPiece, false);
    QCOMPARE(mp.apronPlatform(), apron);
    QVERIFY(mp.isHiddenApronPlatform(apronId));
    QCOMPARE(mp.platforms().size(), count + 1);
    QCOMPARE(mp.downstageEdgeY(), mp.deckFrontY());
    StagePlatform *other = mp.addPlatform();
    QVERIFY(other->id() != apronId);
    mp.removePlatform(other->id());
    mp.setStagePieceVisible(MP::ApronPiece, true);
    QCOMPARE(mp.apronPlatform(), apron);
    QVERIFY(!mp.isHiddenApronPlatform(apronId));
    QCOMPARE(mp.apronPlatform()->id(), apronId);

    // A curtain line found from the main drape: the apron starts there.
    Scenery *main = mp.addScenery();
    main->setKind(Scenery::MainDrape);
    main->setOriginX(5.0f); main->setOriginY(5.0f); main->setWidth(9.0f);
    mp.setCurtainLineAuto();
    QCOMPARE(mp.curtainLineY(), 5.0f);
    QVERIFY(mp.setApronDepth(3.0f));
    QVERIFY(mp.curtainLineIsAuto());
    QVERIFY(qAbs(mp.downstageEdgeY() - 8.0f) < 1e-4f);
    QCOMPARE(mp.apronPlatform()->originY(), 5.0f);

    // Over the audience: how far from the curtain line, in crew terms, in
    // Settings > Units (whatever the grid is in).
    const MeasurementUnits::LengthUnit was = MeasurementUnits::preferredLength();
    MeasurementUnits::setPreferredLength(MeasurementUnits::Metres);
    QCOMPARE(mp.curtainLineOffsetText(9.2f), QStringLiteral("4.2 m DS of curtain line"));
    QCOMPARE(mp.curtainLineOffsetText(4.0f), QStringLiteral("1 m US of curtain line"));
    QCOMPARE(mp.curtainLineOffsetText(5.02f), QStringLiteral("on the curtain line"));
    MeasurementUnits::setPreferredLength(MeasurementUnits::Feet);
    QCOMPARE(mp.curtainLineOffsetText(4.0f), QStringLiteral("3' 3\" US of curtain line"));
    QCOMPARE(mp.stagePositionText(QVector3D(7.0f, 2.0f, 0.0f)), QString::fromUtf8("SL 6' 7\" · US 19' 8\""));
    MeasurementUnits::setPreferredLength(was);
    QCOMPARE(MP::formatCurtainLineOffset(-0.4572f, MeasurementUnits::Feet), QStringLiteral("1' 6\" US of curtain line"));
    QCOMPARE(MP::formatStageDistance(1.8f, MeasurementUnits::Metres), QStringLiteral("1.8 m"));
    QCOMPARE(MP::formatStageDistance(1.8f, MeasurementUnits::Feet), QStringLiteral("5' 11\""));
    QCOMPARE(MP::formatStageDistance(1.2192f, MeasurementUnits::Feet), QStringLiteral("4'"));
    QCOMPARE(MP::formatStageDistance(1.8f, MeasurementUnits::Inches), QStringLiteral("71\""));
    QCOMPARE(MP::formatStageDistance(1.8f, MeasurementUnits::Centimetres), QStringLiteral("180 cm"));
    QCOMPARE(MP::formatStageDistance(1.8f, MeasurementUnits::Millimetres), QStringLiteral("1800 mm"));
}

void MonitorProperties_Test::targetPositionsAreSavedOnlyWhenOff()
{
    MonitorProperties mp;
    QVERIFY(mp.targetPositionsVisible());
    QVERIFY(!stageMarksXml(mp).contains("TargetPositions"));

    mp.setTargetPositionsVisible(false);
    const QByteArray off = stageMarksXml(mp);
    QVERIFY(off.contains("TargetPositions=\"0\""));
    MonitorProperties back;
    loadStageMarksXml(back, off);
    QVERIFY(!back.targetPositionsVisible());

    // A new show, or one that never turned them off, has them on.
    back.reset();
    QVERIFY(back.targetPositionsVisible());
    mp.setTargetPositionsVisible(true);
    QVERIFY(!stageMarksXml(mp).contains("TargetPositions"));
}

void MonitorProperties_Test::theNumberLineReadsFromCentre()
{
    typedef MonitorProperties MP;
    QCOMPARE(MP::numberLineLabel(0), QStringLiteral("CL"));
    QCOMPARE(MP::numberLineLabel(4), QStringLiteral("4"));
    QCOMPARE(MP::numberLineLabel(-4), QStringLiteral("4"));

    QCOMPARE(MP::numberLineStride(40.0), 1);
    QCOMPARE(MP::numberLineStride(15.0), 2);
    QCOMPARE(MP::numberLineStride(5.0), 5);
    QCOMPARE(MP::numberLineStride(2.0), 20);
    QCOMPARE(MP::numberLineStride(0.01), 50);

    foreach (int stride, QList<int>() << 1 << 2 << 5 << 10 << 20 << 50)
    {
        for (int k = -60; k <= 60; ++k)
        {
            // Mirrored, and long only where numbered.
            QCOMPARE(MP::numberLineMajorTick(k, stride), MP::numberLineMajorTick(-k, stride));
            if (MP::numberLineMajorTick(k, stride))
                QCOMPARE(k % stride, 0);
        }
        QVERIFY(MP::numberLineMajorTick(0, stride));
    }
    // Every 2 numbered: no long tick at 5 between 4 and 6.
    QVERIFY(!MP::numberLineMajorTick(5, 2));
    QVERIFY(MP::numberLineMajorTick(4, 2));
    QVERIFY(MP::numberLineMajorTick(5, 1));
}

void MonitorProperties_Test::theApronNeverMovesARiserAtTheFront()
{
    /* Branson's stage: a deck, and a centre riser butted against its front.
       Setting the apron's depth moved the riser (it was taken for the apron
       piece). The apron is its own piece now. */
    typedef MonitorProperties MP;
    MonitorProperties mp;
    mp.setGridUnits(MP::Meters);
    mp.setGridSize(QVector3D(12, 6, 10));
    StagePlatform *deck = mp.addPlatform();
    deck->setName(QStringLiteral("Deck"));
    deck->setOriginX(1.0f); deck->setOriginY(1.0f);
    deck->setWidth(10.0f); deck->setDepth(5.0f);
    deck->setHeight(0.9f);
    StagePlatform *riser = mp.addPlatform();
    riser->setName(QStringLiteral("Centre riser"));
    riser->setOriginX(5.0f); riser->setOriginY(6.0f);     // butted at the front, at centre
    riser->setWidth(2.0f); riser->setDepth(1.0f);
    riser->setHeight(0.4f);
    const QList<QPair<QString, float> > before = QList<QPair<QString, float> >()
        << qMakePair(QStringLiteral("x"), riser->originX()) << qMakePair(QStringLiteral("y"), riser->originY())
        << qMakePair(QStringLiteral("w"), riser->width()) << qMakePair(QStringLiteral("d"), riser->depth())
        << qMakePair(QStringLiteral("h"), riser->height());
    auto unchanged = [&]() {
        const QList<float> now = QList<float>() << riser->originX() << riser->originY()
                                                << riser->width() << riser->depth() << riser->height();
        for (int i = 0; i < before.size(); ++i)
            if (qAbs(now.at(i) - before.at(i).second) > 1e-5f)
                return false;
        return mp.platform(riser->id()) == riser && deck->depth() == 5.0f && deck->originY() == 1.0f;
    };

    mp.setStagePieceVisible(MP::CurtainPiece, true);
    mp.setStagePieceVisible(MP::ApronPiece, true);
    mp.setCurtainLineY(4.5f);
    foreach (float depth, QList<float>() << 0.5f << 1.5f << 3.0f << 4.0f << 0.0f << 2.0f)
    {
        QVERIFY(mp.setApronDepth(depth));
        QVERIFY2(unchanged(), qPrintable(QString::number(double(depth))));
    }
    // The apron is its own platform, from the curtain line, as wide as the deck.
    StagePlatform *apron = mp.apronPlatform();
    QVERIFY(apron != nullptr);
    QVERIFY(apron != riser && apron != deck);
    QCOMPARE(apron->originY(), 4.5f);
    QCOMPARE(apron->depth(), 2.0f);
    QCOMPARE(apron->originX(), 1.0f);
    QCOMPARE(apron->width(), 10.0f);
    // Its front curve and Auto don't touch the riser either.
    mp.setApronFrontCurve(0.6f);
    mp.setApronAuto(true);
    QVERIFY(unchanged());
    // Nor does a save and load.
    MonitorProperties back;
    loadStageMarksXml(back, stageMarksXml(mp));
    const StagePlatform *riser2 = back.platform(riser->id());
    QVERIFY(riser2 != nullptr);
    QCOMPARE(riser2->originY(), 6.0f);
    QCOMPARE(riser2->depth(), 1.0f);
    QVERIFY(back.apronPlatform() != nullptr);
    QVERIFY(back.apronPlatform()->id() != riser->id());
}

void MonitorProperties_Test::hidingTheApronMovesNothingOnIt()
{
    /* Board Q155-2: Branson's aprons are at floor height, in front of a
       raised deck. Hiding the apron took its deck away, and the lights stood
       on it dropped (their mount went with it). Hidden is only how it looks
       now; its height comes from the deck until set, and the floor is one. */
    typedef MonitorProperties MP;
    MonitorProperties mp;
    mp.setGridUnits(MP::Meters);
    mp.setGridSize(QVector3D(10, 6, 8));
    StagePlatform *deck = mp.addPlatform();
    deck->setOriginX(1.0f); deck->setOriginY(1.0f);
    deck->setWidth(8.0f); deck->setDepth(5.0f);
    deck->setHeight(1.0f);

    // Never shown: no deck of its own, hidden or not (an old show as it was).
    QVERIFY(mp.apronPlatform() == nullptr);
    QVERIFY(!mp.syncApron());
    QVERIFY(mp.apronPlatform() == nullptr);

    mp.setStagePieceVisible(MP::ApronPiece, true);
    QVERIFY(mp.setApronDepth(2.0f));
    StagePlatform *apron = mp.apronPlatform();
    QVERIFY(apron != nullptr);
    // Kept by value: no depth deletes this deck, and the id must outlive it.
    const quint32 apronId = apron->id();
    // Its height: the deck's, until set; the floor is a height like any other.
    QVERIFY(mp.apronHeightIsAuto());
    QCOMPARE(mp.apronHeight(), 1.0f);
    QCOMPARE(apron->height(), 1.0f);
    QVERIFY(mp.setApronHeight(0.0f));
    QVERIFY(!mp.apronHeightIsAuto());
    QCOMPARE(apron->height(), 0.0f);
    QVERIFY(!mp.setApronHeight(-0.5f));
    QCOMPARE(apron->height(), 0.0f);
    deck->setHeight(1.2f);          // the deck changes: a set height does not follow
    mp.syncApron();
    QCOMPARE(apron->height(), 0.0f);

    // A light stood on it, another on the deck.
    const quint32 onApron = 7, onDeck = 8;
    mp.setFixturePosition(onApron, 0, 0, QVector3D(5000.0f, 5500.0f, 0.0f));
    mp.setFixturePosition(onDeck, 0, 0, QVector3D(5000.0f, 2000.0f, 0.0f));
    FixtureRigProps rp;
    rp.deckPlatformId = apron->id();
    mp.setFixtureRigProps(onApron, rp);
    rp.deckPlatformId = deck->id();
    mp.setFixtureRigProps(onDeck, rp);
    const QVector3D apronBefore = mp.fixtureRigPosition(onApron);
    const QVector3D deckBefore = mp.fixtureRigPosition(onDeck);
    QCOMPARE(apronBefore.z(), 0.0f);    // on the floor, with the apron

    // Hidden: nothing moves, nothing drops, the mount is kept.
    mp.setStagePieceVisible(MP::ApronPiece, false);
    QCOMPARE(mp.apronPlatform(), apron);
    QCOMPARE(mp.fixtureRigProps(onApron).deckPlatformId, apron->id());
    QCOMPARE(mp.fixtureRigPosition(onApron), apronBefore);
    QCOMPARE(mp.fixtureRigPosition(onDeck), deckBefore);
    // Raised while hidden: the light on it goes up with it (it is deck).
    QVERIFY(mp.setApronHeight(0.3f));
    QVERIFY(qAbs(mp.fixtureRigPosition(onApron).z() - (apronBefore.z() + 0.3f)) < 1e-4f);
    QVERIFY(mp.setApronHeight(0.0f));

    // Saved hidden, its height set: back the same, hidden, still deck.
    auto apronXml = [](const QByteArray &all) {
        const int at = all.indexOf("Kind=\"Apron\"");
        return at < 0 ? QByteArray() : all.mid(at, all.indexOf("/>", at) - at);
    };
    const QByteArray xml = stageMarksXml(mp);
    QVERIFY(apronXml(xml).startsWith("Kind=\"Apron\" Visible=\"0\""));
    QVERIFY2(apronXml(xml).contains("Height=\"0\""), apronXml(xml).constData());
    MonitorProperties back;
    loadStageMarksXml(back, xml);
    QVERIFY(back.apronPlatform() != nullptr);
    QCOMPARE(back.apronPlatform()->id(), apron->id());
    QVERIFY(back.isHiddenApronPlatform(apron->id()));
    QCOMPARE(back.apronHeight(), 0.0f);
    QVERIFY(!back.apronHeightIsAuto());

    // Shown again: the same deck, everything where it was.
    mp.setStagePieceVisible(MP::ApronPiece, true);
    QCOMPARE(mp.apronPlatform(), apron);
    QCOMPARE(mp.fixtureRigPosition(onApron), apronBefore);

    // Back to the deck's height.
    mp.setApronHeightAuto();
    QVERIFY(mp.apronHeightIsAuto());
    QCOMPARE(apron->height(), 1.2f);
    QVERIFY(!apronXml(stageMarksXml(mp)).contains("Height="));

    // No depth: nothing to stand on, so no deck (the id kept, as ever).
    QVERIFY(mp.setApronDepth(0.0f));
    QVERIFY(mp.apronPlatform() == nullptr);
    QVERIFY(mp.setApronDepth(1.0f));
    QVERIFY(mp.apronPlatform() != nullptr);
    QCOMPARE(mp.apronPlatform()->id(), apronId);
}

void MonitorProperties_Test::stageMarksMigrateToStagePieces()
{
    typedef MonitorProperties MP;
    /* A show saved with Show ▸ Stage marks: the centre mark and line, the
       curtain line and number line on and set, target positions off. */
    const QByteArray old("<?xml version=\"1.0\"?><Monitor DisplayMode=\"0\" ShowLabels=\"1\" "
                         "StageMarks=\"15\" CurtainLineY=\"4.2\" NumberLineY=\"6\" TargetPositions=\"0\">"
                         "<Grid Width=\"10\" Height=\"6\" Depth=\"8\" Units=\"0\"/>"
                         "<StagePlatform ID=\"0\" Name=\"Deck\" OriginX=\"1\" OriginY=\"1\" Width=\"8\" Depth=\"5\" Height=\"1\"/>"
                         "</Monitor>");
    MonitorProperties mp;
    loadStageMarksXml(mp, old);
    QVERIFY(mp.stagePieceVisible(MP::CentrePiece));
    QVERIFY(mp.stageMarkVisible(MP::CentreMarkFlag));
    QVERIFY(mp.stageMarkVisible(MP::CentreLineFlag));
    QVERIFY(mp.stagePieceVisible(MP::CurtainPiece));
    QVERIFY(mp.stagePieceVisible(MP::NumberPiece));
    QCOMPARE(mp.curtainLineY(), 4.2f);
    QCOMPARE(mp.numberLineY(), 6.0f);
    QVERIFY(!mp.targetPositionsVisible());
    // The tinted apron is the apron piece now: Auto, the deck past the curtain line.
    QVERIFY(mp.stagePieceVisible(MP::ApronPiece));
    QVERIFY(mp.apronAuto());
    QCOMPARE(mp.layers().size(), 1);                 // none of them is on a layer of its own
    const int platforms = mp.platforms().size();
    QVERIFY(mp.mainDeck() != nullptr);
    QCOMPARE(mp.deckFrontY(), 6.0f);
    QVERIFY(qAbs(mp.apronDepth() - 1.8f) < 1e-4f);
    QVERIFY(mp.apronPlatform() != nullptr);
    QCOMPARE(mp.apronPlatform()->originY(), 4.2f);
    QCOMPARE(platforms, 2);
    QCOMPARE(mp.downstageEdgeY(), 6.0f);         // the same front as before

    // Saved the new way only; back exactly as it was.
    const QByteArray now = stageMarksXml(mp);
    QVERIFY(now.contains("<StagePieces"));
    QVERIFY(!now.contains("StageMarks="));
    QVERIFY(!now.contains("CurtainLineY="));
    QVERIFY(!now.contains("NumberLineY="));
    QVERIFY(now.contains("TargetPositions=\"0\""));
    MonitorProperties back;
    loadStageMarksXml(back, now);
    QCOMPARE(back.stageMarks(), mp.stageMarks());
    QCOMPARE(back.curtainLineY(), 4.2f);
    QCOMPARE(back.numberLineY(), 6.0f);
    QCOMPARE(back.layers().size(), mp.layers().size());
    QCOMPARE(back.platforms().size(), platforms);
    QCOMPARE(stageMarksXml(back), now);

    // Only the number line shown before: just that, and no apron.
    MonitorProperties some;
    loadStageMarksXml(some, QByteArray("<?xml version=\"1.0\"?><Monitor DisplayMode=\"0\" StageMarks=\"8\"/>"));
    QCOMPARE(some.stageMarks(), int(MP::NumberLineFlag));
    QVERIFY(!some.stagePieceVisible(MP::ApronPiece));
    // And a show from before the marks: none, saved as before.
    MonitorProperties none;
    loadStageMarksXml(none, QByteArray("<?xml version=\"1.0\"?><Monitor DisplayMode=\"0\"/>"));
    QCOMPARE(none.stageMarks(), int(MP::NoStageMarks));
    QCOMPARE(none.layers().size(), 1);
    QVERIFY(!stageMarksXml(none).contains("StagePieces"));
}

void MonitorProperties_Test::upstageLineAuto()
{
    MonitorProperties mp;
    mp.setGridUnits(MonitorProperties::Meters);
    mp.setGridSize(QVector3D(10, 6, 8));
    QSignalSpy moved(&mp, &MonitorProperties::stageLinesChanged);

    // A bare floor: the grid's upstage edge.
    QVERIFY(mp.upstageLineIsAuto());
    QCOMPARE(mp.upstageLineY(), 0.0f);
    QVERIFY(mp.upstageLineScenery() == nullptr);

    // A deck across centre: its upstage edge.
    StagePlatform *deck = mp.addPlatform();
    deck->setOriginX(1.0f); deck->setOriginY(1.25f);
    deck->setWidth(8.0f); deck->setDepth(5.0f);
    QCOMPARE(mp.upstageLineY(), 1.25f);

    // A back wall across centre: its downstage face.
    Scenery *wall = mp.addScenery();
    wall->setKind(Scenery::BackWall);
    wall->setOriginX(5.0f); wall->setOriginY(0.5f); wall->setWidth(10.0f);
    wall->setThickness(0.2f);
    QCOMPARE(mp.upstageLineScenery(), wall);
    QVERIFY(qAbs(mp.upstageLineY() - 0.6f) < 1e-5f);

    // A cloth beats the wall: the most upstage cyc, traveler or scrim across centre.
    Scenery *scrim = mp.addScenery();
    scrim->setKind(Scenery::Scrim);
    scrim->setOriginX(5.0f); scrim->setOriginY(2.5f); scrim->setWidth(8.0f);
    QCOMPARE(mp.upstageLineScenery(), scrim);
    QCOMPARE(mp.upstageLineY(), 2.5f);
    Scenery *cyc = mp.addScenery();
    cyc->setKind(Scenery::Cyclorama);
    cyc->setName(QStringLiteral("Cyclorama 1"));
    cyc->setOriginX(5.0f); cyc->setOriginY(1.75f); cyc->setWidth(9.0f);
    QCOMPARE(mp.upstageLineScenery(), cyc);
    QCOMPARE(mp.upstageLineY(), 1.75f);
    QCOMPARE(mp.upstageLineSource(), QStringLiteral("Cyclorama 1"));
    // Not across the centre line, or not a cloth: not the line.
    Scenery *offCentre = mp.addScenery();
    offCentre->setKind(Scenery::Cyclorama);
    offCentre->setOriginX(1.0f); offCentre->setOriginY(1.0f); offCentre->setWidth(1.0f);
    Scenery *drape = mp.addScenery();
    drape->setKind(Scenery::MainDrape);
    drape->setOriginX(5.0f); drape->setOriginY(1.0f); drape->setWidth(9.0f);
    QCOMPARE(mp.upstageLineScenery(), cyc);
    QCOMPARE(moved.count(), 0);         // Auto follows the stage: nothing was moved

    // Set, it stays put; Auto again, it follows.
    mp.setUpstageLineY(1.2004f);
    QVERIFY(!mp.upstageLineIsAuto());
    QCOMPARE(mp.upstageLineY(), 1.2f);  // whole millimetres
    QCOMPARE(moved.count(), 1);
    QCOMPARE(moved.last().at(0).toBool(), true);
    cyc->setOriginY(1.5f);
    QCOMPARE(mp.upstageLineY(), 1.2f);
    mp.setUpstageLineY(1.2f);           // where it is: nothing moved
    QCOMPARE(moved.count(), 1);
    QVERIFY(qAbs(mp.upstageLineUpstageOfCurtain() - (mp.curtainLineY() - 1.2f)) < 1e-5f);
    mp.setUpstageLineUpstageOfCurtain(mp.curtainLineY() - 1.0f);
    QVERIFY(qAbs(mp.upstageLineY() - 1.0f) < 1e-5f);
    mp.setUpstageLineAuto();
    QVERIFY(mp.upstageLineIsAuto());
    QCOMPARE(mp.upstageLineY(), 1.5f);
    QCOMPARE(moved.count(), 3);

    // A piece of its own, shown, hidden and locked like the others.
    QVERIFY(MonitorProperties::stagePieces().contains(MonitorProperties::UpstagePiece));
    QVERIFY(!MonitorProperties::stagePieceName(MonitorProperties::UpstagePiece).isEmpty());
    mp.setStagePieceVisible(MonitorProperties::UpstagePiece, true);
    QVERIFY(mp.stageMarkVisible(MonitorProperties::UpstageLineFlag));
    QVERIFY(mp.stagePieceMovable(MonitorProperties::UpstagePiece));
    mp.setStagePieceLocked(MonitorProperties::UpstagePiece, true);
    QVERIFY(!mp.stagePieceMovable(MonitorProperties::UpstagePiece));
}

void MonitorProperties_Test::upstageLineRoundTrip()
{
    MonitorProperties mp;
    mp.setGridUnits(MonitorProperties::Meters);
    mp.setGridSize(QVector3D(10, 6, 8));

    // Never used: nothing written, as before.
    QVERIFY(!stageMarksXml(mp).contains("Upstage"));
    // The other pieces in use: still nothing of the upstage line.
    mp.setStagePieceVisible(MonitorProperties::CurtainPiece, true);
    mp.setCurtainLineY(5.0f);
    const QByteArray withCurtain = stageMarksXml(mp);
    QVERIFY(withCurtain.contains("Kind=\"Curtain\""));
    QVERIFY(!withCurtain.contains("Upstage"));

    // Set: whole millimetres.
    mp.setUpstageLineY(1.2374f);
    const QByteArray set = stageMarksXml(mp);
    QVERIFY2(set.contains("Kind=\"Upstage\"") && set.contains("UpstageLine=\"1237\""), set.constData());
    MonitorProperties back;
    loadStageMarksXml(back, set);
    QVERIFY(!back.upstageLineIsAuto());
    QCOMPARE(back.upstageLineY(), 1.237f);
    QCOMPARE(stageMarksXml(back), set);

    // Shown on Auto: the piece, no position.
    mp.setUpstageLineAuto();
    mp.setStagePieceVisible(MonitorProperties::UpstagePiece, true);
    const QByteArray shown = stageMarksXml(mp);
    QVERIFY(shown.contains("Kind=\"Upstage\" Visible=\"1\""));
    QVERIFY(!shown.contains("UpstageLine="));
    MonitorProperties again;
    loadStageMarksXml(again, shown);
    QVERIFY(again.upstageLineIsAuto());
    QVERIFY(again.stagePieceVisible(MonitorProperties::UpstagePiece));
    // A reset forgets it.
    again.reset();
    QVERIFY(again.upstageLineIsAuto());
    QVERIFY(!again.stagePieceVisible(MonitorProperties::UpstagePiece));
}

void MonitorProperties_Test::stageLinesAreOnNoLayer()
{
    typedef MonitorProperties MP;
    MonitorProperties mp;
    QCOMPARE(mp.stagePieces().size(), 5);
    QCOMPARE(mp.stageLines().size(), 4);
    QVERIFY(!mp.stageLines().contains(MP::ApronPiece));
    foreach (MP::StagePiece piece, MP::stagePieces())
    {
        QVERIFY(!mp.stagePieceVisible(piece));
        QVERIFY(!MP::stagePieceName(piece).isEmpty());
    }

    // Shown: no layer is made for it, and no layer's eye or lock touches it.
    mp.setStagePieceVisible(MP::CurtainPiece, true);
    QCOMPARE(mp.layers().size(), 1);
    mp.setLayerVisible(MP::defaultLayerId, false);
    mp.setLayerLocked(MP::defaultLayerId, true);
    QVERIFY(mp.stagePieceShown(MP::CurtainPiece));
    QVERIFY(mp.stageMarkShown(MP::CurtainLineFlag));
    QVERIFY(mp.stagePieceMovable(MP::CurtainPiece));
    mp.setLayerVisible(MP::defaultLayerId, true);
    mp.setLayerLocked(MP::defaultLayerId, false);

    // Locked on its own.
    mp.setStagePieceLocked(MP::CurtainPiece, true);
    QVERIFY(!mp.stagePieceMovable(MP::CurtainPiece));
    QVERIFY(mp.stagePieceShown(MP::CurtainPiece));
    mp.setStagePieceLocked(MP::CurtainPiece, false);

    // The apron is deck: on the main deck's layer, shown and locked with it.
    StagePlatform *deck = mp.addPlatform();
    deck->setOriginX(0.5f); deck->setOriginY(0.5f);
    deck->setWidth(4.0f); deck->setDepth(3.0f);
    const quint32 risers = mp.addLayer(QStringLiteral("Risers"));
    deck->setLayerId(risers);
    mp.setStagePieceVisible(MP::ApronPiece, true);
    QVERIFY(mp.apronPlatform() != nullptr);
    QCOMPARE(mp.apronLayerId(), risers);
    QCOMPARE(mp.apronPlatform()->layerId(), risers);
    QVERIFY(mp.stagePieceMovable(MP::ApronPiece));
    mp.setLayerLocked(risers, true);
    QVERIFY(!mp.stagePieceMovable(MP::ApronPiece));
    QVERIFY(mp.stagePieceMovable(MP::CurtainPiece));
    mp.setLayerLocked(risers, false);
    mp.setLayerVisible(risers, false);
    QVERIFY(!mp.stagePieceShown(MP::ApronPiece) && !mp.stageMarkShown(MP::ApronFlag));
    QVERIFY(mp.stagePieceShown(MP::CurtainPiece));
    mp.setLayerVisible(risers, true);
    deck->setLayerId(MP::defaultLayerId);                // the deck moved: the apron with it
    QVERIFY(mp.syncApron());
    QCOMPARE(mp.apronPlatform()->layerId(), quint32(MP::defaultLayerId));

    // The centre piece comes back as it was hidden.
    mp.setStageMarks(mp.stageMarks() | MP::CentreLineFlag);
    QVERIFY(mp.stagePieceVisible(MP::CentrePiece));
    mp.setStagePieceVisible(MP::CentrePiece, false);
    QVERIFY(!mp.stageMarkVisible(MP::CentreLineFlag));
    mp.setStagePieceVisible(MP::CentrePiece, true);
    QVERIFY(mp.stageMarkVisible(MP::CentreLineFlag));
    QVERIFY(!mp.stageMarkVisible(MP::CentreMarkFlag));

    // Locks and a hidden centre piece's parts are saved with the show.
    mp.setStagePieceLocked(MP::NumberPiece, true);
    mp.setStagePieceVisible(MP::CentrePiece, false);
    const QByteArray saved = stageMarksXml(mp);
    // On no layer, said so: left out, 0.6.0 took the show's own first layer.
    QVERIFY(saved.contains("<StagePieces Layer=\"0\">"));
    MonitorProperties back;
    loadStageMarksXml(back, saved);
    QVERIFY(back.stagePieceLocked(MP::NumberPiece));
    QVERIFY(!back.stagePieceLocked(MP::CurtainPiece));
    QVERIFY(!back.stagePieceVisible(MP::CentrePiece));
    back.setStagePieceVisible(MP::CentrePiece, true);
    QVERIFY(back.stageMarkVisible(MP::CentreLineFlag));
    QCOMPARE(back.layers().size(), mp.layers().size());
}

/* A show from 0.6 has the pieces on a layer: the app's own ("Stage", "Stage
   Lines"), or one of the show's ("Fly", his show, 2026-12-22). It opens
   looking as it did, the lines on no layer. */
void MonitorProperties_Test::stagePiecesComeOffTheirOldLayer()
{
    typedef MonitorProperties MP;
    auto show = [](const QByteArray &layers, const QByteArray &pieces, const QByteArray &more = QByteArray()) {
        return QByteArray("<?xml version=\"1.0\"?><Monitor DisplayMode=\"0\" ItemLocks=\"1\">"
                          "<Grid Width=\"10\" Height=\"6\" Depth=\"8\" Units=\"0\"/>") + layers + more + pieces
               + "</Monitor>";
    };
    MP proto;       // the layer element as it is written
    proto.setLayerName(MP::defaultLayerId, QStringLiteral("Deck"));
    const quint32 one = proto.addLayer(QStringLiteral("NAME"));
    QCOMPARE(one, quint32(1));
    const QByteArray written = stageMarksXml(proto);
    const int from = written.indexOf("<MonitorLayer ");
    QVERIFY(from > 0);
    const int to = written.indexOf("/>", written.lastIndexOf("<MonitorLayer ")) + 2;
    const QByteArray layers = written.mid(from, to - from);
    auto named = [&layers](const QByteArray &name) { QByteArray l = layers; return l.replace("NAME", name); };
    const QByteArray on = "<StagePieces Layer=\"1\"><StagePiece Kind=\"Curtain\" Visible=\"1\"/>"
                          "<StagePiece Kind=\"Number\" Visible=\"0\" Y=\"3.5\"/></StagePieces>";

    // The app's own layer: gone once the show is in, the lines as they were.
    foreach (const QByteArray &name, QList<QByteArray>() << "Stage" << "Stage Lines")
    {
        MP mp;
        loadStageMarksXml(mp, show(named(name), on));
        mp.dropOldStageLayer(nullptr, nullptr);
        QCOMPARE(mp.layers().size(), 1);
        QVERIFY(mp.stagePieceShown(MP::CurtainPiece));
        QVERIFY(!mp.stagePieceVisible(MP::NumberPiece));
        QCOMPARE(mp.numberLineY(), 3.5f);
        // Saved and opened again: nothing more changes.
        const QByteArray now = stageMarksXml(mp);
        MP again;
        loadStageMarksXml(again, now);
        again.dropOldStageLayer(nullptr, nullptr);
        QCOMPARE(stageMarksXml(again), now);
    }

    // Something of the show's on it: it stays, an ordinary layer.
    {
        MP mp;
        loadStageMarksXml(mp, show(named("Stage"), on,
            "<StagePlatform ID=\"0\" Name=\"Riser\" OriginX=\"1\" OriginY=\"1\" Width=\"2\" Depth=\"1\" "
            "Height=\"1\" LayerID=\"1\" LayerId=\"1\"/>"));
        QCOMPARE(mp.platforms().size(), 1);
        QCOMPARE(mp.platforms().first()->layerId(), quint32(1));
        mp.dropOldStageLayer(nullptr, nullptr);
        QVERIFY(mp.hasLayer(1));
        mp.removeLayer(1);
        QVERIFY(!mp.hasLayer(1));
    }

    // Filed under the show's own layer: that layer is the show's, empty or not.
    {
        MP mp;
        loadStageMarksXml(mp, show(named("Fly"), on));
        mp.dropOldStageLayer(nullptr, nullptr);
        QVERIFY(mp.hasLayer(1));
        QCOMPARE(mp.layer(1).name, QStringLiteral("Fly"));
        mp.setLayerVisible(1, false);
        QVERIFY(mp.stagePieceShown(MP::CurtainPiece));  // Fly's eye is Fly's alone
        mp.removeLayer(1);
        QVERIFY(!mp.hasLayer(1));
    }

    // On, but hidden or held with the layer: off, and locked, on its own.
    {
        MP hidden;
        loadStageMarksXml(hidden, show(named("Stage"), on));
        hidden.setLayerVisible(1, false);
        hidden.setLayerLocked(1, true);
        QByteArray saved = stageMarksXml(hidden);
        QVERIFY(saved.contains("<StagePieces Layer=\"0\">"));
        saved.replace("<StagePieces Layer=\"0\">", "<StagePieces Layer=\"1\">");
        MP mp;
        loadStageMarksXml(mp, saved);
        mp.dropOldStageLayer(nullptr, nullptr);
        QVERIFY(!mp.stagePieceVisible(MP::CurtainPiece));
        QVERIFY(mp.stagePieceLocked(MP::CurtainPiece));
        QCOMPARE(mp.layers().size(), 1);
    }
}

/* A number line of the show's own: on a layer, saved in an element 0.6 skips. */
void MonitorProperties_Test::aNumberLineCanBeAdded()
{
    typedef MonitorProperties MP;
    MP mp;
    mp.setGridUnits(MP::Feet);
    mp.setGridSize(QVector3D(40, 20, 30));
    const quint32 choir = mp.addLayer(QStringLiteral("Choir"));
    mp.setActiveLayerId(choir);
    const quint32 pic = mp.addImage(QStringLiteral("/tmp/plan.png"));
    const quint32 id = mp.addNumberLine(6.0f);
    QVERIFY(id != pic);
    MP::MonitorImage line = mp.image(id);
    QVERIFY(line.numberLine && !mp.image(pic).numberLine);
    QCOMPARE(line.layerId, choir);
    QCOMPARE(line.numberLineMarks(), 20);               // a foot apart, 40 ft across
    QVERIFY(qAbs(line.originX + line.width / 2.0f - float(mp.stageCentre().x())) < 1e-4f);
    QVERIFY(qAbs(line.originY + line.height / 2.0f - 6.0f) < 1e-4f);
    QCOMPARE(mp.stageMarks(), int(MP::NoStageMarks));   // the plot's own is another thing

    line.spacing = 0.6096f;                             // every two feet: counted 1, 2, 3...
    line.rotation = 15.0f;
    line.locked = true;
    line.name = QStringLiteral("Choir mat");
    mp.setImage(line);
    QCOMPARE(line.numberLineMarks(), 10);
    line.spacing = 0.0f;
    QCOMPARE(line.numberLineMarks(), 0);

    const QByteArray saved = stageMarksXml(mp);
    QCOMPARE(saved.count("<FloorNumberLine "), 1);
    QCOMPARE(saved.count("<MonitorImage "), 1);
    MP back;
    loadStageMarksXml(back, saved);
    const MP::MonitorImage r = back.image(id);
    QVERIFY(r.numberLine && r.locked);
    QCOMPARE(r.name, QStringLiteral("Choir mat"));
    QCOMPARE(r.layerId, choir);
    QCOMPARE(r.rotation, 15.0f);
    QCOMPARE(r.numberLineMarks(), 10);
    QVERIFY(!back.image(pic).numberLine);
    QCOMPARE(stageMarksXml(back), saved);
}

/* His show, 2026-12-22: risers alone, set behind the drape, were taken for the
   stage, and the number line was at their front: 11 inches behind the curtain. */
void MonitorProperties_Test::theAutoNumberLineIsInFrontOfTheCurtain()
{
    MonitorProperties mp;
    mp.setGridUnits(MonitorProperties::Feet);
    mp.setGridSize(QVector3D(50, 3, 40));
    const float cx = float(mp.stageCentre().x());
    StagePlatform *riser = mp.addPlatform();
    riser->setOriginX(cx - 1.2f); riser->setOriginY(6.2f);
    riser->setWidth(2.4f); riser->setDepth(1.44f); riser->setHeight(0.2f);
    Scenery *drape = mp.addScenery();
    drape->setKind(Scenery::MainDrape);
    drape->setOriginX(cx); drape->setOriginY(7.925f); drape->setWidth(16.0f);
    QVERIFY(mp.downstageEdgeY() < mp.curtainLineY());
    QVERIFY(qAbs(mp.numberLineY() - (7.925f + 0.3048f)) < 1e-4f);

    // A proscenium stands downstage of the drape: in front of its face.
    Scenery *pros = mp.addScenery();
    pros->setKind(Scenery::Proscenium);
    pros->setOriginX(cx); pros->setOriginY(8.12f); pros->setWidth(17.0f); pros->setThickness(0.4f);
    QCOMPARE(mp.curtainLineScenery(), drape);
    QVERIFY(qAbs(mp.numberLineY() - (8.12f + 0.2f + 0.3048f)) < 1e-4f);
    // Drawn on the floor there, not at the height of a riser behind the curtain.
    QCOMPARE(mp.stageFloorZ(), 0.0f);

    // Placed by hand, it stays there: behind the curtain too.
    mp.setNumberLineY(7.0f);
    QCOMPARE(mp.numberLineY(), 7.0f);
    mp.setNumberLineAuto();

    // A real deck running out past them: its front edge, as before.
    StagePlatform *deck = mp.addPlatform();
    deck->setOriginX(0.5f); deck->setOriginY(1.0f);
    deck->setWidth(14.0f); deck->setDepth(8.5f); deck->setHeight(1.0f);
    QCOMPARE(mp.downstageEdgeY(), 9.5f);
    QCOMPARE(mp.numberLineY(), 9.5f);
    QCOMPARE(mp.stageFloorZ(), 1.0f);
}

void MonitorProperties_Test::aPlatformKeepsItsFinish()
{
    StagePlatform riser(0);
    riser.setColor(QColor("#dd4f18"));                       // the plot's orange
    QVERIFY(!riser.hasFinish());
    QCOMPARE(riser.finish(), StagePlatform::defaultFinish());  // stage black on the rig
    auto roundTrip = [](const StagePlatform &pl) {
        QBuffer buf;
        buf.open(QIODevice::WriteOnly);
        {
            QXmlStreamWriter w(&buf);
            w.writeStartDocument();
            pl.saveXML(&w);
            w.writeEndDocument();
        }
        StagePlatform *back = new StagePlatform(1);
        QXmlStreamReader r(buf.data());
        while (!r.atEnd() && !r.isStartElement())
            r.readNext();
        back->loadXML(r);
        return std::make_pair(back, QString::fromUtf8(buf.data()));
    };
    auto plain = roundTrip(riser);
    QVERIFY(!plain.second.contains("Finish="));                 // no churn in old files
    QVERIFY(!plain.first->hasFinish());
    QCOMPARE(plain.first->color(), QColor("#dd4f18"));
    delete plain.first;
    riser.setFinish(QColor("#5a3a22"));                        // a stained wood deck
    auto wood = roundTrip(riser);
    QCOMPARE(wood.first->finish(), QColor("#5a3a22"));
    QCOMPARE(wood.first->color(), QColor("#dd4f18"));
    delete wood.first;
    riser.setFinish(QColor());
    QCOMPARE(riser.finish(), StagePlatform::defaultFinish());
}

/* Fountains and wands (docs/design/FOUNTAIN_WAND.md). */

// A fountain as Add Fountain builds one: a base and two U walls on it.
static quint32 buildFountain(MonitorProperties &mp, StagePlatform **baseOut = nullptr,
                             Scenery **innerOut = nullptr)
{
    const quint32 gid = 40;
    mp.createGroup(gid, QStringLiteral("Fountain"), 0, 0);
    StagePlatform *base = mp.addPlatform();
    base->setOriginX(4.5f);
    base->setOriginY(3.0f);
    base->setWidth(0.9144f);
    base->setDepth(1.2192f);
    base->setHeight(0.127f);
    base->setFrontCurve(0.4572f);
    base->setGroupId(gid);
    Scenery *inner = nullptr;
    for (int k = 0; k < 2; ++k)
    {
        Scenery *s = mp.addScenery();
        s->setKind(Scenery::Wall);
        s->setOutline(Scenery::RoundedU);
        s->setOriginX(4.9572f);
        s->setOriginY(3.0f);
        const float inset = k == 0 ? 0.0508f : 0.2540f;
        s->setWidth(0.9144f - 2.0f * inset);
        s->setDepth(1.2192f - inset);
        s->setThickness(0.1016f);
        s->setHeight(k == 0 ? 0.2032f : 0.3556f);
        s->setBottom(0.127f);
        s->setGroupId(gid);
        if (k == 1)
            inner = s;
    }
    if (baseOut) *baseOut = base;
    if (innerOut) *innerOut = inner;
    return gid;
}

void MonitorProperties_Test::pixelPathLaysPointsEvenly()
{
    // A 1 m line, four points: the middles of four 25 cm stretches.
    const QVector<QVector3D> open = PixelPath::along({ QVector3D(0, 0, 0), QVector3D(1, 0, 0) }, 4);
    QCOMPARE(open.size(), 4);
    QVERIFY(qAbs(open.at(0).x() - 0.125f) < 1e-4f && qAbs(open.at(3).x() - 0.875f) < 1e-4f);
    // Round a closed square, evenly by length, the first at its first corner.
    const QVector<QVector3D> sq = PixelPath::along({ QVector3D(0, 0, 0), QVector3D(1, 0, 0),
                                                     QVector3D(1, 1, 0), QVector3D(0, 1, 0) }, 8, true);
    QCOMPARE(sq.size(), 8);
    for (int i = 0; i < 8; ++i)
        QVERIFY2(qAbs((sq.at((i + 1) % 8) - sq.at(i)).length() - 0.5f) < 1e-3f, "not evenly spaced");
}

void MonitorProperties_Test::aRingIsOnTheWallTopInOrder()
{
    MonitorProperties mp;
    Scenery *inner = nullptr;
    const quint32 gid = buildFountain(mp, nullptr, &inner);
    const Fountain::Parts f = Fountain::ofGroup(&mp, gid);
    QVERIFY(f.isValid());
    QCOMPARE(f.inner, inner);
    QVERIFY(qAbs(Fountain::innerTop(f) - (0.127f + 0.3556f)) < 1e-4f);

    // A 30-pixel strip on the inner wall's top, in head order round the U.
    const quint32 fid = 5;
    mp.setFixturePosition(fid, 0, 0, QVector3D(4957.0f, 3500.0f, 0.0f));
    mp.setFixtureGroup(fid, gid);
    FixtureRigProps rp;
    rp.pixelPath = PixelPath::InnerWallTop;
    mp.setFixtureRigProps(fid, rp);
    const QVector<QVector3D> pts = PixelPath::positions(nullptr, &mp, fid, 30);
    QCOMPARE(pts.size(), 30);
    const QList<QPointF> line = inner->baseLine(48);
    double lastU = -1.0;
    for (const QVector3D &p : pts)
    {
        QVERIFY(qAbs(p.z() - Fountain::innerTop(f)) < 0.01f);
        // On the wall's line: within a few mm of it, and further along than the last.
        double best = 1e9, bestU = 0.0, run = 0.0;
        for (int i = 0; i + 1 < line.size(); ++i)
        {
            const QPointF a = line.at(i), ab = line.at(i + 1) - a;
            const double len = qSqrt(QPointF::dotProduct(ab, ab));
            const double t = qBound(0.0, QPointF::dotProduct(QPointF(p.x(), p.y()) - a, ab) / (len * len), 1.0);
            const QPointF d = QPointF(p.x(), p.y()) - (a + ab * t);
            const double dist = qSqrt(QPointF::dotProduct(d, d));
            if (dist < best) { best = dist; bestU = run + t * len; }
            run += len;
        }
        QVERIFY2(best < 0.005, "a pixel is off the wall's top");
        QVERIFY2(bestU > lastU, "pixels are out of head order");
        lastU = bestU;
    }
    // Out of the fountain, no path: nothing laid out.
    mp.setFixtureGroup(fid, 0);
    QVERIFY(PixelPath::positions(nullptr, &mp, fid, 30).isEmpty());
}

void MonitorProperties_Test::aWandHelixHasItsTurns()
{
    // Three turns along a 1.2 m staff: the angle round the axis winds 3 x 360.
    const QVector3D from(0, 0, 0), to(0, 0, 1.2f);
    const int n = 121;
    const QVector<QVector3D> h = PixelPath::helix(from, to, 0.0125, 3.0, n);
    QCOMPARE(h.size(), n);
    QVERIFY(qAbs(h.first().z()) < 1e-4f && qAbs(h.last().z() - 1.2f) < 1e-4f);
    double wound = 0.0;
    for (int i = 1; i < n; ++i)
    {
        QVERIFY(qAbs(QVector2D(h.at(i).x(), h.at(i).y()).length() - 0.0125f) < 1e-4f);
        double d = qAtan2(double(h.at(i).y()), double(h.at(i).x()))
                 - qAtan2(double(h.at(i - 1).y()), double(h.at(i - 1).x()));
        while (d > M_PI) d -= 2 * M_PI;
        while (d < -M_PI) d += 2 * M_PI;
        wound += d;
    }
    QVERIFY(qAbs(qAbs(wound) / (2 * M_PI) - 3.0) < 0.01);
    // Auto: 144 LEDs at 2 cm (2.88 m of strip) round a 25 mm staff 1.2 m long.
    const double turns = PixelPath::autoWandTurns(144, 1.2);
    QVERIFY(qAbs(turns - qSqrt(2.88 * 2.88 - 1.2 * 1.2) / (2 * M_PI * 0.0125)) < 1e-6);
    QVERIFY(PixelPath::autoWandTurns(10, 1.2) >= 0.5);

    // A wand standing where placed: from its foot up its length.
    MonitorProperties mp;
    mp.setFixturePosition(9, 0, 0, QVector3D(2000.0f, 1000.0f, 0.0f));
    FixtureRigProps rp;
    rp.pixelPath = PixelPath::Wand;
    rp.wandLength = 1.2f;
    rp.pixelTurns = 3.0f;
    mp.setFixtureRigProps(9, rp);
    QVector3D b, t;
    QVERIFY(PixelPath::wandEnds(&mp, 9, b, t));
    QVERIFY(qAbs((t - b).length() - 1.2f) < 1e-4f);
    QVERIFY(qAbs(t.z() - b.z() - 1.2f) < 1e-4f);
    const QVector<QVector3D> leds = PixelPath::positions(nullptr, &mp, 9, 60);
    QCOMPARE(leds.size(), 60);
    QVERIFY(qAbs(leds.last().z() - t.z()) < 1e-3f);
}

void MonitorProperties_Test::aHeldWandMovesWithItsPerson()
{
    MonitorProperties mp;
    StageTarget *ann = mp.addStageTarget();
    ann->setKind(StageTarget::Kind::Person);
    ann->setX(3.0f);
    ann->setY(2.0f);
    const quint32 fid = 11;
    mp.setFixturePosition(fid, 0, 0, QVector3D(500.0f, 500.0f, 0.0f));
    FixtureRigProps rp;
    rp.pixelPath = PixelPath::Wand;
    rp.heldBy = ann->id();
    mp.setFixtureRigProps(fid, rp);

    // In her hand: a metre up, in front of her, leaning 20 degrees forward.
    QVector3D c = mp.fixtureRigPosition(fid);
    QVERIFY(qAbs(c.x() - 3.0f) < 1e-4f && qAbs(c.z() - 1.0f) < 1e-4f);
    QVERIFY(c.y() > 2.0f && c.y() < 2.5f);
    QVector3D b, t;
    QVERIFY(PixelPath::wandEnds(&mp, fid, b, t));
    const QVector3D axis = (t - b).normalized();
    QVERIFY(qAbs(qRadiansToDegrees(qAcos(double(axis.z()))) - 20.0) < 0.01);
    QVERIFY(axis.y() > 0.0f);      // toward the audience
    QVERIFY(qAbs(((b + t) / 2.0f - c).length()) < 1e-4f);

    // She walks; it goes with her.
    ann->setX(6.0f);
    ann->setY(4.0f);
    const QVector3D c2 = mp.fixtureRigPosition(fid);
    QVERIFY(qAbs(c2.x() - 6.0f) < 1e-4f && c2.y() > 4.0f);
    QVERIFY(PixelPath::positions(nullptr, &mp, fid, 40).first().x() > 5.5f);

    // Put down, it stands where it was placed.
    rp.heldBy = UINT_MAX;
    mp.setFixtureRigProps(fid, rp);
    QVERIFY(qAbs(mp.fixtureRigPosition(fid).x() - 0.5f) < 1e-4f);
}

void MonitorProperties_Test::aFairyStringWandFromItsTip()
{
    // A 5 ft staff, 1 in across, a 16 ft fairy string of 50 LEDs from the tip.
    MonitorProperties mp;
    mp.setFixturePosition(5, 0, 0, QVector3D(0.0f, 0.0f, 0.0f));
    FixtureRigProps rp;
    rp.pixelPath = PixelPath::Wand;
    rp.wandLength = 1.524f;
    rp.wandStripLength = 4.877f;
    rp.wandDiameter = 0.0254f;
    rp.wandFromTop = true;
    mp.setFixtureRigProps(5, rp);

    // Auto turns from the string, not from LED tape (which gives half a turn).
    const double along = 1.524 * (1.0 - double(PixelPath::kWandGrip));
    const double want = qSqrt(4.877 * 4.877 - along * along) / (M_PI * 0.0254);
    QVERIFY(qAbs(PixelPath::wandTurns(rp, 50) - want) < 1e-3);
    QVERIFY(want > 55.0 && want < 62.0);
    FixtureRigProps tape = rp;
    tape.wandStripLength = 0.0f;
    QCOMPARE(PixelPath::wandTurns(tape, 50), 0.5);
    FixtureRigProps set = rp;
    set.pixelTurns = 12.0f;
    QCOMPARE(PixelPath::wandTurns(set, 50), 12.0);

    // LED 1 at the tip, the last at the grip, wound round the staff's radius.
    QVector3D b, t;
    QVERIFY(PixelPath::wandEnds(&mp, 5, b, t));
    const QVector<QVector3D> leds = PixelPath::positions(nullptr, &mp, 5, 50);
    QCOMPARE(leds.size(), 50);
    QVERIFY(qAbs(leds.first().z() - t.z()) < 1e-3f);
    QVERIFY(qAbs(leds.last().z() - (b.z() + 1.524f * PixelPath::kWandGrip)) < 1e-3f);
    for (int i = 1; i < leds.size(); ++i)
        QVERIFY(leds.at(i).z() < leds.at(i - 1).z());
    QVERIFY(qAbs(QVector2D(leds.at(7).x(), leds.at(7).y()).length() - (0.0127f + 0.002f)) < 1e-4f);

    // From the grip (the default), the same string runs up.
    rp.wandFromTop = false;
    mp.setFixtureRigProps(5, rp);
    const QVector<QVector3D> up = PixelPath::positions(nullptr, &mp, 5, 50);
    QVERIFY(up.first().z() < up.last().z());
}

void MonitorProperties_Test::fountainPixelsAndWandsRoundTrip()
{
    MonitorProperties mp;
    const quint32 gid = buildFountain(mp);
    mp.setGroupAssembly(gid, true);
    FixtureRigProps rp;
    rp.flameHeight = 0.75f;
    rp.pixelPath = PixelPath::FlameSpiral;
    rp.pixelTurns = 4.5f;
    rp.wandLength = 1.5f;
    rp.heldBy = 3;
    rp.holdHeight = 1.1f;
    rp.holdTilt = 25.0f;
    rp.wandStripLength = 4.877f;
    rp.wandDiameter = 0.032f;
    rp.wandFromTop = true;
    mp.setFixturePosition(7, 0, 0, QVector3D(1, 2, 0));
    mp.setFixtureRigProps(7, rp);
    FixtureRigProps plain;
    mp.setFixturePosition(8, 0, 0, QVector3D(1, 2, 0));
    mp.setFixtureRigProps(8, plain);

    QByteArray buf;
    QXmlStreamWriter writer(&buf);
    writer.writeStartDocument();
    mp.saveXML(&writer, nullptr);
    writer.writeEndDocument();
    MonitorProperties mp2;
    QXmlStreamReader reader(buf);
    while (reader.readNextStartElement())
        if (reader.name() == QStringLiteral("Monitor"))
            QVERIFY(mp2.loadXML(reader, nullptr));

    QVERIFY(mp2.groupIsAssembly(gid));
    const FixtureRigProps r2 = mp2.fixtureRigProps(7);
    QCOMPARE(r2.flameHeight, 0.75f);
    QCOMPARE(r2.pixelPath, int(PixelPath::FlameSpiral));
    QCOMPARE(r2.pixelTurns, 4.5f);
    QCOMPARE(r2.wandLength, 1.5f);
    QCOMPARE(r2.heldBy, quint32(3));
    QVERIFY(qAbs(r2.holdHeight - 1.1f) < 1e-4f);
    QCOMPARE(r2.holdTilt, 25.0f);
    QVERIFY(qAbs(r2.wandStripLength - 4.877f) < 1e-4f);
    QVERIFY(qAbs(r2.wandDiameter - 0.032f) < 1e-4f);
    QVERIFY(r2.wandFromTop);
    // Unset stays unset: no fire height, no path, nobody holding it.
    const FixtureRigProps r3 = mp2.fixtureRigProps(8);
    QVERIFY(r3.flameHeight < 0.0f);
    QCOMPARE(r3.pixelPath, 0);
    QVERIFY(!r3.isHeld());
    QCOMPARE(r3.wandLength, 1.2f);
    QCOMPARE(r3.wandStripLength, 0.0f);
    QCOMPARE(r3.wandDiameter, 0.025f);
    QVERIFY(!r3.wandFromTop);
}

/* A par in the gap between the walls washes the inner wall (the nearest
   point of its face, half way up); inside the inner wall it still points
   up (at the flame, or straight up with none). */
void MonitorProperties_Test::aParInTheGapWashesTheInnerWall()
{
    Doc doc(this);
    MonitorProperties *mp = doc.monitorProperties();
    Scenery *inner = nullptr;
    const quint32 gid = buildFountain(*mp, nullptr, &inner);
    const Fountain::Parts f = Fountain::ofGroup(mp, gid);
    QVERIFY(f.isValid() && f.outer != f.inner);
    Fixture *par = new Fixture(&doc);
    par->setName("Gap par");
    par->setChannels(1);
    QVERIFY(doc.addFixture(par));
    mp->setFixturePosition(par->id(), 0, 0, QVector3D(1000.0f, 1000.0f, 0.0f));

    const float mid = inner->bottom() + inner->height() / 2.0f;
    // In the gap, in front: between the inner wall's face (y 4.016) and the outer's (4.118).
    const QPointF front(4.9572, 4.066), side(4.6532, 3.5), inside(4.9572, 3.6);
    QVERIFY(Fountain::inGap(f, front.x(), front.y()));
    QVERIFY(Fountain::inGap(f, side.x(), side.y()));
    QVERIFY(!Fountain::inGap(f, inside.x(), inside.y()));
    QVERIFY(!Fountain::inGap(f, 4.9572, 4.3));          // outside the outer wall

    for (const QPointF &at : { front, side })
    {
        QVERIFY(Fountain::mountIn(&doc, mp, par->id(), at.x(), at.y()));
        const FixtureRigProps rp = mp->fixtureRigProps(par->id());
        QVERIFY(rp.fixedAim);
        QCOMPARE(rp.deckHeightOffset, 0.0f);
        const QVector3D wash = Fountain::gapWashPoint(f, at.x(), at.y());
        QVERIFY(qAbs(wash.z() - mid) < 1e-4f);
        // The wash point is on the inner wall's outside face.
        QVERIFY(Fountain::onInnerWall(f, wash.x(), wash.y()));
        const QVector3D from(float(at.x()), float(at.y()), Fountain::baseTop(mp, f));
        QVector3D dir;
        QVERIFY(rp.fixedAimDirection(dir));
        QVERIFY2((dir - (wash - from).normalized()).length() < 1e-3f, "not aimed at the wall");
        // Its beam meets the inner wall first, half way up.
        double t = 0.0;
        QVERIFY(inner->rayHit(from, dir, t));
        QVERIFY(qAbs((from + dir * float(t)).z() - mid) < 0.01f);
    }
    // In front it looks upstage at the wall; on the stage-right side, across to stage left.
    QVERIFY(Fountain::mountIn(&doc, mp, par->id(), front.x(), front.y()));
    QVERIFY(qAbs(qAbs(mp->fixtureRigProps(par->id()).panZeroDir) - 180.0f) < 1.0f);

    // Inside the inner wall: up, as before (no flame here: straight up).
    QVERIFY(Fountain::mountIn(&doc, mp, par->id(), inside.x(), inside.y()));
    QVERIFY(mp->fixtureRigProps(par->id()).aimDown < -80.0f);
}

/* The distance of @p p from @p s's face (+1 outside, -1 inside), from above. */
static double fromFace(const Scenery *s, const QVector3D &p, int side)
{
    double best = 1e9;
    for (int i = 0; i <= 400; ++i)
    {
        const QVector3D q = s->pointAt(-1.0 + i / 200.0, 0.0, side * s->thickness() / 2.0);
        best = qMin(best, double(QVector2D(q.x() - p.x(), q.y() - p.y()).length()));
    }
    return best;
}

/* Sprinkle loops, even: 6 points round the U, 4 spans each, 240 LEDs share
   out 10 to a span. Each span droops across the gap from one wall's top to
   the other's, back and forth. */
void MonitorProperties_Test::sprinkleLoopsHangAcrossTheGap()
{
    MonitorProperties mp;
    const quint32 gid = buildFountain(mp);
    const Fountain::Parts f = Fountain::ofGroup(&mp, gid);
    const quint32 fid = 21;
    mp.setFixturePosition(fid, 0, 0, QVector3D(4957.0f, 3500.0f, 0.0f));
    mp.setFixtureGroup(fid, gid);
    FixtureRigProps rp;
    rp.pixelPath = PixelPath::SprinkleLoops;
    QVERIFY(PixelPath::needsFountain(rp.pixelPath));
    mp.setFixtureRigProps(fid, rp);

    const QVector<SprinkleSpan> layout = PixelPath::sprinkleLayout(rp, 240);
    QCOMPARE(layout.size(), 24);
    QCOMPARE(layout.first().firstLed, 1);
    QCOMPARE(layout.first().lastLed, 10);
    QCOMPARE(layout.last().lastLed, 240);
    QVERIFY(qAbs(layout.at(0).point - 1.0f / 12.0f) < 1e-5f);
    QCOMPARE(layout.at(3).point, layout.at(0).point);
    QVERIFY(layout.at(4).point > layout.at(3).point);

    const QVector<QVector3D> pts = PixelPath::positions(nullptr, &mp, fid, 240);
    QCOMPARE(pts.size(), 240);
    const float innerTop = Fountain::innerTop(f);
    const float outerTop = f.outer->bottom() + f.outer->height();
    const float baseTop = Fountain::baseTop(&mp, f);
    for (int g = 0; g < 24; ++g)
    {
        const QVector3D a = pts.at(g * 10), b = pts.at(g * 10 + 9);
        // Over the gap, all of it, above the base.
        for (int k = g * 10; k < g * 10 + 10; ++k)
        {
            QVERIFY2(Fountain::inGap(f, pts.at(k).x(), pts.at(k).y()),
                     qPrintable(QString("LED %1 is not over the gap").arg(k + 1)));
            QVERIFY(pts.at(k).z() > baseTop);
            QVERIFY(pts.at(k).z() < innerTop + 0.01f);
        }
        // Back and forth: the even spans start at the inner wall.
        const QVector3D innerEnd = g % 2 == 0 ? a : b, outerEnd = g % 2 == 0 ? b : a;
        QVERIFY2(fromFace(f.inner, innerEnd, +1) < fromFace(f.outer, innerEnd, -1),
                 qPrintable(QString("span %1 doesn't start/end at the inner wall").arg(g + 1)));
        QVERIFY(fromFace(f.outer, outerEnd, -1) < fromFace(f.inner, outerEnd, +1));
        // It droops: its middle below the straight line between its ends.
        const float mid = (pts.at(g * 10 + 4).z() + pts.at(g * 10 + 5).z()) / 2.0f;
        QVERIFY2(mid < (a.z() + b.z()) / 2.0f - 0.01f, qPrintable(QString("mid %1, ends %2 %3").arg(mid).arg(a.z()).arg(b.z())));
        QVERIFY(qAbs(innerEnd.z() - innerTop) < 0.05f && qAbs(outerEnd.z() - outerTop) < 0.05f);
    }
    // The spans at a point hang side by side, not on top of each other.
    QVERIFY((pts.at(0) - pts.at(10 + 9)).length() > 0.02f);

    // Sag: 30% of the chord at the average size, more for a longer span.
    QVERIFY(qAbs(PixelPath::sprinkleSag(0.1, 10, 10.0) - 0.03) < 1e-9);
    QVERIFY(PixelPath::sprinkleSag(0.1, 20, 10.0) > PixelPath::sprinkleSag(0.1, 10, 10.0));
    QVERIFY(qAbs(PixelPath::sprinkleSag(0.1, 1, 100.0) - 0.01) < 1e-9);
    QVERIFY(qAbs(PixelPath::sprinkleSag(0.1, 1000, 10.0) - 0.1) < 1e-9);

    // Out of the fountain: nothing.
    mp.setFixtureGroup(fid, 0);
    QVERIFY(PixelPath::positions(nullptr, &mp, fid, 240).isEmpty());
}

/* A span table: the LEDs between spans run along the top of the wall the
   last span ended on; physical LED order, whatever way a span runs. */
void MonitorProperties_Test::sprinkleTableSpansAndTransits()
{
    MonitorProperties mp;
    const quint32 gid = buildFountain(mp);
    const Fountain::Parts f = Fountain::ofGroup(&mp, gid);
    const quint32 fid = 22;
    mp.setFixturePosition(fid, 0, 0, QVector3D(4957.0f, 3500.0f, 0.0f));
    mp.setFixtureGroup(fid, gid);
    FixtureRigProps rp;
    rp.pixelPath = PixelPath::SprinkleLoops;
    SprinkleSpan s1, s2, s3;
    s1.firstLed = 1;  s1.lastLed = 10; s1.point = 0.25f;
    s2.firstLed = 21; s2.lastLed = 30; s2.point = 0.25f;
    s3.firstLed = 41; s3.lastLed = 60; s3.point = 0.75f;
    rp.sprinkleSpans = { s3, s1, s2 };          // any order: laid out by LED
    mp.setFixtureRigProps(fid, rp);
    QCOMPARE(PixelPath::sprinkleLayout(rp, 70).size(), 3);
    QCOMPARE(PixelPath::sprinkleLayout(rp, 70).first().firstLed, 1);
    // A table running past the string is cut at its end.
    QCOMPARE(PixelPath::sprinkleLayout(rp, 50).last().lastLed, 50);

    const QVector<QVector3D> pts = PixelPath::positions(nullptr, &mp, fid, 70);
    QCOMPARE(pts.size(), 70);
    const float innerTop = Fountain::innerTop(f);
    const float outerTop = f.outer->bottom() + f.outer->height();
    // 11-20: span 1 ended on the outer wall, so along its top.
    for (int k = 10; k < 20; ++k)
        QVERIFY2(qAbs(pts.at(k).z() - outerTop) < 0.01f && fromFace(f.outer, pts.at(k), -1) < 0.01,
                 qPrintable(QString("LED %1 is not on the outer wall's top").arg(k + 1)));
    // 31-40: span 2 came back to the inner wall; 61-70 on from span 3, on the outer.
    for (int k = 30; k < 40; ++k)
        QVERIFY(qAbs(pts.at(k).z() - innerTop) < 0.01f && fromFace(f.inner, pts.at(k), +1) < 0.01);
    for (int k = 60; k < 70; ++k)
        QVERIFY(qAbs(pts.at(k).z() - outerTop) < 0.01f);
    // The run from the first point to the second goes round the U.
    QVERIFY((pts.at(30) - pts.at(39)).length() > 0.3f);
    // The longer span (20 LEDs, the average 13.3) droops more.
    float low1 = 9, low3 = 9;
    for (int k = 0; k < 10; ++k) low1 = qMin(low1, pts.at(k).z());
    for (int k = 40; k < 60; ++k) low3 = qMin(low3, pts.at(k).z());
    QVERIFY(low3 < low1);

    // What the table editor refuses.
    QVERIFY(PixelPath::checkSprinkleSpans(rp.sprinkleSpans, 70).isEmpty());
    QVERIFY(!PixelPath::checkSprinkleSpans(rp.sprinkleSpans, 50).isEmpty());   // past the end
    SprinkleSpan bad;
    bad.firstLed = 5; bad.lastLed = 12; bad.point = 0.5f;
    QVERIFY(PixelPath::checkSprinkleSpans({ s1, bad }, 70).contains("overlap"));
    bad.firstLed = 12; bad.lastLed = 11;
    QVERIFY(!PixelPath::checkSprinkleSpans({ bad }, 70).isEmpty());
    bad.lastLed = 14; bad.point = 1.5f;
    QVERIFY(!PixelPath::checkSprinkleSpans({ bad }, 70).isEmpty());
}

void MonitorProperties_Test::sprinkleSpansRoundTrip()
{
    MonitorProperties mp;
    buildFountain(mp);
    FixtureRigProps rp;
    rp.pixelPath = PixelPath::SprinkleLoops;
    rp.sprinklePoints = 5;
    rp.sprinkleSpansPerPoint = 3;
    SprinkleSpan a, b;
    a.firstLed = 1; a.lastLed = 32; a.point = 0.1f;
    b.firstLed = 41; b.lastLed = 72; b.point = 0.3333f;
    rp.sprinkleSpans = { a, b };
    mp.setFixturePosition(7, 0, 0, QVector3D(1, 2, 0));
    mp.setFixtureRigProps(7, rp);
    FixtureRigProps plain;
    plain.pixelPath = PixelPath::SprinkleLoops;
    mp.setFixturePosition(8, 0, 0, QVector3D(1, 2, 0));
    mp.setFixtureRigProps(8, plain);

    QByteArray buf;
    QXmlStreamWriter writer(&buf);
    writer.writeStartDocument();
    mp.saveXML(&writer, nullptr);
    writer.writeEndDocument();
    QVERIFY(buf.contains("SprSpans=\"1-32@0.1000;41-72@0.3333\""));
    MonitorProperties mp2;
    QXmlStreamReader reader(buf);
    while (reader.readNextStartElement())
        if (reader.name() == QStringLiteral("Monitor"))
            QVERIFY(mp2.loadXML(reader, nullptr));
    const FixtureRigProps r2 = mp2.fixtureRigProps(7);
    QCOMPARE(r2.pixelPath, int(PixelPath::SprinkleLoops));
    QCOMPARE(r2.sprinklePoints, 5);
    QCOMPARE(r2.sprinkleSpansPerPoint, 3);
    QCOMPARE(r2.sprinkleSpans.size(), 2);
    QVERIFY(r2.sprinkleSpans == rp.sprinkleSpans);
    // The defaults write nothing and read back as the defaults.
    const FixtureRigProps r3 = mp2.fixtureRigProps(8);
    QCOMPARE(r3.sprinklePoints, 6);
    QCOMPARE(r3.sprinkleSpansPerPoint, 4);
    QVERIFY(r3.sprinkleSpans.isEmpty());
    QCOMPARE(buf.count("SprPts"), 1);
    // A broken entry is dropped, not misread.
    QCOMPARE(PixelPath::sprinkleSpansFromString("1-10@0.5;x;5@1;11-20@0.6").size(), 2);
}

/* Read Segments: a WLED's /json/state segments become the spans, in LED
   order, grouped spans-per-point to a place. No network here: canned JSON. */
/* Write Segments: spans become the request that makes them a WLED's
   segments -- one a span, every second reversed, the LEDs between them in
   none, the device's extra segments cleared -- or a refusal in words. */
void MonitorProperties_Test::sprinkleSpansToWledSegments()
{
    QVector<SprinkleSpan> spans;
    const int firsts[] = { 21, 1, 31, 45 }, lasts[] = { 30, 10, 40, 50 };   // out of order, gaps
    for (int k = 0; k < 4; ++k)
    {
        SprinkleSpan sp;
        sp.firstLed = firsts[k];
        sp.lastLed = lasts[k];
        spans << sp;
    }
    const QByteArray state = R"({"seg":[{"id":0,"start":0,"stop":30},{"id":1,"start":30,"stop":40},
        {"id":2,"start":40,"stop":45},{"id":3,"start":45,"stop":48},{"id":4,"start":48,"stop":49},
        {"id":5,"start":49,"stop":50}]})";
    QJsonObject req;
    QString error;
    QVERIFY(PixelPath::sprinkleSpansToWled(spans, state, 32, 50, req, &error));
    const QJsonArray seg = req.value("seg").toArray();
    QCOMPARE(seg.size(), 6);                        // 4 spans, 2 cleared
    const int starts[] = { 0, 20, 30, 44 }, stops[] = { 10, 30, 40, 50 };
    for (int g = 0; g < 4; ++g)
    {
        const QJsonObject o = seg.at(g).toObject();
        QCOMPARE(o.value("id").toInt(), g);
        QCOMPARE(o.value("start").toInt(), starts[g]);     // LED order; 11-20 dark
        QCOMPARE(o.value("stop").toInt(), stops[g]);       // exclusive
        QCOMPARE(o.value("rev").toBool(), g % 2 == 1);
        QCOMPARE(o.value("grp").toInt(), 1);
        QVERIFY(!o.contains("col") && !o.contains("fx"));  // its look is the show's
    }
    QCOMPARE(seg.at(4).toObject(), QJsonObject({ { "id", 4 }, { "stop", 0 } }));
    QCOMPARE(seg.at(5).toObject(), QJsonObject({ { "id", 5 }, { "stop", 0 } }));

    // Reading back what was written: it matches; and what differs, in words.
    QJsonArray back;
    for (int g = 0; g < 4; ++g)
        back << seg.at(g);
    QVERIFY(PixelPath::wledSegmentsDiffer(spans, QJsonDocument(QJsonObject{ { "seg", back } }).toJson()).isEmpty());
    QJsonObject third = back.at(2).toObject();
    third["stop"] = 39;
    back[2] = third;
    QJsonObject fourth = back.at(3).toObject();
    fourth["rev"] = false;
    back[3] = fourth;
    QCOMPARE(PixelPath::wledSegmentsDiffer(spans, QJsonDocument(QJsonObject{ { "seg", back } }).toJson()),
             QStringList({ "Segment 3 is LEDs 31 to 39, not 31 to 40.", "Segment 4 is not reversed." }));
    QVERIFY(!PixelPath::wledSegmentsDiffer(spans.mid(0, 2), QJsonDocument(QJsonObject{ { "seg", back } }).toJson())
                 .first().isEmpty());

    // Refused: past what it keeps (pointing to 2D), past its LEDs, none, overlapping.
    QVERIFY(!PixelPath::sprinkleSpansToWled(spans, state, 3, 50, req, &error));
    QVERIFY(error.contains("at most 3 segments") && error.contains("ledmap"));
    QVERIFY(req.isEmpty());
    QVERIFY(!PixelPath::sprinkleSpansToWled(spans, state, 32, 30, req, &error));
    QVERIFY(error.contains("drives 30 LEDs"));
    QVERIFY(!PixelPath::sprinkleSpansToWled({}, state, 32, 50, req, &error));
    spans[1].lastLed = 25;
    QVERIFY(!PixelPath::sprinkleSpansToWled(spans, state, 32, 50, req, &error));
    QVERIFY(error.contains("overlap"));
    // Not known (0): not held against it; a device with fewer segments, nothing cleared.
    spans[1].lastLed = 10;
    QVERIFY(PixelPath::sprinkleSpansToWled(spans, R"({"seg":[{"id":0,"start":0,"stop":30}]})", 0, 0, req));
    QCOMPARE(req.value("seg").toArray().size(), 4);
}

void MonitorProperties_Test::sprinkleSpansFromWledSegments()
{
    const QByteArray state = R"({"on":true,"bri":128,"seg":[
        {"id":0,"start":0,"stop":30,"len":30,"rev":false},
        {"id":2,"start":70,"stop":100,"len":30,"rev":true},
        {"id":1,"start":30,"stop":60,"len":30,"rev":true},
        {"id":3,"start":100,"stop":130,"len":30,"rev":false},
        {"id":4,"start":0,"stop":0}
    ]})";
    QVector<SprinkleSpan> spans;
    int points = 0;
    QString error;
    QList<int> notReversed;
    QVERIFY(PixelPath::sprinkleSpansFromWled(state, 2, spans, points, &error, &notReversed));
    QCOMPARE(spans.size(), 4);
    QCOMPARE(points, 2);
    QCOMPARE(spans.at(0).firstLed, 1);  QCOMPARE(spans.at(0).lastLed, 30);
    QCOMPARE(spans.at(1).firstLed, 31); QCOMPARE(spans.at(1).lastLed, 60);
    QCOMPARE(spans.at(2).firstLed, 71); QCOMPARE(spans.at(2).lastLed, 100);   // 61-70 run on
    QCOMPARE(spans.at(3).firstLed, 101); QCOMPARE(spans.at(3).lastLed, 130);
    QCOMPARE(spans.at(0).point, 0.25f);
    QCOMPARE(spans.at(1).point, 0.25f);
    QCOMPARE(spans.at(2).point, 0.75f);
    // The third (70-100) is reversed and the fourth not: both the wrong way.
    QCOMPARE(notReversed, QList<int>({ 3, 4 }));
    QVERIFY(PixelPath::checkSprinkleSpans(spans, 130).isEmpty());

    // /json carries it under "state".
    QVERIFY(PixelPath::sprinkleSpansFromWled(QByteArray(R"({"state":{"seg":[{"start":0,"stop":10}]},"info":{}})"),
                                             4, spans, points));
    QCOMPARE(spans.size(), 1);
    QCOMPARE(points, 1);
    QCOMPARE(spans.first().point, 0.5f);

    // Not a WLED, or one with nothing set up: an error, no spans.
    QVERIFY(!PixelPath::sprinkleSpansFromWled("<html>nope</html>", 2, spans, points, &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(spans.isEmpty());
    error.clear();
    QVERIFY(!PixelPath::sprinkleSpansFromWled(R"({"seg":[]})", 2, spans, points, &error));
    QVERIFY(!error.isEmpty());
}

/****************************************************************************
 * The house below the stage deck
 ****************************************************************************/

void MonitorProperties_Test::houseAreaFloorsAndStacking()
{
    MonitorProperties mp;
    // No house: the ground is the deck everywhere, as every show was.
    QCOMPARE(mp.groundHeightAt(3.0f, 12.0f), 0.0f);
    QCOMPARE(mp.lowestGround(), 0.0f);

    // A flat house floor 3' 6" (1.067 m) below the deck, downstage of it.
    const quint32 flat = mp.addHouseArea(HouseArea::Flat, 0.0f, 8.0f);
    HouseArea a = mp.houseArea(flat);
    QCOMPARE(a.name, QString("House floor"));
    a.width = 12.0f;
    a.depth = 10.0f;
    a.height = -1.067f;
    mp.setHouseArea(a);
    QCOMPARE(mp.groundHeightAt(6.0f, 4.0f), 0.0f);          // on stage: the deck
    QCOMPARE(mp.groundHeightAt(6.0f, 12.0f), -1.067f);      // in the house
    QCOMPARE(mp.lowestGround(), -1.067f);

    // A pit cut into it, added later: on top where they overlap.
    const quint32 pit = mp.addHouseArea(HouseArea::Pit, 2.0f, 8.0f);
    HouseArea p = mp.houseArea(pit);
    QCOMPARE(p.name, QString("Orchestra pit"));
    p.width = 8.0f;
    p.depth = 3.0f;
    p.height = -2.5f;
    mp.setHouseArea(p);
    QCOMPARE(mp.groundHeightAt(6.0f, 9.0f), -2.5f);         // in the pit
    QCOMPARE(mp.groundHeightAt(6.0f, 12.0f), -1.067f);      // behind it
    QCOMPARE(mp.groundHeightAt(1.0f, 9.0f), -1.067f);       // beside it
    QCOMPARE(mp.lowestGround(), -2.5f);

    // A rake: from its front edge (nearest the stage) to its back.
    HouseArea r;
    r.id = mp.nextHouseAreaId();
    r.kind = HouseArea::Rake;
    r.x = 20.0f; r.y = 0.0f; r.width = 4.0f; r.depth = 10.0f;
    r.height = -1.0f;
    r.backHeight = 1.0f;
    mp.setHouseArea(r);
    QCOMPARE(mp.groundHeightAt(22.0f, 0.0f), -1.0f);
    QVERIFY(qAbs(mp.groundHeightAt(22.0f, 5.0f)) < 1e-6f);
    QCOMPARE(mp.groundHeightAt(22.0f, 10.0f), 1.0f);
    // Its floor leans back toward the stage (-Y).
    QVERIFY(mp.houseArea(r.id).normal().y() < 0.0f);

    // Removed, the deck is back.
    mp.removeHouseArea(pit);
    QCOMPARE(mp.groundHeightAt(6.0f, 9.0f), -1.067f);
    QVERIFY(!mp.hasHouseArea(pit));
    // In id order whatever order they are set in.
    QCOMPARE(mp.houseAreas().first().id, flat);
}

void MonitorProperties_Test::houseAreasRoundTrip()
{
    auto roundTrip = [](const MonitorProperties &mp, QByteArray *xml = nullptr) {
        QByteArray buf;
        QXmlStreamWriter writer(&buf);
        writer.writeStartDocument();
        const_cast<MonitorProperties &>(mp).saveXML(&writer, nullptr);
        writer.writeEndDocument();
        if (xml != nullptr)
            *xml = buf;
        MonitorProperties *mp2 = new MonitorProperties;
        QXmlStreamReader reader(buf);
        while (reader.readNextStartElement())
            if (reader.name() == QStringLiteral("Monitor"))
                mp2->loadXML(reader, nullptr);
        return mp2;
    };

    // A show without a house writes none: the file is as it was.
    MonitorProperties none;
    QByteArray xml;
    delete roundTrip(none, &xml);
    QVERIFY(!xml.contains("HouseArea"));

    MonitorProperties mp;
    const quint32 flat = mp.addHouseArea(HouseArea::Flat, -1.0f, 9.0f);
    const quint32 rake = mp.addHouseArea(HouseArea::Rake, 0.5f, 12.0f);
    HouseArea r = mp.houseArea(rake);
    r.name = QStringLiteral("Balcony rake");
    r.height = -0.75f;
    r.backHeight = 2.25f;
    mp.setHouseArea(r);
    MonitorProperties *mp2 = roundTrip(mp, &xml);
    QVERIFY(xml.contains("<HouseArea"));
    QCOMPARE(mp2->houseAreas().count(), 2);
    QVERIFY(mp2->houseArea(flat) == mp.houseArea(flat));
    QVERIFY(mp2->houseArea(rake) == mp.houseArea(rake));
    QCOMPARE(mp2->houseArea(rake).name, QString("Balcony rake"));
    QCOMPARE(mp2->houseArea(rake).backHeight, 2.25f);
    // A reset clears them.
    mp2->reset();
    QVERIFY(mp2->houseAreas().isEmpty());
    delete mp2;
}

void MonitorProperties_Test::platformsAndTargetsStandOnTheHouseFloor()
{
    MonitorProperties mp;
    // A riser on the stage deck: from 0, as ever.
    StagePlatform *onStage = mp.addPlatform();
    onStage->setOriginX(1.0f); onStage->setOriginY(1.0f);
    onStage->setWidth(2.0f); onStage->setDepth(1.0f); onStage->setHeight(0.4f);
    // A riser on the house floor, downstage.
    StagePlatform *inHouse = mp.addPlatform();
    inHouse->setOriginX(1.0f); inHouse->setOriginY(11.0f);
    inHouse->setWidth(2.0f); inHouse->setDepth(1.0f); inHouse->setHeight(0.4f);
    QCOMPARE(mp.platformBaseZ(inHouse->id()), 0.0f);     // no house yet
    QCOMPARE(mp.platformHeightAt(2.0f, 11.5f), 0.4f);

    const quint32 id = mp.addHouseArea(HouseArea::Flat, 0.0f, 8.0f);
    HouseArea a = mp.houseArea(id);
    a.width = 10.0f; a.depth = 10.0f; a.height = -1.0f;
    mp.setHouseArea(a);

    QCOMPARE(mp.platformBaseZ(onStage->id()), 0.0f);
    QCOMPARE(mp.platformHeightAt(2.0f, 1.5f), 0.4f);
    QCOMPARE(mp.platformBaseZ(inHouse->id()), -1.0f);
    QVERIFY(qAbs(mp.platformHeightAt(2.0f, 11.5f) - (-0.6f)) < 1e-6f);
    // Bare house floor, and bare deck.
    QCOMPARE(mp.platformHeightAt(5.0f, 15.0f), -1.0f);
    QCOMPARE(mp.platformHeightAt(5.0f, 5.0f), 0.0f);

    // A box on the house riser rides that riser's top.
    StagePlatform *box = mp.addPlatform();
    box->setOriginX(1.2f); box->setOriginY(11.2f);
    box->setWidth(0.5f); box->setDepth(0.5f); box->setHeight(0.2f);
    QVERIFY(qAbs(mp.platformBaseZ(box->id()) - (-0.6f)) < 1e-6f);

    // A person standing in the house stands on its floor.
    StageTarget *t = mp.addStageTarget();
    t->setName(QStringLiteral("Usher"));
    t->setPosition(QVector3D(6.0f, 14.0f, 0.0f));
    t->setKind(StageTarget::Kind::Person);
    const QVector3D inHouseAim = mp.targetAimPoint(t, true);
    t->setPosition(QVector3D(6.0f, 4.0f, 0.0f));          // the same person on the deck
    const QVector3D onDeckAim = mp.targetAimPoint(t, true);
    QVERIFY(onDeckAim.z() > 0.5f);                        // a chest, above the deck
    QVERIFY(qAbs((inHouseAim.z() - onDeckAim.z()) - (-1.0f)) < 1e-5f);   // a metre lower
}

void MonitorProperties_Test::groundRayHitFindsDeckHouseAndWalls()
{
    MonitorProperties mp;
    double t = 0.0;
    QVector3D n;
    // No house: the deck plane, exactly what the views always used.
    QVERIFY(mp.groundRayHit(QVector3D(0, 0, 6), QVector3D(0, 0.6f, -0.8f), 1e-6, 100.0, t, &n));
    QVERIFY(qAbs(t - 7.5) < 1e-5);
    QCOMPARE(n, QVector3D(0, 0, 1));
    QVERIFY(!mp.groundRayHit(QVector3D(0, 0, 6), QVector3D(0, 0, 1), 1e-6, 100.0, t));

    // A house floor 1 m down from y = 8 on.
    const quint32 id = mp.addHouseArea(HouseArea::Flat, -10.0f, 8.0f);
    HouseArea a = mp.houseArea(id);
    a.width = 20.0f; a.depth = 20.0f; a.height = -1.0f;
    mp.setHouseArea(a);

    // Straight down on the stage: the deck.
    QVERIFY(mp.groundRayHit(QVector3D(0, 2, 6), QVector3D(0, 0, -1), 1e-6, 100.0, t));
    QVERIFY(qAbs(t - 6.0) < 1e-5);
    // Straight down in the house: its floor, a metre further.
    QVERIFY(mp.groundRayHit(QVector3D(0, 12, 6), QVector3D(0, 0, -1), 1e-6, 100.0, t, &n));
    QVERIFY(qAbs(t - 7.0) < 1e-5);
    QCOMPARE(n, QVector3D(0, 0, 1));

    // A front light in the house, level, toward the stage at chest height
    // below the deck: it meets the face of the stage at y = 8.
    QVERIFY(mp.groundRayHit(QVector3D(0, 15, -0.5f), QVector3D(0, -1, 0), 1e-6, 100.0, t, &n));
    QVERIFY(qAbs(t - 7.0) < 1e-4);
    QCOMPARE(n, QVector3D(0, 1, 0));                      // facing the house

    // A beam from the rig over the stage edge that would have stopped in
    // mid-air at deck height over the seats now lands on the house floor.
    const QVector3D apex(0, 4, 6);
    const QVector3D dir = QVector3D(0, 5, -6).normalized();   // reaches z = 0 at y = 9
    QVERIFY(mp.groundRayHit(apex, dir, 1e-6, 100.0, t));
    const QVector3D land = apex + dir * float(t);
    QVERIFY(qAbs(land.z() - (-1.0f)) < 1e-4f);
    QVERIFY(land.y() > 9.0f);

    // A pit: a beam down into it stops on its floor, or on its far wall.
    HouseArea pit;
    pit.id = mp.nextHouseAreaId();
    pit.kind = HouseArea::Pit;
    pit.x = -4.0f; pit.y = 8.0f; pit.width = 8.0f; pit.depth = 2.0f; pit.height = -3.0f;
    mp.setHouseArea(pit);
    QVERIFY(mp.groundRayHit(QVector3D(0, 9, 6), QVector3D(0, 0, -1), 1e-6, 100.0, t));
    QVERIFY(qAbs(t - 9.0) < 1e-5);
    // At 45 degrees, downstage: in at the top of the pit, on to its far wall.
    const QVector3D steep = QVector3D(0, 1, -1).normalized();
    QVERIFY(mp.groundRayHit(QVector3D(0, 4.5f, 4), steep, 1e-6, 100.0, t, &n));
    const QVector3D wall = QVector3D(0, 4.5f, 4) + steep * float(t);
    QVERIFY(qAbs(wall.y() - 10.0f) < 1e-3f);              // the pit's back wall
    QVERIFY(wall.z() < -1.0f && wall.z() > -3.0f);        // between the pit floor and the house floor
    QCOMPARE(n, QVector3D(0, -1, 0));
}
