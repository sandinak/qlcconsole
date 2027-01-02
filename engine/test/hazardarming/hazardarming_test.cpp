/*
  Q Light Controller Plus
  hazardarming_test.cpp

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

#include <atomic>
#include <thread>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QSignalSpy>
#include <QScopeGuard>
#include <QSettings>
#include <QBuffer>
#include <QFileInfo>
#include <QRegularExpression>
#include <QtTest>

#include "../common/stdprelude.h"
#define private public
#define protected public
#include "mastertimer.h"
#include "universe.h"
#include "outputrulekeeper.h"
#include "channelmodifier.h"
#include "chaser.h"
#undef protected
#undef private

#include "hazardarming_test.h"
#include "hazardrecord.h"
#include "hazardsenttoday.h"
#include "outputpatch.h"
#include "simmididevice.h"
#include "programmercontroller.h"
#include "showtreecontroller.h"
#include "outputrulekeeper.h"
#include "inputoutputmap.h"
#include "functionparent.h"
#include "ioplugincache.h"
#include "fixturegroup.h"
#include "fixturerest.h"
#include "mastertimer.h"
#include "showcontrol.h"
#include "showreview.h"
#include "surfaceautopatch.h"
#include "showoperate.h"
#include "lastlookeffect.h"
#include "showfunction.h"
#include "track.h"
#include "show.h"
#include "showwebaccess.h"
#include "deskrecord.h"
#include "hazardfastpath.h"
#include "venuerig.h"
#include "venuecorrections.h"
#include "surfacesetup.h"
#include "surfaceboardlog.h"
#include "controlmap.h"
#include "phonesheet.h"
#include "crewcalls.h"
#include "spotterstatus.h"
#include "surfacepages.h"
#include "qlcpalette.h"
#include "universe.h"
#include "qlcfile.h"
#include "fixture.h"
#include <QTemporaryDir>
#include "qlcfixturedefcache.h"
#include "truss.h"
#include "rigowner.h"
#include "measurementunits.h"
#include "qlcphysical.h"
#include "qlcchannel.h"
#include "qlcfixturemode.h"
#include "qlcfixturedef.h"
#include "chaser.h"
#include "chaseraction.h"
#include "genericfader.h"
#include "fadechannel.h"
#include "scene.h"
#include "monitorproperties.h"
#include "controllerkeepalive.h"
#include "chaserstep.h"
#include "collection.h"
#include "efx.h"
#include "efxfixture.h"
#include "functionparent.h"
#include "doc.h"
#include <thread>
#include <memory>
#include <cmath>

using D = DeskRecord;
using K = OutputRuleKeeper;

/* No spotters, no lists: edited from the keeper's own plan (a plan made
   from nothing is a stale one, refused). */
static K::SpotterPlan emptyPlan(const K *k)
{
    K::SpotterPlan p = k->spotterPlan();
    p.people.clear();
    p.lists.clear();
    return p;
}

namespace
{
const QString kPmj = QStringLiteral("PMJ Black 1");
// The spotter's board is on universe 4; the rig on universe 1.
const quint32 kBoardUniverse = 3;

QLCInputProfile *mapProfile(Doc *doc)
{
    const QString file = QStringLiteral(QLC_TEST_RESOURCE_ROOT) + QStringLiteral("inputprofiles/PMJ-Black-1.qxi");
    QLCInputProfile *p = QLCInputProfile::loader(file);
    if (p == nullptr)
        return nullptr;
    InputOutputMap *iom = doc->inputOutputMap();
    if (QLCInputProfile *have = iom->profile(p->name()))
    {
        delete p;
        return have;
    }
    if (!iom->addProfile(p))
    {
        delete p;
        return nullptr;
    }
    return p;
}
}

/* Fixture @p fx given a one-channel definition of its own (H3: a type a row
   can be made for), in place: its address and name kept. */
static void giveType(Fixture *fx, const QString &maker, const QString &model,
                     QLCFixtureDef::FixtureType type = QLCFixtureDef::Effect,
                     QLCPhysical::LaserClass laser = QLCPhysical::NoLaserClass)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer(maker);
    def->setModel(model);
    def->setType(type);
    QLCChannel *ch = new QLCChannel();
    ch->setName(QStringLiteral("Output"));
    ch->setGroup(QLCChannel::Intensity);
    def->addChannel(ch);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName(QStringLiteral("1ch"));
    mode->insertChannel(ch, 0);
    QLCPhysical ph;
    ph.setLaserClass(laser);
    mode->setPhysical(ph);
    def->addMode(mode);
    fx->setFixtureDefinition(def, mode);
}

void HazardArming_Test::initTestCase()
{
    // This computer's desk is kept in the settings: the test's own.
    QVERIFY(m_settings.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settings.path());
    /* The old Hold limit's knob (N3: 15 s in a show), set short: a Hold
       kept past it must still count (board Q402 A, no time limit), so a
       build that still had the limit fails in seconds, not 15. */
    qputenv("QLC_TEST_HAZARD_HOLD_MS", "2500");
}

void HazardArming_Test::init()
{
    QSettings().remove(DeskRecord::settingsGroup());
    m_doc = new Doc(this);
    QDir dir(QStringLiteral("../iopluginstub"));
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    m_doc->ioPluginCache()->load(dir);
    QVERIFY2(!m_doc->ioPluginCache()->plugins().isEmpty(), "no I/O plugin stub in ../iopluginstub");
    m_stub = static_cast<IOPluginStub *>(m_doc->ioPluginCache()->plugins().at(0));
    m_stub->m_feedback.clear();
    m_stub->m_lineNames.clear();
    QVERIFY(mapProfile(m_doc) != nullptr);
    m_pmj = new SimMidiDevice(m_doc, m_stub, kPmj, kBoardUniverse, kPmj);
    QVERIFY2(m_pmj->plug(), qPrintable(m_pmj->lastError()));
    m_doc->controlMap()->setDumpWindowMs(0);

    // The rig: a wash, a CO2 jet (Burst), a hazer (Running).
    quint32 address = 0;
    auto dimmer = [&](const QString &name) {
        Fixture *f = new Fixture(m_doc);
        f->setName(name);
        f->setChannels(1);
        f->setUniverse(0);
        f->setAddress(address++);
        if (!m_doc->addFixture(f))
            qFatal("could not add %s", qPrintable(name));
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(name);
        m_doc->addFixtureGroup(g);
        g->assignFixture(f->id());
        return g->id();
    };
    auto level = [&](const QString &name, int v) {
        QLCPalette *p = new QLCPalette(QLCPalette::Dimmer, m_doc);
        p->setName(name);
        p->setValue(v);
        m_doc->addPalette(p);
        return p->id();
    };
    const quint32 wash = dimmer(QStringLiteral("Stage wash"));
    const quint32 jet = dimmer(QStringLiteral("CO2 jet"));
    const quint32 hazer = dimmer(QStringLiteral("Hazer"));
    const quint32 full = level(QStringLiteral("Full"), 255), half = level(QStringLiteral("Half"), 128),
                  out = level(QStringLiteral("Out"), 0), low = level(QStringLiteral("Low"), 50);
    ShowTreeController *st = m_doc->showTree();
    auto set = [st](quint32 cue, quint32 group, quint32 palette) {
        ShowTree::Target t;
        t.groups << group;
        return st->setTargetLook(cue, t, st->lookForPalette(palette));
    };
    m_list = st->addCueList(st->addProduction(QStringLiteral("Show")), QStringLiteral("Main"));
    m_c1 = st->addCue(m_list, -1, QStringLiteral("Preset"));
    QVERIFY(set(m_c1, wash, full));
    QVERIFY(set(m_c1, jet, out));
    QVERIFY(set(m_c1, hazer, out));
    m_c2 = st->addCue(m_list, 0, QStringLiteral("The blast"));
    QVERIFY(set(m_c2, wash, half));
    QVERIFY(set(m_c2, jet, full));
    QVERIFY(set(m_c2, hazer, full));
    m_c3 = st->addCue(m_list, 1, QStringLiteral("After"));
    QVERIFY(set(m_c3, wash, full));      // the jet and the hazer track on
    m_c4 = st->addCue(m_list, 2, QStringLiteral("Low haze"));
    QVERIFY(set(m_c4, hazer, low));
    QVERIFY(set(m_c4, jet, out));
    m_c5 = st->addCue(m_list, 3, QStringLiteral("Haze out"));
    QVERIFY(set(m_c5, hazer, out));
    m_c6 = st->addCue(m_list, 4, QStringLiteral("Slow haze"));
    QVERIFY(set(m_c6, hazer, full));
    {
        // Over two seconds: a Running hazard follows its cue's fade (N7).
        QList<ShowTree::Cue> cues = st->cueList(m_list)->cues;
        for (ShowTree::Cue &c : cues)
            if (c.id == m_c6)
            {
                c.fadeIn = 2000;
                st->setCue(c);
            }
    }
    const ShowTree::CueList *list = st->cueList(m_list);
    QVERIFY(list != nullptr);
    m_chaser = qobject_cast<Chaser *>(m_doc->function(list->chaser));
    QVERIFY(m_chaser != nullptr);
    m_doc->controlMap()->setRunTabList(m_list);
    m_doc->outputRuleKeeper()->rebuild();
    QCOMPARE(FixtureRest::behaviour(named("CO2 jet")), Fixture::HazardBurstBehaviour);
    QCOMPARE(FixtureRest::behaviour(named("Hazer")), Fixture::HazardRunningBehaviour);
}

void HazardArming_Test::cleanup()
{
    for (Function *f : m_doc->functions())
        f->stop(FunctionParent::master());
    tick(3);
    delete m_pmj;
    m_pmj = nullptr;
    m_stub->m_lineNames.clear();
    m_stub->m_linesAreHardware = false;
    m_stub->m_networkDmx = true;
    delete m_doc;
    m_doc = nullptr;
    m_stub = nullptr;
    QSettings().remove(DeskRecord::settingsGroup());
}

/****************************************************************************
 * Helpers
 ****************************************************************************/

void HazardArming_Test::tick(int n)
{
    for (int i = 0; i < n; ++i)
    {
        m_doc->masterTimer()->timerTick();
        QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
        for (Universe *u : ua)
            u->processFaders();
        m_doc->inputOutputMap()->releaseUniverses(false);
    }
}

int HazardArming_Test::at(const char *fixture)
{
    const Fixture *f = named(fixture);
    if (f == nullptr)
        return -1;
    QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
    const QByteArray out = *ua.at(int(f->universe()))->postGMValues();
    m_doc->inputOutputMap()->releaseUniverses(false);
    return int(uchar(out.at(int(f->address()))));
}

void HazardArming_Test::go()
{
    ShowControl::Request r;
    r.command = ShowControl::Go;
    r.chaser = m_chaser->id();
    m_doc->showControl()->setMainCueList(m_chaser->id());
    m_doc->showControl()->execute(r);
    tick(2);
}

void HazardArming_Test::waitForCheck()
{
    QTest::qWait(int(4 * MasterTimer::tick()) + 120);
    tick(10);
}

Fixture *HazardArming_Test::named(const char *name) const
{
    for (Fixture *f : m_doc->fixtures())
        if (f->name() == QLatin1String(name))
            return f;
    return nullptr;
}

/* This computer's @p role on the PMJ's @p control, as Learn… leaves it. */
bool HazardArming_Test::bindRole(int role, const QString &control)
{
    D *desk = m_doc->deskRecord();
    D::Binding b;
    b.identity = desk->identityOfUniverse(kBoardUniverse);
    b.device = kPmj;
    b.plugin = m_stub->name();
    b.channel = m_pmj->channelOf(control);
    b.control = control;
    return desk->setBinding(D::Role(role), b) && desk->isLive(D::Role(role));
}

/****************************************************************************
 * Tests
 ****************************************************************************/

void HazardArming_Test::twoKindsGuessedSetAndLoaded()
{
    QVERIFY(Fixture::behaviours().contains(Fixture::HazardBurstBehaviour));
    QVERIFY(Fixture::behaviours().contains(Fixture::HazardRunningBehaviour));
    QCOMPARE(Fixture::behaviourName(Fixture::HazardBurstBehaviour), QStringLiteral("Hazard — Burst"));
    QCOMPARE(Fixture::behaviourName(Fixture::HazardRunningBehaviour), QStringLiteral("Hazard — Running"));
    // The guesses: a burst of something, or something that runs.
    auto guess = [this](const QString &name) {
        Fixture *f = new Fixture(m_doc);
        f->setName(name);
        f->setChannels(1);
        f->setUniverse(1);
        f->setAddress(100);
        m_doc->addFixture(f);
        const Fixture::Behaviour b = FixtureRest::behaviour(f);
        m_doc->deleteFixture(f->id());
        return b;
    };
    for (const char *burst : { "Flame bar 1", "CO2 cannon", "Confetti blaster", "Sparkular left", "Pyro cue 3" })
        QCOMPARE(guess(QLatin1String(burst)), Fixture::HazardBurstBehaviour);
    for (const char *running : { "Fogger DSL", "Hazer USR", "Smoke machine" })
        QCOMPARE(guess(QLatin1String(running)), Fixture::HazardRunningBehaviour);

    // Saved only when set by hand; the old one-kind "Hazard" loads as the
    // guessed kind (and stays a hazard).
    auto load = [this](const QString &name, const QString &behavesAs) {
        QBuffer buf;
        buf.open(QIODevice::WriteOnly);
        QXmlStreamWriter w(&buf);
        Fixture f(m_doc);
        f.setID(9000);
        f.setName(name);
        f.setChannels(1);
        f.setUniverse(2);
        f.setAddress(10);
        f.saveXML(&w);
        buf.close();
        QByteArray xml = buf.data();
        if (!behavesAs.isEmpty())
            xml.replace("</Fixture>", "<BehavesAs>" + behavesAs.toUtf8() + "</BehavesAs></Fixture>");
        QXmlStreamReader r(xml);
        r.readNextStartElement();
        Fixture *back = new Fixture(m_doc);
        back->loadXML(r, m_doc, m_doc->fixtureDefCache());
        const int set = back->behaviourSetting();
        delete back;
        return set;
    };
    QCOMPARE(load(QStringLiteral("Hazer 2"), QStringLiteral("Hazard")), int(Fixture::HazardRunningBehaviour));
    QCOMPARE(load(QStringLiteral("Glitter gun"), QStringLiteral("Hazard")), int(Fixture::HazardBurstBehaviour));
    QCOMPARE(load(QStringLiteral("Stage wash 2"), QStringLiteral("HazardRunning")), int(Fixture::HazardRunningBehaviour));
    QCOMPARE(load(QStringLiteral("CO2 2"), QString()), -1);
    Fixture *jet = named("CO2 jet");
    jet->setBehaviourSetting(Fixture::HazardRunningBehaviour);
    {
        QBuffer buf;
        buf.open(QIODevice::WriteOnly);
        QXmlStreamWriter w(&buf);
        jet->saveXML(&w);
        QVERIFY(buf.data().contains("<BehavesAs>HazardRunning</BehavesAs>"));
    }
    jet->setBehaviourSetting(-1);
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&buf);
    jet->saveXML(&w);
    QVERIFY(!buf.data().contains("BehavesAs"));
}

void HazardArming_Test::offIsWhatItsDefinitionSays()
{
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("1-Down")));
    Fixture *hazer = named("Hazer");
    giveType(hazer, QStringLiteral("Test"), QStringLiteral("Odd laser"), QLCFixtureDef::Effect);
    HazardMarks marks;
    marks.kind = HazardMarks::Running;
    HazardMarks::Channel c;
    c.reviewed = true;
    c.output << HazardMarks::Range { 0, 9 } << HazardMarks::Range { 21, 255 };
    marks.channels.insert(QStringLiteral("Output"), c);
    hazer->fixtureDef()->setHazardMarks(marks);
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    m_doc->setMode(Doc::Operate);
    tick(2);
    QCOMPARE(at("Hazer"), 10);              // disarmed, no cue yet: off is 10
    go();                                   // the preset sets it out
    waitForCheck();
    QCOMPARE(at("Hazer"), 10);
    k->armHazards();
    waitForCheck();
    QCOMPARE(at("Hazer"), 10);              // armed, its cue sets it out: 0 would fire it
    go();                                   // the blast
    waitForCheck();
    QCOMPARE(at("Hazer"), 255);
    k->disarmHazards(QStringLiteral("the test"));
    tick(3);
    QCOMPARE(at("Hazer"), 10);
    // Unmarked, off is 0 as before.
    hazer->fixtureDef()->setHazardMarks(HazardMarks());
    hazer->setBehaviourSetting(Fixture::HazardRunningBehaviour);
    k->rebuild();
    tick(3);
    QCOMPARE(at("Hazer"), 0);
}

void HazardArming_Test::aBurstFiresOnlyWhileHeld()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    m_doc->setMode(Doc::Operate);
    QCOMPARE(k->hazardChipText(), QStringLiteral("Hazards: SAFE"));
    go();                                   // the preset
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    QVERIFY(k->hazardHeld());
    QCOMPARE(k->hazardChipText(), QStringLiteral("Hazards: HOLD DOWN · CO2 jet spotter READY — fires with the GO"));
    go();                                   // the blast, held
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 255);
    QCOMPARE(at("Stage wash"), 128);
    QVERIFY(k->hazardLive(named("CO2 jet")->id()));
    // Let go: safe the very next frame.
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    // Cut for its cue; the hazer the cue reached unarmed said skipped.
    QCOMPARE(k->hazardChipText(), QStringLiteral("Hazards: SAFE · CO2 jet cut by its spotter — stays off "
                                                 "until the next standby call · Hazer skipped — not armed"));
    // Spotter may resume is off (the default): held again, it stays off.
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(k->hazardCutBySpotter(named("CO2 jet")->id()));
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    // The hazer (Running) never fired: nothing armed it.
    QCOMPARE(at("Hazer"), 0);
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aRehearsalParksEveryHazard()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    m_doc->setMode(Doc::Operate);
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));          // armed
    QVERIFY(k->hazardsArmed());
    go();                                   // the preset: the blast is next
    waitForCheck();
    QCOMPARE(k->hazardHoldCall(jet), K::CallStandby);

    // Rehearsing: disarmed at once, the call withdrawn.
    k->setRehearsing(true);
    QVERIFY(k->rehearsing());
    QVERIFY(!k->hazardsArmed());
    waitForCheck();
    QCOMPARE(k->hazardHoldCall(jet), K::NoCall);
    QVERIFY(k->hazardsCalled().isEmpty());
    // Nothing arms: the desk's Arm, the Board operator's, a phone's.
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    QVERIFY(!k->hazardsArmed());
    QVERIFY(!k->setSpotterArmed(K::kBoardOperator, true));
    QVERIFY(!k->hazardsArmed());
    // Held through the blast's GO: the jet stays at 0, the hazer too.
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    go();
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(!k->hazardLive(jet));
    QCOMPARE(at("Hazer"), 0);
    QVERIFY(k->hazardsCalled().isEmpty());
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));

    // Over: still disarmed -- armed again only on purpose.
    k->setRehearsing(false);
    QVERIFY(!k->rehearsing());
    QVERIFY(!k->hazardsArmed());
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    QVERIFY(k->hazardsArmed());
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aCueReachedUnheldSkipsTheBurst()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    go();                                   // the blast, NOT held
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(k->hazardsSkipped().contains(named("CO2 jet")->id()));
    QCOMPARE(k->hazardSkippedText(), QStringLiteral("CO2 jet skipped — not held · Hazer skipped — not armed"));
    // Each for its own row: the cue, and whose part was missing.
    const Chaser *list = qobject_cast<const Chaser *>(m_doc->function(m_doc->showControl()->mainCueList()));
    QVERIFY(list != nullptr);
    const QString cue = list->stepCue(const_cast<Chaser *>(list)->currentStepIndex());
    QCOMPARE(k->hazardSkippedWhy(named("CO2 jet")->id()),
             QStringLiteral("Didn't fire in cue %1: Board operator wasn't holding").arg(cue));
    QCOMPARE(k->hazardSkippedWhy(named("Hazer")->id()),
             QStringLiteral("Didn't fire in cue %1: Board operator hadn't armed it").arg(cue));
    QVERIFY(k->hazardChipText().contains(QStringLiteral("CO2 jet skipped — not held")));
    // The hold comes late: the jet never fires late.
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    tick(5);
    QTest::qWait(150);
    tick(5);
    // What it says of that cue stands.
    QCOMPARE(k->hazardSkippedWhy(named("CO2 jet")->id()),
             QStringLiteral("Didn't fire in cue %1: Board operator wasn't holding").arg(cue));
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(!k->hazardLive(named("CO2 jet")->id()));
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::armedRunningStaysOnUntilKill()
{
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    QVERIFY(bindRole(D::HazardKill, QStringLiteral("3-Down")));
    K *k = m_doc->outputRuleKeeper();
    m_doc->setMode(Doc::Operate);
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));          // armed
    QVERIFY(k->hazardsArmed());
    QCOMPARE(k->hazardChipText(), QStringLiteral("Hazards: ARMED"));
    go();
    waitForCheck();
    go();                                   // the hazer to full
    waitForCheck();
    QCOMPARE(at("Hazer"), 255);
    QCOMPARE(at("CO2 jet"), 0);            // a burst needs the Hold
    go();                                   // the next cue: it stays on
    waitForCheck();
    QCOMPARE(m_chaser->currentStepIndex(), 2);
    QCOMPARE(at("Hazer"), 255);
    // The Kill: off the same frame, and disarmed.
    QVERIFY(m_pmj->press(QStringLiteral("3-Down")));
    tick(1);
    QCOMPARE(at("Hazer"), 0);
    QVERIFY(!k->hazardsArmed());
    QVERIFY(k->hazardChipText().startsWith(QStringLiteral("Hazards: SAFE")));
    QVERIFY(m_pmj->release(QStringLiteral("3-Down")));
    // Armed again: nothing until a cue sets it.
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    tick(5);
    QCOMPARE(at("Hazer"), 0);
    m_doc->setMode(Doc::Design);
}

/* A timeline ends on a cue with the hazer on, armed (only a cue list's own
   run fires one, so it is off): Hold at end keeps the wash up, and never
   lets the hazer out. */
void HazardArming_Test::holdAtEndNeverHoldsAHazard()
{
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    Show *show = new Show(m_doc);
    QVERIFY(m_doc->addFunction(show));
    Track *track = new Track();
    show->addTrack(track);
    ShowFunction *item = track->createShowFunction(m_chaser->id());
    item->setStartTime(0);
    item->setDuration(600000);

    m_doc->setMode(Doc::Operate);
    QVERIFY(m_doc->lastLookEnabled());
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));          // armed
    // The show's clock steps its list: from the end of the first cue to the blast.
    show->start(m_doc->masterTimer(), FunctionParent::master(), Chaser::UntimedCueMs - 100);
    tick(3);
    waitForCheck();
    waitForCheck();
    QCOMPARE(m_chaser->currentStepIndex(), 1);
    QCOMPARE(at("Stage wash"), 128);
    QCOMPARE(at("Hazer"), 0);
    show->stop(FunctionParent::master());
    tick(4);
    waitForCheck();
    QVERIFY(!m_chaser->isRunning());
    QVERIFY(m_doc->outputRuleKeeper()->hazardsArmed());
    QCOMPARE(at("Stage wash"), 128);        // held
    QVERIFY(m_doc->lastLook()->isActive());
    QCOMPARE(at("Hazer"), 0);
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::theSimpleDeskTurnsARunningHazardOff()
{
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 hazer = named("Hazer")->id();
    const uint abs = named("Hazer")->universeAddress();
    QCOMPARE(k->hazardAt(abs), hazer);
    QCOMPARE(k->hazardAt(named("Stage wash")->universeAddress()), Fixture::invalidId());
    QVERIFY(k->hazardDeskReason(hazer).contains(QStringLiteral("Hazard arm")));
    m_doc->setMode(Doc::Operate);
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));          // armed
    go();
    waitForCheck();
    go();                                   // the hazer to full
    waitForCheck();
    QCOMPARE(at("Hazer"), 255);
    QVERIFY(k->hazardLive(hazer));

    k->setDeskLevels({ { abs, 0 } });
    tick(1);
    QCOMPARE(at("Hazer"), 0);
    QVERIFY(!k->hazardLive(hazer));
    // A light the desk holds is no business of the hazard's.
    k->setDeskLevels({ { abs, 0 }, { named("Stage wash")->universeAddress(), 255 } });
    // Held off: a GO that sets it does nothing.
    go();
    waitForCheck();
    QCOMPARE(m_chaser->currentStepIndex(), 2);
    QCOMPARE(at("Hazer"), 0);
    // Let go of, still armed: off, not back on by itself.
    k->setDeskLevels({});
    waitForCheck();
    QVERIFY(k->hazardsArmed());
    QCOMPARE(at("Hazer"), 0);
    // Armed again changes nothing either.
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    waitForCheck();
    QCOMPARE(at("Hazer"), 0);
    if (!k->hazardsArmed())
        QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    // The next GO that sets it (Low haze) turns it on.
    go();
    waitForCheck();
    QCOMPARE(at("Hazer"), 50);
    m_doc->setMode(Doc::Design);
}

/* By hand on the Simple Desk (owner, 2026-12-23): only in Rehearsal, only
   while armed, and what closes it takes the level away for good. */
void HazardArming_Test::byHandARunningHazardIsNeverLeftUp()
{
    K *k = m_doc->outputRuleKeeper();
    const quint32 hazer = named("Hazer")->id();
    const uint abs = named("Hazer")->universeAddress();
    QString why;
    // Design, armed or not; Operate, armed or not; Rehearsal, not armed.
    QVERIFY(!k->setHandLevel(abs, 200, &why) && !why.isEmpty());
    k->armHazards();
    QVERIFY(!k->setHandLevel(abs, 200));
    m_doc->setMode(Doc::Operate);
    k->armHazards();
    QVERIFY(!k->setHandLevel(abs, 200));
    k->killHazards();
    m_doc->setRehearsalMode(true);
    QVERIFY(!k->setHandLevel(abs, 200));
    QVERIFY(!k->setHandLevel(named("Stage wash")->universeAddress(), 200));    // no hazard: not here
    k->armHazards();
    QVERIFY2(k->setHandLevel(abs, 200, &why), qPrintable(why));
    tick(1);
    QCOMPARE(at("Hazer"), 200);
    QVERIFY(k->hazardLive(hazer));
    QVERIFY(k->setHandLevel(abs, 90));
    tick(1);
    QCOMPARE(at("Hazer"), 90);

    k->releaseHand(hazer);

    // Each way out: dark by the next frame, before the main thread's event
    // loop turns, and arming again brings nothing back.
    const QList<QPair<QString, std::function<void()> > > ways = {
        { "Kill", [k]() { k->killHazards(); } },
        { "disarmed", [k]() { k->disarmHazards(QStringLiteral("a test")); } },
        { "disarmed from another thread", [k]() {
              std::thread([k]() { k->disarmHazards(QStringLiteral("a test")); }).join(); } },
        { "the emergency stop", [k]() { k->emergencyStop(); } },
        { "Operate", [this]() { m_doc->setRehearsalMode(false); } },
        { "Design", [this]() { m_doc->setMode(Doc::Design); } },
        { "Rehearse", [k]() { k->setRehearsing(true); } },
        { "the lockout", [k]() { k->setHazardLockout(true); } },
        { "Blind", [this]() { m_doc->inputOutputMap()->setOutputInhibited(true); } },
        { "Blackout", [this]() { m_doc->inputOutputMap()->setBlackout(true); } },
        { "parked", [this, hazer]() { m_doc->programmer()->parkFixtures({ hazer }); } },
        { "moved", [this]() { named("Hazer")->setAddress(20); } },
        { "let go of", [k, hazer]() { k->releaseHand(hazer); } },
        { "Off on the desk", [k, abs]() { k->setDeskLevels({ { abs, 0 } }); } },
    };
    for (const auto &way : ways)
    {
        k->setDeskLevels({});
        k->setRehearsing(false);
        k->setHazardLockout(false);
        m_doc->inputOutputMap()->setOutputInhibited(false);
        m_doc->inputOutputMap()->setBlackout(false);
        m_doc->programmer()->unparkFixtures({ hazer });
        named("Hazer")->setAddress(abs);
        k->rebuild();
        m_doc->setRehearsalMode(true);
        k->armHazards();
        tick(1);
        QVERIFY2(at("Hazer") == 0, qPrintable(way.first));
        QVERIFY2(k->setHandLevel(abs, 200, &why), qPrintable(way.first + ": " + why));
        tick(1);
        QVERIFY2(at("Hazer") == 200, qPrintable(way.first));
        way.second();
        tick(1);
        QVERIFY2(at("Hazer") == 0, qPrintable(way.first));
        QCoreApplication::processEvents();
        QVERIFY2(k->handLevels().isEmpty(), qPrintable(way.first));
        // Nor raised in it: ACTIVE would stand beside a unit that is dark.
        if (way.first == QLatin1String("Blackout"))
            QVERIFY(!k->setHandLevel(abs, 200, &why) && why.contains(QLatin1String("Blackout")));
        // Everything open again: nothing waited up.
        k->setRehearsing(false);
        k->setHazardLockout(false);
        m_doc->inputOutputMap()->setOutputInhibited(false);
        m_doc->inputOutputMap()->setBlackout(false);
        m_doc->setRehearsalMode(true);
        k->armHazards();
        tick(2);
        QVERIFY2(at("Hazer") == 0, qPrintable(way.first));
    }
    m_doc->setMode(Doc::Design);
}

/* Blind keeps the last frame on the rig, where no Kill reaches it: a hazard
   its cue has on goes to safe in it, and a Kill pressed in Blind stands. */
void HazardArming_Test::blindNeverFreezesAHazardOn()
{
    K *k = m_doc->outputRuleKeeper();
    InputOutputMap *iom = m_doc->inputOutputMap();
    auto open = qScopeGuard([iom]() { iom->setOutputInhibited(false); });
    m_doc->setMode(Doc::Operate);
    k->armHazards();
    go();
    waitForCheck();
    go();                                   // the hazer to full, by its cue
    waitForCheck();
    QCOMPARE(at("Hazer"), 255);
    Universe *u = iom->universesSnapshot().at(0);
    iom->setOutputInhibited(true);
    const QByteArray rig = u->heldBaseFrame();
    const int hazer = int(named("Hazer")->address());
    QCOMPARE(int(uchar(rig.at(hazer))), 0);
    // The rest of the frame is the look from before Blind.
    bool lit = false;
    for (int c = 0; c < rig.size(); ++c)
        lit = lit || rig.at(c) != 0;
    QVERIFY(lit);
    tick(3);
    QCOMPARE(int(uchar(u->heldBaseFrame().at(hazer))), 0);
    iom->setOutputInhibited(false);
    tick(3);
    QCOMPARE(at("Hazer"), 255);             // still armed, still its cue's
    // Upside down on the wire: its off is 255 out, a raw 0 would be full on.
    ChannelModifier inverted;
    inverted.setModifierMap({ qMakePair(uchar(0), uchar(255)), qMakePair(uchar(255), uchar(0)) });
    u->setChannelModifier(ushort(hazer), &inverted);
    tick(1);
    QCOMPARE(at("Hazer"), 0);
    iom->setOutputInhibited(true);
    QCOMPARE(int(uchar(u->heldBaseFrame().at(hazer))), 255);
    iom->setOutputInhibited(false);
    u->setChannelModifier(ushort(hazer), nullptr);
    tick(3);
    QCOMPARE(at("Hazer"), 255);
    iom->setOutputInhibited(true);
    k->killHazards();
    iom->setOutputInhibited(false);
    tick(3);
    QCOMPARE(at("Hazer"), 0);
    m_doc->setMode(Doc::Design);
}

/* Blind still sends what ignores Blackout (house lights, relays), but a hazer
   set so goes off as every hazard does: on the wire, as Blind begins and in
   every frame after it. */
void HazardArming_Test::blindTurnsOffAHazerThatIgnoresBlackout()
{
    K *k = m_doc->outputRuleKeeper();
    InputOutputMap *iom = m_doc->inputOutputMap();
    auto open = qScopeGuard([iom]() {
        iom->setBlackout(false);
        iom->setOutputInhibited(false);
    });
    QVERIFY(iom->setOutputPatch(0, m_stub->name(), QString(), 0));
    named("Hazer")->setOutputRules(Fixture::ExemptBlackout);
    named("Stage wash")->setOutputRules(Fixture::ExemptBlackout);
    k->rebuild();
    const int hazer = int(named("Hazer")->address());
    const int wash = int(named("Stage wash")->address());
    auto sent = [&](int address) { return int(uchar(m_stub->m_universe.at(address))); };
    m_doc->setMode(Doc::Operate);
    k->armHazards();
    go();
    waitForCheck();
    go();                                   // the hazer to full, by its cue
    waitForCheck();
    QCOMPARE(sent(hazer), 255);
    const int level = sent(wash);
    QVERIFY(level > 0);

    iom->setOutputInhibited(true);
    QCOMPARE(sent(hazer), 0);
    tick(3);
    QCOMPARE(sent(hazer), 0);
    QCOMPARE(sent(wash), level);            // a light that ignores Blackout stays
    iom->setBlackout(true);
    QCOMPARE(sent(hazer), 0);
    tick(3);
    QCOMPARE(sent(hazer), 0);
    iom->setBlackout(false);
    tick(3);
    QCOMPARE(sent(hazer), 0);
    go();                                   // "After", in Blind: it tracks on
    waitForCheck();
    QCOMPARE(sent(hazer), 0);

    // Upside down on the wire: its off is 255 out, a raw 0 would be full on.
    Universe *u = iom->universesSnapshot().at(0);
    ChannelModifier inverted;
    inverted.setModifierMap({ qMakePair(uchar(0), uchar(255)), qMakePair(uchar(255), uchar(0)) });
    u->setChannelModifier(ushort(hazer), &inverted);
    tick(3);
    QCOMPARE(sent(hazer), 255);
    u->setChannelModifier(ushort(hazer), nullptr);
    tick(3);
    QCOMPARE(sent(hazer), 0);
    iom->setOutputInhibited(false);

    // Blackout is as it was: it takes back every hazard, on and off, and
    // a hazer that ignores it runs from the next GO, Blackout on or not.
    go();                                   // "Low haze"
    waitForCheck();
    QCOMPARE(sent(hazer), 50);
    iom->setBlackout(true);
    tick(3);
    QCOMPARE(sent(hazer), 0);
    QVERIFY(k->hazardsArmed());
    go();                                   // "Haze out"
    waitForCheck();
    go();                                   // "Slow haze", over 2 s
    waitForCheck();
    QVERIFY(sent(hazer) > 0);
    iom->setBlackout(false);
    tick(3);
    QCOMPARE(sent(hazer), 0);
    m_doc->setMode(Doc::Design);
}

/* Where its definition says 0 is not off: the desk's Off, the bottom of its
   slider and Blind all send the value that is (10 here), never 0. */
void HazardArming_Test::byHandOffIsWhatItsDefinitionSays()
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    Fixture *hazer = named("Hazer");
    const uint abs = hazer->universeAddress();
    giveType(hazer, QStringLiteral("Test"), QStringLiteral("Odd laser"), QLCFixtureDef::Effect);
    HazardMarks marks;
    marks.kind = HazardMarks::Running;
    HazardMarks::Channel c;
    c.reviewed = true;
    c.output << HazardMarks::Range { 0, 9 } << HazardMarks::Range { 21, 255 };
    marks.channels.insert(QStringLiteral("Output"), c);
    hazer->fixtureDef()->setHazardMarks(marks);
    k->rebuild();
    m_doc->setRehearsalMode(true);
    k->armHazards();
    tick(2);
    QCOMPARE(at("Hazer"), 10);
    // Off on the desk.
    k->setDeskLevels({ { abs, 0 } });
    tick(1);
    QCOMPARE(at("Hazer"), 10);
    k->setDeskLevels({});
    // By hand: up, and down to the bottom.
    QString why;
    QVERIFY2(k->setHandLevel(abs, 200, &why), qPrintable(why));
    tick(1);
    QCOMPARE(at("Hazer"), 200);
    QVERIFY(k->hazardLive(hazer->id()));
    QVERIFY(k->setHandLevel(abs, 0));
    tick(1);
    QCOMPARE(at("Hazer"), 10);
    QVERIFY(!k->hazardLive(hazer->id()));
    QCOMPARE(int(k->handLevels().value(abs)), 10);
    // Blind, with it up.
    QVERIFY(k->setHandLevel(abs, 200));
    tick(1);
    InputOutputMap *iom = m_doc->inputOutputMap();
    auto open = qScopeGuard([iom]() { iom->setOutputInhibited(false); });
    iom->setOutputInhibited(true);
    QCOMPARE(int(uchar(iom->universesSnapshot().at(0)->heldBaseFrame().at(int(hazer->address())))), 10);
    m_doc->setMode(Doc::Design);
}

/* The hand has it: its cue does not, nor when let go of, until a GO. */
void HazardArming_Test::byHandOverItsCue()
{
    K *k = m_doc->outputRuleKeeper();
    const uint abs = named("Hazer")->universeAddress();
    m_doc->setRehearsalMode(true);
    k->armHazards();
    go();
    waitForCheck();
    go();                                   // the hazer to full, by its cue
    waitForCheck();
    QCOMPARE(at("Hazer"), 255);
    QVERIFY(k->setHandLevel(abs, 40));
    tick(1);
    QCOMPARE(at("Hazer"), 40);
    go();                                   // tracks on: still the hand's
    waitForCheck();
    QCOMPARE(at("Hazer"), 40);
    k->releaseHand(named("Hazer")->id());
    waitForCheck();
    QCOMPARE(at("Hazer"), 0);
    go();                                   // Low haze: its cue's again
    waitForCheck();
    QCOMPARE(at("Hazer"), 50);
    // Kept off on the desk: not raised by hand until let go of there.
    k->setDeskLevels({ { abs, 0 } });
    QVERIFY(!k->setHandLevel(abs, 200));
    tick(1);
    QCOMPARE(at("Hazer"), 0);
    m_doc->setMode(Doc::Design);
}

/* A Burst by hand: only while its hold is down, and to its limit. */
void HazardArming_Test::byHandABurstNeedsItsHold()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    const uint abs = named("CO2 jet")->universeAddress();
    m_doc->setRehearsalMode(true);
    QVERIFY(k->setFiringNow(named("CO2 jet")->id(), K::Firing::Live));    // a Burst starts dry here
    k->armHazards();
    QVERIFY(!k->setHandLevel(abs, 255));                    // armed is not held
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    QVERIFY(k->setHandLevel(abs, 255));
    tick(1);
    QCOMPARE(at("CO2 jet"), 255);
    // Let go of on the input's thread: dark by the next frame; held again
    // before the level is taken away, it does not come back.
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    tick(2);
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(k->handLevels().isEmpty());
    // Its limit, however the fader is pumped under one press.
    k->m_handBursts[named("CO2 jet")->id()].press = k->pressCount(1);
    k->m_handBursts[named("CO2 jet")->id()].usedMs = k->handLimitMs(named("CO2 jet")->id()) - 150;
    QVERIFY(k->setHandLevel(abs, 255));
    tick(1);
    QCOMPARE(at("CO2 jet"), 255);
    std::this_thread::sleep_for(std::chrono::milliseconds(170));
    tick(1);                                                // the output's own thread
    QCOMPARE(at("CO2 jet"), 0);
    QTRY_VERIFY(k->handLevels().isEmpty());
    QString why;
    QVERIFY(!k->setHandLevel(abs, 255, &why));
    QVERIFY2(why.contains(QStringLiteral("limit")), qPrintable(why));
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    QVERIFY(k->setHandLevel(abs, 255));                     // a new press: afresh
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

/* The master lockout: over every arm, hold, cue and key, kept on this
   computer, and off it leaves everything disarmed. */
void HazardArming_Test::theLockoutStopsEverything()
{
    auto clean = qScopeGuard([]() { QSettings().remove(QStringLiteral("hazards/lockout")); });
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    QVERIFY(bindRole(D::HazardLockout, QStringLiteral("4-Down")));
    K *k = m_doc->outputRuleKeeper();
    m_doc->setMode(Doc::Operate);
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    go();
    waitForCheck();
    go();
    waitForCheck();
    QCOMPARE(at("Hazer"), 255);
    QVERIFY(m_pmj->tap(QStringLiteral("4-Down")));          // locked out
    tick(1);
    QCOMPARE(at("Hazer"), 0);
    QVERIFY(k->hazardsLockedOut() && !k->hazardsArmed());
    QCOMPARE(k->hazardChipText(), QStringLiteral("Hazards: LOCKED OUT"));
    QVERIFY(k->hazardDeskReason(named("Hazer")->id()).contains(QStringLiteral("locked out")));
    // The Arm key, a hold, a phone's arm, a GO: nothing.
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    QVERIFY(!k->hazardsArmed());
    QVERIFY(!k->setSpotterArmed(K::kBoardOperator, true));
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    QVERIFY(!k->hazardHeld());
    go();
    waitForCheck();
    QCOMPARE(at("Hazer"), 0);
    QCOMPARE(at("CO2 jet"), 0);
    // Kept on this computer: another start of the app reads it.
    {
        Doc other(nullptr);
        QVERIFY(other.outputRuleKeeper()->hazardsLockedOut());
    }
    // Off: disarmed, the hold still down counts only once let go of.
    QVERIFY(m_pmj->tap(QStringLiteral("4-Down")));
    QVERIFY(!k->hazardsLockedOut() && !k->hazardsArmed() && !k->hazardHeld());
    tick(2);
    QCOMPARE(at("Hazer"), 0);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    QVERIFY(k->hazardHeld());
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    QVERIFY(k->hazardsArmed());
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::theSimpleDeskEndsABurst()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    const uint abs = named("CO2 jet")->universeAddress();
    QVERIFY(k->hazardDeskReason(named("CO2 jet")->id()).contains(QStringLiteral("Hazard hold")));
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));        // after its standby call
    go();
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 255);
    k->setDeskLevels({ { abs, 0 } });
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    // Let go of with the Hold still down: over, its span with it.
    k->setDeskLevels({});
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 0);
    go();                                   // the cue that tracks it on
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 0);             // a burst needs a new press
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::unarmedRunningWaitsForTheNextCue()
{
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    K *k = m_doc->outputRuleKeeper();
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    go();                                   // the hazer's cue, unarmed
    waitForCheck();
    QCOMPARE(at("Hazer"), 0);
    QVERIFY(k->hazardSkippedText().contains(QStringLiteral("Hazer skipped — not armed")));
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));          // armed after
    tick(5);
    QTest::qWait(150);
    tick(5);
    QCOMPARE(at("Hazer"), 0);               // not fired late
    go();                                   // the next cue sets it (it tracks)
    waitForCheck();
    QCOMPARE(at("Hazer"), 255);
    QVERIFY(k->hazardSkippedText().isEmpty() || !k->hazardSkippedText().contains(QStringLiteral("Hazer")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::stopsAndOpeningDisarm()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    K *k = m_doc->outputRuleKeeper();
    m_doc->setMode(Doc::Operate);
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    go();
    waitForCheck();
    // Pressed after the blast's standby call (board Q402 A).
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    go();
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 255);
    QCOMPARE(at("Hazer"), 255);
    // The emergency stop: off and disarmed; the Hold still down counts
    // only once let go of.
    ShowControl::Request off;
    off.command = ShowControl::AllOff;
    m_doc->showControl()->execute(off);
    tick(2);
    QCOMPARE(at("CO2 jet"), 0);
    QCOMPARE(at("Hazer"), 0);
    QVERIFY(!k->hazardsArmed());
    QVERIFY(!k->hazardHeld());
    QVERIFY(k->hazardChipText().startsWith(QStringLiteral("Hazards: SAFE")));
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));        // still down: not a hold
    QVERIFY(!k->hazardHeld());
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));        // a fresh press is
    QVERIFY(k->hazardHeld());
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));

    // Stop ALL disarms too.
    QTest::qWait(100);
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    QVERIFY(k->hazardsArmed());
    k->holdStageMachinery();        // what Stop ALL and Fade and stop call first
    QVERIFY(!k->hazardsArmed());

    // Another show opened: disarmed.
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    QVERIFY(k->hazardsArmed());
    m_doc->clearContents();
    QVERIFY(!k->hazardsArmed());
    QVERIFY(!k->hazardHeld());
}

void HazardArming_Test::theRecordIsKeptInAFile()
{
    QTemporaryDir dir;
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    {
        HazardRecord record(m_doc, dir.path());
        record.setShowFile(QStringLiteral("/shows/Dance.qlcc"));
        // Nothing happened yet: no file.
        QVERIFY(QDir(dir.path()).entryList({ QStringLiteral("*.log") }).isEmpty());
        m_doc->setRehearsalMode(true);
        QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
        go();
        waitForCheck();
        go();                               // the blast: the hazer to full
        waitForCheck();
        QCOMPARE(at("Hazer"), 255);
        m_doc->outputRuleKeeper()->killHazards();
        QCoreApplication::processEvents();
        m_doc->setRehearsalMode(false);
        m_doc->setMode(Doc::Design);
    }
    // The app is gone: the lines are there.
    const QStringList files = QDir(dir.path()).entryList({ QStringLiteral("hazards-*.log") });
    QCOMPARE(files.size(), 1);
    QFile f(dir.filePath(files.first()));
    QVERIFY(f.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString all = QString::fromUtf8(f.readAll());
    const QStringList lines = all.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    QVERIFY2(lines.size() >= 3, qPrintable(all));
    QVERIFY2(lines.first().endsWith(QStringLiteral("Show: Dance.qlcc")), qPrintable(all));
    const QString today = QDate::currentDate().toString(Qt::ISODate);
    for (const QString &l : lines)
        QVERIFY2(l.startsWith(today), qPrintable(l));       // (a run over midnight aside)
    QCOMPARE(lines.filter(QStringLiteral("Show: ")).size(), 1);
    QVERIFY2(!lines.filter(QRegularExpression(QStringLiteral("REHEARSAL · no cue · .*arm"),
                                              QRegularExpression::CaseInsensitiveOption)).isEmpty(), qPrintable(all));
    const ShowTreeController *st = m_doc->showTree();
    const QString cue = st->cueLabel(st->productions().first().lists.first(), 1);
    QVERIFY2(!lines.filter(QStringLiteral("REHEARSAL · %1 · Hazer on at 255").arg(cue)).isEmpty(), qPrintable(all));
}

void HazardArming_Test::lastSentTodayIsWhatWentOut()
{
    QSettings().remove(HazardSentToday::settingsGroup());
    QTemporaryDir dir;
    const QString file = dir.filePath(QStringLiteral("Dance.qlcc"));
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    K *k = m_doc->outputRuleKeeper();
    HazardSentToday *sent = k->sentToday();
    sent->setShowFile(file);
    const quint32 hazer = named("Hazer")->id(), jet = named("CO2 jet")->id();
    QCOMPARE(sent->text(hazer), QStringLiteral("Not sent today"));
    const ShowTreeController *st = m_doc->showTree();
    const ShowTree::CueList list = st->productions().first().lists.first();
    // A frame goes to the output while it waits, as the running show's does.
    auto frames = [this](int ms) {
        for (int i = 0; i < ms / 10; ++i)
        {
            tick(1);
            QTest::qWait(10);
        }
    };
    m_doc->setRehearsalMode(true);
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    go();
    waitForCheck();
    go();                               // the blast: the hazer on, the jet not held
    waitForCheck();
    QCOMPARE(at("Hazer"), 255);
    // On, but its universe goes nowhere: that is not sent.
    frames(200);
    QVERIFY(k->hazardLive(hazer));
    QVERIFY(!sent->entry(hazer).at.isValid());
    QVERIFY(m_doc->inputOutputMap()->setOutputPatch(0, m_stub->name(), QString(), 0));
    // Nor is it in a Blackout: held at nothing by this output.
    m_doc->inputOutputMap()->outputPatch(0)->setBlackout(true);
    frames(200);
    QVERIFY(!sent->entry(hazer).at.isValid());
    m_doc->inputOutputMap()->outputPatch(0)->setBlackout(false);
    frames(400);
    HazardSentToday::Entry e = sent->entry(hazer);
    QVERIFY(e.at.isValid());
    QCOMPARE(e.cue, st->cueLabel(list, 1));
    QCOMPARE(e.mode, QStringLiteral("Rehearsal"));
    QCOMPARE(e.clearedBy, k->spotterNames(k->spottersOf(hazer)));
    QVERIFY(!e.skippedAt.isValid());
    // The jet was left out, and says why; it never went out.
    e = sent->entry(jet);
    QVERIFY(!e.at.isValid());
    QCOMPARE(e.skippedCue, st->cueLabel(list, 1));
    QCOMPARE(e.skippedWhy, QStringLiteral("not held"));
    QVERIFY2(sent->text(jet).startsWith(QStringLiteral("Not sent today · ")), qPrintable(sent->text(jet)));
    // Still on in the next cue: that one sent it last.
    go();
    waitForCheck();
    frames(200);
    QCOMPARE(sent->entry(hazer).cue, st->cueLabel(list, 2));
    // Killed, and the next cue finds it disarmed: said beside when it was sent.
    k->killHazards();
    go();
    waitForCheck();
    e = sent->entry(hazer);
    QCOMPARE(e.cue, st->cueLabel(list, 2));
    QCOMPARE(e.skippedCue, st->cueLabel(list, 3));
    QCOMPARE(e.skippedWhy, QStringLiteral("not armed"));
    QTest::qWait(400);                  // on disk
    m_doc->setRehearsalMode(false);
    m_doc->setMode(Doc::Design);

    // The app again, the same day, the same show: all there.
    {
        HazardSentToday again(m_doc);
        QVERIFY(!again.entry(hazer).at.isValid());
        again.setShowFile(file);
        QCOMPARE(again.text(hazer), sent->text(hazer));
        QCOMPARE(again.text(jet), sent->text(jet));
        HazardSentToday other(m_doc);
        other.setShowFile(dir.filePath(QStringLiteral("Other.qlcc")));
        QCOMPARE(other.text(hazer), QStringLiteral("Not sent today"));
        // Patched somewhere else: that one has not been sent. Back: it has.
        const quint32 was = named("Hazer")->address();
        named("Hazer")->setAddress(300);
        QCOMPARE(again.text(hazer), QStringLiteral("Not sent today"));
        named("Hazer")->setAddress(was);
        QVERIFY(again.entry(hazer).at.isValid());
    }
    // The next day: nothing from the day before.
    {
        QSettings s;
        s.beginGroup(HazardSentToday::settingsGroup());
        const QStringList shows = s.childGroups();
        QCOMPARE(shows.size(), 1);
        const QString one = shows.first() + QLatin1Char('/') + QString::number(hazer);
        const QString before = QDateTime::currentDateTime().addDays(-1).toString(Qt::ISODate);
        s.setValue(one + QStringLiteral("/at"), before);
        s.setValue(one + QStringLiteral("/skippedAt"), before);
    }
    HazardSentToday tomorrow(m_doc);
    tomorrow.setShowFile(file);
    QCOMPARE(tomorrow.text(hazer), QStringLiteral("Not sent today"));
    QSettings().remove(HazardSentToday::settingsGroup());
}

void HazardArming_Test::theSpottersDeviceLostDisarms()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    K *k = m_doc->outputRuleKeeper();
    m_doc->setMode(Doc::Operate);
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    go();
    waitForCheck();
    // Pressed after the blast's standby call (board Q402 A).
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    go();
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 255);
    QCOMPARE(at("Hazer"), 255);
    // The cable out, the Hold still held in the spotter's hand.
    QVERIFY2(m_pmj->unplug(), qPrintable(m_pmj->lastError()));
    QCoreApplication::processEvents();
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    QCOMPARE(at("Hazer"), 0);
    QVERIFY(!k->hazardsArmed());
    QVERIFY(!k->hazardHeld());
    // Disarmed, said (the next cue's standby call may follow it, board Q402 A).
    QVERIFY2(!k->hazardLog().filter(QStringLiteral("Disarmed: ")).isEmpty(),
             qPrintable(k->hazardLog().join(QLatin1Char('\n'))));
    // Back in: nothing fires until armed again and a cue sets it.
    QVERIFY(m_pmj->replug({ { QStringLiteral("1-Down"), 127 } }));
    QCoreApplication::processEvents();
    tick(5);
    QVERIFY(!k->hazardHeld());
    QCOMPARE(at("CO2 jet"), 0);
    QCOMPARE(at("Hazer"), 0);
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::theControlsAreRefusedOnGoAndTheKeyboard()
{
    D *desk = m_doc->deskRecord();
    QVERIFY(bindRole(D::Go, QStringLiteral("Go")));
    const quint32 goCh = m_pmj->channelOf(QStringLiteral("Go"));
    // On GO's control: refused, named.
    QVERIFY(!desk->learnRefusal(D::HazardArm, kBoardUniverse, goCh).isEmpty());
    QVERIFY(!desk->learnRefusal(D::HazardHold, kBoardUniverse, goCh).isEmpty());
    QVERIFY(desk->learnRefusal(D::HazardArm, kBoardUniverse, m_pmj->channelOf(QStringLiteral("2-Down"))).isEmpty());
    // On a computer key: refused.
    QVERIFY(desk->learnRefusal(D::HazardArm, ControlMap::KeyboardUniverse, Qt::Key_A)
                .contains(QStringLiteral("keyboard")));
    // Learned by pressing: GO's control is refused, a free button taken.
    QSignalSpy refused(desk, &D::learnRefused);
    QVERIFY(desk->learn(D::HazardArm));
    desk->handleInput(ControlMap::KeyboardUniverse, Qt::Key_A, 255);
    QCOMPARE(refused.count(), 1);
    QVERIFY(m_pmj->tap(QStringLiteral("Go")));
    QVERIFY(refused.count() >= 2);
    QVERIFY(!desk->isSet(D::HazardArm));
    QVERIFY(desk->isSet(D::Go));
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    QVERIFY(desk->isSet(D::HazardArm));
    QCOMPARE(desk->binding(D::HazardArm).channel, m_pmj->channelOf(QStringLiteral("2-Down")));
    // The show's own emergency stop on a control: refused there too.
    const quint32 down4 = m_pmj->channelOf(QStringLiteral("4-Down"));
    m_doc->controlMap()->setBinding({ kBoardUniverse, down4, ControlMap::emergencyStop(), ControlMap::Toggle });
    QVERIFY(!desk->learnRefusal(D::HazardKill, kBoardUniverse, down4).isEmpty());
    // On GO's device: allowed, and the setup says a device of its own is better.
    QVERIFY(desk->hazardDeviceNote().contains(kPmj));
}

void HazardArming_Test::parkAndEditsNeverFire()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    K *k = m_doc->outputRuleKeeper();
    // Design: armed and held, a pick of the blast fires nothing.
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    m_doc->showTree()->pickCue(m_c2);
    tick(20);
    QCOMPARE(at("Stage wash"), 128);
    QCOMPARE(at("CO2 jet"), 0);
    QCOMPARE(at("Hazer"), 0);
    m_doc->showTree()->stopPreview();
    tick(5);
    // A run fires it in Operate; back in Design it is out, picks and all.
    m_doc->setMode(Doc::Operate);
    k->armHazards();
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    go();
    waitForCheck();
    QCOMPARE(at("Hazer"), 255);
    m_doc->setMode(Doc::Design);
    m_doc->showTree()->pickCue(m_c2);
    tick(1);
    QCOMPARE(at("Hazer"), 0);
    QCOMPARE(at("CO2 jet"), 0);
    m_doc->showTree()->stopPreview();
    // Parked: off, armed or not, a GO or not.
    m_doc->setMode(Doc::Operate);
    m_doc->programmer()->parkFixtures({ named("Hazer")->id() });
    tick(2);
    QVERIFY(k->isParkedHazard(named("Hazer")->id()));
    go();
    waitForCheck();
    QCOMPARE(at("Hazer"), 0);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->programmer()->unparkAllFixtures();
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aRunInDesignFiresNothing()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id(), hazer = named("Hazer")->id(), wash = named("Stage wash")->id();
    QCOMPARE(m_doc->mode(), Doc::Design);
    QSignalSpy pictures(k, SIGNAL(hazardPictureChanged()));

    // Cleared every way there is, then the run: its lights play, its hazards don't.
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    QVERIFY(k->hazardsArmed());
    QVERIFY(k->hazardChipText().contains(QStringLiteral("SAFE (Design)")));
    go();
    waitForCheck();
    k->updateHazardCall();
    QCOMPARE(int(k->hazardHoldCall(jet)), int(K::NoCall));      // no spotter is called
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    for (const QString &chip : k->hazardChipVariants())
        QVERIFY2(chip.contains(QStringLiteral("SAFE")), qPrintable(chip));
    go();                                                          // The blast
    for (int i = 0; i < 20; ++i)
    {
        tick(1);
        QCOMPARE(at("CO2 jet"), 0);
        QCOMPARE(at("Hazer"), 0);
    }
    waitForCheck();
    QCOMPARE(at("Stage wash"), 128);
    QCOMPARE(at("CO2 jet"), 0);
    QCOMPARE(at("Hazer"), 0);
    QVERIFY(!k->hazardLive(jet) && !k->hazardLive(hazer));

    // The picture says what the cue would do, and only the picture.
    k->updateHazardPicture();
    QVERIFY(pictures.count() > 0);
    QByteArray levels;
    QCOMPARE(int(k->hazardPicture(jet, &levels)), int(K::PicturePreview));
    QCOMPARE(int(uchar(levels.at(0))), 255);
    QCOMPARE(int(uchar(k->drawnValues(named("Hazer")).at(0))), 255);
    QCOMPARE(int(uchar(named("Hazer")->channelValues().at(0))), 0);
    QCOMPARE(int(k->hazardPicture(wash)), int(K::PictureOutput));

    // Into Operate with that cue still up: it was never cleared there.
    m_doc->setMode(Doc::Operate);
    waitForCheck();
    k->updateHazardPicture();
    QCOMPARE(at("CO2 jet"), 0);
    QCOMPARE(at("Hazer"), 0);
    QCOMPARE(int(k->hazardPicture(jet)), int(K::PictureOutput));   // the picture is the output
    QCOMPARE(int(uchar(k->drawnValues(named("Hazer")).at(0))), 0);
    QVERIFY(!k->hazardChipText().contains(QStringLiteral("Design")));
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::backToDesignTakesItOut()
{
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    m_doc->setMode(Doc::Operate);
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    go();
    waitForCheck();
    go();
    waitForCheck();
    QCOMPARE(at("Hazer"), 255);
    m_doc->setMode(Doc::Design);
    tick(2);
    QCOMPARE(at("Hazer"), 0);
}

void HazardArming_Test::thePictureOfAPickedCue()
{
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id(), hazer = named("Hazer")->id();
    m_doc->showTree()->pickCue(m_c4);                              // Low haze: 50, no jet
    tick(20);
    k->updateHazardPicture();
    QByteArray levels;
    QCOMPARE(int(k->hazardPicture(hazer, &levels)), int(K::PicturePreview));
    QCOMPARE(int(uchar(levels.at(0))), 50);
    QCOMPARE(int(k->hazardPicture(jet)), int(K::PictureOutput));  // the cue sets it out
    QCOMPARE(at("Hazer"), 0);
    // Parked is off, in the picture as well.
    m_doc->programmer()->parkFixtures({ hazer });
    tick(2);
    k->updateHazardPicture();
    QCOMPARE(int(k->hazardPicture(hazer)), int(K::PictureOutput));
    m_doc->programmer()->unparkAllFixtures();
    m_doc->showTree()->stopPreview();
    tick(5);
    k->updateHazardPicture();
    QCOMPARE(int(k->hazardPicture(hazer)), int(K::PictureOutput));
}

void HazardArming_Test::rehearsalShowsWhatWasHeld()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id(), hazer = named("Hazer")->id();
    m_doc->setRehearsalMode(true);
    QCOMPARE(m_doc->mode(), Doc::Operate);
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));                // armed; nobody holds the jet
    go();
    waitForCheck();
    go();
    waitForCheck();
    k->updateHazardPicture();
    QCOMPARE(at("Hazer"), 255);
    QCOMPARE(at("CO2 jet"), 0);
    QCOMPARE(int(k->hazardPicture(jet)), int(K::PictureSkipped));
    QCOMPARE(int(k->hazardPicture(hazer)), int(K::PictureOutput)); // really out
    // Held is drawn as an outline: its values stay what goes out.
    QCOMPARE(int(uchar(k->drawnValues(named("CO2 jet")).at(0))), 0);
    // The cue that sets it out ends it.
    go();
    waitForCheck();
    go();                                                          // Low haze, jet out
    waitForCheck();
    k->updateHazardPicture();
    QCOMPARE(int(k->hazardPicture(jet)), int(K::PictureOutput));
    // The same run in Operate shows only what goes out.
    m_doc->setRehearsalMode(false);
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::nobodyOnItsListNeverFires()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id(), hazer = named("Hazer")->id(), wash = named("Stage wash")->id();
    QVERIFY(!k->hasNoSpotter(jet) && !k->hasNoSpotter(hazer));     // no list: the Board operator's
    QVERIFY(k->setSpottersOf(jet, {}) && k->setSpottersOf(hazer, {}));
    k->rebuild();
    QVERIFY(k->hasNoSpotter(jet) && k->hasNoSpotter(hazer));
    QVERIFY(!k->hasNoSpotter(wash));
    for (int mode = 0; mode < 3; ++mode)                           // Design, Rehearsal, Operate
    {
        if (mode == 1)
            m_doc->setRehearsalMode(true);
        else
            m_doc->setMode(mode == 0 ? Doc::Design : Doc::Operate);
        QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
        for (int i = 0; i < 2; ++i)                                // Preset, The blast
        {
            go();
            waitForCheck();
            QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
        }
        QCOMPARE(at("Stage wash"), 128);
        QVERIFY2(at("CO2 jet") == 0 && at("Hazer") == 0, qPrintable(QString::number(mode)));
        QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
        m_chaser->stop(FunctionParent::master());
        tick(5);
        m_doc->setRehearsalMode(false);
        m_doc->setMode(Doc::Design);
    }
}

void HazardArming_Test::intoOperateDisarms()
{
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    K *k = m_doc->outputRuleKeeper();
    // From Design.
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    QVERIFY(k->hazardsArmed());
    m_doc->setMode(Doc::Operate);
    QVERIFY(!k->hazardsArmed());
    m_doc->setMode(Doc::Design);
    // From Rehearsal, with one out: no modeChanged() says so.
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    m_doc->setRehearsalMode(true);
    QVERIFY(k->hazardsArmed());
    go();
    waitForCheck();
    go();
    waitForCheck();
    QCOMPARE(at("Hazer"), 255);
    m_doc->setMode(Doc::Operate);
    QVERIFY(!k->hazardsArmed());
    tick(2);
    QCOMPARE(at("Hazer"), 0);
    // Armed again in Operate: only from the next GO that sets it.
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    waitForCheck();
    QCOMPARE(at("Hazer"), 0);
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aDryRunFiresNothing()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id(), hazer = named("Hazer")->id(), wash = named("Stage wash")->id();
    QVERIFY(k->hazardDryNow(jet) && k->hazardDryNow(hazer));       // Design: every one
    QVERIFY(!k->setFiringNow(jet, K::Firing::Live));              // and never switched
    m_doc->setRehearsalMode(true);
    QVERIFY(k->hazardDryNow(jet) && !k->hazardDryNow(hazer) && !k->hazardDryNow(wash));
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    go();
    waitForCheck();
    // The spotter is called and answers as they would for real.
    QCOMPARE(int(k->hazardHoldCall(jet)), int(K::CallStandby));
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    QCOMPARE(int(k->hazardHoldCall(jet)), int(K::CallReady));
    QSignalSpy pictures(k, SIGNAL(hazardPictureChanged()));
    go();                                                          // The blast
    for (int i = 0; i < 20; ++i)
    {
        tick(1);
        QCOMPARE(at("CO2 jet"), 0);
    }
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 0);
    QCOMPARE(at("Hazer"), 255);                                    // Live: a Running one
    QVERIFY(!k->hazardLive(jet) && k->hazardDryRunning(jet) && !k->hazardDryRunning(hazer));
    QVERIFY(k->hazardsSkipped().isEmpty());                        // it was cleared
    QVERIFY(pictures.count() > 0);
    QByteArray levels;
    QCOMPARE(int(k->hazardPicture(jet, &levels)), int(K::PictureDry));
    QCOMPARE(int(uchar(levels.at(0))), 255);
    QCOMPARE(int(uchar(k->drawnValues(named("CO2 jet")).at(0))), 255);
    QCOMPARE(int(uchar(named("CO2 jet")->channelValues().at(0))), 0);
    QVERIFY(k->hazardLog().join(QLatin1Char('\n')).contains(QStringLiteral("CO2 jet DRY RUN: would have fired at 255")));
    QVERIFY(!k->hazardLog().join(QLatin1Char('\n')).contains(QStringLiteral("CO2 jet fired")));
    // Let go: the picture ends as the jet would.
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    waitForCheck();
    QVERIFY(!k->hazardDryRunning(jet));
    QVERIFY(k->hazardCutBySpotter(jet));
    QCOMPARE(int(k->hazardPicture(jet)), int(K::PictureOutput));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::liveNeverFiresTheCueThatIsUp()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id(), hazer = named("Hazer")->id();
    m_doc->setRehearsalMode(true);
    QVERIFY(k->setFiringNow(hazer, K::Firing::Dry));
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    go();
    waitForCheck();
    // Ready for the dry run, then switched: that press was not for the real one.
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    QCOMPARE(int(k->hazardHoldCall(jet)), int(K::CallReady));
    QVERIFY(k->setFiringNow(jet, K::Firing::Live));
    QVERIFY(k->firingChangedNow(jet));
    waitForCheck();
    QCOMPARE(int(k->hazardHoldCall(jet)), int(K::CallRefused));
    go();                                                          // The blast
    for (int i = 0; i < 20; ++i)
    {
        tick(1);
        QCOMPARE(at("CO2 jet"), 0);
        QCOMPARE(at("Hazer"), 0);
    }
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(k->hazardDryRunning(hazer));
    // The hazer, its cue up and armed: Live, and still off.
    QVERIFY(k->setFiringNow(hazer, K::Firing::Live));
    waitForCheck();
    for (int i = 0; i < 20; ++i)
    {
        tick(1);
        QCOMPARE(at("Hazer"), 0);
    }
    QVERIFY(!k->hazardLive(hazer) && !k->hazardDryRunning(hazer));
    // The next cue tracks both on: under a new press, for real.
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    QCOMPARE(int(k->hazardHoldCall(jet)), int(K::CallReady));
    go();                                                          // After
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 255);
    QCOMPARE(at("Hazer"), 255);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);

    // A burst running dry, held all through: switched mid-burst, it stays off.
    m_chaser->stop(FunctionParent::master());
    tick(5);
    m_doc->setRehearsalMode(true);
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    go();
    waitForCheck();
    QVERIFY(k->hazardDryRunning(jet));
    QVERIFY(k->setFiringNow(jet, K::Firing::Live));
    for (int i = 0; i < 20; ++i)
    {
        tick(1);
        QCOMPARE(at("CO2 jet"), 0);
    }
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 0);
    // Nor does the next cue's tracking carry the held burst over.
    go();
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::dryTakesItOffAtOnce()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id(), hazer = named("Hazer")->id();
    m_doc->setMode(Doc::Operate);
    QVERIFY(!k->hazardDryNow(jet) && !k->hazardDryNow(hazer));
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    go();
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 255);
    QCOMPARE(at("Hazer"), 255);
    QVERIFY(k->setFiringNow(jet, K::Firing::Dry));
    QVERIFY(k->setFiringNow(hazer, K::Firing::Dry));
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    QCOMPARE(at("Hazer"), 0);
    QCOMPARE(at("Stage wash"), 128);
    QCOMPARE(int(k->hazardPicture(jet)), int(K::PictureDry));
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);

    // By hand on the Simple Desk: refused dry, and gone the moment it is.
    m_chaser->stop(FunctionParent::master());
    tick(5);
    m_doc->setRehearsalMode(true);
    k->armHazards();
    const uint abs = named("Hazer")->universeAddress();
    QVERIFY(k->setHandLevel(abs, 200));
    tick(1);
    QCOMPARE(at("Hazer"), 200);
    QVERIFY(k->setFiringNow(hazer, K::Firing::Dry));
    tick(1);
    QCOMPARE(at("Hazer"), 0);
    QVERIFY(k->handLevels().isEmpty());
    QString why;
    QVERIFY(!k->setHandLevel(abs, 200, &why));
    QVERIFY2(why.contains(QStringLiteral("dry run")), qPrintable(why));
    QVERIFY(k->hazardDeskReason(hazer).contains(QStringLiteral("dry run")));
    QVERIFY(k->setFiringNow(hazer, K::Firing::Live));
    tick(2);
    QCOMPARE(at("Hazer"), 0);                                      // the old level does not come back
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::liveNeverSkipsASpotter()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id(), hazer = named("Hazer")->id();
    for (int pass = 0; pass < 2; ++pass)
    {
        if (pass == 1)                                             // armed and held, by nobody it needs
        {
            QVERIFY(k->setSpottersOf(jet, {}) && k->setSpottersOf(hazer, {}));
            k->rebuild();
        }
        m_doc->setRehearsalMode(true);
        QVERIFY(k->setFiringNow(jet, K::Firing::Live));
        QVERIFY(k->setFiringNow(hazer, K::Firing::Live));
        if (pass == 1)
        {
            QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
            go();
            waitForCheck();
            QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
        }
        else
            go();
        waitForCheck();
        go();
        waitForCheck();
        QCOMPARE(at("Stage wash"), 128);
        QVERIFY2(at("CO2 jet") == 0 && at("Hazer") == 0, qPrintable(QString::number(pass)));
        // Uncleared, a dry run runs nothing either: it was skipped.
        QVERIFY(k->setFiringNow(jet, K::Firing::Dry));
        QVERIFY(!k->hazardDryRunning(jet));
        if (pass == 1)
            QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
        m_chaser->stop(FunctionParent::master());
        tick(5);
        m_doc->setMode(Doc::Design);
    }
}

void HazardArming_Test::theSwitchGoesWithTheMode()
{
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id(), hazer = named("Hazer")->id();
    m_doc->setRehearsalMode(true);
    QVERIFY(k->setFiringNow(jet, K::Firing::Live) && k->setFiringNow(hazer, K::Firing::Dry));
    m_doc->setMode(Doc::Operate);
    QCOMPARE(m_doc->isRehearsalMode(), false);
    QVERIFY(!k->hazardDryNow(jet) && !k->hazardDryNow(hazer));
    QVERIFY(k->setFiringNow(jet, K::Firing::Dry));
    m_doc->setRehearsalMode(true);
    QVERIFY(!k->firingChangedNow(jet) && !k->firingChangedNow(hazer));
    QVERIFY(k->hazardDryNow(jet) && !k->hazardDryNow(hazer));
    m_doc->setMode(Doc::Design);
    QVERIFY(k->hazardDryNow(jet) && k->hazardDryNow(hazer));

    // Dry in Operate, armed, its cue up; into Rehearsal, where it is Live:
    // the same mode to the Doc, and the hazer never lights by it.
    k->setStartsAs(hazer, K::ShowMode::Operate, K::Firing::Dry);
    m_doc->setMode(Doc::Operate);
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    go();
    waitForCheck();
    go();
    waitForCheck();
    QVERIFY(k->hazardDryRunning(hazer));
    QCOMPARE(at("Hazer"), 0);
    m_doc->setRehearsalMode(true);
    QVERIFY(!k->hazardDryNow(hazer));
    for (int i = 0; i < 20; ++i)
    {
        tick(1);
        QCOMPARE(at("Hazer"), 0);
    }
    waitForCheck();
    QCOMPARE(at("Hazer"), 0);
    // Switched back: to what it starts as.
    QVERIFY(k->setFiringNow(hazer, K::Firing::Dry));
    k->clearFiringNow(hazer);
    QVERIFY(!k->hazardDryNow(hazer) && !k->firingChangedNow(hazer));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::startsAsIsSaved()
{
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id(), hazer = named("Hazer")->id();
    using F = K::Firing;
    using M = K::ShowMode;
    QCOMPARE(k->startsAs(jet, M::Design), F::Dry);
    QCOMPARE(k->startsAs(jet, M::Rehearsal), F::Dry);
    QCOMPARE(k->startsAs(jet, M::Operate), F::Live);
    QCOMPARE(k->startsAs(hazer, M::Design), F::Dry);
    QCOMPARE(k->startsAs(hazer, M::Rehearsal), F::Live);
    QCOMPARE(k->startsAs(hazer, M::Operate), F::Live);
    auto save = [k]() {
        QByteArray out;
        QXmlStreamWriter w(&out);
        k->saveXML(&w);
        return out;
    };
    auto load = [k](const QByteArray &xml) {
        QXmlStreamReader r(xml);
        r.readNextStartElement();
        k->loadXML(r);
    };
    QVERIFY(!save().contains("HazardStarts"));                      // untouched: as it always saved
    m_doc->resetModified();
    k->setStartsAs(jet, M::Design, F::Live);
    QCOMPARE(k->startsAs(jet, M::Design), F::Dry);
    QVERIFY(!m_doc->isModified());
    k->setStartsAs(jet, M::Rehearsal, F::Live);
    QVERIFY(m_doc->isModified());
    k->setStartsAs(hazer, M::Operate, F::Dry);
    // Only for the moment: never in the show.
    m_doc->setRehearsalMode(true);
    QVERIFY(k->setFiringNow(hazer, F::Dry));
    const QByteArray xml = save();
    m_doc->setMode(Doc::Design);
    QCOMPARE(xml, save());
    load(QByteArray("<OutputRuleSettings/>"));
    QCOMPARE(k->startsAs(jet, M::Rehearsal), F::Dry);
    QCOMPARE(k->startsAs(hazer, M::Operate), F::Live);
    load(xml);
    QCOMPARE(k->startsAs(jet, M::Rehearsal), F::Live);
    QCOMPARE(k->startsAs(jet, M::Operate), F::Live);
    QCOMPARE(k->startsAs(hazer, M::Rehearsal), F::Live);
    QCOMPARE(k->startsAs(hazer, M::Operate), F::Dry);
    load(QStringLiteral("<OutputRuleSettings><HazardStarts Fixture=\"%1\" Operate=\"live?\"/></OutputRuleSettings>")
             .arg(hazer).toUtf8());
    QCOMPARE(k->startsAs(hazer, M::Operate), F::Dry);
    // Another show's hazards are its own.
    m_doc->clearContents();
    QCOMPARE(k->startsAs(hazer, M::Operate), F::Live);
}

void HazardArming_Test::dryAndLiveAreSaid()
{
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id(), hazer = named("Hazer")->id();
    using A = K::FiringAlert;
    QCOMPARE(k->firingAlert(jet), A::None);
    m_doc->setRehearsalMode(true);
    // As they start: nothing to say.
    QVERIFY(k->firingAlertText().isEmpty());
    QSignalSpy said(k, SIGNAL(hazardsChanged()));
    QVERIFY(k->setFiringNow(jet, K::Firing::Live));
    QVERIFY(said.count() > 0);
    QCOMPARE(k->firingAlert(jet), A::FiresForReal);
    QCOMPARE(k->firingAlertText(), QStringLiteral("FIRES FOR REAL: CO2 jet"));
    for (const QString &chip : k->hazardChipVariants())
        QVERIFY2(chip.contains(QStringLiteral("FIRES FOR REAL")), qPrintable(chip));
    // Nobody on its list: it can't, and says that instead.
    QVERIFY(k->setSpottersOf(jet, {}));
    k->rebuild();
    QCOMPARE(k->firingAlert(jet), A::None);
    QVERIFY(k->setSpottersOf(jet, { K::kBoardOperator }));
    k->rebuild();
    QCOMPARE(k->firingAlert(jet), A::FiresForReal);
    k->clearFiringNow(jet);
    QCOMPARE(k->firingAlert(jet), A::None);
    // Set to start Live: a Burst for real in Rehearsal is still said.
    k->setStartsAs(jet, K::ShowMode::Rehearsal, K::Firing::Live);
    QCOMPARE(k->firingAlert(jet), A::FiresForReal);
    QVERIFY(k->setFiringNow(hazer, K::Firing::Dry));
    QCOMPARE(k->firingAlert(hazer), A::None);
    // In the show: dry is what's said.
    m_doc->setMode(Doc::Operate);
    QVERIFY(k->firingAlertText().isEmpty());
    QVERIFY(k->setFiringNow(hazer, K::Firing::Dry));
    QCOMPARE(k->firingAlert(hazer), A::DryInShow);
    QCOMPARE(k->firingAlertText(), QStringLiteral("DRY RUN: Hazer"));
    for (const QString &chip : k->hazardChipVariants())
        QVERIFY2(chip.contains(QStringLiteral("DRY RUN")), qPrintable(chip));
    m_doc->setMode(Doc::Design);
    QVERIFY(k->firingAlertText().isEmpty());
}

void HazardArming_Test::anotherKindNeverRelights()
{
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    K *k = m_doc->outputRuleKeeper();
    Fixture *jet = named("CO2 jet");
    m_doc->setRehearsalMode(true);
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    go();
    waitForCheck();
    go();                                                          // The blast, armed
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 0);
    // A Running one now, armed as the step was reached, and Live here.
    jet->setBehaviourSetting(Fixture::HazardRunningBehaviour);
    k->rebuild();
    QVERIFY(!k->isBurstHazard(jet->id()) && !k->hazardDryNow(jet->id()));
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 0);
    go();                                                          // the next cue does
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 255);
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::showReviewSaysWhatIsMissing()
{
    auto findings = [this]() {
        ShowReview::Options o;
        o.checks = QStringList() << QStringLiteral("FIX-22") << QStringLiteral("FIX-23");
        o.record = false;
        QStringList got;
        for (const ReviewFinding &f : m_doc->showReview()->run(o).findings)
            got << f.check + QLatin1Char(':') + QString::number(int(f.severity)) + QLatin1Char(':') + f.message;
        return got;
    };
    QStringList got = findings();
    // Hazard cues, no Hold or Arm: an error for each kind.
    QCOMPARE(got.filter(QStringLiteral("FIX-22:2:")).size(), 2);
    QVERIFY2(got.filter(QStringLiteral("CO2 jet (a Burst hazard)")).size() == 1, qPrintable(got.join('\n')));
    // Every hazard, with its kind.
    QVERIFY(got.filter(QStringLiteral("FIX-23:0:CO2 jet behaves as Hazard — Burst (guessed)")).size() == 1);
    QVERIFY(got.filter(QStringLiteral("FIX-23:0:Hazer behaves as Hazard — Running (guessed)")).size() == 1);
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    got = findings();
    // Still no Kill: a warning says so.
    QCOMPARE(got.filter(QStringLiteral("FIX-22:1:")).size(), 1);
    QVERIFY(bindRole(D::HazardKill, QStringLiteral("3-Down")));
    got = findings();
    // Nothing missing; only the note that 0.5.2 and older play them ungated (Q421 B).
    QCOMPARE(got.filter(QStringLiteral("FIX-22:1:")).size() + got.filter(QStringLiteral("FIX-22:2:")).size(), 0);
    QCOMPARE(got.filter(QStringLiteral("FIX-22:0:qlcconsole 0.5.2 and older open this show")).size(), 1);
    QCOMPARE(got.filter(QStringLiteral("FIX-23")).size(), 2);
    /* Set, but nobody can press them (the board unplugged): it passed as set
       up before 2026-12-22. Turned off on this computer: the same. */
    QVERIFY(m_doc->deskRecord()->deadHazardRoles().isEmpty());
    D *desk = m_doc->deskRecord();
    QVERIFY(desk->setOn(D::HazardKill, false));
    got = findings();
    QCOMPARE(desk->deadHazardRoles(), QList<D::Role>() << D::HazardKill);
    QCOMPARE(got.filter(QStringLiteral("FIX-22:2:")).size(), 1);
    QVERIFY2(got.filter(QStringLiteral("FIX-22:2:Hazard kill can't be pressed")).size() == 1, qPrintable(got.join('\n')));
    QVERIFY(desk->setOn(D::HazardKill, true));
    const D::Binding hold = desk->binding(D::HazardHold), arm = desk->binding(D::HazardArm);
    for (D::Role r : { D::HazardHold, D::HazardArm })
    {
        D::Binding gone = desk->binding(r);
        gone.identity = QStringLiteral("midi:USB2.0-MIDI Port 1");
        gone.device = QStringLiteral("USB2.0-MIDI Port 1");
        QVERIFY(desk->setBinding(r, gone));
        QCOMPARE(desk->state(r), D::NotConnected);
    }
    got = findings();
    QCOMPARE(desk->deadHazardRoles(), QList<D::Role>() << D::HazardHold << D::HazardArm);
    QCOMPARE(got.filter(QStringLiteral("FIX-22:2:")).size(), 2);
    QVERIFY2(got.filter(QStringLiteral("FIX-22:2:Hazard hold can't be pressed (USB2.0-MIDI Port 1 is not connected), "
                                       "and cues fire CO2 jet, which then never fires")).size() == 1,
             qPrintable(got.join('\n')));
    QCOMPARE(got.filter(QStringLiteral("FIX-22:2:Hazard arm can't be pressed")).size(), 1);
    QVERIFY(desk->setBinding(D::HazardHold, hold));
    QVERIFY(desk->setBinding(D::HazardArm, arm));
    got = findings();
    QCOMPARE(got.filter(QStringLiteral("FIX-22:2:")).size(), 0);
    // This computer's lines name the spotter's controls.
    QVERIFY(m_doc->deskRecord()->reviewLines().filter(QStringLiteral("Hazard hold: PMJ Black 1")).size() == 1);
}

/* The owner, 2026-12-24: a board this computer doesn't use (said on its
   missing-board warning) stops warning; but a Hazard kill learned on it
   can't be pressed, so it is still named by Show Review, and the Board
   operator's hazards are not armed until a Kill can be pressed. */
void HazardArming_Test::aKillOnABoardNotUsedHereRefusesArming()
{
    const QString gone = QStringLiteral("USB2.0-MIDI Port 1");
    auto cleanup = qScopeGuard([gone]() {
        QSettings s;
        for (const char *k : { "surfaces/seen/", "surfaces/seenAt/", "surfaces/lastLive/", "surfaces/notHere/" })
            s.remove(QLatin1String(k) + gone);
    });
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    QVERIFY(bindRole(D::HazardKill, QStringLiteral("3-Down")));
    D *desk = m_doc->deskRecord();
    K *k = m_doc->outputRuleKeeper();
    QVERIFY(k->armRefusal().isEmpty());
    const D::Binding kill = desk->binding(D::HazardKill);
    D::Binding away = kill;
    away.identity = QStringLiteral("midi:") + gone;
    away.device = gone;
    QVERIFY(desk->setBinding(D::HazardKill, away));
    QCOMPARE(desk->state(D::HazardKill), D::NotConnected);
    // Simply away: missing, said as before.
    SurfaceAutoPatch::markSeenHere(gone);
    QVERIFY(desk->awayReason(D::HazardKill).isEmpty());
    QCOMPARE(desk->stateText(D::HazardKill), QStringLiteral("USB2.0-MIDI Port 1 is not connected"));
    // Not used on this computer: the reason, and still dead for Show Review.
    SurfaceAutoPatch::setNotUsedHere(gone, true);
    desk->awayChanged();
    QCOMPARE(desk->awayReason(D::HazardKill), QStringLiteral("Not used on this computer"));
    QCOMPARE(desk->stateText(D::HazardKill),
             QStringLiteral("USB2.0-MIDI Port 1 is not connected (not used on this computer)"));
    QCOMPARE(desk->deadHazardRoles(), QList<D::Role>() << D::HazardKill);
    // Nothing arms while the Kill can't be pressed: the desk's Arm says why in the log.
    QVERIFY2(!k->armRefusal().isEmpty(), "a Kill nobody can press let the hazards arm");
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    QVERIFY(!k->hazardsArmed());
    QVERIFY2(k->hazardLog().join('\n').contains(QStringLiteral("Arm refused: Hazard kill can't be pressed")),
             qPrintable(k->hazardLog().join('\n')));
    // A Kill that can be pressed again: arming works.
    QVERIFY(desk->setBinding(D::HazardKill, kill));
    QVERIFY(k->armRefusal().isEmpty());
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    QVERIFY(k->hazardsArmed());
    QVERIFY(m_pmj->tap(QStringLiteral("3-Down")));
    QVERIFY(!k->hazardsArmed());
}

void HazardArming_Test::everyEventIsLogged()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    QVERIFY(bindRole(D::HazardKill, QStringLiteral("3-Down")));
    K *k = m_doc->outputRuleKeeper();
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    go();                                   // both skipped
    waitForCheck();
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    go();                                   // the next cue: both out
    waitForCheck();
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    QVERIFY(m_pmj->tap(QStringLiteral("3-Down")));
    const QString log = k->hazardLog().join(QLatin1Char('\n'));
    for (const char *line : { "CO2 jet skipped: not held", "Hazer skipped: not armed", "Armed:",
                              "CO2 jet fired at 255 (cue reached)", "Hazer on at 255 (cue reached)",
                              "CO2 jet back to safe (Hold let go)", "Hazer back to safe",
                              "Kill: every hazard off, disarmed" })
        QVERIFY2(log.contains(QLatin1String(line)), qPrintable(QStringLiteral("%1 not in:\n%2").arg(line, log)));
    m_doc->setMode(Doc::Design);
}

/****************************************************************************
 * The second review
 ****************************************************************************/

void HazardArming_Test::deskPush(const char *fixture, uchar value)
{
    const Fixture *fx = named(fixture);
    Universe *u = m_doc->inputOutputMap()->universe(fx->universe());
    QSharedPointer<GenericFader> f = u->requestFader(Universe::SimpleDesk);
    FadeChannel fc(m_doc, fx->id(), 0);
    fc.setStart(value);
    fc.setCurrent(value);
    fc.setTarget(value);
    fc.setReady(true);
    f->replaceAll({ fc });
}

Scene *HazardArming_Test::strayScene(int value)
{
    Scene *sc = new Scene(m_doc);
    sc->setName(QStringLiteral("Stray"));
    sc->setValue(named("CO2 jet")->id(), 0, uchar(value));
    sc->setValue(named("Hazer")->id(), 0, uchar(value));
    m_doc->addFunction(sc);
    sc->start(m_doc->masterTimer(), FunctionParent::master());
    tick(3);
    return sc;
}

void HazardArming_Test::aCueThatSetsItOutLeavesItOut()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    m_doc->setMode(Doc::Operate);
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));          // armed
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));        // held
    // The Simple Desk pushes both up; the GO's cue sets them out.
    deskPush("CO2 jet", 255);
    deskPush("Hazer", 255);
    go();                                                   // the preset: jet, hazer OUT
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 0);
    QCOMPARE(at("Hazer"), 0);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::onlyTheCuesOwnValueGoesOut()
{
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    K *k = m_doc->outputRuleKeeper();
    m_doc->setMode(Doc::Operate);
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    for (int i = 0; i < 4; ++i)
    {
        go();
        waitForCheck();
    }
    QCOMPARE(m_chaser->currentStepIndex(), 3);             // "Low haze": the hazer at 50
    QCOMPARE(at("Hazer"), 50);
    // The Simple Desk and a scene push it up: still the cue's 50.
    deskPush("Hazer", 255);
    strayScene(255);
    tick(5);
    QCOMPARE(at("Hazer"), 50);
    QCOMPARE(at("CO2 jet"), 0);
    // A cue that sets it to 0: 0, armed or not.
    go();
    waitForCheck();
    QCOMPARE(m_chaser->currentStepIndex(), 4);
    QCOMPARE(at("Hazer"), 0);
    QVERIFY(k->hazardsArmed());
    // Every change of what went out is in the log.
    const QString log = k->hazardLog().join(QLatin1Char('\n'));
    QVERIFY2(log.contains(QStringLiteral("Hazer 255 → 50")), qPrintable(log));
    QVERIFY2(log.contains(QStringLiteral("Hazer back to safe")), qPrintable(log));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aLaserClassSetLaterIsHeldAtOnce()
{
    K *k = m_doc->outputRuleKeeper();
    Fixture *beam = new Fixture(m_doc);
    beam->setName(QStringLiteral("Sky beam"));
    beam->setChannels(1);
    beam->setUniverse(0);
    beam->setAddress(20);
    QVERIFY(m_doc->addFixture(beam));
    QCOMPARE(FixtureRest::behaviour(beam), Fixture::LightBehaviour);
    Scene *sc = new Scene(m_doc);
    sc->setValue(beam->id(), 0, 255);
    m_doc->addFunction(sc);
    sc->start(m_doc->masterTimer(), FunctionParent::master());
    tick(3);
    QCOMPARE(at("Sky beam"), 255);
    // Fixture Properties: Laser class 3B. No event loop between.
    FixtureRigProps rp = m_doc->monitorProperties()->fixtureRigProps(beam->id());
    rp.laserClass = 4;
    m_doc->monitorProperties()->setFixtureRigProps(beam->id(), rp);
    tick(1);
    QCOMPARE(at("Sky beam"), 0);
    QVERIFY(k->hazards().contains(beam->id()));
}

void HazardArming_Test::everyStepTakesTheBurstBack()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    go();                                                   // the blast, held: out
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 255);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    // The chaser steps on by itself (no GO: an auto-follow, the editor's
    // Test, a timecode), to cue 3 that tracks the jet on, hold up.
    ChaserAction next;
    next.m_action = ChaserNextStep;
    next.m_stepIndex = 0;
    next.m_masterIntensity = 1.0;
    next.m_stepIntensity = 1.0;
    next.m_fadeMode = Chaser::FromFunction;
    m_chaser->setAction(next);
    tick(3);
    waitForCheck();
    QCOMPARE(m_chaser->currentStepIndex(), 2);
    // A Hold pressed now never fires it: its step was reached unheld.
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    tick(3);
    QTest::qWait(150);
    tick(3);
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::holdAndArmAreRefusedOnTheNetwork()
{
    D *desk = m_doc->deskRecord();
    const quint32 ch = m_pmj->channelOf(QStringLiteral("2-Down"));
    m_stub->m_linesAreHardware = false;     // the stub as Art-Net, sACN, OSC
    const QString hold = desk->learnRefusal(D::HazardHold, kBoardUniverse, ch);
    const QString arm = desk->learnRefusal(D::HazardArm, kBoardUniverse, ch);
    const QString kill = desk->learnRefusal(D::HazardKill, kBoardUniverse, ch);
    m_stub->m_linesAreHardware = true;
    QVERIFY2(hold.contains(QStringLiteral("network")), qPrintable(hold));
    QVERIFY2(arm.contains(QStringLiteral("network")), qPrintable(arm));
    QVERIFY2(kill.isEmpty(), qPrintable(kill));
}

void HazardArming_Test::sleepAndWakeDisarm()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    K *k = m_doc->outputRuleKeeper();
    ControllerKeepAlive *ka = m_doc->programmer()->controllerKeepAlive();
    QVERIFY(ka != nullptr);
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    QVERIFY(k->hazardsArmed());
    QVERIFY(k->hazardHeld());
    emit ka->systemStateChanged(ControllerKeepAlive::Asleep);
    QCoreApplication::processEvents();
    QVERIFY(!k->hazardsArmed());
    QVERIFY(!k->hazardHeld());
    emit ka->systemStateChanged(ControllerKeepAlive::Waking);
    QCoreApplication::processEvents();
    // Woken with the Hold still down: not a hold until let go and pressed.
    k->setHazardHold(true);
    QVERIFY(!k->hazardHeld());
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    QVERIFY(k->hazardHeld());
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
}

void HazardArming_Test::releaseAndKillNeedNoMainThread()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    QVERIFY(bindRole(D::HazardKill, QStringLiteral("3-Down")));
    m_doc->setMode(Doc::Operate);
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    go();
    waitForCheck();
    // Pressed after the blast's standby call (board Q402 A).
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    go();
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 255);
    QCOMPARE(at("Hazer"), 255);
    Universe *u = m_doc->inputOutputMap()->universe(0);
    auto frame = [this, u]() {
        // A frame, nothing else: no input flush, no event loop.
        QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
        u->processFaders();
        m_doc->inputOutputMap()->releaseUniverses(false);
    };
    const quint32 line = quint32(m_pmj->line());
    // The Hold let go, from the plugin's own thread; the main thread
    // never turns (no processEvents) before the next frame.
    std::thread([this, line]() {
        m_stub->emitValueChanged(UINT_MAX, line, m_pmj->channelOf(QStringLiteral("1-Down")), 0);
    }).join();
    frame();
    QCOMPARE(at("CO2 jet"), 0);
    QCOMPARE(at("Hazer"), 255);
    // The Kill, the same way: the hazer off.
    std::thread([this, line]() {
        m_stub->emitValueChanged(UINT_MAX, line, m_pmj->channelOf(QStringLiteral("3-Down")), 127);
    }).join();
    frame();
    QCOMPARE(at("Hazer"), 0);
    QCoreApplication::processEvents();
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aRenamedHazardStaysAHazard()
{
    K *k = m_doc->outputRuleKeeper();
    Fixture *jet = named("CO2 jet");
    QVERIFY(!jet->behaviourOverridden());
    jet->setName(QStringLiteral("DS Jet"));
    QCoreApplication::processEvents();
    QVERIFY(FixtureRest::isHazard(jet));
    QCOMPARE(FixtureRest::behaviour(jet), Fixture::HazardBurstBehaviour);
    QVERIFY(k->hazards().contains(jet->id()));
    QVERIFY(k->hazardLog().join(QLatin1Char('\n')).contains(QStringLiteral("DS Jet stays a hazard")));
    // Set to a Light by hand: then it is one, and said.
    jet->setBehaviourSetting(Fixture::LightBehaviour);
    QCoreApplication::processEvents();
    QVERIFY(!k->hazards().contains(jet->id()));
    QVERIFY(k->hazardLog().join(QLatin1Char('\n')).contains(QStringLiteral("DS Jet set to Light by hand")));
}

void HazardArming_Test::theHoldIsLearnedFromAPressHeld()
{
    D *desk = m_doc->deskRecord();
    QSignalSpy refused(desk, &D::learnRefused);
    QVERIFY(desk->learn(D::HazardHold));
    // A tap: refused, said.
    QVERIFY(m_pmj->tap(QStringLiteral("1-Down"), 40));
    QVERIFY(!desk->isSet(D::HazardHold));
    QVERIFY(refused.count() >= 1);
    // A press never let go (a latching button): refused when no release comes.
    QVERIFY(m_pmj->press(QStringLiteral("4-Down")));
    QTRY_VERIFY_WITH_TIMEOUT(refused.count() >= 2, 8000);
    QVERIFY(!desk->isSet(D::HazardHold));
    QVERIFY(m_pmj->release(QStringLiteral("4-Down")));
    // Held about a second, then let go: learned.
    QVERIFY(m_pmj->tap(QStringLiteral("1-Down"), 1100));
    QVERIFY(desk->isSet(D::HazardHold));
    QCOMPARE(desk->binding(D::HazardHold).channel, m_pmj->channelOf(QStringLiteral("1-Down")));
}

void HazardArming_Test::aGoInBlindGrantsNothing()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    m_doc->setMode(Doc::Operate);
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    go();
    waitForCheck();
    m_doc->inputOutputMap()->setOutputInhibited(true);     // Blind
    go();                                                   // the blast, in Blind
    waitForCheck();
    m_doc->inputOutputMap()->setOutputInhibited(false);
    tick(3);
    QCOMPARE(at("CO2 jet"), 0);
    QCOMPARE(at("Hazer"), 0);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::theHoldIsRefusedOnTheKill()
{
    D *desk = m_doc->deskRecord();
    QVERIFY(bindRole(D::HazardKill, QStringLiteral("3-Down")));
    const QString why = desk->learnRefusal(D::HazardHold, kBoardUniverse, m_pmj->channelOf(QStringLiteral("3-Down")));
    QVERIFY2(why.contains(QStringLiteral("Hazard kill")), qPrintable(why));
    // Show Review: hazard cues with no Kill are flagged.
    QVERIFY(desk->clear(D::HazardKill));
    ShowReview::Options o;
    o.checks = QStringList() << QStringLiteral("FIX-22");
    o.record = false;
    bool noKill = false;
    for (const ReviewFinding &f : m_doc->showReview()->run(o).findings)
        noKill = noKill || f.message.contains(QStringLiteral("no Hazard kill"));
    QVERIFY(noKill);
}

void HazardArming_Test::aProgrammerEditNeverDrivesAHazard()
{
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    m_doc->setRehearsalMode(true);          // the show runs, editing open
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    // A run to the low haze (50).
    for (int i = 0; i < 4; ++i)
    {
        go();
        waitForCheck();
    }
    QCOMPARE(at("Hazer"), 50);
    m_doc->programmer()->setProgrammerValue(named("Hazer")->id(), 0, 200);
    tick(5);
    QCoreApplication::processEvents();
    tick(5);
    QVERIFY2(at("Hazer") != 200, "the programmer drove a hazard");
    QVERIFY(at("Hazer") <= 50);
    m_doc->setMode(Doc::Design);
}

/****************************************************************************
 * The third review
 ****************************************************************************/

void HazardArming_Test::aVcOrTestStepNeverFires()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    // A plain chaser (a VC cue list's, a button's): its step sets the jet.
    Scene *sc = new Scene(m_doc);
    sc->setName(QStringLiteral("Jet up"));
    sc->setValue(named("CO2 jet")->id(), 0, 255);
    m_doc->addFunction(sc);
    Chaser *ch = new Chaser(m_doc);
    ch->setName(QStringLiteral("VC chase"));
    m_doc->addFunction(ch);
    ch->addStep(ChaserStep(sc->id()));
    m_doc->setMode(Doc::Operate);
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));        // held
    ch->start(m_doc->masterTimer(), FunctionParent(FunctionParent::ManualVCWidget, 7));
    tick(5);
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY2(k->hazardSkippedText().contains(QStringLiteral("CO2 jet skipped — fire it from Run")),
             qPrintable(k->hazardSkippedText()));
    ch->stop(FunctionParent(FunctionParent::ManualVCWidget, 7));
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aSecondDocNeverKillsTheFastPath()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    // Pressed after the blast's standby call (board Q402 A).
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    go();
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 255);
    // Another Doc comes and goes (an import's scratch, Fixture Remap).
    {
        Doc *other = new Doc(this);
        delete other;
    }
    Universe *u = m_doc->inputOutputMap()->universe(0);
    const quint32 line = quint32(m_pmj->line());
    std::thread([this, line]() {
        m_stub->emitValueChanged(UINT_MAX, line, m_pmj->channelOf(QStringLiteral("1-Down")), 0);
    }).join();
    QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
    u->processFaders();
    m_doc->inputOutputMap()->releaseUniverses(false);
    QCOMPARE(at("CO2 jet"), 0);
    QCoreApplication::processEvents();
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::holdIsRefusedOverTheAir()
{
    D *desk = m_doc->deskRecord();
    SimMidiDevice session(m_doc, m_stub, QStringLiteral("Network Session 1"), 2);
    QVERIFY2(session.plug(), qPrintable(session.lastError()));
    const QString hold = desk->learnRefusal(D::HazardHold, 2, 60);
    const QString kill = desk->learnRefusal(D::HazardKill, 2, 60);
    QVERIFY2(hold.contains(QStringLiteral("network")), qPrintable(hold));
    QVERIFY2(kill.isEmpty(), qPrintable(kill));
    QVERIFY(session.unplug());
}

void HazardArming_Test::aHoldKeptThroughTheCueNeverTimesOut()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    go();
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 255);
    // Kept down past the old limit (its knob is 2.5 s here): still out.
    QTest::qWait(2800);
    tick(1);
    QCoreApplication::processEvents();
    tick(1);
    QCOMPARE(at("CO2 jet"), 255);
    QVERIFY(k->hazardHeld());
    QVERIFY2(!k->hazardChipText().contains(QStringLiteral("timed out")), qPrintable(k->hazardChipText()));
    QVERIFY(!k->hazardLog().join(QLatin1Char('\n')).contains(QStringLiteral("timed out")));
    // Letting go still cuts it at once.
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::teardownUnderLoad()
{
    // A second show with a live hazard and its MasterTimer running,
    // deleted mid-frame: nothing runs on what the keeper owned.
    Doc *d = new Doc(this);
    Fixture *fx = new Fixture(d);
    fx->setName(QStringLiteral("Fogger"));
    fx->setChannels(1);
    fx->setAddress(0);
    QVERIFY(d->addFixture(fx));
    Scene *sc = new Scene(d);
    sc->setValue(fx->id(), 0, 255);
    d->addFunction(sc);
    d->outputRuleKeeper()->rebuild();
    d->outputRuleKeeper()->armHazards();
    d->masterTimer()->start();
    sc->start(d->masterTimer(), FunctionParent::master());
    QTest::qWait(100);
    QElapsedTimer t;
    t.start();
    delete d;
    QVERIFY(t.elapsed() < 5000);
}

void HazardArming_Test::aCrossfadeEndIsNoNewStep()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    go();                                   // the blast, unheld: skipped
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    // A VC cue list's crossfade ending says the same step again.
    emit m_chaser->currentStepChanged(m_chaser->currentStepIndex());
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::everyStepOfAReachedListClosesTheGrants()
{
    K *k = m_doc->outputRuleKeeper();
    m_doc->setMode(Doc::Operate);
    go();                                   // the preset: grants nothing
    waitForCheck();
    const quint32 before = k->m_hazardStep.load();
    go();                                   // a step of a list with a reach
    const quint32 after = k->m_hazardStep.load();
    QVERIFY2(after > before, qPrintable(QStringLiteral("%1 -> %2").arg(before).arg(after)));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aRunningHazardFollowsItsCuesFade()
{
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    m_doc->setMode(Doc::Operate);
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    for (int i = 0; i < 5; ++i)
    {
        go();
        waitForCheck();
    }
    QCOMPARE(at("Hazer"), 0);               // "Haze out"
    go();                                   // "Slow haze": 0 -> full over 2 s
    tick(10);
    const int mid = at("Hazer");
    QVERIFY2(mid > 0 && mid < 255, qPrintable(QString::number(mid)));
    tick(110);
    QCOMPARE(at("Hazer"), 255);
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::anEffectOnAHazardIsNoted()
{
    ShowTreeController *st = m_doc->showTree();
    const ShowTree::Cue *cue = nullptr;
    for (const ShowTree::Cue &c : st->cueList(m_list)->cues)
        if (c.id == m_c3)
            cue = &c;
    QVERIFY(cue != nullptr);
    Collection *coll = qobject_cast<Collection *>(m_doc->function(cue->collection));
    QVERIFY(coll != nullptr);
    EFX *efx = new EFX(m_doc);
    efx->setName(QStringLiteral("Jet sweep"));
    m_doc->addFunction(efx);
    EFXFixture *ef = new EFXFixture(efx);
    ef->setHead(GroupHead(named("CO2 jet")->id(), 0));
    efx->addFixture(ef);
    QVERIFY(coll->addFunction(efx->id()));
    ShowReview::Options o;
    o.checks = QStringList() << QStringLiteral("FIX-24");
    o.record = false;
    QStringList got;
    for (const ReviewFinding &f : m_doc->showReview()->run(o).findings)
        got << f.message;
    QVERIFY2(got.filter(QStringLiteral("Jet sweep does not drive CO2 jet")).size() == 1, qPrintable(got.join('\n')));
}

void HazardArming_Test::aLiveHazardIsLaidInPlace()
{
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    K *k = m_doc->outputRuleKeeper();
    m_doc->setMode(Doc::Operate);
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    go();
    waitForCheck();
    go();
    waitForCheck();
    QCOMPARE(at("Hazer"), 255);
    Universe *u = m_doc->inputOutputMap()->universe(0);
    // Each fader by its token (unique per fader asked for: an address can
    // be reused by a new one).
    auto fireFaders = [u]() {
        QList<quint32> out;
        for (const QSharedPointer<GenericFader> &f : u->faders())
            if (!f.isNull() && !f->deleteRequested() && f->name().startsWith(QStringLiteral("Hazard fired")))
                out << f->token();
        return out;
    };
    const QList<quint32> before = fireFaders();
    QVERIFY(!before.isEmpty());
    k->rebuild();                           // the rig read again: nothing changed
    tick(1);
    QCOMPARE(fireFaders(), before);
    QCOMPARE(at("Hazer"), 255);
    m_doc->setMode(Doc::Design);
}

/****************************************************************************
 * The fourth review
 ****************************************************************************/

void HazardArming_Test::setHold(quint32 cue, uint ms)
{
    ShowTreeController *st = m_doc->showTree();
    QList<ShowTree::Cue> cues = st->cueList(m_list)->cues;
    for (ShowTree::Cue &c : cues)
        if (c.id == cue)
        {
            c.hold = ms;
            QVERIFY(st->setCue(c));
        }
    m_chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(m_list)->chaser));
    QVERIFY(m_chaser != nullptr);
}

void HazardArming_Test::aStepFromAnotherRouteNeverFires()
{
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    K *k = m_doc->outputRuleKeeper();
    go();                                   // the preset, from the Run, in Design
    waitForCheck();
    // Operate: the list plays on (its sources still the master's).
    m_doc->setMode(Doc::Operate);
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    QVERIFY(m_chaser->isRunning());
    QVERIFY(k->m_hazardArmed.load());
    // A step as the programmer's step button (or any VC widget) takes it.
    ChaserAction next;
    next.m_action = ChaserNextStep;
    next.m_stepIndex = 0;
    next.m_masterIntensity = 1.0;
    next.m_stepIntensity = 1.0;
    next.m_fadeMode = Chaser::FromFunction;
    m_chaser->setAction(next);
    tick(3);
    waitForCheck();
    QCOMPARE(m_chaser->currentStepIndex(), 1);
    QCOMPARE(at("Hazer"), 0);
    QVERIFY2(k->hazardSkippedText().contains(QStringLiteral("Hazer skipped — fire it from Run")),
             qPrintable(k->hazardSkippedText()));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aWebStartNeverFires()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    setHold(m_c1, 100);                     // the preset goes on by itself
    m_doc->setMode(Doc::Operate);
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    // As the web's setFunctionStatus starts it.
    m_chaser->start(m_doc->masterTimer(), FunctionParent::master());
    for (int i = 0; i < 20 && m_chaser->currentStepIndex() != 1; ++i)
        tick(1);
    waitForCheck();
    QCOMPARE(m_chaser->currentStepIndex(), 1);
    QCOMPARE(at("CO2 jet"), 0);
    QCOMPARE(at("Hazer"), 0);
    QCOMPARE(at("Stage wash"), 128);        // the cue itself plays
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aStartupFunctionNeverFires()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    setHold(m_c1, 100);
    m_doc->setStartupFunction(m_chaser->id());
    m_doc->setMode(Doc::Operate);           // starts it
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    for (int i = 0; i < 20 && m_chaser->currentStepIndex() != 1; ++i)
        tick(1);
    waitForCheck();
    QVERIFY(m_chaser->isRunning());
    QCOMPARE(m_chaser->currentStepIndex(), 1);
    QCOMPARE(at("CO2 jet"), 0);
    QCOMPARE(at("Hazer"), 0);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setStartupFunction(Function::invalidId());
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aGoFiresInRehearsalAndOperateOnly()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    for (const QString &mode : { QStringLiteral("Design"), QStringLiteral("Rehearsal"), QStringLiteral("Operate") })
    {
        if (mode == QLatin1String("Rehearsal"))
        {
            m_doc->setRehearsalMode(true);
            // A Burst starts dry there; switched, it fires for real.
            QVERIFY(m_doc->outputRuleKeeper()->setFiringNow(named("CO2 jet")->id(), K::Firing::Live));
        }
        else
            m_doc->setMode(mode == QLatin1String("Design") ? Doc::Design : Doc::Operate);
        go();                               // the preset
        waitForCheck();
        QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
        go();                               // the blast, held
        waitForCheck();
        QVERIFY2(at("CO2 jet") == (mode == QLatin1String("Design") ? 0 : 255), qPrintable(mode));
        QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
        tick(1);
        QCOMPARE(at("CO2 jet"), 0);
        m_chaser->stop(FunctionParent::master());
        tick(3);
    }
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::blackoutCutsABurstOnAnyChannel_data()
{
    QTest::addColumn<bool>("dimmer");
    QTest::newRow("a dimmer channel") << true;
    QTest::newRow("any other channel") << false;
}

void HazardArming_Test::blackoutCutsABurstOnAnyChannel()
{
    QFETCH(bool, dimmer);
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setOutputPatch(0, m_stub->name(), QString(), 0));
    const int address = int(named("CO2 jet")->address());
    if (!dimmer)
    {
        // Latest value wins, as a jet's "Fire" channel is patched.
        QList<Universe *> ua = iom->claimUniverses();
        ua.at(0)->setChannelCapability(ushort(address), QLCChannel::Effect);
        iom->releaseUniverses(false);
    }
    auto sent = [&]() { return int(uchar(m_stub->m_universe.at(address))); };
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    go();                                   // the blast, held
    waitForCheck();
    QCOMPARE(sent(), 255);
    iom->setBlackout(true);
    QCOMPARE(sent(), 0);
    tick(3);
    QCOMPARE(sent(), 0);
    // Let go with the hold still down: it does not fire again, now or later.
    iom->setBlackout(false);
    QCOMPARE(sent(), 0);
    tick(2 * Universe::kCutSteadyFrames);
    QCOMPARE(sent(), 0);
    iom->setBlackout(true);
    // STOP ALL under it: nothing comes back when Blackout goes off.
    m_doc->showControl()->allOff(ShowControl::RouteKey);
    tick(3);
    QCOMPARE(sent(), 0);
    iom->setBlackout(false);
    tick(3);
    QCOMPARE(sent(), 0);
    m_pmj->release(QStringLiteral("1-Down"));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::blackoutCutsARunningHazardUntilTheNextGo()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setOutputPatch(0, m_stub->name(), QString(), 0));
    const int address = int(named("Hazer")->address());
    auto sent = [&]() { return int(uchar(m_stub->m_universe.at(address))); };
    m_doc->setMode(Doc::Operate);
    m_doc->outputRuleKeeper()->armHazards();
    go();
    waitForCheck();
    go();                                   // the blast: the hazer on
    waitForCheck();
    QCOMPARE(sent(), 255);
    iom->setBlackout(true);
    QCOMPARE(sent(), 0);
    iom->setBlackout(false);
    QCOMPARE(sent(), 0);
    tick(2 * Universe::kCutSteadyFrames);
    QCOMPARE(sent(), 0);
    QVERIFY(m_doc->outputRuleKeeper()->hazardsArmed());
    go();                                   // "After" tracks it on
    waitForCheck();
    tick(2 * Universe::kCutSteadyFrames);
    QCOMPARE(sent(), 255);
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::anAutoFollowAfterAHeldGoStillFires()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    setHold(m_c2, 100);                     // the blast goes on to "After"
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    go();                                   // the blast, held
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 255);
    for (int i = 0; i < 20 && m_chaser->currentStepIndex() != 2; ++i)
        tick(1);
    waitForCheck();
    QCOMPARE(m_chaser->currentStepIndex(), 2);
    // "After" tracks the jet on, reached held: still out.
    QCOMPARE(at("CO2 jet"), 255);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::anEffectChaseNeverClosesTheFireLayers()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    go();                                   // the blast, held
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 255);
    // A wash chase stepping every 60 ms (an effect's, a VC button's).
    Scene *up = new Scene(m_doc), *down = new Scene(m_doc);
    up->setValue(named("Stage wash")->id(), 0, 255);
    down->setValue(named("Stage wash")->id(), 0, 20);
    m_doc->addFunction(up);
    m_doc->addFunction(down);
    Chaser *chase = new Chaser(m_doc);
    chase->setName(QStringLiteral("Wash chase"));
    m_doc->addFunction(chase);
    chase->addStep(ChaserStep(up->id()));
    chase->addStep(ChaserStep(down->id()));
    chase->setDuration(60);
    chase->start(m_doc->masterTimer(), FunctionParent(FunctionParent::ManualVCWidget, 9));
    const quint32 before = k->m_hazardStep.load();
    // The frames on their own thread, the main thread busy (no event loop).
    int lowest = 255, steps = 0, last = -1;
    std::thread([&]() {
        for (int i = 0; i < 40; ++i)
        {
            tick(1);
            lowest = qMin(lowest, at("CO2 jet"));
            if (chase->currentStepIndex() != last)
            {
                last = chase->currentStepIndex();
                ++steps;
            }
        }
    }).join();
    QVERIFY2(steps >= 5, qPrintable(QString::number(steps)));
    QCOMPARE(lowest, 255);
    // The main thread free again: the chase's steps (queued) close nothing.
    QCoreApplication::processEvents();
    QCOMPARE(k->m_hazardStep.load(), before);
    tick(3);
    QCOMPARE(at("CO2 jet"), 255);
    chase->stop(FunctionParent(FunctionParent::ManualVCWidget, 9));
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

/****************************************************************************
 * The fifth review
 ****************************************************************************/

quint32 HazardArming_Test::jetSubCues()
{
    // Cue 4 ("Low haze": the jet out) with a sub-cue that sends the jet.
    ShowTreeController *st = m_doc->showTree();
    const quint32 s1 = st->addSubCue(m_c4, QStringLiteral("Jet hit"));
    if (s1 == ShowTree::invalidId())
        return 0;
    ShowTree::Target t;
    for (FixtureGroup *g : m_doc->fixtureGroups())
        if (g->name() == QLatin1String("CO2 jet"))
            t.groups << g->id();
    quint32 full = 0;
    for (QLCPalette *p : m_doc->palettes())
        if (p->name() == QLatin1String("Full"))
            full = p->id();
    if (!st->setTargetLook(s1, t, st->lookForPalette(full)))
        return 0;
    m_doc->outputRuleKeeper()->rebuild();
    m_chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(m_list)->chaser));
    const ShowTree::CueList *subs = st->cueList(st->subCueList(m_c4));
    return subs != nullptr ? subs->chaser : 0;
}

void HazardArming_Test::aSubCueStartedAloneNeverFires()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    const quint32 subId = jetSubCues();
    Chaser *sub = qobject_cast<Chaser *>(m_doc->function(subId));
    QVERIFY(sub != nullptr);
    m_doc->setMode(Doc::Operate);
    go();                                   // the preset: the list is the Run's
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    // Cue 4's sub-cues started alone (the web's setFunctionStatus, a VC
    // button, the Function Manager).
    sub->start(m_doc->masterTimer(), FunctionParent::master());
    tick(5);
    waitForCheck();
    QVERIFY(sub->isRunning());
    QCOMPARE(at("CO2 jet"), 0);
    sub->stop(FunctionParent::master());
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aSubCueTheRunBringsStillFires()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    QVERIFY(jetSubCues() != 0);
    m_doc->setMode(Doc::Operate);
    for (int i = 0; i < 3; ++i)             // to "After", unheld
    {
        go();
        waitForCheck();
    }
    QCOMPARE(at("CO2 jet"), 0);
    go();                                   // "Low haze" itself (0.7): the jet out
    tick(3);
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));    // for the sub-cue on Sub GO
    ShowControl::Request sub;               // the run's Sub GO: its sub-cue sends the jet
    sub.command = ShowControl::SubGo;
    sub.chaser = m_chaser->id();
    QVERIFY(m_doc->showControl()->execute(sub));
    tick(3);
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 255);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    m_doc->setMode(Doc::Design);
}

/* Whose cue is it: a hazard only a sub-cue fires was in no list, so its
   spotter's phone said nothing was coming. The sub-cue is named, in its place
   among the cues, until it has played; what never plays is not. */
void HazardArming_Test::theCuesThatFireAHazardNameItsSubCues()
{
    QVERIFY(jetSubCues() != 0);                 // "Low haze", with the jet in its sub-cue
    ShowTreeController *st = m_doc->showTree();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    quint32 jet = Fixture::invalidId();
    for (const Fixture *f : m_doc->fixtures())
        if (f->name() == QLatin1String("CO2 jet"))
            jet = f->id();
    const quint32 low = st->addSubCue(m_c4, QStringLiteral("Half jet")), after = st->addSubCue(m_c4, QStringLiteral("Lights"));
    QVERIFY(setLevel(low, "CO2 jet", "Half"));
    QVERIFY(setLevel(after, "CO2 jet", "Half"));        // only holds it: no new firing
    k->rebuild();
    auto named = [&]() {
        QStringList out;
        for (const QPair<QString, QString> &c : k->cuesFiring(jet, 5))
            out << c.second;
        return out;
    };
    QCOMPARE(named(), QStringList({ "The blast", "Jet hit", "Half jet" }));
    const ShowTree::CueList subs = *st->cueList(st->subCueList(m_c4));
    QCOMPARE(k->cuesFiring(jet, 2).last().first, st->cueNumber(subs, 0));       // by its own number
    QCOMPARE(k->cuesFiring(jet, 1).size(), 1);

    // One left out tonight fires nothing, a cue's sub-cues with it.
    auto skip = [&](quint32 cueId, bool on) {
        ShowTree::Cue c = *st->cue(cueId);
        c.skip = on;
        return st->setCue(c);
    };
    QVERIFY(skip(low, true));
    QCOMPARE(named(), QStringList({ "The blast", "Jet hit", "Lights" }));       // now "Lights" brings it to half
    QVERIFY(skip(low, false));
    // ("Low haze" puts the jet out: without it, "Haze out" has what "After"
    // had and fires nothing new.)
    QVERIFY(skip(m_c4, true));
    QCOMPARE(named(), QStringList{ QStringLiteral("The blast") });
    QVERIFY(skip(m_c4, false));

    m_doc->setMode(Doc::Operate);
    for (int i = 0; i < 4; ++i)                 // "Low haze" itself: its sub-cues still to come
    {
        go();
        waitForCheck();
    }
    QCOMPARE(m_chaser->currentStepIndex(), 3);
    QCOMPARE(named(), QStringList({ "Jet hit", "Half jet" }));
    ShowControl::Request sub;
    sub.command = ShowControl::SubGo;
    sub.chaser = m_chaser->id();
    QVERIFY(m_doc->showControl()->execute(sub));
    tick(3);
    waitForCheck();
    QCOMPARE(named(), QStringList{ QStringLiteral("Half jet") });
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aStepInFlightKeepsItsOwnStamp()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Operate);
    go();                                   // the preset
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    // A programmer/VC step, taken by the runner...
    ChaserAction next;
    next.m_action = ChaserNextStep;
    next.m_stepIndex = 0;
    next.m_masterIntensity = 1.0;
    next.m_stepIntensity = 1.0;
    next.m_fadeMode = Chaser::FromFunction;
    m_chaser->setAction(next);
    // ...while a GO's stamp lands before that step is started (the GO's own
    // action not yet taken): the stamp alone, as the race leaves it.
    m_chaser->m_runSerial.store(m_chaser->m_routeSerial.load());
    tick(3);
    waitForCheck();
    QCOMPARE(m_chaser->currentStepIndex(), 1);
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::fadeAndStopThenRestart(bool byGo)
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    // The preset sends the jet here: a restart of the list plays it.
    {
        ShowTreeController *st = m_doc->showTree();
        ShowTree::Target t;
        for (FixtureGroup *g : m_doc->fixtureGroups())
            if (g->name() == QLatin1String("CO2 jet"))
                t.groups << g->id();
        quint32 full = 0;
        for (QLCPalette *p : m_doc->palettes())
            if (p->name() == QLatin1String("Full"))
                full = p->id();
        QVERIFY(st->setTargetLook(m_c1, t, st->lookForPalette(full)));
        m_chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(m_list)->chaser));
    }
    m_doc->setMode(Doc::Operate);
    go();                                   // the preset, unheld: skipped
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 0);
    // Fade and stop, as MasterTimer::fadeAndStopAll() starts it: the faders
    // fade out, the list asked to stop...
    {
        QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
        for (Universe *u : ua)
            u->setFaderFadeOut(1000);
        m_doc->inputOutputMap()->releaseUniverses();
    }
    m_chaser->stop(FunctionParent::master());
    // ...and before it has, the Hold held, the list started again: by a GO
    // from the Run, or by a plain start (the web's setFunctionStatus, a VC
    // button) that moves no stamp.
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    if (byGo)
    {
        ShowControl::Request r;
        r.command = ShowControl::Go;
        r.chaser = m_chaser->id();
        m_doc->showControl()->execute(r);
    }
    else
    {
        m_chaser->start(m_doc->masterTimer(), FunctionParent::master());
    }
    tick(5);
    waitForCheck();
    // Started again from its first cue, as after a stop.
    QVERIFY(m_chaser->isRunning());
    QCOMPARE(m_chaser->currentStepIndex(), 0);
    K *k = m_doc->outputRuleKeeper();
    const QString log = k->hazardLog().join(QLatin1Char('\n'));
    QVERIFY2(at("CO2 jet") == 0, qPrintable(log));
    if (byGo)
    {
        /* The GO's steps are a run's: the press was spent on the step the
           GO reached as the list was stopping (its log says it fired), so
           the restart's first cue skips it for the Hold -- not "fire it
           from Run". A fresh press after the call fires the next GO. */
        QVERIFY2(k->hazardSkippedText().contains(QStringLiteral("CO2 jet skipped — Hazard hold not pressed after its "
                                                                 "standby call")), qPrintable(log));
        QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
        QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
        go();                               // the blast, from the restarted list
        waitForCheck();
        QCOMPARE(m_chaser->currentStepIndex(), 1);
        QVERIFY2(at("CO2 jet") == 255, qPrintable(k->hazardLog().join(QLatin1Char('\n'))));
    }
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aGoDuringFadeAndStopStillFires()
{
    fadeAndStopThenRestart(true);
}

void HazardArming_Test::aStartDuringFadeAndStopNeverFires()
{
    fadeAndStopThenRestart(false);
}

/****************************************************************************
 * Board Q402 A: the standby call, no tape-down, no time limit
 ****************************************************************************/

void HazardArming_Test::theNextCueFiringABurstIsCalled()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    const QString call = QStringLiteral("Call: CO2 jet spotter, standby — press and hold Hazard hold");
    m_doc->setMode(Doc::Operate);
    // The preset is on standby: it sets the jet out, so no call.
    QCOMPARE(k->hazardHoldCall(jet), K::NoCall);
    QVERIFY(k->hazardCallText().isEmpty());
    go();                                   // the preset: the blast is next
    waitForCheck();
    QCOMPARE(k->hazardsCalled(), QList<quint32>() << jet);
    QCOMPARE(k->hazardHoldCall(jet), K::CallStandby);
    QCOMPARE(k->hazardCallText(), call);
    QCOMPARE(k->hazardChipText(), QStringLiteral("Hazards: ") + call);
    // The footer's lines, longest first: the state word in the shortest.
    QCOMPARE(k->hazardChipVariants(), QStringList({ QStringLiteral("Hazards: Call CO2 jet: STANDBY"),
                                                    QStringLiteral("Hazards: CO2 jet STANDBY"),
                                                    QStringLiteral("Hazards: STANDBY") }));
    // Once, in the hazard log and the Hold's board's log.
    QCOMPARE(k->hazardLog().filter(call).size(), 1);
    SurfaceBoardLog *board = m_doc->surfaceSetup()->boardLog();
    QVERIFY2(board->text(kBoardUniverse).contains(QStringLiteral("Hazard: ") + call),
             qPrintable(board->text(kBoardUniverse)));
    // Pressed after the call: READY.
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    QCOMPARE(k->hazardHoldCall(jet), K::CallReady);
    QCOMPARE(k->hazardCallText(), QStringLiteral("CO2 jet spotter READY — fires with the GO"));
    QVERIFY(k->hazardLog().join(QLatin1Char('\n')).contains(QStringLiteral("CO2 jet spotter ready")));
    go();                                   // the blast: out
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 255);
    // Firing now: the next cue only tracks it on, so no new call.
    QCOMPARE(k->hazardHoldCall(jet), K::NoCall);
    QVERIFY(k->hazardCallText().isEmpty());
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aHoldDownBeforeTheCallIsRefused()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    const QString refused = QStringLiteral("Call: CO2 jet spotter — Hazard hold was down before the call — "
                                           "let go and press again");
    m_doc->setMode(Doc::Operate);
    // Taped down before anything was called.
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    go();                                   // the preset: the blast is called
    waitForCheck();
    QCOMPARE(k->hazardHoldCall(jet), K::CallRefused);
    QCOMPARE(k->hazardCallText(), refused);
    QVERIFY(k->hazardChipText().contains(refused));
    QVERIFY(k->hazardLog().join(QLatin1Char('\n')).contains(refused));
    QVERIFY(m_doc->surfaceSetup()->boardLog()->text(kBoardUniverse).contains(QStringLiteral("Hazard: ") + refused));
    // A press that is no fresh one (the device says it again): still refused.
    k->setHazardHold(true);
    QCOMPARE(k->hazardHoldCall(jet), K::CallRefused);
    // The GO with the taped hold: the jet stays off, said why.
    go();
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY2(k->hazardSkippedText().contains(QStringLiteral("CO2 jet skipped — Hazard hold not pressed after its "
                                                             "standby call")), qPrintable(k->hazardSkippedText()));
    // "After" tracks it on: a new call, the hold still down: refused again.
    QCOMPARE(k->hazardHoldCall(jet), K::CallRefused);
    // Let go: a plain standby; pressed again: READY; the GO fires it.
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    QCOMPARE(k->hazardHoldCall(jet), K::CallStandby);
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    QCOMPARE(k->hazardHoldCall(jet), K::CallReady);
    go();
    waitForCheck();
    QCOMPARE(m_chaser->currentStepIndex(), 2);
    QCOMPARE(at("CO2 jet"), 255);
    // Let go: cut at once.
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::trackingAcrossCuesStillNeedsTheHold()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    go();                                   // the blast, held
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 255);
    go();                                   // "After": tracks the jet on, still held
    waitForCheck();
    QCOMPARE(m_chaser->currentStepIndex(), 2);
    QCOMPARE(at("CO2 jet"), 255);
    QVERIFY(k->hazardLive(jet));
    // Still the hold's: let go in the tracking cue, cut at once.
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(k->hazardCutBySpotter(jet));
    QVERIFY(k->hazardChipText().contains(QStringLiteral("CO2 jet cut by its spotter — stays off until the next "
                                                        "standby call")));
    // Cut for the span: no call while it lasts, a press fires nothing.
    QCOMPARE(k->hazardHoldCall(jet), K::NoCall);
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    tick(2);
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::spotterMayResumeLetsAFreshPressFireAgain()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(!st->isCueSpotterResume(m_c2));
    QVERIFY(st->setCuesSpotterResume({ m_c2 }, true));
    QVERIFY(st->isCueSpotterResume(m_c2));
    m_chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(m_list)->chaser));
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    go();                                   // the blast, held
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 255);
    for (int i = 0; i < 2; ++i)
    {
        // Each let-go cuts at once; each fresh press fires it again.
        QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
        tick(1);
        QCOMPARE(at("CO2 jet"), 0);
        QVERIFY(!k->hazardCutBySpotter(named("CO2 jet")->id()));
        QVERIFY(k->hazardResumable(named("CO2 jet")->id()));
        QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
        tick(1);
        QCOMPARE(at("CO2 jet"), 255);
    }
    QCOMPARE(k->hazardLog().filter(QStringLiteral("CO2 jet resumed by its spotter")).size(), 2);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    m_doc->setMode(Doc::Design);

    // Saved with the cue, and read back.
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&buf);
    w.writeStartDocument();
    w.writeStartElement(QStringLiteral("Root"));
    st->saveXML(&w);
    w.writeEndElement();
    w.writeEndDocument();
    buf.close();
    QVERIFY(buf.data().contains("SpotterResume=\"1\""));
    QCOMPARE(buf.data().count("SpotterResume="), 1);
}

void HazardArming_Test::theOutputEndedStartsTheCycleAgain()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    go();                                   // the blast
    waitForCheck();
    go();                                   // "After", tracked on, held
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 255);
    go();                                   // "Low haze" sets the jet out: its span is over
    waitForCheck();
    QCOMPARE(m_chaser->currentStepIndex(), 3);
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(!k->hazardLive(jet));
    QVERIFY(!k->hazardCutBySpotter(jet));
    QCOMPARE(k->hazardHoldCall(jet), K::NoCall);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    // A cut is forgotten with the emergency stop too.
    m_chaser->stop(FunctionParent::master());
    tick(3);
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    go();
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 255);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    tick(1);
    QVERIFY(k->hazardCutBySpotter(jet));
    ShowControl::Request off;
    off.command = ShowControl::AllOff;
    m_doc->showControl()->execute(off);
    tick(2);
    QCoreApplication::processEvents();
    QVERIFY(!k->hazardCutBySpotter(jet));
    QCOMPARE(at("CO2 jet"), 0);
    m_doc->setMode(Doc::Design);
}

/****************************************************************************
 * The safety review of 52baf8993
 ****************************************************************************/

bool HazardArming_Test::setLevel(quint32 cue, const char *group, const char *palette)
{
    ShowTreeController *st = m_doc->showTree();
    ShowTree::Target t;
    for (FixtureGroup *g : m_doc->fixtureGroups())
        if (g->name() == QLatin1String(group))
            t.groups << g->id();
    quint32 pal = QLCPalette::invalidId();
    for (QLCPalette *p : m_doc->palettes())
        if (p->name() == QLatin1String(palette))
            pal = p->id();
    if (t.groups.isEmpty() || pal == QLCPalette::invalidId() || !st->setTargetLook(cue, t, st->lookForPalette(pal)))
        return false;
    m_chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(m_list)->chaser));
    return m_chaser != nullptr;
}

void HazardArming_Test::goOffThread(int ticks)
{
    /* A GO whose steps reach the keeper as from the MasterTimer's own
       thread, their grants queued behind a main thread that is busy (as a
       busy GUI is): the list's signals to the keeper let go of, the steps
       taken here, then each step said to the keeper from another thread,
       in order. */
    K *k = m_doc->outputRuleKeeper();
    for (const QMetaObject::Connection &c : std::as_const(k->m_chaserConnections))
        QObject::disconnect(c);
    k->m_chaserConnections.clear();
    const int from = m_chaser->currentStepIndex();
    ShowControl::Request r;
    r.command = ShowControl::Go;
    r.chaser = m_chaser->id();
    m_doc->showControl()->setMainCueList(m_chaser->id());
    m_doc->showControl()->execute(r);
    tick(ticks);
    const int to = m_chaser->currentStepIndex();
    Chaser *chaser = m_chaser;
    for (int step = from + 1; step <= to; ++step)
        std::thread([k, chaser, step]() { k->hazardStepReached(chaser, step); }).join();
}

void HazardArming_Test::aFollowAtOnceNeverCarriesTheSpan()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    // "After" sets the jet out and follows at once into "Low haze", which fires it.
    QVERIFY(setLevel(m_c3, "CO2 jet", "Out"));
    QVERIFY(setLevel(m_c4, "CO2 jet", "Full"));
    setHold(m_c3, 0);
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));        // READY for the blast
    go();
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 255);
    // GO "After": its step and the follow into "Low haze" come before its grant.
    goOffThread(6);
    QCOMPARE(m_chaser->currentStepIndex(), 3);
    QCoreApplication::processEvents();
    tick(3);
    QCoreApplication::processEvents();
    QVERIFY2(at("CO2 jet") == 0, qPrintable(k->hazardLog().join(QLatin1Char('\n'))));
    QVERIFY(!k->hazardLive(jet));
    // "Haze out" tracks it on: called, the hold still down -- REFUSED.
    QCOMPARE(k->hazardHoldCall(jet), K::CallRefused);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aLetGoBeforeTheGrantNeverFires()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));        // READY
    goOffThread(2);                                          // the blast reached held...
    QCOMPARE(m_chaser->currentStepIndex(), 1);
    /* ...let go before its grant: said to the keeper straight, as the
       desk does, with no turn of the event loop between (the board's own
       path would run the queued grant first). */
    k->setHazardHold(false);
    QCoreApplication::processEvents();
    tick(2);
    QCOMPARE(at("CO2 jet"), 0);
    // Spotter may resume is off: a press now never fires it.
    k->setHazardHold(true);
    QCoreApplication::processEvents();
    tick(2);
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(!k->hazardLog().join(QLatin1Char('\n')).contains(QStringLiteral("resumed")));
    k->setHazardHold(false);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aPressCountsForItsOwnCue()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    auto request = [this](ShowControl::Command c, const QString &cue) {
        ShowControl::Request r;
        r.command = c;
        r.cue = cue;
        r.chaser = m_chaser->id();
        m_doc->showControl()->execute(r);
        QCoreApplication::processEvents();
        tick(2);
        QCoreApplication::processEvents();
    };
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));        // READY for the blast (cue 2)
    QCOMPARE(k->hazardHoldCall(jet), K::CallReady);
    // A jump to cue 3, which tracks the jet on: not the cue it was readied for.
    request(ShowControl::Go, QStringLiteral("3"));
    waitForCheck();
    QCOMPARE(m_chaser->currentStepIndex(), 2);
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY2(k->hazardSkippedText().contains(QStringLiteral("CO2 jet skipped — Hazard hold not pressed after its "
                                                             "standby call")), qPrintable(k->hazardSkippedText()));
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_chaser->stop(FunctionParent::master());
    tick(3);

    // The call moved by LOAD to another cue that fires it: READY kept, and it fires there.
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    QCOMPARE(k->hazardHoldCall(jet), K::CallReady);
    request(ShowControl::Load, QStringLiteral("3"));
    QCoreApplication::processEvents();
    QCOMPARE(k->hazardHoldCall(jet), K::CallReady);
    QVERIFY(k->hazardLog().join(QLatin1Char('\n')).contains(QStringLiteral("CO2 jet spotter still READY")));
    go();
    waitForCheck();
    QCOMPARE(m_chaser->currentStepIndex(), 2);
    QCOMPARE(at("CO2 jet"), 255);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_chaser->stop(FunctionParent::master());
    tick(3);

    // Withdrawn (LOAD a cue that sets it out), then called again: REFUSED.
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    QCOMPARE(k->hazardHoldCall(jet), K::CallReady);
    request(ShowControl::Load, QStringLiteral("4"));
    QCOMPARE(k->hazardHoldCall(jet), K::NoCall);
    request(ShowControl::Load, QStringLiteral("2"));
    QCOMPARE(k->hazardHoldCall(jet), K::CallRefused);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::stopThenGoAndBackCallAgain()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    QCOMPARE(k->hazardHoldCall(jet), K::CallReady);
    // A plain Stop (no disarm), then GO: the list starts again at the preset.
    ShowControl::Request stop;
    stop.command = ShowControl::Stop;
    stop.chaser = m_chaser->id();
    m_doc->showControl()->execute(stop);
    tick(3);
    QCoreApplication::processEvents();
    QVERIFY(k->hazardsCalled().isEmpty());  // the preset is next: no call
    go();
    waitForCheck();
    QCOMPARE(m_chaser->currentStepIndex(), 0);
    // A plain Stop keeps the spotter's press (board Q404): READY again.
    QCOMPARE(k->hazardHoldCall(jet), K::CallReady);
    go();
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 255);
    ShowControl::Request back;
    back.command = ShowControl::Back;
    back.chaser = m_chaser->id();
    m_doc->showControl()->execute(back);
    tick(3);
    waitForCheck();
    QCOMPARE(m_chaser->currentStepIndex(), 0);
    QCOMPARE(at("CO2 jet"), 0);
    // Its span over, the blast is called again with the hold still down.
    QCOMPARE(k->hazardHoldCall(jet), K::CallRefused);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::oneHoldForTwoHazardsSaysItIsInUse()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    // A second Burst: a flame, fired by "After" (where the jet tracks on).
    Fixture *f = new Fixture(m_doc);
    f->setName(QStringLiteral("Flame left"));
    f->setChannels(1);
    f->setUniverse(0);
    f->setAddress(10);
    QVERIFY(m_doc->addFixture(f));
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName(QStringLiteral("Flame left"));
    m_doc->addFixtureGroup(g);
    g->assignFixture(f->id());
    QVERIFY(setLevel(m_c3, "Flame left", "Full"));
    k->rebuild();
    QVERIFY(k->isBurstHazard(f->id()));
    const quint32 jet = named("CO2 jet")->id();
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    go();                                   // the blast: the jet out, held
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 255);
    // "After" calls the flame; the Hold is down for the jet: REFUSED, said why.
    QCOMPARE(k->hazardHoldCall(f->id()), K::CallRefused);
    QCOMPARE(k->hazardHoldCall(jet), K::NoCall);
    QVERIFY2(k->hazardCallText().contains(QStringLiteral("Flame left spotter — Hazard hold is in use for CO2 jet")),
             qPrintable(k->hazardCallText()));
    // Not a promise it can't keep: the next GO skips it.
    QVERIFY2(k->hazardCallText().contains(QStringLiteral("so the next GO skips Flame left")),
             qPrintable(k->hazardCallText()));
    QVERIFY2(k->hazardChipText(true).contains(QStringLiteral("Flame left REFUSED: hold in use")),
             qPrintable(k->hazardChipText(true)));
    go();                                   // "After": the jet tracks on, the flame stays off
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 255);
    QCOMPARE(at("Flame left"), 0);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

Fixture *HazardArming_Test::addBurst(const char *name, quint32 address)
{
    Fixture *f = new Fixture(m_doc);
    f->setName(QLatin1String(name));
    f->setChannels(1);
    f->setUniverse(0);
    f->setAddress(address);
    if (!m_doc->addFixture(f))
        return nullptr;
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName(QLatin1String(name));
    m_doc->addFixtureGroup(g);
    g->assignFixture(f->id());
    return f;
}

void HazardArming_Test::aSpotterPerHazardNeedsEachOwnHold()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    // The blast fires the jet and a flame, each with a spotter of its own.
    Fixture *flame = addBurst("Flame left", 10);
    QVERIFY(flame != nullptr);
    QVERIFY(setLevel(m_c2, "Flame left", "Full"));
    k->rebuild();
    QVERIFY(k->isBurstHazard(flame->id()));
    const quint32 jet = named("CO2 jet")->id();
    QVERIFY(k->setSpotterOf(jet, QStringLiteral("SL pyro")));
    QVERIFY(k->setSpotterOf(flame->id(), QStringLiteral(" SR  pyro ")));
    QCOMPARE(k->spotters(), QStringList({ QStringLiteral("SL pyro"), QStringLiteral("SR pyro") }));
    QCOMPARE(k->spotterOf(flame->id()), QStringLiteral("SR pyro"));
    QCOMPARE(k->hazardsOfSpotter(QStringLiteral("SL pyro")), QList<quint32>() << jet);
    QCOMPARE(k->holdNameFor(jet), QStringLiteral("the SL pyro phone"));
    m_doc->setMode(Doc::Operate);
    go();                                   // the preset: the blast is next
    waitForCheck();
    QCOMPARE(k->hazardHoldCall(jet), K::CallStandby);
    QCOMPARE(k->hazardHoldCall(flame->id()), K::CallStandby);
    QVERIFY2(k->hazardCallText().contains(QStringLiteral("Call: CO2 jet spotter, standby — press and hold "
                                                         "the SL pyro phone")),
             qPrintable(k->hazardCallText()));
    QVERIFY2(k->hazardCallText().contains(QStringLiteral("Call: Flame left spotter, standby — press and hold "
                                                         "the SR pyro phone")),
             qPrintable(k->hazardCallText()));
    // This desk's Hazard hold is neither spotter's: it readies nothing.
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    QCOMPARE(k->hazardHoldCall(jet), K::CallStandby);
    QCOMPARE(k->hazardHoldCall(flame->id()), K::CallStandby);
    // The SL spotter holds on their phone: the jet READY, the flame not.
    QVERIFY(k->setSpotterHold(QStringLiteral("SL pyro"), true));
    QVERIFY(k->spotterHeld(QStringLiteral("SL pyro")));
    QCOMPARE(k->hazardHoldCall(jet), K::CallReady);
    QCOMPARE(k->hazardHoldCall(flame->id()), K::CallStandby);
    go();                                   // the blast
    k->renewSpotterLease(QStringLiteral("SL pyro"));
    waitForCheck();
    k->renewSpotterLease(QStringLiteral("SL pyro"));
    tick(1);
    QCOMPARE(at("CO2 jet"), 255);
    QCOMPARE(at("Flame left"), 0);          // its spotter never held it
    QVERIFY2(k->hazardSkippedText().contains(QStringLiteral("Flame left skipped — not held")),
             qPrintable(k->hazardSkippedText()));
    // The desk's let-go is not the SL spotter's: the jet stays out.
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    tick(1);
    QCOMPARE(at("CO2 jet"), 255);
    QVERIFY(!k->hazardCutBySpotter(jet));
    // Their own let-go cuts it the next frame.
    QVERIFY(k->setSpotterHold(QStringLiteral("SL pyro"), false));
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(k->hazardCutBySpotter(jet));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aSpottersLetGoCutsOnlyTheirHazard()
{
    K *k = m_doc->outputRuleKeeper();
    Fixture *flame = addBurst("Flame left", 10);
    QVERIFY(flame != nullptr);
    QVERIFY(setLevel(m_c2, "Flame left", "Full"));
    k->rebuild();
    const quint32 jet = named("CO2 jet")->id();
    QVERIFY(k->setSpotterOf(jet, QStringLiteral("SL pyro")));
    QVERIFY(k->setSpotterOf(flame->id(), QStringLiteral("SR pyro")));
    const QString sl = QStringLiteral("SL pyro"), sr = QStringLiteral("SR pyro");
    m_doc->setMode(Doc::Operate);
    // SL's phone taped down before the call: REFUSED for the jet alone.
    QVERIFY(k->setSpotterHold(sl, true));
    go();                                   // the preset: the blast is next
    k->renewSpotterLease(sl);
    waitForCheck();
    k->renewSpotterLease(sl);
    QCOMPARE(k->hazardHoldCall(jet), K::CallRefused);
    QCOMPARE(k->hazardHoldCall(flame->id()), K::CallStandby);
    QVERIFY2(k->hazardCallText().contains(QStringLiteral("Call: CO2 jet spotter — the SL pyro phone was down "
                                                         "before the call — let go and press again")),
             qPrintable(k->hazardCallText()));
    // SR presses after the call: their flame READY, whatever SL does.
    QVERIFY(k->setSpotterHold(sr, true));
    QCOMPARE(k->hazardHoldCall(flame->id()), K::CallReady);
    QCOMPARE(k->hazardHoldCall(jet), K::CallRefused);
    // SL lets go and presses again: READY too.
    QVERIFY(k->setSpotterHold(sl, false));
    QCOMPARE(k->hazardHoldCall(flame->id()), K::CallReady);   // SL's let-go is not SR's
    QVERIFY(k->setSpotterHold(sl, true));
    QCOMPARE(k->hazardHoldCall(jet), K::CallReady);
    go();                                   // the blast: both out
    k->renewSpotterLease(sl);
    k->renewSpotterLease(sr);
    waitForCheck();
    k->renewSpotterLease(sl);
    k->renewSpotterLease(sr);
    tick(1);
    QCOMPARE(at("CO2 jet"), 255);
    QCOMPARE(at("Flame left"), 255);
    // SR lets go mid-cue: the flame cut, the jet still out.
    QVERIFY(k->setSpotterHold(sr, false));
    tick(1);
    QCOMPARE(at("Flame left"), 0);
    QCOMPARE(at("CO2 jet"), 255);
    QVERIFY(k->hazardCutBySpotter(flame->id()));
    QVERIFY(!k->hazardCutBySpotter(jet));
    // SR presses again: no resume on this cue, the flame stays off.
    QVERIFY(k->setSpotterHold(sr, true));
    k->renewSpotterLease(sl);
    tick(1);
    QCOMPARE(at("Flame left"), 0);
    QCOMPARE(at("CO2 jet"), 255);
    QVERIFY(k->setSpotterHold(sr, false));
    QVERIFY(k->setSpotterHold(sl, false));
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aPhoneThatGoesQuietLetsGo()
{
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    const QString sl = QStringLiteral("SL pyro");
    QVERIFY(k->setSpotterOf(jet, sl));
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(k->setSpotterHold(sl, true));
    QCOMPARE(k->hazardHoldCall(jet), K::CallReady);
    go();                                   // the blast
    k->renewSpotterLease(sl);
    waitForCheck();
    k->renewSpotterLease(sl);
    tick(1);
    QCOMPARE(at("CO2 jet"), 255);
    // Heartbeats keep it: well past a lease, renewed, still out.
    for (int i = 0; i < 6; ++i)
    {
        QThread::msleep(K::kSpotterLeaseMs / 3);
        k->renewSpotterLease(sl);
        tick(1);
    }
    QCOMPARE(at("CO2 jet"), 255);
    /* The phone goes quiet and the main thread is busy (no event runs):
       the output's own thread closes it once the lease runs out. */
    QThread::msleep(K::kSpotterLeaseMs + 150);
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    // A heartbeat arriving late never revives it: the lapse is a let-go.
    k->renewSpotterLease(sl);
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(!k->spotterHeld(sl));
    QVERIFY(k->spotterNeedsRelease(sl));
    QVERIFY(k->hazardCutBySpotter(jet));
    QVERIFY2(k->hazardLog().join(QLatin1Char('\n')).contains(QStringLiteral("The SL pyro phone lost")),
             qPrintable(k->hazardLog().join(QLatin1Char('\n'))));
    // Still touching: refused until an up.
    QVERIFY(!k->setSpotterHold(sl, true));
    QVERIFY(!k->spotterHeld(sl));
    QVERIFY(k->setSpotterHold(sl, false));
    QVERIFY(!k->spotterNeedsRelease(sl));
    QVERIFY(k->setSpotterHold(sl, true));
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);             // cut for the rest of its cue
    // The main thread's own check lets a quiet phone go too.
    QTest::qWait(K::kSpotterLeaseMs + 300);
    QVERIFY(!k->spotterHeld(sl));
    QVERIFY(k->spotterNeedsRelease(sl));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::spottersAreSavedWithTheShow()
{
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    QVERIFY(k->setSpotterOf(jet, QStringLiteral("SL pyro")));
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    {
        QXmlStreamWriter w(&buf);
        k->saveXML(&w);
    }
    const QByteArray xml = buf.data();
    QVERIFY2(xml.contains(QStringLiteral("<Spotter Fixture=\"%1\" Name=\"SL pyro\"/>").arg(jet).toUtf8()),
             xml.constData());
    // No On at open setting of its own: still the new show's.
    QVERIFY(!xml.contains("OnAtOpen"));
    // Back to the Board operator: the spotter stays in the show (H1).
    QVERIFY(k->setSpotterOf(jet, QString()));
    QCOMPARE(k->spottersOf(jet), QList<quint32>({ K::kBoardOperator }));
    QCOMPARE(k->spotters(), QStringList({ QStringLiteral("SL pyro") }));
    QVERIFY(k->setSpotterPlan(emptyPlan(k)));
    QVERIFY(k->spotters().isEmpty());
    QXmlStreamReader r(xml);
    QVERIFY(r.readNextStartElement());
    k->loadXML(r);
    QCOMPARE(k->spotterOf(jet), QStringLiteral("SL pyro"));
    QCOMPARE(k->spotters(), QStringList({ QStringLiteral("SL pyro") }));
    k->rebuild();
    QCOMPARE(k->holdNameFor(jet), QStringLiteral("the SL pyro phone"));

    // A change of spotters disarms and lets every phone go.
    m_doc->setMode(Doc::Operate);
    k->armHazards();
    QVERIFY(k->setSpotterHold(QStringLiteral("SL pyro"), true));
    QVERIFY(k->setSpotterOf(jet, QStringLiteral("DS pyro")));
    QVERIFY(!k->hazardsArmed());
    QVERIFY(!k->spotterHeld(QStringLiteral("DS pyro")));
    QVERIFY(!k->spotterHeld(QStringLiteral("SL pyro")));
    QVERIFY(k->hazardLog().join(QLatin1Char('\n')).contains(QStringLiteral("Disarmed: the spotters changed")));
    m_doc->setMode(Doc::Design);

    // At most kMaxSpotters names (SL pyro and DS pyro are two).
    for (int i = 3; i <= K::kMaxSpotters; ++i)
        QVERIFY(k->setSpotterOf(5000 + i, QStringLiteral("Spotter %1").arg(i)));
    QCOMPARE(k->spotters().size(), K::kMaxSpotters);
    QVERIFY(!k->setSpotterOf(6000, QStringLiteral("One too many")));
    QCOMPARE(k->addSpotter(QStringLiteral("One too many")), K::kNoSpotter);
    QVERIFY(k->setSpotterOf(6000, QStringLiteral("Spotter 3")));   // an existing one is fine
    QCOMPARE(k->spotters().size(), K::kMaxSpotters);

    // Another show has none of them.
    m_doc->clearContents();
    QVERIFY(k->spotters().isEmpty());
    QVERIFY(k->spotterOf(jet).isEmpty());
}

void HazardArming_Test::showReviewKnowsThePhoneHeldHazards()
{
    auto findings = [this]() {
        ShowReview::Options o;
        o.checks = QStringList() << QStringLiteral("FIX-22");
        o.record = false;
        QStringList got;
        for (const ReviewFinding &f : m_doc->showReview()->run(o).findings)
            got << f.check + QLatin1Char(':') + QString::number(int(f.severity)) + QLatin1Char(':') + f.message;
        return got;
    };
    // The jet held on a phone: no error asks for a Hazard hold here for it.
    QVERIFY(m_doc->outputRuleKeeper()->setSpotterOf(named("CO2 jet")->id(), QStringLiteral("SL pyro")));
    QStringList got = findings();
    QVERIFY2(got.filter(QStringLiteral("CO2 jet (a Burst hazard)")).isEmpty(), qPrintable(got.join('\n')));
    // The hazer still wants its Arm.
    QVERIFY2(got.filter(QStringLiteral("Hazer (a Running hazard)")).size() == 1, qPrintable(got.join('\n')));
    // No show PIN: no phone can hold it.
    QVERIFY2(got.filter(QStringLiteral("FIX-22:2:CO2 jet held from a spotter's phone, but the show has no PIN"))
                 .size() == 1, qPrintable(got.join('\n')));
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("2468")));
    got = findings();
    QVERIFY2(got.filter(QStringLiteral("spotter's phone")).isEmpty(), qPrintable(got.join('\n')));
    // H2: the phones on need web access reachable from the network, and a PIN.
    K::SpotterPlan plan = m_doc->outputRuleKeeper()->spotterPlan();
    plan.phones = true;
    QVERIFY(m_doc->outputRuleKeeper()->setSpotterPlan(plan));
    got = findings();
    QCOMPARE(got.filter(QStringLiteral("FIX-22:2:Spotters use their phones, but web access is off")).size(), 1);
    QVERIFY(m_doc->webAccess() != nullptr);
    // The host's own networks decide nothing here: it has an address on the show network.
    ShowWebAccess::setTestNetworks({ QStringLiteral("172.18.2.10") }, { QStringLiteral("172.18.2.0/24") });
    const auto pinned = qScopeGuard([]() { ShowWebAccess::setTestNetworks(QStringList(), QStringList()); });
    m_doc->webAccess()->setEnabled(true);
    m_doc->webAccess()->setNetwork(true);
    got = findings();
    QVERIFY2(got.filter(QStringLiteral("Spotters use their phones")).isEmpty(), qPrintable(got.join('\n')));
    m_doc->operateSettings()->setPin(QString());
    got = findings();
    QCOMPARE(got.filter(QStringLiteral("FIX-22:2:Spotters use their phones, but the show has no PIN")).size(), 1);
}

/*****************************************************************************
 * Hazard workflow H1 (board Q406-Q412): lists of spotters
 *****************************************************************************/

void HazardArming_Test::theBoardOperatorAloneIsEnough()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    const quint32 s1 = k->addSpotter(QStringLiteral("Spotter 1"));
    QVERIFY(s1 != K::kNoSpotter);
    // Every hazard starts on the Board operator alone (every show before H1).
    QCOMPARE(k->spottersOf(jet), QList<quint32>({ K::kBoardOperator }));
    QVERIFY(k->hazardsOf(K::kBoardOperator).contains(jet));
    QVERIFY(k->hazardsOf(s1).isEmpty());
    QCOMPARE(k->holdNameFor(jet), QStringLiteral("Hazard hold"));
    m_doc->setMode(Doc::Operate);
    // Spotter 1 holds on a phone: not on the jet's list, so nothing to it.
    QVERIFY(k->setSpotterHeld(s1, true));
    go();                                   // the preset: the blast is called
    k->renewSpotterHold(s1);
    waitForCheck();
    k->renewSpotterHold(s1);
    QCOMPARE(k->hazardHoldCall(jet), K::CallStandby);
    QCOMPARE(k->hazardHoldCallFor(jet, s1), K::NoCall);
    // The Board operator's Hazard hold is all it needs.
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    QCOMPARE(k->hazardHoldCall(jet), K::CallReady);
    QVERIFY2(k->hazardCallText().contains(QStringLiteral("CO2 jet spotter READY")), qPrintable(k->hazardCallText()));
    go();                                   // the blast
    k->renewSpotterHold(s1);
    waitForCheck();
    k->renewSpotterHold(s1);
    tick(1);
    QCOMPARE(at("CO2 jet"), 255);
    // The phone letting go is not the Board operator's let-go: still out.
    QVERIFY(k->setSpotterHeld(s1, false));
    tick(1);
    QCOMPARE(at("CO2 jet"), 255);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::everySpotterOnTheListMustHold()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    const quint32 s1 = k->addSpotter(QStringLiteral("Spotter 1"));
    const quint32 s2 = k->addSpotter(QStringLiteral("Spotter 2"));
    const quint32 s3 = k->addSpotter(QStringLiteral("Spotter 3"));
    QVERIFY(s1 != K::kNoSpotter && s2 != K::kNoSpotter && s3 != K::kNoSpotter);
    // His words (Q408/Q409): the board op and spotters 1 and 3 -- all three arm.
    QVERIFY(k->setSpottersOf(jet, { K::kBoardOperator, s1, s3 }));
    QCOMPARE(k->spottersOf(jet), QList<quint32>({ K::kBoardOperator, s1, s3 }));
    QCOMPARE(k->holdNameFor(jet), QStringLiteral("Hazard hold, the Spotter 1 phone and the Spotter 3 phone"));
    // The cue that fires it needs all three, worked out (never typed).
    QCOMPARE(k->spottersForCue(m_c2), QList<quint32>({ K::kBoardOperator, s1, s3 }));
    QCOMPARE(k->spotterNames(k->spottersForCue(m_c2)), QStringLiteral("Board operator, Spotter 1 and Spotter 3"));
    auto renew = [&]() {
        for (quint32 s : { s1, s2, s3 })
            k->renewSpotterHold(s);
    };
    m_doc->setMode(Doc::Operate);
    go();                                   // the preset: the blast is called
    waitForCheck();
    QCOMPARE(k->hazardHoldCall(jet), K::CallStandby);
    QVERIFY2(k->hazardCallText().contains(QStringLiteral("Call: CO2 jet spotter, standby — press and hold Hazard "
                                                         "hold, the Spotter 1 phone and the Spotter 3 phone")),
             qPrintable(k->hazardCallText()));
    // The Board operator presses: their part READY, the jet not yet.
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    QCOMPARE(k->hazardHoldCallFor(jet, K::kBoardOperator), K::CallReady);
    QCOMPARE(k->hazardHoldCall(jet), K::CallStandby);
    // Spotter 1 presses, and Spotter 2 (not on its list): still not.
    QVERIFY(k->setSpotterHeld(s1, true));
    QVERIFY(k->setSpotterHeld(s2, true));
    QCOMPARE(k->hazardHoldCallFor(jet, s1), K::CallReady);
    QCOMPARE(k->hazardHoldCallFor(jet, s2), K::NoCall);
    QCOMPARE(k->hazardHoldCallFor(jet, s3), K::CallStandby);
    QCOMPARE(k->hazardHoldCall(jet), K::CallStandby);
    QVERIFY(!k->holdHeldFor(jet));
    // Spotter 3: all three hold, READY.
    QVERIFY(k->setSpotterHeld(s3, true));
    QCOMPARE(k->hazardHoldCall(jet), K::CallReady);
    QVERIFY(k->holdHeldFor(jet));
    go();                                   // the blast
    renew();
    waitForCheck();
    renew();
    tick(1);
    QCOMPARE(at("CO2 jet"), 255);
    // Spotter 2's let-go is nothing to it.
    QVERIFY(k->setSpotterHeld(s2, false));
    renew();
    tick(1);
    QCOMPARE(at("CO2 jet"), 255);
    // Spotter 3 lets go: cut the next frame, though the other two hold.
    QVERIFY(k->setSpotterHeld(s3, false));
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(k->hazardCutBySpotter(jet));
    // Pressed again: no resume on this cue (Spotter may resume is off).
    QVERIFY(k->setSpotterHeld(s3, true));
    renew();
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(k->setSpotterHeld(s1, false));
    QVERIFY(k->setSpotterHeld(s3, false));
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aGoWithOneSpotterMissingSkips()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    const quint32 s1 = k->addSpotter(QStringLiteral("SL pyro"));
    QVERIFY(k->setSpottersOf(jet, { K::kBoardOperator, s1 }));
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    // Only the Board operator holds: the GO skips it.
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    QCOMPARE(k->hazardHoldCall(jet), K::CallStandby);
    go();
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY2(k->hazardSkippedText().contains(QStringLiteral("CO2 jet skipped — not held")),
             qPrintable(k->hazardSkippedText()));
    // The phone comes late: it never fires late.
    QVERIFY(k->setSpotterHeld(s1, true));
    tick(5);
    QTest::qWait(150);
    k->renewSpotterHold(s1);
    tick(5);
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(!k->hazardLive(jet));
    QVERIFY(k->setSpotterHeld(s1, false));
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

/* Must Hold (the owner, 2026-12-24): not a Burst, and its spotters hold as
   well as arm. Every one of them, as the GO goes; a let-go, a phone lost or a
   disarm turns it off at once, and only the next GO brings it back. */
void HazardArming_Test::aMustHoldHazardNeedsArmAndHold()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 hazer = named("Hazer")->id();
    const quint32 a = k->addSpotter(QStringLiteral("SP1"));
    const quint32 b = k->addSpotter(QStringLiteral("SP2"));
    QVERIFY(k->setSpottersOf(hazer, { a, b }));
    QVERIFY(!k->mustHold(hazer));
    QVERIFY(k->setMustHold(hazer, true));
    QVERIFY(k->mustHold(hazer) && !k->isBurstHazard(hazer));
    auto beat = [&]() {
        k->renewSpotterArm(a);
        k->renewSpotterArm(b);
        k->renewSpotterHold(a);
        k->renewSpotterHold(b);
    };
    auto next = [&]() {
        beat();
        go();
        beat();
        waitForCheck();
        beat();
        tick(1);
    };
    auto shut = [&]() { return at("Hazer") == 0 && !k->hazardLive(hazer); };
    m_doc->setMode(Doc::Operate);
    next();
    // Armed by both, held by one: the GO skips it, and says why.
    QVERIFY(k->setSpotterArmed(a, true) && k->setSpotterArmed(b, true));
    QVERIFY(k->setSpotterHeld(a, true));
    QVERIFY(k->armedFor(hazer) && !k->heldFor(hazer));
    next();
    QVERIFY(shut());
    QVERIFY2(k->hazardSkippedText().contains(QStringLiteral("Hazer skipped — not held")),
             qPrintable(k->hazardSkippedText()));
    // The second hold comes late: nothing mid-cue.
    QVERIFY(k->setSpotterHeld(b, true));
    QVERIFY(k->heldFor(hazer));
    beat();
    tick(3);
    QVERIFY(shut());
    QCOMPARE(SpotterStatus::of(k, a), SpotterStatus::NoPhone);      // (no phone page in this test)
    // Both armed and holding as the GO goes: on.
    next();
    QCOMPARE(at("Hazer"), 255);
    QVERIFY(k->hazardLive(hazer));
    // One lets go: off at once. Pressing again brings nothing back.
    QVERIFY(k->setSpotterHeld(b, false));
    tick(1);
    QVERIFY(shut());
    QVERIFY2(k->hazardLog().join(QLatin1Char('\n')).contains(QStringLiteral("stays off until the next GO")),
             qPrintable(k->hazardLog().join(QLatin1Char('\n'))));
    QVERIFY(k->setSpotterHeld(b, true));
    beat();
    tick(3);
    QVERIFY(shut());
    // The next GO does ("Low haze": 50).
    next();
    tick(2);
    QCOMPARE(at("Hazer"), 50);
    // A phone gone quiet is a let-go, on the output's own thread.
    QThread::msleep(K::kSpotterLeaseMs + 150);
    tick(1);
    QCOMPARE(at("Hazer"), 0);
    QTRY_VERIFY(!k->isSpotterHolding(a) && !k->isSpotterArmed(a));
    // Killed with both down: off, and a hold still down counts for nothing until it is let go of.
    QVERIFY(k->setSpotterHeld(a, false) && k->setSpotterHeld(b, false));
    k->killHazards();
    QVERIFY(!k->armedFor(hazer));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::mustHoldIsSavedAndArmOnceStaysAsItWas()
{
    K *k = m_doc->outputRuleKeeper();
    const quint32 hazer = named("Hazer")->id();
    const quint32 jet = named("CO2 jet")->id();
    auto saved = [&]() {
        QByteArray xml;
        QXmlStreamWriter w(&xml);
        k->saveXML(&w);
        return xml;
    };
    // Nothing set: nothing of it in the file.
    QVERIFY(!saved().contains("MustHold"));
    // On the Board operator's list alone (saved as nothing) it is still kept.
    QVERIFY(k->setMustHold(hazer, true));
    const QByteArray xml = saved();
    QVERIFY2(xml.contains("MustHold=\"1\""), xml.constData());
    QVERIFY(k->setMustHold(hazer, false));
    QVERIFY(!k->mustHold(hazer));
    QXmlStreamReader r(xml);
    QVERIFY(r.readNextStartElement());
    k->loadXML(r);
    k->rebuild();
    QVERIFY(k->mustHold(hazer));
    QCOMPARE(k->spottersOf(hazer), QList<quint32>({ K::kBoardOperator }));
    // A Burst is always held: set or not, it stays the Burst it was.
    QVERIFY(k->setMustHold(jet, true));
    QVERIFY(k->isBurstHazard(jet) && !k->mustHold(jet) && k->needsHold(jet));
    // Changing it lets go of everything that was armed.
    k->armHazards();
    QVERIFY(k->armedFor(hazer));
    QVERIFY(k->setMustHold(hazer, false));
    QVERIFY(!k->armedFor(hazer));
}

void HazardArming_Test::rehearsalHasAListOfItsOwn()
{
    K *k = m_doc->outputRuleKeeper();
    using Mode = K::ShowMode;
    const quint32 hazer = named("Hazer")->id();
    const quint32 a = k->addSpotter(QStringLiteral("SP1"));
    const quint32 b = k->addSpotter(QStringLiteral("SP2"));
    QVERIFY(k->setSpottersOf(hazer, { a, b }));
    QVERIFY(k->setRehearsalSpottersOf(hazer, { a }));
    // Design: Operate's, as the show is planned.
    QCOMPARE(k->spottersNow(hazer), QList<quint32>({ a, b }));
    QCOMPARE(k->spottersOf(hazer), QList<quint32>({ a, b }));
    QCOMPARE(k->hazardsOf(b), QList<quint32>({ hazer }));
    auto next = [&]() {
        k->renewSpotterArm(a);
        k->renewSpotterArm(b);
        go();
        k->renewSpotterArm(a);
        k->renewSpotterArm(b);
        waitForCheck();
        k->renewSpotterArm(a);
        k->renewSpotterArm(b);
        tick(1);
    };
    m_doc->setRehearsalMode(true);
    QCOMPARE(k->showMode(), Mode::Rehearsal);
    QCOMPARE(k->spottersNow(hazer), QList<quint32>({ a }));
    QCOMPARE(k->spottersOf(hazer), QList<quint32>({ a, b }));
    QVERIFY(k->hazardsOf(b).isEmpty());
    // One is enough here.
    next();
    QVERIFY(k->setSpotterArmed(a, true));
    QVERIFY(k->armedFor(hazer));
    next();
    QCOMPARE(at("Hazer"), 255);

    // Into Operate: off, nobody armed, and it takes both.
    m_doc->setRehearsalMode(false);
    m_doc->setMode(Doc::Operate);
    tick(1);
    QCOMPARE(k->showMode(), Mode::Operate);
    QCOMPARE(at("Hazer"), 0);
    QVERIFY(!k->isSpotterArmed(a));
    QVERIFY(k->setSpotterArmed(a, true));
    QVERIFY(!k->armedFor(hazer));
    next();
    QCOMPARE(at("Hazer"), 0);
    // Its cue up, skipped for want of the other one: fewer to clear it now never lights it.
    QVERIFY(k->hazardsSkipped().contains(hazer));
    m_doc->setRehearsalMode(true);
    tick(2);
    QCOMPARE(k->showMode(), Mode::Rehearsal);
    QCOMPARE(at("Hazer"), 0);
    QVERIFY(!k->isSpotterArmed(a));
    QVERIFY(k->setSpotterArmed(a, true));
    waitForCheck();
    k->renewSpotterArm(a);
    tick(2);
    QVERIFY(k->armedFor(hazer));
    QCOMPARE(at("Hazer"), 0);
    // The next GO that sets it does.
    for (int i = 0; i < 3 && at("Hazer") == 0; ++i)
    {
        next();
        tick(2);
    }
    QVERIFY(at("Hazer") > 0);

    // Nobody in Rehearsal: never fires there, and Operate's list is as it was.
    QVERIFY(k->setRehearsalSpottersOf(hazer, {}));
    tick(1);
    QCOMPARE(at("Hazer"), 0);
    QVERIFY(k->hasNoSpotter(hazer));
    QVERIFY(k->setSpotterArmed(a, true) && k->setSpotterArmed(b, true));
    QVERIFY(!k->armedFor(hazer));
    m_doc->setRehearsalMode(false);
    m_doc->setMode(Doc::Operate);
    QVERIFY(!k->hasNoSpotter(hazer));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aCutShowsHazardsNeverFireOnTheBoardAlone()
{
    K *k = m_doc->outputRuleKeeper();
    // The jet needs a spotter as well; the hazer is the Board operator's.
    const quint32 hazer = named("Hazer")->id(), jet = named("CO2 jet")->id();
    const quint32 a = k->addSpotter(QStringLiteral("SP1"));
    QVERIFY(k->setSpottersOf(jet, { K::kBoardOperator, a }));
    QByteArray xml;
    {
        QXmlStreamWriter w(&xml);
        m_doc->saveXML(&w);
    }
    const auto nobodyOn = [k](quint32 id) { return k->hasNoSpotter(id); };
    const auto open = [this](const QByteArray &show, bool whole) {
        m_doc->clearContents();
        QXmlStreamReader r(show);
        QVERIFY(r.readNextStartElement());
        QCOMPARE(m_doc->loadXML(r), whole);
        m_doc->outputRuleKeeper()->rebuild();
    };
    /* A cue list built (again) in it, the hazer out and then full. In
       Operate, armed by the Board operator: what comes out at the second. */
    int out = -1;
    const auto armAndPlay = [&]() {
        out = -1;
        ShowTreeController *st = m_doc->showTree();
        const quint32 list = st->addCueList(st->addProduction(QStringLiteral("Again")), QStringLiteral("Main"));
        for (const char *level : { "Out", "Full" })
        {
            const quint32 cue = st->addCue(list, int(st->cueList(list)->cues.size()) - 1, QLatin1String(level));
            for (const QLCPalette *p : m_doc->palettes())
                for (const FixtureGroup *g : m_doc->fixtureGroups())
                    if (p->name() == QLatin1String(level) && g->name() == QLatin1String("Hazer"))
                    {
                        ShowTree::Target target;
                        target.groups << g->id();
                        QVERIFY(st->setTargetLook(cue, target, st->lookForPalette(p->id())));
                    }
        }
        m_chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(list)->chaser));
        QVERIFY(m_chaser != nullptr);
        m_doc->controlMap()->setRunTabList(list);
        k->rebuild();
        m_doc->setMode(Doc::Operate);
        k->armHazards();
        go();
        waitForCheck();
        go();
        waitForCheck();
        out = at("Hazer");
        QVERIFY(!k->armedFor(jet));
        m_chaser->stop(FunctionParent::master());
        tick(3);
        m_doc->setMode(Doc::Design);
    };
    const qsizetype settings = xml.indexOf("<OutputRuleSettings"), tree = xml.indexOf("<ShowTree");
    QVERIFY(settings > 0 && tree > settings);

    open(xml, true);
    QVERIFY(!k->spottersLost() && k->spottersLostText().isEmpty());
    QCOMPARE(k->spottersOf(jet), QList<quint32>({ K::kBoardOperator, a }));
    QCOMPARE(k->spottersOf(hazer), QList<quint32>({ K::kBoardOperator }));
    armAndPlay();
    QCOMPARE(out, 255);

    // Cut before them, and in the middle of them: nobody clears either one.
    for (qsizetype cut : { settings - 3, xml.indexOf("<Hazard ", settings) + 12 })
    {
        open(xml.left(cut), false);
        armAndPlay();
        QCOMPARE(out, 0);
        QVERIFY(nobodyOn(hazer) && nobodyOn(jet));
        QVERIFY(k->spottersLost());
        QVERIFY(!k->spottersLostText().isEmpty());
        QVERIFY(m_doc->errorLog().contains(k->spottersLostText().toHtmlEscaped()));

        // Given its spotters again, it fires as it did; another venue's rig coming in leaves it so.
        open(xml.left(cut), false);
        QVERIFY(k->setSpottersOf(hazer, { K::kBoardOperator }));
        k->spottersNotRead();
        QVERIFY(!nobodyOn(hazer) && nobodyOn(jet));
        armAndPlay();
        QCOMPARE(out, 255);
    }

    // Cut after them: they were read, and stand.
    open(xml.left(tree + 14), false);
    QVERIFY(!k->spottersLost());
    QCOMPARE(k->spottersOf(hazer), QList<quint32>({ K::kBoardOperator }));
    QCOMPARE(k->spottersOf(jet), QList<quint32>({ K::kBoardOperator, a }));
    // And the next show, whole, has none of it.
    open(xml, true);
    QVERIFY(!k->spottersLost() && !nobodyOn(hazer));
}

void HazardArming_Test::theRehearsalListIsSavedOnlyWhenItDiffers()
{
    K *k = m_doc->outputRuleKeeper();
    using Mode = K::ShowMode;
    const quint32 hazer = named("Hazer")->id(), jet = named("CO2 jet")->id();
    const quint32 a = k->addSpotter(QStringLiteral("SP1"));
    const quint32 b = k->addSpotter(QStringLiteral("SP2"));
    auto saved = [&]() {
        QByteArray xml;
        QXmlStreamWriter w(&xml);
        k->saveXML(&w);
        return xml;
    };
    auto load = [&](const QByteArray &xml) {
        QXmlStreamReader r(xml);
        QVERIFY(r.readNextStartElement());
        k->loadXML(r);
        k->rebuild();
    };
    QVERIFY(k->setSpottersOf(hazer, { a, b }));
    // The same people, in another order: no list of its own.
    QVERIFY(k->setRehearsalSpottersOf(hazer, { b, a }));
    QVERIFY(k->spotterPlan().rehearsalLists.isEmpty());
    QVERIFY(!saved().contains("RehearsalSpotters"));
    // The Board operator alone there, kept; and one with nobody, on the default list.
    QVERIFY(k->setRehearsalSpottersOf(hazer, { K::kBoardOperator }));
    QVERIFY(k->setRehearsalSpottersOf(jet, {}));
    const QByteArray xml = saved();
    QVERIFY2(xml.contains("Spotters=\"1,2\" RehearsalSpotters=\"0\""), xml.constData());
    QVERIFY2(xml.contains("RehearsalSpotters=\"\""), xml.constData());
    QVERIFY(k->clearRehearsalSpottersOf(hazer) && k->clearRehearsalSpottersOf(jet));
    QVERIFY(k->spotterPlan().rehearsalLists.isEmpty());
    load(xml);
    QCOMPARE(k->spotterPlan().listIn(hazer, Mode::Rehearsal), QList<quint32>({ K::kBoardOperator }));
    QCOMPARE(k->spottersOf(hazer), QList<quint32>({ a, b }));
    QVERIFY(k->spotterPlan().listIn(jet, Mode::Rehearsal).isEmpty());
    QCOMPARE(k->spottersOf(jet), QList<quint32>({ K::kBoardOperator }));
    // A spotter removed goes from both.
    QVERIFY(k->setRehearsalSpottersOf(hazer, { a }));
    QVERIFY(k->removeSpotter(a));
    QCOMPARE(k->spottersOf(hazer), QList<quint32>({ b }));
    QVERIFY(k->spotterPlan().listIn(hazer, Mode::Rehearsal).isEmpty());
}

void HazardArming_Test::showReviewSaysWhatIsOddAboutAMode()
{
    K *k = m_doc->outputRuleKeeper();
    using Mode = K::ShowMode;
    const quint32 hazer = named("Hazer")->id(), jet = named("CO2 jet")->id();
    const quint32 a = k->addSpotter(QStringLiteral("SP1"));
    auto found = [&](const QString &words) {
        ShowReview::Options o;
        o.checks = QStringList() << QStringLiteral("FIX-22");
        o.record = false;
        for (const ReviewFinding &f : m_doc->showReview()->run(o).findings)
            if (f.message.contains(words))
                return int(f.severity);
        return -1;
    };
    const QString dry = QStringLiteral("DRY RUN in Operate on Hazer"),
                  nobody = QStringLiteral("NO SPOTTER in Rehearsal on Hazer"),
                  real = QStringLiteral("FIRES FOR REAL in Rehearsal: CO2 jet");
    for (const QString &w : { dry, nobody, real, QStringLiteral("Fewer people") })
        QCOMPARE(found(w), -1);
    k->setStartsAs(hazer, Mode::Operate, K::Firing::Dry);
    QCOMPARE(found(dry), int(ReviewFinding::Blocker));
    k->setStartsAs(hazer, Mode::Operate, K::Firing::Live);
    QCOMPARE(found(dry), -1);
    k->setStartsAs(jet, Mode::Rehearsal, K::Firing::Live);
    QCOMPARE(found(real), int(ReviewFinding::Warning));
    QVERIFY(k->setSpottersOf(hazer, { K::kBoardOperator, a }));
    QVERIFY(k->setRehearsalSpottersOf(hazer, { K::kBoardOperator }));
    QCOMPARE(found(QStringLiteral("than in Operate: Hazer (%1)").arg(K::boardOperatorName())),
             int(ReviewFinding::Warning));
    QVERIFY(k->setRehearsalSpottersOf(hazer, {}));
    QCOMPARE(found(nobody), int(ReviewFinding::Blocker));
    QVERIFY(k->clearRehearsalSpottersOf(hazer));
    QCOMPARE(found(nobody), -1);
}

void HazardArming_Test::aRunningHazardArmedByAPhoneSpotter()
{
    K *k = m_doc->outputRuleKeeper();
    const quint32 hazer = named("Hazer")->id();
    const quint32 lso = k->addSpotter(QStringLiteral("LSO"));
    QVERIFY(lso != K::kNoSpotter);
    // His words (Q411): a spotter can be the board or someone on a phone.
    QVERIFY(k->setSpottersOf(hazer, { lso }));
    QVERIFY(k->hazardsOf(lso).contains(hazer));
    m_doc->setMode(Doc::Operate);
    // The desk's Hazard arm is the Board operator's, not on the hazer's list.
    k->armHazards();
    QVERIFY(!k->armedFor(hazer));
    go();
    waitForCheck();
    go();                                   // the blast: the hazer to full
    waitForCheck();
    QCOMPARE(at("Hazer"), 0);
    QVERIFY2(k->hazardSkippedText().contains(QStringLiteral("Hazer skipped — LSO not armed")),
             qPrintable(k->hazardSkippedText()));
    // The LSO arms from their phone: nothing until the next cue that sets it.
    QVERIFY(k->setSpotterArmed(lso, true));
    QVERIFY(k->isSpotterArmed(lso));
    QVERIFY(k->armedFor(hazer));
    tick(3);
    QCOMPARE(at("Hazer"), 0);
    // Armed, and it missed this cue: the console says both, never "not armed".
    QVERIFY2(k->hazardChipText().contains(QStringLiteral("Hazards: ARMED")), qPrintable(k->hazardChipText()));
    QVERIFY2(k->hazardSkippedText().contains(QStringLiteral("Hazer missed this cue (armed late)")),
             qPrintable(k->hazardSkippedText()));
    QVERIFY(k->hazardsOutNow().isEmpty());
    k->renewSpotterArm(lso);
    go();                                   // "After": the hazer tracks on
    k->renewSpotterArm(lso);
    waitForCheck();
    k->renewSpotterArm(lso);
    tick(1);
    QCOMPARE(at("Hazer"), 255);
    // On: ACTIVE, by name, however narrow the footer.
    QCOMPARE(k->hazardsOutNow(), QStringList({ QStringLiteral("Hazer") }));
    for (const QString &t : k->hazardChipVariants())
        QVERIFY2(t.contains(QStringLiteral("ACTIVE")), qPrintable(t));
    QCOMPARE(SpotterStatus::of(k, lso), SpotterStatus::Firing);
    k->renewSpotterArm(lso);
    // Heartbeats keep it.
    for (int i = 0; i < 4; ++i)
    {
        QThread::msleep(K::kSpotterLeaseMs / 3);
        k->renewSpotterArm(lso);
        tick(1);
    }
    QCOMPARE(at("Hazer"), 255);
    /* The phone goes quiet, the main thread busy: the output's own thread
       closes it once the lease runs out. */
    QThread::msleep(K::kSpotterLeaseMs + 150);
    tick(1);
    QCOMPARE(at("Hazer"), 0);
    // The main thread's own check disarms it, said in the log.
    QTRY_VERIFY(!k->isSpotterArmed(lso));
    QVERIFY2(k->hazardLog().join(QLatin1Char('\n')).contains(QStringLiteral("The LSO phone lost")),
             qPrintable(k->hazardLog().join(QLatin1Char('\n'))));
    // Armed again: still off until a cue sets it ("Low haze": 50).
    QVERIFY(k->setSpotterArmed(lso, true));
    tick(3);
    QCOMPARE(at("Hazer"), 0);
    go();
    k->renewSpotterArm(lso);
    waitForCheck();
    k->renewSpotterArm(lso);
    tick(3);
    QCOMPARE(at("Hazer"), 50);
    // DISARM from the phone: off at once.
    QVERIFY(k->setSpotterArmed(lso, false));
    tick(1);
    QCOMPARE(at("Hazer"), 0);
    m_doc->setMode(Doc::Design);
    // The Board operator and the LSO on its list: both arms, each its own.
    QVERIFY(k->setSpottersOf(hazer, { K::kBoardOperator, lso }));
    QVERIFY(k->setSpotterArmed(lso, true));
    QVERIFY(!k->armedFor(hazer));
    k->armHazards();
    QVERIFY(k->armedFor(hazer));
    QVERIFY(k->setSpotterArmed(lso, false));
    QVERIFY(!k->armedFor(hazer));
}

void HazardArming_Test::armedOnlyOnceEverySpotterHasArmed()
{
    K *k = m_doc->outputRuleKeeper();
    m_doc->setMode(Doc::Operate);           // in Design the chip says SAFE
    const quint32 hazer = named("Hazer")->id();
    const quint32 one = k->addSpotter(QStringLiteral("Spotter 1"));
    const quint32 two = k->addSpotter(QStringLiteral("Spotter 2"));
    QVERIFY(k->setSpottersOf(hazer, { one, two }));
    m_doc->setMode(Doc::Operate);       // Design says SAFE (Design) whatever is armed
    QCOMPARE(k->armingText(hazer), QStringLiteral("waiting for Spotter 1 and Spotter 2"));
    QVERIFY(!k->anyHazardArmed());
    QCOMPARE(k->hazardChipText(), QStringLiteral("Hazards: SAFE"));
    // One of two: the hazer stays dark, so nothing says ARMED (it did, 2026-12-23).
    QVERIFY(k->setSpotterArmed(one, true));
    QVERIFY(k->hazardsArmed() && !k->armedFor(hazer));
    QVERIFY(!k->anyHazardArmed());
    QVERIFY(k->hazardState() != K::HazardsArmed);
    QCOMPARE(k->armingText(hazer), QStringLiteral("Spotter 1 armed, waiting for Spotter 2"));
    QCOMPARE(k->hazardChipText(), QStringLiteral("Hazards: waiting for Spotter 2"));
    // Both.
    QVERIFY(k->setSpotterArmed(two, true));
    QVERIFY(k->anyHazardArmed());
    QCOMPARE(k->hazardState(), K::HazardsArmed);
    QVERIFY(k->armingText(hazer).isEmpty());
    QCOMPARE(k->hazardChipText(), QStringLiteral("Hazards: ARMED"));
    // One lets go: disarmed again.
    QVERIFY(k->setSpotterArmed(one, false));
    QCOMPARE(k->armingText(hazer), QStringLiteral("Spotter 2 armed, waiting for Spotter 1"));
    QVERIFY(k->hazardState() != K::HazardsArmed);
    // Nobody on its list.
    QVERIFY(k->setSpottersOf(hazer, {}));
    QCOMPARE(k->armingText(hazer), QStringLiteral("no spotter, so it never fires"));
}

/*****************************************************************************
 * Hazard workflow H4 (board Q413/Q414): the spotter status, read from the keeper
 *****************************************************************************/

void HazardArming_Test::spotterStatusFollowsTheKeeper()
{
    using S = SpotterStatus;
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    const QString sl = QStringLiteral("SL pyro");
    QVERIFY(k->setSpotterOf(jet, sl));
    const quint32 id = k->spotterId(sl);
    QVERIFY(id != K::kNoSpotter);
    bool needed = true;
    // No phone has said it is there: NO PHONE, and nothing is asking for them.
    QCOMPARE(S::of(k, id, &needed), S::NoPhone);
    QVERIFY(!needed);
    QSignalSpy changed(k, &K::hazardsChanged);
    k->setSpotterPhones({ id });
    QVERIFY(k->spotterPhoneHere(id));
    QVERIFY(changed.count() >= 1);
    changed.clear();
    k->setSpotterPhones({ id });            // no change: nothing said
    QCOMPARE(changed.count(), 0);
    QCOMPARE(S::of(k, id), S::Safe);
    m_doc->setMode(Doc::Operate);
    go();                                   // the preset: the blast is called
    waitForCheck();
    QCOMPARE(k->hazardHoldCallFor(jet, id), K::CallStandby);
    QCOMPARE(S::of(k, id), S::Standby);
    // The phone lapses with the call out: NO PHONE, and it is needed.
    k->setSpotterPhones({});
    QCOMPARE(S::of(k, id, &needed), S::NoPhone);
    QVERIFY(needed);
    k->setSpotterPhones({ id });
    QCOMPARE(S::of(k, id), S::Standby);
    // Held after the call: READY.
    QVERIFY(k->setSpotterHold(sl, true));
    QCOMPARE(S::of(k, id), S::Ready);
    go();                                   // the blast
    k->renewSpotterLease(sl);
    waitForCheck();
    k->renewSpotterLease(sl);
    tick(1);
    QCOMPARE(at("CO2 jet"), 255);
    QCOMPARE(S::of(k, id), S::Firing);
    // Let go mid-cue: cut.
    QVERIFY(k->setSpotterHold(sl, false));
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    QCOMPARE(S::of(k, id), S::Cut);
    // Nothing the status reads is changed by reading it.
    QVERIFY(!k->spotterHeld(sl));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::spotterStatusRefusedAndArmed()
{
    using S = SpotterStatus;
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    const quint32 hazer = named("Hazer")->id();
    const QString sl = QStringLiteral("SL pyro");
    QVERIFY(k->setSpotterOf(jet, sl));
    const quint32 id = k->spotterId(sl);
    const quint32 lso = k->addSpotter(QStringLiteral("LSO"));
    QVERIFY(k->setSpottersOf(hazer, { lso }));
    k->setSpotterPhones({ id, lso });
    m_doc->setMode(Doc::Operate);
    // Held before the call: REFUSED, until they let go.
    QVERIFY(k->setSpotterHold(sl, true));
    k->renewSpotterLease(sl);
    go();
    k->renewSpotterLease(sl);
    waitForCheck();
    k->renewSpotterLease(sl);
    QCOMPARE(k->hazardHoldCallFor(jet, id), K::CallRefused);
    QCOMPARE(S::of(k, id), S::Refused);
    QVERIFY(k->setSpotterHold(sl, false));
    QCOMPARE(S::of(k, id), S::Standby);
    // The LSO: SAFE until they arm, then ARMED.
    QCOMPARE(S::of(k, lso), S::Safe);
    QVERIFY(k->setSpotterArmed(lso, true));
    QCOMPARE(S::of(k, lso), S::Armed);
    QVERIFY(k->setSpotterArmed(lso, false));
    QCOMPARE(S::of(k, lso), S::Safe);
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::spotterStatusIsOnlyRead()
{
    using S = SpotterStatus;
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    const QString sl = QStringLiteral("SL pyro");
    QVERIFY(k->setSpotterOf(jet, sl));
    const quint32 id = k->spotterId(sl);
    k->setSpotterPhones({ id });
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    // Asking for the state any number of times holds, arms and fires nothing.
    for (int i = 0; i < 20; ++i)
        QCOMPARE(S::of(k, id), S::Standby);
    QVERIFY(!k->spotterHeld(sl));
    QVERIFY(!k->isSpotterArmed(id));
    QVERIFY(!k->hazardsArmed());
    QVERIFY(!k->hazardLive(jet));
    QCOMPARE(k->hazardHoldCallFor(jet, id), K::CallStandby);
    // Another show cleared: no keeper, no phone: NO PHONE, never a crash.
    QCOMPARE(S::of(nullptr, id), S::NoPhone);
    // A spotter that is not in the show is never anyone's lamp.
    QCOMPARE(S::of(k, 0x7ffffff0), S::NoPhone);
    m_doc->setMode(Doc::Design);
}

namespace
{
const QString kMini = QStringLiteral("Akai APC Mini mk2");
const quint32 kMiniUniverse = 2;

QString miniFile()
{
    return QStringLiteral(QLC_TEST_RESOURCE_ROOT) + QStringLiteral("inputprofiles/Akai-APCMini-mk2.qxi");
}

void settleLamps()
{
    for (int i = 0; i < 3; ++i)
    {
        QCoreApplication::sendPostedEvents();
        QCoreApplication::processEvents();
    }
}
}

void HazardArming_Test::theStatusPadsShowTheirState()
{
    using S = SpotterStatus;
    K *k = m_doc->outputRuleKeeper();
    ControlMap *cm = m_doc->controlMap();
    const quint32 jet = named("CO2 jet")->id();
    const QString sl = QStringLiteral("SL pyro");
    QVERIFY(k->setSpotterOf(jet, sl));
    const quint32 slId = k->spotterId(sl);
    const quint32 by = k->addSpotter(QStringLiteral("Bystander"));
    SimMidiDevice mini(m_doc, m_stub, QStringLiteral("APC mini mk2 Control"), kMiniUniverse, kMini, miniFile());
    mini.setFeedbackLineChannel(0);
    QVERIFY2(mini.plug(), qPrintable(mini.lastError()));
    QString text;
    QList<ControlMap::Binding> placed;
    QVERIFY2(cm->putSpottersOn(kMiniUniverse, &text, &placed), qPrintable(text));
    QCOMPARE(placed.size(), 2);
    const quint32 pad = placed.at(0).channel;       // SL pyro
    const quint32 bystander = placed.at(1).channel;
    QCOMPARE(placed.at(0).target, ControlMap::spotterStatus(slId));
    QCOMPARE(placed.at(1).target, ControlMap::spotterStatus(by));

    /* What the pad was sent last: the board's own pattern channel and the
       palette colour, as SpotterStatus says for that state. */
    auto expectPad = [&](quint32 ch, S::State st, bool urgent = false, int tick = 0) {
        settleLamps();
        const S::PadLamp want = S::padLamp(S::look(st, urgent), S::ApcRgb, tick);
        const QByteArray m = mini.lastMidi(ch);
        QVERIFY2(m.size() == 3, qPrintable(S::word(st) + ": nothing sent to the pad"));
        QCOMPARE(int(uchar(m.at(0)) & 0x0f), want.midiChannel);
        QCOMPARE(int(uchar(m.at(2))), int(want.value) / 2);
    };
    // Design: nobody has a phone here yet.
    expectPad(pad, S::NoPhone);
    expectPad(bystander, S::NoPhone);
    k->setSpotterPhones({ slId, by });
    expectPad(pad, S::Safe);
    expectPad(bystander, S::Safe);
    // Operate works too, and the pad follows the call.
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    expectPad(pad, S::Standby);
    expectPad(bystander, S::Safe);
    // The phone drops with the call out: it flashes, and it is the pad that needs a hand.
    k->setSpotterPhones({ by });
    expectPad(pad, S::NoPhone, true);
    k->setSpotterPhones({ slId, by });
    expectPad(pad, S::Standby);
    // Pressing the pad names the spotter and changes no hazard.
    QSignalSpy fired(cm, &ControlMap::fired);
    QVERIFY(mini.noteOn(1, int(pad) - 128, 127));
    QVERIFY(mini.noteOff(1, int(pad) - 128));
    settleLamps();
    QVERIFY2(fired.count() >= 1, "a press names the spotter");
    QCOMPARE(fired.last().at(0).toString(), QStringLiteral("SL pyro: STANDBY"));
    QVERIFY(!k->spotterHeld(sl));
    QCOMPARE(k->hazardHoldCallFor(jet, slId), K::CallStandby);
    QVERIFY(!k->hazardsArmed());
    QVERIFY(!k->hazardLive(jet));
    // Held after the call: READY; the blast: ACTIVE; let go mid-cue: CUT.
    QVERIFY(k->setSpotterHold(sl, true));
    expectPad(pad, S::Ready);
    // A press on the pad while READY changes nothing: still held, still ready.
    k->renewSpotterLease(sl);
    QVERIFY(mini.noteOn(1, int(pad) - 128, 127));
    QVERIFY(mini.noteOff(1, int(pad) - 128));
    settleLamps();
    k->renewSpotterLease(sl);
    QVERIFY(k->spotterHeld(sl));
    QCOMPARE(k->hazardHoldCallFor(jet, slId), K::CallReady);
    QCOMPARE(S::of(k, slId), S::Ready);
    go();
    k->renewSpotterLease(sl);
    waitForCheck();
    k->renewSpotterLease(sl);
    tick(1);
    QCOMPARE(at("CO2 jet"), 255);
    expectPad(pad, S::Firing);
    // A press while ACTIVE never cuts it.
    k->renewSpotterLease(sl);
    QVERIFY(mini.noteOn(1, int(pad) - 128, 127));
    QVERIFY(mini.noteOff(1, int(pad) - 128));
    settleLamps();
    k->renewSpotterLease(sl);
    tick(1);
    QVERIFY(k->spotterHeld(sl));
    QCOMPARE(at("CO2 jet"), 255);
    QCOMPARE(S::of(k, slId), S::Firing);
    QVERIFY(k->setSpotterHold(sl, false));
    tick(1);
    expectPad(pad, S::Cut);
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aRefusedPadAlternatesAndAnArmedOneBlinks()
{
    using S = SpotterStatus;
    K *k = m_doc->outputRuleKeeper();
    ControlMap *cm = m_doc->controlMap();
    const quint32 jet = named("CO2 jet")->id();
    const quint32 hazer = named("Hazer")->id();
    const QString sl = QStringLiteral("SL pyro");
    QVERIFY(k->setSpotterOf(jet, sl));
    const quint32 slId = k->spotterId(sl);
    const quint32 lso = k->addSpotter(QStringLiteral("LSO"));
    QVERIFY(k->setSpottersOf(hazer, { lso }));
    SimMidiDevice mini(m_doc, m_stub, QStringLiteral("APC mini mk2 Control"), kMiniUniverse, kMini, miniFile());
    mini.setFeedbackLineChannel(0);
    QVERIFY2(mini.plug(), qPrintable(mini.lastError()));
    QString text;
    QList<ControlMap::Binding> placed;
    QVERIFY2(cm->putSpottersOn(kMiniUniverse, &text, &placed), qPrintable(text));
    const quint32 slPad = placed.at(0).channel, lsoPad = placed.at(1).channel;
    k->setSpotterPhones({ slId, lso });
    m_doc->setMode(Doc::Operate);
    // Held before the call: REFUSED, red and white by turns (the console steps it).
    QVERIFY(k->setSpotterHold(sl, true));
    k->renewSpotterLease(sl);
    go();
    k->renewSpotterLease(sl);
    waitForCheck();
    k->renewSpotterLease(sl);
    QCOMPARE(S::of(k, slId), S::Refused);
    settleLamps();
    QSet<int> seen;
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < 1400 && seen.size() < 2)
    {
        k->renewSpotterLease(sl);
        QTest::qWait(60);
        const QByteArray m = mini.lastMidi(slPad);
        if (m.size() == 3)
            seen.insert(int(uchar(m.at(2))));
    }
    const S::Look refused = S::look(S::Refused);
    QVERIFY2(seen.contains(int(S::padLamp(refused, S::ApcRgb, 0).value) / 2)
                 && seen.contains(int(S::padLamp(refused, S::ApcRgb, 2).value) / 2),
             "the pad alternates its two colours");
    QVERIFY(k->setSpotterHold(sl, false));
    // An LSO armed: the board blinks it slowly itself, in green.
    settleLamps();
    QVERIFY(k->setSpotterArmed(lso, true));
    settleLamps();
    QCOMPARE(S::of(k, lso), S::Armed);
    const QByteArray armed = mini.lastMidi(lsoPad);
    QVERIFY(armed.size() == 3);
    const S::PadLamp want = S::padLamp(S::look(S::Armed), S::ApcRgb, 0);
    QCOMPARE(int(uchar(armed.at(0)) & 0x0f), want.midiChannel);
    QCOMPARE(int(uchar(armed.at(2))), int(want.value) / 2);
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::putTheSpottersOnTheBoard()
{
    K *k = m_doc->outputRuleKeeper();
    ControlMap *cm = m_doc->controlMap();
    QString text;
    SimMidiDevice mini(m_doc, m_stub, QStringLiteral("APC mini mk2 Control"), kMiniUniverse, kMini, miniFile());
    mini.setFeedbackLineChannel(0);
    QVERIFY2(mini.plug(), qPrintable(mini.lastError()));
    // No spotters: refused, and says where to add them.
    QVERIFY(!cm->putSpottersOn(kMiniUniverse, &text));
    QVERIFY2(text.contains(QStringLiteral("no spotters")), qPrintable(text));
    for (int i = 0; i < 4; ++i)
        QVERIFY(k->addSpotter(QStringLiteral("Spotter %1").arg(i + 1)) != K::kNoSpotter);
    // The board's free pads in reading order: the top row first.
    const QList<quint32> free = cm->freeStatusPads(kMiniUniverse);
    QCOMPARE(free.size(), 64);
    QList<ControlMap::Binding> placed;
    QVERIFY2(cm->putSpottersOn(kMiniUniverse, &text, &placed), qPrintable(text));
    QCOMPARE(placed.size(), 4);
    QVERIFY2(text.contains(QStringLiteral("Put 4 spotter")), qPrintable(text));
    for (int i = 0; i < 4; ++i)
    {
        QCOMPARE(placed.at(i).channel, free.at(i));
        QCOMPARE(placed.at(i).target, ControlMap::spotterStatus(k->spotterPeople().at(i).id));
        QVERIFY(cm->binding(ControlMap::spotterStatus(k->spotterPeople().at(i).id)) != nullptr);
    }
    QCOMPARE(cm->freeStatusPads(kMiniUniverse).size(), 60);
    // Again: all are there already, nothing more is placed.
    placed.clear();
    QVERIFY(cm->putSpottersOn(kMiniUniverse, &text, &placed));
    QVERIFY(placed.isEmpty());
    QVERIFY2(text.contains(QStringLiteral("already")), qPrintable(text));
    // Works in Operate.
    m_doc->setMode(Doc::Operate);
    cm->removeBinding(ControlMap::spotterStatus(k->spotterPeople().at(3).id));
    QVERIFY(cm->putSpottersOn(kMiniUniverse, &text, &placed));
    QCOMPARE(placed.size(), 1);
    m_doc->setMode(Doc::Design);
    // No room: every pad taken, so a new spotter is refused with the count, and nothing is half placed.
    const int before = cm->bindings().size();
    const QList<quint32> rest = cm->freeStatusPads(kMiniUniverse);
    for (quint32 ch : rest)
        cm->setBinding({ kMiniUniverse, ch, ControlMap::cue(0x1000 + ch), ControlMap::Toggle });
    QVERIFY(cm->freeStatusPads(kMiniUniverse).isEmpty());
    QVERIFY(k->addSpotter(QStringLiteral("One more")) != K::kNoSpotter);
    const int full = cm->bindings().size();
    QVERIFY(full > before);
    QVERIFY(!cm->putSpottersOn(kMiniUniverse, &text, &placed));
    QVERIFY2(text.contains(QStringLiteral("No room")), qPrintable(text));
    QCOMPARE(cm->bindings().size(), full);
    // A board with no colour pads is not offered it.
    QVERIFY(!cm->putSpottersOn(kBoardUniverse, &text));
    QVERIFY2(text.contains(QStringLiteral("no colour pads")), qPrintable(text));
}

void HazardArming_Test::aLaunchpadTakesItsSpottersToo()
{
    using S = SpotterStatus;
    K *k = m_doc->outputRuleKeeper();
    ControlMap *cm = m_doc->controlMap();
    const quint32 jet = named("CO2 jet")->id();
    QVERIFY(k->setSpotterOf(jet, QStringLiteral("SL pyro")));
    const quint32 sl = k->spotterId(QStringLiteral("SL pyro"));
    QVERIFY(k->addSpotter(QStringLiteral("LSO")) != K::kNoSpotter);
    // A board with no drawing (yet): its pads come from its input profile.
    const QString lp = QStringLiteral("Novation Launchpad MK2");
    SimMidiDevice pad(m_doc, m_stub, QStringLiteral("Launchpad MK2"), kMiniUniverse, lp,
                      QStringLiteral(QLC_TEST_RESOURCE_ROOT) + QStringLiteral("inputprofiles/Novation-LaunchpadMK2.qxi"));
    pad.setFeedbackLineChannel(0);
    QVERIFY2(pad.plug(), qPrintable(pad.lastError()));
    QCOMPARE(S::dialectFor(m_doc->inputOutputMap()->inputPatch(kMiniUniverse)->profileName()), S::LaunchpadRgb);
    QString text;
    QList<ControlMap::Binding> placed;
    QVERIFY2(cm->putSpottersOn(kMiniUniverse, &text, &placed), qPrintable(text));
    QCOMPARE(placed.size(), 2);
    k->setSpotterPhones({ sl });
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    settleLamps();
    // STANDBY pulses on the Launchpad's own pulse channel; the colour is the palette's amber.
    const S::PadLamp want = S::padLamp(S::look(S::Standby), S::LaunchpadRgb, 0);
    QCOMPARE(want.midiChannel, 2);
    const QByteArray m = pad.lastMidi(placed.at(0).channel);
    QVERIFY(m.size() == 3);
    QCOMPARE(int(uchar(m.at(0)) & 0x0f), 2);
    QCOMPARE(int(uchar(m.at(2))), int(want.value) / 2);
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::putTheSpottersSkipsTheHazardKeys()
{
    K *k = m_doc->outputRuleKeeper();
    ControlMap *cm = m_doc->controlMap();
    D *desk = m_doc->deskRecord();
    QVERIFY(k->addSpotter(QStringLiteral("SL pyro")) != K::kNoSpotter);
    QVERIFY(k->addSpotter(QStringLiteral("LSO")) != K::kNoSpotter);
    SimMidiDevice mini(m_doc, m_stub, QStringLiteral("APC mini mk2 Control"), kMiniUniverse, kMini, miniFile());
    mini.setFeedbackLineChannel(0);
    QVERIFY2(mini.plug(), qPrintable(mini.lastError()));
    const QList<quint32> before = cm->freeStatusPads(kMiniUniverse);
    QVERIFY(before.size() >= 4);
    const quint32 killPad = before.at(0), holdPad = before.at(1), pagePad = before.at(2);
    auto bind = [&](D::Role role, quint32 ch) {
        D::Binding b;
        b.identity = desk->identityOfUniverse(kMiniUniverse);
        b.device = QStringLiteral("APC mini mk2 Control");
        b.plugin = m_stub->name();
        b.channel = ch;
        b.control = QStringLiteral("#%1").arg(ch);
        return desk->setBinding(role, b);
    };
    QVERIFY(bind(D::HazardKill, killPad));
    QVERIFY(bind(D::HazardHold, holdPad));
    QVERIFY(cm->surfacePages()->setStepKey(kMiniUniverse, 1, pagePad));
    const QList<quint32> free = cm->freeStatusPads(kMiniUniverse);
    for (quint32 taken : { killPad, holdPad, pagePad, cm->shiftChannelOf(kMiniUniverse) })
        QVERIFY2(!free.contains(taken), qPrintable(QString::number(taken)));
    QList<ControlMap::Binding> placed;
    QString text;
    QVERIFY2(cm->putSpottersOn(kMiniUniverse, &text, &placed), qPrintable(text));
    QCOMPARE(placed.size(), 2);
    for (const ControlMap::Binding &b : placed)
        QVERIFY2(b.channel != killPad && b.channel != holdPad && b.channel != pagePad, qPrintable(text));
    // A status job is refused, with the reason, on the key of the Hazard hold or kill.
    QVERIFY2(cm->statusJobRefusal(kMiniUniverse, killPad).contains(QStringLiteral("Hazard")),
             qPrintable(cm->statusJobRefusal(kMiniUniverse, killPad)));
    QVERIFY(cm->statusJobRefusal(kMiniUniverse, holdPad).contains(QStringLiteral("Hazard")));
    // The desk's roles are as they were.
    QCOMPARE(desk->binding(D::HazardKill).channel, killPad);
    QCOMPARE(desk->binding(D::HazardHold).channel, holdPad);
}

void HazardArming_Test::presenceNeverRenewsALease()
{
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    const QString sl = QStringLiteral("SL pyro");
    QVERIFY(k->setSpotterOf(jet, sl));
    const quint32 id = k->spotterId(sl);
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(k->setSpotterHold(sl, true));
    // The phone is "there" every moment but never beats the hold: the hold still lapses.
    QTRY_VERIFY_WITH_TIMEOUT([&]() {
        k->setSpotterPhones({ id });
        return !k->spotterHeld(sl);
    }(), 6000);
    QVERIFY(k->spotterPhoneHere(id));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::thePhoneLapsesInTheKeeperItself()
{
    K *k = m_doc->outputRuleKeeper();
    const quint32 id = k->addSpotter(QStringLiteral("SL pyro"));
    k->setPhoneLapseMs(150);
    QSignalSpy changed(k, &K::hazardsChanged);
    k->setSpotterPhones({ id });
    QVERIFY(k->spotterPhoneHere(id));
    changed.clear();
    // Nobody says it again (a publisher that is gone): it lapses, and the lamps are told.
    QTRY_VERIFY(!k->spotterPhoneHere(id));
    QTRY_VERIFY(changed.count() >= 1);
    QCOMPARE(SpotterStatus::of(k, id), SpotterStatus::NoPhone);
    // The same set said again after it lapsed: the phone is back, and the lamps are told.
    changed.clear();
    k->setSpotterPhones({ id });
    QVERIFY(changed.count() >= 1);
    QVERIFY(k->spotterPhoneHere(id));
    QCOMPARE(SpotterStatus::of(k, id), SpotterStatus::Safe);
}

void HazardArming_Test::theStatusJobIsOnlyOnColourPads()
{
    K *k = m_doc->outputRuleKeeper();
    ControlMap *cm = m_doc->controlMap();
    QVERIFY(k->addSpotter(QStringLiteral("SL pyro")) != K::kNoSpotter);
    SimMidiDevice mini(m_doc, m_stub, QStringLiteral("APC mini mk2 Control"), kMiniUniverse, kMini, miniFile());
    mini.setFeedbackLineChannel(0);
    QVERIFY2(mini.plug(), qPrintable(mini.lastError()));
    const quint32 pad = cm->freeStatusPads(kMiniUniverse).first();
    QVERIFY(cm->statusJobRefusal(kMiniUniverse, pad).isEmpty());
    // The board's Shift key and a single-colour key are refused, with the reason.
    QVERIFY(cm->statusJobRefusal(kMiniUniverse, cm->shiftChannelOf(kMiniUniverse)).contains(QStringLiteral("Shift")));
    // The round LED keys (Track 1-8, a one-colour lamp) are not colour pads.
    QVERIFY(cm->statusJobRefusal(kMiniUniverse, 235).contains(QStringLiteral("colour pad")));
    // The PMJ's lamps have no colour table.
    QVERIFY(cm->statusJobRefusal(kBoardUniverse, 128).contains(QStringLiteral("colour pad")));
}

void HazardArming_Test::aHazardTypeResolvesBetweenUnitAndDefinition()
{
    K *k = m_doc->outputRuleKeeper();
    // A spark box nobody's words call a hazard: a light by its definition.
    Fixture *box = new Fixture(m_doc);
    box->setName(QStringLiteral("Glitter 1"));
    box->setAddress(40);
    giveType(box, QStringLiteral("Test"), QStringLiteral("Glitter Box"));
    QVERIFY(m_doc->addFixture(box));
    Fixture *box2 = new Fixture(m_doc);
    box2->setName(QStringLiteral("Glitter 2"));
    box2->setAddress(41);
    giveType(box2, QStringLiteral("Test"), QStringLiteral("Glitter Box"));
    QVERIFY(m_doc->addFixture(box2));
    k->rebuild();
    QCOMPARE(FixtureRest::behaviour(box), Fixture::LightBehaviour);
    QVERIFY(!k->hazards().contains(box->id()));
    const QString key = K::typeKeyOf(box);
    QVERIFY(!key.isEmpty());
    QCOMPARE(K::typeKeyOf(box2), key);
    // A generic dimmer says nothing of what it feeds: no type.
    QVERIFY(K::typeKeyOf(named("CO2 jet")).isEmpty());

    // Its row: every unit of the type a Burst, the definition's word beaten.
    K::HazardType row = K::newTypeFor(box);
    QCOMPARE(row.kind, int(Fixture::HazardBurstBehaviour));
    QCOMPARE(row.limitMs, 0u);
    QVERIFY(!row.needsLso);
    QVERIFY(k->setHazardTypes({ row }, k->hazardTypesGeneration()));
    QCOMPARE(FixtureRest::behaviour(box), Fixture::HazardBurstBehaviour);
    QCOMPARE(FixtureRest::behaviour(box2), Fixture::HazardBurstBehaviour);
    QCOMPARE(FixtureRest::defaultBehaviour(box), Fixture::HazardBurstBehaviour);
    QCOMPARE(FixtureRest::guessBehaviour(box), Fixture::LightBehaviour);
    QVERIFY(k->hazards().contains(box->id()) && k->hazards().contains(box2->id()));
    QVERIFY(k->isBurstHazard(box->id()));

    // The unit's own word wins over the row; Show Review says the row's.
    box2->setBehaviourSetting(Fixture::HazardRunningBehaviour);
    QCOMPARE(FixtureRest::behaviour(box2), Fixture::HazardRunningBehaviour);
    bool fix20 = false;
    for (const ReviewFinding &f : m_doc->showReview()->run().findings)
        if (f.check == QLatin1String("FIX-20") && f.targets.contains(QStringLiteral("fx:%1").arg(box2->id())))
            fix20 = f.message.contains(QStringLiteral("its old hazard type"));
    QVERIFY(fix20);
    box2->setBehaviourSetting(-1);
    QCOMPARE(FixtureRest::behaviour(box2), Fixture::HazardBurstBehaviour);

    // The row's kind beats what the definition and name suggest.
    Fixture *jet = new Fixture(m_doc);
    jet->setName(QStringLiteral("DS jet"));
    jet->setAddress(42);
    giveType(jet, QStringLiteral("Test"), QStringLiteral("CO2 Jet"));
    QVERIFY(m_doc->addFixture(jet));
    QCOMPARE(FixtureRest::behaviour(jet), Fixture::HazardBurstBehaviour);
    K::HazardType running = K::newTypeFor(jet);
    running.kind = Fixture::HazardRunningBehaviour;
    QVERIFY(k->setHazardTypes({ row, running }, k->hazardTypesGeneration()));
    QCOMPARE(FixtureRest::behaviour(jet), Fixture::HazardRunningBehaviour);

    // Refused, nothing changed: no hazard, out of range, generic, twice, stale.
    QString why;
    const quint64 gen = k->hazardTypesGeneration();
    K::HazardType bad = row;
    bad.kind = Fixture::LightBehaviour;
    QVERIFY(!k->setHazardTypes({ bad }, gen, &why));
    QVERIFY2(why.contains(QStringLiteral("no row")), qPrintable(why));
    bad = row;
    bad.limitMs = 50;
    QVERIFY(!k->setHazardTypes({ bad }, gen, &why));
    bad = row;
    bad.clearanceMm = -1.0;
    QVERIFY(!k->setHazardTypes({ bad }, gen, &why));
    bad.clearanceMm = std::nan("");
    QVERIFY(!k->setHazardTypes({ bad }, gen, &why));
    bad.clearanceMm = K::kTypeClearanceMaxMm * 2;
    QVERIFY(!k->setHazardTypes({ bad }, gen, &why));
    bad = row;
    bad.manufacturer = KXMLFixtureGeneric;
    QVERIFY(!k->setHazardTypes({ bad }, gen, &why));
    QVERIFY(!k->setHazardTypes({ row, row }, gen, &why));
    QVERIFY(!k->setHazardTypes({}, gen - 1, &why));
    QVERIFY2(why.contains(QStringLiteral("open it again")), qPrintable(why));
    QCOMPARE(k->hazardTypes().size(), 2);
    QCOMPARE(FixtureRest::behaviour(box), Fixture::HazardBurstBehaviour);

    /* The row taken away: its units stay hazards ("once a hazard, a
       hazard"), now each set by hand -- never back to a light quietly. */
    QVERIFY(k->setHazardTypes({ running }, k->hazardTypesGeneration()));
    QVERIFY(!k->hazardTypeOf(box));
    QCOMPARE(FixtureRest::behaviour(box), Fixture::HazardBurstBehaviour);
    QCOMPARE(FixtureRest::behaviour(box2), Fixture::HazardBurstBehaviour);
    QVERIFY(box->behaviourOverridden() && box2->behaviourOverridden());
    QVERIFY(k->hazards().contains(box->id()));
    QVERIFY(k->setHazardTypes({}, k->hazardTypesGeneration()));
    QVERIFY(k->hazardTypes().isEmpty());
}

void HazardArming_Test::aHazardTypeLimitOnlyShortensTheBurst()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    Fixture *jetFx = named("CO2 jet");
    const quint32 jet = jetFx->id();
    giveType(jetFx, QStringLiteral("Test"), QStringLiteral("CO2 Jet"));
    k->rebuild();
    QCOMPARE(FixtureRest::behaviour(jetFx), Fixture::HazardBurstBehaviour);
    ShowTreeController *st = m_doc->showTree();
    QCOMPARE(st->cueBurstLimit(m_c2), 10000u);              // the cue's default
    // The type's 0.4 s: sooner than the cue's 10 s.
    K::HazardType row = K::newTypeFor(jetFx);
    row.limitMs = 400;
    QVERIFY(k->setHazardTypes({ row }, k->hazardTypesGeneration()));
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    go();
    QCOMPARE(at("CO2 jet"), 255);
    QTest::qWait(1200);
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    QCOMPARE(k->hazardCutAtLimit(jet), 400u);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    for (Function *f : m_doc->functions())
        f->stop(FunctionParent::master());
    tick(3);
    m_doc->setMode(Doc::Design);

    // The type's 30 s never stretches the cue's 0.6 s.
    QVERIFY(st->setCuesBurstLimit({ m_c2 }, 600));
    m_chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(m_list)->chaser));
    row.limitMs = 30000;
    QVERIFY(k->setHazardTypes({ row }, k->hazardTypesGeneration()));
    // Lengthening the row loosens: the jet keeps its 0.4 s as its own (the one pin), until let go.
    QCOMPARE(k->unitKeep(jet).limitMs, 400u);
    QCOMPARE(k->effectiveLimitMs(jetFx), 400u);
    QVERIFY(k->clearUnitKeep(jet));
    QCOMPARE(k->effectiveLimitMs(jetFx), 30000u);
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    go();
    QCOMPARE(at("CO2 jet"), 255);
    QTest::qWait(1400);
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    QCOMPARE(k->hazardCutAtLimit(jet), 600u);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aHazardTypeNeedsItsLso()
{
    K *k = m_doc->outputRuleKeeper();
    Fixture *hazerFx = named("Hazer");
    const quint32 hazer = hazerFx->id();
    giveType(hazerFx, QStringLiteral("Test"), QStringLiteral("Beam 3B"), QLCFixtureDef::Laser,
             QLCPhysical::LaserClass3B);
    k->rebuild();
    // A 3B laser's new row is Running and needs its LSO (Q-HW6).
    K::HazardType row = K::newTypeFor(hazerFx);
    QCOMPARE(row.kind, int(Fixture::HazardRunningBehaviour));
    QVERIFY(row.needsLso);
    QVERIFY(k->setHazardTypes({ row }, k->hazardTypesGeneration()));
    QCOMPARE(k->spottersOf(hazer), QList<quint32>({ K::kBoardOperator }));
    QVERIFY(k->lacksLso(hazerFx));
    // Older builds would arm it from the desk alone: kept out.
    QVERIFY(k->olderBuildsMustNotOpen(hazerFx, { K::kBoardOperator }));
    QVERIFY(k->hazardsOlderBuildsCannotHonour().contains(QStringLiteral("Hazer")));
    // Show Review: an error, it never fires.
    bool nolso = false;
    for (const ReviewFinding &f : m_doc->showReview()->run().findings)
        nolso = nolso || (f.check == QLatin1String("FIX-22") && f.severity == ReviewFinding::Blocker
                          && f.message.contains(QStringLiteral("laser safety officer")));
    QVERIFY(nolso);

    // The Board operator's arm alone: never on.
    m_doc->setMode(Doc::Operate);
    k->armHazards();
    go();
    waitForCheck();
    go();                                   // the blast: the hazer to full
    waitForCheck();
    QCOMPARE(at("Hazer"), 0);
    QVERIFY(!k->armedFor(hazer));

    // The LSO on its list, both armed: on from the next cue that sets it.
    const quint32 lso = k->addSpotter(QStringLiteral("LSO"));
    QVERIFY(lso != K::kNoSpotter);
    QVERIFY(k->setSpottersOf(hazer, { K::kBoardOperator, lso }));
    QVERIFY(!k->lacksLso(hazerFx));
    k->armHazards();
    QVERIFY(k->setSpotterArmed(lso, true));
    QVERIFY(k->armedFor(hazer));
    go();                                   // "After": the hazer tracks on
    k->renewSpotterArm(lso);
    waitForCheck();
    k->renewSpotterArm(lso);
    tick(1);
    QCOMPARE(at("Hazer"), 255);
    QVERIFY(k->setSpotterArmed(lso, false));
    tick(2);
    QCOMPARE(at("Hazer"), 0);
    m_doc->setMode(Doc::Design);

    // Its list is the unit's: a row changed or taken away leaves it.
    row.kind = Fixture::HazardBurstBehaviour;
    QVERIFY(k->setHazardTypes({ row }, k->hazardTypesGeneration()));
    QCOMPARE(k->spottersOf(hazer), QList<quint32>({ K::kBoardOperator, lso }));
    QVERIFY(k->setHazardTypes({}, k->hazardTypesGeneration()));
    QCOMPARE(k->spottersOf(hazer), QList<quint32>({ K::kBoardOperator, lso }));
    QVERIFY(FixtureRest::isHazard(hazerFx));
}

void HazardArming_Test::hazardTypesAreSavedWithTheShow()
{
    K *k = m_doc->outputRuleKeeper();
    Fixture *jetFx = named("CO2 jet");
    giveType(jetFx, QStringLiteral("Test"), QStringLiteral("CO2 Jet"));
    Fixture *box = new Fixture(m_doc);
    box->setName(QStringLiteral("Glitter 1"));
    box->setAddress(40);
    giveType(box, QStringLiteral("Test"), QStringLiteral("Glitter Box"));
    QVERIFY(m_doc->addFixture(box));
    k->rebuild();

    // A row that says what the guess does (no LSO, no limit): older builds still open it.
    K::HazardType jetRow = K::newTypeFor(jetFx);
    QVERIFY(k->setHazardTypes({ jetRow }, k->hazardTypesGeneration()));
    QVERIFY(!k->typeKeepsOlderBuildsOut(jetFx));
    QVERIFY(k->hazardsOlderBuildsCannotHonour().isEmpty());

    /* 15 ft typed in feet is 4572 mm, kept so: shown as feet or metres, it
       is the same distance -- never 15 of another unit. */
    bool ok = false;
    const double mm = MeasurementUnits::parseLength(QStringLiteral("15'"), MeasurementUnits::Feet, &ok);
    QVERIFY(ok);
    QVERIFY(qAbs(mm - 4572.0) < 0.01);
    jetRow.clearanceMm = mm;
    jetRow.limitMs = 2500;
    jetRow.notes = QStringLiteral("Permit #12 & <PPE>");
    K::HazardType boxRow = K::newTypeFor(box);           // makes the glitter box a hazard
    boxRow.clearanceMm = 1000.0;
    QVERIFY(k->setHazardTypes({ jetRow, boxRow }, k->hazardTypesGeneration()));
    // The row makes it stricter here (a limit; a hazard a build before H3 takes for a light).
    QVERIFY(k->typeKeepsOlderBuildsOut(jetFx));
    QVERIFY(k->typeKeepsOlderBuildsOut(box));
    QVERIFY(k->hazardsOlderBuildsCannotHonour().contains(QStringLiteral("Glitter 1")));

    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    {
        QXmlStreamWriter w(&buf);
        k->saveXML(&w);
    }
    buf.close();
    const QByteArray xml = buf.data();
    QVERIFY2(xml.contains("ClearanceMm=\"4572.0\"") && xml.contains("LimitMs=\"2500\"")
             && xml.contains("Kind=\"Burst\""), xml.constData());

    // Read into another show: the same rows, the same distance in any units.
    auto readInto = [](Doc *doc, const QByteArray &text) {
        QXmlStreamReader r(text);
        if (!r.readNextStartElement())
            return false;
        doc->outputRuleKeeper()->loadXML(r);
        return true;
    };
    Doc *other = new Doc(this);
    auto dropOther = qScopeGuard([other]() { delete other; });
    QVERIFY(readInto(other, xml));
    const QList<K::HazardType> back = other->outputRuleKeeper()->hazardTypes();
    QCOMPARE(back.size(), 2);
    QVERIFY(back.at(0) == jetRow);
    QVERIFY(back.at(1) == boxRow);
    QCOMPARE(back.at(0).notes, QStringLiteral("Permit #12 & <PPE>"));
    QCOMPARE(MeasurementUnits::formatLength(back.at(0).clearanceMm, MeasurementUnits::Feet),
             MeasurementUnits::formatLength(4572.0, MeasurementUnits::Feet));
    QVERIFY2(MeasurementUnits::formatLength(back.at(0).clearanceMm, MeasurementUnits::Metres)
                 .startsWith(QStringLiteral("4.57")),
             qPrintable(MeasurementUnits::formatLength(back.at(0).clearanceMm, MeasurementUnits::Metres)));

    // A show from before H3: no rows, every unit what its definition says.
    Doc *old = new Doc(this);
    auto dropOld = qScopeGuard([old]() { delete old; });
    QVERIFY(readInto(old, QByteArray("<OutputRuleSettings><Spotter Fixture=\"1\" Name=\"SL pyro\"/>"
                                     "</OutputRuleSettings>")));
    QVERIFY(old->outputRuleKeeper()->hazardTypes().isEmpty());
    QCOMPARE(old->outputRuleKeeper()->spotterPeople().size(), 1);

    // What cannot be read is never taken as less: a Burst, no type limit, no clearance.
    Doc *odd = new Doc(this);
    auto dropOdd = qScopeGuard([odd]() { delete odd; });
    QVERIFY(readInto(odd, QByteArray(
        "<OutputRuleSettings>"
        "<HazardType Manufacturer=\"Test\" Model=\"A\" Mode=\"1ch\" Kind=\"Light\" LimitMs=\"abc\" ClearanceMm=\"-3\"/>"
        "<HazardType Manufacturer=\"Test\" Model=\"B\" Mode=\"1ch\" Kind=\"Running\" LimitMs=\"5\" ClearanceMm=\"nan\"/>"
        "<HazardType Manufacturer=\"Test\" Model=\"C\" Mode=\"1ch\" LimitMs=\"99999999\" ClearanceMm=\"1e12\"/>"
        "<HazardType Manufacturer=\"Test\" Model=\"C\" Mode=\"1ch\" Kind=\"Running\"/>"
        "<HazardType Manufacturer=\"Test\" Model=\"D\" Mode=\"1ch\" Kind=\"Running\" Lso=\"true\" LimitMs=\"2500.9\"/>"
        "<HazardType Manufacturer=\"Test\" Model=\"E\" Mode=\"1ch\" Lso=\"yes\" LimitMs=\"0.5\"/>"
        "<HazardType Manufacturer=\"Test\" Model=\"F\" Mode=\"1ch\" Lso=\"On\" LimitMs=\"0\"/>"
        "<HazardType Manufacturer=\"Test\" Model=\"G\" Mode=\"1ch\" Lso=\"maybe\"/>"
        "<HazardType Manufacturer=\"Test\" Model=\"H\" Mode=\"1ch\" Lso=\"off\"/>"
        "</OutputRuleSettings>")));
    const QList<K::HazardType> odds = odd->outputRuleKeeper()->hazardTypes();
    QCOMPARE(odds.size(), 8);                               // the second C ignored
    QVERIFY(odds.at(6).needsLso);                           // unreadable: on, the stricter
    QVERIFY(!odds.at(7).needsLso);                          // plainly off
    // Below the shortest -- 0.5, 0, unreadable -- is the shortest, never "no limit".
    QCOMPARE(odds.at(4).limitMs, uint(K::kTypeLimitMinMs));
    QCOMPARE(odds.at(5).limitMs, uint(K::kTypeLimitMinMs));
    QVERIFY(odds.at(4).needsLso && odds.at(5).needsLso);    // yes, on
    QVERIFY(odds.at(3).needsLso);                           // "true" is on, as "1" is
    QCOMPARE(odds.at(3).limitMs, 2500u);                    // a fraction rounded down: shorter
    QCOMPARE(odds.at(0).kind, int(Fixture::HazardBurstBehaviour));
    QCOMPARE(odds.at(0).limitMs, uint(K::kTypeLimitMinMs));  // "abc": the shortest
    QCOMPARE(odds.at(0).clearanceMm, 0.0);
    QCOMPARE(odds.at(1).kind, int(Fixture::HazardRunningBehaviour));
    QCOMPARE(odds.at(1).limitMs, uint(K::kTypeLimitMinMs));       // too short: the shortest, not none
    QCOMPARE(odds.at(1).clearanceMm, 0.0);
    QCOMPARE(odds.at(2).kind, int(Fixture::HazardBurstBehaviour));
    QCOMPARE(odds.at(2).limitMs, uint(K::kTypeLimitMaxMs));
    QCOMPARE(odds.at(2).clearanceMm, 0.0);

}

void HazardArming_Test::aRowThatRunsBurstsIsWarned()
{
    K *k = m_doc->outputRuleKeeper();
    Fixture *jet = new Fixture(m_doc);
    jet->setName(QStringLiteral("DS jet"));
    jet->setAddress(42);
    giveType(jet, QStringLiteral("Test"), QStringLiteral("CO2 Jet"));
    QVERIFY(m_doc->addFixture(jet));
    k->rebuild();
    auto warned = [this]() {
        for (const ReviewFinding &f : m_doc->showReview()->run().findings)
            if (f.check == QLatin1String("FIX-23") && f.severity == ReviewFinding::Warning
                && f.message.contains(QStringLiteral("no longer need a hold")))
                return true;
        return false;
    };
    QVERIFY(!warned());
    K::HazardType row = K::newTypeFor(jet);
    QVERIFY(k->setHazardTypes({ row }, k->hazardTypesGeneration()));
    QVERIFY(!warned());                                     // a Burst row: as guessed
    QVERIFY(k->setHazardTypes({}, k->hazardTypesGeneration()));
    QVERIFY(!jet->behaviourOverridden());                   // nothing looser to keep
    // A Running row made as such (not an edit of a Burst one): the jet runs, warned.
    row.kind = Fixture::HazardRunningBehaviour;
    QVERIFY(k->setHazardTypes({ row }, k->hazardTypesGeneration()));
    QCOMPARE(FixtureRest::behaviour(jet), Fixture::HazardRunningBehaviour);
    QVERIFY(warned());
    // Edited back to Burst and then to Running again: the jet, a Burst by then, stays one.
    row.kind = Fixture::HazardBurstBehaviour;
    QVERIFY(k->setHazardTypes({ row }, k->hazardTypesGeneration()));
    row.kind = Fixture::HazardRunningBehaviour;
    QVERIFY(k->setHazardTypes({ row }, k->hazardTypesGeneration()));
    QCOMPARE(FixtureRest::behaviour(jet), Fixture::HazardBurstBehaviour);
}

void HazardArming_Test::aRowRemovedKeepsAnUnpatchedUnitAHazard()
{
    K *k = m_doc->outputRuleKeeper();
    Fixture *box = new Fixture(m_doc);
    box->setName(QStringLiteral("Glitter 1"));
    box->setAddress(40);
    giveType(box, QStringLiteral("Test"), QStringLiteral("Glitter Box"));
    QVERIFY(m_doc->addFixture(box));
    QVERIFY(m_doc->unpatchFixture(box->id()));
    QVERIFY(!box->isPatched());
    QVERIFY(k->setHazardTypes({ K::newTypeFor(box) }, k->hazardTypesGeneration()));
    QVERIFY(FixtureRest::isHazard(box));
    QVERIFY(k->setHazardTypes({}, k->hazardTypesGeneration()));
    // Still one, set by hand: patched later it is held as a hazard.
    QVERIFY(box->behaviourOverridden());
    QCOMPARE(FixtureRest::behaviour(box), Fixture::HazardBurstBehaviour);
    QVERIFY(m_doc->patchFixtures({ { box->id(), 0, 40 } }));
    k->rebuild();
    QVERIFY(k->hazards().contains(box->id()));
}

void HazardArming_Test::anAwayHouseFixtureMadeAHazardByARowKeepsOlderBuildsOut()
{
    K *k = m_doc->outputRuleKeeper();
    // A definition the show knows (as a .qlcc carries it), and a unit of it saved away.
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer(QStringLiteral("Test"));
    def->setModel(QStringLiteral("Glitter Box"));
    def->setType(QLCFixtureDef::Effect);
    QLCChannel *ch = new QLCChannel();
    ch->setName(QStringLiteral("Output"));
    ch->setGroup(QLCChannel::Intensity);
    def->addChannel(ch);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName(QStringLiteral("1ch"));
    mode->insertChannel(ch, 0);
    def->addMode(mode);
    QVERIFY(m_doc->fixtureDefCache()->addFixtureDef(def));
    Fixture *house = new Fixture(m_doc);
    house->setName(QStringLiteral("House glitter"));
    house->setFixtureDefinition(def, mode);
    house->setAddress(60);
    QVERIFY(m_doc->addFixture(house));
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    {
        QXmlStreamWriter w(&buf);
        QVERIFY(house->saveXML(&w));
    }
    const quint32 id = house->id();
    const K::HazardType row = K::newTypeFor(house);
    QVERIFY(m_doc->deleteFixture(id));
    // No row: a light, older builds open it.
    quint32 got = Fixture::invalidId();
    QVERIFY(!k->awayFixtureKeepsOlderBuildsOut(buf.data(), &got));
    QCOMPARE(got, id);
    // Its type's row makes it a hazard: older builds kept out, its list the Board operator's alone.
    QVERIFY(k->setHazardTypes({ row }, k->hazardTypesGeneration()));
    QVERIFY(k->awayFixtureKeepsOlderBuildsOut(buf.data()));
}

/* A unit of type Test/@p model added to the show (its definition in the
   show's cache, so a venue's stored copy reads back with it). */
static Fixture *typedUnit(Doc *doc, const QString &name, const QString &model, quint32 address,
                          QLCFixtureDef::FixtureType type = QLCFixtureDef::Effect)
{
    QLCFixtureDef *def = doc->fixtureDefCache()->fixtureDef(QStringLiteral("Test"), model);
    if (def == nullptr)
    {
        def = new QLCFixtureDef();
        def->setManufacturer(QStringLiteral("Test"));
        def->setModel(model);
        def->setType(type);
        QLCChannel *ch = new QLCChannel();
        ch->setName(QStringLiteral("Output"));
        ch->setGroup(QLCChannel::Intensity);
        def->addChannel(ch);
        QLCFixtureMode *mode = new QLCFixtureMode(def);
        mode->setName(QStringLiteral("1ch"));
        mode->insertChannel(ch, 0);
        def->addMode(mode);
        doc->fixtureDefCache()->addFixtureDef(def);
    }
    Fixture *fx = new Fixture(doc);
    fx->setName(name);
    fx->setFixtureDefinition(def, def->modes().first());
    fx->setAddress(address);
    doc->addFixture(fx);
    return fx;
}

void HazardArming_Test::anAwayHouseUnitIsPinnedAndCounted()
{
    K *k = m_doc->outputRuleKeeper();
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    VenueCorrections *v = m_doc->programmer()->venueCorrections();
    v->setShowFile(dir.filePath(QStringLiteral("Show.qlcc")), false);
    const QString a = v->addVenue(QStringLiteral("Lincoln HS"));
    const QString b = v->addVenue(QStringLiteral("Grand Hall"));
    QVERIFY(v->setActiveVenue(a));
    // A house hazer of the relay pack's type, and the tour's flame bar of it.
    Fixture *house = typedUnit(m_doc, QStringLiteral("House hazer"), QStringLiteral("FX Pack"), 70);
    house->setOwner(RigOwner::House);
    const quint32 houseId = house->id();
    Fixture *flame = typedUnit(m_doc, QStringLiteral("Flame bar"), QStringLiteral("FX Pack"), 72);
    QVERIFY(v->recordRig());
    QVERIFY(v->setActiveVenue(b));
    QVERIFY(m_doc->fixture(houseId) == nullptr);           // the house rig away
    k->rebuild();
    QCOMPARE(K::newTypeFor(flame).kind, int(Fixture::HazardBurstBehaviour));
    // A Burst row by hand: the away hazer bursts too; the row taken away pins it.
    QVERIFY(k->setHazardTypes({ K::newTypeFor(flame) }, k->hazardTypesGeneration()));
    QVERIFY(k->setHazardTypes({}, k->hazardTypesGeneration()));
    // 1/2: switched back, the house hazer is still a Burst, set by hand.
    QVERIFY(v->setActiveVenue(a));
    Fixture *back = m_doc->fixture(houseId);
    QVERIFY(back != nullptr);
    QVERIFY(back->behaviourOverridden());
    QCOMPARE(FixtureRest::behaviour(back), Fixture::HazardBurstBehaviour);
    QCOMPARE(FixtureRest::behaviour(flame), Fixture::HazardBurstBehaviour);
}

void HazardArming_Test::aRowRemovedNeverLetsABurstRun()
{
    K *k = m_doc->outputRuleKeeper();
    Fixture *hazer = typedUnit(m_doc, QStringLiteral("Hazer 3"), QStringLiteral("FX Pack"), 40);
    k->rebuild();
    QCOMPARE(FixtureRest::behaviour(hazer), Fixture::HazardRunningBehaviour);
    K::HazardType row = K::newTypeFor(hazer);
    row.kind = Fixture::HazardBurstBehaviour;
    row.limitMs = 2000;
    QVERIFY(k->setHazardTypes({ row }, k->hazardTypesGeneration()));
    QCOMPARE(FixtureRest::behaviour(hazer), Fixture::HazardBurstBehaviour);
    // Taken away: it stays a Burst (held to fire), never quietly Running.
    QVERIFY(k->removeHazardType(row.key()));
    QVERIFY(hazer->behaviourOverridden());
    QCOMPARE(FixtureRest::behaviour(hazer), Fixture::HazardBurstBehaviour);
    QVERIFY(k->isBurstHazard(hazer->id()));
    // A Running row taken away from a unit guessed Burst: nothing to pin.
    Fixture *jet = typedUnit(m_doc, QStringLiteral("DS jet"), QStringLiteral("CO2 Jet"), 42);
    K::HazardType run = K::newTypeFor(jet);
    run.kind = Fixture::HazardRunningBehaviour;
    QVERIFY(k->setHazardTypes({ run }, k->hazardTypesGeneration()));
    QVERIFY(k->setHazardTypes({}, k->hazardTypesGeneration()));
    QVERIFY(!jet->behaviourOverridden());
    QCOMPARE(FixtureRest::behaviour(jet), Fixture::HazardBurstBehaviour);
}

void HazardArming_Test::theLsoComesFromAnyUnit()
{
    // Two units of one laser type: the definition says no class, one unit's own label 3B.
    Fixture *plain = typedUnit(m_doc, QStringLiteral("Beam A"), QStringLiteral("Beam Box"), 40, QLCFixtureDef::Laser);
    Fixture *strong = typedUnit(m_doc, QStringLiteral("Beam B"), QStringLiteral("Beam Box"), 41, QLCFixtureDef::Laser);
    FixtureRigProps rp = m_doc->monitorProperties()->fixtureRigProps(strong->id());
    rp.laserClass = 4;                                      // 3B
    m_doc->monitorProperties()->setFixtureRigProps(strong->id(), rp);
    QCOMPARE(FixtureRest::laserClass(strong), QLCPhysical::LaserClass3B);
    // Whichever unit asks first, the row needs its LSO.
    QVERIFY(K::newTypeFor(plain).needsLso);
    QVERIFY(K::newTypeFor(strong).needsLso);
    QCOMPARE(K::newTypeFor(plain).kind, int(Fixture::HazardRunningBehaviour));
}

/* The owner's rule (2026-12-23, "lock unclassed lasers"): a laser whose
   definition gives no class is a hazard, held dark until armed, and Behaves
   as can't make it a light. (Train check for PR 132 + 140 + 141.) */
void HazardArming_Test::anUnclassedLaserIsDarkUntilArmed()
{
    K *k = m_doc->outputRuleKeeper();
    Fixture *beam = typedUnit(m_doc, QStringLiteral("Unlabelled beam"), QStringLiteral("No Label Laser"), 60,
                              QLCFixtureDef::Laser);
    QCOMPARE(FixtureRest::behaviour(beam), Fixture::HazardRunningBehaviour);
    beam->setBehaviourSetting(Fixture::LightBehaviour);     // Behaves as: Light
    QCOMPARE(FixtureRest::behaviour(beam), Fixture::HazardRunningBehaviour);
    k->rebuild();
    QVERIFY(k->hazards().contains(beam->id()));
    QVERIFY(!k->hazardsArmed());
    Scene *sc = new Scene(m_doc);
    sc->setValue(beam->id(), 0, 255);
    m_doc->addFunction(sc);
    sc->start(m_doc->masterTimer(), FunctionParent::master());
    tick(3);
    QCOMPARE(at("Unlabelled beam"), 0);
    sc->stop(FunctionParent::master());
    tick(2);
}

static QLCFixtureDef *twoModeDef(Doc *doc, const QString &model)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer(QStringLiteral("Test"));
    def->setModel(model);
    def->setType(QLCFixtureDef::Effect);
    QLCChannel *ch = new QLCChannel();
    ch->setName(QStringLiteral("Output"));
    ch->setGroup(QLCChannel::Intensity);
    def->addChannel(ch);
    QLCChannel *ch2 = new QLCChannel();
    ch2->setName(QStringLiteral("Speed"));
    def->addChannel(ch2);
    QLCFixtureMode *one = new QLCFixtureMode(def);
    one->setName(QStringLiteral("1ch"));
    one->insertChannel(ch, 0);
    def->addMode(one);
    QLCFixtureMode *two = new QLCFixtureMode(def);
    two->setName(QStringLiteral("2ch"));
    two->insertChannel(ch, 0);
    two->insertChannel(ch2, 1);
    def->addMode(two);
    doc->fixtureDefCache()->addFixtureDef(def);
    return def;
}

void HazardArming_Test::anAwayPinSurvivesReopening()
{
    K *k = m_doc->outputRuleKeeper();
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString show = dir.filePath(QStringLiteral("Show.qlcc"));
    VenueCorrections *v = m_doc->programmer()->venueCorrections();
    v->setShowFile(show, false);
    const QString a = v->addVenue(QStringLiteral("Lincoln HS"));
    const QString b = v->addVenue(QStringLiteral("Grand Hall"));
    QVERIFY(v->setActiveVenue(a));
    Fixture *house = typedUnit(m_doc, QStringLiteral("House hazer"), QStringLiteral("FX Pack"), 70);
    house->setOwner(RigOwner::House);
    const quint32 houseId = house->id();
    Fixture *flame = typedUnit(m_doc, QStringLiteral("Flame bar"), QStringLiteral("FX Pack"), 72);
    QVERIFY(v->recordRig());
    QVERIFY(v->setActiveVenue(b));
    QVERIFY(m_doc->fixture(houseId) == nullptr);
    QVERIFY(k->setHazardTypes({ K::newTypeFor(flame) }, k->hazardTypesGeneration()));
    QVERIFY(k->setHazardTypes({}, k->hazardTypesGeneration()));     // the away hazer pinned a Burst
    // The show closed (no Save of it), opened again from disk in another Doc.
    Doc *again = new Doc(this);
    auto drop = qScopeGuard([again]() { delete again; });
    typedUnit(again, QStringLiteral("Def carrier"), QStringLiteral("FX Pack"), 300);
    again->deleteFixture(again->fixtures().first()->id());
    VenueCorrections *v2 = again->programmer()->venueCorrections();
    v2->setShowFile(show, true);
    QVERIFY(v2->hasVenue(a));
    QVERIFY(v2->setActiveVenue(a));
    Fixture *back = again->fixture(houseId);
    QVERIFY(back != nullptr);
    QVERIFY(back->behaviourOverridden());
    QCOMPARE(FixtureRest::behaviour(back), Fixture::HazardBurstBehaviour);
}

void HazardArming_Test::aPinReachesTheVenuesStoredCopy()
{
    K *k = m_doc->outputRuleKeeper();
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    VenueCorrections *v = m_doc->programmer()->venueCorrections();
    v->setShowFile(dir.filePath(QStringLiteral("Show.qlcc")), false);
    const QString a = v->addVenue(QStringLiteral("Lincoln HS"));
    const QString b = v->addVenue(QStringLiteral("Grand Hall"));
    QVERIFY(v->setActiveVenue(a));
    Fixture *house = typedUnit(m_doc, QStringLiteral("House hazer"), QStringLiteral("FX Pack"), 70);
    house->setOwner(RigOwner::House);
    const quint32 houseId = house->id();
    QVERIFY(v->recordRig());
    k->rebuild();
    // The row makes the house hazer (guessed Running) a Burst; taken away, it is pinned.
    K::HazardType row = K::newTypeFor(house);
    row.kind = Fixture::HazardBurstBehaviour;
    QVERIFY(k->setHazardTypes({ row }, k->hazardTypesGeneration()));
    QVERIFY(k->setHazardTypes({}, k->hazardTypesGeneration()));
    QVERIFY(house->behaviourOverridden());
    // Away and back (a practice ending reloads the same stored copy): still pinned.
    QVERIFY(v->setActiveVenue(b));
    QVERIFY(v->setActiveVenue(a));
    Fixture *back = m_doc->fixture(houseId);
    QVERIFY(back != nullptr);
    QVERIFY(back->behaviourOverridden());
    QCOMPARE(FixtureRest::behaviour(back), Fixture::HazardBurstBehaviour);
}

void HazardArming_Test::anAwayUnitsLaserLabelAsksTheLso()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    VenueCorrections *v = m_doc->programmer()->venueCorrections();
    v->setShowFile(dir.filePath(QStringLiteral("Show.qlcc")), false);
    const QString a = v->addVenue(QStringLiteral("Lincoln HS"));
    const QString b = v->addVenue(QStringLiteral("Grand Hall"));
    QVERIFY(v->setActiveVenue(a));
    Fixture *house = typedUnit(m_doc, QStringLiteral("House beam"), QStringLiteral("Beam Box"), 70,
                               QLCFixtureDef::Laser);
    house->setOwner(RigOwner::House);
    FixtureRigProps rp = m_doc->monitorProperties()->fixtureRigProps(house->id());
    rp.laserClass = 4;                                      // 3B, the unit's own label
    m_doc->monitorProperties()->setFixtureRigProps(house->id(), rp);
    Fixture *tour = typedUnit(m_doc, QStringLiteral("Tour beam"), QStringLiteral("Beam Box"), 72,
                              QLCFixtureDef::Laser);
    QVERIFY(v->recordRig());
    QVERIFY(v->setActiveVenue(b));
    QVERIFY(!m_doc->fixtures().contains(house));            // its house rig away
    QVERIFY(K::newTypeFor(tour).needsLso);
}

void HazardArming_Test::aUnitThatLeavesItsTypeIsPinned()
{
    K *k = m_doc->outputRuleKeeper();
    QLCFixtureDef *def = twoModeDef(m_doc, QStringLiteral("Glitter Box"));
    Fixture *box = new Fixture(m_doc);
    box->setName(QStringLiteral("Glitter 1"));
    box->setFixtureDefinition(def, def->mode(QStringLiteral("1ch")));
    box->setAddress(40);
    QVERIFY(m_doc->addFixture(box));
    k->rebuild();
    QCOMPARE(FixtureRest::behaviour(box), Fixture::LightBehaviour);
    QVERIFY(k->setHazardTypes({ K::newTypeFor(box) }, k->hazardTypesGeneration()));
    QCOMPARE(FixtureRest::behaviour(box), Fixture::HazardBurstBehaviour);
    // Its mode changed: no row for "2ch", and it stays a Burst, set by hand.
    box->setFixtureDefinition(def, def->mode(QStringLiteral("2ch")));
    k->rebuild();
    QVERIFY(!k->hazardTypeOf(box));
    QVERIFY(box->behaviourOverridden());
    QCOMPARE(FixtureRest::behaviour(box), Fixture::HazardBurstBehaviour);
}

void HazardArming_Test::anAwayFixtureIsReadAgainWhenItsDefinitionArrives()
{
    K *k = m_doc->outputRuleKeeper();
    // A unit whose definition the show's cache does not have (as an away unit's can be).
    Fixture *unit = new Fixture(m_doc);
    unit->setName(QStringLiteral("Spark 1"));
    unit->setAddress(40);
    giveType(unit, QStringLiteral("Test"), QStringLiteral("Spark Box"));
    QVERIFY(m_doc->addFixture(unit));
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    {
        QXmlStreamWriter w(&buf);
        QVERIFY(unit->saveXML(&w));
    }
    K::HazardType row = K::newTypeFor(unit);
    QVERIFY(m_doc->deleteFixture(unit->id()));
    QVERIFY(k->setHazardTypes({ row }, k->hazardTypesGeneration()));
    QVERIFY(!k->awayFixtureKeepsOlderBuildsOut(buf.data()));      // read with no definition: no type
    typedUnit(m_doc, QStringLiteral("Carrier"), QStringLiteral("Spark Box"), 80);   // the definition arrives
    QVERIFY(k->awayFixtureKeepsOlderBuildsOut(buf.data()));
}

void HazardArming_Test::twoAwayUnitsAreBothReadAgainAndPinned()
{
    K *k = m_doc->outputRuleKeeper();
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    VenueCorrections *v = m_doc->programmer()->venueCorrections();
    v->setShowFile(dir.filePath(QStringLiteral("Show.qlcc")), false);
    const QString a = v->addVenue(QStringLiteral("Lincoln HS"));
    const QString b = v->addVenue(QStringLiteral("Grand Hall"));
    QVERIFY(v->setActiveVenue(a));
    // Two house units whose definitions the show's cache does not have.
    QList<quint32> ids;
    for (const char *model : { "Spark Box", "Glow Box" })
    {
        Fixture *fx = new Fixture(m_doc);
        fx->setName(QStringLiteral("House %1").arg(QLatin1String(model)));
        fx->setAddress(70 + quint32(ids.size()) * 2);
        giveType(fx, QStringLiteral("Test"), QLatin1String(model));
        fx->setOwner(RigOwner::House);
        QVERIFY(m_doc->addFixture(fx));
        ids << fx->id();
    }
    QVERIFY(v->recordRig());
    QVERIFY(v->setActiveVenue(b));
    for (const Fixture *fx : k->awayFixtures())
        QVERIFY(K::typeKeyOf(fx).isEmpty());                    // read with no definition
    // Both definitions installed: both away units read again, with their types.
    QList<K::HazardType> rows;
    for (const char *model : { "Spark Box", "Glow Box" })
        rows << K::newTypeFor(typedUnit(m_doc, QStringLiteral("Carrier %1").arg(QLatin1String(model)),
                                        QLatin1String(model), 300 + quint32(rows.size()) * 2));
    int typed = 0;
    for (const Fixture *fx : k->awayFixtures())
        typed += K::typeKeyOf(fx).isEmpty() ? 0 : 1;
    QCOMPARE(typed, 2);
    // Rows make them Bursts; taken away, both keep it in the venue's copy.
    QVERIFY(k->setHazardTypes(rows, k->hazardTypesGeneration()));
    QVERIFY(k->setHazardTypes({}, k->hazardTypesGeneration()));
    QVERIFY(v->setActiveVenue(a));
    for (quint32 id : std::as_const(ids))
    {
        Fixture *back = m_doc->fixture(id);
        QVERIFY(back != nullptr);
        QVERIFY(back->behaviourOverridden());
        QCOMPARE(FixtureRest::behaviour(back), Fixture::HazardBurstBehaviour);
    }
}

void HazardArming_Test::aUnitLeavingItsRowKeepsItsLsoAndLimit()
{
    K *k = m_doc->outputRuleKeeper();
    // A hazer (Running by its name) whose type needs an LSO; it leaves the row by its mode.
    QLCFixtureDef *def = twoModeDef(m_doc, QStringLiteral("Beam Pack"));
    Fixture *hazer = new Fixture(m_doc);
    hazer->setName(QStringLiteral("Hazer 5"));
    hazer->setFixtureDefinition(def, def->mode(QStringLiteral("1ch")));
    hazer->setAddress(40);
    QVERIFY(m_doc->addFixture(hazer));
    // A spark box made a Burst with a 0.4 s limit by its row; it leaves the row the same way.
    QLCFixtureDef *def2 = twoModeDef(m_doc, QStringLiteral("Spark Pack"));
    Fixture *spark = new Fixture(m_doc);
    spark->setName(QStringLiteral("Spark 1"));
    spark->setFixtureDefinition(def2, def2->mode(QStringLiteral("1ch")));
    spark->setAddress(44);
    QVERIFY(m_doc->addFixture(spark));
    k->rebuild();
    K::HazardType laser = K::newTypeFor(hazer);
    laser.kind = Fixture::HazardRunningBehaviour;
    laser.needsLso = true;
    K::HazardType burst = K::newTypeFor(spark);
    burst.limitMs = 400;
    QVERIFY(k->setHazardTypes({ laser, burst }, k->hazardTypesGeneration()));
    QVERIFY(k->lacksLso(hazer));
    QCOMPARE(k->effectiveLimitMs(spark), 400u);
    // Their modes change: no row for "2ch"; the same kinds, and they keep the LSO and the limit.
    hazer->setFixtureDefinition(def, def->mode(QStringLiteral("2ch")));
    spark->setFixtureDefinition(def2, def2->mode(QStringLiteral("2ch")));
    k->rebuild();
    QVERIFY(!k->hazardTypeOf(hazer) && !k->hazardTypeOf(spark));
    QCOMPARE(FixtureRest::behaviour(hazer), Fixture::HazardRunningBehaviour);
    QVERIFY(k->lacksLso(hazer));
    QVERIFY(k->unitKeep(hazer->id()).lso);
    QCOMPARE(FixtureRest::behaviour(spark), Fixture::HazardBurstBehaviour);
    QCOMPARE(k->effectiveLimitMs(spark), 400u);
    // On the unit itself: in its <Fixture>, so it travels with it.
    auto xmlOf = [](const Fixture *fx) {
        QByteArray out;
        QXmlStreamWriter w(&out);
        fx->saveXML(&w);
        return out;
    };
    const QByteArray hazerXml = xmlOf(hazer), sparkXml = xmlOf(spark);
    QVERIFY2(hazerXml.contains("<HazardKeep Lso=\"1\"/>"), hazerXml.constData());
    QVERIFY2(sparkXml.contains("<HazardKeep LimitMs=\"400\"/>"), sparkXml.constData());
    auto readBack = [this](const QByteArray &xml) {
        QXmlStreamReader r(xml);
        r.readNextStartElement();
        Fixture *fx = new Fixture(m_doc);
        fx->loadXML(r, m_doc, m_doc->fixtureDefCache());
        return fx;
    };
    std::unique_ptr<Fixture> h2(readBack(hazerXml)), s2(readBack(sparkXml));
    QVERIFY(h2->hazardKeepLso());
    QCOMPARE(s2->hazardKeepLimitMs(), 400u);
    // And older builds are kept out (they have neither).
    QVERIFY(k->typeKeepsOlderBuildsOut(hazer) && k->typeKeepsOlderBuildsOut(spark));
}

void HazardArming_Test::anUnwritableVenuesFileRefusesTheRemoval()
{
    K *k = m_doc->outputRuleKeeper();
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(QDir(dir.path()).mkdir(QStringLiteral("show")));
    const QString folder = dir.filePath(QStringLiteral("show"));
    VenueCorrections *v = m_doc->programmer()->venueCorrections();
    v->setShowFile(QDir(folder).filePath(QStringLiteral("Show.qlcc")), false);
    const QString a = v->addVenue(QStringLiteral("Lincoln HS"));
    const QString b = v->addVenue(QStringLiteral("Grand Hall"));
    QVERIFY(v->setActiveVenue(a));
    Fixture *house = typedUnit(m_doc, QStringLiteral("House glitter"), QStringLiteral("Glitter Box"), 70);
    house->setOwner(RigOwner::House);
    QVERIFY(v->recordRig());
    QVERIFY(v->save());
    QVERIFY(v->setActiveVenue(b));
    Fixture *tour = typedUnit(m_doc, QStringLiteral("Glitter 1"), QStringLiteral("Glitter Box"), 72);
    QVERIFY(k->setHazardTypes({ K::newTypeFor(tour) }, k->hazardTypesGeneration()));
    // The folder made read-only: the venue's copy cannot be pinned.
    QFile::Permissions was = QFile::permissions(folder);
    QVERIFY(QFile::setPermissions(folder, QFile::ReadOwner | QFile::ExeOwner));
    auto back = qScopeGuard([folder, was]() { QFile::setPermissions(folder, was); });
    QString why;
    const quint64 gen = k->hazardTypesGeneration();
    const bool removed = k->setHazardTypes({}, gen, &why);
    if (removed)
        QSKIP("the folder stayed writable on this host (run as root?)");
    QVERIFY2(why.contains(QStringLiteral("could not be written")), qPrintable(why));
    QCOMPARE(k->hazardTypes().size(), 1);                    // the row kept
    QCOMPARE(k->hazardTypesGeneration(), gen);               // a refused change is no change
    QVERIFY(FixtureRest::isHazard(tour));
}

void HazardArming_Test::anOldHazardTypeMovesOntoItsFixtures()
{
    /* A show from before the definition decided: its type row on a flame
       bar, a spare nobody would take for a hazard, and a house unit away at
       another venue. Moved, each keeps all of it as its own. */
    K *k = m_doc->outputRuleKeeper();
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    VenueCorrections *v = m_doc->programmer()->venueCorrections();
    v->setShowFile(dir.filePath(QStringLiteral("Show.qlcc")), false);
    const QString a = v->addVenue(QStringLiteral("Lincoln HS"));
    const QString b = v->addVenue(QStringLiteral("Grand Hall"));
    QVERIFY(v->setActiveVenue(a));
    Fixture *house = typedUnit(m_doc, QStringLiteral("House bar"), QStringLiteral("FX Pack"), 70);
    house->setOwner(RigOwner::House);
    const quint32 houseId = house->id();
    Fixture *flame = typedUnit(m_doc, QStringLiteral("Flame bar"), QStringLiteral("FX Pack"), 72);
    Fixture *spare = typedUnit(m_doc, QStringLiteral("Spare"), QStringLiteral("FX Pack"), 73);
    spare->setHazardWords(0.0, QStringLiteral("Its own words"));
    Fixture *other = typedUnit(m_doc, QStringLiteral("Wash"), QStringLiteral("Wash Box"), 74);
    QVERIFY(v->recordRig());
    QVERIFY(v->setActiveVenue(b));
    QVERIFY(m_doc->fixture(houseId) == nullptr);
    k->rebuild();
    K::HazardType row = K::newTypeFor(flame);
    QCOMPARE(row.kind, int(Fixture::HazardBurstBehaviour));
    row.limitMs = 1500;
    row.clearanceMm = 4572.0;
    row.notes = QStringLiteral("Permit 12, gloves");
    QVERIFY(k->setHazardTypes({ row }, k->hazardTypesGeneration()));

    // Not while the show runs; not a type there is no row for.
    QString why;
    m_doc->setMode(Doc::Operate);
    QVERIFY(!k->moveTypeToFixtures(row.key(), &why));
    QVERIFY2(why.contains(QStringLiteral("Design")), qPrintable(why));
    m_doc->setMode(Doc::Design);
    QVERIFY(!k->moveTypeToFixtures(K::typeKeyOf(other), &why));
    QCOMPARE(k->hazardTypes().size(), 1);

    QVERIFY2(k->moveTypeToFixtures(row.key(), &why), qPrintable(why));
    QVERIFY(k->hazardTypes().isEmpty());
    for (Fixture *fx : { flame, spare })
    {
        QCOMPARE(FixtureRest::behaviour(fx), Fixture::HazardBurstBehaviour);
        QVERIFY(k->hazards().contains(fx->id()));
        QCOMPARE(k->effectiveLimitMs(fx), 1500u);
        QCOMPARE(fx->hazardClearanceMm(), 4572.0);
    }
    QCOMPARE(flame->hazardNotes(), row.notes);
    QCOMPARE(spare->hazardNotes(), QStringLiteral("Its own words"));
    QVERIFY(!FixtureRest::isHazard(other));
    QCOMPARE(other->hazardClearanceMm(), 0.0);
    // Back at the first venue: the house unit has it all too.
    QVERIFY(v->setActiveVenue(a));
    house = m_doc->fixture(houseId);
    QVERIFY(house != nullptr);
    QCOMPARE(FixtureRest::behaviour(house), Fixture::HazardBurstBehaviour);
    QCOMPARE(k->effectiveLimitMs(house), 1500u);
    QCOMPARE(house->hazardClearanceMm(), 4572.0);
    QCOMPARE(house->hazardNotes(), row.notes);

    // Saved with the fixture, and read back.
    QByteArray xml;
    {
        QXmlStreamWriter w(&xml);
        QVERIFY(flame->saveXML(&w));
    }
    QXmlStreamReader r(xml);
    QVERIFY(r.readNextStartElement());
    Fixture again(m_doc);
    QVERIFY(again.loadXML(r, m_doc, m_doc->fixtureDefCache()));
    QCOMPARE(again.hazardKeepLimitMs(), 1500u);
    QCOMPARE(again.hazardClearanceMm(), 4572.0);
    QCOMPARE(again.hazardNotes(), row.notes);
}

void HazardArming_Test::anAwayUnitKeepsEverythingInItsCopy()
{
    K *k = m_doc->outputRuleKeeper();
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    VenueCorrections *v = m_doc->programmer()->venueCorrections();
    v->setShowFile(dir.filePath(QStringLiteral("Show.qlcc")), false);
    const QString a = v->addVenue(QStringLiteral("Lincoln HS"));
    const QString b = v->addVenue(QStringLiteral("Grand Hall"));
    QVERIFY(v->setActiveVenue(a));
    Fixture *house = typedUnit(m_doc, QStringLiteral("House glitter"), QStringLiteral("Glitter Box"), 70);
    house->setOwner(RigOwner::House);
    const quint32 id = house->id();
    Fixture *tour = typedUnit(m_doc, QStringLiteral("Glitter 1"), QStringLiteral("Glitter Box"), 72);
    QVERIFY(v->recordRig());
    QVERIFY(v->setActiveVenue(b));
    // A Burst row with a limit and an LSO made it all; the row goes.
    K::HazardType row = K::newTypeFor(tour);
    row.limitMs = 400;
    row.needsLso = true;
    QVERIFY(k->setHazardTypes({ row }, k->hazardTypesGeneration()));
    QVERIFY(k->setHazardTypes({}, k->hazardTypesGeneration()));
    QVERIFY2(k->hazardLog().join(QLatin1Char('\n')).contains(QStringLiteral("House glitter keeps")),
             qPrintable(k->hazardLog().join(QLatin1Char('\n'))));
    QVERIFY(v->setActiveVenue(a));
    Fixture *back = m_doc->fixture(id);
    QVERIFY(back != nullptr);
    QCOMPARE(FixtureRest::behaviour(back), Fixture::HazardBurstBehaviour);
    QCOMPARE(back->hazardKeepLimitMs(), 400u);
    QVERIFY(back->hazardKeepLso());
}

void HazardArming_Test::aModeChangeStillPinsWhenTheVenuesFileIsReadOnly()
{
    K *k = m_doc->outputRuleKeeper();
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(QDir(dir.path()).mkdir(QStringLiteral("show")));
    const QString folder = dir.filePath(QStringLiteral("show"));
    VenueCorrections *v = m_doc->programmer()->venueCorrections();
    v->setShowFile(QDir(folder).filePath(QStringLiteral("Show.qlcc")), false);
    const QString a = v->addVenue(QStringLiteral("Lincoln HS"));
    QVERIFY(v->setActiveVenue(a));
    // A house hazer of a two-mode type, in the show, its venue copy stored.
    QLCFixtureDef *def = twoModeDef(m_doc, QStringLiteral("Beam Pack"));
    Fixture *hazer = new Fixture(m_doc);
    hazer->setName(QStringLiteral("House hazer"));
    hazer->setFixtureDefinition(def, def->mode(QStringLiteral("1ch")));
    hazer->setAddress(70);
    hazer->setOwner(RigOwner::House);
    QVERIFY(m_doc->addFixture(hazer));
    QVERIFY(v->recordRig());
    QVERIFY(v->save());
    K::HazardType row = K::newTypeFor(hazer);
    row.kind = Fixture::HazardRunningBehaviour;
    row.needsLso = true;
    QVERIFY(k->setHazardTypes({ row }, k->hazardTypesGeneration()));
    QVERIFY(k->lacksLso(hazer));
    const QFile::Permissions was = QFile::permissions(folder);
    QVERIFY(QFile::setPermissions(folder, QFile::ReadOwner | QFile::ExeOwner));
    auto restore = qScopeGuard([folder, was]() { QFile::setPermissions(folder, was); });
    if (QFileInfo(folder).isWritable())
        QSKIP("the folder stayed writable on this host (run as root?)");
    // Its mode changes: the show's unit keeps its LSO all the same, and it is said.
    hazer->setFixtureDefinition(def, def->mode(QStringLiteral("2ch")));
    k->rebuild();
    QVERIFY(!k->hazardTypeOf(hazer));
    QVERIFY(hazer->hazardKeepLso());
    QVERIFY(k->lacksLso(hazer));
    QVERIFY2(k->hazardLog().join(QLatin1Char('\n')).contains(QStringLiteral("could not be written")),
             qPrintable(k->hazardLog().join(QLatin1Char('\n'))));
}

void HazardArming_Test::aStoredCopyIsOnlyEverTightened()
{
    K *k = m_doc->outputRuleKeeper();
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    VenueCorrections *v = m_doc->programmer()->venueCorrections();
    v->setShowFile(dir.filePath(QStringLiteral("Show.qlcc")), false);
    const QString a = v->addVenue(QStringLiteral("Lincoln HS"));
    const QString b = v->addVenue(QStringLiteral("Grand Hall"));
    QVERIFY(v->setActiveVenue(a));
    Fixture *house = typedUnit(m_doc, QStringLiteral("House glitter"), QStringLiteral("Glitter Box"), 70);
    house->setOwner(RigOwner::House);
    house->setBehaviourSetting(Fixture::HazardBurstBehaviour);       // a Burst, by hand
    house->setHazardKeep(300, false);
    const quint32 id = house->id();
    QVERIFY(v->recordRig());
    QVERIFY(v->setActiveVenue(b));
    // Pinned to Running with a longer limit: the copy keeps its Burst and its 0.3 s, adds the LSO.
    QVERIFY(k->pinStoredCopies(id, Fixture::HazardRunningBehaviour, 2000, true) >= 0);
    QVERIFY(v->setActiveVenue(a));
    Fixture *back = m_doc->fixture(id);
    QVERIFY(back != nullptr);
    QCOMPARE(back->behaviourSetting(), int(Fixture::HazardBurstBehaviour));
    QCOMPARE(back->hazardKeepLimitMs(), 300u);
    QVERIFY(back->hazardKeepLso());
}

void HazardArming_Test::keptProtectionsTravelWithTheUnit()
{
    Fixture *unit = typedUnit(m_doc, QStringLiteral("Spark 1"), QStringLiteral("Spark Box"), 40);
    unit->setHazardKeep(400, true);
    const quint32 id = unit->id();
    QByteArray xml;
    {
        QXmlStreamWriter w(&xml);
        QVERIFY(unit->saveXML(&w));
    }
    // A remap (Doc::replaceFixtures(), Fixture Remap's OK) carries it.
    Fixture *copy = new Fixture(m_doc);
    {
        QXmlStreamReader r(xml);
        QVERIFY(r.readNextStartElement());
        QVERIFY(copy->loadXML(r, m_doc, m_doc->fixtureDefCache()));     // a paste, an import, a venue copy
    }
    QCOMPARE(copy->hazardKeepLimitMs(), 400u);
    QVERIFY(copy->hazardKeepLso());
    QList<Fixture *> all;
    for (Fixture *fx : m_doc->fixtures())
        if (fx->id() == id)
            all << copy;
        else
        {
            Fixture *same = new Fixture(m_doc);
            QByteArray x;
            {
                QXmlStreamWriter w(&x);
                fx->saveXML(&w);
            }
            QXmlStreamReader r(x);
            r.readNextStartElement();
            same->loadXML(r, m_doc, m_doc->fixtureDefCache());
            all << same;
        }
    QVERIFY(m_doc->replaceFixtures(all));
    QVERIFY(m_doc->fixture(id) != nullptr);
    QCOMPARE(m_doc->fixture(id)->hazardKeepLimitMs(), 400u);
    QVERIFY(m_doc->fixture(id)->hazardKeepLso());
    // Deleted: a new unit at its id has none; put back from its XML (an undo), it has them again.
    QVERIFY(m_doc->deleteFixture(id));
    Fixture *fresh = new Fixture(m_doc);
    fresh->setName(QStringLiteral("Fresh"));
    fresh->setChannels(1);
    fresh->setAddress(40);
    QVERIFY(m_doc->addFixture(fresh, id));
    QVERIFY(!fresh->hasHazardKeep());
    QVERIFY(m_doc->deleteFixture(id));
    Fixture *undone = new Fixture(m_doc);
    QXmlStreamReader r(xml);
    QVERIFY(r.readNextStartElement());
    QVERIFY(undone->loadXML(r, m_doc, m_doc->fixtureDefCache()));
    QVERIFY(m_doc->addFixture(undone, id));
    QCOMPARE(m_doc->fixture(id)->hazardKeepLimitMs(), 400u);

    // A venue's house unit renumbered when switched back (its id taken meanwhile) keeps it.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    VenueCorrections *v = m_doc->programmer()->venueCorrections();
    v->setShowFile(dir.filePath(QStringLiteral("Show.qlcc")), false);
    const QString a = v->addVenue(QStringLiteral("Lincoln HS"));
    const QString b = v->addVenue(QStringLiteral("Grand Hall"));
    QVERIFY(v->setActiveVenue(a));
    Fixture *house = typedUnit(m_doc, QStringLiteral("House sparks"), QStringLiteral("Spark Box"), 80);
    house->setOwner(RigOwner::House);
    house->setHazardKeep(250, false);
    const quint32 houseId = house->id();
    QVERIFY(v->recordRig());
    QVERIFY(v->setActiveVenue(b));
    Fixture *squatter = new Fixture(m_doc);
    squatter->setName(QStringLiteral("Squatter"));
    squatter->setChannels(1);
    squatter->setAddress(90);
    QVERIFY(m_doc->addFixture(squatter, houseId));
    QVERIFY(v->setActiveVenue(a));
    Fixture *moved = nullptr;
    for (Fixture *fx : m_doc->fixtures())
        if (fx->name() == QLatin1String("House sparks"))
            moved = fx;
    QVERIFY(moved != nullptr);
    QVERIFY(moved->id() != houseId);
    QCOMPARE(moved->hazardKeepLimitMs(), 250u);
}

void HazardArming_Test::clearingKeptProtectionsIsLoggedAndUndone()
{
    K *k = m_doc->outputRuleKeeper();
    Fixture *unit = typedUnit(m_doc, QStringLiteral("Spark 1"), QStringLiteral("Spark Box"), 40);
    unit->setHazardKeep(400, true);
    K::UnitKeep was;
    QVERIFY(k->clearUnitKeep(unit->id(), &was));
    QVERIFY(!unit->hasHazardKeep());
    QCOMPARE(was.limitMs, 400u);
    QVERIFY(was.lso);
    const QString log = k->hazardLog().join(QLatin1Char('\n'));
    QVERIFY2(log.contains(QStringLiteral("Spark 1's kept protections cleared by hand")) && log.contains(QStringLiteral("LSO")),
             qPrintable(log));
    QVERIFY(!k->clearUnitKeep(unit->id()));                  // nothing left
    // Undone: back, only ever tighter than what it has then.
    unit->setHazardKeep(200, false);
    QVERIFY(k->restoreUnitKeep(unit->id(), was));
    QCOMPARE(unit->hazardKeepLimitMs(), 200u);
    QVERIFY(unit->hazardKeepLso());
}

/* The stored copy of house fixture @p id in venue @p name (empty: none) */
static QByteArray storedCopy(VenueCorrections *v, const QString &name, quint32 id)
{
    return v->houseFixtureCopy(name, id);
}

void HazardArming_Test::anUnsavedVenuePinIsSaidAndKeepsTheShowModified()
{
    K *k = m_doc->outputRuleKeeper();
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(QDir(dir.path()).mkdir(QStringLiteral("show")));
    const QString folder = dir.filePath(QStringLiteral("show"));
    const QString show = QDir(folder).filePath(QStringLiteral("Show.qlcc"));
    VenueCorrections *v = m_doc->programmer()->venueCorrections();
    v->setShowFile(show, false);
    const QString a = v->addVenue(QStringLiteral("Lincoln HS"));
    QVERIFY(v->setActiveVenue(a));
    QLCFixtureDef *def = twoModeDef(m_doc, QStringLiteral("Beam Pack"));
    Fixture *hazer = new Fixture(m_doc);
    hazer->setName(QStringLiteral("House hazer"));
    hazer->setFixtureDefinition(def, def->mode(QStringLiteral("1ch")));
    hazer->setAddress(70);
    hazer->setOwner(RigOwner::House);
    QVERIFY(m_doc->addFixture(hazer));
    QVERIFY(v->recordRig());
    QVERIFY(v->save());
    K::HazardType row = K::newTypeFor(hazer);
    row.kind = Fixture::HazardRunningBehaviour;
    row.needsLso = true;
    QVERIFY(k->setHazardTypes({ row }, k->hazardTypesGeneration()));
    const QFile::Permissions was = QFile::permissions(folder);
    QVERIFY(QFile::setPermissions(folder, QFile::ReadOwner | QFile::ExeOwner));
    auto restore = qScopeGuard([folder, was]() { QFile::setPermissions(folder, was); });
    if (QFileInfo(folder).isWritable())
        QSKIP("the folder stayed writable on this host (run as root?)");
    QSignalSpy said(v, &VenueCorrections::storedCopiesUnsaved);
    m_doc->resetModified();
    hazer->setFixtureDefinition(def, def->mode(QStringLiteral("2ch")));
    k->rebuild();
    QVERIFY(v->hasUnsavedRewrites());
    QVERIFY(said.count() >= 1);
    QVERIFY(m_doc->isModified());
    bool review = false;
    for (const ReviewFinding &f : m_doc->showReview()->run().findings)
        review = review || (f.check == QLatin1String("FIX-22") && f.fingerprint == QByteArray("venuepinunsaved"));
    QVERIFY(review);
    // Saved again where it still cannot be written: said again, the show modified again once the save is over.
    m_doc->resetModified();
    const int before = said.count();
    v->setShowFile(show, false);
    QCOMPARE(said.count(), before + 1);
    QTRY_VERIFY(m_doc->isModified());
    // Writable again: the next save writes it.
    QFile::setPermissions(folder, was);
    v->setShowFile(show, false);
    QVERIFY(!v->hasUnsavedRewrites());
    // A new show owes nothing of this one's.
    v->m_rewriteUnsaved = true;
    v->reset();
    QVERIFY(!v->hasUnsavedRewrites());
}

void HazardArming_Test::everyCopyGetsTheRowsProtections()
{
    K *k = m_doc->outputRuleKeeper();
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    VenueCorrections *v = m_doc->programmer()->venueCorrections();
    v->setShowFile(dir.filePath(QStringLiteral("Show.qlcc")), false);
    const QString a = v->addVenue(QStringLiteral("Lincoln HS"));
    const QString b = v->addVenue(QStringLiteral("Grand Hall"));
    QVERIFY(v->setActiveVenue(a));
    Fixture *house = typedUnit(m_doc, QStringLiteral("House glitter"), QStringLiteral("Glitter Box"), 70);
    house->setOwner(RigOwner::House);
    const quint32 id = house->id();
    // Grand Hall keeps a copy of it as it was before anyone set it (a light by its definition).
    QByteArray plain;
    {
        QXmlStreamWriter w(&plain);
        house->saveXML(&w);
    }
    for (VenueCorrections::Venue &venue : v->m_venues)
        if (venue.name == b)
        {
            VenueRig::HouseFixture hf;
            hf.id = id;
            hf.name = house->name();
            hf.xml = plain;
            venue.rig.fixtures << hf;
        }
    // The show's unit set to Burst by hand: it needs nothing kept when the row goes.
    house->setBehaviourSetting(Fixture::HazardBurstBehaviour);
    QVERIFY(v->recordRig());
    K::HazardType row = K::newTypeFor(house);
    row.limitMs = 400;
    QVERIFY(k->setHazardTypes({ row }, k->hazardTypesGeneration()));
    QVERIFY(k->setHazardTypes({}, k->hazardTypesGeneration()));
    // Grand Hall's copy got the row's kind and limit all the same.
    const QByteArray copy = storedCopy(v, b, id);
    QVERIFY2(copy.contains("<BehavesAs>HazardBurst</BehavesAs>") && copy.contains("LimitMs=\"400\""),
             copy.constData());
}

void HazardArming_Test::undoingAClearRestoresTheVenueCopies()
{
    K *k = m_doc->outputRuleKeeper();
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    VenueCorrections *v = m_doc->programmer()->venueCorrections();
    v->setShowFile(dir.filePath(QStringLiteral("Show.qlcc")), false);
    const QString a = v->addVenue(QStringLiteral("Lincoln HS"));
    QVERIFY(v->setActiveVenue(a));
    Fixture *house = typedUnit(m_doc, QStringLiteral("House glitter"), QStringLiteral("Glitter Box"), 70);
    house->setOwner(RigOwner::House);
    house->setHazardKeep(400, true);
    QVERIFY(v->recordRig());
    QVERIFY(storedCopy(v, a, house->id()).contains("HazardKeep"));
    K::UnitKeep was;
    QVERIFY(k->clearUnitKeep(house->id(), &was));
    QVERIFY(!storedCopy(v, a, house->id()).contains("HazardKeep"));
    QVERIFY(k->restoreUnitKeep(house->id(), was));
    const QByteArray copy = storedCopy(v, a, house->id());
    QVERIFY2(copy.contains("LimitMs=\"400\"") && copy.contains("Lso=\"1\""), copy.constData());
}

void HazardArming_Test::undoingAClearRestoresEachCopysOwn()
{
    K *k = m_doc->outputRuleKeeper();
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    VenueCorrections *v = m_doc->programmer()->venueCorrections();
    v->setShowFile(dir.filePath(QStringLiteral("Show.qlcc")), false);
    const QString a = v->addVenue(QStringLiteral("Lincoln HS"));
    QVERIFY(v->setActiveVenue(a));
    const QString b = v->addVenue(QStringLiteral("Grand Hall"));
    Fixture *house = typedUnit(m_doc, QStringLiteral("House glitter"), QStringLiteral("Glitter Box"), 70);
    house->setOwner(RigOwner::House);
    // Grand Hall's copy (not the venue up now) keeps 500 ms and an LSO; the show's unit only the LSO.
    house->setHazardKeep(500, true);
    QByteArray stored;
    {
        QXmlStreamWriter w(&stored);
        house->saveXML(&w);
    }
    for (VenueCorrections::Venue &venue : v->m_venues)
        if (venue.name == b)
        {
            VenueRig::HouseFixture hf;
            hf.id = house->id();
            hf.name = house->name();
            hf.xml = stored;
            venue.rig.fixtures << hf;
        }
    house->setHazardKeep(0, true);
    K::UnitKeep was;
    QVERIFY(k->clearUnitKeep(house->id(), &was));
    QVERIFY2(k->hazardLog().join(QLatin1Char('\n')).contains(QStringLiteral("Grand Hall's copy: a 0.5 s Burst limit")),
             qPrintable(k->hazardLog().join(QLatin1Char('\n'))));
    QVERIFY(!v->houseFixtureCopy(b, house->id()).contains("HazardKeep"));
    QVERIFY(k->restoreUnitKeep(house->id(), was));
    const QByteArray copy = v->houseFixtureCopy(b, house->id());
    QVERIFY2(copy.contains("LimitMs=\"500\"") && copy.contains("Lso=\"1\""), copy.constData());
    QCOMPARE(house->hazardKeepLimitMs(), 0u);
    QVERIFY(house->hazardKeepLso());
}

void HazardArming_Test::aUnitsLimitsAreSetByHand()
{
    K *k = m_doc->outputRuleKeeper();
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    VenueCorrections *v = m_doc->programmer()->venueCorrections();
    v->setShowFile(dir.filePath(QStringLiteral("Show.qlcc")), false);
    const QString a = v->addVenue(QStringLiteral("Lincoln HS"));
    QVERIFY(v->setActiveVenue(a));
    const QString b = v->addVenue(QStringLiteral("Grand Hall"));
    Fixture *house = typedUnit(m_doc, QStringLiteral("House glitter"), QStringLiteral("Glitter Box"), 70);
    house->setOwner(RigOwner::House);
    house->setBehaviourSetting(Fixture::HazardBurstBehaviour);
    // Grand Hall's copy is stricter: 500 ms.
    house->setHazardKeep(500, false);
    QByteArray stored;
    {
        QXmlStreamWriter w(&stored);
        house->saveXML(&w);
    }
    for (VenueCorrections::Venue &venue : v->m_venues)
        if (venue.name == b)
        {
            VenueRig::HouseFixture hf;
            hf.id = house->id();
            hf.name = house->name();
            hf.xml = stored;
            venue.rig.fixtures << hf;
        }
    house->setHazardKeep(0, false);

    K::UnitLimits l;
    l.limitMs = 2000;
    l.clearanceMm = 4572.0;
    l.notes = QStringLiteral("Permit 12");
    QVERIFY(k->setUnitLimits(house->id(), l, false));
    QCOMPARE(k->effectiveLimitMs(house), 2000u);
    QVERIFY(k->unitLimits(house->id()) == l);
    QVERIFY(k->hazardLog().join(QLatin1Char('\n')).contains(QStringLiteral("House glitter's limits set by hand")));
    QByteArray copy = v->houseFixtureCopy(b, house->id());
    QVERIFY2(copy.contains("LimitMs=\"500\"") && copy.contains("ClearanceMm=\"4572.0\"") && copy.contains("Permit 12"),
             copy.constData());
    // Let go here: the copy follows.
    l.limitMs = 0;
    QVERIFY(l.looserThan(k->unitLimits(house->id())));
    QVERIFY(k->setUnitLimits(house->id(), l, true));
    copy = v->houseFixtureCopy(b, house->id());
    QVERIFY2(!copy.contains("LimitMs") && copy.contains("ClearanceMm"), copy.constData());

    // Refused: out of range, and while the show runs.
    K::UnitLimits bad = l;
    bad.limitMs = 5;
    QString why;
    QVERIFY(!k->setUnitLimits(house->id(), bad, true, &why));
    QVERIFY(!why.isEmpty());
    bad = l;
    bad.clearanceMm = qQNaN();
    QVERIFY(!k->setUnitLimits(house->id(), bad, true));
    m_doc->setMode(Doc::Operate);
    bad = l;
    bad.lso = true;
    QVERIFY(!k->setUnitLimits(house->id(), bad, true));
    m_doc->setMode(Doc::Design);
    QVERIFY(k->unitLimits(house->id()) == l);
}

void HazardArming_Test::aCopiesOnlyPinThatCannotBeWrittenIsRefused()
{
    K *k = m_doc->outputRuleKeeper();
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    VenueCorrections *v = m_doc->programmer()->venueCorrections();
    v->setShowFile(dir.filePath(QStringLiteral("Show.qlcc")), false);
    const QString a = v->addVenue(QStringLiteral("Lincoln HS"));
    QVERIFY(v->setActiveVenue(a));
    const QString b = v->addVenue(QStringLiteral("Grand Hall"));
    Fixture *house = typedUnit(m_doc, QStringLiteral("House glitter"), QStringLiteral("Glitter Box"), 70);
    house->setOwner(RigOwner::House);
    // Grand Hall keeps a copy of it as it was (not set by hand); the venue up now follows the show's.
    QByteArray plain;
    {
        QXmlStreamWriter w(&plain);
        house->saveXML(&w);
    }
    for (VenueCorrections::Venue &venue : v->m_venues)
        if (venue.name == b)
        {
            VenueRig::HouseFixture hf;
            hf.id = house->id();
            hf.name = house->name();
            hf.xml = plain;
            venue.rig.fixtures << hf;
        }
    QVERIFY(v->save());
    // The show's unit needs nothing kept (a Burst by hand, its own 0.3 s): only its copy does.
    house->setBehaviourSetting(Fixture::HazardBurstBehaviour);
    house->setHazardKeep(300, false);
    K::HazardType row = K::newTypeFor(house);
    row.limitMs = 400;
    QVERIFY(k->setHazardTypes({ row }, k->hazardTypesGeneration()));
    QVERIFY(QFile::remove(v->filePath()));
    QVERIFY(QDir().mkdir(v->filePath()));
    auto back = qScopeGuard([v]() { QDir().rmdir(v->filePath()); });
    QString why;
    QVERIFY(!k->setHazardTypes({}, k->hazardTypesGeneration(), &why));
    QVERIFY2(why.contains(QStringLiteral("could not be written")), qPrintable(why));
    QCOMPARE(k->hazardTypes().size(), 1);
}

void HazardArming_Test::aSaveAsThatCannotWriteTheVenuesIsSaid()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    VenueCorrections *v = m_doc->programmer()->venueCorrections();
    v->setShowFile(dir.filePath(QStringLiteral("Show.qlcc")), false);
    v->addVenue(QStringLiteral("Lincoln HS"));
    QVERIFY(v->save());
    // Saved As under a name whose venues file cannot be written.
    const QString other = dir.filePath(QStringLiteral("Other.qlcc"));
    QVERIFY(QDir().mkdir(VenueCorrections::sidecarPath(other)));
    QSignalSpy said(v, &VenueCorrections::storedCopiesUnsaved);
    v->setShowFile(other, false);
    QCOMPARE(said.count(), 1);
    QVERIFY(v->hasUnsavedRewrites());
}

void HazardArming_Test::undoingAClearFollowsAVenueRename()
{
    K *k = m_doc->outputRuleKeeper();
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    VenueCorrections *v = m_doc->programmer()->venueCorrections();
    v->setShowFile(dir.filePath(QStringLiteral("Show.qlcc")), false);
    const QString a = v->addVenue(QStringLiteral("Lincoln HS"));
    QVERIFY(v->setActiveVenue(a));
    const QString b = v->addVenue(QStringLiteral("Grand Hall"));
    const QString c = v->addVenue(QStringLiteral("Old Barn"));
    Fixture *house = typedUnit(m_doc, QStringLiteral("House glitter"), QStringLiteral("Glitter Box"), 70);
    house->setOwner(RigOwner::House);
    house->setHazardKeep(500, true);
    QByteArray stored;
    {
        QXmlStreamWriter w(&stored);
        house->saveXML(&w);
    }
    for (VenueCorrections::Venue &venue : v->m_venues)
        if (venue.name == b || venue.name == c)
        {
            VenueRig::HouseFixture hf;
            hf.id = house->id();
            hf.name = house->name();
            hf.xml = stored;
            venue.rig.fixtures << hf;
        }
    house->setHazardKeep(0, true);
    const std::shared_ptr<K::UnitKeep> was = k->clearUnitKeepTracked(house->id());
    QVERIFY(was != nullptr);
    // Renamed, and another removed, before the undo.
    QVERIFY(v->renameVenue(b, QStringLiteral("Big Hall")));
    for (int i = 0; i < v->m_venues.size(); ++i)
        if (v->m_venues.at(i).name == c)
            v->m_venues.removeAt(i--);
    QSignalSpy said(v, &VenueCorrections::storedCopiesUnsaved);
    QVERIFY(k->restoreUnitKeep(house->id(), *was));
    const QByteArray copy = v->houseFixtureCopy(QStringLiteral("Big Hall"), house->id());
    QVERIFY2(copy.contains("LimitMs=\"500\"") && copy.contains("Lso=\"1\""), copy.constData());
    const QString log = k->hazardLog().join(QLatin1Char('\n'));
    QVERIFY2(log.contains(QStringLiteral("not on the copy of Old Barn")), qPrintable(log));
    QCOMPARE(said.count(), 0);
}

/* House fixture @p house's copy put in venue @p venue as it is now (a
   member: VenueCorrections lets this test class read its venues) */
void HazardArming_Test::seedCopy(VenueCorrections *v, const QString &venue, Fixture *house)
{
    QByteArray xml;
    {
        QXmlStreamWriter w(&xml);
        house->saveXML(&w);
    }
    for (VenueCorrections::Venue &one : v->m_venues)
        if (one.name == venue)
        {
            VenueRig::HouseFixture hf;
            hf.id = house->id();
            hf.name = house->name();
            hf.xml = xml;
            one.rig.fixtures << hf;
        }
}

void HazardArming_Test::undoingAClearIgnoresRenamesBeforeIt()
{
    K *k = m_doc->outputRuleKeeper();
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    VenueCorrections *v = m_doc->programmer()->venueCorrections();
    v->setShowFile(dir.filePath(QStringLiteral("Show.qlcc")), false);
    const QString a = v->addVenue(QStringLiteral("Lincoln HS"));
    QVERIFY(v->setActiveVenue(a));
    Fixture *house = typedUnit(m_doc, QStringLiteral("House glitter"), QStringLiteral("Glitter Box"), 70);
    house->setOwner(RigOwner::House);
    // (a) "Gym" renamed "Gym 2024" (its copy 500 ms), then a new "Gym" (its copy an LSO), then Clear.
    v->addVenue(QStringLiteral("Gym"));
    house->setHazardKeep(500, false);
    seedCopy(v, QStringLiteral("Gym"), house);
    QVERIFY(v->renameVenue(QStringLiteral("Gym"), QStringLiteral("Gym 2024")));
    v->addVenue(QStringLiteral("Gym"));
    house->setHazardKeep(0, true);
    seedCopy(v, QStringLiteral("Gym"), house);
    std::shared_ptr<K::UnitKeep> was = k->clearUnitKeepTracked(house->id());
    QVERIFY(was != nullptr);
    QVERIFY(k->restoreUnitKeep(house->id(), *was));
    QByteArray gym = v->houseFixtureCopy(QStringLiteral("Gym"), house->id());
    QByteArray old = v->houseFixtureCopy(QStringLiteral("Gym 2024"), house->id());
    QVERIFY2(gym.contains("Lso=\"1\"") && !gym.contains("LimitMs"), gym.constData());
    QVERIFY2(old.contains("LimitMs=\"500\"") && !old.contains("Lso"), old.constData());
    QVERIFY(!k->hazardLog().join(QLatin1Char('\n')).contains(QStringLiteral("that venue is gone")));
    // (b) Hall renamed Main before a Clear, Main back to Hall after it.
    v->addVenue(QStringLiteral("Hall"));
    house->setHazardKeep(300, false);
    seedCopy(v, QStringLiteral("Hall"), house);
    QVERIFY(v->renameVenue(QStringLiteral("Hall"), QStringLiteral("Main")));
    house->setHazardKeep(0, true);
    was = k->clearUnitKeepTracked(house->id());
    QVERIFY(was != nullptr);
    QVERIFY(v->renameVenue(QStringLiteral("Main"), QStringLiteral("Hall")));
    QVERIFY(k->restoreUnitKeep(house->id(), *was));
    const QByteArray hall = v->houseFixtureCopy(QStringLiteral("Hall"), house->id());
    QVERIFY2(hall.contains("LimitMs=\"300\""), hall.constData());
    QVERIFY(!k->hazardLog().join(QLatin1Char('\n')).contains(QStringLiteral("that venue is gone")));
}

void HazardArming_Test::aNeverSavedShowOwesWithoutAFailedWrite()
{
    VenueCorrections *v = m_doc->programmer()->venueCorrections();
    // No show file yet: a rewrite is owed to the first save, but nothing failed.
    const QString a = v->addVenue(QStringLiteral("Lincoln HS"));
    QVERIFY(v->setActiveVenue(a));
    Fixture *house = typedUnit(m_doc, QStringLiteral("House glitter"), QStringLiteral("Glitter Box"), 70);
    house->setOwner(RigOwner::House);
    seedCopy(v, a, house);
    QVERIFY(v->rewriteHouseFixture(house->id(), [](const QByteArray &xml) { return xml + " "; }) > 0);
    QVERIFY(v->hasUnsavedRewrites());
    QVERIFY(!v->venuesWriteFailed());
    // A new show: held saves and owed writes zeroed.
    v->holdSaves();
    v->reset();
    QCOMPARE(v->m_holdSaves, 0);
    QVERIFY(!v->m_savePending && !v->hasUnsavedRewrites());
}

void HazardArming_Test::aRenameKeepsTheAssignment()
{
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    const quint32 sl = k->addSpotter(QStringLiteral("SL pyro"));
    QVERIFY(k->setSpottersOf(jet, { sl }));
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(k->setSpotterHeld(sl, true));
    QCOMPARE(k->hazardHoldCall(jet), K::CallReady);
    const int disarms = int(k->hazardLog().filter(QStringLiteral("Disarmed")).size());
    QVERIFY(k->renameSpotter(sl, QStringLiteral(" Stage left  pyro ")));
    // The same spotter: their hazard, their hold and their READY kept.
    QCOMPARE(k->spottersOf(jet), QList<quint32>({ sl }));
    QCOMPARE(k->spotterName(sl), QStringLiteral("Stage left pyro"));
    QCOMPARE(k->spotterId(QStringLiteral("SL pyro")), K::kNoSpotter);
    QCOMPARE(k->spotterId(QStringLiteral("stage LEFT pyro")), sl);
    QCOMPARE(k->holdNameFor(jet), QStringLiteral("the Stage left pyro phone"));
    QVERIFY(k->isSpotterHeld(sl));
    QCOMPARE(k->hazardHoldCall(jet), K::CallReady);
    QCOMPARE(int(k->hazardLog().filter(QStringLiteral("Disarmed")).size()), disarms);
    go();                                   // the blast
    k->renewSpotterHold(sl);
    waitForCheck();
    k->renewSpotterHold(sl);
    tick(1);
    QCOMPARE(at("CO2 jet"), 255);
    QVERIFY(k->setSpotterHeld(sl, false));
    m_doc->setMode(Doc::Design);
    // Saved by id: loaded, the assignment is the same spotter's.
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    {
        QXmlStreamWriter w(&buf);
        k->saveXML(&w);
    }
    const QByteArray xml = buf.data();
    QVERIFY2(xml.contains(QStringLiteral("<Person Id=\"%1\" Name=\"Stage left pyro\" Token=").arg(sl).toUtf8()),
             xml.constData());
    QVERIFY2(xml.contains(QStringLiteral("<Hazard Fixture=\"%1\" Spotters=\"%2\"/>").arg(jet).arg(sl).toUtf8()),
             xml.constData());
    QVERIFY(k->setSpotterPlan(emptyPlan(k)));
    QVERIFY(k->spotterPeople().isEmpty());
    QXmlStreamReader r(xml);
    QVERIFY(r.readNextStartElement());
    k->loadXML(r);
    QCOMPARE(k->spottersOf(jet), QList<quint32>({ sl }));
    QCOMPARE(k->spotterName(sl), QStringLiteral("Stage left pyro"));
    // A name taken, or the Board operator's, is refused.
    const quint32 ds = k->addSpotter(QStringLiteral("DS pyro"));
    QVERIFY(ds != K::kNoSpotter && ds != sl);
    QVERIFY(!k->renameSpotter(ds, QStringLiteral("stage left PYRO")));
    QVERIFY(!k->renameSpotter(ds, QStringLiteral("Board operator")));
    QCOMPARE(k->addSpotter(QStringLiteral("DS PYRO")), K::kNoSpotter);
    QCOMPARE(k->spotterName(ds), QStringLiteral("DS pyro"));
}

void HazardArming_Test::aSpottersQrTokenIsTiedToTheId()
{
    K *k = m_doc->outputRuleKeeper();
    const quint32 sl = k->addSpotter(QStringLiteral("SL pyro"));
    const quint32 sr = k->addSpotter(QStringLiteral("SR pyro"));
    QVERIFY(sl != K::kNoSpotter && sr != K::kNoSpotter);
    const QString slToken = k->spotterToken(sl), srToken = k->spotterToken(sr);
    // 128 random bits, hex; one each.
    QVERIFY2(QRegularExpression(QStringLiteral("^[0-9a-f]{32}$")).match(slToken).hasMatch(), qPrintable(slToken));
    QVERIFY(slToken != srToken);
    QVERIFY(k->spotterTokenMatches(sl, slToken));
    // The token and the id go together: one spotter's secret opens nobody else.
    QVERIFY(!k->spotterTokenMatches(sr, slToken));
    QVERIFY(!k->spotterTokenMatches(sl, srToken));
    QVERIFY(!k->spotterTokenMatches(sl, QString()));
    QVERIFY(!k->spotterTokenMatches(sl, slToken.left(20)));
    QVERIFY(!k->spotterTokenMatches(sl, slToken + QLatin1Char('0')));
    // Never the Board operator's, never an id nobody has.
    QVERIFY(!k->spotterTokenMatches(K::kBoardOperator, QString()));
    QVERIFY(!k->spotterTokenMatches(K::kBoardOperator, slToken));
    QVERIFY(!k->spotterTokenMatches(K::kNoSpotter, slToken));
    QVERIFY(k->spotterToken(K::kBoardOperator).isEmpty());
    // A rename keeps it: the printed card still works.
    QVERIFY(k->renameSpotter(sl, QStringLiteral("Stage left pyro")));
    QCOMPARE(k->spotterToken(sl), slToken);
    QVERIFY(k->spotterTokenMatches(sl, slToken));
    // Saved by id, loaded the same.
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    {
        QXmlStreamWriter w(&buf);
        k->saveXML(&w);
    }
    const QByteArray xml = buf.data();
    QVERIFY2(xml.contains(QStringLiteral("Token=\"%1\"").arg(slToken).toUtf8()), xml.constData());
    QVERIFY(k->setSpotterPlan(emptyPlan(k)));
    QVERIFY(!k->spotterTokenMatches(sl, slToken));
    {
        QXmlStreamReader r(xml);
        QVERIFY(r.readNextStartElement());
        k->loadXML(r);
    }
    QVERIFY(k->spotterTokenMatches(sl, slToken));
    QVERIFY(k->spotterTokenMatches(sr, srToken));
    // A lost card: a new token, the old one stops working, the other's stays.
    K::SpotterPlan p = k->spotterPlan();
    QVERIFY(p.reissueToken(sl));
    QVERIFY(!p.reissueToken(K::kBoardOperator));
    QVERIFY(k->setSpotterPlan(p));
    QVERIFY(!k->spotterTokenMatches(sl, slToken));
    QVERIFY(k->spotterTokenMatches(sl, k->spotterToken(sl)));
    QVERIFY(k->spotterTokenMatches(sr, srToken));
    // Removed: the secret goes with them, and a new person of that name is no one's old card.
    const QString newSl = k->spotterToken(sl);
    QVERIFY(k->removeSpotter(sl));
    QVERIFY(!k->spotterTokenMatches(sl, newSl));
    const quint32 again = k->addSpotter(QStringLiteral("Stage left pyro"));
    QVERIFY(again != sl);
    QVERIFY(!k->spotterTokenMatches(again, newSl));
    QVERIFY(!k->spotterTokenMatches(again, slToken));
    // A show from before H2 (a Person with no Token) gets one on load, and it is kept on Save.
    const QByteArray old("<OutputRuleSettings><Spotters Next=\"5\"><Person Id=\"4\" Name=\"LSO\"/></Spotters>"
                         "</OutputRuleSettings>");
    QXmlStreamReader r(old);
    QVERIFY(r.readNextStartElement());
    k->loadXML(r);
    QCOMPARE(k->spotterId(QStringLiteral("LSO")), quint32(4));
    QCOMPARE(k->spotterToken(4).size(), 32);
}

void HazardArming_Test::phonesNeedAPinAndAreSaved()
{
    K *k = m_doc->outputRuleKeeper();
    const quint32 sl = k->addSpotter(QStringLiteral("SL pyro"));
    QVERIFY(sl != K::kNoSpotter);
    QVERIFY(!k->spotterPhones());
    K::SpotterPlan p = k->spotterPlan();
    p.phones = true;
    // No PIN: refused (said), not just warned; nothing changed.
    QVERIFY(!m_doc->operateSettings()->hasPin());
    QString why;
    QVERIFY(!k->setSpotterPlan(p, &why));
    QVERIFY2(why.contains(QStringLiteral("PIN")), qPrintable(why));
    QVERIFY(!k->spotterPhones());
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));
    QVERIFY(k->setSpotterPlan(p, &why));
    QVERIFY(k->spotterPhones());
    // Saved with the show, and loaded back.
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    {
        QXmlStreamWriter w(&buf);
        k->saveXML(&w);
    }
    const QByteArray xml = buf.data();
    QVERIFY2(xml.contains("Phones=\"1\""), xml.constData());
    K::SpotterPlan none = emptyPlan(k);
    none.phones = false;
    QVERIFY(k->setSpotterPlan(none));
    QVERIFY(!k->spotterPhones());
    QXmlStreamReader r(xml);
    QVERIFY(r.readNextStartElement());
    k->loadXML(r);
    QVERIFY(k->spotterPhones());
    // With phones on and the PIN since taken off, a plan edit is refused again (fail closed).
    m_doc->operateSettings()->setPin(QString());
    QVERIFY(!k->renameSpotter(sl, QStringLiteral("Stage left")));
    QCOMPARE(k->spotterName(sl), QStringLiteral("SL pyro"));
}

void HazardArming_Test::aCopyOfTheShowHasItsOwnIdentity()
{
    K *k = m_doc->outputRuleKeeper();
    const quint32 sl = k->addSpotter(QStringLiteral("SL pyro"));
    const quint32 sr = k->addSpotter(QStringLiteral("SR pyro"));
    const QString show = k->spotterShowId(), slToken = k->spotterToken(sl);
    QVERIFY2(QRegularExpression(QStringLiteral("^[0-9a-f]{16}$")).match(show).hasMatch(), qPrintable(show));
    QVERIFY(k->spotterShowMatches(show));
    QVERIFY(!k->spotterShowMatches(QString()));
    QVERIFY(!k->spotterShowMatches(QStringLiteral("0123456789abcdef")));
    auto saved = [k]() {
        QBuffer buf;
        buf.open(QIODevice::WriteOnly);
        {
            QXmlStreamWriter w(&buf);
            k->saveXML(&w);
        }
        return QString::fromUtf8(buf.data());
    };
    const QString xml = saved();
    QVERIFY2(xml.contains(QStringLiteral("Show=\"%1\"").arg(show)), qPrintable(xml));
    // A copy is written with its own show id and tokens; the show keeps its own.
    k->beginCopySave();
    const QString copy = saved();
    k->endCopySave();
    QVERIFY2(!copy.contains(show) && !copy.contains(slToken), qPrintable(copy));
    QVERIFY(copy.contains(QStringLiteral("Show=\"")) && copy.contains(QStringLiteral("Token=\"")));
    QCOMPARE(k->spotterShowId(), show);
    QVERIFY(k->spotterTokenMatches(sl, slToken));
    QCOMPARE(saved(), xml);
    // Two copies are two shows.
    k->beginCopySave();
    const QString copy2 = saved();
    k->endCopySave();
    QVERIFY(copy2 != copy);
    // Save As: new tokens for everyone and a new show id; the old cards pair nobody.
    const QString srToken = k->spotterToken(sr);
    QVERIFY(k->renewSpotterIdentity());
    QVERIFY(k->spotterShowId() != show);
    QVERIFY(!k->spotterTokenMatches(sl, slToken) && !k->spotterTokenMatches(sr, srToken));
    QVERIFY(k->spotterToken(sl) != k->spotterToken(sr));
    // Loaded: a token that is not 32 hex digits, or shared, is made new (the card is dead); a show id
    // that is not 16 hex is made new.
    const QString good = QStringLiteral("0123456789abcdef0123456789abcdef");
    const QByteArray bad = QStringLiteral(
        "<OutputRuleSettings><Spotters Next=\"9\" Show=\"zz\">"
        "<Person Id=\"3\" Name=\"A\" Token=\"%1\"/>"
        "<Person Id=\"4\" Name=\"B\" Token=\"%1\"/>"
        "<Person Id=\"5\" Name=\"C\" Token=\"a&amp;b#c|dddddddddddddddddddddd\"/>"
        "<Person Id=\"6\" Name=\"D\" Token=\"0123456789ABCDEF0123456789ABCDEF\"/>"
        "</Spotters></OutputRuleSettings>").arg(good).toUtf8();
    QXmlStreamReader r(bad);
    QVERIFY(r.readNextStartElement());
    k->loadXML(r);
    QVERIFY(k->spotterTokenMatches(3, good));          // the first keeps it
    for (quint32 id : { 4u, 5u, 6u })
    {
        QVERIFY2(K::validToken(k->spotterToken(id)), qPrintable(k->spotterToken(id)));
        QVERIFY(k->spotterToken(id) != good);
    }
    QVERIFY(k->spotterToken(4) != k->spotterToken(5));
    QVERIFY2(QRegularExpression(QStringLiteral("^[0-9a-f]{16}$")).match(k->spotterShowId()).hasMatch(),
             qPrintable(k->spotterShowId()));
    QVERIFY(k->spotterShowId() != QStringLiteral("zz"));
}

void HazardArming_Test::aCopysIdentityIsTakenOnlyOnceWritten()
{
    K *k = m_doc->outputRuleKeeper();
    const quint32 sl = k->addSpotter(QStringLiteral("SL pyro"));
    const quint32 sr = k->addSpotter(QStringLiteral("SR pyro"));
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("2468")));
    K::SpotterPlan plan = k->spotterPlan();
    plan.phones = true;
    // Checked as it would be applied: phones need a PIN, to come or set.
    QVERIFY2(k->spotterPlanProblem(plan, false).contains(QStringLiteral("PIN")),
             qPrintable(k->spotterPlanProblem(plan, false)));
    QVERIFY(k->spotterPlanProblem(plan, true).isEmpty());
    QVERIFY(k->setSpotterPlan(plan));
    // A stale plan, two spotters of one name: what setSpotterPlan() would say, before anything changes.
    QVERIFY(k->spotterPlanProblem(plan, true).contains(QStringLiteral("changed since")));
    K::SpotterPlan twice = k->spotterPlan();
    twice.people[1].name = QStringLiteral("sl PYRO");
    QVERIFY(k->spotterPlanProblem(twice, true).contains(QStringLiteral("Two spotters")));
    QCOMPARE(k->spotterName(sr), QStringLiteral("SR pyro"));

    auto saved = [k]() {
        QBuffer buf;
        buf.open(QIODevice::WriteOnly);
        {
            QXmlStreamWriter w(&buf);
            k->saveXML(&w);
        }
        return QString::fromUtf8(buf.data());
    };
    const QString show = k->spotterShowId(), slToken = k->spotterToken(sl), srToken = k->spotterToken(sr);
    // Nothing written as a copy: nothing to take.
    QString why;
    QVERIFY(!k->adoptCopyIdentity(&why));
    QVERIFY(!why.isEmpty());
    QCOMPARE(k->spotterShowId(), show);
    // Written (Save As): the show takes exactly what the copy has, and the old cards pair nobody.
    k->beginCopySave();
    const QString copy = saved();
    QCOMPARE(k->spotterShowId(), show);                 // nothing taken while it is written
    QVERIFY(k->adoptCopyIdentity(&why));
    k->endCopySave();
    QVERIFY(k->spotterShowId() != show);
    QVERIFY(!k->spotterTokenMatches(sl, slToken) && !k->spotterTokenMatches(sr, srToken));
    QCOMPARE(saved(), copy);

    // Opened with phones on and no show id in the file: one is made, owed to the file.
    auto load = [k](const QString &spotters) {
        const QByteArray xml = QStringLiteral("<OutputRuleSettings>%1</OutputRuleSettings>").arg(spotters).toUtf8();
        QXmlStreamReader r(xml);
        r.readNextStartElement();
        k->loadXML(r);
    };
    const QString good = QStringLiteral("0123456789abcdef0123456789abcdef");
    const QString person = QStringLiteral("<Person Id=\"3\" Name=\"A\" Token=\"%1\"/>").arg(good);
    load(QStringLiteral("<Spotters Next=\"4\" Phones=\"1\">%1</Spotters>").arg(person));
    QVERIFY(k->identityMadeAtLoad());
    m_doc->resetModified();                             // the app: opened, not changed ...
    k->noteIdentityMadeAtLoad();                        // ... but this is owed
    QVERIFY(m_doc->isModified());
    QVERIFY(k->qrRotationUnsaved());
    // A token not valid in the file is made new: owed too.
    load(QStringLiteral("<Spotters Next=\"4\" Phones=\"1\" Show=\"0123456789abcdef\">"
                        "<Person Id=\"3\" Name=\"A\" Token=\"zz\"/></Spotters>"));
    QVERIFY(k->identityMadeAtLoad());
    // All there and valid: nothing owed, nothing said.
    load(QStringLiteral("<Spotters Next=\"4\" Phones=\"1\" Show=\"0123456789abcdef\">%1</Spotters>").arg(person));
    QVERIFY(!k->identityMadeAtLoad());
    m_doc->resetModified();
    k->noteIdentityMadeAtLoad();
    QVERIFY(!m_doc->isModified());
    QVERIFY(!k->qrRotationUnsaved());
    // Phones off: no card was printed from it, so nothing is owed.
    load(QStringLiteral("<Spotters Next=\"4\">%1</Spotters>").arg(person));
    QVERIFY(!k->identityMadeAtLoad());
}

void HazardArming_Test::showReviewFollowsThePhoneNetworkAndAnUnsavedQr()
{
    K *k = m_doc->outputRuleKeeper();
    ShowWebAccess *web = m_doc->webAccess();
    auto off = qScopeGuard([]() { ShowWebAccess::setTestNetworks(QStringList(), QStringList()); });
    auto findings = [this]() {
        ShowReview::Options o;
        o.checks = QStringList() << QStringLiteral("FIX-22");
        o.record = false;
        QStringList got;
        for (const ReviewFinding &f : m_doc->showReview()->run(o).findings)
            got << f.check + QLatin1Char(':') + QString::number(int(f.severity)) + QLatin1Char(':') + f.message;
        return got.join(QLatin1Char('\n'));
    };
    const quint32 sl = k->addSpotter(QStringLiteral("SL pyro"));
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("2468")));
    K::SpotterPlan plan = k->spotterPlan();
    plan.phones = true;
    QVERIFY(k->setSpotterPlan(plan));
    web->setEnabled(true);
    web->setNetwork(true);
    // No show network is known (a USB-DMX or sACN-only rig): the QRs point at the default route, said (SF-1).
    ShowWebAccess::setTestNetworks({ QStringLiteral("192.168.1.20") }, QStringList());
    QVERIFY2(web->showNetworks().isEmpty(), "the test show has a rig network");
    QVERIFY2(findings().contains(QStringLiteral("FIX-22:1:No show network is known")) &&
                 findings().contains(QStringLiteral("192.168.1.20")), qPrintable(findings()));
    // This computer is on 192.168.1.x, the show network is 172.18.2.x: the QRs go the wrong way (S4).
    ShowWebAccess::setTestNetworks({ QStringLiteral("192.168.1.20") }, { QStringLiteral("172.18.2.0/24") });
    QVERIFY(web->phoneHostOffShowNetwork());
    QVERIFY2(findings().contains(QStringLiteral("FIX-22:1:The spotters' QRs point at 192.168.1.20, which is not "
                                                "on the show network (172.18.2.0/24)")), qPrintable(findings()));
    // On the show network: said no more.
    ShowWebAccess::setTestNetworks({ QStringLiteral("172.18.2.10"), QStringLiteral("192.168.1.20") },
                                   { QStringLiteral("172.18.2.0/24") });
    QCOMPARE(web->phoneHost(), QStringLiteral("172.18.2.10"));
    QCOMPARE(web->showNetworkHost(), QStringLiteral("172.18.2.10"));
    QVERIFY(!web->phoneHostOffShowNetwork());
    QVERIFY2(!findings().contains(QStringLiteral("QRs point at")), qPrintable(findings()));
    // Show-network-only with no address there: no address a phone can reach (N4).
    ShowWebAccess::setTestNetworks({ QStringLiteral("192.168.1.20") }, { QStringLiteral("172.18.2.0/24") });
    web->setReach(ShowWebAccess::ShowNetworkOnly);
    QVERIFY(web->phoneBaseUrl().isEmpty());
    QVERIFY2(findings().contains(QStringLiteral("has no address a phone can reach")), qPrintable(findings()));
    // Web access failed to start (N4).
    ShowWebAccess::setTestNetworks({ QStringLiteral("172.18.2.10") }, { QStringLiteral("172.18.2.0/24") });
    web->setStatus(ShowWebAccess::Failed, QString(), QStringLiteral("Address in use"));
    QVERIFY2(findings().contains(QStringLiteral("did not start")), qPrintable(findings()));
    web->setStatus(ShowWebAccess::Off, QString());
    // A replaced QR not saved yet (S3): said until the show is saved.
    QVERIFY(!k->qrRotationUnsaved());
    m_doc->resetModified();
    K::SpotterPlan p = k->spotterPlan();
    QVERIFY(p.reissueToken(sl));
    QVERIFY(k->setSpotterPlan(p));
    QVERIFY(k->qrRotationUnsaved());
    QVERIFY2(findings().contains(QStringLiteral("FIX-22:1:A spotter's QR was replaced but the show is not saved")),
             qPrintable(findings()));
    m_doc->resetModified();                    // saved
    QVERIFY(!k->qrRotationUnsaved());
    QVERIFY2(!findings().contains(QStringLiteral("QR was replaced")), qPrintable(findings()));
    // The next unrelated edit does not bring the old warning back (SF-3).
    m_doc->setModified();
    QVERIFY(m_doc->isModified());
    QVERIFY(!k->qrRotationUnsaved());
    QVERIFY2(!findings().contains(QStringLiteral("QR was replaced")), qPrintable(findings()));
    // And File ▸ New forgets it too.
    K::SpotterPlan p2 = k->spotterPlan();
    QVERIFY(p2.reissueToken(sl));
    QVERIFY(k->setSpotterPlan(p2));
    QVERIFY(k->qrRotationUnsaved());
    m_doc->clearContents();
    m_doc->setModified();
    QVERIFY(!k->qrRotationUnsaved());
}

void HazardArming_Test::aReassignmentNeedsFreshPresses()
{
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    const quint32 sl = k->addSpotter(QStringLiteral("SL pyro"));
    const quint32 sr = k->addSpotter(QStringLiteral("SR pyro"));
    QVERIFY(k->setSpottersOf(jet, { sl }));
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(k->setSpotterHeld(sl, true));
    QCOMPARE(k->hazardHoldCall(jet), K::CallReady);
    // SR joins the jet's list: every hazard disarmed, SL's hold no longer counts.
    QVERIFY(k->setSpottersOf(jet, { sl, sr }));
    QVERIFY(k->hazardLog().join(QLatin1Char('\n')).contains(QStringLiteral("Disarmed: the spotters changed")));
    QVERIFY(!k->isSpotterHeld(sl));
    QVERIFY(k->spotterMustLetGo(sl));
    k->updateHazardCall();
    /* Called again: SL's hold was let go by the change (its lease closed),
       so their old press counts for nothing; a down said again (a phone's
       press in flight) is no fresh press. */
    QVERIFY(k->hazardHoldCall(jet) != K::CallReady);
    QVERIFY(k->hazardHoldCallFor(jet, sl) != K::CallReady);
    QVERIFY(!k->setSpotterHeld(sl, true));
    QVERIFY(k->spotterMustLetGo(sl));
    QVERIFY(k->setSpotterHeld(sr, true));
    QCOMPARE(k->hazardHoldCallFor(jet, sr), K::CallReady);
    QVERIFY(k->hazardHoldCall(jet) != K::CallReady);
    // SL lifts and presses again: READY, and the GO fires it.
    QVERIFY(k->setSpotterHeld(sl, false));
    QVERIFY(k->setSpotterHeld(sl, true));
    QCOMPARE(k->hazardHoldCall(jet), K::CallReady);
    go();
    k->renewSpotterHold(sl);
    k->renewSpotterHold(sr);
    waitForCheck();
    k->renewSpotterHold(sl);
    k->renewSpotterHold(sr);
    tick(1);
    QCOMPARE(at("CO2 jet"), 255);
    QVERIFY(k->setSpotterHeld(sl, false));
    QVERIFY(k->setSpotterHeld(sr, false));
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::anUnmappedHazardNeverFires()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    auto fix22 = [this]() {
        ShowReview::Options o;
        o.checks = QStringList() << QStringLiteral("FIX-22");
        o.record = false;
        QStringList got;
        for (const ReviewFinding &f : m_doc->showReview()->run(o).findings)
            got << QString::number(int(f.severity)) + QLatin1Char(':') + f.message + QLatin1Char('@') + f.jump;
        return got;
    };
    auto stopList = [this]() {
        ShowControl::Request stop;
        stop.command = ShowControl::Stop;
        stop.chaser = m_chaser->id();
        m_doc->showControl()->execute(stop);
        tick(3);
        QCoreApplication::processEvents();
    };
    // Each way a hazard can be left with nobody who can hold it.
    for (int round = 0; round < 3; ++round)
    {
        QString expect;
        if (round == 0)
        {
            // An empty list.
            QVERIFY(k->setSpottersOf(jet, {}));
            QVERIFY(k->spottersOf(jet).isEmpty());
            expect = QStringLiteral("2:NO SPOTTER on CO2 jet: it never fires");
        }
        else if (round == 1)
        {
            // A spotter the show does not have (a hand-edited or newer show).
            const QByteArray xml = QStringLiteral("<OutputRuleSettings><Spotters Next=\"50\"/>"
                                                  "<Hazard Fixture=\"%1\" Spotters=\"0,42\"/></OutputRuleSettings>")
                                       .arg(jet).toUtf8();
            QXmlStreamReader r(xml);
            QVERIFY(r.readNextStartElement());
            k->loadXML(r);
            k->rebuild();
            QCOMPARE(k->spottersOf(jet), QList<quint32>({ K::kBoardOperator, 42 }));
            QVERIFY(!k->spotterHasHoldId(42));
            QCOMPARE(k->holdNameFor(jet), QStringLiteral("Hazard hold and no spotter who can hold it"));
            expect = QStringLiteral("2:Cues fire CO2 jet (a spotter no longer in the show), but that spotter "
                                    "has no hold");
        }
        else
        {
            // Its only spotter removed from the show.
            QVERIFY(k->setSpotterPlan(emptyPlan(k)));
            const quint32 sl = k->addSpotter(QStringLiteral("SL pyro"));
            QVERIFY(k->setSpottersOf(jet, { sl }));
            QVERIFY(k->removeSpotter(sl));
            QVERIFY(k->spottersOf(jet).isEmpty());
            expect = QStringLiteral("2:NO SPOTTER on CO2 jet: it never fires");
        }
        const QStringList got = fix22();
        QVERIFY2(got.filter(expect).size() == 1, qPrintable(got.join('\n')));
        QVERIFY2(got.filter(expect).first().endsWith(QStringLiteral("@hazards")), qPrintable(got.join('\n')));
        // This desk's Hazard hold never fires it.
        m_doc->setMode(Doc::Operate);
        go();
        waitForCheck();
        QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
        QVERIFY(k->hazardHoldCall(jet) != K::CallReady);
        go();
        waitForCheck();
        QCOMPARE(at("CO2 jet"), 0);
        QVERIFY(!k->hazardLive(jet));
        QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
        stopList();
        m_doc->setMode(Doc::Design);
    }
}

void HazardArming_Test::anOldShowMigrates()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    Fixture *flame = addBurst("Flame left", 10);
    QVERIFY(flame != nullptr);
    k->rebuild();
    // A show saved before H1: a spotter name per hazard (board Q403 A).
    const QByteArray old = QStringLiteral("<OutputRuleSettings><Spotter Fixture=\"%1\" Name=\"SR pyro\"/>"
                                          "<Spotter Fixture=\"%2\" Name=\"SL pyro\"/></OutputRuleSettings>")
                               .arg(jet).arg(flame->id()).toUtf8();
    QXmlStreamReader r(old);
    QVERIFY(r.readNextStartElement());
    k->loadXML(r);
    k->rebuild();
    // A spotter each, in the order their holds had (by name), a list of one.
    QCOMPARE(k->spotters(), QStringList({ QStringLiteral("SL pyro"), QStringLiteral("SR pyro") }));
    const quint32 sl = k->spotterId(QStringLiteral("SL pyro")), sr = k->spotterId(QStringLiteral("SR pyro"));
    QVERIFY(sl != K::kNoSpotter && sr != K::kNoSpotter && sl != sr);
    QCOMPARE(k->spottersOf(jet), QList<quint32>({ sr }));
    QCOMPARE(k->spottersOf(flame->id()), QList<quint32>({ sl }));
    // "Hazard hold (this desk)" -- no spotter line -- is the Board operator.
    QCOMPARE(k->spottersOf(named("Hazer")->id()), QList<quint32>({ K::kBoardOperator }));
    QCOMPARE(k->holdNameFor(jet), QStringLiteral("the SR pyro phone"));
    // It fires as it did: on the SR phone, never this desk's Hazard hold.
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    QCOMPARE(k->hazardHoldCall(jet), K::CallStandby);
    QVERIFY(k->setSpotterHeld(sr, true));
    QCOMPARE(k->hazardHoldCall(jet), K::CallReady);
    go();
    k->renewSpotterHold(sr);
    waitForCheck();
    k->renewSpotterHold(sr);
    tick(1);
    QCOMPARE(at("CO2 jet"), 255);
    QVERIFY(k->setSpotterHeld(sr, false));
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);

    // Saved both ways: the lists by id, and a spotter line a build before H1 reads.
    QVERIFY(k->setSpottersOf(flame->id(), { K::kBoardOperator, sl }));
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    {
        QXmlStreamWriter w(&buf);
        k->saveXML(&w);
    }
    const QString xml = QString::fromUtf8(buf.data());
    QVERIFY2(xml.contains(QStringLiteral("<Person Id=\"%1\" Name=\"SR pyro\" Token=").arg(sr)), qPrintable(xml));
    QVERIFY2(xml.contains(QStringLiteral("<Hazard Fixture=\"%1\" Spotters=\"%2\"/>").arg(jet).arg(sr)), qPrintable(xml));
    QVERIFY2(xml.contains(QStringLiteral("<Spotter Fixture=\"%1\" Name=\"SR pyro\"/>").arg(jet)), qPrintable(xml));
    QVERIFY2(xml.contains(QStringLiteral("<Hazard Fixture=\"%1\" Spotters=\"0,%2\"/>").arg(flame->id()).arg(sl)),
             qPrintable(xml));
    QVERIFY2(xml.contains(QStringLiteral("<Spotter Fixture=\"%1\" Name=\"All of: Board operator + SL pyro\"/>")
                              .arg(flame->id())),
             qPrintable(xml));
    /* What a build before H1 reads: only its spotter lines. A list of one
       is the same spotter as before; a list of several is one name no
       spotter has -- never by that build's desk Hazard hold alone. Saved
       again by that build and opened here (the safety re-review S1): the
       words are read back as the list, never as a person a phone could
       pick. */
    QString before = xml;
    before.remove(QRegularExpression(QStringLiteral("<Spotters[^>]*/>|<Spotters[^>]*>.*</Spotters>|<Hazard [^>]*/>")));
    QVERIFY2(!before.contains(QStringLiteral("<Hazard ")) && !before.contains(QStringLiteral("<Person ")),
             qPrintable(before));
    QXmlStreamReader r2(before.toUtf8());
    QVERIFY(r2.readNextStartElement());
    k->loadXML(r2);
    k->rebuild();
    QCOMPARE(k->spotterOf(jet), QStringLiteral("SR pyro"));
    const quint32 sl2 = k->spotterId(QStringLiteral("SL pyro"));
    QVERIFY(sl2 != K::kNoSpotter);
    QCOMPARE(k->spottersOf(flame->id()), QList<quint32>({ K::kBoardOperator, sl2 }));
    QCOMPARE(k->spotters(), QStringList({ QStringLiteral("SL pyro"), QStringLiteral("SR pyro") }));
    for (const K::Spotter &p : k->spotterPeople())
        QVERIFY2(!p.name.contains(QStringLiteral("All of")), qPrintable(p.name));
    // A list of nobody, and one naming a spotter that was gone: never fires.
    const QByteArray none = QStringLiteral("<OutputRuleSettings><Spotter Fixture=\"%1\" Name=\"(no spotter: never fires)\"/>"
                                           "<Spotter Fixture=\"%2\" Name=\"All of: SL pyro + (gone)\"/></OutputRuleSettings>")
                                .arg(jet).arg(flame->id()).toUtf8();
    QXmlStreamReader r3(none);
    QVERIFY(r3.readNextStartElement());
    k->loadXML(r3);
    QVERIFY(k->spottersOf(jet).isEmpty());
    QVERIFY(k->spottersOf(flame->id()).isEmpty());
    QVERIFY(k->spotterPeople().isEmpty());
    QCOMPARE(k->spotterId(QStringLiteral("(no spotter: never fires)")), K::kNoSpotter);
}

void HazardArming_Test::spotterNamesAreEachOnesOwn()
{
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    Fixture *flame = addBurst("Flame left", 10);
    QVERIFY(flame != nullptr);
    k->rebuild();
    // An older show with two names that differ only by case.
    const QByteArray old = QStringLiteral("<OutputRuleSettings><Spotter Fixture=\"%1\" Name=\"SL pyro\"/>"
                                          "<Spotter Fixture=\"%2\" Name=\"SL Pyro\"/></OutputRuleSettings>")
                               .arg(jet).arg(flame->id()).toUtf8();
    QXmlStreamReader r(old);
    QVERIFY(r.readNextStartElement());
    k->loadXML(r);
    const QList<K::Spotter> people = k->spotterPeople();
    QCOMPARE(people.size(), 2);
    QVERIFY2(people.at(0).name.compare(people.at(1).name, Qt::CaseInsensitive) != 0,
             qPrintable(people.at(0).name + QLatin1Char('|') + people.at(1).name));
    // Each hazard keeps its own person; a phone picking a name gets that one.
    const quint32 a = k->spottersOf(jet).value(0), b = k->spottersOf(flame->id()).value(0);
    QVERIFY(a != b);
    QCOMPARE(k->spotterId(k->spotterName(a)), a);
    QCOMPARE(k->spotterId(k->spotterName(b)), b);
    // A person called "Board operator" (hand-edited): renamed, their hazard kept.
    const QByteArray board = QStringLiteral("<OutputRuleSettings><Spotters Next=\"8\"><Person Id=\"7\" Name=\"board OPERATOR\"/>"
                                            "</Spotters><Hazard Fixture=\"%1\" Spotters=\"7\"/></OutputRuleSettings>")
                                 .arg(jet).toUtf8();
    QXmlStreamReader r2(board);
    QVERIFY(r2.readNextStartElement());
    k->loadXML(r2);
    QCOMPARE(k->spottersOf(jet), QList<quint32>({ 7 }));
    QVERIFY(k->spotterHasHoldId(7));
    QVERIFY(k->spotterName(7).compare(QStringLiteral("Board operator"), Qt::CaseInsensitive) != 0);
    QCOMPARE(k->spotterId(k->spotterName(7)), quint32(7));
    // The same rules when typing.
    QCOMPARE(k->addSpotter(QStringLiteral("SL + SR")), K::kNoSpotter);
    QCOMPARE(k->addSpotter(QStringLiteral("All of: us")), K::kNoSpotter);
    QCOMPARE(k->addSpotter(QStringLiteral("BOARD operator")), K::kNoSpotter);
}

void HazardArming_Test::aStalePlanIsRefused()
{
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    const quint32 sl = k->addSpotter(QStringLiteral("SL pyro"));
    // A window opened now ...
    const K::SpotterPlan opened = k->spotterPlan();
    // ... and a change made elsewhere meanwhile.
    QVERIFY(k->setSpottersOf(jet, { K::kBoardOperator, sl }));
    K::SpotterPlan stale = opened;
    stale.lists.insert(jet, { sl });
    QString why;
    QVERIFY(!k->setSpotterPlan(stale, &why));
    QVERIFY2(why.contains(QStringLiteral("changed since")), qPrintable(why));
    QCOMPARE(k->spottersOf(jet), QList<quint32>({ K::kBoardOperator, sl }));
    // A stale rename (another person on that id now) is refused too.
    K::SpotterPlan rename = opened;
    rename.people[0].name = QStringLiteral("Somebody else");
    QVERIFY(!k->setSpotterPlan(rename));
    QCOMPARE(k->spotterName(sl), QStringLiteral("SL pyro"));
    // Fresh from the keeper: applied.
    K::SpotterPlan fresh = k->spotterPlan();
    fresh.lists.insert(jet, { sl });
    QVERIFY(k->setSpotterPlan(fresh));
    QCOMPARE(k->spottersOf(jet), QList<quint32>({ sl }));
}

void HazardArming_Test::aRemovedHazardComesBackNeedingItsSpotters()
{
    K *k = m_doc->outputRuleKeeper();
    Fixture *jet = named("CO2 jet");
    const quint32 id = jet->id();
    const quint32 address = jet->address();
    const quint32 sl = k->addSpotter(QStringLiteral("SL pyro"));
    QVERIFY(k->setSpottersOf(id, { sl }));
    // A venue switched away and back: the same fixture, the same id.
    QVERIFY(m_doc->deleteFixture(id));
    Fixture *back = new Fixture(m_doc);
    back->setName(QStringLiteral("CO2 jet"));
    back->setChannels(1);
    back->setUniverse(0);
    back->setAddress(address);
    QVERIFY(m_doc->addFixture(back, id));
    k->rebuild();
    // Still SL pyro's -- never the Board operator alone.
    QCOMPARE(k->spottersOf(id), QList<quint32>({ sl }));
    QVERIFY(!k->spottersOf(id).contains(K::kBoardOperator));
    QCOMPARE(k->holdNameFor(id), QStringLiteral("the SL pyro phone"));
}

void HazardArming_Test::aKillBeforeAQueuedGrantGrantsNothing()
{
    QVERIFY(bindRole(D::HazardKill, QStringLiteral("3-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    const quint32 sl = k->addSpotter(QStringLiteral("SL pyro"));
    QVERIFY(k->setSpottersOf(jet, { sl }));
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(k->setSpotterHeld(sl, true));
    QCOMPARE(k->hazardHoldCall(jet), K::CallReady);
    /* The blast reached on the MasterTimer's thread, its grant queued
       behind a busy main thread; the Kill comes in on the input thread
       before the grant runs -- and before the main thread hears of it. */
    goOffThread(2);
    const quint64 key = k->m_fast->killKey.load();
    QVERIFY(key != HazardFastPath::kNone);
    std::thread([k, key]() { k->m_fast->feed(quint32(key >> 32), quint32(key & 0xffffffff), 127); }).join();
    // Now the queued grant runs (the phone still says held).
    QCoreApplication::processEvents();
    k->renewSpotterHold(sl);
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(!k->hazardLive(jet));
    tick(3);
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(k->setSpotterHeld(sl, false));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aKillBeforeTheStepShutsEveryPhoneGate()
{
    QVERIFY(bindRole(D::HazardKill, QStringLiteral("3-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id(), hazer = named("Hazer")->id();
    const quint32 sl = k->addSpotter(QStringLiteral("SL pyro"));
    const quint32 lso = k->addSpotter(QStringLiteral("LSO"));
    QVERIFY(k->setSpottersOf(jet, { sl }));
    QVERIFY(k->setSpottersOf(hazer, { lso }));
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(k->setSpotterHeld(sl, true));
    QVERIFY(k->setSpotterArmed(lso, true));
    QCOMPARE(k->hazardHoldCall(jet), K::CallReady);
    /* The Kill on the input thread first -- the main thread not yet told --
       then the blast reached on the MasterTimer's thread, its grant queued. */
    const quint64 key = k->m_fast->killKey.load();
    QVERIFY(key != HazardFastPath::kNone);
    std::thread([k, key]() { k->m_fast->feed(quint32(key >> 32), quint32(key & 0xffffffff), 127); }).join();
    goOffThread(2);
    QCoreApplication::processEvents();
    k->renewSpotterHold(sl);
    k->renewSpotterArm(lso);
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    QCOMPARE(at("Hazer"), 0);
    QVERIFY(!k->hazardLive(jet));
    QVERIFY(!k->hazardLive(hazer));
    // The main thread's Kill lets every phone go; nothing comes back.
    k->killHazards();
    QVERIFY(!k->isSpotterArmed(lso));
    tick(3);
    QCOMPARE(at("CO2 jet"), 0);
    QCOMPARE(at("Hazer"), 0);
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aVenueHazardKeepsItsListAcrossASave()
{
    K *k = m_doc->outputRuleKeeper();
    Fixture *haze = named("Hazer");
    const quint32 id = haze->id(), address = haze->address();
    const quint32 lso = k->addSpotter(QStringLiteral("LSO"));
    QVERIFY(k->setSpottersOf(id, { lso }));
    // The venue switched away: its house hazer out of the show, its id kept.
    QVERIFY(m_doc->deleteFixture(id));
    m_doc->programmer()->venueCorrections()->rig()->setReservedIds({ id });
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    {
        QXmlStreamWriter w(&buf);
        k->saveXML(&w);
    }
    // Opened again (another plan first), then the venue switched back.
    QVERIFY(k->setSpotterPlan(emptyPlan(k)));
    QXmlStreamReader r(buf.data());
    QVERIFY(r.readNextStartElement());
    k->loadXML(r);
    Fixture *back = new Fixture(m_doc);
    back->setName(QStringLiteral("Hazer"));
    back->setChannels(1);
    back->setUniverse(0);
    back->setAddress(address);
    QVERIFY(m_doc->addFixture(back, id));
    k->rebuild();
    QCOMPARE(k->spottersOf(id), QList<quint32>({ lso }));
    QVERIFY(!k->spottersOf(id).contains(K::kBoardOperator));
}

/* The input thread's Kill, fed straight to the fast path on its own thread. */
static void fastKill(K *k)
{
    const quint64 key = k->m_fast->killKey.load();
    QVERIFY(key != HazardFastPath::kNone);
    std::thread([k, key]() { k->m_fast->feed(quint32(key >> 32), quint32(key & 0xffffffff), 127); }).join();
}

void HazardArming_Test::aKillBeforeTheStepShutsAPhoneArm()
{
    QVERIFY(bindRole(D::HazardKill, QStringLiteral("3-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 hazer = named("Hazer")->id();
    const quint32 lso = k->addSpotter(QStringLiteral("LSO"));
    QVERIFY(k->setSpottersOf(hazer, { lso }));
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(k->setSpotterArmed(lso, true));
    fastKill(k);
    goOffThread(2);                         // the blast: the hazer to full
    QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 0);
    k->renewSpotterArm(lso);
    tick(1);
    QCOMPARE(at("Hazer"), 0);
    QVERIFY(!k->hazardLive(hazer));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aKillBeforeTheStepShutsAListOfTwo()
{
    QVERIFY(bindRole(D::HazardKill, QStringLiteral("3-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    const quint32 sl = k->addSpotter(QStringLiteral("SL pyro"));
    const quint32 sr = k->addSpotter(QStringLiteral("SR pyro"));
    QVERIFY(k->setSpottersOf(jet, { sl, sr }));
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(k->setSpotterHeld(sl, true));
    QVERIFY(k->setSpotterHeld(sr, true));
    QCOMPARE(k->hazardHoldCall(jet), K::CallReady);
    fastKill(k);
    goOffThread(2);
    QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 0);
    k->renewSpotterHold(sl);
    k->renewSpotterHold(sr);
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(!k->hazardLive(jet));
    m_doc->setMode(Doc::Design);
}

namespace
{
K *g_killKeeper = nullptr;
int g_killHold = -1;
int g_openAtCount = -1;
}

void HazardArming_Test::aKillShutsTheGatesBeforeItIsCounted()
{
    QVERIFY(bindRole(D::HazardKill, QStringLiteral("3-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    const quint32 sl = k->addSpotter(QStringLiteral("SL pyro"));
    QVERIFY(k->setSpottersOf(jet, { sl }));
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(k->setSpotterHeld(sl, true));
    QVERIFY(k->m_holds[k->holdOfSpotter(sl)].gate.open());     // held, granted, no Kill
    /* As the input thread counts the Kill (another thread could read the
       count now and grant from it): the gate must read shut already. */
    g_killKeeper = k;
    g_killHold = k->holdOfSpotter(sl);
    g_openAtCount = -1;
    HazardFastPath::s_testAfterKillCount = []() {
        g_openAtCount = g_killKeeper->m_holds[g_killHold].gate.open() ? 1 : 0;
    };
    fastKill(k);
    HazardFastPath::s_testAfterKillCount = nullptr;
    QCOMPARE(g_openAtCount, 0);
    QCoreApplication::processEvents();
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::anInputKillIsAlwaysFinished()
{
    QVERIFY(bindRole(D::HazardKill, QStringLiteral("3-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id(), hazer = named("Hazer")->id();
    const quint32 sl = k->addSpotter(QStringLiteral("SL pyro"));
    const quint32 lso = k->addSpotter(QStringLiteral("LSO"));
    QVERIFY(k->setSpottersOf(jet, { sl }));
    QVERIFY(k->setSpottersOf(hazer, { lso }));
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(k->setSpotterHeld(sl, true));
    QVERIFY(k->setSpotterArmed(lso, true));
    /* Only the input thread takes the Kill: the slow path never hears of it
       (a swallowed learn press, an unplug). Until the keeper finishes it,
       every hazard is shut and the chip says so. */
    fastKill(k);
    QVERIFY(k->killPending());
    QVERIFY2(k->hazardChipText().startsWith(QStringLiteral("Hazards: KILL PENDING")), qPrintable(k->hazardChipText()));
    QTRY_VERIFY(!k->killPending());
    QVERIFY(!k->hazardChipText().contains(QStringLiteral("KILL PENDING")));
    QVERIFY(!k->isSpotterArmed(lso));
    QVERIFY(!k->isSpotterHeld(sl));
    // Back to the preset, a fresh standby, a fresh press and arm: both fire again.
    ShowControl::Request stop;
    stop.command = ShowControl::Stop;
    stop.chaser = m_chaser->id();
    m_doc->showControl()->execute(stop);
    tick(3);
    QCoreApplication::processEvents();
    go();
    waitForCheck();
    QVERIFY(k->setSpotterHeld(sl, false));
    QVERIFY(k->setSpotterHeld(sl, true));
    QVERIFY(k->setSpotterArmed(lso, true));
    QCOMPARE(k->hazardHoldCall(jet), K::CallReady);
    go();                                   // the blast
    k->renewSpotterHold(sl);
    k->renewSpotterArm(lso);
    waitForCheck();
    k->renewSpotterHold(sl);
    k->renewSpotterArm(lso);
    tick(1);
    QCOMPARE(at("CO2 jet"), 255);
    QCOMPARE(at("Hazer"), 255);
    QVERIFY(k->setSpotterHeld(sl, false));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::anotherShowFinishesAPendingKill()
{
    QVERIFY(bindRole(D::HazardKill, QStringLiteral("3-Down")));
    K *k = m_doc->outputRuleKeeper();
    // The fast path with no finish of its own (as if its queued finish were lost).
    k->m_fast->attach(&k->m_holds[0].held, &k->m_hazardArmed, &k->m_hazardStep, &k->m_holds[0].letGoGen,
                      &k->m_killGen, &k->m_killsAsked, nullptr, nullptr, &k->m_armedAtKill);
    fastKill(k);
    QCoreApplication::processEvents();
    QVERIFY(k->killPending());
    m_doc->clearContents();
    QVERIFY(!k->killPending());
}

void HazardArming_Test::aListGateHonoursTheKillCounters()
{
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    const quint32 sl = k->addSpotter(QStringLiteral("SL pyro"));
    const quint32 sr = k->addSpotter(QStringLiteral("SR pyro"));
    QVERIFY(k->setSpottersOf(jet, { sl, sr }));
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(k->setSpotterHeld(sl, true));
    QVERIFY(k->setSpotterHeld(sr, true));
    const quint32 mask = (1u << k->holdOfSpotter(sl)) | (1u << k->holdOfSpotter(sr));
    const FaderGate *gate = nullptr;
    {
        QMutexLocker apply(&k->m_hazardApplyMutex);
        gate = &k->gateSet(K::BurstGates, mask)->gate;
    }
    QCOMPARE(gate->alsoCount, 1);
    QVERIFY(gate->open());
    // A Kill asked, not finished: shut, the list's gate as every other.
    k->m_killsAsked.fetch_add(1);
    QVERIFY(!gate->open());
    QVERIFY(!k->m_holds[k->holdOfSpotter(sr)].gate.open());
    k->m_killsDone.store(k->m_killsAsked.load());
    QVERIFY(gate->open());
    QVERIFY(k->setSpotterHeld(sl, false));
    QVERIFY(k->setSpotterHeld(sr, false));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::anInputKillOfTheDeskArmIsLoggedOnce()
{
    QVERIFY(bindRole(D::HazardKill, QStringLiteral("3-Down")));
    K *k = m_doc->outputRuleKeeper();
    m_doc->setMode(Doc::Operate);
    k->armHazards();
    fastKill(k);                            // clears the desk arm on the input thread
    QTRY_VERIFY(!k->killPending());
    k->killHazards();                       // the desk's own path, a frame later
    const QStringList log = k->hazardLog();
    QCOMPARE(log.filter(QStringLiteral("Kill: every hazard off, disarmed")).size(), 1);
    QVERIFY2(log.filter(QStringLiteral("nothing was armed")).isEmpty(), qPrintable(log.join(QLatin1Char('\n'))));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aLetGoNeverLeavesTheGateOpen()
{
    K *k = m_doc->outputRuleKeeper();
    ShowTreeController *st = m_doc->showTree();
    // Spotter may resume: the grant and its levels stay through a let-go.
    QVERIFY(st->setCuesSpotterResume({ m_c2 }, true));
    m_chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(m_list)->chaser));
    const quint32 jet = named("CO2 jet")->id();
    const QString sl = QStringLiteral("SL pyro");
    QVERIFY(k->setSpotterOf(jet, sl));
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(k->setSpotterHold(sl, true));
    go();
    k->renewSpotterLease(sl);
    waitForCheck();
    k->renewSpotterLease(sl);
    tick(1);
    QCOMPARE(at("CO2 jet"), 255);
    K::HoldLine &h = k->m_holds[1];
    /* The output thread read "held" just before each path below; it reads
       the lease after the main thread is done: it must find it closed. */
    auto staleHeldReadsClosed = [&]() {
        const bool was = h.held.exchange(true);
        const bool open = h.gate.open();
        h.held.store(was);
        return !open;
    };
    // A let-go (its cue lets the spotter resume: still granted).
    QVERIFY(k->setSpotterHold(sl, false));
    QVERIFY2(staleHeldReadsClosed(), "a let-go left the gate open to a stale read");
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    // A lapse.
    QVERIFY(k->setSpotterHold(sl, true));
    k->renewSpotterLease(sl);
    tick(1);
    QCOMPARE(at("CO2 jet"), 255);           // resumed
    QThread::msleep(K::kSpotterLeaseMs + 100);
    k->renewSpotterLease(sl);               // too late: a lapse
    QVERIFY(!k->spotterHeld(sl));
    QVERIFY2(staleHeldReadsClosed(), "a lapse left the gate open to a stale read");
    // A change of spotters.
    QVERIFY(k->setSpotterHold(sl, false));
    QVERIFY(k->setSpotterHold(sl, true));
    QVERIFY(k->setSpotterOf(jet, QStringLiteral("DS pyro")));
    QVERIFY2(staleHeldReadsClosed(), "a change of spotters left the gate open to a stale read");
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aRenewalRacingExpiryNeverReopens()
{
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    const QString sl = QStringLiteral("SL pyro");
    QVERIFY(k->setSpotterOf(jet, sl));
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(k->setSpotterHold(sl, true));
    go();
    k->renewSpotterLease(sl);
    waitForCheck();
    k->renewSpotterLease(sl);
    tick(1);
    QCOMPARE(at("CO2 jet"), 255);
    // The lease a few milliseconds from its end, as a late heartbeat finds it.
    K::HoldLine &h = k->m_holds[1];
    h.lease.store(FaderGate::nowMs() + 40);
    int midFrame = -1;
    /* The renewal has read the lease and found it running; the main thread
       is then held up past its end while the output's thread runs a frame. */
    K::s_testMidRenew = [&]() {
        QThread::msleep(90);
        tick(1);
        midFrame = at("CO2 jet");
    };
    k->renewSpotterLease(sl);
    K::s_testMidRenew = nullptr;
    QCOMPARE(midFrame, 0);                  // the output closed it at its end
    // ... and the late renewal opened nothing: a lapse.
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(!k->spotterHeld(sl));
    QVERIFY(k->spotterNeedsRelease(sl));
    QVERIFY(k->hazardCutBySpotter(jet));
    for (int i = 0; i < 5; ++i)
    {
        k->renewSpotterLease(sl);
        tick(1);
        QCOMPARE(at("CO2 jet"), 0);
    }
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aChangeOfSpottersWantsAFreshPress()
{
    K *k = m_doc->outputRuleKeeper();
    Fixture *flame = addBurst("Flame left", 10);
    QVERIFY(flame != nullptr);
    k->rebuild();
    const quint32 jet = named("CO2 jet")->id();
    const QString sl = QStringLiteral("SL pyro"), sr = QStringLiteral("SR pyro");
    // Two more hazards (not patched) keep both names whatever moves.
    QVERIFY(k->setSpotterOf(jet, sl));
    QVERIFY(k->setSpotterOf(flame->id(), sr));
    QVERIFY(k->setSpotterOf(5001, sl));
    QVERIFY(k->setSpotterOf(5002, sr));
    m_doc->setMode(Doc::Operate);
    // Both phones down; the flame moved from SR to SL (the names stay).
    QVERIFY(k->setSpotterHold(sl, true));
    QVERIFY(k->setSpotterHold(sr, true));
    QVERIFY(k->setSpotterOf(flame->id(), sl));
    QCOMPARE(k->spotters(), QStringList({ sl, sr }));
    QVERIFY(!k->spotterHeld(sl));
    QVERIFY(!k->spotterHeld(sr));
    // A down said again (a phone's in-flight press): refused until an up.
    QVERIFY(!k->setSpotterHold(sl, true));
    QVERIFY(!k->setSpotterHold(sr, true));
    QVERIFY(k->setSpotterHold(sl, false));
    QVERIFY(k->setSpotterHold(sl, true));
    QVERIFY(k->spotterHeld(sl));
    // A change that renames the holds: still wanted let go, not reset.
    QVERIFY(k->setSpotterOf(5002, QStringLiteral("DS pyro")));
    QVERIFY(k->setSpotterOf(5003, QStringLiteral("AA pyro")));     // renumbers every hold
    QVERIFY(!k->spotterHeld(sl));
    QVERIFY(k->spotterNeedsRelease(sl));
    // Each spotter's state follows the name, not the number: a new one is free.
    QVERIFY(!k->spotterNeedsRelease(QStringLiteral("AA pyro")));
    QVERIFY(!k->setSpotterHold(sl, true));
    QVERIFY(k->setSpotterHold(sl, false));
    QVERIFY(k->setSpotterHold(sl, true));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aSpotterPastTheLastNeverFires()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    // A show (hand-edited, or from a later version) with 16 spotters: the
    // jet's sorts last.
    QByteArray xml = "<OutputRuleSettings>";
    for (int i = 1; i <= K::kMaxSpotters; ++i)
        xml += QStringLiteral("<Spotter Fixture=\"%1\" Name=\"A%2\"/>").arg(5000 + i).arg(i, 2, 10, QLatin1Char('0')).toUtf8();
    xml += QStringLiteral("<Spotter Fixture=\"%1\" Name=\"ZZ last\"/>").arg(jet).toUtf8();
    xml += "</OutputRuleSettings>";
    QXmlStreamReader r(xml);
    QVERIFY(r.readNextStartElement());
    k->loadXML(r);
    k->rebuild();
    QCOMPARE(k->spotterOf(jet), QStringLiteral("ZZ last"));
    QVERIFY(!k->spotterHasHold(QStringLiteral("ZZ last")));
    QCOMPARE(k->spotters().size(), K::kMaxSpotters);
    QVERIFY(!k->setSpotterHold(QStringLiteral("ZZ last"), true));
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    // This desk's Hazard hold is not its hold: never READY, never out.
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    QVERIFY(k->hazardHoldCall(jet) != K::CallReady);
    go();
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
    // Show Review says it never fires.
    ShowReview::Options o;
    o.checks = QStringList() << QStringLiteral("FIX-22");
    o.record = false;
    QStringList got;
    for (const ReviewFinding &f : m_doc->showReview()->run(o).findings)
        got << QString::number(int(f.severity)) + QLatin1Char(':') + f.message;
    QVERIFY2(got.filter(QStringLiteral("2:Cues fire CO2 jet (ZZ last), but that spotter has no hold")).size() == 1,
             qPrintable(got.join('\n')));
}

void HazardArming_Test::aShowWithTooManySpottersCanBeRepaired()
{
    K *k = m_doc->outputRuleKeeper();
    QByteArray xml = "<OutputRuleSettings>";
    for (int i = 1; i <= K::kMaxSpotters + 2; ++i)
        xml += QStringLiteral("<Spotter Fixture=\"%1\" Name=\"A%2\"/>").arg(5000 + i).arg(i, 2, 10, QLatin1Char('0')).toUtf8();
    xml += "</OutputRuleSettings>";
    QXmlStreamReader r(xml);
    QVERIFY(r.readNextStartElement());
    k->loadXML(r);
    QVERIFY(!k->spotterHasHold(QStringLiteral("A17")));
    QVERIFY(!k->spotterHasHold(QStringLiteral("A16")));
    QVERIFY(k->spotterHasHold(QStringLiteral("A15")));
    // A new spotter is refused while there are too many.
    QCOMPARE(k->addSpotter(QStringLiteral("Brand new")), K::kNoSpotter);
    QVERIFY(!k->setSpotterOf(6000, QStringLiteral("Brand new")));
    // 17 -> 16: accepted; still one past the most, A16 has no hold.
    QVERIFY(k->removeSpotter(k->spotterId(QStringLiteral("A17"))));
    QVERIFY(!k->spotterHasHold(QStringLiteral("A16")));
    // Given to one that exists: fine; 16 -> 15: every spotter has a hold.
    QVERIFY(k->setSpotterOf(6000, QStringLiteral("A01")));
    QVERIFY(k->removeSpotter(k->spotterId(QStringLiteral("A02"))));
    QVERIFY(k->spotterHasHold(QStringLiteral("A16")));
    QCOMPARE(k->spotters().size(), K::kMaxSpotters);
}

void HazardArming_Test::killAndStopWhileAPhoneHolds()
{
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    const QString sl = QStringLiteral("SL pyro");
    QVERIFY(k->setSpotterOf(jet, sl));
    for (int round = 0; round < 2; ++round)
    {
        m_doc->setMode(Doc::Operate);
        go();
        waitForCheck();
        QVERIFY(k->setSpotterHold(sl, true));
        go();
        k->renewSpotterLease(sl);
        waitForCheck();
        k->renewSpotterLease(sl);
        tick(1);
        QCOMPARE(at("CO2 jet"), 255);
        if (round == 0)
            k->killHazards();
        else
            k->emergencyStop();
        QCoreApplication::processEvents();
        tick(1);
        QCOMPARE(at("CO2 jet"), 0);
        QVERIFY(!k->spotterHeld(sl));
        // The phone still says down: refused until it lifts.
        QVERIFY(!k->setSpotterHold(sl, true));
        k->renewSpotterLease(sl);
        tick(1);
        QCOMPARE(at("CO2 jet"), 0);
        QVERIFY(k->setSpotterHold(sl, false));
        QVERIFY(!k->spotterNeedsRelease(sl));
        for (Function *f : m_doc->functions())
            f->stop(FunctionParent::master());
        tick(3);
        m_doc->setMode(Doc::Design);
    }
}

void HazardArming_Test::theBurstLimitCutsAPhoneHold()
{
    K *k = m_doc->outputRuleKeeper();
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(st->setCuesBurstLimit({ m_c2 }, 300));
    m_chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(m_list)->chaser));
    const quint32 jet = named("CO2 jet")->id();
    const QString sl = QStringLiteral("SL pyro");
    QVERIFY(k->setSpotterOf(jet, sl));
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(k->setSpotterHold(sl, true));
    go();
    k->renewSpotterLease(sl);
    tick(1);
    QCOMPARE(at("CO2 jet"), 255);
    // The main thread busy: the output's own deadline cuts it.
    k->m_burstLimitTimer->stop();
    QThread::msleep(300 + K::kBurstDeadlineGraceMs + 150);
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    // The main thread back: cut at its limit, said so, held or not.
    k->renewSpotterLease(sl);
    k->updateBurstClocks();
    QTRY_COMPARE(k->hazardCutAtLimit(jet), 300u);
    QVERIFY(k->spotterHeld(sl));
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(k->setSpotterHold(sl, false));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aTrackedPhoneBurstStillNeedsItsHold()
{
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    const QString sl = QStringLiteral("SL pyro");
    QVERIFY(k->setSpotterOf(jet, sl));
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(k->setSpotterHold(sl, true));
    go();                                   // the blast
    k->renewSpotterLease(sl);
    waitForCheck();
    k->renewSpotterLease(sl);
    tick(1);
    QCOMPARE(at("CO2 jet"), 255);
    go();                                   // "After": tracks the jet on
    k->renewSpotterLease(sl);
    waitForCheck();
    k->renewSpotterLease(sl);
    tick(1);
    QCOMPARE(at("CO2 jet"), 255);
    QVERIFY(k->setSpotterHold(sl, false));
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(k->hazardCutBySpotter(jet));
    // No resume on this cue: pressed again, it stays off.
    QVERIFY(k->setSpotterHold(sl, true));
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(k->setSpotterHold(sl, false));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::killAndTheEmergencyStopForgetReady()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    QVERIFY(bindRole(D::HazardKill, QStringLiteral("3-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    QCOMPARE(k->hazardHoldCall(jet), K::CallReady);
    QVERIFY(m_pmj->tap(QStringLiteral("3-Down")));          // Kill
    QCoreApplication::processEvents();
    QCOMPARE(k->hazardHoldCall(jet), K::CallRefused);       // called again, the hold still down
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    QCOMPARE(k->hazardHoldCall(jet), K::CallReady);
    // Stop ALL / Fade and stop (what they call first): disarmed, READY gone.
    k->holdStageMachinery();
    QCoreApplication::processEvents();
    QVERIFY(k->hazardHoldCall(jet) != K::CallReady);
    k->releaseStageMachinery();
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    QCOMPARE(k->hazardHoldCall(jet), K::CallReady);
    ShowControl::Request off;
    off.command = ShowControl::AllOff;
    m_doc->showControl()->execute(off);
    tick(2);
    QCoreApplication::processEvents();
    QVERIFY(k->hazardHoldCall(jet) != K::CallReady);
    go();                                   // the list from the top: the blast called again
    waitForCheck();
    QVERIFY(k->hazardHoldCall(jet) != K::CallReady);
    go();
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aSubGoSubCueIsCalled()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    ShowTreeController *st = m_doc->showTree();
    // "Low haze" (jet out; GO plays it by itself, 0.7), then a sub-cue on
    // Sub GO that sends the jet.
    const quint32 hit = st->addSubCue(m_c4, QStringLiteral("Jet hit"));
    QVERIFY(hit != ShowTree::invalidId());
    QVERIFY(setLevel(hit, "CO2 jet", "Full"));
    k->rebuild();
    m_doc->setMode(Doc::Operate);
    for (int i = 0; i < 4; ++i)             // to "Low haze", unheld
    {
        go();
        waitForCheck();
    }
    QCOMPARE(m_chaser->currentStepIndex(), 3);
    QCOMPARE(at("CO2 jet"), 0);
    // Sub GO plays "Jet hit" next: called.
    QTRY_COMPARE_WITH_TIMEOUT(k->hazardHoldCall(jet), K::CallStandby, 2000);
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    QCOMPARE(k->hazardHoldCall(jet), K::CallReady);
    ShowControl::Request sub;
    sub.command = ShowControl::SubGo;
    sub.chaser = m_chaser->id();
    m_doc->showControl()->execute(sub);
    tick(3);
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 255);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::theFooterSaysEachStateShort()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    m_doc->setMode(Doc::Operate);
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));        // down before the call
    go();
    waitForCheck();
    QCOMPARE(k->hazardChipText(true), QStringLiteral("Hazards: HOLD DOWN · CO2 jet REFUSED: let go, press again"));
    QCOMPARE(k->hazardChipVariants().last(), QStringLiteral("Hazards: REFUSED"));
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    QCOMPARE(k->hazardChipText(true), QStringLiteral("Hazards: Call CO2 jet: STANDBY"));
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    QCOMPARE(k->hazardChipText(true), QStringLiteral("Hazards: HOLD DOWN · CO2 jet READY"));
    QCOMPARE(k->hazardChipVariants().last(), QStringLiteral("Hazards: READY"));
    go();
    waitForCheck();
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    tick(1);
    QCOMPARE(k->hazardChipText(true), QStringLiteral("Hazards: SAFE · CO2 jet CUT · Hazer skipped — not armed"));
    QCOMPARE(k->hazardChipVariants().last(), QStringLiteral("Hazards: CUT"));
    m_doc->setMode(Doc::Design);
}

/****************************************************************************
 * Board Q404: the Burst limit and FIX-25
 ****************************************************************************/

void HazardArming_Test::theBurstLimitCutsEvenWhileHeld()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    ShowTreeController *st = m_doc->showTree();
    QCOMPARE(st->cueBurstLimit(m_c2), 10000u);              // the default
    QVERIFY(st->setCuesBurstLimit({ m_c2 }, 400));
    QVERIFY(st->setCuesSpotterResume({ m_c2 }, true));      // does not override the limit
    m_chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(m_list)->chaser));
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    go();
    QCOMPARE(at("CO2 jet"), 255);
    QTest::qWait(1500);                     // held all along, well past 0.4 s
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(k->hazardHeld());
    QCOMPARE(k->hazardCutAtLimit(jet), 400u);
    QVERIFY2(k->hazardChipText().contains(QStringLiteral("CO2 jet cut at its 0.4 s limit")),
             qPrintable(k->hazardChipText()));
    QVERIFY(k->hazardLog().join(QLatin1Char('\n')).contains(QStringLiteral("CO2 jet cut at its 0.4 s limit")));
    QVERIFY(m_doc->surfaceSetup()->boardLog()->text(kBoardUniverse).contains(QStringLiteral("CO2 jet cut at its 0.4 s limit")));
    // Let go and pressed again: still off (Spotter may resume does not override it).
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    tick(2);
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
    // Saved with the cue.
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&buf);
    w.writeStartElement(QStringLiteral("Root"));
    st->saveXML(&w);
    w.writeEndElement();
    buf.close();
    QVERIFY(buf.data().contains("BurstLimit=\"400\""));
}

void HazardArming_Test::aTrackingSpanCountsTowardsTheLimit()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(st->setCuesBurstLimit({ m_c2 }, 2500));
    m_chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(m_list)->chaser));
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    go();                                   // the blast
    QTest::qWait(600);
    tick(1);
    QCOMPARE(at("CO2 jet"), 255);
    go();                                   // "After" tracks it on: the same span
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 255);           // ~0.8 s up so far (1.7 s to spare)
    QTest::qWait(2700);
    tick(1);
    // Counted across both cues: ~3.5 s, past 2.5 s (each alone is not), cut.
    QCOMPARE(at("CO2 jet"), 0);
    QCOMPARE(k->hazardCutAtLimit(jet), 2500u);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::showReviewFlagsABurstThatTracksOn()
{
    auto fix25 = [this]() {
        ShowReview::Options o;
        o.checks = QStringList() << QStringLiteral("FIX-25");
        o.record = false;
        QStringList got;
        for (const ReviewFinding &f : m_doc->showReview()->run(o).findings)
            got << QString::number(int(f.severity)) + QLatin1Char(':') + f.message + QLatin1Char(':')
                       + f.jump + QLatin1Char(':') + f.jumpData.value(0).toString();
        return got;
    };
    // "The blast" fires the jet and "After" tracks it on: flagged, on the blast.
    QStringList got = fix25();
    QCOMPARE(got.size(), 1);
    QVERIFY2(got.first().startsWith(QStringLiteral("1:CO2 jet stays up past ")), qPrintable(got.first()));
    QVERIFY2(got.first().contains(QStringLiteral("a burst usually ends in its own cue")), qPrintable(got.first()));
    QVERIFY2(got.first().endsWith(QStringLiteral(":cue:%1").arg(m_c2)), qPrintable(got.first()));
    // Ended in its own cue: nothing.
    QVERIFY(setLevel(m_c3, "CO2 jet", "Out"));
    QVERIFY(fix25().isEmpty());
}

/****************************************************************************
 * The safety re-review of a0aaec72a
 ****************************************************************************/

void HazardArming_Test::aPressKeptThroughAStopIsSpentByALetGo()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    QCOMPARE(k->hazardHoldCall(jet), K::CallReady);
    ShowControl::Request stop;
    stop.command = ShowControl::Stop;
    stop.chaser = m_chaser->id();
    m_doc->showControl()->execute(stop);
    tick(3);
    QCoreApplication::processEvents();
    // Let go while no call stands, then down again (taped, a test press).
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    go();                                   // the preset: the blast called again
    waitForCheck();
    QCOMPARE(k->hazardHoldCall(jet), K::CallRefused);
    go();                                   // the blast: skipped
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aPressForANeverStartedListIsSpentByALetGo()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    auto load = [this](const QString &cue) {
        ShowControl::Request r;
        r.command = ShowControl::Load;
        r.cue = cue;
        r.chaser = m_chaser->id();
        m_doc->showControl()->setMainCueList(m_chaser->id());
        m_doc->showControl()->execute(r);
        QCoreApplication::processEvents();
        QCoreApplication::processEvents();
    };
    m_doc->setMode(Doc::Operate);
    load(QStringLiteral("2"));              // never started: the blast on standby
    QCOMPARE(k->hazardHoldCall(jet), K::CallStandby);
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    QCOMPARE(k->hazardHoldCall(jet), K::CallReady);
    load(QStringLiteral("4"));              // the call moves away (the jet out there)
    QCOMPARE(k->hazardHoldCall(jet), K::NoCall);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));        // down with no call standing
    load(QStringLiteral("2"));
    QCOMPARE(k->hazardHoldCall(jet), K::CallRefused);
    go();
    waitForCheck();
    QCOMPARE(m_chaser->currentStepIndex(), 1);
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aLetGoBetweenTheHoldReadsGrantsNothing()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));        // READY
    // The next step's two reads of the Hold get a let-go between them.
    bool once = true;
    K::s_testBetweenHoldReads = [&]() {
        if (!once)
            return;
        once = false;
        k->setHazardHold(false);
    };
    go();                                   // the blast
    K::s_testBetweenHoldReads = nullptr;
    QCoreApplication::processEvents();
    tick(2);
    QCOMPARE(at("CO2 jet"), 0);
    k->setHazardHold(true);                 // pressed again: never fires (may not resume)
    QCoreApplication::processEvents();
    tick(2);
    QCOMPARE(at("CO2 jet"), 0);
    k->setHazardHold(false);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aStepReachedAgainNeverInheritsTheOldAnswer()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));        // READY
    /* While the blast's grant is worked out, the list reaches the same
       step again, not held (a stop and a restart, A-B-A): a new reach. */
    const quint32 list = m_chaser->id();
    bool once = true;
    K::s_testMidGrant = [&]() {
        if (!once)
            return;
        once = false;
        QMutexLocker locker(&k->m_hazardMutex);
        K::Reach again;
        again.step = 1;
        again.held[0] = false;
        again.serial = ++k->m_reachSerial;
        k->m_reach.insert(list, again);
    };
    go();                                   // the blast, held: granted for the first reach
    K::s_testMidGrant = nullptr;
    QCoreApplication::processEvents();
    // Worked out again: the new reach, not held, keeps nothing of the old one.
    k->grantHazards(Function::invalidId());
    tick(2);
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::theBurstLimitHoldsWithTheMainThreadBusy()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(st->setCuesBurstLimit({ m_c2 }, 300));
    m_chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(m_list)->chaser));
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    go();
    QCOMPARE(at("CO2 jet"), 255);
    // The main thread busy: its timer never runs. The output's own check holds.
    k->m_burstLimitTimer->stop();
    QThread::msleep(300 + K::kBurstDeadlineGraceMs + 400);
    tick(1);
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::theFastPathCountsALetGo()
{
    std::atomic<bool> hold { true }, armed { false };
    std::atomic<quint32> epoch { 1 }, letGo { 0 };
    HazardFastPath fast;
    fast.attach(&hold, &armed, &epoch, &letGo);
    fast.holdKey.store(HazardFastPath::key(3, 7));
    fast.feed(3, 7, 127);                   // a press: nothing here
    QVERIFY(hold.load());
    QCOMPARE(letGo.load(), 0u);
    fast.feed(3, 7, 0);                     // let go: up, and counted
    QVERIFY(!hold.load());
    QCOMPARE(letGo.load(), 1u);
    fast.feed(3, 8, 0);                     // another control: nothing
    QCOMPARE(letGo.load(), 1u);
    fast.detach();
}

void HazardArming_Test::aLetGoBeforeAStopSpendsThePress()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    QCOMPARE(k->hazardHoldCall(jet), K::CallReady);
    // Let go while the call still stands, THEN a plain Stop.
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    ShowControl::Request stop;
    stop.command = ShowControl::Stop;
    stop.chaser = m_chaser->id();
    m_doc->showControl()->execute(stop);
    tick(3);
    QCoreApplication::processEvents();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));        // down with no call standing
    go();                                   // the preset: the blast called again
    waitForCheck();
    QCOMPARE(k->hazardHoldCall(jet), K::CallRefused);
    go();
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aLetGoOnlyTheFastPathSawSpendsThePress()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    const quint32 jet = named("CO2 jet")->id();
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    QCOMPARE(k->hazardHoldCall(jet), K::CallReady);
    /* A bounce, 255 -> 0 -> 255: the input thread saw the 0 (the fast
       path), the main thread's input coalesced it and saw only 255. */
    HazardFastPath *fast = m_doc->inputOutputMap()->hazardFastPath();
    fast->feed(kBoardUniverse, m_pmj->channelOf(QStringLiteral("1-Down")), 0);
    QVERIFY(!k->hazardHeld());
    k->setHazardHold(true);                 // the main thread: still down, no fresh press
    QVERIFY(k->hazardHeld());
    QVERIFY(k->hazardHoldCall(jet) != K::CallReady);
    go();                                   // the blast: skipped
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 0);
    k->setHazardHold(false);
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aPhoneUsersSheetListsTheirCues()
{
    K *k = m_doc->outputRuleKeeper();
    ShowTreeController *st = m_doc->showTree();
    CrewCalls *crew = m_doc->crewCalls();
    const quint32 jet = named("CO2 jet")->id(), hazer = named("Hazer")->id();
    const quint32 sl = k->addSpotter(QStringLiteral("SL-SP1")), sr = k->addSpotter(QStringLiteral("SL-SP2"));
    const quint32 idle = k->addSpotter(QStringLiteral("Spare"));
    QVERIFY(k->setSpottersOf(jet, { sl, sr }));
    QVERIFY(k->setSpottersOf(hazer, { sr }));
    const quint32 fly = crew->addStation(QStringLiteral("Fly rail"));
    QVERIFY(st->setCueCall(m_c2, fly, QStringLiteral("Main drape"), QStringLiteral("Drape out")));
    // The blast goes on by itself after 4 s; the last cue is skipped.
    ShowTree::Cue c = *st->cue(m_c2);
    c.hold = 4000;
    QVERIFY(st->setCue(c));
    c = *st->cue(m_c6);
    c.skip = true;
    QVERIFY(st->setCue(c));
    crew->setJob(PhoneSheet::key(PhoneSheet::Spotter, sl), QStringLiteral("  Watch the  front truss "));
    crew->setJob(PhoneSheet::key(PhoneSheet::Spotter, 99), QStringLiteral("Nobody"));

    const QList<PhoneSheet> sheets = PhoneSheet::build(m_doc);
    QCOMPARE(sheets.size(), 4);
    auto numbers = [](const PhoneSheet &p) {
        QStringList out;
        for (const PhoneSheet::Cue &cue : p.cues)
            out << cue.name;
        return out;
    };
    // The station: its one call, and the hazards out in that cue with who clears them.
    const PhoneSheet &rail = sheets.at(0);
    QCOMPARE(rail.role, PhoneSheet::Crew);
    QCOMPARE(numbers(rail), QStringList{ QStringLiteral("The blast") });
    QCOMPARE(rail.cues.at(0).does, QStringList({ QStringLiteral("Standby: Main drape"), QStringLiteral("GO: Drape out") }));
    QCOMPARE(rail.cues.at(0).also, QStringList({ QStringLiteral("Hazard: CO2 jet (SL-SP1 and SL-SP2)"),
                                                 QStringLiteral("Hazard: Hazer (SL-SP2)") }));
    QVERIFY2(rail.cues.at(0).after.endsWith(QStringLiteral("Preset")), qPrintable(rail.cues.at(0).after));
    // SL-SP1 has the jet alone: on, tracked on, off; never the cues after it.
    const PhoneSheet &one = sheets.at(1);
    QCOMPARE(one.role, PhoneSheet::Spotter);
    QCOMPARE(one.job, QStringLiteral("Watch the front truss"));
    QCOMPARE(one.hazards.size(), 1);
    QVERIFY(one.hazards.at(0).burst && one.hasBurst() && !one.hasRunning());
    QCOMPARE(one.hazards.at(0).others, QStringLiteral("SL-SP2"));
    QCOMPARE(numbers(one), QStringList({ QStringLiteral("The blast"), QStringLiteral("After"), QStringLiteral("Low haze") }));
    QCOMPARE(one.cues.at(0).does, QStringList{ QStringLiteral("ON: CO2 jet") });
    QCOMPARE(one.cues.at(1).does, QStringList{ QStringLiteral("Stays on: CO2 jet") });
    QCOMPARE(one.cues.at(2).does, QStringList{ QStringLiteral("Off: CO2 jet") });
    QVERIFY2(one.cues.at(0).also.contains(QStringLiteral("Fly rail: Drape out")),
             qPrintable(one.cues.at(0).also.join(QLatin1Char('|'))));
    QCOMPARE(one.cues.at(0).comes, QStringLiteral("GO"));
    QVERIFY2(one.cues.at(1).comes.startsWith(QStringLiteral("by itself, 4 s after")), qPrintable(one.cues.at(1).comes));
    // SL-SP2 has both, and the hazer goes on alone; the skipped last cue is on nobody's sheet.
    const PhoneSheet &two = sheets.at(2);
    QCOMPARE(two.cues.at(0).does, QStringList{ QStringLiteral("ON: CO2 jet, Hazer") });
    QCOMPARE(two.cues.at(2).does, QStringList({ QStringLiteral("Stays on: Hazer"), QStringLiteral("Off: CO2 jet") }));
    QCOMPARE(numbers(two).last(), QStringLiteral("Haze out"));
    // Nothing to watch: a sheet all the same, with no cue on it.
    QCOMPARE(sheets.at(3).id, idle);
    QVERIFY(sheets.at(3).cues.isEmpty() && sheets.at(3).hazards.isEmpty());
    // Arm Once or Must Hold, as set; a burst is neither.
    QVERIFY(two.hasBurst() && two.hasRunning() && !two.hasMustHold());
    QVERIFY(k->setMustHold(hazer, true));
    const PhoneSheet held = PhoneSheet::build(m_doc).at(2);
    QVERIFY(held.hasBurst() && !held.hasRunning() && held.hasMustHold());
    // Printed in Rehearsal, the lists are still the show's.
    QVERIFY(k->setRehearsalSpottersOf(hazer, { idle }));
    m_doc->setRehearsalMode(true);
    QVERIFY(k->hazardsOf(idle).contains(hazer));
    QVERIFY(PhoneSheet::build(m_doc).at(3).hazards.isEmpty());
    QCOMPARE(PhoneSheet::build(m_doc).at(2).hazards.size(), 2);
    m_doc->setMode(Doc::Design);

    // The job is saved with the show, one for nobody in it is not, and an emptied one goes.
    QByteArray xml;
    {
        QXmlStreamWriter w(&xml);
        crew->saveXML(&w);
    }
    QVERIFY2(xml.contains("Watch the front truss") && !xml.contains("Nobody"), xml.constData());
    crew->setJob(PhoneSheet::key(PhoneSheet::Spotter, sl), QString());
    QVERIFY(crew->job(PhoneSheet::key(PhoneSheet::Spotter, sl)).isEmpty());
    QXmlStreamReader r(xml);
    QVERIFY(r.readNextStartElement());
    crew->loadXML(r);
    QCOMPARE(crew->job(PhoneSheet::key(PhoneSheet::Spotter, sl)), QStringLiteral("Watch the front truss"));
    QCOMPARE(crew->stationName(fly), QStringLiteral("Fly rail"));
}

/****************************************************************************
 * A device read on its own thread, the main thread busy
 ****************************************************************************/

void HazardArming_Test::readByDevice(const QString &control, uchar value)
{
    const quint32 line = quint32(m_pmj->line()), channel = m_pmj->channelOf(control);
    IOPluginStub *stub = m_stub;
    // As MidiPlugin: at once, then slotValueChanged() queued to its thread.
    emit stub->inputReadAtOnce(line, channel, value);
    QMetaObject::invokeMethod(stub, [stub, line, channel, value]() {
        stub->emitValueChanged(UINT_MAX, line, channel, value);
    }, Qt::QueuedConnection);
}

qint64 HazardArming_Test::darkDuringStall(const char *fixture, int at, int stall,
                                          const std::function<void()> &onDevice)
{
    const Fixture *f = named(fixture);
    Universe *uni = m_doc->inputOutputMap()->universesSnapshot().at(int(f->universe()));
    const int address = int(f->address());
    std::atomic<bool> done { false };
    std::atomic<qint64> pressed { -1 }, dark { -1 };
    QElapsedTimer clock;
    clock.start();
    // The output's own thread: a frame each 5 ms.
    std::thread output([&]() {
        while (!done)
        {
            uni->processFaders();
            if (pressed >= 0 && dark < 0 && uchar(uni->postGMValues()->at(address)) == 0)
                dark = clock.elapsed();
            QThread::msleep(5);
        }
    });
    std::thread device([&]() {
        QThread::msleep(ulong(at));
        pressed = clock.elapsed();
        onDevice();
    });
    QThread::msleep(ulong(stall));          // the main thread: no event is handled
    done = true;
    device.join();
    output.join();
    return dark < 0 ? -1 : dark - pressed;
}

void HazardArming_Test::aKillNeverWaitsForABusyMainThread()
{
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    QVERIFY(bindRole(D::HazardKill, QStringLiteral("3-Down")));
    K *k = m_doc->outputRuleKeeper();
    m_doc->setMode(Doc::Operate);
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    go();
    waitForCheck();
    go();
    waitForCheck();
    QCOMPARE(at("Hazer"), 255);
    const int logged = int(k->hazardLog().size());

    const qint64 ms = darkDuringStall("Hazer", 100, 2000, [this]() {
        readByDevice(QStringLiteral("3-Down"), 127);
        readByDevice(QStringLiteral("3-Down"), 0);
    });
    qInfo("Kill to 0 at the output, main thread stalled 2 s: %lld ms", ms);
    QVERIFY2(ms >= 0 && ms < 300, qPrintable(QStringLiteral("%1 ms").arg(ms)));

    // The stall over: the Kill finished, once, and nothing undone.
    waitForCheck();
    QVERIFY(!k->hazardsArmed());
    QVERIFY(!k->killPending());
    QCOMPARE(at("Hazer"), 0);
    QCOMPARE(int(k->hazardLog().mid(logged).filter(QStringLiteral("Kill")).size()), 1);
    QVERIFY(k->hazardLog().mid(logged).filter(QStringLiteral("nothing was armed")).isEmpty());
    // Armed again on purpose: the Kill's copy does not take it away.
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    waitForCheck();
    QVERIFY(k->hazardsArmed());
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aLetGoNeverWaitsForABusyMainThread()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    K *k = m_doc->outputRuleKeeper();
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    std::thread([this]() { readByDevice(QStringLiteral("1-Down"), 127); }).join();
    waitForCheck();
    QVERIFY(k->hazardHeld());
    go();
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 255);

    const qint64 ms = darkDuringStall("CO2 jet", 100, 1500, [this]() {
        readByDevice(QStringLiteral("1-Down"), 0);
        // Pressed and let go again, all of it while nobody listened.
        readByDevice(QStringLiteral("1-Down"), 127);
        readByDevice(QStringLiteral("1-Down"), 0);
    });
    qInfo("Hold let go to 0 at the output, main thread stalled 1.5 s: %lld ms", ms);
    QVERIFY2(ms >= 0 && ms < 300, qPrintable(QStringLiteral("%1 ms").arg(ms)));
    // The stale press never holds, not even until its let-go is heard.
    bool heldBetween = false;
    const QMetaObject::Connection watch = connect(m_doc->inputOutputMap(), &InputOutputMap::inputValueChanged, this,
                                                  [&]() { heldBetween = heldBetween || k->hazardHeld(); });
    waitForCheck();
    disconnect(watch);
    QVERIFY(!heldBetween);
    QVERIFY(!k->hazardHeld());
    QCOMPARE(at("CO2 jet"), 0);
    // A press that stands does hold.
    std::thread([this]() { readByDevice(QStringLiteral("1-Down"), 127); }).join();
    waitForCheck();
    QVERIFY(k->hazardHeld());
    std::thread([this]() { readByDevice(QStringLiteral("1-Down"), 0); }).join();
    waitForCheck();
    QVERIFY(!k->hazardHeld());
    // As does one from a source with no thread of its own, after that.
    QVERIFY(m_pmj->press(QStringLiteral("1-Down")));
    QVERIFY(k->hazardHeld());
    QVERIFY(m_pmj->release(QStringLiteral("1-Down")));
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::atOnceOnlyEverMakesSafe()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    QVERIFY(bindRole(D::HazardKill, QStringLiteral("3-Down")));
    K *k = m_doc->outputRuleKeeper();
    m_doc->setMode(Doc::Operate);
    const quint32 line = quint32(m_pmj->line());
    auto atOnce = [this](quint32 onLine, const char *control, uchar value) {
        const quint32 ch = m_pmj->channelOf(QLatin1String(control));
        std::thread([this, onLine, ch, value]() { emit m_stub->inputReadAtOnce(onLine, ch, value); }).join();
    };
    atOnce(line, "1-Down", 127);
    atOnce(line, "2-Down", 127);
    QVERIFY(!k->hazardHeld());
    QVERIFY(!k->hazardsArmed());
    // Armed the ordinary way; another line's Kill, and another control, are not ours.
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    QVERIFY(k->hazardsArmed());
    atOnce(line + 1, "3-Down", 127);
    atOnce(line, "4-Down", 127);
    atOnce(line, "3-Down", 0);              // the Kill let go: nothing
    QVERIFY(k->hazardsArmed());
    QVERIFY(!k->killPending());
    atOnce(line, "3-Down", 127);
    QVERIFY(!k->hazardsArmed());
    QTRY_VERIFY(!k->killPending());         // finished with no copy ever heard
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aReplugKeepsTheKillAtOnce()
{
    QVERIFY(bindRole(D::HazardHold, QStringLiteral("1-Down")));
    QVERIFY(bindRole(D::HazardArm, QStringLiteral("2-Down")));
    QVERIFY(bindRole(D::HazardKill, QStringLiteral("3-Down")));
    K *k = m_doc->outputRuleKeeper();
    m_doc->setMode(Doc::Operate);
    go();
    waitForCheck();
    std::thread([this]() { readByDevice(QStringLiteral("1-Down"), 127); }).join();
    waitForCheck();
    go();
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 255);
    QVERIFY(m_pmj->unplug());
    waitForCheck();
    QCOMPARE(at("CO2 jet"), 0);
    QVERIFY(!k->hazardHeld());
    QVERIFY(m_pmj->plug());
    waitForCheck();
    QVERIFY(m_doc->deskRecord()->isLive(D::HazardKill));
    QVERIFY(m_pmj->tap(QStringLiteral("2-Down")));
    QVERIFY(k->hazardsArmed());
    std::thread([this]() { readByDevice(QStringLiteral("3-Down"), 127); }).join();
    QVERIFY(!k->hazardsArmed());            // no event handled since
    waitForCheck();
    m_doc->setMode(Doc::Design);
}

void HazardArming_Test::aPatchGoesWhileItsDeviceSends()
{
    QVERIFY(bindRole(D::HazardKill, QStringLiteral("3-Down")));
    const quint32 line = quint32(m_pmj->line()), ch = m_pmj->channelOf(QStringLiteral("3-Down"));
    std::atomic<bool> done { false };
    std::thread device([&]() {
        while (!done)
        {
            emit m_stub->inputReadAtOnce(line, ch, 127);
            emit m_stub->inputReadAtOnce(line, ch, 0);
        }
    });
    InputOutputMap *iom = m_doc->inputOutputMap();
    for (int i = 0; i < 200; ++i)
    {
        iom->setInputPatch(kBoardUniverse, QString(), QString(), QLCIOPlugin::invalidLine());
        iom->setInputPatch(kBoardUniverse, m_stub->name(), QString(), line);
    }
    done = true;
    device.join();
    QCoreApplication::processEvents();
    QVERIFY(iom->inputPatch(kBoardUniverse) != nullptr);
    // One ear on the plugin, however often it was patched.
    int taps = 0;
    for (const QObject *o : m_stub->children())
        taps += o->inherits("HazardInputTap") ? 1 : 0;
    QCOMPARE(taps, 1);
}

void HazardArming_Test::manyKillsQueueOneFinish()
{
    struct Queued : public QObject
    {
        int calls = 0;
        bool eventFilter(QObject *, QEvent *e) override
        {
            calls += e->type() == QEvent::MetaCall ? 1 : 0;
            return false;
        }
    };
    QVERIFY(bindRole(D::HazardKill, QStringLiteral("3-Down")));
    const quint32 line = quint32(m_pmj->line()), ch = m_pmj->channelOf(QStringLiteral("3-Down"));
    K *k = m_doc->outputRuleKeeper();
    QCoreApplication::processEvents();
    QVERIFY(!k->killPending());
    Queued queued;
    k->installEventFilter(&queued);
    for (int round = 1; round <= 3; ++round)
    {
        std::thread([&]() {
            for (int i = 0; i < 1000; ++i)
            {
                emit m_stub->inputReadAtOnce(line, ch, 127);
                emit m_stub->inputReadAtOnce(line, ch, 0);
            }
        }).join();
        QVERIFY(k->killPending());          // every gate shut until it is finished
        QCoreApplication::processEvents();
        QVERIFY(!k->killPending());
        QCOMPARE(queued.calls, round);
    }
    k->removeEventFilter(&queued);
}

QTEST_GUILESS_MAIN(HazardArming_Test)
