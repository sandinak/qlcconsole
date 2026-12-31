/*
  Q Light Controller Plus - Unit test
  deskrecord_test.cpp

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
#include <QTemporaryDir>
#include <QBuffer>
#include <QSignalSpy>
#include <QScopeGuard>
#include <QSettings>
#include <QtTest>

#include "../common/stdprelude.h"
#define private public
#include "mastertimer.h"
#undef private

#include "deskrecord_test.h"
#include "../common/smalldisk.h"
#include "controllerkeepalive.h"
#include "programmercontroller.h"
#include "showtreecontroller.h"
#include "outputrulekeeper.h"
#include "surfacesetup.h"
#include "surfaceboardlog.h"
#include "universe.h"
#include "chaser.h"
#include "inputoutputmap.h"
#include "functionparent.h"
#include "ioplugincache.h"
#include "iopluginstub.h"
#include "qlcinputprofile.h"
#include "qlcinputchannel.h"
#include "fixturegroup.h"
#include "showcontrol.h"
#include "showoperate.h"
#include "showreview.h"
#include "deskrecord.h"
#include "controlmap.h"
#include "qlcpalette.h"
#include "inputpatch.h"
#include "qlcfile.h"
#include "fixture.h"
#include "scene.h"
#include "outputrulekeeper.h"
#include <QBuffer>
#include <QXmlStreamWriter>
#include <QXmlStreamReader>
#include "doc.h"

using D = DeskRecord;

namespace
{
const quint32 kStop = 200;      // a note: the STOP button
const quint32 kGo = 202;
const quint32 kBack = 203;
const quint32 kGm = 7;          // a CC: the GM fader
}

void DeskRecord_Test::initTestCase()
{
    QVERIFY(m_settings.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settings.path());
}

void DeskRecord_Test::init()
{
    QSettings().remove(DeskRecord::settingsGroup());
    m_doc = new Doc(this);
    QDir dir("../iopluginstub");
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    m_doc->ioPluginCache()->load(dir);
    QVERIFY2(!m_doc->ioPluginCache()->plugins().isEmpty(), "no I/O plugin stub in ../iopluginstub");
    m_stub = static_cast<IOPluginStub *>(m_doc->ioPluginCache()->plugins().at(0));
    // A MIDI box, as the MIDI plugin names it, and a second device.
    m_stub->m_nameOverride = "MIDI";
    m_stub->m_lineNames = QStringList() << "APC MINI" << "nanoKONTROL2";
    m_stub->m_lineLocations.clear();
    QVERIFY(m_doc->inputOutputMap()->setInputPatch(0, m_stub->name(), QString(), 0));
    m_doc->deskRecord()->rebind();

    Fixture *fxi = new Fixture(m_doc);
    fxi->setName("Dim 1");
    fxi->setAddress(0);
    fxi->setUniverse(0);
    fxi->setChannels(1);
    m_doc->addFixture(fxi);
}

void DeskRecord_Test::cleanup()
{
    for (Function *f : m_doc->functions())
        f->stop(FunctionParent::master());
    tick(3);
    if (m_stub != nullptr)
    {
        m_stub->m_nameOverride.clear();
        m_stub->m_lineNames.clear();
        m_stub->m_lineLocations.clear();
    }
    delete m_doc;
    m_doc = nullptr;
    m_stub = nullptr;
    QSettings().remove(DeskRecord::settingsGroup());
}

void DeskRecord_Test::send(quint32 universe, quint32 channel, uchar value)
{
    emit m_doc->inputOutputMap()->inputValueChanged(universe, channel, value);
    QCoreApplication::processEvents();
}

void DeskRecord_Test::tick(int n)
{
    for (int i = 0; i < n; ++i)
        m_doc->masterTimer()->timerTick();
    QCoreApplication::processEvents();
}

void DeskRecord_Test::learn(int role, quint32 universe, quint32 channel)
{
    D *desk = m_doc->deskRecord();
    QVERIFY(desk->learn(D::Role(role)));
    if (D::takesFader(D::Role(role)))
    {
        send(universe, channel, 40);
        send(universe, channel, 60);
    }
    else if (role == D::Stop)
    {
        send(universe, channel, 127);
        send(universe, channel, 0);
        send(universe, channel, 127);
        send(universe, channel, 0);
    }
    else
    {
        send(universe, channel, 127);
        send(universe, channel, 0);
    }
    QVERIFY(!desk->isLearning());
    QVERIFY(desk->isSet(D::Role(role)));
}

Scene *DeskRecord_Test::scene(const QString &name)
{
    Scene *s = new Scene(m_doc);
    s->setName(name);
    const quint32 fid = m_doc->fixtures().at(0)->id();
    s->addFixture(fid);
    s->setValue(fid, 0, 255);
    m_doc->addFunction(s);
    return s;
}

quint32 DeskRecord_Test::twoLists(quint32 *act2)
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
    quint32 ids[2];
    for (int l = 0; l < 2; ++l)
    {
        ids[l] = st->addCueList(prod, QString("Act %1").arg(l + 1));
        for (int i = 0; i < 2; ++i)
        {
            ShowTree::Target t;
            t.groups << g->id();
            const quint32 c = st->addCue(ids[l], i - 1, QString("Cue %1").arg(i + 1));
            st->setLayerLook(c, st->addLayer(c, t), st->lookForPalette(full->id()));
        }
    }
    *act2 = ids[1];
    return ids[0];
}

/*****************************************************************************
 * The STOP
 *****************************************************************************/

void DeskRecord_Test::stopFiresInEmptyShow()
{
    D *desk = m_doc->deskRecord();
    ControlMap *cm = m_doc->controlMap();
    learn(D::Stop, 0, kStop);
    // No binding in the show: the Control Map hears nothing, the desk does.
    QVERIFY(cm->isEmpty());
    QVERIFY(!cm->isInputConnected());
    QVERIFY(desk->isInputConnected());
    QVERIFY(desk->isLive(D::Stop));

    Scene *s = scene("Warm");
    s->start(m_doc->masterTimer(), FunctionParent::master());
    tick();
    QVERIFY(s->isRunning());
    QSignalSpy fired(desk, &D::fired);
    QSignalSpy struck(m_doc->outputRuleKeeper(), &OutputRuleKeeper::emergencyStopStruck);
    send(0, kStop, 127);
    tick(3);
    QCOMPARE(fired.count(), 1);
    QCOMPARE(fired.first().first().toString(), QString("ALL OFF"));
    QCOMPARE(struck.count(), 1);
    QVERIFY(!s->isRunning());
    // A held press that resends is the one press; the next press fires again.
    send(0, kStop, 127);
    QCOMPARE(fired.count(), 1);
    send(0, kStop, 0);
    send(0, kStop, 127);
    QCOMPARE(fired.count(), 2);

    // File > New: the show is gone, the desk's STOP is not.
    m_doc->clearContents();
    QVERIFY(m_doc->inputOutputMap()->setInputPatch(0, m_stub->name(), QString(), 0));
    send(0, kStop, 0);
    send(0, kStop, 127);
    QCOMPARE(fired.count(), 3);
}

void DeskRecord_Test::stopMatrix_data()
{
    QTest::addColumn<QString>("when");
    QTest::newRow("Design") << "design";
    QTest::newRow("Operate") << "operate";
    QTest::newRow("a trigger Learn open") << "learn";
    QTest::newRow("the stop's Learn open") << "stoplearn";
    QTest::newRow("this desk learning GO") << "desklearn";
    QTest::newRow("locked by the show's PIN") << "pin";
    QTest::newRow("during a load") << "load";
    QTest::newRow("after a repatch") << "repatch";
}

void DeskRecord_Test::stopMatrix()
{
    QFETCH(QString, when);
    D *desk = m_doc->deskRecord();
    ControlMap *cm = m_doc->controlMap();
    learn(D::Stop, 0, kStop);
    QSignalSpy fired(desk, &D::fired);
    auto press = [this]() {
        send(0, kStop, 0);
        send(0, kStop, 127);
    };

    if (when == "design")
        m_doc->setMode(Doc::Design);
    else if (when == "operate")
        m_doc->setMode(Doc::Operate);
    else if (when == "learn")
        cm->learn(ControlMap::function(scene("A")->id()));
    else if (when == "stoplearn")
        cm->learn(ControlMap::emergencyStop());
    else if (when == "desklearn")
        QVERIFY(desk->learn(D::Go));
    else if (when == "pin")
    {
        QVERIFY(m_doc->operateSettings()->setPin("1234"));
        QVERIFY(desk->isLocked());
    }
    else if (when == "repatch")
    {
        QVERIFY(m_doc->inputOutputMap()->setInputPatch(0, KInputNone, QString(), QLCIOPlugin::invalidLine()));
        QVERIFY(m_doc->inputOutputMap()->setInputPatch(3, m_stub->name(), QString(), 0));
        QCOMPARE(desk->universeOf(D::Stop), 3u);
        send(3, kStop, 0);
        send(3, kStop, 127);
        QCOMPARE(fired.count(), 1);
        return;
    }
    else if (when == "load")
    {
        // A show with enough fixtures that the load reports progress.
        for (int i = 1; i < 24; ++i)
        {
            Fixture *f = new Fixture(m_doc);
            f->setName(QString("Dim %1").arg(i + 1));
            f->setAddress(quint32(i));
            f->setUniverse(0);
            f->setChannels(1);
            m_doc->addFixture(f);
        }
        QString xml;
        {
            QXmlStreamWriter w(&xml);
            w.writeStartDocument();
            QVERIFY(m_doc->saveXML(&w));
            w.writeEndDocument();
        }
        m_doc->clearContents();
        QVERIFY(m_doc->inputOutputMap()->setInputPatch(0, m_stub->name(), QString(), 0));
        int during = 0;
        connect(m_doc, &Doc::loadProgress, this, [&]() {
            if (m_doc->loadStatus() != Doc::Loading || during > 0)
                return;
            ++during;
            press();
        });
        QXmlStreamReader r(xml);
        r.readNextStartElement();      // <Engine>
        QVERIFY(m_doc->loadXML(r, false));
        QCOMPARE(during, 1);
        QCOMPARE(fired.count(), 1);
        return;
    }
    press();
    QCOMPARE(fired.count(), 1);
    QCOMPARE(fired.first().first().toString(), QString("ALL OFF"));
    if (when == "stoplearn" || when == "learn")
        QVERIFY(cm->isListening());     // the press was not the learn's
    if (when == "desklearn")
        QVERIFY(desk->isLearning());
}

void DeskRecord_Test::neverWrittenToShow()
{
    auto save = [this]() {
        QString xml;
        QXmlStreamWriter w(&xml);
        w.writeStartDocument();
        m_doc->saveXML(&w);
        w.writeEndDocument();
        return xml;
    };
    scene("Warm");
    const QString before = save();
    learn(D::Stop, 0, kStop);
    learn(D::Go, 0, kGo);
    learn(D::GrandMaster, 0, kGm);
    m_doc->deskRecord()->setOn(D::Back, false);
    const QString after = save();
    QCOMPARE(after, before);
    QVERIFY(!after.contains("midi:"));      // no identity (the patch names its own device)
    QVERIFY(!after.contains("thisComputersDesk", Qt::CaseInsensitive));
    // Kept with this computer: another show (a new Doc) has it.
    Doc other(nullptr);
    QVERIFY(other.deskRecord()->isSet(D::Stop));
    QCOMPARE(other.deskRecord()->binding(D::Go).channel, kGo);
}

void DeskRecord_Test::rebindsByIdentityOnRepatch()
{
    D *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    learn(D::Go, 0, kGo);
    QCOMPARE(desk->universeOf(D::Go), 0u);
    QVERIFY(iom->isStaticControl(0, kGo));
    QSignalSpy changed(desk, &D::changed);

    // The APC goes to universe 3 and another box takes universe 1: the GO follows the APC.
    QVERIFY(iom->setInputPatch(0, KInputNone, QString(), QLCIOPlugin::invalidLine()));
    QVERIFY(iom->setInputPatch(3, m_stub->name(), QString(), 0));
    QVERIFY(iom->setInputPatch(1, m_stub->name(), QString(), 1));
    QCOMPARE(desk->universeOf(D::Go), 3u);
    QVERIFY(changed.count() > 0);
    QVERIFY(iom->isStaticControl(3, kGo));
    QVERIFY(!iom->isStaticControl(0, kGo));
    QVERIFY(!iom->isStaticControl(1, kGo));       // the nanoKONTROL's same note is the show's
    QVERIFY(desk->isDeskControl(3, kGo));
    QVERIFY(!desk->isDeskControl(1, kGo));
    // Unpatched: not live, and the device is here (Patch It can).
    QVERIFY(iom->setInputPatch(3, KInputNone, QString(), QLCIOPlugin::invalidLine()));
    QCOMPARE(desk->state(D::Go), D::NotPatched);
    QVERIFY(iom->staticControls().isEmpty());
    // Unplugged: not connected.
    m_stub->m_lineNames = QStringList() << "nanoKONTROL2";
    desk->rebind();
    QCOMPARE(desk->state(D::Go), D::NotConnected);
}

void DeskRecord_Test::twoSameNameDevicesWarn()
{
    D *desk = m_doc->deskRecord();
    // macOS: two APC minis read the same name; nothing tells them apart.
    m_stub->m_lineNames = QStringList() << "APC MINI" << "APC MINI";
    QVERIFY(m_doc->inputOutputMap()->setInputPatch(1, m_stub->name(), QString(), 1));
    desk->rebind();
    learn(D::Go, 0, kGo);
    QVERIFY(desk->duplicateWarning().contains("Two devices are called APC MINI"));
    QVERIFY(desk->reviewNeedsAttention());
    // The first patched one has it, never both.
    QCOMPARE(desk->universeOf(D::Go), 0u);
    QVERIFY(!m_doc->inputOutputMap()->isStaticControl(1, kGo));
    // Windows names the second "2- APC MINI": told apart, no warning.
    m_stub->m_lineNames = QStringList() << "APC MINI" << "2- APC MINI";
    desk->rebind();
    QVERIFY(desk->duplicateWarning().isEmpty());
}

/*****************************************************************************
 * GO and Back
 *****************************************************************************/

void DeskRecord_Test::goTargetsRunTabListAndNamesIt()
{
    D *desk = m_doc->deskRecord();
    ControlMap *cm = m_doc->controlMap();
    quint32 act2 = 0;
    const quint32 act1 = twoLists(&act2);
    learn(D::Go, 0, kGo);
    learn(D::Back, 0, kBack);
    QSignalSpy target(desk, &D::goTargetChanged);
    cm->setRunTabList(act2);
    QCOMPARE(desk->goTargetText(), QString::fromUtf8("GO → Act 2"));
    QCOMPARE(target.count(), 1);
    QCOMPARE(target.first().first().toString(), desk->goTargetText());

    ShowControl *sc = m_doc->showControl();
    sc->setGoGuardMs(ShowControl::maxGoGuardMs());
    // A clock that stands still: a GO after a GO is held only until its
    // cue has begun (Q328), so real time could let it through.
    sc->setGuardClock([]() { return qint64(100000); });
    auto unhook = qScopeGuard([sc]() {
        sc->setGoGuardMs(0);
        sc->setGuardClock(ShowControl::GuardClock());
    });
    QSignalSpy fired(desk, &D::fired);
    QSignalSpy held(sc, &ShowControl::commandHeld);
    send(0, kGo, 127);
    QCOMPARE(fired.count(), 1);
    QCOMPARE(fired.first().first().toString(), QString("GO Act 2"));
    // One press: held down and resending is not a second GO.
    send(0, kGo, 127);
    QCOMPARE(fired.count(), 1);
    // The double-GO guard holds a second press inside its window.
    send(0, kGo, 0);
    send(0, kGo, 127);
    QCOMPARE(fired.count(), 1);
    QCOMPARE(held.count(), 1);
    send(0, kGo, 0);
    // The list changes: GO follows the Run tab.
    sc->setGoGuardMs(0);
    cm->setRunTabList(act1);
    QCOMPARE(desk->goTargetText(), QString::fromUtf8("GO → Act 1"));
    send(0, kGo, 127);
    QCOMPARE(fired.last().first().toString(), QString("GO Act 1"));
    send(0, kGo, 0);
    tick(3);                    // the list runs (Back needs a running list)
    send(0, kGo, 127);          // cue 2: there is a cue to go back to
    send(0, kGo, 0);
    tick(3);
    send(0, kBack, 127);
    QCOMPARE(fired.last().first().toString(), QString("Back: Act 1"));
}

void DeskRecord_Test::learnRefusesWrongControlKind()
{
    D *desk = m_doc->deskRecord();
    QSignalSpy refused(desk, &D::learnRefused);
    // GO on a fader: values move with no 0 between.
    QVERIFY(desk->learn(D::Go));
    send(0, kGm, 30);
    send(0, kGm, 31);
    send(0, kGm, 33);
    QVERIFY(refused.count() >= 1);
    QVERIFY(refused.last().first().toString().contains("fader or knob"));
    QVERIFY(!desk->isSet(D::Go));
    desk->cancelLearn();

    // The Grand Master on a button: one value, then 0.
    refused.clear();
    QVERIFY(desk->learn(D::GrandMaster));
    send(0, kStop, 127);
    send(0, kStop, 0);
    QCOMPARE(refused.count(), 1);
    QVERIFY(refused.first().first().toString().contains("The Grand Master takes a fader"));
    QVERIFY(!desk->isSet(D::GrandMaster));
    // Then the fader: learned.
    send(0, kGm, 10);
    send(0, kGm, 20);
    QVERIFY(desk->isSet(D::GrandMaster));
    QCOMPARE(desk->binding(D::GrandMaster).channel, kGm);

    // STOP needs press, release, press: one press is not enough.
    QVERIFY(desk->learn(D::Stop));
    QSignalSpy confirming(desk, &D::learnConfirming);
    send(0, kStop, 127);
    send(0, kStop, 0);
    QCOMPARE(confirming.count(), 1);
    QVERIFY(!desk->isSet(D::Stop));
    send(0, kStop, 127);
    QVERIFY(desk->isSet(D::Stop));
    // The press that taught it is not a STOP.
    QSignalSpy fired(desk, &D::fired);
    send(0, kStop, 127);
    QCOMPARE(fired.count(), 0);
    send(0, kStop, 0);

    // A profile that says Slider: GO refused at once; one that says Button: GM refused.
    QLCInputProfile *profile = new QLCInputProfile();
    profile->setManufacturer("Desk");
    profile->setModel("test");
    QLCInputChannel *fader = new QLCInputChannel();
    fader->setType(QLCInputChannel::Slider);
    profile->insertChannel(50, fader);
    QLCInputChannel *button = new QLCInputChannel();
    button->setType(QLCInputChannel::Button);
    profile->insertChannel(51, button);
    m_doc->inputOutputMap()->addProfile(profile);
    QVERIFY(m_doc->inputOutputMap()->setInputProfile(0, "Desk test"));
    refused.clear();
    QVERIFY(desk->learn(D::Back));
    send(0, 50, 127);
    QCOMPARE(refused.count(), 1);
    desk->cancelLearn();
    refused.clear();
    QVERIFY(desk->learn(D::GrandMaster));
    send(0, 51, 127);
    QCOMPARE(refused.count(), 1);
    send(0, 50, 64);
    QCOMPARE(desk->binding(D::GrandMaster).channel, 50u);

    // Another role's control is refused, naming it.
    refused.clear();
    QVERIFY(desk->learn(D::Back));
    send(0, kStop, 0);
    send(0, kStop, 127);       // STOP still stops the show ...
    QCOMPARE(fired.count(), 1);
    QVERIFY(desk->isLearning()); // ... and is no Back
    QVERIFY(!desk->isSet(D::Back));
}

/*****************************************************************************
 * The show's own controls (Q309, Q314, Q315)
 *****************************************************************************/

void DeskRecord_Test::bothStopsLive()
{
    D *desk = m_doc->deskRecord();
    ControlMap *cm = m_doc->controlMap();
    learn(D::Stop, 0, kStop);
    // The show's own stop on another control: both are live (Q315).
    cm->setBinding({ 0, kStop + 1, ControlMap::emergencyStop(), ControlMap::Toggle });
    QSignalSpy deskFired(desk, &D::fired);
    QSignalSpy showFired(cm, &ControlMap::fired);
    send(0, kStop + 1, 127);
    QCOMPARE(showFired.count(), 1);
    QCOMPARE(deskFired.count(), 0);
    send(0, kStop, 127);
    QCOMPARE(deskFired.count(), 1);
    QCOMPARE(showFired.count(), 1);
    QVERIFY(cm->deskBlockReason(*cm->binding(ControlMap::emergencyStop())).isEmpty());

    // The show's stop on the desk's STOP: one ALL OFF (the desk's), not two.
    cm->setBinding({ 0, kStop, ControlMap::emergencyStop(), ControlMap::Toggle });
    send(0, kStop, 0);
    send(0, kStop, 127);
    QCOMPARE(deskFired.count(), 2);
    QCOMPARE(showFired.count(), 1);

    // The show's stop on a control the desk uses for GO: blocked (Q315).
    learn(D::Go, 0, kGo);
    cm->setBinding({ 0, kGo, ControlMap::emergencyStop(), ControlMap::Toggle });
    QVERIFY(cm->deskBlockReason(*cm->binding(ControlMap::emergencyStop())).contains("this computer's GO"));
    send(0, kGo, 127);
    QCOMPARE(showFired.count(), 1);
}

void DeskRecord_Test::sameControlDeskWins()
{
    D *desk = m_doc->deskRecord();
    ControlMap *cm = m_doc->controlMap();
    Scene *s = scene("Warm");
    // This computer's GO, then a show with a trigger on that control.
    learn(D::Go, 0, kGo);
    cm->setBinding({ 0, kGo, ControlMap::function(s->id()), ControlMap::Toggle });
    // Kept in the show, not armed here, listed as blocked with the reason.
    QVERIFY(cm->binding(ControlMap::function(s->id())) != nullptr);
    QVERIFY(!cm->isArmedOnControl(*cm->binding(ControlMap::function(s->id()))));
    const QList<QPair<ControlMap::Binding, QString>> blocked = cm->deskBlocked();
    QCOMPARE(blocked.count(), 1);
    QCOMPARE(blocked.first().first.target, ControlMap::function(s->id()));
    QVERIFY(blocked.first().second.contains("blocked on this computer"));
    QVERIFY(blocked.first().second.contains("GO"));
    send(0, kGo, 127);
    tick();
    QVERIFY(!s->isRunning());
    send(0, kGo, 0);
    // A Learn on the desk's control is told whose it is.
    QSignalSpy refused(cm, &ControlMap::refused);
    cm->learn(ControlMap::function(s->id()));
    send(0, kGo, 127);
    QCOMPARE(refused.count(), 1);
    QVERIFY(refused.first().first().toString().contains("this computer's GO"));
    cm->stopListening();
    send(0, kGo, 0);
    // The desk's GO turned off on this computer: the trigger is armed again.
    QVERIFY(desk->setOn(D::Go, false));
    QVERIFY(cm->deskBlocked().isEmpty());
    send(0, kGo, 127);
    tick();
    QVERIFY(s->isRunning());
}

void DeskRecord_Test::showFallbackOnlyForARoleThisComputerLacks()
{
    D *desk = m_doc->deskRecord();
    ControlMap *cm = m_doc->controlMap();
    InputOutputMap *iom = m_doc->inputOutputMap();
    quint32 act2 = 0;
    const quint32 act1 = twoLists(&act2);
    cm->setRunTabList(act1);
    // The show's own GO of the Run tab's list, on the other box.
    QVERIFY(iom->setInputPatch(1, m_stub->name(), QString(), 1));
    cm->setBinding({ 1, 10, ControlMap::cueList(act1), ControlMap::Toggle });
    const ControlMap::Binding showGo = *cm->binding(ControlMap::cueList(act1));
    QVERIFY(cm->deskBlockReason(showGo).isEmpty());
    QVERIFY(!iom->deskGrandMaster());
    learn(D::Go, 0, kGo);
    // This computer has a GO: the show's is the fallback, not armed.
    QVERIFY(cm->deskBlockReason(showGo).contains("fallback"));
    QVERIFY(!cm->isArmedOnControl(showGo));
    // Another list's GO is not the Run tab's: still the show's.
    cm->setBinding({ 1, 11, ControlMap::cueList(act2), ControlMap::Toggle });
    QVERIFY(cm->deskBlockReason(*cm->binding(ControlMap::cueList(act2))).isEmpty());
    // The desk's GO off: the show's GO is armed again.
    QVERIFY(desk->setOn(D::Go, false));
    QVERIFY(cm->deskBlockReason(showGo).isEmpty());
    // The Grand Master: the show's input is the fallback while this has none.
    learn(D::GrandMaster, 0, kGm);
    QVERIFY(iom->deskGrandMaster());
    QVERIFY(desk->setOn(D::GrandMaster, false));
    QVERIFY(!iom->deskGrandMaster());
}

void DeskRecord_Test::perComputerTickTurnsOneRoleOff()
{
    D *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    learn(D::Go, 0, kGo);
    learn(D::Stop, 0, kStop);
    QVERIFY(desk->setOn(D::Go, false));
    QCOMPARE(desk->state(D::Go), D::Off);
    QVERIFY(!desk->isDeskControl(0, kGo));
    QVERIFY(!iom->isStaticControl(0, kGo));
    QVERIFY(iom->isStaticControl(0, kStop));       // only the one role
    QSignalSpy fired(desk, &D::fired);
    send(0, kGo, 127);
    QCOMPARE(fired.count(), 0);
    // Kept with this computer.
    Doc other(nullptr);
    QVERIFY(!other.deskRecord()->binding(D::Go).on);
    QVERIFY(other.deskRecord()->binding(D::Stop).on);
    QVERIFY(desk->setOn(D::Go, true));
    QVERIFY(iom->isStaticControl(0, kGo));
}

/*****************************************************************************
 * The record
 *****************************************************************************/

void DeskRecord_Test::aFullDiskKeepsTheDeskFile()
{
    D *desk = m_doc->deskRecord();
    learn(D::Go, 0, kGo);
    QTemporaryDir dir;
    const QString path = dir.filePath("desk.qlcdesk");
    QString error;
    QVERIFY2(desk->exportTo(path, &error), qPrintable(error));
    const auto contents = [&path]() {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    };
    const QByteArray good = contents();
    QVERIFY(good.contains("Role"));
    learn(D::Stop, 0, kStop);
    {
        SmallDisk disk(64);
        if (!disk.isSmall())
            QSKIP("no way to fill the disk here");
        QVERIFY(!desk->exportTo(path, &error));
        QVERIFY(!error.isEmpty());
    }
    QCOMPARE(contents(), good);
}

void DeskRecord_Test::teacherLockFreezesRecord()
{
    // Q319: the show's PIN guards desk changes.
    D *desk = m_doc->deskRecord();
    learn(D::Go, 0, kGo);
    QVERIFY(m_doc->operateSettings()->setPin("1234"));
    QVERIFY(desk->isLocked());
    QSignalSpy refused(desk, &D::refused);
    QVERIFY(!desk->learn(D::Stop));
    QVERIFY(!desk->setOn(D::Go, false));
    QVERIFY(!desk->clear(D::Go));
    QTemporaryDir dir;
    const QString file = dir.filePath("desk.qlcdesk");
    QVERIFY(desk->exportTo(file));          // reading it out is no change
    QString error;
    QVERIFY(!desk->importFrom(file, &error));
    QVERIFY(error.contains("PIN"));
    QVERIFY(refused.count() >= 4);
    QVERIFY(desk->isSet(D::Go));
    QVERIFY(desk->binding(D::Go).on);
    // The wrong PIN keeps it locked; the right one opens it.
    QVERIFY(!desk->unlock("0000"));
    QVERIFY(desk->isLocked());
    QVERIFY(desk->unlock("1234"));
    QVERIFY(desk->setOn(D::Go, false));
    // One PIN, one change: the next one asks again.
    QVERIFY(desk->isLocked());
    QVERIFY(!desk->setOn(D::Go, true));
    // Another show (File > New) never changes the record.
    m_doc->clearContents();
    QVERIFY(desk->isSet(D::Go));
    QVERIFY(!desk->binding(D::Go).on);
}

void DeskRecord_Test::onePinUnlocksOneChange()
{
    // Q319: the PIN opens one change -- a learn, a tick, an import -- never the desk for good.
    D *desk = m_doc->deskRecord();
    learn(D::Go, 0, kGo);
    QTemporaryDir dir;
    const QString file = dir.filePath("desk.qlcdesk");
    QVERIFY(desk->exportTo(file));
    QVERIFY(m_doc->operateSettings()->setPin("1234"));
    QVERIFY(desk->isLocked());

    // Unlocked: one learn, and it is learned.
    QVERIFY(desk->unlock("1234"));
    learn(D::Stop, 0, kStop);
    QVERIFY(desk->isSet(D::Stop));
    // The second change asks again: a learn, the On tick, an import.
    QVERIFY2(desk->isLocked(), "the PIN stayed open after its one change");
    QVERIFY(!desk->learn(D::Back));
    QVERIFY(!desk->isLearning());
    QVERIFY(!desk->setOn(D::Go, false));
    QVERIFY(desk->binding(D::Go).on);
    QString error;
    QVERIFY(!desk->importFrom(file, &error));
    QVERIFY(error.contains("PIN"));
    QVERIFY(desk->isSet(D::Stop));       // the import never ran

    // As the panel does it (ShowSettingsDialog::askForPin): one change too.
    desk->setUnlocked(true);
    QVERIFY(desk->setOn(D::Go, false));
    QVERIFY(!desk->setOn(D::Go, true));
    QVERIFY(!desk->binding(D::Go).on);

    // A PIN changed (or set again) locks it again, unused.
    QVERIFY(desk->unlock("1234"));
    QVERIFY(!desk->isLocked());
    QVERIFY(m_doc->operateSettings()->setPin("5678"));
    QVERIFY2(desk->isLocked(), "a PIN change left the desk open");
    QVERIFY(!desk->setOn(D::Go, true));
    QVERIFY(desk->unlock("5678"));
    QVERIFY(desk->setOn(D::Go, true));
}

void DeskRecord_Test::exportImportRoundTrip()
{
    D *desk = m_doc->deskRecord();
    learn(D::Stop, 0, kStop);
    learn(D::GrandMaster, 0, kGm);
    learn(D::Go, 0, kGo);
    QVERIFY(desk->setOn(D::Go, false));
    D::Binding was[D::RoleCount];
    for (D::Role r : D::roles())
        was[r] = desk->binding(r);
    QTemporaryDir dir;
    const QString file = dir.filePath("desk.qlcdesk");
    QString error;
    QVERIFY2(desk->exportTo(file, &error), qPrintable(error));
    QFile f(file);
    QVERIFY(f.open(QIODevice::ReadOnly));
    QVERIFY(f.size() < 4096);           // a small file
    QVERIFY(f.readAll().contains("midi:APC MINI"));
    f.close();
    // Another computer: nothing set, then the file.
    QSettings().remove(DeskRecord::settingsGroup());
    for (D::Role r : D::roles())
        desk->setBinding(r, D::Binding());
    QVERIFY(!desk->anySet());
    QVERIFY2(desk->importFrom(file, &error), qPrintable(error));
    for (D::Role r : D::roles())
        QVERIFY(desk->binding(r) == was[r]);
    QVERIFY(desk->isLive(D::Stop));
    QCOMPARE(desk->state(D::Go), D::Off);
    QVERIFY(!desk->isSet(D::Back));
    // Kept with this computer, too.
    Doc other(nullptr);
    QVERIFY(other.deskRecord()->binding(D::Stop) == was[D::Stop]);
    // Not a desk file: refused, nothing changed.
    const QString bad = dir.filePath("bad.qlcdesk");
    QFile b(bad);
    QVERIFY(b.open(QIODevice::WriteOnly));
    b.write("<Workspace/>");
    b.close();
    QVERIFY(!desk->importFrom(bad, &error));
    QVERIFY(desk->isSet(D::Stop));
}

void DeskRecord_Test::patchItIsNamedAndUndoable()
{
    D *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    learn(D::Go, 0, kGo);
    // A show that patches something else on universe 1 and not the APC.
    QVERIFY(iom->setInputPatch(0, m_stub->name(), QString(), 1));
    QCOMPARE(desk->state(D::Go), D::NotPatched);
    QCOMPARE(desk->missingDevices(), QStringList() << "APC MINI");
    QString what;
    const quint32 u = desk->patchIt(&what);
    QCOMPARE(u, 1u);                    // the first universe with a free input
    QCOMPARE(what, QString("Patched APC MINI to Universe 2's input."));
    QVERIFY(desk->isLive(D::Go));
    QCOMPARE(desk->universeOf(D::Go), 1u);
    QVERIFY(m_doc->isModified());
    QVERIFY(desk->canUndoPatch());
    QVERIFY(desk->undoPatchIt(&what));
    QVERIFY(what.contains("APC MINI"));
    QCOMPARE(desk->state(D::Go), D::NotPatched);
    QVERIFY(iom->inputPatch(1) == nullptr);
    QVERIFY(iom->inputPatch(0) != nullptr);   // the show's own patch untouched
    QVERIFY(!desk->canUndoPatch());
}

void DeskRecord_Test::grandMasterPicksUpAfterLoadReplugWake()
{
    D *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    qint64 now = 10000;
    desk->setClock([&now]() { return now; });
    learn(D::GrandMaster, 0, kGm);
    iom->setGrandMasterValue(255);
    // Followed at once until a load, a replug or a wake.
    desk->rearmGrandMaster();
    now += 1000;
    send(0, kGm, 255);
    QCOMPARE(int(iom->grandMasterValue()), 255);
    send(0, kGm, 200);
    QCOMPARE(int(iom->grandMasterValue()), 200);
    iom->setGrandMasterValue(255);

    auto check = [&](const char *what) {
        QSignalSpy waiting(desk, &D::grandMasterWaitingChanged);
        // A dump in the first 500 ms: nothing, even a 0.
        now += 100;
        send(0, kGm, 0);
        QVERIFY2(iom->grandMasterValue() == 255, what);
        // A parked fader brushed: waits, and says how to pick up.
        now += 600;
        send(0, kGm, 3);
        send(0, kGm, 30);
        QVERIFY2(iom->grandMasterValue() == 255, what);
        QVERIFY2(desk->grandMasterWaiting(), what);
        QVERIFY2(desk->grandMasterHint().contains("100 %"), what);
        QVERIFY2(waiting.count() >= 1, what);
        // Up to the master: picked up, then it follows.
        send(0, kGm, 253);
        send(0, kGm, 180);
        QVERIFY2(iom->grandMasterValue() == 180, what);
        QVERIFY2(!desk->grandMasterWaiting(), what);
        iom->setGrandMasterValue(255);
    };
    // A load.
    emit m_doc->loaded();
    check("load");
    // A replug.
    emit iom->inputDeviceConnected(0, m_stub->name(), "APC MINI");
    check("replug");
    // A wake.
    ControllerKeepAlive *ka = m_doc->programmer()->controllerKeepAlive();
    QVERIFY(ka != nullptr);
    ka->setSystemState(ControllerKeepAlive::Asleep);
    ka->setSystemState(ControllerKeepAlive::Waking);
    check("wake");
    // A pull to 0 after the dump window applies at once, waiting or not.
    emit m_doc->loaded();
    now += 600;
    send(0, kGm, 0);
    QCOMPARE(int(iom->grandMasterValue()), 0);
}

/* A desk Grand Master on a fader its type declares Motorised (the
   FaderPort 2's): the motor is sent where the master is -- when it waits to
   pick up (a load, a replug, a wake) and whenever the master moves from
   elsewhere -- but never echoed what the fader itself just set. A plain
   fader (no profile, Absolute) is sent nothing, as before. */
void DeskRecord_Test::aMotorGrandMasterIsSentWhereTheMasterIs()
{
    D *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    qint64 now = 10000;
    desk->setClock([&now]() { return now; });
    QVERIFY(iom->setOutputPatch(0, m_stub->name(), QString(), 0, true));
    learn(D::GrandMaster, 0, kGm);
    QVERIFY(desk->isLive(D::GrandMaster));

    auto sentToGm = [&](QSignalSpy &spy) {
        QList<int> values;
        for (const QList<QVariant> &a : spy)
            if (a.at(0).toUInt() == 0 && a.at(1).toUInt() == kGm)
                values << int(a.at(2).toUInt());
        return values;
    };

    // No surface type: a plain fader, nothing sent to it.
    {
        QSignalSpy spy(iom, &InputOutputMap::feedbackSent);
        iom->setGrandMasterValue(200);
        desk->rearmGrandMaster();
        QVERIFY2(sentToGm(spy).isEmpty(), "a plain fader has no motor");
    }

    // Its type says the fader is a motor fader.
    QLCInputProfile *prof = new QLCInputProfile();
    prof->setManufacturer("Test");
    prof->setModel("Motor Box");
    QLCInputChannel *ich = new QLCInputChannel();
    ich->setName("Fader");
    ich->setType(QLCInputChannel::Slider);
    ich->setDeclaredFaderFact(FaderFact::Motorised);
    QVERIFY(prof->insertChannel(kGm, ich));
    QVERIFY(iom->addProfile(prof));
    QVERIFY(iom->setInputProfile(0, prof->name()));
    QCOMPARE(iom->faderFact(0, kGm), FaderFact::Motorised);
    desk->rebind();
    QVERIFY(desk->isLive(D::GrandMaster));

    // Waiting to pick up (a load): the motor is sent to the master.
    {
        QSignalSpy spy(iom, &InputOutputMap::feedbackSent);
        emit m_doc->loaded();
        QVERIFY2(sentToGm(spy).contains(200), "the motor is sent where the master is when it waits");
    }
    // The master moved from elsewhere (the footer, a VC slider): it follows.
    {
        QSignalSpy spy(iom, &InputOutputMap::feedbackSent);
        iom->setGrandMasterValue(90);
        QCOMPARE(sentToGm(spy), QList<int>() << 90);
    }
    // The fader itself moves the master: picked up at 90, then never echoed.
    now += 1000;
    {
        QSignalSpy spy(iom, &InputOutputMap::feedbackSent);
        send(0, kGm, 90);
        send(0, kGm, 40);
        QCOMPARE(int(iom->grandMasterValue()), 40);
        QVERIFY2(sentToGm(spy).isEmpty(), "the fader's own move is not sent back to it");
    }
    // A pull to 0 is still at once.
    send(0, kGm, 0);
    QCOMPARE(int(iom->grandMasterValue()), 0);
}

namespace
{
const quint32 kFpFader = 513, kFpTouch = 232, kFpShift = 198, kFpStop = 221, kFpPlay = 222;

QLCInputChannel *fpChannel(const QString &name, QLCInputChannel::Type type)
{
    QLCInputChannel *c = new QLCInputChannel();
    c->setName(name);
    c->setType(type);
    return c;
}
}

/* The FaderPort 2 as the bench had it (build 4831): a motor fader, its
   touch sensor, Shift, Stop and Play, named as the shipped profile is (its
   layout is found by that name). */
void DeskRecord_Test::fpPatch()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setOutputPatch(0, m_stub->name(), QString(), 0, true));
    QLCInputProfile *prof = new QLCInputProfile();
    prof->setManufacturer("PreSonus");
    prof->setModel("FaderPort 2");
    QLCInputChannel *f = fpChannel("Fader", QLCInputChannel::Slider);
    f->setDeclaredFaderFact(FaderFact::Motorised);
    QVERIFY(prof->insertChannel(kFpFader, f));
    QVERIFY(prof->insertChannel(kFpTouch, fpChannel("Fader touch", QLCInputChannel::Button)));
    QVERIFY(prof->insertChannel(kFpShift, fpChannel("Shift", QLCInputChannel::Button)));
    QVERIFY(prof->insertChannel(kFpStop, fpChannel("Stop", QLCInputChannel::Button)));
    QVERIFY(prof->insertChannel(kFpPlay, fpChannel("Play", QLCInputChannel::Button)));
    QVERIFY(iom->addProfile(prof));
    QVERIFY(iom->setInputProfile(0, prof->name()));
    m_doc->deskRecord()->rebind();
}

namespace
{
/** What was sent to channel @p ch on universe 0, in order. */
QList<int> sentOn(const IOPluginStub *stub, quint32 ch)
{
    QList<int> out;
    for (const QPair<quint32, uchar> &p : stub->m_feedback)
        if (p.first == ch)
            out << int(p.second);
    return out;
}
}

void DeskRecord_Test::aMotorFaderStaysWhereTheHandLeftIt()
{
    D *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    qint64 now = 10000;
    desk->setClock([&now]() { return now; });
    fpPatch();
    learn(D::GrandMaster, 0, kFpFader);
    iom->setGrandMasterValue(100);
    desk->rearmGrandMaster();
    now += 1000;
    send(0, kFpFader, 100);                 // picked up where the motor stands
    QCOMPARE(int(iom->grandMasterValue()), 100);
    m_stub->m_feedback.clear();

    send(0, kFpTouch, 127);                 // the hand is on it
    send(0, kFpFader, 80);
    send(0, kFpFader, 40);
    QCOMPARE(int(iom->grandMasterValue()), 40);
    QVERIFY2(sentOn(m_stub, kFpFader).isEmpty(), "the motor is never fought while the hand is on it");
    send(0, kFpTouch, 0);                   // let go
    const QList<int> sent = sentOn(m_stub, kFpFader);
    QVERIFY2(!sent.isEmpty(), "the motor was not sent the master when the hand let go: it drives back");
    QCOMPARE(sent.last(), 40);
    QVERIFY2(!sent.contains(0), "something sent 0 to the fader");
    QCOMPARE(int(iom->grandMasterValue()), 40);
}

void DeskRecord_Test::aMotorFaderWithNoTouchSettles()
{
    D *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    qint64 now = 10000;
    desk->setClock([&now]() { return now; });
    desk->setGrandMasterSettleMs(30);
    fpPatch();
    learn(D::GrandMaster, 0, kFpFader);
    iom->setGrandMasterValue(100);
    desk->rearmGrandMaster();
    now += 1000;
    send(0, kFpFader, 100);
    m_stub->m_feedback.clear();
    send(0, kFpFader, 70);
    send(0, kFpFader, 55);
    QVERIFY2(sentOn(m_stub, kFpFader).isEmpty(), "echoed while still moving");
    /* Bench 5414 (the P1-M): the FaderPort has a touch sensor, so a settle
       with no touch heard never sends the fader its own value back -- the
       hand may still be on it; its touch-off sends it. */
    QTest::qWait(120);
    QVERIFY2(sentOn(m_stub, kFpFader).isEmpty(), "the fader was sent its own value back after a settle");
    // Moved from elsewhere while the hand was on it: sent once the hand is still.
    send(0, kFpFader, 50);
    iom->setGrandMasterValue(90);
    QVERIFY(sentOn(m_stub, kFpFader).isEmpty());
    QTRY_VERIFY_WITH_TIMEOUT(!sentOn(m_stub, kFpFader).isEmpty(), 1000);
    QCOMPARE(sentOn(m_stub, kFpFader).last(), 90);
}

void DeskRecord_Test::aMoveWaitingToPickUpIsNotEchoedAsTaken()
{
    D *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    qint64 now = 10000;
    desk->setClock([&now]() { return now; });
    fpPatch();
    learn(D::GrandMaster, 0, kFpFader);
    iom->setGrandMasterValue(200);
    desk->rearmGrandMaster();               // a load: waits to pick up at 200
    m_stub->m_feedback.clear();
    send(0, kFpTouch, 127);
    send(0, kFpFader, 20);                  // the hand is far from the master
    QCOMPARE(int(iom->grandMasterValue()), 200);
    send(0, kFpTouch, 0);
    const QList<int> sent = sentOn(m_stub, kFpFader);
    QVERIFY(!sent.isEmpty());
    QCOMPARE(sent.last(), 200);             // the master, never the hand's 20
    QVERIFY(!sent.contains(20));
}

void DeskRecord_Test::theFaderPort2StopNeedsShift()
{
    m_doc->setMode(Doc::Operate);   // Q397 A: in Design with nothing running it says nothing
    D *desk = m_doc->deskRecord();
    fpPatch();
    QVERIFY(desk->isLive(D::Stop));     // seeded by the board's layout
    QVERIFY(desk->hasShift(0));
    QVERIFY(desk->shiftGuardsStop(0));
    QSignalSpy fired(desk, &D::fired);
    QSignalSpy refused(desk, &D::refused);
    // Stop alone does nothing, and says why (once per press).
    send(0, kFpStop, 127);
    send(0, kFpStop, 127);
    send(0, kFpStop, 0);
    QCOMPARE(fired.count(), 0);
    QCOMPARE(refused.count(), 1);
    QCOMPARE(refused.first().first().toString(), QString("FaderPort: Shift+Stop stops."));
    // Shift held: it stops.
    send(0, kFpShift, 127);
    QVERIFY(desk->shiftHeld(0));
    send(0, kFpStop, 127);
    send(0, kFpStop, 0);
    QCOMPARE(fired.count(), 1);
    QCOMPARE(fired.first().first().toString(), QString("ALL OFF"));
    send(0, kFpShift, 0);
    QVERIFY(!desk->shiftHeld(0));
    // The show's word: Stop needs no Shift here.
    m_doc->controlMap()->setShiftGuardStop(QStringLiteral("PreSonus FaderPort 2"), ControlMap::GuardOff);
    QVERIFY(!desk->shiftGuardsStop(0));
    send(0, kFpStop, 127);
    send(0, kFpStop, 0);
    QCOMPARE(fired.count(), 2);
    // A board with no Shift key is never guarded (the APC test profile).
    QVERIFY(!desk->shiftGuardsStop(1));
}

/* Bench 9 (build 5414): the FaderPort's Shift lit, Stop lit, and Shift+Stop
   stopped nothing -- this computer's STOP was on another board (the
   MaizeDMX beside it). A board's own STOP with its Shift held is two hands
   on purpose: it stops wherever the STOP role is. Its Stop alone still only
   says where STOP is, and the Board Log says what each press did. */
void DeskRecord_Test::theFaderPort2ShiftStopStopsWithTheStopElsewhere()
{
    D *desk = m_doc->deskRecord();
    fpPatch();
    QVERIFY(m_doc->inputOutputMap()->setInputPatch(1, m_stub->name(), QString(), 1));
    desk->rebind();
    learn(D::Stop, 1, 50);
    QCOMPARE(desk->universeOf(D::Stop), 1u);
    QVERIFY(desk->shiftGuardsStop(0));
    QSignalSpy fired(desk, &D::fired);
    QSignalSpy refused(desk, &D::refused);
    // Stop alone: says where STOP is, stops nothing.
    send(0, kFpStop, 127);
    send(0, kFpStop, 0);
    QCOMPARE(fired.count(), 0);
    QCOMPARE(refused.count(), 1);
    QVERIFY(!m_doc->outputRuleKeeper()->emergencyStopped());
    // Shift held, Stop pressed and let go, Shift let go: ALL OFF.
    send(0, kFpShift, 127);
    QVERIFY(desk->shiftHeld(0));
    send(0, kFpStop, 127);
    send(0, kFpStop, 0);
    send(0, kFpShift, 0);
    QCOMPARE(fired.count(), 1);
    QCOMPARE(fired.first().first().toString(), QString("ALL OFF"));
    const QString log = m_doc->surfaceSetup()->boardLog()->text(0);
    QVERIFY2(log.contains(QStringLiteral("Shift held (FaderPort)")), qPrintable(log));
    QVERIFY2(log.contains(QStringLiteral("STOP with Shift held: stop")), qPrintable(log));
}

/* Board Q397 A: the FaderPort's printed Stop pressed alone is an ordinary
   stop -- the running cue list is released as the Run tab's Stop does it
   (its fade out), never ALL OFF and never a Blackout. Shift + Stop is the
   emergency stop as before. In Design with nothing running a bare Stop
   does nothing and says nothing. */
void DeskRecord_Test::aBareStopReleasesTheCueListNeverTheEmergencyStop()
{
    D *desk = m_doc->deskRecord();
    fpPatch();
    QVERIFY(desk->isLive(D::Stop));
    QSignalSpy fired(desk, &D::fired);
    QSignalSpy refused(desk, &D::refused);
    QSignalSpy struck(m_doc->outputRuleKeeper(), &OutputRuleKeeper::emergencyStopStruck);

    // Design, nothing running: nothing done, nothing said.
    send(0, kFpStop, 127);
    send(0, kFpStop, 0);
    QCOMPARE(refused.count(), 0);
    QCOMPARE(fired.count(), 0);

    quint32 act2 = 0;
    const quint32 act1 = twoLists(&act2);
    const ShowTree::CueList *list = m_doc->showTree()->cueList(act1);
    QVERIFY(list != nullptr);
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(list->chaser));
    QVERIFY(chaser != nullptr);
    chaser->setFadeOutMode(Chaser::Common);
    chaser->setFadeOutSpeed(1000);
    m_doc->setMode(Doc::Operate);
    ShowControl::Request go;
    go.command = ShowControl::Go;
    go.chaser = list->chaser;
    QVERIFY(m_doc->showControl()->run(go, ShowControl::RouteRunTab));
    auto level = [this]() {
        QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
        for (Universe *u : ua)
            u->processFaders();
        const int v = ua.first()->preGMValue(0);
        m_doc->inputOutputMap()->releaseUniverses(false);
        return v;
    };
    for (int i = 0; i < 100 && level() < 255; ++i)
        tick();
    QCOMPARE(level(), 255);
    QVERIFY(chaser->isRunning());

    // Stop alone: the list released, with its fade out; the e-stop never struck.
    send(0, kFpStop, 127);
    send(0, kFpStop, 0);
    tick(2);
    QVERIFY(!m_doc->outputRuleKeeper()->emergencyStopped());
    QCOMPARE(struck.count(), 0);
    QCOMPARE(fired.count(), 0);
    QVERIFY(!m_doc->inputOutputMap()->blackout());
    QCOMPARE(refused.count(), 1);
    QCOMPARE(refused.first().first().toString(),
             QString("FaderPort: cue list released. Shift + STOP stops everything."));
    const int fading = level();
    QVERIFY2(fading > 0 && fading < 255,
             qPrintable(QString("a bare Stop cut the cue list at once (level %1), not a release").arg(fading)));
    for (int i = 0; i < 200 && level() > 0; ++i)
        tick();
    QCOMPARE(level(), 0);
    QVERIFY(!chaser->isRunning());
    QVERIFY(m_doc->surfaceSetup()->boardLog()->text(0).contains(QStringLiteral("cue list(s) released")));

    // Shift + Stop: the emergency stop, as ever.
    QVERIFY(m_doc->showControl()->run(go, ShowControl::RouteRunTab));
    tick(3);
    send(0, kFpShift, 127);
    send(0, kFpStop, 127);
    send(0, kFpStop, 0);
    send(0, kFpShift, 0);
    QCOMPARE(fired.count(), 1);
    QCOMPARE(fired.first().first().toString(), QString("ALL OFF"));
    QVERIFY(m_doc->outputRuleKeeper()->emergencyStopped());
}

/* Owner, 2026-12-23: "stop ALWAYS goes back .. should stop in place .. Shift
   back could goto beginning". The board's STOP, then PLAY: the same cue. */
void DeskRecord_Test::stopThenPlayStaysAndShiftBackGoesToTheBeginning()
{
    D *desk = m_doc->deskRecord();
    fpPatch();
    learn(D::Go, 0, kFpPlay);
    learn(D::Back, 0, 219);
    QVERIFY(desk->isLive(D::Stop));
    quint32 act2 = 0;
    const quint32 act1 = twoLists(&act2);
    m_doc->controlMap()->setRunTabList(act1);
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(m_doc->showTree()->cueList(act1)->chaser));
    QVERIFY(chaser != nullptr);
    auto press = [this](quint32 ch) {
        send(0, ch, 127);
        send(0, ch, 0);
        tick(5);
        QTest::qWait(700);          // past the double-GO guard
    };
    press(kFpPlay);
    press(kFpPlay);
    QCOMPARE(chaser->currentStepIndex(), 1);
    press(kFpStop);
    QVERIFY(!chaser->isRunning());
    press(kFpPlay);
    QVERIFY(chaser->isRunning());
    QCOMPARE(chaser->currentStepIndex(), 1);

    press(kFpStop);
    send(0, kFpShift, 127);
    press(219);
    send(0, kFpShift, 0);
    QVERIFY(!chaser->isRunning());
    press(kFpPlay);
    QCOMPARE(chaser->currentStepIndex(), 0);
}

/* Review S2 (Q397 A): a board plugged back dumps its keys' state; a STOP
   "pressed" in that dump is no bare STOP -- the running list is not
   released. GO's strict rule: a release, then a press. */
void DeskRecord_Test::aBareStopInAReplugDumpReleasesNothing()
{
    D *desk = m_doc->deskRecord();
    fpPatch();
    QVERIFY(desk->isLive(D::Stop));
    m_doc->controlMap()->setDumpWindowMs(5000);
    m_doc->controlMap()->setDumpBurstMs(50);
    quint32 act2 = 0;
    const quint32 act1 = twoLists(&act2);
    const ShowTree::CueList *list = m_doc->showTree()->cueList(act1);
    QVERIFY(list != nullptr);
    Function *chaser = m_doc->function(list->chaser);
    m_doc->setMode(Doc::Operate);
    ShowControl::Request go;
    go.command = ShowControl::Go;
    go.chaser = list->chaser;
    QVERIFY(m_doc->showControl()->run(go, ShowControl::RouteRunTab));
    tick(3);
    QVERIFY(chaser->isRunning());
    QSignalSpy refused(desk, &D::refused);

    // The board comes back and dumps Stop as "down".
    emit m_doc->inputOutputMap()->inputDeviceConnected(0, QStringLiteral("MIDI"), QStringLiteral("APC MINI"));
    QCoreApplication::processEvents();
    send(0, kFpStop, 127);
    tick(3);
    QVERIFY2(chaser->isRunning(), "a replugged board's dump released the cue list");
    QVERIFY(!m_doc->outputRuleKeeper()->emergencyStopped());
    // A real release, then a press: released.
    QTest::qWait(100);
    send(0, kFpStop, 0);
    send(0, kFpStop, 127);
    send(0, kFpStop, 0);
    tick(3);
    QVERIFY(!refused.isEmpty());
    QVERIFY2(refused.last().first().toString().contains(QStringLiteral("cue list released")),
             qPrintable(refused.last().first().toString()));
    QVERIFY(!m_doc->outputRuleKeeper()->emergencyStopped());
}

/* Review N6: Shift held on one FaderPort and Stop pressed on another is not
   the chord: the emergency stop never comes from two boards' keys. */
void DeskRecord_Test::shiftOnOneBoardAndStopOnAnotherDoNothing()
{
    D *desk = m_doc->deskRecord();
    fpPatch();
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setInputPatch(1, m_stub->name(), QString(), 1));
    QVERIFY(iom->setInputProfile(1, iom->inputPatch(0)->profileName()));
    desk->rebind();
    learn(D::Stop, 1, kFpStop);
    QCOMPARE(desk->universeOf(D::Stop), 1u);
    QSignalSpy fired(desk, &D::fired);
    send(0, kFpShift, 127);
    send(1, kFpStop, 127);
    send(1, kFpStop, 0);
    send(0, kFpShift, 0);
    QCOMPARE(fired.count(), 0);
    QVERIFY(!m_doc->outputRuleKeeper()->emergencyStopped());
}

/* Review N6: Stop needs Shift turned off on the FaderPort while this
   computer's STOP is on another board: its Stop is one key there, so it
   only says where STOP is -- no stop, no release. */
void DeskRecord_Test::stopNeedsShiftOffWithTheStopElsewhereOnlySaysWhere()
{
    D *desk = m_doc->deskRecord();
    fpPatch();
    m_doc->controlMap()->setShiftGuardStop(QStringLiteral("PreSonus FaderPort 2"), ControlMap::GuardOff);
    QVERIFY(m_doc->inputOutputMap()->setInputPatch(1, m_stub->name(), QString(), 1));
    desk->rebind();
    learn(D::Stop, 1, 50);
    QSignalSpy fired(desk, &D::fired);
    QSignalSpy refused(desk, &D::refused);
    send(0, kFpShift, 127);
    send(0, kFpStop, 127);
    send(0, kFpStop, 0);
    send(0, kFpShift, 0);
    QCOMPARE(fired.count(), 0);
    QVERIFY(!m_doc->outputRuleKeeper()->emergencyStopped());
    QCOMPARE(refused.count(), 1);
    QVERIFY2(refused.first().first().toString().contains(QStringLiteral("this computer's STOP is on")),
             qPrintable(refused.first().first().toString()));
}

void DeskRecord_Test::theFaderPort2ReleaseNeedsShift()
{
    D *desk = m_doc->deskRecord();
    ControlMap *cm = m_doc->controlMap();
    OutputRuleKeeper *rules = m_doc->outputRuleKeeper();
    m_doc->showControl()->setGoGuardMs(0);
    fpPatch();
    quint32 act2 = 0;
    cm->setRunTabList(twoLists(&act2));
    QVERIFY(desk->isLive(D::Stop) && desk->isLive(D::Go));     // seeded by the board's layout
    // No stop: GO is GO, no Shift.
    QSignalSpy fired(desk, &D::fired);
    QSignalSpy refused(desk, &D::refused);
    send(0, kFpPlay, 127);
    send(0, kFpPlay, 0);
    QCOMPARE(fired.count(), 1);
    QCOMPARE(refused.count(), 0);
    // A stop (Shift+Stop).
    send(0, kFpShift, 127);
    send(0, kFpStop, 127);
    send(0, kFpStop, 0);
    send(0, kFpShift, 0);
    tick(3);
    QVERIFY(rules->emergencyStopped());
    const int firedBefore = fired.count();
    // GO alone does not release it.
    send(0, kFpPlay, 127);
    send(0, kFpPlay, 0);
    tick(3);
    QVERIFY2(rules->emergencyStopped(), "a bare GO released the emergency stop");
    QCOMPARE(fired.count(), firedBefore);
    QCOMPARE(refused.count(), 1);
    QVERIFY(refused.first().first().toString().contains("Shift+Play"));
    // Shift+GO does.
    send(0, kFpShift, 127);
    send(0, kFpPlay, 127);
    send(0, kFpPlay, 0);
    send(0, kFpShift, 0);
    tick(3);
    QVERIFY(!rules->emergencyStopped());
    QCOMPARE(fired.count(), firedBefore + 1);
}

namespace
{
/* @p cm saved and loaded back, as a show does. */
void roundTrip(ControlMap *cm)
{
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    {
        QXmlStreamWriter w(&buf);
        w.writeStartDocument();
        QVERIFY(cm->saveXML(&w));
        w.writeEndDocument();
    }
    cm->reset();
    buf.close();
    buf.open(QIODevice::ReadOnly);
    QXmlStreamReader r(&buf);
    QVERIFY(r.readNextStartElement());
    QVERIFY(cm->loadXML(r));
}

QByteArray savedOf(ControlMap *cm)
{
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&buf);
    w.writeStartDocument();
    cm->saveXML(&w);
    w.writeEndDocument();
    return buf.data();
}

const QString kApc40 = QStringLiteral("Akai APC40 mkII");
const QString kApc64 = QStringLiteral("Akai APC64");
const QString kFp2 = QStringLiteral("PreSonus FaderPort 2");
}

/* Board Q392: "Stop needs Shift" is each board's own, saved with the show. */
void DeskRecord_Test::theShiftGuardsAreTheShowsAndKeepTheDefault()
{
    ControlMap *cm = m_doc->controlMap();
    QCOMPARE(cm->shiftGuardStopSetting(kApc64), int(ControlMap::GuardAuto));
    // Left alone, a show saves as before.
    QVERIFY(!savedOf(cm).contains("ShiftStop"));
    QVERIFY(!savedOf(cm).contains("StopGuard"));
    // Off on the APC64 only: the APC40 keeps its own default.
    cm->setShiftGuardStop(kApc64, ControlMap::GuardOff);
    cm->setShiftGuardRelease(ControlMap::GuardOn);
    QCOMPARE(cm->shiftGuardStopSetting(kApc64), int(ControlMap::GuardOff));
    QCOMPARE(cm->shiftGuardStopSetting(kApc40), int(ControlMap::GuardAuto));
    const QByteArray xml = savedOf(cm);
    QVERIFY2(xml.contains("<StopGuard Board=\"Akai APC64\" Shift=\"off\"/>"), xml.constData());
    QVERIFY2(!xml.contains("ShiftStop"), xml.constData());
    roundTrip(cm);
    QCOMPARE(cm->shiftGuardStopSetting(kApc64), int(ControlMap::GuardOff));
    QCOMPARE(cm->shiftGuardStopSetting(kApc40), int(ControlMap::GuardAuto));
    QCOMPARE(cm->shiftGuardReleaseSetting(), int(ControlMap::GuardOn));
    QCOMPARE(cm->shiftGuardStopSettings().size(), 1);
    cm->reset();
    QCOMPARE(cm->shiftGuardStopSetting(kApc64), int(ControlMap::GuardAuto));
}

/* Board Q392: a show saved before had one ShiftStop for every board. Its
   "off" goes to every board with a Shift key, so nothing changes by
   itself; a two-key board (the PMJ, the P1-M) has no such setting. */
void DeskRecord_Test::anOldShowsShiftStopGoesToEveryShiftBoard()
{
    ControlMap *cm = m_doc->controlMap();
    for (const char *word : { "off", "on" })
    {
        const QByteArray old = QByteArray("<?xml version=\"1.0\"?><ControlMap ShiftStop=\"") + word + "\"/>";
        QXmlStreamReader r(old);
        QVERIFY(r.readNextStartElement());
        QVERIFY(cm->loadXML(r));
        const int want = qstrcmp(word, "off") == 0 ? int(ControlMap::GuardOff) : int(ControlMap::GuardOn);
        for (const QString &board : { kApc40, kApc64, kFp2, QStringLiteral("Akai APC Mini mk2") })
            QVERIFY2(cm->shiftGuardStopSetting(board) == want, qPrintable(board + " " + word));
        for (const QString &board : { QStringLiteral("PMJ Black 1"), QStringLiteral("iCON P1-M") })
            QVERIFY2(cm->shiftGuardStopSetting(board) == int(ControlMap::GuardAuto), qPrintable(board));
        // Saved again, it is each board's own.
        const QByteArray xml = savedOf(cm);
        QVERIFY2(!xml.contains("ShiftStop"), xml.constData());
        QVERIFY2(xml.contains(QByteArray("<StopGuard Board=\"Akai APC64\" Shift=\"") + word + "\"/>"), xml.constData());
    }
    // A board's own word wins over the old one.
    const QByteArray mixed = "<?xml version=\"1.0\"?><ControlMap ShiftStop=\"off\">"
                             "<StopGuard Board=\"Akai APC64\" Shift=\"on\"/></ControlMap>";
    QXmlStreamReader r(mixed);
    QVERIFY(r.readNextStartElement());
    QVERIFY(cm->loadXML(r));
    QCOMPARE(cm->shiftGuardStopSetting(kApc64), int(ControlMap::GuardOn));
    QCOMPARE(cm->shiftGuardStopSetting(kApc40), int(ControlMap::GuardOff));
}

/* Board Q392: going into Operate, the boards to warn about are exactly the
   patched ones whose own default guards STOP and whose setting is off. */
void DeskRecord_Test::unguardedStopsAreTheBoardsTurnedOff()
{
    D *desk = m_doc->deskRecord();
    ControlMap *cm = m_doc->controlMap();
    fpPatch();
    QVERIFY(desk->shiftGuardsStop(0));
    QVERIFY(desk->unguardedStops().isEmpty());
    // Another board's setting off: not this one's.
    cm->setShiftGuardStop(kApc64, ControlMap::GuardOff);
    QVERIFY(desk->shiftGuardsStop(0));
    QVERIFY(desk->unguardedStops().isEmpty());
    // The FaderPort's off: it, by name, and where to turn it on.
    cm->setShiftGuardStop(kFp2, ControlMap::GuardOff);
    QCOMPARE(desk->unguardedStops(),
             QStringList() << QStringLiteral("FaderPort: STOP is one key. Connections ▸ Devices ▸ FaderPort ▸ Stop needs Shift"));
    cm->setShiftGuardStop(kFp2, ControlMap::GuardOn);
    QVERIFY(desk->unguardedStops().isEmpty());
}

void DeskRecord_Test::reviewLinesSayWhatIsReachable()
{
    D *desk = m_doc->deskRecord();
    learn(D::Stop, 0, kStop);
    learn(D::Go, 0, kGo);
    QStringList lines = ShowReview::thisComputer(m_doc);
    QCOMPARE(lines.count(), 5);         // four roles and what GO plays
    QVERIFY(lines.at(0).startsWith("STOP: APC MINI"));
    QVERIFY(lines.at(0).contains("reachable now"));
    QVERIFY(lines.at(1).startsWith("Grand Master: not set"));
    QVERIFY(lines.at(2).startsWith("GO: APC MINI"));
    QVERIFY(lines.at(4).startsWith("GO: the Run tab has no cue list"));
    QVERIFY(!desk->reviewNeedsAttention());
    QVERIFY(m_doc->inputOutputMap()->setInputPatch(0, KInputNone, QString(), QLCIOPlugin::invalidLine()));
    lines = ShowReview::thisComputer(m_doc);
    QCOMPARE(lines.at(0), QString("STOP: APC MINI is not patched in this show"));
    QVERIFY(desk->reviewNeedsAttention());
}

/* His ask, 2026-12-23: "review should only report things actionable". What
   works and what was never set is not listed; a dead STOP is, once a cause. */
void DeskRecord_Test::reviewIssuesAreOnlyWhatNeedsDoing()
{
    D *desk = m_doc->deskRecord();
    QVERIFY(desk->reviewIssues().isEmpty());
    learn(D::Stop, 0, kStop);
    learn(D::Go, 0, kGo);
    QVERIFY(desk->reviewIssues().isEmpty());
    QVERIFY(m_doc->inputOutputMap()->setInputPatch(0, KInputNone, QString(), QLCIOPlugin::invalidLine()));
    const QList<D::ReviewIssue> issues = desk->reviewIssues();
    QCOMPARE(issues.count(), 1);
    QCOMPARE(issues.first().text, QString("STOP and GO do nothing: APC MINI is not patched in this show."));
    QVERIFY(issues.first().warns);
    QVERIFY(issues.first().howToFix.contains("Patch APC MINI"));
    QCOMPARE(issues.first().jump, QString("deskroles"));
}

/*****************************************************************************
 * Review round 1
 *****************************************************************************/

void DeskRecord_Test::removingThePatchedUniverseUnbinds()
{
    D *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    // The APC on the last universe, GO learned there.
    QVERIFY(iom->setInputPatch(0, KInputNone, QString(), QLCIOPlugin::invalidLine()));
    const quint32 last = iom->universesCount() - 1;
    QVERIFY(last > 0);
    QVERIFY(iom->setInputPatch(last, m_stub->name(), QString(), 0));
    learn(D::Go, last, kGo);
    QCOMPARE(desk->universeOf(D::Go), last);
    QVERIFY(iom->isStaticControl(last, kGo));
    // That universe deleted (Connections): the GO is no longer live, and says so.
    QVERIFY(iom->removeUniverse(int(last)));
    QVERIFY2(desk->state(D::Go) != D::Live, "a GO on a deleted universe still reads live");
    QCOMPARE(desk->state(D::Go), D::NotPatched);
    QVERIFY(iom->staticControls().isEmpty());
    QVERIFY(desk->reviewNeedsAttention());
    // A universe added back and patched: live again.
    QVERIFY(iom->addUniverse());
    QVERIFY(iom->setInputPatch(iom->universesCount() - 1, m_stub->name(), QString(), 0));
    QVERIFY(desk->isLive(D::Go));
}

void DeskRecord_Test::learnNeverTakesAFaderPulledToZero()
{
    D *desk = m_doc->deskRecord();
    QSignalSpy refused(desk, &D::learnRefused);
    // GO, no profile: a CC fader pulled down to 0 is refused, and stays refused.
    QVERIFY(desk->learn(D::Go));
    for (int v : { 5, 4, 3, 2, 1, 0 })
        send(0, kGm, uchar(v));
    QVERIFY(refused.count() >= 1);
    QVERIFY2(!desk->isSet(D::Go), "GO was learned on a fader pulled to 0");
    QVERIFY(desk->isLearning());
    // A button after it is still taken.
    send(0, kGo, 127);
    send(0, kGo, 0);
    QVERIFY(desk->isSet(D::Go));
    QCOMPARE(desk->binding(D::Go).channel, kGo);

    // STOP, no profile: 3, 2, 1, 0, 1 on a fader is no press, release, press.
    QVERIFY(desk->learn(D::Stop));
    for (int v : { 3, 2, 1, 0, 1 })
        send(0, kGm, uchar(v));
    QVERIFY2(!desk->isSet(D::Stop), "STOP was learned on a fader");
    desk->cancelLearn();
}

void DeskRecord_Test::anOpenLearnEndsAndTheDeskStillWorks()
{
    D *desk = m_doc->deskRecord();
    learn(D::Go, 0, kGo);
    QSignalSpy refused(desk, &D::refused);
    QSignalSpy cancelled(desk, &D::learnCancelled);
    // A learn of Back open: the desk's GO still GOes (here: says the Run tab has no list).
    QVERIFY(desk->learn(D::Back));
    send(0, kGo, 127);
    send(0, kGo, 0);
    QCOMPARE(refused.count(), 1);
    QVERIFY(refused.first().first().toString().contains("Run tab"));
    QVERIFY(desk->isLearning());
    QVERIFY(!desk->isSet(D::Back));
    // Going to Operate ends it, in words.
    m_doc->setMode(Doc::Operate);
    QVERIFY(!desk->isLearning());
    QCOMPARE(cancelled.count(), 1);
    QVERIFY(cancelled.first().first().toString().contains("Operate"));
    m_doc->setMode(Doc::Design);
    // A show loaded ends it.
    QVERIFY(desk->learn(D::Back));
    emit m_doc->loaded();
    QVERIFY(!desk->isLearning());
    QCOMPARE(cancelled.count(), 2);
    // Left alone, it ends by itself; nothing pressed later is taken.
    desk->setLearnTimeoutMs(50);
    QVERIFY(desk->learn(D::Back));
    QTRY_VERIFY(!desk->isLearning());
    QCOMPARE(cancelled.count(), 3);
    QVERIFY(cancelled.last().first().toString().contains("nothing was pressed"));
    send(0, kBack, 127);
    send(0, kBack, 0);
    QVERIFY(!desk->isSet(D::Back));
    // cancelLearn() says nothing.
    desk->setLearnTimeoutMs(30000);
    QVERIFY(desk->learn(D::Back));
    desk->cancelLearn();
    QCOMPARE(cancelled.count(), 4);
    QVERIFY(cancelled.last().first().toString().isEmpty());
}

void DeskRecord_Test::learnRefusesTheShowsEmergencyStop()
{
    D *desk = m_doc->deskRecord();
    ControlMap *cm = m_doc->controlMap();
    const quint32 red = 210;
    cm->setBinding({ 0, red, ControlMap::emergencyStop(), ControlMap::Toggle });
    QSignalSpy refused(desk, &D::learnRefused);
    for (D::Role r : { D::Go, D::Back, D::GrandMaster })
    {
        refused.clear();
        QVERIFY(desk->learn(r));
        send(0, red, 127);
        send(0, red, 0);
        send(0, red, 60);
        send(0, red, 90);
        QVERIFY2(!desk->isSet(r), qPrintable(D::roleName(r)));
        QVERIFY(refused.count() >= 1);
        QVERIFY(refused.first().first().toString().contains("the show's emergency stop"));
        desk->cancelLearn();
    }
    QVERIFY(cm->deskBlocked().isEmpty());
    // The desk's own STOP may share it: both stop.
    QVERIFY(desk->learn(D::Stop));
    send(0, red, 127);
    send(0, red, 0);
    send(0, red, 127);
    send(0, red, 0);
    QVERIFY(desk->isSet(D::Stop));
}

void DeskRecord_Test::reLearnedGrandMasterPicksUp()
{
    D *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    qint64 now = 10000;
    desk->setClock([&now]() { return now; });
    learn(D::GrandMaster, 0, kGm);
    iom->setGrandMasterValue(255);
    // Fader A brought to the master: it follows.
    send(0, kGm, 255);
    send(0, kGm, 250);
    QCOMPARE(int(iom->grandMasterValue()), 250);
    send(0, kGm, 255);
    QVERIFY(!desk->grandMasterWaiting());
    // Re-learned on fader B, near the bottom: the stage stays at 100 % and the hint says so.
    const quint32 faderB = kGm + 1;
    QVERIFY(desk->learn(D::GrandMaster));
    send(0, faderB, 10);
    send(0, faderB, 20);
    QCOMPARE(desk->binding(D::GrandMaster).channel, faderB);
    send(0, faderB, 21);
    QVERIFY2(iom->grandMasterValue() == 255, "a re-learned GM fader jumped the master");
    QVERIFY(desk->grandMasterWaiting());
    QVERIFY(desk->grandMasterHint().contains("100 %"));
    // Brought up through the master: picked up.
    send(0, faderB, 254);
    send(0, faderB, 200);
    QCOMPARE(int(iom->grandMasterValue()), 200);
    QVERIFY(!desk->grandMasterWaiting());
    // A pull to 0 is never held back.
    QVERIFY(desk->learn(D::GrandMaster));
    send(0, kGm, 30);
    send(0, kGm, 40);
    send(0, kGm, 0);
    QCOMPARE(int(iom->grandMasterValue()), 0);
}

/*****************************************************************************
 * Review round 2
 *****************************************************************************/

void DeskRecord_Test::patchUndoIsForgottenWithTheShow()
{
    D *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    learn(D::Go, 0, kGo);
    QVERIFY(iom->setInputPatch(0, m_stub->name(), QString(), 1));
    QCOMPARE(desk->patchIt(), 1u);
    QVERIFY(desk->canUndoPatch());
    // Another show loaded: its patch is never undone by this one's Patch It.
    QSignalSpy changed(desk, &D::changed);
    const quint32 count = iom->universesCount();
    emit m_doc->loaded();
    QVERIFY2(!desk->canUndoPatch(), "Patch It's Undo outlived its show");
    QVERIFY(changed.count() >= 1);
    QVERIFY(!desk->undoPatchIt());
    QVERIFY(iom->inputPatch(1) != nullptr);
    QCOMPARE(iom->universesCount(), count);
    // A show cleared forgets it too.
    QVERIFY(iom->setInputPatch(1, KInputNone, QString(), QLCIOPlugin::invalidLine()));
    QCOMPARE(desk->patchIt(), 1u);
    QVERIFY(desk->canUndoPatch());
    emit m_doc->cleared();
    QVERIFY(!desk->canUndoPatch());
}

void DeskRecord_Test::grandMasterRearmsOnlyForItsOwnDevice()
{
    D *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    qint64 now = 10000;
    desk->setClock([&now]() { return now; });
    learn(D::GrandMaster, 0, kGm);
    iom->setGrandMasterValue(255);
    send(0, kGm, 255);
    send(0, kGm, 250);
    QCOMPARE(int(iom->grandMasterValue()), 250);
    // Another device came back on another universe (a pad): the fade goes on.
    emit iom->inputDeviceConnected(1, m_stub->name(), "nanoKONTROL2");
    now += 100;
    send(0, kGm, 240);
    QVERIFY2(iom->grandMasterValue() == 240, "another device's replug froze the desk GM");
    send(0, kGm, 200);
    QCOMPARE(int(iom->grandMasterValue()), 200);
    QVERIFY(!desk->grandMasterWaiting());
    // Its own device came back: it waits to pick up (Q316).
    emit iom->inputDeviceConnected(0, m_stub->name(), "APC MINI");
    now += 100;
    send(0, kGm, 120);
    QCOMPARE(int(iom->grandMasterValue()), 200);
}

void DeskRecord_Test::plugInAndOutSayChanged()
{
    D *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    learn(D::Go, 0, kGo);
    QVERIFY(iom->setInputPatch(0, KInputNone, QString(), QLCIOPlugin::invalidLine()));
    QCOMPARE(desk->state(D::Go), D::NotPatched);
    QSignalSpy changed(desk, &D::changed);
    // Unplugged (no universe before or after): still a change of what it says.
    m_stub->m_lineNames = QStringList() << "nanoKONTROL2";
    desk->rebind();
    QCOMPARE(desk->state(D::Go), D::NotConnected);
    QCOMPARE(changed.count(), 1);
    // Plugged in again: Patch It can help now.
    m_stub->m_lineNames = QStringList() << "APC MINI" << "nanoKONTROL2";
    desk->rebind();
    QCOMPARE(desk->state(D::Go), D::NotPatched);
    QCOMPARE(changed.count(), 2);
    // Nothing moved: nothing said.
    desk->rebind();
    QCOMPARE(changed.count(), 2);
}

void DeskRecord_Test::aLostStopReleaseNeverSwallowsTheNextPress()
{
    D *desk = m_doc->deskRecord();
    qint64 now = 10000;
    desk->setClock([&now]() { return now; });
    // STOP learned, the release of its second press lost (a cable pulled).
    QVERIFY(desk->learn(D::Stop));
    send(0, kStop, 127);
    send(0, kStop, 0);
    send(0, kStop, 127);
    QVERIFY(desk->isSet(D::Stop));
    QSignalSpy fired(desk, &D::fired);
    // A second of quiet later, a press is a press.
    now += 1500;
    send(0, kStop, 127);
    QCOMPARE(fired.count(), 1);
    QCOMPARE(fired.first().first().toString(), QString("ALL OFF"));
    send(0, kStop, 0);

    // Learned again on another button: the held press repeating at once is
    // still the learn's; the value after it is a real press.
    const quint32 other = kStop + 5;
    QVERIFY(desk->learn(D::Stop));
    send(0, other, 127);
    send(0, other, 0);
    send(0, other, 127);
    QCOMPARE(desk->binding(D::Stop).channel, other);
    fired.clear();
    send(0, other, 127);
    QCOMPARE(fired.count(), 0);
    send(0, other, 127);
    QCOMPARE(fired.count(), 1);
}

void DeskRecord_Test::learnPressesFireNothingOfTheShows()
{
    D *desk = m_doc->deskRecord();
    ControlMap *cm = m_doc->controlMap();
    InputOutputMap *iom = m_doc->inputOutputMap();
    Scene *s = scene("Warm");
    const quint32 ch = 220;
    cm->setBinding({ 0, ch, ControlMap::function(s->id()), ControlMap::Toggle });
    QList<int> heard;
    connect(iom, &InputOutputMap::showInputValueChanged, this,
            [&heard, ch](quint32 u, quint32 c, uchar v) { if (u == 0 && c == ch) heard << v; });
    // STOP learned on the scene's control: press, release, press.
    QVERIFY(desk->learn(D::Stop));
    send(0, ch, 127);
    tick();
    QVERIFY2(!s->isRunning(), "a learn press fired the show's trigger");
    send(0, ch, 0);
    send(0, ch, 127);
    tick();
    QVERIFY(desk->isSet(D::Stop));
    QVERIFY(!s->isRunning());
    send(0, ch, 0);
    for (int v : heard)
        QVERIFY2(v == 0, "a show listener heard a learn press");
    QVERIFY(!iom->deskLearning());

    // GO learned the same way; once done, the show's controls work again.
    QVERIFY(desk->learn(D::Go));
    QVERIFY(iom->deskLearning());
    send(0, kGo, 127);
    send(0, kGo, 0);
    QVERIFY(desk->isSet(D::Go));
    QVERIFY(!iom->deskLearning());
    heard.clear();
    send(0, ch + 1, 64);
    QVERIFY(desk->learn(D::Back));
    desk->cancelLearn();
    QVERIFY(!iom->deskLearning());
}

void DeskRecord_Test::aGrandMasterMadeLiveWaitsToPickUp()
{
    D *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    qint64 now = 10000;
    desk->setClock([&now]() { return now; });
    learn(D::GrandMaster, 0, kGm);
    iom->setGrandMasterValue(255);
    send(0, kGm, 255);
    QVERIFY(!desk->grandMasterWaiting());

    // Ticked off and on again, its fader parked at 20 %: the stage stays.
    QVERIFY(desk->setOn(D::GrandMaster, false));
    QVERIFY(desk->setOn(D::GrandMaster, true));
    send(0, kGm, 50);
    QVERIFY2(iom->grandMasterValue() == 255, "the On tick jumped the master");
    QVERIFY(desk->grandMasterWaiting());
    send(0, kGm, 253);
    send(0, kGm, 255);
    QVERIFY(!desk->grandMasterWaiting());

    // Another fader set (as an import does): it waits too.
    const quint32 faderB = kGm + 1;
    D::Binding b = desk->binding(D::GrandMaster);
    b.channel = faderB;
    QVERIFY(desk->setBinding(D::GrandMaster, b));
    send(0, faderB, 50);
    QCOMPARE(int(iom->grandMasterValue()), 255);
    send(0, faderB, 255);
    QVERIFY(!desk->grandMasterWaiting());
    QTemporaryDir dir;
    const QString file = dir.filePath("desk.qlcdesk");
    QVERIFY(desk->exportTo(file));
    b.channel = kGm;
    QVERIFY(desk->setBinding(D::GrandMaster, b));
    send(0, kGm, 255);
    QVERIFY(!desk->grandMasterWaiting());
    // The import brings fader B back, parked low: the stage stays.
    QVERIFY(desk->importFrom(file));
    QCOMPARE(desk->binding(D::GrandMaster).channel, faderB);
    send(0, faderB, 20);
    QVERIFY2(iom->grandMasterValue() == 255, "an imported GM fader jumped the master");
    // A pull to 0 is never held back.
    send(0, faderB, 0);
    QCOMPARE(int(iom->grandMasterValue()), 0);
}

/* Phase R: a key really held across the replug (aftertouch, a trigger
   axis used as GO) keeps resending non-zero. The dump's press is ignored,
   and the key counts as held: a resend after the window is still that one
   press, never a GO; a release then a press is. */
void DeskRecord_Test::aKeyHeldAcrossAReplugGoesOnlyAfterARelease()
{
    D *desk = m_doc->deskRecord();
    ControlMap *cm = m_doc->controlMap();
    InputOutputMap *iom = m_doc->inputOutputMap();
    m_doc->showControl()->setGoGuardMs(0);
    quint32 act2 = 0;
    const quint32 act1 = twoLists(&act2);
    cm->setRunTabList(act1);
    learn(D::Go, 0, kGo);
    learn(D::Back, 0, kBack);
    cm->setDumpWindowMs(cm->dumpBurstMs() + 150);
    QSignalSpy fired(desk, &D::fired);

    emit iom->inputDeviceDisconnected(0, m_stub->name(), "APC MINI");
    emit iom->inputDeviceConnected(0, m_stub->name(), "APC MINI");
    QVERIFY(desk->isLive(D::Go) && desk->isLive(D::Back));
    // Held through the replug: the dump's press, then resends past the window.
    send(0, kGo, 127);
    send(0, kBack, 127);
    QTest::qWait(cm->dumpBurstMs() + 50);
    send(0, kGo, 127);
    QTest::qWait(200);
    send(0, kGo, 127);
    send(0, kBack, 127);
    send(0, kGo, 127);
    QVERIFY2(fired.isEmpty(), qPrintable(fired.isEmpty() ? QString()
                                        : "a held key's resend GOed: " + fired.first().first().toString()));
    // A release, then a press: one GO each time.
    send(0, kGo, 0);
    send(0, kGo, 127);
    QCOMPARE(fired.count(), 1);
    QCOMPARE(fired.last().first().toString(), QString("GO Act 1"));
    send(0, kGo, 127);
    QCOMPARE(fired.count(), 1);
    send(0, kGo, 0);
    send(0, kGo, 127);
    QCOMPARE(fired.count(), 2);
    send(0, kGo, 0);
    send(0, kBack, 0);
    cm->setDumpWindowMs(500);
}

void DeskRecord_Test::aPortDumpAsAShowLoadsNeverMovesTheGrandMaster()
{
    /* Q316: a real load opens the desk's port while it reads the show (the
       IOMap first) and the app paints between items (App::slotLoadProgress):
       the box's dump of a parked fader (0) must not black the stage out. */
    D *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    qint64 now = 10000;
    desk->setClock([&now]() { return now; });
    learn(D::GrandMaster, 0, kGm);
    send(0, kGm, 255);
    iom->setGrandMasterValue(255);
    QVERIFY(desk->isLive(D::GrandMaster));
    // Enough fixtures after the IOMap for the load to say its progress.
    for (int i = 0; i < 24; ++i)
    {
        Fixture *fxi = new Fixture(m_doc);
        fxi->setName(QString("Par %1").arg(i + 1));
        fxi->setAddress(quint32(10 + i));
        fxi->setUniverse(0);
        fxi->setChannels(1);
        m_doc->addFixture(fxi);
    }
    QByteArray show;
    {
        QBuffer buf(&show);
        QVERIFY(buf.open(QIODevice::WriteOnly));
        QXmlStreamWriter w(&buf);
        w.writeStartDocument();
        QVERIFY(m_doc->saveXML(&w));
        w.writeEndDocument();
    }
    QVERIFY(show.contains("APC MINI"));

    // The box dumps its GM fader, parked at 0, the moment its port opens.
    m_stub->m_dumpOnOpen[0] = { qMakePair(kGm, uchar(0)) };
    int painted = 0;
    // As the app: it paints while it loads, and the universes flush their input.
    QMetaObject::Connection c = connect(m_doc, &Doc::loadProgress, this, [&]() {
        ++painted;
        iom->flushInputs();
        QCoreApplication::processEvents();
    });
    auto done = qScopeGuard([&]() { disconnect(c); m_stub->m_dumpOnOpen.clear(); });
    m_doc->clearContents();
    QCOMPARE(int(iom->grandMasterValue()), 255);
    QXmlStreamReader xml(show);
    QVERIFY(xml.readNextStartElement());
    QVERIFY(m_doc->loadXML(xml));
    QVERIFY2(painted > 0, "the load never said its progress (the dump was never heard mid-load)");
    iom->flushInputs();
    QCoreApplication::processEvents();
    QVERIFY(desk->isLive(D::GrandMaster));
    QVERIFY2(iom->grandMasterValue() == 255, "the desk's dump as the show loaded blacked the stage out");

    // After the window, a pull to 0 by hand applies at once.
    now += 600;
    send(0, kGm, 0);
    QCOMPARE(int(iom->grandMasterValue()), 0);
}

void DeskRecord_Test::aPortDumpOnPatchItNeverMovesTheGrandMaster()
{
    // Q316: Patch It opens the desk's port: its dump is no hand on the fader.
    D *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    qint64 now = 10000;
    desk->setClock([&now]() { return now; });
    learn(D::GrandMaster, 0, kGm);
    send(0, kGm, 255);
    iom->setGrandMasterValue(255);
    // A show that patches the other box, not the APC.
    QVERIFY(iom->setInputPatch(0, m_stub->name(), QString(), 1));
    QCOMPARE(desk->state(D::GrandMaster), D::NotPatched);
    m_stub->m_dumpOnOpen[0] = { qMakePair(kGm, uchar(0)) };
    auto done = qScopeGuard([&]() { m_stub->m_dumpOnOpen.clear(); });
    now += 5000;
    QCOMPARE(desk->patchIt(), 1u);
    QVERIFY(desk->isLive(D::GrandMaster));
    iom->flushInputs();
    QCoreApplication::processEvents();
    QVERIFY2(iom->grandMasterValue() == 255, "Patch It's port dump blacked the stage out");
    // A hand on it after the window: down to 0 at once.
    now += 600;
    send(1, kGm, 0);
    QCOMPARE(int(iom->grandMasterValue()), 0);
}

void DeskRecord_Test::passthroughUniverseIsNotLive()
{
    D *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    learn(D::Go, 0, kGo);
    // Patch It never picks a universe passing its input through to DMX.
    QVERIFY(iom->setInputPatch(0, m_stub->name(), QString(), 1));
    iom->setUniversePassthrough(1, true);
    QCOMPARE(desk->state(D::Go), D::NotPatched);
    const quint32 u = desk->patchIt();
    QVERIFY2(u != 1u, "Patch It patched the desk to a passthrough universe");
    QCOMPARE(u, 2u);
    QVERIFY(desk->isLive(D::Go));
    QVERIFY(desk->undoPatchIt());
    // Patched there by hand: not live (the desk would never hear it), and says why.
    QSignalSpy changed(desk, &D::changed);
    QVERIFY(iom->setInputPatch(1, m_stub->name(), QString(), 0));
    QVERIFY2(changed.count() >= 1, "on a passthrough universe now, but the chip was never told");
    QVERIFY(desk->state(D::Go) != D::Live);
    QVERIFY(desk->isOnPassthrough(D::Go));
    QVERIFY(desk->stateText(D::Go).contains("passes its input through"));
    QVERIFY(iom->staticControls().isEmpty());
    QVERIFY(desk->missingDevices().isEmpty());
    QCOMPARE(desk->patchIt(), 0xFFFFFFFFu);
    // Passthrough off: live there.
    iom->setUniversePassthrough(1, false);
    QCOMPARE(desk->universeOf(D::Go), 1u);
}

/* Phase R on this computer's desk: a device that came back dumps its state,
   and the desk's STOP, GO and Back judge it by the Control Map's own rules
   (one rule, never a copy). Before, forgetHeld() made the dump's first
   non-zero a fresh press: a replug GOed, or blacked the show out. */
void DeskRecord_Test::aReplugDumpPressesNothingOfTheDesk()
{
    D *desk = m_doc->deskRecord();
    ControlMap *cm = m_doc->controlMap();
    InputOutputMap *iom = m_doc->inputOutputMap();
    m_doc->showControl()->setGoGuardMs(0);
    quint32 act2 = 0;
    const quint32 act1 = twoLists(&act2);
    cm->setRunTabList(act1);
    learn(D::Stop, 0, kStop);
    learn(D::Go, 0, kGo);
    learn(D::Back, 0, kBack);
    cm->setDumpWindowMs(5000);          // never over while the test runs
    QSignalSpy fired(desk, &D::fired);
    QSignalSpy ignored(cm, &ControlMap::stateDumpIgnored);
    auto replug = [&]() {
        emit iom->inputDeviceDisconnected(0, m_stub->name(), "APC MINI");
        emit iom->inputDeviceConnected(0, m_stub->name(), "APC MINI");
        QVERIFY(desk->isLive(D::Stop) && desk->isLive(D::Go));
    };
    auto sendAll = [&](quint32 channel, const QList<int> &values) {
        for (int v : values)
            send(0, channel, uchar(v));
    };

    // The STOP at rest, then the dump's press (either shape): no ALL OFF.
    replug();
    sendAll(kStop, { 0, 127 });
    QCOMPARE(fired.count(), 0);
    QCOMPARE(ignored.count(), 1);
    QCOMPARE(ignored.last().at(2).toString(), QString("STOP"));
    replug();
    sendAll(kStop, { 0, 127, 0 });
    QCOMPARE(fired.count(), 0);

    // GO and Back: the dump's "pressed" ({127}, and OpenDeck's {0, 127, 0}) GOes nothing.
    replug();
    sendAll(kGo, { 127 });
    sendAll(kBack, { 0, 127, 0 });
    QCOMPARE(fired.count(), 0);
    replug();
    sendAll(kGo, { 0, 127, 0 });
    QCOMPARE(fired.count(), 0);
    QVERIFY2(ignored.last().at(2).toString() == QString("this computer's GO"),
             qPrintable(ignored.last().at(2).toString()));
    // 300 ms on, a release and a press: one GO.
    QTest::qWait(300);
    send(0, kGo, 0);
    send(0, kGo, 127);
    QCOMPARE(fired.count(), 1);
    QCOMPARE(fired.last().first().toString(), QString("GO Act 1"));
    send(0, kGo, 0);

    // The STOP's first value a press: ALL OFF once (an extra one beats a missed one).
    replug();
    sendAll(kStop, { 127 });
    QCOMPARE(fired.count(), 2);
    QCOMPARE(fired.last().first().toString(), QString("ALL OFF"));
    send(0, kStop, 0);
    cm->setDumpWindowMs(500);
}

QTEST_MAIN(DeskRecord_Test)
