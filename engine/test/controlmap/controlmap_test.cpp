/*
  Q Light Controller Plus - Unit test
  controlmap_test.cpp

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
#include <QEventLoop>
#include <QSignalSpy>
#include <QRegularExpression>
#include <QBuffer>
#include <QScopeGuard>
#include <QThread>
#include <QtTest>

#include "../common/stdprelude.h"
#define private public
#include "mastertimer.h"
#undef private
#include "controlmap_test.h"
#include "outputrulekeeper.h"
#include "qlcfile.h"
#include "showtreecontroller.h"
#include "inputoutputmap.h"
#include "functionparent.h"
#include "iopluginstub.h"
#include "qlcioplugin.h"
#include "showcontrol.h"
#include "fixturegroup.h"
#include "controlmap.h"
#include "outputrulekeeper.h"
#include "spotterstatus.h"
#include "mastertimer.h"
#include "inputpatch.h"
#include "qlcinputprofile.h"
#include "qlcinputchannel.h"
#include "qlcpalette.h"
#include "universe.h"
#include "fixture.h"
#include "chaser.h"
#include "scene.h"
#include "doc.h"

namespace
{
QByteArray saveShow(Doc *doc)
{
    QByteArray xml;
    QBuffer buffer(&xml);
    buffer.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&buffer);
    w.writeStartDocument();
    w.writeStartElement("Workspace");
    doc->saveXML(&w);
    w.writeEndElement();
    w.writeEndDocument();
    return xml;
}

bool loadShow(Doc *doc, const QByteArray &xml)
{
    QXmlStreamReader r(xml);
    r.readNextStartElement();       // Workspace
    r.readNextStartElement();       // Engine
    return doc->loadXML(r, false);
}

const quint32 kNote = 128 + 60;     // the MIDI plugin's note 60 on MIDI ch 1

/** The last light sent to @a channel; -1: none. */
int lastLight(const IOPluginStub *stub, quint32 channel)
{
    for (int i = stub->m_feedback.count() - 1; i >= 0; --i)
        if (stub->m_feedback.at(i).first == channel)
            return stub->m_feedback.at(i).second;
    return -1;
}
}

void ControlMap_Test::initTestCase()
{
}

void ControlMap_Test::init()
{
    m_doc = new Doc(this);
    QDir dir("../iopluginstub");
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    m_doc->ioPluginCache()->load(dir);
    QVERIFY2(!m_doc->ioPluginCache()->plugins().isEmpty(), "no I/O plugin stub in ../iopluginstub");
    m_stub = static_cast<IOPluginStub *>(m_doc->ioPluginCache()->plugins().at(0));
    m_stub->m_feedback.clear();
    m_stub->m_feedbackParams.clear();

    // The controller: the stub as universe 1's input, and its feedback line.
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setInputPatch(0, m_stub->name(), QString(), 0));
    QVERIFY(iom->setOutputPatch(0, m_stub->name(), QString(), 0, true));

    for (int i = 0; i < 4; ++i)
    {
        Fixture *fxi = new Fixture(m_doc);
        fxi->setName(QString("Dim %1").arg(i + 1));
        fxi->setAddress(quint32(i));
        fxi->setUniverse(0);
        fxi->setChannels(1);
        m_doc->addFixture(fxi);
    }
}

void ControlMap_Test::cleanup()
{
    for (Function *f : m_doc->functions())
        f->stop(FunctionParent::master());
    tick(3);
    delete m_doc;
    m_doc = nullptr;
    m_stub = nullptr;
}

void ControlMap_Test::send(quint32 channel, uchar value)
{
    m_stub->emitValueChanged(UINT_MAX, 0, channel, value);
    m_doc->inputOutputMap()->inputPatch(0)->flush(0);
    QCoreApplication::processEvents();
}

void ControlMap_Test::tick(int n)
{
    for (int i = 0; i < n; ++i)
        m_doc->masterTimer()->timerTick();
    QCoreApplication::processEvents();     // started / stopped, queued
    /* The lights are worked out once per turn of the event loop, not once
       per event (one pass asks the Chaser mutexes the MasterTimer thread
       holds), so the pass the first round asked for lands in this one. */
    QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
}

Scene *ControlMap_Test::scene(const QString &name, int channel)
{
    Scene *s = new Scene(m_doc);
    s->setName(name);
    const quint32 fid = m_doc->fixtures().at(channel)->id();
    s->addFixture(fid);
    s->setValue(fid, 0, 255);
    m_doc->addFunction(s);
    return s;
}

quint32 ControlMap_Test::cueList(int cues, QList<quint32> *cueIds)
{
    ShowTreeController *st = m_doc->showTree();
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName("All");
    m_doc->addFixtureGroup(g);
    g->assignFixture(m_doc->fixtures().at(0)->id());
    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer, m_doc);
    full->setName("Full");
    full->setValue(255);
    m_doc->addPalette(full);
    const quint32 prod = st->addProduction("Show");
    const quint32 listId = st->addCueList(prod, "Act 1");
    for (int i = 0; i < cues; ++i)
    {
        ShowTree::Target t;
        t.groups << g->id();
        const quint32 c = st->addCue(listId, i - 1, QString("Cue %1").arg(i + 1));
        st->setLayerLook(c, st->addLayer(c, t), st->lookForPalette(full->id()));
        if (cueIds != nullptr)
            *cueIds << c;
    }
    return listId;
}

quint32 ControlMap_Test::songList(QList<quint32> *cueIds, quint32 *prod)
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 listId = cueList(5, cueIds);
    quint32 p = ShowTree::invalidId();
    st->cueList(listId, &p);
    const QStringList numbers = { "1.0.1", "1.0.2", "2.0.1", "2.0.2", "3.0.1" };
    for (int i = 0; i < numbers.count(); ++i)
    {
        ShowTree::Cue c = *st->cue(cueIds->at(i));
        c.number = numbers.at(i);
        QString why;
        if (!st->setCue(c, &why))
            qWarning() << "songList:" << why;
    }
    st->setNumbering(p, ShowTree::Numbering::ShowPartIteration);
    if (prod != nullptr)
        *prod = p;
    return listId;
}

/* Learn: the next press (not a release) binds that control; learning
   doesn't fire, and the press that taught it isn't a press of the binding. */
void ControlMap_Test::learningBindsTheNextPress()
{
    Scene *a = scene("Warm", 0);
    ControlMap *cm = m_doc->controlMap();
    QSignalSpy changed(cm, &ControlMap::bindingsChanged);
    QSignalSpy heard(cm, &ControlMap::heard);

    cm->learn(ControlMap::function(a->id()));
    QVERIFY(cm->isListening());
    send(kNote, 0);                                  // a release: not heard
    QVERIFY(cm->binding(ControlMap::function(a->id())) == nullptr);
    send(kNote, 127);
    QCOMPARE(heard.count(), 1);
    QVERIFY(!cm->isListening());
    const ControlMap::Binding *b = cm->binding(ControlMap::function(a->id()));
    QVERIFY(b != nullptr);
    QCOMPARE(b->universe, 0u);
    QCOMPARE(b->channel, kNote);
    QCOMPARE(b->mode, ControlMap::Toggle);
    QCOMPARE(changed.count(), 1);
    QVERIFY(m_doc->isModified());
    tick();
    QVERIFY(!a->isRunning());                        // learning didn't fire it
    send(kNote, 0);                                  // its release does nothing
    tick();
    QVERIFY(!a->isRunning());
    send(kNote, 127);                                // the next press does
    tick();
    QVERIFY(a->isRunning());

    // listen() only says what was pressed.
    cm->listen();
    send(kNote + 1, 100);
    QCOMPARE(heard.count(), 2);
    QCOMPARE(heard.last().at(1).toUInt(), kNote + 1);
    QCOMPARE(cm->count(), 1);
}

void ControlMap_Test::toggleStartsAndStops()
{
    Scene *a = scene("Warm", 0);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kNote, ControlMap::function(a->id()), ControlMap::Toggle });

    send(kNote, 127);
    tick();
    QVERIFY(a->isRunning());
    send(kNote, 0);                                  // release: nothing
    tick();
    QVERIFY(a->isRunning());
    send(kNote, 127);
    tick();
    QVERIFY(!a->isRunning());

    // A fader (a CC going on sending values) is one press, not many.
    send(kNote, 0);
    send(kNote, 20);
    send(kNote, 60);
    send(kNote, 90);
    tick();
    QVERIFY(a->isRunning());

    // Another control does nothing.
    send(kNote + 2, 127);
    tick();
    QVERIFY(a->isRunning());

    // Toggle stops it whatever started it.
    send(kNote, 0);
    a->stop(FunctionParent::master());
    tick();
    a->start(m_doc->masterTimer(), FunctionParent::master());
    tick();
    send(kNote, 127);
    tick();
    QVERIFY(!a->isRunning());
}

void ControlMap_Test::momentaryIsOnWhileHeld()
{
    Scene *a = scene("Flash", 0);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kNote, ControlMap::function(a->id()), ControlMap::Momentary });

    send(kNote, 127);
    tick();
    QVERIFY(a->isRunning());
    send(kNote, 0);
    tick();
    QVERIFY(!a->isRunning());

    // Running already (started elsewhere): the release leaves it running.
    a->start(m_doc->masterTimer(), FunctionParent::master());
    tick();
    send(kNote, 127);
    send(kNote, 0);
    tick();
    QVERIFY(a->isRunning());
}

void ControlMap_Test::startOnlyAndStopOnly()
{
    Scene *a = scene("Warm", 0);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kNote, ControlMap::function(a->id()), ControlMap::StartOnly });
    cm->setBinding({ 0, kNote + 1, ControlMap::function(a->id()), ControlMap::StopOnly });
    // One target, one control: the second replaced the first.
    QCOMPARE(cm->count(), 1);
    QVERIFY(!cm->isBound(0, kNote));

    Scene *b = scene("Cool", 1);
    cm->setBinding({ 0, kNote, ControlMap::function(b->id()), ControlMap::StartOnly });
    QVERIFY(cm->setMode(ControlMap::function(a->id()), ControlMap::StopOnly));

    for (int i = 0; i < 2; ++i)
    {
        send(kNote, 127);
        send(kNote, 0);
        tick();
        QVERIFY(b->isRunning());                     // start only: twice is still on
    }
    send(kNote + 1, 127);                            // stop only, on a stopped one
    send(kNote + 1, 0);
    tick();
    QVERIFY(!a->isRunning());
    a->start(m_doc->masterTimer(), FunctionParent::master());
    tick();
    send(kNote + 1, 127);
    tick();
    QVERIFY(!a->isRunning());
}

void ControlMap_Test::oneControlOneTarget()
{
    Scene *a = scene("A", 0);
    Scene *b = scene("B", 1);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kNote, ControlMap::function(a->id()), ControlMap::Toggle });
    cm->setBinding({ 0, kNote, ControlMap::function(b->id()), ControlMap::Toggle });
    QCOMPARE(cm->count(), 1);
    QVERIFY(cm->binding(ControlMap::function(a->id())) == nullptr);
    send(kNote, 127);
    tick();
    QVERIFY(b->isRunning());
    QVERIFY(!a->isRunning());

    QVERIFY(cm->removeBinding(ControlMap::function(b->id())));
    QVERIFY(!cm->removeBinding(ControlMap::function(b->id())));
    send(kNote, 0);
    send(kNote, 127);
    tick();
    QVERIFY(b->isRunning());                         // nothing fired: still on
    QVERIFY(cm->isEmpty());
}

/* The control's light: on while what it fires runs, off when it stops,
   sent on binding and on removal, with the profile's parameters. */
void ControlMap_Test::theLightFollowsWhatItFires()
{
    Scene *a = scene("Warm", 0);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kNote, ControlMap::function(a->id()), ControlMap::Toggle });
    QVERIFY(!m_stub->m_feedback.isEmpty());
    // Dim: it isn't running, and a press would fire it (CS3).
    QCOMPARE(m_stub->m_feedback.last(), qMakePair(kNote, uchar(30)));

    send(kNote, 127);
    tick();
    QCOMPARE(m_stub->m_feedback.last(), qMakePair(kNote, uchar(255)));
    send(kNote, 0);
    send(kNote, 127);
    tick(3);
    QCOMPARE(m_stub->m_feedback.last(), qMakePair(kNote, uchar(30)));

    // Started from elsewhere (a VC button, the Workbench): lit too.
    a->start(m_doc->masterTimer(), FunctionParent::master());
    tick();
    QCOMPARE(m_stub->m_feedback.last(), qMakePair(kNote, uchar(255)));

    // Plugged back in: every light sent again.
    m_stub->m_feedback.clear();
    cm->resendFeedback();
    QCOMPARE(m_stub->m_feedback.count(), 1);
    QCOMPARE(m_stub->m_feedback.last(), qMakePair(kNote, uchar(255)));

    // Removed: off.
    cm->removeBinding(ControlMap::function(a->id()));
    QCOMPARE(m_stub->m_feedback.last(), qMakePair(kNote, uchar(0)));
}

/* CS3. The light has five things to say, each read from the one place that
   owns the answer: dark (a press would do nothing), dim (ready), bright
   (running), two blinks (the guard held a GO) and the stop's own lit.
   Here: ready, running, and a Stop-only control with nothing to stop. */
void ControlMap_Test::theLightSaysReadyRunningAndDark()
{
    Scene *a = scene("Warm", 0);
    ControlMap *cm = m_doc->controlMap();
    const ControlMap::Target target = ControlMap::function(a->id());
    cm->setBinding({ 0, kNote, target, ControlMap::Toggle });

    // Ready: dim, which is MIDI velocity 15 (the value halves on the wire).
    QCOMPARE(cm->lamp(*cm->binding(target)), ControlMap::LampStandby);
    QCOMPARE(lastLight(m_stub, kNote), 30);
    QCOMPARE(ControlMap::lampName(ControlMap::LampStandby), QString("Ready"));

    send(kNote, 127);
    tick();
    QVERIFY(a->isRunning());
    QCOMPARE(cm->lamp(*cm->binding(target)), ControlMap::LampRunning);
    QCOMPARE(lastLight(m_stub, kNote), 255);

    // Stop only while it runs: bright, and a press stops it.
    QVERIFY(cm->setMode(target, ControlMap::StopOnly));
    QCOMPARE(lastLight(m_stub, kNote), 255);
    send(kNote, 0);
    send(kNote, 127);
    tick(3);
    QVERIFY(!a->isRunning());
    // Nothing to stop: a press of it does nothing, so it is dark -- not dim.
    QCOMPARE(cm->lamp(*cm->binding(target)), ControlMap::LampOff);
    QCOMPARE(lastLight(m_stub, kNote), 0);
    QCOMPARE(ControlMap::lampName(ControlMap::LampOff), QString("Dark"));

    // Back to Toggle: ready again (the mode change alone sends the light).
    QVERIFY(cm->setMode(target, ControlMap::Toggle));
    QCOMPARE(lastLight(m_stub, kNote), 30);

    // The thing it fired is gone: dark, as its binding goes with it.
    QVERIFY(m_doc->deleteFunction(a->id()));
    QCOMPARE(lastLight(m_stub, kNote), 0);
}

/* The press rule itself (board Q269), shown on the desk: a hit whose place
   is not live is dark, so the operator does not find out by pressing. */
void ControlMap_Test::aLightIsDarkWhereAPressWouldBeRefused()
{
    ShowTreeController *st = m_doc->showTree();
    QList<quint32> cues;
    const quint32 listId = cueList(2, &cues);
    // A hit under cue 1: its place is live only while that cue is.
    const quint32 hit = st->addHit(ShowTree::HitScope::Cue, cues.at(0), "Stab");
    QVERIFY(hit != ShowTree::invalidId());
    ShowTree::Target t;
    t.groups << m_doc->fixtureGroups().at(0)->id();
    st->setLayerLook(hit, st->addLayer(hit, t), st->lookForPalette(m_doc->palettes().at(0)->id()));

    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 20, ControlMap::hit(hit), ControlMap::Toggle });
    const ControlMap::Binding *b = cm->binding(ControlMap::hit(hit));
    QVERIFY(b != nullptr);

    // Operate with the list stopped: the cue is not live, so dark.
    m_doc->setMode(Doc::Operate);
    QCoreApplication::processEvents();
    tick(2);
    QVERIFY(!st->isHitArmed(hit));
    QCOMPARE(cm->lamp(*b), ControlMap::LampOff);
    QCOMPARE(lastLight(m_stub, 20), 0);

    // Cue 1 live: the place is live, so the pad is dim -- press me.
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(listId)->chaser));
    QVERIFY(chaser != nullptr);
    chaser->start(m_doc->masterTimer(), FunctionParent::master());
    tick(2);
    QCOMPARE(st->runningCue(listId), cues.at(0));
    QVERIFY(st->isHitArmed(hit));
    QCOMPARE(cm->lamp(*b), ControlMap::LampStandby);
    QCOMPARE(lastLight(m_stub, 20), 30);

    // GO to cue 2: cue 1 has left the stage, so the pad goes dark -- worked
    // out on the cue change, not per frame (hitArmingChanged).
    ShowControl::Request r;
    r.chaser = chaser->id();
    r.command = ShowControl::Go;
    QVERIFY(m_doc->showControl()->run(r, ShowControl::RouteOther));
    tick(3);
    QCOMPARE(st->runningCue(listId), cues.at(1));
    QVERIFY(!st->isHitArmed(hit));
    QCOMPARE(lastLight(m_stub, 20), 0);
}

/* The PMJ Black 1 idles at its profile's dim level (15): a ready light
   sent at MIDI 15 was the board's idle glow, so a hit live in its place
   looked unlit. There a press that would fire is lit at the profile's lit
   level, and anything else is its dim level. */
void ControlMap_Test::hitLampLitOnlyInItsPlace()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    QLCInputProfile *desk = new QLCInputProfile();
    // The PMJ Black 1's profile, the one desk that idles dim (ControlMap::idlesDim()).
    desk->setManufacturer(QStringLiteral("PMJ"));
    desk->setModel(QStringLiteral("Black 1"));
    desk->setType(QLCInputProfile::MIDI);
    QLCInputChannel *key = new QLCInputChannel();
    key->setName(QStringLiteral("Key"));
    key->setType(QLCInputChannel::Button);
    key->setRange(15, 127);         // as PMJ-Black-1.qxi: <Feedback LowerValue="15" UpperValue="127"/>
    QVERIFY(desk->insertChannel(20, key));
    QLCInputChannel *stopKey = key->createCopy();
    QVERIFY(desk->insertChannel(41, stopKey));
    QVERIFY(iom->addProfile(desk));
    QVERIFY(iom->setInputPatch(0, m_stub->name(), QString(), 0, desk->name()));

    ControlMap *cm = m_doc->controlMap();
    uchar dim = 0, lit = 0;
    QVERIFY(cm->profileLampRange(0, 20, &dim, &lit));
    QCOMPARE(int(dim), 30);         // MIDI 15 after the plugin halves it
    QCOMPARE(int(lit), 255);        // MIDI 127
    QVERIFY(!cm->profileLampRange(0, 21, nullptr, nullptr));   // a control the profile does not light

    ShowTreeController *st = m_doc->showTree();
    QList<quint32> cues;
    const quint32 listId = cueList(2, &cues);
    const quint32 hit = st->addHit(ShowTree::HitScope::Cue, cues.at(0), "Stab");
    QVERIFY(hit != ShowTree::invalidId());
    ShowTree::Target t;
    t.groups << m_doc->fixtureGroups().at(0)->id();
    st->setLayerLook(hit, st->addLayer(hit, t), st->lookForPalette(m_doc->palettes().at(0)->id()));
    cm->setBinding({ 0, 20, ControlMap::hit(hit), ControlMap::Toggle });
    const ControlMap::Binding *b = cm->binding(ControlMap::hit(hit));
    QVERIFY(b != nullptr);

    // Operate, the list stopped: its place is not live -- dim, not lit.
    m_doc->setMode(Doc::Operate);
    QCoreApplication::processEvents();
    tick(2);
    QVERIFY(!st->isHitArmed(hit));
    QCOMPARE(cm->lamp(*b), ControlMap::LampOff);
    QCOMPARE(lastLight(m_stub, 20), 30);

    // Its cue live: lit (it was MIDI 15, the board's idle glow).
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(listId)->chaser));
    QVERIFY(chaser != nullptr);
    chaser->start(m_doc->masterTimer(), FunctionParent::master());
    tick(2);
    QVERIFY(st->isHitArmed(hit));
    QCOMPARE(cm->lamp(*b), ControlMap::LampStandby);
    QCOMPARE(lastLight(m_stub, 20), 255);

    // Fired: lit while it runs.
    send(20, 127);
    send(20, 0);
    tick(3);
    QCOMPARE(cm->lamp(*b), ControlMap::LampRunning);
    QCOMPARE(lastLight(m_stub, 20), 255);
    send(20, 127);      // Toggle: let it go
    send(20, 0);
    tick(3);

    // GO past its cue: dim again, with no press.
    ShowControl::Request r;
    r.chaser = chaser->id();
    r.command = ShowControl::Go;
    QVERIFY(m_doc->showControl()->run(r, ShowControl::RouteOther));
    tick(3);
    QVERIFY(!st->isHitArmed(hit));
    QCOMPARE(lastLight(m_stub, 20), 30);

    // The emergency stop on such a key: lit at rest (it always works), then
    // lit / dim after ALL OFF until the next GO.
    cm->setBlinkMs(20);
    cm->setBinding({ 0, 41, ControlMap::emergencyStop(), ControlMap::StartOnly });
    QCoreApplication::processEvents();
    QCOMPARE(lastLight(m_stub, 41), 255);
    const int before = m_stub->m_feedback.count();
    m_doc->outputRuleKeeper()->emergencyStop();
    tick(3);
    // Waited for, not timed: a machine that stalls runs a 20 ms timer once, not ten times.
    auto blinked = [&]() {
        QSet<int> seen;
        for (int i = before; i < m_stub->m_feedback.count(); ++i)
            if (m_stub->m_feedback.at(i).first == 41)
                seen.insert(m_stub->m_feedback.at(i).second);
        return seen.contains(255) && seen.contains(30);
    };
    QVERIFY2(QTest::qWaitFor(blinked, 5000), "the stop did not blink lit / dim after ALL OFF");
    QCOMPARE(lastLight(m_stub, 20), 30);   // and nothing else is ready after ALL OFF
    // The next GO ends it: lit and still.
    QVERIFY(m_doc->showControl()->run(r, ShowControl::RouteOther));
    tick(3);
    QTRY_VERIFY_WITH_TIMEOUT(!m_doc->outputRuleKeeper()->emergencyStopped(), 2000);
    QTest::qWait(100);
    QCOMPARE(lastLight(m_stub, 41), 255);
    const int still = m_stub->m_feedback.count();
    QTest::qWait(100);
    for (int i = still; i < m_stub->m_feedback.count(); ++i)
        QVERIFY(m_stub->m_feedback.at(i).first != 41 || m_stub->m_feedback.at(i).second == 255);
}

/* Only the PMJ idles dim. The APC mini mk2 (Feedback 1/26) and the
   Launchpad Mini MK3 (LowerValue 100) give a lower value too, but it is a
   colour: the Launchpad's lamps are what 63dafbfa467c sent -- 30 ready, 0
   ready with Lights="onoff", 255 running, 0 for a press that would do
   nothing, the stop 30 at rest whatever the switch and 255 stopped. The
   APC mini mk2 has its layout's levels (the lamp rule, SurfaceLamps): the
   job's colour (blue 45, the stop red 5, sent doubled) on its 25 %
   channel when ready, its 100 % one when running. Their real profiles. */
void ControlMap_Test::padsWithALowerValueKeepTheirLamps()
{
    const struct { const char *file; quint32 channel; int ready, running, stopReady, stopped, readyCh, runningCh; } pads[] = {
        { "Akai-APCMini-mk2.qxi", 128, 90, 90, 10, 10, 1, 6 },
        { "Novation-LaunchPadMiniMK3.qxi", 99, 30, 255, 30, 255, -1, -1 },
    };
    auto lastChannel = [this](quint32 channel) {
        for (int i = int(m_stub->m_feedback.count()) - 1; i >= 0; --i)
            if (m_stub->m_feedback.at(i).first == channel)
            {
                const QVariant p = m_stub->m_feedbackParams.value(i);
                return p.isValid() ? p.toInt() : -1;
            }
        return -2;
    };
    InputOutputMap *iom = m_doc->inputOutputMap();
    ControlMap *cm = m_doc->controlMap();
    Scene *a = scene("Warm", 0);
    for (const auto &pad : pads)
    {
        const QString path = QStringLiteral(QLC_INPUT_PROFILES_DIR "/") + QLatin1String(pad.file);
        QLCInputProfile *loaded = QLCInputProfile::loader(path);
        QVERIFY2(loaded != nullptr, qPrintable(path));
        QLCInputProfile *profile = iom->profile(loaded->name());
        if (profile == nullptr)
        {
            QVERIFY(iom->addProfile(loaded));
            profile = loaded;
        }
        else
        {
            delete loaded;      // the Doc has it already
        }
        QLCInputChannel *ich = profile->channel(pad.channel);
        QVERIFY(ich != nullptr && ich->lowerValue() > 0);      // the case the rule must not take
        QVERIFY(!ControlMap::idlesDim(profile->name()));
        QVERIFY(iom->setInputPatch(0, m_stub->name(), QString(), 0, profile->name()));
        QVERIFY(!cm->profileLampRange(0, pad.channel, nullptr, nullptr));
        const quint32 ch = pad.channel;
        const ControlMap::Target target = ControlMap::function(a->id());
        cm->setBinding({ 0, ch, target, ControlMap::Toggle });
        QCOMPARE(lastLight(m_stub, ch), pad.ready);         // ready, dim
        if (pad.readyCh >= 0)
            QCOMPARE(lastChannel(ch), pad.readyCh);
        cm->setDimWhenReady(false);
        QCOMPARE(lastLight(m_stub, ch), 0);                 // Lights="onoff"
        cm->setDimWhenReady(true);
        QCOMPARE(lastLight(m_stub, ch), pad.ready);
        send(ch, 127);
        tick(3);
        QVERIFY(a->isRunning());
        QCOMPARE(lastLight(m_stub, ch), pad.running);       // running
        if (pad.runningCh >= 0)
            QCOMPARE(lastChannel(ch), pad.runningCh);
        send(ch, 0);
        send(ch, 127);
        send(ch, 0);
        tick(3);
        QVERIFY(!a->isRunning());
        QVERIFY(cm->setMode(target, ControlMap::StopOnly));
        QCOMPARE(lastLight(m_stub, ch), 0);                 // a press would do nothing
        QVERIFY(cm->removeBinding(target));

        cm->setBinding({ 0, ch, ControlMap::emergencyStop(), ControlMap::StartOnly });
        cm->setDimWhenReady(false);
        QCOMPARE(lastLight(m_stub, ch), pad.stopReady);     // the stop: never dimmed away
        cm->setDimWhenReady(true);
        QCOMPARE(lastLight(m_stub, ch), pad.stopReady);
        m_doc->outputRuleKeeper()->emergencyStop();
        tick(3);
        QCOMPARE(lastLight(m_stub, ch), pad.stopped);       // stopped: lit and still
        QTest::qWait(100);
        QCOMPARE(lastLight(m_stub, ch), pad.stopped);
        m_doc->outputRuleKeeper()->noteGo();
        tick(3);
        QVERIFY(cm->removeBinding(ControlMap::emergencyStop()));
    }
}

/* After an emergency stop every light is dark until the next GO, and the
   stop's own control is lit: one status source with the footer and the pad
   (OutputRuleKeeper::emergencyStopped()). */
void ControlMap_Test::theLightGoesDarkAfterTheStopUntilTheNextGo()
{
    Scene *a = scene("Warm", 0);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kNote, ControlMap::function(a->id()), ControlMap::Toggle });
    cm->setBinding({ 0, 40, ControlMap::emergencyStop(), ControlMap::StartOnly });
    QCOMPARE(lastLight(m_stub, kNote), 30);
    // The stop is ready at every moment, so it can be found in the dark.
    QCOMPARE(lastLight(m_stub, 40), 30);

    m_doc->outputRuleKeeper()->emergencyStop();
    tick(3);
    QVERIFY(m_doc->outputRuleKeeper()->emergencyStopped());
    QCOMPARE(cm->lamp(*cm->binding(ControlMap::emergencyStop())), ControlMap::LampStopped);
    QCOMPARE(lastLight(m_stub, 40), 255);      // the stop says the show is stopped
    QCOMPARE(lastLight(m_stub, kNote), 0);     // dark until the next GO
    QCOMPARE(ControlMap::lampName(ControlMap::LampStopped), QString("Stopped"));

    // The first GO after the stop ends it: the lights come back.
    m_doc->outputRuleKeeper()->noteGo();
    tick(3);
    QVERIFY(!m_doc->outputRuleKeeper()->emergencyStopped());
    QCOMPARE(lastLight(m_stub, 40), 30);       // ready again
    QCOMPARE(lastLight(m_stub, kNote), 30);
}

/* The double-GO guard held a command: every control that GOes that list
   blinks twice and then says what it says now -- the same notice the Run
   tab, the footer and the pad get (guard rule 2). */
void ControlMap_Test::aHeldGoBlinksTheControlTwice()
{
    QList<quint32> cues;
    const quint32 listId = cueList(3, &cues);
    ShowTreeController *st = m_doc->showTree();
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(listId)->chaser));
    QVERIFY(chaser != nullptr);

    ControlMap *cm = m_doc->controlMap();
    cm->setBlinkMs(1);
    cm->setBinding({ 0, 10, ControlMap::cueList(listId), ControlMap::Toggle });
    ShowControl *sc = m_doc->showControl();
    sc->setGoGuardMs(ShowControl::maxGoGuardMs());
    // A clock that stands still, so a loaded machine still holds (a GO
    // after a GO is held only until its cue has begun, Q328).
    sc->setGuardClock([]() { return qint64(100000); });
    auto unhook = qScopeGuard([sc]() {
        sc->setGoGuardMs(0);
        sc->setGuardClock(ShowControl::GuardClock());
    });

    send(10, 127);                      // the first GO is carried out
    tick(2);
    QVERIFY(chaser->isRunning());
    QSignalSpy held(sc, &ShowControl::commandHeld);
    m_stub->m_feedback.clear();
    send(10, 0);
    send(10, 127);                      // a second GO inside the window
    tick(2);
    QCOMPARE(held.count(), 1);

    // On, off, on, off, then the truth (bright: the list runs).
    QTRY_COMPARE(m_stub->m_feedback.count(), 5);
    QList<int> blink;
    for (const auto &f : m_stub->m_feedback)
        if (f.first == 10u)
            blink << int(f.second);
    QCOMPARE(blink, QList<int>({ 255, 0, 255, 0, 255 }));
    QVERIFY(!cm->isBlinking(*cm->binding(ControlMap::cueList(listId))));
    QVERIFY(chaser->isRunning());       // the held GO did not advance the list
    QCOMPARE(st->runningCue(listId), cues.at(0));

    /* The trigger removed in the middle of a blink: it stops at once and
       goes dark, rather than blink on for a control that fires nothing.
       Slow steps, so the chain is certainly still in flight. */
    cm->setBlinkMs(50);
    send(10, 0);
    send(10, 127);
    tick(2);
    QVERIFY2(cm->isBlinking(*cm->binding(ControlMap::cueList(listId))), "the second hold did not blink");
    QVERIFY(cm->removeBinding(ControlMap::cueList(listId)));
    QCOMPARE(lastLight(m_stub, 10), 0);
    m_stub->m_feedback.clear();
    QTest::qWait(250);                  // the three steps left would have fallen here
    QVERIFY2(m_stub->m_feedback.isEmpty(), "a removed trigger's control was still blinking");
}

/* A cue list a GO would do nothing with -- every cue cut for the rehearsal
   -- is dark, read from ShowControl::standbyStep() and not from the
   Control Map's own guess. */
void ControlMap_Test::aCueListWithNothingToGoIsDark()
{
    QList<quint32> cues;
    const quint32 listId = cueList(2, &cues);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 10, ControlMap::cueList(listId), ControlMap::Toggle });
    QCOMPARE(lastLight(m_stub, 10), 30);        // ready: GO plays cue 1

    // Every cue cut: a GO would play nothing, so the control goes dark --
    // and it follows the edit by itself (one pass per batch of edits).
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(st->setCuesSkipped(cues, true));
    tick(2);
    QCOMPARE(cm->lamp(*cm->binding(ControlMap::cueList(listId))), ControlMap::LampOff);
    QCOMPARE(lastLight(m_stub, 10), 0);

    QVERIFY(st->setCuesSkipped({ cues.at(1) }, false));
    tick(2);
    QCOMPARE(lastLight(m_stub, 10), 30);
}

/* A pad whose lights take a colour in the velocity and not a brightness
   (the APCs) shows nothing at a dim level: the dim light switches off, a
   ready control stays dark, and running and stopped are unchanged. Saved
   with the show; a show with it on saves as before. */
void ControlMap_Test::theDimLightIsSwitchableAndSavedWithTheShow()
{
    Scene *a = scene("Warm", 0);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kNote, ControlMap::function(a->id()), ControlMap::Toggle });
    QVERIFY(cm->dimWhenReady());
    QCOMPARE(lastLight(m_stub, kNote), 30);

    cm->setDimWhenReady(false);
    QCOMPARE(lastLight(m_stub, kNote), 0);      // ready, and dark
    // Still bright while it runs.
    send(kNote, 127);
    tick();
    QCOMPARE(lastLight(m_stub, kNote), 255);
    send(kNote, 0);
    send(kNote, 127);
    tick(3);
    QCOMPARE(lastLight(m_stub, kNote), 0);
    // The lamp itself still says Ready: only the value sent changes.
    QCOMPARE(cm->lamp(*cm->binding(ControlMap::function(a->id()))), ControlMap::LampStandby);

    const QByteArray xml = saveShow(m_doc);
    QVERIFY(xml.contains("Lights=\"onoff\""));
    QVERIFY(loadShow(m_doc, xml));
    QVERIFY(!m_doc->controlMap()->dimWhenReady());
    QCOMPARE(lastLight(m_stub, kNote), 0);

    m_doc->controlMap()->setDimWhenReady(true);
    const QByteArray on = saveShow(m_doc);
    QVERIFY(!on.contains("Lights="));           // a show with it on saves as before
    QVERIFY(loadShow(m_doc, on));
    QVERIFY(m_doc->controlMap()->dimWhenReady());
}

/* A desk that vanishes mid-show and comes back (a USB hub, a knocked
   cable, the same board re-enumerated as another device) has a dark board
   when it returns: every light is sent again, changed or not, and each
   says what it says now and not what it said when the cable went. */
void ControlMap_Test::theLightsComeBackWhenTheControllerDoes()
{
    Scene *a = scene("Warm", 0);
    Scene *b = scene("Cool", 1);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kNote, ControlMap::function(a->id()), ControlMap::Toggle });
    cm->setBinding({ 0, kNote + 1, ControlMap::function(b->id()), ControlMap::Toggle });
    send(kNote, 127);
    tick(2);
    QVERIFY(a->isRunning());
    QCOMPARE(lastLight(m_stub, kNote), 255);

    InputOutputMap *iom = m_doc->inputOutputMap();
    emit iom->inputDeviceDisconnected(0, m_stub->name(), QString("Fake"));
    tick(3);
    // While it is gone the scene is stopped from the Workbench: the board
    // cannot be told, and must not be believed when it comes back.
    a->stop(FunctionParent::master());
    tick(3);
    m_stub->m_feedback.clear();

    // Back -- as another device behind the same patch. (The replug's dump
    // guard is triggerIgnoresTheReplugDump's: not under test here.)
    cm->setDumpWindowMs(0);
    emit iom->inputDeviceConnected(0, m_stub->name(), QString("Fake 2"));
    QCoreApplication::processEvents();
    QCOMPARE(m_stub->m_feedback.count(), 2);        // both lights, not only what changed
    QCOMPARE(lastLight(m_stub, kNote), 30);         // ready, not the 255 it was left at
    QCOMPARE(lastLight(m_stub, kNote + 1), 30);

    // A universe that is no longer patched at all: nothing crashes and
    // nothing is sent (the show runs on without a desk).
    iom->setOutputPatch(0, QString(), QString(), 0, true);
    QVERIFY(iom->feedbackPatch(0) == nullptr);
    m_stub->m_feedback.clear();
    cm->resendFeedback();
    QVERIFY(m_stub->m_feedback.isEmpty());
    send(kNote, 127);
    tick(2);
    QVERIFY(a->isRunning());                        // it still fires
}

/* Review finding 2. A new show takes the desk dark with it. Without this
   a File > New left every learned control lit as the last show had it --
   and with the bindings gone there was nothing left to correct them. */
void ControlMap_Test::aNewShowTakesTheLightsWithIt()
{
    Scene *a = scene("Warm", 0);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kNote, ControlMap::function(a->id()), ControlMap::Toggle });
    cm->setBinding({ 0, 40, ControlMap::emergencyStop(), ControlMap::StartOnly });
    send(kNote, 127);
    tick(2);
    QVERIFY(a->isRunning());
    QCOMPARE(lastLight(m_stub, kNote), 255);
    QCOMPARE(lastLight(m_stub, 40), 30);

    m_stub->m_feedback.clear();
    cm->reset();                            // a new show
    QVERIFY(cm->isEmpty());
    // Every control it lit is sent 0: nothing of the old show is left lit.
    QCOMPARE(m_stub->m_feedback.count(), 2);
    QCOMPARE(lastLight(m_stub, kNote), 0);
    QCOMPARE(lastLight(m_stub, 40), 0);
    // And nothing is left that would light them again.
    m_stub->m_feedback.clear();
    cm->resendFeedback();
    QVERIFY(m_stub->m_feedback.isEmpty());
}

/* Review finding 3. The dim switch is for a pad whose lights are colours;
   it must never take the panic button's light away, because a stop nobody
   can find on a dark stage is not a stop. */
void ControlMap_Test::theDimSwitchNeverDarkensTheStop()
{
    Scene *a = scene("Warm", 0);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kNote, ControlMap::function(a->id()), ControlMap::Toggle });
    cm->setBinding({ 0, 40, ControlMap::emergencyStop(), ControlMap::StartOnly });
    QCOMPARE(lastLight(m_stub, kNote), 30);
    QCOMPARE(lastLight(m_stub, 40), 30);

    cm->setDimWhenReady(false);
    QCOMPARE(lastLight(m_stub, kNote), 0);      // a scene's ready light goes
    QCOMPARE(lastLight(m_stub, 40), 30);        // the stop's does not

    // Still lit while the show is stopped, and dim again after a GO.
    m_doc->outputRuleKeeper()->emergencyStop();
    tick(3);
    QCOMPARE(lastLight(m_stub, 40), 255);
    m_doc->outputRuleKeeper()->noteGo();
    tick(3);
    QCOMPARE(lastLight(m_stub, 40), 30);
    // Saved and loaded back, the stop still has its light.
    QVERIFY(loadShow(m_doc, saveShow(m_doc)));
    QVERIFY(!m_doc->controlMap()->dimWhenReady());
    QCOMPARE(lastLight(m_stub, 40), 30);
}

/* Review finding 1. A collection starting many scenes sends one
   functionStarted each; the lights are worked out once for the batch, not
   once per scene -- a pass asks ShowControl for each cue-list binding's
   standby cue, and that takes the Chaser mutexes the MasterTimer thread
   holds while it steps. */
void ControlMap_Test::manyFunctionsAtOnceAreOneLightPass()
{
    QList<quint32> cues;
    const quint32 listId = cueList(2, &cues);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 10, ControlMap::cueList(listId), ControlMap::Toggle });
    QList<Scene *> scenes;
    for (int i = 0; i < 4; ++i)
        scenes << scene(QString("S%1").arg(i), i);
    cm->setBinding({ 0, kNote, ControlMap::function(scenes.at(0)->id()), ControlMap::Toggle });
    tick(2);

    QSignalSpy passes(cm, &ControlMap::lampsChanged);
    for (Scene *sc : scenes)
        sc->start(m_doc->masterTimer(), FunctionParent::master());
    tick(2);
    for (Scene *sc : scenes)
        QVERIFY(sc->isRunning());
    QCOMPARE(lastLight(m_stub, kNote), 255);        // the light is right
    QCOMPARE(passes.count(), 1);                    // and was worked out once

    // The same on the way back down.
    passes.clear();
    for (Scene *sc : scenes)
        sc->stop(FunctionParent::master());
    tick(3);
    QCOMPARE(lastLight(m_stub, kNote), 30);
    QCOMPARE(passes.count(), 1);
}

/* A light nothing changed about is not sent again: a mode switch or a
   production change with a bank of pads must not flood the MIDI line. */
void ControlMap_Test::aLightThatDidNotChangeIsNotSentAgain()
{
    Scene *a = scene("Warm", 0);
    Scene *b = scene("Cool", 1);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kNote, ControlMap::function(a->id()), ControlMap::Toggle });
    cm->setBinding({ 0, kNote + 1, ControlMap::function(b->id()), ControlMap::Toggle });

    // The feedback line just given has its lights sent once (SurfaceSetup::lampsAgain()): let that land first.
    QCoreApplication::processEvents();
    m_stub->m_feedback.clear();
    m_doc->setMode(Doc::Operate);               // a scene fires in both modes
    QCoreApplication::processEvents();
    tick(2);
    QCOMPARE(m_stub->m_feedback.count(), 0);    // nothing to say: nothing sent

    a->start(m_doc->masterTimer(), FunctionParent::master());
    tick(2);
    QCOMPARE(m_stub->m_feedback.count(), 1);    // one light, not both
    QCOMPARE(m_stub->m_feedback.last(), qMakePair(kNote, uchar(255)));

    // A device plugged back in sends every light, changed or not.
    m_stub->m_feedback.clear();
    cm->resendFeedback();
    QCOMPARE(m_stub->m_feedback.count(), 2);
}

void ControlMap_Test::aCueListGoesAndACueJumps()
{
    ShowTreeController *st = m_doc->showTree();
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName("All");
    m_doc->addFixtureGroup(g);
    g->assignFixture(m_doc->fixtures().at(0)->id());
    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer, m_doc);
    full->setName("Full");
    full->setValue(255);
    m_doc->addPalette(full);
    const quint32 prod = st->addProduction("Show");
    const quint32 listId = st->addCueList(prod, "Act 1");
    QList<quint32> cues;
    for (int i = 0; i < 3; ++i)
    {
        ShowTree::Target t;
        t.groups << g->id();
        const quint32 c = st->addCue(listId, i - 1, QString("Cue %1").arg(i + 1));
        st->setLayerLook(c, st->addLayer(c, t), st->lookForPalette(full->id()));
        cues << c;
    }
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(listId)->chaser));
    QVERIFY(chaser != nullptr);

    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 10, ControlMap::cueList(listId), ControlMap::Toggle });
    cm->setBinding({ 0, 11, ControlMap::cue(cues.at(2)), ControlMap::Toggle });
    cm->setBinding({ 0, 12, ControlMap::cueList(listId), ControlMap::StopOnly });
    QCOMPARE(cm->count(), 2);                       // one control per target: 12 replaced 10
    cm->setBinding({ 0, 10, ControlMap::cueList(listId), ControlMap::Toggle });
    QCOMPARE(cm->targetName(ControlMap::cueList(listId)), QString("Cue list: Act 1"));
    QVERIFY(cm->targetName(ControlMap::cue(cues.at(2))).contains("Act 1"));

    // The one GO path (docs/design/RUN_COMMANDS.md): each GO and Stop
    // comes through ShowControl::run(), as the Control Map's.
    QList<ShowControl::Route> routes;
    ShowControl *sc = m_doc->showControl();
    sc->setRunHandler([&routes, sc](const ShowControl::Request &r, ShowControl::Route route) {
        routes << route;
        return sc->execute(r);
    });
    auto unhook = qScopeGuard([sc]() { sc->setRunHandler(nullptr); });

    QSignalSpy fired(cm, &ControlMap::fired);
    send(10, 127);
    tick(2);
    QVERIFY(chaser->isRunning());
    QCOMPARE(st->runningCue(listId), cues.at(0));
    QCOMPARE(fired.count(), 1);
    send(10, 0);
    send(10, 127);                                   // GO again: the next cue, not a stop
    tick(2);
    QVERIFY(chaser->isRunning());
    QCOMPARE(st->runningCue(listId), cues.at(1));

    send(11, 127);                                   // that cue
    tick(2);
    QCOMPARE(st->runningCue(listId), cues.at(2));
    QCOMPARE(lastLight(m_stub, 11), 255);

    // Stop only: the list stops.
    cm->setMode(ControlMap::cueList(listId), ControlMap::StopOnly);
    send(10, 0);
    send(10, 127);
    tick(3);
    QVERIFY(!chaser->isRunning());

    // Momentary: GO on the press, stopped on the release.
    cm->setMode(ControlMap::cueList(listId), ControlMap::Momentary);
    send(10, 0);
    send(10, 127);
    tick(2);
    QVERIFY(chaser->isRunning());
    send(10, 0);
    tick(3);
    QVERIFY(!chaser->isRunning());

    // Every GO and Stop the controls above sent. (Not a seventh: the release
    // of the Stop-only press, once the mode was changed to Momentary, used to
    // send a Stop of its own; a press that started nothing has no release.)
    QCOMPARE(routes.count(), 6);
    for (ShowControl::Route r : routes)
        QCOMPARE(r, ShowControl::RouteControlMap);
}

/* Make Sub-cues (2026-11-12) keeps the cue's id, so a control learned on
   cue 3 still plays it once it is sub-cue 2.1 (0.7: GO plays cue 2 itself,
   so nothing stands for it as 2.1): its cue's step at that sub-cue, as
   /go 2.1 does -- and armed with its cue's list. */
void ControlMap_Test::aCueMadeASubCueStillJumps()
{
    ShowTreeController *st = m_doc->showTree();
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName("All");
    m_doc->addFixtureGroup(g);
    g->assignFixture(m_doc->fixtures().at(0)->id());
    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer, m_doc);
    full->setName("Full");
    full->setValue(255);
    m_doc->addPalette(full);
    const quint32 prod = st->addProduction("Show");
    const quint32 listId = st->addCueList(prod, "Act 1");
    QList<quint32> cues;
    for (int i = 0; i < 3; ++i)
    {
        ShowTree::Target t;
        t.groups << g->id();
        const quint32 c = st->addCue(listId, i - 1, QString("Cue %1").arg(i + 1));
        st->setLayerLook(c, st->addLayer(c, t), st->lookForPalette(full->id()));
        cues << c;
    }
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 11, ControlMap::cue(cues.at(2)), ControlMap::Toggle });
    QString msg;
    QVERIFY2(st->makeSubCues({ cues.at(2) }, cues.at(1), &msg), qPrintable(msg));
    QVERIFY(st->isSubCue(cues.at(2)));
    QVERIFY(cm->targetExists(ControlMap::cue(cues.at(2))));
    QVERIFY2(cm->targetName(ControlMap::cue(cues.at(2))).contains("2.1"),
             qPrintable(cm->targetName(ControlMap::cue(cues.at(2)))));
    cm->setRunTabList(listId);
    QVERIFY(cm->isArmed(ControlMap::cue(cues.at(2))));
    cm->setRunTabList(ShowTree::invalidId());

    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(listId)->chaser));
    QVERIFY(chaser != nullptr);
    QList<QPair<int, int>> taken;
    const QMetaObject::Connection conn = connect(m_doc->showControl(), &ShowControl::cueTaken, this,
        [&taken](ShowControl::Command, quint32, int, int, int step, int sub) { taken << qMakePair(step, sub); });
    auto unhook = qScopeGuard([conn]() { QObject::disconnect(conn); });
    QStringList said;
    connect(m_doc->showControl(), &ShowControl::commandHandled, this,
            [&said](const QString &what, bool done) { said << QStringLiteral("%1 %2").arg(what).arg(done); });
    QCOMPARE(chaser->subCueCount(1), 1);
    QCOMPARE(ShowControl::cueName(chaser, 1, 0), QString("2.1"));
    send(11, 127);
    tick(2);
    QVERIFY2(chaser->isRunning(), qPrintable(said.join(" / ")));
    QCOMPARE(chaser->currentStepIndex(), 1);
    QCOMPARE(taken.count(), 1);
    QCOMPARE(taken.last(), qMakePair(1, 0));         // cue 2's step, at sub-cue 2.1
    QCOMPARE(chaser->currentSubCueIndex(), 0);
    send(11, 0);

    // A control on cue 2 itself (it has sub-cues: its step plays their
    // chaser) jumps to it too, after cue 1.
    cm->setBinding({ 0, 12, ControlMap::cue(cues.at(0)), ControlMap::Toggle });
    cm->setBinding({ 0, 13, ControlMap::cue(cues.at(1)), ControlMap::Toggle });
    send(12, 127);
    tick(2);
    QCOMPARE(st->runningCue(listId), cues.at(0));
    send(13, 127);
    tick(2);
    QCOMPARE(chaser->currentStepIndex(), 1);
    QCOMPARE(taken.last().first, 1);
    send(12, 0);
    send(13, 0);
}

void ControlMap_Test::aHitFires()
{
    ShowTreeController *st = m_doc->showTree();
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName("All");
    m_doc->addFixtureGroup(g);
    g->assignFixture(m_doc->fixtures().at(0)->id());
    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer, m_doc);
    full->setValue(255);
    m_doc->addPalette(full);
    const quint32 prod = st->addProduction("Show");
    const quint32 hit = st->addLook(prod, "Stab");
    ShowTree::Target t;
    t.groups << g->id();
    st->setLayerLook(hit, st->addLayer(hit, t), st->lookForPalette(full->id()));
    const quint32 coll = st->cue(hit)->collection;
    QVERIFY(m_doc->function(coll) != nullptr);

    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 20, ControlMap::hit(hit), ControlMap::Momentary });
    QCOMPARE(cm->targetName(ControlMap::hit(hit)), QString("Hit: Stab"));
    send(20, 127);
    tick();
    QVERIFY(m_doc->function(coll)->isRunning());
    QCOMPARE(m_stub->m_feedback.last(), qMakePair(quint32(20), uchar(255)));
    send(20, 0);
    // However short the press, it is seen; then it ends by itself.
    QTRY_VERIFY((tick(), !m_doc->function(coll)->isRunning()));
    tick(3);
    // Dim, not dark: the hit's place is live, so a press would fire it (CS3).
    QCOMPARE(m_stub->m_feedback.last(), qMakePair(quint32(20), uchar(30)));
}

void ControlMap_Test::savedWithTheShowAndLoadedBack()
{
    Scene *a = scene("A", 0);
    Scene *b = scene("B", 1);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kNote, ControlMap::function(a->id()), ControlMap::Toggle });
    cm->setBinding({ 0, 7, ControlMap::function(b->id()), ControlMap::Momentary });
    cm->setBinding({ 0, 8, ControlMap::cueList(4242), ControlMap::StopOnly });
    const QList<ControlMap::Binding> before = cm->bindings();
    const QByteArray xml = saveShow(m_doc);
    QVERIFY(xml.contains("<ControlMap>"));
    QVERIFY(xml.contains("Mode=\"Momentary\""));

    // A newer build's target, and junk: left out; the rest loads.
    QByteArray withNew = xml;
    withNew.replace("<ControlMap>", "<ControlMap><Trigger Universe=\"0\" Channel=\"99\" Target=\"Laser\" ID=\"1\"/>"
                                    "<Trigger Universe=\"x\"/><Other/>");

    Doc *other = new Doc(this);
    QVERIFY(loadShow(other, withNew));
    QCOMPARE(other->controlMap()->bindings(), before);
    delete other;

    // New (clearContents): none.
    m_doc->clearContents();
    QVERIFY(m_doc->controlMap()->isEmpty());
}

void ControlMap_Test::aShowWithoutBindingsSavesAsBefore()
{
    scene("A", 0);
    QVERIFY(!saveShow(m_doc).contains("ControlMap"));
}

void ControlMap_Test::aDeletedFunctionTakesItsBinding()
{
    Scene *a = scene("A", 0);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kNote, ControlMap::function(a->id()), ControlMap::Toggle });
    QVERIFY(m_doc->deleteFunction(a->id()));
    QVERIFY(cm->isEmpty());
    QCOMPARE(m_stub->m_feedback.last(), qMakePair(kNote, uchar(0)));
}

/* No bindings, not learning: input doesn't reach the map at all (the
   input path costs nothing more than before). */
void ControlMap_Test::nothingListensWithoutBindings()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    ControlMap *cm = m_doc->controlMap();
    QVERIFY(!QObject::disconnect(iom, &InputOutputMap::inputValueChanged, cm, &ControlMap::handleInput));
    Scene *a = scene("A", 0);
    cm->setBinding({ 0, kNote, ControlMap::function(a->id()), ControlMap::Toggle });
    QVERIFY(QObject::disconnect(iom, &InputOutputMap::inputValueChanged, cm, &ControlMap::handleInput));
    QVERIFY(QObject::connect(iom, &InputOutputMap::inputValueChanged, cm, &ControlMap::handleInput));
    cm->removeAll();
    QVERIFY(!QObject::disconnect(iom, &InputOutputMap::inputValueChanged, cm, &ControlMap::handleInput));
    cm->listen();
    QVERIFY(QObject::disconnect(iom, &InputOutputMap::inputValueChanged, cm, &ControlMap::handleInput));
    QVERIFY(QObject::connect(iom, &InputOutputMap::inputValueChanged, cm, &ControlMap::handleInput));
    cm->stopListening();
    QVERIFY(!QObject::disconnect(iom, &InputOutputMap::inputValueChanged, cm, &ControlMap::handleInput));
}

void ControlMap_Test::namesSayWhatAControlIs()
{
    ControlMap *cm = m_doc->controlMap();
    // The stub is no MIDI plugin and has no profile: the channel.
    QVERIFY(cm->controlName(0, 5).endsWith("Channel 6"));
    m_stub->m_channelNames.insert(5, "Pad 1");
    QVERIFY(cm->controlName(0, 5).endsWith("Pad 1"));
    QCOMPARE(cm->targetName(ControlMap::function(9999)), QString("(gone)"));
    QVERIFY(!cm->targetExists(ControlMap::cue(9999)));
    QCOMPARE(ControlMap::modeName(ControlMap::StopOnly, ControlMap::CueListTarget), QString("Stop the list"));
    ControlMap::Mode m;
    QVERIFY(ControlMap::stringToMode("StartOnly", &m));
    QCOMPARE(m, ControlMap::StartOnly);
}

/* A computer key: universe KeyboardUniverse, channel the key and its
   modifiers; named "Key · F5"; one control, one thing, as any control. */
void ControlMap_Test::aComputerKeyIsAControl()
{
    const quint32 f5 = ControlMap::keyChannel(Qt::Key_F5, Qt::NoModifier);
    QCOMPARE(f5, quint32(Qt::Key_F5));
    QCOMPARE(ControlMap::keyChannel(Qt::Key_1, Qt::ShiftModifier | Qt::KeypadModifier),
             quint32(QKeyCombination(Qt::ShiftModifier, Qt::Key_1).toCombined()));
    QCOMPARE(ControlMap::keyChannel(Qt::Key_Shift, Qt::ShiftModifier), 0u);   // a modifier alone
    QCOMPARE(ControlMap::keyChannel(0, Qt::NoModifier), 0u);

    ControlMap *cm = m_doc->controlMap();
    QCOMPARE(cm->controlName(ControlMap::KeyboardUniverse, f5), QString("Key · F5"));
    Scene *a = scene("Warm", 0);
    Scene *b = scene("Cool", 1);
    QVERIFY(!cm->hasKeyBindings());
    cm->setBinding({ ControlMap::KeyboardUniverse, f5, ControlMap::function(a->id()), ControlMap::Toggle });
    QVERIFY(cm->hasKeyBindings());
    QVERIFY(ControlMap::isKey(*cm->binding(ControlMap::function(a->id()))));
    // The same key for another: it moves.
    cm->setBinding({ ControlMap::KeyboardUniverse, f5, ControlMap::function(b->id()), ControlMap::Toggle });
    QCOMPARE(cm->count(), 1);
    QVERIFY(cm->binding(ControlMap::function(a->id())) == nullptr);
    // A key sends no light.
    m_stub->m_feedback.clear();
    cm->resendFeedback();
    QVERIFY(m_stub->m_feedback.isEmpty());
    // Deleting the function takes its key.
    m_doc->deleteFunction(b->id());
    QVERIFY(cm->isEmpty());
    QVERIFY(!cm->hasKeyBindings());
}

/* A scene's key: nothing in Design, fires in Operate; held is one press;
   the release lets go even after the mode changed. */
void ControlMap_Test::aKeyFiresInOperateOnly()
{
    Scene *a = scene("Warm", 0);
    ControlMap *cm = m_doc->controlMap();
    const quint32 f5 = ControlMap::keyChannel(Qt::Key_F5, Qt::NoModifier);
    cm->setBinding({ ControlMap::KeyboardUniverse, f5, ControlMap::function(a->id()), ControlMap::Toggle });

    QCOMPARE(m_doc->mode(), Doc::Design);
    QVERIFY(!cm->keyMayFire(ControlMap::function(a->id())));
    QVERIFY(!cm->handleKey(f5, true));              // not used up: it goes to the widget
    tick();
    QVERIFY(!a->isRunning());
    QVERIFY(!cm->handleKey(f5, false));

    m_doc->setMode(Doc::Operate);
    QVERIFY(cm->handleKey(f5, true));
    QVERIFY(cm->isKeyDown(f5));
    QVERIFY(cm->handleKey(f5, true));               // held: still the one press
    tick();
    QVERIFY(a->isRunning());
    QVERIFY(cm->handleKey(f5, false));
    tick();
    QVERIFY(a->isRunning());                        // Toggle: the release does nothing
    QVERIFY(cm->handleKey(f5, true));
    QVERIFY(cm->handleKey(f5, false));
    tick(3);
    QVERIFY(!a->isRunning());

    // Momentary: on while held; back in Design the release still lets go.
    cm->setMode(ControlMap::function(a->id()), ControlMap::Momentary);
    QVERIFY(cm->handleKey(f5, true));
    tick();
    QVERIFY(a->isRunning());
    m_doc->setMode(Doc::Design);
    QVERIFY(cm->handleKey(f5, false));
    tick(3);
    QVERIFY(!a->isRunning());

    // The app lost the keyboard: every key held lets go.
    m_doc->setMode(Doc::Operate);
    QVERIFY(cm->handleKey(f5, true));
    tick();
    QVERIFY(a->isRunning());
    cm->releaseKeys();
    tick(3);
    QVERIFY(!a->isRunning());
    QVERIFY(!cm->isKeyDown(f5));

    // A key that isn't bound: not used up.
    QVERIFY(!cm->handleKey(ControlMap::keyChannel(Qt::Key_F6, Qt::NoModifier), true));
}

namespace
{
/** A production with a cue list of two cues (each on fixture 0's group at
 *  full) and a hit of the production. */
struct KeyShow
{
    quint32 prod, list, cue1, cue2, hit, group, palette;
};

KeyShow keyShow(Doc *doc)
{
    ShowTreeController *st = doc->showTree();
    FixtureGroup *g = new FixtureGroup(doc);
    g->setName("All");
    doc->addFixtureGroup(g);
    g->assignFixture(doc->fixtures().at(0)->id());
    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer, doc);
    full->setName("Full");
    full->setValue(255);
    doc->addPalette(full);
    KeyShow s;
    s.group = g->id();
    s.palette = full->id();
    s.prod = st->addProduction("Show");
    s.list = st->addCueList(s.prod, "Act 1");
    ShowTree::Target t;
    t.groups << g->id();
    s.cue1 = st->addCue(s.list, -1, "One");
    st->setLayerLook(s.cue1, st->addLayer(s.cue1, t), st->lookForPalette(full->id()));
    s.cue2 = st->addCue(s.list, 0, "Two");
    st->setLayerLook(s.cue2, st->addLayer(s.cue2, t), st->lookForPalette(full->id()));
    s.hit = st->addLook(s.prod, "Stab");
    st->setLayerLook(s.hit, st->addLayer(s.hit, t), st->lookForPalette(full->id()));
    return s;
}
}

/* A hit's key does what the hit's MIDI trigger does, press for press. */
void ControlMap_Test::aKeyHitFiresAsItsMidiTriggerDoes()
{
    const KeyShow show = keyShow(m_doc);
    ControlMap *cm = m_doc->controlMap();
    Function *coll = m_doc->function(m_doc->showTree()->cue(show.hit)->collection);
    QVERIFY(coll != nullptr);
    m_doc->setMode(Doc::Operate);
    const quint32 key = ControlMap::keyChannel(Qt::Key_1, Qt::ShiftModifier);

    for (ControlMap::Mode mode : { ControlMap::Toggle, ControlMap::Momentary })
    {
        // The MIDI note first, then the key, the same presses.
        QList<bool> midi, keys;
        cm->setBinding({ 0, 20, ControlMap::hit(show.hit), mode });
        for (int i = 0; i < 2; ++i)
        {
            send(20, 127); tick(); midi << coll->isRunning();
            send(20, 0); tick(3); midi << coll->isRunning();
        }
        coll->stop(FunctionParent::master());
        tick(3);
        cm->setBinding({ ControlMap::KeyboardUniverse, key, ControlMap::hit(show.hit), mode });
        QCOMPARE(cm->count(), 1);
        for (int i = 0; i < 2; ++i)
        {
            cm->handleKey(key, true); tick(); keys << coll->isRunning();
            cm->handleKey(key, false); tick(3); keys << coll->isRunning();
        }
        coll->stop(FunctionParent::master());
        tick(3);
        QCOMPARE(keys, midi);
        QCOMPARE(midi.first(), true);
    }
}

/* In Design a key fires what is armed by the Run tab's list: the list,
   its cues, the hits living in it; not another list's. */
void ControlMap_Test::aKeyIsArmedInDesignByTheRunList()
{
    const KeyShow show = keyShow(m_doc);
    ShowTreeController *st = m_doc->showTree();
    const quint32 other = st->addCueList(show.prod, "Act 2");
    const quint32 otherCue = st->addCue(other, -1, "Elsewhere");
    ControlMap *cm = m_doc->controlMap();
    QCOMPARE(m_doc->mode(), Doc::Design);

    // The Run tab on Act 2: Act 1 isn't armed.
    QSignalSpy arming(cm, &ControlMap::armingChanged);
    cm->setRunTabList(other);
    QCOMPARE(arming.count(), 1);
    QCOMPARE(cm->runList(), other);
    QVERIFY(cm->isArmed(ControlMap::cueList(other)));
    QVERIFY(cm->isArmed(ControlMap::cue(otherCue)));
    QVERIFY(!cm->isArmed(ControlMap::cueList(show.list)));
    QVERIFY(!cm->isArmed(ControlMap::cue(show.cue2)));
    QVERIFY(cm->isArmed(ControlMap::hit(show.hit)));     // the production's hit: Act 2 is in it
    QVERIFY(!cm->isArmed(ControlMap::function(st->cue(show.cue2)->collection)));   // a scene: never

    const quint32 f5 = ControlMap::keyChannel(Qt::Key_F5, Qt::NoModifier);
    cm->setBinding({ ControlMap::KeyboardUniverse, f5, ControlMap::cue(show.cue2), ControlMap::Toggle });
    QVERIFY(!cm->handleKey(f5, true));                   // not armed in Design: nothing
    tick(2);
    QCOMPARE(st->runningCue(show.list), ShowTree::invalidId());

    // The Run tab on Act 1: its cue's key fires.
    cm->setRunTabList(show.list);
    QVERIFY(cm->isArmed(ControlMap::cue(show.cue2)));
    QVERIFY(cm->handleKey(f5, true));
    tick(2);
    QCOMPARE(st->runningCue(show.list), show.cue2);
    QVERIFY(cm->handleKey(f5, false));

    // The Run tab on the production's own list: whatever ShowControl plays.
    cm->setRunTabList(ShowTree::invalidId());
    const Chaser *main = m_doc->showControl()->cueList(QString());
    if (main != nullptr)
    {
        quint32 lid = ShowTree::invalidId();
        st->productionOfChaser(main->id(), &lid);
        QCOMPARE(cm->runList(), lid);
    }

    // A production hit in another production isn't armed by it.
    const quint32 prod2 = st->addProduction("Other show");
    const quint32 hit2 = st->addLook(prod2, "Theirs");
    cm->setRunTabList(show.list);
    QVERIFY(!cm->isArmed(ControlMap::hit(hit2)));
    // A hit under a cue: armed by its cue's list.
    const quint32 cueHit = st->addHit(ShowTree::HitScope::Cue, show.cue1, "Breathe");
    QVERIFY(cm->isArmed(ControlMap::hit(cueHit)));
    cm->setRunTabList(other);
    QVERIFY(!cm->isArmed(ControlMap::hit(cueHit)));
}

/* In Design a key fires what is selected in the Show Tree: a list (with
   its cues and hits), a cue (with its hits), a hit. */
void ControlMap_Test::aKeyIsArmedInDesignByTheSelection()
{
    const KeyShow show = keyShow(m_doc);
    ShowTreeController *st = m_doc->showTree();
    const quint32 other = st->addCueList(show.prod, "Act 2");
    const quint32 cueHit = st->addHit(ShowTree::HitScope::Cue, show.cue1, "Breathe");
    ControlMap *cm = m_doc->controlMap();
    cm->setRunTabList(other);                         // the Run tab elsewhere
    const quint32 prod2 = st->addProduction("Other show");
    const quint32 hit2 = st->addLook(prod2, "Theirs");
    QVERIFY(!cm->isArmed(ControlMap::hit(hit2)));

    const quint32 key = ControlMap::keyChannel(Qt::Key_H, Qt::NoModifier);
    cm->setBinding({ ControlMap::KeyboardUniverse, key, ControlMap::hit(hit2), ControlMap::Toggle });
    Function *coll = m_doc->function(st->cue(hit2)->collection);
    QVERIFY(!cm->handleKey(key, true));
    tick();
    QVERIFY(coll == nullptr || !coll->isRunning());

    QSignalSpy arming(cm, &ControlMap::armingChanged);
    cm->setSelectedTargets({ ControlMap::hit(hit2) });
    QCOMPARE(arming.count(), 1);
    cm->setSelectedTargets({ ControlMap::hit(hit2) });   // the same: no signal
    QCOMPARE(arming.count(), 1);
    QVERIFY(cm->isArmed(ControlMap::hit(hit2)));
    QVERIFY(cm->handleKey(key, true));
    QVERIFY(cm->handleKey(key, false));

    // A list selected: it, its cues and the hits under them.
    cm->setSelectedTargets({ ControlMap::cueList(show.list) });
    QVERIFY(cm->isArmed(ControlMap::cueList(show.list)));
    QVERIFY(cm->isArmed(ControlMap::cue(show.cue2)));
    QVERIFY(cm->isArmed(ControlMap::hit(cueHit)));
    QVERIFY(!cm->isArmed(ControlMap::hit(hit2)));
    // A cue selected: it and its hits, not the other cue.
    cm->setSelectedTargets({ ControlMap::cue(show.cue1) });
    QVERIFY(cm->isArmed(ControlMap::cue(show.cue1)));
    QVERIFY(cm->isArmed(ControlMap::hit(cueHit)));
    QVERIFY(!cm->isArmed(ControlMap::cue(show.cue2)));
    QVERIFY(!cm->isArmed(ControlMap::cueList(show.list)));
    // Nothing selected: nothing armed by it.
    cm->setSelectedTargets({});
    QVERIFY(!cm->isArmed(ControlMap::cue(show.cue1)));
    // Operate: a cue may fire; a hit only where its place is live (Q277), so
    // hit2, whose place is idle here, may not even in Operate.
    m_doc->setMode(Doc::Operate);
    QVERIFY(cm->keyMayFire(ControlMap::cue(show.cue1)));
    QVERIFY(!m_doc->showTree()->isHitArmed(hit2));
    QVERIFY(!cm->keyMayFire(ControlMap::hit(hit2)));
    // Its place goes live (its production becomes the current one): it may.
    QVERIFY(m_doc->showTree()->setCurrentProduction(prod2));
    QVERIFY(m_doc->showTree()->isHitArmed(hit2));
    QVERIFY(cm->keyMayFire(ControlMap::hit(hit2)));
}

/* Saved as Key="…" (no Universe: a build without keys skips it), loaded back. */
void ControlMap_Test::keysAreSavedWithTheShow()
{
    Scene *a = scene("A", 0);
    Scene *b = scene("B", 1);
    ControlMap *cm = m_doc->controlMap();
    const quint32 shift1 = ControlMap::keyChannel(Qt::Key_1, Qt::ShiftModifier);
    cm->setBinding({ ControlMap::KeyboardUniverse, shift1, ControlMap::function(a->id()), ControlMap::Momentary });
    cm->setBinding({ 0, 7, ControlMap::function(b->id()), ControlMap::Toggle });
    const QList<ControlMap::Binding> before = cm->bindings();
    const QByteArray xml = saveShow(m_doc);
    QVERIFY2(xml.contains("<Trigger Key=\"Shift+1\" Target=\"Function\""), xml.constData());

    Doc *other = new Doc(this);
    QVERIFY(loadShow(other, xml));
    QCOMPARE(other->controlMap()->bindings(), before);
    QVERIFY(other->controlMap()->hasKeyBindings());
    delete other;

    // A key this build can't read: left out, the rest loads.
    QByteArray junk = xml;
    junk.replace("Key=\"Shift+1\"", "Key=\"\"");
    Doc *third = new Doc(this);
    QVERIFY(loadShow(third, junk));
    QCOMPARE(third->controlMap()->count(), 1);
    delete third;
}

void ControlMap_Test::thePadsRtTakesAHitOnly()
{
    const KeyShow k = keyShow(m_doc);
    Scene *a = scene("A", 0);
    ControlMap *cm = m_doc->controlMap();
    const quint32 pad = ControlMap::PadUniverse, rt = ControlMap::PadRtChannel;
    // Anything but a hit is refused there: a list's GO and Back, a cue, a scene, the stop, a job.
    const QList<ControlMap::Target> refused = { ControlMap::cueList(k.list), ControlMap::cueListBack(k.list),
                                                ControlMap::cue(k.cue1), ControlMap::function(a->id()),
                                                ControlMap::emergencyStop(),
                                                ControlMap::job(ControlMap::BlackoutTarget) };
    for (const ControlMap::Target &t : refused)
    {
        cm->setBinding({ pad, rt, t, ControlMap::Toggle });
        QVERIFY2(cm->binding(t) == nullptr, qPrintable(cm->targetName(t)));
    }
    QVERIFY(cm->isEmpty());
    // Another pad control: refused, the hit too.
    cm->setBinding({ pad, rt + 1, ControlMap::hit(k.hit), ControlMap::Toggle });
    QVERIFY(cm->isEmpty());
    // A hit: taken, acting the one way RT acts (Toggle), named as everywhere.
    cm->setBinding({ pad, rt, ControlMap::hit(k.hit), ControlMap::Momentary, ControlMap::inList(k.list) });
    QCOMPARE(cm->count(), 1);
    const ControlMap::Binding *b = cm->binding(ControlMap::hit(k.hit));
    QVERIFY(b != nullptr && ControlMap::isPad(*b));
    QCOMPARE(b->mode, ControlMap::Toggle);
    QCOMPARE(b->place, ControlMap::inList(k.list));
    QVERIFY(cm->hasPadRtBindings());
    QCOMPARE(cm->controlName(pad, rt), QString("Pad RT (R2)"));
    QVERIFY(!cm->setMode(ControlMap::hit(k.hit), ControlMap::Momentary));
    QCOMPARE(cm->binding(ControlMap::hit(k.hit))->mode, ControlMap::Toggle);
    QVERIFY(cm->isButtonControl(pad, rt));
    QVERIFY(!cm->learnSawFader(pad, rt));
    // It moves place as any trigger does.
    QVERIFY(cm->setPlace(ControlMap::hit(k.hit), ControlMap::everywhere()));
    // RT is never a MIDI control: nothing on a real universe is the pad's RT here.
    QVERIFY(!cm->isPadRt(0, rt));
    // A board control beside RT (Q440): both stay; see aHitOnRtAndOnABoardControl.
    cm->setBinding({ 0, kNote, ControlMap::hit(k.hit), ControlMap::Toggle });
    QVERIFY(cm->hasPadRtBindings());
    QCOMPARE(cm->count(), 2);
}

void ControlMap_Test::aHitOnRtAndOnABoardControl()
{
    const KeyShow k = keyShow(m_doc);
    ControlMap *cm = m_doc->controlMap();
    const quint32 pad = ControlMap::PadUniverse, rt = ControlMap::PadRtChannel;
    const ControlMap::Target hit = ControlMap::hit(k.hit);

    // A board control first, then RT: both stay.
    cm->setBinding({ 0, kNote, hit, ControlMap::Momentary });
    cm->setBinding({ pad, rt, hit, ControlMap::Toggle });
    QCOMPARE(cm->count(), 2);
    QVERIFY(cm->bindingIn(hit, true) != nullptr && cm->bindingIn(hit, false) != nullptr);
    QCOMPARE(cm->bindingIn(hit, false)->channel, kNote);
    QCOMPARE(cm->bindingIn(hit, false)->mode, ControlMap::Momentary);
    QVERIFY(cm->hasPadRtBindings());
    // The board's is "the" binding (what every other panel reads); each control finds its own.
    QVERIFY(!ControlMap::isPad(*cm->binding(hit)));
    QCOMPARE(cm->bindingsOn(pad, rt).count(), 1);
    QCOMPARE(cm->bindingsOn(0, kNote).count(), 1);
    // Another board control replaces only the board one; RT stays.
    cm->setBinding({ 0, kNote + 1, hit, ControlMap::Toggle });
    QCOMPARE(cm->count(), 2);
    QVERIFY(cm->bindingsOn(0, kNote).isEmpty());
    QCOMPARE(cm->bindingsOn(0, kNote + 1).count(), 1);
    QVERIFY(cm->hasPadRtBindings());
    // The mode is the board control's; RT acts its one way.
    QVERIFY(cm->setMode(hit, ControlMap::StartOnly));
    QCOMPARE(cm->bindingIn(hit, false)->mode, ControlMap::StartOnly);
    QCOMPARE(cm->bindingIn(hit, true)->mode, ControlMap::Toggle);
    // One place for both.
    QVERIFY(cm->setPlace(hit, ControlMap::inList(k.list)));
    QCOMPARE(cm->bindingIn(hit, false)->place, ControlMap::inList(k.list));
    QCOMPARE(cm->bindingIn(hit, true)->place, ControlMap::inList(k.list));

    // Removing one leaves the other.
    QVERIFY(cm->removeBindingIn(hit, true));
    QVERIFY(!cm->hasPadRtBindings());
    QVERIFY(cm->bindingIn(hit, false) != nullptr);
    QVERIFY(!cm->removeBindingIn(hit, true));
    cm->setBinding({ pad, rt, hit, ControlMap::Toggle });
    QVERIFY(cm->removeBindingIn(hit, false));
    QVERIFY(cm->hasPadRtBindings());
    QVERIFY(cm->bindingIn(hit, false) == nullptr);
    QVERIFY(cm->binding(hit) != nullptr);       // RT alone is still "its" binding
    // RT first, then a board control: RT stays.
    cm->setBinding({ 0, kNote, hit, ControlMap::Toggle });
    QCOMPARE(cm->count(), 2);
    // Removing the hit takes both.
    QVERIFY(cm->removeBinding(hit));
    QVERIFY(cm->isEmpty());

    // Two different hits on RT at one place: the rule is unchanged (the later replaces).
    Scene *a = scene("A", 0);
    Q_UNUSED(a);
    const quint32 second = m_doc->showTree()->addHit(ShowTree::HitScope::Global, ShowTree::invalidId(), "Second");
    cm->setBinding({ pad, rt, hit, ControlMap::Toggle });
    cm->setBinding({ pad, rt, ControlMap::hit(second), ControlMap::Toggle });
    QCOMPARE(cm->count(), 1);
    QVERIFY(cm->binding(hit) == nullptr);
    QVERIFY(cm->binding(ControlMap::hit(second)) != nullptr);
    // RT still takes a hit only, with a board binding beside it.
    cm->setBinding({ 0, kNote, ControlMap::hit(second), ControlMap::Toggle });
    cm->setBinding({ pad, rt, ControlMap::cueList(k.list), ControlMap::Toggle });
    QCOMPARE(cm->count(), 2);
    QVERIFY(cm->binding(ControlMap::cueList(k.list)) == nullptr);
}

void ControlMap_Test::aHitOnRtAndABoardControlShareOnePlace()
{
    const KeyShow k = keyShow(m_doc);
    ControlMap *cm = m_doc->controlMap();
    const ControlMap::Target hit = ControlMap::hit(k.hit);
    cm->setBinding({ 0, kNote, hit, ControlMap::Toggle });
    // RT set at a place: the board control follows it.
    cm->setBinding({ ControlMap::PadUniverse, ControlMap::PadRtChannel, hit, ControlMap::Toggle,
                     ControlMap::inList(k.list) });
    QCOMPARE(cm->bindingIn(hit, true)->place, ControlMap::inList(k.list));
    QCOMPARE(cm->bindingIn(hit, false)->place, ControlMap::inList(k.list));
    // The board control set elsewhere: RT follows.
    cm->setBinding({ 0, kNote + 1, hit, ControlMap::Toggle, ControlMap::everywhere() });
    QCOMPARE(cm->bindingIn(hit, true)->place, ControlMap::everywhere());
    QCOMPARE(cm->bindingIn(hit, false)->place, ControlMap::everywhere());

    // A file with two places: loaded as one, the board control's.
    const QString xml = QString("<ControlMap>"
                                "<Trigger Universe=\"0\" Channel=\"%1\" Target=\"Hit\" ID=\"%2\" Scope=\"List\" ScopeOf=\"%3\"/>"
                                "<Trigger Pad=\"RT\" Target=\"Hit\" ID=\"%2\"/>"
                                "</ControlMap>").arg(kNote).arg(k.hit).arg(k.list);
    cm->removeAll();
    QXmlStreamReader r(xml.toUtf8());
    QVERIFY(r.readNextStartElement());
    QVERIFY(cm->loadXML(r));
    QCOMPARE(cm->count(), 2);
    QCOMPARE(cm->bindingIn(hit, false)->place, ControlMap::inList(k.list));
    QCOMPARE(cm->bindingIn(hit, true)->place, ControlMap::inList(k.list));
}

void ControlMap_Test::aHitOnRtAndABoardControlNeedRoomAtOnePlace()
{
    const KeyShow k = keyShow(m_doc);
    ControlMap *cm = m_doc->controlMap();
    const quint32 pad = ControlMap::PadUniverse, rt = ControlMap::PadRtChannel;
    const ControlMap::Target a = ControlMap::hit(k.hit);
    const quint32 second = m_doc->showTree()->addHit(ShowTree::HitScope::Global, ShowTree::invalidId(), "Second");
    const ControlMap::Target x = ControlMap::hit(second);
    const ControlMap::Place inL = ControlMap::inList(k.list);
    QSignalSpy blocked(cm, &ControlMap::blocked);

    // A: RT has A (everywhere) and X (in the list); the key has A. A's place moved to the
    // list from the key would put X and A at one place on RT.
    cm->setBinding({ pad, rt, a, ControlMap::Toggle });
    cm->setBinding({ pad, rt, x, ControlMap::Toggle, inL });
    cm->setBinding({ 0, kNote, a, ControlMap::Toggle });
    QCOMPARE(cm->count(), 3);
    QVERIFY(!cm->setPlace(a, inL));
    cm->setBinding({ 0, kNote, a, ControlMap::Toggle, inL });
    QCOMPARE(blocked.count(), 1);
    QVERIFY2(blocked.last().at(0).toString().contains("Pad RT (R2)"), qPrintable(blocked.last().at(0).toString()));
    QCOMPARE(cm->bindingIn(a, false)->place, ControlMap::everywhere());
    QCOMPARE(cm->bindingIn(a, true)->place, ControlMap::everywhere());
    QCOMPARE(cm->bindingIn(x, true)->place, inL);
    // The other direction: RT's A set into the list, the key's A at the key where X sits.
    cm->removeAll();
    cm->setBinding({ 0, kNote, a, ControlMap::Toggle });
    cm->setBinding({ 0, kNote, x, ControlMap::Toggle, inL });
    cm->setBinding({ pad, rt, a, ControlMap::Toggle });
    QCOMPARE(cm->count(), 3);
    cm->setBinding({ pad, rt, a, ControlMap::Toggle, inL });
    QCOMPARE(blocked.count(), 2);
    QVERIFY2(blocked.last().at(0).toString().contains("Second"), qPrintable(blocked.last().at(0).toString()));
    QCOMPARE(cm->bindingIn(a, true)->place, ControlMap::everywhere());
    QCOMPARE(cm->bindingIn(a, false)->place, ControlMap::everywhere());
    QVERIFY(!cm->setPlace(a, inL));
    // Room somewhere else: fine, both move.
    QVERIFY(cm->setPlace(a, ControlMap::inProduction(k.prod)));
    QCOMPARE(cm->bindingIn(a, true)->place, ControlMap::inProduction(k.prod));
    QCOMPARE(cm->bindingIn(a, false)->place, ControlMap::inProduction(k.prod));

    // C: a list's GO on the key shadows A there once A is in that list: refused from RT, named.
    cm->removeAll();
    cm->setBinding({ 0, kNote, ControlMap::cueList(k.list), ControlMap::Toggle, inL });
    cm->setBinding({ 0, kNote, a, ControlMap::Toggle });
    cm->setBinding({ pad, rt, a, ControlMap::Toggle });
    QCOMPARE(cm->count(), 3);
    cm->setBinding({ pad, rt, a, ControlMap::Toggle, inL });
    QVERIFY2(blocked.last().at(0).toString().contains("GO"), qPrintable(blocked.last().at(0).toString()));
    QCOMPARE(cm->bindingIn(a, true)->place, ControlMap::everywhere());
    QCOMPARE(cm->bindingIn(a, false)->place, ControlMap::everywhere());
    QVERIFY(!cm->setPlace(a, inL));
}

void ControlMap_Test::aHitOnRtAndABoardControlMoveAsOneWhenItsPlaceGoes()
{
    QList<quint32> cues;
    const quint32 listId = cueList(3, &cues);
    ShowTreeController *st = m_doc->showTree();
    quint32 prod = ShowTree::invalidId();
    st->cueList(listId, &prod);
    const quint32 hit = st->addHit(ShowTree::HitScope::Production, prod, "Stab");
    ControlMap *cm = m_doc->controlMap();
    const ControlMap::Target t = ControlMap::hit(hit);
    cm->setBinding({ 0, kNote, t, ControlMap::Toggle, ControlMap::inCue(cues.at(1)) });
    cm->setBinding({ ControlMap::PadUniverse, ControlMap::PadRtChannel, t, ControlMap::Toggle,
                     ControlMap::inCue(cues.at(1)) });
    QCOMPARE(cm->count(), 2);
    // Its cue deleted: both follow the hit to its place, one note for the hit.
    QVERIFY(st->removeCue(cues.at(1)));
    QCOMPARE(cm->bindingIn(t, false)->place, cm->bindingIn(t, true)->place);
    QVERIFY(cm->bindingIn(t, true)->place != ControlMap::inCue(cues.at(1)));
    QVERIFY(!cm->placeNote(t).isEmpty());
    // Undo: both back at the cue.
    QVERIFY(st->undo());
    QCOMPARE(cm->bindingIn(t, false)->place, ControlMap::inCue(cues.at(1)));
    QCOMPARE(cm->bindingIn(t, true)->place, ControlMap::inCue(cues.at(1)));
    QVERIFY(cm->placeNote(t).isEmpty());
    // Removing one control keeps the other's notes (and the other).
    QVERIFY(st->removeCue(cues.at(1)));
    QVERIFY(!cm->placeNote(t).isEmpty());
    QVERIFY(cm->removeBindingIn(t, true));
    QVERIFY(cm->bindingIn(t, false) != nullptr);
    QVERIFY(!cm->placeNote(t).isEmpty());
}

void ControlMap_Test::aHitOnRtAndABoardControlAreHeldTogetherWhenRtHasNoRoom()
{
    QList<quint32> cues;
    const quint32 listId = cueList(3, &cues);
    ShowTreeController *st = m_doc->showTree();
    quint32 prod = ShowTree::invalidId();
    st->cueList(listId, &prod);
    const quint32 hitA = st->addHit(ShowTree::HitScope::Production, prod, "Stab");
    const quint32 hitX = st->addHit(ShowTree::HitScope::Production, prod, "Swell");
    ControlMap *cm = m_doc->controlMap();
    const ControlMap::Target a = ControlMap::hit(hitA);
    const ControlMap::Target x = ControlMap::hit(hitX);
    const quint32 pad = ControlMap::PadUniverse, rt = ControlMap::PadRtChannel;
    const ControlMap::Place cue5 = ControlMap::inCue(cues.at(1));
    // RT has A at the cue and X at the production; the key has A at the cue.
    cm->setBinding({ pad, rt, x, ControlMap::Toggle, ControlMap::inProduction(prod) });
    cm->setBinding({ 0, kNote, a, ControlMap::Toggle, cue5 });
    cm->setBinding({ pad, rt, a, ControlMap::Toggle, cue5 });
    QCOMPARE(cm->count(), 3);
    // The cue goes: A would move to its own place (the production), which RT's X holds.
    // The key alone has room, but the pair works in one place: nothing steps through.
    QVERIFY(st->removeCue(cues.at(1)));
    QCOMPARE(cm->bindingIn(a, false)->place, cm->bindingIn(a, true)->place);
    QCOMPARE(cm->bindingsOn(pad, rt).count(), 2);
    QVERIFY(cm->bindingIn(a, true)->place != cm->bindingIn(x, true)->place);
    QCOMPARE(cm->bindingIn(a, true)->place, cue5);          // held where it was, said
    QVERIFY(!cm->placeNote(a).isEmpty());
}

void ControlMap_Test::aHitOnRtAndABoardControlKeepRtsPlaceWhenAFileHasNoRoom()
{
    const KeyShow k = keyShow(m_doc);
    ControlMap *cm = m_doc->controlMap();
    const quint32 second = m_doc->showTree()->addHit(ShowTree::HitScope::Global, ShowTree::invalidId(), "Second");
    // RT holds X in the list; the file puts A on the key in that list and on RT everywhere.
    const QString xml = QString("<ControlMap>"
                                "<Trigger Pad=\"RT\" Target=\"Hit\" ID=\"%1\" Scope=\"List\" ScopeOf=\"%3\"/>"
                                "<Trigger Universe=\"0\" Channel=\"%4\" Target=\"Hit\" ID=\"%2\" Scope=\"List\" ScopeOf=\"%3\"/>"
                                "<Trigger Pad=\"RT\" Target=\"Hit\" ID=\"%2\"/>"
                                "</ControlMap>").arg(second).arg(k.hit).arg(k.list).arg(kNote);
    cm->removeAll();
    QXmlStreamReader r(xml.toUtf8());
    QVERIFY(r.readNextStartElement());
    QVERIFY(cm->loadXML(r));
    QCOMPARE(cm->count(), 3);
    // No step-through is made: A on RT keeps its own place.
    QCOMPARE(cm->bindingIn(ControlMap::hit(k.hit), true)->place, ControlMap::everywhere());
    QCOMPARE(cm->bindingIn(ControlMap::hit(k.hit), false)->place, ControlMap::inList(k.list));
    QCOMPARE(cm->bindingsOn(ControlMap::PadUniverse, ControlMap::PadRtChannel).count(), 2);
}

void ControlMap_Test::aHitOnRtAndOnABoardControlIsSaved()
{
    const KeyShow k = keyShow(m_doc);
    ControlMap *cm = m_doc->controlMap();
    const ControlMap::Target hit = ControlMap::hit(k.hit);
    cm->setBinding({ ControlMap::PadUniverse, ControlMap::PadRtChannel, hit, ControlMap::Toggle,
                     ControlMap::inList(k.list) });
    cm->setBinding({ 0, kNote, hit, ControlMap::Momentary, ControlMap::inList(k.list) });
    QCOMPARE(cm->count(), 2);
    const QList<ControlMap::Binding> before = cm->bindings();
    const QByteArray xml = saveShow(m_doc);
    QVERIFY2(xml.contains("Pad=\"RT\""), xml.constData());
    Doc *other = new Doc(this);
    QVERIFY(loadShow(other, xml));
    QCOMPARE(other->controlMap()->count(), 2);
    QCOMPARE(other->controlMap()->bindings(), before);
    QVERIFY(other->controlMap()->bindingIn(hit, true) != nullptr);
    QVERIFY(other->controlMap()->bindingIn(hit, false) != nullptr);
    // Saved again, the same two triggers.
    const QByteArray again = saveShow(other);
    QVERIFY(again.contains("Pad=\"RT\""));
    QCOMPARE(again.count("<Trigger "), xml.count("<Trigger "));
    delete other;
}

void ControlMap_Test::thePadsRtIsSavedWithTheShow()
{
    const KeyShow k = keyShow(m_doc);
    ControlMap *cm = m_doc->controlMap();
    // An old show (no pad): loads and saves as it was.
    cm->setBinding({ 0, kNote, ControlMap::hit(k.hit), ControlMap::Toggle });
    const QByteArray old = saveShow(m_doc);
    QVERIFY(!old.contains("Pad="));
    Doc *was = new Doc(this);
    QVERIFY(loadShow(was, old));
    QCOMPARE(was->controlMap()->bindings(), cm->bindings());
    QVERIFY(!was->controlMap()->hasPadRtBindings());
    QVERIFY(!saveShow(was).contains("Pad="));
    delete was;

    // On RT at a place: Pad="RT" for its control, its place as any trigger's.
    cm->setBinding({ ControlMap::PadUniverse, ControlMap::PadRtChannel, ControlMap::hit(k.hit), ControlMap::Toggle,
                     ControlMap::inList(k.list) });
    const QList<ControlMap::Binding> before = cm->bindings();
    const QByteArray xml = saveShow(m_doc);
    const QByteArray line = QString("<Trigger Pad=\"RT\" Target=\"Hit\" ID=\"%1\" Scope=\"List\" ScopeOf=\"%2\"/>")
                                .arg(k.hit).arg(k.list).toUtf8();
    QVERIFY2(xml.contains(line), xml.constData());
    QVERIFY(!xml.contains("Universe=\"4294967293\""));
    Doc *other = new Doc(this);
    QVERIFY(loadShow(other, xml));
    QCOMPARE(other->controlMap()->bindings(), before);
    QVERIFY(other->controlMap()->hasPadRtBindings());
    QVERIFY(saveShow(other).contains(line));
    delete other;

    // A file's RT trigger on a cue list (a hand edit), or a pad control this
    // build does not know: kept as it came, never armed, saved back.
    const QString onList = QString("<Trigger Pad=\"RT\" Target=\"CueList\" ID=\"%1\"/>").arg(k.list);
    const QString onLt = QString("<Trigger Pad=\"LT\" Target=\"Hit\" ID=\"%1\"/>").arg(k.hit);
    QXmlStreamReader r(("<ControlMap>" + onList + onLt + "</ControlMap>").toUtf8());
    QVERIFY(r.readNextStartElement());
    QVERIFY(cm->loadXML(r));
    QVERIFY(cm->isEmpty());
    QVERIFY(!cm->hasPadRtBindings());
    QCOMPARE(cm->keptTriggers().count(), 2);
    QVERIFY2(cm->keptTriggers().at(0).why.contains("hit only"), qPrintable(cm->keptTriggers().at(0).why));
    const QByteArray saved = saveShow(m_doc);
    QVERIFY2(saved.contains(onList.toUtf8()), saved.constData());
    QVERIFY2(saved.contains(onLt.toUtf8()), saved.constData());
}

/*****************************************************************************
 * CS1: the surface safety floor
 *
 * The invariant (board Q269): a MIDI or OSC press starts a function in any
 * mode; a cue list or cue in Operate, and in Design only what is armed; a hit
 * only where its place is live in Operate, and in Design only what is armed
 * (as a computer key). What runs can always be let go. Then every target x
 * mode x state is swept against it, never an example.
 *****************************************************************************/

void ControlMap_Test::sendAll(quint32 channel, const QList<int> &values)
{
    for (int v : values)
        send(channel, uchar(v));
}

namespace
{
struct SurfaceShow
{
    KeyShow k;
    quint32 other = 0, otherCue = 0;    // Act 2 and its cue: not the Run tab's list
    quint32 hitList = 0, hitCue = 0;    // hits placed at Act 2, and at its cue
};

SurfaceShow surfaceShow(Doc *doc)
{
    SurfaceShow s;
    s.k = keyShow(doc);
    ShowTreeController *st = doc->showTree();
    s.other = st->addCueList(s.k.prod, "Act 2");
    s.otherCue = st->addCue(s.other, -1, "Elsewhere");
    ShowTree::Target t;
    t.groups << s.k.group;
    const quint32 full = s.k.palette;
    auto hitAt = [&](ShowTree::HitScope scope, quint32 place, const char *name) {
        const quint32 h = st->addLook(s.k.prod, name);
        st->setLayerLook(h, st->addLayer(h, t), st->lookForPalette(full));
        st->setHitScope({ h }, scope, place);
        return h;
    };
    s.hitList = hitAt(ShowTree::HitScope::List, s.other, "At Act 2");
    s.hitCue = hitAt(ShowTree::HitScope::Cue, s.otherCue, "At its cue");
    return s;
}

/** Whether @a target is doing its thing now (a function runs, a list plays). */
bool going(Doc *doc, const ControlMap::Target &target)
{
    ShowTreeController *st = doc->showTree();
    switch (target.type)
    {
        case ControlMap::FunctionTarget:
            return doc->function(target.id)->isRunning();
        case ControlMap::HitTarget:
            return doc->function(st->cue(target.id)->collection)->isRunning();
        case ControlMap::CueListTarget:
            return doc->function(st->cueList(target.id)->chaser)->isRunning();
        case ControlMap::CueTarget:
            return doc->function(st->listOfCue(target.id)->chaser)->isRunning();
        default:
            break;
    }
    return false;
}
}

void ControlMap_Test::aSurfacePressFollowsTheModeAndTheArming()
{
    sweepTargets(false);
}

void ControlMap_Test::aKeyFollowsTheSurfaceRule()
{
    // Board Q277: a computer key follows the same rule, so a hit on a key
    // fires in Operate only where its place is live (a scene or an effect on a
    // key stays Operate-only: a key is also typing).
    sweepTargets(true);
}

void ControlMap_Test::sweepTargets(bool viaKey)
{
    const SurfaceShow show = surfaceShow(m_doc);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    m_doc->showControl()->setGoGuardMs(0);      // not under test here
    Scene *scn = scene("Warm", 0);
    QCOMPARE(cm->runList(), show.k.list);       // Act 1 is the Run tab's

    enum State { Plain, SelectedSelf, SelectedList, PlaceLive };
    struct Case
    {
        const char *name;
        ControlMap::Target target;
        State state;
        bool design, operate;
    };
    const ControlMap::Target act2 = ControlMap::cueList(show.other);
    const QList<Case> cases = {
        // A scene or an effect: Build tries them in Design, Operate runs them.
        { "scene", ControlMap::function(scn->id()), Plain, true, true },
        // The Run tab's list and its cue: armed by the run list.
        { "run list", ControlMap::cueList(show.k.list), Plain, true, true },
        { "run list cue", ControlMap::cue(show.k.cue2), Plain, true, true },
        // Another list: Operate GOes it; Design only when it is selected.
        { "other list", act2, Plain, false, true },
        { "other list selected", act2, SelectedSelf, true, true },
        { "other cue", ControlMap::cue(show.otherCue), Plain, false, true },
        { "other cue selected", ControlMap::cue(show.otherCue), SelectedSelf, true, true },
        { "other cue, its list selected", ControlMap::cue(show.otherCue), SelectedList, true, true },
        // A hit whose place is the production: live while it is current.
        { "production hit", ControlMap::hit(show.k.hit), Plain, true, true },
        // A hit at Act 2 / at its cue: Act 2 is not playing, so not live.
        // Operate fires only a live place, even a hit that is selected.
        { "list hit, place idle", ControlMap::hit(show.hitList), Plain, false, false },
        { "list hit, selected", ControlMap::hit(show.hitList), SelectedSelf, true, false },
        { "list hit, its list selected", ControlMap::hit(show.hitList), SelectedList, true, false },
        { "list hit, place live", ControlMap::hit(show.hitList), PlaceLive, true, true },
        { "cue hit, place idle", ControlMap::hit(show.hitCue), Plain, false, false },
        { "cue hit, selected", ControlMap::hit(show.hitCue), SelectedSelf, true, false },
        { "cue hit, place live", ControlMap::hit(show.hitCue), PlaceLive, true, true },
    };

    int ran = 0;
    for (const Case &c : cases)
    {
        for (Doc::Mode mode : { Doc::Design, Doc::Operate })
        {
            for (ControlMap::Mode how : { ControlMap::Toggle, ControlMap::StartOnly, ControlMap::Momentary })
            {
                const QString label = QString("%1, %2, %3").arg(c.name)
                    .arg(mode == Doc::Design ? "Design" : "Operate").arg(ControlMap::modeToString(how));
                // A clean stage.
                cm->removeAll();
                for (Function *f : m_doc->functions())
                    f->stop(FunctionParent::master());
                tick(3);
                m_doc->setMode(Doc::Design);
                cm->setRunTabList(ShowTree::invalidId());
                cm->setSelectedTargets({});
                if (c.state == SelectedSelf)
                    cm->setSelectedTargets({ c.target });
                if (c.state == SelectedList)
                    cm->setSelectedTargets({ ControlMap::cueList(show.other) });
                if (c.state == PlaceLive)
                {
                    // Act 2 plays; a cue hit is live while its cue is on.
                    m_doc->function(st->cueList(show.other)->chaser)->start(m_doc->masterTimer(),
                                                                          FunctionParent::master());
                    tick(3);
                    QVERIFY2(st->isHitArmed(c.target.id), qPrintable(label));
                }
                m_doc->setMode(mode);
                tick();

                const quint32 f5 = ControlMap::keyChannel(Qt::Key_F5, Qt::NoModifier);
#ifdef CONTROLMAP_HAS_EMERGENCY_STOP
                QSignalSpy blocked(cm, &ControlMap::blocked);
#endif
                if (viaKey)
                    cm->setBinding({ ControlMap::KeyboardUniverse, f5, c.target, how });
                else
                    cm->setBinding({ 0, 20, c.target, how });
                if (viaKey)
                    cm->handleKey(f5, true);
                else
                    send(20, 127);
                tick(2);
                const bool did = going(m_doc, c.target);
                bool want = mode == Doc::Design ? c.design : c.operate;
                // A scene or an effect on a key: Operate only.
                if (viaKey && c.target.type == ControlMap::FunctionTarget)
                    want = mode == Doc::Operate;
                QVERIFY2(did == want, qPrintable(QString("%1: fired %2, wanted %3").arg(label).arg(did).arg(want)));
#ifdef CONTROLMAP_HAS_EMERGENCY_STOP
                // A press held back says why, on a key too (the footer shows it).
                if (!want && how != ControlMap::StopOnly)
                    QVERIFY2(blocked.count() == 1, qPrintable(label + ": no reason given"));
#endif
                if (viaKey)
                    cm->handleKey(f5, false);
                else
                    send(20, 0);
                tick(3);
                ++ran;
            }
        }
    }
    QCOMPARE(ran, int(cases.size()) * 2 * 3);
}

void ControlMap_Test::aRefusedPressHasNothingToRelease()
{
    const SurfaceShow show = surfaceShow(m_doc);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    m_doc->showControl()->setGoGuardMs(0);
    Chaser *act2 = qobject_cast<Chaser *>(m_doc->function(st->cueList(show.other)->chaser));
    QVERIFY(act2 != nullptr);

    // Design, Act 2 not armed: a "GO while held" is refused, and its release
    // must not stop the list that something else is playing.
    cm->setBinding({ 0, 20, ControlMap::cueList(show.other), ControlMap::Momentary });
    act2->start(m_doc->masterTimer(), FunctionParent::master());
    tick(2);
    QVERIFY(act2->isRunning());
    send(20, 127);
    tick();
    send(20, 0);
    tick(3);
    QVERIFY2(act2->isRunning(), "the release of a refused press stopped the list");
}

void ControlMap_Test::aRefusedPressSaysSo()
{
#ifdef CONTROLMAP_HAS_EMERGENCY_STOP
    const SurfaceShow show = surfaceShow(m_doc);
    ControlMap *cm = m_doc->controlMap();
    m_doc->showControl()->setGoGuardMs(0);
    QSignalSpy blocked(cm, &ControlMap::blocked);

    cm->setBinding({ 0, 20, ControlMap::cueList(show.other), ControlMap::Toggle });
    send(20, 127);
    tick();
    QCOMPARE(blocked.count(), 1);
    const QString why = blocked.last().at(0).toString();
    QVERIFY2(why.contains("Not fired: Cue list: Act 2") && why.contains("armed"), qPrintable(why));
    send(20, 0);

    // Operate, a hit whose place is idle: says its place is not live.
    m_doc->setMode(Doc::Operate);
    cm->setBinding({ 0, 21, ControlMap::hit(show.hitList), ControlMap::Toggle });
    send(21, 127);
    tick(2);
    QCOMPARE(blocked.count(), 2);
    QVERIFY2(blocked.last().at(0).toString().contains("place is not live"),
             qPrintable(blocked.last().at(0).toString()));
    QVERIFY(!going(m_doc, ControlMap::hit(show.hitList)));
    send(21, 0);
#else
    QFAIL("this build does not say why a press was refused");
#endif
}

void ControlMap_Test::whatRunsCanAlwaysBeLetGo()
{
    const SurfaceShow show = surfaceShow(m_doc);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    m_doc->showControl()->setGoGuardMs(0);
    const ControlMap::Target hit = ControlMap::hit(show.hitList);
    Function *act2 = m_doc->function(st->cueList(show.other)->chaser);
    Function *coll = m_doc->function(st->cue(show.hitList)->collection);

    // Live place, Operate: the hit plays. Its place then ends (Act 2 stops):
    // a Toggle press still lets the hit go, and a Stop-only press stops it.
    m_doc->setMode(Doc::Operate);
    act2->start(m_doc->masterTimer(), FunctionParent::master());
    tick(3);
    cm->setBinding({ 0, 20, hit, ControlMap::Toggle });
    send(20, 127);
    tick(2);
    QVERIFY(coll->isRunning());
    send(20, 0);
    act2->stop(FunctionParent::master());
    tick(3);
    QVERIFY(!st->isHitArmed(hit.id));
    QVERIFY(coll->isRunning());                  // a hit completes on its own
    send(20, 127);
    tick(3);
    QVERIFY2(!coll->isRunning(), "a press could not let go of a hit whose place ended");
    send(20, 0);

    coll->start(m_doc->masterTimer(), FunctionParent::master());
    tick(2);
    cm->setBinding({ 0, 20, hit, ControlMap::StopOnly });
    send(20, 127);
    tick(3);
    QVERIFY(!coll->isRunning());
    send(20, 0);
}

void ControlMap_Test::aControllerGoneLetsGoOfWhatItHeld()
{
    // A held "on while held" button, then the controller is unplugged: its
    // release never comes. Whatever it held is let go, and the next press on
    // that control is a press (not swallowed as "still down").
    Scene *a = scene("Warm", 0);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kNote, ControlMap::function(a->id()), ControlMap::Momentary });
    send(kNote, 127);
    tick(2);
    QVERIFY(a->isRunning());

    InputOutputMap *iom = m_doc->inputOutputMap();
    emit iom->inputDeviceDisconnected(0, m_stub->name(), QString("Fake"));
    tick(3);
    QVERIFY2(!a->isRunning(), "a controller that went away left its held button on");
    emit iom->inputDeviceConnected(0, m_stub->name(), QString("Fake"));
    QTest::qWait(cm->dumpBurstMs() + 50);       // past the replug's dump burst
    send(kNote, 0);                             // the replugged button at rest...
    send(kNote, 127);                           // ...and pressed again
    tick(2);
    QVERIFY2(a->isRunning(), "the press after a replug was swallowed");
    send(kNote, 0);
    tick(3);
    QVERIFY(!a->isRunning());
}

#ifdef CONTROLMAP_HAS_EMERGENCY_STOP
namespace
{
const quint32 kStopNote = 128 + 61;
const quint32 kCC = 20;             // a CC: could be a fader, or a pad that sends CC

bool stopBound(ControlMap *cm)
{
    return cm->binding(ControlMap::emergencyStop()) != nullptr;
}
}
#endif

void ControlMap_Test::theStopIsLearnedOnAButtonWithASecondPress()
{
#ifdef CONTROLMAP_HAS_EMERGENCY_STOP
    ControlMap *cm = m_doc->controlMap();
    QSignalSpy heard(cm, &ControlMap::heard);
    QSignalSpy confirming(cm, &ControlMap::confirming);
    QSignalSpy refused(cm, &ControlMap::refused);

    cm->learn(ControlMap::emergencyStop());
    send(kStopNote, 0);                             // a release alone: nothing
    QCOMPARE(confirming.count(), 0);
    send(kStopNote, 127);                           // the first press asks for a second
    QCOMPARE(confirming.count(), 1);
    QCOMPARE(heard.count(), 0);
    QVERIFY(!stopBound(cm));
    // A held button repeating itself is still the first press.
    sendAll(kStopNote, { 127, 127, 127 });
    QCOMPARE(heard.count(), 0);
    QVERIFY(!stopBound(cm));
    // Another control in between starts over.
    send(kStopNote + 1, 127);
    QCOMPARE(confirming.count(), 2);
    send(kStopNote + 1, 0);
    send(kStopNote, 127);                           // back to the first: fresh again
    QCOMPARE(confirming.count(), 3);
    QVERIFY(!stopBound(cm));
    // Released and pressed again: bound, once.
    send(kStopNote, 0);
    send(kStopNote, 127);
    QCOMPARE(heard.count(), 1);
    QCOMPARE(refused.count(), 0);
    const ControlMap::Binding *b = cm->binding(ControlMap::emergencyStop());
    QVERIFY(b != nullptr);
    QCOMPARE(b->channel, kStopNote);
    QVERIFY(!cm->isListening());
    // The held second press and its release fire nothing.
    QSignalSpy handled(m_doc->showControl(), &ShowControl::commandHandled);
    send(kStopNote, 127);                           // still held
    send(kStopNote, 0);
    tick();
    QCOMPARE(handled.count(), 0);
    QCOMPARE(cm->targetName(ControlMap::emergencyStop()), QString("Emergency stop (ALL OFF)"));
    // listen() (the plain one) still hears on one press.
    cm->listen();
    send(kStopNote + 2, 127);
    QCOMPARE(heard.count(), 2);
#else
    QFAIL("this build has no emergency stop on the Control Map");
#endif
}

void ControlMap_Test::theStopRefusesAFaderWhateverItSends()
{
#ifdef CONTROLMAP_HAS_EMERGENCY_STOP
    ControlMap *cm = m_doc->controlMap();
    QSignalSpy heard(cm, &ControlMap::heard);
    QSignalSpy refused(cm, &ControlMap::refused);
    cm->learn(ControlMap::emergencyStop());

    // A fader moved up, down and up again, through every value: it is never
    // a button, even when the sweep passes through 0 and starts over.
    QList<int> sweep;
    for (int v = 0; v <= 127; v += 3)
        sweep << v;
    for (int v = 127; v >= 0; v -= 3)
        sweep << v;
    sweep << 0 << 0 << 5 << 9 << 127 << 0 << 127;
    sendAll(kCC, sweep);
    QCOMPARE(heard.count(), 0);
    QVERIFY(!stopBound(cm));
    QVERIFY(refused.count() >= 1);
    QVERIFY2(refused.first().at(0).toString().contains("fader"), qPrintable(refused.first().at(0).toString()));
    QVERIFY(cm->isListening());                     // learning goes on for a real button

    // A fader parked at the top that only ever sends 127: no release, so no
    // confirm however many times it repeats.
    cm->learn(ControlMap::emergencyStop());
    sendAll(kCC + 1, { 127, 127, 127, 127 });
    QVERIFY(!stopBound(cm));
    // And a button after all that still learns.
    send(kStopNote, 127);
    send(kStopNote, 0);
    send(kStopNote, 127);
    QVERIFY(stopBound(cm));
    QCOMPARE(heard.count(), 1);
#else
    QFAIL("this build has no emergency stop on the Control Map");
#endif
}

void ControlMap_Test::theStopRefusesAControlTheProfileCallsAFader()
{
#ifdef CONTROLMAP_HAS_EMERGENCY_STOP
    InputOutputMap *iom = m_doc->inputOutputMap();
    QLCInputProfile *prof = new QLCInputProfile();
    prof->setManufacturer("Fake");
    prof->setModel("Desk");
    QLCInputChannel *fader = new QLCInputChannel();
    fader->setType(QLCInputChannel::Slider);
    fader->setName("Fader 1");
    prof->insertChannel(5, fader);
    QLCInputChannel *knob = new QLCInputChannel();
    knob->setType(QLCInputChannel::Encoder);
    prof->insertChannel(6, knob);
    QLCInputChannel *pad = new QLCInputChannel();
    pad->setType(QLCInputChannel::Button);
    prof->insertChannel(7, pad);
    QVERIFY(iom->addProfile(prof));
    QVERIFY(iom->setInputProfile(0, prof->name()));

    ControlMap *cm = m_doc->controlMap();
    QVERIFY(!cm->isButtonControl(0, 5));
    QVERIFY(!cm->isButtonControl(0, 6));
    QVERIFY(cm->isButtonControl(0, 7));
    QVERIFY(cm->isButtonControl(0, 99));            // not in the profile: a button until told otherwise
    QSignalSpy refused(cm, &ControlMap::refused);
    cm->learn(ControlMap::emergencyStop());
    sendAll(5, { 127, 0, 127 });                    // 0/127 only, but the profile says fader
    sendAll(6, { 127, 0, 127 });
    QCOMPARE(refused.count(), 4);               // each press of each, refused
    QVERIFY(!stopBound(cm));
    sendAll(7, { 127, 0, 127 });
    QVERIFY(stopBound(cm));
#else
    QFAIL("this build has no emergency stop on the Control Map");
#endif
}

void ControlMap_Test::everyPressOfTheStopIsAllOff()
{
#ifdef CONTROLMAP_HAS_EMERGENCY_STOP
    const SurfaceShow show = surfaceShow(m_doc);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    cm->setStopDebounceMs(0);                       // each press below is its own
    Scene *a = scene("Warm", 0);
    Function *act1 = m_doc->function(st->cueList(show.k.list)->chaser);
    cm->setBinding({ 0, kStopNote, ControlMap::emergencyStop(), ControlMap::Toggle });
    QSignalSpy handled(m_doc->showControl(), &ShowControl::commandHandled);
    QSignalSpy stopped(m_doc->showControl(), &ShowControl::cueListStopped);

    for (Doc::Mode mode : { Doc::Design, Doc::Operate })
    {
        m_doc->setMode(mode);
        // Not a toggle: the 1st, 2nd and 3rd press are each ALL OFF, never "resume".
        for (int i = 0; i < 3; ++i)
        {
            a->start(m_doc->masterTimer(), FunctionParent::master());
            act1->start(m_doc->masterTimer(), FunctionParent::master());
            tick(2);
            QVERIFY(a->isRunning() && act1->isRunning());
            const int before = handled.count();
            send(kStopNote, 127);
            tick(3);
            QVERIFY2(!a->isRunning() && !act1->isRunning(), "ALL OFF left something running");
            QCOMPARE(handled.count(), before + 1);
            QVERIFY(handled.last().at(0).toString().contains("ALL OFF"));
            QVERIFY(handled.last().at(1).toBool());
            // The release does nothing: nothing started, nothing more handled.
            send(kStopNote, 0);
            tick();
            QCOMPARE(handled.count(), before + 1);
            QVERIFY(!a->isRunning() && !act1->isRunning());
        }
    }
    QVERIFY(stopped.count() >= 6);
    // Any mode the binding says: the stop has one way to act.
    cm->setBinding({ 0, kStopNote, ControlMap::emergencyStop(), ControlMap::Momentary });
    a->start(m_doc->masterTimer(), FunctionParent::master());
    tick(2);
    send(kStopNote, 127);
    tick(3);
    QVERIFY(!a->isRunning());
    send(kStopNote, 0);
#else
    QFAIL("this build has no emergency stop on the Control Map");
#endif
}

void ControlMap_Test::theStopIsNotHeldByTheDoubleGoGuard()
{
#ifdef CONTROLMAP_HAS_EMERGENCY_STOP
    const SurfaceShow show = surfaceShow(m_doc);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    m_doc->showControl()->setGoGuardMs(1000);
    Function *act1 = m_doc->function(st->cueList(show.k.list)->chaser);
    cm->setBinding({ 0, 30, ControlMap::cueList(show.k.list), ControlMap::Toggle });
    cm->setBinding({ 0, kStopNote, ControlMap::emergencyStop(), ControlMap::Toggle });
    QSignalSpy handled(m_doc->showControl(), &ShowControl::commandHandled);
    m_doc->setMode(Doc::Operate);

    // A GO, and within the guard's second the stop. A Stop of the list would
    // be held ("Second GO held"); ALL OFF must not be.
    send(30, 127);
    send(30, 0);
    tick(2);
    QVERIFY(act1->isRunning());
    send(kStopNote, 127);
    tick(3);
    QVERIFY2(!act1->isRunning(), "the stop was held by the double-GO guard");
    QVERIFY(handled.last().at(0).toString().contains("ALL OFF"));
    QVERIFY(handled.last().at(1).toBool());
    send(kStopNote, 0);
    // And a GO right after the stop is a fresh start, not held by the stop.
    send(30, 127);
    send(30, 0);
    tick(2);
    QVERIFY(act1->isRunning());
#else
    QFAIL("this build has no emergency stop on the Control Map");
#endif
}

void ControlMap_Test::theStopSurvivesAReplugAndRepeats()
{
#ifdef CONTROLMAP_HAS_EMERGENCY_STOP
    ControlMap *cm = m_doc->controlMap();
    Scene *a = scene("Warm", 0);
    cm->setBinding({ 0, kStopNote, ControlMap::emergencyStop(), ControlMap::Toggle });
    QSignalSpy handled(m_doc->showControl(), &ShowControl::commandHandled);

    // A held button repeating itself (some controllers resend a held note):
    // one ALL OFF, not a stream.
    a->start(m_doc->masterTimer(), FunctionParent::master());
    tick(2);
    sendAll(kStopNote, { 127, 127, 127, 127, 127 });
    tick(3);
    QCOMPARE(handled.count(), 1);
    QVERIFY(!a->isRunning());

    // Unplugged while held: the release never arrives. Replugged, the next
    // press is a press -- it is not "still down".
    InputOutputMap *iom = m_doc->inputOutputMap();
    emit iom->inputDeviceDisconnected(0, m_stub->name(), QString("Fake"));
    emit iom->inputDeviceConnected(0, m_stub->name(), QString("Fake"));
    cm->setStopDebounceMs(0);
    a->start(m_doc->masterTimer(), FunctionParent::master());
    tick(2);
    send(kStopNote, 127);
    tick(3);
    QCOMPARE(handled.count(), 2);
    QVERIFY2(!a->isRunning(), "the press after a replug did not stop the show");

    // Stuck down with no event at all (a silent USB reset): still a press.
    a->start(m_doc->masterTimer(), FunctionParent::master());
    tick(2);
    send(kStopNote, 127);
    tick(3);
    QCOMPARE(handled.count(), 3);
    QVERIFY(!a->isRunning());
#else
    QFAIL("this build has no emergency stop on the Control Map");
#endif
}

void ControlMap_Test::aStopOnAProfileFaderStillFires()
{
#ifdef CONTROLMAP_HAS_EMERGENCY_STOP
    // A show file (or a profile edited later) that puts the stop on a control
    // the profile calls a fader: it still fires (board Q283), flagged.
    InputOutputMap *iom = m_doc->inputOutputMap();
    QLCInputProfile *prof = new QLCInputProfile();
    prof->setManufacturer("Fake");
    prof->setModel("Faders");
    QLCInputChannel *fader = new QLCInputChannel();
    fader->setType(QLCInputChannel::Slider);
    prof->insertChannel(5, fader);
    QVERIFY(iom->addProfile(prof));
    QVERIFY(iom->setInputProfile(0, prof->name()));

    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 5, ControlMap::emergencyStop(), ControlMap::Toggle });
    Scene *a = scene("Warm", 0);
    a->start(m_doc->masterTimer(), FunctionParent::master());
    tick(2);
    QSignalSpy handled(m_doc->showControl(), &ShowControl::commandHandled);
    QSignalSpy blocked(cm, &ControlMap::blocked);
    sendAll(5, { 0, 10, 40, 127, 127, 0, 127 });
    tick(3);
    QVERIFY2(!a->isRunning(), "a fader stop did not fire");
    QVERIFY(handled.count() >= 1);
    QVERIFY(cm->stopHasProblem());
    QVERIFY2(blocked.count() >= 1 && blocked.first().at(0).toString().contains("fader"),
             "the fader warning was not said");
#else
    QFAIL("this build has no emergency stop on the Control Map");
#endif
}

void ControlMap_Test::aRefusedAllOffDoesNotHoldBackTheNext()
{
    // The second's wait starts when ALL OFF ran, not when it was refused.
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kStopNote, ControlMap::emergencyStop(), ControlMap::Toggle });
    QSignalSpy handled(m_doc->showControl(), &ShowControl::commandHandled);
    QSignalSpy fired(cm, &ControlMap::fired);
    // Make run() refuse: a handler that says no.
    m_doc->showControl()->setRunHandler([](const ShowControl::Request &, ShowControl::Route) { return false; });
    send(kStopNote, 127);
    QCOMPARE(fired.count(), 0);
    m_doc->showControl()->setRunHandler(nullptr);
    send(kStopNote, 127);                           // no 0 between, well inside a second
    QCOMPARE(fired.count(), 1);
}

void ControlMap_Test::aStopWithNoIdLoadsAsTheStop()
{
    const QByteArray xml =
        "<ControlMap><Trigger Universe=\"0\" Channel=\"40\" Target=\"EmergencyStop\"/></ControlMap>";
    QXmlStreamReader r(xml);
    QVERIFY(r.readNextStartElement());              // ControlMap
    QVERIFY(m_doc->controlMap()->loadXML(r));
    QVERIFY(m_doc->controlMap()->binding(ControlMap::emergencyStop()) != nullptr);
}

void ControlMap_Test::theStopIsSavedWithTheShow()
{
#ifdef CONTROLMAP_HAS_EMERGENCY_STOP
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kStopNote, ControlMap::emergencyStop(), ControlMap::Toggle });
    cm->setBinding({ 0, 9, ControlMap::function(scene("Warm", 0)->id()), ControlMap::Toggle });
    const QList<ControlMap::Binding> before = cm->bindings();
    const QByteArray xml = saveShow(m_doc);
    QVERIFY2(xml.contains("Target=\"EmergencyStop\""), xml.constData());
    Doc *other = new Doc(this);
    QVERIFY(loadShow(other, xml));
    QCOMPARE(other->controlMap()->bindings(), before);
    QVERIFY(other->controlMap()->binding(ControlMap::emergencyStop()) != nullptr);
    delete other;
    // One stop: binding it again elsewhere moves it.
    cm->setBinding({ 0, kStopNote + 5, ControlMap::emergencyStop(), ControlMap::Toggle });
    QCOMPARE(cm->count(), 2);
    QCOMPARE(cm->binding(ControlMap::emergencyStop())->channel, kStopNote + 5);
#else
    QFAIL("this build has no emergency stop on the Control Map");
#endif
}

/*****************************************************************************
 * CS1 review fixes
 *****************************************************************************/

namespace
{
/** Whether the stop is bound to a control that cannot work it. */
bool stopFlagged(ControlMap *cm)
{
    return cm->stopHasProblem();
}
}

void ControlMap_Test::theStopWorksWhileALearnIsListening()
{
    Scene *a = scene("Warm", 0);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kStopNote, ControlMap::emergencyStop(), ControlMap::Toggle });
    cm->setStopDebounceMs(0);
    // An Encoder learn left listening (its panel closed): the stop still stops.
    cm->listen();
    a->start(m_doc->masterTimer(), FunctionParent::master());
    tick(2);
    send(kStopNote, 127);
    tick(3);
    QVERIFY2(!a->isRunning(), "a learn left listening ate the emergency stop");
    QVERIFY(cm->isListening());                     // and it did not become a choice
    send(kStopNote, 0);

    // A Learn Trigger dialog open (it listens again after each press): the
    // same, and the stop's own control is never offered as a choice.
    QSignalSpy heard(cm, &ControlMap::heard);
    cm->listen();
    send(5, 127);
    QCOMPARE(heard.count(), 1);
    send(5, 0);
    cm->listen();
    a->start(m_doc->masterTimer(), FunctionParent::master());
    tick(2);
    send(kStopNote, 127);
    tick(3);
    QVERIFY2(!a->isRunning(), "an open Learn Trigger dialog ate the emergency stop");
    QCOMPARE(heard.count(), 1);
    send(kStopNote, 0);
}

void ControlMap_Test::aRealSecondPressIsNotDebounced()
{
    Scene *a = scene("Warm", 0);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kStopNote, ControlMap::emergencyStop(), ControlMap::Toggle });
    QSignalSpy handled(m_doc->showControl(), &ShowControl::commandHandled);
    // Stop, something else starts, stop again: all inside 250 ms.
    for (int i = 0; i < 3; ++i)
    {
        a->start(m_doc->masterTimer(), FunctionParent::master());
        tick(2);
        send(kStopNote, 127);
        tick(3);
        QVERIFY2(!a->isRunning(), qPrintable(QString("press %1 did not stop").arg(i + 1)));
        send(kStopNote, 0);
    }
    QCOMPARE(handled.count(), 3);
}

void ControlMap_Test::aStopOnAProfileKnobFiresAndSaysSo()
{
    // Learned on a CC with no profile; later a profile types the channel a
    // knob: every press used to return in silence.
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 7, ControlMap::emergencyStop(), ControlMap::Toggle });
    QVERIFY(!stopFlagged(cm));
    InputOutputMap *iom = m_doc->inputOutputMap();
    QLCInputProfile *prof = new QLCInputProfile();
    prof->setManufacturer("Fake");
    prof->setModel("Late");
    QLCInputChannel *knob = new QLCInputChannel();
    knob->setType(QLCInputChannel::Knob);
    prof->insertChannel(7, knob);
    QVERIFY(iom->addProfile(prof));
    QVERIFY(iom->setInputProfile(0, prof->name()));
    QVERIFY(stopFlagged(cm));
    QSignalSpy blocked(cm, &ControlMap::blocked);
    QSignalSpy handled(m_doc->showControl(), &ShowControl::commandHandled);
    send(7, 127);
    QCOMPARE(blocked.count(), 1);
    QCOMPARE(handled.count(), 1);                   // ALL OFF ran (board Q283)
    QVERIFY2(blocked.last().at(0).toString().contains("fader or knob"), qPrintable(blocked.last().at(0).toString()));
    // Under the press rule: the held press repeating is not a second ALL OFF,
    // a press after a 0 is.
    send(7, 127);
    QCOMPARE(handled.count(), 1);
    send(7, 0);
    send(7, 127);
    QCOMPARE(handled.count(), 2);
}

void ControlMap_Test::aBoundFaderIsFlaggedLoudlyAndStillStops()
{
    Scene *a = scene("Warm", 0);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 7, ControlMap::emergencyStop(), ControlMap::Toggle });
    QSignalSpy handled(m_doc->showControl(), &ShowControl::commandHandled);
    QSignalSpy blocked(cm, &ControlMap::blocked);
#ifdef CONTROLMAP_STOP_FLAGS
    QSignalSpy state(cm, &ControlMap::stopStateChanged);
#endif
    // A show file put the stop on a CC fader the profile does not know: a
    // fast sweep, 100 messages, is one press and one footer line.
    QList<int> sweep;
    for (int i = 0; i < 100; ++i)
        sweep << (i < 50 ? i * 2 + 1 : 200 - i * 2 + 1) % 127 + 1;
    sendAll(7, sweep);
    QCOMPARE(handled.count(), 1);
    QCOMPARE(blocked.count(), 1);
    QVERIFY2(blocked.first().at(0).toString().contains("moves like a fader"), qPrintable(blocked.first().at(0).toString()));
    QVERIFY(cm->stopHasProblem());
#ifdef CONTROLMAP_STOP_FLAGS
    QCOMPARE(state.count(), 1);
    QCOMPARE(cm->stopProblem(), QString("moves like a fader"));
#endif
    // The flag outlives an unrelated learn and removal (the panel keeps it red).
    Scene *b = scene("Cool", 1);
    cm->setBinding({ 0, 9, ControlMap::function(b->id()), ControlMap::Toggle });
    cm->removeBinding(ControlMap::function(b->id()));
    QVERIFY(cm->stopHasProblem());
    // The fader at rest (a 0), then moved: it stops the show again, never lost.
    send(7, 0);
    a->start(m_doc->masterTimer(), FunctionParent::master());
    tick(2);
    send(7, 30);
    tick(3);
    QVERIFY(!a->isRunning());
    QCOMPARE(handled.count(), 2);
    QCOMPARE(blocked.count(), 1);                   // said once, not on every move
    // Bound again (on a button): the flag goes.
    cm->setBinding({ 0, 8, ControlMap::emergencyStop(), ControlMap::Toggle });
    QVERIFY(!cm->stopHasProblem());
}

void ControlMap_Test::theStopFiresPerThePressRule()
{
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 7, ControlMap::emergencyStop(), ControlMap::Toggle });
    QSignalSpy handled(m_doc->showControl(), &ShowControl::commandHandled);
    struct Row
    {
        const char *what;
        QList<int> values;
        int gapMs;          // 1000: the default; 0: every message is "after a rest"
        int delayMs;        // real time between the messages
        int fires;
        bool flagged;
    };
    const QList<Row> rows = {
        { "a button, held and repeating", { 127, 127, 127, 127, 127, 0 }, 1000, 0, 1, false },
        { "a velocity pad", { 127, 0, 90, 0, 60, 0 }, 1000, 0, 3, false },
        { "a lost release then a softer press, quickly", { 100, 80, 0, 100 }, 1000, 0, 2, true },
        { "a lost release, a softer press after a rest", { 100, 80 }, 150, 200, 2, false },
        { "a lost release, the same value after a rest", { 100, 100 }, 0, 0, 2, false },
        { "a relative encoder ticking, never 0", { 1, 1, 1, 127, 1, 127 }, 1000, 0, 1, true },
        { "a slow fader, each step after a rest", { 10, 11, 12 }, 150, 200, 3, false },
        { "a fast fader run", { 5, 20, 60, 127, 60, 5 }, 1000, 0, 1, true },
        { "a fader that rests at 0 between moves", { 0, 10, 20, 0, 0, 10, 0 }, 1000, 0, 2, true },
    };
    for (const Row &r : rows)
    {
        cm->setBinding({ 0, 7, ControlMap::emergencyStop(), ControlMap::Toggle });   // a fresh start
        cm->handleInput(0, 7, 0);
        InputOutputMap *iom = m_doc->inputOutputMap();
        emit iom->inputDeviceConnected(0, m_stub->name(), QString("Fake"));          // first message after a replug
        cm->setDumpWindowMs(0);     // the press rule alone (stopStateDumpOnReplug has the dump guard)
        cm->setStopDebounceMs(r.gapMs);
        const int before = handled.count();
        for (int v : r.values)
        {
            send(7, uchar(v));
            if (r.delayMs > 0)
                QTest::qWait(r.delayMs);
        }
        QVERIFY2(handled.count() - before == r.fires,
                 qPrintable(QString("%1: %2 fires, wanted %3").arg(r.what).arg(handled.count() - before).arg(r.fires)));
        QVERIFY2(cm->stopHasProblem() == r.flagged, qPrintable(QString("%1: flagged %2").arg(r.what).arg(cm->stopHasProblem())));
        // Never lost: after a 0 the next press fires.
        send(7, 0);
        const int mid = handled.count();
        send(7, 100);
        QVERIFY2(handled.count() == mid + 1, qPrintable(QString("%1: the next press was lost").arg(r.what)));
        send(7, 0);
        cm->removeBinding(ControlMap::emergencyStop());
    }
}

void ControlMap_Test::aDeviceThatDropsItsZerosStillStops()
{
    // 127 every 0.6 s for 3 s and no 0 ever: the stop is sent about once a
    // second, never once and then dead.
    Scene *a = scene("Warm", 0);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 7, ControlMap::emergencyStop(), ControlMap::Toggle });
    QSignalSpy handled(m_doc->showControl(), &ShowControl::commandHandled);
    for (int i = 0; i < 6; ++i)
    {
        a->start(m_doc->masterTimer(), FunctionParent::master());
        tick(2);
        send(7, 127);
        tick(2);
        if (i < 5)
            QTest::qWait(600);
    }
    QVERIFY2(handled.count() >= 3, qPrintable(QString("only %1 ALL OFF in 3 s").arg(handled.count())));
    QVERIFY(!cm->stopHasProblem());                     // the same value: not a fader
}

void ControlMap_Test::aStopWithAnotherIdLoadsAsTheOneStop()
{
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 9, ControlMap::emergencyStop(), ControlMap::Toggle });
    QByteArray xml = saveShow(m_doc);
    QVERIFY2(xml.contains("Target=\"EmergencyStop\""), xml.constData());
    // A file with the id 5, and a second stop with id 6 on another control.
    QByteArray odd = xml;
    odd.replace("Target=\"EmergencyStop\" ID=\"0\"", "Target=\"EmergencyStop\" ID=\"5\"");
    QVERIFY(odd != xml);
    Doc *other = new Doc(this);
    QVERIFY(loadShow(other, odd));
    QCOMPARE(other->controlMap()->count(), 1);
    const ControlMap::Binding *b = other->controlMap()->binding(ControlMap::emergencyStop());
    QVERIFY2(b != nullptr, "a stop with another id was loaded as a second stop the panel cannot see");
    QCOMPARE(b->channel, 9u);
    delete other;
    QByteArray two = odd;
    two.replace("</ControlMap>", "<Trigger Universe=\"0\" Channel=\"11\" Target=\"EmergencyStop\" ID=\"6\"/></ControlMap>");
    Doc *third = new Doc(this);
    QVERIFY(loadShow(third, two));
    QCOMPARE(third->controlMap()->count(), 1);      // one stop
    delete third;
}

void ControlMap_Test::aSecondValueAfterTheLearnPressEndsTheSwallow()
{
    Scene *a = scene("Warm", 0);
    ControlMap *cm = m_doc->controlMap();
    cm->learn(ControlMap::emergencyStop());
    sendAll(kStopNote, { 127, 0, 127 });            // bound; the release of this press is lost
    QVERIFY(cm->binding(ControlMap::emergencyStop()) != nullptr);
    a->start(m_doc->masterTimer(), FunctionParent::master());
    tick(2);
    send(kStopNote, 127);                           // may be the hold repeating
    send(kStopNote, 127);                           // a second value: a real press
    tick(3);
    QVERIFY2(!a->isRunning(), "real presses in the first second were swallowed");
}

void ControlMap_Test::aLearnTakesAHeldControlAndLetsGoOfIt()
{
    Scene *a = scene("Warm", 0);
    Scene *b = scene("Cool", 1);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 20, ControlMap::function(a->id()), ControlMap::Momentary });
    send(20, 127);
    tick(2);
    QVERIFY(a->isRunning());
    cm->learn(ControlMap::function(b->id()));
    send(20, 127);                                  // the held control is the one learned
    tick(3);
    QVERIFY2(!a->isRunning(), "the learn left what the control held running");
    send(20, 0);
    tick(2);
    QVERIFY(!a->isRunning());
    send(20, 127);                                  // B's first press is a press
    tick(2);
    QVERIFY2(b->isRunning(), "the first press after the learn was eaten");
    send(20, 0);
}

void ControlMap_Test::aResetLetsGoOfTheInput()
{
#ifdef CONTROLMAP_HAS_INPUT_PROBE
    Scene *a = scene("Warm", 0);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 20, ControlMap::function(a->id()), ControlMap::Momentary });
    send(20, 127);
    cm->removeBinding(ControlMap::function(a->id()));
    QVERIFY(cm->isInputConnected());                // held: its release is still coming
    cm->reset();                                    // a new show
    QVERIFY2(!cm->isInputConnected(), "input stayed connected after reset with nothing bound");
#else
    QFAIL("this build cannot say whether input is connected");
#endif
}

void ControlMap_Test::aLostReleaseAtLearnTimeDoesNotSwallowTheStop()
{
    Scene *a = scene("Warm", 0);
    ControlMap *cm = m_doc->controlMap();
    cm->learn(ControlMap::emergencyStop());
    sendAll(kStopNote, { 127, 0, 127 });            // bound; the release of this press is lost
    QVERIFY(cm->binding(ControlMap::emergencyStop()) != nullptr);
    QTest::qWait(1100);
    a->start(m_doc->masterTimer(), FunctionParent::master());
    tick(2);
    send(kStopNote, 127);                           // the first real press, no replug
    tick(3);
    QVERIFY2(!a->isRunning(), "a lost release at learn time swallowed the first real stop press");
}

void ControlMap_Test::aBindingRemovedWhileHeldStillLetsGo()
{
    Scene *a = scene("Warm", 0);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 20, ControlMap::function(a->id()), ControlMap::Momentary });
    send(20, 127);
    tick(2);
    QVERIFY(a->isRunning());
    cm->removeBinding(ControlMap::function(a->id()));
    send(20, 0);
    tick(3);
    QVERIFY2(!a->isRunning(), "a scene held by a button stayed on after its binding was removed");
    // Remove All the same.
    cm->setBinding({ 0, 20, ControlMap::function(a->id()), ControlMap::Momentary });
    send(20, 127);
    tick(2);
    cm->removeAll();
    send(20, 0);
    tick(3);
    QVERIFY(!a->isRunning());
}

void ControlMap_Test::aStopOnAKeyDoesNothingAndSaysSo()
{
    ControlMap *cm = m_doc->controlMap();
    const quint32 f9 = ControlMap::keyChannel(Qt::Key_F9, Qt::NoModifier);
    cm->setBinding({ ControlMap::KeyboardUniverse, f9, ControlMap::emergencyStop(), ControlMap::Toggle });
    QVERIFY(cm->stopHasProblem());
    QSignalSpy blocked(cm, &ControlMap::blocked);
    QSignalSpy handled(m_doc->showControl(), &ShowControl::commandHandled);
    for (int i = 0; i < 20; ++i)                    // held: auto-repeat
        QVERIFY(!cm->handleKey(f9, true));
    QCOMPARE(blocked.count(), 1);
    QVERIFY(blocked.last().at(0).toString().contains("computer key"));
    QCOMPARE(handled.count(), 0);
    cm->handleKey(f9, false);
    cm->handleKey(f9, true);
    QCOMPARE(blocked.count(), 2);                   // a new press says it again
}

void ControlMap_Test::aHeldRefusedPressSaysItOnce()
{
    const SurfaceShow show = surfaceShow(m_doc);
    ControlMap *cm = m_doc->controlMap();
    const quint32 key = ControlMap::keyChannel(Qt::Key_F7, Qt::NoModifier);
    cm->setBinding({ ControlMap::KeyboardUniverse, key, ControlMap::cueList(show.other), ControlMap::Toggle });
    QSignalSpy blocked(cm, &ControlMap::blocked);
    for (int i = 0; i < 30; ++i)                    // a key held: auto-repeat
        QVERIFY(!cm->handleKey(key, true));
    QCOMPARE(blocked.count(), 1);
    cm->handleKey(key, false);
    cm->handleKey(key, true);
    QCOMPARE(blocked.count(), 2);                   // a new press says it again
}

void ControlMap_Test::aReplugFreesThePressThatTaughtTheStop()
{
    Scene *a = scene("Warm", 0);
    ControlMap *cm = m_doc->controlMap();
    cm->learn(ControlMap::emergencyStop());
    sendAll(kStopNote, { 127, 0, 127 });            // bound; this press is still held
    QVERIFY(cm->binding(ControlMap::emergencyStop()) != nullptr);
    InputOutputMap *iom = m_doc->inputOutputMap();
    emit iom->inputDeviceDisconnected(0, m_stub->name(), QString("Fake"));   // its release never comes
    emit iom->inputDeviceConnected(0, m_stub->name(), QString("Fake"));
    a->start(m_doc->masterTimer(), FunctionParent::master());
    tick(2);
    cm->setStopDebounceMs(0);
    send(kStopNote, 127);
    tick(3);
    QVERIFY2(!a->isRunning(), "the first press after a replug was swallowed");
}

/* Phase R: many devices send their whole state when they are plugged in.
   A stop whose first value after a replug is 0 is at rest: a non-zero right
   after it is the dump, and fires nothing. A first non-zero is a press: one
   ALL OFF, however often the dump repeats it. After the window, presses are
   presses again. */
void ControlMap_Test::stopStateDumpOnReplug()
{
    ControlMap *cm = m_doc->controlMap();
    Scene *a = scene("Warm", 0);
    cm->setBinding({ 0, kStopNote, ControlMap::emergencyStop(), ControlMap::Toggle });
    QSignalSpy handled(m_doc->showControl(), &ShowControl::commandHandled);
    InputOutputMap *iom = m_doc->inputOutputMap();
    cm->setDumpWindowMs(400);

    QSignalSpy ignored(cm, &ControlMap::stateDumpIgnored);
    auto replug = [&]() {
        a->start(m_doc->masterTimer(), FunctionParent::master());
        tick(2);
        emit iom->inputDeviceDisconnected(0, m_stub->name(), QString("Fake"));
        emit iom->inputDeviceConnected(0, m_stub->name(), QString("Fake"));
    };

    // First 0, then the dump: nothing stops, and it is said.
    replug();
    sendAll(kStopNote, { 0, 127 });
    tick(3);
    QCOMPARE(handled.count(), 0);
    QVERIFY2(a->isRunning(), "the device's state dump after a replug fired ALL OFF");
    QCOMPARE(ignored.count(), 1);
    QCOMPARE(ignored.at(0).at(0).toUInt(), 0u);
    QCOMPARE(ignored.at(0).at(1).toUInt(), kStopNote);
    QCOMPARE(ignored.at(0).at(2).toString(), QString("STOP"));
    send(kStopNote, 0);
    QTest::qWait(cm->dumpWindowMs() + 100);
    handled.clear();
    ignored.clear();

    // First 0, the dump, then a real release and press inside the window
    // (the operator double-taps STOP right after the replug): at most ONE
    // value is ignored per replug, so the press after it stops the show.
    replug();
    sendAll(kStopNote, { 0, 127, 0, 127 });
    tick(3);
    QCOMPARE(handled.count(), 1);
    QVERIFY2(!a->isRunning(), "a real press inside the replug window was swallowed as the state dump");
    QCOMPARE(ignored.count(), 1);
    send(kStopNote, 0);
    QTest::qWait(cm->dumpWindowMs() + 100);
    handled.clear();
    ignored.clear();

    // First 0, then another 0 (a release): the guard is off, the press fires.
    replug();
    sendAll(kStopNote, { 0, 0, 127 });
    tick(3);
    QCOMPARE(handled.count(), 1);
    QVERIFY(!a->isRunning());
    QCOMPARE(ignored.count(), 0);
    send(kStopNote, 0);
    QTest::qWait(cm->dumpWindowMs() + 100);
    handled.clear();
    a->start(m_doc->masterTimer(), FunctionParent::master());
    tick(2);

    // The window over: a real press stops the show.
    QTest::qWait(cm->dumpWindowMs() + 100);
    send(kStopNote, 0);
    send(kStopNote, 127);
    tick(3);
    QCOMPARE(handled.count(), 1);
    QVERIFY(!a->isRunning());
    send(kStopNote, 0);

    // First 127 after a replug: one ALL OFF, the dump repeating it is not a second.
    // (The 1 s stop debounce, not the dump guard, holds the repeats.)
    a->start(m_doc->masterTimer(), FunctionParent::master());
    tick(2);
    emit iom->inputDeviceDisconnected(0, m_stub->name(), QString("Fake"));
    emit iom->inputDeviceConnected(0, m_stub->name(), QString("Fake"));
    sendAll(kStopNote, { 127, 127, 127 });
    tick(3);
    QCOMPARE(handled.count(), 2);
    QVERIFY2(!a->isRunning(), "a press right after a replug did not stop the show");

    // Another control's first 0 does not guard the stop (per control).
    cm->setStopDebounceMs(0);
    send(kStopNote, 0);
    a->start(m_doc->masterTimer(), FunctionParent::master());
    tick(2);
    emit iom->inputDeviceConnected(0, m_stub->name(), QString("Fake"));
    send(kStopNote + 1, 0);
    send(kStopNote, 127);
    tick(3);
    QCOMPARE(handled.count(), 3);
    QVERIFY(!a->isRunning());
}

/* Phase R: a desk that comes back may dump "pressed" for its buttons. For a
   trigger an unwanted GO is worse than a missed one (the operator sees
   nothing happened and presses again), so inside the replug window a value
   acts only after a 0 from that same control. The opposite of the stop. */
void ControlMap_Test::triggerIgnoresTheReplugDump()
{
    ShowTreeController *st = m_doc->showTree();
    m_doc->showControl()->setGoGuardMs(0);      // not under test here
    QList<quint32> cues;
    const quint32 listId = cueList(3, &cues);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kNote, ControlMap::cueList(listId), ControlMap::Toggle });
    cm->setDumpWindowMs(5000);                  // never over while the test runs
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(listId)->chaser));
    QVERIFY(chaser != nullptr);
    QSignalSpy ignored(cm, &ControlMap::stateDumpIgnored);
    QSignalSpy fired(cm, &ControlMap::fired);
    InputOutputMap *iom = m_doc->inputOutputMap();

    // The desk is replugged and dumps 127 for the GO: nothing GOes, said once.
    emit iom->inputDeviceDisconnected(0, m_stub->name(), QString("Fake"));
    emit iom->inputDeviceConnected(0, m_stub->name(), QString("Fake"));
    sendAll(kNote, { 127, 127 });
    tick(3);
    QVERIFY2(!chaser->isRunning(), "the desk's state dump after a replug fired a GO");
    QCOMPARE(fired.count(), 0);
    QCOMPARE(ignored.count(), 1);
    QCOMPARE(ignored.at(0).at(0).toUInt(), 0u);
    QCOMPARE(ignored.at(0).at(1).toUInt(), kNote);
    QCOMPARE(ignored.at(0).at(2).toString(), QString("GO of Act 1"));

    // A release, then a press, inside the window (after its burst): one GO.
    QTest::qWait(cm->dumpBurstMs() + 50);
    send(kNote, 0);
    send(kNote, 127);
    tick(3);
    QVERIFY2(chaser->isRunning(), "a real press inside the replug window was ignored");
    QCOMPARE(st->runningCue(listId), cues.at(0));
    QCOMPARE(ignored.count(), 1);
    send(kNote, 0);

    // A control that sent 0 first after the burst: its first press GOes.
    emit iom->inputDeviceDisconnected(0, m_stub->name(), QString("Fake"));
    emit iom->inputDeviceConnected(0, m_stub->name(), QString("Fake"));
    QTest::qWait(cm->dumpBurstMs() + 50);
    sendAll(kNote, { 0, 127 });
    tick(3);
    QCOMPARE(st->runningCue(listId), cues.at(1));
    QCOMPARE(ignored.count(), 1);
    send(kNote, 0);

    // After the window every press is a press.
    cm->setDumpWindowMs(0);
    emit iom->inputDeviceConnected(0, m_stub->name(), QString("Fake"));
    send(kNote, 127);
    tick(3);
    QCOMPARE(st->runningCue(listId), cues.at(2));
    QCOMPARE(ignored.count(), 1);
}

/* Phase R: a trigger really held across the replug (aftertouch, an axis
   used as GO) keeps resending non-zero. The dump's press is ignored and the
   control counts as held, so a resend after the window is still that one
   press, never a GO; a release then a press is one. */
void ControlMap_Test::aTriggerHeldAcrossAReplugGoesOnlyAfterARelease()
{
    ShowTreeController *st = m_doc->showTree();
    m_doc->showControl()->setGoGuardMs(0);      // not under test here
    QList<quint32> cues;
    const quint32 listId = cueList(3, &cues);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kNote, ControlMap::cueList(listId), ControlMap::Toggle });
    cm->setDumpWindowMs(cm->dumpBurstMs() + 150);
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(listId)->chaser));
    QVERIFY(chaser != nullptr);
    QSignalSpy fired(cm, &ControlMap::fired);
    InputOutputMap *iom = m_doc->inputOutputMap();

    emit iom->inputDeviceDisconnected(0, m_stub->name(), QString("Fake"));
    emit iom->inputDeviceConnected(0, m_stub->name(), QString("Fake"));
    // Held through the replug: the dump's press, then resends past the window.
    send(kNote, 127);
    QTest::qWait(cm->dumpBurstMs() + 50);
    send(kNote, 127);
    QTest::qWait(200);
    sendAll(kNote, { 127, 127 });
    tick(3);
    QVERIFY2(!chaser->isRunning(), "a trigger held across the replug GOed on a resend");
    QCOMPARE(fired.count(), 0);

    // A release, then a press: one GO.
    send(kNote, 0);
    send(kNote, 127);
    tick(3);
    QVERIFY2(chaser->isRunning(), "a real press after the held key's release was ignored");
    QCOMPARE(st->runningCue(listId), cues.at(0));
    send(kNote, 0);
    cm->setDumpWindowMs(500);
}

/* Phase R, the dump's two shapes: a key dumped as "pressed" ({127}) and
   OpenDeck's at rest, lamp echo, at rest ({0, 127, 0}). Inside the burst
   after the device came back (ControlMap::kDumpBurstMs) no value is a hand:
   neither GOes, though the second's leading 0 looks like a release. After
   the burst, still inside the window, a release then a press is one GO. */
void ControlMap_Test::aTriggerIgnoresTheReplugBurst()
{
    ShowTreeController *st = m_doc->showTree();
    m_doc->showControl()->setGoGuardMs(0);      // not under test here
    QList<quint32> cues;
    const quint32 listId = cueList(3, &cues);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kNote, ControlMap::cueList(listId), ControlMap::Toggle });
    cm->setDumpWindowMs(5000);                  // never over while the test runs
    QCOMPARE(cm->dumpBurstMs(), ControlMap::kDumpBurstMs);
    QCOMPARE(ControlMap::kDumpBurstMs, 250);
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(listId)->chaser));
    QVERIFY(chaser != nullptr);
    InputOutputMap *iom = m_doc->inputOutputMap();
    QSignalSpy ignored(cm, &ControlMap::stateDumpIgnored);

    const QList<QList<int>> shapes = { { 127 }, { 0, 127, 0 } };
    for (const QList<int> &dump : shapes)
    {
        chaser->stop(FunctionParent::master());
        tick(3);
        QVERIFY(!chaser->isRunning());
        ignored.clear();
        emit iom->inputDeviceDisconnected(0, m_stub->name(), QString("Fake"));
        emit iom->inputDeviceConnected(0, m_stub->name(), QString("Fake"));
        sendAll(kNote, dump);
        tick(3);
        QVERIFY2(!chaser->isRunning(), qPrintable(QString("the replug's dump %1 fired a GO")
                                                      .arg(dump.count())));
        QCOMPARE(ignored.count(), 1);

        // 300 ms on, still in the window: a release and a press are one GO.
        QTest::qWait(300);
        send(kNote, 0);
        send(kNote, 127);
        tick(3);
        QVERIFY2(chaser->isRunning(), "a release and press after the burst did not GO");
        send(kNote, 0);
        QCOMPARE(ignored.count(), 1);
    }
    cm->setDumpWindowMs(500);
}

/* Phase R: the stop's missing device, in words, for the hub and Show Review. */
void ControlMap_Test::stopDeviceMissingSaysWhich()
{
    ControlMap *cm = m_doc->controlMap();
    QVERIFY(cm->stopDeviceMissing().isEmpty());     // no stop learned
    cm->setBinding({ 0, kStopNote, ControlMap::emergencyStop(), ControlMap::Toggle });
    QVERIFY(cm->stopDeviceMissing().isEmpty());     // patched and here
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setInputPatch(0, KInputNone, QString(), QLCIOPlugin::invalidLine()));
    QVERIFY(iom->inputPatch(0) == nullptr);
    QVERIFY2(cm->stopDeviceMissing().contains(QStringLiteral("universe 1 has no input patched")),
             qPrintable(cm->stopDeviceMissing()));
    cm->setBinding({ ControlMap::KeyboardUniverse, ControlMap::keyChannel(Qt::Key_F5, Qt::NoModifier),
                     ControlMap::emergencyStop(), ControlMap::Toggle });
    QVERIFY(cm->stopDeviceMissing().isEmpty());     // a key: stopProblem() says that one
}

void ControlMap_Test::aReleaseActsOnWhatWasPressed()
{
    Scene *a = scene("Warm", 0);
    ControlMap *cm = m_doc->controlMap();
    m_doc->showControl()->setGoGuardMs(0);
    // The mode changes while the button is held: the release still lets go.
    cm->setBinding({ 0, 20, ControlMap::function(a->id()), ControlMap::Momentary });
    send(20, 127);
    tick(2);
    QVERIFY(a->isRunning());
    cm->setMode(ControlMap::function(a->id()), ControlMap::StartOnly);
    send(20, 0);
    tick(3);
    QVERIFY2(!a->isRunning(), "a mode change while held left the scene on");

    // The control is bound to something else while held: the release is the
    // scene's, and a list that runs for another reason is not stopped.
    const SurfaceShow show = surfaceShow(m_doc);
    Function *act1 = m_doc->function(m_doc->showTree()->cueList(show.k.list)->chaser);
    cm->setMode(ControlMap::function(a->id()), ControlMap::Momentary);
    send(20, 127);
    tick(2);
    QVERIFY(a->isRunning());
    act1->start(m_doc->masterTimer(), FunctionParent::master());
    tick(2);
    cm->setBinding({ 0, 20, ControlMap::cueList(show.k.list), ControlMap::Momentary });
    send(20, 0);
    tick(3);
    QVERIFY2(!a->isRunning(), "the release did not let go of what the press started");
    QVERIFY2(act1->isRunning(), "the release stopped a list the press never started");
}

QTEST_GUILESS_MAIN(ControlMap_Test)

/*****************************************************************************
 * Places (Q295, Q296, Q303): a trigger is armed only while its place is live
 *****************************************************************************/

/* A scene learned "in cue 2" fires while cue 2 is the live cue and not
   before or after it: the GO moves the control. Its light follows. */
void ControlMap_Test::aTriggerAtACueIsArmedOnlyWhileItIsLive()
{
    QList<quint32> cues;
    const quint32 listId = cueList(3, &cues);
    Scene *a = scene("Strobe", 1);
    ControlMap *cm = m_doc->controlMap();
    m_doc->setMode(Doc::Operate);
    cm->setBinding({ 0, 10, ControlMap::cueList(listId), ControlMap::Toggle });      // GO, everywhere
    ControlMap::Binding placed{ 0, kNote, ControlMap::function(a->id()), ControlMap::Toggle,
                                ControlMap::inCue(cues.at(1)) };
    cm->setBinding(placed);
    QCOMPARE(cm->binding(ControlMap::function(a->id()))->place, ControlMap::inCue(cues.at(1)));
    QVERIFY(cm->placeName(ControlMap::inCue(cues.at(1))).startsWith("in cue 2"));
    tick(2);

    // Before the list runs: not live, dark, a press fires nothing and says so.
    QVERIFY(!cm->isPlaceLive(placed.place));
    QVERIFY(cm->bindingOn(0, kNote) == nullptr);
    QCOMPARE(cm->controlLamp(0, kNote), ControlMap::LampOff);
    QCOMPARE(lastLight(m_stub, kNote), 0);
    QSignalSpy blocked(cm, &ControlMap::blocked);
    send(kNote, 127);
    tick();
    QVERIFY(!a->isRunning());
    QCOMPARE(blocked.count(), 1);
    QVERIFY2(blocked.last().at(0).toString().contains("in cue 2"), qPrintable(blocked.last().at(0).toString()));
    send(kNote, 0);

    // GO, GO: cue 2 is live, the light is ready, a press fires it.
    send(10, 127); send(10, 0); tick(2);
    QCOMPARE(m_doc->showTree()->runningCue(listId), cues.at(0));
    QVERIFY(!cm->isPlaceLive(placed.place));
    send(10, 127); send(10, 0); tick(2);
    QCOMPARE(m_doc->showTree()->runningCue(listId), cues.at(1));
    QVERIFY(cm->isPlaceLive(placed.place));
    QCOMPARE(lastLight(m_stub, kNote), 30);
    send(kNote, 127);
    tick();
    QVERIFY(a->isRunning());
    QCOMPARE(lastLight(m_stub, kNote), 255);
    send(kNote, 0);

    // The next GO leaves cue 2: the control disarms. What it started can
    // still be let go (letting go is always allowed), and then it is dark.
    send(10, 127); send(10, 0); tick(2);
    QCOMPARE(m_doc->showTree()->runningCue(listId), cues.at(2));
    QVERIFY(!cm->isPlaceLive(placed.place));
    QCOMPARE(lastLight(m_stub, kNote), 255);        // still running: a press stops it
    send(kNote, 127);
    tick(3);
    QVERIFY(!a->isRunning());
    send(kNote, 0);
    tick(2);
    QCOMPARE(lastLight(m_stub, kNote), 0);
    send(kNote, 127);                               // and nothing starts it here
    tick();
    QVERIFY(!a->isRunning());
    send(kNote, 0);
}

/* One control, three triggers: everywhere, in the list, in cue 2. The
   narrowest live place has it (cue > list > production > everywhere), and
   the control's light is that one's. */
void ControlMap_Test::theNarrowestArmedTriggerWins()
{
    QList<quint32> cues;
    const quint32 listId = cueList(3, &cues);
    quint32 prod = ShowTree::invalidId();
    m_doc->showTree()->cueList(listId, &prod);
    // A second list in the production: while it runs, Act 1 is not "the list we're in".
    const quint32 other = m_doc->showTree()->addCueList(prod, "Act 2");
    QVERIFY(other != ShowTree::invalidId());
    {
        ShowTree::Target t;
        t.groups << m_doc->fixtureGroups().at(0)->id();
        ShowTreeController *st = m_doc->showTree();
        const quint32 c = st->addCue(other, -1, "Act 2 opens");
        st->setLayerLook(c, st->addLayer(c, t), st->lookForPalette(m_doc->palettes().at(0)->id()));
    }
    Scene *wide = scene("Wide", 0);
    Scene *song = scene("Song", 1);
    Scene *cue2 = scene("Cue 2", 2);
    Scene *show = scene("Show", 3);
    ControlMap *cm = m_doc->controlMap();
    m_doc->setMode(Doc::Operate);
    cm->setBinding({ 0, 10, ControlMap::cueList(listId), ControlMap::Toggle });
    cm->setBinding({ 0, kNote, ControlMap::function(wide->id()), ControlMap::Toggle, ControlMap::everywhere() });
    cm->setBinding({ 0, kNote, ControlMap::function(song->id()), ControlMap::Toggle, ControlMap::inList(listId) });
    cm->setBinding({ 0, kNote, ControlMap::function(cue2->id()), ControlMap::Toggle, ControlMap::inCue(cues.at(1)) });
    cm->setBinding({ 0, 50, ControlMap::function(show->id()), ControlMap::Toggle, ControlMap::inProduction(prod) });
    // Different places share the control: none replaced the others.
    QCOMPARE(cm->bindingsOn(0, kNote).count(), 3);
    QCOMPARE(cm->count(), 5);
    QVERIFY2(cm->placesText(cm->bindingsOn(0, kNote)).startsWith("Scene: Wide everywhere, except Scene: Song in cue list Act 1"),
             qPrintable(cm->placesText(cm->bindingsOn(0, kNote))));

    auto owner = [cm]() {
        const ControlMap::Binding *b = cm->bindingOn(0, kNote);
        return b == nullptr ? quint32(0xFFFFFFFF) : b->target.id;
    };
    // Nothing runs: Act 1 is the production's main list, so the list has it.
    QCOMPARE(owner(), song->id());
    QVERIFY(cm->isPlaceLive(ControlMap::inProduction(prod)));
    // Cue 1: still the list. Cue 2: the cue's.
    send(10, 127); send(10, 0); tick(2);
    QCOMPARE(owner(), song->id());
    send(10, 127); send(10, 0); tick(2);
    QCOMPARE(owner(), cue2->id());
    QCOMPARE(cm->armedOn(0, kNote).count(), 1);
    send(kNote, 127); send(kNote, 0); tick();
    QVERIFY(cue2->isRunning());
    QVERIFY(!song->isRunning() && !wide->isRunning());
    // The others' lights in the table are dark: a narrower place has it.
    QCOMPARE(cm->lamp(*cm->binding(ControlMap::function(song->id()))), ControlMap::LampOff);
    QCOMPARE(cm->lamp(*cm->binding(ControlMap::function(wide->id()))), ControlMap::LampOff);
    cue2->stop(FunctionParent::master());
    // Cue 3: back to the list.
    send(10, 127); send(10, 0); tick(2);
    QCOMPARE(owner(), song->id());
    send(kNote, 127); send(kNote, 0); tick();
    QVERIFY(song->isRunning());
    song->stop(FunctionParent::master());
    // Act 1 stopped and Act 2 running: Act 1 is not live, so everywhere has it.
    cm->setMode(ControlMap::cueList(listId), ControlMap::StopOnly);
    send(10, 127); send(10, 0); tick(3);
    Function *act2 = m_doc->function(m_doc->showTree()->cueList(other)->chaser);
    QVERIFY(act2 != nullptr);
    act2->start(m_doc->masterTimer(), FunctionParent::master());
    tick(3);
    QCOMPARE(owner(), wide->id());
    send(kNote, 127); send(kNote, 0); tick();
    QVERIFY(wide->isRunning());
    act2->stop(FunctionParent::master());
    tick(2);
}

/* Two triggers at the same place on one button step through, one per press
   (Q303); learned without Step Through, the second replaces the first. */
void ControlMap_Test::twoAtOnePlaceStepThrough()
{
    Scene *a = scene("A", 0);
    Scene *b = scene("B", 1);
    Scene *c = scene("C", 2);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kNote, ControlMap::function(a->id()), ControlMap::Toggle });
    cm->setBinding({ 0, kNote, ControlMap::function(b->id()), ControlMap::Toggle }, true);
    QCOMPARE(cm->count(), 2);
    QCOMPARE(cm->armedOn(0, kNote).count(), 2);
    QVERIFY(cm->placesText(cm->bindingsOn(0, kNote)).contains("each press the next"));

    QCOMPARE(cm->bindingOn(0, kNote)->target, ControlMap::function(a->id()));
    send(kNote, 127); send(kNote, 0); tick();
    QVERIFY(a->isRunning() && !b->isRunning());
    QCOMPARE(cm->bindingOn(0, kNote)->target, ControlMap::function(b->id()));
    send(kNote, 127); send(kNote, 0); tick();
    QVERIFY(b->isRunning());
    send(kNote, 127); send(kNote, 0); tick(3);       // A again: it toggles off
    QVERIFY(!a->isRunning() && b->isRunning());

    // Without Step Through, a third at the same place replaces both.
    cm->setBinding({ 0, kNote, ControlMap::function(c->id()), ControlMap::Toggle });
    QCOMPARE(cm->count(), 1);
    QCOMPARE(cm->bindingsOn(0, kNote).first().target, ControlMap::function(c->id()));
}

/* Stepping through the cues of one place keeps its turn (Q303 with Q296):
   two in the list step through, and cue 2 has a pair of its own that step
   through too. Pressed in cue 1 (the first fires), cue 2's pair has the
   control for that cue, and in cue 3 the list's next one fires -- not the
   first again. (The turn was kept per control, so cue 2's pair, or only
   its light being worked out, started the list's again. A single trigger
   in cue 2 never touched the turn: only a stepping pair there did.) */
void ControlMap_Test::aStepThroughKeepsItsTurnAcrossANarrowerCue()
{
    QList<quint32> cues;
    const quint32 listId = cueList(3, &cues);
    Scene *a = scene("Verse A", 0);
    Scene *b = scene("Verse B", 1);
    Scene *c = scene("Cue 2 stab", 2);
    Scene *d = scene("Cue 2 hit", 3);
    ControlMap *cm = m_doc->controlMap();
    m_doc->setMode(Doc::Operate);
    cm->setBinding({ 0, 10, ControlMap::cueList(listId), ControlMap::Toggle });      // GO
    cm->setBinding({ 0, kNote, ControlMap::function(a->id()), ControlMap::Momentary, ControlMap::inList(listId) });
    cm->setBinding({ 0, kNote, ControlMap::function(b->id()), ControlMap::Momentary, ControlMap::inList(listId) }, true);
    cm->setBinding({ 0, kNote, ControlMap::function(c->id()), ControlMap::Momentary, ControlMap::inCue(cues.at(1)) });
    cm->setBinding({ 0, kNote, ControlMap::function(d->id()), ControlMap::Momentary, ControlMap::inCue(cues.at(1)) }, true);
    QCOMPARE(cm->bindingsOn(0, kNote).count(), 4);
    auto owner = [cm]() {
        const ControlMap::Binding *o = cm->bindingOn(0, kNote);
        return o == nullptr ? quint32(0xFFFFFFFF) : o->target.id;
    };

    // Cue 1: the list's first fires; the next one is the list's second.
    send(10, 127); send(10, 0); tick(2);
    QCOMPARE(m_doc->showTree()->runningCue(listId), cues.at(0));
    QCOMPARE(owner(), a->id());
    send(kNote, 127); tick();
    QVERIFY(a->isRunning());
    send(kNote, 0); tick(3);
    QVERIFY(!a->isRunning());
    QCOMPARE(owner(), b->id());

    // Cue 2: the cue's own has the control (its light worked out too).
    send(10, 127); send(10, 0); tick(2);
    QCOMPARE(m_doc->showTree()->runningCue(listId), cues.at(1));
    QCOMPARE(owner(), c->id());
    QCOMPARE(cm->controlLamp(0, kNote), ControlMap::LampStandby);
    send(kNote, 127); tick();
    QVERIFY(c->isRunning() && !a->isRunning() && !b->isRunning());
    send(kNote, 0); tick(3);

    // Cue 3: back to the list, at its turn: the second, then the first.
    send(10, 127); send(10, 0); tick(2);
    QCOMPARE(m_doc->showTree()->runningCue(listId), cues.at(2));
    QCOMPARE(owner(), b->id());
    send(kNote, 127); tick();
    QVERIFY2(b->isRunning() && !a->isRunning(), "the list's turn was lost in cue 2");
    send(kNote, 0); tick(3);
    QCOMPARE(owner(), a->id());
}

/* Saved as Scope= and ScopeOf= (as a hit's) and loaded back; a show saved
   before places loads with every trigger everywhere, firing as it did. */
void ControlMap_Test::placesAreSavedAndAnOldShowIsEverywhere()
{
    QList<quint32> cues;
    const quint32 listId = cueList(2, &cues);
    quint32 prod = ShowTree::invalidId();
    m_doc->showTree()->cueList(listId, &prod);
    Scene *a = scene("A", 0);
    Scene *b = scene("B", 1);
    Scene *c = scene("C", 2);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kNote, ControlMap::function(a->id()), ControlMap::Toggle });
    cm->setBinding({ 0, kNote, ControlMap::function(b->id()), ControlMap::Momentary, ControlMap::inCue(cues.at(1)) });
    cm->setBinding({ 0, 7, ControlMap::function(c->id()), ControlMap::Toggle, ControlMap::inProduction(prod) });
    cm->setBinding({ 0, 8, ControlMap::cueList(listId), ControlMap::Toggle, ControlMap::inList(listId) });
    const QList<ControlMap::Binding> before = cm->bindings();
    const QByteArray xml = saveShow(m_doc);
    QVERIFY2(xml.contains(QString("Scope=\"Cue\" ScopeOf=\"%1\"").arg(cues.at(1)).toUtf8()), xml.constData());
    QVERIFY(xml.contains("Scope=\"Production\""));
    QVERIFY(xml.contains("Scope=\"List\""));
    Doc *other = new Doc(this);
    QVERIFY(loadShow(other, xml));
    QCOMPARE(other->controlMap()->bindings(), before);
    QCOMPARE(other->controlMap()->bindingsOn(0, kNote).count(), 2);
    delete other;

    // A show from before places: no Scope, so everywhere -- and a press fires.
    const QByteArray old =
        QString("<ControlMap><Trigger Universe=\"0\" Channel=\"%1\" Target=\"Function\" ID=\"%2\"/>"
                "<Trigger Universe=\"0\" Channel=\"7\" Target=\"Function\" ID=\"%3\" Mode=\"Momentary\"/>"
                "</ControlMap>").arg(kNote).arg(a->id()).arg(c->id()).toUtf8();
    QXmlStreamReader r(old);
    QVERIFY(r.readNextStartElement());
    QVERIFY(cm->loadXML(r));
    QCOMPARE(cm->count(), 2);
    for (const ControlMap::Binding &bd : cm->bindings())
        QCOMPARE(bd.place, ControlMap::everywhere());
    send(kNote, 127); send(kNote, 0); tick();
    QVERIFY(a->isRunning());
    // Saved again: still without a place, as an older build writes it.
    QVERIFY(!saveShow(m_doc).contains("Scope="));
}

/* Works changed from the table (setPlace()) onto a place another trigger on
   the control already has: refused, and both stay (it used to replace the
   other one without a word). */
void ControlMap_Test::aPlaceTakenIsNeverMovedOnto()
{
    QList<quint32> cues;
    cueList(2, &cues);
    Scene *warm = scene("Warm", 0);
    Scene *stab = scene("Stab", 1);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kNote, ControlMap::function(warm->id()), ControlMap::Toggle });
    cm->setBinding({ 0, kNote, ControlMap::function(stab->id()), ControlMap::Toggle, ControlMap::inCue(cues.at(1)) });
    QCOMPARE(cm->bindingsOn(0, kNote).count(), 2);
    const ControlMap::Binding warmB = *cm->binding(ControlMap::function(warm->id()));
    QVERIFY(cm->isPlaceTaken(warmB, ControlMap::inCue(cues.at(1))));
    QVERIFY(!cm->isPlaceTaken(warmB, ControlMap::inCue(cues.at(0))));
    QVERIFY(!cm->isPlaceTaken(warmB, ControlMap::everywhere()));     // its own place

    QVERIFY(!cm->setPlace(ControlMap::function(warm->id()), ControlMap::inCue(cues.at(1))));
    QVERIFY(!cm->setPlace(ControlMap::function(stab->id()), ControlMap::everywhere()));
    QCOMPARE(cm->bindingsOn(0, kNote).count(), 2);
    QCOMPARE(cm->binding(ControlMap::function(warm->id()))->place, ControlMap::everywhere());
    QCOMPARE(cm->binding(ControlMap::function(stab->id()))->place, ControlMap::inCue(cues.at(1)));
    // A free place: moved.
    QVERIFY(cm->setPlace(ControlMap::function(stab->id()), ControlMap::inCue(cues.at(0))));
    QCOMPARE(cm->binding(ControlMap::function(stab->id()))->place, ControlMap::inCue(cues.at(0)));
    QCOMPARE(cm->bindingsOn(0, kNote).count(), 2);
}

/* The emergency stop is everywhere, always, alone on its control and above
   every place: no GO, no place, no trigger takes it. */
void ControlMap_Test::theStopIsEverywhereAndAboveEveryPlace()
{
    QList<quint32> cues;
    const quint32 listId = cueList(2, &cues);
    Scene *a = scene("A", 0);
    ControlMap *cm = m_doc->controlMap();
    cm->setStopDebounceMs(0);
    // Asked for at a place: it is everywhere all the same.
    cm->setBinding({ 0, kStopNote, ControlMap::emergencyStop(), ControlMap::Toggle, ControlMap::inCue(cues.at(0)) });
    QCOMPARE(cm->binding(ControlMap::emergencyStop())->place, ControlMap::everywhere());
    QVERIFY(!cm->setPlace(ControlMap::emergencyStop(), ControlMap::inCue(cues.at(0))));
    cm->setBinding({ 0, kNote, ControlMap::function(a->id()), ControlMap::Toggle, ControlMap::inCue(cues.at(0)) });
    QCOMPARE(cm->controlLamp(0, kStopNote), ControlMap::LampStandby);

    // Its control is the stop's alone: a trigger there replaces it (Learn
    // refuses that before it gets here), and the stop back replaces that.
    Scene *b = scene("B", 1);
    cm->setBinding({ 0, kStopNote, ControlMap::function(b->id()), ControlMap::Toggle, ControlMap::inList(listId) });
    QVERIFY(cm->binding(ControlMap::emergencyStop()) == nullptr);
    cm->setBinding({ 0, kStopNote, ControlMap::emergencyStop(), ControlMap::Toggle });
    QCOMPARE(cm->bindingsOn(0, kStopNote).count(), 1);
    QVERIFY(cm->binding(ControlMap::function(b->id())) == nullptr);

    // Whatever place is live, in either mode: ALL OFF.
    for (Doc::Mode mode : { Doc::Design, Doc::Operate })
    {
        m_doc->setMode(mode);
        a->start(m_doc->masterTimer(), FunctionParent::master());
        tick(2);
        QVERIFY(a->isRunning());
        QVERIFY(!cm->isPlaceLive(ControlMap::inCue(cues.at(0))));
        send(kStopNote, 127);
        tick(3);
        QVERIFY(!a->isRunning());
        send(kStopNote, 0);
        tick();
    }
    // A stop in a file with a place loads everywhere.
    const QByteArray xml = "<ControlMap><Trigger Universe=\"0\" Channel=\"40\" Target=\"EmergencyStop\" "
                           "Scope=\"Cue\" ScopeOf=\"7\"/></ControlMap>";
    QXmlStreamReader r(xml);
    QVERIFY(r.readNextStartElement());
    QVERIFY(cm->loadXML(r));
    QCOMPARE(cm->binding(ControlMap::emergencyStop())->place, ControlMap::everywhere());
}

/* A computer key at a place follows the same rule: in Operate it fires only
   while its place is live, and in Design while the place is selected. */
void ControlMap_Test::aKeyAtAPlaceFollowsItToo()
{
    QList<quint32> cues;
    const quint32 listId = cueList(2, &cues);
    Scene *a = scene("A", 0);
    ControlMap *cm = m_doc->controlMap();
    const quint32 f5 = ControlMap::keyChannel(Qt::Key_F5, Qt::NoModifier);
    cm->setBinding({ ControlMap::KeyboardUniverse, f5, ControlMap::function(a->id()), ControlMap::Toggle,
                     ControlMap::inCue(cues.at(1)) });
    m_doc->setMode(Doc::Operate);
    QSignalSpy blocked(cm, &ControlMap::blocked);
    QVERIFY(!cm->handleKey(f5, true));               // not live: the key goes on
    QCOMPARE(blocked.count(), 1);
    QVERIFY(!a->isRunning());
    // Design, the cue selected in the Show Tree: armed there (a scene key is
    // still Operate-only, so it says so rather than fire).
    m_doc->setMode(Doc::Design);
    cm->setSelectedTargets({ ControlMap::cue(cues.at(1)) });
    QVERIFY(cm->isPlaceLive(ControlMap::inCue(cues.at(1))));
    QVERIFY(cm->bindingOn(ControlMap::KeyboardUniverse, f5) != nullptr);
    cm->setSelectedTargets({});
    QVERIFY(!cm->isPlaceLive(ControlMap::inCue(cues.at(1))));
    // Operate, cue 2 live: it fires.
    m_doc->setMode(Doc::Operate);
    cm->setBinding({ 0, 11, ControlMap::cue(cues.at(1)), ControlMap::Toggle });    // jump to cue 2
    send(11, 127); send(11, 0);
    tick(3);
    QCOMPARE(m_doc->showTree()->runningCue(listId), cues.at(1));
    QVERIFY(cm->handleKey(f5, true));
    cm->handleKey(f5, false);
    tick();
    QVERIFY(a->isRunning());
}

/* A key out of its place follows the key rule it follows inside it: in
   Design a scene key never acts, not even to stop the scene that runs (it
   used to, through the let-go path, only while its place was not live). In
   Operate it still lets go. */
void ControlMap_Test::aKeyOutOfItsPlaceFollowsTheKeyRule()
{
    QList<quint32> cues;
    cueList(3, &cues);
    Scene *warm = scene("Warm", 0);
    ControlMap *cm = m_doc->controlMap();
    const quint32 f6 = ControlMap::keyChannel(Qt::Key_F6, Qt::NoModifier);
    cm->setBinding({ ControlMap::KeyboardUniverse, f6, ControlMap::function(warm->id()), ControlMap::Toggle,
                     ControlMap::inCue(cues.at(1)) });
    QCOMPARE(m_doc->mode(), Doc::Design);
    warm->start(m_doc->masterTimer(), FunctionParent::master());
    tick(2);
    QVERIFY(warm->isRunning());
    QVERIFY(!cm->isPlaceLive(ControlMap::inCue(cues.at(1))));
    QSignalSpy blocked(cm, &ControlMap::blocked);
    QVERIFY(!cm->handleKey(f6, true));               // the key goes on
    cm->handleKey(f6, false);
    tick(3);
    QVERIFY2(warm->isRunning(), "a scene key acted in Design out of its place");
    QCOMPARE(blocked.count(), 1);
    QVERIFY2(blocked.last().at(0).toString().contains("Operate"), qPrintable(blocked.last().at(0).toString()));
    // Its place selected: refused the same way.
    cm->setSelectedTargets({ ControlMap::cue(cues.at(1)) });
    QVERIFY(cm->isPlaceLive(ControlMap::inCue(cues.at(1))));
    QVERIFY(!cm->handleKey(f6, true));
    cm->handleKey(f6, false);
    tick(3);
    QVERIFY(warm->isRunning());
    cm->setSelectedTargets({});
    // Operate, out of its place: what runs can still be let go.
    m_doc->setMode(Doc::Operate);
    QVERIFY(cm->handleKey(f6, true));
    cm->handleKey(f6, false);
    tick(3);
    QVERIFY(!warm->isRunning());
    m_doc->setMode(Doc::Design);
}

/* Two triggers at two places of one scope (two running lists) share the
   control, but never step through each other: nobody chose Step Through
   Them. The run list's has it. */
void ControlMap_Test::twoPlacesOfOneScopeDoNotStepThrough()
{
    QList<quint32> cues;
    const quint32 listId = cueList(2, &cues);
    ShowTreeController *st = m_doc->showTree();
    quint32 prod = ShowTree::invalidId();
    st->cueList(listId, &prod);
    const quint32 other = st->addCueList(prod, "Ambience");
    QVERIFY(other != ShowTree::invalidId());
    {
        ShowTree::Target t;
        t.groups << m_doc->fixtureGroups().at(0)->id();
        const quint32 c = st->addCue(other, -1, "Rain");
        st->setLayerLook(c, st->addLayer(c, t), st->lookForPalette(m_doc->palettes().at(0)->id()));
    }
    Scene *stab = scene("Stab", 1);
    Scene *haze = scene("Haze", 2);
    ControlMap *cm = m_doc->controlMap();
    // Haze first in the table: "the first" alone would pick it.
    cm->setBinding({ 0, kNote, ControlMap::function(haze->id()), ControlMap::Toggle, ControlMap::inList(other) });
    cm->setBinding({ 0, kNote, ControlMap::function(stab->id()), ControlMap::Toggle, ControlMap::inList(listId) });
    QCOMPARE(cm->bindingsOn(0, kNote).count(), 2);
    m_doc->setMode(Doc::Operate);
    cm->setRunTabList(listId);
    Function *a = m_doc->function(st->cueList(listId)->chaser);
    Function *b = m_doc->function(st->cueList(other)->chaser);
    a->start(m_doc->masterTimer(), FunctionParent::master());
    b->start(m_doc->masterTimer(), FunctionParent::master());
    tick(3);
    QVERIFY(cm->isPlaceLive(ControlMap::inList(listId)));
    QVERIFY(cm->isPlaceLive(ControlMap::inList(other)));
    QCOMPARE(cm->armedOn(0, kNote).count(), 1);
    QCOMPARE(cm->bindingOn(0, kNote)->target, ControlMap::function(stab->id()));
    // Two presses: Stab on, Stab off. Haze never.
    send(kNote, 127); send(kNote, 0); tick();
    QVERIFY(stab->isRunning() && !haze->isRunning());
    send(kNote, 127); send(kNote, 0); tick(3);
    QVERIFY2(!haze->isRunning(), "two places of one scope stepped through each other");
    QVERIFY(!stab->isRunning());
    // The Run tab on Ambience: Haze has it.
    cm->setRunTabList(other);
    QCOMPARE(cm->bindingOn(0, kNote)->target, ControlMap::function(haze->id()));
    a->stop(FunctionParent::master());
    b->stop(FunctionParent::master());
    tick(3);
    m_doc->setMode(Doc::Design);
}

/* A hit learned at a place wider than its own: it is offered only its own
   and narrower places, and one left wider (an older show) does not take the
   control where the hit cannot fire, so the wider trigger still fires. */
void ControlMap_Test::aHitLearnedWiderThanItsPlaceDoesNotHoldTheControl()
{
    QList<quint32> cues;
    const quint32 listId = cueList(3, &cues);
    ShowTreeController *st = m_doc->showTree();
    const quint32 hit = st->addHit(ShowTree::HitScope::Cue, cues.at(1), "Stab");
    QVERIFY(hit != ShowTree::invalidId());
    {
        ShowTree::Target t;
        t.groups << m_doc->fixtureGroups().at(0)->id();
        st->setLayerLook(hit, st->addLayer(hit, t), st->lookForPalette(m_doc->palettes().at(0)->id()));
    }
    Scene *warm = scene("Warm", 0);
    ControlMap *cm = m_doc->controlMap();

    // Learn offers the cue (and nothing wider) for a hit at cue 2.
    const QList<ControlMap::Place> offered = cm->placeChoices(ControlMap::inCue(cues.at(1)), ControlMap::hit(hit));
    QVERIFY(offered.contains(ControlMap::inCue(cues.at(1))));
    QVERIFY(!offered.contains(ControlMap::everywhere()));
    QVERIFY(!offered.contains(ControlMap::inList(listId)));
    QVERIFY(cm->placeChoices(ControlMap::inCue(cues.at(1))).contains(ControlMap::everywhere()));   // a scene: all

    cm->setBinding({ 0, 10, ControlMap::cueList(listId), ControlMap::Toggle });
    cm->setBinding({ 0, kNote, ControlMap::function(warm->id()), ControlMap::Toggle, ControlMap::everywhere() });
    cm->setBinding({ 0, kNote, ControlMap::hit(hit), ControlMap::Toggle, ControlMap::inList(listId) });
    Function *coll = m_doc->function(st->cue(hit)->collection);
    QVERIFY(coll != nullptr);
    m_doc->setMode(Doc::Operate);
    send(10, 127); send(10, 0); tick(2);
    QCOMPARE(st->runningCue(listId), cues.at(0));
    QVERIFY(!st->isHitArmed(hit));
    // Cue 1: the hit cannot fire, so Warm has the button.
    QCOMPARE(cm->bindingOn(0, kNote)->target, ControlMap::function(warm->id()));
    QCOMPARE(cm->lamp(*cm->binding(ControlMap::hit(hit))), ControlMap::LampOff);
    send(kNote, 127); send(kNote, 0); tick();
    QVERIFY2(warm->isRunning(), "a hit armed wider than its place held the button dead");
    QVERIFY(!coll->isRunning());
    warm->stop(FunctionParent::master());
    // Cue 2: the hit's place is live, it has the button.
    send(10, 127); send(10, 0); tick(2);
    QCOMPARE(st->runningCue(listId), cues.at(1));
    QCOMPARE(cm->bindingOn(0, kNote)->target, ControlMap::hit(hit));
    m_doc->setMode(Doc::Design);
}

/* A trigger's cue, list or production deleted: it moves out as a scoped
   hit does (to its production, else everywhere) and the hub says so --
   never left at a place that can never be live again, where it would never
   fire, without a word. An Undo of the delete puts it back. */
void ControlMap_Test::aTriggerWhosePlaceIsDeletedWidensAsAHitDoes()
{
    QList<quint32> cues;
    const quint32 listId = cueList(3, &cues);
    ShowTreeController *st = m_doc->showTree();
    quint32 prod = ShowTree::invalidId();
    st->cueList(listId, &prod);
    Scene *a = scene("A", 0);
    Scene *b = scene("B", 1);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kNote, ControlMap::function(a->id()), ControlMap::Toggle, ControlMap::inCue(cues.at(1)) });
    cm->setBinding({ 0, 7, ControlMap::function(b->id()), ControlMap::Toggle, ControlMap::inList(listId) });
    QVERIFY(cm->placeNotes().isEmpty());

    // Its cue deleted: in its production now (the hits' rule), and said.
    QVERIFY(st->removeCue(cues.at(1)));
    QCOMPARE(cm->binding(ControlMap::function(a->id()))->place, ControlMap::inProduction(prod));
    const QString note = cm->placeNote(ControlMap::function(a->id()));
    QVERIFY2(note.contains("in cue 2") && note.contains("deleted") && note.contains("in production Show"),
             qPrintable(note));
    QCOMPARE(cm->placeNotes().count(), 1);
    // ... and it fires (its production is current).
    m_doc->setMode(Doc::Operate);
    send(kNote, 127); send(kNote, 0); tick();
    QVERIFY(a->isRunning());
    a->stop(FunctionParent::master());
    tick(2);

    // Undo brings the cue back: the trigger goes back to it, nothing to say.
    QVERIFY(st->undo());
    QVERIFY(st->cue(cues.at(1)) != nullptr);
    QCOMPARE(cm->binding(ControlMap::function(a->id()))->place, ControlMap::inCue(cues.at(1)));
    QVERIFY(cm->placeNote(ControlMap::function(a->id())).isEmpty());

    // The list deleted: both up to the production.
    QVERIFY(st->removeCueList(listId));
    QCOMPARE(cm->binding(ControlMap::function(a->id()))->place, ControlMap::inProduction(prod));
    QCOMPARE(cm->binding(ControlMap::function(b->id()))->place, ControlMap::inProduction(prod));
    QVERIFY2(cm->placeNote(ControlMap::function(b->id())).contains("in cue list Act 1"),
             qPrintable(cm->placeNote(ControlMap::function(b->id()))));
    // Saved so: a show reopened has it where it works.
    const QByteArray xml = saveShow(m_doc);
    QVERIFY(xml.contains(QString("Scope=\"Production\" ScopeOf=\"%1\"").arg(prod).toUtf8()));

    // The production too: everywhere (nothing wider is left), still said
    // with where it was first.
    st->addProduction("Other");
    QVERIFY(st->removeProduction(prod));
    QCOMPARE(cm->binding(ControlMap::function(a->id()))->place, ControlMap::everywhere());
    QVERIFY2(cm->placeNote(ControlMap::function(a->id())).contains("in cue 2"),
             qPrintable(cm->placeNote(ControlMap::function(a->id()))));
    send(7, 127); send(7, 0); tick();
    QVERIFY(b->isRunning());
    b->stop(FunctionParent::master());
    tick(2);
    // Set by hand afterwards: nothing more to say.
    QVERIFY(cm->setPlace(ControlMap::function(b->id()), ControlMap::everywhere()));
    cm->setBinding({ 0, 7, ControlMap::function(b->id()), ControlMap::Momentary });
    QVERIFY(cm->placeNote(ControlMap::function(b->id())).isEmpty());
    m_doc->setMode(Doc::Design);

    // A show saved with a place that is not there (a cue deleted by a build
    // before this check): widened when it loads, never left dead.
    Doc *other = new Doc(this);
    const QByteArray dead =
        QString("<?xml version=\"1.0\"?><Workspace><Engine><ControlMap>"
                "<Trigger Universe=\"0\" Channel=\"9\" Target=\"Function\" ID=\"5\" Scope=\"Cue\" ScopeOf=\"4242\"/>"
                "</ControlMap></Engine></Workspace>").toUtf8();
    QVERIFY(loadShow(other, dead));
    QCOMPARE(other->controlMap()->count(), 1);
    QCOMPARE(other->controlMap()->bindings().first().place, ControlMap::everywhere());
    QVERIFY(!other->controlMap()->placeNotes().isEmpty());
    delete other;
}

/* A place this build does not know (a show saved by a later one: phase 4
   adds layer and effect places): kept, saved back exactly, disarmed --
   never read as everywhere, which would fire a one-cue trigger all show. */
void ControlMap_Test::aPlaceFromANewerVersionIsKeptAndNeverFires()
{
    QList<quint32> cues;
    cueList(2, &cues);
    Scene *a = scene("A", 0);
    Scene *b = scene("B", 1);
    ControlMap *cm = m_doc->controlMap();
    const QByteArray xml =
        QString("<ControlMap>"
                "<Trigger Universe=\"0\" Channel=\"%1\" Target=\"Function\" ID=\"%2\" Scope=\"Layer\" ScopeOf=\"77\"/>"
                "<Trigger Universe=\"0\" Channel=\"7\" Target=\"Function\" ID=\"%3\" Scope=\"Cue\" ScopeOf=\"x\"/>"
                "</ControlMap>").arg(kNote).arg(a->id()).arg(b->id()).toUtf8();
    QXmlStreamReader r(xml);
    QVERIFY(r.readNextStartElement());
    QVERIFY(cm->loadXML(r));
    QCOMPARE(cm->count(), 2);
    const ControlMap::Binding layer = *cm->binding(ControlMap::function(a->id()));
    QCOMPARE(layer.place.scope, ControlMap::NewerPlace);
    QVERIFY(layer.place != ControlMap::everywhere());
    QCOMPARE(cm->binding(ControlMap::function(b->id()))->place.scope, ControlMap::NewerPlace);
    QCOMPARE(ControlMap::stringToPlaceScope("Layer"), ControlMap::NewerPlace);

    // Never armed, in either mode: a press fires nothing.
    QVERIFY(!cm->isPlaceLive(layer.place));
    for (Doc::Mode mode : { Doc::Operate, Doc::Design })
    {
        m_doc->setMode(mode);
        QVERIFY(cm->bindingOn(0, kNote) == nullptr);
        send(kNote, 127); send(kNote, 0);
        send(7, 127); send(7, 0);
        tick(2);
        QVERIFY(!a->isRunning());
        QVERIFY(!b->isRunning());
    }
    m_doc->setMode(Doc::Design);
    QCOMPARE(cm->controlLamp(0, kNote), ControlMap::LampOff);
    // Said: in the hub's words, and its place by name.
    QVERIFY2(cm->placeName(layer.place).contains("place from a newer version"),
             qPrintable(cm->placeName(layer.place)));
    QCOMPARE(cm->placeNotes().count(), 2);
    QVERIFY2(cm->placeNote(layer.target).contains("Layer"), qPrintable(cm->placeNote(layer.target)));
    // Not something the table can move onto, and never widened by a tree edit.
    QVERIFY(!cm->setPlace(ControlMap::function(b->id()), layer.place));
    QVERIFY(m_doc->showTree()->removeCue(cues.at(0)));
    QCOMPARE(cm->binding(ControlMap::function(a->id()))->place, layer.place);

    // Saved back as it came, for the build that wrote it.
    const QByteArray saved = saveShow(m_doc);
    QVERIFY2(saved.contains(QString("ID=\"%1\" Scope=\"Layer\" ScopeOf=\"77\"").arg(a->id()).toUtf8()),
             saved.constData());
    QVERIFY(saved.contains(QString("ID=\"%1\" Scope=\"Cue\" ScopeOf=\"x\"").arg(b->id()).toUtf8()));
    Doc *other = new Doc(this);
    QVERIFY(loadShow(other, saved));
    QCOMPARE(other->controlMap()->binding(ControlMap::function(a->id()))->place, layer.place);
    delete other;

    // A place chosen for it here: it works, as any trigger.
    QVERIFY(cm->setPlace(ControlMap::function(a->id()), ControlMap::everywhere()));
    m_doc->setMode(Doc::Operate);
    send(kNote, 127); send(kNote, 0); tick();
    QVERIFY(a->isRunning());
    a->stop(FunctionParent::master());
    tick(2);
    m_doc->setMode(Doc::Design);
}

/* A hit moved to another place: its trigger, left at a cue the hit is not
   in any more, would be armed where the hit can never fire. It follows the
   hit (said); the hit moved back (Undo), the trigger goes back too. */
void ControlMap_Test::aHitsTriggerFollowsTheHitWhenItMoves()
{
    QList<quint32> cues;
    cueList(3, &cues);
    ShowTreeController *st = m_doc->showTree();
    const quint32 hit = st->addHit(ShowTree::HitScope::Cue, cues.at(1), "Stab");
    QVERIFY(hit != ShowTree::invalidId());
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kNote, ControlMap::hit(hit), ControlMap::Toggle, ControlMap::inCue(cues.at(1)) });
    QVERIFY(st->setHitScope({ hit }, ShowTree::HitScope::Cue, cues.at(2)));
    QCOMPARE(cm->binding(ControlMap::hit(hit))->place, ControlMap::inCue(cues.at(2)));
    const QString note = cm->placeNote(ControlMap::hit(hit));
    QVERIFY2(note.contains("where the hit is not any more"), qPrintable(note));
    QVERIFY(st->undo());
    QCOMPARE(cm->binding(ControlMap::hit(hit))->place, ControlMap::inCue(cues.at(1)));
    QVERIFY(cm->placeNote(ControlMap::hit(hit)).isEmpty());
}

/* A place that goes never widens its trigger onto a place another trigger
   on its control has: the two would step through each other, which nobody
   chose (Learn and setPlace() refuse it). It is held, never fires, and is
   said -- and widened once a place is free. */
void ControlMap_Test::aPlaceThatGoesNeverWidensOntoATakenOne()
{
    QList<quint32> cues;
    cueList(3, &cues);
    ShowTreeController *st = m_doc->showTree();
    const quint32 tour = st->addProduction("Tour");
    QVERIFY(tour != ShowTree::invalidId());
    Scene *warm = scene("Warm", 0);
    Scene *strobe = scene("Strobe", 1);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kNote, ControlMap::function(warm->id()), ControlMap::Toggle });
    cm->setBinding({ 0, kNote, ControlMap::function(strobe->id()), ControlMap::Toggle,
                     ControlMap::inProduction(tour) });

    // Tour deleted: everywhere is Warm's, so Strobe is held, not put beside it.
    QVERIFY(st->removeProduction(tour));
    QCOMPARE(cm->binding(ControlMap::function(strobe->id()))->place, ControlMap::inProduction(tour));
    QCOMPARE(cm->binding(ControlMap::function(warm->id()))->place, ControlMap::everywhere());
    const QList<ControlMap::Binding> armed = cm->armedOn(0, kNote);
    QCOMPARE(armed.count(), 1);
    QCOMPARE(armed.first().target, ControlMap::function(warm->id()));
    QString note = cm->placeNote(ControlMap::function(strobe->id()));
    QVERIFY2(note.contains("which was deleted") && note.contains("never fires"), qPrintable(note));
    // Every press is Warm's: on, off -- Strobe never.
    m_doc->setMode(Doc::Operate);
    send(kNote, 127); send(kNote, 0); tick();
    QVERIFY(warm->isRunning());
    QVERIFY(!strobe->isRunning());
    send(kNote, 127); send(kNote, 0); tick(2);
    QVERIFY(!warm->isRunning());
    QVERIFY(!strobe->isRunning());
    m_doc->setMode(Doc::Design);

    // Warm removed: the next tree edit widens Strobe where it is free.
    QVERIFY(cm->removeBinding(ControlMap::function(warm->id())));
    st->addProduction("Other");
    QCOMPARE(cm->binding(ControlMap::function(strobe->id()))->place, ControlMap::everywhere());
    QVERIFY2(cm->placeNote(ControlMap::function(strobe->id())).contains("works everywhere now"),
             qPrintable(cm->placeNote(ControlMap::function(strobe->id()))));

    // A hit's trigger never follows the hit onto a place another trigger has.
    Scene *cool = scene("Cool", 2);
    const quint32 hit = st->addHit(ShowTree::HitScope::Cue, cues.at(1), "Stab");
    QVERIFY(hit != ShowTree::invalidId());
    cm->setBinding({ 0, 7, ControlMap::hit(hit), ControlMap::Toggle, ControlMap::inCue(cues.at(1)) });
    cm->setBinding({ 0, 7, ControlMap::function(cool->id()), ControlMap::Toggle, ControlMap::inCue(cues.at(2)) });
    QVERIFY(st->setHitScope({ hit }, ShowTree::HitScope::Cue, cues.at(2)));
    QCOMPARE(cm->binding(ControlMap::hit(hit))->place, ControlMap::inCue(cues.at(1)));
    note = cm->placeNote(ControlMap::hit(hit));
    QVERIFY2(note.contains("where the hit is not any more") && note.contains("never fires"), qPrintable(note));
    // Cue 3 selected: only Cool is armed on the control.
    cm->setSelectedTargets({ ControlMap::cue(cues.at(2)) });
    const QList<ControlMap::Binding> there = cm->armedOn(0, 7);
    QCOMPARE(there.count(), 1);
    QCOMPARE(there.first().target, ControlMap::function(cool->id()));
    cm->setSelectedTargets({});
}

/* Q425: the order of places, narrowest first: cue > (layer) > song > list >
   production > (effect) > everywhere, with room for Part B's two. One
   control, five triggers: each place made live in turn has the control. */
void ControlMap_Test::placeOrderIsCueSongListProductionEverywhere()
{
    const int cueR = ControlMap::placeRank(ControlMap::CuePlace);
    const int songR = ControlMap::placeRank(ControlMap::SectionPlace);
    const int listR = ControlMap::placeRank(ControlMap::ListPlace);
    const int prodR = ControlMap::placeRank(ControlMap::ProductionPlace);
    const int allR = ControlMap::placeRank(ControlMap::Everywhere);
    QVERIFY(cueR > songR && songR > listR && listR > prodR && prodR > allR);
    QVERIFY2(cueR - songR >= 2, "no room for a layer between the cue and the song");
    QVERIFY2(prodR - allR >= 2, "no room for an effect between the production and everywhere");
    if (!ShowTree::songPlaces())
        QSKIP("song places come in a later build (ShowTree::songPlaces())");

    QList<quint32> cues;
    quint32 prod = ShowTree::invalidId();
    const quint32 listId = songList(&cues, &prod);
    Scene *wide = scene("Wide", 0);
    Scene *show = scene("Show", 1);
    Scene *act = scene("Act", 2);
    Scene *song = scene("Song", 3);
    Scene *cue = scene("Cue", 0);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 10, ControlMap::cueList(listId), ControlMap::Toggle });
    // Learned narrowest first, so the table's order is not what decides.
    cm->setBinding({ 0, kNote, ControlMap::function(cue->id()), ControlMap::Toggle, ControlMap::inCue(cues.at(3)) });
    cm->setBinding({ 0, kNote, ControlMap::function(song->id()), ControlMap::Toggle, ControlMap::inSong(listId, "2") });
    cm->setBinding({ 0, kNote, ControlMap::function(act->id()), ControlMap::Toggle, ControlMap::inList(listId) });
    cm->setBinding({ 0, kNote, ControlMap::function(show->id()), ControlMap::Toggle, ControlMap::inProduction(prod) });
    cm->setBinding({ 0, kNote, ControlMap::function(wide->id()), ControlMap::Toggle });
    QCOMPARE(cm->bindingsOn(0, kNote).count(), 5);
    const QString text = cm->placesText(cm->bindingsOn(0, kNote));
    QVERIFY2(text.startsWith("Scene: Wide everywhere, except Scene: Show in production Show, Scene: Act in cue list "
                             "Act 1, Scene: Song in song 2, Scene: Cue in cue"), qPrintable(text));
    auto owner = [cm]() {
        const ControlMap::Binding *b = cm->bindingOn(0, kNote);
        return b == nullptr ? quint32(0xFFFFFFFF) : b->target.id;
    };
    m_doc->setMode(Doc::Operate);
    // Nothing runs: Act 1 is its production's main list, so the list has it.
    QCOMPARE(owner(), act->id());
    QList<quint32> owners;
    for (int i = 0; i < 5; ++i)
    {
        send(10, 127); send(10, 0); tick(2);
        QCOMPARE(m_doc->showTree()->runningCue(listId), cues.at(i));
        owners << owner();
    }
    // Song 1: the list; song 2: the song, then its cue 2.0.2 its own; song 3: the list.
    QCOMPARE(owners, QList<quint32>({ act->id(), act->id(), song->id(), cue->id(), act->id() }));
    // The list's trigger gone: the production; then everywhere.
    QVERIFY(cm->removeBinding(ControlMap::function(act->id())));
    QCOMPARE(owner(), show->id());
    QVERIFY(cm->removeBinding(ControlMap::function(show->id())));
    QCOMPARE(owner(), wide->id());
    m_doc->setMode(Doc::Design);
}

/* A song as a place (Q422): armed while the live cue of its list is one of
   its cues; in Design while its section row or one of its cues is selected;
   never while it is left out tonight, not even when a cue of it is jumped to. */
void ControlMap_Test::aSongPlaceIsLiveOnlyInItsCues()
{
    if (!ShowTree::songPlaces())
        QSKIP("song places come in a later build (ShowTree::songPlaces())");
    QList<quint32> cues;
    quint32 prod = ShowTree::invalidId();
    const quint32 listId = songList(&cues, &prod);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    const ControlMap::Place song2 = ControlMap::inSong(listId, "2");
    QVERIFY(cm->placeExists(song2));
    QVERIFY(!cm->placeExists(ControlMap::inSong(listId, "9")));
    QVERIFY(song2 != ControlMap::inSong(listId, "3"));
    QCOMPARE(cm->placeName(song2), QString("in song 2"));
    ShowTree::Section sec;
    QVERIFY(st->sectionOfCue(cues.at(2), &sec));
    QVERIFY(st->setSectionName(listId, sec, "Everybody Scream"));
    QCOMPARE(cm->placeName(song2), QString("in song 2 Everybody Scream"));
    // Learn offers the song between the cue and its list.
    const QList<ControlMap::Place> offered = cm->placeChoices(ControlMap::inCue(cues.at(3)));
    QVERIFY(offered.indexOf(song2) == offered.indexOf(ControlMap::inCue(cues.at(3))) + 1);
    QVERIFY(offered.indexOf(ControlMap::inList(listId)) == offered.indexOf(song2) + 1);

    Scene *stab = scene("Stab", 0);
    cm->setBinding({ 0, kNote, ControlMap::function(stab->id()), ControlMap::Momentary, song2 });
    cm->setBinding({ 0, 10, ControlMap::cueList(listId), ControlMap::Toggle });
    cm->setBinding({ 0, 11, ControlMap::cue(cues.at(2)), ControlMap::Toggle });     // jump to 2.0.1

    // Design: what you are looking at arms it.
    QVERIFY(!cm->isPlaceLive(song2));
    cm->setSelectedTargets({ ControlMap::cue(cues.at(3)) });
    QVERIFY(cm->isPlaceLive(song2));
    cm->setSelectedTargets({ ControlMap::cue(cues.at(0)) });
    QVERIFY(!cm->isPlaceLive(song2));
    cm->setSelectedTargets({});
    cm->setSelectedSongs({ song2 });
    QVERIFY(cm->isPlaceLive(song2));
    QCOMPARE(cm->bindingOn(0, kNote)->target, ControlMap::function(stab->id()));
    cm->setSelectedSongs({});

    // Operate: live through its own cues only.
    m_doc->setMode(Doc::Operate);
    QList<bool> live;
    for (int i = 0; i < 5; ++i)
    {
        send(10, 127); send(10, 0); tick(2);
        live << cm->isPlaceLive(song2);
    }
    QCOMPARE(live, QList<bool>({ false, false, true, true, false }));
    Function *chaser = m_doc->function(st->cueList(listId)->chaser);
    chaser->stop(FunctionParent::master());
    tick(3);

    // Left out tonight: never live -- GO passes over it, and a jump into it
    // plays the cue but does not bring its song's pads back.
    ShowTree::RunningSong one, two, three;
    one.id = "1";
    two.id = "2";
    two.skip = true;
    three.id = "3";
    QVERIFY(st->setRunningOrder(prod, { one, two, three }));
    // From the top (a jump to 1.0.1), then GO, GO: song 2 is passed over.
    cm->setBinding({ 0, 12, ControlMap::cue(cues.at(0)), ControlMap::Toggle });
    send(12, 127); send(12, 0); tick(3);
    QCOMPARE(st->runningCue(listId), cues.at(0));
    live.clear();
    QList<quint32> played;
    for (int i = 0; i < 2; ++i)
    {
        send(10, 127); send(10, 0); tick(2);
        live << cm->isPlaceLive(song2);
        played << st->runningCue(listId);
    }
    QCOMPARE(played, QList<quint32>({ cues.at(1), cues.at(4) }));
    QCOMPARE(live, QList<bool>({ false, false }));
    send(11, 127); send(11, 0); tick(3);
    QCOMPARE(st->runningCue(listId), cues.at(2));
    QVERIFY2(!cm->isPlaceLive(song2), "a song left out tonight was live");
    send(kNote, 127); tick();
    QVERIFY(!stab->isRunning());
    send(kNote, 0); tick();
    chaser->stop(FunctionParent::master());
    tick(3);
    m_doc->setMode(Doc::Design);
}

/* A song renumbered (2 -> 4, cue by cue): its trigger and its hit go with
   it, as its name does -- the same song, nothing widened, nothing said.
   Undone, both are back on song 2. */
void ControlMap_Test::aSongTriggerFollowsARenumber()
{
    if (!ShowTree::songPlaces())
        QSKIP("song places come in a later build (ShowTree::songPlaces())");
    QList<quint32> cues;
    const quint32 listId = songList(&cues);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    Scene *a = scene("A", 0);
    cm->setBinding({ 0, kNote, ControlMap::function(a->id()), ControlMap::Toggle, ControlMap::inSong(listId, "2") });
    const quint32 hit = st->addHit(ShowTree::HitScope::Section, listId, "Stab", "2");
    QVERIFY(hit != ShowTree::invalidId());
    auto renumber = [st](quint32 cueId, const QString &number) {
        ShowTree::Cue c = *st->cue(cueId);
        c.number = number;
        QString why;
        const bool ok = st->setCue(c, &why);
        if (!ok)
            qWarning() << why;
        return ok;
    };
    auto hitSong = [st, hit]() {
        QString key;
        quint32 of = 0;
        return st->hitScope(hit, &of, &key) == ShowTree::HitScope::Section ? key : QString("(not a song)");
    };
    QVERIFY(renumber(cues.at(2), "4.0.1"));
    QVERIFY(renumber(cues.at(3), "4.0.2"));
    QVERIFY(!st->songExists(listId, "2"));
    QCOMPARE(cm->binding(ControlMap::function(a->id()))->place, ControlMap::inSong(listId, "4"));
    QVERIFY2(cm->placeNote(ControlMap::function(a->id())).isEmpty(),
             qPrintable(cm->placeNote(ControlMap::function(a->id()))));
    QCOMPARE(hitSong(), QString("4"));
    QVERIFY(st->undo());
    QVERIFY(st->undo());
    QVERIFY(st->songExists(listId, "2"));
    QCOMPARE(cm->binding(ControlMap::function(a->id()))->place, ControlMap::inSong(listId, "2"));
    QCOMPARE(hitSong(), QString("2"));
    // Saved with its key, and read back.
    const QByteArray xml = saveShow(m_doc);
    QVERIFY2(xml.contains(QString("Scope=\"Section\" ScopeOf=\"%1\" ScopeKey=\"2\"").arg(listId).toUtf8()),
             xml.constData());
    Doc *other = new Doc(this);
    QVERIFY(loadShow(other, xml));
    QCOMPARE(other->controlMap()->binding(ControlMap::function(a->id()))->place, ControlMap::inSong(listId, "2"));
    QString key;
    QCOMPARE(other->showTree()->hitScope(hit, nullptr, &key), ShowTree::HitScope::Section);
    QCOMPARE(key, QString("2"));
    delete other;
}

/* A song that goes (numbering set to None, its cues deleted): its trigger
   is held -- kept on the song, never armed, said -- not widened (a song's
   pad that fired all list long was the trap); its hit goes to the list, as
   before. Undone, the trigger is the song's again. A song whose first cue
   (its anchor) is deleted is still that song while its key is there. */
void ControlMap_Test::aSongThatGoesHoldsItsTriggers()
{
    if (!ShowTree::songPlaces())
        QSKIP("song places come in a later build (ShowTree::songPlaces())");
    QList<quint32> cues;
    quint32 prod = ShowTree::invalidId();
    const quint32 listId = songList(&cues, &prod);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    Scene *a = scene("A", 0);
    const ControlMap::Target ta = ControlMap::function(a->id());
    cm->setBinding({ 0, kNote, ta, ControlMap::Toggle, ControlMap::inSong(listId, "2") });
    QCOMPARE(cm->binding(ta)->place.anchor, cues.at(2));        // the song's first cue
    const quint32 hit = st->addHit(ShowTree::HitScope::Section, listId, "Stab", "2");
    QVERIFY(st->setNumbering(prod, ShowTree::Numbering::None));
    QCOMPARE(cm->binding(ta)->place, ControlMap::inSong(listId, "2"));
    QVERIFY(!cm->isArmedOnControl(*cm->binding(ta)));
    QString note = cm->placeNote(ta);
    QVERIFY2(note.contains("in song 2") && note.contains("kept, not used"), qPrintable(note));
    quint32 of = 0;
    QCOMPARE(st->hitScope(hit, &of), ShowTree::HitScope::List);
    QCOMPARE(of, listId);
    QVERIFY(st->undo());
    QCOMPARE(cm->binding(ta)->place, ControlMap::inSong(listId, "2"));
    QVERIFY2(cm->placeNote(ta).isEmpty(), qPrintable(cm->placeNote(ta)));
    QCOMPARE(st->hitScope(hit), ShowTree::HitScope::Section);
    // Its first cue deleted: still song 2 (its key is there), its anchor the next cue.
    QVERIFY(st->removeCue(cues.at(2)));
    QCOMPARE(cm->binding(ta)->place, ControlMap::inSong(listId, "2"));
    QVERIFY(cm->placeNote(ta).isEmpty());
    QCOMPARE(cm->binding(ta)->place.anchor, cues.at(3));
    // Its last cue deleted: gone -- held, never wider.
    QVERIFY(st->removeCue(cues.at(3)));
    QCOMPARE(cm->binding(ta)->place.scope, ControlMap::SectionPlace);
    QVERIFY(!cm->placeNote(ta).isEmpty());
    QCOMPARE(st->hitScope(hit), ShowTree::HitScope::List);
    // A song key a build before songs dropped (Scope="Section" with no key): held, never everywhere.
    const QByteArray old = QString("<ControlMap><Trigger Universe=\"0\" Channel=\"7\" Target=\"Function\" ID=\"%1\" "
                                   "Scope=\"Section\" ScopeOf=\"%2\"/></ControlMap>").arg(a->id()).arg(listId).toUtf8();
    QXmlStreamReader r(old);
    QVERIFY(r.readNextStartElement());
    QVERIFY(cm->loadXML(r));
    QCOMPARE(cm->binding(ta)->place.scope, ControlMap::SectionPlace);
    QVERIFY(!cm->placeNote(ta).isEmpty());
}

/* A song is its anchor, not its number (fourth review): a numbering scheme
   changed holds its triggers (another scheme makes other songs), and the
   scheme back brings them back. */
void ControlMap_Test::aSchemeChangeHoldsASongsTriggers()
{
    if (!ShowTree::songPlaces())
        QSKIP("song places come in a later build (ShowTree::songPlaces())");
    QList<quint32> cues;
    quint32 prod = ShowTree::invalidId();
    const quint32 listId = songList(&cues, &prod);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    Scene *a = scene("A", 0);
    const ControlMap::Target ta = ControlMap::function(a->id());
    cm->setBinding({ 0, kNote, ta, ControlMap::Toggle, ControlMap::inSong(listId, "2") });
    QVERIFY(st->setNumbering(prod, ShowTree::Numbering::Hundreds));
    QVERIFY2(!cm->placeNote(ta).isEmpty(), "a song's trigger took a song of another scheme");
    QVERIFY(!cm->isArmedOnControl(*cm->binding(ta)));
    QVERIFY(st->setNumbering(prod, ShowTree::Numbering::ShowPartIteration));     // an edit, not an Undo
    QCOMPARE(cm->binding(ta)->place, ControlMap::inSong(listId, "2"));
    QVERIFY2(cm->placeNote(ta).isEmpty(), qPrintable(cm->placeNote(ta)));
}

/* The song a trigger is in agrees with where its name and its hits go
   (fourth review, finding 4): a cue put at the top of song 2 is its first
   cue now; that cue alone renumbered to 4 takes the song's name, its hit
   and its trigger to 4, together. */
void ControlMap_Test::aSongsAnchorAgreesWithItsNameAndHits()
{
    if (!ShowTree::songPlaces())
        QSKIP("song places come in a later build (ShowTree::songPlaces())");
    QList<quint32> cues;
    const quint32 listId = songList(&cues);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    ShowTree::Section sec;
    QVERIFY(st->sectionOfCue(cues.at(2), &sec));
    QVERIFY(st->setSectionName(listId, sec, "Everybody Scream"));
    Scene *a = scene("A", 0);
    const ControlMap::Target ta = ControlMap::function(a->id());
    cm->setBinding({ 0, kNote, ta, ControlMap::Toggle, ControlMap::inSong(listId, "2") });
    const quint32 hit = st->addHit(ShowTree::HitScope::Section, listId, "Stab", "2");
    auto renumber = [st](quint32 cueId, const QString &number) {
        ShowTree::Cue c = *st->cue(cueId);
        c.number = number;
        return st->setCue(c);
    };
    const quint32 w = st->addCue(listId, 1, "W");
    QVERIFY(w != ShowTree::invalidId());
    QVERIFY(renumber(w, "2.0.0.5"));                 // the first cue of song 2 now
    QCOMPARE(cm->binding(ta)->place, ControlMap::inSong(listId, "2"));
    QCOMPARE(cm->binding(ta)->place.anchor, w);
    QVERIFY(renumber(w, "4.0.1"));                   // the song's first cue to 4
    QString name4;
    for (const ShowTree::Section &s : st->sections(listId))
        if (s.key == QLatin1String("4"))
            name4 = s.name;
    QCOMPARE(name4, QString("Everybody Scream"));
    QString key;
    QCOMPARE(st->hitScope(hit, nullptr, &key), ShowTree::HitScope::Section);
    QCOMPARE(key, QString("4"));
    QCOMPARE(cm->binding(ta)->place, ControlMap::inSong(listId, "4"));
}

/* Hits live in songs too (Q422 B): a song's hit is armed only while its
   list's live cue is in the song; the narrowest armed hit of a button is the
   song's over the list's, the cue's over the song's; saved as
   Scope="Section" ScopeKey=; a trigger learned on it is offered the song
   and its cues only. */
void ControlMap_Test::aHitInASongIsArmedOnlyInItsCues()
{
    if (!ShowTree::songPlaces())
        QSKIP("song places come in a later build (ShowTree::songPlaces())");
    QList<quint32> cues;
    const quint32 listId = songList(&cues);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    const quint32 onSong = st->addHit(ShowTree::HitScope::Section, listId, "Song stab", "2");
    const quint32 onList = st->addHit(ShowTree::HitScope::List, listId, "List wash");
    const quint32 onCue = st->addHit(ShowTree::HitScope::Cue, cues.at(3), "Cue strobe");
    QVERIFY(onSong != ShowTree::invalidId() && onList != ShowTree::invalidId() && onCue != ShowTree::invalidId());
    // No such song: no hit.
    QCOMPARE(st->addHit(ShowTree::HitScope::Section, listId, "No", "9"), ShowTree::invalidId());
    QCOMPARE(st->hitPlace(onSong), QString("in song 2"));
    QCOMPARE(st->hitsAt(ShowTree::HitScope::Section, listId, "2"), QList<quint32>({ onSong }));
    QVERIFY(st->hitsAt(ShowTree::HitScope::Section, listId, "3").isEmpty());
    QVERIFY(st->hitOverrides(onSong, onList));
    QVERIFY(st->hitOverrides(onCue, onSong));
    QVERIFY(!st->hitOverrides(onList, onSong));
    QCOMPARE(cm->placeOfHit(onSong), ControlMap::inSong(listId, "2"));
    const QList<ControlMap::Place> offered = cm->placeChoices(ControlMap::inCue(cues.at(2)), ControlMap::hit(onSong));
    QVERIFY(offered.contains(ControlMap::inSong(listId, "2")));
    QVERIFY(offered.contains(ControlMap::inCue(cues.at(2))));
    QVERIFY(!offered.contains(ControlMap::inList(listId)));
    QVERIFY(!offered.contains(ControlMap::everywhere()));

    cm->setBinding({ 0, 10, ControlMap::cueList(listId), ControlMap::Toggle });
    m_doc->setMode(Doc::Operate);
    QList<bool> armed;
    QList<quint32> fires;
    const QList<quint32> button = { onList, onSong, onCue };
    for (int i = 0; i < 5; ++i)
    {
        send(10, 127); send(10, 0); tick(2);
        armed << st->isHitArmed(onSong);
        fires << st->armedHit(button);
    }
    QCOMPARE(armed, QList<bool>({ false, false, true, true, false }));
    QCOMPARE(fires, QList<quint32>({ onList, onList, onSong, onCue, onList }));
    m_doc->function(st->cueList(listId)->chaser)->stop(FunctionParent::master());
    tick(3);
    m_doc->setMode(Doc::Design);

    // Saved with its song, read back the same.
    const QByteArray xml = saveShow(m_doc);
    QVERIFY2(xml.contains(QString("Scope=\"Section\" ScopeOf=\"%1\" ScopeKey=\"2\"").arg(listId).toUtf8()),
             xml.constData());
    Doc *other = new Doc(this);
    QVERIFY(loadShow(other, xml));
    QString key;
    quint32 of = 0;
    QCOMPARE(other->showTree()->hitScope(onSong, &of, &key), ShowTree::HitScope::Section);
    QCOMPARE(of, listId);
    QCOMPARE(key, QString("2"));
    delete other;
    // Moved to song 3 (a drag onto its section row), and back with Undo.
    QVERIFY(st->setHitScope({ onSong }, ShowTree::HitScope::Section, listId, nullptr, "3"));
    QCOMPARE(st->hitsAt(ShowTree::HitScope::Section, listId, "3"), QList<quint32>({ onSong }));
    QVERIFY(st->undo());
    QCOMPARE(st->hitsAt(ShowTree::HitScope::Section, listId, "2"), QList<quint32>({ onSong }));
}

/* Q424 A: a job about the show (Flash a group) may have a place; the
   console's jobs stay everywhere. A Flash in song 2 flashes only there. */
void ControlMap_Test::aFlashGroupJobKeepsItsPlace()
{
    QList<quint32> cues;
    const quint32 listId = songList(&cues);
    ControlMap *cm = m_doc->controlMap();
    const quint32 group = m_doc->fixtureGroups().first()->id();
    // Song places off (ShowTree::songPlaces()): its first cue, 2.0.1, as the place.
    const ControlMap::Place song2 = ShowTree::songPlaces() ? ControlMap::inSong(listId, "2")
                                                           : ControlMap::inCue(cues.at(2));
    const ControlMap::Target flash = ControlMap::job(ControlMap::FlashGroupTarget, group);
    cm->setBinding({ 0, kNote, flash, ControlMap::Momentary, song2 });
    QCOMPARE(cm->binding(flash)->place, song2);
    QVERIFY(ControlMap::jobMayHavePlace(ControlMap::FlashGroupTarget));
    QVERIFY(!ControlMap::jobMayHavePlace(ControlMap::BlackoutTarget));
    // A console job: everywhere, whatever it is given; offered nothing else.
    cm->setBinding({ 0, 7, ControlMap::job(ControlMap::BlackoutTarget), ControlMap::Toggle, song2 });
    QCOMPARE(cm->binding(ControlMap::job(ControlMap::BlackoutTarget))->place, ControlMap::everywhere());
    QCOMPARE(cm->placeChoices(ControlMap::inCue(cues.at(2)), ControlMap::job(ControlMap::BlackoutTarget)),
             QList<ControlMap::Place>({ ControlMap::everywhere() }));
    QVERIFY(cm->placeChoices(ControlMap::inCue(cues.at(2)), flash).contains(song2));

    // Saved with its place (a build before this one put it everywhere).
    const QByteArray xml = saveShow(m_doc);
    const QString scopeWord = ShowTree::songPlaces() ? QStringLiteral("Section") : QStringLiteral("Cue");
    QVERIFY2(xml.contains(QString("Target=\"FlashGroup\" ID=\"%1\" Mode=\"Momentary\" Scope=\"%2\"").arg(group).arg(scopeWord).toUtf8())
             || xml.contains(QString("Target=\"FlashGroup\" ID=\"%1\" Scope=\"%2\"").arg(group).arg(scopeWord).toUtf8()),
             xml.constData());
    Doc *other = new Doc(this);
    QVERIFY(loadShow(other, xml));
    QCOMPARE(other->controlMap()->binding(flash)->place, song2);
    delete other;

    // Operate: a press flashes only in its song.
    cm->setBinding({ 0, 10, ControlMap::cueList(listId), ControlMap::Toggle });
    m_doc->setMode(Doc::Operate);
    send(10, 127); send(10, 0); tick(2);            // 1.0.1
    send(kNote, 127); tick();
    QVERIFY2(!cm->isFlashing(group), "a Flash in song 2 flashed in song 1");
    QCOMPARE(cm->lamp(*cm->binding(flash)), ControlMap::LampOff);
    send(kNote, 0); tick();
    send(10, 127); send(10, 0); tick(2);            // 1.0.2
    send(10, 127); send(10, 0); tick(2);            // 2.0.1
    send(kNote, 127); tick();
    QVERIFY(cm->isFlashing(group));
    send(kNote, 0); tick();
    QVERIFY(!cm->isFlashing(group));
    m_doc->function(m_doc->showTree()->cueList(listId)->chaser)->stop(FunctionParent::master());
    tick(3);
    m_doc->setMode(Doc::Design);
}

/* Bench X10 (build 6334): F1 (Sub GO) did nothing and said nothing: the
   run refused (the list was not playing, or the cue had no sub-cues) and
   the key stayed silent. Each refusal is said, with its reason. */
void ControlMap_Test::subGoSaysWhyItDidNothing()
{
    QList<quint32> cues;
    const quint32 listId = cueList(3, &cues);
    ControlMap *cm = m_doc->controlMap();
    const quint32 kSubOne = kNote + 6, kSubTwo = kNote + 7;
    cm->setBinding({ 0, kSubOne, ControlMap::job(ControlMap::SubGoTarget), ControlMap::Toggle });
    QSignalSpy blocked(cm, &ControlMap::blocked);
    m_doc->setMode(Doc::Operate);

    // The list is not playing: said.
    send(kSubOne, 127); send(kSubOne, 0); tick(2);
    QCOMPARE(blocked.count(), 1);
    const QString first = blocked.last().at(0).toString();
    QVERIFY2(first.startsWith("Sub GO: ") && first.contains("isn't playing"), qPrintable(first));
    // Bench R1.3 (build 6432): nothing before "Sub GO:", the run's reason, a full stop.
    QVERIFY2(QRegularExpression("^Sub GO: .+ isn't playing\\.$").match(first).hasMatch(), qPrintable(first));

    // Playing a cue with no sub-cues: said, naming the cue.
    cm->setBinding({ 0, kNote, ControlMap::cueList(listId), ControlMap::Toggle });
    send(kNote, 127); send(kNote, 0); tick(3);
    QCOMPARE(m_doc->showTree()->runningCue(listId), cues.first());
    cm->removeBinding(ControlMap::job(ControlMap::SubGoTarget));
    cm->setBinding({ 0, kSubTwo, ControlMap::job(ControlMap::SubGoTarget), ControlMap::Toggle });
    send(kSubTwo, 127); send(kSubTwo, 0); tick(2);
    QCOMPARE(blocked.count(), 2);
    const QString second = blocked.last().at(0).toString();
    QVERIFY2(second.startsWith("Sub GO: ") && second.contains("no sub-cues"), qPrintable(second));
}

/* Hit @a hitId given a layer (the cue list's All at Full): an empty hit's
   collection ends on its first tick. */
static void litHit(Doc *doc, quint32 hitId)
{
    ShowTreeController *st = doc->showTree();
    ShowTree::Target t;
    for (FixtureGroup *g : doc->fixtureGroups())
        if (g->name() == "All")
            t.groups << g->id();
    for (QLCPalette *p : doc->palettes())
        if (p->name() == "Full")
            st->setLayerLook(hitId, st->addLayer(hitId, t), st->lookForPalette(p->id()));
}

/* Sub GO fires a cue's hits when the cue has no sub-cues (the one control,
   used as the cue needs it): one hit each press as its own trigger would
   (Toggle here), several in turn with wrap, never a hit of another cue, and
   the footer names it. */
void ControlMap_Test::subGoFiresTheCuesHits()
{
    QList<quint32> cues;
    const quint32 listId = cueList(3, &cues);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    const quint32 stab = st->addHit(ShowTree::HitScope::Cue, cues.at(0), "Stab");
    const quint32 one = st->addHit(ShowTree::HitScope::Cue, cues.at(1), "Ooh");
    const quint32 two = st->addHit(ShowTree::HitScope::Cue, cues.at(1), "Aah");
    const quint32 later = st->addHit(ShowTree::HitScope::Cue, cues.at(2), "Later");
    for (quint32 h : { stab, one, two, later })
        litHit(m_doc, h);
    for (quint32 h : { stab, one, two, later })
        QVERIFY(m_doc->function(st->lookFunction(h)) != nullptr);
    auto on = [this, st](quint32 h) { return m_doc->function(st->lookFunction(h))->isRunning(); };
    QCOMPARE(st->subGoText(cues.at(0)), QString("Sub GO: fires hit H1 Stab"));
    QCOMPARE(st->subGoText(cues.at(1)), QString("Sub GO: fires H1 Ooh, H2 Aah in turn"));
    QVERIFY(st->hitSubGoText(stab).startsWith("Sub GO fires this while cue "));

    const quint32 kSub = kNote + 6;
    cm->setBinding({ 0, kNote, ControlMap::cueList(listId), ControlMap::Toggle });
    cm->setBinding({ 0, kSub, ControlMap::job(ControlMap::SubGoTarget), ControlMap::Toggle });
    QSignalSpy fired(cm, &ControlMap::fired);
    m_doc->setMode(Doc::Operate);
    send(kNote, 127); send(kNote, 0); tick(3);
    QCOMPARE(st->runningCue(listId), cues.at(0));

    // One hit: on, then off; the hit of cue 3 is never fired from cue 1.
    send(kSub, 127); send(kSub, 0); tick(2);
    QVERIFY(on(stab));
    QVERIFY(!on(later));
    QCOMPARE(fired.last().at(0).toString(), QString("Sub GO: hit H1 Stab"));
    send(kSub, 127); send(kSub, 0); tick(4);
    QVERIFY(!on(stab));
    QVERIFY(!on(later));

    // Several: each press the next, in tree order, wrapping.
    send(kNote, 127); send(kNote, 0); tick(3);
    QCOMPARE(st->runningCue(listId), cues.at(1));
    send(kSub, 127); send(kSub, 0); tick(2);
    QVERIFY(on(one) && !on(two));
    QCOMPARE(fired.last().at(0).toString(), QString("Sub GO: hit H1 Ooh (1 of 2)"));
    send(kSub, 127); send(kSub, 0); tick(2);
    QVERIFY(on(two));
    QCOMPARE(fired.last().at(0).toString(), QString("Sub GO: hit H2 Aah (2 of 2)"));
    send(kSub, 127); send(kSub, 0); tick(4);
    QCOMPARE(fired.last().at(0).toString(), QString("Sub GO: hit H1 Ooh off (1 of 2)"));
    QVERIFY(!on(one));

    // GO on: the hits Sub GO left on end with their cue.
    send(kNote, 127); send(kNote, 0); tick(6);
    QCOMPARE(st->runningCue(listId), cues.at(2));
    for (int i = 0; i < 20 && on(two); ++i)
        tick(1);
    QVERIFY2(!on(two), "a hit Sub GO left on outlived its cue");
    m_doc->function(st->cueList(listId)->chaser)->stop(FunctionParent::master());
    tick(3);
    m_doc->setMode(Doc::Design);
}

/* The cue's page picks which hits Sub GO takes: the turn skips an
   unticked one (it never fires), and with none ticked Sub GO refuses and
   says why. */
void ControlMap_Test::subGoSkipsHitsNotChosen()
{
    QList<quint32> cues;
    const quint32 listId = cueList(2, &cues);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    const quint32 a = st->addHit(ShowTree::HitScope::Cue, cues.at(0), "Ooh");
    const quint32 b = st->addHit(ShowTree::HitScope::Cue, cues.at(0), "Aah");
    const quint32 c = st->addHit(ShowTree::HitScope::Cue, cues.at(0), "Yeah");
    for (quint32 h : { a, b, c })
        litHit(m_doc, h);
    auto on = [this, st](quint32 h) { return m_doc->function(st->lookFunction(h))->isRunning(); };
    QVERIFY(st->setHitsOnSubGo({ b }, false));
    QCOMPARE(st->subGoText(cues.at(0)), QString("Sub GO: fires H1 Ooh, H3 Yeah in turn"));

    const quint32 kSub = kNote + 6;
    cm->setBinding({ 0, kNote, ControlMap::cueList(listId), ControlMap::Toggle });
    cm->setBinding({ 0, kSub, ControlMap::job(ControlMap::SubGoTarget), ControlMap::Toggle });
    QSignalSpy fired(cm, &ControlMap::fired);
    QSignalSpy blocked(cm, &ControlMap::blocked);
    m_doc->setMode(Doc::Operate);
    send(kNote, 127); send(kNote, 0); tick(3);
    QCOMPARE(st->runningCue(listId), cues.at(0));

    send(kSub, 127); send(kSub, 0); tick(2);
    QCOMPARE(fired.last().at(0).toString(), QString("Sub GO: hit H1 Ooh (1 of 2)"));
    send(kSub, 127); send(kSub, 0); tick(2);
    QCOMPARE(fired.last().at(0).toString(), QString("Sub GO: hit H3 Yeah (2 of 2)"));
    QVERIFY(on(a) && on(c));
    QVERIFY2(!on(b), "Sub GO fired a hit not chosen for it");
    send(kSub, 127); send(kSub, 0); tick(4);
    QCOMPARE(fired.last().at(0).toString(), QString("Sub GO: hit H1 Ooh off (1 of 2)"));
    QVERIFY(!on(b));

    // None chosen: refused, with the reason on the footer.
    QVERIFY(st->setHitsOnSubGo({ a, c }, false));
    const int before = blocked.count();
    send(kSub, 127); send(kSub, 0); tick(2);
    QCOMPARE(blocked.count(), before + 1);
    const QString why = blocked.last().at(0).toString();
    QVERIFY2(why.startsWith("Sub GO: ") && why.contains("no hits chosen for Sub GO"), qPrintable(why));
    QVERIFY(!on(b));
    m_doc->function(st->cueList(listId)->chaser)->stop(FunctionParent::master());
    tick(3);
    m_doc->setMode(Doc::Design);
}

/* Bench R10.1 (build 6432): a hit with no name (the tree shows it as
   "Hit 4") left a blank in every Sub GO line: the cue page's "Sub GO: fires
   hit ", the footer's "Sub GO: hit ". Each says the tree's label instead. */
void ControlMap_Test::subGoNamesAnUnnamedHit()
{
    QList<quint32> cues;
    const quint32 listId = cueList(2, &cues);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    const quint32 hit = st->addHit(ShowTree::HitScope::Cue, cues.at(0), QString());
    litHit(m_doc, hit);
    QVERIFY(st->cue(hit) != nullptr && st->cue(hit)->name.isEmpty());
    const QString label = st->hitName(hit);
    QVERIFY2(QRegularExpression("^H\\d+$").match(label).hasMatch(), qPrintable(label));
    QCOMPARE(st->subGoText(cues.at(0)), QString("Sub GO: fires hit %1").arg(label));

    const quint32 kSub = kNote + 6;
    cm->setBinding({ 0, kNote, ControlMap::cueList(listId), ControlMap::Toggle });
    cm->setBinding({ 0, kSub, ControlMap::job(ControlMap::SubGoTarget), ControlMap::Toggle });
    QSignalSpy fired(cm, &ControlMap::fired);
    m_doc->setMode(Doc::Operate);
    send(kNote, 127); send(kNote, 0); tick(3);
    QCOMPARE(st->runningCue(listId), cues.at(0));
    send(kSub, 127); send(kSub, 0); tick(2);
    QCOMPARE(fired.last().at(0).toString(), QString("Sub GO: hit %1").arg(label));
    send(kSub, 127); send(kSub, 0); tick(4);
    QCOMPARE(fired.last().at(0).toString(), QString("Sub GO: hit %1 off").arg(label));
    m_doc->function(st->cueList(listId)->chaser)->stop(FunctionParent::master());
    tick(3);
    m_doc->setMode(Doc::Design);
}

/* A Flash hit (its trigger held as Momentary) fired by Sub GO plays while
   the Sub GO control is held and lets go on its release. */
void ControlMap_Test::subGoHoldsAFlashHit()
{
    QList<quint32> cues;
    const quint32 listId = cueList(2, &cues);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    const quint32 hit = st->addHit(ShowTree::HitScope::Cue, cues.at(0), "Blinder");
    litHit(m_doc, hit);
    Function *f = m_doc->function(st->lookFunction(hit));
    QVERIFY(f != nullptr);
    const quint32 kSub = kNote + 6;
    cm->setBinding({ 0, kNote, ControlMap::cueList(listId), ControlMap::Toggle });
    cm->setBinding({ 0, kSub, ControlMap::job(ControlMap::SubGoTarget), ControlMap::Toggle });
    cm->setBinding({ 0, kNote + 9, ControlMap::hit(hit), ControlMap::Momentary });
    QVERIFY(m_doc->showControl()->hitIsFlash(hit));
    m_doc->setMode(Doc::Operate);
    send(kNote, 127); send(kNote, 0); tick(3);
    send(kSub, 127); tick(2);
    QVERIFY(f->isRunning());
    tick(3);
    QVERIFY2(f->isRunning(), "a held Flash let go before its release");
    send(kSub, 0);
    QTRY_VERIFY((tick(), !f->isRunning()));
    m_doc->function(st->cueList(listId)->chaser)->stop(FunctionParent::master());
    tick(3);
    m_doc->setMode(Doc::Design);
}

/* Review C1: a Flash hit fired by a Sub GO that never says it is let go
   (⌥⌘↩, the pad, a VC cue list, the web page, OSC) stuck on, and every
   later press said it fired while it did nothing. Only a control that
   sends a release (a board, the Run tab's button) holds it as a Flash;
   from the rest it plays as a Toggle. */
void ControlMap_Test::subGoFlashHitIsAToggleWithoutARelease()
{
    QList<quint32> cues;
    const quint32 listId = cueList(2, &cues);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    ShowControl *sc = m_doc->showControl();
    const quint32 hit = st->addHit(ShowTree::HitScope::Cue, cues.at(0), "Blinder");
    litHit(m_doc, hit);
    Function *f = m_doc->function(st->lookFunction(hit));
    QVERIFY(f != nullptr);
    cm->setBinding({ 0, kNote, ControlMap::cueList(listId), ControlMap::Toggle });
    cm->setBinding({ 0, kNote + 9, ControlMap::hit(hit), ControlMap::Momentary });
    QVERIFY(sc->hitIsFlash(hit));
    QVERIFY(!ShowControl::subGoReleases(ShowControl::RouteKey));
    QVERIFY(ShowControl::subGoReleases(ShowControl::RouteControlMap));
    QVERIFY(ShowControl::subGoReleases(ShowControl::RouteRunTab));
    sc->setGoGuardMs(0);
    m_doc->setMode(Doc::Operate);
    send(kNote, 127); send(kNote, 0); tick(3);
    QCOMPARE(st->runningCue(listId), cues.at(0));

    ShowControl::Request r;
    r.command = ShowControl::SubGo;
    r.chaser = st->cueList(listId)->chaser;
    QSignalSpy handled(sc, &ShowControl::commandHandled);
    for (ShowControl::Route route : { ShowControl::RouteKey, ShowControl::RoutePad, ShowControl::RouteVcCueList,
                                      ShowControl::RouteWeb, ShowControl::RouteOsc })
    {
        QVERIFY(sc->run(r, route));
        tick(2);
        QVERIFY2(f->isRunning(), qPrintable(ShowControl::routeName(route)));
        QCOMPARE(sc->subGoHeldHit(), UINT_MAX);     // nothing waits for a release
        QVERIFY2(sc->run(r, route), qPrintable(ShowControl::routeName(route)));
        tick(4);
        QVERIFY2(!f->isRunning(), qPrintable("the second press did nothing: " + ShowControl::routeName(route)));
        QCOMPARE(handled.last().at(0).toString(), QString("Sub GO: hit H1 Blinder off"));
    }

    // The Run tab's button: a Flash. A second press while it is held says it did nothing.
    QVERIFY(sc->run(r, ShowControl::RouteRunTab));
    tick(2);
    QVERIFY(f->isRunning());
    QCOMPARE(sc->subGoHeldHit(), hit);
    QVERIFY(!sc->run(r, ShowControl::RouteRunTab));
    QVERIFY(!handled.last().at(1).toBool());
    QVERIFY2(handled.last().at(0).toString().contains("already held on"), qPrintable(handled.last().at(0).toString()));
    QVERIFY(!sc->subGoRelease(ShowControl::RouteKey));  // another route's release: not this one's
    QVERIFY(f->isRunning());
    QVERIFY(sc->subGoRelease(ShowControl::RouteRunTab));
    QTRY_VERIFY((tick(), !f->isRunning()));
    m_doc->function(st->cueList(listId)->chaser)->stop(FunctionParent::master());
    tick(3);
    m_doc->setMode(Doc::Design);
}

/* Review C3: two Flash hits held at once by two Sub GO controls (a board's
   key and the Run tab's button): each lets go on its own release (the
   second used to overwrite the first, which then never let go). */
void ControlMap_Test::subGoTwoHeldFlashHitsBothLetGo()
{
    QList<quint32> cues;
    const quint32 listId = cueList(2, &cues);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    const quint32 one = st->addHit(ShowTree::HitScope::Cue, cues.at(0), "Ooh");
    const quint32 two = st->addHit(ShowTree::HitScope::Cue, cues.at(0), "Aah");
    litHit(m_doc, one);
    litHit(m_doc, two);
    Function *f1 = m_doc->function(st->lookFunction(one));
    Function *f2 = m_doc->function(st->lookFunction(two));
    QVERIFY(f1 != nullptr && f2 != nullptr);
    const quint32 kSub = kNote + 6;
    ShowControl *sc = m_doc->showControl();
    cm->setBinding({ 0, kNote, ControlMap::cueList(listId), ControlMap::Toggle });
    cm->setBinding({ 0, kSub, ControlMap::job(ControlMap::SubGoTarget), ControlMap::Toggle });
    cm->setBinding({ 0, kNote + 9, ControlMap::hit(one), ControlMap::Momentary });
    cm->setBinding({ 0, kNote + 10, ControlMap::hit(two), ControlMap::Momentary });
    m_doc->showControl()->setGoGuardMs(0);
    m_doc->setMode(Doc::Operate);
    send(kNote, 127); send(kNote, 0); tick(3);
    send(kSub, 127); tick(2);                       // the board's key: Ooh
    QVERIFY(f1->isRunning());
    ShowControl::Request r;
    r.command = ShowControl::SubGo;
    r.chaser = st->cueList(listId)->chaser;
    QVERIFY(sc->run(r, ShowControl::RouteRunTab));  // the Run tab's button: Aah
    tick(2);
    QVERIFY(f1->isRunning() && f2->isRunning());
    QCOMPARE(sc->subGoHeldCount(), 2);
    send(kSub, 0); tick(4);                         // the board's key let go: Ooh
    QCOMPARE(sc->subGoHeldCount(), 1);
    QTRY_VERIFY((tick(), !f1->isRunning()));
    QVERIFY(f2->isRunning());
    QVERIFY(sc->subGoRelease(ShowControl::RouteRunTab));
    QTRY_VERIFY2((tick(), !f1->isRunning() && !f2->isRunning()), "a held Flash never let go");
    QCOMPARE(m_doc->showControl()->subGoHeldCount(), 0);
    m_doc->function(st->cueList(listId)->chaser)->stop(FunctionParent::master());
    tick(3);
    m_doc->setMode(Doc::Design);
}

/* The 2026-12-19 show-safety read: an ALL OFF from OSC or MSC runs on the
   plugin's thread, and it cleared the held Sub GO hits there while the main
   thread could be adding or letting go of one. It clears them on the main
   thread now; the hits still stop at once. */
void ControlMap_Test::allOffFromAnotherThreadClearsSubGoOnTheMainThread()
{
    QList<quint32> cues;
    const quint32 listId = cueList(2, &cues);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    const quint32 one = st->addHit(ShowTree::HitScope::Cue, cues.at(0), "Ooh");
    litHit(m_doc, one);
    Function *f1 = m_doc->function(st->lookFunction(one));
    QVERIFY(f1 != nullptr);
    const quint32 kSub = kNote + 6;
    ShowControl *sc = m_doc->showControl();
    cm->setBinding({ 0, kNote, ControlMap::cueList(listId), ControlMap::Toggle });
    cm->setBinding({ 0, kSub, ControlMap::job(ControlMap::SubGoTarget), ControlMap::Toggle });
    cm->setBinding({ 0, kNote + 9, ControlMap::hit(one), ControlMap::Momentary });
    sc->setGoGuardMs(0);
    m_doc->setMode(Doc::Operate);
    send(kNote, 127); send(kNote, 0); tick(3);
    send(kSub, 127); tick(2);                       // a board's Sub GO, held: Ooh
    QVERIFY(f1->isRunning());
    QCOMPARE(sc->subGoHeldCount(), 1);

    bool ran = false;
    QThread *osc = QThread::create([sc, &ran]() {
        ShowControl::Request off;
        off.command = ShowControl::AllOff;
        ran = sc->run(off, ShowControl::RouteOsc);
    });
    osc->start();
    QVERIFY(osc->wait(5000));
    delete osc;
    QVERIFY(ran);
    // Not touched on the plugin's thread...
    QCOMPARE(sc->subGoHeldCount(), 1);
    // ...but on the main thread's next turn.
    QCoreApplication::processEvents();
    QCOMPARE(sc->subGoHeldCount(), 0);
    tick(4);
    QVERIFY(!f1->isRunning());
    m_doc->setMode(Doc::Design);
}

/* Review C3: a cue's hits take turns from the first again once GO has left
   the cue and come back to it. */
void ControlMap_Test::subGoTurnsStartOverWhenTheCueComesBack()
{
    QList<quint32> cues;
    const quint32 listId = cueList(2, &cues);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    const quint32 one = st->addHit(ShowTree::HitScope::Cue, cues.at(0), "Ooh");
    const quint32 two = st->addHit(ShowTree::HitScope::Cue, cues.at(0), "Aah");
    litHit(m_doc, one);
    litHit(m_doc, two);
    const quint32 kSub = kNote + 6;
    cm->setBinding({ 0, kNote, ControlMap::cueList(listId), ControlMap::Toggle });
    cm->setBinding({ 0, kSub, ControlMap::job(ControlMap::SubGoTarget), ControlMap::Toggle });
    QSignalSpy fired(cm, &ControlMap::fired);
    ShowControl *sc = m_doc->showControl();
    sc->setGoGuardMs(0);
    m_doc->setMode(Doc::Operate);
    send(kNote, 127); send(kNote, 0); tick(3);
    QCOMPARE(st->runningCue(listId), cues.at(0));
    send(kSub, 127); send(kSub, 0); tick(2);
    QCOMPARE(fired.last().at(0).toString(), QString("Sub GO: hit H1 Ooh (1 of 2)"));

    // GO on, then Back to the cue: Ooh again, not Aah.
    send(kNote, 127); send(kNote, 0); tick(6);
    QCOMPARE(st->runningCue(listId), cues.at(1));
    ShowControl::Request back;
    back.command = ShowControl::Back;
    back.chaser = st->cueList(listId)->chaser;
    QVERIFY(sc->run(back, ShowControl::RouteOther));
    tick(6);
    QCOMPARE(st->runningCue(listId), cues.at(0));
    send(kSub, 127); send(kSub, 0); tick(2);
    QCOMPARE(fired.last().at(0).toString(), QString("Sub GO: hit H1 Ooh (1 of 2)"));
    m_doc->function(st->cueList(listId)->chaser)->stop(FunctionParent::master());
    tick(3);
    m_doc->setMode(Doc::Design);
}

/* Review C2: a Sub GO arriving on another thread (OSC, MSC: a plugin's)
   fired the hit there -- the Show Tree read, a function started and a
   connect() made off the main thread. It is queued to the main thread; its
   outcome is said from there. */
void ControlMap_Test::subGoFromAnotherThreadFiresTheHitOnTheMainThread()
{
    QList<quint32> cues;
    const quint32 listId = cueList(2, &cues);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    ShowControl *sc = m_doc->showControl();
    const quint32 hit = st->addHit(ShowTree::HitScope::Cue, cues.at(0), "Stab");
    litHit(m_doc, hit);
    Function *f = m_doc->function(st->lookFunction(hit));
    QVERIFY(f != nullptr);
    cm->setBinding({ 0, kNote, ControlMap::cueList(listId), ControlMap::Toggle });
    m_doc->setMode(Doc::Operate);
    send(kNote, 127); send(kNote, 0); tick(3);
    QCOMPARE(st->runningCue(listId), cues.at(0));

    QThread *mainThread = QThread::currentThread();
    QThread *saidOn = nullptr;
    QString said;
    connect(sc, &ShowControl::commandHandled, this, [&](const QString &line, bool) {
        saidOn = QThread::currentThread();
        said = line;
    }, Qt::DirectConnection);
    ShowControl::Request r;
    r.command = ShowControl::SubGo;
    r.chaser = st->cueList(listId)->chaser;
    bool ran = false;
    bool runningInThread = true;
    QThread *osc = QThread::create([&]() {
        ran = sc->run(r, ShowControl::RouteOsc);
        runningInThread = f->isRunning();
    });
    osc->start();
    QVERIFY(osc->wait(5000));
    delete osc;
    QVERIFY(ran);
    QVERIFY2(!runningInThread, "the hit was started on the OSC thread");
    tick(1);                                        // the queued Sub GO runs: it starts the hit
    tick(3);                                        // which the timer then plays
    QVERIFY(f->isRunning());
    QVERIFY2(saidOn == mainThread, "the hit's outcome was said off the main thread");
    QCOMPARE(said, QString("Sub GO: hit H1 Stab"));
    disconnect(sc, &ShowControl::commandHandled, this, nullptr);
    m_doc->function(st->cueList(listId)->chaser)->stop(FunctionParent::master());
    tick(3);
    m_doc->setMode(Doc::Design);
}

/* Sub-cues win: a cue with sub-cues steps them, its hit is not fired; a
   cue with neither says so, "and no hits". */
void ControlMap_Test::subGoSubCuesWinOverHits()
{
    QList<quint32> cues;
    const quint32 listId = cueList(4, &cues);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    QString msg;
    QVERIFY2(st->makeSubCues({ cues.at(1) }, cues.at(0), &msg), qPrintable(msg));
    const quint32 hit = st->addHit(ShowTree::HitScope::Cue, cues.at(0), "Not me");
    QCOMPARE(st->subGoText(cues.at(0)), QString("Sub GO: fires its sub-cues"));
    QVERIFY(st->hitSubGoText(hit).isEmpty());
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(listId)->chaser));
    const quint32 kSub = kNote + 6;
    cm->setBinding({ 0, kNote, ControlMap::cueList(listId), ControlMap::Toggle });
    cm->setBinding({ 0, kSub, ControlMap::job(ControlMap::SubGoTarget), ControlMap::Toggle });
    QSignalSpy blocked(cm, &ControlMap::blocked);
    m_doc->setMode(Doc::Operate);
    send(kNote, 127); send(kNote, 0); tick(3);
    QCOMPARE(chaser->currentStepIndex(), 0);
    const int sub = chaser->currentSubCueIndex();
    send(kSub, 127); send(kSub, 0); tick(3);
    QVERIFY(!m_doc->function(st->lookFunction(hit))->isRunning());
    QVERIFY(chaser->currentSubCueIndex() != sub);

    // The next cue has neither: said.
    send(kNote, 127); send(kNote, 0); tick(3);
    QCOMPARE(chaser->currentStepIndex(), 1);
    const int before = blocked.count();
    send(kSub, 127); send(kSub, 0); tick(2);
    QCOMPARE(blocked.count(), before + 1);
    const QString line = blocked.last().at(0).toString();
    QVERIFY2(line.startsWith("Sub GO: ") && line.contains("no sub-cues and no hits"), qPrintable(line));
    // Bench R1.4 / R10.9: word for word.
    QVERIFY2(QRegularExpression("^Sub GO: cue \\S+ has no sub-cues and no hits on Sub GO\\.$").match(line).hasMatch(),
             qPrintable(line));
    chaser->stop(FunctionParent::master());
    tick(3);
    m_doc->setMode(Doc::Design);
}

/* Q423 A: a show list's GO (or Back) is never shadowed. A narrower trigger
   on its control that a file holds (an older build, a hand edit) is kept,
   never armed, and said: the GO GOes in every cue. */
void ControlMap_Test::aListGoIsNeverShadowed()
{
    QList<quint32> cues;
    const quint32 listId = cueList(3, &cues);
    Scene *strobe = scene("Strobe", 0);
    ControlMap *cm = m_doc->controlMap();
    const ControlMap::Target go = ControlMap::cueList(listId);
    cm->setBinding({ 0, kNote, go, ControlMap::Toggle });
    cm->setBinding({ 0, kNote, ControlMap::function(strobe->id()), ControlMap::Toggle, ControlMap::inCue(cues.at(1)) });
    QCOMPARE(cm->bindingsOn(0, kNote).count(), 2);          // nothing deleted
    const ControlMap::Binding sb = *cm->binding(ControlMap::function(strobe->id()));
    const QString why = cm->shadowReason(sb);
    QVERIFY2(why.contains("GO of Act 1 everywhere") && why.contains("pick another control"), qPrintable(why));
    QVERIFY(cm->shadowReason(*cm->binding(go)).isEmpty());
    QCOMPARE(cm->goShadowed().count(), 1);

    // Operate: in cue 2 the pad still GOes; the strobe never fires.
    m_doc->setMode(Doc::Operate);
    send(kNote, 127); send(kNote, 0); tick(2);
    send(kNote, 127); send(kNote, 0); tick(2);
    QCOMPARE(m_doc->showTree()->runningCue(listId), cues.at(1));
    QCOMPARE(cm->bindingOn(0, kNote)->target, go);
    QCOMPARE(cm->lamp(sb), ControlMap::LampOff);
    send(kNote, 127); send(kNote, 0); tick(2);
    QCOMPARE(m_doc->showTree()->runningCue(listId), cues.at(2));
    QVERIFY2(!strobe->isRunning(), "a narrower trigger shadowed the list's GO");
    m_doc->function(m_doc->showTree()->cueList(listId)->chaser)->stop(FunctionParent::master());
    tick(3);
    m_doc->setMode(Doc::Design);

    // The rule itself, as Learn asks it: a place inside the GO's list, or around it.
    ShowTreeController *st = m_doc->showTree();
    quint32 prod = ShowTree::invalidId();
    st->cueList(listId, &prod);
    const quint32 encore = st->addCueList(prod, "Encore");
    const quint32 bows = st->addCue(encore, -1, "Bows");
    const ControlMap::Target scn = ControlMap::function(strobe->id());
    QVERIFY(cm->goShadows(go, ControlMap::everywhere(), scn, ControlMap::inCue(cues.at(1))));
    QVERIFY(cm->goShadows(go, ControlMap::everywhere(), scn, ControlMap::inList(listId)));
    QVERIFY(cm->goShadows(ControlMap::cueListBack(listId), ControlMap::everywhere(), ControlMap::hit(3),
                          ControlMap::inProduction(prod)));
    // Another list's place: it can be live while the GO is (two lists run together), so in its way too.
    QVERIFY(cm->goShadows(go, ControlMap::everywhere(), scn, ControlMap::inCue(bows)));
    QVERIFY(cm->goShadows(go, ControlMap::everywhere(), ControlMap::cueList(encore), ControlMap::inList(encore)));
    // Two places of one list that are never live together share the key: a GO in cue 1, a scene in cue 3.
    QVERIFY(!cm->goShadows(go, ControlMap::inCue(cues.at(0)), scn, ControlMap::inCue(cues.at(2))));
    QVERIFY(cm->goShadows(go, ControlMap::inCue(cues.at(0)), scn, ControlMap::inCue(cues.at(0))));
    // Wider than the GO: the GO has the control where its place is live.
    QVERIFY(!cm->goShadows(go, ControlMap::inList(listId), scn, ControlMap::everywhere()));
    // No GO: places share a control (Q296).
    QVERIFY(!cm->goShadows(scn, ControlMap::everywhere(), ControlMap::function(2), ControlMap::inCue(cues.at(1))));
    // The same place: a GO never steps through with anything.
    QVERIFY(cm->goShadows(go, ControlMap::everywhere(), scn, ControlMap::everywhere()));

    /* Another list's cue on the GO's pad, from a file: kept from the pad. With
       Encore playing its cue, a press is still Act 1's GO (it used to fire
       the Encore stab: the narrower place won while both lists ran). */
    Scene *bowsStab = scene("Bows stab", 1);
    cm->setBinding({ 0, kNote, ControlMap::function(bowsStab->id()), ControlMap::Toggle, ControlMap::inCue(bows) });
    QVERIFY(!cm->shadowReason(*cm->binding(ControlMap::function(bowsStab->id()))).isEmpty());
    QCOMPARE(cm->goShadowed().count(), 2);
    cm->setBinding({ 0, kNote + 4, ControlMap::cue(bows), ControlMap::Toggle });      // jump to Bows
    m_doc->setMode(Doc::Operate);
    send(kNote + 4, 127); send(kNote + 4, 0); tick(3);
    QCOMPARE(st->runningCue(encore), bows);
    QVERIFY(cm->isPlaceLive(ControlMap::inCue(bows)));
    QCOMPARE(cm->bindingOn(0, kNote)->target, go);
    send(kNote, 127); send(kNote, 0); tick(3);
    QVERIFY2(!bowsStab->isRunning(), "Encore's stab took a press from Act 1's GO while Encore ran");
    for (Function *f : m_doc->functions())
        f->stop(FunctionParent::master());
    tick(3);
    m_doc->setMode(Doc::Design);
    // The Works column can't move it under the GO either, wherever it would be in the GO's way.
    const QString moveWhy = cm->placeRefusal(ControlMap::function(bowsStab->id()), ControlMap::inCue(cues.at(2)));
    QVERIFY2(moveWhy.contains("GO of Act 1 everywhere"), qPrintable(moveWhy));
    QVERIFY2(!cm->setPlace(ControlMap::function(bowsStab->id()), ControlMap::inCue(cues.at(2))),
             "the Works column moved a trigger under a list's GO");
    QVERIFY(!cm->setPlace(ControlMap::function(bowsStab->id()), ControlMap::inList(encore)));
    QCOMPARE(cm->binding(ControlMap::function(bowsStab->id()))->place, ControlMap::inCue(bows));

    // Step Through Them with a GO: never -- it replaces, as a plain Learn does.
    const quint32 kOther = kNote + 2;
    Scene *third = scene("Third", 2);
    cm->setBinding({ 0, kOther, ControlMap::cueListBack(listId), ControlMap::Toggle });
    cm->setBinding({ 0, kOther, ControlMap::function(third->id()), ControlMap::Toggle }, true);
    QCOMPARE(cm->bindingsOn(0, kOther).count(), 1);
    QCOMPARE(cm->bindingsOn(0, kOther).first().target, ControlMap::function(third->id()));

    // Sub GO is a GO here: a narrower trigger on its control is kept from it too.
    Scene *subStab = scene("Sub stab", 3);
    cm->setBinding({ 0, kNote + 6, ControlMap::job(ControlMap::SubGoTarget), ControlMap::Toggle });
    cm->setBinding({ 0, kNote + 6, ControlMap::function(subStab->id()), ControlMap::Toggle,
                     ControlMap::inCue(cues.at(1)) });
    const QString subWhy = cm->shadowReason(*cm->binding(ControlMap::function(subStab->id())));
    QVERIFY2(subWhy.contains("Sub GO"), qPrintable(subWhy));
    cm->removeBinding(ControlMap::function(subStab->id()));
    cm->removeBinding(ControlMap::job(ControlMap::SubGoTarget));

    // Saved and read back: both there, the strobe still kept from the control.
    Doc *other = new Doc(this);
    QVERIFY(loadShow(other, saveShow(m_doc)));
    QCOMPARE(other->controlMap()->bindingsOn(0, kNote).count(), 3);
    QCOMPARE(other->controlMap()->goShadowed().count(), 2);
    delete other;

    // A file with a GO and a scene stepping through at one place: the GO keeps it.
    const QByteArray stepping =
        QString("<ControlMap><Trigger Universe=\"0\" Channel=\"9\" Target=\"CueList\" ID=\"%1\"/>"
                "<Trigger Universe=\"0\" Channel=\"9\" Target=\"Function\" ID=\"%2\"/>"
                "<Trigger Universe=\"0\" Channel=\"9\" Target=\"CueList\" ID=\"%3\"/></ControlMap>")
            .arg(listId).arg(strobe->id()).arg(encore).toUtf8();
    QXmlStreamReader r(stepping);
    QVERIFY(r.readNextStartElement());
    QVERIFY(cm->loadXML(r));
    QCOMPARE(cm->bindingsOn(0, 9).count(), 3);
    QVERIFY(!cm->shadowReason(*cm->binding(scn)).isEmpty());
    QVERIFY(cm->shadowReason(*cm->binding(go)).isEmpty());                          // the first GO keeps it
    QVERIFY(!cm->shadowReason(*cm->binding(ControlMap::cueList(encore))).isEmpty());
    QCOMPARE(cm->armedOn(0, 9).count(), 1);
    QCOMPARE(cm->armedOn(0, 9).first().target, go);
}

/* A4: a show trigger on a board's Shift or a key of its stop chord, as a file
   from before the refusal has it: kept, never armed (a press fires nothing,
   its light is dark), said with why. The emergency stop is not touched. */
void ControlMap_Test::aTriggerOnABoardKeyIsKeptAndNeverFires()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    ControlMap *cm = m_doc->controlMap();
    auto patch = [&](const char *file) {
        const QString path = QStringLiteral(QLC_INPUT_PROFILES_DIR "/") + QLatin1String(file);
        QLCInputProfile *loaded = QLCInputProfile::loader(path);
        if (loaded == nullptr)
            return false;
        const QString name = loaded->name();
        if (iom->profile(name) == nullptr)
            iom->addProfile(loaded);
        else
            delete loaded;
        return iom->setInputPatch(0, m_stub->name(), QString(), 0, name);
    };
    Scene *a = scene("A", 0);
    Scene *b = scene("B", 1);
    QVERIFY(patch("Akai-APC40-mkII.qxi"));
    QCOMPARE(cm->boardKeyOf(0, 226), ControlMap::ShiftKey);
    QCOMPARE(cm->boardKeyOf(0, 200), ControlMap::NoBoardKey);
    cm->setBinding({ 0, 226, ControlMap::function(a->id()), ControlMap::Toggle });    // the APC40 mkII's Shift
    cm->setBinding({ 0, 200, ControlMap::function(b->id()), ControlMap::Toggle });
    const ControlMap::Binding onShift = *cm->binding(ControlMap::function(a->id()));
    const QString why = cm->boardKeyReason(onShift);
    QVERIFY2(why.contains("Shift") && why.contains("never fires"), qPrintable(why));
    QVERIFY(cm->boardKeyReason(*cm->binding(ControlMap::function(b->id()))).isEmpty());
    QCOMPARE(cm->boardKeyBlocked().count(), 1);
    m_doc->setMode(Doc::Operate);
    QSignalSpy blocked(cm, &ControlMap::blocked);
    send(226, 127); send(226, 0); tick(2);
    QVERIFY2(!a->isRunning(), "a trigger on the Shift key fired");
    QCOMPARE(cm->lamp(onShift), ControlMap::LampOff);
    QVERIFY(!blocked.isEmpty());
    QVERIFY2(blocked.last().at(0).toString().contains("Shift"), qPrintable(blocked.last().at(0).toString()));
    // Its scene running (started elsewhere): a press of it does nothing at all, not even let go.
    a->start(m_doc->masterTimer(), FunctionParent::master());
    tick(2);
    send(226, 127); send(226, 0); tick(3);
    QVERIFY2(a->isRunning(), "a disarmed trigger on Shift stopped its scene");
    a->stop(FunctionParent::master());
    tick(2);
    send(200, 127); send(200, 0); tick(2);
    QVERIFY(b->isRunning());
    b->stop(FunctionParent::master());
    tick(2);
    m_doc->setMode(Doc::Design);
    // Saved and loaded: kept, still never armed.
    Doc *other = new Doc(this);
    QVERIFY(loadShow(other, saveShow(m_doc)));
    QVERIFY(other->controlMap()->binding(ControlMap::function(a->id())) != nullptr);
    delete other;
    // Two on Shift: the footer names the one the press was for (its cue live), not the first.
    QList<quint32> cues;
    const quint32 listId = cueList(2, &cues);
    Scene *c = scene("C", 2);
    cm->setBinding({ 0, 226, ControlMap::function(c->id()), ControlMap::Toggle, ControlMap::inCue(cues.at(0)) });
    cm->setBinding({ 0, 300, ControlMap::cueList(listId), ControlMap::Toggle });
    m_doc->setMode(Doc::Operate);
    send(300, 127); send(300, 0); tick(2);
    QCOMPARE(m_doc->showTree()->runningCue(listId), cues.at(0));
    send(226, 127); send(226, 0); tick(2);
    QVERIFY2(blocked.last().at(0).toString().contains("Scene: C"), qPrintable(blocked.last().at(0).toString()));
    m_doc->function(m_doc->showTree()->cueList(listId)->chaser)->stop(FunctionParent::master());
    tick(3);
    m_doc->setMode(Doc::Design);

    // The MaizeDMX's stop chord (X10 + X9): a trigger on X9 is kept, never fires.
    cm->removeAll();
    QVERIFY(patch("MaizeDMX-Playback-Controller.qxi"));
    QCOMPARE(cm->boardKeyOf(0, 172), ControlMap::ChordKey);
    QCOMPARE(cm->boardKeyOf(0, 157), ControlMap::ChordKey);
    cm->setBinding({ 0, 172, ControlMap::function(a->id()), ControlMap::Toggle });
    QVERIFY2(cm->boardKeyReason(*cm->binding(ControlMap::function(a->id()))).contains("X10 + X9"),
             qPrintable(cm->boardKeyReason(*cm->binding(ControlMap::function(a->id())))));
    QVERIFY(cm->armedOn(0, 172).isEmpty());
    // X9 pressed alone says why (the chord's wait, then nothing).
    m_doc->setMode(Doc::Operate);
    QSignalSpy blocked9(cm, &ControlMap::blocked);
    send(172, 127); send(172, 0); tick(2);
    QVERIFY(!a->isRunning());
    QVERIFY(!blocked9.isEmpty());
    QVERIFY2(blocked9.last().at(0).toString().contains("stop"), qPrintable(blocked9.last().at(0).toString()));
    m_doc->setMode(Doc::Design);
    // The show's own stop on a chord key is the chord's rule, not this one.
    cm->setBinding({ 0, 157, ControlMap::emergencyStop(), ControlMap::Toggle });
    QVERIFY(cm->boardKeyReason(*cm->binding(ControlMap::emergencyStop())).isEmpty());
}

/* Song 2 merged into song 3 (a renumber), a pair stepping through in song 2
   and a scene in song 3 on the pad: the pair goes to its list as one (it
   split: one to the list, the other everywhere, firing all show). With
   the list taken too it is kept, not used, and said -- never wider. */
void ControlMap_Test::aMergedSongsPairGoesToItsListAsOne()
{
    if (!ShowTree::songPlaces())
        QSKIP("song places come in a later build (ShowTree::songPlaces())");
    QList<quint32> cues;
    const quint32 listId = songList(&cues);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    Scene *a = scene("A", 0);
    Scene *b = scene("B", 1);
    Scene *c = scene("C", 2);
    cm->setBinding({ 0, kNote, ControlMap::function(a->id()), ControlMap::Toggle, ControlMap::inSong(listId, "2") });
    cm->setBinding({ 0, kNote, ControlMap::function(b->id()), ControlMap::Toggle, ControlMap::inSong(listId, "2") },
                   true);
    cm->setBinding({ 0, kNote, ControlMap::function(c->id()), ControlMap::Toggle, ControlMap::inSong(listId, "3") });
    auto merge = [&]() {
        st->beginBatch("Merge songs");
        for (const QPair<int, QString> &n : { qMakePair(2, QString("3.0.0.1")), qMakePair(3, QString("3.0.0.2")) })
        {
            ShowTree::Cue cue = *st->cue(cues.at(n.first));
            cue.number = n.second;
            if (!st->setCue(cue))
                qWarning() << "merge: refused" << n.second;
        }
        st->endBatch(true);
    };
    auto places = [cm]() {
        QStringList out;
        for (const ControlMap::Binding &bd : cm->bindings())
            out << QStringLiteral("%1:%2:%3:%4").arg(bd.target.id).arg(int(bd.place.scope)).arg(bd.place.id)
                       .arg(bd.place.song);
        return out;
    };
    merge();
    QVERIFY(!st->songExists(listId, "2"));
    QCOMPARE(cm->binding(ControlMap::function(a->id()))->place, ControlMap::inList(listId));
    QCOMPARE(cm->binding(ControlMap::function(b->id()))->place, ControlMap::inList(listId));
    QCOMPARE(cm->binding(ControlMap::function(c->id()))->place, ControlMap::inSong(listId, "3"));
    const QStringList merged = places();
    /* A new song 2 (fourth review, a): not the pair's song -- theirs is in
       song 3 now -- so they stay in the list (they came back by its number). */
    const quint32 fresh = st->addCue(listId, 1, "New");
    {
        ShowTree::Cue cue = *st->cue(fresh);
        cue.number = "2.0.1";
        QVERIFY(st->setCue(cue));
    }
    QVERIFY(st->songExists(listId, "2"));
    QCOMPARE(cm->binding(ControlMap::function(a->id()))->place, ControlMap::inList(listId));
    QCOMPARE(cm->binding(ControlMap::function(b->id()))->place, ControlMap::inList(listId));
    QVERIFY(st->undo());        // the new cue's number
    QVERIFY(st->undo());        // the new cue
    QVERIFY(st->undo());        // the merge
    QCOMPARE(cm->binding(ControlMap::function(a->id()))->place, ControlMap::inSong(listId, "2"));
    // The same fix-up again: the same result (no hash order in it).
    merge();
    QCOMPARE(places(), merged);
    QVERIFY(st->undo());
    QCOMPARE(cm->binding(ControlMap::function(a->id()))->place, ControlMap::inSong(listId, "2"));
    QCOMPARE(cm->binding(ControlMap::function(b->id()))->place, ControlMap::inSong(listId, "2"));

    // The list taken too: held -- kept on song 2, never armed, never wider, said.
    Scene *d = scene("D", 3);
    cm->setBinding({ 0, kNote, ControlMap::function(d->id()), ControlMap::Toggle, ControlMap::inList(listId) });
    merge();
    for (Scene *s : { a, b })
    {
        const ControlMap::Binding held = *cm->binding(ControlMap::function(s->id()));
        QCOMPARE(held.place, ControlMap::inSong(listId, "2"));
        QVERIFY(!cm->isArmedOnControl(held));
        const QString note = cm->placeNote(held.target);
        QVERIFY2(note.contains("kept, not used"), qPrintable(note));
    }
    m_doc->setMode(Doc::Operate);
    for (const ControlMap::Binding &on : cm->armedOn(0, kNote))
        QVERIFY(on.target != ControlMap::function(a->id()) && on.target != ControlMap::function(b->id()));
    m_doc->setMode(Doc::Design);
    /* Saved held and reopened (fourth review, b): held still -- and a new
       song 2 there is not theirs either. */
    Doc *other = new Doc(this);
    QVERIFY(loadShow(other, saveShow(m_doc)));
    ControlMap *ocm = other->controlMap();
    QVERIFY(!ocm->placeNote(ControlMap::function(a->id())).isEmpty());
    const quint32 again = other->showTree()->addCue(listId, 1, "New");
    {
        ShowTree::Cue cue = *other->showTree()->cue(again);
        cue.number = "2.0.1";
        QVERIFY(other->showTree()->setCue(cue));
    }
    QVERIFY(other->showTree()->songExists(listId, "2"));
    QVERIFY2(!ocm->placeNote(ControlMap::function(a->id())).isEmpty(), "a held trigger revived in a new song 2");
    QVERIFY(!ocm->isArmedOnControl(*ocm->binding(ControlMap::function(a->id()))));
    delete other;
    // Undone: the song is back, and so are its triggers.
    QVERIFY(st->undo());
    QVERIFY(cm->placeNote(ControlMap::function(a->id())).isEmpty());
    QCOMPARE(cm->binding(ControlMap::function(a->id()))->place, ControlMap::inSong(listId, "2"));
}

/* A GO held by a merge (its list would shadow the scene of the song it went
   into) stays held: it shadows nothing new, and a trigger only it stood in
   front of arms (a held GO is in no one's way). */
void ControlMap_Test::aHeldGoShadowsNothing()
{
    if (!ShowTree::songPlaces())
        QSKIP("song places come in a later build (ShowTree::songPlaces())");
    QList<quint32> cues;
    quint32 prod = ShowTree::invalidId();
    const quint32 listId = songList(&cues, &prod);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    const quint32 encore = st->addCueList(prod, "Encore");
    const quint32 bows = st->addCue(encore, -1, "Bows");
    Scene *s3 = scene("Song 3", 0);
    Scene *x = scene("Bows stab", 1);
    const ControlMap::Target go = ControlMap::cueList(listId);
    cm->setBinding({ 0, kNote, go, ControlMap::Toggle, ControlMap::inSong(listId, "2") });
    cm->setBinding({ 0, kNote, ControlMap::function(s3->id()), ControlMap::Toggle, ControlMap::inSong(listId, "3") });
    cm->setBinding({ 0, kNote, ControlMap::function(x->id()), ControlMap::Toggle, ControlMap::inCue(bows) });
    // Before: the GO in song 2 is in the stab's way (Encore runs beside it), not song 3's.
    QCOMPARE(cm->goShadowed().count(), 1);
    st->beginBatch("Merge songs");
    for (const QPair<int, QString> &n : { qMakePair(2, QString("3.0.0.1")), qMakePair(3, QString("3.0.0.2")) })
    {
        ShowTree::Cue cue = *st->cue(cues.at(n.first));
        cue.number = n.second;
        QVERIFY(st->setCue(cue));
    }
    st->endBatch(true);
    QVERIFY2(cm->binding(go)->place != ControlMap::inList(listId), "the held GO went to its list over song 3's scene");
    QVERIFY(!cm->placeNote(go).isEmpty());
    QVERIFY2(cm->goShadowed().isEmpty(), "a held GO still kept another trigger from the control");
}

/* Design, one list running at cue 2 with cue 1 selected: its GO in cue 1
   and its Back in cue 2 are both live on one control. The running cue's
   has it, whatever the table's order. */
void ControlMap_Test::aRunningCueBeatsASelectedOneInDesign()
{
    QList<quint32> cues;
    const quint32 listId = cueList(3, &cues);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kNote, ControlMap::cueList(listId), ControlMap::Toggle, ControlMap::inCue(cues.at(0)) });
    cm->setBinding({ 0, kNote, ControlMap::cueListBack(listId), ControlMap::Toggle, ControlMap::inCue(cues.at(1)) });
    cm->setBinding({ 0, 11, ControlMap::cue(cues.at(1)), ControlMap::Toggle });
    m_doc->setMode(Doc::Operate);
    send(11, 127); send(11, 0); tick(3);
    QCOMPARE(m_doc->showTree()->runningCue(listId), cues.at(1));
    m_doc->setMode(Doc::Design);
    cm->setSelectedTargets({ ControlMap::cue(cues.at(0)) });
    QVERIFY(cm->isPlaceLive(ControlMap::inCue(cues.at(0))));
    QVERIFY(cm->isPlaceLive(ControlMap::inCue(cues.at(1))));
    QCOMPARE(cm->armedOn(0, kNote).count(), 1);
    QCOMPARE(cm->armedOn(0, kNote).first().target, ControlMap::cueListBack(listId));
    cm->setSelectedTargets({});
    m_doc->function(m_doc->showTree()->cueList(listId)->chaser)->stop(FunctionParent::master());
    tick(3);
}

/* Songs off (ShowTree::songPlaces(), this build): a show a later build
   saved with a trigger and a hit at a song loads them kept -- the trigger
   in the Control Map's kept list, never armed; the hit never armed in its
   song's cues -- and saves both back unchanged. No fix-up touches them. */
void ControlMap_Test::aSongPlaceInAFileIsKeptUnused()
{
    if (ShowTree::songPlaces())
        QSKIP("song places are on in this build");
    QList<quint32> cues;
    const quint32 listId = songList(&cues);
    ShowTreeController *st = m_doc->showTree();
    Scene *a = scene("A", 0);
    // Not offered: a song hit can't be made here.
    QCOMPARE(st->addHit(ShowTree::HitScope::Section, listId, "No", "2"), ShowTree::invalidId());
    const quint32 hit = st->addHit(ShowTree::HitScope::List, listId, "Stab");
    QVERIFY(hit != ShowTree::invalidId());
    QVERIFY(!m_doc->controlMap()->placeChoices(ControlMap::inCue(cues.at(2))).contains(ControlMap::inSong(listId, "2")));
    // A file a later build wrote: the hit in song 2, a trigger in song 2.
    QByteArray xml = saveShow(m_doc);
    const QByteArray listHit = QString("Scope=\"List\" ScopeOf=\"%1\"").arg(listId).toUtf8();
    const QByteArray songHit = QString("Scope=\"Section\" ScopeOf=\"%1\" ScopeKey=\"2\"").arg(listId).toUtf8();
    QVERIFY2(xml.contains(listHit), xml.constData());
    xml.replace(listHit, songHit);
    const QByteArray trigger = QString("<Trigger Universe=\"0\" Channel=\"%1\" Target=\"Function\" ID=\"%2\" "
                                       "Scope=\"Section\" ScopeOf=\"%3\" ScopeKey=\"2\" ScopeAnchor=\"%4\" "
                                       "ScopeScheme=\"%5\"/>")
                                   .arg(kNote).arg(a->id()).arg(listId).arg(cues.at(2))
                                   .arg(ShowTree::numberingToString(ShowTree::Numbering::ShowPartIteration)).toUtf8();
    if (xml.contains("<ControlMap"))
        xml.replace("</ControlMap>", trigger + "</ControlMap>");
    else
        xml.replace("</Engine>", "<ControlMap>" + trigger + "</ControlMap></Engine>");
    Doc *other = new Doc(this);
    QVERIFY(loadShow(other, xml));
    ControlMap *cm = other->controlMap();
    ShowTreeController *ost = other->showTree();
    QVERIFY(cm->binding(ControlMap::function(a->id())) == nullptr);
    QCOMPARE(cm->keptTriggers().count(), 1);
    QVERIFY2(cm->keptTriggers().first().why.contains("later build"), qPrintable(cm->keptTriggers().first().why));
    QString key;
    QCOMPARE(ost->hitScope(hit, nullptr, &key), ShowTree::HitScope::Section);
    QCOMPARE(key, QString("2"));
    // Never armed, even with its song on stage.
    other->setMode(Doc::Operate);
    Chaser *ch = qobject_cast<Chaser *>(other->function(ost->cueList(listId)->chaser));
    QVERIFY(ch != nullptr);
    ch->start(other->masterTimer(), FunctionParent::master());
    for (int i = 0; i < 3 && ost->runningCue(listId) != cues.at(2); ++i)
    {
        ChaserAction next;
        next.m_action = ChaserNextStep;
        ch->setAction(next);
        for (int t = 0; t < 3; ++t)
            other->masterTimer()->timerTick();
        QCoreApplication::processEvents();
    }
    QVERIFY(!ost->isHitArmed(hit));
    ch->stop(FunctionParent::master());
    for (int t = 0; t < 3; ++t)
        other->masterTimer()->timerTick();
    other->setMode(Doc::Design);
    // An edit of the tree: neither is touched.
    ShowTree::Cue c = *ost->cue(cues.at(4));
    c.number = "4.0.1";
    QVERIFY(ost->setCue(c));
    QCOMPARE(ost->hitScope(hit, nullptr, &key), ShowTree::HitScope::Section);
    // Saved back unchanged.
    const QByteArray again = saveShow(other);
    QVERIFY2(again.contains(trigger), again.constData());
    QVERIFY2(again.contains(songHit), again.constData());
    delete other;
}

/* Songs on (Part B): a show saved with a trigger and a hit at a song, a
   pad RT hit at that song and a spotter-status job loads every one live --
   nothing kept (each attribute saved is one the load reads: A1's rule parks
   a trigger with one it doesn't) -- and saves back the same. */
void ControlMap_Test::aSongPlaceInAFileLoadsLive()
{
    if (!ShowTree::songPlaces())
        QSKIP("song places are off in this build (ShowTree::songPlaces())");
    QList<quint32> cues;
    const quint32 listId = songList(&cues);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    Scene *a = scene("A", 0);
    const quint32 hit = st->addHit(ShowTree::HitScope::Section, listId, "Stab", "2");
    QVERIFY2(hit != ShowTree::invalidId(), "no song hit made: song places are off");
    const quint32 spotter = m_doc->outputRuleKeeper()->addSpotter(QStringLiteral("SL pyro"));
    QVERIFY(spotter != OutputRuleKeeper::kNoSpotter);
    const ControlMap::Place song2 = ControlMap::inSong(listId, "2");
    cm->setBinding({ 0, kNote, ControlMap::function(a->id()), ControlMap::Toggle, song2 });
    cm->setBinding({ ControlMap::PadUniverse, ControlMap::PadRtChannel, ControlMap::hit(hit), ControlMap::Toggle, song2 });
    cm->setBinding({ 0, 7, ControlMap::spotterStatus(spotter), ControlMap::StartOnly });
    const QList<ControlMap::Binding> before = cm->bindings();
    QCOMPARE(before.count(), 3);
    const QByteArray xml = saveShow(m_doc);
    QVERIFY2(xml.contains("Scope=\"Section\"") && xml.contains("ScopeAnchor=") && xml.contains("ScopeScheme="),
             xml.constData());

    Doc *other = new Doc(this);
    QVERIFY(loadShow(other, xml));
    ControlMap *ocm = other->controlMap();
    QVERIFY2(ocm->keptTriggers().isEmpty(),
             qPrintable(ocm->keptTriggers().isEmpty() ? QString() : ocm->keptTriggers().first().why));
    QCOMPARE(ocm->bindings(), before);
    QVERIFY(ocm->placeNote(ControlMap::function(a->id())).isEmpty());
    QVERIFY(ocm->hasPadRtBindings());
    QString key;
    QCOMPARE(other->showTree()->hitScope(hit, nullptr, &key), ShowTree::HitScope::Section);
    QCOMPARE(key, QString("2"));
    // Live in its song only: Design, a cue of song 2 selected.
    ocm->setSelectedTargets({ ControlMap::cue(cues.at(3)) });
    QVERIFY(ocm->isPlaceLive(song2));
    QVERIFY(ocm->isArmedOnControl(*ocm->binding(ControlMap::function(a->id()))));
    ocm->setSelectedTargets({ ControlMap::cue(cues.at(0)) });
    QVERIFY(!ocm->isArmedOnControl(*ocm->binding(ControlMap::function(a->id()))));
    ocm->setSelectedTargets({});
    // Operate: the pad's RT fires the song hit in song 2's cues, not in song 3's.
    other->setMode(Doc::Operate);
    Chaser *ch = qobject_cast<Chaser *>(other->function(other->showTree()->cueList(listId)->chaser));
    QVERIFY(ch != nullptr);
    ch->start(other->masterTimer(), FunctionParent::master());
    auto next = [&]() {
        ChaserAction go;
        go.m_action = ChaserNextStep;
        ch->setAction(go);
        for (int t = 0; t < 3; ++t)
            other->masterTimer()->timerTick();
        QCoreApplication::processEvents();
    };
    for (int i = 0; i < 4 && other->showTree()->runningCue(listId) != cues.at(2); ++i)
        next();
    QCOMPARE(other->showTree()->runningCue(listId), cues.at(2));
    QCOMPARE(ocm->padRtHits(), QList<quint32>({ hit }));
    next();
    next();
    QCOMPARE(other->showTree()->runningCue(listId), cues.at(4));
    QVERIFY(ocm->padRtHits().isEmpty());
    ch->stop(FunctionParent::master());
    for (int t = 0; t < 3; ++t)
        other->masterTimer()->timerTick();
    other->setMode(Doc::Design);
    // Its Control Map saved back the same.
    auto mapOf = [](const QByteArray &x) {
        const int from = x.indexOf("<ControlMap");
        const int to = x.indexOf("</ControlMap>");
        return from < 0 || to < from ? QByteArray() : x.mid(from, to - from);
    };
    QVERIFY(!mapOf(xml).isEmpty());
    QCOMPARE(mapOf(saveShow(other)), mapOf(xml));
    delete other;
}

/* Songs off (ShowTree::songPlaces(), this build): a file's song hit, pasted,
   duplicated or copied with its production, becomes a hit of its cue list
   -- no new song place -- and the count is there to say so once. Moving a
   hit to a song is refused with a reason. The original stays as it came. */
void ControlMap_Test::aCopiedSongHitIsAListHit()
{
    if (ShowTree::songPlaces())
        QSKIP("song places are on in this build");
    QList<quint32> cues;
    quint32 prod = ShowTree::invalidId();
    const quint32 listId = songList(&cues, &prod);
    ShowTreeController *st = m_doc->showTree();
    const quint32 hit = st->addHit(ShowTree::HitScope::List, listId, "Stab");
    QVERIFY(hit != ShowTree::invalidId());
    // As a later build's file has it: in song 2.
    ShowTree::Cue c = *st->cue(hit);
    c.scope = ShowTree::HitScope::Section;
    c.scopeKey = "2";
    QVERIFY(st->setCue(c));
    QString key;
    QCOMPARE(st->hitScope(hit, nullptr, &key), ShowTree::HitScope::Section);
    auto isListHit = [st](quint32 id, quint32 list) {
        quint32 at = ShowTree::invalidId();
        QString k;
        return st->hitScope(id, &at, &k) == ShowTree::HitScope::List && at == list && k.isEmpty();
    };

    // Pasted after itself: a hit of the list, counted once.
    int songHits = -1;
    const QList<quint32> pasted = st->pasteCues({ hit }, hit, &songHits);
    QCOMPARE(pasted.count(), 1);
    QCOMPARE(songHits, 1);
    QVERIFY(isListHit(pasted.first(), listId));
    const QString note = ShowTreeController::songHitsAsListNote(songHits);
    QVERIFY2(note.contains("later build") && note.contains("cue list"), qPrintable(note));
    QCOMPARE(st->hitScope(hit, nullptr, &key), ShowTree::HitScope::Section);
    QCOMPARE(key, QString("2"));
    // Duplicated: the same.
    bool songHit = false;
    const quint32 dup = st->duplicateCue(hit, &songHit);
    QVERIFY(songHit);
    QVERIFY(isListHit(dup, listId));
    // A list hit pasted: nothing to say.
    songHits = -1;
    QCOMPARE(st->pasteCues({ dup }, dup, &songHits).count(), 1);
    QCOMPARE(songHits, 0);
    QVERIFY(ShowTreeController::songHitsAsListNote(songHits).isEmpty());
    // Its production duplicated (Paste / Duplicate Production): no song hit in the copy.
    songHits = -1;
    const quint32 copy = st->pasteProduction(prod, &songHits);
    QVERIFY(copy != ShowTree::invalidId());
    QCOMPARE(songHits, 1);
    int hits = 0;
    for (const ShowTree::CueList &l : st->production(copy)->lists)
        for (const ShowTree::Cue &h : l.cues)
            if (l.looks)
            {
                ++hits;
                QVERIFY2(h.scope != ShowTree::HitScope::Section, qPrintable(h.name));
                QVERIFY(h.scopeKey.isEmpty());
            }
    QCOMPARE(hits, 4);
    // Moved to a song: refused, and why.
    QString why;
    QVERIFY(!st->setHitScope({ dup }, ShowTree::HitScope::Section, listId, &why, "2"));
    QVERIFY2(why.contains("later build"), qPrintable(why));
    QVERIFY(isListHit(dup, listId));
}

/* Fifth review (1): a hit's trigger at a song follows its hit when the hit
   moves to another song or to a cue of another song; the hit moved to its
   production (around the song it was learned in), the trigger is back
   there, inside the hit's place -- the rule a cue's trigger has. */
void ControlMap_Test::aHitsTriggerFollowsItsHitAcrossSongs()
{
    if (!ShowTree::songPlaces())
        QSKIP("song places are off in this build (ShowTree::songPlaces())");
    QList<quint32> cues;
    quint32 prod = ShowTree::invalidId();
    const quint32 listId = songList(&cues, &prod);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    const quint32 h = st->addHit(ShowTree::HitScope::Section, listId, "Stab", "2");
    QVERIFY(h != ShowTree::invalidId());
    const ControlMap::Target t = ControlMap::hit(h);
    cm->setBinding({ 0, kNote, t, ControlMap::Toggle, ControlMap::inSong(listId, "2") });
    QVERIFY(st->setHitScope({ h }, ShowTree::HitScope::Section, listId, nullptr, "3"));
    QCOMPARE(cm->binding(t)->place, ControlMap::inSong(listId, "3"));
    /* The hit to its production, around song 2: the trigger goes back where
       it was learned (inside the hit's place again), as at a cue. */
    QVERIFY(st->setHitScope({ h }, ShowTree::HitScope::Production, prod));
    QCOMPARE(cm->binding(t)->place, ControlMap::inSong(listId, "2"));
    QVERIFY(st->setHitScope({ h }, ShowTree::HitScope::Cue, cues.at(0)));
    QCOMPARE(cm->binding(t)->place, ControlMap::inCue(cues.at(0)));
    QVERIFY(st->undo());
    QCOMPARE(cm->binding(t)->place, ControlMap::inSong(listId, "2"));
}

/* Fifth review (2): an Undo of a tree step puts back only the triggers its
   fix-up moved, and only while each is where the step left it: a trigger
   changed by hand since keeps the place it was given. */
void ControlMap_Test::anUndoPutsBackOnlyWhatItsStepMoved()
{
    if (!ShowTree::songPlaces())
        QSKIP("song places are off in this build (ShowTree::songPlaces())");
    QList<quint32> cues;
    quint32 prod = ShowTree::invalidId();
    const quint32 listId = songList(&cues, &prod);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    Scene *a = scene("A", 0);
    Scene *c = scene("C", 1);
    const ControlMap::Target ta = ControlMap::function(a->id());
    const ControlMap::Target tc = ControlMap::function(c->id());
    cm->setBinding({ 0, kNote, ta, ControlMap::Toggle, ControlMap::inSong(listId, "2") });
    cm->setBinding({ 0, 7, tc, ControlMap::Toggle, ControlMap::inList(listId) });
    auto toFour = [&]() {
        st->beginBatch("Renumber song");
        for (const QPair<int, QString> &n : { qMakePair(2, QString("4.0.1")), qMakePair(3, QString("4.0.2")) })
        {
            ShowTree::Cue cue = *st->cue(cues.at(n.first));
            cue.number = n.second;
            if (!st->setCue(cue))
                qWarning() << "renumber refused" << n.second;
        }
        st->endBatch(true);
    };
    toFour();
    QCOMPARE(cm->binding(ta)->place, ControlMap::inSong(listId, "4"));
    QVERIFY(cm->setPlace(tc, ControlMap::inProduction(prod)));      // by hand, after the step
    QVERIFY(st->undo());
    QCOMPARE(cm->binding(ta)->place, ControlMap::inSong(listId, "2"));
    QCOMPARE(cm->binding(tc)->place, ControlMap::inProduction(prod));  // the step never moved it
    toFour();
    QCOMPARE(cm->binding(ta)->place, ControlMap::inSong(listId, "4"));
    QVERIFY(cm->setPlace(ta, ControlMap::inList(listId)));          // moved by hand since
    QVERIFY(st->undo());
    QCOMPARE(cm->binding(ta)->place, ControlMap::inList(listId));
}

/* Fifth review (3): a song's cues all deleted while another song takes its
   number in the same step: its trigger is held -- a song is found again
   only by a cue that was in it, never by its number. */
void ControlMap_Test::aSongIsFoundOnlyByItsOwnCues()
{
    if (!ShowTree::songPlaces())
        QSKIP("song places are off in this build (ShowTree::songPlaces())");
    QList<quint32> cues;
    const quint32 listId = songList(&cues);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    Scene *a = scene("A", 0);
    Scene *c = scene("C", 1);
    const ControlMap::Target ta = ControlMap::function(a->id());
    const ControlMap::Target tc = ControlMap::function(c->id());
    cm->setBinding({ 0, kNote, ta, ControlMap::Toggle, ControlMap::inSong(listId, "2") });
    cm->setBinding({ 0, 7, tc, ControlMap::Toggle, ControlMap::inSong(listId, "3") });
    st->beginBatch("Cut song 2");
    QVERIFY(st->removeCue(cues.at(2)));
    QVERIFY(st->removeCue(cues.at(3)));
    {
        ShowTree::Cue cue = *st->cue(cues.at(4));
        cue.number = "2.0.1";
        QVERIFY(st->setCue(cue));
    }
    st->endBatch(true);
    QVERIFY(st->songExists(listId, "2"));
    QVERIFY2(!cm->placeNote(ta).isEmpty(), "a gone song's trigger took the song now numbered 2");
    QVERIFY(!cm->isArmedOnControl(*cm->binding(ta)));
    QCOMPARE(cm->binding(tc)->place, ControlMap::inSong(listId, "2"));   // song 3, renumbered, with its trigger
}

/* Fifth review (4): two held triggers whose songs come back as one song on
   one control: the first in the table has it, the other stays held -- never
   two at one place. */
void ControlMap_Test::twoHeldTriggersReviveFirstOnly()
{
    if (!ShowTree::songPlaces())
        QSKIP("song places are off in this build (ShowTree::songPlaces())");
    QList<quint32> cues;
    quint32 prod = ShowTree::invalidId();
    const quint32 listId = songList(&cues, &prod);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    Scene *a = scene("A", 0);
    Scene *b = scene("B", 1);
    const ControlMap::Target ta = ControlMap::function(a->id());
    const ControlMap::Target tb = ControlMap::function(b->id());
    cm->setBinding({ 0, kNote, ta, ControlMap::Toggle, ControlMap::inSong(listId, "2") });
    cm->setBinding({ 0, kNote, tb, ControlMap::Toggle, ControlMap::inSong(listId, "3") });
    QVERIFY(st->setNumbering(prod, ShowTree::Numbering::None));
    QVERIFY(!cm->placeNote(ta).isEmpty() && !cm->placeNote(tb).isEmpty());
    for (const QPair<int, QString> &n : { qMakePair(2, QString("3.0.0.1")), qMakePair(3, QString("3.0.0.2")) })
    {
        ShowTree::Cue cue = *st->cue(cues.at(n.first));
        cue.number = n.second;
        QVERIFY(st->setCue(cue));
    }
    QVERIFY(st->setNumbering(prod, ShowTree::Numbering::ShowPartIteration));
    QCOMPARE(cm->binding(ta)->place, ControlMap::inSong(listId, "3"));
    QVERIFY(cm->placeNote(ta).isEmpty());
    QVERIFY2(!cm->placeNote(tb).isEmpty(), "two held triggers came back to one place");
    QCOMPARE(cm->armedOn(0, kNote).count() <= 1, true);
}

/* Review of a921a2ce5 (1): a hit's trigger held because its hit moved to a
   song that already has a trigger on its control stays held -- edit after
   edit, saying its hit moved -- and follows the hit once that place is
   free. (It flipped: revived in its old song with no hit there, then held
   again, every edit.) */
void ControlMap_Test::aHeldHitTriggerWaitsForItsHitsPlace()
{
    if (!ShowTree::songPlaces())
        QSKIP("song places are off in this build (ShowTree::songPlaces())");
    QList<quint32> cues;
    const quint32 listId = songList(&cues);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    const quint32 h = st->addHit(ShowTree::HitScope::Section, listId, "Stab", "2");
    Scene *s3 = scene("Song 3", 0);
    const ControlMap::Target t = ControlMap::hit(h);
    cm->setBinding({ 0, kNote, t, ControlMap::Toggle, ControlMap::inSong(listId, "2") });
    cm->setBinding({ 0, kNote, ControlMap::function(s3->id()), ControlMap::Toggle, ControlMap::inSong(listId, "3") });
    QVERIFY(st->setHitScope({ h }, ShowTree::HitScope::Section, listId, nullptr, "3"));
    QString note = cm->placeNote(t);
    QVERIFY2(note.contains("its hit is in song 3"), qPrintable(note));
    const ControlMap::Place heldAt = cm->binding(t)->place;
    auto touch = [&](const QString &name) {
        ShowTree::Cue c = *st->cue(cues.at(0));
        c.name = name;
        return st->setCue(c);
    };
    for (const QString &name : { QStringLiteral("One"), QStringLiteral("Two"), QStringLiteral("Three") })
    {
        QVERIFY(touch(name));
        QVERIFY2(!cm->placeNote(t).isEmpty(), qPrintable("revived with no hit there after " + name));
        QCOMPARE(cm->binding(t)->place, heldAt);
        QVERIFY(!cm->isArmedOnControl(*cm->binding(t)));
    }
    // The place free: it follows its hit at the next edit.
    QVERIFY(cm->removeBinding(ControlMap::function(s3->id())));
    QVERIFY(touch("Four"));
    QCOMPARE(cm->binding(t)->place, ControlMap::inSong(listId, "3"));
    QVERIFY(cm->placeNote(t).isEmpty() || cm->placeNote(t).contains("where the hit is"));
}

/* Review of a921a2ce5 (2): a held trigger whose key is a live trigger's
   (its song went; a new song took the number) is never let through to that
   place when its anchor comes back heading the same song. */
void ControlMap_Test::aHeldTriggerNeverJoinsALiveOneByNumber()
{
    if (!ShowTree::songPlaces())
        QSKIP("song places are off in this build (ShowTree::songPlaces())");
    QList<quint32> cues;
    const quint32 listId = songList(&cues);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    Scene *hs = scene("H", 0);
    Scene *cs = scene("C", 1);
    Scene *ds = scene("D", 2);
    Scene *ls = scene("L", 3);
    const ControlMap::Target th = ControlMap::function(hs->id());
    cm->setBinding({ 0, kNote, th, ControlMap::Toggle, ControlMap::inSong(listId, "2") });
    cm->setBinding({ 0, kNote, ControlMap::function(cs->id()), ControlMap::Toggle, ControlMap::inSong(listId, "3") });
    cm->setBinding({ 0, kNote, ControlMap::function(ds->id()), ControlMap::Toggle, ControlMap::inList(listId) });
    auto renumber = [st](quint32 cueId, const QString &number) {
        ShowTree::Cue c = *st->cue(cueId);
        c.number = number;
        return st->setCue(c);
    };
    // Song 2 merged into song 3, the list taken too: H held, its key "2".
    st->beginBatch("Merge songs");
    QVERIFY(renumber(cues.at(2), "3.0.0.1"));
    QVERIFY(renumber(cues.at(3), "3.0.0.2"));
    st->endBatch(true);
    QVERIFY(!cm->placeNote(th).isEmpty());
    // A new song 2, and a live trigger in it on the same control (beside the held one).
    const quint32 z = st->addCue(listId, 1, "Z");
    QVERIFY(renumber(z, "2.0.1"));
    cm->setBinding({ 0, kNote, ControlMap::function(ls->id()), ControlMap::Toggle, ControlMap::inSong(listId, "2") },
                   true);
    QVERIFY(cm->binding(th) != nullptr);
    // H's anchor brought back to head song 2: H stays held, not beside L.
    QVERIFY(renumber(cues.at(2), "2.0.0.1"));
    QVERIFY2(!cm->placeNote(th).isEmpty(), "a held trigger came back beside a live one by its number");
    int live = 0;
    for (const ControlMap::Binding &b : cm->bindingsOn(0, kNote))
        if (b.place == ControlMap::inSong(listId, "2") && cm->placeNote(b.target).isEmpty())
            ++live;
    QCOMPARE(live, 1);
}

/* Review of a921a2ce5 (4): a Redo, like an Undo, leaves alone a trigger
   changed by hand since: only one still where the Undo left it is moved. */
void ControlMap_Test::aRedoLeavesAHandEditedTriggerAlone()
{
    if (!ShowTree::songPlaces())
        QSKIP("song places are off in this build (ShowTree::songPlaces())");
    QList<quint32> cues;
    const quint32 listId = songList(&cues);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    Scene *a = scene("A", 0);
    const ControlMap::Target ta = ControlMap::function(a->id());
    cm->setBinding({ 0, kNote, ta, ControlMap::Toggle, ControlMap::inSong(listId, "2") });
    st->beginBatch("Renumber song");
    for (const QPair<int, QString> &n : { qMakePair(2, QString("4.0.1")), qMakePair(3, QString("4.0.2")) })
    {
        ShowTree::Cue c = *st->cue(cues.at(n.first));
        c.number = n.second;
        QVERIFY(st->setCue(c));
    }
    st->endBatch(true);
    QCOMPARE(cm->binding(ta)->place, ControlMap::inSong(listId, "4"));
    QVERIFY(st->undo());
    QCOMPARE(cm->binding(ta)->place, ControlMap::inSong(listId, "2"));
    QVERIFY(cm->setPlace(ta, ControlMap::inList(listId)));          // by hand, after the Undo
    QVERIFY(st->redo());
    QCOMPARE(cm->binding(ta)->place, ControlMap::inList(listId));
    // Not changed by hand: the Redo moves it.
    QVERIFY(st->undo());
    QVERIFY(cm->setPlace(ta, ControlMap::inSong(listId, "2")));
    st->beginBatch("Renumber song");
    for (const QPair<int, QString> &n : { qMakePair(2, QString("4.0.1")), qMakePair(3, QString("4.0.2")) })
    {
        ShowTree::Cue c = *st->cue(cues.at(n.first));
        c.number = n.second;
        QVERIFY(st->setCue(c));
    }
    st->endBatch(true);
    QVERIFY(st->undo());
    QVERIFY(st->redo());
    QCOMPARE(cm->binding(ta)->place, ControlMap::inSong(listId, "4"));
}

/* A pair stepping through in song 2 (chosen) moves to song 4 as a pair when
   the song is renumbered: each used to see the other in the way, and both
   were left behind. */
void ControlMap_Test::aSongsSteppingPairMovesTogether()
{
    if (!ShowTree::songPlaces())
        QSKIP("song places come in a later build (ShowTree::songPlaces())");
    QList<quint32> cues;
    const quint32 listId = songList(&cues);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    Scene *a = scene("A", 0);
    Scene *b = scene("B", 1);
    cm->setBinding({ 0, kNote, ControlMap::function(a->id()), ControlMap::Toggle, ControlMap::inSong(listId, "2") });
    cm->setBinding({ 0, kNote, ControlMap::function(b->id()), ControlMap::Toggle, ControlMap::inSong(listId, "2") },
                   true);
    QCOMPARE(cm->bindingsOn(0, kNote).count(), 2);
    st->beginBatch("Renumber song");
    for (const QPair<int, QString> &n : { qMakePair(2, QString("4.0.1")), qMakePair(3, QString("4.0.2")) })
    {
        ShowTree::Cue c = *st->cue(cues.at(n.first));
        c.number = n.second;
        QVERIFY(st->setCue(c));
    }
    st->endBatch(true);
    QCOMPARE(cm->binding(ControlMap::function(a->id()))->place, ControlMap::inSong(listId, "4"));
    QCOMPARE(cm->binding(ControlMap::function(b->id()))->place, ControlMap::inSong(listId, "4"));
    QVERIFY(cm->placeNotes().isEmpty());
}

/* Two songs swapped (renumbered in one step, e.g. a batch) on one control:
   their triggers swap with them, as a set -- each one's new place was the
   other's old one. (Moved one by one, each was "taken" by the other.) */
void ControlMap_Test::swappedSongsSwapTheirTriggers()
{
    if (!ShowTree::songPlaces())
        QSKIP("song places come in a later build (ShowTree::songPlaces())");
    QList<quint32> cues;
    const quint32 listId = songList(&cues);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    Scene *two = scene("Song 2's", 0);
    Scene *three = scene("Song 3's", 1);
    cm->setBinding({ 0, kNote, ControlMap::function(two->id()), ControlMap::Toggle, ControlMap::inSong(listId, "2") });
    cm->setBinding({ 0, kNote, ControlMap::function(three->id()), ControlMap::Toggle, ControlMap::inSong(listId, "3") });
    auto renumber = [st](quint32 cueId, const QString &number) {
        ShowTree::Cue c = *st->cue(cueId);
        c.number = number;
        return st->setCue(c);
    };
    st->beginBatch("Swap songs");
    QVERIFY(renumber(cues.at(2), "9.0.1"));
    QVERIFY(renumber(cues.at(3), "9.0.2"));
    QVERIFY(renumber(cues.at(4), "2.0.1"));
    QVERIFY(renumber(cues.at(2), "3.0.1"));
    QVERIFY(renumber(cues.at(3), "3.0.2"));
    st->endBatch(true);
    QCoreApplication::processEvents();
    QCOMPARE(cm->binding(ControlMap::function(two->id()))->place, ControlMap::inSong(listId, "3"));
    QCOMPARE(cm->binding(ControlMap::function(three->id()))->place, ControlMap::inSong(listId, "2"));
    QVERIFY(st->undo());
    QCOMPARE(cm->binding(ControlMap::function(two->id()))->place, ControlMap::inSong(listId, "2"));
    QCOMPARE(cm->binding(ControlMap::function(three->id()))->place, ControlMap::inSong(listId, "3"));
}

/* A6: a trigger a newer build wrote, whose target this build does not
   know (a Part B ride), is kept as it came -- every attribute, in order --
   never armed, and saved back byte for byte; so is a known target that
   carries an attribute this build does not read (it would be run as a plain
   trigger, doing the wrong thing). The emergency stop stays armed. */
void ControlMap_Test::anUnknownTriggerIsSavedBack()
{
    Scene *a = scene("A", 0);
    ControlMap *cm = m_doc->controlMap();
    const QString unknown = QStringLiteral("<Trigger Universe=\"0\" Channel=\"51\" Target=\"EffectParam\" ID=\"214\" "
                                           "Param=\"Speed\" Scope=\"Effect\" ScopeOf=\"214\"/>");
    const QString known = QString("<Trigger Universe=\"0\" Channel=\"%1\" Target=\"Function\" ID=\"%2\" "
                                  "Ride=\"Level\"/>").arg(kNote).arg(a->id());
    const QByteArray xml = ("<ControlMap>" + unknown + known + "</ControlMap>").toUtf8();
    QXmlStreamReader r(xml);
    QVERIFY(r.readNextStartElement());
    QVERIFY(cm->loadXML(r));
    QCOMPARE(cm->count(), 0);
    QCOMPARE(cm->keptTriggers().count(), 2);
    QVERIFY2(cm->keptTriggers().first().target.contains("EffectParam"), qPrintable(cm->keptTriggers().first().target));
    QVERIFY(cm->keptTriggers().at(1).hasControl);
    QCOMPARE(cm->keptTriggers().at(1).channel, kNote);
    QVERIFY(cm->bindingsOn(0, 51).isEmpty());               // never armed: nothing listens there
    QVERIFY(cm->binding(ControlMap::function(a->id())) == nullptr);
    m_doc->setMode(Doc::Operate);
    send(kNote, 127); send(kNote, 0); tick(2);
    QVERIFY2(!a->isRunning(), "a trigger with a newer build's attribute ran as a plain one");
    m_doc->setMode(Doc::Design);

    const QByteArray saved = saveShow(m_doc);
    QVERIFY2(saved.contains(unknown.toUtf8()), saved.constData());
    QVERIFY2(saved.contains(known.toUtf8()), saved.constData());
    // Opened and saved again on this build: still there, byte for byte.
    Doc *other = new Doc(this);
    QVERIFY(loadShow(other, saved));
    QCOMPARE(other->controlMap()->keptTriggers().count(), 2);
    QVERIFY(saveShow(other).contains(unknown.toUtf8()));
    QVERIFY(saveShow(other).contains(known.toUtf8()));
    delete other;
    // Removed from the table: gone.
    QVERIFY(cm->removeKeptTrigger(0));
    QVERIFY(cm->removeKeptTrigger(0));
    QVERIFY(!cm->removeKeptTrigger(0));
    QVERIFY(!saveShow(m_doc).contains("EffectParam"));
    // The emergency stop with a newer build's attribute: still the stop, armed.
    QXmlStreamReader rs(QByteArray("<ControlMap><Trigger Universe=\"0\" Channel=\"40\" Target=\"EmergencyStop\" "
                                   "Guard=\"Twice\"/></ControlMap>"));
    QVERIFY(rs.readNextStartElement());
    QVERIFY(cm->loadXML(rs));
    QVERIFY(cm->binding(ControlMap::emergencyStop()) != nullptr);
    QVERIFY(cm->keptTriggers().isEmpty());
    // ... and what was added to it is saved back with it.
    QVERIFY2(saveShow(m_doc).contains("Guard=\"Twice\""), saveShow(m_doc).constData());
    // Learned anew, it is this build's stop: nothing of the old one's.
    cm->setBinding({ 0, 41, ControlMap::emergencyStop(), ControlMap::Toggle });
    QVERIFY(!saveShow(m_doc).contains("Guard=\"Twice\""));
    // A show whose only trigger is a kept one still saves it.
    cm->removeAll();
    QXmlStreamReader r2(("<ControlMap>" + unknown + "</ControlMap>").toUtf8());
    QVERIFY(r2.readNextStartElement());
    QVERIFY(cm->loadXML(r2));
    QVERIFY(cm->isEmpty());
    QVERIFY(saveShow(m_doc).contains(unknown.toUtf8()));
}

/* A5: "Controls here" -- a cue names the triggers at it, those at a place
   around it (its song, its list) said so, and the trigger everywhere that
   one of them takes the control from here. */
void ControlMap_Test::controlsHereNamesTheTriggersOfAPlace()
{
    QList<quint32> cues;
    quint32 prod = ShowTree::invalidId();
    const quint32 listId = songList(&cues, &prod);
    ControlMap *cm = m_doc->controlMap();
    Scene *warm = scene("Warm", 0);
    Scene *stab = scene("Stab", 1);
    Scene *flash = scene("Flash", 2);
    Scene *wash = scene("Wash", 3);
    cm->setBinding({ 0, kNote, ControlMap::function(warm->id()), ControlMap::Toggle });
    cm->setBinding({ 0, kNote, ControlMap::function(stab->id()), ControlMap::Toggle, ControlMap::inCue(cues.at(2)) });
    // Song places off (ShowTree::songPlaces()): the place around the cue is its production.
    const ControlMap::Place around = ShowTree::songPlaces() ? ControlMap::inSong(listId, "2") : ControlMap::inProduction(prod);
    cm->setBinding({ 0, 7, ControlMap::function(flash->id()), ControlMap::Toggle, around });
    cm->setBinding({ 0, 8, ControlMap::function(wash->id()), ControlMap::Toggle, ControlMap::inList(listId) });
    auto texts = [cm](const ControlMap::Place &here) {
        QStringList out;
        for (const ControlMap::HereLine &l : cm->controlsHere(here))
            out << l.text;
        return out;
    };
    const QStringList atCue = texts(ControlMap::inCue(cues.at(2)));
    QCOMPARE(atCue.count(), 4);
    QVERIFY2(atCue.at(0).endsWith("Scene: Stab"), qPrintable(atCue.join(" | ")));
    QVERIFY2(atCue.at(1).endsWith(ShowTree::songPlaces() ? "Scene: Flash (song)" : "Scene: Flash (production)"),
             qPrintable(atCue.join(" | ")));
    QVERIFY2(atCue.at(2).endsWith("Scene: Wash (cue list)"), qPrintable(atCue.join(" | ")));
    QVERIFY2(atCue.at(3).endsWith("Scene: Warm (everywhere, except here)"), qPrintable(atCue.join(" | ")));
    QVERIFY2(atCue.at(0).startsWith(cm->controlName(0, kNote) + " · "), qPrintable(atCue.at(0)));
    if (!ShowTree::songPlaces())
    {
        // The list: its own; a production's around it.
        QCOMPARE(texts(ControlMap::inList(listId)).count(), 2);
        return;
    }
    // The song: its own and its list's (a cue's is inside it, not around it).
    const QStringList atSong = texts(ControlMap::inSong(listId, "2"));
    QCOMPARE(atSong.count(), 2);
    QVERIFY(atSong.at(0).endsWith("Scene: Flash"));
    QVERIFY(atSong.at(1).endsWith("Scene: Wash (cue list)"));
    // A cue of another song, the list: only the list's.
    QCOMPARE(texts(ControlMap::inCue(cues.at(0))).count(), 1);
    QCOMPARE(texts(ControlMap::inList(listId)), QStringList({ cm->controlName(0, 8) + " · Scene: Wash" }));
    // A production with nothing at it: none.
    QVERIFY(texts(ControlMap::inProduction(prod)).isEmpty());
}

/* Phase F: Back on a cue list is a target of its own (the help promised
   one; ControlMap had none). A press goes back one cue through the one run
   path, its place arms it as a GO's does, and it is saved with the show. */
void ControlMap_Test::cueListBackStepsBack()
{
#ifdef CONTROLMAP_HAS_BACK
    ShowTreeController *st = m_doc->showTree();
    QList<quint32> cues;
    const quint32 listId = cueList(3, &cues);
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(listId)->chaser));
    QVERIFY(chaser != nullptr);

    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 10, ControlMap::cueList(listId), ControlMap::Toggle });
    cm->setBinding({ 0, 12, ControlMap::cueListBack(listId), ControlMap::Toggle });
    QCOMPARE(cm->targetName(ControlMap::cueListBack(listId)), QString("Back: Act 1"));
    QCOMPARE(ControlMap::modeName(ControlMap::Toggle, ControlMap::CueListBackTarget), QString("Back"));

    QList<ShowControl::Command> commands;
    QList<ShowControl::Route> routes;
    ShowControl *sc = m_doc->showControl();
    sc->setRunHandler([&](const ShowControl::Request &r, ShowControl::Route route) {
        commands << r.command;
        routes << route;
        return sc->execute(r);
    });
    auto unhook = qScopeGuard([sc]() { sc->setRunHandler(nullptr); });

    // Nothing playing: Back's light is dark (no cue before).
    QCOMPARE(cm->lamp(*cm->binding(ControlMap::cueListBack(listId))), ControlMap::LampOff);

    // GO, GO: cue 2. Back: cue 1 -- through ShowControl::run(), as the Control Map's.
    send(10, 127); send(10, 0); tick(2);
    send(10, 127); send(10, 0); tick(2);
    QCOMPARE(st->runningCue(listId), cues.at(1));
    QCOMPARE(cm->lamp(*cm->binding(ControlMap::cueListBack(listId))), ControlMap::LampRunning);
    QSignalSpy fired(cm, &ControlMap::fired);
    send(12, 127);
    tick(2);
    QCOMPARE(st->runningCue(listId), cues.at(0));
    QVERIFY(chaser->isRunning());
    QCOMPARE(commands.last(), ShowControl::Back);
    QCOMPARE(routes.last(), ShowControl::RouteControlMap);
    QCOMPARE(fired.count(), 1);
    QCOMPARE(fired.first().first().toString(), QString("Back: Act 1"));
    // The release does nothing: still cue 1, still playing, no Stop sent.
    const int sent = commands.count();
    send(12, 0);
    tick(2);
    QCOMPARE(commands.count(), sent);
    QVERIFY(chaser->isRunning());
    QCOMPARE(st->runningCue(listId), cues.at(0));

    // It works with places: in its own list it is armed while the list runs.
    send(10, 127); send(10, 0); tick(2);
    QCOMPARE(st->runningCue(listId), cues.at(1));
    QVERIFY(cm->setPlace(ControlMap::cueListBack(listId), ControlMap::inList(listId)));
    send(12, 127); send(12, 0); tick(2);
    QCOMPARE(st->runningCue(listId), cues.at(0));

    // Armed as the list's GO is: another list on the Run tab, and Design refuses it.
    const quint32 other = st->addCueList(st->addProduction("Other"), "Act 2");
    cm->setPlace(ControlMap::cueListBack(listId), ControlMap::everywhere());
    cm->setRunTabList(other);
    QVERIFY(!cm->isArmed(ControlMap::cueListBack(listId)));
    QVERIFY(!cm->surfaceMayFire(ControlMap::cueListBack(listId)));
    cm->setSelectedTargets({ ControlMap::cueList(listId) });
    QVERIFY(cm->isArmed(ControlMap::cueListBack(listId)));      // the list selected arms its Back
    cm->setSelectedTargets({});

    // Stop only on Back: a press stops the list.
    QVERIFY(cm->setMode(ControlMap::cueListBack(listId), ControlMap::StopOnly));
    send(12, 127); send(12, 0); tick(3);
    QVERIFY(!chaser->isRunning());

    // Saved with the show and loaded back as it was.
    const QList<ControlMap::Binding> before = cm->bindings();
    const QByteArray xml = saveShow(m_doc);
    QVERIFY2(xml.contains("Target=\"CueListBack\""), xml.constData());
    Doc *loaded = new Doc(this);
    QVERIFY(loadShow(loaded, xml));
    QCOMPARE(loaded->controlMap()->bindings(), before);
    delete loaded;
#else
    QFAIL("this build has no Back on the Control Map");
#endif
}

/* A GO and a Back on one list are two targets, so two controls: binding one
   never replaces the other, each keeps its own modes, and removing one
   leaves the other. On one control at one place they are two jobs. */
void ControlMap_Test::backAndGoOnOneListCoexist()
{
#ifdef CONTROLMAP_HAS_BACK
    const quint32 listId = cueList(2);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 10, ControlMap::cueList(listId), ControlMap::Toggle });
    cm->setBinding({ 0, 12, ControlMap::cueListBack(listId), ControlMap::Toggle });
    QCOMPARE(cm->count(), 2);
    QVERIFY(cm->binding(ControlMap::cueList(listId)) != nullptr);
    QVERIFY(cm->binding(ControlMap::cueListBack(listId)) != nullptr);
    QCOMPARE(cm->binding(ControlMap::cueList(listId))->channel, 10u);
    QCOMPARE(cm->binding(ControlMap::cueListBack(listId))->channel, 12u);

    // Each its own modes: Back has no "while held" (its release does nothing).
    QCOMPARE(ControlMap::modesFor(ControlMap::CueListBackTarget),
             (QList<ControlMap::Mode>{ ControlMap::Toggle, ControlMap::StopOnly }));
    QCOMPARE(ControlMap::modesFor(ControlMap::CueListTarget),
             (QList<ControlMap::Mode>{ ControlMap::Toggle, ControlMap::Momentary, ControlMap::StopOnly }));
    QVERIFY(cm->setMode(ControlMap::cueListBack(listId), ControlMap::StopOnly));
    QCOMPARE(cm->binding(ControlMap::cueList(listId))->mode, ControlMap::Toggle);

    // Back moved to another control: the GO stays where it is.
    cm->setBinding({ 0, 14, ControlMap::cueListBack(listId), ControlMap::Toggle });
    QCOMPARE(cm->count(), 2);
    QCOMPARE(cm->binding(ControlMap::cueList(listId))->channel, 10u);

    // GO taken away: Back keeps its control.
    QVERIFY(cm->removeBinding(ControlMap::cueList(listId)));
    QVERIFY(cm->binding(ControlMap::cueListBack(listId)) != nullptr);
    QCOMPARE(cm->binding(ControlMap::cueListBack(listId))->channel, 14u);
    cm->setBinding({ 0, 10, ControlMap::cueList(listId), ControlMap::Toggle });

    // One control at one place: Back there replaces the GO (one job per
    // control; Learn refuses it first, naming the GO).
    cm->setBinding({ 0, 10, ControlMap::cueListBack(listId), ControlMap::Toggle });
    QCOMPARE(cm->count(), 1);
    QVERIFY(cm->binding(ControlMap::cueList(listId)) == nullptr);
#else
    QFAIL("this build has no Back on the Control Map");
#endif
}

/* What a Learn hears says what kind of control it is: a run of values with
   no 0 between is a fader (the emergency stop's own rule), and one value
   per press -- on, then off a press later, then on -- is a latching button.
   A momentary button (on, off at once) is neither. Forgotten when the
   learn ends. */
void ControlMap_Test::aLearnHearsAFaderAndALatchingButton()
{
    ControlMap *cm = m_doc->controlMap();
    cm->setLatchGapMs(100);
    cm->listen();
    // A fader: CC 10, 20, 30.
    for (int v : { 10, 20, 30 })
    {
        send(7, uchar(v));
        cm->listen();
    }
    QVERIFY(cm->learnSawFader(0, 7));
    QVERIFY(!cm->learnSawLatching(0, 7));

    // A momentary button: on, off at once, on.
    send(8, 127); cm->listen(); send(8, 0); send(8, 127); cm->listen();
    QVERIFY(!cm->learnSawFader(0, 8));
    QVERIFY(!cm->learnSawLatching(0, 8));

    // A latching button: on, off a press later, on a press later.
    cm->setLatchHoldMs(300);
    send(9, 127); cm->listen();
    QTest::qWait(350);
    send(9, 0);
    QVERIFY(!cm->learnSawLatching(0, 9));       // two values are not a run yet
    QTest::qWait(150);
    send(9, 127); cm->listen();
    QVERIFY(cm->learnSawLatching(0, 9));
    QVERIFY(!cm->learnSawFader(0, 9));

    /* A momentary button held a while each press (past the gap, inside a
       press's hold): on, 0, on -- still momentary, never a latch. */
    send(10, 127); cm->listen();
    QTest::qWait(150);
    send(10, 0);
    QTest::qWait(150);
    send(10, 127); cm->listen();
    QTest::qWait(150);
    send(10, 0);
    QVERIFY(!cm->learnSawLatching(0, 10));
    cm->setLatchGapMs(400);
    cm->setLatchHoldMs(1500);

    /* The same at the real timings: a deliberate Learn press held half a
       second, let go, pressed again half a second later. */
    send(11, 127); cm->listen();
    QTest::qWait(500);
    send(11, 0);
    QTest::qWait(500);
    send(11, 127); cm->listen();
    QVERIFY(!cm->learnSawLatching(0, 11));

    // The same rule the stop has: a value the same as the last, or a 0 between, is no fader.
    QVERIFY(ControlMap::movesLikeFader(false, 10, 10, 20, 1000));
    QVERIFY(!ControlMap::movesLikeFader(true, 10, 10, 20, 1000));
    QVERIFY(!ControlMap::movesLikeFader(false, 10, 127, 127, 1000));
    QVERIFY(!ControlMap::movesLikeFader(false, 1500, 10, 20, 1000));

    cm->stopListening();
    QVERIFY(!cm->learnSawFader(0, 7));
    QVERIFY(!cm->learnSawLatching(0, 9));
}

/* Review 053-a round 2: a fader up at 50 that jumps straight to 0 while
   Assign to Control… is open (an OSC fader, a slammed MIDI one) is not a
   button's release: no show listener hears it while the window is open. On
   the close it is heard where it ended up, so nothing keeps the old level. */
void ControlMap_Test::assignGateHoldsAFadersJumpToZero()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    QSignalSpy heard(iom, &InputOutputMap::showInputValueChanged);
    emit iom->inputValueChanged(0, 7, 50);
    QCOMPARE(heard.count(), 1);
    iom->setAssignListening(true);
    heard.clear();
    emit iom->inputValueChanged(0, 7, 0);
    QCOMPARE(heard.count(), 0);
    iom->setAssignListening(false);
    // Closed: the 0 is heard once, where the fader is now.
    QCOMPARE(heard.count(), 1);
    QCOMPARE(heard.at(0).at(1).toUInt(), 7u);
    QCOMPARE(heard.at(0).at(2).toUInt(), 0u);
    // Closed twice (done() and the destructor): nothing more.
    iom->setAssignListening(false);
    QCOMPARE(heard.count(), 1);

    // A profile's button held across the opening: its release at once.
    AssignInputGate gate;
    const quint64 key = 61;
    QVERIFY(gate.pass(key, 127));
    gate.setListening(true);
    QVERIFY(gate.pass(key, 0, AssignInputGate::Button));
    QVERIFY(gate.setListening(false).isEmpty());
    // A profile's fader at the same values: held for the close.
    QVERIFY(gate.pass(8, 127));
    gate.setListening(true);
    QVERIFY(!gate.pass(8, 0, AssignInputGate::Fader));
    const QVector<AssignInputGate::Replay> r = gate.setListening(false);
    QCOMPARE(r.count(), 1);
    QCOMPARE(r.at(0).key, quint64(8));
    QCOMPARE(int(r.at(0).value), 0);
}

/* Review 053-a round 2: a fader moved while the window is open is heard
   where it ended up when the window closes, without moving it again. A
   button pressed and let go meanwhile fires nothing on the close, nor does
   one still held. */
void ControlMap_Test::assignGateReplaysWhereAControlEndedUp()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    QSignalSpy heard(iom, &InputOutputMap::showInputValueChanged);
    QSignalSpy toggled(iom, &InputOutputMap::assignListeningChanged);
    emit iom->inputValueChanged(0, 7, 128);     // a submaster at 50%
    iom->setAssignListening(true);
    QCOMPARE(toggled.count(), 1);
    heard.clear();
    for (int v : { 100, 60, 30 })
        emit iom->inputValueChanged(0, 7, uchar(v));
    emit iom->inputValueChanged(0, 61, 127);    // pressed and let go
    emit iom->inputValueChanged(0, 61, 0);
    emit iom->inputValueChanged(0, 62, 127);    // pressed, still held
    QCOMPARE(heard.count(), 0);
    iom->setAssignListening(false);
    QCOMPARE(toggled.count(), 2);
    QCOMPARE(heard.count(), 1);
    QCOMPARE(heard.at(0).at(1).toUInt(), 7u);
    QCOMPARE(heard.at(0).at(2).toUInt(), 30u);
    // Open and closed again with nothing moved: nothing sent.
    iom->setAssignListening(true);
    iom->setAssignListening(false);
    QCOMPARE(heard.count(), 1);
    // The held one let go after the close: heard as usual.
    emit iom->inputValueChanged(0, 62, 0);
    QCOMPARE(heard.count(), 2);
}

/* Review 053-a round 3: a control read as steps is never sent again on the
   close -- its value is a turn, not a place. A profile's encoder, a knob
   whose movement is relative, a control a listener claims as deltas, and a
   control with no profile that sent the same step twice: each is handed
   back as a baseline (where it is), nothing heard. A profile's fader, and
   a knob that sends its position, are still heard where they ended up. */
void ControlMap_Test::assignGateNeverReplaysASteppedControl()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    QLCInputProfile *desk = new QLCInputProfile();
    desk->setManufacturer(QStringLiteral("Test"));
    desk->setModel(QStringLiteral("Encoders"));
    desk->setType(QLCInputProfile::MIDI);
    QLCInputChannel *enc = new QLCInputChannel();
    enc->setName(QStringLiteral("Encoder"));
    enc->setType(QLCInputChannel::Encoder);
    QVERIFY(desk->insertChannel(30, enc));
    QLCInputChannel *relKnob = new QLCInputChannel();
    relKnob->setName(QStringLiteral("Relative knob"));
    relKnob->setType(QLCInputChannel::Knob);
    relKnob->setMovementType(QLCInputChannel::Relative);
    QVERIFY(desk->insertChannel(31, relKnob));
    QLCInputChannel *knob = new QLCInputChannel();
    knob->setName(QStringLiteral("Knob"));
    knob->setType(QLCInputChannel::Knob);
    QVERIFY(desk->insertChannel(32, knob));
    QLCInputChannel *fader = new QLCInputChannel();
    fader->setName(QStringLiteral("Fader"));
    fader->setType(QLCInputChannel::Slider);
    QVERIFY(desk->insertChannel(33, fader));
    QVERIFY(iom->addProfile(desk));
    QVERIFY(iom->setInputPatch(0, m_stub->name(), QString(), 0, desk->name()));
    QCOMPARE(int(iom->controlKind(0, 30)), int(AssignInputGate::Relative));
    QCOMPARE(int(iom->controlKind(0, 31)), int(AssignInputGate::Relative));
    QCOMPARE(int(iom->controlKind(0, 32)), int(AssignInputGate::Fader));
    QCOMPARE(int(iom->controlKind(0, 33)), int(AssignInputGate::Fader));

    QSignalSpy heard(iom, &InputOutputMap::showInputValueChanged);
    QSignalSpy based(iom, &InputOutputMap::showInputBaseline);
    iom->setAssignListening(true);
    for (quint32 ch : { 30u, 31u, 32u, 33u, 34u })
    {
        emit iom->inputValueChanged(0, ch, 2);       // +1 (TwosComplement)
        emit iom->inputValueChanged(0, ch, 6);       // +3
    }
    emit iom->inputValueChanged(0, 35, 2);           // no profile, one step twice
    emit iom->inputValueChanged(0, 35, 2);
    emit iom->inputValueChanged(0, 35, 4);
    QCOMPARE(heard.count(), 0);
    iom->setAssignListening(false);
    // Heard again: the knob, the fader, and 34 (no profile, moved like a fader).
    QSet<quint32> replayed;
    for (const QList<QVariant> &args : heard)
    {
        replayed.insert(args.at(1).toUInt());
        QCOMPARE(args.at(2).toUInt(), 6u);
    }
    QCOMPARE(replayed, QSet<quint32>({ 32u, 33u, 34u }));
    // The encoder and the relative knob: only where they are now.
    QSet<quint32> baselines;
    for (const QList<QVariant> &args : based)
        baselines.insert(args.at(1).toUInt());
    QCOMPARE(baselines, QSet<quint32>({ 30u, 31u }));

    // A control a listener claims as deltas: a baseline, never heard.
    AssignInputGate gate;
    QVERIFY(gate.pass(9, 128));
    gate.setListening(true);
    QVERIFY(!gate.pass(9, 140, AssignInputGate::Fader));
    QVERIFY(!gate.pass(9, 150, AssignInputGate::Fader));
    QVector<AssignInputGate::Replay> base;
    QVERIFY(gate.setListening(false, QSet<quint64>({ 9 }), &base).isEmpty());
    QCOMPARE(base.count(), 1);
    QCOMPARE(int(base.at(0).value), 150);
    // Not claimed the next time: a fader again, heard where it ended up.
    gate.setListening(true);
    QVERIFY(!gate.pass(9, 100, AssignInputGate::Fader));
    const QVector<AssignInputGate::Replay> r = gate.setListening(false);
    QCOMPARE(r.count(), 1);
    QCOMPARE(int(r.at(0).value), 100);
}


/*****************************************************************************
 * Hazard workflow H4: the Spotter status job (board Q413 A)
 *****************************************************************************/

void ControlMap_Test::aSpotterStatusJobIsSavedWithTheShow()
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    QVERIFY(k->addSpotter(QStringLiteral("SL pyro")) != OutputRuleKeeper::kNoSpotter);
    const quint32 sr = k->addSpotter(QStringLiteral("SR pyro"));
    QVERIFY(sr != OutputRuleKeeper::kNoSpotter);
    ControlMap *cm = m_doc->controlMap();
    // By the spotter's id, never their place in the list.
    const ControlMap::Target second = ControlMap::spotterStatus(sr);
    const ControlMap::Target nobody = ControlMap::spotterStatus(sr + 100);
    cm->setBinding({ 0, kNote, second, ControlMap::Toggle });
    // A job that only shows: its one mode, in the show's words.
    QCOMPARE(ControlMap::modesFor(ControlMap::SpotterStatusTarget), QList<ControlMap::Mode>({ ControlMap::StartOnly }));
    QCOMPARE(cm->binding(second)->mode, ControlMap::StartOnly);
    QVERIFY(ControlMap::isJobType(ControlMap::SpotterStatusTarget));
    QVERIFY(cm->targetExists(second));
    QVERIFY(!cm->targetExists(nobody));
    QCOMPARE(cm->targetName(second), QStringLiteral("Spotter status: SR pyro"));
    QCOMPARE(cm->targetName(nobody), QStringLiteral("Spotter status: gone (removed from the show)"));

    const QByteArray xml = saveShow(m_doc);
    QVERIFY2(xml.contains("Target=\"SpotterStatus\""), xml.constData());
    QVERIFY(cm->removeBinding(second));
    QVERIFY(cm->binding(second) == nullptr);
    QVERIFY(loadShow(m_doc, xml));
    const ControlMap::Binding *back = m_doc->controlMap()->binding(second);
    QVERIFY(back != nullptr);
    QCOMPARE(back->channel, kNote);
    QCOMPARE(m_doc->controlMap()->targetName(back->target), QStringLiteral("Spotter status: SR pyro"));
    // Saved again, the same.
    QCOMPARE(saveShow(m_doc).count("SpotterStatus"), xml.count("SpotterStatus"));
}

void ControlMap_Test::aSpotterStatusPressDoesNothing()
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const quint32 sl = k->addSpotter(QStringLiteral("SL pyro"));
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kNote, ControlMap::spotterStatus(sl), ControlMap::StartOnly });
    QSignalSpy fired(cm, &ControlMap::fired);
    for (Doc::Mode mode : { Doc::Design, Doc::Operate })
    {
        m_doc->setMode(mode);
        fired.clear();
        // Nobody answers for them yet; a phone then does.
        k->setSpotterPhones({});
        QCOMPARE(SpotterStatus::of(k, sl), SpotterStatus::NoPhone);
        send(kNote, 127);
        send(kNote, 0);
        tick(2);
        // The footer names the spotter and the state, and that is all it does.
        QVERIFY2(fired.count() >= 1, "a press names the spotter");
        QCOMPARE(fired.last().at(0).toString(), QStringLiteral("SL pyro: NO PHONE"));
        QVERIFY(!k->spotterHeld(QStringLiteral("SL pyro")));
        QVERIFY(!k->isSpotterArmed(sl));
        QVERIFY(!k->hazardsArmed());
        QVERIFY(!k->hazardHeld());
        QVERIFY(m_doc->masterTimer()->runningFunctions() == 0);
        k->setSpotterPhones({ sl });
        fired.clear();
        send(kNote, 127);
        send(kNote, 0);
        tick(2);
        QCOMPARE(fired.last().at(0).toString(), QStringLiteral("SL pyro: SAFE"));
        QVERIFY(!k->spotterHeld(QStringLiteral("SL pyro")));
        QVERIFY(!k->isSpotterArmed(sl));
        QVERIFY(!k->hazardHeld());
        QCOMPARE(SpotterStatus::of(k, sl), SpotterStatus::Safe);
        // The lamp is sent through the board's own feedback line, and the table says its word.
        QCOMPARE(cm->lamp(*cm->binding(ControlMap::spotterStatus(sl))), ControlMap::LampStandby);
    }
    m_doc->setMode(Doc::Design);
}


void ControlMap_Test::aSpotterStatusSavedByTheFirstH4BuildsLoadsOntoItsSpotters()
{
    /* Build 5772 (H4 on main, 1393f54b3) saved a status job's ID as the
       spotter's place in the list. Now: SpotterId is the id, ID the place
       (so that build still reads it right); a show with ID alone loads by
       place onto the spotter there. */
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->addSpotter(QStringLiteral("A"));
    const quint32 b = k->addSpotter(QStringLiteral("B"));
    const quint32 c = k->addSpotter(QStringLiteral("C"));
    QVERIFY(b != 1 && c != 2);      // ids are not places: the test tells them apart
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kNote + 1, ControlMap::spotterStatus(b), ControlMap::StartOnly });
    cm->setBinding({ 0, kNote + 2, ControlMap::spotterStatus(c), ControlMap::StartOnly });
    const QByteArray xml = saveShow(m_doc);
    QVERIFY2(xml.contains(QStringLiteral("SpotterId=\"%1\"").arg(b).toLatin1()), xml.constData());
    QVERIFY2(xml.contains("ID=\"1\" SpotterId"), xml.constData());     // B's place, for build 5772

    // As build 5772 wrote it: ID only, the place.
    QString text = QString::fromUtf8(xml);
    text.remove(QRegularExpression(QStringLiteral(" SpotterId=\"\\d+\"")));
    QVERIFY(!text.contains(QStringLiteral("SpotterId")));
    QVERIFY(loadShow(m_doc, text.toUtf8()));
    cm = m_doc->controlMap();
    QVERIFY(cm->bindingOn(0, kNote + 1) != nullptr && cm->bindingOn(0, kNote + 2) != nullptr);
    QCOMPARE(cm->statusSpotterName(*cm->bindingOn(0, kNote + 1)), QStringLiteral("B"));
    QCOMPARE(cm->statusSpotterName(*cm->bindingOn(0, kNote + 2)), QStringLiteral("C"));
    QCOMPARE(cm->bindingOn(0, kNote + 1)->target, ControlMap::spotterStatus(m_doc->outputRuleKeeper()->spotterId(QStringLiteral("B"))));
    // A place past the list is nobody's: gone, never someone else.
    QVERIFY(text.contains(QStringLiteral("Target=\"SpotterStatus\" ID=\"2\"")));
    text.replace(QStringLiteral("Target=\"SpotterStatus\" ID=\"2\""), QStringLiteral("Target=\"SpotterStatus\" ID=\"9\""));
    QVERIFY(loadShow(m_doc, text.toUtf8()));
    cm = m_doc->controlMap();
    QVERIFY(!cm->targetExists(cm->bindingOn(0, kNote + 2)->target));
    QCOMPARE(cm->statusSpotterName(*cm->bindingOn(0, kNote + 1)), QStringLiteral("B"));
}

void ControlMap_Test::aSpotterStatusPadFollowsItsSpotterNotItsPlace()
{
    /* Review 2026-12-04: the pads were bound by place in the list. A, B, C on
       pads 1-3, A removed: pad 1 showed B's state, pad 2 C's. By id: pad 2
       stays B's, pad 3 C's, pad 1 says gone and is dark. */
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const quint32 a = k->addSpotter(QStringLiteral("A"));
    const quint32 b = k->addSpotter(QStringLiteral("B"));
    const quint32 c = k->addSpotter(QStringLiteral("C"));
    ControlMap *cm = m_doc->controlMap();
    const quint32 pad1 = kNote, pad2 = kNote + 1, pad3 = kNote + 2;
    cm->setBinding({ 0, pad1, ControlMap::spotterStatus(a), ControlMap::StartOnly });
    cm->setBinding({ 0, pad2, ControlMap::spotterStatus(b), ControlMap::StartOnly });
    cm->setBinding({ 0, pad3, ControlMap::spotterStatus(c), ControlMap::StartOnly });
    // B's phone is here, nobody else's: only pad 2 reads SAFE.
    k->setSpotterPhones({ b });
    QCOMPARE(cm->spotterStatusOf(*cm->bindingOn(0, pad2)), SpotterStatus::Safe);
    QCOMPARE(cm->spotterStatusOf(*cm->bindingOn(0, pad1)), SpotterStatus::NoPhone);

    QVERIFY(k->removeSpotter(a));
    const ControlMap::Binding *one = cm->bindingOn(0, pad1);
    const ControlMap::Binding *two = cm->bindingOn(0, pad2);
    const ControlMap::Binding *three = cm->bindingOn(0, pad3);
    QVERIFY(one != nullptr && two != nullptr && three != nullptr);
    QCOMPARE(cm->statusSpotterName(*two), QStringLiteral("B"));
    QCOMPARE(cm->spotterStatusOf(*two), SpotterStatus::Safe);
    QCOMPARE(cm->statusSpotterName(*three), QStringLiteral("C"));
    QCOMPARE(cm->spotterStatusOf(*three), SpotterStatus::NoPhone);
    // Pad 1 is nobody's: gone, never B.
    QVERIFY(!cm->targetExists(one->target));
    QCOMPARE(cm->statusSpotterName(*one), QString());
    QCOMPARE(cm->targetName(one->target), QStringLiteral("Spotter status: gone (removed from the show)"));
    QSignalSpy fired(cm, &ControlMap::fired);
    send(pad1, 127);
    send(pad1, 0);
    tick(2);
    QVERIFY(fired.count() >= 1);
    QVERIFY2(fired.last().at(0).toString().contains(QStringLiteral("gone")), qPrintable(fired.last().at(0).toString()));
    QVERIFY(!k->spotterHeld(QStringLiteral("B")));

    // Saved and loaded: each pad still its own spotter's, by id.
    const QByteArray xml = saveShow(m_doc);
    QVERIFY(loadShow(m_doc, xml));
    cm = m_doc->controlMap();
    QCOMPARE(cm->bindingOn(0, pad2)->target, ControlMap::spotterStatus(b));
    QCOMPARE(cm->statusSpotterName(*cm->bindingOn(0, pad2)), QStringLiteral("B"));
    QCOMPARE(cm->statusSpotterName(*cm->bindingOn(0, pad3)), QStringLiteral("C"));
}