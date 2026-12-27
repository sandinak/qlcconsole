/*
  Q Light Controller Plus
  groupmasters_test.cpp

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

#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QBuffer>
#include <QtTest>

#include "../common/stdprelude.h"
#define private public
#define protected public
#include "universe.h"
#include "mastertimer.h"
#undef private
#undef protected

#include "groupmasters_test.h"
#include "inputoutputmap.h"
#include "groupmasters.h"
#include "controlmap.h"
#include "fixturegroup.h"
#include "mastertimer.h"
#include "parkeffect.h"
#include "collection.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "qlcfile.h"
#include "fixture.h"
#include "scene.h"
#include "doc.h"

#include "../common/resource_paths.h"

namespace
{
const quint32 kDimmer = 1;      // MAC250+ Mode 1
const quint32 kPan = 7;
const int kMoverStride = 20;    // movers at 0, 20, 40
const int kPackAt = 100;        // the dimmer pack's first channel

int out(Universe *u, int address)
{
    return uchar(u->postGMValues()->at(address));
}
}

void GroupMasters_Test::init()
{
    m_doc = new Doc(this);
    QDir dir(INTERNAL_FIXTUREDIR);
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtFixture));
    QVERIFY(m_doc->fixtureDefCache()->loadMap(dir));
    QLCFixtureDef *def = m_doc->fixtureDefCache()->fixtureDef("Martin", "MAC250+");
    QVERIFY(def != nullptr);
    QLCFixtureMode *mode = def->mode("Mode 1");
    QVERIFY(mode != nullptr);

    m_movers.clear();
    for (int i = 0; i < 3; ++i)
    {
        Fixture *fxi = new Fixture(m_doc);
        fxi->setName(QString("Mover %1").arg(i + 1));
        fxi->setFixtureDefinition(def, mode);
        fxi->setUniverse(0);
        fxi->setAddress(quint32(i * kMoverStride));
        QVERIFY(m_doc->addFixture(fxi));
        m_movers << fxi->id();
    }
    Fixture *pack = new Fixture(m_doc);
    pack->setName("Pack");
    pack->setUniverse(0);
    pack->setAddress(kPackAt);
    pack->setChannels(4);
    QVERIFY(m_doc->addFixture(pack));
    QCOMPARE(pack->heads(), 4);
    m_pack = pack->id();
}

void GroupMasters_Test::cleanup()
{
    for (Function *f : m_doc->functions())
        f->stop(FunctionParent::master());
    frame(3);
    delete m_doc;
    m_doc = nullptr;
}

void GroupMasters_Test::frame(int frames)
{
    for (int i = 0; i < frames; ++i)
    {
        m_doc->masterTimer()->timerTick();
        for (Universe *u : m_doc->inputOutputMap()->universes())
            u->processFaders();
    }
}

Universe *GroupMasters_Test::uni() const
{
    return m_doc->inputOutputMap()->universes().first();
}

FixtureGroup *GroupMasters_Test::group(const QString &name, const QList<quint32> &fixtures, int level)
{
    FixtureGroup *grp = new FixtureGroup(m_doc);
    grp->setName(name);
    grp->setSize(QSize(8, 1));
    m_doc->addFixtureGroup(grp);
    for (quint32 id : fixtures)
        grp->assignFixture(id);
    if (level >= 0)
    {
        grp->setMaster(true);
        grp->setMasterLevel(uchar(level));
    }
    m_doc->groupMasters()->rebuild();
    return grp;
}

Scene *GroupMasters_Test::look(const QList<quint32> &fixtures, uchar dimmer, uchar pan)
{
    Scene *s = new Scene(m_doc);
    for (quint32 id : fixtures)
    {
        if (id == m_pack)
        {
            for (quint32 ch = 0; ch < 4; ++ch)
                s->setValue(id, ch, dimmer);
            continue;
        }
        s->setValue(id, kDimmer, dimmer);
        s->setValue(id, kPan, pan);
    }
    s->setFadeInSpeed(0);
    s->setFadeOutSpeed(0);
    m_doc->addFunction(s);
    return s;
}

/* The brief: a cue at full with its group's master at 50% gives half the
   intensity; its position (LTP) is untouched; a fixture outside the group
   is untouched; and what the faders hold (pre-GM) is the cue's, so
   nothing that reads under the master sees it. */
void GroupMasters_Test::aCueAtFullUnderAHalfMasterIsHalf()
{
    FixtureGroup *front = group("Front", { m_movers[0], m_movers[1] }, 128);
    QCOMPARE(m_doc->groupMasters()->groups(), QList<FixtureGroup *>() << front);
    Scene *s = look(m_movers, 255, 200);
    s->start(m_doc->masterTimer(), FunctionParent::master());
    frame(3);

    QCOMPARE(out(uni(), kDimmer), 128);
    QCOMPARE(out(uni(), kMoverStride + kDimmer), 128);
    QCOMPARE(out(uni(), kPan), 200);                          // LTP: as the cue says
    QCOMPARE(out(uni(), 2 * kMoverStride + kDimmer), 255);    // not in the group
    QCOMPARE(int(uchar(uni()->preGMValues().at(kDimmer))), 255);

    // At full the master changes nothing; at 0 the group is dark, still aimed.
    front->setMasterLevel(255);
    frame();
    QCOMPARE(out(uni(), kDimmer), 255);
    front->setMasterLevel(0);
    frame();
    QCOMPARE(out(uni(), kDimmer), 0);
    QCOMPARE(out(uni(), kPan), 200);

    // A group without a master: its level does nothing.
    front->setMaster(false);
    frame();
    QCOMPARE(out(uni(), kDimmer), 255);
    QVERIFY(m_doc->groupMasters()->groups().isEmpty());
}

/* A fader moved while nothing new is written still reaches the output:
   the universe works the channels it changed out again at once, as it does
   for a Grand Master move. */
void GroupMasters_Test::aMasterMovesTheStageWithoutAFrame()
{
    FixtureGroup *front = group("Front", { m_movers[0] }, 255);
    Scene *s = look({ m_movers[0] }, 200, 10);
    s->start(m_doc->masterTimer(), FunctionParent::master());
    frame(3);
    QCOMPARE(out(uni(), kDimmer), 200);
    front->setMasterLevel(64);
    QCOMPARE(out(uni(), kDimmer), 50);
    QCOMPARE(int(uni()->groupMaster(kDimmer)), 64);
    QCOMPARE(int(uni()->groupMaster(kPan)), 64);       // marked; the universe leaves LTP be
    QCOMPARE(out(uni(), kPan), 10);
}

void GroupMasters_Test::theGrandMasterMultipliesWithIt()
{
    group("Front", { m_movers[0] }, 128);
    Scene *s = look({ m_movers[0] }, 255, 10);
    s->start(m_doc->masterTimer(), FunctionParent::master());
    m_doc->inputOutputMap()->setGrandMasterValue(128);
    frame(3);
    QCOMPARE(out(uni(), kDimmer), 64);
    m_doc->inputOutputMap()->setGrandMasterValue(255);
    frame();
    QCOMPARE(out(uni(), kDimmer), 128);
}

/* Bench X7 (build 6334): a Flash (an X-Touch MUTE, a pad, a Flash a Group
   job) is "the group's lights at full while held", but a group master under
   it scaled it too: with the group's fader at the bottom (or the show's
   118 of 255) the flash came out dark or dim. It goes to full whatever the
   master says -- the Grand Master still applies -- and the master is back
   the moment it is let go. */
void GroupMasters_Test::aFlashIsAtFullWhateverTheGroupMasterSays()
{
    FixtureGroup *front = group("Front", { m_movers[0] }, 64);
    FixtureGroup *back = group("Back", { m_movers[1] }, 255);
    ControlMap *cm = m_doc->controlMap();
    Scene *s = look({ m_movers[0], m_movers[1] }, 200, 10);
    s->start(m_doc->masterTimer(), FunctionParent::master());
    frame(3);
    QCOMPARE(out(uni(), kDimmer), 50);                      // 200 under a 64/255 master

    cm->setGroupFlash(front->id(), true);
    frame(3);
    QVERIFY(cm->isFlashing(front->id()));
    QCOMPARE(out(uni(), kDimmer), 255);                     // full, not 64
    QCOMPARE(out(uni(), kMoverStride + kDimmer), 200);      // the other group is as it was
    cm->setGroupFlash(front->id(), false);
    frame(3);
    QCOMPARE(out(uni(), kDimmer), 50);                      // the master is back

    // With the master all the way down (the fader at the bottom): still full while held.
    front->setMasterLevel(0);
    frame(3);
    QCOMPARE(out(uni(), kDimmer), 0);
    cm->setGroupFlash(front->id(), true);
    frame(3);
    QCOMPARE(out(uni(), kDimmer), 255);
    // The Grand Master still has its say over a Flash.
    m_doc->inputOutputMap()->setGrandMasterValue(128);
    frame(3);
    QCOMPARE(out(uni(), kDimmer), 128);
    m_doc->inputOutputMap()->setGrandMasterValue(255);
    // A flash of a group without a master changes nothing about another group's.
    cm->setGroupFlash(back->id(), true);
    frame(3);
    QCOMPARE(out(uni(), kDimmer), 255);
    cm->setGroupFlash(front->id(), false);
    cm->setGroupFlash(back->id(), false);
    frame(3);
    QCOMPARE(out(uni(), kDimmer), 0);
}

/* Bench XT5 (0.7, 2026-12-15): "shouldn't MUTE black out, not full?" A
   board's MUTE takes its strip's group to black, as a mixer's mute: the
   group's intensity is at 0 whatever its master or the cue says, with or
   without a master of its own; its other channels (pan) are untouched; the
   other groups are as they were. A Flash held over a mute is seen (the
   hand on the key is the latest word), and the mute is back after it. A
   deleted group, or a new show, lets go of its mute. */
void GroupMasters_Test::aMutedGroupIsDarkWhateverItsMaster()
{
    FixtureGroup *front = group("Front", { m_movers[0] }, 255);
    FixtureGroup *plain = group("Plain", { m_movers[1] });       // no master of its own
    GroupMasters *gm = m_doc->groupMasters();
    ControlMap *cm = m_doc->controlMap();
    QSignalSpy muted(gm, &GroupMasters::mutedChanged);
    Scene *s = look({ m_movers[0], m_movers[1], m_movers[2] }, 200, 10);
    s->start(m_doc->masterTimer(), FunctionParent::master());
    frame(3);
    QCOMPARE(out(uni(), kDimmer), 200);

    gm->setMuted(front->id(), true);
    QVERIFY(gm->isMuted(front->id()));
    QCOMPARE(muted.count(), 1);
    frame();                                                    // at once: a hand on a key
    QCOMPARE(out(uni(), kDimmer), 0);
    QCOMPARE(out(uni(), kPan), 10);                             // only the intensity
    QCOMPARE(out(uni(), kMoverStride + kDimmer), 200);          // the others as they were
    gm->setMuted(front->id(), true);                            // again: nothing new
    QCOMPARE(muted.count(), 1);

    // A group with no master is muted too.
    gm->setMuted(plain->id(), true);
    frame();
    QCOMPARE(out(uni(), kMoverStride + kDimmer), 0);
    QCOMPARE(out(uni(), 2 * kMoverStride + kDimmer), 200);
    QCOMPARE(gm->mutedGroups(), QSet<quint32>({ front->id(), plain->id() }));

    // A Flash over a mute is seen while it is held; the mute is back after.
    cm->setGroupFlash(front->id(), true);
    frame(3);
    QCOMPARE(out(uni(), kDimmer), 255);
    cm->setGroupFlash(front->id(), false);
    frame(3);
    QCOMPARE(out(uni(), kDimmer), 0);

    // Unmuted: the cue under its master again.
    front->setMasterLevel(128);
    gm->setMuted(front->id(), false);
    frame();
    QCOMPARE(out(uni(), kDimmer), 100);
    QVERIFY(!gm->isMuted(front->id()));

    // A deleted group lets go of its mute.
    m_doc->deleteFixtureGroup(plain->id());
    QCoreApplication::processEvents();
    frame();
    QVERIFY(gm->mutedGroups().isEmpty());
    QCOMPARE(out(uni(), kMoverStride + kDimmer), 200);

    // A cleared show keeps no mute.
    gm->setMuted(front->id(), true);
    QVERIFY(!gm->mutedGroups().isEmpty());
    s->stop(FunctionParent::master());
    frame(3);
    m_doc->clearContents();
    QCoreApplication::processEvents();
    QVERIFY(gm->mutedGroups().isEmpty());
}

/* An override hit wins over the show on its channels, and a master scales
   what it sends too: "house to full" under a half master is half. */
void GroupMasters_Test::anOverrideHitIsScaledToo()
{
    FixtureGroup *front = group("Front", { m_movers[0] }, 128);
    Scene *base = look({ m_movers[0] }, 100, 10);
    Scene *flood = look({ m_movers[0] }, 255, 90);
    Collection *hit = new Collection(m_doc);
    hit->addFunction(flood->id());
    hit->setHitOverride(true);
    hit->setHitFades(0, 0);
    m_doc->addFunction(hit);

    base->start(m_doc->masterTimer(), FunctionParent::master());
    frame(3);
    QCOMPARE(out(uni(), kDimmer), 50);
    hit->start(m_doc->masterTimer(), FunctionParent::master());
    frame(4);
    QCOMPARE(int(uchar(uni()->preGMValues().at(kDimmer))), 255);
    QCOMPARE(out(uni(), kDimmer), 128);
    QCOMPARE(out(uni(), kPan), 90);

    front->setMasterLevel(255);
    QCOMPARE(out(uni(), kDimmer), 255);
    front->setMasterLevel(128);
    hit->stop(FunctionParent::master());
    frame(4);
    QCOMPARE(out(uni(), kDimmer), 50);                 // back to the show, still mastered
}

/* decided (can change): a head in two mastered groups is scaled by both,
   multiplied, as a master and the Grand Master are; a group that holds the
   same head twice still scales it once. */
void GroupMasters_Test::overlappingGroupsMultiply()
{
    group("All", { m_movers[0], m_movers[1] }, 128);
    FixtureGroup *sl = group("Stage left", { m_movers[1] }, 128);
    Scene *s = look({ m_movers[0], m_movers[1] }, 255, 0);
    s->start(m_doc->masterTimer(), FunctionParent::master());
    frame(3);
    QCOMPARE(out(uni(), kDimmer), 128);
    QCOMPARE(out(uni(), kMoverStride + kDimmer), 64);

    sl->setMasterLevel(0);
    QCOMPARE(out(uni(), kDimmer), 128);
    QCOMPARE(out(uni(), kMoverStride + kDimmer), 0);
    sl->setMasterLevel(255);
    QCOMPARE(out(uni(), kMoverStride + kDimmer), 128);
}

/* A group of some heads of a fixture: those heads, not the others. */
void GroupMasters_Test::partOfAFixtureLeavesItsOtherHeads()
{
    FixtureGroup *grp = new FixtureGroup(m_doc);
    grp->setName("Pack 1-2");
    grp->setSize(QSize(4, 1));
    m_doc->addFixtureGroup(grp);
    QVERIFY(grp->assignHead(QLCPoint(0, 0), GroupHead(m_pack, 0)));
    QVERIFY(grp->assignHead(QLCPoint(1, 0), GroupHead(m_pack, 1)));
    grp->setMaster(true);
    grp->setMasterLevel(128);

    Scene *s = look({ m_pack }, 255, 0);
    s->start(m_doc->masterTimer(), FunctionParent::master());
    frame(3);
    QCOMPARE(out(uni(), kPackAt), 128);
    QCOMPARE(out(uni(), kPackAt + 1), 128);
    QCOMPARE(out(uni(), kPackAt + 2), 255);
    QCOMPARE(out(uni(), kPackAt + 3), 255);
}

/* decided (can change): a master leaves what the Grand Master leaves: a
   parked channel sends its park, an Ignore-GM channel its level. */
void GroupMasters_Test::parkAndIgnoreGmAreNotScaled()
{
    group("Front", { m_movers[0], m_movers[1] }, 128);
    Scene *s = look({ m_movers[0], m_movers[1] }, 255, 0);
    s->start(m_doc->masterTimer(), FunctionParent::master());

    QByteArray rules(UNIVERSE_SIZE, char(0));
    rules[kMoverStride + kDimmer] = char(Universe::GMExempt);
    uni()->setOutputRules(rules);

    ParkEffect park(m_doc);
    park.parkFixture(m_movers[0], { { kDimmer, 200 } });
    frame(3);
    QCOMPARE(out(uni(), kDimmer), 200);
    QCOMPARE(out(uni(), kMoverStride + kDimmer), 255);
    park.unparkAll();
    frame(2);
    QCOMPARE(out(uni(), kDimmer), 128);
}

/* Saved with the group: on, with its level. Absent (a group saved before,
   or by QLC+ 4): no master. */
void GroupMasters_Test::saveAndLoad()
{
    FixtureGroup *front = group("Front", { m_movers[0] }, 90);
    FixtureGroup *plain = group("Plain", { m_movers[1] });

    auto roundTrip = [this](FixtureGroup *grp) {
        QBuffer buffer;
        buffer.open(QIODevice::WriteOnly | QIODevice::Text);
        QXmlStreamWriter xmlWriter(&buffer);
        grp->saveXML(&xmlWriter);
        xmlWriter.setDevice(nullptr);
        buffer.close();
        const QByteArray xml = buffer.data();
        buffer.open(QIODevice::ReadOnly | QIODevice::Text);
        QXmlStreamReader xmlReader(&buffer);
        xmlReader.readNextStartElement();
        FixtureGroup *back = new FixtureGroup(m_doc);
        back->loadXML(xmlReader);
        return qMakePair(back, xml);
    };

    auto a = roundTrip(front);
    QVERIFY(a.second.contains("<Master Level=\"90\"/>"));
    QVERIFY(a.first->hasMaster());
    QCOMPARE(int(a.first->masterLevel()), 90);
    delete a.first;

    auto b = roundTrip(plain);
    QVERIFY(!b.second.contains("Master"));
    QVERIFY(!b.first->hasMaster());
    QCOMPARE(int(b.first->masterLevel()), 255);
    delete b.first;

    // A master with no level said is at full.
    QByteArray xml("<FixtureGroup ID=\"7\"><Name>X</Name><Master/></FixtureGroup>");
    QBuffer in(&xml);
    in.open(QIODevice::ReadOnly);
    QXmlStreamReader r(&in);
    r.readNextStartElement();
    FixtureGroup g(m_doc);
    QVERIFY(g.loadXML(r));
    QVERIFY(g.hasMaster());
    QCOMPARE(int(g.masterLevel()), 255);

    // A copy keeps it.
    FixtureGroup copy(m_doc);
    copy.copyFrom(front);
    QVERIFY(copy.hasMaster());
    QCOMPARE(int(copy.masterLevel()), 90);
}

/* A group deleted, or emptied, takes its master off the stage. */
void GroupMasters_Test::aDeletedGroupLetsGo()
{
    FixtureGroup *front = group("Front", { m_movers[0] }, 128);
    Scene *s = look({ m_movers[0] }, 255, 0);
    s->start(m_doc->masterTimer(), FunctionParent::master());
    frame(3);
    QCOMPARE(out(uni(), kDimmer), 128);
    front->resignFixture(m_movers[0]);
    QCoreApplication::processEvents();      // an edit: coalesced
    frame();
    QCOMPARE(out(uni(), kDimmer), 255);

    front->assignFixture(m_movers[0]);
    QCoreApplication::processEvents();
    frame();
    QCOMPARE(out(uni(), kDimmer), 128);
    m_doc->deleteFixtureGroup(front->id());
    QCoreApplication::processEvents();
    frame();
    QCOMPARE(out(uni(), kDimmer), 255);
    QCOMPARE(int(uni()->groupMaster(kDimmer)), 255);
}

/* 0.4.0 Group masters "saved with the show": after New + Open of the saved file the
   master is still on the stage -- a cue at full comes out at the master's level. */
void GroupMasters_Test::aReopenedShowStillScalesByItsMaster()
{
    group("Front", { m_movers[0] }, 128);
    group("Plain", { m_movers[1] });
    Scene *s = look({ m_movers[0], m_movers[1] }, 255, 0);
    const quint32 sceneId = s->id();
    s->start(m_doc->masterTimer(), FunctionParent::master());
    frame(3);
    QCOMPARE(out(uni(), kDimmer), 128);
    QCOMPARE(out(uni(), kMoverStride + kDimmer), 255);
    s->stop(FunctionParent::master());
    frame(3);

    QByteArray xml;
    {
        QBuffer buffer(&xml);
        buffer.open(QIODevice::WriteOnly | QIODevice::Text);
        QXmlStreamWriter w(&buffer);
        w.writeStartElement("TestRoot");
        QVERIFY(m_doc->saveXML(&w));
        w.writeEndDocument();
    }

    m_doc->clearContents();                     // New
    QCoreApplication::processEvents();
    frame(3);
    QVERIFY(m_doc->function(sceneId) == nullptr);
    QCOMPARE(int(uni()->groupMaster(kDimmer)), 255);

    QXmlStreamReader r(xml);
    r.readNextStartElement();                   // TestRoot
    r.readNextStartElement();                   // Engine
    QVERIFY(m_doc->loadXML(r));                 // Open
    QCoreApplication::processEvents();
    Function *again = m_doc->function(sceneId);
    QVERIFY(again != nullptr);
    again->start(m_doc->masterTimer(), FunctionParent::master());
    frame(3);
    QCOMPARE(out(uni(), kDimmer), 128);                          // scaled by the loaded master
    QCOMPARE(out(uni(), kMoverStride + kDimmer), 255);           // the plain group is not
    QCOMPARE(int(uni()->groupMaster(kDimmer)), 128);
}

QTEST_GUILESS_MAIN(GroupMasters_Test)
