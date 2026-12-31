/*
  Q Light Controller Plus - Test Unit
  simpledeskengine_test.cpp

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

#include <QSignalSpy>
#include <QTreeView>
#include "../../../engine/test/common/stdprelude.h"
#define protected public
#define private public
#include "simpledeskengine.h"
#include "inputoutputmap.h"
#include "showstatus.h"
#include "simpledesk.h"
#include "virtualconsole.h"
#include "doc.h"
#include "cue.h"
#include "cuestack.h"
#undef protected
#undef private

#include <QBuffer>
#include <QScopeGuard>
#include <QXmlStreamWriter>
#include <QXmlStreamReader>
#include "fixture.h"
#include "universe.h"
#include "genericfader.h"
#include "fadechannel.h"
#include "mastertimer.h"
#include "qlcfixturemode.h"
#include "qlcfixturedef.h"
#include "qlcchannel.h"
#include "simpledeskengine_test.h"

void SimpleDeskEngine_Test::init()
{
    m_doc = new Doc(this);
}

void SimpleDeskEngine_Test::cleanup()
{
    delete m_doc;
}

void SimpleDeskEngine_Test::values()
{
    SimpleDeskEngine eng(m_doc);
    eng.setValue(5, 100);
    QCOMPARE(eng.value(5), uchar(100));
    QVERIFY(eng.hasChannel(5));
    eng.resetChannel(5);
    QVERIFY(!eng.hasChannel(5));
}

void SimpleDeskEngine_Test::cueStack()
{
    SimpleDeskEngine eng(m_doc);
    CueStack* stack = eng.cueStack(0);
    QVERIFY(stack != NULL);
    QCOMPARE(eng.cueStack(0), stack);
}

void SimpleDeskEngine_Test::resetUniverse()
{
    SimpleDeskEngine eng(m_doc);
    eng.setValue(5, 100);
    eng.setValue(520, 50);

    eng.resetUniverse(1);
    QVERIFY(!eng.hasChannel(520));
    QVERIFY(eng.hasChannel(5));
    QCOMPARE(eng.m_commandQueue.last().first, int(SimpleDeskEngine::ResetUniverse));
    QCOMPARE(eng.m_commandQueue.last().second, quint32(1));
}

void SimpleDeskEngine_Test::xml()
{
    SimpleDeskEngine eng(m_doc);
    CueStack* cs = eng.cueStack(3);
    Cue cue("Test");
    cue.setValue(0, 255);
    cs->appendCue(cue);

    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly | QIODevice::Text);
    QXmlStreamWriter xmlWriter(&buffer);
    eng.saveXML(&xmlWriter);
    xmlWriter.setDevice(nullptr);
    buffer.close();

    buffer.open(QIODevice::ReadOnly | QIODevice::Text);
    QXmlStreamReader xmlReader(&buffer);
    xmlReader.readNextStartElement();

    SimpleDeskEngine eng2(m_doc);
    QVERIFY(eng2.loadXML(xmlReader) == true);
    CueStack* cs2 = eng2.cueStack(3);
    QCOMPARE(cs2->cues().size(), 1);
    QCOMPARE(cs2->cues().at(0).name(), QString("Test"));
}

void SimpleDeskEngine_Test::heldChannelsAreInTheFooterUntilReleased()
{
    m_doc->inputOutputMap()->setUniverseName(1, "U02-Lantern");
    VirtualConsole *vc = new VirtualConsole(nullptr, m_doc);   // the desk's grand master reads it
    auto dropVc = qScopeGuard([vc]() { delete vc; });
    SimpleDesk desk(nullptr, m_doc);
    SimpleDeskEngine *eng = desk.m_engine;
    QSignalSpy held(eng, &SimpleDeskEngine::heldChannelsChanged);

    auto entry = []() {
        foreach (const ShowStatus::Entry &e, ShowStatus::instance()->allEntries())
            if (e.key == "simpledesk.held")
                return e;
        return ShowStatus::Entry();
    };

    // Taking a channel says so; moving one already held does not.
    eng->setValue((1 << 9) | 0, 255);
    eng->setValue((1 << 9) | 6, 120);
    eng->setValue((1 << 9) | 6, 200);
    QCOMPARE(held.count(), 2);
    QCOMPARE(eng->heldChannels().size(), 2);
    QTRY_VERIFY(!entry().key.isEmpty());
    const ShowStatus::Entry e = entry();
    QCOMPARE(e.severity, ShowStatus::Warning);
    QVERIFY2(e.summary.contains("2 channel"), qPrintable(e.summary));
    QCOMPARE(e.items, QStringList() << "U02-Lantern — 2 channel(s): 1, 7");
    QCOMPARE(e.itemData.first().toInt(), 1);

    // Released: gone from the desk and from the footer.
    desk.releaseUniverse(1);
    QVERIFY(eng->heldChannels().isEmpty());
    QTRY_VERIFY(entry().key.isEmpty());
}

/* A fixture patched onto an address the desk already holds: the desk's
   fader channel there was keyed for "no fixture", and the next write made
   a second one for the fixture, both on the same address -- which one went
   out followed the hash's order (random per run). The desk rebuilds its
   channels on a patch change: one an address, at the desk's value. */
void SimpleDeskEngine_Test::aFixturePatchedUnderAHeldChannelLeavesOneChannel()
{
    SimpleDeskEngine eng(m_doc);
    auto write = [this, &eng]() {
        QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
        eng.writeDMX(m_doc->masterTimer(), ua);
        ua.at(0)->processFaders();
        m_doc->inputOutputMap()->releaseUniverses(false);
    };
    auto channelsAt = [&eng](quint32 address) {
        int n = 0;
        QSharedPointer<GenericFader> f = eng.m_fadersMap.value(0);
        if (!f.isNull())
            for (const FadeChannel &fc : f->channels())
                if (fc.address() == address)
                    ++n;
        return n;
    };
    Universe *uni = m_doc->inputOutputMap()->universes().at(0);
    eng.setValue(40, 150);
    write();
    QCOMPARE(int(uni->preGMValue(40)), 150);
    Fixture *f = new Fixture(m_doc);
    f->setChannels(1);
    f->setUniverse(0);
    f->setAddress(40);
    QVERIFY(m_doc->addFixture(f));
    eng.setValue(40, 160);
    write();
    QCOMPARE(channelsAt(40), 1);
    QCOMPARE(int(uni->preGMValue(40)), 160);
    f->setAddress(60);                  // moved off it again
    eng.setValue(40, 170);
    write();
    QCOMPARE(channelsAt(40), 1);
    QCOMPARE(int(uni->preGMValue(40)), 170);
}

/* The last universe deleted with a level held on it, then the level let go
   of; and on any universe but the first, a channel let go of goes back to
   its light's own default. */
void SimpleDeskEngine_Test::aUniverseDeletedUnderHeldLevels()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->addUniverse());
    const int last = int(iom->universesCount()) - 1;
    QVERIFY(last > 0);
    auto took = qScopeGuard([&]() { while (int(iom->universesCount()) > last) iom->removeUniverse(int(iom->universesCount()) - 1); });
    const uint at = uint(last) * 512 + 40;
    auto out = [&](int address) { return int(iom->universes().at(last)->preGMValue(address)); };

    QLCFixtureDef *def = new QLCFixtureDef();
    auto freeDef = qScopeGuard([def]() { delete def; });
    def->setManufacturer("Test"); def->setModel("Rests half way");
    QLCChannel *zoom = new QLCChannel();
    zoom->setName("Zoom"); zoom->setGroup(QLCChannel::Beam); zoom->setDefaultValue(77);
    def->addChannel(zoom);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("1"); mode->insertChannel(zoom, 0);
    def->addMode(mode);
    Fixture *light = new Fixture(m_doc);
    light->setName("Zoom");
    light->setFixtureDefinition(def, mode);
    light->setUniverse(quint32(last));
    light->setAddress(40);
    QVERIFY(m_doc->addFixture(light));
    auto gone = qScopeGuard([this, light]() { m_doc->deleteFixture(light->id()); });

    SimpleDeskEngine eng(m_doc);
    auto write = [&]() {
        QList<Universe *> ua = iom->claimUniverses();
        eng.writeDMX(m_doc->masterTimer(), ua);
        for (Universe *u : std::as_const(ua))
            u->processFaders();
        iom->releaseUniverses(false);
    };
    eng.setValue(at, 200);
    write();
    QCOMPARE(out(40), 200);
    eng.resetChannel(at);
    write();
    QCOMPARE(out(40), 77);

    // Deleted with a level held on it, and brought back: still held.
    eng.setValue(at, 180);
    write();
    QVERIFY(iom->removeUniverse(last));
    write();
    QVERIFY(iom->addUniverse());
    write();
    QCOMPARE(out(40), 180);

    // Deleted, then let go of: no crash.
    QVERIFY(iom->removeUniverse(last));
    eng.resetChannel(at);
    write();
    QVERIFY(!eng.hasChannel(at));
}

/* Closed while it shows: its cue list goes on being asked for rows as the
   window hides, after the engine and its cue stacks are gone (it crashed
   on Windows). */
void SimpleDeskEngine_Test::theCueListLetsGoBeforeTheEngine()
{
    VirtualConsole *vc = new VirtualConsole(nullptr, m_doc);
    auto dropVc = qScopeGuard([vc]() { delete vc; });
    SimpleDesk *desk = new SimpleDesk(nullptr, m_doc);
    desk->show();
    CueStack *cs = desk->m_engine->cueStack(desk->m_selectedPlayback);
    cs->appendCue(Cue(QStringLiteral("One")));
    QAbstractItemModel *list = desk->m_cueStackView->model();
    QCOMPARE(list->rowCount(), 1);
    bool empty = false, emptyInTime = false;
    connect(list, &QAbstractItemModel::rowsRemoved, this, [&empty]() { empty = true; });
    connect(desk->m_engine, &QObject::destroyed, this, [&]() { emptyInTime = empty; });
    delete desk;
    QVERIFY(emptyInTime);
}

QTEST_MAIN(SimpleDeskEngine_Test)
