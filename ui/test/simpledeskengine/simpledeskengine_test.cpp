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

#include <thread>
#include <QtTest>

#include <QSignalSpy>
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
#include "consolechannel.h"
#include "fixtureconsole.h"
#include "outputrulekeeper.h"
#undef protected
#undef private

#include <QBuffer>
#include <QSpinBox>
#include <QSlider>
#include <QScrollArea>
#include <QScrollBar>
#include <QTreeView>
#include <QSettings>
#include <QStyle>
#include <QLabel>
#include <QToolButton>
#include <QMessageBox>
#include <QPushButton>
#include <QWheelEvent>
#include <QScopeGuard>
#include <QDir>
#include <QXmlStreamWriter>
#include <QXmlStreamReader>
#include "fixture.h"
#include "fixturerest.h"
#include "monitorproperties.h"
#include "qlcchannel.h"
#include "qlcfixturemode.h"
#include "qlcphysical.h"
#include "universe.h"
#include "genericfader.h"
#include "fadechannel.h"
#include "mastertimer.h"
#include "programmercontroller.h"
#include "showcontrol.h"
#include "stagemachines.h"
#include "qlcfixturedefcache.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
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

namespace
{
Fixture *addPlain(Doc *doc, const QString &name, quint32 address, quint32 channels = 1,
                  Fixture::Behaviour behaviour = Fixture::LightBehaviour)
{
    Fixture *f = new Fixture(doc);
    f->setName(name);
    f->setChannels(channels);
    f->setUniverse(0);
    f->setAddress(address);
    f->setBehaviourSetting(behaviour);
    if (!doc->addFixture(f))
        return nullptr;
    return f;
}

void writeDesk(Doc *doc, SimpleDeskEngine *eng)
{
    QList<Universe *> ua = doc->inputOutputMap()->claimUniverses();
    eng->writeDMX(doc->masterTimer(), ua);
    for (Universe *u : ua)
        u->processFaders();
    doc->inputOutputMap()->releaseUniverses(false);
}

/** As the output's own thread does it: a playback's signals are queued */
void writeOnTimer(Doc *doc, SimpleDeskEngine *eng)
{
    std::thread([doc, eng]() { writeDesk(doc, eng); }).join();
    QCoreApplication::processEvents();
}

int outAt(Doc *doc, int address)
{
    return uchar(doc->inputOutputMap()->universes().at(0)->postGMValues()->at(address));
}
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
    QVERIFY(eng.setValue(at, 200));
    writeDesk(m_doc, &eng);
    QCOMPARE(out(40), 200);
    eng.resetChannel(at);
    writeDesk(m_doc, &eng);
    QCOMPARE(out(40), 77);

    // Deleted with a level held on it, and brought back: still held.
    QVERIFY(eng.setValue(at, 180));
    writeDesk(m_doc, &eng);
    QVERIFY(iom->removeUniverse(last));
    writeDesk(m_doc, &eng);
    QVERIFY(iom->addUniverse());
    writeDesk(m_doc, &eng);
    QCOMPARE(out(40), 180);

    // Deleted, then let go of: no crash.
    QVERIFY(iom->removeUniverse(last));
    eng.resetChannel(at);
    writeDesk(m_doc, &eng);
    QVERIFY(!eng.hasChannel(at));
}

void SimpleDeskEngine_Test::theDeskIsOverParkAndEndsWithTheShow()
{
    Fixture *f = addPlain(m_doc, "Wash", 10);
    QVERIFY(f != nullptr);
    SimpleDeskEngine eng(m_doc);
    m_doc->programmer()->parkFixtures({ f->id() });         // at 0
    QVERIFY(eng.setValue(10, 200));
    writeDesk(m_doc, &eng);
    QCOMPARE(outAt(m_doc, 10), 200);
    eng.resetChannel(10);
    writeDesk(m_doc, &eng);
    QCOMPARE(outAt(m_doc, 10), 0);                          // the Park again

    // Another show: nothing of this one's is held on its channels.
    eng.setValue(30, 180);
    writeDesk(m_doc, &eng);
    QCOMPARE(outAt(m_doc, 30), 180);
    eng.clearContents();
    writeDesk(m_doc, &eng);
    QVERIFY(eng.m_fadersMap.isEmpty());
    {
        QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
        ua.at(0)->reset();
        ua.at(0)->processFaders();
        m_doc->inputOutputMap()->releaseUniverses(false);
    }
    QCOMPARE(outAt(m_doc, 30), 0);
}

void SimpleDeskEngine_Test::aHazardIsNeverRaised()
{
    Fixture *jet = addPlain(m_doc, "CO2 jet", 40, 2, Fixture::HazardBurstBehaviour);
    Fixture *fog = addPlain(m_doc, "Smoke", 50, 1, Fixture::HazardRunningBehaviour);
    Fixture *light = addPlain(m_doc, "Front", 60);
    QVERIFY(jet != nullptr && fog != nullptr && light != nullptr);
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    SimpleDeskEngine eng(m_doc);
    for (const bool rehearsal : { false, true })
    {
        rehearsal ? m_doc->setRehearsalMode(true) : m_doc->setMode(Doc::Design);
        for (const bool armed : { false, true })
        {
            armed ? k->armHazards() : k->disarmHazards(QStringLiteral("a test"));
            QCOMPARE(k->hazardsArmed(), armed);
            for (const uint ch : { 40u, 41u, 50u })
            {
                for (const uchar v : { uchar(1), uchar(127), uchar(255) })
                    QVERIFY(!eng.setValue(ch, v));
                QVERIFY(!eng.hasChannel(ch));
            }
            // A cue recorded before it was a hazard, a whole page at once.
            Cue cue("Old");
            cue.setValue(40, 255);
            cue.setValue(50, 255);
            cue.setValue(60, 99);
            eng.setCue(cue);
            QCOMPARE(eng.heldChannels(), QList<uint>() << 60);
            writeDesk(m_doc, &eng);
            QCOMPARE(outAt(m_doc, 40), 0);
            QCOMPARE(outAt(m_doc, 50), 0);
            QCOMPARE(outAt(m_doc, 60), 99);
            // Off is always taken.
            QVERIFY(eng.setValue(40, 0));
            QVERIFY(eng.hasChannel(40));
            QVERIFY(!eng.setValue(40, 255));
            QCOMPARE(int(eng.value(40)), 0);
            eng.resetChannel(40);
        }
        // Disarmed, armed again, held, another mode: nothing waits up.
        k->armHazards();
        k->setHazardHold(true);
        writeDesk(m_doc, &eng);
        QCOMPARE(outAt(m_doc, 40), 0);
        QCOMPARE(outAt(m_doc, 50), 0);
        k->setHazardHold(false);
        k->disarmHazards(QStringLiteral("a test"));
    }
    // A light held up, then set to Behave as a hazard: let go of.
    QCOMPARE(int(eng.value(60)), 99);
    light->setBehaviourSetting(Fixture::HazardRunningBehaviour);
    k->rebuild();
    QCoreApplication::processEvents();
    QVERIFY(!eng.hasChannel(60));
    writeDesk(m_doc, &eng);
    QCOMPARE(outAt(m_doc, 60), 0);
    // One patched under a held channel: the same.
    QVERIFY(eng.setValue(70, 200));
    fog->setAddress(70);
    QCoreApplication::processEvents();
    QVERIFY(!eng.hasChannel(70));
    writeDesk(m_doc, &eng);
    QCOMPARE(outAt(m_doc, 70), 0);
    m_doc->setMode(Doc::Design);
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

void SimpleDeskEngine_Test::aHazardsChannelsAreLocked()
{
    Fixture *light = addPlain(m_doc, "Front", 0);
    Fixture *jet = addPlain(m_doc, "CO2 jet", 1, 2, Fixture::HazardBurstBehaviour);
    QVERIFY(light != nullptr && jet != nullptr);
    m_doc->outputRuleKeeper()->rebuild();
    VirtualConsole *vc = new VirtualConsole(nullptr, m_doc);
    auto dropVc = qScopeGuard([vc]() { delete vc; });
    SimpleDesk desk(nullptr, m_doc);
    desk.resize(1200, 700);
    desk.show();
    if (desk.m_viewModeButton->isChecked())
        desk.m_viewModeButton->click();                 // by address first
    desk.slotUniversePageChanged(1);
    QCoreApplication::processEvents();                  // the new sliders shown
    ConsoleChannel *open = desk.m_universeSliders.at(0), *locked = desk.m_universeSliders.at(1);
    QVERIFY(!open->isLocked() && locked->isLocked());
    QVERIFY(open->findChild<QSpinBox *>()->isEnabled());
    QVERIFY(!locked->findChild<QSpinBox *>()->isEnabled());
    QVERIFY(!locked->findChild<QSlider *>()->isEnabled());
    QVERIFY(locked->findChild<QWidget *>("channelLock")->isVisibleTo(&desk));
    QCOMPARE(locked->hazardMark(), ConsoleChannel::HazardSafe);
    QVERIFY2(locked->toolTip().contains("CO2 jet is a hazard") && locked->toolTip().contains("Hazard hold"),
             qPrintable(locked->toolTip()));
    // A value that still finds its way in is refused, and nothing is kept.
    locked->setValue(200);
    QVERIFY(!desk.m_engine->hasChannel(1));
    QCOMPARE(int(locked->value()), 0);
    desk.setAbsoluteChannelValue(1, 255);               // the web page's way in
    QVERIFY(!desk.m_engine->hasChannel(1));
    // Off is one click, and holds it off until let go of.
    locked->findChild<QToolButton *>("channelOff")->click();
    QVERIFY(desk.m_engine->hasChannel(1));
    QCOMPARE(int(desk.m_engine->value(1)), 0);
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!shots.isEmpty())
    {
        open->setValue(255);
        QCoreApplication::processEvents();
        QDir().mkpath(shots);
        desk.grab().save(QDir(shots).filePath("simple-desk-hazard-locked.png"));
    }
    // By fixture: the same.
    desk.m_viewModeButton->click();
    FixtureConsole *console = desk.m_consoleList.value(jet->id());
    QVERIFY(console != nullptr && console->channel(0) != nullptr);
    QVERIFY(console->channel(0)->isLocked());
    QVERIFY(!desk.m_consoleList.value(light->id())->channel(0)->isLocked());
    // Off here: kept off, said beside the name, and not in the red of a
    // channel held up.
    QLabel *note = console->findChild<QLabel *>("hazardNote");
    QVERIFY(note != nullptr);
    QTRY_VERIFY(note->isVisibleTo(&desk));
    QCOMPARE(console->channel(0)->hazardMark(), ConsoleChannel::HazardKeptOff);
    QVERIFY2(note->text().startsWith("KEPT OFF"), qPrintable(note->text()));
    QVERIFY(note->geometry().right() <= console->width());
    // Let go of: SAFE, then its Hold down, then SAFE again.
    desk.releaseAll();
    QTRY_COMPARE(console->channel(1)->hazardMark(), ConsoleChannel::HazardSafe);
    QVERIFY2(note->text().startsWith("SAFE"), qPrintable(note->text()));
    m_doc->outputRuleKeeper()->setHazardHold(true);
    QTRY_COMPARE(console->channel(1)->hazardMark(), ConsoleChannel::HazardHoldDown);
    QVERIFY2(note->text().startsWith("HOLD DOWN"), qPrintable(note->text()));
    QVERIFY(console->channel(1)->isLocked());           // still not raised here
    m_doc->outputRuleKeeper()->setHazardHold(false);
    QTRY_COMPARE(console->channel(1)->hazardMark(), ConsoleChannel::HazardSafe);
    // Set back to a light by hand: open again.
    jet->setBehaviourSetting(Fixture::LightBehaviour);
    m_doc->outputRuleKeeper()->rebuild();
    QTRY_VERIFY(!desk.m_consoleList.value(jet->id())->channel(0)->isLocked());
}

/* A laser whose definition gives no class is a hazard (owner, 2026-12-23):
   locked until armed. Nothing set on the unit opens it, only its definition. */
void SimpleDeskEngine_Test::aLaserWithNoClassIsLocked()
{
    QLCFixtureDef def;
    def.setManufacturer("Test");
    def.setModel("Sky laser");
    def.setType(QLCFixtureDef::Laser);
    QLCChannel *ch = new QLCChannel();
    ch->setName("Laser");
    ch->setGroup(QLCChannel::Intensity);
    def.addChannel(ch);
    QLCFixtureMode *mode = new QLCFixtureMode(&def);
    mode->setName("1ch");
    mode->insertChannel(ch, 0);
    def.addMode(mode);
    Fixture *laser = new Fixture(m_doc);
    laser->setName("SL");                               // nothing in its name says so
    laser->setFixtureDefinition(&def, mode);
    laser->setAddress(20);
    QVERIFY(m_doc->addFixture(laser));
    auto gone = qScopeGuard([this, laser]() { m_doc->deleteFixture(laser->id()); });   // before its definition
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    SimpleDeskEngine eng(m_doc);
    QString why;
    k->rebuild();
    QVERIFY(!eng.setByHand(20, 200, &why));
    QVERIFY2(why.contains("SL"), qPrintable(why));
    QVERIFY(!eng.hasChannel(20));
    // Set to a Light, and to class 2, in Fixture Properties: still locked.
    laser->setBehaviourSetting(Fixture::LightBehaviour);
    FixtureRigProps rp = m_doc->monitorProperties()->fixtureRigProps(laser->id());
    rp.laserClass = 2;
    m_doc->monitorProperties()->setFixtureRigProps(laser->id(), rp);
    k->rebuild();
    QVERIFY(!eng.setByHand(20, 200));
    QVERIFY(!eng.setValue(20, 200));
    writeDesk(m_doc, &eng);
    QCOMPARE(outAt(m_doc, 20), 0);
    // Armed, in Rehearsal: by hand, as any other hazard.
    m_doc->setRehearsalMode(true);
    QVERIFY(!eng.setByHand(20, 200));
    k->armHazards();
    QVERIFY2(eng.setByHand(20, 200, &why), qPrintable(why));
    writeDesk(m_doc, &eng);
    QCOMPARE(outAt(m_doc, 20), 200);
    k->killHazards();
    writeDesk(m_doc, &eng);
    QCOMPARE(outAt(m_doc, 20), 0);
    m_doc->setMode(Doc::Design);
    // Its definition says class 2: a light, unarmed.
    QLCPhysical ph = def.physical();
    ph.setLaserClass(QLCPhysical::LaserClass2);
    def.setPhysical(ph);
    k->rebuild();
    QVERIFY(eng.setByHand(20, 200));
}

/* Operate is for running the show (owner, 2026-12-23): the desk shows what
   goes out, takes nothing, and lets go of all it held. */
void SimpleDeskEngine_Test::operateOnlyLooks()
{
    Fixture *front = addPlain(m_doc, "Front", 0);
    Fixture *jet = addPlain(m_doc, "CO2 jet", 1, 2, Fixture::HazardBurstBehaviour);
    QVERIFY(front != nullptr && jet != nullptr && addPlain(m_doc, "Back", 5) != nullptr);
    m_doc->outputRuleKeeper()->rebuild();
    VirtualConsole *vc = new VirtualConsole(nullptr, m_doc);
    auto dropVc = qScopeGuard([vc]() { delete vc; });
    SimpleDesk desk(nullptr, m_doc);
    desk.resize(1200, 700);
    desk.show();
    SimpleDeskEngine *eng = desk.m_engine;
    // No timer runs here: a stopped playback ends at this write, and a
    // check that fails above it would leave the desk waiting for it.
    auto ended = qScopeGuard([this, eng]() { writeOnTimer(m_doc, eng); });
    QSignalSpy said(&desk, &SimpleDesk::said);
    ConsoleChannel *fader = desk.m_consoleList.value(front->id())->channel(0);
    QLabel *note = desk.findChild<QLabel *>("simpleDeskLookOnly");
    QVERIFY(note != nullptr && !note->isVisible());

    // Rehearsal: by hand, as in Design. A playback runs too.
    m_doc->setRehearsalMode(true);
    fader->setValue(200);
    QCOMPARE(int(eng->value(0)), 200);
    QVERIFY(eng->setValue(7, 90));
    Cue cue("One");
    cue.setValue(5, 255);
    eng->cueStack(0)->appendCue(cue);
    eng->cueStack(0)->nextCue();
    writeOnTimer(m_doc, eng);
    QCOMPARE(outAt(m_doc, 0), 200);
    QVERIFY(eng->cueStack(0)->isRunning());
    writeOnTimer(m_doc, eng);
    QCOMPARE(outAt(m_doc, 5), 255);

    // Operate: all of it let go of, and said.
    m_doc->setRehearsalMode(false);
    QVERIFY(m_doc->isLocked() && eng->lookOnly());
    QVERIFY(eng->heldChannels().isEmpty());
    QVERIFY(!eng->cueStack(0)->isRunning());
    QCOMPARE(said.count(), 1);
    QVERIFY2(said.first().first().toString().contains("2 channel"), qPrintable(said.first().first().toString()));
    writeOnTimer(m_doc, eng);
    QCOMPARE(outAt(m_doc, 0), 0);
    QVERIFY(note->isVisible());
    QVERIFY(fader->isLocked() && !fader->findChild<QSlider *>()->isEnabled());
    QCOMPARE(fader->hazardMark(), ConsoleChannel::NoHazard);

    // Nothing gets in: a fader, the web's way, a cue, a playback, a reset.
    QString why;
    QVERIFY(!eng->setByHand(0, 255, &why));
    QVERIFY2(why.contains("Rehearsal"), qPrintable(why));
    fader->setValue(255);
    desk.setAbsoluteChannelValue(0, 255);
    eng->setCue(cue);
    QVERIFY(eng->heldChannels().isEmpty());
    eng->cueStack(0)->nextCue();
    writeOnTimer(m_doc, eng);
    QVERIFY(!eng->cueStack(0)->isRunning());
    QCOMPARE(outAt(m_doc, 5), 0);
    // What goes out, a cue's, is shown and not touched.
    {
        QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
        QSharedPointer<GenericFader> show = ua.at(0)->requestFader();
        FadeChannel level(m_doc, front->id(), 0);
        level.setStart(123);
        level.setCurrent(123);
        level.setTarget(123);
        level.setReady(true);
        show->add(level);
        m_doc->inputOutputMap()->releaseUniverses(false);
    }
    desk.resetChannel(0);
    desk.resetUniverse();
    writeOnTimer(m_doc, eng);
    QCOMPARE(outAt(m_doc, 0), 123);
    QTRY_COMPARE(int(fader->value()), 123);
    // A hazard: its word, and no Off button (Hazard kill is for that).
    ConsoleChannel *hot = desk.m_consoleList.value(jet->id())->channel(0);
    QCOMPARE(hot->hazardMark(), ConsoleChannel::HazardSafe);
    QVERIFY(!hot->findChild<QToolButton *>("channelOff")->isVisible());

    // Rehearsal again: open.
    m_doc->setRehearsalMode(true);
    QVERIFY(!note->isVisible());
    QTRY_VERIFY(!fader->isLocked());
    QVERIFY(eng->setValue(0, 10));
    m_doc->setMode(Doc::Design);
    QVERIFY(eng->hasChannel(0));            // out of Operate lets go of nothing
}

/* An armed hazard's own faders work in Rehearsal, after a warning that
   names it (owner, 2026-12-23); from nowhere else, and never left up. */
void SimpleDeskEngine_Test::anArmedHazardByHand()
{
    Fixture *laser = addPlain(m_doc, "SL laser", 0, 3, Fixture::HazardRunningBehaviour);
    Fixture *jet = addPlain(m_doc, "CO2 jet", 5, 2, Fixture::HazardBurstBehaviour);
    QVERIFY(laser != nullptr && jet != nullptr);
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    VirtualConsole *vc = new VirtualConsole(nullptr, m_doc);
    auto dropVc = qScopeGuard([vc]() { delete vc; });
    SimpleDesk desk(nullptr, m_doc);
    desk.resize(1200, 700);
    desk.show();
    SimpleDeskEngine *eng = desk.m_engine;
    ConsoleChannel *red = desk.m_consoleList.value(laser->id())->channel(1);
    QSlider *slider = red->findChild<QSlider *>();
    k->armHazards();
    QTRY_COMPARE(red->hazardMark(), ConsoleChannel::HazardArmed);
    QVERIFY(red->isLocked());                       // Design: armed or not
    m_doc->setRehearsalMode(true);
    k->armHazards();
    QTRY_VERIFY(!red->isLocked());
    QCOMPARE(red->hazardMark(), ConsoleChannel::HazardArmed);
    // A Burst has no arm: SAFE until its hold is down.
    QCOMPARE(desk.m_consoleList.value(jet->id())->channel(0)->hazardMark(), ConsoleChannel::HazardSafe);
    // The word is beside the fader, never on it.
    QWidget *word = red->findChild<QWidget *>("channelLock");
    QVERIFY(word->isVisible());
    QCoreApplication::processEvents();
    QVERIFY(!word->geometry().intersects(slider->geometry()));

    // The first raise asks, and nothing goes out until it is answered.
    slider->setValue(200);
    QVERIFY(eng->heldChannels().isEmpty());
    QTRY_VERIFY(desk.findChild<QMessageBox *>("hazardByHand") != nullptr
                && desk.findChild<QMessageBox *>("hazardByHand")->isVisible());
    QMessageBox *box = desk.findChild<QMessageBox *>("hazardByHand");
    QVERIFY(box->text().contains("SL laser"));
    writeDesk(m_doc, eng);
    QCOMPARE(outAt(m_doc, 1), 0);
    box->button(QMessageBox::Cancel)->click();
    QTRY_VERIFY(desk.findChild<QMessageBox *>("hazardByHand") == nullptr);
    slider->setValue(200);                          // said no: asked again
    QTRY_VERIFY(desk.findChild<QPushButton *>("hazardByHandYes") != nullptr
                && desk.findChild<QPushButton *>("hazardByHandYes")->isVisible());
    desk.findChild<QPushButton *>("hazardByHandYes")->click();
    QTRY_VERIFY(desk.findChild<QMessageBox *>("hazardByHand") == nullptr);
    writeDesk(m_doc, eng);
    QCOMPARE(outAt(m_doc, 1), 0);

    slider->setValue(200);
    writeDesk(m_doc, eng);
    QCOMPARE(outAt(m_doc, 1), 200);
    QCOMPARE(outAt(m_doc, 0), 0);
    QTRY_COMPARE(red->hazardMark(), ConsoleChannel::HazardOut);
    QCOMPARE(ConsoleChannel::hazardWord(red->hazardMark()), QString("ACTIVE"));
    QCOMPARE(int(red->value()), 200);
    QCOMPARE(eng->heldChannels(), QList<uint>() << 0 << 1 << 2);
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!shots.isEmpty())
    {
        QDir().mkpath(shots);
        desk.grab().save(QDir(shots).filePath("simple-desk-hazard-active.png"));
    }
    // The web's way in still raises nothing, and a wheel moves nothing.
    desk.setAbsoluteChannelValue(2, 255);
    QCOMPARE(int(eng->value(2)), 0);
    QWheelEvent wheel(QPointF(5, 5), slider->mapToGlobal(QPointF(5, 5)), QPoint(), QPoint(0, 120), Qt::NoButton,
                      Qt::NoModifier, Qt::NoScrollPhase, false);
    QCoreApplication::sendEvent(slider, &wheel);
    QCOMPARE(int(eng->value(1)), 200);
    // The X lets go of the whole unit.
    desk.resetChannel(0);
    QVERIFY(eng->heldChannels().isEmpty());
    writeDesk(m_doc, eng);
    QCOMPARE(outAt(m_doc, 1), 0);
    // Off keeps it off; its fader shut until let go of.
    slider->setValue(150);
    QCOMPARE(int(eng->value(1)), 150);
    red->findChild<QToolButton *>("channelOff")->click();
    writeDesk(m_doc, eng);
    QCOMPARE(outAt(m_doc, 1), 0);
    QTRY_COMPARE(red->hazardMark(), ConsoleChannel::HazardKeptOff);
    QVERIFY(red->isLocked());
    desk.resetChannel(2);                           // any of its Xs
    QTRY_VERIFY(!red->isLocked());
    // Operate: dark at once, and look only.
    slider->setValue(180);
    m_doc->setRehearsalMode(false);
    writeDesk(m_doc, eng);
    QCOMPARE(outAt(m_doc, 1), 0);
    QVERIFY(eng->heldChannels().isEmpty());
    // Rehearsal again, still armed: nothing comes back, and it asks again.
    m_doc->setRehearsalMode(true);
    k->armHazards();
    writeDesk(m_doc, eng);
    QCOMPARE(outAt(m_doc, 1), 0);
    slider->setValue(60);
    QVERIFY(eng->heldChannels().isEmpty());
    // Locked out: said in green, and shut.
    k->setHazardLockout(true);
    QTRY_COMPARE(red->hazardMark(), ConsoleChannel::HazardLockedOut);
    QVERIFY(red->isLocked());
    k->setHazardLockout(false);
    m_doc->setMode(Doc::Design);
}

/* Whole fixtures side by side is how the desk opens (owner, 2026-12-23),
   with a scroll bar that stays on screen where they don't all fit; the
   pages by address are one click away, and the choice is kept. */
void SimpleDeskEngine_Test::itOpensByFixtureWithAScrollBar()
{
    QSettings().remove("simpledesk/fixtureview");
    for (int i = 0; i < 4; ++i)
        QVERIFY(addPlain(m_doc, QString("Mover %1").arg(i + 1), quint32(i * 21), 21) != nullptr);
    Fixture *fog = addPlain(m_doc, "Fog", 100, 1, Fixture::HazardRunningBehaviour);
    QVERIFY(fog != nullptr);
    m_doc->outputRuleKeeper()->rebuild();
    VirtualConsole *vc = new VirtualConsole(nullptr, m_doc);
    auto dropVc = qScopeGuard([vc]() { delete vc; });
    {
        SimpleDesk desk(nullptr, m_doc);
        desk.resize(1200, 700);
        desk.show();
        QCoreApplication::processEvents();
        QVERIFY(desk.m_viewModeButton->isChecked());
        QCOMPARE(desk.m_consoleList.size(), 5);
        QScrollBar *bar = desk.scrollArea->horizontalScrollBar();
        QTRY_VERIFY(bar->isVisible() && bar->maximum() > 0);
        QCOMPARE(bar->style()->styleHint(QStyle::SH_ScrollBar_Transient, nullptr, bar), 0);
        QVERIFY(bar->height() >= 14);
        // Another tab and back: the same faders, where they were scrolled
        // to, at the levels now; a fixture added meanwhile is there.
        bar->setValue(200);
        ConsoleChannel *first = desk.m_consoleList.value(m_doc->fixtureForAddress(0))->channel(0);
        desk.hide();
        desk.m_engine->setValue(0, 77);
        desk.show();
        QCoreApplication::processEvents();
        QCOMPARE(desk.m_consoleList.value(m_doc->fixtureForAddress(0))->channel(0), first);
        QCOMPARE(int(first->value()), 77);
        QCOMPARE(desk.scrollArea->horizontalScrollBar()->value(), 200);
        desk.releaseAll();
        desk.hide();
        QVERIFY(addPlain(m_doc, "Late", 200) != nullptr);
        desk.show();
        QCoreApplication::processEvents();
        QCOMPARE(desk.m_consoleList.size(), 6);
        // One narrow hazard: its word fits beside its name.
        FixtureConsole *console = desk.m_consoleList.value(fog->id());
        QLabel *note = console->findChild<QLabel *>("hazardNote");
        QVERIFY(note != nullptr);
        QVERIFY2(note->text().startsWith("SAFE") && note->geometry().right() <= console->width(),
                 qPrintable(note->text()));
        m_doc->outputRuleKeeper()->armHazards();
        QTRY_COMPARE(console->channel(0)->hazardMark(), ConsoleChannel::HazardArmed);
        QVERIFY2(note->text().startsWith("ARMED") && note->geometry().right() <= console->width(),
                 qPrintable(note->text()));
        m_doc->outputRuleKeeper()->disarmHazards(QStringLiteral("a test"));
        // Everything in the universe reset: still by fixture, no stray page.
        desk.slotUniverseResetClicked();
        for (ConsoleChannel *cc : std::as_const(desk.m_universeSliders))
            QVERIFY(cc == nullptr);
        // By address: as many faders as the window takes.
        desk.m_viewModeButton->click();
        QVERIFY(desk.m_consoleList.isEmpty());
        QCOMPARE(int(desk.m_channelsPerPage), int(desk.m_universeSliders.size()));
        QVERIFY(desk.m_channelsPerPage > 20 && desk.m_channelsPerPage < 30);
        for (ConsoleChannel *cc : std::as_const(desk.m_universeSliders))
            QVERIFY(cc != nullptr);
    }
    SimpleDesk again(nullptr, m_doc);
    QVERIFY(!again.m_viewModeButton->isChecked());
    QSettings().remove("simpledesk/fixtureview");
}

void SimpleDeskEngine_Test::aCurtainStaysWhereTheDeskLeftIt()
{
    QLCFixtureDefCache *cache = m_doc->fixtureDefCache();
    QVERIFY(cache->loadMap(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "fixtures")));
    QLCFixtureDef *def = cache->fixtureDef("Generic", "Stage Curtain");
    QVERIFY(def != nullptr && def->mode("Open + Fly") != nullptr);
    Fixture *curtain = new Fixture(m_doc);
    curtain->setName("Main drape");
    curtain->setFixtureDefinition(def, def->mode("Open + Fly"));
    curtain->setUniverse(0);
    curtain->setAddress(100);
    QVERIFY(m_doc->addFixture(curtain));
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    SimpleDeskEngine eng(m_doc);

    // Held shut by a pick in Design (his 4:1): the desk opens it.
    k->holdMachineryForEdit({ { curtain->id(), QByteArray(2, char(0)) } });
    writeDesk(m_doc, &eng);
    QCOMPARE(outAt(m_doc, 100), 0);
    QVERIFY(eng.setValue(100, 255));
    writeDesk(m_doc, &eng);
    QCOMPARE(outAt(m_doc, 100), 255);
    QByteArray drawn;
    QVERIFY(k->heldForEdit(curtain->id(), &drawn));
    QCOMPARE(uchar(drawn.at(0)), uchar(255));               // and it is drawn open
    QVERIFY(k->deskMovesMachine(curtain->id()));
    // Another cue picked: the desk's still.
    k->holdMachineryForEdit({ { curtain->id(), QByteArray(2, char(10)) } });
    QVERIFY(k->heldForEdit(curtain->id(), &drawn));
    QCOMPARE(uchar(drawn.at(0)), uchar(255));
    QCOMPARE(uchar(drawn.at(1)), uchar(10));
    // Let go of: it stays open on stage; the picture is the cue's again.
    eng.resetChannel(100);
    writeDesk(m_doc, &eng);
    QCOMPARE(outAt(m_doc, 100), 255);
    QVERIFY(!k->deskMovesMachine(curtain->id()));
    QVERIFY(k->heldForEdit(curtain->id(), &drawn));
    QCOMPARE(uchar(drawn.at(0)), uchar(10));
    k->releaseMachineryForEdit();
    writeDesk(m_doc, &eng);
    QCOMPARE(outAt(m_doc, 100), 255);

    // With nothing holding it: let go of, it stays; a universe reset leaves
    // it too, held by the desk or not.
    QVERIFY(eng.setValue(100, 120));
    writeDesk(m_doc, &eng);
    eng.resetChannel(100);
    writeDesk(m_doc, &eng);
    QCOMPARE(outAt(m_doc, 100), 120);
    QVERIFY(eng.setValue(5, 90));
    eng.resetUniverse(0);
    writeDesk(m_doc, &eng);
    QCOMPARE(outAt(m_doc, 5), 0);
    QCOMPARE(outAt(m_doc, 100), 120);

    // Stopped where it is, then moved by hand, then let go of.
    k->holdStageMachinery();
    QVERIFY(eng.setValue(100, 30));
    writeDesk(m_doc, &eng);
    QCOMPARE(outAt(m_doc, 100), 30);
    eng.releaseAll();
    writeDesk(m_doc, &eng);
    QCOMPARE(outAt(m_doc, 100), 30);
}

void SimpleDeskEngine_Test::stopAllLetsGoOfTheDesk()
{
    QLCFixtureDefCache *cache = m_doc->fixtureDefCache();
    QVERIFY(cache->loadMap(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "fixtures")));
    QLCFixtureDef *def = cache->fixtureDef("Generic", "Stage Curtain");
    QVERIFY(def != nullptr && def->mode("Open + Fly") != nullptr);
    Fixture *curtain = new Fixture(m_doc);
    curtain->setFixtureDefinition(def, def->mode("Open + Fly"));
    curtain->setUniverse(0);
    curtain->setAddress(100);
    QVERIFY(m_doc->addFixture(curtain));
    QLCFixtureDef *spot = cache->fixtureDef("Martin", "MAC250+");
    QVERIFY(spot != nullptr && !spot->modes().isEmpty());
    Fixture *head = new Fixture(m_doc);
    head->setFixtureDefinition(spot, spot->modes().first());
    head->setUniverse(0);
    head->setAddress(200);
    QVERIFY(m_doc->addFixture(head));
    const quint32 pan = head->channelNumber(QLCChannel::Pan, QLCChannel::MSB);
    QVERIFY(pan != QLCChannel::invalid());
    const int panAt = 200 + int(pan);
    QVERIFY(addPlain(m_doc, "Front", 10) != nullptr && addPlain(m_doc, "Side", 20) != nullptr);

    SimpleDeskEngine eng(m_doc);
    QSignalSpy held(&eng, &SimpleDeskEngine::heldChannelsChanged);
    eng.setValue(10, 200);
    eng.setValue(100, 90);
    eng.setValue(uint(panAt), 33);
    Cue cue("Playback");
    cue.setValue(20, 150);
    eng.cueStack(0)->appendCue(cue);
    eng.cueStack(0)->nextCue();
    QVERIFY(eng.cueStack(0)->isRunning());
    writeDesk(m_doc, &eng);
    QCOMPARE(outAt(m_doc, 10), 200);
    QCOMPARE(outAt(m_doc, 100), 90);
    QCOMPARE(outAt(m_doc, panAt), 33);
    QCOMPARE(outAt(m_doc, 20), 150);
    const StageMachines *machines = m_doc->stageMachines();
    QVERIFY2(machines->held(curtain->id()).endsWith("set on Simple Desk"), qPrintable(machines->held(curtain->id())));

    held.clear();
    m_doc->showControl()->allOff(ShowControl::RouteKey);
    QVERIFY(held.count() > 0);                      // the faders and the footer hear of it
    QVERIFY(eng.heldChannels().isEmpty());
    QVERIFY(m_doc->outputRuleKeeper()->deskLevels().isEmpty());
    QVERIFY(!eng.cueStack(0)->isRunning());
    for (int i = 0; i < 3; ++i)
        writeDesk(m_doc, &eng);
    QCOMPARE(outAt(m_doc, 10), 0);
    QCOMPARE(outAt(m_doc, 20), 0);
    QCOMPARE(outAt(m_doc, 100), 90);
    QCOMPARE(outAt(m_doc, panAt), 33);
    // It is held there now, not the desk's, and drawn where it is.
    QVERIFY2(machines->held(curtain->id()).endsWith(", held"), qPrintable(machines->held(curtain->id())));
    QByteArray drawn;
    QVERIFY(!m_doc->outputRuleKeeper()->heldForEdit(curtain->id(), &drawn) || drawn.isEmpty()
            || int(uchar(drawn.at(0))) == 90);
    // A hand after the stop: the desk's again.
    QVERIFY(eng.setValue(10, 120));
    writeDesk(m_doc, &eng);
    QCOMPARE(outAt(m_doc, 10), 120);
}

void SimpleDeskEngine_Test::whatIsHeldIsNamedAndLetGoOf()
{
    Fixture *light = addPlain(m_doc, "Front", 4);
    QVERIFY(light != nullptr);
    VirtualConsole *vc = new VirtualConsole(nullptr, m_doc);
    auto dropVc = qScopeGuard([vc]() { delete vc; });
    SimpleDesk desk(nullptr, m_doc);
    QSignalSpy levels(m_doc->outputRuleKeeper(), &OutputRuleKeeper::deskLevelsChanged);
    desk.setAbsoluteChannelValue(4, 255);
    desk.setAbsoluteChannelValue((1 << 9) | 2, 51);
    QCOMPARE(levels.count(), 2);
    QCOMPARE(m_doc->outputRuleKeeper()->deskLevels().size(), 2);
    QVERIFY2(desk.heldText(4).startsWith("U1:5 Front") && desk.heldText(4).endsWith("100%"),
             qPrintable(desk.heldText(4)));
    QCOMPARE(desk.heldText((1 << 9) | 2), QString("U2:3: 20%"));
    desk.releaseAll();
    QVERIFY(desk.heldChannels().isEmpty());
    QVERIFY(m_doc->outputRuleKeeper()->deskLevels().isEmpty());
}

QTEST_MAIN(SimpleDeskEngine_Test)
