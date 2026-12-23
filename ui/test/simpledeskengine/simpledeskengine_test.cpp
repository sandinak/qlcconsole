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
#include <QSettings>
#include <QStyle>
#include <QLabel>
#include <QToolButton>
#include <QDir>
#include <QXmlStreamWriter>
#include <QXmlStreamReader>
#include "fixture.h"
#include "universe.h"
#include "genericfader.h"
#include "fadechannel.h"
#include "mastertimer.h"
#include "programmercontroller.h"
#include "showcontrol.h"
#include "qlcfixturedefcache.h"
#include "qlcfixturedef.h"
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

int outAt(Doc *doc, int address)
{
    return uchar(doc->inputOutputMap()->universes().at(0)->postGMValues()->at(address));
}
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
    for (const Doc::Mode mode : { Doc::Design, Doc::Operate })
    {
        m_doc->setMode(mode);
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
