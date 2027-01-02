/*
  Q Light Controller Plus
  surfacesim_test.cpp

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

#include <QtTest>
#include <QTimer>
#include <QElapsedTimer>
#include <QSignalSpy>
#include <QScopeGuard>
#include <tuple>
#include <cmath>
#include <QSettings>
#include <QDateTime>
#include <QDir>
#include <QBuffer>
#include <QXmlStreamWriter>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "surfacesim_test.h"
#include "show.h"
#include "track.h"
#include "speedmasters.h"
#include "boardtransport.h"
#include "fixturerest.h"
#include <algorithm>
#include "encoderbank.h"
#include "simmididevice.h"
#include "simopendeck.h"
#include "simapc64.h"
#include "qlcinputchannel.h"
#include "surfacesetup.h"
#include "surfaceautopatch.h"
#include "surfaceboardlog.h"
#include "outputpatch.h"
#include "opendecklink.h"
#include "controllerkeepalive.h"
#include "programmercontroller.h"
#include "boardcueedit.h"
#include "refinesession.h"
#include "qlcchannel.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "surfacescenarios.h"
#include "surfacescript.h"
#include "gamepadlayout.h"
#include "hidprofile.h"
#include "controlmap.h"
#include "groupmasters.h"
#include "deskrecord.h"
#include "venuecorrections.h"
#include "programmercontroller.h"
#include "surfacelayout.h"
#include "surfacelamps.h"
#include "blackoutkeyguard.h"
#include "pageset.h"
#include "surfacepages.h"
#include <QTemporaryDir>
#include <QRegularExpression>
#include <memory>
#include <vector>
#include "showtreecontroller.h"
#include "../common/steppedshow.h"
#include "layerrides.h"
#include "outputrulekeeper.h"
#include "fixturegroup.h"
#include "qlcpalette.h"
#include "genericfader.h"
#include "fadechannel.h"
#include "universe.h"
#include <QThread>
#include <atomic>
#include "qlccapability.h"
#include "showcontrol.h"
#include "showoperate.h"
#include "teachingsettings.h"
#include "mastertimer.h"
#include "functionparent.h"
#include "fixture.h"
#include "monitorproperties.h"
#include "stagetarget.h"
#include "scene.h"
#include "qlcfile.h"
#include "doc.h"

namespace
{
const QString kPmj = QStringLiteral("PMJ Black 1");
const quint32 kGo = 32896, kBack = 32907, kMaster = 32768, kFavorites = 32944;

QString profileDir()
{
    return QStringLiteral(QLC_TEST_RESOURCE_ROOT) + QStringLiteral("inputprofiles/");
}

QString pmjFile()
{
    return profileDir() + QStringLiteral("PMJ-Black-1.qxi");
}

/* The profile in @p file, as the map holds it (loaded into it if not). */
QLCInputProfile *mapProfile(Doc *doc, const QString &file)
{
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

/* A control with a <Feedback> (QLCInputChannel::saveXML()'s rule). */
bool hasLamp(const QLCInputChannel *ich)
{
    return ich->type() == QLCInputChannel::Button && (ich->lowerValue() != 0 || ich->upperValue() != UCHAR_MAX);
}

QString hex(const QByteArray &b)
{
    return QString::fromLatin1(b.toHex(' '));
}

/* A cue list of two cues on one dimmer, the Run tab's (its GO has a cue to play). */
quint32 runList(Doc *doc)
{
    Fixture *fxi = new Fixture(doc);
    fxi->setName(QStringLiteral("Dim"));
    fxi->setAddress(0);
    fxi->setUniverse(0);
    fxi->setChannels(1);
    doc->addFixture(fxi);
    FixtureGroup *g = new FixtureGroup(doc);
    g->setName(QStringLiteral("All"));
    doc->addFixtureGroup(g);
    g->assignFixture(fxi->id());
    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer, doc);
    full->setName(QStringLiteral("Full"));
    full->setValue(255);
    doc->addPalette(full);
    ShowTreeController *st = doc->showTree();
    const quint32 prod = st->addProduction(QStringLiteral("Show"));
    const quint32 list = st->addCueList(prod, QStringLiteral("Main"));
    for (int i = 0; i < 2; ++i)
    {
        ShowTree::Target t;
        t.groups << g->id();
        const quint32 c = st->addCue(list, i - 1, QStringLiteral("Cue %1").arg(i + 1));
        st->setLayerLook(c, st->addLayer(c, t), st->lookForPalette(full->id()));
    }
    doc->controlMap()->setRunTabList(list);
    return list;
}

/* This computer's desk role @p role on @p dev's @p channel. */
/* A board with no drawing (the APC mini mk1) has its profile's GO, Back,
   STOP and Grand Master learned on first patch (Surfaces S3a, Q435): a test
   that sets the desk up by hand starts from none. */
void deskClear(Doc *doc)
{
    for (DeskRecord::Role r : DeskRecord::roles())
        doc->deskRecord()->clear(r);
}

bool deskOn(Doc *doc, DeskRecord::Role role, quint32 universe, const QString &device, quint32 channel)
{
    DeskRecord *desk = doc->deskRecord();
    DeskRecord::Binding b;
    b.identity = desk->identityOfUniverse(universe);
    b.device = device;
    b.plugin = QStringLiteral("MIDI");
    b.channel = channel;
    b.control = QStringLiteral("#%1").arg(channel);
    return desk->setBinding(role, b) && desk->isLive(role);
}

void settle(int ms = 0)
{
    for (int i = 0; i < 3; ++i)
    {
        QCoreApplication::sendPostedEvents();
        QCoreApplication::processEvents();
    }
    if (ms > 0)
        QTest::qWait(ms);
}

/* The HID plugin's profile describing the same pad as a .qxi, by vendor. */
QString hidProfileFor(const QLCInputProfile *p)
{
    const QString m = p->manufacturer().toLower();
    if (m.contains(QLatin1String("sony")))
        return QStringLiteral("playstation.qxhid");
    if (m.contains(QLatin1String("microsoft")))
        return QStringLiteral("xbox.qxhid");
    return QString();
}
}

void SurfaceSim_Test::initTestCase()
{
    // This computer's desk is kept in the settings: the test's own, never the user's.
    QVERIFY(m_settings.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settings.path());
    QVERIFY(m_backups.isValid());
    SurfaceSetup::setBackupDir(m_backups.path());
}

void SurfaceSim_Test::init()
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
    m_stub->m_feedbackParams.clear();
    m_stub->m_feedbackLines.clear();
    m_stub->m_lineNames.clear();
}

void SurfaceSim_Test::cleanup()
{
    m_doc->showControl()->setRunHandler(ShowControl::RunHandler());
    for (Function *f : m_doc->functions())
        f->stop(FunctionParent::master());
    m_doc->masterTimer()->timerTick();
    QCoreApplication::processEvents();
    m_stub->m_lineNames.clear();
    m_stub->m_linesAreHardware = false;
    m_stub->m_networkDmx = true;
    m_stub->m_showControlSent.clear();
    m_stub->m_onShowControl = nullptr;
    m_stub->m_onRescan = nullptr;
    delete m_doc;
    m_doc = nullptr;
    m_stub = nullptr;
    QSettings().remove(DeskRecord::settingsGroup());
    QSettings().remove(QStringLiteral("surfacesetup"));
    // Each test's backups are its own.
    QDir(m_backups.path()).removeRecursively();
    QDir().mkpath(m_backups.path());
}

void SurfaceSim_Test::theBoardSpeaksMidi()
{
    QVERIFY(mapProfile(m_doc, pmjFile()) != nullptr);
    InputOutputMap *iom = m_doc->inputOutputMap();
    SimMidiDevice pmj(m_doc, m_stub, kPmj, 0, kPmj);
    QVERIFY2(pmj.plug(), qPrintable(pmj.lastError()));
    QCOMPARE(pmj.line(), 0);
    QCOMPARE(iom->inputPatch(0)->profileName(), kPmj);

    // The PMJ's own messages: MIDI channel 9, Go is note 0, Master is CC 0.
    QCOMPARE(hex(SimMidiDevice::bytesFor(kGo, 127)), QStringLiteral("98 00 7f"));
    QCOMPARE(hex(SimMidiDevice::bytesFor(kGo, 0)), QStringLiteral("88 00 00"));
    QCOMPARE(hex(SimMidiDevice::bytesFor(kMaster, 64)), QStringLiteral("b8 00 40"));
    QCOMPARE(hex(SimMidiDevice::bytesFor(kBack, 127)), QStringLiteral("98 0b 7f"));

    QSignalSpy in(iom, &InputOutputMap::inputValueChanged);
    QVERIFY(pmj.noteOn(9, 0, 127));
    QCOMPARE(pmj.decoded().last(), qMakePair(kGo, uchar(255)));
    QVERIFY(pmj.noteOff(9, 0));
    QCOMPARE(pmj.decoded().last(), qMakePair(kGo, uchar(0)));
    QVERIFY(pmj.cc(9, 0, 64));
    QCOMPARE(pmj.decoded().last(), qMakePair(kMaster, uchar(128)));
    // Through the patch and its flush, where the app listens: universe 1.
    QList<QPair<quint32, int>> heard;
    for (const QList<QVariant> &a : std::as_const(in))
        if (a.at(0).toUInt() == 0)
            heard << qMakePair(a.at(1).toUInt(), a.at(2).toInt());
    QVERIFY2(heard.contains(qMakePair(kGo, 255)) && heard.contains(qMakePair(kGo, 0))
             && heard.contains(qMakePair(kMaster, 128)), qPrintable(QString::number(heard.size())));

    // A note on the wrong MIDI channel is another control: not Go.
    QVERIFY(pmj.noteOn(1, 0, 127));
    QCOMPARE(pmj.decoded().last().first, quint32(128));

    // By name, in the profile's words; a control it does not have fails here.
    QVERIFY(pmj.press(QStringLiteral("Go")));
    QCOMPARE(pmj.decoded().last(), qMakePair(kGo, uchar(255)));
    QVERIFY(pmj.release(QStringLiteral("go")));
    QVERIFY(!pmj.press(QStringLiteral("Gp")));
    QVERIFY2(pmj.lastError().contains(QStringLiteral("'Gp'")), qPrintable(pmj.lastError()));
    QVERIFY(!pmj.raw(QByteArray::fromHex("00 7f")));      // no status byte

    // Out: what MidiPlugin writes for the app's feedback, and the lamp it lights.
    pmj.takeOutput();
    QVERIFY(iom->sendFeedBack(0, kGo, 254, QVariant()));
    const QList<SimMidiDevice::Out> out = pmj.takeOutput();
    QCOMPARE(out.size(), 1);
    QCOMPARE(hex(out.first().midi), QStringLiteral("98 00 7f"));
    QCOMPARE(pmj.lamp(QStringLiteral("Go")), 127);
    QVERIFY(iom->sendFeedBack(0, kGo, 0, QVariant()));
    QCOMPARE(pmj.lamp(kGo), 0);
    QCOMPARE(pmj.lamp(QStringLiteral("Back")), -1);      // never sent one

    // Unplugged: the system no longer lists it, and its patch waits offline.
    QVERIFY(pmj.unplug());
    QVERIFY(iom->inputPatch(0) == nullptr);
    QVERIFY(!pmj.press(QStringLiteral("Go")));
    QVERIFY(pmj.replug());
    QTRY_VERIFY(iom->inputPatch(0) != nullptr);
    QCOMPARE(iom->inputPatch(0)->profileName(), kPmj);
}

void SurfaceSim_Test::aScriptPlaysAsThePersonDidIt()
{
    QVERIFY(mapProfile(m_doc, pmjFile()) != nullptr);
    SimMidiDevice pmj(m_doc, m_stub, kPmj, 0, kPmj);
    QVERIFY2(pmj.plug(), qPrintable(pmj.lastError()));
    pmj.setTimeScale(0);    // as fast as the machine is

    SurfaceScript s;
    QVERIFY2(s.parse("# Go tapped, then the Master up\n"
                     "{\"ev\":\"tap\",\"control\":\"Go\",\"hold_ms\":120}\n"
                     "{\"ev\":\"ramp\",\"control\":\"Master\",\"from\":0,\"to\":127,\"ms\":20}\n"),
             qPrintable(s.error()));
    QCOMPARE(s.size(), 2);
    QVERIFY2(s.play(&pmj), qPrintable(s.error()));
    const QList<QPair<quint32, uchar>> want = {
        { kGo, 255 }, { kGo, 0 }, { kMaster, 0 }, { kMaster, 126 }, { kMaster, 255 } };
    QCOMPARE(pmj.decoded(), want);

    // A capture of the bench (tools/surface-capture.py), replayed byte for byte.
    SurfaceScript cap;
    QVERIFY2(cap.load(QStringLiteral(SURFACESIM_SRC_DIR "/captures/pmj-back-favorites.jsonl")),
             qPrintable(cap.error()));
    const int before = int(pmj.decoded().size());
    QVERIFY2(cap.play(&pmj), qPrintable(cap.error()));
    const QList<QPair<quint32, uchar>> played = pmj.decoded().mid(before);
    QCOMPARE(played.size(), 4);
    QCOMPARE(played.at(0), qMakePair(kBack, uchar(255)));
    QCOMPARE(played.at(3), qMakePair(kFavorites, uchar(0)));

    // A bad line is named, not skipped.
    SurfaceScript bad;
    QVERIFY(!bad.parse("{\"ev\":\"tap\",\"control\":\"Go\"}\n{\"ev\":\"tapp\"}\n"));
    QVERIFY2(bad.error().startsWith(QStringLiteral("line 2")), qPrintable(bad.error()));
    // A control the board does not have fails the play at its line.
    SurfaceScript typo;
    QVERIFY(typo.parse("{\"ev\":\"press\",\"control\":\"Goo\"}\n"));
    QVERIFY(!typo.play(&pmj));
    QVERIFY2(typo.error().contains(QStringLiteral("'Goo'")), qPrintable(typo.error()));
}

void SurfaceSim_Test::everyProfileControlReachesTheApp_data()
{
    QTest::addColumn<QString>("file");
    QDir dir(profileDir(), QStringLiteral("*.qxi"), QDir::Name, QDir::Files);
    const QStringList files = dir.entryList();
    // Not a silent pass on an empty or missing folder.
    QVERIFY2(files.size() >= 40, qPrintable(QStringLiteral("%1 profiles in %2").arg(files.size()).arg(dir.path())));
    for (const QString &f : files)
        QTest::newRow(qPrintable(f)) << dir.filePath(f);
}

void SurfaceSim_Test::everyProfileControlReachesTheApp()
{
    QFETCH(QString, file);
    QLCInputProfile *p = mapProfile(m_doc, file);
    QVERIFY2(p != nullptr, qPrintable(file + QStringLiteral(" does not load")));
    QVERIFY2(!p->channels().isEmpty(), "a profile with no controls");
    InputOutputMap *iom = m_doc->inputOutputMap();
    QSignalSpy in(iom, &InputOutputMap::inputValueChanged);
    auto arrived = [&in](quint32 ch, int v) {
        for (const QList<QVariant> &a : std::as_const(in))
            if (a.at(0).toUInt() == 0 && a.at(1).toUInt() == ch && a.at(2).toInt() == v)
                return true;
        return false;
    };
    QStringList problems;
    const QMap<quint32, QLCInputChannel *> chans = p->channels();
    int lamps = 0;

    if (p->type() == QLCInputProfile::MIDI)
    {
        SimMidiDevice dev(m_doc, m_stub, p->name(), 0, p->name());
        dev.setTimeScale(0);
        QVERIFY2(dev.plug(), qPrintable(dev.lastError()));
        for (auto it = chans.constBegin(); it != chans.constEnd(); ++it)
        {
            const quint32 ch = it.key();
            const QString what = QStringLiteral("%1 '%2'").arg(ch).arg(it.value()->name());
            const QByteArray on = SimMidiDevice::bytesFor(ch, 127);
            if (on.isEmpty())
            {
                problems << what + QStringLiteral(": no MIDI message arrives on this channel");
                continue;
            }
            in.clear();
            if (!dev.raw(on))
            {
                problems << what + QStringLiteral(": ") + dev.lastError();
                continue;
            }
            const QPair<quint32, uchar> got = dev.decoded().last();
            if (got.first != ch)
            {
                problems << what + QStringLiteral(": the board's %1 arrives as channel %2").arg(hex(on)).arg(got.first);
                continue;
            }
            if (!arrived(ch, got.second))
                problems << what + QStringLiteral(": %1 never reached the app").arg(hex(on));
            // A note or a CC is let go: the release arrives too.
            if ((ch & 0x0FFF) <= CHANNEL_OFFSET_NOTE_MAX)
            {
                dev.raw(SimMidiDevice::bytesFor(ch, 0));
                if (!arrived(ch, 0))
                    problems << what + QStringLiteral(": its release never reached the app");
            }
            if (hasLamp(it.value()))
            {
                lamps++;
                dev.takeOutput();
                for (const uchar level : { it.value()->upperValue(), it.value()->lowerValue() })
                {
                    if (!iom->sendFeedBack(0, ch, level, QVariant()))
                    {
                        problems << what + QStringLiteral(": its lamp has no feedback line");
                        break;
                    }
                    // One message; on a board that folds a Mackie desk's strips into one, one a strip.
                    const QList<quint32> places = QList<quint32>() << ch << iom->inputPatch(0)->feedbackTwins(ch);
                    const QList<SimMidiDevice::Out> out = dev.takeOutput();
                    if (out.size() != places.size() || out.first().midi.size() < 2)
                    {
                        problems << what + QStringLiteral(": its lamp got %1 MIDI messages").arg(out.size());
                        break;
                    }
                    // The MIDI it gets addresses the control that has the lamp.
                    for (int i = 0; i < out.size(); ++i)
                    {
                        const QByteArray m = out.at(i).midi;
                        quint32 back = 0;
                        uchar v = 0;
                        if (!QLCMIDIProtocol::midiToInput(uchar(m.at(0)), uchar(m.at(1)), m.size() > 2 ? uchar(m.at(2)) : 0,
                                                          SimMidiDevice::kOmni, &back, &v)
                            || (back & 0x0FFF) != (places.at(i) & 0x0FFF))
                            problems << what + QStringLiteral(": its lamp (%1) lights channel %2").arg(hex(m)).arg(back);
                    }
                }
            }
        }
    }
    else
    {
        /* HID, OSC, the Enttec wings: the device's own plugin makes the
           channel numbers; from its signal on, the path is the same. */
        m_stub->m_linesAreHardware = true;
        m_stub->m_lineNames = QStringList{ p->name() };
        QVERIFY(iom->setInputPatch(0, m_stub->name(), p->name(), 0, p->name()));
        for (auto it = chans.constBegin(); it != chans.constEnd(); ++it)
        {
            in.clear();
            m_stub->emitValueChanged(UINT_MAX, 0, it.key(), 255);
            simFlushInputs(iom);
            m_stub->emitValueChanged(UINT_MAX, 0, it.key(), 0);
            simFlushInputs(iom);
            QCoreApplication::processEvents();
            if (!arrived(it.key(), 255) || !arrived(it.key(), 0))
                problems << QStringLiteral("%1 '%2': never reached the app").arg(it.key()).arg(it.value()->name());
        }
    }

    /* A pad's .qxi and the HID plugin's own profile (.qxhid) describe one
       pad: every control the plugin reads has its channel here, a stick or
       trigger is a slider, a button a button. */
    const QString qxhid = p->type() == QLCInputProfile::HID ? hidProfileFor(p) : QString();
    if (!qxhid.isEmpty())
    {
        QScopedPointer<HIDProfile> hp(HIDProfile::load(QStringLiteral(QLC_TEST_RESOURCE_ROOT) + "hidprofiles/" + qxhid));
        QVERIFY2(!hp.isNull(), qPrintable(qxhid));
        auto check = [&](quint32 ch, const QString &hidName, bool axis) {
            QLCInputChannel *ich = p->channel(ch);
            if (ich == nullptr)
                problems << QStringLiteral("%1 (%2 in %3): no channel %1 here").arg(ch).arg(hidName, qxhid);
            else if (axis != (ich->type() == QLCInputChannel::Slider))
                problems << QStringLiteral("%1 '%2': a %3 in %4, typed %5 here").arg(ch).arg(ich->name(),
                            axis ? QStringLiteral("stick or trigger") : QStringLiteral("button"), qxhid,
                            QLCInputChannel::typeToString(ich->type()));
        };
        for (int a = 0; a < hp->axisCount(); ++a)
            check(quint32(a), hp->axisName(a), true);
        // Past the buttons, a touchpad finger's place and touch: values, not buttons.
        for (int b = 0; b < qMin(hp->buttonCount(), int(GamepadLayout::ButtonCount)); ++b)
            if (!hp->buttonName(b).isEmpty())
                check(quint32(GamepadLayout::AxisCount + b), hp->buttonName(b), false);
    }

    if (lamps > 0)
        qInfo().noquote() << p->name() << ":" << chans.size() << "controls," << lamps << "lamps";
    QVERIFY2(problems.isEmpty(), qPrintable(p->name() + QStringLiteral(":\n  ") + problems.join(QStringLiteral("\n  "))));
}

void SurfaceSim_Test::aStateDumpAfterAReplugFiresNoAllOff()
{
    QVERIFY(mapProfile(m_doc, pmjFile()) != nullptr);
    SimMidiDevice pmj(m_doc, m_stub, kPmj, 0, kPmj);
    QVERIFY2(pmj.plug(), qPrintable(pmj.lastError()));
    ControlMap *cm = m_doc->controlMap();
    cm->setStopDebounceMs(0);      // every press its own: the dump is what is judged
    // The stop learned on Favorites, the key the PMJ gives no job.
    cm->setBinding({ 0, kFavorites, ControlMap::emergencyStop(), ControlMap::Toggle });
    QList<int> commands;
    m_doc->showControl()->setRunHandler([&commands](const ShowControl::Request &r, ShowControl::Route) {
        commands << int(r.command);
        return true;
    });
    auto stops = [&commands]() { return int(commands.count(int(ShowControl::AllOff))); };

    // The path works: a press on the board is one ALL OFF.
    QVERIFY(pmj.tap(QStringLiteral("Favorites")));
    QTRY_COMPARE(stops(), 1);

    /* The cable out and back: the board reports the key at rest, then
       echoes its lamp as a note on (OpenDeck's state dump on connect) --
       nobody pressed anything. */
    QVERIFY2(SurfaceScenarios::unplugReplug(&pmj, { { QStringLiteral("Favorites"), 0 },
                                                    { QStringLiteral("Favorites"), 127 },
                                                    { QStringLiteral("Favorites"), 0 } }),
             qPrintable(pmj.lastError()));
    QTest::qWait(20);
    QCoreApplication::processEvents();
    QCOMPARE(stops(), 1);
}

/* Phase R on this computer's desk, through the board's own bytes: the
   PMJ's STOP and GO desk roles see OpenDeck's dump on reconnect (at rest,
   lamp echoed as a note on, at rest) and fire nothing; a release and a
   press 300 ms on is one GO. */
void SurfaceSim_Test::aStateDumpFiresNoDeskRole()
{
    QVERIFY(mapProfile(m_doc, pmjFile()) != nullptr);
    SimMidiDevice pmj(m_doc, m_stub, kPmj, 0, kPmj);
    QVERIFY2(pmj.plug(), qPrintable(pmj.lastError()));
    runList(m_doc);
    QVERIFY(deskOn(m_doc, DeskRecord::Stop, 0, kPmj, kFavorites));
    QVERIFY(deskOn(m_doc, DeskRecord::Go, 0, kPmj, kGo));
    ControlMap *cm = m_doc->controlMap();
    cm->setDumpWindowMs(5000);         // never over while the test runs
    QList<int> commands;
    m_doc->showControl()->setRunHandler([&commands](const ShowControl::Request &r, ShowControl::Route) {
        commands << int(r.command);
        return true;
    });
    auto count = [&commands](ShowControl::Command c) { return int(commands.count(int(c))); };

    // The path works: the stop chord on the board is one ALL OFF (a STOP on a lone PMJ key is
    // refused: its stop is Seq + O), a tap one GO.
    QVERIFY(pmj.chord({ QStringLiteral("Seq"), QStringLiteral("O") }));
    QVERIFY(pmj.tap(QStringLiteral("Go")));
    settle();
    QCOMPARE(count(ShowControl::AllOff), 1);
    QCOMPARE(count(ShowControl::Go), 1);

    // The cable out and back, and the board's dump of both keys.
    const QString fav = QStringLiteral("Favorites"), go = QStringLiteral("Go");
    QVERIFY2(SurfaceScenarios::unplugReplug(&pmj, { { fav, 0 }, { fav, 127 }, { fav, 0 },
                                                    { go, 0 }, { go, 127 }, { go, 0 } }),
             qPrintable(pmj.lastError()));
    settle();
    QVERIFY2(m_doc->deskRecord()->isLive(DeskRecord::Go), "the desk's GO is not live after the replug");
    QCOMPARE(count(ShowControl::AllOff), 1);
    QCOMPARE(count(ShowControl::Go), 1);
    // The other shape, a key dumped as pressed.
    QVERIFY2(SurfaceScenarios::unplugReplug(&pmj, { { go, 127 } }), qPrintable(pmj.lastError()));
    settle();
    QCOMPARE(count(ShowControl::Go), 1);

    // 300 ms on, a hand: a release and a press, one GO.
    QTest::qWait(300);
    QVERIFY(pmj.set(go, 0));
    QVERIFY(pmj.tap(go));
    settle();
    QCOMPARE(count(ShowControl::Go), 2);
    cm->setDumpWindowMs(500);
}

/* Phase R through the PMJ's own bytes: a key really held across the
   replug (aftertouch, an axis used as GO) keeps resending 127. The dump's
   press is ignored and the key counts as held, so the resends after the
   window are that one press: no GO until a release then a press. The
   desk's GO on Go, a show trigger (a cue list's GO) on Back. */
void SurfaceSim_Test::aKeyHeldAcrossAReplugGoesOnlyAfterARelease()
{
    QVERIFY(mapProfile(m_doc, pmjFile()) != nullptr);
    SimMidiDevice pmj(m_doc, m_stub, kPmj, 0, kPmj);
    QVERIFY2(pmj.plug(), qPrintable(pmj.lastError()));
    m_doc->showControl()->setGoGuardMs(0);      // not under test here
    const quint32 list = runList(m_doc);
    ControlMap *cm = m_doc->controlMap();
    cm->setDumpWindowMs(cm->dumpBurstMs() + 150);
    const QString go = QStringLiteral("Go"), back = QStringLiteral("Back");
    // The key held through the cable out and back (the dump says 127), and
    // still held: resends inside the window, then past it.
    auto heldAcross = [&](const QString &key) {
        if (!SurfaceScenarios::unplugReplug(&pmj, { { key, 127 } }))
            return false;
        settle();
        pmj.wait(cm->dumpBurstMs() + 50);
        if (!pmj.set(key, 127))
            return false;
        pmj.wait(200);
        const bool ok = pmj.set(key, 127) && pmj.set(key, 127);
        settle();
        return ok;
    };

    // This computer's GO.
    QVERIFY(deskOn(m_doc, DeskRecord::Go, 0, kPmj, kGo));
    QSignalSpy deskFired(m_doc->deskRecord(), &DeskRecord::fired);
    QVERIFY2(heldAcross(go), qPrintable(pmj.lastError()));
    QVERIFY2(deskFired.isEmpty(), "the desk's GO held across the replug GOed on a resend");
    QVERIFY(pmj.set(go, 0));
    QVERIFY(pmj.set(go, 127));
    settle();
    QCOMPARE(deskFired.count(), 1);
    QVERIFY(pmj.set(go, 0));
    settle();

    // A show trigger: the cue list's GO on Back (the desk's GO let go, so
    // the show's trigger on the Run tab's list is armed).
    QVERIFY(m_doc->deskRecord()->setOn(DeskRecord::Go, false));
    cm->setBinding({ 0, kBack, ControlMap::cueList(list), ControlMap::Toggle });
    settle();
    QSignalSpy showFired(cm, &ControlMap::fired);
    QVERIFY2(heldAcross(back), qPrintable(pmj.lastError()));
    QVERIFY2(showFired.isEmpty(), "a show trigger held across the replug GOed on a resend");
    QVERIFY(pmj.set(back, 0));
    QVERIFY(pmj.set(back, 127));
    settle();
    QCOMPARE(showFired.count(), 1);
    QVERIFY(pmj.set(back, 0));
    cm->setDumpWindowMs(500);
}

/* This computer's STOP and GO on a feedback surface get their lamps from
   the Control Map's one lamp writer, with the show's stop's and GO's rules:
   on the PMJ (a board that idles dim) STOP lit always and blinking after an
   ALL OFF; on the APC mini the table's levels. */
void SurfaceSim_Test::deskLampsAreTheControlMaps_data()
{
    QTest::addColumn<QString>("file");
    QTest::addColumn<bool>("pmj");
    QTest::newRow("PMJ Black 1") << pmjFile() << true;
    QTest::newRow("APC mini") << profileDir() + QStringLiteral("Akai-APCMini.qxi") << false;
}

void SurfaceSim_Test::deskLampsAreTheControlMaps()
{
    QFETCH(QString, file);
    QFETCH(bool, pmj);
    QLCInputProfile *p = mapProfile(m_doc, file);
    QVERIFY(p != nullptr);
    SimMidiDevice dev(m_doc, m_stub, p->name(), 0, p->name());
    QVERIFY2(dev.plug(), qPrintable(dev.lastError()));
    deskClear(m_doc);
    quint32 stopCh = kFavorites, goCh = kGo;
    if (!pmj)
    {
        // The APC's first two buttons with a lamp.
        QList<quint32> lit;
        const QMap<quint32, QLCInputChannel *> chans = p->channels();
        for (auto it = chans.constBegin(); it != chans.constEnd() && lit.count() < 2; ++it)
            if (it.value()->type() == QLCInputChannel::Button)
                lit << it.key();
        QCOMPARE(lit.count(), 2);
        stopCh = lit.at(0);
        goCh = lit.at(1);
    }
    const int lampLit = 127;
    const int stopReady = pmj ? 127 : 15;   // the PMJ: lit always; the table: dim (30, velocity 15)
    const int goReady = pmj ? 127 : 15;
    const int goDark = pmj ? 15 : 0;        // the PMJ's dim is its dark
    runList(m_doc);
    dev.forgetLamps();

    QVERIFY(deskOn(m_doc, DeskRecord::Stop, 0, p->name(), stopCh));
    QVERIFY(deskOn(m_doc, DeskRecord::Go, 0, p->name(), goCh));
    settle();
    ControlMap *cm = m_doc->controlMap();
    QCOMPARE(cm->deskLamps().count(), 2);
    QCOMPARE(cm->controlLamp(0, stopCh), ControlMap::LampStandby);
    QCOMPARE(cm->controlLamp(0, goCh), ControlMap::LampStandby);
    QCOMPARE(dev.lamp(stopCh), stopReady);
    QCOMPARE(dev.lamp(goCh), goReady);

    // The desk's STOP pressed: ALL OFF. The stop's light says it; GO goes dark.
    if (pmj)
        QVERIFY(dev.chord({ QStringLiteral("Seq"), QStringLiteral("O") }));     // the PMJ's stop is a chord
    else
        QVERIFY(dev.tap(QStringLiteral("#%1").arg(stopCh)));
    settle(20);
    QTRY_COMPARE(cm->controlLamp(0, stopCh), ControlMap::LampStopped);
    settle(20);
    QTRY_COMPARE(dev.lamp(goCh), goDark);
    if (pmj)
    {
        // Lit and dim in turn, until the next GO.
        const int before = dev.lampMessages(stopCh);
        QTRY_VERIFY(dev.lampMessages(stopCh) >= before + 2);
        QTRY_COMPARE(dev.lamp(stopCh), 15);
        QTRY_COMPARE(dev.lamp(stopCh), lampLit);
    }
    else
    {
        QTRY_COMPARE(dev.lamp(stopCh), lampLit);
    }
    m_doc->outputRuleKeeper()->noteGo();     // the next GO ends the stop
    settle(20);
    QTRY_COMPARE(dev.lamp(stopCh), stopReady);

    // The desk lets go of the control: dark (the show binds nothing there).
    QVERIFY(m_doc->deskRecord()->clear(DeskRecord::Stop));
    settle();
    QCOMPARE(cm->deskLamps().count(), 1);
    QCOMPARE(dev.lamp(stopCh), 0);
}

/* Q314: the show's GO of the Run tab's list is a fallback, armed only while
   this computer has no live GO. The Control Map hears the desk change
   (DeskRecord::changed): the show's GO's lamp goes dark when the desk's GO
   is live, and lights again when it is turned off. */
void SurfaceSim_Test::theShowsGoLampFollowsTheDesk()
{
    QLCInputProfile *p = mapProfile(m_doc, profileDir() + QStringLiteral("Akai-APCMini.qxi"));
    QVERIFY(p != nullptr);
    SimMidiDevice apc(m_doc, m_stub, p->name(), 0, p->name());
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    deskClear(m_doc);
    QList<quint32> lit;
    const QMap<quint32, QLCInputChannel *> chans = p->channels();
    for (auto it = chans.constBegin(); it != chans.constEnd() && lit.count() < 2; ++it)
        if (it.value()->type() == QLCInputChannel::Button)
            lit << it.key();
    QCOMPARE(lit.count(), 2);
    const quint32 list = runList(m_doc);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, lit.at(0), ControlMap::cueList(list), ControlMap::Toggle });
    settle();
    QCOMPARE(apc.lamp(lit.at(0)), 15);          // ready (dim)

    QSignalSpy arming(cm, &ControlMap::armingChanged);
    QVERIFY(deskOn(m_doc, DeskRecord::Go, 0, p->name(), lit.at(1)));
    settle();
    QVERIFY(arming.count() >= 1);
    QVERIFY(!cm->deskBlockReason(cm->bindingsOn(0, lit.at(0)).first()).isEmpty());
    QTRY_COMPARE(apc.lamp(lit.at(0)), 0);       // the fallback is not armed here
    QCOMPARE(apc.lamp(lit.at(1)), 15);          // the desk's GO is the ready one

    QVERIFY(m_doc->deskRecord()->setOn(DeskRecord::Go, false));
    settle();
    QTRY_COMPARE(apc.lamp(lit.at(0)), 15);      // armed again
    QCOMPARE(apc.lamp(lit.at(1)), 0);           // the desk let go of its GO
}

void SurfaceSim_Test::twoIdenticalBoardsAreTwoControllers()
{
    QLCInputProfile *p = mapProfile(m_doc, profileDir() + QStringLiteral("Akai-APCMini.qxi"));
    QVERIFY(p != nullptr);
    SimMidiDevice one(m_doc, m_stub, QStringLiteral("APC MINI"), 0, p->name(), QString(), 0);
    SimMidiDevice two(m_doc, m_stub, QStringLiteral("APC MINI"), 1, p->name(), QString(), 1);
    QVERIFY2(one.plug(), qPrintable(one.lastError()));
    QVERIFY2(two.plug(), qPrintable(two.lastError()));
    QCOMPARE(one.line(), 0);
    QCOMPARE(two.line(), 1);
    /* Each universe on its own board's line (setInputPatch() once took the
       first line of the name: the second board was heard nowhere). */
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->inputPatch(1) != nullptr);
    QCOMPARE(iom->inputPatch(1)->input(), quint32(two.line()));

    Fixture *fxi = new Fixture(m_doc);
    fxi->setName(QStringLiteral("Dim 1"));
    fxi->setAddress(0);
    fxi->setUniverse(0);
    fxi->setChannels(1);
    m_doc->addFixture(fxi);
    Scene *s = new Scene(m_doc);
    s->setName(QStringLiteral("Warm"));
    s->addFixture(fxi->id());
    s->setValue(fxi->id(), 0, 255);
    m_doc->addFunction(s);
    // The scene learned on the second board's first pad.
    quint32 pad = UINT_MAX;
    const QMap<quint32, QLCInputChannel *> pads = p->channels();
    for (auto it = pads.constBegin(); it != pads.constEnd() && pad == UINT_MAX; ++it)
        if (it.value()->type() == QLCInputChannel::Button)
            pad = it.key();
    QVERIFY(pad != UINT_MAX);
    m_doc->controlMap()->setBinding({ 1, pad, ControlMap::function(s->id()), ControlMap::Toggle });

    QVERIFY(one.tap(QStringLiteral("#%1").arg(pad)));
    m_doc->masterTimer()->timerTick();
    QCoreApplication::processEvents();
    QVERIFY2(!s->isRunning(), "the first board's pad played the second board's scene");
    QVERIFY(two.tap(QStringLiteral("#%1").arg(pad)));
    m_doc->masterTimer()->timerTick();
    QCoreApplication::processEvents();
    QTRY_VERIFY2(s->isRunning(), "the second board's pad did not play its scene");
}

/****************************************************************************
 * The surface map's layouts, and the default roles they seed
 ****************************************************************************/

namespace
{
const QString kApc = QStringLiteral("Akai APC40 mkII");
const quint32 kApcPlay = 128 + 91, kApcRecord = 128 + 93, kApcStopAll = 128 + 81, kApcMaster = 14;

QString apcFile()
{
    return profileDir() + QStringLiteral("Akai-APC40-mkII.qxi");
}
}

void SurfaceSim_Test::everyLayoutHoldsToItsProfile()
{
    const QStringList files = SurfaceLayout::builtInFiles();
    QVERIFY2(files.size() >= 4, qPrintable(files.join(", ")));
    // The profiles by name, from the source folder.
    QHash<QString, QString> byName;
    QDir dir(profileDir(), QStringLiteral("*.qxi"), QDir::Name, QDir::Files);
    for (const QString &f : dir.entryList())
        if (QLCInputProfile *p = QLCInputProfile::loader(dir.filePath(f)))
        {
            byName.insert(p->name(), dir.filePath(f));
            delete p;
        }
    QStringList seen;
    for (const QString &file : files)
    {
        QString error;
        const SurfaceLayout l = SurfaceLayout::fromFile(file, &error);
        QVERIFY2(l.isValid(), qPrintable(file + QStringLiteral(": ") + error));
        QVERIFY2(byName.contains(l.profileName()), qPrintable(file + QStringLiteral(": no profile ") + l.profileName()));
        QLCInputProfile *p = QLCInputProfile::loader(byName.value(l.profileName()));
        QVERIFY(p != nullptr);
        const QStringList problems = l.selfTest(p);
        QVERIFY2(problems.isEmpty(), qPrintable(file + QStringLiteral(":\n  ") + problems.join(QStringLiteral("\n  "))));
        QCOMPARE(l.controls().size() > 0, true);
        delete p;
        seen << l.profileName();
        QVERIFY(SurfaceLayout::forProfile(l.profileName()).isValid());
    }
    const QStringList needed = { kApc, kPmj, QStringLiteral("MaizeDMX Playback Controller"),
                                 QStringLiteral("Akai APC64") };
    for (const QString &must : needed)
        QVERIFY2(seen.contains(must), qPrintable(must));
    QVERIFY(!SurfaceLayout::forProfile(QStringLiteral("Akai APC Mini")).isValid());
}

namespace
{
QJsonObject layoutJson(const QString &file)
{
    QFile f(QStringLiteral(":/surfacelayouts/") + file);
    return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
}

/* The drawing's key @a ch in millimetres, from the maker's published size. */
QRectF mmOf(const SurfaceLayout &l, quint32 ch)
{
    const SurfaceLayout::Control &c = l.controls().at(l.indexOf(ch));
    const double k = l.published().sizeMm().width() / l.size().width();
    return QRectF(c.rect.x() * k, c.rect.y() * k, c.rect.width() * k, c.rect.height() * k);
}
}

/* S6 of SURFACE_DEFAULTS.md: every board he owns carries the maker's figures
   (size, counts: "published") and selfTest() holds the drawing to them --
   counts exact, shape within 2%; the pads are the measured size on the
   measured pitch (KEYCAP_LABELS.md). */
void SurfaceSim_Test::theBoardsAreDrawnToTheirMakersFigures()
{
    struct Board
    {
        const char *file;
        double wMm, hMm;
        QHash<QString, int> counts;
        QSizeF drawn = QSizeF();    // the part of it that is drawn; none: all of it
    };
    const QList<Board> boards = {
        { "Akai-APC40-mkII.layout.json", 424, 254, { { "fader", 10 }, { "encoder", 18 }, { "key", 119 } } },
        { "Akai-APC64.layout.json", 371, 272, { { "fader", 8 }, { "encoder", 1 }, { "key", 118 }, { "strip", 8 } } },
        { "Akai-APCMini-mk2.layout.json", 240, 210, { { "fader", 9 }, { "key", 81 } } },
        { "Akai-LPD8-mk2.layout.json", 306, 81, { { "key", 12 }, { "encoder", 8 } } },
        { "Behringer-X-Touch-One.layout.json", 196, 233, { { "fader", 1 }, { "encoder", 2 }, { "key", 34 }, { "meter", 1 }, { "panel", 3 } } },
        { "MaizeDMX-Playback-Controller.layout.json", 170, 160, { { "fader", 11 }, { "key", 45 } } },
        // The maker's size is the case with its sloped front; the drawing is its control plate.
        { "PMJ-Black-1.layout.json", 279, 302, { { "fader", 11 }, { "encoder", 4 }, { "key", 54 } }, QSizeF(262.8, 250.8) },
        { "PreSonus-FaderPort-2.layout.json", 141, 204, { { "fader", 1 }, { "encoder", 1 }, { "key", 24 } } },
    };
    QHash<QString, QString> byName;
    QDir dir(profileDir(), QStringLiteral("*.qxi"), QDir::Name, QDir::Files);
    for (const QString &f : dir.entryList())
        if (QLCInputProfile *p = QLCInputProfile::loader(dir.filePath(f)))
        {
            byName.insert(p->name(), dir.filePath(f));
            delete p;
        }
    for (const Board &b : boards)
    {
        const QString file = QString::fromLatin1(b.file);
        QString error;
        const SurfaceLayout l = SurfaceLayout::fromFile(QStringLiteral(":/surfacelayouts/") + file, &error);
        QVERIFY2(l.isValid(), qPrintable(file + error));
        const SurfaceLayout::Published &pub = l.published();
        QVERIFY2(!pub.counts.isEmpty(), qPrintable(file + ": no published counts"));
        QVERIFY2(!pub.source.isEmpty(), qPrintable(file + ": no source"));
        QCOMPARE(pub.widthMm, b.wMm);
        QCOMPARE(pub.heightMm, b.hMm);
        QCOMPARE(pub.drawnMm.isEmpty(), b.drawn.isEmpty());
        const QSizeF mm = b.drawn.isEmpty() ? QSizeF(b.wMm, b.hMm) : b.drawn;
        QCOMPARE(pub.sizeMm(), mm);
        for (auto it = b.counts.begin(); it != b.counts.end(); ++it)
        {
            QCOMPARE(pub.counts.value(it.key(), -1), it.value());
            QVERIFY2(l.countOf(it.key()) == it.value(),
                     qPrintable(QStringLiteral("%1: drew %2 %3, the board has %4")
                                    .arg(file, QString::number(l.countOf(it.key())), it.key(), QString::number(it.value()))));
        }
        QCOMPARE(pub.counts.size(), b.counts.size());
        if (pub.isValid())
        {
            const double drawn = l.size().width() / l.size().height();
            QVERIFY2(qAbs(drawn / (mm.width() / mm.height()) - 1.0) <= 0.02, qPrintable(file + QStringLiteral(": aspect %1").arg(drawn)));
            // The sticker sheet cuts to the real size: one grid unit is the board's width over the drawing's.
            QVERIFY2(qAbs(l.unitMm() - mm.width() / l.size().width()) < 0.1,
                     qPrintable(QStringLiteral("%1: unitMm %2").arg(file).arg(l.unitMm())));
        }
        QLCInputProfile *p = QLCInputProfile::loader(byName.value(l.profileName()));
        QVERIFY2(p != nullptr, qPrintable(file));
        const QStringList problems = l.selfTest(p);
        QVERIFY2(problems.isEmpty(), qPrintable(file + QStringLiteral(":\n  ") + problems.join(QStringLiteral("\n  "))));
        delete p;
    }

    auto closeTo = [](const QRectF &r, double w, double h, double tol = 0.6) {
        return qAbs(r.width() - w) <= tol && qAbs(r.height() - h) <= tol;
    };
    auto sizeIs = [&](const SurfaceLayout &l, quint32 ch, double w, double h, double tol = 0.6) {
        const QRectF r = mmOf(l, ch);
        QVERIFY2(closeTo(r, w, h, tol), qPrintable(QStringLiteral("ch %1 is %2 x %3 mm, wanted %4 x %5")
                                                    .arg(ch).arg(r.width()).arg(r.height()).arg(w).arg(h)));
    };
    auto pitchIs = [&](const SurfaceLayout &l, quint32 a, quint32 b, double dx, double dy) {
        const QRectF ra = mmOf(l, a), rb = mmOf(l, b);
        QVERIFY2(qAbs((rb.x() - ra.x()) - dx) <= 0.6 && qAbs((rb.y() - ra.y()) - dy) <= 0.6,
                 qPrintable(QStringLiteral("ch %1 to %2: %3, %4 mm, wanted %5, %6").arg(a).arg(b)
                                .arg(rb.x() - ra.x()).arg(rb.y() - ra.y()).arg(dx).arg(dy)));
    };
    // The APC mini mk2: 21 x 10 mm pads on a 24 x 15 mm pitch.
    const SurfaceLayout mini = SurfaceLayout::forProfile(QStringLiteral("Akai APC Mini mk2"));
    sizeIs(mini, 128, 21, 10);
    pitchIs(mini, 128, 129, 24, 0);
    pitchIs(mini, 128, 136, 0, -15);
    // The APC64: 20 x 20 mm pads on a 23 mm pitch.
    const SurfaceLayout a64 = SurfaceLayout::forProfile(QStringLiteral("Akai APC64"));
    sizeIs(a64, 24704, 20, 20);
    pitchIs(a64, 24704, 24705, 23, 0);
    pitchIs(a64, 24704, 24712, 0, -23);
    // The APC40 mkII: 27 x 10 mm clip pads on 31 x 14 mm, the clip-stop row 16.5 x 10.
    const SurfaceLayout apc = SurfaceLayout::forProfile(QStringLiteral("Akai APC40 mkII"));
    sizeIs(apc, 128, 27, 10);
    pitchIs(apc, 128, 129, 31, 0);
    pitchIs(apc, 128, 136, 0, -14);
    sizeIs(apc, 180, 16.5, 10);
    // The PMJ's keys: 18.5 mm caps on the 19.05 mm pitch.
    const SurfaceLayout pmj = SurfaceLayout::forProfile(QStringLiteral("PMJ Black 1"));
    sizeIs(pmj, 32934, 18.5, 18.5, 0.15);
    pitchIs(pmj, 32934, 32935, 19.05, 0);
    // Every key is one key wide; the two rows over the faders and the two under them; 60 mm faders (2026-12-25).
    for (const SurfaceLayout::Control &c : pmj.controls())
        if (c.kind == SurfaceLayout::Button)
            sizeIs(pmj, c.channel, 18.5, 18.5, 0.15);
    pitchIs(pmj, 32934, 32921, 0, 19.0);                 // 1 to Load
    pitchIs(pmj, 32921, 32908, 0, 110.0);                // Load to Up, the faders between
    pitchIs(pmj, 32908, 32897, 0, 19.0);                 // Up to Down
    pitchIs(pmj, 32907, 32908, 42.6, 0);                 // Back to Up
    for (quint32 ch = 32768; ch <= 32778; ++ch)
    {
        sizeIs(pmj, ch, 11, 60);
        // The cap at either end stays clear of the keys over and under it.
        const double half = pmj.faderCapMm().height() / 2;
        QVERIFY(mmOf(pmj, ch).top() - half > mmOf(pmj, 32921).bottom());
        QVERIFY(mmOf(pmj, ch).bottom() + half < mmOf(pmj, 32908).top());
    }
    // The FaderPort 2: one fader, its travel 100 mm.
    const SurfaceLayout fp = SurfaceLayout::forProfile(QStringLiteral("PreSonus FaderPort 2"));
    const double travel = mmOf(fp, 513).height();
    QVERIFY2(travel >= 100 && travel <= 125, qPrintable(QString::number(travel)));
    // Bench answers M1, M4, M5 (2026-11-30): the FaderPort 2 is 141 x 204 mm, portrait, the fader on the
    // left; the MaizeDMX 170 x 160 mm; the mini's Scene and Track keys 7 x 7 mm. Drawn at those sizes.
    QCOMPARE(fp.published().widthMm, 141.0);
    QCOMPARE(fp.published().heightMm, 204.0);
    QVERIFY2(qAbs(fp.size().width() * fp.unitMm() - 141) < 0.5 && qAbs(fp.size().height() * fp.unitMm() - 204) < 0.5,
             qPrintable(QStringLiteral("%1 x %2 mm").arg(fp.size().width() * fp.unitMm()).arg(fp.size().height() * fp.unitMm())));
    QVERIFY(fp.size().height() > fp.size().width());
    QVERIFY(mmOf(fp, 513).right() < mmOf(fp, 144).left());      // the fader on the left
    for (const SurfaceLayout::Control &c : fp.controls())       // nothing past the real edge
        QVERIFY2(mmOf(fp, c.channel).bottom() <= 204.01 && mmOf(fp, c.channel).right() <= 141.01, qPrintable(c.face));
    const SurfaceLayout maize = SurfaceLayout::forProfile(QStringLiteral("MaizeDMX Playback Controller"));
    QCOMPARE(maize.published().widthMm, 170.0);
    QCOMPARE(maize.published().heightMm, 160.0);
    QVERIFY2(qAbs(maize.size().width() * maize.unitMm() - 170) < 0.5 && qAbs(maize.size().height() * maize.unitMm() - 160) < 0.5,
             qPrintable(QStringLiteral("%1 x %2 mm").arg(maize.size().width() * maize.unitMm()).arg(maize.size().height() * maize.unitMm())));
    for (int i = 0; i < 8; ++i)
    {
        sizeIs(mini, quint32(240 + i), 7, 7, 0.1);
        sizeIs(mini, quint32(228 + i), 7, 7, 0.1);
    }
    for (const QString &face : { QStringLiteral("Scene 1"), QStringLiteral("Track 8") })
    {
        int found = -1;
        for (const SurfaceLayout::Control &c : mini.controls())
            if (c.face == face)
                found = mini.keySizeIndex(c);
        QVERIFY2(found >= 0, qPrintable(face));
        QCOMPARE(mini.keySizes().at(found).mm, QSizeF(7, 7));      // the label is cut at 7 x 7 mm
    }
}

/* The board PMJ sells as the Blackout X1 (2026-12-25): that is its name on
   screen; the profile, which shows are saved with, is still "PMJ Black 1". */
void SurfaceSim_Test::thePmjIsShownByItsMakersNameAndKeepsItsProfile()
{
    QCOMPARE(SurfaceLayout::boardName(QStringLiteral("PMJ Black 1")), QStringLiteral("PMJ Blackout X1"));
    QCOMPARE(SurfaceLayout::boardName(QStringLiteral("Someone's own profile")), QStringLiteral("Someone's own profile"));
    for (const QString &file : SurfaceLayout::builtInFiles())
    {
        const SurfaceLayout l = SurfaceLayout::fromFile(file);
        if (l.isValid() && l.profileName() != QLatin1String("PMJ Black 1"))
            QCOMPARE(SurfaceLayout::boardName(l.profileName()), l.profileName());
    }

    // A show saved with the board: its patch names the profile, and finds its drawing by it.
    SimMidiDevice pmj(m_doc, m_stub, QStringLiteral("PMJ Black 1"), 0, QStringLiteral("PMJ Black 1"), pmjFile());
    QVERIFY2(pmj.plug(), qPrintable(pmj.lastError()));
    QCOMPARE(m_doc->surfaceSetup()->title(0), QStringLiteral("PMJ Blackout X1 (universe 1)"));
    QByteArray xml;
    QXmlStreamWriter out(&xml);
    QVERIFY(m_doc->inputOutputMap()->saveXML(&out));
    QVERIFY2(xml.contains("PMJ Black 1"), xml.constData());
    QVERIFY(!xml.contains("Blackout X1"));
    const SurfaceLayout l = SurfaceLayout::forProfile(m_doc->inputOutputMap()->inputPatch(0)->profileName());
    QVERIFY(l.isValid());
    QCOMPARE(l.name(), QStringLiteral("PMJ Blackout X1"));
}

/* Bench, build 5368: "go and back are swapped .. go is bottom left". GO is
   the PMJ's bottom-left key, Back the key over it. The board says so too:
   OpenDeck numbers its keys a row at a time, Go (note 0) with the Down row
   (notes 1-10, the bottom row) and Back (note 11) with the Up row (12-21).
   The stop is still Seq + O together, never one key. */
void SurfaceSim_Test::thePmjsGoIsItsBottomLeftKey()
{
    const SurfaceLayout pmj = SurfaceLayout::forProfile(kPmj);
    QVERIFY(pmj.isValid());
    QCOMPARE(pmj.roleChannel(QStringLiteral("go")), kGo);
    QCOMPARE(pmj.roleChannel(QStringLiteral("back")), kBack);
    const QRectF go = pmj.controls().at(pmj.indexOf(kGo)).rect;
    const QRectF back = pmj.controls().at(pmj.indexOf(kBack)).rect;
    const QRectF down1 = pmj.controls().at(pmj.indexOf(32897)).rect;    // 1-Down, note 1
    const QRectF up1 = pmj.controls().at(pmj.indexOf(32908)).rect;      // 1-Up, note 12
    QVERIFY2(go.top() > back.top(), qPrintable(QStringLiteral("Go is drawn at y %1, over Back at y %2")
                                                   .arg(go.top()).arg(back.top())));
    QCOMPARE(go.top(), down1.top());
    QCOMPARE(back.top(), up1.top());
    QCOMPARE(go.left(), back.left());
    // Nothing of the board's is drawn lower than GO.
    for (const SurfaceLayout::Control &c : pmj.controls())
        QVERIFY2(c.rect.bottom() <= go.bottom() + 1e-6,
                 qPrintable(QStringLiteral("ch %1 is drawn below GO").arg(c.channel)));
    QCOMPARE(pmj.stopChord(), (QList<quint32>{ 32945, 32918 }));    // Seq + O
    QVERIFY(!pmj.stopChord().contains(kGo) && !pmj.stopChord().contains(kBack));
}

/* What the boards print: the APC mini mk2's second jobs under its scene and
   track keys, the APC64's mode keys and strip lights, the FaderPort 2's 24
   keys by their printed names, the LPD8 mk2's four mode keys. */
void SurfaceSim_Test::theBoardsDrawWhatTheyPrint()
{
    auto faces = [](const QJsonObject &root, const char *array) {
        QStringList out;
        for (const QJsonValue &v : root.value(QLatin1String(array)).toArray())
            out << v.toObject().value("face").toString();
        return out;
    };
    // The mini: scene keys 240-247 and track keys 228-235 name what Shift makes of them.
    const QJsonObject mini = layoutJson(QStringLiteral("Akai-APCMini-mk2.layout.json"));
    QHash<quint32, QString> sub;
    for (const QJsonValue &v : mini.value("controls").toArray())
        sub.insert(quint32(v.toObject().value("ch").toInt()), v.toObject().value("sub").toString());
    const QStringList scene = { "Clip Stop", "Solo", "Mute", "Rec Arm", "Select", "Drum", "Note", "Stop All Clips" };
    const QStringList track = { "Volume", "Pan", "Send", "Device", "▲", "▼", "◀", "▶" };
    for (int i = 0; i < 8; ++i)
    {
        QCOMPARE(sub.value(240 + i), scene.at(i));
        QCOMPARE(sub.value(228 + i), track.at(i));
    }
    // The key is the board's own "Scene 8", with the stop printed small under it.
    const SurfaceLayout miniL = SurfaceLayout::forProfile(QStringLiteral("Akai APC Mini mk2"));
    QCOMPARE(miniL.controls().at(miniL.indexOf(247)).face, QStringLiteral("Scene 8"));

    // The APC64 (M6, 2026-11-30): Velocity, Probability, Mutate, (blank), Save, Save To, (blank), Stop All are one
    // column right of the pads, top to bottom -- on the eight scene-launch keys, the blanks Scene 4 and 7.
    const SurfaceLayout a64L = SurfaceLayout::forProfile(QStringLiteral("Akai APC64"));
    const QStringList column = { "Velocity", "Probability", "Mutate", "", "Save", "Save To", "", "" };
    double padRight = 0;
    for (const SurfaceLayout::Control &c : a64L.controls())
        if (c.kind == SurfaceLayout::Pad)
            padRight = qMax(padRight, c.rect.right());
    double lastY = -1;
    for (int i = 0; i < 8; ++i)
    {
        const SurfaceLayout::Control &c = a64L.controls().at(a64L.indexOf(quint32(240 + i)));
        QCOMPARE(c.sub, column.at(i));
        QVERIFY2(c.rect.left() > padRight, qPrintable(c.face));
        QVERIFY2(c.rect.top() > lastY, qPrintable(c.face));         // top to bottom, in order
        lastY = c.rect.top();
        if (i > 0)
            QVERIFY2(qAbs(c.rect.left() - a64L.controls().at(a64L.indexOf(240)).rect.left()) < 1e-6, "one column");
    }
    const SurfaceLayout::Control &stopAll = a64L.controls().at(a64L.indexOf(247));
    QCOMPARE(stopAll.face, QStringLiteral("STOP ALL CLIPS"));
    QVERIFY(stopAll.rect.top() > a64L.controls().at(a64L.indexOf(246)).rect.top());   // the last of the column
    for (const SurfaceLayout::Control &c : a64L.controls())
        if (c.face == QLatin1String("Velocity") || c.face == QLatin1String("Probability") || c.face == QLatin1String("Mutate"))
            QFAIL("those three are second jobs of scene keys, not keys of their own along the top");
    for (const QJsonValue &v : layoutJson(QStringLiteral("Akai-APC64.layout.json")).value("printed").toArray())
        QVERIFY2(!QStringList({ "Velocity", "Probability", "Mutate", "Save", "Save To", "Stop All" })
                      .contains(v.toObject().value("face").toString()), "not along the top");

    // The APC64: six mode keys across the top (the board's own), eight strip lights.
    const QJsonObject a64 = layoutJson(QStringLiteral("Akai-APC64.layout.json"));
    const QStringList modes = { "Session", "Note", "Chord", "Step Seq", "Project", "Custom" };
    for (const QString &m : modes)
        QVERIFY2(faces(a64, "printed").contains(m), qPrintable(m));
    int lights = 0;
    for (const QJsonValue &v : a64.value("printed").toArray())
        lights += v.toObject().value("kind").toString() == QLatin1String("strip");
    QCOMPARE(lights, 8);

    // The FaderPort 2: the eight keys the map lacked, named as the board prints them; none of the three old wrong names.
    const QJsonObject fp = layoutJson(QStringLiteral("PreSonus-FaderPort-2.layout.json"));
    const QStringList have = faces(fp, "controls") + faces(fp, "printed");
    for (const char *k : { "BYPASS", "NEXT", "LINK", "PAN", "CHANNEL", "SCROLL", "MASTER", "SECTION" })
        QVERIFY2(have.contains(QLatin1String(k)), k);
    for (const char *k : { "TRIM", "NUDGE", "25" })
        QVERIFY2(!have.contains(QLatin1String(k)), k);

    // M2: the FaderPort 2's MASTER key (note 25) is named as printed, not "unconfirmed".
    QFile fpProfile(profileDir() + QStringLiteral("PreSonus-FaderPort-2.qxi"));
    QVERIFY(fpProfile.open(QIODevice::ReadOnly));
    QVERIFY(!fpProfile.readAll().contains("unconfirmed"));

    // The LPD8 mk2: four mode keys drawn as keys.
    const QJsonObject lpd = layoutJson(QStringLiteral("Akai-LPD8-mk2.layout.json"));
    QCOMPARE(faces(lpd, "printed"), QStringList({ "PROGRAM", "NOTE", "CC", "PROG CHNG" }));
}

void SurfaceSim_Test::theLayoutSelfTestCatchesABrokenOne()
{
    QLCInputProfile *p = QLCInputProfile::loader(apcFile());
    QVERIFY(p != nullptr);
    QVERIFY(!SurfaceLayout::builtInFiles().isEmpty());     // the resource is there
    QFile f(QStringLiteral(":/surfacelayouts/Akai-APC40-mkII.layout.json"));
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray good = f.readAll();
    QVERIFY(SurfaceLayout::fromJson(good).selfTest(p).isEmpty());

    /* A layout from JSON takes its roles from the type (Q435 A, one source),
       as a shipped one does in forProfile(). */
    auto problemsOf = [p](QByteArray json) {
        SurfaceLayout l = SurfaceLayout::fromJson(json);
        l.takeTypeRoles(p);
        return l.selfTest(p).join(QStringLiteral("\n"));
    };
    // PLAY gone: channel 219 is not placed (and GO is on nothing).
    QByteArray missing = good;
    missing.replace("{\"ch\": 219,", "{\"ch\": 99999,");
    QString text = problemsOf(missing);
    QVERIFY2(text.contains(QStringLiteral("channel 219 (Play) is not placed")), qPrintable(text));
    QVERIFY2(text.contains(QStringLiteral("channel 99999 is not in the profile")), qPrintable(text));
    QVERIFY2(text.contains(QStringLiteral("role 'go' is on channel 219")), qPrintable(text));
    // RECORD placed twice, on PLAY's spot: twice and an overlap.
    QByteArray twice = good;
    twice.replace("{\"ch\": 219,", "{\"ch\": 221,");
    text = problemsOf(twice);
    QVERIFY2(text.contains(QStringLiteral("channel 221 (Record) is placed 2 times")), qPrintable(text));
    QByteArray overlap = good;
    overlap.replace("{\"ch\": 221, \"x\": 11.074", "{\"ch\": 221, \"x\": 10.083");
    text = problemsOf(overlap);
    QVERIFY2(text.contains(QStringLiteral("channels 219 and 221 overlap")), qPrintable(text));
    // The Grand Master on a button (a layout that still names its roles: a user's, a test's).
    QByteArray gm = good;
    const int end = gm.lastIndexOf('}');
    gm.insert(end, QByteArray(", \"roles\": [{\"role\": \"gm\", \"ch\": 208, \"seed\": true}]"));
    text = SurfaceLayout::fromJson(gm).selfTest(p).join(QStringLiteral("\n"));
    QVERIFY2(text.contains(QStringLiteral("role 'gm' is on Master, a button")), qPrintable(text));
    delete p;
}

void SurfaceSim_Test::aNewBoardSeedsItsDefaultRoles()
{
    QVERIFY(mapProfile(m_doc, apcFile()) != nullptr);
    DeskRecord *desk = m_doc->deskRecord();
    QVERIFY2(!desk->anySet(), "not a fresh computer");
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc);
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    settle();
    QVERIFY2(desk->isLive(DeskRecord::Go), qPrintable(desk->stateText(DeskRecord::Go)));
    QCOMPARE(desk->binding(DeskRecord::Go).channel, kApcPlay);
    QCOMPARE(desk->binding(DeskRecord::Back).channel, kApcRecord);
    QCOMPARE(desk->binding(DeskRecord::Stop).channel, kApcStopAll);
    QCOMPARE(desk->binding(DeskRecord::GrandMaster).channel, kApcMaster);
    QVERIFY(desk->seededDevices().contains(desk->identityOfUniverse(0)));

    // PLAY GOes the Run tab's list, through the one run path.
    runList(m_doc);
    QList<int> commands;
    m_doc->showControl()->setRunHandler([&commands](const ShowControl::Request &r, ShowControl::Route) {
        commands << int(r.command);
        return true;
    });
    QVERIFY(apc.tap(QStringLiteral("#%1").arg(kApcPlay)));
    settle();
    QCOMPARE(int(commands.count(int(ShowControl::Go))), 1);
    QVERIFY(apc.tap(QStringLiteral("#%1").arg(kApcRecord)));
    settle();
    QCOMPARE(int(commands.count(int(ShowControl::Back))), 1);
}

void SurfaceSim_Test::aLearnedRoleWinsOverTheDefault()
{
    QVERIFY(mapProfile(m_doc, apcFile()) != nullptr);
    QVERIFY(mapProfile(m_doc, pmjFile()) != nullptr);
    // GO learned first, on another board.
    SimMidiDevice pmj(m_doc, m_stub, kPmj, 1, kPmj);
    QVERIFY2(pmj.plug(), qPrintable(pmj.lastError()));
    QVERIFY(deskOn(m_doc, DeskRecord::Go, 1, kPmj, kFavorites));
    const QString pmjId = m_doc->deskRecord()->identityOfUniverse(1);

    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc);
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    settle();
    DeskRecord *desk = m_doc->deskRecord();
    QCOMPARE(desk->binding(DeskRecord::Go).identity, pmjId);
    QCOMPARE(desk->binding(DeskRecord::Go).channel, kFavorites);
    // The rest are the APC's defaults.
    QCOMPARE(desk->binding(DeskRecord::Back).channel, kApcRecord);
    QCOMPARE(desk->binding(DeskRecord::GrandMaster).channel, kApcMaster);

    runList(m_doc);
    QList<int> commands;
    m_doc->showControl()->setRunHandler([&commands](const ShowControl::Request &r, ShowControl::Route) {
        commands << int(r.command);
        return true;
    });
    QVERIFY(apc.tap(QStringLiteral("#%1").arg(kApcPlay)));
    settle();
    QCOMPARE(int(commands.count(int(ShowControl::Go))), 0);
    QVERIFY(pmj.tap(QStringLiteral("Favorites")));
    settle();
    QCOMPARE(int(commands.count(int(ShowControl::Go))), 1);
}

void SurfaceSim_Test::aClearedDefaultStaysCleared()
{
    QVERIFY(mapProfile(m_doc, apcFile()) != nullptr);
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc);
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    settle();
    DeskRecord *desk = m_doc->deskRecord();
    QVERIFY(desk->isSet(DeskRecord::Go));
    QVERIFY(desk->clear(DeskRecord::Go));
    // Out and in again, and patched again: still cleared.
    QVERIFY(SurfaceScenarios::unplugReplug(&apc));
    m_doc->inputOutputMap()->setInputPatch(0, QString(), QString(), QLCIOPlugin::invalidLine());
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    settle();
    QVERIFY(!desk->isSet(DeskRecord::Go));
    QVERIFY(desk->isSet(DeskRecord::Back));
    QVERIFY(!desk->seedDefaults());
}

void SurfaceSim_Test::aDefaultLeavesTheShowsTriggerAlone()
{
    QVERIFY(mapProfile(m_doc, apcFile()) != nullptr);
    // The open show already has PLAY: a scene's trigger.
    Fixture *fxi = new Fixture(m_doc);
    fxi->setAddress(0);
    fxi->setUniverse(0);
    fxi->setChannels(1);
    m_doc->addFixture(fxi);
    Scene *sc = new Scene(m_doc);
    sc->addFixture(fxi->id());
    sc->setValue(fxi->id(), 0, 255);
    m_doc->addFunction(sc);
    m_doc->controlMap()->setDumpWindowMs(0);
    m_doc->controlMap()->setBinding({ 0, kApcPlay, ControlMap::function(sc->id()), ControlMap::Toggle });
    DeskRecord *desk = m_doc->deskRecord();
    QVERIFY2(!desk->anySet(), "not a fresh computer");
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc);
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    settle();
    // GO is left to learn; the other defaults are seeded.
    QVERIFY2(!desk->isSet(DeskRecord::Go), qPrintable(desk->stateText(DeskRecord::Go)));
    QCOMPARE(desk->binding(DeskRecord::Back).channel, kApcRecord);
    QCOMPARE(desk->binding(DeskRecord::Stop).channel, kApcStopAll);
    // PLAY still plays the show's scene.
    QTest::qWait(300);
    QVERIFY(apc.tap(QStringLiteral("#%1").arg(kApcPlay)));
    settle();
    m_doc->masterTimer()->timerTick();
    QCoreApplication::processEvents();
    QVERIFY2(sc->isRunning(), "the seeded desk GO took PLAY from the show's trigger");
    m_doc->controlMap()->setDumpWindowMs(500);
}

void SurfaceSim_Test::theMaizeDmxSeedsItsDefaults()
{
    const QString name = QStringLiteral("MaizeDMX Playback Controller");
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("MaizeDMX-Playback-Controller.qxi")) != nullptr);
    // The system names its port "USB2.0-MIDI": the type is told by the profile.
    SimMidiDevice maize(m_doc, m_stub, QStringLiteral("USB2.0-MIDI Port 1"), 0, name);
    QVERIFY2(maize.plug(), qPrintable(maize.lastError()));
    settle();
    DeskRecord *desk = m_doc->deskRecord();
    QCOMPARE(desk->binding(DeskRecord::Go).channel, quint32(128 + 14));
    QCOMPARE(desk->binding(DeskRecord::Back).channel, quint32(128 + 13));
    QCOMPARE(desk->binding(DeskRecord::GrandMaster).channel, quint32(10));
    QCOMPARE(desk->binding(DeskRecord::Stop).channel, quint32(128 + 29));
    runList(m_doc);
    QList<int> commands;
    m_doc->showControl()->setRunHandler([&commands](const ShowControl::Request &r, ShowControl::Route) {
        commands << int(r.command);
        return true;
    });
    QVERIFY(maize.tap(QStringLiteral("GO")));
    settle();
    QCOMPARE(int(commands.count(int(ShowControl::Go))), 1);
}

void SurfaceSim_Test::theApc64SeedsItsDefaults()
{
    const QString name = QStringLiteral("Akai APC64");
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("Akai-APC64.qxi")) != nullptr);
    // Session mode, its DAW port: everything on one port.
    SimMidiDevice apc64(m_doc, m_stub, QStringLiteral("APC64 DAW"), 0, name);
    QVERIFY2(apc64.plug(), qPrintable(apc64.lastError()));
    settle();
    DeskRecord *desk = m_doc->deskRecord();
    // As the APC40's (Q329): PLAY, RECORD, STOP ALL CLIPS; the GM touch strip 8.
    QCOMPARE(desk->binding(DeskRecord::Go).channel, quint32(128 + 91));
    QCOMPARE(desk->binding(DeskRecord::Back).channel, quint32(128 + 92));
    QCOMPARE(desk->binding(DeskRecord::Stop).channel, quint32(128 + 119));
    QCOMPARE(desk->binding(DeskRecord::GrandMaster).channel, quint32((7 << 12) | 513));
    // Pads on MIDI channel 7 and buttons on 1 share note numbers: two channels.
    QLCInputProfile *p = apc64.profile();
    QVERIFY(p->channel((6 << 12) | (128 + 23)) != nullptr);
    QVERIFY(p->channel(128 + 91) != nullptr);
    const SurfaceLayout layout = SurfaceLayout::forProfile(name);
    QCOMPARE(layout.displayLines(), 3);
    QCOMPARE(layout.displayChars(), 8);
    // The encoder and its push are one control.
    QCOMPARE(layout.indexOf(90), layout.indexOf(128 + 90));
    runList(m_doc);
    QList<int> commands;
    m_doc->showControl()->setRunHandler([&commands](const ShowControl::Request &r, ShowControl::Route) {
        commands << int(r.command);
        return true;
    });
    QVERIFY(apc64.tap(QStringLiteral("Play")));
    settle();
    QCOMPARE(int(commands.count(int(ShowControl::Go))), 1);
    // Pad 23 (channel 7) is not PLAY's neighbour on channel 1: no GO.
    QVERIFY(apc64.tap(QStringLiteral("#%1").arg((6 << 12) | (128 + 23))));
    settle();
    QCOMPARE(int(commands.count(int(ShowControl::Go))), 1);
}

void SurfaceSim_Test::aProfileIsChosenByTheDevice()
{
    for (const char *f : { "Akai-APC40-mkII.qxi", "Akai-APC40.qxi", "Akai-APC64.qxi", "Akai-APCMini-mk2.qxi",
                           "Akai-APCMini.qxi", "PreSonus-FaderPort-2.qxi", "Akai-LPD8.qxi", "Akai-LPD8-mk2.qxi",
                           "KORG-nanoKONTROL2.qxi", "KORG-nanoKONTROL.qxi", "KORG-nanoKONTROLStudio.qxi",
                           "Behringer-X-Touch.qxi", "Behringer-X-Touch-One.qxi" })
        QVERIFY(mapProfile(m_doc, profileDir() + QLatin1String(f)) != nullptr);
    struct Row { const char *device; const char *profile; };
    const Row rows[] = {
        { "APC40 mkII", "Akai APC40 mkII" },
        { "APC40", "Akai APC40" },                          // not the mkII's
        { "APC64 DAW (APC64)", "Akai APC64" },              // its DAW port only
        { "APC mini mk2 Control", "Akai APC Mini mk2" },
        { "APC MINI", "Akai APC Mini" },                    // not the mk2
        { "PreSonus FP2", "PreSonus FaderPort 2" },
        { "LPD8", "Akai LPD8" },
        { "LPD8 mk2", "Akai LPD8 mk2" },                   // not the original's
        { "LPD8 MIDI 1", "Akai LPD8" },                     // Linux's port name
        { "X-TOUCH ONE", "Behringer X-Touch One" },         // not the big one's
        { "X-Touch INT", "Behringer X-Touch" },             // not the One's
        { "nanoKONTROL2 SLIDER/KNOB", "KORG nanoKONTROL2" }, // macOS's port name
        { "nanoKONTROL2 MIDI 1", "KORG nanoKONTROL2" },      // Linux's (older kernels)
        { "nanoKONTROL2 nanoKONTROL2 _ CTRL", "KORG nanoKONTROL2" }, // Linux's (newer kernels)
        { "nanoKONTROL2", "KORG nanoKONTROL2" },             // Windows'
        { "nanoKONTROL SLIDER/KNOB", "" },                  // the first nanoKONTROL: not the 2's
        { "nanoKONTROL Studio", "" },
        { "APC64 Notes (APC64)", "" },                      // another port of the APC64
        { "USB2.0-MIDI Port 1", "" },                       // a name many boxes share
    };
    InputOutputMap *iom = m_doc->inputOutputMap();
    std::vector<std::unique_ptr<SimMidiDevice>> boards;
    quint32 u = 0;
    for (const Row &r : rows)
    {
        boards.emplace_back(new SimMidiDevice(m_doc, m_stub, QLatin1String(r.device), u));
        QVERIFY2(boards.back()->plug(), qPrintable(boards.back()->lastError()));
        InputPatch *ip = iom->inputPatch(u);
        QVERIFY(ip != nullptr);
        QCOMPARE(ip->profile() != nullptr ? ip->profile()->name() : QString(), QLatin1String(r.profile));
        ++u;
    }
    // A name with Windows' unit prefix is the same board.
    QCOMPARE(iom->profileForDevice(QStringLiteral("2- APC MINI")), QStringLiteral("Akai APC Mini"));
    QCOMPARE(iom->profileForDevice(QStringLiteral("apc40 MKII")), kApc);

    // A profile chosen by a person is kept, whatever the device is called.
    SimMidiDevice chosen(m_doc, m_stub, QStringLiteral("APC40 mkII"), u, QStringLiteral("Akai APC Mini"));
    QVERIFY2(chosen.plug(), qPrintable(chosen.lastError()));
    QCOMPARE(iom->inputPatch(u)->profile()->name(), QStringLiteral("Akai APC Mini"));
}

void SurfaceSim_Test::theApcMiniMk2SeedsItsDefaults()
{
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("Akai-APCMini-mk2.qxi")) != nullptr);
    const SurfaceLayout layout = SurfaceLayout::forProfile(QStringLiteral("Akai APC Mini mk2"));
    QVERIFY(layout.isValid());
    QCOMPARE(layout.controls().size(), 64 + 8 + 8 + 1 + 9);
    // Patched by its port's name only (as the show has it): no profile chosen.
    SimMidiDevice mini(m_doc, m_stub, QStringLiteral("APC mini mk2 Control"), 0);
    QVERIFY2(mini.plug(), qPrintable(mini.lastError()));
    settle();
    DeskRecord *desk = m_doc->deskRecord();
    QCOMPARE(desk->binding(DeskRecord::Go).channel, quint32(240));      // the top scene button
    QCOMPARE(desk->binding(DeskRecord::Back).channel, quint32(241));
    QCOMPARE(desk->binding(DeskRecord::Stop).channel, quint32(247));    // Scene 8, guarded by Shift (Q374)
    QCOMPARE(desk->binding(DeskRecord::GrandMaster).channel, quint32(56));
    runList(m_doc);
    QList<int> commands;
    m_doc->showControl()->setRunHandler([&commands](const ShowControl::Request &r, ShowControl::Route) {
        commands << int(r.command);
        return true;
    });
    QVERIFY(mini.tap(QStringLiteral("#240")));
    settle();
    QCOMPARE(int(commands.count(int(ShowControl::Go))), 1);

    // Left and Right page the faders (Design): both lit, a press steps and the page key's lamp says so.
    const QList<PageSet> sets = PageSet::forProfile(QStringLiteral("Akai APC Mini mk2"));
    QVERIFY(!sets.isEmpty());
    QCOMPARE(sets.first().pages().size(), 2);
    QCOMPARE(sets.first().nextKey(), quint32(235));
    QCOMPARE(sets.first().previousKey(), quint32(234));
    QVERIFY2(sets.first().check(SurfaceLayout::forProfile(QStringLiteral("Akai APC Mini mk2")),
                                m_doc->inputOutputMap()->profile(QStringLiteral("Akai APC Mini mk2"))).isEmpty(),
             "the page set holds to the layout");
    // A press of Right steps to Move and lights both page keys (there is a page each way).
    QVERIFY(mini.tap(QStringLiteral("#235")));
    settle();
    QVERIFY(mini.lamp(235) > 0);
    QVERIFY(mini.lamp(234) > 0);
}

void SurfaceSim_Test::theLpd8sSeedTheirDefaultsAndGuardTheStop_data()
{
    QTest::addColumn<QString>("file");
    QTest::addColumn<QString>("port");
    QTest::addColumn<QString>("profile");
    QTest::addColumn<quint32>("pad1");      // Pad 1's channel (note 36)
    QTest::addColumn<quint32>("k1");        // K1's channel
    // The original: everything on MIDI channel 1, the knobs CC 0-7.
    QTest::newRow("LPD8") << "Akai-LPD8.qxi" << "LPD8" << "Akai LPD8" << quint32(128 + 36) << quint32(0);
    // The mk2: the pads on channel 10, the knobs CC 70-77 on channel 1.
    QTest::newRow("LPD8 mk2") << "Akai-LPD8-mk2.qxi" << "LPD8 mk2" << "Akai LPD8 mk2"
                              << quint32((9 << 12) | (128 + 36)) << quint32(70);
}

void SurfaceSim_Test::theLpd8sSeedTheirDefaultsAndGuardTheStop()
{
    QFETCH(QString, file);
    QFETCH(QString, port);
    QFETCH(QString, profile);
    QFETCH(quint32, pad1);
    QFETCH(quint32, k1);
    QVERIFY(mapProfile(m_doc, profileDir() + file) != nullptr);
    const SurfaceLayout layout = SurfaceLayout::forProfile(profile);
    QVERIFY(layout.isValid());
    QCOMPARE(layout.controls().size(), 8 + 8);
    QCOMPARE(layout.shiftChannel(), pad1);
    // Patched by its port's name only: its profile and its defaults follow.
    SimMidiDevice lpd(m_doc, m_stub, port, 0);
    QVERIFY2(lpd.plug(), qPrintable(lpd.lastError()));
    settle();
    QCOMPARE(m_doc->inputOutputMap()->inputPatch(0)->profileName(), profile);
    DeskRecord *desk = m_doc->deskRecord();
    QCOMPARE(desk->binding(DeskRecord::Go).channel, pad1 + 3);          // Pad 4
    QCOMPARE(desk->binding(DeskRecord::Back).channel, pad1 + 2);        // Pad 3
    QCOMPARE(desk->binding(DeskRecord::Stop).channel, pad1 + 7);        // Pad 8
    QCOMPARE(desk->binding(DeskRecord::GrandMaster).channel, k1);       // K1
    QVERIFY(desk->shiftGuardsStop(0));
    QVERIFY(desk->shiftGuardsRelease(0));

    runList(m_doc);
    QList<int> commands;
    ShowControl *sc = m_doc->showControl();
    sc->setGoGuardMs(0);
    // GO and Back counted; the stop carried out, so the release guard has a stop to guard.
    sc->setRunHandler([&commands, sc](const ShowControl::Request &r, ShowControl::Route) {
        commands << int(r.command);
        return r.command == ShowControl::AllOff ? sc->execute(r) : true;
    });
    const QString padGo = QStringLiteral("#%1").arg(pad1 + 3);
    const QString padBack = QStringLiteral("#%1").arg(pad1 + 2);
    const QString padStop = QStringLiteral("#%1").arg(pad1 + 7);
    const QString padShift = QStringLiteral("#%1").arg(pad1);
    QVERIFY(lpd.tap(padGo));
    settle();
    QCOMPARE(int(commands.count(int(ShowControl::Go))), 1);
    QVERIFY(lpd.tap(padBack));
    settle();
    QCOMPARE(int(commands.count(int(ShowControl::Back))), 1);

    // Pad 8 alone: no stop, and the footer is told why.
    m_doc->setMode(Doc::Operate);   // Q397 A: in Design with nothing running it says nothing
    QSignalSpy fired(desk, &DeskRecord::fired);
    QSignalSpy refused(desk, &DeskRecord::refused);
    QVERIFY(lpd.tap(padStop));
    settle();
    QCOMPARE(fired.count(), 0);
    QCOMPARE(refused.count(), 1);
    // In the board's own words: its pads have no Shift or Stop printed on them.
    QCOMPARE(refused.first().first().toString(), QStringLiteral("%1: Pad 1 + Pad 8 stops.").arg(layout.shortName()));
    QVERIFY(!m_doc->outputRuleKeeper()->emergencyStopped());
    // Pad 1 held: Pad 8 stops.
    QVERIFY(lpd.chord({ padShift, padStop }));
    settle();
    QCOMPARE(fired.count(), 1);
    QCOMPARE(fired.first().first().toString(), QStringLiteral("ALL OFF"));
    QVERIFY(m_doc->outputRuleKeeper()->emergencyStopped());
    // Stopped: Pad 4 alone does not release it.
    const int gos = int(commands.count(int(ShowControl::Go)));
    QVERIFY(lpd.tap(padGo));
    settle();
    QCOMPARE(int(commands.count(int(ShowControl::Go))), gos);
    QVERIFY(m_doc->outputRuleKeeper()->emergencyStopped());
    QCOMPARE(refused.last().first().toString(),
             QStringLiteral("%1: stopped. Pad 1 + Pad 4 releases the stop.").arg(layout.shortName()));
    // STOP moved to Pad 7: the refusal names Pad 7, not the drawing's Pad 8.
    QString why;
    QVERIFY2(desk->assignRole(DeskRecord::Stop, 0, pad1 + 6, &why), qPrintable(why));
    QVERIFY(lpd.tap(QStringLiteral("#%1").arg(pad1 + 6)));
    settle();
    QCOMPARE(refused.last().first().toString(), QStringLiteral("%1: Pad 1 + Pad 7 stops.").arg(layout.shortName()));
    // K1 moving the master is the virtual bench's (theLpd8Mk2PadsReachTheirJobs): past the plug's dump window.
}

/* The KORG nanoKONTROL2 (bench 2026-12-16): before this its profile had no
   Match, so a plugged board was never patched by itself, and its transport
   keys had no role. Now it is found by its port's name and, drawn since
   2026-12-24, set up like every drawn board: Play GO, Rewind Back and
   Slider 8 the Grand Master -- never a STOP on the bare Stop key beside
   Play. */
void SurfaceSim_Test::theNanoKontrol2IsFoundAndOffersItsRoles()
{
    const QString name = QStringLiteral("KORG nanoKONTROL2");
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("KORG-nanoKONTROL2.qxi")) != nullptr);
    const SurfaceLayout layout = SurfaceLayout::forProfile(name);
    QVERIFY(layout.isValid());
    // Drawn at KORG's published 325 x 83 mm; S 1 to S 8 193.5 mm on their photo at that size.
    QVERIFY(qAbs(mmOf(layout, 39).center().x() - mmOf(layout, 32).center().x() - 193.5) < 0.5);
    QVERIFY(qAbs(layout.unitMm() - layout.published().widthMm / layout.size().width()) < 0.01);
    // Patched by its port's name only (macOS's): its profile follows.
    SimMidiDevice nano(m_doc, m_stub, QStringLiteral("nanoKONTROL2 SLIDER/KNOB"), 0);
    QVERIFY2(nano.plug(), qPrintable(nano.lastError()));
    settle();
    QCOMPARE(m_doc->inputOutputMap()->inputPatch(0)->profileName(), name);
    DeskRecord *desk = m_doc->deskRecord();
    QVERIFY(desk->offeredTypeRoles(0).isEmpty());                           // a drawn board's are taken, not offered
    QCOMPARE(desk->binding(DeskRecord::Go).channel, quint32(41));           // Play
    QCOMPARE(desk->binding(DeskRecord::Back).channel, quint32(43));         // Rewind
    QCOMPARE(desk->binding(DeskRecord::GrandMaster).channel, quint32(7));   // Slider 8
    QVERIFY(!desk->isSet(DeskRecord::Stop));

    runList(m_doc);
    QList<int> commands;
    m_doc->showControl()->setGoGuardMs(0);
    m_doc->showControl()->setRunHandler([&commands](const ShowControl::Request &r, ShowControl::Route) {
        commands << int(r.command);
        return true;
    });
    QVERIFY(nano.tap(QStringLiteral("Transport Play")));
    settle();
    QCOMPARE(int(commands.count(int(ShowControl::Go))), 1);
    QVERIFY(nano.tap(QStringLiteral("Transport Rev")));
    settle();
    QCOMPARE(int(commands.count(int(ShowControl::Back))), 1);
    // The Stop key beside Play does nothing of the desk's.
    QVERIFY(nano.tap(QStringLiteral("Transport Stop")));
    settle();
    QVERIFY(!commands.contains(int(ShowControl::AllOff)));
    QVERIFY(!m_doc->outputRuleKeeper()->emergencyStopped());
}

void SurfaceSim_Test::theLpd8Mk2PadsArePaintedBySysEx()
{
    // The message: 7 header bytes, 8 pads x 6, F7; 255 is 01 7F.
    const QByteArray white = SurfaceSetup::lpd8Mk2Colours({ QColor(255, 255, 255) });
    QCOMPARE(int(white.size()), 7 + 48 + 1);
    QCOMPARE(hex(white.left(13)), QStringLiteral("f0 47 7f 4c 06 00 30 01 7f 01 7f 01 7f"));
    QCOMPARE(white.mid(13, 42), QByteArray(42, 0));
    QCOMPARE(uchar(white.at(55)), uchar(0xF7));
    QCOMPARE(hex(SurfaceSetup::lpd8Mk2Colours({ QColor(0, 0, 0), QColor(130, 0, 5) }).mid(13, 6)),
             QStringLiteral("01 02 00 00 00 05"));

    const QString mk2 = QStringLiteral("Akai LPD8 mk2");
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("Akai-LPD8-mk2.qxi")) != nullptr);
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("Akai-LPD8.qxi")) != nullptr);
    const quint32 pad1 = (9 << 12) | (128 + 36);
    auto paints = [this]() {
        QList<QByteArray> out;
        for (const auto &m : std::as_const(m_stub->m_showControlSent))
            if (m.second.startsWith(QByteArray::fromHex("F0477F4C060030")))
                out << m.second;
        return out;
    };
    /* A pad's colour in a paint: its six bytes put back together. */
    auto padIn = [](const QByteArray &m, int pad) {
        auto v = [&m, pad](int c) { return (uchar(m.at(7 + pad * 6 + c * 2)) << 7) | uchar(m.at(8 + pad * 6 + c * 2)); };
        return QColor(v(0), v(1), v(2));
    };
    m_stub->m_showControlSent.clear();
    SimMidiDevice board(m_doc, m_stub, QStringLiteral("LPD8 mk2"), 0, mk2);
    QVERIFY2(board.plug(), qPrintable(board.lastError()));
    settle();
    SurfaceSetup *setup = m_doc->surfaceSetup();
    QCOMPARE(setup->universes(), QList<quint32>() << 0);
    // Patched: the pads painted (none lit yet), out of its own port.
    QVERIFY(!paints().isEmpty());
    QCOMPARE(int(m_stub->m_showControlSent.last().first), board.line());
    QVERIFY(setup->lastCheck(0).text.contains(QStringLiteral("pads' colours")));

    QTRY_VERIFY(!setup->initAgainPending(0));
    settle(50);

    /* GO's lamp (Pad 4) and a free pad's (Pad 6), sent in one turn: none
       goes out at once, one paint of the whole board follows. */
    InputOutputMap *iom = m_doc->inputOutputMap();
    m_stub->m_showControlSent.clear();
    iom->sendFeedBack(0, pad1 + 3, 255, QVariant());
    iom->sendFeedBack(0, pad1 + 5, 255, QVariant());
    iom->sendFeedBack(0, 70, 200, QVariant());              // K1 (the GM): no pad
    QCOMPARE(int(paints().size()), 0);                      // not one per lamp
    QList<QColor> now = setup->padColours(0);
    QCOMPARE(int(now.size()), 8);
    QCOMPARE(now.at(3), QColor(0, 255, 0));                 // GO: green
    QCOMPARE(now.at(5), QColor(0, 90, 255));                // a free pad: blue
    QCOMPARE(now.at(0), QColor(0, 0, 0));                   // Shift, unlit
    settle();
    QVERIFY(!paints().isEmpty());
    QCOMPARE(paints().last(), SurfaceSetup::lpd8Mk2Colours(setup->padColours(0)));
    QVERIFY(int(paints().size()) <= 2);
    // Dim ("ready"), then off.
    iom->sendFeedBack(0, pad1 + 3, 30, QVariant());
    QVERIFY(setup->padColours(0).at(3).green() > 0 && setup->padColours(0).at(3).green() < 64);
    iom->sendFeedBack(0, pad1 + 3, 0, QVariant());
    QCOMPARE(setup->padColours(0).at(3), QColor(0, 0, 0));
    // STOP's lamp is red, Back's amber, Shift's white.
    iom->sendFeedBack(0, pad1 + 7, 255, QVariant());
    iom->sendFeedBack(0, pad1 + 2, 255, QVariant());
    iom->sendFeedBack(0, pad1, 255, QVariant());
    QCOMPARE(setup->padColours(0).at(7), QColor(255, 0, 0));
    QCOMPARE(setup->padColours(0).at(2), QColor(255, 150, 0));
    QCOMPARE(setup->padColours(0).at(0), QColor(255, 255, 255));
    settle();
    QCOMPARE(padIn(paints().last(), 7), setup->padColours(0).at(7));
    // A replug: painted as the app has them, not left in the board's own colours.
    QVERIFY(board.unplug());
    m_stub->m_showControlSent.clear();
    QVERIFY(board.replug());
    QTRY_VERIFY(!paints().isEmpty());
    QTRY_VERIFY(!setup->initAgainPending(0));
    settle(50);
    QCOMPARE(paints().last(), SurfaceSetup::lpd8Mk2Colours(setup->padColours(0)));

    // The lamp test lights each pad through the same message.
    m_stub->m_showControlSent.clear();
    // Walked by hand with no event loop, as a slow host's loop would run it:
    // each step's lamps are on the wire before the next step, whatever the
    // timers do (Windows CI lost Pad 1 to a coalesced paint that never came).
    setup->setLampTestStepMs(3600000);
    QString why;
    QVERIFY2(setup->startLampTest(0, &why), qPrintable(why));
    auto litPad1 = [&]() {
        for (const QByteArray &p : paints())
            if (padIn(p, 0) != QColor(0, 0, 0))
                return true;
        return false;
    };
    for (int guard = 0; setup->lampTestRunning() && guard < 100; ++guard)
        setup->lampTestStep();
    QVERIFY(!setup->lampTestRunning());
    QVERIFY2(litPad1(), "the lamp test never lit Pad 1");
    // And on the clock: the same test, 5 ms steps, runs to its end.
    setup->setLampTestStepMs(5);
    QVERIFY2(setup->startLampTest(0, &why), qPrintable(why));
    QTRY_VERIFY_WITH_TIMEOUT(!setup->lampTestRunning(), 10000);

    // The original LPD8 lights by note: never sent the mk2's SysEx.
    m_stub->m_showControlSent.clear();
    SimMidiDevice old(m_doc, m_stub, QStringLiteral("LPD8"), 1, QStringLiteral("Akai LPD8"));
    QVERIFY2(old.plug(), qPrintable(old.lastError()));
    iom->sendFeedBack(1, 128 + 39, 255, QVariant());
    settle();
    for (const auto &sent : std::as_const(m_stub->m_showControlSent))
        QVERIFY2(sent.first != quint32(old.line()), qPrintable(hex(sent.second)));
}

void SurfaceSim_Test::anOlderCopyOfASurfaceProfileIsNotUsed()
{
    // A copy that lacks controls the layout draws: the old QLC+ APC40 mkII.
    QFile built(apcFile());
    QVERIFY(built.open(QIODevice::ReadOnly));
    QString text = QString::fromUtf8(built.readAll());
    const QRegularExpression block(QStringLiteral("<Channel Number=\"4117\">.*?</Channel>\\r?\\n"),
                                   QRegularExpression::DotMatchesEverythingOption);
    QVERIFY(text.contains(block));
    QString old = text;
    old.remove(block);
    QTemporaryDir user;
    QVERIFY(user.isValid());
    const QString oldPath = user.filePath(QStringLiteral("Akai-APC40-mkII.qxi"));
    QFile out(oldPath);
    QVERIFY(out.open(QIODevice::WriteOnly));
    out.write(old.toUtf8());
    out.close();

    auto dirOf = [](const QString &path) {
        QDir d(path);
        d.setFilter(QDir::Files);
        d.setNameFilters(QStringList() << QStringLiteral("*.qxi"));
        return d;
    };
    InputOutputMap *iom = m_doc->inputOutputMap();
    iom->loadProfiles(dirOf(user.path()));              // the user's folder first, as the app does
    iom->loadProfiles(dirOf(profileDir()));
    QLCInputProfile *used = iom->profile(kApc);
    QVERIFY(used != nullptr);
    QVERIFY2(used->channel(4117) != nullptr, "the user's older copy shadows the built-in profile");
    QVERIFY(QDir::cleanPath(used->path()) != QDir::cleanPath(oldPath));
    QCOMPARE(iom->shadowedProfiles().size(), 1);
    QVERIFY(iom->shadowedProfiles().first().builtInUsed);
    QCOMPARE(QDir::cleanPath(iom->shadowedProfiles().first().path), QDir::cleanPath(oldPath));
    const QStringList notes = iom->shadowedProfileNotes();
    QCOMPARE(notes.size(), 1);
    QVERIFY2(notes.first().contains(QDir::cleanPath(oldPath)) && notes.first().contains(QStringLiteral("older")),
             qPrintable(notes.first()));
    QVERIFY2(QFileInfo::exists(oldPath), "the user's file is left alone");
    // The board's Match is still the type's: a patch by name finds it.
    QCOMPARE(iom->profileForDevice(QStringLiteral("APC40 mkII")), kApc);

    // A copy that still fits the layout is the user's own, and is used.
    QTemporaryDir fresh;
    QVERIFY(fresh.isValid());
    const QString goodPath = fresh.filePath(QStringLiteral("Akai-APC40-mkII.qxi"));
    QVERIFY(QFile::copy(apcFile(), goodPath));
    Doc other(this);
    other.inputOutputMap()->loadProfiles(dirOf(fresh.path()));
    other.inputOutputMap()->loadProfiles(dirOf(profileDir()));
    QCOMPARE(QDir::cleanPath(other.inputOutputMap()->profile(kApc)->path()), QDir::cleanPath(goodPath));
    QVERIFY(other.inputOutputMap()->shadowedProfileNotes().isEmpty());
}

void SurfaceSim_Test::aGoneBoardHandsItsRolesToTheNewOne()
{
    const QString maizeName = QStringLiteral("MaizeDMX Playback Controller");
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("MaizeDMX-Playback-Controller.qxi")) != nullptr);
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("Akai-APC64.qxi")) != nullptr);
    SimMidiDevice maize(m_doc, m_stub, QStringLiteral("USB2.0-MIDI Port 1"), 0, maizeName);
    QVERIFY2(maize.plug(), qPrintable(maize.lastError()));
    settle();
    DeskRecord *desk = m_doc->deskRecord();
    const QString maizeId = desk->identityOfUniverse(0);
    QCOMPARE(desk->binding(DeskRecord::Go).identity, maizeId);
    // The old board is unplugged; a new surface comes online.
    QVERIFY(maize.unplug());
    settle();
    QSignalSpy cut(desk, &DeskRecord::cutOver);
    SimMidiDevice apc64(m_doc, m_stub, QStringLiteral("APC64 DAW"), 1, QStringLiteral("Akai APC64"));
    QVERIFY2(apc64.plug(), qPrintable(apc64.lastError()));
    settle();
    QCOMPARE(cut.count(), 1);
    const QString apcId = desk->identityOfUniverse(1);
    QVERIFY(apcId != maizeId);
    // The core roles (the spotter's hazard roles are learned, never seeded).
    for (DeskRecord::Role r : DeskRecord::roles())
        if (!DeskRecord::isHazardRole(r))
            QCOMPARE(desk->binding(r).identity, apcId);
    QCOMPARE(desk->binding(DeskRecord::Go).channel, quint32(128 + 91));
    QCOMPARE(desk->binding(DeskRecord::Back).channel, quint32(128 + 92));
    QCOMPARE(desk->binding(DeskRecord::Stop).channel, quint32(128 + 119));
    QCOMPARE(desk->binding(DeskRecord::GrandMaster).channel, quint32((7 << 12) | 513));
    const QString text = cut.first().first().toString();
    QVERIFY2(text.contains(QStringLiteral("GO, Back, STOP and Grand Master moved to APC64 from USB2.0-MIDI Port 1")),
             qPrintable(text));
    QVERIFY(desk->isLive(DeskRecord::Go));

    // Undo: the roles go back to the board they came from, and stay there.
    QVERIFY(desk->canUndoCutOver());
    QVERIFY(desk->undoCutOver());
    QCOMPARE(desk->binding(DeskRecord::Go).identity, maizeId);
    QCOMPARE(desk->binding(DeskRecord::Go).channel, quint32(128 + 14));
    QCOMPARE(desk->binding(DeskRecord::GrandMaster).channel, quint32(10));
    QVERIFY(!desk->canUndoCutOver());
    QVERIFY(!desk->seedDefaults());
    QCOMPARE(desk->binding(DeskRecord::Go).identity, maizeId);
    QCOMPARE(cut.count(), 1);
}

/* The show's PIN (Q319) guards what a person changes. With one set, a board
   new to this computer had no GO, STOP or Grand Master and said nothing, and
   a spare plugged in for a dead one in the middle of the show had none. */
void SurfaceSim_Test::aBoardSetsItselfUpWithAPinSet()
{
    const QString maizeName = QStringLiteral("MaizeDMX Playback Controller");
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("MaizeDMX-Playback-Controller.qxi")) != nullptr);
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("Akai-APC64.qxi")) != nullptr);
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("1234")));
    DeskRecord *desk = m_doc->deskRecord();
    QVERIFY(desk->isLocked());
    // A Teaching show is no different: GO is free there from a key or a
    // board, and what Teaching does hold back stays held.
    m_doc->teachingSettings()->setEnabled(true);
    SimMidiDevice maize(m_doc, m_stub, QStringLiteral("USB2.0-MIDI Port 1"), 0, maizeName);
    QVERIFY2(maize.plug(), qPrintable(maize.lastError()));
    settle();
    const QString maizeId = desk->identityOfUniverse(0);
    QVERIFY(!maizeId.isEmpty());
    for (DeskRecord::Role r : { DeskRecord::Go, DeskRecord::Back, DeskRecord::Stop, DeskRecord::GrandMaster })
        QVERIFY2(desk->binding(r).identity == maizeId && desk->isLive(r), qPrintable(DeskRecord::roleName(r)));
    // Never a hazard's hold, arm or kill key; and a person's change still asks.
    for (DeskRecord::Role r : DeskRecord::roles())
        if (DeskRecord::isHazardRole(r))
            QVERIFY(!desk->isSet(r));
    QVERIFY(desk->isLocked());
    QVERIFY(!desk->clear(DeskRecord::Go));
    QVERIFY(desk->isSet(DeskRecord::Go));
    QVERIFY(m_doc->teachingSettings()->holdsOutput());
    m_doc->teachingSettings()->setEnabled(false);

    // Dead in the middle of the show: the spare takes over, and its Undo works.
    m_doc->setMode(Doc::Operate);
    QVERIFY(maize.unplug());
    settle();
    QSignalSpy cut(desk, &DeskRecord::cutOver);
    SimMidiDevice apc64(m_doc, m_stub, QStringLiteral("APC64 DAW"), 1, QStringLiteral("Akai APC64"));
    QVERIFY2(apc64.plug(), qPrintable(apc64.lastError()));
    settle();
    QCOMPARE(cut.count(), 1);
    const QString apcId = desk->identityOfUniverse(1);
    QVERIFY(apcId != maizeId);
    QCOMPARE(desk->binding(DeskRecord::Go).identity, apcId);
    QCOMPARE(desk->binding(DeskRecord::Stop).identity, apcId);
    QVERIFY(desk->isLive(DeskRecord::Go));
    QVERIFY(desk->isLocked());
    QVERIFY(desk->undoCutOver());
    QCOMPARE(desk->binding(DeskRecord::Go).identity, maizeId);
}

void SurfaceSim_Test::aBoardSetUpBeforeThePinStaysUnderIt()
{
    // Its roles went to it with no PIN: taking them away is a change a
    // person makes, so the PIN set since holds it.
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("MaizeDMX-Playback-Controller.qxi")) != nullptr);
    SimMidiDevice maize(m_doc, m_stub, QStringLiteral("USB2.0-MIDI Port 1"), 0,
                        QStringLiteral("MaizeDMX Playback Controller"));
    QVERIFY2(maize.plug(), qPrintable(maize.lastError()));
    settle();
    DeskRecord *desk = m_doc->deskRecord();
    const QString maizeId = desk->identityOfUniverse(0);
    QCOMPARE(desk->binding(DeskRecord::Go).identity, maizeId);
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("1234")));
    QVERIFY(!desk->releaseSeeded(maizeId));
    QCOMPARE(desk->binding(DeskRecord::Go).identity, maizeId);
}

void SurfaceSim_Test::aBoardThatIsHereKeepsItsRoles()
{
    const QString maizeName = QStringLiteral("MaizeDMX Playback Controller");
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("MaizeDMX-Playback-Controller.qxi")) != nullptr);
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("Akai-APC64.qxi")) != nullptr);
    SimMidiDevice maize(m_doc, m_stub, QStringLiteral("USB2.0-MIDI Port 1"), 0, maizeName);
    QVERIFY2(maize.plug(), qPrintable(maize.lastError()));
    settle();
    DeskRecord *desk = m_doc->deskRecord();
    const QString maizeId = desk->identityOfUniverse(0);
    QSignalSpy cut(desk, &DeskRecord::cutOver);
    // A role the Maize has no default for: free, so the APC64 may take it later.
    SimMidiDevice apc64(m_doc, m_stub, QStringLiteral("APC64 DAW"), 1, QStringLiteral("Akai APC64"));
    QVERIFY2(apc64.plug(), qPrintable(apc64.lastError()));
    settle();
    QCOMPARE(cut.count(), 0);
    for (DeskRecord::Role r : DeskRecord::roles())
        if (!DeskRecord::isHazardRole(r))
            QCOMPARE(desk->binding(r).identity, maizeId);
    QVERIFY(!desk->canUndoCutOver());
    // Its replug moves nothing either.
    QVERIFY(SurfaceScenarios::unplugReplug(&apc64));
    settle();
    QCOMPARE(desk->binding(DeskRecord::Go).identity, maizeId);

    // The Maize lets go of GO: the APC64, which waited for it, is given it.
    QVERIFY(desk->clear(DeskRecord::Go));
    QVERIFY(desk->seedDefaults());
    QCOMPARE(desk->binding(DeskRecord::Go).identity, desk->identityOfUniverse(1));
    QCOMPARE(desk->binding(DeskRecord::Go).channel, quint32(128 + 91));
    QCOMPARE(desk->binding(DeskRecord::Back).identity, maizeId);
    QCOMPARE(cut.count(), 0);
}

void SurfaceSim_Test::aLampForAControlTheBoardLacksIsNotSent()
{
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("Akai-APCMini-mk2.qxi")) != nullptr);
    SimMidiDevice mini(m_doc, m_stub, QStringLiteral("APC mini mk2 Control"), 0);
    QVERIFY2(mini.plug(), qPrintable(mini.lastError()));
    const quint32 list = runList(m_doc);
    ControlMap *cm = m_doc->controlMap();
    mini.forgetLamps();
    const quint32 mine = 128 + 10;              // a pad of the board
    const quint32 foreign = (8 << 12) | 129;    // MIDI channel 9, note 1: learned on the PMJ
    cm->setBinding({ 0, mine, ControlMap::cueList(list), ControlMap::Toggle });
    cm->setBinding({ 0, foreign, ControlMap::cueList(list), ControlMap::Toggle });
    cm->resendFeedback();
    settle(50);
    QVERIFY2(mini.lampMessages(mine) >= 1, "the board's own pad gets its lamp");
    QCOMPARE(mini.lampMessages(foreign), 0);
}

void SurfaceSim_Test::theMaizeDmxHasAPager()
{
    const QString name = QStringLiteral("MaizeDMX Playback Controller");
    QLCInputProfile *p = mapProfile(m_doc, profileDir() + QStringLiteral("MaizeDMX-Playback-Controller.qxi"));
    QVERIFY(p != nullptr);
    const QList<PageSet> sets = PageSet::forProfile(name);
    QVERIFY(!sets.isEmpty());
    const PageSet &set = sets.first();
    QCOMPARE(set.pages().size(), 2);
    QCOMPARE(set.pages().at(0).name, QStringLiteral("Colour"));
    QCOMPARE(set.pages().at(1).name, QStringLiteral("Move"));
    QCOMPARE(set.pages().at(0).key, quint32(171));      // X7
    QCOMPARE(set.pages().at(1).key, quint32(172));      // X9
    QVERIFY2(set.check(SurfaceLayout::forProfile(name), p).isEmpty(),
             qPrintable(set.check(SurfaceLayout::forProfile(name), p).join(QStringLiteral("\n"))));
    // The keys are neither a desk role nor a lamp-less control: both have a lamp.
    const SurfaceLayout layout = SurfaceLayout::forProfile(name);
    for (quint32 k : { quint32(171), quint32(172) })
    {
        QVERIFY(layout.roleOn(k).isEmpty());
        QCOMPARE(layout.controls().at(layout.indexOf(k)).lamp, SurfaceLayout::Led);
    }
    // The LEDs above the faders are lights, never knobs.
    int leds = 0;
    for (const SurfaceLayout::Control &c : layout.controls())
    {
        QVERIFY2(c.kind != SurfaceLayout::Knob && c.kind != SurfaceLayout::Encoder, qPrintable(c.face));
        leds += c.kind == SurfaceLayout::Indicator ? 1 : 0;
    }
    QCOMPARE(leds, 11);
}

/****************************************************************************
 * Setting up a controller: the device's own config (SurfaceSetup)
 ****************************************************************************/

namespace
{
/* The board in the PMJ's real layout: each button's LED, as his profiler's
   identify found them (SurfaceSetup's shipped pairing). */
void pmjLayout(SimOpenDeck &deck, const QList<SurfaceSetup::LampPair> &pairs)
{
    for (const SurfaceSetup::LampPair &p : pairs)
        deck.setUnder(p.note, p.led);
}
}

void SurfaceSim_Test::theLampCheckReadsTheBoard()
{
    QVERIFY(mapProfile(m_doc, pmjFile()) != nullptr);
    SimMidiDevice pmj(m_doc, m_stub, kPmj, 0, kPmj);
    QVERIFY2(pmj.plug(), qPrintable(pmj.lastError()));
    SimOpenDeck deck(m_stub, &pmj);
    SurfaceSetup *setup = m_doc->surfaceSetup();
    QVERIFY(setup != nullptr);
    QCOMPARE(setup->universes(), QList<quint32>() << 0);
    QCOMPARE(setup->lastCheck(0).state, SurfaceSetup::Check::NotChecked);

    // Every one of the 54 paired buttons: its LED is on note i, channel 1.
    const SurfaceSetup::Check c = setup->check(0);
    QCOMPARE(c.state, SurfaceSetup::Check::Misplaced);
    QCOMPARE(c.lamps, 54);
    QCOMPARE(c.misplaced, 54);
    QVERIFY2(c.text.startsWith(QStringLiteral("54 of 54 lamps aren't under their buttons")), qPrintable(c.text));
    // The 128 LEDs were read in parts of 32 (a part-0 read would see 32).
    QCOMPARE(setup->lampCount(0), 128);
    QCOMPARE(deck.writes(), 0);

    // One lamp put right by hand on the board: 53 left.
    deck.setValue(4, 3, 17, 0);
    deck.setValue(4, 7, 17, 9);
    QCOMPARE(setup->check(0).misplaced, 53);
    QVERIFY(setup->lastCheck(0).text.startsWith(QStringLiteral("53 of 54")));
    // A static LED does not listen, whatever its note.
    deck.setValue(4, 5, 17, 10);
    QCOMPARE(setup->check(0).misplaced, 54);
}

void SurfaceSim_Test::aSlowBoardIsNotWaitedForForever()
{
    // Each answer just in time, and always a full page: 4 x 32 questions.
    OpenDeckLink *asker = nullptr;
    QObject board;
    OpenDeckLink link([&](const QByteArray &msg) {
        QTimer::singleShot(40, &board, [&asker, msg]() {
            QByteArray reply = msg.left(msg.size() - 1);
            reply[4] = char(1);
            for (int i = 0; i < 32; ++i)
                reply.append(char(0)).append(char(i));
            asker->deliver(reply.append(char(0xF7)));
        });
        return true;
    }, 100);
    asker = &link;
    QElapsedTimer took;
    took.start();
    QVERIFY(link.readLeds().isEmpty());
    QVERIFY2(took.elapsed() < 2000, qPrintable(QStringLiteral("%1 ms").arg(took.elapsed())));
    QCOMPARE(link.lastError(), QStringLiteral("the board answers too slowly"));
    // Asked again (a backup, a write): its own time.
    QVERIFY(link.handshake());
}

void SurfaceSim_Test::alignBacksUpAndUndoRestores()
{
    QVERIFY(mapProfile(m_doc, pmjFile()) != nullptr);
    SimMidiDevice pmj(m_doc, m_stub, kPmj, 0, kPmj);
    QVERIFY2(pmj.plug(), qPrintable(pmj.lastError()));
    SimOpenDeck deck(m_stub, &pmj);
    SurfaceSetup *setup = m_doc->surfaceSetup();
    pmjLayout(deck, setup->pairing(0));
    const auto factory = deck.tables();

    // Go (note 0, channel 9) lights nothing as it left the factory.
    QCOMPARE(deck.litBy(9, 0), -1);
    QVERIFY(setup->lastBackup(0).isEmpty());

    QString error;
    QVERIFY2(setup->align(0, false, &error), qPrintable(error));
    // The backup first: on disk, the whole factory config.
    const QString backup = setup->lastBackup(0);
    QVERIFY(!backup.isEmpty());
    QVERIFY(backup.startsWith(m_backups.path()));
    OpenDeckLink::Tables saved;
    QVERIFY(OpenDeckLink::loadBackup(backup, &saved));
    QCOMPARE(saved, factory);

    // Each lamp is under its own button now: Go lights the LED under Go.
    QCOMPARE(deck.litBy(9, 0), deck.ledUnder(0));
    QCOMPARE(deck.litBy(9, 0), 17);
    for (const SurfaceSetup::LampPair &p : setup->pairing(0))
        QCOMPARE(deck.litBy(9, p.note), deck.ledUnder(p.note));
    QCOMPARE(deck.writes(), 54 * 4);
    QCOMPARE(setup->lastCheck(0).state, SurfaceSetup::Check::Aligned);
    QVERIFY(setup->lastCheck(0).text.contains(QStringLiteral("All 54 lamps are under their buttons")));
    QCOMPARE(setup->check(0).misplaced, 0);

    // Undo Align: the factory order back, the aligned one kept (redo).
    const auto aligned = deck.tables();
    QVERIFY2(setup->undoAlign(0, false, &error), qPrintable(error));
    QCOMPARE(deck.tables(), factory);
    QCOMPARE(deck.litBy(9, 0), -1);
    QVERIFY(setup->lastBackup(0).isEmpty());
    const QStringList kept = QDir(m_backups.path()).entryList({ QStringLiteral("*pre-restore*.json") });
    QCOMPARE(kept.size(), 1);
    QVERIFY(OpenDeckLink::loadBackup(m_backups.path() + QLatin1Char('/') + kept.first(), &saved));
    QCOMPARE(saved, aligned);
    // Nothing left to undo.
    QVERIFY(!setup->undoAlign(0, false, &error));
}

void SurfaceSim_Test::aWriteIsRefusedInOperate()
{
    QVERIFY(mapProfile(m_doc, pmjFile()) != nullptr);
    SimMidiDevice pmj(m_doc, m_stub, kPmj, 0, kPmj);
    QVERIFY2(pmj.plug(), qPrintable(pmj.lastError()));
    SimOpenDeck deck(m_stub, &pmj);
    SurfaceSetup *setup = m_doc->surfaceSetup();
    m_doc->setMode(Doc::Operate);
    QString error;
    QVERIFY(!setup->align(0, false, &error));
    QVERIFY2(error.contains(QStringLiteral("Operate")), qPrintable(error));
    QVERIFY(!setup->beginIdentify(0, false, &error));
    QCOMPARE(deck.writes(), 0);
    QVERIFY(setup->lastBackup(0).isEmpty());
    // Reading is not writing: the check still works in Operate.
    QCOMPARE(setup->check(0).state, SurfaceSetup::Check::Misplaced);
    // Confirmed by the person: written.
    QVERIFY2(setup->align(0, true, &error), qPrintable(error));
    QCOMPARE(deck.writes(), 54 * 4);
    m_doc->setMode(Doc::Design);
}

void SurfaceSim_Test::aSilentBoardIsSaidAndNotWritten()
{
    QVERIFY(mapProfile(m_doc, pmjFile()) != nullptr);
    SimMidiDevice pmj(m_doc, m_stub, kPmj, 0, kPmj);
    QVERIFY2(pmj.plug(), qPrintable(pmj.lastError()));
    SimOpenDeck deck(m_stub, &pmj);
    deck.setDeaf(true);
    SurfaceSetup *setup = m_doc->surfaceSetup();
    setup->setTimeout(30);
    const SurfaceSetup::Check c = setup->check(0);
    QCOMPARE(c.state, SurfaceSetup::Check::NoAnswer);
    QVERIFY2(c.text.contains(QStringLiteral("did not answer")), qPrintable(c.text));
    QString error;
    QVERIFY(!setup->align(0, false, &error));
    QVERIFY2(error.contains(QStringLiteral("nothing was written")), qPrintable(error));
    QCOMPARE(deck.writes(), 0);
    QVERIFY(QDir(m_backups.path()).entryList(QDir::Files).isEmpty());
}

void SurfaceSim_Test::identifyPairsLampsAndPutsTheBoardBack()
{
    QVERIFY(mapProfile(m_doc, pmjFile()) != nullptr);
    SimMidiDevice pmj(m_doc, m_stub, kPmj, 0, kPmj);
    QVERIFY2(pmj.plug(), qPrintable(pmj.lastError()));
    SimOpenDeck deck(m_stub, &pmj);
    SurfaceSetup *setup = m_doc->surfaceSetup();
    // A board whose LEDs are Static: nothing would light for Identify.
    for (int i = 0; i < SimOpenDeck::Leds; ++i)
        deck.setValue(4, 5, i, 10);
    const auto before = deck.tables();

    QString error;
    QVERIFY2(setup->beginIdentify(0, false, &error), qPrintable(error));
    QCOMPARE(setup->lampCount(0), 128);
    for (int i = 0; i < SimOpenDeck::Leds; ++i)
        QCOMPARE(deck.litBy(1, i), i);

    // LED 17 flashes (note 17, channel 1); the person presses Go, under it.
    pmj.forgetLamps();
    setup->flashLamp(0, 17, true);
    const QList<SimMidiDevice::Out> out = pmj.takeOutput();
    QCOMPARE(out.size(), 1);
    QCOMPARE(QString::fromLatin1(out.first().midi.toHex(' ')), QStringLiteral("90 11 7f"));
    QCOMPARE(deck.litBy(1, 17), 17);
    SurfaceSetup::LampPair pair;
    QVERIFY(SurfaceSetup::pairFromChannel(kGo, 17, &pair));
    QCOMPARE(pair.channel, 9);
    QCOMPARE(pair.note, 0);
    QVERIFY(!SurfaceSetup::pairFromChannel(kMaster, 1, &pair));     // a fader: no lamp

    QVERIFY2(setup->endIdentify(0, { pair }, &error), qPrintable(error));
    QCOMPARE(deck.tables(), before);
    // The pairing found is this board's now (in place of the shipped one).
    QCOMPARE(setup->pairing(0).size(), 1);
    QCOMPARE(setup->pairing(0).first().led, 17);
    QCOMPARE(setup->check(0).lamps, 1);
}

void SurfaceSim_Test::theInitIsSentOnPatchReplugAndWake()
{
    const QString apc = QStringLiteral("Akai APC40 mkII");
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("Akai-APC40-mkII.qxi")) != nullptr);
    const QString ableton = QStringLiteral("f0 47 7f 29 60 00 04 41 09 00 05 f7");
    auto sends = [this, &ableton]() {
        int n = 0;
        for (const auto &m : std::as_const(m_stub->m_showControlSent))
            n += hex(m.second) == ableton ? 1 : 0;
        return n;
    };
    SimMidiDevice board(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, apc);
    QVERIFY2(board.plug(), qPrintable(board.lastError()));
    SurfaceSetup *setup = m_doc->surfaceSetup();
    QCOMPARE(setup->universes(), QList<quint32>() << 0);
    // Patched: its Ableton mode, out of its own port.
    QVERIFY(sends() >= 1);
    QCOMPARE(int(m_stub->m_showControlSent.last().first), board.line());
    QCOMPARE(setup->lastCheck(0).state, SurfaceSetup::Check::InitOnly);
    QVERIFY(setup->lastCheck(0).text.contains(QStringLiteral("Ableton mode")));

    // A replug: sent again (the board lost it with its power).
    m_stub->m_showControlSent.clear();
    QVERIFY(board.unplug());
    m_stub->m_showControlSent.clear();
    QVERIFY(board.replug());
    QTRY_VERIFY(sends() >= 1);

    // A wake: sent again once the devices are back.
    m_stub->m_showControlSent.clear();
    ControllerKeepAlive *ka = m_doc->programmer()->controllerKeepAlive();
    QVERIFY(ka != nullptr);
    emit ka->woke(60000);
    QCOMPARE(sends(), 0);
    QTRY_VERIFY_WITH_TIMEOUT(sends() == 1, 4000);

    // A board with nothing to set (the PMJ is set by its check) gets no init.
    QVERIFY(!setup->sendInit(5));
}

void SurfaceSim_Test::aRescanThatFindsNothingSaysSo()
{
    m_stub->m_linesAreHardware = true;
    m_stub->m_lineNames = { QStringLiteral("PMJ Black 1") };
    QStringList found;
    const QString nothing = SurfaceSetup::rescanControllers(m_doc, &found);
    QVERIFY(found.isEmpty());
    QVERIFY2(nothing.startsWith(QStringLiteral("No new controller found.")), qPrintable(nothing));
    QVERIFY(nothing.contains(QStringLiteral("power")));
    QVERIFY(nothing.contains(QStringLiteral("charge-only")));
    QVERIFY(m_stub->m_rescanCalled > 0);

    // The APC40 mkII powered on: found by name.
    m_stub->m_onRescan = [this]() { m_stub->m_lineNames << QStringLiteral("APC40 mkII"); };
    const QString text = SurfaceSetup::rescanControllers(m_doc, &found);
    QCOMPARE(found, QStringList() << QStringLiteral("APC40 mkII"));
    QCOMPARE(text, QStringLiteral("Found APC40 mkII."));
}

void SurfaceSim_Test::identifyHoldsTheKeysJobs()
{
    QVERIFY(mapProfile(m_doc, pmjFile()) != nullptr);
    SimMidiDevice pmj(m_doc, m_stub, kPmj, 0, kPmj);
    QVERIFY2(pmj.plug(), qPrintable(pmj.lastError()));
    SimOpenDeck deck(m_stub, &pmj);
    runList(m_doc);
    QVERIFY(deskOn(m_doc, DeskRecord::Stop, 0, kPmj, kFavorites));
    QVERIFY(deskOn(m_doc, DeskRecord::Go, 0, kPmj, kGo));
    QVERIFY(deskOn(m_doc, DeskRecord::Back, 0, kPmj, kBack));
    // A show trigger on 1-Down (note 1): a scene.
    Fixture *fxi = m_doc->fixtures().isEmpty() ? nullptr : m_doc->fixtures().first();
    QVERIFY(fxi != nullptr);
    Scene *sc = new Scene(m_doc);
    sc->setName(QStringLiteral("Warm"));
    sc->addFixture(fxi->id());
    sc->setValue(fxi->id(), 0, 255);
    m_doc->addFunction(sc);
    const quint32 down1 = pmj.channelOf(QStringLiteral("1-Down"));
    m_doc->controlMap()->setBinding({ 0, down1, ControlMap::function(sc->id()), ControlMap::Toggle });
    ControlMap *cm = m_doc->controlMap();
    cm->setDumpWindowMs(0);
    QList<int> commands;
    m_doc->showControl()->setRunHandler([&commands](const ShowControl::Request &r, ShowControl::Route) {
        commands << int(r.command);
        return true;
    });
    auto count = [&commands](ShowControl::Command c) { return int(commands.count(int(c))); };
    QTest::qWait(300);      // past a fresh patch's dump window

    SurfaceSetup *setup = m_doc->surfaceSetup();
    QString error;
    QVERIFY2(setup->beginIdentify(0, false, &error), qPrintable(error));
    QCOMPARE(m_doc->inputOutputMap()->setupListening(), quint32(0));
    // The presses still reach what pairs them (raw input)...
    QSignalSpy raw(m_doc->inputOutputMap(), &InputOutputMap::inputValueChanged);
    QVERIFY(pmj.tap(QStringLiteral("Go")));
    QVERIFY(pmj.tap(QStringLiteral("Back")));
    QVERIFY(pmj.tap(QStringLiteral("1-Down")));
    settle();
    m_doc->masterTimer()->timerTick();
    QCoreApplication::processEvents();
    bool heardGo = false;
    for (const QList<QVariant> &a : std::as_const(raw))
        heardGo = heardGo || (a.at(1).toUInt() == kGo && a.at(2).toUInt() > 0);
    QVERIFY(heardGo);
    SurfaceSetup::LampPair pair;
    QVERIFY(SurfaceSetup::pairFromChannel(kGo, 17, &pair));
    // ...and do no job: no GO, no Back, no scene.
    QCOMPARE(count(ShowControl::Go), 0);
    QCOMPARE(count(ShowControl::Back), 0);
    QVERIFY2(!sc->isRunning(), "1-Down played its scene during Identify");
    // The desk's STOP still stops (the PMJ's is Seq + O).
    QVERIFY(pmj.chord({ QStringLiteral("Seq"), QStringLiteral("O") }));
    settle();
    QCOMPARE(count(ShowControl::AllOff), 1);

    QVERIFY2(setup->endIdentify(0, { pair }, &error), qPrintable(error));
    QCOMPARE(m_doc->inputOutputMap()->setupListening(), UINT_MAX);
    // Identify over: Go is the desk's GO again.
    QTest::qWait(300);
    QVERIFY(pmj.tap(QStringLiteral("Go")));
    settle();
    QCOMPARE(count(ShowControl::Go), 1);
    m_doc->showControl()->setRunHandler(ShowControl::RunHandler());
    cm->setDumpWindowMs(500);
}

void SurfaceSim_Test::identifyHasTheLampsThenGivesThemBack()
{
    QVERIFY(mapProfile(m_doc, pmjFile()) != nullptr);
    SimMidiDevice pmj(m_doc, m_stub, kPmj, 0, kPmj);
    QVERIFY2(pmj.plug(), qPrintable(pmj.lastError()));
    SimOpenDeck deck(m_stub, &pmj);
    // A show trigger on 1-Down: the Control Map owns its lamp.
    Scene *sc = new Scene(m_doc);
    m_doc->addFunction(sc);
    const quint32 down1 = pmj.channelOf(QStringLiteral("1-Down"));
    m_doc->controlMap()->setBinding({ 0, down1, ControlMap::function(sc->id()), ControlMap::Toggle });
    settle();
    InputOutputMap *iom = m_doc->inputOutputMap();
    auto sentTo = [this](quint32 channel) {
        int n = 0;
        for (const QPair<quint32, uchar> &f : std::as_const(m_stub->m_feedback))
            n += f.first == channel ? 1 : 0;
        return n;
    };

    SurfaceSetup *setup = m_doc->surfaceSetup();
    QString error;
    QVERIFY2(setup->beginIdentify(0, false, &error), qPrintable(error));
    m_stub->m_feedback.clear();
    // Identify flashes lamp after lamp: nothing else lights the board meanwhile.
    QVERIFY(!iom->sendFeedBack(0, down1, 255, QVariant()));
    m_doc->controlMap()->resendFeedback();
    QCOMPARE(sentTo(down1), 0);
    // Its own flashes still go out.
    setup->flashLamp(0, 3, true);
    QCOMPARE(sentTo(128 + 3), 1);

    // Identify over: each owner sends its own lamp again, recorded as sent.
    m_stub->m_feedback.clear();
    QVERIFY2(setup->endIdentify(0, {}, &error), qPrintable(error));
    QCOMPARE(iom->setupListening(), UINT_MAX);
    QVERIFY2(sentTo(down1) >= 1, "1-Down's lamp was not sent again after Identify");
    uchar last = 0, wire = 0;
    for (const QPair<quint32, uchar> &f : std::as_const(m_stub->m_feedback))
        if (f.first == down1)
            wire = f.second;
    QVERIFY(iom->lastFeedback(0, down1, &last));
    QCOMPARE(last, wire);
}

void SurfaceSim_Test::theApc64IsNamedAndItsModeChecked()
{
    // The shipped profile (resources/inputprofiles/Akai-APC64.qxi): its pads on channel 7.
    QLCInputProfile *p = mapProfile(m_doc, profileDir() + QStringLiteral("Akai-APC64.qxi"));
    QVERIFY(p != nullptr);
    const QString name = QStringLiteral("Akai APC64");
    QCOMPARE(p->name(), name);
    QVERIFY(p->channel(quint32((6 << 12) | 128)) != nullptr);   // Pad 8-1

    SimMidiDevice board(m_doc, m_stub, QStringLiteral("APC64 DAW"), 0, name);
    SimApc64 apc(m_stub, &board);
    QVERIFY2(board.plug(), qPrintable(board.lastError()));
    SurfaceSetup *setup = m_doc->surfaceSetup();
    QCOMPARE(setup->universes(), QList<quint32>() << 0);
    // Patched: the display is the app's, and says what it is.
    QVERIFY(apc.owned());
    QCOMPARE(apc.text(0), QStringLiteral("qlc"));
    QCOMPARE(apc.text(1), QStringLiteral("console"));
    QCOMPARE(apc.text(2), QString());
    QCOMPARE(apc.malformed(), 0);
    QCOMPARE(hex(SurfaceSetup::apc64Text(0, QStringLiteral("qlc"))),
             QStringLiteral("f0 47 00 53 10 00 05 00 71 6c 63 00 f7"));
    QCOMPARE(hex(SurfaceSetup::apc64Text(2, QString())), QStringLiteral("f0 47 00 53 10 00 02 02 00 f7"));

    // Its power cut and back (a replug): named again.
    QVERIFY(board.unplug());
    apc.powerCycle();
    QVERIFY(board.replug());
    QTRY_VERIFY(apc.owned());
    QCOMPARE(apc.text(1), QStringLiteral("console"));

    // Session mode: asked for by a press. A pad on channel 1 is another mode.
    QVERIFY(setup->lastCheck(0).text.contains(QStringLiteral("Session mode: not checked yet")));
    Scene *sc = new Scene(m_doc);
    m_doc->addFunction(sc);
    const quint32 pad1 = quint32((6 << 12) | 128);
    m_doc->controlMap()->setBinding({ 0, pad1, ControlMap::function(sc->id()), ControlMap::Toggle });
    QVERIFY(setup->beginModeCheck(0));
    QCOMPARE(setup->lastCheck(0).state, SurfaceSetup::Check::WaitingForPress);
    QVERIFY(setup->lastCheck(0).text.startsWith(QStringLiteral("Press SESSION on the APC64")));
    QVERIFY(board.noteOn(1, 0, 127));
    QVERIFY(board.noteOff(1, 0));
    QCOMPARE(setup->lastCheck(0).state, SurfaceSetup::Check::WrongMode);
    QVERIFY2(setup->lastCheck(0).text.contains(QStringLiteral("channel 1")), qPrintable(setup->lastCheck(0).text));
    QTRY_COMPARE(m_doc->inputOutputMap()->setupListening(), UINT_MAX);
    QVERIFY(setup->beginModeCheck(0));
    QVERIFY(board.noteOn(7, 0, 127));
    QVERIFY(board.noteOff(7, 0));
    m_doc->masterTimer()->timerTick();
    QCoreApplication::processEvents();
    QCOMPARE(setup->lastCheck(0).state, SurfaceSetup::Check::InMode);
    QVERIFY2(!sc->isRunning(), "the pad that answered the mode check played its trigger");
    QVERIFY(!setup->isWaitingForPress(0));

    // The app lets go: the display is the APC64's again.
    {
        SurfaceSetup leaving(m_doc);
    }
    QVERIFY(!apc.owned());
}


namespace
{
const QStringList kApc64Ports = { QStringLiteral("APC64 DAW (APC64)"), QStringLiteral("APC64 Notes (APC64)"),
                                  QStringLiteral("APC64 MIDI (APC64)"), QStringLiteral("APC64 Custom (APC64)") };

void loadAllProfiles(Doc *doc)
{
    doc->inputOutputMap()->loadProfiles(QDir(profileDir()));
}
}

void SurfaceSim_Test::realPortNamesFindTheirProfiles()
{
    loadAllProfiles(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    // As CoreMIDI names them on dink (2026-11-27).
    QCOMPARE(iom->profileForDevice("APC40 mkII"), QString("Akai APC40 mkII"));
    QCOMPARE(iom->profileForDevice("APC64 DAW (APC64)"), QString("Akai APC64"));
    QCOMPARE(iom->profileForDevice("APC mini mk2 Control"), QString("Akai APC Mini mk2"));
    QCOMPARE(iom->profileForDevice("PreSonus FP2"), QString("PreSonus FaderPort 2"));
    // Case, a Windows unit, a Linux port suffix, the maker's name.
    QCOMPARE(iom->profileForDevice("apc40 MKII"), QString("Akai APC40 mkII"));
    QCOMPARE(iom->profileForDevice("2- APC40 mkII"), QString("Akai APC40 mkII"));
    QCOMPARE(iom->profileForDevice("APC40 mkII MIDI 1"), QString("Akai APC40 mkII"));
    QCOMPARE(iom->profileForDevice("Akai APC40 mkII"), QString("Akai APC40 mkII"));
    QCOMPARE(iom->profileForDevice("PreSonus FP2 (PreSonus FP2)"), QString("PreSonus FaderPort 2"));
    // Never another model's: the mk1 profiles do not take the mk2 boards.
    QCOMPARE(iom->profileForDevice("APC40"), QString("Akai APC40"));
    QCOMPARE(iom->profileForDevice("APC MINI"), QString("Akai APC Mini"));
    // A board's other ports: not it, but known as part of it.
    for (const QString &port : { QString("APC64 Notes (APC64)"), QString("APC64 MIDI (APC64)"),
                                 QString("APC64 Custom (APC64)") })
    {
        QCOMPARE(iom->profileForDevice(port), QString());
        QCOMPARE(iom->profileOfOtherPort(port), QString("Akai APC64"));
    }
    QCOMPARE(iom->profileForDevice("APC mini mk2 Notes"), QString());
    QCOMPARE(iom->profileOfOtherPort("APC mini mk2 Notes"), QString("Akai APC Mini mk2"));
    QCOMPARE(iom->profileOfOtherPort("APC64 DAW (APC64)"), QString());
    // The MaizeDMX's port is a name many boxes share: asked about, never matched.
    QCOMPARE(iom->profileForDevice("USB2.0-MIDI Port 1"), QString());
    QCOMPARE(iom->profileToAskFor("USB2.0-MIDI Port 1"), QString("MaizeDMX Playback Controller"));
    /* The iCON P1-M: Port 1, as his unit names it (and as older firmware
       did, with its version); its other three ports are part of it, never
       a board of their own. */
    for (const char *name : { "iCON P1-M Port 1", "icon p1-m port 1", "iCON P1-M V1.02 Port 1", "P1-M V1.02" })
        QCOMPARE(iom->profileForDevice(QString::fromLatin1(name)), QString("iCON P1-M"));
    for (const char *name : { "iCON P1-M Port 2", "iCON P1-M Port 3", "iCON P1-M Port 4" })
    {
        QCOMPARE(iom->profileForDevice(QString::fromLatin1(name)), QString());
        QCOMPARE(iom->profileOfOtherPort(QString::fromLatin1(name)), QString("iCON P1-M"));
    }
    for (const char *name : { "iCON P1-M V1.02 Port 4", "MIDIIN2 (P1-M V1.02)", "iCON P1-X Port 1" })
        QCOMPARE(iom->profileForDevice(QString::fromLatin1(name)), QString());
    // Something else entirely: nothing.
    QCOMPARE(iom->profileForDevice("Launchkey MK4 49 MIDI Out"), QString());
    QCOMPARE(iom->profileOfOtherPort("Launchkey MK4 49 MIDI Out"), QString());
}

/* The iCON P1-M's four ports (Port 1 is its DAW port), as CoreMIDI names them. */
const QStringList kP1mPorts = { QStringLiteral("iCON P1-M Port 1"), QStringLiteral("iCON P1-M Port 2"),
                                QStringLiteral("iCON P1-M Port 3"), QStringLiteral("iCON P1-M Port 4") };

void SurfaceSim_Test::aBoardSetUpByItselfIsLitWithoutAPress_data()
{
    QTest::addColumn<QStringList>("ports");
    QTest::addColumn<QString>("port");
    QTest::addColumn<QString>("profile");
    QTest::newRow("APC mini mk2") << QStringList({ "APC mini mk2 Control", "APC mini mk2 Notes" })
                                  << QString("APC mini mk2 Control") << QString("Akai APC Mini mk2");
    QTest::newRow("APC40 mkII") << QStringList({ "APC40 mkII" }) << QString("APC40 mkII") << QString("Akai APC40 mkII");
    QTest::newRow("iCON P1-M") << kP1mPorts << kP1mPorts.first() << QString("iCON P1-M");
    QTest::newRow("APC64") << kApc64Ports << kApc64Ports.first() << QString("Akai APC64");
}

void SurfaceSim_Test::aBoardSetUpByItselfIsLitWithoutAPress()
{
    QFETCH(QStringList, ports);
    QFETCH(QString, port);
    QFETCH(QString, profile);
    loadAllProfiles(m_doc);
    SurfaceAutoPatch *ap = m_doc->surfaceSetup()->autoPatch();
    SurfaceAutoPatch::setDeclined(port, false);
    ap->setDelay(0);
    ap->setEnabled(true, false);
    m_stub->m_linesAreHardware = true;
    m_stub->m_networkDmx = false;
    m_stub->m_hasFeedback = true;
    m_stub->m_acceptShowControl = true;
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    m_stub->m_lineNames = ports;
    emit m_stub->configurationChanged();
    QTRY_COMPARE(patched.count(), 1);
    const quint32 u = patched.first().at(0).toUInt();
    QCOMPARE(patched.first().at(1).toString(), profile);
    settle(50);
    // Every message the app sent its feedback line since the board appeared; nothing was pressed.
    SimMidiDevice board(m_doc, m_stub, port, u, profile);
    const QMap<quint32, int> lamps = board.lamps();
    QVERIFY2(!lamps.isEmpty(), "no lamp was sent to the board after its set-up");
    QVERIFY(ap->undo(u));
    SurfaceAutoPatch::setDeclined(port, false);
    ap->setEnabled(false);
    m_stub->m_hasFeedback = false;
    m_stub->m_acceptShowControl = false;
}

/* Sets up the APC40 mkII by itself on the stub (a universe, a profile, a
   feedback line), then unplugs it: the universe holds the kept patch. */
namespace
{
quint32 setUpAndUnplug(Doc *doc, IOPluginStub *stub, const QString &port, QSignalSpy *patched, SurfaceAutoPatch *ap)
{
    SurfaceAutoPatch::setDeclined(port, false);
    ap->setDelay(0);
    ap->setEnabled(true, false);
    stub->m_linesAreHardware = true;
    stub->m_networkDmx = false;
    stub->m_hasFeedback = true;
    stub->m_acceptShowControl = true;
    stub->m_lineNames = QStringList() << port;
    emit stub->configurationChanged();
    if (!QTest::qWaitFor([&]() { return patched->count() == 1; }, 5000))
        return UINT_MAX;
    const quint32 u = patched->first().at(0).toUInt();
    settle(50);
    stub->m_lineNames = QStringList() << QStringLiteral("(no device)");
    emit stub->configurationChanged();
    settle(50);
    Q_UNUSED(doc)
    return u;
}
}

void SurfaceSim_Test::anUnpluggedBoardIsUsedOnlyWhenTheShowGaveItSomething()
{
    loadAllProfiles(m_doc);
    SurfaceAutoPatch *ap = m_doc->surfaceSetup()->autoPatch();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    const QString port = QStringLiteral("APC40 mkII");
    const quint32 u = setUpAndUnplug(m_doc, m_stub, port, &patched, ap);
    QVERIFY(u != UINT_MAX);
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY2(iom->inputPatch(u) == nullptr || iom->inputPatch(u)->plugin() == nullptr, "it is still plugged in");
    // Only its auto set-up: its jobs (placed), its desk roles at the layout's own keys: not used.
    QVERIFY2(!ap->isUsed(u), qPrintable(ap->usedBy(u).join("; ")));
    QCOMPARE(ap->boardState(u), SurfaceAutoPatch::BoardUnpluggedDefaultOnly);
    QCOMPARE(ap->boardsIn(SurfaceAutoPatch::BoardUnpluggedDefaultOnly), QList<quint32>({ u }));
    QVERIFY(ap->boardsIn(SurfaceAutoPatch::BoardUnpluggedUsed).isEmpty());

    // A trigger a person assigned on one of its controls: used.
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding(ControlMap::Binding(u, 100, ControlMap::job(ControlMap::BlackoutTarget), ControlMap::StartOnly));
    QVERIFY(ap->isUsed(u));
    QCOMPARE(ap->boardState(u), SurfaceAutoPatch::BoardUnpluggedUsed);
    QVERIFY(!ap->usedBy(u).isEmpty());
    QVERIFY(cm->removeBinding(ControlMap::job(ControlMap::BlackoutTarget)));
    QVERIFY(!ap->isUsed(u));

    // A desk role moved off the layout's default key: used.
    DeskRecord *desk = m_doc->deskRecord();
    const QList<DeskRecord::Role> roles = desk->rolesOn(u);
    if (!roles.isEmpty())
    {
        DeskRecord::Binding b = desk->binding(roles.first());
        const DeskRecord::Binding was = b;
        b.channel = was.channel + 1;
        QVERIFY(desk->setBinding(roles.first(), b));
        QVERIFY(ap->isUsed(u));
        QVERIFY(desk->setBinding(roles.first(), was));
        QVERIFY(!ap->isUsed(u));
    }
    ap->setEnabled(false);
    SurfaceAutoPatch::setDeclined(port, false);
    m_stub->m_hasFeedback = false;
    m_stub->m_acceptShowControl = false;
}

namespace
{
void forgetBoard(const QString &port)
{
    QSettings s;
    s.remove(QStringLiteral("surfaces/seen/") + port);
    s.remove(QStringLiteral("surfaces/seenAt/") + port);
    s.remove(QStringLiteral("surfaces/lastUniverse/") + port);
    s.remove(QStringLiteral("surfaces/lastLive/") + port);
    s.remove(QStringLiteral("surfaces/notHere/") + port);
    SurfaceAutoPatch::setDeclined(port, false);
}
}

/* Board Q398 A: a board this computer has not seen is asked about, never set
   up by itself the first time; one it has seen sets itself up as before. */
void SurfaceSim_Test::aBoardNewToThisComputerAsksBeforeItIsSetUp()
{
    loadAllProfiles(m_doc);
    const QString port = QStringLiteral("APC40 mkII");
    forgetBoard(port);
    SurfaceAutoPatch *ap = m_doc->surfaceSetup()->autoPatch();
    ap->setDelay(0);
    ap->setAskForNewBoards(true);
    ap->setEnabled(true, false);
    m_stub->m_linesAreHardware = true;
    m_stub->m_networkDmx = false;
    m_stub->m_hasFeedback = true;
    m_stub->m_acceptShowControl = true;
    QVERIFY(!SurfaceAutoPatch::seenHere(port));
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    QSignalSpy asked(ap, &SurfaceAutoPatch::newBoard);
    m_stub->m_lineNames = QStringList() << port;
    emit m_stub->configurationChanged();
    QTRY_COMPARE(asked.count(), 1);
    QCOMPARE(asked.first().at(1).toString(), port);
    QCOMPARE(asked.first().at(2).toString(), QStringLiteral("Akai APC40 mkII"));        // the default
    const QStringList layouts = asked.first().at(3).toStringList();
    QVERIFY2(!layouts.isEmpty() && layouts.first() == QStringLiteral("Akai APC40 mkII"), qPrintable(layouts.join("|")));
    settle(100);
    QCOMPARE(patched.count(), 0);                      // not by itself
    QVERIFY(ap->boardsIn(SurfaceAutoPatch::BoardPresent).isEmpty());
    // Asked once a session, however often its port is looked at.
    emit m_stub->configurationChanged();
    settle(100);
    QCOMPARE(asked.count(), 1);

    // Set Up: the answer sets it up with the layout picked, and it is seen.
    QString why;
    const quint32 u = ap->setUp(m_stub, port, layouts.first(), &why);
    QVERIFY2(u != UINT_MAX, qPrintable(why));
    QVERIFY(SurfaceAutoPatch::seenHere(port));
    // Unplugged and back: no question this time, it sets itself up as ever.
    m_stub->m_lineNames = QStringList() << QStringLiteral("(no device)");
    emit m_stub->configurationChanged();
    settle(50);
    QVERIFY(ap->undo(u));
    SurfaceAutoPatch::setDeclined(port, false);
    patched.clear();
    m_stub->m_lineNames = QStringList() << port;
    emit m_stub->configurationChanged();
    QTRY_COMPARE(patched.count(), 1);
    QCOMPARE(asked.count(), 1);

    QVERIFY(ap->undo(patched.first().at(0).toUInt()));
    forgetBoard(port);
    ap->setAskForNewBoards(false);
    ap->setEnabled(false);
    m_stub->m_hasFeedback = false;
    m_stub->m_acceptShowControl = false;
}

/* A show is portable between desks (owner 12-21: "files are portable between
   desks that have different configs locally"). A board kept in the show
   that this computer has never had is the desk the show was written at's:
   not missing here, used or not, and nothing about it is red. One that has
   been here and is gone is missing, as before. */
void SurfaceSim_Test::anotherDesksBoardIsNotMissingHere()
{
    loadAllProfiles(m_doc);
    SurfaceAutoPatch *ap = m_doc->surfaceSetup()->autoPatch();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    const QString port = QStringLiteral("APC40 mkII");
    const quint32 u = setUpAndUnplug(m_doc, m_stub, port, &patched, ap);
    QVERIFY(u != UINT_MAX);
    QVERIFY(SurfaceAutoPatch::seenHere(port));          // it was live here
    QCOMPARE(ap->boardState(u), SurfaceAutoPatch::BoardUnpluggedDefaultOnly);
    QVERIFY(!SurfaceAutoPatch::belongsElsewhere(m_doc, u));

    // The same show opened on a desk that never had it.
    forgetBoard(port);
    QVERIFY(SurfaceAutoPatch::belongsElsewhere(m_doc, u));
    QCOMPARE(ap->boardState(u), SurfaceAutoPatch::BoardElsewhere);
    // Used by the show (a trigger a person gave it): still another desk's, never missing.
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding(ControlMap::Binding(u, 100, ControlMap::job(ControlMap::BlackoutTarget), ControlMap::StartOnly));
    QVERIFY(ap->isUsed(u));
    QCOMPARE(ap->boardState(u), SurfaceAutoPatch::BoardElsewhere);
    QVERIFY(ap->boardsIn(SurfaceAutoPatch::BoardUnpluggedUsed).isEmpty());
    QCOMPARE(ap->boardsIn(SurfaceAutoPatch::BoardElsewhere), QList<quint32>({ u }));
    // The show's record is untouched: kept for that desk.
    InputOutputMap *iom = m_doc->inputOutputMap();
    bool kept = false;
    for (const Universe::OfflinePatch &op : iom->universe(u)->offlinePatches())
        kept = kept || (op.tag == Universe::InputPatchTag && op.uid == port);
    QVERIFY2(kept, "the other desk's board was dropped from the show");

    // Plugged in here once: from then on it is this computer's, and missing when gone.
    m_stub->m_lineNames = QStringList() << port;
    emit m_stub->configurationChanged();
    QTRY_VERIFY(iom->inputPatch(u) != nullptr && iom->inputPatch(u)->plugin() != nullptr);
    QVERIFY(SurfaceAutoPatch::seenHere(port));
    QVERIFY(!SurfaceAutoPatch::belongsElsewhere(m_doc, u));      // live
    m_stub->m_lineNames = QStringList() << QStringLiteral("(no device)");
    emit m_stub->configurationChanged();
    QTRY_VERIFY(iom->inputPatch(u) == nullptr || iom->inputPatch(u)->plugin() == nullptr);
    QVERIFY(!SurfaceAutoPatch::belongsElsewhere(m_doc, u));
    QCOMPARE(ap->boardState(u), SurfaceAutoPatch::BoardUnpluggedUsed);

    QVERIFY(cm->removeBinding(ControlMap::job(ControlMap::BlackoutTarget)));
    forgetBoard(port);
    ap->setEnabled(false);
    m_stub->m_hasFeedback = false;
    m_stub->m_acceptShowControl = false;
}

/* The owner, 2026-12-24 ("I am still being pinged for missing board on
   ender", the X-Touch): which boards belong here is this computer's to say.
   Not Used on This Computer quiets it, the show keeps it, and plugged in
   here again it is used again by itself. */
void SurfaceSim_Test::aBoardNotUsedHereIsNotMissing()
{
    loadAllProfiles(m_doc);
    SurfaceAutoPatch *ap = m_doc->surfaceSetup()->autoPatch();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    const QString port = QStringLiteral("APC40 mkII");
    forgetBoard(port);
    const quint32 u = setUpAndUnplug(m_doc, m_stub, port, &patched, ap);
    QVERIFY(u != UINT_MAX);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding(ControlMap::Binding(u, 100, ControlMap::job(ControlMap::BlackoutTarget), ControlMap::StartOnly));
    QCOMPARE(ap->boardState(u), SurfaceAutoPatch::BoardUnpluggedUsed);
    // Unplugged now: counted from now, never a month gone.
    QCOMPARE(SurfaceAutoPatch::daysSinceLiveHere(port), 0);

    QSignalSpy changed(ap, &SurfaceAutoPatch::devicesChanged);
    QCOMPARE(ap->setNotUsed(u, true), port);
    QVERIFY(changed.count() >= 1);
    QVERIFY(SurfaceAutoPatch::notUsedHere(port));
    QCOMPARE(ap->boardState(u), SurfaceAutoPatch::BoardElsewhere);
    QVERIFY(SurfaceAutoPatch::belongsElsewhere(m_doc, u));
    QCOMPARE(SurfaceAutoPatch::notExpectedReason(port, QString()), QStringLiteral("Not used on this computer"));
    QVERIFY(ap->boardsIn(SurfaceAutoPatch::BoardUnpluggedUsed).isEmpty());
    // The show is untouched: kept for the desks that use it.
    InputOutputMap *iom = m_doc->inputOutputMap();
    bool kept = false;
    for (const Universe::OfflinePatch &op : iom->universe(u)->offlinePatches())
        kept = kept || (op.tag == Universe::InputPatchTag && op.uid == port);
    QVERIFY2(kept, "Not Used on This Computer took the board out of the show");
    // A live universe has nothing to say it of.
    QVERIFY(ap->setNotUsed(UINT_MAX - 1, true).isEmpty());

    // Plugged in here again: used again by itself, and missing when it goes.
    m_stub->m_lineNames = QStringList() << port;
    emit m_stub->configurationChanged();
    QTRY_VERIFY(iom->inputPatch(u) != nullptr && iom->inputPatch(u)->plugin() != nullptr);
    QVERIFY(!SurfaceAutoPatch::notUsedHere(port));
    m_stub->m_lineNames = QStringList() << QStringLiteral("(no device)");
    emit m_stub->configurationChanged();
    QTRY_VERIFY(iom->inputPatch(u) == nullptr || iom->inputPatch(u)->plugin() == nullptr);
    QCOMPARE(ap->boardState(u), SurfaceAutoPatch::BoardUnpluggedUsed);
    // Said, then taken back by hand: missing again.
    ap->setNotUsed(u, true);
    QCOMPARE(ap->boardState(u), SurfaceAutoPatch::BoardElsewhere);
    ap->setNotUsed(u, false);
    QCOMPARE(ap->boardState(u), SurfaceAutoPatch::BoardUnpluggedUsed);

    QVERIFY(cm->removeBinding(ControlMap::job(ControlMap::BlackoutTarget)));
    forgetBoard(port);
    ap->setEnabled(false);
    m_stub->m_hasFeedback = false;
    m_stub->m_acceptShowControl = false;
}

/* A board plugged in here once, long ago, is not this computer's: not
   missing once it has been away kQuietAfterDays. One seen before the time
   was kept counts from the first load that keeps it. */
void SurfaceSim_Test::aBoardGoneForAMonthIsNotMissing()
{
    loadAllProfiles(m_doc);
    SurfaceAutoPatch *ap = m_doc->surfaceSetup()->autoPatch();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    const QString port = QStringLiteral("APC40 mkII");
    forgetBoard(port);
    const quint32 u = setUpAndUnplug(m_doc, m_stub, port, &patched, ap);
    QVERIFY(u != UINT_MAX);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding(ControlMap::Binding(u, 100, ControlMap::job(ControlMap::BlackoutTarget), ControlMap::StartOnly));
    QCOMPARE(ap->boardState(u), SurfaceAutoPatch::BoardUnpluggedUsed);
    const QString key = QStringLiteral("surfaces/lastLive/") + port;
    auto liveDaysAgo = [&](int days) {
        QSettings().setValue(key, QDateTime::currentDateTimeUtc().addDays(-days).toString(Qt::ISODate));
    };
    liveDaysAgo(SurfaceAutoPatch::kQuietAfterDays - 1);
    QCOMPARE(ap->boardState(u), SurfaceAutoPatch::BoardUnpluggedUsed);       // still this computer's
    liveDaysAgo(40);
    QCOMPARE(SurfaceAutoPatch::daysSinceLiveHere(port), 40);
    QCOMPARE(ap->boardState(u), SurfaceAutoPatch::BoardElsewhere);
    QCOMPARE(SurfaceAutoPatch::notExpectedReason(port, QString()), QStringLiteral("Not plugged in here for 40 days"));
    // Seen before the time was kept: expected, and counted from the next load.
    QSettings().remove(key);
    QCOMPARE(SurfaceAutoPatch::daysSinceLiveHere(port), -1);
    QCOMPARE(ap->boardState(u), SurfaceAutoPatch::BoardUnpluggedUsed);
    emit m_doc->loaded();
    QCOMPARE(SurfaceAutoPatch::daysSinceLiveHere(port), 0);
    // Used again by hand: counted from then.
    liveDaysAgo(40);
    SurfaceAutoPatch::setNotUsedHere(port, false);
    QCOMPARE(ap->boardState(u), SurfaceAutoPatch::BoardUnpluggedUsed);

    QVERIFY(cm->removeBinding(ControlMap::job(ControlMap::BlackoutTarget)));
    forgetBoard(port);
    ap->setEnabled(false);
    m_stub->m_hasFeedback = false;
    m_stub->m_acceptShowControl = false;
}

/* A touring rack (owner 12-21: "several computers in the same venue ..
   or a single computer to multiple venues, like the touring rack"): a board
   only ever live here while one venue was applied is that venue's own, not
   missing at another venue or at home; one seen with no venue, or at two
   venues, goes where the computer goes and is missing anywhere. */
void SurfaceSim_Test::aVenuesOwnBoardIsNotMissingAtAnotherVenue()
{
    loadAllProfiles(m_doc);
    SurfaceAutoPatch *ap = m_doc->surfaceSetup()->autoPatch();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    const QString port = QStringLiteral("APC40 mkII");
    forgetBoard(port);
    VenueCorrections *v = m_doc->programmer()->venueCorrections();
    QVERIFY(v->setActiveVenue(v->addVenue(QStringLiteral("Lincoln HS"))));
    const QString lincoln = v->activeVenue();
    const QString other = v->addVenue(QStringLiteral("Roosevelt MS"));
    QVERIFY(!other.isEmpty());

    // Plugged in only at Lincoln HS: Lincoln's own board.
    const quint32 u = setUpAndUnplug(m_doc, m_stub, port, &patched, ap);
    QVERIFY(u != UINT_MAX);
    QVERIFY(SurfaceAutoPatch::seenHere(port));
    QVERIFY(!SurfaceAutoPatch::travelsHere(port));
    QVERIFY(SurfaceAutoPatch::expectedHere(port, lincoln));
    QCOMPARE(ap->boardState(u), SurfaceAutoPatch::BoardUnpluggedDefaultOnly);   // missing at Lincoln
    m_doc->controlMap()->setBinding(ControlMap::Binding(u, 100, ControlMap::job(ControlMap::BlackoutTarget),
                                                       ControlMap::StartOnly));
    QCOMPARE(ap->boardState(u), SurfaceAutoPatch::BoardUnpluggedUsed);

    // At another venue, and at home with none: Lincoln's, not missing.
    QVERIFY(v->setActiveVenue(other));
    QVERIFY(SurfaceAutoPatch::belongsElsewhere(m_doc, u));
    QCOMPARE(ap->boardState(u), SurfaceAutoPatch::BoardElsewhere);
    QVERIFY(v->setActiveVenue(QString()));
    QCOMPARE(ap->boardState(u), SurfaceAutoPatch::BoardElsewhere);

    // Back at Lincoln: missing again.
    QVERIFY(v->setActiveVenue(lincoln));
    QCOMPARE(ap->boardState(u), SurfaceAutoPatch::BoardUnpluggedUsed);

    // Seen at a second venue: the rack's own board, missing everywhere.
    SurfaceAutoPatch::markSeenHere(port, other);
    QVERIFY(SurfaceAutoPatch::travelsHere(port));
    QVERIFY(v->setActiveVenue(QString()));
    QCOMPARE(ap->boardState(u), SurfaceAutoPatch::BoardUnpluggedUsed);

    // A venue renamed keeps its boards.
    forgetBoard(port);
    SurfaceAutoPatch::markSeenHere(port, lincoln);
    QVERIFY(v->renameVenue(lincoln, QStringLiteral("Lincoln High")));
    QVERIFY(SurfaceAutoPatch::expectedHere(port, QStringLiteral("Lincoln High")));
    QVERIFY(!SurfaceAutoPatch::expectedHere(port, lincoln));

    QVERIFY(m_doc->controlMap()->removeBinding(ControlMap::job(ControlMap::BlackoutTarget)));
    forgetBoard(port);
    ap->setEnabled(false);
    m_stub->m_hasFeedback = false;
    m_stub->m_acceptShowControl = false;
}

/* Phase 2 (owner 12-21: "can you correlate by USB id"): a board the show
   keeps under one system's port name is taken on another computer whose
   system names it otherwise, by its USB vendor:product ID, else (no ID on
   one side) by its model; its universe, and so its triggers, come with it. */
void SurfaceSim_Test::aBoardIsKnownByItsUsbIdUnderAnotherPortName()
{
    loadAllProfiles(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    while (iom->universesCount() < 7)
        QVERIFY(iom->addUniverse());
    m_stub->m_linesAreHardware = true;
    m_stub->m_networkDmx = false;
    const QString apc = QStringLiteral("Akai APC40 mkII");
    QVERIFY(iom->profile(apc) != nullptr);

    // Patched on a Mac: its USB ID is kept with it, in the show too.
    m_stub->m_lineNames = QStringList() << QStringLiteral("APC40 mkII");
    m_stub->m_usbIds.insert(0, QStringLiteral("09e8:0028"));
    emit m_stub->configurationChanged();
    QVERIFY(iom->setInputPatch(2, m_stub->name(), QString(), 0, apc));
    QCOMPARE(iom->inputPatch(2)->usbId(), QStringLiteral("09e8:0028"));
    {
        QBuffer buf;
        buf.open(QIODevice::WriteOnly);
        QXmlStreamWriter w(&buf);
        QVERIFY(iom->universe(2)->saveXML(&w));
        QVERIFY2(buf.data().contains("UsbId=\"09e8:0028\""), buf.data().constData());
    }
    // Unplugged: the kept record has it.
    m_stub->m_lineNames = QStringList() << QStringLiteral("(no device)");
    m_stub->m_usbIds.clear();
    emit m_stub->configurationChanged();
    QTRY_VERIFY(iom->inputPatch(2) == nullptr || iom->inputPatch(2)->plugin() == nullptr);
    QString keptId;
    for (const Universe::OfflinePatch &op : iom->universe(2)->offlinePatches())
        if (op.tag == Universe::InputPatchTag)
            keptId = op.usbId;
    QCOMPARE(keptId, QStringLiteral("09e8:0028"));

    // Another board with another USB ID under a similar name: not it.
    m_stub->m_lineNames = QStringList() << QStringLiteral("(no device)") << QStringLiteral("APC40 mkII MIDI 1");
    m_stub->m_usbIds.insert(1, QStringLiteral("09e8:0029"));
    emit m_stub->configurationChanged();
    settle(50);
    QVERIFY(iom->inputPatch(2) == nullptr || iom->inputPatch(2)->plugin() == nullptr);

    // On Linux the same board is "APC40 mkII MIDI 1": its USB ID says it is the show's.
    m_stub->m_usbIds.insert(1, QStringLiteral("09E8:0028"));
    emit m_stub->configurationChanged();
    QTRY_VERIFY(iom->inputPatch(2) != nullptr && iom->inputPatch(2)->plugin() != nullptr);
    QCOMPARE(iom->inputPatch(2)->inputName(), QStringLiteral("APC40 mkII MIDI 1"));
    QCOMPARE(iom->inputPatch(2)->profileName(), apc);
    iom->setInputPatch(2, QString(), QString(), QLCIOPlugin::invalidLine());
    iom->forgetOfflinePatches(2);

    // An older show (no USB ID): a drawn board is known by its model.
    Universe::OfflinePatch rec;
    rec.tag = Universe::InputPatchTag;
    rec.plugin = m_stub->name();
    rec.uid = QStringLiteral("2- APC40 mkII");          // as Windows named it
    rec.line = 3;
    rec.profile = apc;
    m_stub->m_usbIds.clear();
    m_stub->m_lineNames = QStringList() << QStringLiteral("(no device)");
    emit m_stub->configurationChanged();
    iom->loadPatch(4, rec);
    QVERIFY(iom->inputPatch(4) == nullptr || iom->inputPatch(4)->plugin() == nullptr);
    // A universe that waits for that port by its own name keeps it.
    Universe::OfflinePatch own = rec;
    own.uid = QStringLiteral("APC40 mkII MIDI 1");
    iom->loadPatch(5, own);
    m_stub->m_lineNames = QStringList() << QStringLiteral("(no device)") << QStringLiteral("APC40 mkII MIDI 1");
    emit m_stub->configurationChanged();
    QTRY_VERIFY(iom->inputPatch(5) != nullptr && iom->inputPatch(5)->plugin() != nullptr);
    settle(50);
    QVERIFY2(iom->inputPatch(4) == nullptr || iom->inputPatch(4)->plugin() == nullptr,
             "the board another universe waits for by name was taken");
    iom->setInputPatch(5, QString(), QString(), QLCIOPlugin::invalidLine());
    iom->forgetOfflinePatches(5);
    QVERIFY(iom->retryOfflinePatches() >= 1);
    QTRY_VERIFY(iom->inputPatch(4) != nullptr && iom->inputPatch(4)->plugin() != nullptr);
    QCOMPARE(iom->inputPatch(4)->inputName(), QStringLiteral("APC40 mkII MIDI 1"));

    iom->setInputPatch(4, QString(), QString(), QLCIOPlugin::invalidLine());
    iom->forgetOfflinePatches(4);

    /* One board, two ports with one USB ID (dink 12-22: a Launchkey MK4's
       MIDI Out and DAW Out, the X-Touch's INT and EXT, each pair one ID):
       the show's port, by the profile (never its other port), then by name. */
    Universe::OfflinePatch lk;
    lk.tag = Universe::InputPatchTag;
    lk.plugin = m_stub->name();
    lk.uid = QStringLiteral("Launchkey MK4 49 DAW Out");
    lk.line = 1;
    lk.usbId = QStringLiteral("1235:0145");
    m_stub->m_lineNames = QStringList() << QStringLiteral("Launchkey MK4 49 MIDI 1 Out")
                                        << QStringLiteral("Launchkey MK4 49 DAW 2 Out");
    m_stub->m_usbIds.clear();
    m_stub->m_usbIds.insert(0, QStringLiteral("1235:0145"));
    m_stub->m_usbIds.insert(1, QStringLiteral("1235:0145"));
    QCOMPARE(iom->lineForSameBoard(m_stub, lk, 4), 1);
    lk.uid = QStringLiteral("Launchkey MK4 49 MIDI Out");
    QCOMPARE(iom->lineForSameBoard(m_stub, lk, 4), 0);
    const QString xt = QStringLiteral("Behringer X-Touch");
    if (iom->profile(xt) != nullptr)
    {
        Universe::OfflinePatch x;
        x.tag = Universe::InputPatchTag;
        x.plugin = m_stub->name();
        x.uid = QStringLiteral("X-Touch INT");
        x.line = 0;
        x.profile = xt;
        x.usbId = QStringLiteral("1397:00b1");
        // EXT listed first, both with the board's ID: INT is the show's.
        m_stub->m_lineNames = QStringList() << QStringLiteral("X-TOUCH EXT") << QStringLiteral("X-TOUCH INT MIDI 1");
        m_stub->m_usbIds.insert(0, QStringLiteral("1397:00b1"));
        m_stub->m_usbIds.insert(1, QStringLiteral("1397:00b1"));
        QCOMPARE(iom->lineForSameBoard(m_stub, x, 4), 1);
    }
    else
        QFAIL("no X-Touch profile loaded");

    // A device with no drawn board and no USB ID: only ever by its name.
    Universe::OfflinePatch plain = rec;
    plain.uid = QStringLiteral("Some Box");
    plain.profile.clear();
    m_stub->m_usbIds.clear();
    QVERIFY(iom->lineForSameBoard(m_stub, plain, 6) < 0);
}

/* Any device live on a hardware line is one this computer has seen -- a game
   pad, a MIDI box with no drawn layout -- not only a known board. */
void SurfaceSim_Test::anyDevicePatchedHereIsSeenHere()
{
    const QString name = QStringLiteral("Some MIDI Box 7");
    forgetBoard(name);
    QVERIFY(!SurfaceAutoPatch::seenHere(name));
    m_stub->m_linesAreHardware = true;
    m_stub->m_lineNames = QStringList() << name;
    emit m_stub->configurationChanged();
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setInputPatch(0, m_stub->name(), QString(), 0));
    QVERIFY(iom->inputPatch(0) != nullptr && iom->inputPatch(0)->plugin() != nullptr);
    QVERIFY(SurfaceAutoPatch::seenHere(name));
    // A protocol's line (Art-Net, OSC) is no device of a desk: not recorded.
    const QString net = QStringLiteral("192.168.9.9");
    forgetBoard(net);
    iom->setInputPatch(0, QString(), QString(), QLCIOPlugin::invalidLine());
    m_stub->m_linesAreHardware = false;
    m_stub->m_lineNames = QStringList() << net;
    emit m_stub->configurationChanged();
    QVERIFY(iom->setInputPatch(0, m_stub->name(), QString(), 0));
    QVERIFY(!SurfaceAutoPatch::seenHere(net));
    iom->setInputPatch(0, QString(), QString(), QLCIOPlugin::invalidLine());
    forgetBoard(name);
}

void SurfaceSim_Test::notNowAsksAgainAndNeverNeverDoes()
{
    loadAllProfiles(m_doc);
    const QString port = QStringLiteral("PreSonus FP2");
    forgetBoard(port);
    SurfaceAutoPatch *ap = m_doc->surfaceSetup()->autoPatch();
    ap->setDelay(0);
    ap->setAskForNewBoards(true);
    ap->setEnabled(true, false);
    m_stub->m_linesAreHardware = true;
    m_stub->m_networkDmx = false;
    QSignalSpy asked(ap, &SurfaceAutoPatch::newBoard);
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    m_stub->m_lineNames = QStringList() << port;
    emit m_stub->configurationChanged();
    QTRY_COMPARE(asked.count(), 1);
    // Not Now: nothing is remembered; the next plug-in asks again.
    QVERIFY(!SurfaceAutoPatch::seenHere(port) && !SurfaceAutoPatch::isDeclined(port));
    m_stub->m_lineNames = QStringList() << QStringLiteral("(no device)");
    emit m_stub->configurationChanged();
    settle(50);
    // Plugged in again: asked again. Still plugged in, a look at its port does not ask twice.
    m_stub->m_lineNames = QStringList() << port;
    emit m_stub->configurationChanged();
    QTRY_COMPARE(asked.count(), 2);
    emit m_stub->configurationChanged();
    settle(100);
    QCOMPARE(asked.count(), 2);
    QCOMPARE(patched.count(), 0);
    // Never: remembered on this computer (see below). Unplugged first.
    m_stub->m_lineNames = QStringList() << QStringLiteral("(no device)");
    emit m_stub->configurationChanged();
    settle(50);
    // Never: remembered on this computer, and nothing sets it up by itself.
    SurfaceAutoPatch::setDeclined(port, true);
    m_stub->m_lineNames = QStringList() << QStringLiteral("(no device)");
    emit m_stub->configurationChanged();
    settle(50);
    m_stub->m_lineNames = QStringList() << port;
    emit m_stub->configurationChanged();
    settle(100);
    QCOMPARE(patched.count(), 0);
    QVERIFY(ap->boardsIn(SurfaceAutoPatch::BoardPresent).isEmpty());
    forgetBoard(port);
    ap->setAskForNewBoards(false);
    ap->setEnabled(false);
}

void SurfaceSim_Test::removingAnUnpluggedBoardFromTheShowIsUndoable()
{
    loadAllProfiles(m_doc);
    SurfaceAutoPatch *ap = m_doc->surfaceSetup()->autoPatch();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    QSignalSpy removed(ap, &SurfaceAutoPatch::boardRemoved);
    const QString port = QStringLiteral("APC40 mkII");
    const quint32 u = setUpAndUnplug(m_doc, m_stub, port, &patched, ap);
    QVERIFY(u != UINT_MAX);
    InputOutputMap *iom = m_doc->inputOutputMap();
    Universe *uni = iom->universe(u);
    auto kept = [&](Universe::PatchTagType tag) {
        int n = 0;
        for (const Universe::OfflinePatch &op : uni->offlinePatches())
            n += op.tag == tag;
        return n;
    };
    QVERIFY(kept(Universe::InputPatchTag) > 0);
    const int before = int(uni->offlinePatches().size());
    const int placedBefore = int(m_doc->controlMap()->placedRecords(u).size());

    QVERIFY(ap->removeFromShow(u));
    QCOMPARE(removed.count(), 1);
    QCOMPARE(removed.first().at(0).toUInt(), u);
    QCOMPARE(kept(Universe::InputPatchTag), 0);
    QCOMPARE(kept(Universe::FeedbackPatchTag), 0);
    QCOMPARE(int(m_doc->controlMap()->placedRecords(u).size()), 0);
    QVERIFY(ap->canUndoRemove(u));

    QVERIFY(ap->undoRemove(u));
    QCOMPARE(int(uni->offlinePatches().size()), before);
    QVERIFY(kept(Universe::InputPatchTag) > 0);
    QCOMPARE(int(m_doc->controlMap()->placedRecords(u).size()), placedBefore);
    QVERIFY(!ap->canUndoRemove(u));

    ap->setEnabled(false);
    SurfaceAutoPatch::setDeclined(port, false);
    m_stub->m_hasFeedback = false;
    m_stub->m_acceptShowControl = false;
}

void SurfaceSim_Test::aKnownBoardIsSetUpWhenPluggedIn()
{
    loadAllProfiles(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    SurfaceAutoPatch *ap = m_doc->surfaceSetup()->autoPatch();
    SurfaceAutoPatch::setDeclined(kApc64Ports.first(), false);
    ap->setDelay(0);
    ap->setEnabled(true, false);
    m_stub->m_linesAreHardware = true;
    m_stub->m_networkDmx = false;
    m_stub->m_hasFeedback = true;
    m_stub->m_acceptShowControl = true;
    m_stub->m_showControlSent.clear();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    // Plugged in: its four ports appear.
    m_stub->m_lineNames = kApc64Ports;
    emit m_stub->configurationChanged();
    QTRY_COMPARE(patched.count(), 1);
    const quint32 u = patched.first().at(0).toUInt();
    QCOMPARE(patched.first().at(1).toString(), QString("Akai APC64"));
    InputPatch *ip = iom->inputPatch(u);
    QVERIFY(ip != nullptr);
    QCOMPARE(ip->inputName(), QString("APC64 DAW (APC64)"));
    QCOMPARE(ip->profileName(), QString("Akai APC64"));
    QVERIFY(iom->feedbackPatch(u) != nullptr && iom->feedbackPatch(u)->isPatched());
    QCOMPARE(iom->feedbackPatch(u)->outputName(), QString("APC64 DAW (APC64)"));
    // The other ports: no universe has them.
    int inputs = 0;
    for (quint32 i = 0; i < iom->universesCount(); ++i)
        if (iom->inputPatch(i) != nullptr && iom->inputPatch(i)->plugin() != nullptr)
            ++inputs;
    QCOMPARE(inputs, 1);
    // Its init (the display taken) went out of its DAW port, and is in its log.
    bool display = false;
    for (const auto &m : std::as_const(m_stub->m_showControlSent))
        display = display || (hex(m.second) == QStringLiteral("f0 47 00 53 1c 00 01 01 f7")
                              && m.first == quint32(kApc64Ports.indexOf("APC64 DAW (APC64)")));
    QVERIFY(display);
    const QString log = m_doc->surfaceSetup()->boardLog()->text(u);
    QVERIFY2(log.contains("Recognised APC64 DAW (APC64) as Akai APC64"), qPrintable(log));
    QVERIFY2(log.contains("F0 47 00 53 1C 00 01 01 F7"), qPrintable(log));

    // Undo: let go, and not set up by itself again when replugged.
    QVERIFY(ap->undo(u));
    QVERIFY(iom->inputPatch(u) == nullptr || iom->inputPatch(u)->plugin() == nullptr);
    m_stub->m_lineNames = QStringList() << QStringLiteral("(no device)");
    emit m_stub->configurationChanged();
    m_stub->m_lineNames = kApc64Ports;
    emit m_stub->configurationChanged();
    settle(50);
    QCOMPARE(patched.count(), 1);
    SurfaceAutoPatch::setDeclined(kApc64Ports.first(), false);
    ap->setEnabled(false);
    m_stub->m_hasFeedback = false;
    m_stub->m_acceptShowControl = false;
}

/* Bench, build 5368: the APC64 plugged in with the app running, and
   nothing happened and nothing said why. Every port that comes and goes,
   and what the auto set-up did with it, is in the ports' log at the end of
   any board's Board Log: set up, the show's own, undone here before (no
   set-up by itself), another port of a board, a network session, no
   profile for its name. */
void SurfaceSim_Test::aPortNotSetUpSaysWhyInAnyBoardsLog()
{
    loadAllProfiles(m_doc);
    const QString pmjPort = QStringLiteral("OpenDeck | PMJ_BLACK_1");
    const QString rtp = QStringLiteral("Network RTP Session 1");
    const QString keys = QStringLiteral("Launchkey MK4 49 MIDI Out");
    SurfaceAutoPatch *ap = m_doc->surfaceSetup()->autoPatch();
    SurfaceAutoPatch::setDeclined(pmjPort, false);
    SurfaceAutoPatch::setDeclined(kApc64Ports.first(), true);   // its set-up undone here once
    ap->setDelay(0);
    ap->setEnabled(true, false);
    m_stub->m_linesAreHardware = true;
    m_stub->m_networkDmx = false;
    m_stub->m_hasFeedback = true;
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    m_stub->m_lineNames = QStringList() << pmjPort << rtp << keys << kApc64Ports;
    emit m_stub->configurationChanged();
    QTRY_COMPARE(patched.count(), 1);
    settle(50);
    const quint32 u = patched.first().at(0).toUInt();
    QCOMPARE(patched.first().at(2).toString(), pmjPort);

    SurfaceBoardLog *log = m_doc->surfaceSetup()->boardLog();
    const QString text = log->text(u);
    const QStringList want = {
        QStringLiteral("Port here: APC64 DAW (APC64)"),
        QStringLiteral("OpenDeck | PMJ_BLACK_1: set up as the PMJ Black 1 on universe %1").arg(u + 1),
        QStringLiteral("APC64 DAW (APC64): not set up by itself: its set-up was undone on this computer"),
        QStringLiteral("APC64 Notes (APC64): another port of the Akai APC64"),
        QStringLiteral("Network RTP Session 1: a network MIDI session"),
        QStringLiteral("Launchkey MK4 49 MIDI Out: no board profile matches this name"),
    };
    for (const QString &w : want)
        QVERIFY2(text.contains(w), qPrintable(QStringLiteral("no \"%1\" in:\n%2").arg(w, text)));

    // Any board's log has them: a universe with no board too.
    QVERIFY(log->text(u == 0 ? 1 : 0).contains(QStringLiteral("Launchkey MK4 49 MIDI Out: no board profile")));

    // Gone, and back: said again, each time.
    m_stub->m_lineNames = QStringList() << pmjPort << rtp << kApc64Ports;
    emit m_stub->configurationChanged();
    settle(50);
    QVERIFY(log->text(u).contains(QStringLiteral("Port gone: %1").arg(keys)));
    const int before = log->portEntries().size();
    m_stub->m_lineNames = QStringList() << pmjPort << rtp << keys << kApc64Ports;
    emit m_stub->configurationChanged();
    settle(50);
    int noProfile = 0;
    for (const SurfaceBoardLog::Entry &e : log->portEntries())
        if (e.text.startsWith(keys + QStringLiteral(": no board profile")))
            ++noProfile;
    QCOMPARE(noProfile, 2);
    QVERIFY(log->portEntries().size() > before);

    // A scan (the show loaded again) says only what changed: nothing here.
    const int afterPlug = log->portEntries().size();
    ap->scanNow();
    settle(50);
    QCOMPARE(log->portEntries().size(), afterPlug);

    SurfaceAutoPatch::setDeclined(kApc64Ports.first(), false);
    ap->setEnabled(false);
    m_stub->m_hasFeedback = false;
}

/* The iCON P1-M's four ports, as CoreMIDI named his unit's (dink,
   2026-11-28: USB 1d03:0807); Port 1 is its DAW port. */
const quint32 kP1mFader1 = 513, kP1mMaster = (8u << 12) | 513u;

/* Fader @p n (1-9, 9 the master) at 8-bit @p value, as the board sends
   it: pitch bend on MIDI channel n, the low bit in the LSB's top bit. */
QByteArray p1mFader(int n, int value)
{
    QByteArray m;
    m.append(char(0xE0 | (n - 1)));
    m.append(char((value & 0x01) << 6));
    m.append(char((value >> 1) & 0x7F));
    return m;
}

/* What the app sent fader channel @p channel since the last take. */
QList<int> sentTo(SimMidiDevice &board, quint32 channel)
{
    QList<int> out;
    for (const SimMidiDevice::Out &o : board.takeOutput())
        if (o.channel == channel)
            out << int(o.value);
    return out;
}

/* The iCON P1-M's layout against section 2.1 of SURFACE_DEFAULTS.md (iCON's
   manual, p. 9) and the owner's own board (photo and measurements,
   2026-12-24), read from the file itself: eight faders, not nine; the
   strips' keys beside each fader; the maker's published counts and shape; and
   the right-hand section (DAW keys, layer keys, the 4 x 4 screen, bank and
   channel keys, automation row, one row of transport, Master, Move, jog and
   Zoom) drawn right of the strips, in the manual's order. */
void SurfaceSim_Test::theIconP1mIsDrawnWithEightFadersAndItsRightHandSection()
{
    QVERIFY(!SurfaceLayout::builtInFiles().isEmpty());     // the resource is there
    QFile f(QStringLiteral(":/surfacelayouts/iCON-P1-M.layout.json"));
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    const QJsonArray controls = root.value("controls").toArray();
    const QJsonArray printed = root.value("printed").toArray();
    auto num = [](const QJsonObject &o, const char *k) { return o.value(QLatin1String(k)).toDouble(); };
    auto byFace = [&](const QString &face, int nth = 0) {
        int seen = 0;
        for (const QJsonValue &v : printed)
            if (v.toObject().value("face").toString() == face && seen++ == nth)
                return v.toObject();
        for (const QJsonValue &v : controls)
            if (v.toObject().value("face").toString() == face && seen++ == nth)
                return v.toObject();
        return QJsonObject();
    };

    // Eight faders, left to right, channels 1-8; the board has no ninth.
    QList<QJsonObject> faders;
    for (const QJsonValue &v : controls)
        if (v.toObject().value("kind").toString() == QLatin1String("fader"))
            faders << v.toObject();
    QCOMPARE(int(faders.size()), 8);
    for (int i = 1; i < faders.size(); ++i)
        QVERIFY(num(faders.at(i), "x") > num(faders.at(i - 1), "x"));
    // Fader 8 also speaks as the master (MIDI channel 9) while the Master key is lit.
    QVERIFY(faders.at(7).value("also").toArray().contains(33281));
    for (int i = 0; i < 7; ++i)
        QVERIFY(faders.at(i).value("also").toArray().isEmpty());
    QVERIFY(byFace(QStringLiteral("MASTER")).isEmpty());

    // A name band above each fader, clear of it, for the strip's job.
    for (const QJsonObject &fd : std::as_const(faders))
    {
        const QJsonArray band = fd.value("band").toArray();
        QVERIFY2(band.size() == 4, "a fader has no name band");
        QVERIFY(band.at(1).toDouble() + band.at(3).toDouble() <= num(fd, "y"));
        QVERIFY(band.at(2).toDouble() >= 1.2);
    }
    // Each strip: a meter and the REC / SOLO / MUTE / SEL stack, to the right of the fader at mid height.
    for (int i = 0; i < 8; ++i)
    {
        const QJsonObject fd = faders.at(i);
        const double mid = num(fd, "y") + num(fd, "h") / 2;
        double lastY = -1;
        for (const char *face : { "REC", "SOLO", "MUTE", "SEL" })
        {
            const QJsonObject k = byFace(QLatin1String(face), i);
            QVERIFY2(!k.isEmpty(), face);
            QVERIFY2(num(k, "x") >= num(fd, "x") + num(fd, "w"), face);
            QVERIFY2(num(k, "y") > lastY, face);
            QVERIFY2(num(k, "y") > mid - 2.2 && num(k, "y") + num(k, "h") < mid + 2.2, face);
            lastY = num(k, "y");
        }
        int meters = 0;
        for (const QJsonValue &v : printed)
        {
            const QJsonObject m = v.toObject();
            if (m.value("kind").toString() == QLatin1String("meter") && num(m, "x") >= num(fd, "x") + num(fd, "w")
                && num(m, "x") < num(fd, "x") + 1.2 && num(m, "y") + num(m, "h") < num(byFace("REC", i), "y"))
                ++meters;
        }
        QCOMPARE(meters, 1);
    }

    // The maker's numbers, and the drawing holds to them.
    const QJsonObject pub = root.value("published").toObject();
    QVERIFY2(!pub.isEmpty(), "no published block");
    QCOMPARE(num(pub, "widthMm"), 405.0);
    QCOMPARE(num(pub, "heightMm"), 204.0);
    QVERIFY(!pub.value("source").toString().isEmpty());
    const QJsonObject counts = pub.value("counts").toObject();
    QCOMPARE(counts.value("fader").toInt(), 8);
    QCOMPARE(counts.value("encoder").toInt(), 9);       // eight V-Pots and the jog wheel
    QCOMPARE(counts.value("panel").toInt(), 16);
    QCOMPARE(counts.value("meter").toInt(), 8);
    QCOMPARE(counts.value("layer").toInt(), 5);
    int panels = 0, meters = 0, layers = 0, keys = 0, encoders = 0;
    for (const QJsonValue &v : controls)
    {
        const QJsonObject c = v.toObject();
        const QString kind = c.value("kind").toString();
        if (c.value("shape").toString() == QLatin1String("panel"))
            ++panels;
        else if (kind == QLatin1String("button") && !c.value("sensor").toBool())
            ++keys;
        encoders += kind == QLatin1String("encoder") || kind == QLatin1String("knob");
    }
    for (const QJsonValue &v : printed)
    {
        const QString kind = v.toObject().value("kind").toString();
        panels += kind == QLatin1String("panel");
        meters += kind == QLatin1String("meter");
        layers += kind == QLatin1String("layer");
        keys += kind == QLatin1String("key");
    }
    QCOMPARE(panels, counts.value("panel").toInt());
    QCOMPARE(meters, counts.value("meter").toInt());
    QCOMPARE(layers, counts.value("layer").toInt());
    QCOMPARE(keys, counts.value("key").toInt());
    QCOMPARE(encoders, counts.value("encoder").toInt());
    const double aspect = num(root, "width") / num(root, "height");
    QVERIFY2(qAbs(aspect / (405.0 / 204.0) - 1.0) <= 0.02, qPrintable(QString::number(aspect)));

    // The right-hand section is right of the last strip, in the manual's order.
    const double strips = num(faders.last(), "x") + num(faders.last(), "w");
    QList<QJsonObject> right;
    for (const QJsonArray *a : { &controls, &printed })
        for (const QJsonValue &v : *a)
            if (num(v.toObject(), "x") > strips + 0.5)
                right << v.toObject();
    QVERIFY2(right.size() >= 16 + 5 + 3 + 6 + 6 + 6, qPrintable(QString::number(right.size())));
    // 4 x 4 screen panels: four columns, four rows, a blank first row, F1-F8 under it.
    QSet<int> px, py;
    for (const QJsonObject &o : std::as_const(right))
        if (o.value("shape").toString() == QLatin1String("panel") || o.value("kind").toString() == QLatin1String("panel"))
        {
            px << qRound(num(o, "x") * 10);
            py << qRound(num(o, "y") * 10);
        }
    QCOMPARE(int(px.size()), 4);
    QCOMPARE(int(py.size()), 4);
    // The first row is blank panels now (SHIFT and TRACK were there: the board has neither as a key).
    QVERIFY(num(byFace("F1"), "y") > *std::min_element(py.cbegin(), py.cend()) / 10.0);
    QCOMPARE(num(byFace("F5"), "y"), num(byFace("F8"), "y"));
    QVERIFY(num(byFace("F5"), "y") > num(byFace("F1"), "y"));
    QCOMPARE(byFace("F1").value("shape").toString(), QStringLiteral("panel"));
    // Layer keys in a column, left of the screen: blue, green, orange, U1, U2.
    QStringList layerFaces;
    double layerX = -1, lastY = -1;
    for (const QJsonValue &v : printed)
        if (v.toObject().value("kind").toString() == QLatin1String("layer"))
        {
            layerFaces << v.toObject().value("face").toString();
            layerX = layerX < 0 ? num(v.toObject(), "x") : layerX;
            QCOMPARE(num(v.toObject(), "x"), layerX);
            QVERIFY(num(v.toObject(), "y") > lastY);
            lastY = num(v.toObject(), "y");
            QVERIFY(num(v.toObject(), "x") + num(v.toObject(), "w") <= num(byFace("F1"), "x"));
        }
    QCOMPARE(layerFaces, QStringList({ "Blue", "Green", "Orange", "U1", "U2" }));
    // DAW 1-3 on top; then channel, bank, Flip, Lock; the automation row; ONE row of six transport keys.
    QVERIFY(num(byFace("DAW 3"), "y") < num(byFace("Blue"), "y"));
    const QStringList chanRow = { "◀ CH", "CH ▶", "◀ BANK", "BANK ▶", "Flip", "Lock" };
    const QStringList autoRow = { "Off", "Read", "Trim", "Write", "Latch", "Touch" };
    const QStringList transport = { "REW", "FF", "LOOP", "STOP", "PLAY", "● REC" };
    for (const QStringList *row : { &chanRow, &autoRow, &transport })
        for (int i = 0; i < row->size(); ++i)
        {
            const QJsonObject k = byFace(row->at(i));
            QVERIFY2(!k.isEmpty(), qPrintable(row->at(i)));
            QCOMPARE(num(k, "y"), num(byFace(row->first()), "y"));
            if (i > 0)
                QVERIFY(num(k, "x") > num(byFace(row->at(i - 1)), "x"));
        }
    QVERIFY(num(byFace("Flip"), "y") < num(byFace("Off"), "y"));
    QVERIFY(num(byFace("Off"), "y") < num(byFace("REW"), "y"));
    QVERIFY(num(byFace("REW"), "y") < num(byFace("Master"), "y"));
    // Master is under strip 8's SEL, not in the block right of it.
    QVERIFY(num(byFace("Master"), "y") > num(byFace("SEL", 7), "y"));
    QVERIFY(num(byFace("Master"), "x") < num(byFace("Shuf"), "x"));
    // The measured distances (mm), centre to centre and across.
    const double mm = num(root, "unitMm");
    auto mid = [&](const QString &face, int nth = 0) { return (num(byFace(face, nth), "x") + num(byFace(face, nth), "w") / 2) * mm; };
    QVERIFY2(qAbs(mid("SEL", 5) - mid("SEL", 0) - 180) < 0.5, qPrintable(QString::number(mid("SEL", 5) - mid("SEL", 0))));
    QVERIFY2(qAbs(mid("● REC") - mid("REW") - 80) < 2, qPrintable(QString::number(mid("● REC") - mid("REW"))));
    const double glass = (num(byFace("F4"), "x") + num(byFace("F4"), "w") - num(byFace("F1"), "x")) * mm;
    QVERIFY2(qAbs(glass - 70) < 1.5, qPrintable(QString::number(glass)));
    QVERIFY(qAbs(num(faders.first(), "h") * mm - 100) < 0.1);
    QVERIFY(qAbs(num(byFace("REC"), "w") * mm - 10) < 0.1);
    QVERIFY(qAbs(num(byFace("DAW 1"), "w") * mm - 9.8) < 0.1);
    QVERIFY(qAbs(num(byFace("Read"), "w") * mm - 12.99) < 0.1);
    QVERIFY(qAbs(num(byFace("PLAY"), "w") * mm - 17.35) < 0.1);
    QVERIFY(num(byFace("Navi"), "x") < num(byFace("Jog"), "x"));
    QVERIFY(num(byFace("Focus"), "x") > num(byFace("Jog"), "x") + num(byFace("Jog"), "w") - 0.01);
    QCOMPARE(byFace("Master").value("local").toBool(), true);       // the board's own key
    QCOMPARE(byFace("Lock").value("local").toBool(), true);
}

/* Bench 2.1 (053): the P1-M has no Shift key and no TRACK key (both are
   panels on its touchscreen, up only on one iMap layer). Every binding the
   app gives the P1-M -- its modifier, its mode key, its transport, the stop
   chord, the strips, the roles, the jobs -- is a control the drawn board
   has, and what must always be pressable (modifier, mode key, transport,
   chord, strips) is a hard key, never a screen panel. */
void SurfaceSim_Test::everyP1mBindingIsAKeyTheBoardHas()
{
    const SurfaceLayout l = SurfaceLayout::forProfile(QStringLiteral("iCON P1-M"));
    QVERIFY(l.isValid());
    auto has = [&](quint32 ch) { return l.indexOf(ch) >= 0; };
    auto hard = [&](quint32 ch, const QString &what) {
        const int i = l.indexOf(ch);
        QVERIFY2(i >= 0, qPrintable(what + QStringLiteral(": no control has channel ") + QString::number(ch)));
        QVERIFY2(l.controls().at(i).shape != SurfaceLayout::Shape::Panel,
                 qPrintable(what + QStringLiteral(" is a touchscreen panel, not a key: ") + l.controls().at(i).face));
    };
    hard(l.shiftChannel(), QStringLiteral("the modifier"));
    hard(l.transportKey(QStringLiteral("mode")), QStringLiteral("the mode key"));
    QVERIFY(l.shiftChannel() != l.transportKey(QStringLiteral("mode")));
    for (const QString &name : l.transportKeys())
        hard(l.transportKey(name), name);
    for (quint32 ch : l.stopChord())
        hard(ch, QStringLiteral("the stop chord"));
    const SurfaceLayout::Strips &s = l.strips();
    for (const QList<quint32> *list : { &s.faders, &s.sel, &s.mute, &s.solo, &s.rec })
        for (quint32 ch : *list)
            hard(ch, QStringLiteral("a strip"));
    for (const SurfaceLayout::Role &r : l.roles())
        QVERIFY2(has(r.channel), qPrintable(r.role));
    for (const SurfaceLayout::JobSeed &j : l.jobSeeds())
        QVERIFY2(has(j.channel), qPrintable(j.job));
    // No control is called SHIFT or TRACK: the board has neither.
    for (const SurfaceLayout::Control &c : l.controls())
    {
        QVERIFY2(c.face.compare(QStringLiteral("SHIFT"), Qt::CaseInsensitive) != 0, "the P1-M has no Shift key");
        QVERIFY2(c.face.compare(QStringLiteral("TRACK"), Qt::CaseInsensitive) != 0, "the P1-M has no TRACK key");
    }
    // The profile (what the board's notes are called) agrees: no Shift, no Track.
    QLCInputProfile *prof = QLCInputProfile::loader(profileDir() + QStringLiteral("iCON-P1-M.qxi"));
    QVERIFY(prof != nullptr);
    const auto cleanup = qScopeGuard([prof]() { delete prof; });
    for (const QLCInputChannel *c : prof->channels())
        QVERIFY2(c->name() != QStringLiteral("Shift") && c->name() != QStringLiteral("Track"), qPrintable(c->name()));
}

/* Q371 B: fader 8 is group 8; the Grand Master is fader 8 only while the
   board's Master key is lit (the board then sends it as the master fader,
   MIDI channel 9). With Master off, fader 8 never moves the Grand Master;
   with it lit, it never moves group 8. */
void SurfaceSim_Test::theIconP1mGrandMasterIsFader8OnlyWhileMasterIsLit()
{
    loadAllProfiles(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    QList<FixtureGroup *> groups;
    for (int i = 0; i < 8; ++i)
    {
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(QStringLiteral("G%1").arg(i + 1));
        m_doc->addFixtureGroup(g);
        groups << g;
    }
    m_doc->controlMap()->setDumpWindowMs(0);
    SurfaceAutoPatch *ap = m_doc->surfaceSetup()->autoPatch();
    for (const QString &port : kP1mPorts)
        SurfaceAutoPatch::setDeclined(port, false);
    ap->setDelay(0);
    ap->setEnabled(true, false);
    m_stub->m_linesAreHardware = true;
    m_stub->m_networkDmx = false;
    m_stub->m_hasFeedback = true;
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    m_stub->m_lineNames = kP1mPorts;
    emit m_stub->configurationChanged();
    QTRY_COMPARE(patched.count(), 1);
    const quint32 u = patched.first().at(0).toUInt();
    settle();
    SimMidiDevice p1m(m_doc, m_stub, kP1mPorts.first(), u, QStringLiteral("iCON P1-M"));
    p1m.takeOutput();

    /* The board's own two ways of sending its eighth fader: the layout says
       which channel Master mode uses (fader 8's "also"); the sim sends what
       the lit key makes the board send. */
    const SurfaceLayout layout = SurfaceLayout::forProfile(QStringLiteral("iCON P1-M"));
    QVERIFY(layout.isValid());
    const SurfaceLayout::Control &f8 = layout.controls().at(layout.indexOf(29185));
    QVERIFY2(f8.isFader() && !f8.also.isEmpty(), "fader 8 has no master-mode channel in the layout");
    auto fader8 = [&](bool masterLit, int value) {
        const quint32 ch = masterLit ? f8.also.first() : f8.channel;
        return p1m.raw(p1mFader(int(ch >> 12) + 1, value));
    };
    // The one fader on the drawing, and no other that answers on channel 9.
    int faders = 0;
    for (const SurfaceLayout::Control &c : layout.controls())
        faders += c.isFader();
    QCOMPARE(faders, 8);
    QCOMPARE(layout.roleChannel(QStringLiteral("gm")), f8.also.first());
    QCOMPARE(layout.indexOf(layout.roleChannel(QStringLiteral("gm"))), layout.indexOf(29185));

    FixtureGroup *eighth = groups.last();
    // Strip 8 is group 8's master because a person gave it (2026-12-07: never by itself).
    QVERIFY(m_doc->controlMap()->transport()->assignStripGroup(u, 7, eighth->id()));
    eighth->setMasterLevel(100);
    iom->setGrandMasterValue(200);
    settle();
    QTest::qWait(600);      // past the Grand Master's dump window (GrandMasterPickup::DumpMs): what follows is a hand
    p1m.takeOutput();

    // Master off: a hand on fader 8 (note 111) moves group 8, the Grand Master stays.
    QVERIFY(p1m.noteOn(1, 111, 127));
    QVERIFY(fader8(false, 100));
    QVERIFY(fader8(false, 80));
    QVERIFY(fader8(false, 60));
    settle();
    QCOMPARE(int(eighth->masterLevel()), 60);
    QCOMPARE(int(iom->grandMasterValue()), 200);
    QVERIFY(p1m.noteOn(1, 111, 0));
    settle();

    // Master lit: the same hand now moves the Grand Master (sensor note 112), group 8 stays.
    QVERIFY(p1m.noteOn(1, 112, 127));
    QVERIFY(fader8(true, 200));
    QVERIFY(fader8(true, 160));
    QVERIFY(fader8(true, 120));
    settle();
    QVERIFY2(qAbs(int(iom->grandMasterValue()) - 120) <= 2, qPrintable(QString::number(iom->grandMasterValue())));
    QCOMPARE(int(eighth->masterLevel()), 60);
    QVERIFY(p1m.noteOn(1, 112, 0));
    settle();

    // Master off again: back to group 8, the Grand Master where the hand left it.
    const int gm = int(iom->grandMasterValue());
    QVERIFY(p1m.noteOn(1, 111, 127));
    QVERIFY(fader8(false, 60));
    QVERIFY(fader8(false, 40));
    settle();
    QCOMPARE(int(eighth->masterLevel()), 40);
    QCOMPARE(int(iom->grandMasterValue()), gm);
    QVERIFY(p1m.noteOn(1, 111, 0));

    QVERIFY(ap->undo(u));
    for (const QString &port : kP1mPorts)
        SurfaceAutoPatch::setDeclined(port, false);
    ap->setEnabled(false);
    m_stub->m_hasFeedback = false;
}

/* 2026-12-07: a strip is a group master only when a person gives it one
   (20 groups in the show, none on a strip after the set-up), and the Grand
   Master is never a strip's. */
void SurfaceSim_Test::theIconP1mStripsAreGroupMastersOnlyWhenGiven()
{
    loadAllProfiles(m_doc);
    QList<quint32> groups;
    for (int i = 0; i < 20; ++i)
    {
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(QStringLiteral("G%1").arg(i + 1));
        m_doc->addFixtureGroup(g);
        groups << g->id();
    }
    std::sort(groups.begin(), groups.end());
    ControlMap *cm = m_doc->controlMap();
    cm->setDumpWindowMs(0);
    SurfaceAutoPatch *ap = m_doc->surfaceSetup()->autoPatch();
    for (const QString &port : kP1mPorts)
        SurfaceAutoPatch::setDeclined(port, false);
    ap->setDelay(0);
    ap->setEnabled(true, false);
    m_stub->m_linesAreHardware = true;
    m_stub->m_networkDmx = false;
    m_stub->m_hasFeedback = true;
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    m_stub->m_lineNames = kP1mPorts;
    emit m_stub->configurationChanged();
    QTRY_COMPARE(patched.count(), 1);
    const quint32 u = patched.first().at(0).toUInt();
    settle();
    SimMidiDevice p1m(m_doc, m_stub, kP1mPorts.first(), u, QStringLiteral("iCON P1-M"));
    BoardTransport *bt = cm->transport();
    const SurfaceLayout layout = SurfaceLayout::forProfile(QStringLiteral("iCON P1-M"));
    int drawnFaders = 0;
    for (const SurfaceLayout::Control &c : layout.controls())
        drawnFaders += c.isFader();
    QCOMPARE(drawnFaders, 8);
    QCOMPARE(layout.strips().count(), 8);       // every drawn fader is a strip: the bank is as wide as the board

    auto levelOf = [&](int strip) { return cm->bindingOn(u, (quint32(strip) << 12) | 513u); };
    for (int strip = 0; strip < 8; ++strip)
        QVERIFY2(levelOf(strip) == nullptr, qPrintable(QStringLiteral("strip %1 was given a group by itself").arg(strip + 1)));
    QCOMPARE(bt->chipText(u), QStringLiteral("P1-M: Cues · no group masters"));
    QVERIFY2(bt->modeText(u).contains(QStringLiteral("No group masters assigned: pick a strip")), qPrintable(bt->modeText(u)));
    // An empty strip's motor is parked at 0.
    p1m.takeOutput();
    bt->resend(u);
    settle();
    const QList<int> parked = sentTo(p1m, kP1mFader1);
    QVERIFY2(!parked.isEmpty() && parked.last() == 0, "an empty strip's motor was not parked at 0");
    // BANK pages no groups in Cues: said, nothing moves.
    QSignalSpy said(bt, &BoardTransport::said);
    QVERIFY(p1m.tap(QStringLiteral("Bank right")));
    settle();
    QCOMPARE(bt->bankOffset(u), 0);
    QVERIFY(levelOf(0) == nullptr);
    QVERIFY2(!said.isEmpty() && said.last().first().toString().contains(QStringLiteral("no banks")),
             qPrintable(said.isEmpty() ? QString() : said.last().first().toString()));
    // Given by a person: group 5 on strip 1; the chip loses its warning.
    QVERIFY(bt->assignStripGroup(u, 0, groups.at(4)));
    QCOMPARE(levelOf(0)->target, ControlMap::job(ControlMap::GroupLevelTarget, groups.at(4)));
    QCOMPARE(bt->stripGroup(u, 0), groups.at(4));
    QCOMPARE(bt->chipText(u), QStringLiteral("P1-M: Cues"));
    // A group is on one strip at most: given to strip 2, strip 1 lets it go.
    QVERIFY(bt->assignStripGroup(u, 1, groups.at(4)));
    QVERIFY(levelOf(0) == nullptr);
    QCOMPARE(bt->stripGroup(u, 1), groups.at(4));
    QCOMPARE(bt->stripGroup(u, 0), FixtureGroup::invalidId());
    // Let go of: the strip is free again.
    QVERIFY(bt->assignStripGroup(u, 1, FixtureGroup::invalidId()));
    QVERIFY(levelOf(1) == nullptr);
    QVERIFY(!bt->hasGroupMasters(u));
    // The master channel is the desk's, never a group's.
    QVERIFY(m_doc->deskRecord()->isLive(DeskRecord::GrandMaster));
    QCOMPARE(m_doc->deskRecord()->binding(DeskRecord::GrandMaster).channel, kP1mMaster);
    QVERIFY(cm->bindingsOn(u, kP1mMaster).isEmpty());

    QVERIFY(ap->undo(u));
    for (const QString &port : kP1mPorts)
        SurfaceAutoPatch::setDeclined(port, false);
    ap->setEnabled(false);
    m_stub->m_hasFeedback = false;
}

void SurfaceSim_Test::theIconP1mSetsItselfUpAndItsMotorsFollow()
{
    loadAllProfiles(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    // A show with a cue list and three groups: All (runList's), Front, Back.
    runList(m_doc);
    QList<quint32> groups;
    for (const FixtureGroup *g : m_doc->fixtureGroups())
        groups << g->id();
    for (const char *name : { "Front", "Back" })
    {
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(QString::fromLatin1(name));
        m_doc->addFixtureGroup(g);
        groups << g->id();
    }
    std::sort(groups.begin(), groups.end());
    QCOMPARE(int(groups.size()), 3);

    m_doc->controlMap()->setDumpWindowMs(0);   // the test's moves are a hand's, not a plug's dump
    SurfaceAutoPatch *ap = m_doc->surfaceSetup()->autoPatch();
    for (const QString &port : kP1mPorts)
        SurfaceAutoPatch::setDeclined(port, false);
    ap->setDelay(0);
    ap->setEnabled(true, false);
    m_stub->m_linesAreHardware = true;
    m_stub->m_networkDmx = false;
    m_stub->m_hasFeedback = true;
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    // Plugged in: its four ports appear; only Port 1 (the DAW port) is it.
    m_stub->m_lineNames = kP1mPorts;
    emit m_stub->configurationChanged();
    QTRY_COMPARE(patched.count(), 1);
    const quint32 u = patched.first().at(0).toUInt();
    // The notice says "iCON P1-M ready on universe N": the profile's name.
    QCOMPARE(patched.first().at(1).toString(), QString("iCON P1-M"));
    QCOMPARE(iom->inputPatch(u)->inputName(), kP1mPorts.first());
    QVERIFY(iom->feedbackPatch(u) != nullptr && iom->feedbackPatch(u)->isPatched());
    QCOMPARE(iom->feedbackPatch(u)->outputName(), kP1mPorts.first());
    settle();

    // This computer's desk: Play GO, Rewind Back, Stop the stop, the master the Grand Master.
    DeskRecord *desk = m_doc->deskRecord();
    QCOMPARE(desk->binding(DeskRecord::Go).channel, 222u);
    QCOMPARE(desk->binding(DeskRecord::Back).channel, 219u);
    QCOMPARE(desk->binding(DeskRecord::Stop).channel, 221u);
    QCOMPARE(desk->binding(DeskRecord::GrandMaster).channel, kP1mMaster);
    // No strip is given a group by the set-up (2026-12-07): a person gives faders 1-3 theirs.
    ControlMap *cm = m_doc->controlMap();
    for (int i = 0; i < 4; ++i)
        QVERIFY(cm->bindingsOn(u, (quint32(i) << 12) | 513u).isEmpty());
    for (int i = 0; i < 3; ++i)
    {
        QVERIFY(cm->transport()->assignStripGroup(u, i, groups.at(i)));
        const ControlMap::Binding *b = cm->bindingOn(u, (quint32(i) << 12) | 513u);
        QVERIFY2(b != nullptr, qPrintable(QStringLiteral("fader %1 has no job").arg(i + 1)));
        QCOMPARE(b->target, ControlMap::job(ControlMap::GroupLevelTarget, groups.at(i)));
    }
    QVERIFY(cm->bindingsOn(u, (3u << 12) | 513u).isEmpty());
    // Its V-Pots turn the Build selection (the show had no Encoder bank).
    EncoderBank *enc = cm->encoderBank();
    QCOMPARE(enc->presetKey(), QString("icon-p1m"));
    QCOMPARE(enc->device().universe, u);
    QCOMPARE(enc->device().encoders, 16);
    const QString log = m_doc->surfaceSetup()->boardLog()->text(u);
    QVERIFY2(log.contains("Recognised iCON P1-M Port 1 as iCON P1-M"), qPrintable(log));
    QVERIFY2(!log.contains("Faders given:"), qPrintable(log));

    // The board as the test drives it: the same port, its output read back.
    SimMidiDevice p1m(m_doc, m_stub, kP1mPorts.first(), u, QStringLiteral("iCON P1-M"));
    p1m.takeOutput();
    FixtureGroup *front = m_doc->fixtureGroup(groups.at(0));

    /* The show moves group 1's level (its strip on the screen): fader 1's
       motor follows, as pitch bend on MIDI channel 1. Never a 0 to a fader. */
    front->setMasterLevel(100);
    settle();
    QList<SimMidiDevice::Out> out = p1m.takeOutput();
    bool moved = false;
    for (const SimMidiDevice::Out &o : out)
        if (o.channel == kP1mFader1 && o.value == 100)
        {
            moved = true;
            QCOMPARE(hex(o.midi), QStringLiteral("e0 00 32"));
        }
    QVERIFY2(moved, "fader 1's motor did not follow its group");
    // The Grand Master moved on the footer: the master fader follows on channel 9.
    iom->setGrandMasterValue(200);
    settle();
    const QList<int> gm = sentTo(p1m, kP1mMaster);
    QVERIFY2(!gm.isEmpty() && gm.last() == 200, "the master fader did not follow the Grand Master");

    /* A hand on fader 1 (its touch, note 104): picked up at 100, moved to
       60. The group follows; the motor is sent nothing while it is held. */
    QVERIFY(p1m.noteOn(1, 104, 127));
    QVERIFY(cm->isFaderTouched(u, kP1mFader1));
    QVERIFY(p1m.raw(p1mFader(1, 100)));
    QVERIFY(p1m.raw(p1mFader(1, 80)));
    QVERIFY(p1m.raw(p1mFader(1, 60)));
    settle();
    QCOMPARE(int(front->masterLevel()), 60);
    QVERIFY2(sentTo(p1m, kP1mFader1).isEmpty(), "the motor was driven while the hand was on it");
    // Something else moves the group meanwhile: still nothing while held.
    front->setMasterLevel(50);
    settle();
    QVERIFY2(sentTo(p1m, kP1mFader1).isEmpty(), "the motor was driven while the hand was on it");
    // Let go (note 104 off): the motor is sent where the group is, so it does not drive back.
    QVERIFY(p1m.noteOn(1, 104, 0));
    QVERIFY(!cm->isFaderTouched(u, kP1mFader1));
    const QList<int> after = sentTo(p1m, kP1mFader1);
    QVERIFY2(!after.isEmpty(), "the motor was not sent its group's level on the hand's release");
    QCOMPARE(after.last(), 50);
    QVERIFY(!after.contains(0));

    // PLAY is GO on the Run tab's list; STOP alone is refused; STOP + RECORD stops.
    QList<int> commands;
    ShowControl *sc = m_doc->showControl();
    sc->setGoGuardMs(0);
    sc->setRunHandler([&commands, sc](const ShowControl::Request &r, ShowControl::Route) {
        commands << int(r.command);
        return r.command == ShowControl::AllOff ? sc->execute(r) : true;
    });
    QVERIFY(p1m.tap(QStringLiteral("Play")));
    settle();
    QCOMPARE(int(commands.count(int(ShowControl::Go))), 1);
    QVERIFY(p1m.tap(QStringLiteral("Rewind")));
    settle();
    QCOMPARE(int(commands.count(int(ShowControl::Back))), 1);
    QSignalSpy refused(desk, &DeskRecord::refused);
    m_doc->setMode(Doc::Operate);   // Q397 A: in Design with nothing running it says nothing
    QVERIFY(p1m.tap(QStringLiteral("Stop")));
    settle();
    m_doc->setMode(Doc::Design);
    QVERIFY(!m_doc->outputRuleKeeper()->emergencyStopped());
    QCOMPARE(refused.count(), 1);
    QCOMPARE(refused.first().first().toString(), QStringLiteral("P1-M: STOP + RECORD stops."));
    QSignalSpy said(desk, &DeskRecord::said);
    QVERIFY(p1m.chord({ QStringLiteral("Stop"), QStringLiteral("Record") }));
    settle();
    QVERIFY(m_doc->outputRuleKeeper()->emergencyStopped());
    // Bench 9.11: how it is let go is said at once, and one PLAY releases it (and GOes).
    QCOMPARE(said.count(), 1);
    QCOMPARE(said.last().first().toString(), QStringLiteral("P1-M: stopped. PLAY releases the stop."));
    // (The run handler here stands in for the run: a GO that reaches it is the release.)
    refused.clear();
    settle(600);     // the hand off the chord (DeskRecord::kChordReleaseMs)
    QVERIFY(p1m.tap(QStringLiteral("Play")));
    settle();
    QVERIFY2(refused.isEmpty(), qPrintable(refused.isEmpty() ? QString() : refused.last().first().toString()));
    QCOMPARE(int(commands.count(int(ShowControl::Go))), 2);

    // Undo: let go, and what the set-up gave the show goes too; the group masters a person gave stay.
    QVERIFY(ap->undo(u));
    QVERIFY(iom->inputPatch(u) == nullptr || iom->inputPatch(u)->plugin() == nullptr);
    for (int i = 0; i < 3; ++i)
        QVERIFY(cm->binding(ControlMap::job(ControlMap::GroupLevelTarget, groups.at(i))) != nullptr);
    QVERIFY(enc->device().encoders < 0);
    for (const QString &port : kP1mPorts)
        SurfaceAutoPatch::setDeclined(port, false);
    ap->setEnabled(false);
    m_stub->m_hasFeedback = false;
}

/* The Behringer X-Touch (MC mode): its USB port is "X-TOUCH"; its Compact,
   Mini and Extender are other boards, never taken for it. */
void SurfaceSim_Test::theXTouchIsFoundByItsPortAndNotMistakenForItsSmallerSiblings()
{
    loadAllProfiles(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    for (const char *name : { "X-TOUCH", "x-touch", "X-TOUCH (X-TOUCH)", "Behringer X-TOUCH" })
        QCOMPARE(iom->profileForDevice(QString::fromLatin1(name)), QString("Behringer X-Touch"));
    for (const char *name : { "X-TOUCH COMPACT", "X-TOUCH MINI", "X-TOUCH EXTENDER", "X-TOUCH-EXT", "MIDIIN2 (X-TOUCH COMPACT)" })
        QVERIFY2(iom->profileForDevice(QString::fromLatin1(name)) != QString("Behringer X-Touch"), name);
    // CoreMIDI names the full-size board's two ports "X-Touch INT" (the board)
    // and "X-Touch EXT" (its 5-pin DIN jacks), seen on dink 2026-12-07.
    for (const char *name : { "X-Touch INT", "X-TOUCH INT", "2- X-Touch INT" })
        QCOMPARE(iom->profileForDevice(QString::fromLatin1(name)), QString("Behringer X-Touch"));
    for (const char *name : { "X-Touch EXT", "X-TOUCH EXT" })
    {
        QCOMPARE(iom->profileForDevice(QString::fromLatin1(name)), QString());
        QCOMPARE(iom->profileOfOtherPort(QString::fromLatin1(name)), QString("Behringer X-Touch"));
        QCOMPARE(iom->profileToAskFor(QString::fromLatin1(name)), QString());
    }
    // The siblings are no port of it.
    for (const char *name : { "X-TOUCH COMPACT", "X-TOUCH MINI", "X-TOUCH EXTENDER", "X-TOUCH-EXT" })
        QCOMPARE(iom->profileOfOtherPort(QString::fromLatin1(name)), QString());
}

/* The X-Touch's drawing: nine faders (eight strips and the master), nine
   encoders (eight V-Pots and the jog), the board's published size (452 x 301
   mm) within 2 %, every key of the Mackie set, the master right of the strips. */
void SurfaceSim_Test::theXTouchIsDrawnWithNineFadersAtItsPublishedSize()
{
    const QJsonObject root = layoutJson(QStringLiteral("Behringer-X-Touch.layout.json"));
    QVERIFY(!root.isEmpty());
    const SurfaceLayout l = SurfaceLayout::forProfile(QStringLiteral("Behringer X-Touch"));
    QVERIFY(l.isValid());
    QCOMPARE(l.countOf(QStringLiteral("fader")), 9);
    QCOMPARE(l.countOf(QStringLiteral("encoder")), 9);
    QCOMPARE(int(l.published().counts.value(QStringLiteral("fader"))), 9);
    QCOMPARE(l.published().widthMm, 452.0);
    QCOMPARE(l.published().heightMm, 301.0);
    const double aspect = l.size().width() / l.size().height();
    QVERIFY2(qAbs(aspect / (452.0 / 301.0) - 1.0) <= 0.02, qPrintable(QString::number(aspect)));
    // Each fader is 100 mm of travel (5 units of 20 mm).
    int faders = 0;
    double lastX = -1;
    for (const SurfaceLayout::Control &c : l.controls())
        if (c.isFader())
        {
            ++faders;
            QVERIFY(c.rect.x() > lastX);
            lastX = c.rect.x();
            QVERIFY2(qAbs(c.rect.height() * l.unitMm() - 100.0) < 1.0, qPrintable(c.face));
        }
    QCOMPARE(faders, 9);
    // The master is the last fader, right of the strips, with its own touch sensor.
    const quint32 master = (8u << 12) | 513u;
    QCOMPARE(l.roleChannel(QStringLiteral("gm")), master);
    QCOMPARE(l.controls().at(l.indexOf(master)).touch, 240u);
    QCOMPARE(l.gmTouchChannel(), 240u);
    QCOMPARE(l.shiftChannel(), 198u);
    QVERIFY(l.shiftLamp());
    QVERIFY(l.shiftGuardsStop() && l.shiftGuardsRelease());
    QVERIFY(l.stopChord().isEmpty());
    QCOMPARE(l.roleChannel(QStringLiteral("go")), 128u + 94);
    QCOMPARE(l.roleChannel(QStringLiteral("back")), 128u + 91);
    QCOMPARE(l.roleChannel(QStringLiteral("stop")), 128u + 93);
    for (const SurfaceLayout::Control &c : l.controls())
        if (c.channel != master && c.channel != 240u)
            QVERIFY2(!c.isFader() || c.rect.x() < l.controls().at(l.indexOf(master)).rect.x(), qPrintable(c.face));
    // The transport is right of the master, as on the board (his photo, 2026-12-23).
    for (quint32 ch : { 198u, 212u, 219u, 60u })
        QVERIFY(l.controls().at(l.indexOf(ch)).rect.left() > l.controls().at(l.indexOf(master)).rect.right());
    // The Mackie set: every note 40-101 is a key on it, once.
    for (int note = 40; note <= 101; ++note)
        QVERIFY2(l.indexOf(128u + note) >= 0, qPrintable(QString::number(note)));
}

/* Plugged in: set up on its port with a feedback line; Play GO, Rewind Back,
   Stop the stop, the master fader the Grand Master; faders 1-3 the groups; its
   motors follow. */
void SurfaceSim_Test::theXTouchSetsItselfUpAndItsMotorsFollow()
{
    loadAllProfiles(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    runList(m_doc);
    QList<quint32> groups;
    for (const FixtureGroup *g : m_doc->fixtureGroups())
        groups << g->id();
    std::sort(groups.begin(), groups.end());
    QVERIFY(!groups.isEmpty());
    const QString port = QStringLiteral("X-TOUCH");

    m_doc->controlMap()->setDumpWindowMs(0);
    SurfaceAutoPatch *ap = m_doc->surfaceSetup()->autoPatch();
    SurfaceAutoPatch::setDeclined(port, false);
    ap->setDelay(0);
    ap->setEnabled(true, false);
    m_stub->m_linesAreHardware = true;
    m_stub->m_networkDmx = false;
    m_stub->m_hasFeedback = true;
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    m_stub->m_lineNames = QStringList() << port;
    emit m_stub->configurationChanged();
    QTRY_COMPARE(patched.count(), 1);
    const quint32 u = patched.first().at(0).toUInt();
    QCOMPARE(patched.first().at(1).toString(), QString("Behringer X-Touch"));
    QCOMPARE(iom->inputPatch(u)->inputName(), port);
    QVERIFY(iom->feedbackPatch(u) != nullptr && iom->feedbackPatch(u)->isPatched());
    QCOMPARE(iom->feedbackPatch(u)->outputName(), port);
    settle();

    DeskRecord *desk = m_doc->deskRecord();
    QCOMPARE(desk->binding(DeskRecord::Go).channel, 222u);
    QCOMPARE(desk->binding(DeskRecord::Back).channel, 219u);
    QCOMPARE(desk->binding(DeskRecord::Stop).channel, 221u);
    QCOMPARE(desk->binding(DeskRecord::GrandMaster).channel, kP1mMaster);
    QVERIFY(desk->shiftGuardsStop(u));         // "Stop needs Shift" is on by default for it
    ControlMap *cm = m_doc->controlMap();
    // Its strips are no group's until a person gives them one (2026-12-07).
    QVERIFY(cm->bindingsOn(u, kP1mFader1).isEmpty());
    QCOMPARE(cm->transport()->chipText(u), QStringLiteral("X-Touch: Cues · no group masters"));
    QCOMPARE(cm->encoderBank()->presetKey(), QString("xtouch"));
    const QString log = m_doc->surfaceSetup()->boardLog()->text(u);
    QVERIFY2(log.contains("Recognised X-TOUCH as Behringer X-Touch"), qPrintable(log));

    SimMidiDevice xt(m_doc, m_stub, port, u, QStringLiteral("Behringer X-Touch"));
    xt.takeOutput();
    // The Grand Master moved on screen: the master fader follows (pitch bend, MIDI channel 9).
    iom->setGrandMasterValue(200);
    settle();
    const QList<int> gm = sentTo(xt, kP1mMaster);
    QVERIFY2(!gm.isEmpty() && gm.last() == 200, "the master fader did not follow the Grand Master");
    // The Grand Master's own touch (note 112): the hand is not fought.
    QVERIFY(xt.noteOn(1, 112, 127));
    iom->setGrandMasterValue(100);
    settle();
    QVERIFY2(sentTo(xt, kP1mMaster).isEmpty(), "the motor was driven while a hand was on the master");
    QVERIFY(xt.noteOn(1, 112, 0));
    const QList<int> after = sentTo(xt, kP1mMaster);
    QVERIFY2(!after.isEmpty() && after.last() == 100, "the motor was not sent the master when the hand let go");

    // Bare STOP stops nothing and says so (in Operate, nothing running:
    // Q397 A); Shift + STOP stops.
    QSignalSpy refused(desk, &DeskRecord::refused);
    m_doc->setMode(Doc::Operate);
    QVERIFY(xt.tap(QStringLiteral("Stop")));
    settle();
    m_doc->setMode(Doc::Design);
    QVERIFY(!m_doc->outputRuleKeeper()->emergencyStopped());
    QVERIFY(refused.count() >= 1);
    QVERIFY2(refused.last().first().toString().contains(QStringLiteral("Shift")), qPrintable(refused.last().first().toString()));
    QVERIFY(xt.raw(QByteArray::fromHex("90467f905d7f905d00904600")));
    settle();
    QVERIFY(m_doc->outputRuleKeeper()->emergencyStopped());

    QVERIFY(ap->undo(u));
    SurfaceAutoPatch::setDeclined(port, false);
    ap->setEnabled(false);
    m_stub->m_hasFeedback = false;
}

/* The X-Touch's master fader is picked up where the motor put it, as the
   FaderPort 2's; Shift lights while held. */
void SurfaceSim_Test::theXTouchsMasterFaderPicksUpAndItsShiftLights()
{
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("Behringer-X-Touch.qxi")) != nullptr);
    SimMidiDevice xt(m_doc, m_stub, QStringLiteral("X-TOUCH"), 0, QStringLiteral("Behringer X-Touch"));
    QVERIFY2(xt.plug(), qPrintable(xt.lastError()));
    DeskRecord *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    desk->rebind();
    QTRY_VERIFY(desk->isLive(DeskRecord::GrandMaster));
    QCOMPARE(desk->binding(DeskRecord::GrandMaster).channel, kP1mMaster);
    qint64 now = 10000;
    desk->setClock([&now]() { return now; });
    iom->setGrandMasterValue(128);
    settle();
    m_stub->m_feedback.clear();
    desk->rearmGrandMaster();
    QVERIFY2(m_stub->m_feedback.contains(qMakePair(kP1mMaster, uchar(128))), "the motor was not sent the master");
    now += 2000;
    QVERIFY(!desk->grandMasterWaiting());
    // Touched (note 112), and moved up from where the motor put it: the master follows at once.
    QVERIFY(xt.raw(QByteArray::fromHex("90707f")));
    for (int v : { 150, 170, 190 })
        QVERIFY(xt.raw(p1mFader(9, v)));
    QCOMPARE(int(iom->grandMasterValue()), 190);
    QVERIFY(xt.raw(QByteArray::fromHex("907000")));
    QVERIFY(!desk->grandMasterWaiting());
    // Shift (note 70) lights while held.
    m_stub->m_feedback.clear();
    QVERIFY(xt.raw(QByteArray::fromHex("90467f")));
    QVERIFY(desk->shiftHeld(0));
    bool lit = false;
    for (const auto &f : std::as_const(m_stub->m_feedback))
        lit = lit || (f.first == 198u && f.second == 127);
    QVERIFY(lit);
    QVERIFY(xt.raw(QByteArray::fromHex("904600")));
    QVERIFY(!desk->shiftHeld(0));
}

void SurfaceSim_Test::theIconP1mLeavesAShowsOwnJobsAlone()
{
    loadAllProfiles(m_doc);
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName(QStringLiteral("Wash"));
    m_doc->addFixtureGroup(g);
    // The show's own Encoder bank, and a trigger of its own on fader 1.
    ControlMap *cm = m_doc->controlMap();
    EncoderBank::Device d;
    QVERIFY(EncoderBank::preset(QStringLiteral("generic-twos"), &d));
    d.universe = 5;
    cm->encoderBank()->setDevice(d, QStringLiteral("generic-twos"));
    cm->setBinding(ControlMap::Binding(0, kP1mFader1, ControlMap::job(ControlMap::EffectSizeTarget)));
    SurfaceAutoPatch *ap = m_doc->surfaceSetup()->autoPatch();
    SurfaceAutoPatch::setDeclined(kP1mPorts.first(), false);
    ap->setDelay(0);
    ap->setEnabled(true, false);
    m_stub->m_linesAreHardware = true;
    m_stub->m_networkDmx = false;
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    m_stub->m_lineNames = QStringList() << kP1mPorts.first();
    emit m_stub->configurationChanged();
    QTRY_COMPARE(patched.count(), 1);
    QCOMPARE(patched.first().at(0).toUInt(), 0u);
    // Fader 1 keeps the show's job; the group is not given to another fader either.
    QCOMPARE(cm->bindingOn(0, kP1mFader1)->target, ControlMap::job(ControlMap::EffectSizeTarget));
    QVERIFY(cm->binding(ControlMap::job(ControlMap::GroupLevelTarget, g->id())) == nullptr);
    QCOMPARE(cm->encoderBank()->presetKey(), QString("generic-twos"));
    QCOMPARE(cm->encoderBank()->device().universe, 5u);
    // Undo leaves them as the show had them.
    QVERIFY(ap->undo(0));
    QVERIFY(cm->bindingOn(0, kP1mFader1) != nullptr);
    QCOMPARE(cm->encoderBank()->presetKey(), QString("generic-twos"));
    SurfaceAutoPatch::setDeclined(kP1mPorts.first(), false);
    ap->setEnabled(false);
}

void SurfaceSim_Test::theIconP1mPagesItsStripsAndPlaysTheTimeline()
{
    loadAllProfiles(m_doc);
    runList(m_doc);         // group "All" and a cue list on the Run tab
    // Ten groups in all, each with a fixture of its own (SEL selects it).
    while (m_doc->fixtureGroups().size() < 10)
    {
        Fixture *fxi = new Fixture(m_doc);
        fxi->setAddress(quint32(m_doc->fixtures().size()));
        fxi->setUniverse(0);
        fxi->setChannels(1);
        m_doc->addFixture(fxi);
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(QStringLiteral("G%1").arg(m_doc->fixtureGroups().size() + 1));
        m_doc->addFixtureGroup(g);
        g->assignFixture(fxi->id());
    }
    QList<quint32> groups;
    for (const FixtureGroup *g : m_doc->fixtureGroups())
        groups << g->id();
    std::sort(groups.begin(), groups.end());
    ControlMap *cm = m_doc->controlMap();
    cm->setDumpWindowMs(0);
    SurfaceAutoPatch *ap = m_doc->surfaceSetup()->autoPatch();
    SurfaceAutoPatch::setDeclined(kP1mPorts.first(), false);
    ap->setDelay(0);
    ap->setEnabled(true, false);
    m_stub->m_linesAreHardware = true;
    m_stub->m_networkDmx = false;
    m_stub->m_hasFeedback = true;
    m_stub->m_acceptShowControl = true;
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    m_stub->m_lineNames = kP1mPorts;
    emit m_stub->configurationChanged();
    QTRY_COMPARE(patched.count(), 1);
    const quint32 u = patched.first().at(0).toUInt();
    settle();
    SimMidiDevice p1m(m_doc, m_stub, kP1mPorts.first(), u, QStringLiteral("iCON P1-M"));
    p1m.takeOutput();
    BoardTransport *bt = cm->transport();
    QSignalSpy said(bt, &BoardTransport::said);

    // Cues: F1 Sub GO; F6 Blackout (Shift+, the one Blackout path); no strip is a group's yet.
    QCOMPARE(cm->bindingOn(u, 182)->target, ControlMap::job(ControlMap::SubGoTarget));
    QCOMPARE(cm->bindingOn(u, 187)->target, ControlMap::job(ControlMap::BlackoutTarget));
    QCOMPARE(bt->chipText(u), QStringLiteral("P1-M: Cues · no group masters"));
    for (int i = 0; i < 8; ++i)
        QVERIFY(bt->assignStripGroup(u, i, groups.at(i)));
    QCOMPARE(bt->chipText(u), QStringLiteral("P1-M: Cues"));

    // SOLO 1 flashes group 1 while held (bench XT6: it was MUTE's).
    QVERIFY(p1m.press(QStringLiteral("Solo 1")));
    settle();
    QVERIFY(cm->isFlashing(groups.at(0)));
    QVERIFY(p1m.release(QStringLiteral("Solo 1")));
    settle();
    QVERIFY(!cm->isFlashing(groups.at(0)));
    // MUTE 1 takes group 1 to black, and again brings it back (bench XT5); it flashes nothing.
    QVERIFY(p1m.tap(QStringLiteral("Mute 1")));
    settle();
    QVERIFY(m_doc->groupMasters()->isMuted(groups.at(0)));
    QVERIFY(!cm->isFlashing(groups.at(0)));
    QCOMPARE(p1m.lamp(QStringLiteral("Mute 1")), 1)   /* muted: engaged, the Mackie blink */;
    QVERIFY(p1m.tap(QStringLiteral("Mute 1")));
    settle();
    QVERIFY(!m_doc->groupMasters()->isMuted(groups.at(0)));
    QCOMPARE(p1m.lamp(QStringLiteral("Mute 1")), 127) /* a press mutes it: live, on */;

    // BANK and CHANNEL page no groups in Cues: said, the strips keep theirs.
    QVERIFY(p1m.tap(QStringLiteral("Bank right")));
    settle();
    QCOMPARE(bt->bankOffset(u), 0);
    QVERIFY(said.last().first().toString().contains("no banks"));
    QCOMPARE(cm->bindingOn(u, kP1mFader1)->target, ControlMap::job(ControlMap::GroupLevelTarget, groups.at(0)));
    QVERIFY(p1m.tap(QStringLiteral("Channel right")));
    settle();
    QCOMPARE(bt->bankOffset(u), 0);

    // SEL 2 selects group 2 in Build and is lit; again lets it go.
    p1m.takeOutput();
    QVERIFY(p1m.tap(QStringLiteral("Sel 2")));
    settle();
    QCOMPARE(m_doc->programmer()->programmerSelection(), m_doc->fixtureGroup(groups.at(1))->fixtureList());
    QCOMPARE(p1m.lamp(QStringLiteral("Sel 2")), 1)   /* selected: engaged, the Mackie blink */;
    QVERIFY(p1m.tap(QStringLiteral("Sel 2")));
    settle();
    QVERIFY(m_doc->programmer()->programmerSelection().isEmpty());
    QCOMPARE(p1m.lamp(QStringLiteral("Sel 2")), 127) /* a press selects it: live, on */;

    // TRACK with no Timeline open: refused, said.
    QVERIFY(p1m.tap(QStringLiteral("Flip")));
    QCOMPARE(bt->mode(u), BoardTransport::Cues);
    QVERIFY2(said.last().first().toString().contains("no Timeline"), qPrintable(said.last().first().toString()));

    // A Timeline of three tracks, as the UI hands it over.
    Show *show = new Show(m_doc);
    QVERIFY(m_doc->addFunction(show));
    QList<Track *> tracks;
    for (int i = 0; i < 3; ++i)
    {
        Track *t = new Track(Function::invalidId(), show);
        t->setName(QStringLiteral("Track %1").arg(i + 1));
        QVERIFY(show->addTrack(t));
        tracks << t;
    }
    int plays = 0, stops = 0, marks = 0, scrubbed = 0, zoomed = 0;
    QList<int> jumps;
    Track *selected = nullptr;
    BoardTransport::TimelineHandler h;
    h.show = [show]() { return show; };
    h.isPlaying = [&plays]() { return plays % 2 == 1; };
    h.playPause = [&plays]() { ++plays; };
    h.stop = [&stops]() { ++stops; };
    h.jumpMarker = [&jumps](int d) { jumps << d; };
    h.addMarker = [&marks]() { ++marks; };
    h.scrub = [&scrubbed](int s) { scrubbed += s; };
    h.zoom = [&zoomed](int z) { zoomed += z; };
    h.selectTrack = [&selected](Track *t) { selected = t; };
    h.selectedTrack = [&selected]() { return selected; };
    bt->setTimeline(h);
    QList<int> commands;
    ShowControl *sc = m_doc->showControl();
    sc->setGoGuardMs(0);
    sc->setRunHandler([&commands, sc](const ShowControl::Request &r, ShowControl::Route) {
        commands << int(r.command);
        return r.command == ShowControl::AllOff ? sc->execute(r) : true;
    });

    // In Design TRACK switches; the chip says so; the faders are sent their tracks' levels.
    tracks.at(1)->setIntensity(0.5);
    p1m.takeOutput();
    QVERIFY(p1m.tap(QStringLiteral("Flip")));
    settle();
    QCOMPARE(bt->mode(u), BoardTransport::Timeline);
    QCOMPARE(bt->chipText(u), QStringLiteral("P1-M: Timeline · 1-8"));
    QCOMPARE(sentTo(p1m, 4609).value(0, -1), 128);          // track 2 at half
    QCOMPARE(p1m.lamp(QStringLiteral("Flip")), 1);

    // PLAY plays the Timeline, not the cue list; STOP stops it; Shift+STOP is still the stop.
    QVERIFY(p1m.tap(QStringLiteral("Play")));
    settle();
    QCOMPARE(plays, 1);
    QCOMPARE(int(commands.count(int(ShowControl::Go))), 0);
    QCOMPARE(p1m.lamp(QStringLiteral("Play")), 1);
    QVERIFY(p1m.tap(QStringLiteral("Stop")));
    settle();
    QCOMPARE(stops, 1);
    QVERIFY(!m_doc->outputRuleKeeper()->emergencyStopped());
    QVERIFY(p1m.tap(QStringLiteral("Fast Forward")));
    QVERIFY(p1m.tap(QStringLiteral("Rewind")));
    QCOMPARE(jumps, QList<int>({ 1, -1 }));
    QCOMPARE(int(commands.count(int(ShowControl::Back))), 0);
    QVERIFY(p1m.tap(QStringLiteral("Record")));
    QCOMPARE(marks, 1);
    // The jog scrubs (CC 60: 3 clockwise); with LATCH it zooms (65: 1 counter-clockwise).
    QVERIFY(p1m.cc(1, 60, 3));
    QCOMPARE(scrubbed, 3);
    QVERIFY(p1m.noteOn(1, 78, 127));
    QVERIFY(p1m.cc(1, 60, 65));
    QCOMPARE(zoomed, -1);
    QCOMPARE(scrubbed, 3);
    QVERIFY(p1m.noteOn(1, 78, 0));

    // The strips are the tracks: MUTE, SOLO, REC, SEL, each lit.
    QVERIFY(p1m.tap(QStringLiteral("Mute 1")));
    QVERIFY(p1m.tap(QStringLiteral("Solo 2")));
    QVERIFY(p1m.tap(QStringLiteral("Rec 3")));
    QVERIFY(p1m.tap(QStringLiteral("Sel 3")));
    settle();
    QVERIFY(tracks.at(0)->isMute());
    QVERIFY(tracks.at(1)->isSolo());
    QVERIFY(tracks.at(2)->isArmed());
    QCOMPARE(selected, tracks.at(2));
    QCOMPARE(p1m.lamp(QStringLiteral("Mute 1")), 1);
    QCOMPARE(p1m.lamp(QStringLiteral("Solo 2")), 1);
    QCOMPARE(p1m.lamp(QStringLiteral("Rec 3")), 1);
    QCOMPARE(p1m.lamp(QStringLiteral("Sel 3")), 1);
    QCOMPARE(p1m.lamp(QStringLiteral("Sel 1")), 127)  /* a track there: live */;
    QVERIFY2(!cm->isFlashing(groups.at(0)), "the Timeline's MUTE 1 flashed a group");
    // A strip past the last track: said, nothing changes.
    QVERIFY(p1m.tap(QStringLiteral("Mute 5")));
    QVERIFY(said.last().first().toString().contains("strip 5 has no track"));

    /* Fader 1 is track 1's level: a hand on it (note 104) moves it, the
       motor is sent nothing while it is held, and the level when let go. */
    p1m.takeOutput();
    QVERIFY(p1m.noteOn(1, 104, 127));
    QVERIFY(p1m.raw(p1mFader(1, 200)));
    QVERIFY(p1m.raw(p1mFader(1, 100)));
    settle();
    QCOMPARE(qRound(tracks.at(0)->intensity() * 255.0), 100);
    tracks.at(0)->setIntensity(0.2);        // the screen moves it meanwhile
    settle(20);
    QVERIFY2(sentTo(p1m, kP1mFader1).isEmpty(), "the motor was driven while the hand was on it");
    QVERIFY(p1m.noteOn(1, 104, 0));
    settle();
    // The track's level, and only it: never the group job the strip keeps for Cues (review R1).
    settle(20);
    const QList<int> afterRelease = sentTo(p1m, kP1mFader1);
    QVERIFY(!afterRelease.isEmpty());
    QCOMPARE(afterRelease.last(), 51);      // 0.2 of 255
    QVERIFY2(!afterRelease.contains(255), "the group's level was sent to a track's fader");
    // In Timeline mode the group jobs on the strips stay as they were (not fired).
    QCOMPARE(int(m_doc->fixtureGroup(groups.at(0))->masterLevel()), 255);

    // CHANNEL ▶ pages the tracks by one.
    QVERIFY(p1m.tap(QStringLiteral("Channel right")));
    QCOMPARE(bt->chipText(u), QStringLiteral("P1-M: Timeline · 2-9"));
    QCOMPARE(bt->trackOn(u, 0), tracks.at(1));
    QVERIFY(p1m.tap(QStringLiteral("Channel left")));

    // Operate: TRACK alone does not switch (two controls); Shift + TRACK does.
    m_doc->setMode(Doc::Operate);
    QVERIFY(p1m.tap(QStringLiteral("Flip")));
    QCOMPARE(bt->mode(u), BoardTransport::Timeline);
    QVERIFY2(said.last().first().toString().contains("hold LATCH and press FLIP"), qPrintable(said.last().first().toString()));
    QVERIFY(p1m.chord({ QStringLiteral("Latch"), QStringLiteral("Flip") }));
    settle();
    QCOMPARE(bt->mode(u), BoardTransport::Cues);
    QCOMPARE(bt->chipText(u), QStringLiteral("P1-M: Cues"));
    // Cues again: PLAY is GO.
    QVERIFY(p1m.tap(QStringLiteral("Play")));
    settle();
    QCOMPARE(int(commands.count(int(ShowControl::Go))), 1);
    QCOMPARE(plays, 1);

    // In the Timeline, STOP + RECORD is still the emergency stop (not the Timeline's stop).
    m_doc->setMode(Doc::Design);
    QVERIFY(p1m.tap(QStringLiteral("Flip")));
    QCOMPARE(bt->mode(u), BoardTransport::Timeline);
    const int stopsBefore = stops;
    QVERIFY(p1m.chord({ QStringLiteral("Record"), QStringLiteral("Stop") }));
    settle();
    QVERIFY(m_doc->outputRuleKeeper()->emergencyStopped());
    QCOMPARE(stops, stopsBefore);
    // The Timeline going away takes a board in it back to Cues, said.
    bt->clearTimeline();
    QCOMPARE(bt->mode(u), BoardTransport::Cues);
    QVERIFY(said.last().first().toString().contains("back to Cues"));
    // The track's arm is saved with the show.
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    QXmlStreamWriter xml(&buf);
    QVERIFY(tracks.at(2)->saveXML(&xml));
    QVERIFY2(buf.data().contains("Armed=\"1\""), buf.data().constData());

    SurfaceAutoPatch::setDeclined(kP1mPorts.first(), false);
    ap->setEnabled(false);
    m_stub->m_hasFeedback = false;
    m_stub->m_acceptShowControl = false;
}

/* The last thing a spy of a "said" signal heard ("" when none). */
QString lastSaid(const QSignalSpy &spy)
{
    return spy.isEmpty() ? QString() : spy.last().first().toString();
}

/* The P1-M set up by itself on a show of @p groups groups (each with a
   fixture) and a cue list on the Run tab; its universe. */
quint32 plugP1m(Doc *doc, IOPluginStub *stub, int groups)
{
    loadAllProfiles(doc);
    runList(doc);
    while (doc->fixtureGroups().size() < groups)
    {
        Fixture *fxi = new Fixture(doc);
        fxi->setAddress(quint32(doc->fixtures().size()));
        fxi->setUniverse(0);
        fxi->setChannels(1);
        doc->addFixture(fxi);
        FixtureGroup *g = new FixtureGroup(doc);
        g->setName(QStringLiteral("G%1").arg(doc->fixtureGroups().size() + 1));
        doc->addFixtureGroup(g);
        g->assignFixture(fxi->id());
    }
    doc->controlMap()->setDumpWindowMs(0);
    SurfaceAutoPatch *ap = doc->surfaceSetup()->autoPatch();
    SurfaceAutoPatch::setDeclined(kP1mPorts.first(), false);
    ap->setDelay(0);
    ap->setEnabled(true, false);
    stub->m_linesAreHardware = true;
    stub->m_networkDmx = false;
    stub->m_hasFeedback = true;
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    stub->m_lineNames = QStringList() << kP1mPorts.first();
    emit stub->configurationChanged();
    if (!patched.wait(2000) && patched.isEmpty())
        return UINT_MAX;
    settle();
    return patched.first().at(0).toUInt();
}

QList<quint32> sortedGroups(Doc *doc)
{
    QList<quint32> ids;
    for (const FixtureGroup *g : doc->fixtureGroups())
        ids << g->id();
    std::sort(ids.begin(), ids.end());
    return ids;
}

/* A Timeline the tests drive: what the board asked of it, counted. */
struct FakeTimeline
{
    Show *show = nullptr;
    bool playing = false;
    bool paused = false;
    bool cycle = false;
    bool countIn = false;       ///< counting in: not playing yet
    bool timecode = false;      ///< slaved to live timecode
    /** playPause() as ShowManager's under live timecode or on a show left
     *  running from Design: it only makes sure the show rolls. */
    bool playPauseOnlyRolls = false;
    int plays = 0, stops = 0, pauses = 0;
    QList<int> jumps;
    BoardTransport::TimelineHandler handler()
    {
        BoardTransport::TimelineHandler h;
        h.show = [this]() { return show; };
        h.isPlaying = [this]() { return playing; };
        h.isPaused = [this]() { return paused; };
        h.playPause = [this]() {
            ++plays;
            if (playPauseOnlyRolls && playing)
                return;
            paused = playing;
            playing = !playing;
        };
        h.pause = [this]() { ++pauses; if (playing) { playing = false; paused = true; } };
        h.countingIn = [this]() { return countIn; };
        h.followsTimecode = [this]() { return timecode; };
        h.stop = [this]() { ++stops; playing = false; paused = false; countIn = false; };
        h.jumpMarker = [this](int d) { jumps << d; };
        h.addMarker = []() {};
        h.scrub = [](int) {};
        h.zoom = [](int) {};
        h.selectTrack = [](Track *) {};
        h.selectedTrack = []() { return static_cast<Track *>(nullptr); };
        h.cycleOn = [this]() { return cycle; };
        h.toggleCycle = [this]() { cycle = !cycle; };
        return h;
    }
    static Show *make(Doc *doc, int tracks)
    {
        Show *s = new Show(doc);
        doc->addFunction(s);
        for (int i = 0; i < tracks; ++i)
        {
            Track *t = new Track(Function::invalidId(), s);
            t->setName(QStringLiteral("Track %1").arg(i + 1));
            s->addTrack(t);
        }
        return s;
    }
};

/* Safety review F1, F7, amended by bench 9.11 (the P1-M's SHIFT is a
   touchscreen panel, not on every layer): after an emergency stop in the
   Timeline mode one press of PLAY releases the stop and does nothing else
   -- no GO of the Run tab's list, no play of the Timeline. */
void SurfaceSim_Test::theP1mTimelineReleasesTheStopWithOnePlayOnly()
{
    const quint32 u = plugP1m(m_doc, m_stub, 3);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice p1m(m_doc, m_stub, kP1mPorts.first(), u, QStringLiteral("iCON P1-M"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    FakeTimeline tl;
    tl.show = FakeTimeline::make(m_doc, 2);
    bt->setTimeline(tl.handler());
    const auto letGo = qScopeGuard([bt]() { bt->clearTimeline(); });   // never a dead Timeline left behind
    QList<int> commands;
    ShowControl *sc = m_doc->showControl();
    sc->setGoGuardMs(0);
    sc->setRunHandler([&commands, sc](const ShowControl::Request &r, ShowControl::Route) {
        commands << int(r.command);
        return r.command == ShowControl::AllOff ? sc->execute(r) : true;
    });
    QVERIFY(p1m.tap(QStringLiteral("Flip")));
    QCOMPARE(bt->mode(u), BoardTransport::Timeline);
    QVERIFY(p1m.chord({ QStringLiteral("Record"), QStringLiteral("Stop") }));
    settle();
    QVERIFY(m_doc->outputRuleKeeper()->emergencyStopped());
    // One PLAY: released, said; no GO of the Run tab's list, no play.
    QSignalSpy fired(m_doc->deskRecord(), &DeskRecord::fired);
    settle(600);     // the hand off the chord (DeskRecord::kChordReleaseMs)
    QVERIFY(p1m.tap(QStringLiteral("Play")));
    settle();
    QVERIFY(!m_doc->outputRuleKeeper()->emergencyStopped());
    QCOMPARE(int(commands.count(int(ShowControl::Go))), 0);
    QCOMPARE(tl.plays, 0);
    QVERIFY(!fired.isEmpty());
    QCOMPARE(fired.last().first().toString(), QStringLiteral("Stop released"));
    bt->clearTimeline();
}

/* Safety review F2: in Operate with the Timeline running, STOP alone is
   refused (Shift+STOP is the emergency stop), and PLAY (pause), REW and
   FF take Shift; stopped, one press. In Design one press. */
/* Review (053): a LATCH whose release is lost (the cable, or the app's mode
   change) must never leave the modifier held: in Operate one press of REW or
   FF would act under a running Timeline. */
void SurfaceSim_Test::aLostLatchReleaseDoesNotArmOperate()
{
    const quint32 u = plugP1m(m_doc, m_stub, 3);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice p1m(m_doc, m_stub, kP1mPorts.first(), u, QStringLiteral("iCON P1-M"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    FakeTimeline tl;
    tl.show = FakeTimeline::make(m_doc, 2);
    bt->setTimeline(tl.handler());
    const auto letGo = qScopeGuard([bt]() { bt->clearTimeline(); });
    QVERIFY(bt->setMode(u, BoardTransport::Timeline));
    m_doc->setMode(Doc::Design);
    tl.playing = true;
    // LATCH goes down in Design and its release is lost; then Operate.
    QVERIFY(p1m.press(QStringLiteral("Latch")));
    m_doc->setMode(Doc::Operate);
    QVERIFY(p1m.tap(QStringLiteral("Rewind")));
    settle();
    QVERIFY2(tl.jumps.isEmpty(), "REW acted on a LATCH held before Operate");
    // The same when the board goes away holding LATCH.
    QVERIFY(p1m.press(QStringLiteral("Latch")));
    emit m_doc->inputOutputMap()->inputDeviceDisconnected(u, QString(), QString());
    QVERIFY(p1m.tap(QStringLiteral("Fast Forward")));
    settle();
    QVERIFY2(tl.jumps.isEmpty(), "FF acted on a LATCH held as the cable went");
    // A LATCH held now still works.
    QVERIFY(p1m.chord({ QStringLiteral("Latch"), QStringLiteral("Fast Forward") }));
    settle();
    QVERIFY(!tl.jumps.isEmpty());
}

/* Review (053): a show saved when SHIFT and TRACK were the P1-M's screen
   panels keeps a binding on their notes (70, 40): it follows to LATCH and FLIP,
   on load and when the board is patched. */
void SurfaceSim_Test::aBindingOnTheOldP1mShiftAndTrackNotesMovesToLatchAndFlip()
{
    const quint32 u = plugP1m(m_doc, m_stub, 3);
    QVERIFY(u != UINT_MAX);
    Scene *s = new Scene(m_doc);
    m_doc->addFunction(s);
    const QByteArray xml = QString("<ControlMap><Trigger Universe=\"%1\" Channel=\"198\" Target=\"Function\" ID=\"%2\"/>"
                                   "<Trigger Universe=\"%1\" Channel=\"168\" Target=\"Function\" ID=\"%2\"/></ControlMap>")
                               .arg(u).arg(s->id()).toUtf8();
    QXmlStreamReader r(xml);
    QVERIFY(r.readNextStartElement());
    ControlMap *cm = m_doc->controlMap();
    QVERIFY(cm->loadXML(r));
    QVERIFY(cm->bindingsOn(u, 198).isEmpty() && cm->bindingsOn(u, 168).isEmpty());
    QCOMPARE(cm->bindingsOn(u, 206).size() + cm->bindingsOn(u, 178).size(), 1);   // one thing, one control
    // Another board's channel 198 is not touched.
    cm->setBinding({ u + 7, 198, ControlMap::function(s->id()), ControlMap::Toggle });
    QCOMPARE(cm->bindingsOn(u + 7, 198).size(), 1);
}

void SurfaceSim_Test::theP1mTimelineInOperateTakesShift()
{
    const quint32 u = plugP1m(m_doc, m_stub, 3);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice p1m(m_doc, m_stub, kP1mPorts.first(), u, QStringLiteral("iCON P1-M"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    QSignalSpy said(bt, &BoardTransport::said);
    FakeTimeline tl;
    tl.show = FakeTimeline::make(m_doc, 2);
    bt->setTimeline(tl.handler());
    const auto letGo = qScopeGuard([bt]() { bt->clearTimeline(); });   // never a dead Timeline left behind
    QVERIFY(bt->setMode(u, BoardTransport::Timeline));
    m_doc->setMode(Doc::Operate);
    tl.playing = true;
    // Running: PLAY, REW and FF alone are refused, said.
    for (const char *key : { "Play", "Rewind", "Fast Forward" })
        QVERIFY(p1m.tap(QString::fromLatin1(key)));
    settle();
    QCOMPARE(tl.stops, 0);
    QCOMPARE(tl.plays, 0);
    QVERIFY(tl.jumps.isEmpty());
    QVERIFY(tl.playing);
    QVERIFY2(lastSaid(said).contains(QStringLiteral("hold LATCH")), qPrintable(lastSaid(said)));
    // With Shift: FF goes to the next marker.
    QVERIFY(p1m.chord({ QStringLiteral("Latch"), QStringLiteral("Fast Forward") }));
    QCOMPARE(tl.jumps, QList<int>({ 1 }));
    // STOP alone PAUSES it (the look holds; never stopped, never the emergency stop).
    QVERIFY(p1m.tap(QStringLiteral("Stop")));
    settle();
    QCOMPARE(tl.pauses, 1);
    QCOMPARE(tl.plays, 0);
    QCOMPARE(tl.stops, 0);
    QVERIFY(!tl.playing && tl.paused);
    QVERIFY2(lastSaid(said).contains(QStringLiteral("paused")), qPrintable(lastSaid(said)));
    QVERIFY(!m_doc->outputRuleKeeper()->emergencyStopped());
    // Paused: REW is one press; STOP again does nothing more, said.
    QVERIFY(p1m.tap(QStringLiteral("Rewind")));
    QCOMPARE(tl.jumps, QList<int>({ 1, -1 }));
    QVERIFY(p1m.tap(QStringLiteral("Stop")));
    settle();
    QCOMPARE(tl.pauses, 1);
    QCOMPARE(tl.stops, 0);
    QVERIFY2(lastSaid(said).contains(QStringLiteral("is paused")), qPrintable(lastSaid(said)));
    // PLAY alone resumes a paused Timeline.
    QVERIFY(p1m.tap(QStringLiteral("Play")));
    settle();
    QCOMPARE(tl.plays, 1);
    QVERIFY(tl.playing && !tl.paused);
    // Stopped (at the start, or after a locate): PLAY alone starts nothing, said; Shift + PLAY starts it.
    tl.playing = false;
    tl.paused = false;
    QVERIFY(p1m.tap(QStringLiteral("Play")));
    settle();
    QCOMPARE(tl.plays, 1);
    QVERIFY(!tl.playing);
    QVERIFY2(lastSaid(said).contains(QStringLiteral("hold LATCH and press PLAY")), qPrintable(lastSaid(said)));
    QVERIFY(p1m.chord({ QStringLiteral("Latch"), QStringLiteral("Play") }));
    QCOMPARE(tl.plays, 2);
    QVERIFY(tl.playing);
    // Design: one press, running or not; STOP stops.
    m_doc->setMode(Doc::Design);
    tl.playing = true;
    QVERIFY(p1m.tap(QStringLiteral("Stop")));
    QCOMPARE(tl.stops, 1);
    bt->clearTimeline();
}

/* Safety review F3: the Timeline mode ends with its Timeline -- another
   show opened there, a new show (the map's reset) -- and the board's GO is
   the Run tab's again. */
void SurfaceSim_Test::theP1mTimelineModeEndsWithItsTimeline()
{
    const quint32 u = plugP1m(m_doc, m_stub, 3);
    QVERIFY(u != UINT_MAX);
    BoardTransport *bt = m_doc->controlMap()->transport();
    QSignalSpy said(bt, &BoardTransport::said);
    FakeTimeline a, b;
    a.show = FakeTimeline::make(m_doc, 2);
    b.show = FakeTimeline::make(m_doc, 2);
    bt->setTimeline(a.handler());
    const auto letGo = qScopeGuard([bt]() { bt->clearTimeline(); });   // never a dead Timeline left behind
    QVERIFY(bt->setMode(u, BoardTransport::Timeline));
    QVERIFY(bt->owns(u, 128 + 94));
    // Another show in the Timeline: not the one it was switched into.
    bt->setTimeline(b.handler());
    QCOMPARE(bt->mode(u), BoardTransport::Cues);
    QVERIFY(!bt->owns(u, 128 + 94));
    QCOMPARE(bt->chipText(u), QStringLiteral("P1-M: Cues · no group masters"));
    // Back in it, then a new show: Cues, said, and nothing of it kept.
    bt->setTimeline(a.handler());
    QVERIFY(bt->setMode(u, BoardTransport::Timeline));
    m_doc->controlMap()->reset();
    QCOMPARE(bt->mode(u), BoardTransport::Cues);
    QVERIFY(lastSaid(said).contains(QStringLiteral("new show")));
    bt->clearTimeline();
}

/* Safety review F4: a touch that never lets go (a stuck sensor, a lost
   touch-off) stops holding the motor after a while with no move; a
   touch-off reaches the map whoever owns the sensor now. */
void SurfaceSim_Test::aStuckTouchLetsTheMotorGo()
{
    const quint32 u = plugP1m(m_doc, m_stub, 3);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice p1m(m_doc, m_stub, kP1mPorts.first(), u, QStringLiteral("iCON P1-M"));
    ControlMap *cm = m_doc->controlMap();
    // Fader 1 a group master (a person gives it: never by itself since 2026-12-07).
    QVERIFY(cm->transport()->assignStripGroup(u, 0, sortedGroups(m_doc).first()));
    cm->setTouchExpiryMs(150);
    p1m.takeOutput();
    QVERIFY(p1m.noteOn(1, 104, 127));
    QVERIFY(cm->isFaderTouched(u, kP1mFader1));
    QTRY_VERIFY_WITH_TIMEOUT(!cm->isFaderTouched(u, kP1mFader1), 2000);
    QVERIFY2(!sentTo(p1m, kP1mFader1).isEmpty(), "the motor was not sent its level when the touch ran out");
    // A touch-off after the board went into the Timeline still lets go.
    BoardTransport *bt = cm->transport();
    FakeTimeline tl;
    tl.show = FakeTimeline::make(m_doc, 2);
    bt->setTimeline(tl.handler());
    const auto letGo = qScopeGuard([bt]() { bt->clearTimeline(); });   // never a dead Timeline left behind
    cm->setTouchExpiryMs(60000);
    QVERIFY(p1m.noteOn(1, 104, 127));
    QVERIFY(bt->setMode(u, BoardTransport::Timeline));
    QVERIFY(p1m.noteOn(1, 104, 0));
    QVERIFY(!cm->isFaderTouched(u, kP1mFader1));
    bt->clearTimeline();
}

namespace
{
const QString kXTouchPort = QStringLiteral("X-TOUCH");
// The X-Touch's MC notes (QLC+ channel 128 + note).
const int kXtMidi = 62, kXtInputs = 63, kXtShift = 70, kXtPlay = 94, kXtStop = 93, kXtFf = 92;
const int kXtCycle = 86, kXtMarker = 84, kXtNudge = 85, kXtClick = 89, kXtSmpte = 53;

quint32 plugXTouch(Doc *doc, IOPluginStub *stub)
{
    loadAllProfiles(doc);
    runList(doc);
    doc->controlMap()->setDumpWindowMs(0);
    SurfaceAutoPatch *ap = doc->surfaceSetup()->autoPatch();
    SurfaceAutoPatch::setDeclined(kXTouchPort, false);
    ap->setDelay(0);
    ap->setEnabled(true, false);
    stub->m_linesAreHardware = true;
    stub->m_networkDmx = false;
    stub->m_hasFeedback = true;
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    stub->m_lineNames = QStringList() << kXTouchPort;
    emit stub->configurationChanged();
    if (!patched.wait(2000) && patched.isEmpty())
        return UINT_MAX;
    settle();
    return patched.first().at(0).toUInt();
}

bool xtKey(SimMidiDevice &xt, int note)
{
    return xt.noteOn(1, note, 127) && xt.noteOn(1, note, 0);
}
}

/* His rule (2026-12-11): "for any control that can be used the button must
   be lit (dim if possible)". Every X-Touch transport key, in the Timeline
   and in Cues, in Design and Operate, stopped, playing and paused, at the
   start, between markers and at the end: lit exactly when a press would act
   (with SHIFT where the board asks for it), dark when it would do nothing.
   Bench R1.5: REW worked dark; on 6432 FF was dark with somewhere to go. */
void SurfaceSim_Test::everyXTouchTransportKeyIsLitExactlyWhenItWouldAct()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    Show *show = new Show(m_doc);
    QVERIFY(m_doc->addFunction(show));
    show->setConfiguredDuration(60000);
    struct State
    {
        quint32 pos = 0;
        bool playing = false, paused = false, cycle = false;
        int plays = 0, stops = 0, marks = 0;
        bool operator==(const State &o) const
        {
            return pos == o.pos && playing == o.playing && paused == o.paused && cycle == o.cycle
                   && plays == o.plays && stops == o.stops && marks == o.marks;
        }
    } tl;
    BoardTransport::TimelineHandler h;
    h.show = [show]() { return show; };
    h.isPlaying = [&tl]() { return tl.playing; };
    h.isPaused = [&tl]() { return tl.paused; };
    h.playPause = [&tl]() { ++tl.plays; tl.paused = tl.playing; tl.playing = !tl.playing; };
    h.stop = [&tl]() { ++tl.stops; tl.playing = false; tl.paused = false; };
    h.position = [&tl]() { return tl.pos; };
    h.seek = [&tl](quint32 ms) { tl.pos = ms; };
    h.addMarker = [&tl]() { ++tl.marks; };
    h.cycleOn = [&tl]() { return tl.cycle; };
    h.toggleCycle = [&tl]() { tl.cycle = !tl.cycle; };
    // As the Shows tab (ShowManager::jumpToMarker()): markers, then the start or the end.
    h.jumpMarker = [&tl, show](int dir) {
        quint32 to = 0;
        bool found = dir < 0;
        for (const quint32 t : show->markers().keys())
        {
            if (dir < 0 && t + 500 < tl.pos)
                to = t;
            if (dir > 0 && t > tl.pos + 100 && !found)
            {
                to = t;
                found = true;
            }
        }
        if (dir > 0 && !found && show->totalDuration() > tl.pos)
        {
            to = show->totalDuration();
            found = true;
        }
        if (found)
            tl.pos = to;
    };
    h.scrub = [](int) {};
    h.zoom = [](int) {};
    h.selectTrack = [](Track *) {};
    h.selectedTrack = []() { return static_cast<Track *>(nullptr); };
    bt->setTimeline(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearTimeline(); });
    show->setMarker(5000, 6000, QStringLiteral("Verse"));
    show->setMarker(20000, 21000, QStringLiteral("Chorus"));

    struct Key { const char *name; int note; const char *key; };
    const QList<Key> keys = { { "REW", 91, "rewind" }, { "FF", 92, "ff" }, { "PLAY", 94, "play" },
                              { "RECORD", 95, "record" }, { "MARKER", 84, "marker" }, { "CYCLE", 86, "cycle" },
                              { "NUDGE", 85, "nudge" }, { "CLICK", 89, "click" }, { "SCRUB", 101, "scrub" } };
    struct Toggles
    {
        bool nudge, click, scrub;
        bool operator==(const Toggles &o) const { return nudge == o.nudge && click == o.click && scrub == o.scrub; }
    };
    auto toggles = [bt, u]() { return Toggles{ bt->nudgeOn(u), bt->clickOn(u), bt->fineJog(u) }; };
    // One press (with SHIFT held where the board asks for it): did anything happen?
    auto pressActs = [&](int note) {
        const State before = tl;
        const Toggles tb = toggles();
        const BoardTransport::Mode mb = bt->mode(u);
        QSignalSpy said(bt, &BoardTransport::said);
        xtKey(xt, note);
        settle();
        bool acted = !(tl == before) || !(toggles() == tb) || bt->mode(u) != mb;
        bool askedShift = false;
        for (const QList<QVariant> &l : said)
            askedShift = askedShift || l.first().toString().contains(QStringLiteral("hold SHIFT"));
        if (!acted && askedShift)
        {
            xt.noteOn(1, kXtShift, 127);
            xtKey(xt, note);
            xt.noteOn(1, kXtShift, 0);
            settle();
            acted = !(tl == before) || !(toggles() == tb);
        }
        return acted;
    };
    // Put a toggle back as it was (NUDGE, CLICK, SCRUB, CYCLE are pressed again).
    auto restore = [&](const State &s, const Toggles &t) {
        if (bt->nudgeOn(u) != t.nudge)
            xtKey(xt, 85);
        if (bt->clickOn(u) != t.click)
            xtKey(xt, 89);
        if (bt->fineJog(u) != t.scrub)
            xtKey(xt, 101);
        tl = s;
        bt->refreshAll();
        settle();
    };
    struct Case { const char *what; bool timeline; Doc::Mode mode; quint32 pos; bool playing, paused, nudge; };
    const QList<Case> cases = {
        { "TL Design, at the start", true, Doc::Design, 0, false, false, false },
        { "TL Design, between markers", true, Doc::Design, 7000, false, false, false },
        { "TL Design, at the end", true, Doc::Design, 60000, false, false, false },
        { "TL Design, playing", true, Doc::Design, 7000, true, false, false },
        { "TL Design, NUDGE on, at the start", true, Doc::Design, 0, false, false, true },
        { "TL Operate, stopped at the start", true, Doc::Operate, 0, false, false, false },
        { "TL Operate, playing", true, Doc::Operate, 7000, true, false, false },
        { "TL Operate, paused", true, Doc::Operate, 7000, false, true, false },
        { "CU Design", false, Doc::Design, 7000, false, false, false },
        { "CU Operate", false, Doc::Operate, 7000, false, false, false },
    };
    QString why;
    for (const Case &c : cases)
    {
        m_doc->setMode(Doc::Design);
        QVERIFY(bt->setMode(u, c.timeline ? BoardTransport::Timeline : BoardTransport::Cues, &why));
        if (bt->nudgeOn(u) != c.nudge)
            xtKey(xt, 85);
        m_doc->setMode(c.mode);
        State s;
        s.pos = c.pos;
        s.playing = c.playing;
        s.paused = c.paused;
        for (const Key &k : keys)
        {
            /* In Cues PLAY and REW are this computer's GO and Back, and a key with
               a job (RECORD: Record into Cue) is the job's: their lamps are the
               desk's and the map's. Every other transport key is dark there. */
            if (!c.timeline && !bt->owns(u, quint32(128 + k.note)))
                continue;
            restore(s, Toggles{ c.nudge, false, false });
            const int lamp = xt.lamp(quint32(128 + k.note));
            const bool acts = pressActs(k.note);
            QVERIFY2((lamp > 0) == acts,
                     qPrintable(QStringLiteral("%1: %2 is %3 but a press %4")
                                    .arg(QLatin1String(c.what), QLatin1String(k.name),
                                         lamp > 0 ? QStringLiteral("lit") : QStringLiteral("dark"),
                                         acts ? QStringLiteral("acts") : QStringLiteral("does nothing"))));
        }
        restore(s, Toggles{ false, false, false });
    }
    m_doc->setMode(Doc::Design);
    QVERIFY(bt->setMode(u, BoardTransport::Cues, &why));
}

/* Bench R1.10, the lead's (c): a Mackie Control board may wait for its host
   to answer a connection query after its cable is put back. On patching and
   on coming back the X-Touch is asked "are you there?" (device query); its
   host connection query is answered (serial number back, the challenge's
   response); its confirmation has its lights sent again; and the Board Log
   says each step, and that it now listens for 10 s. */
void SurfaceSim_Test::theXTouchIsAskedAndAnsweredInMackieControl()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    InputOutputMap *iom = m_doc->inputOutputMap();
    const QByteArray query = QByteArray::fromHex("F00000661400F7");
    auto sent = [this](const QByteArray &prefix) {
        QList<QByteArray> out;
        for (const auto &p : std::as_const(m_stub->m_showControlSent))
            if (p.second.startsWith(prefix))
                out << p.second;
        return out;
    };
    QVERIFY2(!sent(query).isEmpty(), "the X-Touch was never asked whether it is there when patched");
    m_stub->m_showControlSent.clear();
    // Its cable put back: asked again at once.
    emit iom->inputDeviceConnected(u, QStringLiteral("I/O Plugin Stub"), kXTouchPort);
    settle();
    QCOMPARE(sent(query).size(), 1);
    // It asks to connect: serial number and challenge, answered.
    const QByteArray serial = QByteArray::fromHex("01020304050607");
    const QByteArray challenge = QByteArray::fromHex("11223344");
    emit iom->inputSysExReceived(u, QByteArray::fromHex("F000006614") + QByteArray(1, char(0x01)) + serial + challenge
                                        + QByteArray(1, char(0xF7)));
    settle();
    const QList<QByteArray> replies = sent(QByteArray::fromHex("F00000661402"));
    QCOMPARE(replies.size(), 1);
    const QByteArray response = BoardTransport::mcuChallengeResponse(challenge);
    QCOMPARE(response.size(), 4);
    /* The Logic Control manual's formula, worked by hand for the bench
       X-Touch's own challenge ("C8BA", 43 38 42 41): 34 00 42 56. */
    QCOMPARE(BoardTransport::mcuChallengeResponse(QByteArray::fromHex("43384241")), QByteArray::fromHex("34004256"));
    for (const char c : response)
        QVERIFY(uchar(c) < 0x80);       // data bytes
    QCOMPARE(replies.first(), QByteArray::fromHex("F00000661402") + serial + response + QByteArray(1, char(0xF7)));
    // Confirmed: its lights again (the scribble strips among them).
    m_stub->m_showControlSent.clear();
    emit iom->inputSysExReceived(u, QByteArray::fromHex("F00000661403") + serial + QByteArray(1, char(0xF7)));
    settle();
    QVERIFY2(!sent(QByteArray::fromHex("F0000066141200")).isEmpty(), "the board's lights were not sent on its confirmation");
    const QString log = m_doc->surfaceSetup()->boardLog()->text(u);
    for (const char *line : { "device query", "Listening for 10 s", "asks the host to connect: answered",
                              "host connection reply", "confirmed the connection" })
        QVERIFY2(log.contains(QLatin1String(line)), qPrintable(QStringLiteral("no \"%1\" in:\n%2").arg(QLatin1String(line), log.right(1500))));
    // Said over and over: once now, once more at the end of that second.
    QSignalSpy confirmed(m_doc->controlMap()->transport(), &BoardTransport::boardConfirmed);
    for (int i = 0; i < 200; ++i)
        emit iom->inputSysExReceived(u, QByteArray::fromHex("F00000661403") + serial + QByteArray(1, char(0xF7)));
    settle();
    QCOMPARE(confirmed.count(), 0);
    QTRY_COMPARE_WITH_TIMEOUT(confirmed.count(), 1, 3000);
    QTest::qWait(BoardTransport::kConfirmMs + 200);
    QCOMPARE(confirmed.count(), 1);
    // Another board's SysEx is not this protocol's: nothing answered.
    m_stub->m_showControlSent.clear();
    emit iom->inputSysExReceived(u, QByteArray::fromHex("F0002032410001F7"));
    settle();
    QVERIFY(sent(QByteArray::fromHex("F000006614")).isEmpty());
}

namespace
{
/** What the X-Touch sends every program listening when any of them asks for it. */
QByteArray connectionQuery()
{
    return QByteArray::fromHex("F00000661401" "01020304050607" "11223344" "F7");
}
}

void SurfaceSim_Test::anotherAppTakingTheXTouchIsSeenAndUndone()
{
    SurfaceSetup *ss = m_doc->surfaceSetup();
    QStringList processes{ QStringLiteral("Finder") };
    ss->setProcessLister([&processes]() { return processes; });
    ss->setGiveBackMs(0);
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    InputOutputMap *iom = m_doc->inputOutputMap();
    BoardTransport *bt = m_doc->controlMap()->transport();
    const auto restore = qScopeGuard([ss, bt]() {
        ss->setProcessLister(nullptr);
        ss->setGiveBackMs(1000);
        bt->setAskedMs(10000);
    });
    QSignalSpy taken(ss, &SurfaceSetup::boardTaken);
    QSignalSpy back(ss, &SurfaceSetup::boardGivenBack);

    // Logic runs, and the board answers this app's own query: "may", not "is".
    processes << QStringLiteral("Logic Pro");
    ss->checkDaws();
    bt->hello(u);
    QVERIFY(bt->askedLately(u));
    emit iom->inputSysExReceived(u, connectionQuery());
    settle();
    QCOMPARE(taken.size(), 0);
    QVERIFY(!ss->isBoardTaken(u));
    QVERIFY2(ss->dawWarning(u).contains(QStringLiteral("is running and may also drive")), qPrintable(ss->dawWarning(u)));
    QCOMPARE(ss->dawNames(u), QStringList{ QStringLiteral("Logic Pro") });

    // Not asked for by this app: Logic connected. Said once.
    bt->setAskedMs(0);
    emit iom->inputSysExReceived(u, connectionQuery());
    emit iom->inputSysExReceived(u, connectionQuery());
    settle();
    QCOMPARE(taken.size(), 1);
    QCOMPARE(taken.first().at(0).toUInt(), u);
    QCOMPARE(taken.first().at(2).toBool(), true);
    QVERIFY(ss->isBoardTaken(u));
    QVERIFY2(ss->dawWarning(u).contains(QStringLiteral("Logic Pro is using this board too")), qPrintable(ss->dawWarning(u)));
    QCOMPARE(taken.first().at(1).toString(), ss->dawWarning(u));

    // A process list that could not be read is not Logic quitting.
    const QStringList was = processes;
    processes.clear();
    ss->checkDaws();
    settle();
    QVERIFY(ss->isBoardTaken(u));
    QCOMPARE(back.size(), 0);
    processes = was;

    // Logic quits: names, lamps and faders again though none changed here, and it is said.
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    m_stub->m_showControlSent.clear();
    QSignalSpy feedback(iom, &InputOutputMap::feedbackSent);
    processes.removeLast();
    ss->checkDaws();
    QTRY_COMPARE_WITH_TIMEOUT(back.size(), 1, 2000);
    settle();
    QVERIFY(back.first().at(1).toString().contains(QStringLiteral("Logic Pro quit")));
    QVERIFY(ss->dawWarning(u).isEmpty());
    QVERIFY(ss->dawNames(u).isEmpty());
    QVERIFY(!ss->isBoardTaken(u));
    bool names = false;
    for (const auto &p : std::as_const(m_stub->m_showControlSent))
        names = names || p.second.startsWith(QByteArray::fromHex("F0000066141200"));
    QVERIFY2(names, "the scribble strips were not sent again");
    QSet<quint32> channels;
    for (const QList<QVariant> &f : std::as_const(feedback))
        if (f.at(0).toUInt() == u)
            channels << f.at(1).toUInt();
    QVERIFY2(channels.contains(128 + kXtMidi) && channels.contains(128 + kXtInputs), "the lamps were not sent again");
    const SurfaceLayout l = SurfaceLayout::forProfile(QStringLiteral("Behringer X-Touch"));
    QVERIFY2(channels.contains(l.strips().faders.first()), "the motor faders were not sent again");
    QVERIFY(ss->boardLog()->text(u).contains(QStringLiteral("Sent to the board again (Logic Pro quit)")));

    // Logic open but never on the board: sent again as it quits, nothing said.
    processes << QStringLiteral("Logic Pro");
    ss->checkDaws();
    processes.removeLast();
    ss->checkDaws();
    settle();
    QCOMPARE(back.size(), 1);
}

void SurfaceSim_Test::anUnknownAppOnTheXTouchIsSaidOnce()
{
    SurfaceSetup *ss = m_doc->surfaceSetup();
    ss->setProcessLister([]() { return QStringList{ QStringLiteral("Finder") }; });
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    InputOutputMap *iom = m_doc->inputOutputMap();
    BoardTransport *bt = m_doc->controlMap()->transport();
    const auto restore = qScopeGuard([ss, bt]() {
        ss->setProcessLister(nullptr);
        bt->setAskedMs(10000);
    });
    QSignalSpy taken(ss, &SurfaceSetup::boardTaken);
    // Just patched, so just asked: its answer is to this app.
    emit iom->inputSysExReceived(u, connectionQuery());
    QCOMPARE(taken.size(), 0);
    bt->setAskedMs(0);
    emit iom->inputSysExReceived(u, connectionQuery());
    emit iom->inputSysExReceived(u, connectionQuery());
    QCOMPARE(taken.size(), 1);
    QCOMPARE(taken.first().at(2).toBool(), false);
    QVERIFY(taken.first().at(1).toString().contains(QStringLiteral("another app connected to this board")));
    // Nothing standing: when it lets go can't be seen.
    QVERIFY(ss->dawWarning(u).isEmpty());
}

void SurfaceSim_Test::theXTouchsModeKeysPickTheRunModeAndLightIt()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    QSignalSpy said(bt, &BoardTransport::said);
    FakeTimeline tl;
    tl.show = FakeTimeline::make(m_doc, 3);
    bt->setTimeline(tl.handler());
    const auto letGo = qScopeGuard([bt]() { bt->clearTimeline(); });
    const quint32 midiKey = 128 + kXtMidi, inputsKey = 128 + kXtInputs;
    QVERIFY(bt->owns(u, midiKey) && bt->owns(u, inputsKey));
    // Cues: MIDI engaged (the board's blink, 1), INPUTS live (on: a press switches), "CU" on the assignment display (CC 75 the left letter).
    bt->resend(u);
    QCOMPARE(xt.lamp(midiKey), 1);
    QCOMPARE(xt.lamp(inputsKey), 127);
    QCOMPARE(xt.lamp(75u), int(BoardTransport::mcuSegment(QLatin1Char('C'))));
    QCOMPARE(xt.lamp(74u), int(BoardTransport::mcuSegment(QLatin1Char('U'))));
    // INPUTS: the Timeline, one press in Design.
    QVERIFY(xtKey(xt, kXtInputs));
    QCOMPARE(bt->mode(u), BoardTransport::Timeline);
    QCOMPARE(bt->chipText(u), QStringLiteral("X-Touch: Timeline · 1-8"));
    QCOMPARE(xt.lamp(inputsKey), 1);
    QCOMPARE(xt.lamp(midiKey), 127);
    QCOMPARE(xt.lamp(75u), int(BoardTransport::mcuSegment(QLatin1Char('T'))));
    QCOMPARE(xt.lamp(74u), int(BoardTransport::mcuSegment(QLatin1Char('L'))));
    // INPUTS again: stays, said.
    QVERIFY(xtKey(xt, kXtInputs));
    QCOMPARE(bt->mode(u), BoardTransport::Timeline);
    // MIDI: Cues.
    QVERIFY(xtKey(xt, kXtMidi));
    QCOMPARE(bt->mode(u), BoardTransport::Cues);
    QCOMPARE(xt.lamp(midiKey), 1);
    QCOMPARE(xt.lamp(inputsKey), 127);
    // Operate: INPUTS alone does not switch; SHIFT + INPUTS does.
    m_doc->setMode(Doc::Operate);
    QVERIFY(xtKey(xt, kXtInputs));
    QCOMPARE(bt->mode(u), BoardTransport::Cues);
    QVERIFY2(lastSaid(said).contains(QStringLiteral("hold SHIFT and press INPUTS")), qPrintable(lastSaid(said)));
    QVERIFY(xt.noteOn(1, kXtShift, 127));
    QVERIFY(xtKey(xt, kXtInputs));
    QVERIFY(xt.noteOn(1, kXtShift, 0));
    QCOMPARE(bt->mode(u), BoardTransport::Timeline);
    QVERIFY(xt.noteOn(1, kXtShift, 127));
    QVERIFY(xtKey(xt, kXtMidi));
    QVERIFY(xt.noteOn(1, kXtShift, 0));
    QCOMPARE(bt->mode(u), BoardTransport::Cues);
    m_doc->setMode(Doc::Design);
    // No Timeline open: INPUTS refused, said, MIDI still the lit one.
    bt->clearTimeline();
    QVERIFY(xtKey(xt, kXtInputs));
    QCOMPARE(bt->mode(u), BoardTransport::Cues);
    QVERIFY2(lastSaid(said).contains(QStringLiteral("no Timeline")), qPrintable(lastSaid(said)));
    QCOMPARE(xt.lamp(midiKey), 1);
    QCOMPARE(xt.lamp(inputsKey), 0)    /* no Timeline: a press does nothing */;
}

/* The owner, 2026-12-23 (build 7080): MARKER, NUDGE and CYCLE lit outside
   the Timeline, the map saying they were free: the board keeps a light as
   the last program set it (Logic drove it that day), and the app only
   darkened lights it had lit itself. Now every lamp nobody here lights is
   sent dark when the board comes and on a change of its mode; a key with
   the show's job keeps its light. And a hazard's key is never the board's,
   even where a mode would have it (CYCLE in the Timeline). */
void SurfaceSim_Test::lightsNobodyHereUsesAreSentDark()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    DeskRecord *desk = m_doc->deskRecord();
    FakeTimeline tl;
    tl.show = FakeTimeline::make(m_doc, 3);
    bt->setTimeline(tl.handler());
    const auto letGo = qScopeGuard([bt]() { bt->clearTimeline(); });
    const quint32 marker = 128 + kXtMarker, nudge = 128 + kXtNudge, cycle = 128 + kXtCycle;
    const quint32 drop = 215, replace = 216, latch = 206, click = 128 + kXtClick;
    QCOMPARE(bt->mode(u), BoardTransport::Cues);
    bt->resend(u);
    settle();
    // Cues: none of them is anybody's here; each sent dark (another program's light goes).
    for (quint32 ch : { marker, nudge, cycle, click, drop, replace, latch })
        QVERIFY2(xt.lamp(ch) == 0, qPrintable(QStringLiteral("channel %1 sent %2").arg(ch).arg(xt.lamp(ch))));
    // Timeline lights its own; back in Cues they are dark again.
    QVERIFY(xtKey(xt, kXtInputs));
    QCOMPARE(bt->mode(u), BoardTransport::Timeline);
    settle();
    QVERIFY(xt.lamp(nudge) > 0);
    QVERIFY(xtKey(xt, kXtMidi));
    QCOMPARE(bt->mode(u), BoardTransport::Cues);
    QTest::qWait(300);      // the mode key's own pass after its release
    settle();
    for (quint32 ch : { marker, nudge, cycle, click })
        QCOMPARE(xt.lamp(ch), 0);

    // A hazard learned on CYCLE: never the Timeline's, a press arms.
    QVERIFY(desk->learn(DeskRecord::HazardArm));
    QVERIFY(xtKey(xt, kXtCycle));
    QVERIFY(desk->isLive(DeskRecord::HazardArm));
    QCOMPARE(desk->binding(DeskRecord::HazardArm).channel, cycle);
    QVERIFY(xtKey(xt, kXtInputs));
    QCOMPARE(bt->mode(u), BoardTransport::Timeline);
    QVERIFY(!bt->owns(u, cycle));
    const bool cycleWas = bt->timelineCycleOn();
    QVERIFY(xtKey(xt, kXtCycle));
    QCOMPARE(bt->timelineCycleOn(), cycleWas);
    QVERIFY(xtKey(xt, kXtMidi));
}

/* The owner, 2026-12-22: "identify good keys for hazard management on the
   board". READ, TRIM and GROUP (the automation row) have no job in any of the
   board's modes, and each is learned as a hazard key and works in all of them. */
void SurfaceSim_Test::theXTouchsAutomationRowTakesTheHazardKeys()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    DeskRecord *desk = m_doc->deskRecord();
    OutputRuleKeeper *keeper = m_doc->outputRuleKeeper();
    FakeTimeline tl;
    tl.show = FakeTimeline::make(m_doc, 3);
    bt->setTimeline(tl.handler());
    const auto letGo = qScopeGuard([bt]() { bt->clearTimeline(); });
    Fixture *jet = new Fixture(m_doc);
    jet->setName(QStringLiteral("CO2 jet"));
    jet->setChannels(1);
    jet->setAddress(400);
    jet->setBehaviourSetting(Fixture::HazardBurstBehaviour);
    QVERIFY(m_doc->addFixture(jet));

    const QList<BoardTransport::Mode> modes = { BoardTransport::Cues, BoardTransport::Timeline, BoardTransport::ShowTree,
                                                BoardTransport::Build, BoardTransport::Speed };
    // READ, WRITE, TRIM, TOUCH, LATCH, GROUP: no job, no lamp, in any mode.
    for (BoardTransport::Mode m : modes)
    {
        QVERIFY2(bt->mode(u) == m || bt->setMode(u, m), qPrintable(QString::number(m)));
        bt->resend(u);
        for (int note = 74; note <= 79; ++note)
        {
            const quint32 ch = quint32(128 + note);
            const QByteArray where = QStringLiteral("mode %1, channel %2").arg(m).arg(ch).toUtf8();
            QVERIFY2(!bt->owns(u, ch), where.constData());
            QVERIFY2(xt.lamp(ch) <= 0, where.constData());
            QVERIFY2(!desk->isDeskControl(u, ch), where.constData());
            QVERIFY2(m_doc->controlMap()->bindingsOn(u, ch).isEmpty(), where.constData());
        }
    }
    QVERIFY(bt->setMode(u, BoardTransport::Cues));

    // Learned: Arm and Kill by a press, the Hold by a press held.
    QVERIFY(desk->learn(DeskRecord::HazardArm));
    QVERIFY(xtKey(xt, 74));
    QVERIFY(desk->isLive(DeskRecord::HazardArm));
    QVERIFY(desk->learn(DeskRecord::HazardKill));
    QVERIFY(xtKey(xt, 79));
    QVERIFY(desk->isLive(DeskRecord::HazardKill));
    QVERIFY(desk->learn(DeskRecord::HazardHold));
    QVERIFY(xt.noteOn(1, 76, 127));
    QTest::qWait(1300);
    QVERIFY(xt.noteOn(1, 76, 0));
    QVERIFY(desk->isLive(DeskRecord::HazardHold));
    QCOMPARE(desk->binding(DeskRecord::HazardArm).channel, 202u);
    QCOMPARE(desk->binding(DeskRecord::HazardHold).channel, 204u);
    QCOMPARE(desk->binding(DeskRecord::HazardKill).channel, 207u);

    // They work whatever the board shows, in Design and in Operate.
    QSignalSpy fired(desk, &DeskRecord::fired);
    for (Doc::Mode run : { Doc::Design, Doc::Operate })
    {
        m_doc->setMode(run);
        for (BoardTransport::Mode m : modes)
        {
            const QByteArray where = QStringLiteral("mode %1, run %2").arg(m).arg(int(run)).toUtf8();
            QVERIFY2(bt->mode(u) == m || bt->setMode(u, m), where.constData());
            QVERIFY(xt.noteOn(1, 76, 127));
            QVERIFY2(keeper->hazardHeld(), where.constData());
            QVERIFY(xt.noteOn(1, 76, 0));
            QVERIFY2(!keeper->hazardHeld(), where.constData());
            fired.clear();
            QVERIFY(xtKey(xt, 74));
            QVERIFY(xtKey(xt, 79));
            QCOMPARE(fired.count(), 2);
            QCOMPARE(fired.at(0).at(0).toString(), QStringLiteral("Hazards armed"));
            QCOMPARE(fired.at(1).at(0).toString(), QStringLiteral("Hazards killed"));
        }
    }
    m_doc->setMode(Doc::Design);
}

/* The lamp rule (2026-12-11: "indicator lights must be lit (dim if
   possible) on any functional button"), on every drawn board: a key with
   no job is dark, one a press would fire is live (the board's dim, or on),
   one whose job runs is engaged (bright, or the board's blink); a Design-
   only refusal follows the mode; and on every lamp key of the board a lit
   lamp and a press that acts are the same thing. */
void SurfaceSim_Test::everyBoardsKeysFollowTheLampRule_data()
{
    QTest::addColumn<QString>("file");
    QTest::newRow("FaderPort 2") << QStringLiteral("PreSonus-FaderPort-2.qxi");
    QTest::newRow("LPD8") << QStringLiteral("Akai-LPD8.qxi");
    QTest::newRow("LPD8 mk2") << QStringLiteral("Akai-LPD8-mk2.qxi");
    QTest::newRow("P1-M") << QStringLiteral("iCON-P1-M.qxi");
    QTest::newRow("X-Touch") << QStringLiteral("Behringer-X-Touch.qxi");
    QTest::newRow("APC40 mkII") << QStringLiteral("Akai-APC40-mkII.qxi");
    QTest::newRow("APC64") << QStringLiteral("Akai-APC64.qxi");
    QTest::newRow("APC mini mk2") << QStringLiteral("Akai-APCMini-mk2.qxi");
    QTest::newRow("MaizeDMX") << QStringLiteral("MaizeDMX-Playback-Controller.qxi");
}

void SurfaceSim_Test::everyBoardsKeysFollowTheLampRule()
{
    QFETCH(QString, file);
    QLCInputProfile *p = mapProfile(m_doc, profileDir() + file);
    QVERIFY(p != nullptr);
    const SurfaceLayout layout = SurfaceLayout::forProfile(p->name());
    QVERIFY(layout.isValid());
    QVERIFY2(layout.hasLampLevels(), "a drawn board says how its lamps show the rule (lampLevels)");
    SimMidiDevice dev(m_doc, m_stub, p->name(), 0, p->name());
    QVERIFY2(dev.plug(), qPrintable(dev.lastError()));
    deskClear(m_doc);
    runList(m_doc);         // the Run tab's list: another list's cue is armed in Design only when selected
    ControlMap *cm = m_doc->controlMap();
    cm->setDumpWindowMs(0);
    settle();
    InputOutputMap *iom = m_doc->inputOutputMap();
    // The keys the Control Map lights here: a lamp, and nobody else's (Shift, a stop chord, the pages, the transport).
    auto mapKey = [&](const SurfaceLayout::Control &c) {
        const quint32 ch = c.channel;
        return c.lamp != SurfaceLayout::NoLamp
               && (c.kind == SurfaceLayout::Button || c.kind == SurfaceLayout::Pad)
               && p->channel(ch) != nullptr && ch != layout.shiftChannel() && !layout.stopChord().contains(ch)
               && !iom->isPageControl(0, ch)
               && (cm->surfacePages() == nullptr || cm->surfacePages()->keyJob(0, ch).isEmpty())
               && (cm->transport() == nullptr || !cm->transport()->owns(0, ch));
    };
    QList<quint32> free;
    for (const SurfaceLayout::Control &c : layout.controls())
        if (mapKey(c) && cm->bindingsOn(0, c.channel).isEmpty())
            free << c.channel;
    QVERIFY2(free.size() >= 3, qPrintable(QStringLiteral("%1 free lamp keys").arg(free.size())));
    auto scene = [this]() {
        Fixture *fxi = new Fixture(m_doc);
        fxi->setAddress(quint32(m_doc->fixtures().size()));
        fxi->setUniverse(0);
        fxi->setChannels(1);
        m_doc->addFixture(fxi);
        Scene *sc = new Scene(m_doc);
        sc->addFixture(fxi->id());
        sc->setValue(fxi->id(), 0, 255);
        m_doc->addFunction(sc);
        return sc;
    };
    auto velocity = [&layout](quint32 ch, SurfaceLamps::State s) {
        const int v = SurfaceLamps::wire(layout, ch, s).value;
        return v >= 255 ? 127 : v / 2;
    };
    auto press = [this, &dev](quint32 ch) {
        QVERIFY(dev.raw(SimMidiDevice::bytesFor(ch, 127)));
        settle();       // held a moment: a hold-guarded key's hold (set to none below) is done
        QVERIFY(dev.raw(SimMidiDevice::bytesFor(ch, 0)));
        for (int i = 0; i < 3; ++i)
            m_doc->masterTimer()->timerTick();
        settle();
    };
    Scene *a = scene();
    Scene *b = scene();
    const quint32 live = free.at(0), idle = free.at(1), none = free.at(2);
    cm->setBinding({ 0, live, ControlMap::function(a->id()), ControlMap::Toggle });
    cm->setBinding({ 0, idle, ControlMap::function(b->id()), ControlMap::StopOnly });
    settle();

    // No job: dark. A Stop only with nothing running: dark.
    QVERIFY2(dev.lamp(none) <= 0, qPrintable(QStringLiteral("unbound key lit at %1").arg(dev.lamp(none))));
    QCOMPARE(cm->controlLamp(0, idle), ControlMap::LampOff);
    QVERIFY(dev.lamp(idle) <= 0);
    // A press would fire it: live, the board's dim (or on).
    QCOMPARE(cm->controlLamp(0, live), ControlMap::LampStandby);
    QVERIFY(dev.lamp(live) > 0);
    QCOMPARE(dev.lamp(live), velocity(live, SurfaceLamps::Live));
    const SurfaceLamps::Wire liveWire = SurfaceLamps::wire(layout, live, SurfaceLamps::Live);
    if (liveWire.midiChannel >= 0)
        QCOMPARE(int(uchar(dev.lastMidi(live).at(0)) & 0x0F), liveWire.midiChannel);
    // Running: engaged, bright (or the board's blink); told apart from live where the board can.
    press(live);
    QTRY_COMPARE(cm->controlLamp(0, live), ControlMap::LampRunning);
    settle();
    QCOMPARE(dev.lamp(live), velocity(live, SurfaceLamps::Engaged));
    const SurfaceLayout::LampLevels lv = layout.lampLevels(live);
    if (lv.dims || lv.engagedBlinks)
        QVERIFY(SurfaceLamps::wire(layout, live, SurfaceLamps::Engaged) != liveWire);
    QCOMPARE(SurfaceLamps::stateOf(layout, live, SurfaceLamps::wire(layout, live, SurfaceLamps::Live).value,
                                   liveWire.midiChannel >= 0 ? QVariant(liveWire.midiChannel) : QVariant()),
             SurfaceLamps::Live);
    press(live);
    QTRY_COMPARE(cm->controlLamp(0, live), ControlMap::LampStandby);

    // A mode change: a cue of a list that is not the Run tab's fires only in Operate (Design: armed by selection).
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction(QStringLiteral("Lamps"));
    const quint32 other = st->addCueList(prod, QStringLiteral("Other"));
    const quint32 cue = st->addCue(other, -1, QStringLiteral("X"));
    cm->setBinding({ 0, none, ControlMap::cue(cue), ControlMap::Toggle });
    settle();
    QCOMPARE(cm->controlLamp(0, none), ControlMap::LampOff);
    QVERIFY(dev.lamp(none) <= 0);
    m_doc->setMode(Doc::Operate);
    settle();
    QTRY_COMPARE(cm->controlLamp(0, none), ControlMap::LampStandby);
    QTRY_COMPARE(dev.lamp(none), velocity(none, SurfaceLamps::Live));
    m_doc->setMode(Doc::Design);
    settle();
    QTRY_COMPARE(dev.lamp(none), 0);

    // The property, on every lamp key of the board: lit (live or engaged) == a press acts.
    m_doc->showControl()->setGoGuardMs(0);      // the real run path: a refused GO or Sub GO fires nothing
    /* A Blackout key in Operate acts when held (the Blackout key guard): the
       tap here stands for that hold, so the hold is no time at all. */
    cm->blackoutGuard()->setHoldMs(0);
    int checked = 0;
    for (const Doc::Mode mode : { Doc::Design, Doc::Operate })
    {
        m_doc->setMode(mode);
        settle();
        for (const SurfaceLayout::Control &c : layout.controls())
        {
            if (!mapKey(c))
                continue;
            const ControlMap::Lamp before = cm->controlLamp(0, c.channel);
            QSignalSpy fired(cm, &ControlMap::fired);
            press(c.channel);
            QVERIFY2((fired.count() > 0) == (before != ControlMap::LampOff),
                     qPrintable(QStringLiteral("%1 (%2, %3): its lamp said %4, a press %5")
                                    .arg(c.face).arg(c.channel)
                                    .arg(mode == Doc::Design ? QStringLiteral("Design") : QStringLiteral("Operate"),
                                         ControlMap::lampName(before),
                                         fired.isEmpty() ? QStringLiteral("did nothing") : QStringLiteral("fired"))));
            ++checked;
        }
    }
    m_doc->setMode(Doc::Design);
    cm->blackoutGuard()->setHoldMs(BlackoutKeyGuard::kHoldMs);
    QVERIFY(checked >= 6);
}

/* The lamp rule on a mixer board's own keys (BoardTransport::keyLamp()):
   for every strip and transport key, in Design and Operate, Cues and the
   Timeline, the Timeline playing or not, Shift held or not, a live lamp is
   a press that changes something and a dark one a press that changes
   nothing (an engaged lamp says what is on, and may do either). A key
   that takes SHIFT where it is can be used: a press refused with "hold
   SHIFT and press ..." counts as acting when it acts with SHIFT held. */
void SurfaceSim_Test::aMixerBoardsKeysLightWhatAPressDoes_data()
{
    QTest::addColumn<bool>("xtouch");
    QTest::newRow("X-Touch") << true;
    QTest::newRow("P1-M") << false;
}

void SurfaceSim_Test::aMixerBoardsKeysLightWhatAPressDoes()
{
    QFETCH(bool, xtouch);
    const quint32 u = xtouch ? plugXTouch(m_doc, m_stub) : plugP1m(m_doc, m_stub, 3);
    QVERIFY(u != UINT_MAX);
    const QString profile = xtouch ? QStringLiteral("Behringer X-Touch") : QStringLiteral("iCON P1-M");
    SimMidiDevice dev(m_doc, m_stub, xtouch ? kXTouchPort : kP1mPorts.first(), u, profile);
    deskClear(m_doc);
    BoardTransport *bt = m_doc->controlMap()->transport();
    const SurfaceLayout l = SurfaceLayout::forProfile(profile);
    FakeTimeline tl;
    tl.show = FakeTimeline::make(m_doc, 2);
    int marks = 0;
    Track *selected = nullptr;
    BoardTransport::TimelineHandler h = tl.handler();
    h.addMarker = [&marks]() { ++marks; };
    h.selectTrack = [&selected](Track *t) { selected = t; };
    h.selectedTrack = [&selected]() { return selected; };
    /* The playhead, and a marker jump as the Timeline does it: to the next
       marker after the playhead (none: nothing), back to the one before or
       the start. A marker at 2 s; the playhead starts between. */
    tl.show->setMarker(2000, 2000, QStringLiteral("A"));
    quint32 position = 1000;
    h.position = [&position]() { return position; };
    h.seek = [&position](quint32 ms) { position = ms; };
    h.jumpMarker = [&tl, &position](int d) {
        const QList<quint32> marks = tl.show->markers().keys();
        quint32 to = position;
        if (d > 0)
        {
            for (quint32 t : marks)
                if (t > position)
                {
                    to = t;
                    break;
                }
        }
        else
        {
            to = 0;
            for (quint32 t : marks)
                if (t < position)
                    to = t;
        }
        if (to != position)
            tl.jumps << d;
        position = to;
    };
    bt->setTimeline(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearTimeline(); });
    // Strip 1 is a group's master; the others are no one's.
    QVERIFY(bt->assignStripGroup(u, 0, m_doc->fixtureGroups().first()->id()));
    ProgrammerController *pc = m_doc->programmer();
    EncoderBank *enc = m_doc->controlMap()->encoderBank();
    auto snap = [&]() {
        QStringList s;
        s << QString::number(int(bt->mode(u))) << QString::number(bt->bankOffset(u))
          << QString::number(bt->nudgeOn(u)) << QString::number(bt->clickOn(u)) << QString::number(bt->fineJog(u))
          << QString::number(bt->showsBeats(u)) << QString::number(tl.plays) << QString::number(tl.stops)
          << QString::number(tl.jumps.size()) << QString::number(tl.cycle) << QString::number(tl.playing)
          << QString::number(tl.paused) << QString::number(marks) << QString::number(position)
          << (selected != nullptr ? selected->name() : QString())
          << QString::number(pc != nullptr ? pc->programmerSelection().size() : -1)
          << QString::number(enc != nullptr ? enc->bank() : -1)
          << QString::number(m_doc->controlMap()->isFlashing(m_doc->fixtureGroups().first()->id()))
          << QString::number(m_doc->groupMasters()->isMuted(m_doc->fixtureGroups().first()->id()));
        for (Track *t : tl.show->tracks())
            s << QStringLiteral("%1%2%3").arg(t->isMute()).arg(t->isSolo()).arg(t->isArmed());
        return s.join(QLatin1Char(','));
    };
    const quint32 shiftCh = l.shiftChannel();
    bool shiftDown = false;
    auto configure = [&](bool operate, bool timeline, bool playing, bool shift, bool past) {
        if (shiftDown)
            QVERIFY(dev.raw(SimMidiDevice::bytesFor(shiftCh, 0)));
        shiftDown = false;
        m_doc->setMode(Doc::Design);
        QVERIFY(bt->setMode(u, timeline ? BoardTransport::Timeline : BoardTransport::Cues));
        tl.playing = playing;
        tl.paused = false;
        position = past ? 3000 : 1000;      // before the marker (FF has one to go to), or past it (none)
        if (operate)
            m_doc->setMode(Doc::Operate);
        if (shift && shiftCh != 0xFFFFFFFF)
        {
            QVERIFY(dev.raw(SimMidiDevice::bytesFor(shiftCh, 127)));
            shiftDown = true;
        }
        bt->refreshAll();
        settle();
    };
    int live = 0, dark = 0;
    for (int bits = 0; bits < 32; ++bits)
    {
        const bool operate = bits & 1, timeline = bits & 2, playing = bits & 4, shift = bits & 8, past = bits & 16;
        if (playing && !timeline)
            continue;       // the Timeline plays only in its mode here
        for (quint32 ch : BoardTransport::lampKeysOf(l))
        {
            configure(operate, timeline, playing, shift, past);
            if (!bt->owns(u, ch))
                continue;
            const SurfaceLamps::State lamp = bt->keyLamp(u, ch);
            if (lamp == SurfaceLamps::Engaged)
                continue;
            const QString before = snap();
            QSignalSpy said(bt, &BoardTransport::said);
            QVERIFY(dev.raw(SimMidiDevice::bytesFor(ch, 127)));
            const QString held = snap();
            QVERIFY(dev.raw(SimMidiDevice::bytesFor(ch, 0)));
            settle();
            bool acted = held != before || snap() != before;
            /* A key that takes SHIFT where it is (Operate's two controls) can
               be used: lit. The press asked for SHIFT: again with it held. */
            bool askedShift = false;
            for (const QList<QVariant> &line : std::as_const(said))
                askedShift = askedShift
                             || line.first().toString().contains(QRegularExpression(QStringLiteral("hold \\S+ and press")));
            if (!acted && askedShift && !shift && shiftCh != 0xFFFFFFFF)
            {
                QVERIFY(dev.raw(SimMidiDevice::bytesFor(shiftCh, 127)));
                QVERIFY(dev.raw(SimMidiDevice::bytesFor(ch, 127)));
                QVERIFY(dev.raw(SimMidiDevice::bytesFor(ch, 0)));
                QVERIFY(dev.raw(SimMidiDevice::bytesFor(shiftCh, 0)));
                settle();
                acted = snap() != before;
            }
            const int i = l.indexOf(ch);
            QVERIFY2(acted == (lamp == SurfaceLamps::Live),
                     qPrintable(QStringLiteral("%1 %2 (%3, %4%5%6): lamp %7, a press %8")
                                    .arg(l.shortName(), i >= 0 ? l.controls().at(i).face : QString::number(ch))
                                    .arg(QLatin1String(operate ? "Operate" : "Design"),
                                         QLatin1String(timeline ? ", Timeline" : ", Cues"),
                                         QLatin1String(playing ? ", playing" : ""),
                                         QLatin1String(shift ? (past ? ", Shift held, past the marker" : ", Shift held")
                                                             : (past ? ", past the marker" : "")))
                                    .arg(SurfaceLamps::stateName(lamp), QLatin1String(acted ? "acted" : "did nothing"))));
            (lamp == SurfaceLamps::Live ? live : dark)++;
        }
    }
    configure(false, false, false, false, false);
    QVERIFY(live > 5);
    QVERIFY(dark > 5);
}


namespace
{
const int kXtAudio = 64, kXtSave = 80, kXtUndo = 81, kXtCancel = 82, kXtEnter = 83;
const int kXtSel1 = 24, kXtSolo1 = 8, kXtMute1 = 16, kXtRec1 = 0;

}

/* The first dimmer's level on the output (pre-GM), after a few frames. */
int SurfaceSim_Test::dimLevel(Doc *doc)
{
    for (int i = 0; i < 4; ++i)
    {
        doc->masterTimer()->timerTick();
        QList<Universe *> ua = doc->inputOutputMap()->claimUniverses();
        for (Universe *uni : ua)
            uni->processFaders();
        doc->inputOutputMap()->releaseUniverses(false);
    }
    QList<Universe *> ua = doc->inputOutputMap()->claimUniverses();
    const QByteArray frame = ua.isEmpty() ? QByteArray() : ua.first()->preGMValues();
    doc->inputOutputMap()->releaseUniverses(false);
    return frame.isEmpty() ? -1 : int(uchar(frame.at(0)));
}

namespace
{
/* The runList() cue's one layer and its Dimmer look's value. */
int layerDimmer(Doc *doc, quint32 cueId)
{
    const ShowTree::Cue *c = doc->showTree()->cue(cueId);
    if (c == nullptr || c->layers.isEmpty())
        return -1;
    const ShowTree::Look *look = c->layers.first().look(ShowTree::KeyDimmer);
    if (look == nullptr || look->palettes.isEmpty())
        return -1;
    const QLCPalette *p = doc->palette(look->palettes.first());
    return p != nullptr && !p->values().isEmpty() ? p->values().first().toInt() : -1;
}
}

void SurfaceSim_Test::aSilentXTouchIsAskedAgainUntilItSpeaks()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    InputOutputMap *iom = m_doc->inputOutputMap();
    BoardTransport *bt = m_doc->controlMap()->transport();
    const QByteArray query = QByteArray::fromHex("F00000661400F7");
    auto asked = [&]() {
        int n = 0;
        for (const auto &p : std::as_const(m_stub->m_showControlSent))
            n += p.second == query ? 1 : 0;
        return n;
    };
    emit iom->inputDeviceConnected(u, QStringLiteral("I/O Plugin Stub"), kXTouchPort);
    settle();
    QTimer *again = bt->findChild<QTimer *>(QStringLiteral("askAgain%1").arg(u));
    QVERIFY(again != nullptr && again->isActive());
    // Silent: asked again each time the wait is over, a longer one each time, and not for ever.
    int rounds = 0, last = 0;
    while (again->isActive() && rounds < 50)
    {
        QVERIFY(again->interval() >= last);
        last = again->interval();
        m_stub->m_showControlSent.clear();
        again->stop();
        QVERIFY(QMetaObject::invokeMethod(again, "timeout"));
        QCOMPARE(asked(), 1);
        ++rounds;
    }
    QVERIFY2(rounds >= 3 && rounds < 20, qPrintable(QString::number(rounds)));
    // Back again; a key pressed is its answer: not asked any more.
    emit iom->inputDeviceConnected(u, QStringLiteral("I/O Plugin Stub"), kXTouchPort);
    QVERIFY(again->isActive());
    QVERIFY(xtKey(xt, kXtMidi));
    settle();
    m_stub->m_showControlSent.clear();
    again->stop();
    QVERIFY(QMetaObject::invokeMethod(again, "timeout"));
    QCOMPARE(asked(), 0);
    QVERIFY(!again->isActive());
}

void SurfaceSim_Test::aQuickPushOfALayersFaderIsTaken()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    LayerRides *rides = m_doc->controlMap()->layerRides();
    qint64 now = 1000000;
    bt->setClock([&now]() { return now; });
    BoardTransport::EditHandler h;
    h.showCue = [st](quint32 cueId) { st->pickCue(cueId); };
    bt->setEditHandler(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearEditHandler(); bt->setClock(nullptr); });
    const ShowTree::CueList *list = st->cueList(m_doc->controlMap()->runTabList());
    QVERIFY(list != nullptr && !list->cues.isEmpty());
    const quint32 c1 = list->cues.at(0).id;
    const quint32 layer = list->cues.at(0).layers.first().id;
    QVERIFY(xtKey(xt, kXtAudio));
    st->pickCue(c1);
    settle();
    QCOMPARE(dimLevel(m_doc), 255);
    bt->refreshAll();
    settle();
    // The motor is at the layer's level. Its first report, no touch yet, is 3 % off (his were 2.3 and 3.1 %).
    now += 1000;
    QVERIFY(xt.raw(QByteArray::fromHex("E0407B")));
    QVERIFY2(rides->isRiding(layer), "a quick push from the layer's level was refused");
    QVERIFY(xt.raw(QByteArray::fromHex("90687F")));
    QVERIFY(xt.raw(QByteArray::fromHex("E00040")));
    QVERIFY(qAbs(dimLevel(m_doc) - 128) <= 2);
    QVERIFY(xt.raw(QByteArray::fromHex("806800")));
    // Let go (CANCEL): the motor goes back up, and the next quick push is taken too.
    QVERIFY(xtKey(xt, kXtCancel));
    settle();
    QVERIFY(!rides->hasRides());
    QCOMPARE(dimLevel(m_doc), 255);
    bt->refreshAll();
    now += 1000;
    QVERIFY(xt.raw(QByteArray::fromHex("E0407B")));
    QVERIFY(rides->isRiding(layer));
    QVERIFY(xtKey(xt, kXtCancel));
    settle();
    QCOMPARE(dimLevel(m_doc), 255);
    bt->refreshAll();
    // While its motor still travels, nobody knows where it is: it waits.
    QVERIFY(xt.raw(QByteArray::fromHex("E0407B")));
    QVERIFY(!rides->hasRides());
    QVERIFY(xtKey(xt, kXtCancel));
    settle();
    bt->resend(u);
    // And a report no hand makes in one step (a motor that never went there): no jump on stage.
    now += 1000;
    QVERIFY(xt.raw(QByteArray::fromHex("E00020")));
    QVERIFY(!rides->hasRides());
    QCOMPARE(dimLevel(m_doc), 255);
}

/* The video walk, 2027-01-02: a group master's fader, back from Show Tree mode
   at 100%, refused its first pull ("move it to 100% to take over"), as a
   layer's did before 12-26: the first report of a quick move is further off
   than the pick-up's 1.6%. The app put the motor there, so it knows. */
void SurfaceSim_Test::aQuickPullOfAGroupMastersFaderIsTaken()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    ControlMap *cm = m_doc->controlMap();
    BoardTransport *bt = cm->transport();
    ShowTreeController *st = m_doc->showTree();
    BoardTransport::EditHandler h;
    h.showCue = [st](quint32 cueId) { st->pickCue(cueId); };
    bt->setEditHandler(h);
    const int travel = cm->motorTravelMs();
    const auto letGo = qScopeGuard([bt, cm, travel]() { bt->clearEditHandler(); cm->setMotorTravelMs(travel); });
    cm->setMotorTravelMs(0);
    FixtureGroup *front = new FixtureGroup(m_doc);
    front->setName(QStringLiteral("Front"));
    QVERIFY(m_doc->addFixtureGroup(front));
    QVERIFY(bt->assignStripGroup(u, 0, front->id()));
    settle();
    QCOMPARE(int(front->masterLevel()), 255);
    QSignalSpy said(cm, &ControlMap::blocked);
    // Just given: its motor is at 100%. The first report, 3% off and before its touch, is a move.
    QVERIFY(xt.raw(QByteArray::fromHex("E0407B")));
    QVERIFY2(front->masterLevel() < 255, "the first pull from where the motor put it was refused");
    QVERIFY(xt.raw(QByteArray::fromHex("90687F")));
    QVERIFY(xt.raw(QByteArray::fromHex("E00040")));
    QVERIFY(qAbs(int(front->masterLevel()) - 128) <= 2);
    QVERIFY(xt.raw(QByteArray::fromHex("806800")));
    settle();
    // Put back on screen: the motor follows, and the next quick pull is taken from there.
    front->setMasterLevel(255);
    settle();
    QVERIFY(xt.raw(QByteArray::fromHex("E0407B")));
    QVERIFY(front->masterLevel() < 255);
    front->setMasterLevel(255);
    settle();
    // The same fader as a layer's in Show Tree mode, then the group's again.
    const ShowTree::CueList *list = st->cueList(cm->runTabList());
    QVERIFY(list != nullptr && !list->cues.isEmpty());
    QVERIFY(xtKey(xt, kXtAudio));
    st->pickCue(list->cues.at(0).id);
    settle();
    bt->refreshAll();
    settle();
    QVERIFY(xt.raw(QByteArray::fromHex("90687F")));
    QVERIFY(xt.set(QStringLiteral("#513"), 127));
    QVERIFY(xt.set(QStringLiteral("#513"), 102));
    QVERIFY(xt.raw(QByteArray::fromHex("806800")));
    QCOMPARE(int(front->masterLevel()), 255);       // a layer's move, never the group's
    QVERIFY(xtKey(xt, kXtMidi));
    m_doc->setMode(Doc::Operate);
    settle();
    QCOMPARE(bt->mode(u), BoardTransport::Cues);
    QVERIFY(xt.raw(QByteArray::fromHex("E0407B")));
    QVERIFY2(front->masterLevel() < 255, "back from Show Tree mode, the first pull was refused");
    QVERIFY(xt.raw(QByteArray::fromHex("E00040")));
    QVERIFY(qAbs(int(front->masterLevel()) - 128) <= 2);
    for (const QList<QVariant> &a : said)
        QVERIFY2(!a.at(0).toString().contains(QStringLiteral("to take over")), qPrintable(a.at(0).toString()));
    m_doc->setMode(Doc::Design);
    // Further off than a hand moves in one step: it isn't where the app put it, and waits.
    front->setMasterLevel(255);
    settle();
    QVERIFY(xt.raw(QByteArray::fromHex("E00020")));
    QCOMPARE(int(front->masterLevel()), 255);
    // While the motor travels nobody knows where it is: it waits.
    cm->setMotorTravelMs(60000);
    front->setMasterLevel(200);
    settle();
    front->setMasterLevel(255);
    settle();
    QVERIFY(xt.raw(QByteArray::fromHex("E0407B")));
    QCOMPARE(int(front->masterLevel()), 255);
}

void SurfaceSim_Test::theXTouchsShowTreeModeRidesTheSelectedCuesLayers()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    LayerRides *rides = m_doc->controlMap()->layerRides();
    QSignalSpy said(bt, &BoardTransport::said);
    QList<QPair<quint32, quint32>> opened;
    BoardTransport::EditHandler h;
    h.showCue = [st](quint32 cueId) { st->pickCue(cueId); };
    h.openLayer = [&opened](quint32 cueId, quint32 layerId) { opened << qMakePair(cueId, layerId); };
    bt->setEditHandler(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearEditHandler(); });
    const ShowTree::CueList *list = st->cueList(m_doc->controlMap()->runTabList());
    QVERIFY(list != nullptr && list->cues.size() == 2);
    const quint32 c1 = list->cues.at(0).id, c2 = list->cues.at(1).id;
    const quint32 layer1 = list->cues.at(0).layers.first().id;
    const quint32 audioKey = 128 + kXtAudio;
    QVERIFY(bt->owns(u, audioKey));
    // AUDIO: Show Tree mode, lit, ST on the assignment display; nothing selected yet.
    QVERIFY(xtKey(xt, kXtAudio));
    QCOMPARE(bt->mode(u), BoardTransport::ShowTree);
    QCOMPARE(xt.lamp(audioKey), 1);
    QCOMPARE(xt.lamp(128u + 62u), 127);         // MIDI: a press switches back
    QCOMPARE(xt.lamp(75u), int(BoardTransport::mcuSegment(QLatin1Char('S'))));
    QCOMPARE(xt.lamp(74u), int(BoardTransport::mcuSegment(QLatin1Char('T'))));
    QCOMPARE(bt->chipText(u), QStringLiteral("X-Touch: Show Tree · select a cue"));
    // Cue 1 selected: its one layer is strip 1, strip 2 has none.
    st->pickCue(c1);
    QCOMPARE(bt->editCue(), c1);
    QCOMPARE(bt->stripLayer(u, 0), layer1);
    QCOMPARE(bt->stripLayer(u, 1), ShowTree::invalidId());
    QCOMPARE(bt->chipText(u), QStringLiteral("X-Touch: Show Tree · layers 1-1"));
    QCOMPARE(dimLevel(m_doc), 255);
    bt->refreshAll();
    QCOMPARE(xt.lamp(128u + kXtSel1), 127);     // a layer to open: live
    QCOMPARE(xt.lamp(128u + kXtSel1 + 1), 0);   // no layer: dark
    QCOMPARE(xt.lamp(128u + kXtSolo1), 127);
    QCOMPARE(xt.lamp(128u + kXtEnter), 0);      // nothing to store
    QCOMPARE(xt.lamp(128u + kXtMute1), 127);
    QCOMPARE(xt.lamp(128u + kXtMute1 + 1), 0);
    // The fader: picked up at the layer's level (the bottom waits), then it rides.
    QVERIFY(xt.set(QStringLiteral("#513"), 0));
    QVERIFY(!rides->hasRides());
    QCOMPARE(dimLevel(m_doc), 255);
    QVERIFY(xt.set(QStringLiteral("#513"), 127));
    QVERIFY(xt.set(QStringLiteral("#513"), 32));
    QVERIFY(rides->isRiding(layer1));
    QVERIFY(qAbs(dimLevel(m_doc) - 64) <= 1);
    QCoreApplication::processEvents();
    QCOMPARE(xt.lamp(128u + kXtEnter), 1);      // something to store: engaged
    // ENTER stores it into cue 1's layer, one undo step; UNDO puts Full back.
    const int steps = st->undoSteps().size();
    QVERIFY(xtKey(xt, kXtEnter));
    QCOMPARE(st->undoSteps().size(), steps + 1);
    QVERIFY2(qAbs(layerDimmer(m_doc, c1) - 64) <= 1, qPrintable(QString::number(layerDimmer(m_doc, c1))));
    QVERIFY2(lastSaid(said).contains(QStringLiteral("Stored")), qPrintable(lastSaid(said)));
    QVERIFY(xtKey(xt, kXtUndo));
    QCOMPARE(layerDimmer(m_doc, c1), 255);
    // CANCEL lets the ride go: the cue as written.
    QVERIFY(rides->hasRides());
    QVERIFY(xtKey(xt, kXtCancel));
    QVERIFY(!rides->hasRides());
    QCOMPARE(dimLevel(m_doc), 255);
    // SOLO 1: the preview's Solo on that layer, and off again.
    QVERIFY(xtKey(xt, kXtSolo1));
    QCOMPARE(st->previewSoloLayer(), layer1);
    QCOMPARE(xt.lamp(128u + kXtSolo1), 1);
    QVERIFY(xtKey(xt, kXtSolo1));
    QCOMPARE(st->previewSoloLayer(), ShowTree::invalidId());
    // MUTE 1 (decided 2026-12-13): the preview without that layer -- its
    // one layer, so dark -- and back; nothing stored, no ride.
    const int before = st->undoSteps().size();
    QVERIFY(bt->owns(u, 128 + kXtMute1));
    QVERIFY(xtKey(xt, kXtMute1));
    QVERIFY(st->isPreviewMuted(c1, layer1));
    QCOMPARE(dimLevel(m_doc), 0);
    QCOMPARE(xt.lamp(128u + kXtMute1), 1);
    QVERIFY2(lastSaid(said).contains(QStringLiteral("without")), qPrintable(lastSaid(said)));
    QVERIFY(xtKey(xt, kXtMute1));
    QVERIFY(!st->isPreviewMuted(c1, layer1));
    QCOMPARE(dimLevel(m_doc), 255);
    QCOMPARE(st->undoSteps().size(), before);
    QVERIFY(!rides->hasRides());
    // SEL 1: the layer's fixtures selected, the layer opened.
    QVERIFY(xtKey(xt, kXtSel1));
    QCOMPARE(m_doc->programmerSelection().size(), 1);
    QCOMPARE(opened.size(), 1);
    QCOMPARE(opened.first(), qMakePair(c1, layer1));
    // The jog: cue 2 selected on the screen, nothing goes live; back to cue 1.
    QVERIFY(st->listsRunning().isEmpty());
    QVERIFY(xtKey(xt, kXtMute1));                // muted, then the jog: let go of
    QVERIFY(xt.cc(1, 60, 1));
    QCOMPARE(bt->editCue(), c2);
    QVERIFY(!st->isPreviewMuted(c1, layer1));
    QVERIFY(st->listsRunning().isEmpty());
    QVERIFY(xt.cc(1, 60, 65));
    QCOMPARE(bt->editCue(), c1);
    // A ride, then MIDI (back to Cues): the switch drops it.
    QVERIFY(xt.set(QStringLiteral("#513"), 127));
    QVERIFY(xt.set(QStringLiteral("#513"), 100));
    QVERIFY(rides->hasRides());
    QVERIFY(xtKey(xt, 62));
    QCOMPARE(bt->mode(u), BoardTransport::Cues);
    QVERIFY(!rides->hasRides());
    QCOMPARE(dimLevel(m_doc), 255);
}

/* A command half typed in the window (UX-92): SEL puts its strip in the line
   and the jog steps the cue there; lamps say what fits; every other key, and
   both once the line is done, do what they did. */
void SurfaceSim_Test::selectAndTheJogGoIntoAHalfTypedCommand()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    QSignalSpy said(bt, &BoardTransport::said);
    int opened = 0, stepped = 0;
    BoardTransport::EditHandler h;
    h.showCue = [st](quint32 cueId) { st->pickCue(cueId); };
    h.openLayer = [&opened](quint32, quint32) { ++opened; };
    bt->setEditHandler(h);
    bool typing = false, fits = true;
    QList<BoardTransport::StripItem> put;
    BoardTransport::TypingHandler t;
    t.active = [&typing]() { return typing; };
    t.fits = [&fits](const BoardTransport::StripItem &) { return fits; };
    t.put = [&put](const BoardTransport::StripItem &item) {
        put << item;
        return QStringLiteral("delete Towers");
    };
    t.step = [&stepped](int steps) { stepped += steps; };
    bt->setTypingHandler(t);
    const auto letGo = qScopeGuard([bt]() {
        bt->clearEditHandler();
        bt->setTypingHandler(BoardTransport::TypingHandler());
    });
    const ShowTree::CueList *list = st->cueList(m_doc->controlMap()->runTabList());
    QVERIFY(list != nullptr && list->cues.size() == 2);
    const quint32 c1 = list->cues.at(0).id, layer1 = list->cues.at(0).layers.first().id;
    QVERIFY(xtKey(xt, kXtAudio));
    st->pickCue(c1);
    settle();

    // Begun: SEL is lit where the strip fits, dark where it doesn't.
    typing = true;
    bt->typingChanged();
    settle();
    QCOMPARE(xt.lamp(128u + kXtSel1), 127);
    QCOMPARE(xt.lamp(128u + kXtMute1), 127);
    fits = false;
    bt->typingChanged();
    settle();
    QCOMPARE(xt.lamp(128u + kXtSel1), 0);
    QCOMPARE(xt.lamp(128u + kXtMute1), 127);
    fits = true;

    // SEL: into the line; no light selected, nothing opened.
    QVERIFY(xtKey(xt, kXtSel1));
    QCOMPARE(put.size(), 1);
    QCOMPARE(put.first().cue, c1);
    QCOMPARE(put.first().layer, layer1);
    QCOMPARE(opened, 0);
    QVERIFY(m_doc->programmerSelection().isEmpty());
    QCOMPARE(lastSaid(said), QStringLiteral("X-Touch: delete Towers"));
    // A strip with nothing on it says so, as ever.
    QVERIFY(xtKey(xt, kXtSel1 + 1));
    QCOMPARE(put.size(), 1);
    // The jog steps the line's cue, not the selection.
    QVERIFY(xt.cc(1, 60, 1));
    QVERIFY(xt.cc(1, 60, 2));
    QVERIFY(xt.cc(1, 60, 65));
    QCOMPARE(stepped, 2);
    QCOMPARE(bt->editCue(), c1);
    // MUTE keeps its job.
    QVERIFY(xtKey(xt, kXtMute1));
    QVERIFY(st->isPreviewMuted(c1, layer1));
    QVERIFY(xtKey(xt, kXtMute1));
    QCOMPARE(put.size(), 1);

    // Done: SEL opens the layer again, the jog steps the cues.
    typing = false;
    bt->typingChanged();
    settle();
    QVERIFY(xtKey(xt, kXtSel1));
    QCOMPARE(opened, 1);
    QCOMPARE(put.size(), 1);
    QVERIFY(xt.cc(1, 60, 1));
    QCOMPARE(bt->editCue(), list->cues.at(1).id);
    QCOMPARE(stepped, 2);
}

namespace
{
/* The last Mackie Control message of @p prefix's kind sent to a board:
   the scribble strip's line @p line (0 upper, 1 lower) cell by cell, or
   (colours) the X-Touch's eight colour bytes. */
QStringList xtStripLine(IOPluginStub *stub, int line)
{
    const QByteArray head = QByteArray::fromHex("F00000661412");
    for (int i = int(stub->m_showControlSent.size()) - 1; i >= 0; --i)
    {
        const QByteArray m = stub->m_showControlSent.at(i).second;
        if (!m.startsWith(head) || m.size() < 7 + 56 || uchar(m.at(6)) != (line == 0 ? 0x00 : 0x38))
            continue;
        QStringList out;
        for (int c = 0; c < 8; ++c)
            out << QString::fromLatin1(m.mid(7 + c * 7, 7)).trimmed();
        return out;
    }
    return QStringList();
}

QList<int> xtStripColours(IOPluginStub *stub)
{
    const QByteArray head = QByteArray::fromHex("F00000661472");
    for (int i = int(stub->m_showControlSent.size()) - 1; i >= 0; --i)
    {
        const QByteArray m = stub->m_showControlSent.at(i).second;
        if (!m.startsWith(head) || m.size() != 6 + 8 + 1)
            continue;
        QList<int> out;
        for (int c = 0; c < 8; ++c)
            out << int(uchar(m.at(6 + c)));
        return out;
    }
    return QList<int>();
}

/* The Dimmer look's value on cue @p cueId's top layer on @p target (-1: none). */
int targetDimmer(Doc *doc, quint32 cueId, const ShowTree::Target &target)
{
    const ShowTree::Cue *c = doc->showTree()->cue(cueId);
    if (c == nullptr)
        return -1;
    for (const ShowTree::Layer &l : c->layers)
    {
        if (!(l.target == target) || l.parent != ShowTree::invalidId())
            continue;
        const ShowTree::Look *look = l.look(ShowTree::KeyDimmer);
        if (look == nullptr || look->palettes.isEmpty())
            return -1;
        const QLCPalette *p = doc->palette(look->palettes.first());
        return p != nullptr && !p->values().isEmpty() ? p->values().first().toInt() : -1;
    }
    return -1;
}
}

void SurfaceSim_Test::theXTouchsStripsShowOwnTrackedAndChanged()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    LayerRides *rides = m_doc->controlMap()->layerRides();
    using S = BoardTransport::StripState;
    // Back: a second dimmer, Full and Red in cue 1 only, so cue 2 tracks it.
    Fixture *back = new Fixture(m_doc);
    back->setName(QStringLiteral("Back"));
    back->setAddress(1);
    back->setUniverse(0);
    back->setChannels(1);
    m_doc->addFixture(back);
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName(QStringLiteral("Back"));
    m_doc->addFixtureGroup(g);
    g->assignFixture(back->id());
    QLCPalette *full = nullptr;
    for (QLCPalette *p : m_doc->palettes())
        if (p->name() == QLatin1String("Full"))
            full = p;
    QVERIFY(full != nullptr);
    QLCPalette *red = new QLCPalette(QLCPalette::Color, m_doc);
    red->setName(QStringLiteral("Red"));
    red->setValue(QColor(255, 0, 0));
    QVERIFY(m_doc->addPalette(red));
    const ShowTree::CueList *list = st->cueList(m_doc->controlMap()->runTabList());
    QVERIFY(list != nullptr && list->cues.size() == 2);
    const quint32 c1 = list->cues.at(0).id, c2 = list->cues.at(1).id;
    const QString c1Number = st->cueNumber(*list, 0);
    ShowTree::Target t;
    t.groups << g->id();
    const quint32 backLayer = st->addLayer(c1, t, QStringLiteral("Back"));
    QVERIFY(backLayer != ShowTree::invalidId());
    QVERIFY(st->setLayerLook(c1, backLayer, st->lookForPalette(full->id())));
    QVERIFY(st->setLayerLook(c1, backLayer, st->lookForPalette(red->id())));
    quint32 open = ShowTree::invalidId();
    BoardTransport::EditHandler h;
    h.showCue = [st](quint32 cueId) { st->pickCue(cueId); };
    h.openLayer = [&open](quint32, quint32 layerId) { open = layerId; };
    h.openLayerId = [&open]() { return open; };
    bt->setEditHandler(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearEditHandler(); });

    /* AUDIO, cue 2: its own layer and Back tracked in from cue 1 (tracked
       layers sit under the cue's own, so Back is first). Back's strip is
       looked up: storing it makes it an own layer, after All. */
    QVERIFY(xtKey(xt, kXtAudio));
    QCOMPARE(bt->mode(u), BoardTransport::ShowTree);
    st->pickCue(c2);
    settle();
    QCOMPARE(dimLevel(m_doc), 255);     // the preview on stage: the layers' levels are what it plays
    bt->refreshAll();
    settle();
    auto backStrip = [&]() {
        ShowTree::ResolvedCue r;
        const ShowTree::ResolvedLayer *x = st->resolvedCue(c2, &r) ? r.layer(t) : nullptr;
        for (int i = 0; x != nullptr && i < 8; ++i)
            if (bt->stripLayer(u, i) == x->layerId)
                return i;
        return -1;
    };
    auto fader = [](int strip) { return QStringLiteral("#%1").arg(513 + 4096 * strip); };
    int b = backStrip();
    QVERIFY(b == 0 || b == 1);
    const int a = 1 - b;        // All, cue 2's own
    QCOMPARE(bt->stripLayer(u, b), backLayer);
    quint32 from = ShowTree::invalidId();
    QCOMPARE(bt->stripState(u, a), S::Own);
    QCOMPARE(bt->stripState(u, b, &from), S::Tracked);
    QCOMPARE(from, c1);
    QCOMPARE(bt->stripState(u, 2), S::Spare);
    QStringList lower = xtStripLine(m_stub, 1);
    QVERIFY2(lower.size() == 8 && lower.at(a) == QLatin1String("100%")
                 && lower.at(b) == QStringLiteral("T %1").arg(c1Number).left(7) && lower.at(2).isEmpty(),
             qPrintable(lower.join(QLatin1Char('|'))));
    // White for the own layer, blue for the tracked one, then off.
    const QList<int> colours = xtStripColours(m_stub);
    QVERIFY2(colours.size() == 8 && colours.at(a) == 7 && colours.at(b) == 4 && colours.mid(2) == QList<int>(6, 0),
             qPrintable(QStringLiteral("colours [%1], Back on strip %2").arg([&colours]() {
                 QStringList x;
                 for (int c : colours)
                     x << QString::number(c);
                 return x.join(QLatin1Char(' '));
             }()).arg(b + 1)));

    // Back's fader picked up at the top and ridden down: changed, green, "*".
    QVERIFY(xt.set(fader(b), 127));
    QVERIFY(xt.set(fader(b), 32));
    QVERIFY(rides->isRiding(backLayer));
    QVERIFY(rides->isPending(backLayer));
    settle();
    QCOMPARE(bt->stripState(u, b), S::Changed);
    lower = xtStripLine(m_stub, 1);
    QVERIFY2(lower.value(b).endsWith(QLatin1Char('*')) && lower.value(b).contains(QLatin1Char('%')),
             qPrintable(lower.join(QLatin1Char('|'))));
    QCOMPARE(xtStripColours(m_stub).value(b), 2);

    // ENTER: set in cue 2, an own Back layer with just the level; cue 1 unchanged.
    const int steps = st->undoSteps().size();
    QVERIFY(xtKey(xt, kXtEnter));
    settle();
    QCOMPARE(st->undoSteps().size(), steps + 1);
    QCOMPARE(targetDimmer(m_doc, c1, t), 255);
    QVERIFY2(qAbs(targetDimmer(m_doc, c2, t) - 64) <= 1, qPrintable(QString::number(targetDimmer(m_doc, c2, t))));
    ShowTree::ResolvedCue rc;
    QVERIFY(st->resolvedCue(c2, &rc));
    const ShowTree::ResolvedLayer *rl = rc.layer(t);
    QVERIFY(rl != nullptr && rl->own);
    // The Library's row says the level and where it is (every one was "Edit Live level").
    QCOMPARE(m_doc->palette(rl->values.value(ShowTree::KeyDimmer).look.palettes.first())->name(),
             QStringLiteral("25% \u00b7 %1 Back").arg(st->cueLabel(*st->listOfCue(c2), 1)));
    // Its colour keeps tracking from cue 1 (D15).
    QVERIFY(rl->values.contains(ShowTree::KeyColour));
    QCOMPARE(int(rl->values.value(ShowTree::KeyColour).origin), int(ShowTree::Origin::Tracked));
    QCOMPARE(rl->values.value(ShowTree::KeyColour).fromCue, c1);
    bt->refreshAll();
    settle();
    b = backStrip();
    QVERIFY(b >= 0);
    QCOMPARE(bt->stripState(u, b), S::Own);
    QCOMPARE(xtStripColours(m_stub).value(b), 7);

    /* SEL on Back: the open layer, ">" leading its lower line; the other strip
       not (bench XB11, 12-18: the inverting bit did nothing on his firmware,
       so no colour bit is sent for it). */
    QVERIFY(xtKey(xt, kXtSel1 + b));
    settle();
    bt->refreshAll();
    settle();
    QVERIFY(bt->stripSelected(u, b));
    QCOMPARE(xtStripColours(m_stub).value(b), 7);
    QCOMPARE(xtStripColours(m_stub).value(1 - b), 7);
    QVERIFY2(xtStripLine(m_stub, 1).value(b).startsWith(QLatin1Char('>')), qPrintable(xtStripLine(m_stub, 1).join(QLatin1Char('|'))));
    QVERIFY(!xtStripLine(m_stub, 1).value(1 - b).startsWith(QLatin1Char('>')));

    // UNDO: Back tracks again; SHIFT + ENTER writes a ride into cue 1, where it is set.
    QVERIFY(xtKey(xt, kXtUndo));
    settle();
    QCOMPARE(targetDimmer(m_doc, c2, t), -1);
    b = backStrip();
    QVERIFY(b >= 0);
    QCOMPARE(bt->stripState(u, b), S::Tracked);
    QVERIFY(xt.set(fader(b), 0));
    QVERIFY(xt.set(fader(b), 127));
    QVERIFY(xt.set(fader(b), 64));
    QVERIFY(rides->isPending(bt->stripLayer(u, b)));
    const int shiftNote = 70;
    QVERIFY(xt.noteOn(1, shiftNote, 127));
    QVERIFY(xtKey(xt, kXtEnter));
    QVERIFY(xt.noteOn(1, shiftNote, 0));
    settle();
    QVERIFY2(qAbs(targetDimmer(m_doc, c1, t) - 128) <= 1, qPrintable(QString::number(targetDimmer(m_doc, c1, t))));
    QCOMPARE(targetDimmer(m_doc, c2, t), -1);
    QCOMPARE(bt->stripState(u, backStrip()), S::Tracked);
}

void SurfaceSim_Test::theXTouchsCursorKeysPutALayersLightsOnTheFaders()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    BoardCueEdit *bce = m_doc->programmer()->boardCueEdit();
    using S = BoardTransport::StripState;
    using Lv = BoardTransport::Level;
    // A second light in All: cue 1's layer lights two.
    FixtureGroup *all = m_doc->fixtureGroups().first();
    QCOMPARE(all->fixtureList().size(), 1);
    const quint32 dim1 = all->fixtureList().first();
    Fixture *f2 = new Fixture(m_doc);
    f2->setName(QStringLiteral("Dim 2"));
    f2->setAddress(1);
    f2->setUniverse(0);
    f2->setChannels(1);
    m_doc->addFixture(f2);
    all->assignFixture(f2->id());
    const quint32 dim2 = f2->id();
    const ShowTree::CueList *list = st->cueList(m_doc->controlMap()->runTabList());
    QVERIFY(list != nullptr && list->cues.size() == 2);
    const quint32 c1 = list->cues.at(0).id, c2 = list->cues.at(1).id;
    const quint32 layer1 = list->cues.at(0).layers.first().id;
    quint32 open = ShowTree::invalidId();
    BoardTransport::EditHandler h;
    h.showCue = [st](quint32 cueId) { st->pickCue(cueId); };
    // As the Show Tree does: the layer opened is the encoders' (and the faders' inside it).
    h.openLayer = [&open, bce, st](quint32 cueId, quint32 layerId) {
        open = layerId;
        const ShowTree::Cue *c = st->cue(cueId);
        const ShowTree::Layer *l = c != nullptr ? c->layer(layerId) : nullptr;
        bce->setOpenLayer(cueId, l != nullptr ? l->target : ShowTree::Target());
    };
    h.openLayerId = [&open]() { return open; };
    bt->setEditHandler(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearEditHandler(); });
    QSignalSpy said(bt, &BoardTransport::said);
    const quint32 up = 128 + 96, down = 128 + 97, right = 128 + 99;

    QVERIFY(xtKey(xt, kXtAudio));
    st->pickCue(c1);
    settle();
    bt->refreshAll();
    settle();
    QVERIFY(bt->owns(u, down));
    // Nothing open: ▼ is dark, and a press says what to do.
    QCOMPARE(xt.lamp(down), 0);
    QCOMPARE(xt.lamp(up), 0);
    QVERIFY(xtKey(xt, 97));
    QCOMPARE(bt->level(u), Lv::Cue);
    QVERIFY2(lastSaid(said).contains(QStringLiteral("open a layer")), qPrintable(lastSaid(said)));
    // ▶: the first layer opened, as SEL opens it; then ▼ is lit.
    QCOMPARE(xt.lamp(right), 127);
    QVERIFY(xtKey(xt, 99));
    QCOMPARE(open, layer1);
    settle();
    bt->refreshAll();
    settle();
    QCOMPARE(xt.lamp(down), 127);

    // ▼: inside All, a fader a light in the layer's order; LY on the display.
    QSignalSpy chip(bt, &BoardTransport::chipChanged);
    QVERIFY(xtKey(xt, 97));
    settle();
    // The footer chip is told (bench walk XB15, 12-20: it kept "layers 1-2").
    QVERIFY(!chip.isEmpty() && chip.last().at(0).toUInt() == u);
    QCOMPARE(bt->level(u), Lv::Layer);
    QCOMPARE(bt->openLayer(u), layer1);
    QCOMPARE(bt->stripFixture(u, 0), dim1);
    QCOMPARE(bt->stripFixture(u, 1), dim2);
    QCOMPARE(bt->stripFixture(u, 2), ShowTree::invalidId());
    QCOMPARE(xt.lamp(75u), int(BoardTransport::mcuSegment(QLatin1Char('L'))));
    QCOMPARE(xt.lamp(74u), int(BoardTransport::mcuSegment(QLatin1Char('Y'))));
    QVERIFY2(bt->chipText(u).contains(QStringLiteral("lights 1-2")), qPrintable(bt->chipText(u)));
    QStringList upper = xtStripLine(m_stub, 0);
    QVERIFY2(upper.value(0) == QLatin1String("Dim") && upper.value(1) == QLatin1String("Dim 2") && upper.value(2).isEmpty(),
             qPrintable(upper.join(QLatin1Char('|'))));
    QStringList lower = xtStripLine(m_stub, 1);
    QVERIFY2(lower.value(0) == QLatin1String("100%") && lower.value(1) == QLatin1String("100%"),
             qPrintable(lower.join(QLatin1Char('|'))));
    QCOMPARE(xtStripColours(m_stub).mid(0, 3), QList<int>({ 7, 7, 0 }));
    QCOMPARE(xt.lamp(up), 127);
    QCOMPARE(xt.lamp(128u + kXtMute1), 0);          // MUTE and SOLO have no job inside a layer

    // Fader 2 (picked up at the top) to a quarter: Dim 2 alone, pending.
    QVERIFY(xt.set(QStringLiteral("#4609"), 127));
    QVERIFY(xt.set(QStringLiteral("#4609"), 32));
    settle();
    int level = -1;
    QVERIFY2(bce->pendingFixtureLevel(dim2, &level), qPrintable(lastSaid(said)));
    QVERIFY2(qAbs(level - 64) <= 2, qPrintable(QString::number(level)));
    QVERIFY(!bce->pendingFixtureLevel(dim1, nullptr));
    QCOMPARE(bt->stripState(u, 0), S::Own);
    QCOMPARE(bt->stripState(u, 1), S::Changed);
    lower = xtStripLine(m_stub, 1);
    QVERIFY2(lower.value(1).endsWith(QLatin1Char('*')), qPrintable(lower.join(QLatin1Char('|'))));
    QCOMPARE(xtStripColours(m_stub).value(1), 2);

    // ▶ ▶: light to light, the selection follows; Dim 2's SEL lit, its lower line inverted.
    QVERIFY(xtKey(xt, 99));
    QCOMPARE(m_doc->programmerSelection(), QList<quint32>({ dim1 }));
    QVERIFY(xtKey(xt, 99));
    QCOMPARE(m_doc->programmerSelection(), QList<quint32>({ dim2 }));
    settle();
    bt->refreshAll();
    settle();
    QVERIFY(bt->stripSelected(u, 1));
    QCOMPARE(xt.lamp(128u + kXtSel1 + 1), 1);
    QCOMPARE(xtStripColours(m_stub).value(1), 2);
    QVERIFY2(xtStripLine(m_stub, 1).value(1).startsWith(QLatin1Char('>')), qPrintable(xtStripLine(m_stub, 1).join(QLatin1Char('|'))));
    QCOMPARE(xt.lamp(right), 0);                     // no light past Dim 2

    // ENTER: Dim 2's level kept as its exception in cue 1, one step.
    const int steps = st->undoSteps().size();
    QVERIFY(xtKey(xt, kXtEnter));
    settle();
    QCOMPARE(st->undoSteps().size(), steps + 1);
    int child = -1;
    for (const ShowTree::Layer &l : st->cue(c1)->layers)
        if (l.parent == layer1 && l.target.fixtures == QList<quint32>({ dim2 }))
            if (const ShowTree::Look *look = l.look(ShowTree::KeyDimmer))
                if (const QLCPalette *p = m_doc->palette(look->palettes.value(0, ShowTree::invalidId())))
                    child = p->values().value(0).toInt();
    QVERIFY2(qAbs(child - 64) <= 2, qPrintable(QString::number(child)));
    QVERIFY(!bce->pendingFixtureLevel(dim2, nullptr));

    // ▲: back to the cue's layers, ST; Dim 2's own value stays inside All, no strip of its own.
    QVERIFY(xtKey(xt, 96));
    settle();
    QCOMPARE(bt->level(u), Lv::Cue);
    QCOMPARE(xt.lamp(75u), int(BoardTransport::mcuSegment(QLatin1Char('S'))));
    QCOMPARE(bt->stripLayer(u, 0), layer1);
    for (int i = 1; i < 8; ++i)
        if (bt->stripLayer(u, i) != ShowTree::invalidId())
        {
            const ShowTree::Layer *sl = st->cue(c1)->layer(bt->stripLayer(u, i));
            QVERIFY2(sl == nullptr || sl->parent != layer1, qPrintable(QStringLiteral("strip %1 is All's child").arg(i + 1)));
        }
    QCOMPARE(xt.lamp(up), 0);
    // ▼ again, then the jog to cue 2: back to its layers.
    QVERIFY(xtKey(xt, 97));
    QCOMPARE(bt->level(u), Lv::Layer);
    QVERIFY(xt.cc(1, 60, 1));
    settle();
    QCOMPARE(bt->editCue(), c2);
    QCOMPARE(bt->level(u), Lv::Cue);
}

void SurfaceSim_Test::theXTouchMixesALayersColourOnItsFaders()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    BoardCueEdit *bce = m_doc->programmer()->boardCueEdit();
    using S = BoardTransport::StripState;
    using Lv = BoardTransport::Level;
    // Washes: an RGB par in Red, a second layer of cue 1.
    Fixture *wash = new Fixture(m_doc);
    wash->setName(QStringLiteral("Wash"));
    QLCFixtureDef *def = wash->genericRGBPanelDef(1, Fixture::RGB, false);
    wash->setFixtureDefinition(def, wash->genericRGBPanelMode(def, Fixture::RGB, false, 100, 100));
    wash->setUniverse(0);
    wash->setAddress(10);
    m_doc->addFixture(wash);
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName(QStringLiteral("Washes"));
    m_doc->addFixtureGroup(g);
    g->assignFixture(wash->id());
    QLCPalette *red = new QLCPalette(QLCPalette::Color, m_doc);
    red->setName(QStringLiteral("Red"));
    red->setValues({ QLCPalette::colorToString(Qt::red, Qt::black) });
    m_doc->addPalette(red);
    const ShowTree::CueList *list = st->cueList(m_doc->controlMap()->runTabList());
    QVERIFY(list != nullptr);
    const quint32 c1 = list->cues.at(0).id;
    ShowTree::Target t;
    t.groups << g->id();
    const quint32 washes = st->addLayer(c1, t);
    QVERIFY(st->setLayerLook(c1, washes, st->lookForPalette(red->id())));
    quint32 open = ShowTree::invalidId();
    BoardTransport::EditHandler h;
    h.showCue = [st](quint32 cueId) { st->pickCue(cueId); };
    h.openLayer = [&open, bce, st](quint32 cueId, quint32 layerId) {
        open = layerId;
        const ShowTree::Cue *c = st->cue(cueId);
        const ShowTree::Layer *l = c != nullptr ? c->layer(layerId) : nullptr;
        bce->setOpenLayer(cueId, l != nullptr ? l->target : ShowTree::Target());
    };
    h.openLayerId = [&open]() { return open; };
    bt->setEditHandler(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearEditHandler(); });
    QSignalSpy said(bt, &BoardTransport::said);
    const quint32 down = 128 + 97;

    QVERIFY(xtKey(xt, kXtAudio));
    st->pickCue(c1);
    settle();
    // ▶ until Washes is open, ▼ into it: its one light on fader 1.
    for (int i = 0; i < 4 && open != washes; ++i)
        QVERIFY(xtKey(xt, 99));
    QCOMPARE(open, washes);
    QVERIFY(xtKey(xt, 97));
    settle();
    QCOMPARE(bt->level(u), Lv::Layer);
    QCOMPARE(bt->stripFixture(u, 0), wash->id());
    bt->refreshAll();
    settle();
    QCOMPARE(xt.lamp(down), 127);       // a colour to go into
    // ▼: its colour on the faders, R G B; CO on the display.
    QVERIFY(xtKey(xt, 97));
    settle();
    QCOMPARE(bt->level(u), Lv::Colour);
    QCOMPARE(bt->colourParts(u), QList<int>({ 0, 1, 2 }));
    QCOMPARE(xt.lamp(75u), int(BoardTransport::mcuSegment(QLatin1Char('C'))));
    QCOMPARE(xt.lamp(74u), int(BoardTransport::mcuSegment(QLatin1Char('O'))));
    QStringList upper = xtStripLine(m_stub, 0);
    QVERIFY2(upper.mid(0, 4) == QStringList({ "Red", "Green", "Blue", "" }), qPrintable(upper.join(QLatin1Char('|'))));
    QStringList lower = xtStripLine(m_stub, 1);
    QVERIFY2(lower.value(0) == QLatin1String("100%") && lower.value(1) == QLatin1String("0%")
                 && lower.value(2) == QLatin1String("0%"),
             qPrintable(lower.join(QLatin1Char('|'))));
    // The chip names the layer (it read "Show Tree ·  · colour", 2027-01-02).
    QVERIFY2(bt->chipText(u).contains(g->name() + QStringLiteral(" · colour")), qPrintable(bt->chipText(u)));
    QCOMPARE(xt.lamp(down), 0);
    // Blue up from 0 (picked up at the bottom) to half: pending, green.
    QVERIFY(xt.set(QStringLiteral("#8705"), 0));
    QVERIFY(xt.set(QStringLiteral("#8705"), 64));
    settle();
    int v = -1;
    QVERIFY2(bce->pendingColourPart(wash->id(), 2, &v), qPrintable(lastSaid(said)));
    QVERIFY2(qAbs(v - 128) <= 2, qPrintable(QString::number(v)));
    QCOMPARE(bt->stripState(u, 2), S::Changed);
    QCOMPARE(bt->stripState(u, 0), S::Own);
    lower = xtStripLine(m_stub, 1);
    QVERIFY2(lower.value(2).endsWith(QLatin1Char('*')), qPrintable(lower.join(QLatin1Char('|'))));
    // ENTER: one Colour look on Washes, red and half blue.
    const int steps = st->undoSteps().size();
    QVERIFY(xtKey(xt, kXtEnter));
    settle();
    QCOMPARE(st->undoSteps().size(), steps + 1);
    const ShowTree::Look *look = st->cue(c1)->layer(washes)->look(ShowTree::KeyColour);
    QVERIFY(look != nullptr && !look->palettes.isEmpty());
    const QLCPalette *mix = m_doc->palette(look->palettes.first());
    QVERIFY(mix != nullptr);
    QColor rgb, wauv;
    QLCPalette::stringToColor(mix->value().toString(), rgb, wauv);
    QCOMPARE(rgb.red(), 255);
    QCOMPARE(rgb.green(), 0);
    QVERIFY2(qAbs(rgb.blue() - 128) <= 2, qPrintable(mix->value().toString()));
    // ▲ ▲: the lights, then the cue's layers.
    QVERIFY(xtKey(xt, 96));
    QCOMPARE(bt->level(u), Lv::Layer);
    QVERIFY(xtKey(xt, 96));
    QCOMPARE(bt->level(u), Lv::Cue);
}

void SurfaceSim_Test::theRealXTouchStreamRidesAColourOnlyLightInsideALayer()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    BoardCueEdit *bce = m_doc->programmer()->boardCueEdit();
    using S = BoardTransport::StripState;
    using Lv = BoardTransport::Level;
    // Washes, as on the owner's show: RGB lights with no dimmer, Blue at 47% (121).
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName(QStringLiteral("Washes"));
    m_doc->addFixtureGroup(g);
    QList<Fixture *> washes;
    for (int i = 0; i < 2; ++i)
    {
        Fixture *w = new Fixture(m_doc);
        w->setName(QStringLiteral("T%1-SW").arg(i + 1));
        QLCFixtureDef *def = w->genericRGBPanelDef(1, Fixture::RGB, false);
        w->setFixtureDefinition(def, w->genericRGBPanelMode(def, Fixture::RGB, false, 100, 100));
        w->setUniverse(0);
        w->setAddress(20 + 3 * quint32(i));
        m_doc->addFixture(w);
        QVERIFY(!w->hasDimmer());
        g->assignFixture(w->id());
        washes << w;
    }
    const quint32 w1 = washes.at(0)->id(), w2 = washes.at(1)->id();
    QLCPalette *blue = new QLCPalette(QLCPalette::Color, m_doc);
    blue->setName(QStringLiteral("Blue"));
    blue->setValues({ QLCPalette::colorToString(Qt::blue, Qt::black) });
    m_doc->addPalette(blue);
    QLCPalette *dim = new QLCPalette(QLCPalette::Dimmer, m_doc);
    dim->setName(QStringLiteral("47%"));
    dim->setValue(121);
    m_doc->addPalette(dim);
    const ShowTree::CueList *list = st->cueList(m_doc->controlMap()->runTabList());
    QVERIFY(list != nullptr);
    const quint32 c1 = list->cues.at(0).id;
    ShowTree::Target t;
    t.groups << g->id();
    const quint32 layer = st->addLayer(c1, t);
    QVERIFY(st->setLayerLook(c1, layer, st->lookForPalette(blue->id())));
    QVERIFY(st->setLayerLook(c1, layer, st->lookForPalette(dim->id())));
    quint32 open = ShowTree::invalidId();
    BoardTransport::EditHandler h;
    h.showCue = [st](quint32 cueId) { st->pickCue(cueId); };
    h.openLayer = [&open, bce, st](quint32 cueId, quint32 layerId) {
        open = layerId;
        const ShowTree::Cue *c = st->cue(cueId);
        const ShowTree::Layer *l = c != nullptr ? c->layer(layerId) : nullptr;
        bce->setOpenLayer(cueId, l != nullptr ? l->target : ShowTree::Target());
    };
    h.openLayerId = [&open]() { return open; };
    bt->setEditHandler(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearEditHandler(); });
    QSignalSpy said(bt, &BoardTransport::said);
    // What the board sent, byte for byte (the board log's IN lines).
    auto board = [&xt](std::initializer_list<const char *> lines) {
        for (const char *hex : lines)
            if (!xt.raw(QByteArray::fromHex(hex)))
                return false;
        return true;
    };
    const SurfaceLayout l = SurfaceLayout::forProfile(QStringLiteral("Behringer X-Touch"));
    const quint32 fader1 = l.strips().faders.at(0);
    auto out = [this](quint32 fid, int type) {
        dimLevel(m_doc);    // a few frames
        const Fixture *f = m_doc->fixture(fid);
        const quint32 ch = f->address() + f->channelNumber(type, QLCChannel::MSB);
        QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
        const int v = ua.isEmpty() ? -1 : int(uchar(ua.first()->preGMValues().at(int(ch))));
        m_doc->inputOutputMap()->releaseUniverses(false);
        return v;
    };

    QVERIFY(xtKey(xt, kXtAudio));
    st->pickCue(c1);
    settle();
    for (int i = 0; i < 4 && open != layer; ++i)
        QVERIFY(xtKey(xt, 99));
    QCOMPARE(open, layer);
    QVERIFY(xtKey(xt, 97));
    settle();
    QCOMPARE(bt->level(u), Lv::Layer);
    QCOMPARE(bt->stripFixture(u, 0), w1);
    QVERIFY2(xtStripLine(m_stub, 1).value(0) == QLatin1String("47%"), qPrintable(xtStripLine(m_stub, 1).join(QLatin1Char('|'))));
    QCOMPARE(out(w1, QLCChannel::Blue), 121);

    /* 08:58:03: both faders touched (each reports where its motor put it),
       fader 1 pushed up 7744 -> 11520 in the board's own steps, let go. */
    xt.takeOutput();
    QVERIFY(board({ "90687f", "e0403c", "90697f", "e1403c", "e0403e", "e0403f", "e00041", "e04043",
                    "e00047", "e0004b", "e0404e", "e04051", "e00054", "e00056", "e04057", "e00059",
                    "e0005a", "e0005a", "e0005a" }));
    int level = -1;
    QVERIFY2(bce->pendingFixtureLevel(w1, &level), qPrintable(lastSaid(said)));
    QCOMPARE(level, 180);                                   // 11520 of 16383
    QVERIFY(!bce->pendingFixtureLevel(w2, nullptr));        // a hand resting on fader 2 changes nothing
    QCOMPARE(bt->stripState(u, 0), S::Changed);
    QCOMPARE(bt->stripState(u, 1), S::Own);
    QVERIFY2(xtStripLine(m_stub, 1).value(0).endsWith(QLatin1Char('*')), qPrintable(xtStripLine(m_stub, 1).join(QLatin1Char('|'))));
    // On stage: the light's blue at its new level (the level scales its colour), the other as it was.
    QCOMPARE(out(w1, QLCChannel::Blue), 180);
    QCOMPARE(out(w2, QLCChannel::Blue), 121);
    QVERIFY(board({ "806900", "806800" }));
    // Let go: the motor is sent where the hand left it, never back to 121.
    const QList<int> motor = sentTo(xt, fader1);
    QVERIFY2(!motor.isEmpty() && motor.last() == 180,
             qPrintable(QStringLiteral("fader 1's motor: %1").arg(motor.isEmpty() ? -1 : motor.last())));

    // ENTER: kept as T1-SW's own Dimmer in this cue; its colour stays the layer's.
    QVERIFY(board({ "90537f", "805300" }));
    int kept = -1;
    for (const ShowTree::Layer &cl : st->cue(c1)->layers)
        if (cl.parent == layer && cl.target.fixtures == QList<quint32>({ w1 }))
            if (const ShowTree::Look *look = cl.look(ShowTree::KeyDimmer))
                if (const QLCPalette *p = m_doc->palette(look->palettes.value(0, ShowTree::invalidId())))
                    kept = p->values().value(0).toInt();
    QCOMPARE(kept, 180);
    QCOMPARE(out(w1, QLCChannel::Blue), 180);

    // 09:00:53: ENTER with nothing to store says so, in the footer and the Board Log, and its lamp lights.
    xt.takeOutput();
    QVERIFY(board({ "90537f" }));
    QVERIFY2(lastSaid(said).contains(QStringLiteral("nothing to store")), qPrintable(lastSaid(said)));
    const QString log = m_doc->surfaceSetup()->boardLog()->text(u);
    QVERIFY2(log.contains(QStringLiteral("Store: nothing to store")), qPrintable(log.right(400)));
    QVERIFY2(xt.lamp(128u + kXtEnter) > 0, qPrintable(QString::number(xt.lamp(128u + kXtEnter))));
    QVERIFY(board({ "805300" }));

    /* 09:02:15: SEL 1 picks T2-SW... here T1-SW, ▼ into its colour: the
       faders show the colour itself (Blue full), not the dimmed output. */
    QVERIFY(board({ "90187f", "801800", "90617f", "806100" }));
    QCOMPARE(bt->level(u), Lv::Colour);
    QStringList lower = xtStripLine(m_stub, 1);
    QVERIFY2(lower.value(0) == QLatin1String("0%") && lower.value(1) == QLatin1String("0%")
                 && lower.value(2) == QLatin1String("100%"),
             qPrintable(lower.join(QLatin1Char('|'))));
    // Bench XB19 (owner, 12-21): each part's strip lit in its own colour: red, green, blue.
    QCOMPARE(xtStripColours(m_stub).mid(0, 4), QList<int>({ 1, 2, 4, 0 }));
    // 09:02:23: a hand on Green, where its motor put it: nothing changes.
    QVERIFY(board({ "90697f", "e10000" }));
    QVERIFY(!bce->hasPending());
    QCOMPARE(bt->stripState(u, 0), S::Own);
    QCOMPARE(bt->stripState(u, 2), S::Own);
    QVERIFY(board({ "806900" }));
    // 09:02:26: Blue pulled down to 9216: only Blue changes; Red and Green stay as shown.
    QVERIFY(board({ "906a7f", "e2407f", "e2007c", "e20076", "e2406d", "e20064", "e2405a", "e20052",
                    "e2004b", "e20048", "806a00" }));
    int v = -1;
    QVERIFY(bce->pendingColourPart(w1, 2, &v));
    QCOMPARE(v, 144);                                       // 9216 of 16383
    QVERIFY(bce->pendingColourPart(w1, 0, &v));
    QCOMPARE(v, 0);
    QCOMPARE(bt->stripState(u, 0), S::Own);
    QCOMPARE(bt->stripState(u, 1), S::Own);
    QCOMPARE(bt->stripState(u, 2), S::Changed);
    // Changed shows as the star; the strip stays blue.
    QVERIFY2(xtStripLine(m_stub, 1).value(2).endsWith(QLatin1Char('*')), qPrintable(xtStripLine(m_stub, 1).join(QLatin1Char('|'))));
    QCOMPARE(xtStripColours(m_stub).mid(0, 3), QList<int>({ 1, 2, 4 }));
    QCOMPARE(int(BoardTransport::xtouchPartColour(3)), 7);
    QCOMPARE(int(BoardTransport::xtouchPartColour(5)), 5);
    // On stage: the new blue, still scaled by the light's level (180 kept).
    QCOMPARE(out(w1, QLCChannel::Blue), qRound(144 * 180 / 255.0));
}

/* The owner, 12-22: a curtain layer's strip was dark, its name unreadable, as
   if the board were broken. A layer with nothing to ride is lit magenta with
   its name, and its lower line says why; a strip with no layer stays dark. */
void SurfaceSim_Test::aLayerWithNothingToRideIsLitAndSaysWhy()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    using S = BoardTransport::StripState;
    // A curtain machine: one channel, neither a dimmer nor a colour.
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer(QStringLiteral("Test"));
    def->setModel(QStringLiteral("Curtain Track"));
    QLCChannel *travel = new QLCChannel();
    travel->setName(QStringLiteral("Travel"));
    travel->setGroup(QLCChannel::Effect);
    def->addChannel(travel);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName(QStringLiteral("1 Channel"));
    mode->insertChannel(travel, 0);
    def->addMode(mode);
    Fixture *curtain = new Fixture(m_doc);
    curtain->setName(QStringLiteral("Curtain"));
    curtain->setFixtureDefinition(def, mode);
    curtain->setUniverse(0);
    curtain->setAddress(20);
    m_doc->addFixture(curtain);
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName(QStringLiteral("Curtain"));
    m_doc->addFixtureGroup(g);
    g->assignFixture(curtain->id());
    const ShowTree::CueList *list = st->cueList(m_doc->controlMap()->runTabList());
    QVERIFY(list != nullptr);
    const quint32 c1 = list->cues.at(0).id;
    ShowTree::Target t;
    t.groups << g->id();
    const quint32 layer = st->addLayer(c1, t, QStringLiteral("Curtain"));
    QVERIFY(layer != ShowTree::invalidId());
    quint32 open = ShowTree::invalidId();
    BoardTransport::EditHandler h;
    h.showCue = [st](quint32 cueId) { st->pickCue(cueId); };
    h.openLayer = [&open](quint32, quint32 layerId) { open = layerId; };
    h.openLayerId = [&open]() { return open; };
    bt->setEditHandler(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearEditHandler(); });
    QSignalSpy said(bt, &BoardTransport::said);

    QVERIFY(xtKey(xt, kXtAudio));
    st->pickCue(c1);
    settle();
    bt->refreshAll();
    settle();
    int c = -1;
    for (int i = 0; i < 8; ++i)
        if (bt->stripLayer(u, i) == layer)
            c = i;
    QVERIFY(c >= 0);
    QCOMPARE(bt->stripState(u, c), S::Nothing);
    QCOMPARE(xtStripLine(m_stub, 0).value(c), QStringLiteral("Curtai"));
    QCOMPARE(xtStripLine(m_stub, 1).value(c), QStringLiteral("NoDim"));
    QCOMPARE(xtStripColours(m_stub).value(c), 5);
    // A strip with no layer: dark and blank.
    QCOMPARE(bt->stripState(u, 7), S::Spare);
    QCOMPARE(xtStripColours(m_stub).value(7), 0);
    QVERIFY(xtStripLine(m_stub, 1).value(7).isEmpty());

    // Its fader rides nothing, and the footer says why.
    said.clear();
    QVERIFY(xt.set(QStringLiteral("#%1").arg(513 + 4096 * c), 64));
    QVERIFY(!m_doc->controlMap()->layerRides()->hasRides());
    QVERIFY2(lastSaid(said).contains(QStringLiteral("no dimmer")), qPrintable(lastSaid(said)));

    // Selected: ">" before the whole word, still lit.
    QVERIFY(xtKey(xt, kXtSel1 + c));
    settle();
    bt->refreshAll();
    settle();
    QCOMPARE(xtStripLine(m_stub, 1).value(c), QStringLiteral(">NoDim"));
    QCOMPARE(xtStripColours(m_stub).value(c), 5);

    // Released in cue 1: still nothing to ride, for the same reason.
    QVERIFY(st->setLayerRelease(c1, layer, true));
    settle();
    bt->refreshAll();
    settle();
    QCOMPARE(bt->stripState(u, c), S::Nothing);
    QCOMPARE(xtStripLine(m_stub, 1).value(c), QStringLiteral(">NoDim"));
}

void SurfaceSim_Test::aReleasedLayerIsLitAndRidesInItsCue()
{
    /* The owner, 12-23 (Build ▸ 0.0.1 Setup on dink): the cue's released
       layers -- Spots, USTs, Steps, AT-W-ALL... -- were dark on the
       X-Touch, the rest lit. A layer released in a cue plays in that cue
       (D7: it is dropped after it), so its strip is lit, shows its level
       and its fader rides it. */
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    using S = BoardTransport::StripState;
    const ShowTree::CueList *list = st->cueList(m_doc->controlMap()->runTabList());
    QVERIFY(list != nullptr && !list->cues.isEmpty());
    const quint32 c1 = list->cues.at(0).id;
    quint32 open = ShowTree::invalidId();
    BoardTransport::EditHandler h;
    h.showCue = [st](quint32 cueId) { st->pickCue(cueId); };
    h.openLayer = [&open](quint32, quint32 layerId) { open = layerId; };
    h.openLayerId = [&open]() { return open; };
    bt->setEditHandler(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearEditHandler(); });
    QVERIFY(xtKey(xt, kXtAudio));
    st->pickCue(c1);
    settle();
    bt->refreshAll();
    settle();
    // The cue's first layer (All, its dimmer): lit, as before.
    const int c = 0;
    const quint32 layer = bt->stripLayer(u, c);
    QVERIFY(layer != ShowTree::invalidId());
    QCOMPARE(bt->stripState(u, c), S::Own);

    QVERIFY(st->setLayerRelease(c1, layer, true));
    QVERIFY(st->cue(c1)->layer(layer)->release);
    settle();
    bt->refreshAll();
    settle();
    QCOMPARE(bt->stripLayer(u, c), layer);
    QCOMPARE(bt->stripState(u, c), S::Own);
    QCOMPARE(xtStripColours(m_stub).value(c), 7);       // white, as any own layer
    QVERIFY2(xtStripLine(m_stub, 1).value(c).endsWith(QLatin1Char('%')),
             qPrintable(xtStripLine(m_stub, 1).join(QLatin1Char('|'))));
    // Its fader rides it: the board's move is a pick-up, not "nothing to ride".
    QSignalSpy said(bt, &BoardTransport::said);
    QVERIFY(xt.set(QStringLiteral("#%1").arg(513 + 4096 * c), 64));
    settle();
    QVERIFY2(!lastSaid(said).contains(QStringLiteral("no dimmer")) && !lastSaid(said).contains(QStringLiteral("not in this cue")),
             qPrintable(lastSaid(said)));
    QVERIFY(m_doc->controlMap()->layerRides()->ride(layer, 64, UINT_MAX, 0));
    settle();
    QVERIFY(m_doc->controlMap()->layerRides()->hasRides());
    bt->refreshAll();
    settle();
    QCOMPARE(bt->stripState(u, c), S::Changed);
}

void SurfaceSim_Test::aCuesHitsAreYellowStripsAfterItsLayers()
{
    /* The owner, 12-24: "in show tree.. should hits get a fader when paged
       over? like so it can be selected and descended on .. probably a
       different color strip (yellow?)", and "would solo also fire it by it
       self? and mute cut it out in the moment?" A cue's hits come after its
       layers, yellow, "H1 Stab" over "100%"; SEL picks, SEL again or ▼ goes in, ▲ back;
       the fader sets the hit's level without firing it, ENTER stores it;
       SOLO fires it alone, MUTE cuts it and keeps it from firing. */
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    using S = BoardTransport::StripState;
    const ShowTree::CueList *list = st->cueList(m_doc->controlMap()->runTabList());
    QVERIFY(list != nullptr && !list->cues.isEmpty());
    const quint32 c1 = list->cues.at(0).id;
    const int layers = int(list->cues.at(0).layers.size());
    QVERIFY(layers >= 1 && layers < 7);
    // A hit of cue 1 lighting what its first layer lights.
    const ShowTree::Target t = list->cues.at(0).layers.first().target;
    QList<quint32> cueLayers;      // read now: a store moves the list
    for (const ShowTree::Layer &l : list->cues.at(0).layers)
        cueLayers << l.id;
    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer, m_doc);
    full->setName(QStringLiteral("Hit full"));
    full->setValue(255);
    m_doc->addPalette(full);
    const quint32 hit = st->addHit(ShowTree::HitScope::Cue, c1, QStringLiteral("Stab"));
    QVERIFY(hit != ShowTree::invalidId());
    st->setLayerLook(hit, st->addLayer(hit, t), st->lookForPalette(full->id()));
    Function *f = m_doc->function(st->lookFunction(hit));
    QVERIFY(f != nullptr);
    BoardTransport::EditHandler h;
    h.showCue = [st](quint32 cueId) { st->pickCue(cueId); };
    bt->setEditHandler(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearEditHandler(); });
    QVERIFY(xtKey(xt, kXtAudio));
    st->pickCue(c1);
    settle();
    bt->refreshAll();
    settle();
    const int hs = layers;                  // the hit's strip: right after the layers
    QCOMPARE(bt->stripLayer(u, hs), ShowTree::invalidId());
    QCOMPARE(bt->stripHit(u, hs), hit);
    QCOMPARE(bt->stripState(u, hs), S::Hit);
    QCOMPARE(xtStripColours(m_stub).value(hs), 3);      // yellow
    QCOMPARE(int(BoardTransport::xtouchColour(S::Hit, false)), 3);
    QVERIFY2(xtStripLine(m_stub, 0).value(hs).contains(QStringLiteral("Stab")), qPrintable(xtStripLine(m_stub, 0).value(hs)));
    QCOMPARE(xtStripLine(m_stub, 1).value(hs).trimmed(), QStringLiteral("100%"));
    QCOMPARE(bt->hitLevel(hit), 255);
    QCOMPARE(xt.lamp(128u + kXtSel1 + hs), 127);        // SEL, MUTE, SOLO: live
    QCOMPARE(xt.lamp(128u + kXtMute1 + hs), 127);
    QCOMPARE(xt.lamp(128u + kXtSolo1 + hs), 127);

    // The fader: the level set, never fired; ENTER stores it.
    QVERIFY(xt.set(QStringLiteral("#%1").arg(513 + 4096 * hs), 32));
    settle();
    QVERIFY(bt->hasHitRides());
    const int set = bt->hitLevel(hit);
    QVERIFY2(set > 0 && set < 200, qPrintable(QString::number(set)));
    QVERIFY(!f->isRunning());
    bt->refreshAll();
    settle();
    QCOMPARE(bt->stripState(u, hs), S::Changed);
    QVERIFY2(xtStripLine(m_stub, 1).value(hs).trimmed().endsWith(QLatin1Char('*')),
             qPrintable(xtStripLine(m_stub, 1).value(hs)));
    QCOMPARE(xt.lamp(128u + kXtEnter), 1);              // something to store
    QVERIFY(xtKey(xt, kXtEnter));
    settle();
    QVERIFY(!bt->hasHitRides());
    QVERIFY(!f->isRunning());
    QCOMPARE(bt->hitLevel(hit), set);                   // stored in the hit
    QCOMPARE(bt->stripState(u, hs), S::Hit);
    // CANCEL lets a set level go.
    QVERIFY(xt.set(QStringLiteral("#%1").arg(513 + 4096 * hs), 40));
    settle();
    QVERIFY(bt->hasHitRides());
    QVERIFY(xtKey(xt, kXtCancel));
    settle();
    QVERIFY(!bt->hasHitRides());
    QCOMPARE(bt->hitLevel(hit), set);

    // SOLO: the hit alone, the cue's layers muted while it plays.
    QVERIFY(st->previewedCue() == c1);
    QVERIFY(xtKey(xt, kXtSolo1 + hs));
    settle();
    QTRY_VERIFY((m_doc->masterTimer()->timerTick(), f->isRunning()));
    for (quint32 l : std::as_const(cueLayers))
        QVERIFY(st->isPreviewMuted(c1, l));
    QCOMPARE(xt.lamp(128u + kXtSolo1 + hs), 1);
    QVERIFY(xtKey(xt, kXtSolo1 + hs));                  // again: the whole cue
    settle();
    m_doc->masterTimer()->timerTick();
    QTRY_VERIFY((m_doc->masterTimer()->timerTick(), !f->isRunning()));
    for (quint32 l : std::as_const(cueLayers))
        QVERIFY(!st->isPreviewMuted(c1, l));

    // MUTE: cut at once, and nothing fires while it is lit.
    QVERIFY(st->fireHitOverPreview(hit));
    QTRY_VERIFY((m_doc->masterTimer()->timerTick(), f->isRunning()));
    QVERIFY(xtKey(xt, kXtMute1 + hs));
    settle();
    m_doc->masterTimer()->timerTick();
    QTRY_VERIFY((m_doc->masterTimer()->timerTick(), !f->isRunning()));
    QVERIFY(st->isPreviewHitMuted(hit));
    QCOMPARE(bt->stripState(u, hs), S::Muted);
    QVERIFY(st->pressHit(hit));
    m_doc->masterTimer()->timerTick();
    settle();
    QVERIFY(!f->isRunning());
    QVERIFY(xtKey(xt, kXtMute1 + hs));
    settle();
    QVERIFY(!st->isPreviewHitMuted(hit));

    // SEL picks, SEL again goes in: the hit's layers on the strips; ▲ back.
    QVERIFY(xtKey(xt, kXtSel1 + hs));
    settle();
    QCOMPARE(xt.lamp(128u + kXtSel1 + hs), 1);
    QCOMPARE(bt->editCue(), c1);
    QVERIFY(xtKey(xt, kXtSel1 + hs));
    settle();
    QCOMPARE(bt->editCue(), hit);
    QVERIFY(!f->isRunning() || st->firedHits().isEmpty());
    QCOMPARE(bt->stripHit(u, 0), ShowTree::invalidId());
    QVERIFY(bt->stripLayer(u, 0) != ShowTree::invalidId());     // the hit's own layer
    QVERIFY(xtKey(xt, 96));                                      // ▲
    settle();
    QCOMPARE(bt->editCue(), c1);
    QCOMPARE(bt->stripHit(u, hs), hit);
    QCOMPARE(xt.lamp(128u + kXtSel1 + hs), 1);                   // still picked
    QVERIFY(xtKey(xt, 97));                                      // ▼ goes in too
    settle();
    QCOMPARE(bt->editCue(), hit);

    // Operate: an edit, refused as the layers' are.
    st->pickCue(c1);
    settle();
    m_doc->setMode(Doc::Operate);
    settle();
    QSignalSpy said(bt, &BoardTransport::said);
    QVERIFY(xtKey(xt, kXtSolo1 + hs));
    settle();
    QVERIFY(!f->isRunning());
    QVERIFY2(lastSaid(said).contains(QStringLiteral("Design only")), qPrintable(lastSaid(said)));
    m_doc->setMode(Doc::Design);
    settle();
}

void SurfaceSim_Test::aCueWithFewerStripsComesBackToItsFirstBank()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    const ShowTree::CueList *list = st->cueList(m_doc->controlMap()->runTabList());
    QVERIFY(list != nullptr && list->cues.size() >= 2);
    const quint32 c1 = list->cues.at(0).id, c2 = list->cues.at(1).id;
    const int own = int(list->cues.at(0).layers.size());
    // Cue 1's strips: its layers, then nine hits. Two banks; cue 2 has one.
    QList<quint32> hits;
    for (int i = 0; i < 9; ++i)
        hits << st->addHit(ShowTree::HitScope::Cue, c1, QStringLiteral("Hit %1").arg(i + 1));
    BoardTransport::EditHandler h;
    h.showCue = [st](quint32 cueId) { st->pickCue(cueId); };
    bt->setEditHandler(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearEditHandler(); });
    QVERIFY(xtKey(xt, kXtAudio));
    st->pickCue(c1);
    settle();
    bt->refreshAll();
    settle();
    const int kBankRight = 47, kBankLeft = 46;
    QCOMPARE(xt.lamp(128u + kBankRight), 127);
    QVERIFY(xtKey(xt, kBankRight));
    settle();
    QCOMPARE(bt->stripHit(u, 0), hits.at(8 - own));

    // Cue 2 picked on the screen: its strips, not eight blank ones.
    st->pickCue(c2);
    settle();
    bt->refreshAll();
    settle();
    QVERIFY(bt->stripLayer(u, 0) != ShowTree::invalidId());
    QVERIFY2(!xtStripLine(m_stub, 0).value(0).trimmed().isEmpty(), qPrintable(xtStripLine(m_stub, 0).join(QLatin1Char('|'))));
    QCOMPARE(xt.lamp(128u + kBankLeft), 0);
    // A cue as long as the last one keeps the bank.
    st->pickCue(c1);
    settle();
    QVERIFY(xtKey(xt, kBankRight));
    settle();
    st->pickCue(hits.first());
    settle();
    st->pickCue(c1);
    settle();
    bt->refreshAll();
    settle();
    QCOMPARE(bt->stripHit(u, 0), hits.at(8 - own));
    // The chip counts every strip, not the layers alone ("layers 9-1").
    QVERIFY2(bt->chipText(u).contains(QStringLiteral("9-%1").arg(own + 9)), qPrintable(bt->chipText(u)));
}

void SurfaceSim_Test::aStripFollowsALookThatComesUpLate()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    const ShowTree::CueList *list = st->cueList(m_doc->controlMap()->runTabList());
    QVERIFY(list != nullptr && !list->cues.isEmpty());
    const quint32 c1 = list->cues.at(0).id;
    BoardTransport::EditHandler h;
    h.showCue = [st](quint32 cueId) { st->pickCue(cueId); };
    bt->setEditHandler(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearEditHandler(); });
    QVERIFY(xtKey(xt, kXtAudio));
    settle();
    // A big show's first pick: its looks reach the stage after the first look at it.
    st->pickCue(c1);
    settle(250);
    QCOMPARE(xtStripLine(m_stub, 1).value(0).trimmed(), QStringLiteral("0%"));
    QCOMPARE(dimLevel(m_doc), 255);
    QTRY_COMPARE_WITH_TIMEOUT(xtStripLine(m_stub, 1).value(0).trimmed(), QStringLiteral("100%"), 2000);
}

void SurfaceSim_Test::aMutedLayersFaderKeepsItsPlace()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    const ShowTree::CueList *list = st->cueList(m_doc->controlMap()->runTabList());
    QVERIFY(list != nullptr && !list->cues.isEmpty());
    const quint32 c1 = list->cues.at(0).id;
    BoardTransport::EditHandler h;
    h.showCue = [st](quint32 cueId) { st->pickCue(cueId); };
    bt->setEditHandler(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearEditHandler(); });
    QVERIFY(xtKey(xt, kXtAudio));
    st->pickCue(c1);
    settle();
    QCOMPARE(dimLevel(m_doc), 255);         // (it ticks the engine: the stage is as it was till then)
    auto strip = [this]() { return xtStripLine(m_stub, 1).value(0).trimmed(); };
    QTRY_COMPARE_WITH_TIMEOUT(strip(), QStringLiteral("100%"), 2000);

    // What the strip says at every look, and where its motor is sent: nowhere.
    QSet<QString> read;
    auto watch = [&](int ms) {
        QElapsedTimer t;
        t.start();
        while (t.elapsed() < ms)
        {
            settle(20);
            read << strip();
        }
    };
    auto motor = [this]() {
        QList<int> out;
        for (const auto &f : std::as_const(m_stub->m_feedback))
            if (f.first == 513u)
                out << int(f.second);
        return out;
    };
    auto stayed = [&]() {
        return read == QSet<QString>({ QStringLiteral("100%") }) && motor().isEmpty();
    };
    auto what = [&]() {
        QStringList m;
        for (int v : motor())
            m << QString::number(v);
        return QStringLiteral("read %1; motor sent %2").arg(QStringList(read.values()).join(QLatin1Char(' ')), m.join(QLatin1Char(' ')));
    };
    // MUTE, and again: dark, then back.
    m_stub->m_feedback.clear();
    QVERIFY(xtKey(xt, kXtMute1));
    QCOMPARE(dimLevel(m_doc), 0);
    watch(100);
    bt->refreshAll();                       // anything else that has the board read again
    watch(100);
    QVERIFY(xtKey(xt, kXtMute1));
    watch(300);                             // its lights not back yet
    QCOMPARE(dimLevel(m_doc), 255);
    watch(1500);
    QVERIFY2(stayed(), qPrintable(what()));
    // Another layer soloed, and again: the same.
    Fixture *side = new Fixture(m_doc);
    side->setName(QStringLiteral("Side"));
    side->setUniverse(0);
    side->setAddress(40);
    side->setChannels(1);
    QVERIFY(m_doc->addFixture(side));
    FixtureGroup *sides = new FixtureGroup(m_doc);
    sides->setName(QStringLiteral("Sides"));
    QVERIFY(m_doc->addFixtureGroup(sides));
    sides->assignFixture(side->id());
    ShowTree::Target t;
    t.groups << sides->id();
    const quint32 other = st->addLayer(c1, t);
    st->setLayerLook(c1, other, st->lookForPalette(m_doc->palettes().first()->id()));
    settle(200);
    QCOMPARE(dimLevel(m_doc), 255);
    read.clear();
    m_stub->m_feedback.clear();
    st->setPreviewSolo(c1, other);
    QCOMPARE(dimLevel(m_doc), 0);
    watch(100);
    bt->refreshAll();
    watch(100);
    st->setPreviewSolo(c1, ShowTree::invalidId());
    watch(300);
    QCOMPARE(dimLevel(m_doc), 255);
    watch(1500);
    QVERIFY2(stayed(), qPrintable(what()));
}

void SurfaceSim_Test::aMutedHitsKeySaysSo()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    ControlMap *cm = m_doc->controlMap();
    BoardTransport *bt = cm->transport();
    ShowTreeController *st = m_doc->showTree();
    const ShowTree::CueList *list = st->cueList(cm->runTabList());
    QVERIFY(list != nullptr && !list->cues.isEmpty());
    const quint32 c1 = list->cues.at(0).id;
    const int hs = int(list->cues.at(0).layers.size());
    const ShowTree::Target t = list->cues.at(0).layers.first().target;
    const quint32 full = m_doc->palettes().first()->id();
    const quint32 hit = st->addHit(ShowTree::HitScope::Cue, c1, QString());     // no name: "H1"
    st->setLayerLook(hit, st->addLayer(hit, t), st->lookForPalette(full));
    Function *f = m_doc->function(st->lookFunction(hit));
    QVERIFY(f != nullptr);
    BoardTransport::EditHandler h;
    h.showCue = [st](quint32 cueId) { st->pickCue(cueId); };
    bt->setEditHandler(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearEditHandler(); });
    QVERIFY(xtKey(xt, kXtAudio));
    st->pickCue(c1);
    settle();
    QCOMPARE(dimLevel(m_doc), 255);
    bt->refreshAll();
    settle();
    QCOMPARE(bt->stripHit(u, hs), hit);

    QSignalSpy said(bt, &BoardTransport::said);
    QSignalSpy fired(cm, &ControlMap::fired);
    QVERIFY(xtKey(xt, kXtMute1 + hs));
    settle();
    QVERIFY2(lastSaid(said).contains(QStringLiteral("H1 cut")) && !lastSaid(said).contains(QStringLiteral("H1 H1")),
             qPrintable(lastSaid(said)));
    // MARKER is the cue's first hit: nothing plays, and the footer doesn't say it does.
    QVERIFY(xtKey(xt, kXtMarker));
    settle();
    QVERIFY(!f->isRunning());
    QVERIFY2(lastSaid(fired).contains(QStringLiteral("muted")) && !lastSaid(fired).contains(QStringLiteral("is on")),
             qPrintable(lastSaid(fired)));
    // MUTE again: it plays, and says so.
    QVERIFY(xtKey(xt, kXtMute1 + hs));
    settle();
    fired.clear();
    QVERIFY(xt.noteOn(1, kXtMarker, 127));
    settle();
    QCOMPARE(dimLevel(m_doc), 255);
    QVERIFY(f->isRunning());
    QVERIFY2(lastSaid(fired).contains(QStringLiteral("is on")), qPrintable(lastSaid(fired)));
    QVERIFY(xt.noteOn(1, kXtMarker, 0));
    settle();
}

/* 0.7 review E4 (12-29): a hit's level tried on its fader and not stored
   stayed set when the selection moved on. The next ENTER, in whatever cue was
   open by then, wrote it into the hit of the cue left behind. As a layer's
   ride, it lets go with its cue, the board's mode and Design / Operate; ▼ into
   the hit is still its cue's. */
void SurfaceSim_Test::aHitsTriedLevelLetsGoWithItsCue()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    const ShowTree::CueList *list = st->cueList(m_doc->controlMap()->runTabList());
    QVERIFY(list != nullptr && list->cues.size() >= 2);
    const quint32 c1 = list->cues.at(0).id, c2 = list->cues.at(1).id;
    const int hs = int(list->cues.at(0).layers.size());     // the hit's strip: after the layers
    const ShowTree::Target t = list->cues.at(0).layers.first().target;
    const quint32 full = m_doc->palettes().first()->id();
    const quint32 hit = st->addHit(ShowTree::HitScope::Cue, c1, QStringLiteral("Stab"));
    st->setLayerLook(hit, st->addLayer(hit, t), st->lookForPalette(full));
    BoardTransport::EditHandler h;
    h.showCue = [st](quint32 cueId) { st->pickCue(cueId); };
    bt->setEditHandler(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearEditHandler(); });
    QVERIFY(xtKey(xt, kXtAudio));
    // The fader of the hit's strip, moved in cue 1: set, not stored.
    auto tryLevel = [&](int to) {
        if (st->editedCue() != c1)
            st->pickCue(c1);
        settle();
        if (bt->mode(u) != BoardTransport::ShowTree)
            xtKey(xt, kXtAudio);
        settle();
        xt.set(QStringLiteral("#%1").arg(513 + 4096 * hs), to);
        settle();
        return bt->stripHit(u, hs) == hit && bt->hasHitRides() && bt->hitLevel(hit) != 255;
    };
    QVERIFY(tryLevel(32));
    QSignalSpy said(bt, &BoardTransport::said);
    const int steps = int(st->undoSteps().size());

    // Cue 2 picked: let go, said, and ENTER there writes nothing.
    st->pickCue(c2);
    settle();
    QVERIFY(xtKey(xt, kXtEnter));
    settle();
    QCOMPARE(int(st->undoSteps().size()), steps);
    QCOMPARE(bt->hitLevel(hit), 255);
    QVERIFY(!bt->hasHitRides());
    QVERIFY2(lastSaid(said).contains(QStringLiteral("nothing to store")), qPrintable(lastSaid(said)));
    bool told = false;
    for (const QList<QVariant> &a : std::as_const(said))
        told = told || (a.at(0).toString().contains(QStringLiteral("let go (another cue)"))
                        && a.at(0).toString().contains(QStringLiteral("H1 Stab")));
    QVERIFY(told);
    // Back on cue 1 the hit is as written, and ENTER still has nothing.
    st->pickCue(c1);
    settle();
    QCOMPARE(bt->hitLevel(hit), 255);

    // The jog moves the selection as a click does.
    QVERIFY(tryLevel(36));
    QVERIFY(xt.cc(1, 60, 1));
    settle();
    QCOMPARE(bt->editCue(), c2);
    QVERIFY(!bt->hasHitRides());

    // Into the hit and back is the same cue's work: kept, and ENTER stores it.
    QVERIFY(tryLevel(40));
    const int set = bt->hitLevel(hit);
    st->pickCue(hit);
    settle();
    QVERIFY(bt->hasHitRides());
    st->pickCue(c1);
    settle();
    QVERIFY(bt->hasHitRides());
    QVERIFY(xtKey(xt, kXtEnter));
    settle();
    QVERIFY(!bt->hasHitRides());
    QCOMPARE(bt->hitLevel(hit), set);
    QVERIFY(int(st->undoSteps().size()) > steps);
    // Named for its level and its hit, not "Edit Live level".
    const QString named = m_doc->palette(st->cue(hit)->layers.first().look(ShowTree::KeyDimmer)->palettes.first())->name();
    QCOMPARE(named, QStringLiteral("%1% \u00b7 %2.H1 Stab All").arg(qRound(set * 100.0 / 255.0))
                        .arg(st->cueNumber(*st->listOfCue(c1), 0)));

    // The board's mode, Design / Operate, a new show: let go as a ride is.
    QVERIFY(tryLevel(60));
    QVERIFY(xtKey(xt, kXtMidi));
    settle();
    QVERIFY(!bt->hasHitRides());
    QVERIFY(tryLevel(64));
    m_doc->setMode(Doc::Operate);
    settle();
    QVERIFY(!bt->hasHitRides());
    m_doc->setMode(Doc::Design);
    settle();
    QVERIFY(tryLevel(68));
    bt->reset();
    QVERIFY(!bt->hasHitRides());
    QCOMPARE(bt->hitLevel(hit), set);
}

void SurfaceSim_Test::aCuesTargetMovesAreStripsAfterItsHits()
{
    /* The owner, 12-24 (PR 175's target moves): one strip per target move
       in the open cue, after its layers and hits, the target's name on
       top; its own moves cyan, one tracked in blue with the cue it comes
       from; REC records a move on the cue (Record Moves in Cue). */
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    using S = BoardTransport::StripState;
    const ShowTree::CueList *list = st->cueList(m_doc->controlMap()->runTabList());
    QVERIFY(list != nullptr && list->cues.size() >= 2);
    const quint32 c1 = list->cues.at(0).id, c2 = list->cues.at(1).id;
    const quint32 dimLayer = list->cues.at(0).layers.first().id;
    StageTarget *ann = m_doc->monitorProperties()->addStageTarget();
    ann->setName(QStringLiteral("Ann"));
    ann->setPosition(QVector3D(2, 3, 0));
    // A second layer of cue 1, aimed at Ann.
    QLCPalette *aim = new QLCPalette(QLCPalette::Aim, m_doc);
    aim->setName(QStringLiteral("On Ann"));
    aim->setStageTargetId(ann->id());
    QVERIFY(m_doc->addPalette(aim));
    FixtureGroup *front = new FixtureGroup(m_doc);
    front->setName(QStringLiteral("Front"));
    m_doc->addFixtureGroup(front);
    front->assignFixture(m_doc->fixtures().first()->id());
    ShowTree::Target frontT;
    frontT.groups << front->id();
    const quint32 aimLayer = st->addLayer(c1, frontT);
    st->setLayerLook(c1, aimLayer, st->lookForPalette(aim->id()));
    list = st->cueList(m_doc->controlMap()->runTabList());
    const int layers = int(list->cues.at(0).layers.size());
    QCOMPARE(layers, 2);
    StageTarget::Blocked by;
    by.hasOffset = true;
    by.offset = QVector3D(3, 0, 0);
    QVERIFY(st->recordTargetMoves(c1, { { ann->id(), by } }));
    QCOMPARE(st->layersAimedAt(c1, ann->id()), QList<quint32>({ aimLayer }));
    BoardTransport::EditHandler h;
    h.showCue = [st](quint32 cueId) { st->pickCue(cueId); };
    bt->setEditHandler(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearEditHandler(); });
    QVERIFY(xtKey(xt, kXtAudio));
    st->pickCue(c1);
    settle();
    bt->refreshAll();
    settle();
    const int ms = layers;          // no hits: right after the layers
    QCOMPARE(bt->stripLayer(u, ms), ShowTree::invalidId());
    QCOMPARE(bt->stripHit(u, ms), ShowTree::invalidId());
    QCOMPARE(bt->stripMove(u, ms), ann->id());
    QCOMPARE(bt->stripState(u, ms), S::Move);
    QCOMPARE(xtStripColours(m_stub).value(ms), 6);      // cyan
    QVERIFY2(xtStripLine(m_stub, 0).value(ms).contains(QStringLiteral("Ann")), qPrintable(xtStripLine(m_stub, 0).value(ms)));
    const QString place = xtStripLine(m_stub, 1).value(ms).trimmed();
    QVERIFY2(!place.isEmpty() && !place.endsWith(QLatin1Char('*')), qPrintable(place));     // where it goes
    QCOMPARE(bt->stripMove(u, ms + 1), ShowTree::invalidId());
    QCOMPARE(bt->moveLevel(ann->id()), 255);            // the motor: all the way
    const QVector3D from = ann->positionIn(st->blockingBefore(c1));
    const QVector3D to = ann->positionIn(st->cueBlocking(c1));
    QVERIFY(qAbs(to.x() - from.x() - 3.0f) < 0.01f);

    // The fader half way: the preview has her half way, green "50%*"; nothing stored.
    const int before = int(st->undoSteps().size());
    QVERIFY(xt.set(QStringLiteral("#%1").arg(513 + 4096 * ms), 64));
    settle();
    QVERIFY(bt->hasMoveRides());
    const qreal f = st->previewTargetMove(c1, ann->id());
    QVERIFY2(f > 0.3 && f < 0.7, qPrintable(QString::number(f)));
    bt->refreshAll();
    settle();
    QCOMPARE(bt->stripState(u, ms), S::Changed);
    QVERIFY2(xtStripLine(m_stub, 1).value(ms).trimmed().endsWith(QLatin1Char('*')), qPrintable(xtStripLine(m_stub, 1).value(ms)));
    QCOMPARE(xt.lamp(128u + kXtEnter), 1);
    // CANCEL lets it go: all the way again.
    QVERIFY(xtKey(xt, kXtCancel));
    settle();
    QVERIFY(!bt->hasMoveRides());
    QCOMPARE(st->previewTargetMove(c1, ann->id()), 1.0);
    QCOMPARE(int(st->undoSteps().size()), before);       // nothing was stored
    QVERIFY(qAbs(ann->positionIn(st->cueBlocking(c1)).x() - to.x()) < 0.01f);
    // Again, and ENTER records it there: one undo step, half as far.
    QVERIFY(xt.set(QStringLiteral("#%1").arg(513 + 4096 * ms), 64));
    settle();
    const qreal f2 = st->previewTargetMove(c1, ann->id());
    const int steps = int(st->undoSteps().size());
    QVERIFY(xtKey(xt, kXtEnter));
    settle();
    QVERIFY(!bt->hasMoveRides());
    QCOMPARE(int(st->undoSteps().size()), steps + 1);
    const float x = ann->positionIn(st->cueBlocking(c1)).x();
    QVERIFY2(qAbs(x - (from.x() + 3.0f * float(f2))) < 0.05f, qPrintable(QStringLiteral("%1 %2").arg(x).arg(f2)));
    bt->refreshAll();
    settle();
    QCOMPARE(bt->stripState(u, ms), S::Move);

    // MUTE: she stays where she comes from (the preview); again: she moves.
    QVERIFY(xtKey(xt, kXtMute1 + ms));
    settle();
    QCOMPARE(st->previewTargetMove(c1, ann->id()), 0.0);
    QCOMPARE(bt->stripState(u, ms), S::Muted);
    QCOMPARE(xt.lamp(128u + kXtMute1 + ms), 1);
    QVERIFY(xtKey(xt, kXtMute1 + ms));
    settle();
    QCOMPARE(st->previewTargetMove(c1, ann->id()), 1.0);
    QCOMPARE(bt->stripState(u, ms), S::Move);

    // SOLO: only the layer aimed at her plays; again: the whole cue.
    QVERIFY(xtKey(xt, kXtSolo1 + ms));
    settle();
    QVERIFY(st->isPreviewMuted(c1, dimLayer));
    QVERIFY(!st->isPreviewMuted(c1, aimLayer));
    QCOMPARE(xt.lamp(128u + kXtSolo1 + ms), 1);
    QVERIFY(xtKey(xt, kXtSolo1 + ms));
    settle();
    QVERIFY(!st->isPreviewMuted(c1, dimLayer));

    // REC: Record Moves in Cue for cue 1, lit; again: off.
    QCOMPARE(xt.lamp(128u + kXtRec1 + ms), 127);
    QVERIFY(xtKey(xt, kXtRec1 + ms));
    settle();
    QVERIFY(st->isRecordingMoves());
    QCOMPARE(st->movesCue(), c1);
    QCOMPARE(xt.lamp(128u + kXtRec1 + ms), 1);
    QVERIFY(xtKey(xt, kXtRec1 + ms));
    settle();
    QVERIFY(!st->isRecordingMoves());

    // Cue 2: the move tracks in, blue, from cue 1.
    st->pickCue(c2);
    settle();
    bt->refreshAll();
    settle();
    QCOMPARE(bt->stripMove(u, ms), ann->id());
    QCOMPARE(bt->stripState(u, ms), S::Tracked);
    QCOMPARE(xtStripColours(m_stub).value(ms), 4);      // blue
    QVERIFY2(xtStripLine(m_stub, 1).value(ms).startsWith(QStringLiteral("T ")), qPrintable(xtStripLine(m_stub, 1).value(ms)));
    // Its fader is cue 1's: nothing tried here.
    QVERIFY(xt.set(QStringLiteral("#%1").arg(513 + 4096 * ms), 30));
    settle();
    QVERIFY(!bt->hasMoveRides());
}

void SurfaceSim_Test::aHazardLayerIsRedAndSafeInDesign()
{
    /* The owner, 12-24 ("so a hazard in a cue .. on a fader .. what
       behavior should be there?" -- yes to: in Design the fader sets the
       level the cue will use, the light stays dark, the strip says SAFE;
       red). */
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    LayerRides *rides = m_doc->controlMap()->layerRides();
    using S = BoardTransport::StripState;
    const ShowTree::CueList *list = st->cueList(m_doc->controlMap()->runTabList());
    QVERIFY(list != nullptr && !list->cues.isEmpty());
    const quint32 c1 = list->cues.at(0).id;
    BoardTransport::EditHandler h;
    h.showCue = [st](quint32 cueId) { st->pickCue(cueId); };
    bt->setEditHandler(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearEditHandler(); });
    QVERIFY(xtKey(xt, kXtAudio));
    st->pickCue(c1);
    settle();
    bt->refreshAll();
    settle();
    QCOMPARE(bt->stripState(u, 0), S::Own);
    QCOMPARE(dimLevel(m_doc), 255);                     // a light: on in the preview
    // Every light of the rig a hazer now: strip 1's layer is a hazard's.
    for (Fixture *f : m_doc->fixtures())
        f->setBehaviourSetting(Fixture::HazardRunningBehaviour);
    QVERIFY(FixtureRest::isHazard(m_doc->fixtures().first()));
    st->pickCue(c1);
    settle();
    bt->refreshAll();
    settle();
    QCOMPARE(bt->stripState(u, 0), S::Hazard);
    QCOMPARE(int(BoardTransport::xtouchColour(S::Hazard, false)), 1);
    QCOMPARE(xtStripColours(m_stub).value(0), 1);       // red
    QCOMPARE(xtStripLine(m_stub, 1).value(0).trimmed(), QStringLiteral("SAFE"));
    QCOMPARE(dimLevel(m_doc), 0);                       // a hazard never goes out in Design
    // The fader sets the level the cue will use: still dark, "SAFE*", ENTER stores it.
    const quint32 layer = bt->stripLayer(u, 0);
    QVERIFY(xt.set(QStringLiteral("#%1").arg(513), 100));
    settle();
    QVERIFY(rides->ride(layer, 100, UINT_MAX, 0));
    settle();
    QCOMPARE(dimLevel(m_doc), 0);
    bt->refreshAll();
    settle();
    QCOMPARE(bt->stripState(u, 0), S::Hazard);
    QCOMPARE(xtStripLine(m_stub, 1).value(0).trimmed(), QStringLiteral("SAFE*"));
    QVERIFY(xtKey(xt, kXtEnter));
    settle();
    QVERIFY(!rides->hasPending());
    QCOMPARE(dimLevel(m_doc), 0);
    QCOMPARE(xtStripLine(m_stub, 1).value(0).trimmed(), QStringLiteral("SAFE"));
    for (Fixture *f : m_doc->fixtures())
        f->setBehaviourSetting(-1);
}

void SurfaceSim_Test::onlyAColourBoardIsSentStripColours()
{
    QString error;
    const SurfaceLayout xt = SurfaceLayout::fromFile(QStringLiteral(":/surfacelayouts/Behringer-X-Touch.layout.json"), &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    const SurfaceLayout p1m = SurfaceLayout::fromFile(QStringLiteral(":/surfacelayouts/iCON-P1-M.layout.json"), &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(xt.strips().mcuDisplay);
    QCOMPARE(xt.strips().displayColour, QStringLiteral("xtouch"));
    QVERIFY(p1m.strips().mcuDisplay);
    QVERIFY(p1m.strips().displayColour.isEmpty());
    // The colour codes, and Behringer's message.
    using S = BoardTransport::StripState;
    QCOMPARE(int(BoardTransport::xtouchColour(S::Own, false)), 7);
    QCOMPARE(int(BoardTransport::xtouchColour(S::Tracked, false)), 4);
    QCOMPARE(int(BoardTransport::xtouchColour(S::Changed, false)), 2);
    QCOMPARE(int(BoardTransport::xtouchColour(S::Assigning, false)), 3);
    // "Nothing to ride" magenta: red read as an error (bench 12-17), off as broken (12-22); red is a muted group's, cyan a free strip's.
    QCOMPARE(int(BoardTransport::xtouchColour(S::Nothing, false)), 5);
    QCOMPARE(int(BoardTransport::xtouchColour(S::Nothing, true)), 5);     // selected: the ">", not a bit
    QCOMPARE(int(BoardTransport::xtouchColour(S::Free, false)), 6);
    QCOMPARE(int(BoardTransport::xtouchColour(S::Muted, false)), 1);
    QCOMPARE(int(BoardTransport::xtouchColour(S::Spare, true)), 0);
    QCOMPARE(int(BoardTransport::xtouchColour(S::Tracked, true)), 4);
    QCOMPARE(hex(BoardTransport::xtouchStripColours({ 7, 4, 2 })),
             QStringLiteral("f0 00 00 66 14 72 07 04 02 00 00 00 00 00 f7"));
}

/* Bench NX2 (evoms, 0.7.0 6627): a ride on Spots went back to the cue's
   level with no word anywhere -- LayerRides::dropped had no listener. A
   ride let go of (another cue previewed) is said in the footer and in the
   Board Log, with why. */
void SurfaceSim_Test::aRideLetGoOfIsSaidOnTheBoardAndInTheFooter()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    LayerRides *rides = m_doc->controlMap()->layerRides();
    QSignalSpy said(bt, &BoardTransport::said);
    const ShowTree::CueList *list = st->cueList(m_doc->controlMap()->runTabList());
    QVERIFY(list != nullptr && list->cues.size() == 2);
    const quint32 c1 = list->cues.at(0).id, c2 = list->cues.at(1).id;
    QVERIFY(xtKey(xt, kXtAudio));
    QCOMPARE(bt->mode(u), BoardTransport::ShowTree);
    st->pickCue(c1);
    QCOMPARE(bt->editCue(), c1);
    // Picked up at the top (the bottom waits), ridden down: a ride that moved.
    QVERIFY(xt.set(QStringLiteral("#513"), 0));
    QVERIFY(xt.set(QStringLiteral("#513"), 127));
    QVERIFY(xt.set(QStringLiteral("#513"), 32));
    QVERIFY(rides->hasRides());
    said.clear();
    // Another cue previewed: the ride drops, and the operator is told.
    st->pickCue(c2);
    rides->checkCue();
    QCoreApplication::processEvents();
    QVERIFY(!rides->hasRides());
    QVERIFY2(lastSaid(said).contains(QStringLiteral("ride let go")), qPrintable(lastSaid(said)));
    const QString log = m_doc->surfaceSetup()->boardLog()->text(u);
    QVERIFY2(log.contains(QStringLiteral("Ride let go (")), qPrintable(log.right(800)));
}

/* Bench 12-15 NX2: a ride let go of where the hand left it stayed there
   on the screen, but the X-Touch drove its motor back to the last level it
   was SENT: Mackie Control boards take the host's word for where a fader is
   once the hand is off it, and the fader's own move was never sent back. On
   letting go, the motor is sent where the hand left it. */
void SurfaceSim_Test::theXTouchsFaderStaysWhereTheHandLeftIt()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    LayerRides *rides = m_doc->controlMap()->layerRides();
    BoardTransport::EditHandler h;
    h.showCue = [st](quint32 cueId) { st->pickCue(cueId); };
    bt->setEditHandler(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearEditHandler(); });
    const ShowTree::CueList *list = st->cueList(m_doc->controlMap()->runTabList());
    QVERIFY(list != nullptr && !list->cues.isEmpty());
    const quint32 c1 = list->cues.at(0).id;
    const quint32 layer1 = list->cues.at(0).layers.first().id;
    QVERIFY(xtKey(xt, kXtAudio));
    QCOMPARE(bt->mode(u), BoardTransport::ShowTree);
    st->pickCue(c1);
    QCOMPARE(bt->stripLayer(u, 0), layer1);
    bt->refreshAll();
    // The hand on fader 1 (its touch, note 104): picked up at the top, ridden to a quarter.
    QVERIFY(xt.noteOn(1, 104, 127));
    QVERIFY(xt.set(QStringLiteral("#513"), 0));
    QVERIFY(xt.set(QStringLiteral("#513"), 127));
    QVERIFY(xt.set(QStringLiteral("#513"), 32));
    QVERIFY(rides->isRiding(layer1));
    xt.takeOutput();
    // Let go: the motor is told it is at a quarter, so it stays there.
    QVERIFY(xt.noteOn(1, 104, 0));
    const QList<int> after = sentTo(xt, 513);
    QVERIFY2(!after.isEmpty(), "the motor was not sent where the hand left it");
    QVERIFY2(qAbs(after.last() - 64) <= 1, qPrintable(QString::number(after.last())));
    QVERIFY(rides->isRiding(layer1));
}

void SurfaceSim_Test::theXTouchRidesALayerOfColourOnlyLights()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    LayerRides *rides = m_doc->controlMap()->layerRides();
    // Washes: an RGB par with no dimmer, Blue at Half, a second layer of cue 1.
    Fixture *wash = new Fixture(m_doc);
    wash->setName(QStringLiteral("Wash"));
    QLCFixtureDef *def = wash->genericRGBPanelDef(1, Fixture::RGB, false);
    wash->setFixtureDefinition(def, wash->genericRGBPanelMode(def, Fixture::RGB, false, 100, 100));
    wash->setUniverse(0);
    wash->setAddress(10);
    m_doc->addFixture(wash);
    QVERIFY(!wash->hasDimmer());
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName(QStringLiteral("Washes"));
    m_doc->addFixtureGroup(g);
    g->assignFixture(wash->id());
    QLCPalette *blue = new QLCPalette(QLCPalette::Color, m_doc);
    blue->setName(QStringLiteral("Blue"));
    blue->setValues({ QLCPalette::colorToString(Qt::blue, Qt::black) });
    m_doc->addPalette(blue);
    QLCPalette *half = new QLCPalette(QLCPalette::Dimmer, m_doc);
    half->setName(QStringLiteral("Half"));
    half->setValue(128);
    m_doc->addPalette(half);
    const ShowTree::CueList *list = st->cueList(m_doc->controlMap()->runTabList());
    QVERIFY(list != nullptr);
    const quint32 c1 = list->cues.at(0).id;
    ShowTree::Target t;
    t.groups << g->id();
    const quint32 washes = st->addLayer(c1, t);
    QVERIFY(st->setLayerLook(c1, washes, st->lookForPalette(blue->id())));
    QVERIFY(st->setLayerLook(c1, washes, st->lookForPalette(half->id())));
    const quint32 blueCh = wash->address() + wash->channelNumber(QLCChannel::Blue, QLCChannel::MSB);
    auto blueOut = [&]() {
        dimLevel(m_doc);    // a few frames
        QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
        const int v = ua.isEmpty() ? -1 : int(uchar(ua.first()->preGMValues().at(int(blueCh))));
        m_doc->inputOutputMap()->releaseUniverses(false);
        return v;
    };

    QVERIFY(xtKey(xt, kXtAudio));
    st->pickCue(c1);
    QCOMPARE(bt->stripLayer(u, 1), washes);
    QCOMPARE(blueOut(), 128);
    // Strip 2's level is the layer's Dimmer, and its motor is sent it, not parked at 0.
    QCOMPARE(rides->level(washes), 128);
    const SurfaceLayout l = SurfaceLayout::forProfile(QStringLiteral("Behringer X-Touch"));
    const quint32 fader2 = l.strips().faders.at(1);
    xt.takeOutput();
    bt->resend(u);
    settle();
    const QList<int> motor = sentTo(xt, fader2);
    QVERIFY2(!motor.isEmpty() && qAbs(motor.last() - 128) <= 1,
             qPrintable(QStringLiteral("strip 2's motor: %1").arg(motor.isEmpty() ? -1 : motor.last())));
    // Picked up at the level, then ridden: the blue follows the fader.
    const QString name = QStringLiteral("#%1").arg(fader2);
    QVERIFY(xt.set(name, 64));
    QVERIFY(xt.set(name, 32));
    QVERIFY(rides->isRiding(washes));
    QVERIFY2(qAbs(blueOut() - 64) <= 2, qPrintable(QString::number(blueOut())));
    // ENTER stores a Dimmer look; the layer's colour stays Blue.
    QVERIFY(xtKey(xt, kXtEnter));
    const ShowTree::Layer *layer = st->cue(c1)->layer(washes);
    QVERIFY(layer != nullptr && layer->look(ShowTree::KeyDimmer) != nullptr);
    const QLCPalette *stored = m_doc->palette(layer->look(ShowTree::KeyDimmer)->palettes.first());
    QVERIFY(stored != nullptr && qAbs(stored->value().toInt() - 64) <= 2);
    QCOMPARE(layer->look(ShowTree::KeyColour)->palettes, QList<quint32>({ blue->id() }));
}

void SurfaceSim_Test::theXTouchsShowTreeModeEditsInDesignOnly()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    LayerRides *rides = m_doc->controlMap()->layerRides();
    QSignalSpy said(bt, &BoardTransport::said);
    const ShowTree::CueList *list = st->cueList(m_doc->controlMap()->runTabList());
    QVERIFY(list != nullptr);
    const quint32 c1 = list->cues.at(0).id;
    st->pickCue(c1);
    QVERIFY(xtKey(xt, kXtAudio));
    QCOMPARE(bt->mode(u), BoardTransport::ShowTree);
    // Operate: the faders, SEL, MUTE, SOLO and ENTER refused and said; the strips still name the layers.
    m_doc->setMode(Doc::Operate);
    QCOMPARE(bt->mode(u), BoardTransport::ShowTree);
    QVERIFY(xt.set(QStringLiteral("#513"), 127));
    QVERIFY(xt.set(QStringLiteral("#513"), 64));
    QVERIFY(!rides->hasRides());
    QVERIFY2(lastSaid(said).contains(QStringLiteral("Design only")), qPrintable(lastSaid(said)));
    said.clear();
    QVERIFY(xtKey(xt, kXtSolo1));
    QCOMPARE(st->previewSoloLayer(), ShowTree::invalidId());
    QVERIFY(xtKey(xt, kXtMute1));
    QVERIFY(!st->isPreviewMuted(c1, list->cues.at(0).layers.first().id));
    QVERIFY(xtKey(xt, kXtEnter));
    QCOMPARE(xt.lamp(128u + kXtSel1), 0);        // refused here: dark
    QCOMPARE(xt.lamp(128u + kXtEnter), 0);
    // Shift + STOP is still the desk's (the emergency stop), never this mode's.
    QVERIFY(xt.noteOn(1, kXtShift, 127));
    QVERIFY(!bt->owns(u, 128 + kXtStop));
    QVERIFY(xt.noteOn(1, kXtShift, 0));
    QVERIFY(!bt->owns(u, 128 + kXtStop));
    QCOMPARE(bt->stripLayer(u, 0), list->cues.at(0).layers.first().id);
    // A mode switch in Operate takes SHIFT, as every mode key.
    QVERIFY(xtKey(xt, 62));
    QCOMPARE(bt->mode(u), BoardTransport::ShowTree);
    m_doc->setMode(Doc::Design);
    Q_UNUSED(kXtSave)
}

void SurfaceSim_Test::theXTouchsBuildModeGoesIntoACuesLayer()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    BoardCueEdit *bce = m_doc->programmer()->boardCueEdit();
    using Lv = BoardTransport::Level;
    // A second light in All: cue 1's layer lights two.
    FixtureGroup *all = m_doc->fixtureGroups().first();
    const quint32 dim1 = all->fixtureList().first();
    Fixture *f2 = new Fixture(m_doc);
    f2->setName(QStringLiteral("Dim 2"));
    f2->setAddress(1);
    f2->setUniverse(0);
    f2->setChannels(1);
    m_doc->addFixture(f2);
    all->assignFixture(f2->id());
    const quint32 dim2 = f2->id();
    const ShowTree::CueList *list = st->cueList(m_doc->controlMap()->runTabList());
    QVERIFY(list != nullptr && !list->cues.isEmpty());
    const quint32 c1 = list->cues.at(0).id;
    const quint32 layer1 = list->cues.at(0).layers.first().id;
    // The Workbench docked in the tree: cue 1's layer, then a scene.
    int selected = -1;
    BoardTransport::BuildHandler h;
    h.layers = [c1, layer1]() {
        BoardTransport::BuildLayer cueLayer;
        cueLayer.name = QStringLiteral("All");
        cueLayer.cueId = c1;
        cueLayer.layerId = layer1;
        BoardTransport::BuildLayer scene;
        scene.name = QStringLiteral("Wash");
        return QList<BoardTransport::BuildLayer>{ cueLayer, scene };
    };
    h.title = []() { return QStringLiteral("Cue 1"); };
    h.openLayer = [&selected](int index) { selected = index; };
    h.openLayerIndex = [&selected]() { return selected; };
    bt->setBuildHandler(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearBuildHandler(); });
    QSignalSpy said(bt, &BoardTransport::said);
    const quint32 up = 128 + 96, down = 128 + 97, left = 128 + 98, right = 128 + 99;

    st->pickCue(c1);
    QVERIFY(xtKey(xt, 65));
    QCOMPARE(bt->mode(u), BoardTransport::Build);
    settle();
    bt->refreshAll();
    settle();
    QVERIFY(bt->owns(u, down));
    QVERIFY(bt->owns(u, left));
    // No row selected: ▼ dark, a press says what to do.
    QCOMPARE(xt.lamp(down), 0);
    QVERIFY(xtKey(xt, 97));
    QCOMPARE(bt->level(u), Lv::Cue);
    QVERIFY2(lastSaid(said).contains(QStringLiteral("select a row")), qPrintable(lastSaid(said)));
    // ▶ ▶: the scene's row selected, as SEL does; ▼ there says why not.
    QVERIFY(xtKey(xt, 99));
    QCOMPARE(selected, 0);
    QVERIFY(xtKey(xt, 99));
    QCOMPARE(selected, 1);
    settle();
    bt->refreshAll();
    settle();
    QCOMPARE(xt.lamp(down), 0);
    QCOMPARE(xt.lamp(right), 0);                     // no row past Wash
    QVERIFY(xtKey(xt, 97));
    QCOMPARE(bt->level(u), Lv::Cue);
    QVERIFY2(lastSaid(said).contains(QStringLiteral("not a Show Tree cue's layer")), qPrintable(lastSaid(said)));
    // ◀: back to cue 1's layer; ▼ lit.
    QVERIFY(xtKey(xt, 98));
    QCOMPARE(selected, 0);
    settle();
    bt->refreshAll();
    settle();
    QCOMPARE(xt.lamp(down), 127);

    // ▼: inside All, a fader a light; LY on the display, the chip says Build.
    QVERIFY(xtKey(xt, 97));
    settle();
    QCOMPARE(bt->level(u), Lv::Layer);
    QCOMPARE(bt->stripFixture(u, 0), dim1);
    QCOMPARE(bt->stripFixture(u, 1), dim2);
    QCOMPARE(xt.lamp(75u), int(BoardTransport::mcuSegment(QLatin1Char('L'))));
    QCOMPARE(xt.lamp(74u), int(BoardTransport::mcuSegment(QLatin1Char('Y'))));
    QVERIFY2(bt->chipText(u).contains(QStringLiteral("Build · ")) && bt->chipText(u).contains(QStringLiteral("lights 1-2")),
             qPrintable(bt->chipText(u)));
    QStringList upper = xtStripLine(m_stub, 0);
    QVERIFY2(upper.value(0) == QLatin1String("Dim") && upper.value(1) == QLatin1String("Dim 2"),
             qPrintable(upper.join(QLatin1Char('|'))));
    QCOMPARE(xt.lamp(up), 127);

    // Fader 2 to a quarter: Dim 2 alone, pending; ENTER keeps it in cue 1.
    QVERIFY(xt.set(QStringLiteral("#4609"), 127));
    QVERIFY(xt.set(QStringLiteral("#4609"), 32));
    settle();
    int level = -1;
    QVERIFY2(bce->pendingFixtureLevel(dim2, &level), qPrintable(lastSaid(said)));
    QVERIFY2(qAbs(level - 64) <= 2, qPrintable(QString::number(level)));
    const int steps = st->undoSteps().size();
    QVERIFY(xtKey(xt, kXtEnter));
    settle();
    QCOMPARE(st->undoSteps().size(), steps + 1);
    bool child = false;
    for (const ShowTree::Layer &l : st->cue(c1)->layers)
        child = child || (l.parent == layer1 && l.target.fixtures == QList<quint32>({ dim2 }));
    QVERIFY(child);

    // ▲: back to the Workbench's rows, BU.
    QVERIFY(xtKey(xt, 96));
    settle();
    QCOMPARE(bt->level(u), Lv::Cue);
    QVERIFY2(lastSaid(said).contains(QStringLiteral("Workbench's layers")), qPrintable(lastSaid(said)));
    QCOMPARE(xt.lamp(75u), int(BoardTransport::mcuSegment(QLatin1Char('B'))));
    QCOMPARE(bt->stripLayer(u, 0), layer1);
    /* The lit SEL again goes in too (bench XB12, 12-18; fails on 9577c40f);
       then Show Tree mode: back to the cue level. */
    QCOMPARE(selected, 0);
    QVERIFY(xtKey(xt, kXtSel1));
    QCOMPARE(bt->level(u), Lv::Layer);
    QVERIFY(xtKey(xt, kXtAudio));
    QCOMPARE(bt->level(u), Lv::Cue);
}

void SurfaceSim_Test::theXTouchPutsALayersEffectSettingsOnTheFaders()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    using S = BoardTransport::StripState;
    using Lv = BoardTransport::Level;
    const ShowTree::CueList *list = st->cueList(m_doc->controlMap()->runTabList());
    QVERIFY(list != nullptr && !list->cues.isEmpty());
    const quint32 c1 = list->cues.at(0).id;
    const quint32 layer1 = list->cues.at(0).layers.first().id;
    // The layer page's effect rows, as the UI gives them: a number, then a list carried in.
    BoardTransport::EffectSetting speed;
    speed.key = QStringLiteral("Effect.Dimmer");
    speed.param = QStringLiteral("speed");
    speed.label = QStringLiteral("Speed");
    speed.text = QStringLiteral("5.0");
    speed.min = 0.0;
    speed.max = 10.0;
    speed.value = 5.0;
    BoardTransport::EffectSetting shape = speed;
    shape.param = QStringLiteral("shape");
    shape.label = QStringLiteral("Shape");
    shape.text = QStringLiteral("Sine");
    shape.choices = 3;
    shape.value = 1.0;
    shape.tracked = true;
    shape.fromCue = c1;
    QList<std::tuple<QString, QString, double>> sets;
    quint32 open = ShowTree::invalidId();
    BoardTransport::EditHandler h;
    h.openLayer = [&open](quint32, quint32 layerId) { open = layerId; };
    h.openLayerId = [&open]() { return open; };
    h.effectSettings = [&](quint32 cueId, quint32 layerId) {
        return cueId == c1 && layerId == layer1 ? QList<BoardTransport::EffectSetting>{ speed, shape }
                                                : QList<BoardTransport::EffectSetting>();
    };
    h.setEffectSetting = [&](quint32 cueId, quint32 layerId, const QString &key, const QString &param, double value) {
        if (cueId != c1 || layerId != layer1)
            return false;
        sets << std::make_tuple(key, param, value);
        return true;
    };
    bt->setEditHandler(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearEditHandler(); });
    QSignalSpy said(bt, &BoardTransport::said);
    const quint32 down = 128 + 97;

    QVERIFY(xtKey(xt, kXtAudio));
    st->pickCue(c1);
    settle();
    QVERIFY(xtKey(xt, 99));             // ▶: All open
    QVERIFY(xtKey(xt, 97));             // ▼: its light
    QCOMPARE(bt->level(u), Lv::Layer);
    settle();
    bt->refreshAll();
    settle();
    // A dimmer has no colour, but the layer has an effect: ▼ is lit and goes to it.
    QCOMPARE(xt.lamp(down), 127);
    QVERIFY(xtKey(xt, 97));
    settle();
    QCOMPARE(bt->level(u), Lv::Effect);
    QCOMPARE(xt.lamp(75u), int(BoardTransport::mcuSegment(QLatin1Char('F'))));
    QCOMPARE(xt.lamp(74u), int(BoardTransport::mcuSegment(QLatin1Char('X'))));
    QVERIFY2(bt->chipText(u).contains(QStringLiteral("effect")), qPrintable(bt->chipText(u)));
    QCOMPARE(xt.lamp(down), 0);
    QStringList upper = xtStripLine(m_stub, 0);
    QVERIFY2(upper.value(0) == QLatin1String("Speed") && upper.value(1) == QLatin1String("Shape") && upper.value(2).isEmpty(),
             qPrintable(upper.join(QLatin1Char('|'))));
    QStringList lower = xtStripLine(m_stub, 1);
    // "T 0.0.1" sent as "T0.0.1": six characters, the cue's last digit kept (bench walk XB 12-20).
    QVERIFY2(lower.value(0) == QLatin1String("5.0") && lower.value(1).startsWith(QLatin1Char('T')),
             qPrintable(lower.join(QLatin1Char('|'))));
    QCOMPARE(bt->stripState(u, 0), S::Own);
    QCOMPARE(bt->stripState(u, 1), S::Tracked);
    QCOMPARE(bt->stripState(u, 2), S::Spare);
    QCOMPARE(BoardTransport::effectPosition(speed), 128);
    /* A rate (bench walk XB20, 12-20: Cycles per second 0.2 of 0-20 sat in
       the fader's bottom 3 steps, each step about 0.08): even per factor
       along the fader. 0.2 a third of the way up; a few steps move
       it a little; the bottom stops it; the top is 20. */
    BoardTransport::EffectSetting rate;
    rate.label = QStringLiteral("Cycles per second");
    rate.min = 0.0;
    rate.max = 20.0;
    rate.value = 0.2;
    rate.logScale = true;
    QCOMPARE(BoardTransport::effectPosition(rate), 85);
    const double near85 = BoardTransport::effectValueAt(rate, 90);
    QVERIFY2(near85 > 0.2 && near85 < 0.3, qPrintable(QString::number(near85)));
    QCOMPARE(BoardTransport::effectValueAt(rate, 0), 0.0);
    QVERIFY(qAbs(BoardTransport::effectValueAt(rate, 255) - 20.0) < 1e-9);
    rate.value = 5.0;
    QCOMPARE(BoardTransport::effectPosition(rate), qRound(255.0 * std::log(250.0) / std::log(1000.0)));

    // Fader 1 where Speed is, then to the top: 10.
    QVERIFY(xt.set(QStringLiteral("#513"), 64));
    QVERIFY(xt.set(QStringLiteral("#513"), 127));
    settle();
    QVERIFY2(!sets.isEmpty(), qPrintable(lastSaid(said)));
    QCOMPARE(std::get<0>(sets.last()), QStringLiteral("Effect.Dimmer"));
    QCOMPARE(std::get<1>(sets.last()), QStringLiteral("speed"));
    QVERIFY2(qAbs(std::get<2>(sets.last()) - 10.0) < 0.1, qPrintable(QString::number(std::get<2>(sets.last()))));
    // Fader 2 at the bottom, away from Shape: waits, said; swept past it, it picks up: the last choice.
    sets.clear();
    QVERIFY(xt.set(QStringLiteral("#4609"), 0));
    settle();
    QVERIFY(sets.isEmpty());
    QVERIFY2(lastSaid(said).contains(QStringLiteral("pick it up")), qPrintable(lastSaid(said)));
    QVERIFY(xt.set(QStringLiteral("#4609"), 127));
    settle();
    QVERIFY(!sets.isEmpty());
    QCOMPARE(std::get<1>(sets.last()), QStringLiteral("shape"));
    QCOMPARE(std::get<2>(sets.last()), 2.0);

    // ▲: back to the lights (LY), ▲ again the cue's layers.
    QVERIFY(xtKey(xt, 96));
    settle();
    QCOMPARE(bt->level(u), Lv::Layer);
    QCOMPARE(xt.lamp(75u), int(BoardTransport::mcuSegment(QLatin1Char('L'))));
    QVERIFY(xtKey(xt, 96));
    QCOMPARE(bt->level(u), Lv::Cue);
}

void SurfaceSim_Test::theXTouchsModeLampsAreSentAgainAfterTheRelease()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    QVERIFY(xt.noteOn(1, kXtAudio, 127));
    settle();
    QCOMPARE(bt->mode(u), BoardTransport::ShowTree);
    const int midiBefore = xt.lampMessages(128 + kXtMidi);
    const int audioBefore = xt.lampMessages(128 + kXtAudio);
    QVERIFY(xt.noteOn(1, kXtAudio, 0));
    // A moment after the release: the mode keys' lamps again, MIDI TRACKS too.
    QTRY_VERIFY_WITH_TIMEOUT(xt.lampMessages(128 + kXtMidi) > midiBefore, 2000);
    QVERIFY(xt.lampMessages(128 + kXtAudio) > audioBefore);
    QCOMPARE(xt.lamp(128 + kXtMidi), 127);
    QCOMPARE(xt.lamp(128 + kXtAudio), 1);       // the mode's own: the Mackie blink
}

/* The spare-keys plan, step 1 (owner OK 2026-12-18): USER puts the speed
   masters on the strips, the last strip the main clock ("SP"). A fader is
   a master's rate (the middle as set), its V-Pot a beat a minute, SEL taps
   it; a master that follows the Timeline shows TL and is blue, a tap takes
   it on its own until its V-Pot is pushed; MUTE pauses it (red, PAUSE);
   REC on the main clock's strip is Listen (green, MIC). A run control: in
   and out of it in Operate with no SHIFT, USER again back where it was. */
void SurfaceSim_Test::theXTouchsUserKeyPutsTheSpeedMastersOnTheStrips()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    SpeedMasters *sm = m_doc->speedMasters();
    QVERIFY(sm != nullptr);
    QCOMPARE(sm->count(), 4);
    QVERIFY(sm->setFollow(1, SpeedMasters::ShowTimeline));
    bool listening = false;
    bt->setListenHook([&listening]() { return listening; }, [&listening](bool on) { listening = on; });
    const auto letGo = qScopeGuard([bt]() { bt->setListenHook({}, {}); });
    QSignalSpy said(bt, &BoardTransport::said);
    const int kXtUser = 69;

    QVERIFY(xtKey(xt, kXtUser));
    settle();
    QCOMPARE(bt->mode(u), BoardTransport::Speed);
    bt->refreshAll();
    settle();
    QCOMPARE(xt.lamp(75u), int(BoardTransport::mcuSegment(QLatin1Char('S'))));
    QCOMPARE(xt.lamp(74u), int(BoardTransport::mcuSegment(QLatin1Char('P'))));
    QCOMPARE(xt.lamp(128 + kXtUser), 1);            // the mode's own key: engaged
    const QStringList upper = xtStripLine(m_stub, 0), lower = xtStripLine(m_stub, 1);
    QCOMPARE(upper.value(7), QStringLiteral("Main"));
    QCOMPARE(upper.value(4), QString());              // the show uses four masters
    // In the six characters a strip shows, told apart (walk 12-20: all four read "Speed").
    QCOMPARE(upper.mid(0, 4), QStringList({ "Speed1", "Speed2", "Speed3", "Speed4" }));
    QCOMPARE(lower.value(0), QStringLiteral("120"));
    QVERIFY2(lower.value(1).startsWith(QStringLiteral("TL")), qPrintable(lower.join('|')));
    QCOMPARE(xtStripColours(m_stub), QList<int>({ 7, 4, 7, 7, 0, 0, 0, 7 }));
    xt.takeOutput();
    bt->resend(u);
    settle();
    QCOMPARE(sentTo(xt, 513).value(0, -1), 128);        // master 1's rate as set: the fader's middle

    // Fader 1 to the top: twice the rate.
    QVERIFY(xt.set(QStringLiteral("#513"), 127));
    settle();
    QVERIFY2(sm->rate(0) > 1.95, qPrintable(QString::number(sm->rate(0))));
    QVERIFY(xt.set(QStringLiteral("#513"), 64));         // back to the middle: as set
    settle();
    QCOMPARE(sm->rate(0), 1.0);
    // V-Pot 1 a click clockwise: a beat a minute faster.
    QVERIFY(xt.cc(1, 16, 1));
    settle();
    QCOMPARE(qRound(sm->setBpm(0)), 121);

    // SEL 2 taps master 2 off the Timeline; its V-Pot's push puts it back.
    QVERIFY(xtKey(xt, 25));
    settle();
    QCOMPARE(sm->mode(1), SpeedMasters::Own);
    QVERIFY2(lastSaid(said).contains(QStringLiteral("push V-Pot 2 to follow the show timeline again")),
             qPrintable(lastSaid(said)));     // walk 12-20: it said "follow Inherit again"
    bt->refreshAll();
    settle();
    QCOMPARE(xtStripColours(m_stub).value(1), 7);
    QVERIFY(xtKey(xt, 33));
    settle();
    QCOMPARE(sm->mode(1), SpeedMasters::Follow);
    QCOMPARE(sm->follows(1), int(SpeedMasters::ShowTimeline));
    QVERIFY2(lastSaid(said).contains(QStringLiteral("follows the show timeline again")), qPrintable(lastSaid(said)));

    // MUTE 1 pauses master 1: red, PAUSE, its key engaged.
    QVERIFY(xtKey(xt, 16));
    settle();
    QVERIFY(sm->isPaused(0));
    bt->refreshAll();
    settle();
    QCOMPARE(xtStripColours(m_stub).value(0), 1);
    QCOMPARE(xtStripLine(m_stub, 1).value(0), QStringLiteral("PAUSE"));
    QCOMPARE(xt.lamp(128 + 16), 1);
    QVERIFY(xtKey(xt, 16));
    settle();
    QVERIFY(!sm->isPaused(0));

    // REC 8: Listen on the main clock: green, MIC.
    QVERIFY(xtKey(xt, 7));
    settle();
    QVERIFY(listening);
    bt->refreshAll();
    settle();
    QCOMPARE(xtStripColours(m_stub).value(7), 2);
    QVERIFY2(xtStripLine(m_stub, 1).value(7).startsWith(QStringLiteral("MIC"))
                 && xtStripLine(m_stub, 1).value(7).size() <= 6,      // walk 12-20: "MIC 12" cut
             qPrintable(xtStripLine(m_stub, 1).join('|')));
    QVERIFY(xtKey(xt, 7));
    settle();
    QVERIFY(!listening);

    // Operate: USER again goes back to Cues with no SHIFT, and in again.
    m_doc->setMode(Doc::Operate);
    QVERIFY(xtKey(xt, kXtUser));
    settle();
    QCOMPARE(bt->mode(u), BoardTransport::Cues);
    QVERIFY(xtKey(xt, kXtUser));
    settle();
    QCOMPARE(bt->mode(u), BoardTransport::Speed);
    // Another mode's key still takes SHIFT there.
    QVERIFY(xtKey(xt, kXtAudio));
    settle();
    QCOMPARE(bt->mode(u), BoardTransport::Speed);
    // ...but the one it came from doesn't.
    QVERIFY(xtKey(xt, kXtMidi));
    settle();
    QCOMPARE(bt->mode(u), BoardTransport::Cues);
    m_doc->setMode(Doc::Design);
}

/* A window open over the app holds what it is about: UNDO took a light just
   added from under its own Fixture Properties, and OK wrote to it. As Cmd-Z
   does, UNDO waits: in the Show Tree's history and in Build's. */
void SurfaceSim_Test::undoWaitsForAnOpenWindow()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    QSignalSpy said(bt, &BoardTransport::said);
    QSignalSpy refused(bt, &BoardTransport::refused);
    QString open;
    bt->setOpenWindow([&open]() { return open; });
    const auto letGo = qScopeGuard([bt]() { bt->setOpenWindow(nullptr); bt->clearBuildHandler(); });
    const quint32 cue = st->cueList(m_doc->controlMap()->runTabList())->cues.at(0).id;
    st->pickCue(cue);
    QVERIFY(st->renameNode(cue, QStringLiteral("Renamed")));
    const int steps = st->undoSteps().size();
    QVERIFY(steps > 0);
    QVERIFY(xtKey(xt, kXtAudio));
    QCOMPARE(bt->mode(u), BoardTransport::ShowTree);

    open = QStringLiteral("Fixture Properties");
    QVERIFY(xtKey(xt, kXtUndo));
    QCOMPARE(st->undoSteps().size(), steps);
    QCOMPARE(refused.size(), 1);
    QVERIFY2(lastSaid(said).contains(open), qPrintable(lastSaid(said)));
    open.clear();
    QVERIFY(xtKey(xt, kXtUndo));
    QCOMPARE(st->undoSteps().size(), steps - 1);

    int undone = 0;
    BoardTransport::BuildHandler h;
    h.undoText = []() { return QStringLiteral("add light"); };
    h.undo = [&undone]() { ++undone; return QStringLiteral("add light"); };
    bt->setBuildHandler(h);
    QVERIFY(xtKey(xt, 65));                         // A.INST: Build mode
    QCOMPARE(bt->mode(u), BoardTransport::Build);
    open = QStringLiteral("Fixture Properties");
    QVERIFY(xtKey(xt, kXtUndo));
    QCOMPARE(undone, 0);
    open.clear();
    QVERIFY(xtKey(xt, kXtUndo));
    QCOMPARE(undone, 1);
}

void SurfaceSim_Test::theXTouchsBuildModeIsTheWorkbenchsLayers()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    LayerRides *rides = m_doc->controlMap()->layerRides();
    QSignalSpy said(bt, &BoardTransport::said);
    const ShowTree::CueList *list = st->cueList(m_doc->controlMap()->runTabList());
    QVERIFY(list != nullptr);
    const quint32 c1 = list->cues.at(0).id;
    const quint32 layer1 = list->cues.at(0).layers.first().id;
    // The Workbench as Build mode sees it: cue 1's layer, then a scene.
    QString title = QStringLiteral("Cue 1");
    int selected = -1, undone = 0;
    QList<bool> added;
    BoardTransport::BuildHandler h;
    h.layers = [c1, layer1]() {
        BoardTransport::BuildLayer cueLayer;
        cueLayer.name = QStringLiteral("Pars");
        cueLayer.cueId = c1;
        cueLayer.layerId = layer1;
        BoardTransport::BuildLayer scene;
        scene.name = QStringLiteral("Wash");
        return QList<BoardTransport::BuildLayer>{ cueLayer, scene };
    };
    h.title = [&title]() { return title; };
    h.openLayer = [&selected](int index) { selected = index; };
    h.openLayerIndex = [&selected]() { return selected; };
    h.addNew = [&added](bool efx, QString *) { added << efx; return true; };
    h.undoText = []() { return QStringLiteral("add Wash"); };
    h.undo = [&undone]() { ++undone; return QStringLiteral("add Wash"); };
    bt->setBuildHandler(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearBuildHandler(); });
    st->pickCue(c1);
    // A.INST: Build mode, lit, BU on the assignment display, the two layers.
    const quint32 ainst = 128 + 65;
    QVERIFY(bt->owns(u, ainst));
    QVERIFY(xtKey(xt, 65));
    QCOMPARE(bt->mode(u), BoardTransport::Build);
    QCOMPARE(xt.lamp(ainst), 1);
    QCOMPARE(xt.lamp(75u), int(BoardTransport::mcuSegment(QLatin1Char('B'))));
    QCOMPARE(xt.lamp(74u), int(BoardTransport::mcuSegment(QLatin1Char('U'))));
    QCOMPARE(bt->chipText(u), QStringLiteral("X-Touch: Build · layers 1-2"));
    QCOMPARE(bt->stripLayer(u, 0), layer1);
    QCOMPARE(bt->stripLayer(u, 1), ShowTree::invalidId());     // a scene: no cue layer
    BoardTransport::BuildLayer b;
    QVERIFY(bt->buildLayerOn(u, 1, &b));
    QCOMPARE(b.name, QStringLiteral("Wash"));
    QVERIFY(!bt->buildLayerOn(u, 2, nullptr));
    bt->refreshAll();
    QCOMPARE(xt.lamp(128u + kXtSel1), 127);
    QCOMPARE(xt.lamp(128u + kXtSel1 + 1), 127);     // a scene row can be selected
    QCOMPARE(xt.lamp(128u + kXtSel1 + 2), 0);
    QCOMPARE(xt.lamp(128u + kXtSolo1 + 1), 0);      // no Solo on a scene row
    QCOMPARE(dimLevel(m_doc), 255);                 // cue 1 on stage (the preview)
    // The meters (0.7): the cue's layer reads its lights' output; a scene row reads nothing.
    bt->meterTick();
    QVERIFY(bt->showsMeters(u));
    QCOMPARE(bt->meterLevels(u).value(0), 255);
    QCOMPARE(bt->meterLevels(u).value(1), -1);
    // Fader 2, the scene's: no job, said; nothing rides.
    QVERIFY(xt.set(QStringLiteral("#4609"), 127));
    QVERIFY(xt.set(QStringLiteral("#4609"), 40));
    QVERIFY(!rides->hasRides());
    QVERIFY2(lastSaid(said).contains(QStringLiteral("no job")), qPrintable(lastSaid(said)));
    // Fader 1, cue 1's layer: picked up, then it rides as in Show Tree mode.
    QVERIFY(xt.set(QStringLiteral("#513"), 127));
    QVERIFY(xt.set(QStringLiteral("#513"), 32));
    QVERIFY2(rides->isRiding(layer1), qPrintable(lastSaid(said)));
    QVERIFY(qAbs(dimLevel(m_doc) - 64) <= 1);
    /* Bench XB12 (12-18): UNDO puts the ride back first (not stored, the
       newest change), before Build's history; fails on 9577c40f. */
    QCOMPARE(xt.lamp(128u + kXtUndo), 127);
    QVERIFY(xtKey(xt, kXtUndo));
    QVERIFY(!rides->hasPending());
    QCOMPARE(undone, 0);
    QCOMPARE(dimLevel(m_doc), 255);
    QVERIFY2(lastSaid(said).contains(QStringLiteral("fader change")), qPrintable(lastSaid(said)));
    QVERIFY(xtKey(xt, kXtCancel));
    QVERIFY(!rides->hasRides());
    // SEL 2: the Workbench's row 2 selected, its lamp engaged.
    QVERIFY(xtKey(xt, kXtSel1 + 1));
    QCOMPARE(selected, 1);
    QCOMPARE(xt.lamp(128u + kXtSel1 + 1), 1);
    // SOLO 2: said, nothing soloed; SOLO 1: the cue layer's preview Solo.
    QVERIFY(xtKey(xt, kXtSolo1 + 1));
    QCOMPARE(st->previewSoloLayer(), ShowTree::invalidId());
    QVERIFY(xtKey(xt, kXtSolo1));
    QCOMPARE(st->previewSoloLayer(), layer1);
    QVERIFY(xtKey(xt, kXtSolo1));
    // UNDO: Build's own.
    QVERIFY(xtKey(xt, kXtUndo));
    QCOMPARE(undone, 1);
    // F1 / F2 alone stay the console keys; SHIFT + F1 / F2: + Scene / + EFX.
    QVERIFY(!bt->owns(u, 128 + 54));
    QVERIFY(!bt->owns(u, 128 + 55));
    QVERIFY(!bt->owns(u, 60));                      // no jog in Build
    QVERIFY(xt.noteOn(1, kXtShift, 127));
    QVERIFY(bt->owns(u, 128 + 54));
    QVERIFY(xtKey(xt, 54));
    QVERIFY(xtKey(xt, 55));
    QVERIFY(xt.noteOn(1, kXtShift, 0));
    QCOMPARE(added, (QList<bool>{ false, true }));
    // Nothing loaded: the chip says so.
    title.clear();
    bt->buildChanged();
    QCOMPARE(bt->chipText(u), QStringLiteral("X-Touch: Build · nothing in the Workbench"));
    title = QStringLiteral("Cue 1");
    bt->buildChanged();
    // Operate: SHIFT + F1 and SEL refused, said.
    m_doc->setMode(Doc::Operate);
    said.clear();
    QVERIFY(xt.noteOn(1, kXtShift, 127));
    QVERIFY(xtKey(xt, 54));
    QVERIFY(xt.noteOn(1, kXtShift, 0));
    QCOMPARE(added.size(), 2);
    QVERIFY2(lastSaid(said).contains(QStringLiteral("Design only")), qPrintable(lastSaid(said)));
    m_doc->setMode(Doc::Design);
    // AUDIO: from Build to Show Tree mode.
    QVERIFY(xtKey(xt, kXtAudio));
    QCOMPARE(bt->mode(u), BoardTransport::ShowTree);
}

/* The X-Touch's lamps by the rule: the mode's key engaged (its blink: the
   Mackie LEDs are on / off, velocity 1 the board's own flash), the other
   live (on), in Operate too (SHIFT + it switches: it can be used); a strip with a group
   lit; the Timeline's keys live; a refresh with nothing new sends nothing,
   a replug's resend sends them all. */
void SurfaceSim_Test::theXTouchsKeysAreLitByWhatTheyDo()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    const SurfaceLayout l = SurfaceLayout::forProfile(QStringLiteral("Behringer X-Touch"));
    FakeTimeline tl;
    tl.show = FakeTimeline::make(m_doc, 2);
    tl.show->setMarker(2000, 2000, QStringLiteral("A"));
    quint32 position = 1000;
    BoardTransport::TimelineHandler h = tl.handler();
    h.position = [&position]() { return position; };
    bt->setTimeline(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearTimeline(); });
    const quint32 midiKey = 128 + kXtMidi, inputsKey = 128 + kXtInputs;
    const quint32 sel1 = l.strips().sel.at(0), sel2 = l.strips().sel.at(1), mute1 = l.strips().mute.at(0);
    bt->resend(u);
    QCOMPARE(xt.lamp(midiKey), 1);          // Cues: engaged, the board's blink
    QCOMPARE(xt.lamp(inputsKey), 127);      // a press switches: live, on
    QVERIFY(xt.lamp(sel1) <= 0);            // no group's master: dark
    QVERIFY(bt->assignStripGroup(u, 0, m_doc->fixtureGroups().first()->id()));
    settle();
    QCOMPARE(xt.lamp(sel1), 127);
    QCOMPARE(xt.lamp(mute1), 127);
    QVERIFY(xt.lamp(sel2) <= 0);
    /* Operate: one key alone does not switch the mode, SHIFT + it does: it
       can be used, so it stays live (on), SHIFT held or not. */
    m_doc->setMode(Doc::Operate);
    settle();
    QCOMPARE(xt.lamp(inputsKey), 127);
    QVERIFY(xt.noteOn(1, kXtShift, 127));
    QCOMPARE(xt.lamp(inputsKey), 127);
    QVERIFY(xt.noteOn(1, kXtShift, 0));
    QCOMPARE(xt.lamp(inputsKey), 127);
    m_doc->setMode(Doc::Design);
    settle();
    // The Timeline: its keys are this board's now.
    QVERIFY(xtKey(xt, kXtInputs));
    settle();
    QCOMPARE(xt.lamp(inputsKey), 1);
    QCOMPARE(xt.lamp(midiKey), 127);
    QCOMPARE(xt.lamp(quint32(128 + kXtPlay)), 127);
    QCOMPARE(xt.lamp(quint32(128 + kXtNudge)), 127);
    QVERIFY(xtKey(xt, kXtNudge));
    settle();
    QCOMPARE(xt.lamp(quint32(128 + kXtNudge)), 1);
    QVERIFY(xtKey(xt, kXtNudge));       // NUDGE off: REW / FF go to the markers
    settle();
    // FF (the bench): lit while a marker is ahead of the playhead, dark past the last; REW past the start.
    const quint32 ff = 128 + kXtFf, rew = l.transportKey(QStringLiteral("rewind"));
    bt->refreshAll();
    QCOMPARE(xt.lamp(ff), 127);
    QCOMPARE(xt.lamp(rew), 127);
    position = 3000;
    bt->refreshAll();
    QCOMPARE(xt.lamp(ff), 0);
    QCOMPARE(xt.lamp(rew), 127);
    position = 0;
    bt->refreshAll();
    QCOMPARE(xt.lamp(ff), 127);
    QCOMPARE(xt.lamp(rew), 0);
    // Nothing new: nothing sent. A replug's resend: everything.
    const int before = bt->lampMessages();
    bt->refreshAll();
    settle();
    QCOMPARE(bt->lampMessages(), before);
    bt->resend(u);
    settle();
    QVERIFY(bt->lampMessages() - before >= 10);
}

void SurfaceSim_Test::theXTouchsTimelineTransportIsADawsAndCounts()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    FakeTimeline tl;
    tl.show = FakeTimeline::make(m_doc, 2);
    tl.show->setTimeDivision(Show::BPM_4_4, 120);      // a beat is half a second
    int marks = 0;
    quint32 position = 1000;
    QList<quint32> seeks;
    BoardTransport::TimelineHandler h = tl.handler();
    h.addMarker = [&marks]() { ++marks; };
    h.position = [&position]() { return position; };
    h.seek = [&seeks, &position](quint32 ms) { seeks << ms; position = ms; };
    bt->setTimeline(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearTimeline(); });
    QList<int> commands;
    ShowControl *sc = m_doc->showControl();
    sc->setGoGuardMs(0);
    sc->setRunHandler([&commands, sc](const ShowControl::Request &r, ShowControl::Route) {
        commands << int(r.command);
        return r.command == ShowControl::AllOff ? sc->execute(r) : true;
    });

    // Cues: PLAY is GO, the Timeline untouched; the display dark.
    QVERIFY(xtKey(xt, kXtPlay));
    settle();
    QCOMPARE(int(commands.count(int(ShowControl::Go))), 1);
    QCOMPARE(tl.plays, 0);
    QCOMPARE(xt.lamp(73u), int(BoardTransport::mcuSegment(QLatin1Char(' '))));

    // INPUTS: the Timeline. PLAY plays it, never GO.
    QVERIFY(xtKey(xt, kXtInputs));
    QVERIFY(xtKey(xt, kXtPlay));
    settle();
    QCOMPARE(tl.plays, 1);
    QCOMPARE(int(commands.count(int(ShowControl::Go))), 1);
    // A lone STOP stops the Timeline, never the emergency stop.
    QVERIFY(xtKey(xt, kXtStop));
    settle();
    QCOMPARE(tl.stops, 1);
    QVERIFY(!m_doc->outputRuleKeeper()->emergencyStopped());
    // CYCLE loops, lit; MARKER marks.
    QVERIFY(xtKey(xt, kXtCycle));
    settle();
    QVERIFY(tl.cycle);
    QCOMPARE(xt.lamp(quint32(128 + kXtCycle)), 1)   /* on: engaged */;
    QVERIFY(xtKey(xt, kXtMarker));
    QCOMPARE(marks, 1);
    /* Running in Operate, CYCLE alone would loop the show A-B under the
       operator: refused and said; with SHIFT it toggles. */
    m_doc->setMode(Doc::Operate);
    tl.playing = true;
    QVERIFY(xtKey(xt, kXtCycle));
    settle();
    QVERIFY2(tl.cycle, "a lone CYCLE changed a running Timeline's loop in Operate");
    QVERIFY(xt.raw(QByteArray::fromHex("90467f90567f905600904600")));
    settle();
    QVERIFY(!tl.cycle);
    QVERIFY(xt.raw(QByteArray::fromHex("90467f90567f905600904600")));
    settle();
    QVERIFY(tl.cycle);
    tl.playing = false;
    m_doc->setMode(Doc::Design);

    // The counts: 1000 ms at 120 4/4 is bar 1 beat 3 ("  1. 3. 1.000"); BEATS lit.
    bt->refreshDisplay(u);
    QVERIFY(bt->showsBeats(u));
    QCOMPARE(BoardTransport::timecodeText(tl.show, 1000, true), QStringLiteral("  1 3 1000"));
    QCOMPARE(xt.lamp(71u), int(BoardTransport::mcuSegment(QLatin1Char('1'), true)));
    QCOMPARE(xt.lamp(69u), int(BoardTransport::mcuSegment(QLatin1Char('3'), true)));
    QCOMPARE(xt.lamp(64u), int(BoardTransport::mcuSegment(QLatin1Char('0'))));
    QCOMPARE(xt.lamp(242u), 127);
    QCOMPARE(xt.lamp(241u), 0);
    // SMPTE/BEATS: the time, SMPTE lit.
    QVERIFY(xtKey(xt, kXtSmpte));
    QVERIFY(!bt->showsBeats(u));
    QCOMPARE(BoardTransport::timecodeText(tl.show, 1000, false), QStringLiteral("  00001  0"));
    QCOMPARE(xt.lamp(67u), int(BoardTransport::mcuSegment(QLatin1Char('1'), true)));
    QCOMPARE(xt.lamp(241u), 127);
    QCOMPARE(xt.lamp(242u), 0);
    QVERIFY(xtKey(xt, kXtSmpte));
    QVERIFY(bt->showsBeats(u));

    // NUDGE lit: FF steps a beat (500 ms), not to a marker.
    QVERIFY(xtKey(xt, kXtNudge));
    settle();
    QVERIFY(bt->nudgeOn(u));
    QCOMPARE(xt.lamp(quint32(128 + kXtNudge)), 1);
    QVERIFY(xtKey(xt, kXtFf));
    QCOMPARE(seeks, QList<quint32>({ 1500u }));
    QVERIFY(tl.jumps.isEmpty());
    QVERIFY(xtKey(xt, kXtNudge));
    QVERIFY(xtKey(xt, kXtFf));
    QCOMPARE(tl.jumps, QList<int>({ 1 }));

    // CLICK: its lamp flashes on the beat (lit on the beat, dark past its first quarter).
    QVERIFY(xtKey(xt, kXtClick));
    QVERIFY(bt->clickOn(u));
    position = 2000;
    bt->refreshDisplay(u);
    QCOMPARE(xt.lamp(quint32(128 + kXtClick)), 127);
    position = 2300;
    bt->refreshDisplay(u);
    QCOMPARE(xt.lamp(quint32(128 + kXtClick)), 0);

    // MIDI: Cues again; PLAY is GO; the display dark, "CU".
    QVERIFY(xtKey(xt, kXtMidi));
    QCOMPARE(bt->mode(u), BoardTransport::Cues);
    QCOMPARE(xt.lamp(71u), int(BoardTransport::mcuSegment(QLatin1Char(' '))));
    QCOMPARE(xt.lamp(242u), 0);
    QVERIFY(xtKey(xt, kXtPlay));
    settle();
    QCOMPARE(int(commands.count(int(ShowControl::Go))), 2);
    QCOMPARE(tl.plays, 1);
    // In Cues the Timeline's keys are not the board's (free for the map).
    QVERIFY(!bt->owns(u, quint32(128 + kXtNudge)));
    QVERIFY(!bt->owns(u, quint32(128 + kXtMarker)));
}

void SurfaceSim_Test::scrubIsLitWhenTheJogDoesSomething()
{
    /* Owner 12-23: "there's a light on the scrub wheel .. do we light and
       unlight that based on it's being usable?" The jog has no light: SCRUB
       beside it is lit while a turn would do something in the board's mode
       and dark while it would not (fine jog still blinks it). */
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    QSignalSpy said(bt, &BoardTransport::said);
    const int scrubNote = 101, kXtBuild = 65;
    const quint32 scrub = quint32(128 + scrubNote);
    auto lampNow = [&]() { bt->refreshAll(); settle(); return xt.lamp(scrub); };

    FakeTimeline tl;
    tl.show = FakeTimeline::make(m_doc, 2);
    quint32 position = 1000;
    bool follows = false;
    BoardTransport::TimelineHandler h = tl.handler();
    h.position = [&position]() { return position; };
    h.seek = [&position](quint32 ms) { position = ms; };
    h.followsTimecode = [&follows]() { return follows; };
    bt->setTimeline(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearTimeline(); bt->clearEditHandler(); });

    // Cues: the jog has no job, SCRUB dark.
    QCOMPARE(bt->mode(u), BoardTransport::Cues);
    QVERIFY(!bt->jogActs(u));
    QVERIFY(lampNow() <= 0);        // dark, or never the board's to light (free for the map)

    // Timeline: the jog moves the playhead, lit; fine jog blinks it.
    QVERIFY(xtKey(xt, kXtInputs));
    QCOMPARE(bt->mode(u), BoardTransport::Timeline);
    QVERIFY(bt->jogActs(u));
    QCOMPARE(lampNow(), 127);
    QVERIFY(xtKey(xt, scrubNote));
    QVERIFY(bt->fineJog(u));
    QCOMPARE(lampNow(), 1);
    QVERIFY(xtKey(xt, scrubNote));
    QVERIFY(!bt->fineJog(u));
    // Following timecode the playhead is never moved from a board: dark.
    follows = true;
    QVERIFY(!bt->jogActs(u));
    QCOMPARE(lampNow(), 0);
    follows = false;
    // Running in Operate the jog waits for a pause: dark; paused, lit again.
    tl.playing = true;
    m_doc->setMode(Doc::Operate);
    QVERIFY(!bt->jogActs(u));
    QCOMPARE(lampNow(), 0);
    tl.playing = false;
    QCOMPARE(lampNow(), 127);
    m_doc->setMode(Doc::Design);

    // Show Tree: the jog steps cue to cue, lit while the list has another cue.
    ShowTreeController *st = m_doc->showTree();
    const ShowTree::CueList *list = st->cueList(m_doc->controlMap()->runTabList());
    QVERIFY(list != nullptr && !list->cues.isEmpty());
    const quint32 listId = list->id;
    while (st->cueList(listId)->cues.size() > 1)
        QVERIFY(st->removeCue(st->cueList(listId)->cues.last().id));
    const quint32 c1 = st->cueList(listId)->cues.at(0).id;
    quint32 open = ShowTree::invalidId();
    BoardTransport::EditHandler eh;
    eh.showCue = [st](quint32 cueId) { st->pickCue(cueId); };
    eh.openLayer = [&open](quint32, quint32 layerId) { open = layerId; };
    eh.openLayerId = [&open]() { return open; };
    bt->setEditHandler(eh);
    QVERIFY(xtKey(xt, kXtAudio));
    QCOMPARE(bt->mode(u), BoardTransport::ShowTree);
    st->pickCue(c1);
    settle();
    QVERIFY(bt->owns(u, scrub));
    QVERIFY(!bt->jogActs(u));       // one cue: nowhere to step
    QCOMPARE(lampNow(), 0);
    QVERIFY(st->addCue(listId, 0, QStringLiteral("Two")) != ShowTree::invalidId());
    settle();
    QVERIFY(bt->jogActs(u));
    QCOMPARE(lampNow(), 127);
    // A press says what the jog does here.
    QVERIFY(xtKey(xt, scrubNote));
    QVERIFY2(lastSaid(said).contains(QStringLiteral("cue to cue")), qPrintable(lastSaid(said)));
    QVERIFY(!bt->fineJog(u));

    // Build, the Workbench's rows: the jog has no job, dark.
    QVERIFY(xtKey(xt, kXtBuild));
    QCOMPARE(bt->mode(u), BoardTransport::Build);
    QVERIFY(!bt->jogActs(u));
    QCOMPARE(lampNow(), 0);
    QVERIFY(xtKey(xt, scrubNote));
    QVERIFY2(lastSaid(said).contains(QStringLiteral("nothing to do")), qPrintable(lastSaid(said)));
}

void SurfaceSim_Test::theXTouchsJogMovesThePlayhead()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    QSignalSpy said(bt, &BoardTransport::said);
    FakeTimeline tl;
    tl.show = FakeTimeline::make(m_doc, 2);     // plain Time: the display shows the time
    quint32 position = 1000;
    int zoomed = 0;
    bool follows = false;
    BoardTransport::TimelineHandler h = tl.handler();
    h.position = [&position]() { return position; };
    h.seek = [&position](quint32 ms) { position = ms; };
    h.zoom = [&zoomed](int z) { zoomed += z; };
    h.followsTimecode = [&follows]() { return follows; };
    bt->setTimeline(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearTimeline(); });
    qint64 now = 100000;
    bt->setClock([&now]() { return now; });
    const int jogCc = 60, scrubNote = 101;
    QVERIFY(xtKey(xt, kXtInputs));
    QCOMPARE(bt->mode(u), BoardTransport::Timeline);

    // Turned slowly: a tenth of a second a click (CC 60: 1 clockwise, 65 one counter-clockwise).
    for (int i = 0; i < 3; ++i)
    {
        now += 500;
        QVERIFY(xt.cc(1, jogCc, 1));
    }
    QCOMPARE(position, 1300u);
    // The display follows at once: 1.3 s is frame 9 of second 1.
    QCOMPARE(BoardTransport::timecodeText(tl.show, position, false), QStringLiteral("  00001  9"));
    QCOMPARE(xt.lamp(64u), int(BoardTransport::mcuSegment(QLatin1Char('9'))));
    QCOMPARE(xt.lamp(67u), int(BoardTransport::mcuSegment(QLatin1Char('1'), true)));
    now += 500;
    QVERIFY(xt.cc(1, jogCc, 65));
    QCOMPARE(position, 1200u);
    // Turned fast (clicks 10 ms apart): eight times as far.
    now += 500;
    QVERIFY(xt.cc(1, jogCc, 1));
    QCOMPARE(position, 1300u);
    now += 10;
    QVERIFY(xt.cc(1, jogCc, 1));
    QCOMPARE(position, 2100u);
    // Turned slowly, then clicks arriving together (held up behind the GUI): the hand's speed, not x8.
    now += 500;
    QVERIFY(xt.cc(1, jogCc, 1));
    QCOMPARE(position, 2200u);
    now += 1;
    QVERIFY(xt.cc(1, jogCc, 1));
    QVERIFY2(position == 2300u, qPrintable(QStringLiteral("a burst click went to %1").arg(position)));
    position = 2100;
    // SCRUB lit: a frame a click, however fast.
    QVERIFY(xtKey(xt, scrubNote));
    QVERIFY(bt->fineJog(u));
    QCOMPARE(xt.lamp(quint32(128 + scrubNote)), 1);
    now += 10;
    QVERIFY(xt.cc(1, jogCc, 1));
    QCOMPARE(position, 2133u);
    QVERIFY(xtKey(xt, scrubNote));
    QVERIFY(!bt->fineJog(u));
    // Never before the start.
    now += 500;
    QVERIFY(xt.cc(1, jogCc, 64 + 60));
    QCOMPARE(position, 0u);
    // SHIFT + jog zooms; the playhead stays.
    QVERIFY(xt.noteOn(1, kXtShift, 127));
    QVERIFY(xt.cc(1, jogCc, 2));
    QVERIFY(xt.noteOn(1, kXtShift, 0));
    QCOMPARE(zoomed, 2);
    QCOMPARE(position, 0u);
    /* Playing in Design: the playhead moves and it plays on (a DAW's jog).
       Each seek restarts a running show, so a spin's clicks are gathered
       into one seek a window. */
    tl.playing = true;
    int seeks = 0;
    h.seek = [&position, &seeks](quint32 ms) { position = ms; ++seeks; };
    bt->setTimeline(h);
    QVERIFY(xtKey(xt, kXtInputs));
    QCOMPARE(bt->mode(u), BoardTransport::Timeline);
    QElapsedTimer spun;
    spun.start();
    now += 500;
    QVERIFY(xt.cc(1, jogCc, 2));
    now += 500;
    QVERIFY(xt.cc(1, jogCc, 3));
    QCOMPARE(seeks, 0);             // gathered, not yet moved
    QTRY_COMPARE(seeks, 1);
    // The clicks' sum, plus what the show played meanwhile (on the wall clock).
    QVERIFY2(position >= 500u && qint64(position) <= 500 + spun.elapsed(),
             qPrintable(QStringLiteral("%1 after %2 ms").arg(position).arg(spun.elapsed())));
    QVERIFY(tl.playing);
    position = 500;
    // Playing in Operate: not moved, said.
    m_doc->setMode(Doc::Operate);
    now += 500;
    QVERIFY(xt.cc(1, jogCc, 5));
    QCOMPARE(position, 500u);
    QVERIFY2(lastSaid(said).contains(QStringLiteral("running")), qPrintable(lastSaid(said)));
    m_doc->setMode(Doc::Design);
    // Following timecode: never moved from the board.
    tl.playing = false;
    follows = true;
    now += 500;
    QVERIFY(xt.cc(1, jogCc, 5));
    QCOMPARE(position, 500u);
    QVERIFY(lastSaid(said).contains(QStringLiteral("timecode")));
}

/* Train 053zzm, strict under load: a spin while the show played lost
   clicks. A gathered seek restarts the show, which is not running again
   until the master timer's next tick (late under load), and the playhead on
   the screen can still read the stopped show's place. Clicks in that gap
   are the spin's: counted from where the spin has the playhead, and the
   seek waits for the show to run again, landing at the clicks' sum. */
void SurfaceSim_Test::aJogSpinKeepsItsClicksWhileTheShowRestarts()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    FakeTimeline tl;
    tl.show = FakeTimeline::make(m_doc, 2);
    quint32 position = 10000;
    int seeks = 0;
    BoardTransport::TimelineHandler h = tl.handler();
    h.position = [&position]() { return position; };
    // A seek of a running show restarts it: not running until the test says the timer ticked.
    h.seek = [&](quint32 ms) { position = ms; ++seeks; tl.playing = false; };
    bt->setTimeline(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearTimeline(); });
    qint64 now = 100000;
    bt->setClock([&now]() { return now; });
    QVERIFY(xtKey(xt, kXtInputs));
    QCOMPARE(bt->mode(u), BoardTransport::Timeline);
    QElapsedTimer spun;
    spun.start();
    tl.playing = true;
    // Ten clicks (x1, a tenth of a second each): one seek, a second on.
    for (int i = 0; i < 10; ++i)
    {
        now += 200;
        QVERIFY(xt.cc(1, 60, 1));
    }
    QTRY_COMPARE(seeks, 1);
    // + kMsSlack: the transport's own elapsed timer and this one each round down to whole ms.
    const qint64 kMsSlack = 5;
    QVERIFY2(position >= 11000u && qint64(position) <= 11000 + spun.elapsed() + kMsSlack,
             qPrintable(QString::number(position)));
    // The show not running yet, the screen still reading the stopped show's place: ten more clicks.
    QTest::qWait(300);
    position = 10000;
    for (int i = 0; i < 10; ++i)
    {
        now += 200;
        QVERIFY(xt.cc(1, 60, 1));
    }
    QTest::qWait(200);
    QVERIFY2(seeks == 1, qPrintable(QStringLiteral("%1 seeks while the show was restarting").arg(seeks)));
    // The tick: running again, and the one seek lands at the twenty clicks' sum.
    tl.playing = true;
    QTRY_COMPARE(seeks, 2);
    QVERIFY2(position >= 12000u && qint64(position) <= 12000 + spun.elapsed() + kMsSlack,
             qPrintable(QStringLiteral("%1 after %2 ms").arg(position).arg(spun.elapsed())));
}

/* Bench X7 (build 6334): holding the flash key on strip 2 gave the person
   nothing to see. The footer now says what the key flashes while it is held
   (or why there is nothing to light) and the group is flashed, strip 2 as
   strip 1. Bench XT6 (0.7): the flash is SOLO's, no longer MUTE's. */
void SurfaceSim_Test::theXTouchsSoloSaysWhatItFlashes()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ControlMap *cm = m_doc->controlMap();
    m_doc->setMode(Doc::Design);
    FixtureGroup *first = new FixtureGroup(m_doc);
    first->setName(QStringLiteral("Front"));
    QVERIFY(m_doc->addFixtureGroup(first));
    FixtureGroup *second = new FixtureGroup(m_doc);
    second->setName(QStringLiteral("USt-W-ALL"));
    QVERIFY(m_doc->addFixtureGroup(second));
    QVERIFY(bt->assignStripGroup(u, 0, first->id()));
    QVERIFY(bt->assignStripGroup(u, 1, second->id()));
    QSignalSpy said(bt, &BoardTransport::said);
    const int solo2 = 9;        // SOLO of strip 2 (note 8 + 1)
    QVERIFY(xt.noteOn(1, solo2, 127));
    QVERIFY(cm->isFlashing(second->id()));
    QVERIFY2(!cm->isFlashing(first->id()), "SOLO 2 flashed strip 1's group");
    QCOMPARE(said.count(), 1);
    const QString line = said.last().at(0).toString();
    QVERIFY2(line.contains(QStringLiteral("SOLO 2")) && line.contains(QStringLiteral("USt-W-ALL")), qPrintable(line));
    // This group holds no fixture: the line says there is nothing to light, not a silent key.
    QVERIFY2(line.contains(QStringLiteral("no dimmer or colour channel")), qPrintable(line));
    QVERIFY(xt.noteOn(1, solo2, 0));
    QVERIFY(!cm->isFlashing(second->id()));
    QVERIFY(!m_doc->groupMasters()->isMuted(second->id()));     // a flash mutes nothing
}

/* Bench XT5 (0.7): "shouldn't MUTE black out, not full?" In Cues the
   X-Touch's MUTE takes its strip's group to black, as a mixer's mute: a
   press mutes, the next brings it back, in Design and Operate alike, said
   on the footer, its lamp blinking while it is muted (the Mackie blink is
   velocity 1). MUTE 2 is strip 2's alone; a strip with no group has none.
   Bench 12-17 ("just blinked the button, no change"): the muted strip turns
   red with MUTE under its name; a strip with no group is lit cyan, free to
   give one (it was dark). Those two fail on d14edc34. */
void SurfaceSim_Test::theXTouchsMuteTakesItsGroupToBlack()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ControlMap *cm = m_doc->controlMap();
    GroupMasters *gm = m_doc->groupMasters();
    m_doc->setMode(Doc::Design);
    FixtureGroup *first = new FixtureGroup(m_doc);
    first->setName(QStringLiteral("Front"));
    QVERIFY(m_doc->addFixtureGroup(first));
    FixtureGroup *second = new FixtureGroup(m_doc);
    second->setName(QStringLiteral("StepTops"));
    QVERIFY(m_doc->addFixtureGroup(second));
    QVERIFY(bt->assignStripGroup(u, 0, first->id()));
    QVERIFY(bt->assignStripGroup(u, 1, second->id()));
    settle();
    QSignalSpy said(bt, &BoardTransport::said);
    const int mute2 = 17, mute3 = 18;   // MUTE of strips 2 and 3 (note 16 + n)
    QCOMPARE(xt.lamp(quint32(128 + mute2)), 127);              // a press would mute it: live
    QVERIFY(xt.lamp(quint32(128 + mute3)) <= 0);               // no group: dark (never lit)

    QVERIFY(xt.noteOn(1, mute2, 127));
    QVERIFY(xt.noteOn(1, mute2, 0));                            // the release does nothing more
    settle();
    QVERIFY(gm->isMuted(second->id()));
    QVERIFY(!gm->isMuted(first->id()));
    QVERIFY(!cm->isFlashing(second->id()));
    QVERIFY2(said.last().at(0).toString().contains(QStringLiteral("StepTops is dark")),
             qPrintable(said.last().at(0).toString()));
    QCOMPARE(xt.lamp(quint32(128 + mute2)), 1);                // muted: the Mackie blink
    QCOMPARE(bt->jobWords(u, 128 + mute2, BoardTransport::Cues, true), QStringLiteral("Unmute"));
    // The strip says it: red, MUTE under StepTops; Front white; strip 3 (no group) cyan, free.
    using S = BoardTransport::StripState;
    QCOMPARE(bt->stripState(u, 1), S::Muted);
    QCOMPARE(bt->stripState(u, 0), S::Own);
    QCOMPARE(bt->stripState(u, 2), S::Free);
    QCOMPARE(xtStripLine(m_stub, 1).value(1), QStringLiteral("MUTE"));
    QCOMPARE(xtStripColours(m_stub).mid(0, 3), QList<int>({ 7, 1, 6 }));

    // In Operate too: a mute darkens, it never starts anything.
    m_doc->setMode(Doc::Operate);
    settle();
    QVERIFY(xt.noteOn(1, mute2, 127));
    QVERIFY(xt.noteOn(1, mute2, 0));
    settle();
    QVERIFY(!gm->isMuted(second->id()));
    QVERIFY2(said.last().at(0).toString().contains(QStringLiteral("StepTops is back")),
             qPrintable(said.last().at(0).toString()));
    QCOMPARE(xt.lamp(quint32(128 + mute2)), 127);
    QCOMPARE(bt->stripState(u, 1), S::Own);
    QVERIFY(xtStripLine(m_stub, 1).value(1) != QLatin1String("MUTE"));
    QCOMPARE(xtStripColours(m_stub).value(1), 7);
    int clockMs = 100000;
    bt->setClock([&clockMs]() { return qint64(clockMs); });
    const auto realClock = qScopeGuard([bt]() { bt->setClock(nullptr); });
    QVERIFY(xt.noteOn(1, mute3, 127));                          // no group: nothing...
    QVERIFY(xt.noteOn(1, mute3, 0));
    settle();
    QVERIFY(gm->mutedGroups().isEmpty());
    // ...but it says how to give it one (bench 12-18: silent; fails on 039c7ebb).
    QVERIFY2(said.last().at(0).toString().contains(QStringLiteral("strip 3 has no group: hold SEL 3")),
             qPrintable(said.last().at(0).toString()));
    // So does its V-Pot with nothing selected for the Encoder bank (CC 18: V-Pot 3), two seconds on.
    m_doc->programmer()->setProgrammerSelection({});
    clockMs += 3000;
    const int before = said.size();
    QVERIFY(xt.cc(1, 18, 1));
    settle();
    QVERIFY2(said.size() > before && said.last().at(0).toString().contains(QStringLiteral("strip 3 has no group")),
             qPrintable(said.isEmpty() ? QString() : said.last().at(0).toString()));

    // Muted from elsewhere (the Run tab, a script): the lamp follows.
    gm->setMuted(second->id(), true);
    settle();
    QCOMPARE(xt.lamp(quint32(128 + mute2)), 1);
    gm->setMuted(second->id(), false);
    settle();
    QCOMPARE(xt.lamp(quint32(128 + mute2)), 127);
    m_doc->setMode(Doc::Design);
}

/* The X-Touch's F1 (Sub GO) on a cue with no sub-cues fires the hit armed
   for that cue, and the footer names it; a second press turns it off.
   Bench XT15 (0.7): F1 was dark the whole time ("perhaps it should be
   blinking?"). It blinks while a press would fire the hit (Operate, the cue
   live), is on while the hit is on, and is dark when a press would do
   nothing (the list stopped, or Design). Bench 12-17: the hit plays while
   F1 is held and stops on its release (it latched until a second press). */
void SurfaceSim_Test::theXTouchsF1FiresTheCuesHit()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    ControlMap *cm = m_doc->controlMap();
    const ControlMap::Binding *f1 = cm->bindingOn(u, 182);
    QVERIFY(f1 != nullptr);
    QCOMPARE(f1->target, ControlMap::job(ControlMap::SubGoTarget));
    // The show's own fixtures (the board's setup made them): a list and a lit hit.
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(!m_doc->fixtures().isEmpty());
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName(QStringLiteral("Vox"));
    QVERIFY(m_doc->addFixtureGroup(g));
    g->assignFixture(m_doc->fixtures().first()->id());
    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer, m_doc);
    full->setName(QStringLiteral("Vox full"));
    full->setValue(255);
    m_doc->addPalette(full);
    ShowTree::Target t;
    t.groups << g->id();
    const quint32 list = st->addCueList(st->addProduction(QStringLiteral("Show")), QStringLiteral("Main"));
    const quint32 cue = st->addCue(list, -1, QStringLiteral("Solo Start"));
    st->setLayerLook(cue, st->addLayer(cue, t), st->lookForPalette(full->id()));
    st->addCue(list, 0, QStringLiteral("Solo End"));
    cm->setRunTabList(list);
    const quint32 hit = st->addHit(ShowTree::HitScope::Cue, cue, QStringLiteral("Vocal"));
    st->setLayerLook(hit, st->addLayer(hit, t), st->lookForPalette(full->id()));
    Function *f = m_doc->function(st->lookFunction(hit));
    QVERIFY(f != nullptr);
    QSignalSpy fired(cm, &ControlMap::fired);
    const quint32 f1Lamp = 128 + 54;
    settle();
    QCOMPARE(xt.lamp(f1Lamp), 0);                           // nothing playing: dark
    m_doc->setMode(Doc::Operate);
    ShowControl::Request go;
    go.command = ShowControl::Go;
    go.chaser = st->cueList(list)->chaser;
    QVERIFY(m_doc->showControl()->run(go, ShowControl::RouteOther));
    m_doc->masterTimer()->timerTick();
    settle();
    QTRY_COMPARE(st->runningCue(list), cue);
    QTRY_COMPARE(xt.lamp(f1Lamp), 1);                       // a press would fire the hit: the Mackie blink
    QCOMPARE(cm->lamp(*cm->bindingOn(u, 182)), ControlMap::LampWaiting);
    // Bench 12-17: momentary from the board, whatever the hit's own Toggle ("a latched thing would be a sub-cue").
    QVERIFY(xt.noteOn(1, 54, 127));
    m_doc->masterTimer()->timerTick();
    settle();
    QTRY_VERIFY2(f->isRunning(), "F1 did not fire the cue's hit");
    QVERIFY(!fired.isEmpty());
    QCOMPARE(fired.last().at(0).toString(), QStringLiteral("Sub GO: hit H1 Vocal"));
    QTRY_COMPARE(xt.lamp(f1Lamp), 127);                     // held: the hit is on
    QVERIFY(xt.noteOn(1, 54, 0));                           // let go: off (fails on d14edc34: it latched)
    // Off at the release, or at the end of its own time: in real time, on the timer.
    for (int i = 0; i < 250 && f->isRunning(); ++i)
    {
        m_doc->masterTimer()->timerTick();
        settle();
        QTest::qSleep(MasterTimer::tick());
    }
    QVERIFY(!f->isRunning());
    QCOMPARE(fired.last().at(0).toString(), QStringLiteral("Sub GO: let go"));
    QTRY_COMPARE(xt.lamp(f1Lamp), 1);                       // ready to fire it again
    // In Design a hit never fires: dark, though the cue is live.
    m_doc->setMode(Doc::Design);
    settle();
    QTRY_COMPARE(xt.lamp(f1Lamp), 0);
    m_doc->function(go.chaser)->stop(FunctionParent::master());
    settle();
}

/* 0.7 review (12-29): the board dropped off USB while the show was being
   programmed and came back in Cues, so its faders did not edit the cue's
   layers until AUDIO TRACK was pressed again (its strips looked like a board
   that had stopped). It comes back in the mode it left, on the bank it was on. */
void SurfaceSim_Test::theXTouchComesBackInTheModeItWasIn()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    InputOutputMap *iom = m_doc->inputOutputMap();
    LayerRides *rides = m_doc->controlMap()->layerRides();
    ShowTreeController *st = m_doc->showTree();
    const quint32 c1 = st->cueList(m_doc->controlMap()->runTabList())->cues.at(0).id;
    const quint32 layer = st->cueList(m_doc->controlMap()->runTabList())->cues.at(0).layers.first().id;
    BoardTransport::EditHandler h;
    h.showCue = [st](quint32 cueId) { st->pickCue(cueId); };
    bt->setEditHandler(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearEditHandler(); });
    const quint32 audioKey = 128 + kXtAudio, midiKey = 128 + kXtMidi;
    auto away = [&]() {
        return iom->inputPatch(u) == nullptr || iom->inputPatch(u)->plugin() == nullptr;
    };
    QVERIFY(xtKey(xt, kXtAudio));
    st->pickCue(c1);
    settle();
    QCOMPARE(bt->mode(u), BoardTransport::ShowTree);
    QCOMPARE(bt->stripLayer(u, 0), layer);
    const QString chip = bt->chipText(u);

    // Gone: no mode of its own meanwhile.
    QVERIFY(xt.unplug());
    QTRY_VERIFY(away());
    xt.forgetLamps();
    QVERIFY(xt.replug());
    QTRY_VERIFY(!away());
    settle();
    QCOMPARE(bt->mode(u), BoardTransport::ShowTree);
    QCOMPARE(bt->chipText(u), chip);
    QCOMPARE(bt->stripLayer(u, 0), layer);
    // Its lights say so once it is sent them, and its fader rides the layer with no key pressed.
    QTRY_COMPARE(xt.lamp(audioKey), 1);
    QVERIFY(xt.lamp(midiKey) != 1);
    QCOMPARE(dimLevel(m_doc), 255);
    QVERIFY(xt.set(QStringLiteral("#513"), 127));     // on the layer's level: picked up
    settle();
    QVERIFY(xt.set(QStringLiteral("#513"), 32));
    settle();
    QVERIFY(rides->hasRides());
    QVERIFY2(qAbs(dimLevel(m_doc) - 64) <= 1, qPrintable(QString::number(dimLevel(m_doc))));
    /* Gone again with the ride not stored: it is still there, and the fader,
       which may stand anywhere now, is picked up at its level afresh (it
       would have thrown the layer to 0 here). */
    QVERIFY(xt.unplug());
    QTRY_VERIFY(away());
    QVERIFY(xt.replug());
    QTRY_VERIFY(!away());
    settle();
    QVERIFY(rides->isPending(layer));
    QVERIFY(xt.set(QStringLiteral("#513"), 0));
    settle();
    QVERIFY2(qAbs(dimLevel(m_doc) - 64) <= 1, qPrintable(QString::number(dimLevel(m_doc))));
    QVERIFY(xt.set(QStringLiteral("#513"), 32));
    QVERIFY(xt.set(QStringLiteral("#513"), 60));
    settle();
    QVERIFY2(qAbs(dimLevel(m_doc) - 120) <= 1, qPrintable(QString::number(dimLevel(m_doc))));
    rides->drop();

    // Ten layers, and the board on the second bank: twice in a row.
    const QLCPalette *full = m_doc->palettes().first();
    for (int i = 0; i < 9; ++i)
    {
        Fixture *f = new Fixture(m_doc);
        f->setAddress(quint32(10 + i));
        f->setUniverse(0);
        f->setChannels(1);
        QVERIFY(m_doc->addFixture(f));
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(QStringLiteral("G%1").arg(i + 2));
        QVERIFY(m_doc->addFixtureGroup(g));
        g->assignFixture(f->id());
        ShowTree::Target t;
        t.groups << g->id();
        QVERIFY(st->setLayerLook(c1, st->addLayer(c1, t), st->lookForPalette(full->id())));
    }
    settle();
    QVERIFY(bt->page(u, 8));
    const quint32 ninth = bt->stripLayer(u, 0);
    QVERIFY(ninth != layer && ninth != ShowTree::invalidId());
    for (int i = 0; i < 2; ++i)
    {
        QVERIFY(xt.unplug());
        QTRY_VERIFY(away());
        QVERIFY(xt.replug());
        QTRY_VERIFY(!away());
        settle();
        QCOMPARE(bt->mode(u), BoardTransport::ShowTree);
        QCOMPARE(bt->stripLayer(u, 0), ninth);
    }

    // Speed too; and a board in Cues comes back in Cues.
    QVERIFY(bt->setMode(u, BoardTransport::Speed));
    QVERIFY(xt.unplug());
    QTRY_VERIFY(away());
    QVERIFY(xt.replug());
    QTRY_VERIFY(!away());
    settle();
    QCOMPARE(bt->mode(u), BoardTransport::Speed);
    // The Timeline while it is still open; closed meanwhile, Cues.
    FakeTimeline tl;
    tl.show = FakeTimeline::make(m_doc, 2);
    bt->setTimeline(tl.handler());
    const auto close = qScopeGuard([bt]() { bt->clearTimeline(); });
    for (const bool open : { true, false })
    {
        QVERIFY(bt->setMode(u, BoardTransport::Timeline));
        QVERIFY(xt.unplug());
        QTRY_VERIFY(away());
        if (!open)
            bt->clearTimeline();
        QVERIFY(xt.replug());
        QTRY_VERIFY(!away());
        settle();
        QCOMPARE(bt->mode(u), open ? BoardTransport::Timeline : BoardTransport::Cues);
    }
    // Taken off its universe by a person and put back: Cues, as a board newly patched.
    QVERIFY(bt->setMode(u, BoardTransport::ShowTree));
    QVERIFY(iom->setInputPatch(u, KInputNone, QString(), QLCIOPlugin::invalidLine()));
    settle();
    QVERIFY(away());
    QVERIFY(iom->setInputPatch(u, m_stub->name(), kXTouchPort, 0, QStringLiteral("Behringer X-Touch")));
    settle();
    QCOMPARE(bt->mode(u), BoardTransport::Cues);
    QVERIFY(bt->setMode(u, BoardTransport::Cues));
    QVERIFY(xt.unplug());
    QTRY_VERIFY(away());
    QVERIFY(xt.replug());
    QTRY_VERIFY(!away());
    settle();
    QCOMPARE(bt->mode(u), BoardTransport::Cues);

    // A new show opened while it was away: Cues, as every board starts.
    QVERIFY(bt->setMode(u, BoardTransport::ShowTree));
    QVERIFY(xt.unplug());
    QTRY_VERIFY(away());
    bt->reset();
    QVERIFY(xt.replug());
    QTRY_VERIFY(!away());
    settle();
    QCOMPARE(bt->mode(u), BoardTransport::Cues);
}

/* Bench X28 (build 6334): the X-Touch's USB cable pulled and put back did
   not bring the board back until it was power-cycled. Back by itself: the
   same universe patched again, no set-up step, its lights, scribble strips
   and motors sent again (the board lost them with its power), and the
   board's keys work. Played with the show's own two universes (the board's
   INT port and its EXT port, both with the profile, as his show has them). */
void SurfaceSim_Test::theXTouchComesBackByItselfAfterAReplug()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    InputOutputMap *iom = m_doc->inputOutputMap();
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName(QStringLiteral("Front"));
    QVERIFY(m_doc->addFixtureGroup(g));
    QVERIFY(bt->assignStripGroup(u, 0, g->id()));
    bt->resend(u);
    const quint32 midiKey = 128 + kXtMidi;
    QCOMPARE(xt.lamp(midiKey), 1);
    QVERIFY(iom->inputPatch(u) != nullptr && iom->inputPatch(u)->plugin() != nullptr);
    const QString chip = bt->chipText(u);

    QVERIFY(xt.unplug());
    QTRY_VERIFY(iom->inputPatch(u) == nullptr || iom->inputPatch(u)->plugin() == nullptr);
    // The board's lights went with its power: nothing it was told is left.
    xt.forgetLamps();
    QVERIFY(xt.replug());
    // Back by itself, on the same universe, with no set-up step.
    QTRY_VERIFY(iom->inputPatch(u) != nullptr && iom->inputPatch(u)->plugin() != nullptr);
    QCOMPARE(bt->chipText(u), chip);
    QVERIFY(bt->isBoard(u));
    // Every light and display sent again: the mode key, the assignment display, strip 1's scribble.
    QTRY_COMPARE(xt.lamp(midiKey), 1);
    QTRY_COMPARE(xt.lamp(75u), int(BoardTransport::mcuSegment(QLatin1Char('C'))));
    /* A real board's port is up before its firmware listens: nothing is sent
       in that first moment (it waits for the board to ask, or 1.5 s), so it
       is sent once, not again (aReturningXTouchWaitsToBeAskedThenIsSentPaced). */
    settle(300);
    xt.forgetLamps();
    settle(2000);
    QCOMPARE(xt.lamp(midiKey), -1);
    // And it is heard: the INPUTS key... a key press reaches the board's transport again.
    m_doc->setMode(Doc::Design);
    QVERIFY(xt.noteOn(1, 24, 127));      // SEL 1 held: the strip's group selected
    QVERIFY(xt.noteOn(1, 24, 0));
    QVERIFY(m_doc->programmer()->programmerSelection().size() >= 0);
    QVERIFY(xt.noteOn(1, 8, 127));      // SOLO 1 (the flash since bench XT6)
    QVERIFY2(m_doc->controlMap()->isFlashing(g->id()), "the board is not heard after the replug");
    QVERIFY(xt.noteOn(1, 8, 0));
}

/* Bench X24 / X26 (build 6334), his decision: in Operate, with the Timeline
   running, STOP alone pauses it (the look holds); PLAY alone resumes a paused
   one; starting a stopped one takes SHIFT + PLAY; SHIFT + STOP is the
   emergency stop. */
void SurfaceSim_Test::theXTouchsStopPausesAndPlayResumesInOperate()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    QSignalSpy said(bt, &BoardTransport::said);
    FakeTimeline tl;
    tl.show = FakeTimeline::make(m_doc, 2);
    bt->setTimeline(tl.handler());
    const auto letGo = qScopeGuard([bt]() { bt->clearTimeline(); });
    QVERIFY(xtKey(xt, kXtInputs));
    QCOMPARE(bt->mode(u), BoardTransport::Timeline);
    m_doc->setMode(Doc::Operate);
    const QByteArray shiftPlay = QByteArray::fromHex("90467f905e7f905e00904600");
    // Stopped: PLAY alone starts nothing, and says what does.
    QVERIFY(xtKey(xt, kXtPlay));
    settle();
    QCOMPARE(tl.plays, 0);
    QVERIFY2(lastSaid(said).contains(QStringLiteral("hold SHIFT and press PLAY")), qPrintable(lastSaid(said)));
    // SHIFT + PLAY starts it.
    QVERIFY(xt.raw(shiftPlay));
    settle();
    QCOMPARE(tl.plays, 1);
    QVERIFY(tl.playing);
    // Running: PLAY alone is refused (STOP pauses it); STOP alone pauses at once.
    QVERIFY(xtKey(xt, kXtPlay));
    settle();
    QCOMPARE(tl.plays, 1);
    QVERIFY(xtKey(xt, kXtStop));
    settle();
    QCOMPARE(tl.pauses, 1);
    QCOMPARE(tl.plays, 1);
    QCOMPARE(tl.stops, 0);
    QVERIFY(tl.paused && !tl.playing);
    QVERIFY2(lastSaid(said).contains(QStringLiteral("paused")), qPrintable(lastSaid(said)));
    QVERIFY(!m_doc->outputRuleKeeper()->emergencyStopped());
    // Paused: STOP again does nothing more; PLAY alone resumes.
    QVERIFY(xtKey(xt, kXtStop));
    settle();
    QCOMPARE(tl.pauses, 1);
    QCOMPARE(tl.stops, 0);
    QVERIFY(xtKey(xt, kXtPlay));
    settle();
    QCOMPARE(tl.plays, 2);
    QVERIFY(tl.playing && !tl.paused);
    // SHIFT + STOP: the emergency stop.
    QVERIFY(xt.raw(QByteArray::fromHex("90467f905d7f905d00904600")));
    settle();
    QVERIFY(m_doc->outputRuleKeeper()->emergencyStopped());
    m_doc->outputRuleKeeper()->noteGo();
    // Design: STOP stops (never a pause).
    m_doc->setMode(Doc::Design);
    tl.playing = true;
    QVERIFY(xtKey(xt, kXtStop));
    settle();
    QCOMPARE(tl.stops, 1);
}

/* Review 060a (2): STOP in Operate says what happened, not what was asked.
   Under live timecode it refuses plainly (the code is the transport); on a
   show whose play/pause only makes it roll (left running from Design) it
   pauses through the pause hook, never playPause; a pause that does not
   take is never called "paused". */
void SurfaceSim_Test::theBoardsStopNeverSaysPausedWhileTheShowRunsOn()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    QSignalSpy said(bt, &BoardTransport::said);
    FakeTimeline tl;
    tl.show = FakeTimeline::make(m_doc, 2);
    tl.playPauseOnlyRolls = true;
    bt->setTimeline(tl.handler());
    const auto letGo = qScopeGuard([this, bt]() { bt->clearTimeline(); m_doc->setMode(Doc::Design); });
    QVERIFY(xtKey(xt, kXtInputs));
    QCOMPARE(bt->mode(u), BoardTransport::Timeline);
    m_doc->setMode(Doc::Operate);
    tl.playing = true;

    // Following live timecode: refused, said; it runs on.
    tl.timecode = true;
    QVERIFY(xtKey(xt, kXtStop));
    settle();
    QVERIFY(tl.playing);
    QCOMPARE(tl.pauses, 0);
    QCOMPARE(tl.stops, 0);
    QVERIFY2(!lastSaid(said).contains(QStringLiteral("Timeline paused")), qPrintable(lastSaid(said)));
    QVERIFY2(lastSaid(said).contains(QStringLiteral("follows timecode")), qPrintable(lastSaid(said)));

    // Left running from Design (play/pause only rolls it): STOP pauses it.
    tl.timecode = false;
    QVERIFY(xtKey(xt, kXtStop));
    settle();
    QCOMPARE(tl.pauses, 1);
    QVERIFY(tl.paused && !tl.playing);
    QVERIFY2(lastSaid(said).contains(QStringLiteral("Timeline paused")), qPrintable(lastSaid(said)));

    // A pause that does not take: never "paused".
    BoardTransport::TimelineHandler h = tl.handler();
    h.pause = []() {};
    bt->setTimeline(h);
    QVERIFY(bt->setMode(u, BoardTransport::Timeline));
    tl.playing = true;
    tl.paused = false;
    QVERIFY(xtKey(xt, kXtStop));
    settle();
    QVERIFY(tl.playing);
    QVERIFY2(lastSaid(said).contains(QStringLiteral("did not pause")), qPrintable(lastSaid(said)));
}

/* Review 060a (3): STOP during the count-in in Operate cancels it (the show
   never starts), as it did before STOP paused. */
void SurfaceSim_Test::theBoardsStopCancelsACountInInOperate()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    QSignalSpy said(bt, &BoardTransport::said);
    FakeTimeline tl;
    tl.show = FakeTimeline::make(m_doc, 2);
    bt->setTimeline(tl.handler());
    const auto letGo = qScopeGuard([this, bt]() { bt->clearTimeline(); m_doc->setMode(Doc::Design); });
    QVERIFY(xtKey(xt, kXtInputs));
    m_doc->setMode(Doc::Operate);
    tl.countIn = true;              // SHIFT + PLAY counted in; not playing yet
    QVERIFY(xtKey(xt, kXtStop));
    settle();
    QCOMPARE(tl.stops, 1);
    QVERIFY(!tl.countIn);
    QVERIFY(!tl.playing);
    QVERIFY2(lastSaid(said).contains(QStringLiteral("count-in cancelled")), qPrintable(lastSaid(said)));
    QVERIFY(!m_doc->outputRuleKeeper()->emergencyStopped());
}

/* Bench X6: only a strip a group is bound to follows that group's master;
   the others stay at the bottom, whatever the show's other masters do. */
void SurfaceSim_Test::onlyAStripBoundToAGroupFollowsItsMaster()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    FixtureGroup *bound = new FixtureGroup(m_doc);
    bound->setName(QStringLiteral("Bound"));
    QVERIFY(m_doc->addFixtureGroup(bound));
    FixtureGroup *loose = new FixtureGroup(m_doc);
    loose->setName(QStringLiteral("Loose"));
    QVERIFY(m_doc->addFixtureGroup(loose));
    loose->setMasterLevel(255);
    loose->setMaster(true);     // a master on the Run tab, but on no strip
    QVERIFY(bt->assignStripGroup(u, 1, bound->id()));   // strip 2
    xt.takeOutput();
    bound->setMasterLevel(128);
    settle();
    const SurfaceLayout xl = SurfaceLayout::forProfile(QStringLiteral("Behringer X-Touch"));
    const QList<quint32> faders = xl.strips().faders;
    QList<int> two = sentTo(xt, faders.at(1));
    QVERIFY2(!two.isEmpty() && two.last() == 128, "fader 2's motor did not follow its group");
    loose->setMasterLevel(64);
    settle();
    // Every other strip: nothing but the bottom was ever sent.
    for (int i = 0; i < faders.size(); ++i)
    {
        if (i == 1)
            continue;
        for (const int v : sentTo(xt, faders.at(i)))
            QVERIFY2(v == 0, qPrintable(QStringLiteral("strip %1 was driven to %2").arg(i + 1).arg(v)));
    }
}

/* Bench X28, his show's way: both of the board's USB ports (macOS lists
   "X-Touch INT" and "X-Touch EXT") are universes of the show, each with the
   X-Touch profile. The cable pulled takes both away, put back they return in
   either order; the board is on its own universe again, heard, its lights
   sent again, with no set-up step. */
void SurfaceSim_Test::theXTouchsTwoPortsComeBackInAnyOrder_data()
{
    QTest::addColumn<bool>("extFirst");
    QTest::addColumn<bool>("oneAtATime");
    QTest::newRow("INT then EXT, together") << false << false;
    QTest::newRow("EXT then INT, together") << true << false;
    QTest::newRow("INT then EXT, one at a time") << false << true;
    QTest::newRow("EXT then INT, one at a time") << true << true;
}

void SurfaceSim_Test::theXTouchsTwoPortsComeBackInAnyOrder()
{
    QFETCH(bool, extFirst);
    QFETCH(bool, oneAtATime);
    loadAllProfiles(m_doc);
    runList(m_doc);
    m_doc->controlMap()->setDumpWindowMs(0);
    const QString intPort = QStringLiteral("X-Touch INT"), extPort = QStringLiteral("X-Touch EXT");
    const quint32 uInt = 3, uExt = 6;
    SimMidiDevice xt(m_doc, m_stub, intPort, uInt, QStringLiteral("Behringer X-Touch"));
    SimMidiDevice ext(m_doc, m_stub, extPort, uExt, QStringLiteral("Behringer X-Touch"));
    QVERIFY2(xt.plug(), qPrintable(xt.lastError()));
    QVERIFY2(ext.plug(), qPrintable(ext.lastError()));
    BoardTransport *bt = m_doc->controlMap()->transport();
    InputOutputMap *iom = m_doc->inputOutputMap();
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName(QStringLiteral("Front"));
    QVERIFY(m_doc->addFixtureGroup(g));
    QVERIFY(bt->assignStripGroup(uInt, 0, g->id()));
    bt->resend(uInt);
    const quint32 midiKey = 128 + kXtMidi;
    QCOMPARE(xt.lamp(midiKey), 1);

    // The cable: both ports go.
    if (oneAtATime)
    {
        QVERIFY(xt.unplug());
        QVERIFY(ext.unplug());
    }
    else
    {
        m_stub->m_lineNames.clear();
        m_stub->m_lineNames << QStringLiteral("(no device)");
        emit m_stub->configurationChanged();
        settle();
    }
    QTRY_VERIFY(iom->inputPatch(uInt) == nullptr || iom->inputPatch(uInt)->plugin() == nullptr);
    xt.forgetLamps();
    // Put back: both ports, in the order this row says.
    SimMidiDevice &first = extFirst ? ext : xt;
    SimMidiDevice &second = extFirst ? xt : ext;
    if (oneAtATime)
    {
        QVERIFY(first.replug());
        QVERIFY(second.replug());
    }
    else
    {
        m_stub->m_lineNames.removeAll(QStringLiteral("(no device)"));
        m_stub->m_lineNames << (extFirst ? extPort : intPort) << (extFirst ? intPort : extPort);
        emit m_stub->configurationChanged();
        settle();
    }
    QTRY_VERIFY(iom->inputPatch(uInt) != nullptr && iom->inputPatch(uInt)->plugin() != nullptr);
    QTRY_VERIFY(iom->inputPatch(uExt) != nullptr && iom->inputPatch(uExt)->plugin() != nullptr);
    QCOMPARE(int(iom->inputPatch(uInt)->inputName() == intPort), 1);
    QCOMPARE(int(iom->inputPatch(uExt)->inputName() == extPort), 1);
    QCOMPARE(iom->universesCount(), quint32(7));            // no extra universe made by the replug
    QTRY_COMPARE(xt.lamp(midiKey), 1);
    // Heard: SOLO 1 flashes the strip's group.
    QVERIFY(xt.noteOn(1, 8, 127));
    QVERIFY2(m_doc->controlMap()->isFlashing(g->id()), "the board is not heard after the replug");
    QVERIFY(xt.noteOn(1, 8, 0));
}

/* An older show (his, built before the X-Touch's EXT port was known as its
   MIDI DIN jacks) set EXT up as a board of its own: INT on universe 4, EXT
   on universe 7, the V-Pots' Encoder bank on EXT's universe (so they were
   dead). On load: the Encoder bank and EXT's jobs go to INT's universe
   (a job whose control INT already uses stays, not lost), EXT keeps its
   patch but is no longer a board, and it is said once. */
void SurfaceSim_Test::anOlderShowsXTouchExtBoardIsMovedToInt()
{
    loadAllProfiles(m_doc);
    const QString profile = QStringLiteral("Behringer X-Touch");
    const quint32 uInt = 3, uExt = 6;
    SimMidiDevice xt(m_doc, m_stub, QStringLiteral("X-Touch INT"), uInt, profile);
    SimMidiDevice ext(m_doc, m_stub, QStringLiteral("X-Touch EXT"), uExt, profile);
    QVERIFY2(xt.plug(), qPrintable(xt.lastError()));
    QVERIFY2(ext.plug(), qPrintable(ext.lastError()));
    InputOutputMap *iom = m_doc->inputOutputMap();
    QCOMPARE(iom->inputPatch(uExt)->profileName(), profile);
    QList<FixtureGroup *> groups;
    for (const char *name : { "Wash", "Spots", "Back" })
    {
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(QString::fromLatin1(name));
        QVERIFY(m_doc->addFixtureGroup(g));
        groups << g;
    }
    ControlMap *cm = m_doc->controlMap();
    EncoderBank::Device d;
    QVERIFY(EncoderBank::preset(QStringLiteral("xtouch"), &d));
    d.universe = uExt;
    cm->encoderBank()->setDevice(d, QStringLiteral("xtouch"));
    const ControlMap::Target wash = ControlMap::job(ControlMap::GroupLevelTarget, groups.at(0)->id());
    const ControlMap::Target spots = ControlMap::job(ControlMap::GroupLevelTarget, groups.at(1)->id());
    const ControlMap::Target back = ControlMap::job(ControlMap::GroupLevelTarget, groups.at(2)->id());
    cm->setBinding(ControlMap::Binding(uInt, 513, back));           // INT's fader 1
    cm->setBinding(ControlMap::Binding(uExt, 513, wash));           // EXT's fader 1: INT's is taken
    cm->setBinding(ControlMap::Binding(uExt, 4609, spots));         // EXT's fader 2: free on INT
    SurfaceAutoPatch *ap = m_doc->surfaceSetup()->autoPatch();
    QSignalSpy moved(ap, &SurfaceAutoPatch::otherPortMoved);

    emit m_doc->loaded();
    settle();

    QCOMPARE(moved.count(), 1);
    const QString line = moved.first().first().toString();
    QVERIFY2(line.contains(QStringLiteral("X-Touch EXT on universe 7")) && line.contains(QStringLiteral("universe 4"))
                 && line.contains(QStringLiteral("Encoder bank")), qPrintable(line));
    // The V-Pots on the board's own port; the free job moved, the taken one kept.
    QCOMPARE(cm->encoderBank()->device().universe, uInt);
    QCOMPARE(cm->encoderBank()->presetKey(), QStringLiteral("xtouch"));
    QVERIFY(cm->bindingOn(uInt, 4609) != nullptr);
    QCOMPARE(cm->bindingOn(uInt, 4609)->target, spots);
    QVERIFY(cm->bindingOn(uExt, 4609) == nullptr);
    QCOMPARE(cm->bindingOn(uInt, 513)->target, back);
    QVERIFY2(cm->bindingOn(uExt, 513) != nullptr && cm->bindingOn(uExt, 513)->target == wash,
             "a job INT could not take was lost");
    // EXT keeps its patch (the DIN jacks) and its feedback line, but is no board.
    QCOMPARE(iom->inputPatch(uExt)->inputName(), QStringLiteral("X-Touch EXT"));
    QVERIFY2(iom->inputPatch(uExt)->profile() == nullptr, qPrintable(iom->inputPatch(uExt)->profileName()));
    QVERIFY(iom->feedbackPatch(uExt) != nullptr && iom->feedbackPatch(uExt)->isPatched());
    QVERIFY(cm->transport()->chipText(uExt).isEmpty());
    QCOMPARE(iom->inputPatch(uInt)->profileName(), profile);
    QVERIFY(m_doc->surfaceSetup()->boardLog()->text(uInt).contains(QStringLiteral("MIDI DIN port")));
    // Said once: loaded again, nothing more to move.
    emit m_doc->loaded();
    settle();
    QCOMPARE(moved.count(), 1);
}

void SurfaceSim_Test::theXTouchsExtStaysNoBoardAfterAReplug()
{
    loadAllProfiles(m_doc);
    const QString profile = QStringLiteral("Behringer X-Touch");
    const QString intPort = QStringLiteral("X-Touch INT"), extPort = QStringLiteral("X-Touch EXT");
    // dink's settings: both ports once said to be an X-Touch.
    InputOutputMap::setConfirmedProfile(intPort, profile);
    InputOutputMap::setConfirmedProfile(extPort, profile);
    const auto forget = qScopeGuard([intPort, extPort]() {
        InputOutputMap::setConfirmedProfile(intPort, QString());
        InputOutputMap::setConfirmedProfile(extPort, QString());
    });
    InputOutputMap *iom = m_doc->inputOutputMap();
    QCOMPARE(iom->profileForDevice(intPort), profile);
    QCOMPARE(iom->profileForDevice(extPort), QString());
    QCOMPARE(iom->profileOfOtherPort(extPort), profile);

    const quint32 uInt = 3, uExt = 6;
    SimMidiDevice xt(m_doc, m_stub, intPort, uInt, profile);
    SimMidiDevice ext(m_doc, m_stub, extPort, uExt, profile);
    QVERIFY2(xt.plug(), qPrintable(xt.lastError()));
    QVERIFY2(ext.plug(), qPrintable(ext.lastError()));
    emit m_doc->loaded();
    settle();
    QVERIFY(iom->inputPatch(uExt)->profile() == nullptr);

    // The cable out and back: both ports go, both come back.
    QVERIFY(xt.unplug());
    QVERIFY(ext.unplug());
    QTRY_VERIFY(iom->inputPatch(uExt) == nullptr || iom->inputPatch(uExt)->plugin() == nullptr);
    QVERIFY(xt.replug());
    QVERIFY(ext.replug());
    settle();
    QTRY_VERIFY(iom->inputPatch(uInt) != nullptr && iom->inputPatch(uInt)->plugin() != nullptr);
    QTRY_VERIFY(iom->inputPatch(uExt) != nullptr && iom->inputPatch(uExt)->plugin() != nullptr);

    // EXT keeps its patch, and is no board: one board, on INT's universe.
    QCOMPARE(iom->inputPatch(uExt)->inputName(), extPort);
    QVERIFY2(iom->inputPatch(uExt)->profile() == nullptr, qPrintable(iom->inputPatch(uExt)->profileName()));
    QCOMPARE(iom->inputPatch(uInt)->profileName(), profile);
    int boards = 0;
    for (quint32 u = 0; u < iom->universesCount(); ++u)
        if (InputPatch *ip = iom->inputPatch(u); ip != nullptr && ip->profileName() == profile)
            ++boards;
    QCOMPARE(boards, 1);
    // No replug watch for EXT; INT's is there.
    SurfaceBoardLog *log = m_doc->surfaceSetup()->boardLog();
    const QString extLog = log->text(uExt);
    for (const char *never : { "Found again", "Listening for 10 s", "Gone (unplugged" })
        QVERIFY2(!extLog.contains(QString::fromLatin1(never)), qPrintable(extLog));
    QVERIFY2(log->text(uInt).contains(QStringLiteral("Found again: X-Touch INT")), qPrintable(log->text(uInt)));
}

/* XT-27 (dink, 2026-12-17): after a cable replug the X-Touch's own USB hub
   never comes back (macOS sees nothing) until the board is switched off and
   on. Still gone after a while, the Board Log says so, in the board's own
   file (its "Gone" line too: it went to "universe-4" when the patch was
   already empty). */
void SurfaceSim_Test::anXTouchStillGoneIsToldToBePowerCycled()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    InputOutputMap *iom = m_doc->inputOutputMap();
    SurfaceBoardLog *log = m_doc->surfaceSetup()->boardLog();
    log->setStillGoneMs(300);

    QVERIFY(xt.unplug());
    QTRY_VERIFY(iom->inputPatch(u) == nullptr || iom->inputPatch(u)->plugin() == nullptr);
    QTRY_VERIFY2(log->text(u).contains(QStringLiteral("Gone (unplugged or asleep)")), qPrintable(log->text(u)));
    // The board's own file, though its patch is offline now.
    QCOMPARE(log->boardName(u), QStringLiteral("Behringer X-Touch"));
    QTRY_VERIFY2(log->text(u).contains(QStringLiteral("Still gone after")), qPrintable(log->text(u)));
    QVERIFY2(log->text(u).contains(QStringLiteral("Switch the board off and on")), qPrintable(log->text(u)));
    QCOMPARE(log->text(u).count(QStringLiteral("Still gone after")), 1);
}

/* Back before the wait is over: nothing about a power cycle. */
void SurfaceSim_Test::anXTouchBackInTimeIsNotToldToBePowerCycled()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    InputOutputMap *iom = m_doc->inputOutputMap();
    SurfaceBoardLog *log = m_doc->surfaceSetup()->boardLog();
    log->setStillGoneMs(1500);

    QVERIFY(xt.unplug());
    QTRY_VERIFY(iom->inputPatch(u) == nullptr || iom->inputPatch(u)->plugin() == nullptr);
    QVERIFY(xt.replug());
    QTRY_VERIFY(iom->inputPatch(u) != nullptr && iom->inputPatch(u)->plugin() != nullptr);
    QTRY_VERIFY2(log->text(u).contains(QStringLiteral("Found again")), qPrintable(log->text(u)));
    settle(2000);
    QVERIFY2(!log->text(u).contains(QStringLiteral("Still gone")), qPrintable(log->text(u)));
}

namespace
{
/* Every message to the board with the millisecond it went (sendFeedBack()
   and SysEx alike), from the moment it is made. */
struct BoardWire
{
    QElapsedTimer clock;
    QList<qint64> at;
    int sysEx = 0;
    int controls = 0;
    QList<QByteArray> sysExSent;
    QMetaObject::Connection fb;

    BoardWire(Doc *doc, IOPluginStub *stub)
    {
        clock.start();
        stub->m_onShowControl = [this](quint32, const QByteArray &m) {
            at << clock.elapsed();
            ++sysEx;
            sysExSent << m;
            return true;
        };
        fb = QObject::connect(doc->inputOutputMap(), &InputOutputMap::feedbackSent, doc->inputOutputMap(),
                              [this](quint32, quint32, uchar, const QVariant &) {
            at << clock.elapsed();
            ++controls;
        });
    }
    ~BoardWire() { QObject::disconnect(fb); }
    int total() const { return int(at.size()); }
    void reset() { at.clear(); sysEx = 0; controls = 0; sysExSent.clear(); }
    int mostInOneMs() const
    {
        QHash<qint64, int> per;
        int most = 0;
        for (qint64 t : at)
            most = qMax(most, ++per[t]);
        return most;
    }
};

void pullXTouch(IOPluginStub *stub)
{
    stub->m_lineNames = QStringList() << QStringLiteral("(no device)");
    emit stub->configurationChanged();
    settle();
}

void putXTouchBack(IOPluginStub *stub)
{
    stub->m_lineNames = QStringList() << kXTouchPort;
    emit stub->configurationChanged();
    settle();
}
}

void SurfaceSim_Test::theXTouchIsNotWrittenToAsItsPortGoes()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    const auto back = qScopeGuard([this]() { m_stub->m_onShowControl = nullptr; m_stub->m_hasFeedback = false; });
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->feedbackPatch(u) != nullptr && iom->feedbackPatch(u)->isPatched());
    // Lit as the show has it: a desk key held lit, its strips named.
    settle(50);
    BoardWire wire(m_doc, m_stub);
    pullXTouch(m_stub);
    settle(100);
    QTRY_VERIFY(iom->inputPatch(u) == nullptr || iom->inputPatch(u)->plugin() == nullptr);
    QVERIFY2(wire.total() == 0, qPrintable(QStringLiteral("%1 message(s) written to the port as it went (%2 SysEx)")
                                               .arg(wire.total()).arg(wire.sysEx)));
}

void SurfaceSim_Test::aReturningXTouchWaitsToBeAskedThenIsSentPaced()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    const auto back = qScopeGuard([this]() { m_stub->m_onShowControl = nullptr; m_stub->m_hasFeedback = false; });
    InputOutputMap *iom = m_doc->inputOutputMap();
    pullXTouch(m_stub);
    QTRY_VERIFY(iom->inputPatch(u) == nullptr || iom->inputPatch(u)->plugin() == nullptr);
    BoardWire wire(m_doc, m_stub);
    putXTouchBack(m_stub);
    QTRY_VERIFY(iom->inputPatch(u) != nullptr && iom->inputPatch(u)->plugin() != nullptr);
    QVERIFY(iom->feedbackPatch(u) != nullptr && iom->feedbackPatch(u)->isPatched());
    // Not spoken to first: nothing while the board has not asked (well inside the quiet moment).
    settle(300);
    QVERIFY2(wire.total() == 0, qPrintable(QStringLiteral("%1 message(s) before the board spoke (%2 SysEx)")
                                               .arg(wire.total()).arg(wire.sysEx)));
    // It asks: answered at once, and only that, in this turn.
    const QByteArray serial = QByteArray::fromHex("01020304050607");
    emit iom->inputSysExReceived(u, QByteArray::fromHex("F00000661401") + serial + QByteArray::fromHex("43384241F7"));
    QCOMPARE(wire.total(), 1);
    QVERIFY(wire.sysExSent.first().startsWith(QByteArray::fromHex("F00000661402")));
    // Then its refresh, paced: never more than a tick's worth in one millisecond.
    wire.reset();
    QTRY_VERIFY_WITH_TIMEOUT(wire.controls > 16, 5000);
    settle(500);
    QVERIFY2(wire.mostInOneMs() <= 16, qPrintable(QStringLiteral("%1 messages in one millisecond (of %2)")
                                                     .arg(wire.mostInOneMs()).arg(wire.total())));
}

void SurfaceSim_Test::aReturningXTouchThatNeverAsksIsSentAfterAQuietMoment()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    const auto back = qScopeGuard([this]() { m_stub->m_onShowControl = nullptr; m_stub->m_hasFeedback = false; });
    InputOutputMap *iom = m_doc->inputOutputMap();
    pullXTouch(m_stub);
    QTRY_VERIFY(iom->inputPatch(u) == nullptr || iom->inputPatch(u)->plugin() == nullptr);
    BoardWire wire(m_doc, m_stub);
    putXTouchBack(m_stub);
    QTRY_VERIFY(iom->inputPatch(u) != nullptr && iom->inputPatch(u)->plugin() != nullptr);
    settle(300);
    QCOMPARE(wire.total(), 0);
    // Never asked: after the quiet moment, asked and lit, paced.
    QTRY_VERIFY_WITH_TIMEOUT(wire.controls > 16, 5000);
    QVERIFY2(wire.at.first() >= 1000, qPrintable(QString::number(wire.at.first())));
    // Asked whether it is there, in its turn (paced: it may come after the first lights).
    QTRY_VERIFY(wire.sysExSent.contains(QByteArray::fromHex("F00000661400F7")));
    settle(500);
    QVERIFY2(wire.mostInOneMs() <= 16, qPrintable(QString::number(wire.mostInOneMs())));
}

void SurfaceSim_Test::theXTouchsShiftStopIsTheStopInEveryMode_data()
{
    QTest::addColumn<bool>("timeline");
    QTest::newRow("Cues") << false;
    QTest::newRow("Timeline") << true;
}

void SurfaceSim_Test::theXTouchsShiftStopIsTheStopInEveryMode()
{
    QFETCH(bool, timeline);
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    FakeTimeline tl;
    tl.show = FakeTimeline::make(m_doc, 2);
    bt->setTimeline(tl.handler());
    const auto letGo = qScopeGuard([bt]() { bt->clearTimeline(); });
    QVERIFY(xtKey(xt, timeline ? kXtInputs : kXtMidi));
    QCOMPARE(bt->mode(u), timeline ? BoardTransport::Timeline : BoardTransport::Cues);
    // A lone STOP, in Design and in Operate, the Timeline running or not: never the emergency stop.
    for (const Doc::Mode m : { Doc::Design, Doc::Operate })
        for (const bool running : { false, true })
        {
            m_doc->setMode(m);
            tl.playing = running;
            QVERIFY(xtKey(xt, kXtStop));
            settle();
            QVERIFY2(!m_doc->outputRuleKeeper()->emergencyStopped(), "a lone STOP was the emergency stop");
        }
    settle(50);
    /* In Design, the Timeline running, keys held: in Cues a SOLO flashing
       its strip's group and another strip's group half picked (SEL held,
       V-Pot turned). SHIFT + STOP stops; the flash goes and its lamp too. */
    m_doc->setMode(Doc::Design);
    tl.playing = true;
    ControlMap *cm = m_doc->controlMap();
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName(QStringLiteral("Front"));
    QVERIFY(m_doc->addFixtureGroup(g));
    const quint32 gid = g->id();
    const int solo1 = 8, sel2 = 25, vpot2 = 17;
    if (!timeline)
    {
        QVERIFY(bt->assignStripGroup(u, 0, gid));
        QVERIFY(xt.noteOn(1, solo1, 127));
        QVERIFY(cm->isFlashing(gid));
        QCOMPARE(xt.lamp(quint32(128 + solo1)), 1)   /* held: engaged */;
        QVERIFY(xt.noteOn(1, sel2, 127));
        QVERIFY(xt.cc(1, vpot2, 1));
        QCOMPARE(bt->assigningStrip(u), 1);
    }
    QVERIFY(xt.raw(QByteArray::fromHex("90467f905d7f905d00904600")));
    settle();
    QVERIFY2(m_doc->outputRuleKeeper()->emergencyStopped(), "SHIFT + STOP in Design was not the emergency stop");
    if (!timeline)
    {
        QVERIFY2(!cm->isFlashing(gid), "the flash outlived the emergency stop");
        QTRY_COMPARE(xt.lamp(quint32(128 + solo1)), 127);   // the lamp follows the map, not the key: live again
        QVERIFY(xt.noteOn(1, solo1, 0));
        QVERIFY(xt.noteOn(1, sel2, 0));
        QVERIFY(!cm->isFlashing(gid));
        QCOMPARE(bt->stripGroup(u, 1), FixtureGroup::invalidId());   // the pick was never pushed
    }
    m_doc->outputRuleKeeper()->noteGo();
    QVERIFY(!m_doc->outputRuleKeeper()->emergencyStopped());
    // The Timeline's hold (Operate, running) let go of before anything happens.
    m_doc->setMode(Doc::Operate);
    tl.playing = true;
    // SHIFT + STOP: the emergency stop, in this mode too.
    QVERIFY(xt.raw(QByteArray::fromHex("90467f905d7f905d00904600")));
    settle();
    QVERIFY(m_doc->outputRuleKeeper()->emergencyStopped());
    QCOMPARE(bt->mode(u), timeline ? BoardTransport::Timeline : BoardTransport::Cues);
    m_doc->setMode(Doc::Design);
}

/* Review of feat/060-xtouch-modes, finding 2 and 8: the board unplugged
   with the flash key held (SOLO since bench XT6) left the group flashed at
   full (the release never comes);
   a half-made pick stayed on the scribble strip across a mode change. */
void SurfaceSim_Test::unpluggingTheXTouchLetsGoOfWhatItHeld()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ControlMap *cm = m_doc->controlMap();
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName(QStringLiteral("Front"));
    QVERIFY(m_doc->addFixtureGroup(g));
    const quint32 gid = g->id();
    const int solo1 = 8, sel2 = 25, vpot2 = 17;
    QVERIFY(bt->assignStripGroup(u, 0, gid));

    // A pick half made, then the app to Operate: dropped.
    QVERIFY(xt.noteOn(1, sel2, 127));
    QVERIFY(xt.cc(1, vpot2, 1));
    QCOMPARE(bt->assigningStrip(u), 1);
    m_doc->setMode(Doc::Operate);
    QCOMPARE(bt->assigningStrip(u), -1);
    QVERIFY(xt.noteOn(1, sel2, 0));
    m_doc->setMode(Doc::Design);

    // SOLO and SEL held, a pick under way, and the cable goes.
    QVERIFY(xt.noteOn(1, solo1, 127));
    QVERIFY(cm->isFlashing(gid));
    QVERIFY(xt.noteOn(1, sel2, 127));
    QVERIFY(xt.cc(1, vpot2, 1));
    QCOMPARE(bt->assigningStrip(u), 1);
    QVERIFY(xt.unplug());
    settle();
    QVERIFY2(!cm->isFlashing(gid), "the group stayed flashed at full with its board unplugged");
    QCOMPARE(bt->assigningStrip(u), -1);
    QCOMPARE(bt->stripGroup(u, 1), FixtureGroup::invalidId());
}

/* An older show: its P1-M's strips were given its groups by the board
   (BoardJob records, a bank of 1). Loaded now, the groups stay on their
   strips as the show's own jobs: not the board's to page or Undo. */
void SurfaceSim_Test::anOldShowsStripGroupsStayAsItsOwnJobs()
{
    const quint32 u = plugP1m(m_doc, m_stub, 10);
    QVERIFY(u != UINT_MAX);
    ControlMap *cm = m_doc->controlMap();
    const QList<quint32> groups = sortedGroups(m_doc);
    // As a build before 0.6.0 left it: group 2 on fader 1, placed by the board, bank 1.
    const ControlMap::Target level = ControlMap::job(ControlMap::GroupLevelTarget, groups.at(1));
    cm->setBinding(ControlMap::Binding(u, kP1mFader1, level));
    cm->notePlaced(u, kP1mFader1, level);
    cm->notePlaced(u, (1u << 12) | 513u, ControlMap::Target());     // a strip held empty
    cm->setBoardBank(u, 1);
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&buf);
    QVERIFY(cm->saveXML(&w));
    buf.close();
    QVERIFY(buf.data().contains("BoardJob"));
    cm->reset();
    QXmlStreamReader r(buf.data());
    r.readNextStartElement();
    QVERIFY(cm->loadXML(r));
    // The group stays on its strip, the show's own job now.
    QVERIFY(cm->bindingOn(u, kP1mFader1) != nullptr);
    QCOMPARE(cm->bindingOn(u, kP1mFader1)->target, level);
    QVERIFY2(!cm->isPlaced(u, kP1mFader1), "an older show's strip group is still the board's to page");
    QVERIFY(!cm->isPlaced(u, (1u << 12) | 513u));
    BoardTransport *bt = cm->transport();
    QCOMPARE(bt->bankOffset(u), 0);
    QCOMPARE(bt->stripGroup(u, 0), groups.at(1));
    QCOMPARE(bt->chipText(u), QStringLiteral("P1-M: Cues"));
    // Undo of the set-up leaves it: it is the show's.
    QVERIFY(m_doc->surfaceSetup()->autoPatch()->undo(u));
    QVERIFY(cm->binding(level) != nullptr);
    SurfaceAutoPatch::setDeclined(kP1mPorts.first(), false);
}

/* On the board: SEL 3 held, V-Pot 3 turned through the show's groups (the
   scribble strip shows the pick), pushed: strip 3 is that group's master. */
void SurfaceSim_Test::selAndVPotGiveAStripItsGroupMaster()
{
    const quint32 u = plugP1m(m_doc, m_stub, 4);
    QVERIFY(u != UINT_MAX);
    m_stub->m_acceptShowControl = true;
    const auto restore = qScopeGuard([this]() { m_stub->m_acceptShowControl = false; });
    QList<QByteArray> strips;
    m_stub->m_onShowControl = [&strips](quint32, const QByteArray &m) { strips << m; return true; };
    const auto letGo = qScopeGuard([this]() { m_stub->m_onShowControl = nullptr; });
    SimMidiDevice p1m(m_doc, m_stub, kP1mPorts.first(), u, QStringLiteral("iCON P1-M"));
    ControlMap *cm = m_doc->controlMap();
    BoardTransport *bt = cm->transport();
    EncoderBank *enc = cm->encoderBank();
    const QList<quint32> groups = sortedGroups(m_doc);
    const quint32 fader3 = (2u << 12) | 513u;
    QVERIFY(cm->bindingsOn(u, fader3).isEmpty());
    // SEL 3 (note 26) held, V-Pot 3 (CC 18) two steps clockwise: the second group, shown on strip 3.
    QVERIFY(p1m.noteOn(1, 26, 127));
    QVERIFY(bt->owns(u, 18));
    QVERIFY2(enc->device().universe != u || bt->owns(u, 18), "the V-Pot is still the Encoder bank's");
    QVERIFY(p1m.cc(1, 18, 2));
    settle();
    QCOMPARE(bt->assigningStrip(u), 2);
    QVERIFY(!strips.isEmpty());
    const FixtureGroup *second = m_doc->fixtureGroup(groups.at(1));
    QCOMPARE(strips.last().size(), 64);        // the lower line follows the names
    bool shown = false;
    for (const QByteArray &m : strips)
        shown = shown || (m.mid(6, 1) == QByteArray(1, 0) && m.mid(7 + 14, 6).trimmed() == second->name().left(6).toLatin1());
    QVERIFY2(shown, "the scribble strip did not show the group being picked");
    QVERIFY(cm->bindingsOn(u, fader3).isEmpty());     // not given until the push
    // Pushed (note 34): given.
    QVERIFY(p1m.noteOn(1, 34, 127));
    QVERIFY(p1m.noteOn(1, 34, 0));
    settle();
    QCOMPARE(bt->stripGroup(u, 2), groups.at(1));
    QCOMPARE(bt->assigningStrip(u), -1);
    QVERIFY(p1m.noteOn(1, 26, 0));
    QCOMPARE(bt->stripGroup(u, 2), groups.at(1));
    // Turned again, SEL let go before the push: nothing changes.
    QVERIFY(p1m.noteOn(1, 26, 127));
    QVERIFY(p1m.cc(1, 18, 1));
    QCOMPARE(bt->assigningStrip(u), 2);
    QVERIFY(p1m.noteOn(1, 26, 0));
    QCOMPARE(bt->assigningStrip(u), -1);
    QCOMPARE(bt->stripGroup(u, 2), groups.at(1));
    // Turned back past the first group: "no group", pushed: the strip is free.
    QVERIFY(p1m.noteOn(1, 26, 127));
    QVERIFY(p1m.cc(1, 18, 64 + 5));     // five steps counter-clockwise
    QVERIFY(p1m.noteOn(1, 34, 127));
    QVERIFY(p1m.noteOn(1, 34, 0));
    QVERIFY(p1m.noteOn(1, 26, 0));
    QCOMPARE(bt->stripGroup(u, 2), FixtureGroup::invalidId());
    // In Operate the V-Pot is never the strip's: SEL held, it is not taken.
    m_doc->setMode(Doc::Operate);
    QVERIFY(p1m.noteOn(1, 26, 127));
    QVERIFY(!bt->owns(u, 18));
    QVERIFY(p1m.cc(1, 18, 1));
    QCOMPARE(bt->assigningStrip(u), -1);
    QVERIFY(p1m.noteOn(1, 26, 0));
    m_doc->setMode(Doc::Design);
    QVERIFY(cm->bindingsOn(u, fader3).isEmpty());
}

/* A group deleted (coordinator's default, 2026-12-07): the strip that was its
   master goes empty -- "--" on its scribble strip, motor parked at 0 -- and
   a group given that id later never takes it over. A job a person gave the
   group off the strips is not the board's to clear. */
void SurfaceSim_Test::deletingAGroupEmptiesItsStrip()
{
    const quint32 u = plugP1m(m_doc, m_stub, 3);
    QVERIFY(u != UINT_MAX);
    m_stub->m_acceptShowControl = true;
    const auto restore = qScopeGuard([this]() { m_stub->m_acceptShowControl = false; });
    QList<QByteArray> strips;
    m_stub->m_onShowControl = [&strips](quint32, const QByteArray &m) { strips << m; return true; };
    const auto letGo = qScopeGuard([this]() { m_stub->m_onShowControl = nullptr; });
    SimMidiDevice p1m(m_doc, m_stub, kP1mPorts.first(), u, QStringLiteral("iCON P1-M"));
    ControlMap *cm = m_doc->controlMap();
    BoardTransport *bt = cm->transport();
    const QList<quint32> groups = sortedGroups(m_doc);
    const quint32 gone = groups.at(0), kept = groups.at(1);
    QVERIFY(bt->assignStripGroup(u, 0, gone));
    QVERIFY(bt->assignStripGroup(u, 1, kept));
    // The deleted group's flash on a control that is no strip's (F1, note 54).
    const quint32 f1 = 128 + 54;
    cm->setBinding(ControlMap::Binding(u, f1, ControlMap::job(ControlMap::FlashGroupTarget, gone)));
    settle();
    p1m.takeOutput();
    strips.clear();

    QVERIFY(m_doc->deleteFixtureGroup(gone));
    settle();
    QVERIFY2(cm->bindingsOn(u, kP1mFader1).isEmpty(), "the strip still holds a job to a deleted group");
    QCOMPARE(bt->stripGroup(u, 0), FixtureGroup::invalidId());
    QCOMPARE(bt->stripGroup(u, 1), kept);         // another strip's group stays
    QVERIFY2(!cm->bindingsOn(u, f1).isEmpty(), "a job off the strips was cleared by the board");
    const QList<int> parked = sentTo(p1m, kP1mFader1);
    QVERIFY2(!parked.isEmpty() && parked.last() == 0, "the emptied strip's motor was not parked at 0");
    bool dashes = false;
    for (const QByteArray &m : strips)
        dashes = dashes || (m.size() > 7 && m.mid(6, 1) == QByteArray(1, 0) && m.mid(7, 7).trimmed() == "--");
    QVERIFY2(dashes, "the emptied strip's scribble strip did not say --");

    // A new group that happens to get that id is no strip's.
    FixtureGroup *again = new FixtureGroup(m_doc);
    again->setName(QStringLiteral("Again"));
    QVERIFY(m_doc->addFixtureGroup(again, gone));
    QCOMPARE(again->id(), gone);
    QVERIFY(cm->bindingsOn(u, kP1mFader1).isEmpty());
    QCOMPARE(bt->stripGroup(u, 0), FixtureGroup::invalidId());
}

/* Safety review F8, amended 2026-12-07: in Cues BANK pages nothing (the
   strips are the group masters a person gave them); Shift + BANK steps the
   V-Pots' Encoder bank. */
void SurfaceSim_Test::bankKeysPageAndShiftBankStepsTheVPots()
{
    const quint32 u = plugP1m(m_doc, m_stub, 10);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice p1m(m_doc, m_stub, kP1mPorts.first(), u, QStringLiteral("iCON P1-M"));
    EncoderBank *enc = m_doc->controlMap()->encoderBank();
    QVERIFY(enc->isEnabled());
    const int bank = enc->bank();
    QVERIFY(p1m.tap(QStringLiteral("Bank right")));
    settle();
    QCOMPARE(enc->bank(), bank);
    QCOMPARE(m_doc->controlMap()->transport()->bankOffset(u), 0);
    QVERIFY(p1m.chord({ QStringLiteral("Latch"), QStringLiteral("Bank right") }));
    settle();
    QCOMPARE(enc->bank(), (bank + 1) % EncoderBank::bankCount());
    QCOMPARE(m_doc->controlMap()->transport()->bankOffset(u), 0);
}

/* Review minors: a key the board keeps can't be learned (and Learn says
   why); after a setup or lamp test gives the board back, its strips' and
   transport's lights are sent again. */
void SurfaceSim_Test::theP1msOwnKeysSayWhyAndAreRelit()
{
    const quint32 u = plugP1m(m_doc, m_stub, 3);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice p1m(m_doc, m_stub, kP1mPorts.first(), u, QStringLiteral("iCON P1-M"));
    ControlMap *cm = m_doc->controlMap();
    QSignalSpy refused(cm, &ControlMap::refused);
    cm->listen();
    QVERIFY(p1m.tap(QStringLiteral("Sel 1")));
    cm->stopListening();
    QVERIFY(!refused.isEmpty());
    QVERIFY2(refused.last().first().toString().contains(QStringLiteral("P1-M's own key")),
             qPrintable(refused.last().first().toString()));
    // The Timeline's MUTE 1 lit; the lights given back after a lamp test: lit again.
    BoardTransport *bt = cm->transport();
    FakeTimeline tl;
    tl.show = FakeTimeline::make(m_doc, 2);
    bt->setTimeline(tl.handler());
    const auto letGo = qScopeGuard([bt]() { bt->clearTimeline(); });   // never a dead Timeline left behind
    QVERIFY(bt->setMode(u, BoardTransport::Timeline));
    QVERIFY(p1m.tap(QStringLiteral("Mute 1")));
    settle();
    p1m.takeOutput();
    emit m_doc->inputOutputMap()->boardLampsReleased(u);
    settle();
    bool relit = false;
    for (const SimMidiDevice::Out &o : p1m.takeOutput())
        relit = relit || (o.channel == 128 + 16 && o.value == 2);     // muted: engaged, the Mackie blink
    QVERIFY2(relit, "MUTE 1 was not lit again after the board was given back");
    bt->clearTimeline();
}

void SurfaceSim_Test::theP1mLoopKeyCyclesTheTimeline()
{
    const quint32 u = plugP1m(m_doc, m_stub, 3);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice p1m(m_doc, m_stub, kP1mPorts.first(), u, QStringLiteral("iCON P1-M"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    FakeTimeline tl;
    tl.show = FakeTimeline::make(m_doc, 2);
    bt->setTimeline(tl.handler());
    const auto letGo = qScopeGuard([bt]() { bt->clearTimeline(); });   // never a dead Timeline left behind
    const quint32 loop = 128 + 86;                  // Mackie CYCLE, the P1-M's LOOP
    // Cues: not the Timeline's.
    QVERIFY(!bt->owns(u, loop));
    QVERIFY(p1m.tap(QStringLiteral("Loop")));
    settle();
    QVERIFY(!tl.cycle);
    // Timeline: a press toggles the cycle, its lamp lit while on.
    QVERIFY(bt->setMode(u, BoardTransport::Timeline));
    QVERIFY(bt->owns(u, loop));
    QCOMPARE(bt->jobWords(u, loop, BoardTransport::Timeline, true), QStringLiteral("Cycle"));
    p1m.takeOutput();
    QVERIFY(p1m.tap(QStringLiteral("Loop")));
    settle();
    QVERIFY(tl.cycle);
    bool lit = false;
    for (const SimMidiDevice::Out &o : p1m.takeOutput())
        if (o.channel == loop)
            lit = o.value == 2;         // on: engaged, the Mackie blink
    QVERIFY2(lit, "LOOP was not lit with the cycle on");
    QVERIFY(p1m.tap(QStringLiteral("Loop")));
    settle();
    QVERIFY(!tl.cycle);
    /* Off, it can still be used: live, never engaged (his rule, 2026-12-11:
       a key that can be used is lit, dim if possible; the P1-M's LEDs are on
       / off, so live is on and engaged its blink: lampLevels). */
    bool live = false;
    for (const SimMidiDevice::Out &o : p1m.takeOutput())
        if (o.channel == loop)
            live = o.value == 255;      // off: live (on), a press turns it on
    QVERIFY2(live, "LOOP not live (on) with the cycle off");
    // The screen's toggle (C, the button): the lamp follows on a refresh.
    QVERIFY(bt->toggleTimelineCycle());
    settle();
    QVERIFY(tl.cycle);
    lit = false;
    for (const SimMidiDevice::Out &o : p1m.takeOutput())
        if (o.channel == loop)
            lit = o.value == 2;
    QVERIFY(lit);
    bt->clearTimeline();
}

/* Re-review R1: in the Timeline a touch's expiry never drives a track's
   fader to the group job its strip keeps for Cues, and a hand that keeps
   moving the fader keeps its touch. */
void SurfaceSim_Test::aTouchInTheTimelineNeverDrivesTheGroupLevel()
{
    const quint32 u = plugP1m(m_doc, m_stub, 3);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice p1m(m_doc, m_stub, kP1mPorts.first(), u, QStringLiteral("iCON P1-M"));
    ControlMap *cm = m_doc->controlMap();
    BoardTransport *bt = cm->transport();
    // Fader 1 group 1's master in Cues (given by a person).
    QVERIFY(bt->assignStripGroup(u, 0, sortedGroups(m_doc).first()));
    FakeTimeline tl;
    tl.show = FakeTimeline::make(m_doc, 2);
    tl.show->tracks().first()->setIntensity(0.2);
    bt->setTimeline(tl.handler());
    const auto letGo = qScopeGuard([bt]() { bt->clearTimeline(); });   // never a dead Timeline left behind
    QVERIFY(bt->setMode(u, BoardTransport::Timeline));
    cm->setTouchExpiryMs(150);
    settle();
    p1m.takeOutput();
    // Held still: the touch runs out; nothing of the group's is sent.
    QVERIFY(p1m.noteOn(1, 104, 127));
    QTRY_VERIFY_WITH_TIMEOUT(!cm->isFaderTouched(u, kP1mFader1), 2000);
    settle(50);
    QVERIFY2(!sentTo(p1m, kP1mFader1).contains(255), "the group's level was sent to a track's fader on expiry");
    // A hand that keeps moving the fader keeps its touch.
    QVERIFY(p1m.noteOn(1, 104, 127));
    for (int i = 0; i < 8; ++i)
    {
        QVERIFY(p1m.raw(p1mFader(1, 60 + i)));
        settle(50);
    }
    QVERIFY2(cm->isFaderTouched(u, kP1mFader1), "a moving hand's touch ran out");
    QVERIFY(p1m.noteOn(1, 104, 0));
    bt->clearTimeline();
}

/* Re-review 6, as decided at bench X24 (build 6334): in Operate a STOP
   alone pauses a running Timeline at once (no hold; the look holds), and is
   no emergency stop; STOP + RECORD still stops everything. */
void SurfaceSim_Test::theP1mHoldsStopToStopARunningTimeline()
{
    const quint32 u = plugP1m(m_doc, m_stub, 3);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice p1m(m_doc, m_stub, kP1mPorts.first(), u, QStringLiteral("iCON P1-M"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    QSignalSpy said(bt, &BoardTransport::said);
    FakeTimeline tl;
    tl.show = FakeTimeline::make(m_doc, 2);
    bt->setTimeline(tl.handler());
    const auto letGo = qScopeGuard([bt]() { bt->clearTimeline(); });   // never a dead Timeline left behind
    QVERIFY(bt->setMode(u, BoardTransport::Timeline));
    m_doc->setMode(Doc::Operate);
    tl.playing = true;
    // A tap pauses it, at once.
    QVERIFY(p1m.tap(QStringLiteral("Stop")));
    settle();
    QCOMPARE(tl.pauses, 1);
    QCOMPARE(tl.plays, 0);
    QCOMPARE(tl.stops, 0);
    QVERIFY(tl.paused && !tl.playing);
    QVERIFY(!m_doc->outputRuleKeeper()->emergencyStopped());
    // Not running (paused or stopped), STOP does nothing.
    QVERIFY(p1m.tap(QStringLiteral("Stop")));
    settle();
    QCOMPARE(tl.pauses, 1);
    QCOMPARE(tl.stops, 0);
    // And STOP + RECORD is the emergency stop, at once.
    QVERIFY(p1m.chord({ QStringLiteral("Record"), QStringLiteral("Stop") }));
    settle();
    QVERIFY(m_doc->outputRuleKeeper()->emergencyStopped());
    m_doc->setMode(Doc::Design);
    bt->clearTimeline();
}

/* Re-review 4: the P1-M's F6 is every board's Blackout key: in Operate a
   tap does nothing, a second's hold blacks out. */
void SurfaceSim_Test::theP1msF6BlackoutIsHeldInOperate()
{
    const quint32 u = plugP1m(m_doc, m_stub, 3);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice p1m(m_doc, m_stub, kP1mPorts.first(), u, QStringLiteral("iCON P1-M"));
    InputOutputMap *iom = m_doc->inputOutputMap();
    m_doc->setMode(Doc::Operate);
    QVERIFY(!iom->blackout());
    QVERIFY(p1m.tap(QStringLiteral("F6")));
    settle(1300);
    QVERIFY2(!iom->blackout(), "a tap of F6 blacked out in Operate");
    QVERIFY(p1m.press(QStringLiteral("F6")));
    QTRY_VERIFY_WITH_TIMEOUT(iom->blackout(), 3000);
    QVERIFY(p1m.release(QStringLiteral("F6")));
    iom->setBlackout(false);
    m_doc->setMode(Doc::Design);
}

/* Re-review 2, 3: Undo takes off only what that board placed (another
   board's record on the universe stays); a saved bank past the show's last
   group is clamped. */
void SurfaceSim_Test::theBoardRecordIsTheBoardsOwn()
{
    const quint32 u = plugP1m(m_doc, m_stub, 3);
    QVERIFY(u != UINT_MAX);
    ControlMap *cm = m_doc->controlMap();
    // A strip the P1-M placed (as an older build's set-up did; it gives none now).
    const ControlMap::Target level = ControlMap::job(ControlMap::GroupLevelTarget, sortedGroups(m_doc).first());
    cm->setBinding(ControlMap::Binding(u, kP1mFader1, level));
    cm->notePlaced(u, kP1mFader1, level);
    // Another board's record on the same universe (a hand-set entry).
    const quint32 other = 5000;
    cm->notePlaced(u, other, ControlMap::Target());
    QVERIFY(cm->isPlaced(u, other));
    QVERIFY(cm->removePlaced(u, QStringLiteral("Some Other Board")) == 0);
    QVERIFY(cm->isPlaced(u, kP1mFader1));     // the P1-M's entries stay for another board's undo
    QVERIFY(cm->removePlaced(u, QStringLiteral("iCON P1-M")) > 0);
    QVERIFY(!cm->isPlaced(u, kP1mFader1));
    // A saved bank is never a page in Cues (the strips are the groups a person gave them).
    cm->setBoardBank(u, 40);
    QCOMPARE(cm->transport()->bankOffset(u), 0);
}

void SurfaceSim_Test::theMcuScribbleStripSaysTheNames()
{
    const QByteArray m = BoardTransport::mcuStripText({ QStringLiteral("Front wash"), QStringLiteral("Bé") });
    QCOMPARE(int(m.size()), 7 + 56 + 1);
    QCOMPARE(hex(m.left(7)), QStringLiteral("f0 00 00 66 14 12 00"));
    QCOMPARE(m.mid(7, 7), QByteArray("Front  "));
    QCOMPARE(m.mid(14, 7), QByteArray("B?     "));
    QCOMPARE(m.mid(21, 7), QByteArray(7, ' '));
    QCOMPARE(uchar(m.at(63)), uchar(0xF7));
    /* Bench walk XB 12-20: a tracked marker lost its last digit ("T 0.0.")
       and an effect value's "·" went out as "?" ("0.2 ?"). A value with a
       number gives up its spaces; what follows " · " is not shown. */
    const QByteArray v = BoardTransport::mcuStripText({ QStringLiteral("T 0.0.3"),
                                                        QStringLiteral("0.2 \u00B7 one cycle every 5 s"),
                                                        QStringLiteral("62% *"), QStringLiteral("MIC 120"),
                                                        QStringLiteral(">T 0.0.1") }, 1);
    QCOMPARE(v.mid(7, 7), QByteArray("T0.0.3 "));
    QCOMPARE(v.mid(14, 7), QByteArray("0.2    "));
    QCOMPARE(v.mid(21, 7), QByteArray("62% *  "));
    QCOMPARE(v.mid(28, 7), QByteArray("MIC120 "));
    QCOMPARE(v.mid(35, 7), QByteArray(">0.0.1 "));      // selected and tracked: the cue whole (was ">T0.0.")
    /* 0.7 review (12-29): from a song's tenth cue on a tracked marker was cut
       to another cue's number ("T 1.1.10" read "T1.1.1"). The T goes, then
       the number's front (a dot in its place); its end is always there. */
    auto lower = [](const QString &text) {
        return QString::fromLatin1(BoardTransport::mcuStripText({ text }, 1).mid(7, 6)).trimmed();
    };
    QCOMPARE(lower(QStringLiteral("T 1.1.10")), QStringLiteral("1.1.10"));
    QCOMPARE(lower(QStringLiteral(">T 1.1.10")), QStringLiteral(">.1.10"));
    QCOMPARE(lower(QStringLiteral("T 1.10.3")), QStringLiteral("1.10.3"));
    QCOMPARE(lower(QStringLiteral("T 1.10.12")), QStringLiteral(".10.12"));
    QCOMPARE(lower(QStringLiteral("T 12.1.1")), QStringLiteral("12.1.1"));
    QCOMPARE(lower(QStringLiteral("T 1.1.3.5")), QStringLiteral(".1.3.5"));      // a cue put in between
    QCOMPARE(lower(QStringLiteral("T 1.1.10.S1")), QStringLiteral(".10.S1"));    // a cue's sub-cue
    QCOMPARE(lower(QStringLiteral("T 12")), QStringLiteral("T 12"));
    QCOMPARE(lower(QStringLiteral("T")), QStringLiteral("T"));
    // Whatever the cue, what is shown is its own number or a dot and its end.
    for (int part = 0; part < 13; ++part)
        for (int song = 0; song < 13; ++song)
            for (int cue = 1; cue < 24; ++cue)
                for (const char *mark : { "T ", ">T " })
                {
                    const QString number = QStringLiteral("%1.%2.%3").arg(part).arg(song).arg(cue);
                    QString shown = lower(QLatin1String(mark) + number);
                    shown.remove(QLatin1Char('>'));
                    shown.remove(QLatin1Char('T'));
                    QVERIFY2(shown == number || (shown.startsWith(QLatin1Char('.')) && number.endsWith(shown)),
                             qPrintable(QStringLiteral("%1 shown as %2").arg(number, shown)));
                }
}

void SurfaceSim_Test::aSharedPortNameIsAskedAboutThenRemembered()
{
    loadAllProfiles(m_doc);
    const QString maize = QStringLiteral("USB2.0-MIDI Port 1");
    InputOutputMap::setConfirmedProfile(maize, QString());
    InputOutputMap *iom = m_doc->inputOutputMap();
    SurfaceAutoPatch *ap = m_doc->surfaceSetup()->autoPatch();
    ap->setDelay(0);
    ap->setEnabled(true, false);
    m_stub->m_linesAreHardware = true;
    m_stub->m_networkDmx = false;
    m_stub->m_hasFeedback = true;
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    QSignalSpy asked(ap, &SurfaceAutoPatch::askToUse);
    m_stub->m_lineNames = QStringList() << maize;     // its Port 2 is an output only
    emit m_stub->configurationChanged();
    QTRY_COMPARE(asked.count(), 1);
    QCOMPARE(asked.first().at(1).toString(), maize);
    QCOMPARE(asked.first().at(2).toString(), QString("MaizeDMX Playback Controller"));
    settle(20);
    QCOMPARE(patched.count(), 0);
    // "Use It": set up, and this computer knows it from now on.
    const quint32 u = ap->useAs(m_stub, maize, QStringLiteral("MaizeDMX Playback Controller"));
    QVERIFY(u != UINT_MAX);
    QCOMPARE(iom->inputPatch(u)->profileName(), QString("MaizeDMX Playback Controller"));
    QCOMPARE(iom->feedbackPatch(u)->outputName(), maize);
    QCOMPARE(iom->profileForDevice(maize), QString("MaizeDMX Playback Controller"));
    InputOutputMap::setConfirmedProfile(maize, QString());
    QCOMPARE(iom->profileForDevice(maize), QString());
    ap->setEnabled(false);
    m_stub->m_hasFeedback = false;
}

namespace
{
// dink's MIDI ports on 2026-11-27, in CoreMIDI's order.
const QStringList kDinkPorts = { QStringLiteral("Launchkey MK4 49 MIDI Out"), QStringLiteral("Launchkey MK4 49 DAW Out"),
                                 QStringLiteral("Network RTP Session 1"), QStringLiteral("OpenDeck | PMJ_BLACK_1") };
const QString kPmjPort = QStringLiteral("OpenDeck | PMJ_BLACK_1");
}

/* Branson, build 4910: "LEDs are not lighting on the PMJ still" -- and "when
   that board comes online it should be configured correctly". His show's U01
   had the PMJ as its input and its feedback on "Network RTP Session 1", left
   by the APC40 patched there before: every lamp went to the session. When
   the show loads with the PMJ here, and when the PMJ is plugged in again,
   the feedback is put on the PMJ's own port, said with Undo, and logged;
   Undo puts his patch back and it is then left alone. */
void SurfaceSim_Test::aBoardBackWithAStaleFeedbackIsRepaired()
{
    loadAllProfiles(m_doc);
    QSettings().remove(QStringLiteral("surfaces/keepPatch/") + kPmjPort);
    InputOutputMap *iom = m_doc->inputOutputMap();
    SurfaceAutoPatch *ap = m_doc->surfaceSetup()->autoPatch();
    ap->setDelay(0);
    m_stub->m_linesAreHardware = true;
    m_stub->m_networkDmx = false;
    m_stub->m_hasFeedback = true;
    m_stub->m_acceptShowControl = true;
    m_stub->m_lineNames = kDinkPorts;
    emit m_stub->configurationChanged();
    QCOMPARE(iom->profileForDevice(kPmjPort), QString("PMJ Black 1"));
    QCOMPARE(iom->profileForDevice("Network RTP Session 1"), QString());
    auto hisPatch = [&]() {
        QVERIFY(iom->setInputPatch(0, m_stub->name(), QString(), 3, QStringLiteral("PMJ Black 1")));
        QVERIFY(iom->setOutputPatch(0, m_stub->name(), QString(), 2, true));
        QCOMPARE(iom->feedbackPatch(0)->outputName(), QString("Network RTP Session 1"));
    };
    hisPatch();
    QSignalSpy repaired(ap, &SurfaceAutoPatch::repaired);

    // The show loaded (or the app started) with the PMJ here: the scan.
    ap->setEnabled(true, true);
    QCOMPARE(repaired.count(), 1);
    QCOMPARE(repaired.first().at(0).toUInt(), 0u);
    QCOMPARE(repaired.first().at(1).toString(), QString("PMJ Black 1"));
    QCOMPARE(repaired.first().at(2).toString(), QString("feedback repaired to its own port"));
    QCOMPARE(iom->feedbackPatch(0)->outputName(), kPmjPort);
    QCOMPARE(iom->inputPatch(0)->profileName(), QString("PMJ Black 1"));
    const QString log = m_doc->surfaceSetup()->boardLog()->text(0);
    QVERIFY2(log.contains("Repaired PMJ Black 1: feedback repaired to its own port (it was Network RTP Session 1)"),
             qPrintable(log));
    // A lamp now reaches the PMJ's port.
    m_stub->m_feedbackLines.clear();
    QVERIFY(iom->sendFeedBack(0, 5, 127, QVariant()));
    QCOMPARE(m_stub->m_feedbackLines, QList<quint32>({ 3u }));
    // Nothing more to do on the next scan.
    ap->scanNow();
    QCOMPARE(repaired.count(), 1);

    // Undo: his patch back, and left as it is from then on.
    QVERIFY(ap->undoRepair(0));
    QCOMPARE(iom->feedbackPatch(0)->outputName(), QString("Network RTP Session 1"));
    ap->scanNow();
    QCOMPARE(repaired.count(), 1);
    QSettings().remove(QStringLiteral("surfaces/keepPatch/") + kPmjPort);

    // Plugged out and in again with the stale patch: repaired on its return.
    ap->scanNow();
    QCOMPARE(repaired.count(), 2);
    hisPatch();
    m_stub->m_lineNames = kDinkPorts.mid(0, 3);
    emit m_stub->configurationChanged();
    settle(20);
    m_stub->m_lineNames = kDinkPorts;
    emit m_stub->configurationChanged();
    QTRY_COMPARE(repaired.count(), 3);
    QCOMPARE(iom->feedbackPatch(0)->outputName(), kPmjPort);

    ap->setEnabled(false);
    m_stub->m_hasFeedback = false;
    m_stub->m_acceptShowControl = false;
}

/* A feedback set on purpose to another port that is here and is not a
   board (a Launchkey's) is a choice: never touched. A missing profile is
   still put right. */
void SurfaceSim_Test::aFeedbackChosenOnPurposeIsLeft()
{
    loadAllProfiles(m_doc);
    QSettings().remove(QStringLiteral("surfaces/keepPatch/") + kPmjPort);
    InputOutputMap *iom = m_doc->inputOutputMap();
    SurfaceAutoPatch *ap = m_doc->surfaceSetup()->autoPatch();
    ap->setDelay(0);
    m_stub->m_linesAreHardware = true;
    m_stub->m_networkDmx = false;
    m_stub->m_hasFeedback = true;
    m_stub->m_lineNames = kDinkPorts;
    emit m_stub->configurationChanged();
    QVERIFY(iom->setInputPatch(0, m_stub->name(), QString(), 3, QStringLiteral("PMJ Black 1")));
    QVERIFY(iom->setOutputPatch(0, m_stub->name(), QString(), 0, true));
    QSignalSpy repaired(ap, &SurfaceAutoPatch::repaired);
    ap->setEnabled(true, true);
    QCOMPARE(repaired.count(), 0);
    QCOMPARE(iom->feedbackPatch(0)->outputName(), QString("Launchkey MK4 49 MIDI Out"));

    // No profile: given its own, the feedback still left.
    QVERIFY(iom->setInputProfile(0, QString()));
    ap->scanNow();
    QCOMPARE(repaired.count(), 1);
    QCOMPARE(repaired.first().at(2).toString(), QString("profile set to PMJ Black 1"));
    QCOMPARE(iom->inputPatch(0)->profileName(), QString("PMJ Black 1"));
    QCOMPARE(iom->feedbackPatch(0)->outputName(), QString("Launchkey MK4 49 MIDI Out"));
    ap->setEnabled(false);
    m_stub->m_hasFeedback = false;
}

namespace
{
const QString kDs4 = QStringLiteral(" DUALSHOCK 4 Wireless Controller (DE:4C:09:77:77:93)");

/* A universe's patch, as a person reads it in Connections: input (plugin,
   line, profile, its parameters) and feedback (plugin, line, parameters). */
QString patchState(InputOutputMap *iom, quint32 u)
{
    QStringList out;
    if (InputPatch *ip = iom->inputPatch(u))
    {
        out << QStringLiteral("in %1 %2 %3").arg(ip->pluginName()).arg(ip->input()).arg(ip->profileName());
        const QMap<QString, QVariant> pp = ip->getPluginParameters();
        for (auto it = pp.cbegin(); it != pp.cend(); ++it)
            out << QStringLiteral("in.%1=%2").arg(it.key(), it.value().toString());
    }
    if (OutputPatch *fb = iom->feedbackPatch(u))
    {
        out << QStringLiteral("fb %1 %2 %3").arg(fb->pluginName()).arg(fb->output()).arg(fb->outputName());
        const QMap<QString, QVariant> pp = fb->getPluginParameters();
        for (auto it = pp.cbegin(); it != pp.cend(); ++it)
            out << QStringLiteral("fb.%1=%2").arg(it.key(), it.value().toString());
    }
    return out.join(QStringLiteral("; "));
}
}

/* Branson, build 4910: the DualShock 4 had to be patched and its profile set
   by hand: "this needs to be automagic when it appears". A pad line that
   appears is patched as the pad by itself, on the first free universe, with
   no input profile (its roles come from its HID profile), and said. */
void SurfaceSim_Test::aPadIsSetUpWhenItAppears()
{
    loadAllProfiles(m_doc);
    SurfaceAutoPatch::setDeclined(kDs4, false);
    QSettings().remove(QStringLiteral("surfaces/lastUniverse/") + kDs4.trimmed());
    InputOutputMap *iom = m_doc->inputOutputMap();
    SurfaceAutoPatch *ap = m_doc->surfaceSetup()->autoPatch();
    ap->setDelay(0);
    ap->setEnabled(true, false);
    m_stub->m_linesAreHardware = true;
    m_stub->m_networkDmx = false;
    m_stub->m_lineNames = QStringList() << QStringLiteral("Launchkey MK4 49 MIDI Out");
    emit m_stub->configurationChanged();
    QSignalSpy pad(ap, &SurfaceAutoPatch::padPatched);
    m_stub->m_lineNames << kDs4;
    m_stub->m_lineDeviceKind[1] = QStringLiteral("dualshock4");
    emit m_stub->configurationChanged();
    QTRY_COMPARE(pad.count(), 1);
    const quint32 u = pad.first().at(0).toUInt();
    QCOMPARE(pad.first().at(1).toString(), QString("DUALSHOCK 4"));
    QCOMPARE(pad.first().at(2).toString(), kDs4);
    InputPatch *ip = iom->inputPatch(u);
    QVERIFY(ip != nullptr && ip->plugin() == m_stub);
    QCOMPARE(ip->input(), 1u);
    QVERIFY(ip->profile() == nullptr);
    QVERIFY(m_doc->programmer()->isPadUniverse(u));
    QVERIFY2(m_doc->surfaceSetup()->boardLog()->text(u).contains("as a game pad (dualshock4)"),
             qPrintable(m_doc->surfaceSetup()->boardLog()->text(u)));
    // The Launchkey (no board, no pad) is left.
    QVERIFY(iom->universesWithInputOn(m_stub->name(), 0).isEmpty());
    // Undo: let go, and not set up by itself again on this computer.
    QVERIFY(ap->undo(u));
    QVERIFY(iom->universesWithInputOn(m_stub->name(), 1).isEmpty());
    ap->scanNow();
    QCOMPARE(pad.count(), 1);
    SurfaceAutoPatch::setDeclined(kDs4, false);
    ap->setEnabled(false);
    m_stub->m_lineDeviceKind.clear();
}

/* His U04-Control: the DualShock 4 patched by hand on HID line 0 with no
   input profile -- right for a pad: nothing to repair, and it is a pad. A
   pad left with a board's profile and the board's feedback (a universe an
   APC had) is put right when it comes online. */
void SurfaceSim_Test::aHandPatchedPadIsRepaired()
{
    loadAllProfiles(m_doc);
    QSettings().remove(QStringLiteral("surfaces/keepPatch/") + kDs4.trimmed());
    InputOutputMap *iom = m_doc->inputOutputMap();
    SurfaceAutoPatch *ap = m_doc->surfaceSetup()->autoPatch();
    ap->setDelay(0);
    m_stub->m_linesAreHardware = true;
    m_stub->m_networkDmx = false;
    m_stub->m_hasFeedback = true;
    m_stub->m_lineNames = QStringList() << kDs4 << QStringLiteral("Network RTP Session 1");
    m_stub->m_lineDeviceKind[0] = QStringLiteral("dualshock4");
    emit m_stub->configurationChanged();
    while (iom->universesCount() < 4)
        QVERIFY(iom->addUniverse());
    QVERIFY(iom->setInputPatch(3, m_stub->name(), QString(), 0));
    QSignalSpy repaired(ap, &SurfaceAutoPatch::repaired);
    QSignalSpy pad(ap, &SurfaceAutoPatch::padPatched);
    ap->setEnabled(true, true);
    QCOMPARE(repaired.count(), 0);
    QCOMPARE(pad.count(), 0);                  // the show has it: not patched again
    QVERIFY(m_doc->programmer()->isPadUniverse(3));

    // A board's profile and a session's feedback on it: repaired.
    QVERIFY(iom->setInputProfile(3, QStringLiteral("Akai APC40 mkII")));
    QVERIFY(iom->setOutputPatch(3, m_stub->name(), QString(), 1, true));
    ap->scanNow();
    QCOMPARE(repaired.count(), 1);
    QCOMPARE(repaired.first().at(1).toString(), QString("DUALSHOCK 4"));
    QCOMPARE(repaired.first().at(2).toString(),
             QString("feedback back on its own line, board profile Akai APC40 mkII taken off"));
    QVERIFY(iom->inputPatch(3)->profile() == nullptr);
    QVERIFY(iom->feedbackPatch(3) == nullptr || !iom->feedbackPatch(3)->isPatched());
    QCOMPARE(iom->inputPatch(3)->input(), 0u);
    ap->setEnabled(false);
    m_stub->m_hasFeedback = false;
    m_stub->m_lineDeviceKind.clear();
}

/* The Linux gate, 2026-11-28 (padbenchshow under load): a pad set up by
   itself while a show was being built stayed patched as that pad when the
   show was then given an "any game controller" slot on another universe,
   and the show file named the pad. The stand-in is let go, the slot takes
   the pad, the file keeps the slot alone, and no pad is set up beside it. */
void SurfaceSim_Test::aPadSetUpByItselfYieldsToTheShowsSlot()
{
    loadAllProfiles(m_doc);
    SurfaceAutoPatch::setDeclined(kDs4, false);
    QSettings().remove(QStringLiteral("surfaces/lastUniverse/") + kDs4.trimmed());
    InputOutputMap *iom = m_doc->inputOutputMap();
    SurfaceAutoPatch *ap = m_doc->surfaceSetup()->autoPatch();
    ap->setDelay(0);
    ap->setEnabled(true, false);
    m_stub->m_linesAreHardware = true;
    m_stub->m_networkDmx = false;
    m_stub->m_lineNames = QStringList() << kDs4;
    m_stub->m_lineDeviceKind[0] = QStringLiteral("dualshock4");
    QSignalSpy pad(ap, &SurfaceAutoPatch::padPatched);
    emit m_stub->configurationChanged();
    QTRY_COMPARE(pad.count(), 1);
    const quint32 standIn = pad.first().at(0).toUInt();
    QVERIFY(iom->inputPatch(standIn) != nullptr && iom->inputPatch(standIn)->plugin() == m_stub);

    // The show's pad: any game controller, on another universe.
    const quint32 slotUni = standIn + 1;
    while (iom->universesCount() <= slotUni)
        QVERIFY(iom->addUniverse());
    Universe::InputSlotDevice any;
    any.plugin = m_stub->name();
    any.anyGamepad = true;
    iom->setInputSlot(slotUni, { any }, InputOutputMap::standardChannelRoles());

    QVERIFY2(iom->inputPatch(standIn) == nullptr || iom->inputPatch(standIn)->plugin() == nullptr,
             "the pad set up by itself is still patched beside the show's slot");
    QCOMPARE(iom->inputSlotLive(slotUni), 0);
    QVERIFY(iom->inputPatch(slotUni) != nullptr);
    QCOMPARE(iom->inputPatch(slotUni)->inputName(), kDs4);
    QVERIFY(!SurfaceAutoPatch::isDeclined(kDs4));          // let go, not declined

    QBuffer buf;
    QVERIFY(buf.open(QIODevice::WriteOnly));
    QXmlStreamWriter xml(&buf);
    QVERIFY(iom->saveXML(&xml));
    const QString saved = QString::fromUtf8(buf.data());
    QVERIFY2(!saved.contains(QStringLiteral("DUALSHOCK 4")), qPrintable(saved));
    QVERIFY2(saved.contains(QStringLiteral("Any=\"True\"")), qPrintable(saved));

    // The slot is the show's pad: a second pad is not set up beside it.
    m_stub->m_lineNames << QStringLiteral(" DualSense Wireless Controller (DE:4C:09:77:77:94)");
    m_stub->m_lineDeviceKind[1] = QStringLiteral("dualsense");
    emit m_stub->configurationChanged();
    QTest::qWait(50);
    QCOMPARE(pad.count(), 1);

    iom->setInputSlot(slotUni, QList<Universe::InputSlotDevice>());
    ap->setEnabled(false);
    m_stub->m_lineDeviceKind.clear();
}

/* 5.1: Branson fixed his U01 by patching the PMJ again by hand. The repair
   on appear leaves exactly that patch: the same input line, profile and
   parameters (his MIDI channel), the same feedback line and parameters. */
void SurfaceSim_Test::theRepairIsTheSameAsAHandRepatch()
{
    loadAllProfiles(m_doc);
    QSettings().remove(QStringLiteral("surfaces/keepPatch/") + kPmjPort);
    InputOutputMap *iom = m_doc->inputOutputMap();
    SurfaceAutoPatch *ap = m_doc->surfaceSetup()->autoPatch();
    ap->setDelay(0);
    m_stub->m_linesAreHardware = true;
    m_stub->m_networkDmx = false;
    m_stub->m_hasFeedback = true;
    m_stub->m_lineNames = kDinkPorts;
    emit m_stub->configurationChanged();
    auto hisPatch = [&]() {
        QVERIFY(iom->setInputPatch(0, m_stub->name(), QString(), 3, QStringLiteral("PMJ Black 1")));
        iom->inputPatch(0)->setPluginParameter(QStringLiteral("midichannel"), 16);    // his: Omni
        QVERIFY(iom->setOutputPatch(0, m_stub->name(), QString(), 2, true));
    };
    // By hand: the PMJ's port picked for its feedback, as in Connections.
    hisPatch();
    QVERIFY(iom->setOutputPatch(0, m_stub->name(), QString(), 3, true));
    const QString byHand = patchState(iom, 0);
    QVERIFY2(byHand.contains("fb " + m_stub->name() + " 3 " + kPmjPort), qPrintable(byHand));
    // The same stale patch, repaired when the board comes online.
    hisPatch();
    QVERIFY(patchState(iom, 0) != byHand);
    ap->setEnabled(true, true);
    QCOMPARE(patchState(iom, 0), byHand);
    ap->setEnabled(false);
    m_stub->m_hasFeedback = false;
}

/* The FaderPort 2 as this computer's desk: Shift held, Stop pressed and
   let go, Shift let go -- all read before the next frame's flush (a
   loaded machine, or a quick chord). Stop's release passed its press
   straight through, ahead of Shift's still waiting for the frame: the
   desk heard a bare Stop, said "Shift+Stop stops." and did not stop
   (the virtual bench under load and the bench's 5.9, 2026-11-29). */
void SurfaceSim_Test::theFaderPortsShiftStopInOneFrameStops()
{
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("PreSonus-FaderPort-2.qxi")) != nullptr);
    SimMidiDevice fp(m_doc, m_stub, QStringLiteral("PreSonus FP2"), 0, QStringLiteral("PreSonus FaderPort 2"));
    QVERIFY2(fp.plug(), qPrintable(fp.lastError()));
    DeskRecord *desk = m_doc->deskRecord();
    desk->rebind();
    QTRY_VERIFY(desk->isLive(DeskRecord::Stop));
    QCOMPARE(desk->universeOf(DeskRecord::Stop), 0u);
    QCOMPARE(desk->binding(DeskRecord::Stop).channel, 221u);
    QVERIFY(desk->shiftGuardsStop(0));
    QSignalSpy fired(desk, &DeskRecord::fired);
    QSignalSpy refused(desk, &DeskRecord::refused);
    // A bare Stop: never a stop.
    QVERIFY(fp.raw(QByteArray::fromHex("905d7f905d00")));
    QVERIFY(!m_doc->outputRuleKeeper()->emergencyStopped());
    QVERIFY(fired.isEmpty());
    const int bare = int(refused.count());
    // Shift+Stop, the four messages in one frame: it stops.
    QVERIFY(fp.raw(QByteArray::fromHex("90467f905d7f905d00904600")));
    settle();
    QVERIFY2(m_doc->outputRuleKeeper()->emergencyStopped(),
             qPrintable(QStringLiteral("Shift+Stop in one frame did not stop; said: %1")
                            .arg(refused.isEmpty() ? QString() : refused.last().first().toString())));
    QCOMPARE(fired.count(), 1);
    QCOMPARE(int(refused.count()), bare);
    QVERIFY(!desk->shiftHeld(0));
}

/* The FaderPort 2's fader: the pitch bend the plugin reads as @p v (0..255). */
static QByteArray fp2Bend(int v)
{
    QByteArray m;
    m.append(char(0xE0)).append(char((v & 1) << 6)).append(char(v >> 1));
    return m;
}

/* The FaderPort 2's motor fader after a load: the motor is sent the master,
   and the board never says it got there (it reports only a hand). The hand
   then moves it away from the master, never through it: the master follows
   at once (the bench, build 5368: "the GM doesn't pick up the change till I
   move it again"). With no feedback line the motor is sent nowhere, and the
   fader still waits to pick up. */
void SurfaceSim_Test::theFaderPortsMotorFaderPicksUpWhereTheMotorPutIt()
{
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("PreSonus-FaderPort-2.qxi")) != nullptr);
    SimMidiDevice fp(m_doc, m_stub, QStringLiteral("PreSonus FP2"), 0, QStringLiteral("PreSonus FaderPort 2"));
    QVERIFY2(fp.plug(), qPrintable(fp.lastError()));
    DeskRecord *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    desk->rebind();
    QTRY_VERIFY(desk->isLive(DeskRecord::GrandMaster));
    QCOMPARE(desk->binding(DeskRecord::GrandMaster).channel, 513u);
    qint64 now = 10000;
    desk->setClock([&now]() { return now; });
    iom->setGrandMasterValue(128);
    settle();

    // A load: the motor is sent the master.
    m_stub->m_feedback.clear();
    desk->rearmGrandMaster();
    QVERIFY2(m_stub->m_feedback.contains(qMakePair(quint32(513), uchar(128))), "the motor was not sent the master");
    now += 2000;                                // past the load's dump window
    QVERIFY(!desk->grandMasterWaiting());

    // Touched, and moved up from where the motor put it.
    QVERIFY(fp.raw(QByteArray::fromHex("90687f")));
    for (int v : { 150, 170, 190 })
        QVERIFY(fp.raw(fp2Bend(v)));
    QVERIFY2(int(iom->grandMasterValue()) == 190,
             qPrintable(QStringLiteral("a hand moving the motor fader from the master left it at %1")
                            .arg(iom->grandMasterValue())));
    QVERIFY(fp.raw(QByteArray::fromHex("906800")));
    QVERIFY(!desk->grandMasterWaiting());

    // No feedback line: the motor is not sent, and a fader far from the master waits.
    QVERIFY(iom->setOutputPatch(0, KOutputNone, QString(), 0, true));
    settle();
    desk->rearmGrandMaster();
    now += 2000;
    QVERIFY(fp.raw(fp2Bend(40)));
    QCOMPARE(int(iom->grandMasterValue()), 190);
    QVERIFY(desk->grandMasterWaiting());
}

/* The motor was sent the master, but the hand's first value is far from
   it: the motor did not get there (a closed line, a hand holding the fader
   elsewhere). The Grand Master does not jump to it; it waits to pick up. */
void SurfaceSim_Test::theFaderPortsFirstValueFarFromTheMasterWaits()
{
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("PreSonus-FaderPort-2.qxi")) != nullptr);
    SimMidiDevice fp(m_doc, m_stub, QStringLiteral("PreSonus FP2"), 0, QStringLiteral("PreSonus FaderPort 2"));
    QVERIFY2(fp.plug(), qPrintable(fp.lastError()));
    DeskRecord *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    desk->rebind();
    QTRY_VERIFY(desk->isLive(DeskRecord::GrandMaster));
    qint64 now = 10000;
    desk->setClock([&now]() { return now; });
    iom->setGrandMasterValue(128);
    settle();
    m_stub->m_feedback.clear();
    desk->rearmGrandMaster();
    QVERIFY(m_stub->m_feedback.contains(qMakePair(quint32(513), uchar(128))));
    now += 2000;
    QVERIFY(fp.raw(QByteArray::fromHex("90687f")));
    QVERIFY(fp.raw(fp2Bend(60)));              // 26 % below the master: not where the motor put it
    QVERIFY2(int(iom->grandMasterValue()) == 128,
             qPrintable(QStringLiteral("the master jumped to a fader far from it: %1").arg(iom->grandMasterValue())));
    QVERIFY(desk->grandMasterWaiting());
    QVERIFY(fp.raw(fp2Bend(90)));
    QCOMPARE(int(iom->grandMasterValue()), 128);
    // Brought up to the master: it picks up, as ever.
    QVERIFY(fp.raw(fp2Bend(140)));
    QCOMPARE(int(iom->grandMasterValue()), 140);
}

/* Bench 9 (build 5414): the FaderPort's feedback came up and its fader went
   to the top with the master at 50 %; set somewhere, unplugged, moved and
   plugged back, it stayed where the hand left it. A board that has just
   powered up drives its own fader and drops what it is sent meanwhile: the
   one motor message the app sent at once was lost. The board is sent the
   master again once it has settled -- after a plug and after a replug --
   and never while a hand is on it. */
void SurfaceSim_Test::theFaderPortsMotorIsSentTheMasterAgainOnceItSettles()
{
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("PreSonus-FaderPort-2.qxi")) != nullptr);
    SimMidiDevice fp(m_doc, m_stub, QStringLiteral("PreSonus FP2"), 0, QStringLiteral("PreSonus FaderPort 2"));
    DeskRecord *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    iom->setGrandMasterValue(128);
    QVERIFY2(fp.plug(), qPrintable(fp.lastError()));
    desk->rebind();
    QTRY_VERIFY(desk->isLive(DeskRecord::GrandMaster));
    QCOMPARE(desk->binding(DeskRecord::GrandMaster).channel, 513u);
    auto motor = [this]() {
        QList<int> out;
        for (const auto &f : std::as_const(m_stub->m_feedback))
            if (f.first == 513u)
                out << int(f.second);
        return out;
    };
    // Plugged: whatever went at once, the master goes again once the board has settled.
    QTest::qWait(100);
    m_stub->m_feedback.clear();         // what the board dropped while it powered up
    QTRY_VERIFY2_WITH_TIMEOUT(motor().contains(128),
                              "the FaderPort was sent the master only as it powered up, never again", 4000);
    QVERIFY(m_doc->surfaceSetup()->boardLog()->text(0).contains(QStringLiteral("Motor sent again")));

    // Unplugged, the master moved meanwhile, plugged back: the master again once it settled.
    QVERIFY(fp.unplug());
    iom->setGrandMasterValue(60);
    QVERIFY(fp.replug());
    QTRY_VERIFY(desk->isLive(DeskRecord::GrandMaster));
    QTest::qWait(100);
    m_stub->m_feedback.clear();
    QTRY_VERIFY2_WITH_TIMEOUT(motor().contains(60),
                              "the FaderPort plugged back was sent the master only as it powered up", 4000);

    // A hand on it when the board settles: nothing is sent against it.
    QVERIFY(fp.unplug());
    QVERIFY(fp.replug());
    QTRY_VERIFY(desk->isLive(DeskRecord::GrandMaster));
    QTest::qWait(100);
    QVERIFY(fp.raw(QByteArray::fromHex("90687f")));
    m_stub->m_feedback.clear();
    QTest::qWait(2000);
    QVERIFY2(motor().isEmpty(), "the motor was driven with the hand on it");
    QVERIFY(fp.raw(QByteArray::fromHex("906800")));
}

/* The FaderPort's feedback patched to a line whose port is closed (the
   board replugged and its output not reopened): the motor message goes
   nowhere, though the send "succeeds". The fader is where the hand left
   it; its value does not move the master. */
void SurfaceSim_Test::aMotorSentToAClosedLineDoesNotPickUp()
{
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("PreSonus-FaderPort-2.qxi")) != nullptr);
    SimMidiDevice fp(m_doc, m_stub, QStringLiteral("PreSonus FP2"), 0, QStringLiteral("PreSonus FaderPort 2"));
    QVERIFY2(fp.plug(), qPrintable(fp.lastError()));
    DeskRecord *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    desk->rebind();
    QTRY_VERIFY(desk->isLive(DeskRecord::GrandMaster));
    qint64 now = 10000;
    desk->setClock([&now]() { return now; });
    iom->setGrandMasterValue(200);
    settle();
    // Its feedback on a line of the plugin with no port of its own open.
    m_stub->m_lineNames << QStringLiteral("(closed)");
    const quint32 closed = quint32(m_stub->m_lineNames.size() - 1);
    QVERIFY(iom->setOutputPatch(0, m_stub->name(), QStringLiteral("(closed)"), closed, true));
    settle();
    m_stub->m_feedback.clear();
    desk->rearmGrandMaster();
    QVERIFY(!m_stub->m_feedback.isEmpty());     // "sent"
    now += 2000;
    QVERIFY(fp.raw(QByteArray::fromHex("90687f")));
    QVERIFY(fp.raw(fp2Bend(40)));
    QVERIFY2(int(iom->grandMasterValue()) == 200,
             qPrintable(QStringLiteral("a motor sent to a closed line let the fader at 40 take the master: %1")
                            .arg(iom->grandMasterValue())));
}

/* The iCON P1-M: the Grand Master is fader 8 only while its Master key is
   lit. With Master dark the board ignores the motor message for the
   master fader; when Master is pressed later, fader 8 speaks from where
   group 8 left it. The master never jumps there. */
void SurfaceSim_Test::theP1mMasterOffNeverJumpsTheGrandMaster()
{
    loadAllProfiles(m_doc);
    SimMidiDevice p1m(m_doc, m_stub, kP1mPorts.first(), 0, QStringLiteral("iCON P1-M"));
    QVERIFY2(p1m.plug(), qPrintable(p1m.lastError()));
    DeskRecord *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(deskOn(m_doc, DeskRecord::GrandMaster, 0, kP1mPorts.first(), kP1mMaster));
    QVERIFY(iom->faderFact(0, kP1mMaster) == FaderFact::Motorised);
    qint64 now = 10000;
    desk->setClock([&now]() { return now; });
    iom->setGrandMasterValue(200);
    settle();
    m_stub->m_feedback.clear();
    desk->rearmGrandMaster();                   // a load, Master dark: the motor message is ignored
    QVERIFY(m_stub->m_feedback.contains(qMakePair(kP1mMaster, uchar(200))));
    now += 2000;
    // Master pressed: fader 8, at group 8's 60, now speaks as the master fader (touch, then its value).
    QVERIFY(p1m.noteOn(1, 112, 127));
    QVERIFY(p1m.raw(p1mFader(9, 60)));
    QVERIFY2(int(iom->grandMasterValue()) == 200,
             qPrintable(QStringLiteral("the master dropped to fader 8's group position: %1").arg(iom->grandMasterValue())));
    QVERIFY(p1m.raw(p1mFader(9, 64)));
    QCOMPARE(int(iom->grandMasterValue()), 200);
}

/* Bench 5414 (the iCON P1-M on dink): "If I move the fader it will bump
   it back a few steps because that's when it was last read." A hand on
   the master fader is never sent a motor message: not in a pause of a
   slow move (the settle ran out while the touch was on fader 8's note),
   not when the master's change signal comes late, and never its own value
   back. Something else moving the master is still followed. */
void SurfaceSim_Test::theP1mHandOnTheMasterIsNeverFought()
{
    loadAllProfiles(m_doc);
    SimMidiDevice p1m(m_doc, m_stub, kP1mPorts.first(), 0, QStringLiteral("iCON P1-M"));
    QVERIFY2(p1m.plug(), qPrintable(p1m.lastError()));
    DeskRecord *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(deskOn(m_doc, DeskRecord::GrandMaster, 0, kP1mPorts.first(), kP1mMaster));
    QVERIFY(iom->faderFact(0, kP1mMaster) == FaderFact::Motorised);
    desk->setGrandMasterSettleMs(20);
    qint64 now = 10000;
    desk->setClock([&now]() { return now; });
    iom->setGrandMasterValue(100);
    settle();
    desk->rearmGrandMaster();
    now += 2000;
    auto motor = [this]() {
        QList<int> out;
        for (const auto &f : std::as_const(m_stub->m_feedback))
            if (f.first == kP1mMaster)
                out << f.second;
        return out;
    };

    for (int touchNote : { 111, 112 })
    {
        // Touched (fader 8's note or the master's), moved, a pause, moved on.
        m_stub->m_feedback.clear();
        QVERIFY(p1m.noteOn(1, touchNote, 127));
        const int from = int(iom->grandMasterValue());
        for (int v = from; v <= from + 20; v += 4)
            QVERIFY(p1m.raw(p1mFader(9, v)));
        QTest::qWait(80);                       // a pause, the hand still on it
        settle();
        emit iom->grandMasterValueChanged(uchar(from));    // a late change signal
        for (int v = from + 24; v <= from + 40; v += 4)
            QVERIFY(p1m.raw(p1mFader(9, v)));
        QTest::qWait(80);
        settle();
        QCOMPARE(int(iom->grandMasterValue()), from + 40);
        QVERIFY2(motor().isEmpty(),
                 qPrintable(QStringLiteral("touch note %1: the motor was sent %2 while the hand was on it")
                                .arg(touchNote).arg(QString::number(motor().value(0)))));
        // Let go: sent where the hand left it, nothing older.
        QVERIFY(p1m.noteOn(1, touchNote, 0));
        settle();
        QCOMPARE(motor(), QList<int>({ from + 40 }));
    }

    // No touch heard (a board whose sensor says nothing): a burst, a pause, more.
    m_stub->m_feedback.clear();
    const int from = int(iom->grandMasterValue());
    for (int v = from + 2; v <= from + 20; v += 6)
        QVERIFY(p1m.raw(p1mFader(9, v)));
    emit iom->grandMasterValueChanged(uchar(from));        // late, mid-burst
    QTest::qWait(80);
    settle();
    for (int v = from + 26; v <= from + 44; v += 6)
        QVERIFY(p1m.raw(p1mFader(9, v)));
    QTest::qWait(80);
    settle();
    QCOMPARE(int(iom->grandMasterValue()), from + 44);
    QVERIFY2(motor().isEmpty(),
             qPrintable(QStringLiteral("the fader was sent its own value back: %1").arg(QString::number(motor().value(0)))));

    // The footer moves the master while the hand is on it: sent once the hand is still.
    QVERIFY(p1m.raw(p1mFader(9, from + 46)));
    iom->setGrandMasterValue(50);
    settle();
    QVERIFY(motor().isEmpty());
    QTest::qWait(80);
    settle();
    QCOMPARE(motor(), QList<int>({ 50 }));
    // ... and at once with no hand on it.
    m_stub->m_feedback.clear();
    iom->setGrandMasterValue(70);
    settle();
    QCOMPARE(motor(), QList<int>({ 70 }));
}

/* Review B1: on the P1-M PLAY sits between STOP (x 15.33) and RECORD (x
   17.05). A middle finger catching it as the hand lands on the chord or
   lifts off it must not release the stop just made. */
void SurfaceSim_Test::theP1mStopIsNotReleasedByAFingerOnPlay()
{
    const quint32 u = plugP1m(m_doc, m_stub, 3);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice p1m(m_doc, m_stub, kP1mPorts.first(), u, QStringLiteral("iCON P1-M"));
    DeskRecord *desk = m_doc->deskRecord();
    qint64 now = 50000;
    desk->setClock([&now]() { return now; });
    QList<int> commands;
    ShowControl *sc = m_doc->showControl();
    sc->setGoGuardMs(0);
    sc->setRunHandler([&commands, sc](const ShowControl::Request &r, ShowControl::Route) {
        commands << int(r.command);
        return r.command == ShowControl::AllOff ? sc->execute(r) : true;
    });
    auto gos = [&commands]() { return int(commands.count(int(ShowControl::Go))); };
    QSignalSpy refused(desk, &DeskRecord::refused);
    const QString letGo = QStringLiteral("Let go of STOP + RECORD, then press PLAY.");

    QVERIFY(p1m.press(QStringLiteral("Stop")));
    QVERIFY(p1m.press(QStringLiteral("Record")));
    settle();
    QVERIFY(m_doc->outputRuleKeeper()->emergencyStopped());
    // PLAY caught while both are held: nothing released.
    QVERIFY(p1m.tap(QStringLiteral("Play")));
    settle();
    QCOMPARE(gos(), 0);
    QVERIFY(m_doc->outputRuleKeeper()->emergencyStopped());
    QVERIFY(!refused.isEmpty());
    QCOMPARE(refused.last().first().toString(), letGo);
    // One key let go, PLAY caught as the hand lifts: still nothing.
    QVERIFY(p1m.release(QStringLiteral("Record")));
    QVERIFY(p1m.tap(QStringLiteral("Play")));
    settle();
    QCOMPARE(gos(), 0);
    QVERIFY(p1m.release(QStringLiteral("Stop")));
    // 100 ms after the hand left the chord: still nothing.
    now += 100;
    refused.clear();
    QVERIFY(p1m.tap(QStringLiteral("Play")));
    settle();
    QCOMPARE(gos(), 0);
    QVERIFY(m_doc->outputRuleKeeper()->emergencyStopped());
    QCOMPARE(refused.count(), 1);
    QCOMPARE(refused.last().first().toString(), letGo);
    // 600 ms after: PLAY releases (the GO reaches the run).
    now += 500;
    QVERIFY(p1m.tap(QStringLiteral("Play")));
    settle();
    QCOMPARE(gos(), 1);
}

/* Review S1, S3. */
void SurfaceSim_Test::theGrandMasterTouchIsItsOwnFaders()
{
    loadAllProfiles(m_doc);
    SimMidiDevice p1m(m_doc, m_stub, kP1mPorts.first(), 0, QStringLiteral("iCON P1-M"));
    QVERIFY2(p1m.plug(), qPrintable(p1m.lastError()));
    DeskRecord *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    SurfaceBoardLog *log = m_doc->surfaceSetup()->boardLog();
    QVERIFY(deskOn(m_doc, DeskRecord::GrandMaster, 0, kP1mPorts.first(), kP1mMaster));
    desk->setGrandMasterSettleMs(20);
    qint64 now = 10000;
    desk->setClock([&now]() { return now; });
    iom->setGrandMasterValue(100);
    settle();
    desk->rearmGrandMaster();
    now += 2000;
    auto sentTo = [this](quint32 ch) {
        QList<int> out;
        for (const auto &f : std::as_const(m_stub->m_feedback))
            if (f.first == ch)
                out << f.second;
        return out;
    };

    // S3: Master dark, fader 8 touched and let go as group 8: no GM motor, no log line.
    m_stub->m_feedback.clear();
    log->clear(0);
    QVERIFY(p1m.noteOn(1, 111, 127));
    QVERIFY(p1m.noteOn(1, 111, 0));
    settle();
    QVERIFY2(sentTo(kP1mMaster).isEmpty(), "a touch of fader 8 as group 8 sent the GM motor");
    QVERIFY2(!log->text(0).contains(QStringLiteral("Motor fader sent to the Grand Master")), qPrintable(log->text(0)));
    // ... but a fade while touched is sent at the touch-off.
    QVERIFY(p1m.noteOn(1, 112, 127));
    iom->setGrandMasterValue(120);
    settle();
    QVERIFY(sentTo(kP1mMaster).isEmpty());
    QVERIFY(p1m.noteOn(1, 112, 0));
    settle();
    QCOMPARE(sentTo(kP1mMaster), QList<int>({ 120 }));

    // S1: the Grand Master learned on fader 1: its touch is fader 1's (note 104), not the master's.
    QVERIFY(deskOn(m_doc, DeskRecord::GrandMaster, 0, kP1mPorts.first(), kP1mFader1));
    QVERIFY(iom->faderFact(0, kP1mFader1) == FaderFact::Motorised);
    settle();
    m_stub->m_feedback.clear();
    QVERIFY(p1m.noteOn(1, 112, 127));          // the master fader's touch: not this fader
    iom->setGrandMasterValue(140);
    settle();
    QCOMPARE(sentTo(kP1mFader1), QList<int>({ 140 }));
    QVERIFY(p1m.noteOn(1, 112, 0));
    m_stub->m_feedback.clear();
    QVERIFY(p1m.noteOn(1, 104, 127));          // fader 1's own touch: held
    iom->setGrandMasterValue(160);
    settle();
    QVERIFY2(sentTo(kP1mFader1).isEmpty(), "the motor was sent while fader 1 was touched");
    QVERIFY(p1m.noteOn(1, 104, 0));
    settle();
    QCOMPARE(sentTo(kP1mFader1), QList<int>({ 160 }));
}

/* Review S2. */
void SurfaceSim_Test::aLostGrandMasterTouchLetsTheMotorGo()
{
    loadAllProfiles(m_doc);
    SimMidiDevice p1m(m_doc, m_stub, kP1mPorts.first(), 0, QStringLiteral("iCON P1-M"));
    QVERIFY2(p1m.plug(), qPrintable(p1m.lastError()));
    DeskRecord *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    SurfaceSetup *ss = m_doc->surfaceSetup();
    QVERIFY(deskOn(m_doc, DeskRecord::GrandMaster, 0, kP1mPorts.first(), kP1mMaster));
    desk->setGrandMasterTouchExpiryMs(300);
    qint64 now = 10000;
    desk->setClock([&now]() { return now; });
    iom->setGrandMasterValue(100);
    settle();
    desk->rearmGrandMaster();
    now += 2000;
    auto sentToMaster = [this]() {
        QList<int> out;
        for (const auto &f : std::as_const(m_stub->m_feedback))
            if (f.first == kP1mMaster)
                out << f.second;
        return out;
    };

    // A hand on it: Send to Board Again sends no GM motor, and says so.
    QVERIFY(p1m.noteOn(1, 112, 127));
    QVERIFY(desk->grandMasterHandOn());
    QVERIFY2(ss->sendAgainText(0).contains(QStringLiteral("Grand Master's motor: not sent, a hand is on it")),
             qPrintable(ss->sendAgainText(0)));
    m_stub->m_feedback.clear();
    QVERIFY(ss->sendToBoardAgain(0, QStringLiteral("a test")));
    settle();
    QVERIFY2(sentToMaster().isEmpty(), "Send to Board Again drove the GM motor under the hand");
    QVERIFY2(ss->boardLog()->text(0).contains(QStringLiteral("Grand Master's motor: not sent, a hand is on it")),
             qPrintable(ss->boardLog()->text(0)));

    // The touch-off is lost: the motor is held only until the expiry.
    iom->setGrandMasterValue(90);
    settle();
    QVERIFY(sentToMaster().isEmpty());
    now += 400;                                 // no fader value for longer than the expiry
    QTRY_VERIFY_WITH_TIMEOUT(!desk->grandMasterHandOn(), 2000);
    settle();
    QVERIFY2(sentToMaster().contains(90), "the motor was not sent the master after the touch expired");
    m_stub->m_feedback.clear();
    iom->setGrandMasterValue(60);
    settle();
    QCOMPARE(sentToMaster(), QList<int>({ 60 }));
    QVERIFY(ss->sendAgainText(0).contains(QStringLiteral("the Grand Master's motor"))
            && !ss->sendAgainText(0).contains(QStringLiteral("not sent")));
}

/* A motor fader with no touch sensor (the BCF2000), its hand resting on it
   far from the master: refused; 150 ms later the hand is taken for gone
   and the motor sent the master -- against the hand. The next nudge must
   not move the master. */
void SurfaceSim_Test::aRestingHandOnANoTouchMotorFaderNeverJumps()
{
    QLCInputProfile *bcf = mapProfile(m_doc, profileDir() + QStringLiteral("Behringer-BCF2000.qxi"));
    QVERIFY(bcf != nullptr);
    SimMidiDevice dev(m_doc, m_stub, QStringLiteral("BCF2000"), 0, bcf->name());
    QVERIFY2(dev.plug(), qPrintable(dev.lastError()));
    DeskRecord *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(deskOn(m_doc, DeskRecord::GrandMaster, 0, QStringLiteral("BCF2000"), 81));
    QVERIFY(iom->faderFact(0, 81) == FaderFact::Motorised);
    desk->setGrandMasterSettleMs(20);
    qint64 now = 10000;
    desk->setClock([&now]() { return now; });
    iom->setGrandMasterValue(200);
    settle();
    m_stub->m_feedback.clear();
    desk->rearmGrandMaster();
    QVERIFY(m_stub->m_feedback.contains(qMakePair(quint32(81), uchar(200))));
    now += 2000;
    QVERIFY(dev.cc(1, 81, 30));                 // 60 on the master's scale: a hand resting there
    QCOMPARE(int(iom->grandMasterValue()), 200);
    m_stub->m_feedback.clear();
    QTest::qWait(80);                           // past the settle: the motor sent against the hand
    settle();
    QVERIFY(m_stub->m_feedback.contains(qMakePair(quint32(81), uchar(200))));
    QVERIFY(dev.cc(1, 81, 31));                 // the hand nudges it
    QVERIFY2(int(iom->grandMasterValue()) == 200,
             qPrintable(QStringLiteral("a nudge of a resting hand moved the master to %1").arg(iom->grandMasterValue())));
}

/* The FaderPort 2's fader, as the hand moves it with the app running on
   its own (a real MasterTimer, the universes' threads flushing the input
   each frame; nothing taken by hand): a fast burst of pitch bends, then
   silence. The last one is the master within a frame or two -- not when
   the next message comes (the bench, build 5368: "the GM doesn't pick up
   the change till I move it again"). */
void SurfaceSim_Test::theFaderPortsLastFaderValueReachesTheMaster()
{
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("PreSonus-FaderPort-2.qxi")) != nullptr);
    SimMidiDevice fp(m_doc, m_stub, QStringLiteral("PreSonus FP2"), 0, QStringLiteral("PreSonus FaderPort 2"));
    QVERIFY2(fp.plug(), qPrintable(fp.lastError()));
    DeskRecord *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    desk->rebind();
    QTRY_VERIFY(desk->isLive(DeskRecord::GrandMaster));
    QCOMPARE(desk->binding(DeskRecord::GrandMaster).channel, 513u);
    qint64 now = 10000;
    desk->setClock([&now]() { return now; });
    desk->rearmGrandMaster();
    now += 2000;                                // past the replug's dump window
    iom->setGrandMasterValue(128);
    settle();

    const auto bend = fp2Bend;
    // Touched, at the master: picked up.
    QVERIFY(fp.raw(QByteArray::fromHex("90687f") + bend(128)));
    QCOMPARE(int(iom->grandMasterValue()), 128);

    iom->startUniverses();
    m_doc->masterTimer()->start();
    QTest::qWait(60);

    struct Stop
    {
        Doc *doc;
        ~Stop() { doc->masterTimer()->stop(); }
    } stop{ m_doc };

    // Up: a burst faster than a frame, then the hand stops (still touching).
    QByteArray burst;
    for (int v = 130; v <= 200; v += 7)
        burst += bend(v);
    burst += bend(203);
    QVERIFY(fp.arrive(burst));
    const int tick = int(MasterTimer::tick());
    QTRY_COMPARE_WITH_TIMEOUT(int(iom->grandMasterValue()), 203, tick * 4);

    // Down, then let go: the release note after the last bend.
    burst.clear();
    for (int v = 190; v >= 90; v -= 11)
        burst += bend(v);
    burst += bend(77);
    QVERIFY(fp.arrive(burst));
    QTRY_COMPARE_WITH_TIMEOUT(int(iom->grandMasterValue()), 77, tick * 4);
    QVERIFY(fp.arrive(QByteArray::fromHex("906800")));
    QTest::qWait(tick * 4);
    QCOMPARE(int(iom->grandMasterValue()), 77);

    // A single small move, alone (one message, no burst): it lands too.
    QVERIFY(fp.arrive(QByteArray::fromHex("90687f") + bend(80)));
    QTRY_COMPARE_WITH_TIMEOUT(int(iom->grandMasterValue()), 80, tick * 4);
}

/* The FaderPort 2's Shift with the app running on its own frames (nothing
   flushed by hand): held as soon as it is pressed, with no other message
   after it, and its lamp lit while it is held -- the board lights nothing
   of its own (the bench, build 5368: "shift never lights when selecting
   it"). Then Shift+Stop, each message on its own, stops. */
void SurfaceSim_Test::theFaderPortsShiftLightsAndIsHeldAtOnce()
{
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("PreSonus-FaderPort-2.qxi")) != nullptr);
    SimMidiDevice fp(m_doc, m_stub, QStringLiteral("PreSonus FP2"), 0, QStringLiteral("PreSonus FaderPort 2"));
    QVERIFY2(fp.plug(), qPrintable(fp.lastError()));
    DeskRecord *desk = m_doc->deskRecord();
    desk->rebind();
    QTRY_VERIFY(desk->isLive(DeskRecord::Stop));
    QCOMPARE(SurfaceLayout::forProfile(QStringLiteral("PreSonus FaderPort 2")).shiftChannel(), 198u);
    QSignalSpy fired(desk, &DeskRecord::fired);

    m_doc->inputOutputMap()->startUniverses();
    m_doc->masterTimer()->start();
    struct Stop
    {
        Doc *doc;
        ~Stop() { doc->masterTimer()->stop(); }
    } stop{ m_doc };
    QTest::qWait(60);
    const int tick = int(MasterTimer::tick());
    auto lamp = [this]() {
        for (int i = int(m_stub->m_feedback.size()) - 1; i >= 0; --i)
            if (m_stub->m_feedback.at(i).first == 198u)
                return int(m_stub->m_feedback.at(i).second);
        return -1;
    };
    m_stub->m_feedback.clear();

    // Shift down (note 0x46), and nothing after it.
    QVERIFY(fp.arrive(QByteArray::fromHex("90467f")));
    QTRY_VERIFY_WITH_TIMEOUT(desk->shiftHeld(0), tick * 5);
    QCOMPARE(lamp(), 127);
    // Up: dark again.
    QVERIFY(fp.arrive(QByteArray::fromHex("904600")));
    QTRY_VERIFY_WITH_TIMEOUT(!desk->shiftHeld(0), tick * 5);
    QCOMPARE(lamp(), 0);

    // Shift held, then Stop pressed and let go, each a moment apart, then Shift let go.
    QVERIFY(fp.arrive(QByteArray::fromHex("90467f")));
    QTest::qWait(tick * 3);
    QVERIFY(fp.arrive(QByteArray::fromHex("905d7f")));
    QTRY_VERIFY_WITH_TIMEOUT(m_doc->outputRuleKeeper()->emergencyStopped(), tick * 5);
    QVERIFY(fp.arrive(QByteArray::fromHex("905d00")));
    QVERIFY(fp.arrive(QByteArray::fromHex("904600")));
    QTRY_VERIFY_WITH_TIMEOUT(!desk->shiftHeld(0), tick * 5);
    QCOMPARE(fired.count(), 1);
}

/* The review of the FaderPort fix: the Shift lamp is the FaderPort's need, not every
   board's. The APC64 lights its own Shift: pressing it sends nothing. */
void SurfaceSim_Test::onlyABoardThatAsksHasItsShiftLit()
{
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("Akai-APC64.qxi")) != nullptr);
    SimMidiDevice apc64(m_doc, m_stub, QStringLiteral("APC64 DAW"), 0, QStringLiteral("Akai APC64"));
    QVERIFY2(apc64.plug(), qPrintable(apc64.lastError()));
    DeskRecord *desk = m_doc->deskRecord();
    desk->rebind();
    QTRY_VERIFY(desk->isLive(DeskRecord::Stop));
    QCOMPARE(SurfaceLayout::forProfile(QStringLiteral("Akai APC64")).shiftChannel(), 248u);
    m_stub->m_feedback.clear();
    QVERIFY(apc64.raw(QByteArray::fromHex("90787f")));
    QVERIFY(desk->shiftHeld(0));
    QVERIFY(apc64.raw(QByteArray::fromHex("907800")));
    for (const auto &f : std::as_const(m_stub->m_feedback))
        QVERIFY2(f.first != 248u, "the APC64's Shift was lit by the app");
}

/* The FaderPort's Shift lamp goes out however Shift stops being held: let
   go while a controller's setup held the board's lights (out when the
   setup lets go), let go after the desk's roles were cleared, and the
   board found again (a replug) with Shift still down. */
void SurfaceSim_Test::theFaderPortsShiftLampNeverStaysLit()
{
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("PreSonus-FaderPort-2.qxi")) != nullptr);
    SimMidiDevice fp(m_doc, m_stub, QStringLiteral("PreSonus FP2"), 0, QStringLiteral("PreSonus FaderPort 2"));
    QVERIFY2(fp.plug(), qPrintable(fp.lastError()));
    DeskRecord *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    desk->rebind();
    QTRY_VERIFY(desk->isLive(DeskRecord::Stop));
    auto lamp = [this]() {
        for (int i = int(m_stub->m_feedback.size()) - 1; i >= 0; --i)
            if (m_stub->m_feedback.at(i).first == 198u)
                return int(m_stub->m_feedback.at(i).second);
        return -1;
    };

    // Let go while a setup holds the lights: out when it lets go.
    m_stub->m_feedback.clear();
    QVERIFY(fp.raw(QByteArray::fromHex("90467f")));
    QCOMPARE(lamp(), 127);
    iom->setSetupListening(0);
    QVERIFY(fp.raw(QByteArray::fromHex("904600")));
    iom->setSetupListening(UINT_MAX);
    settle();
    QVERIFY2(lamp() == 0, qPrintable(QStringLiteral("Shift lamp left at %1 after the setup let go").arg(lamp())));

    // The board found again with Shift down: out.
    m_stub->m_feedback.clear();
    QVERIFY(fp.raw(QByteArray::fromHex("90467f")));
    QCOMPARE(lamp(), 127);
    emit iom->inputDeviceConnected(0, iom->inputPatch(0)->pluginName(), iom->inputPatch(0)->inputName());
    settle();
    QVERIFY2(lamp() == 0, qPrintable(QStringLiteral("Shift lamp left at %1 after the board was found again").arg(lamp())));
    QVERIFY(fp.raw(QByteArray::fromHex("904600")));

    // Held, the desk's roles cleared, then let go: out.
    m_stub->m_feedback.clear();
    QVERIFY(fp.raw(QByteArray::fromHex("90467f")));
    QCOMPARE(lamp(), 127);
    for (DeskRecord::Role r : DeskRecord::roles())
        desk->setBinding(r, DeskRecord::Binding());
    QVERIFY(!desk->anySet());
    QVERIFY(fp.raw(QByteArray::fromHex("904600")));
    settle();
    QVERIFY2(lamp() == 0, qPrintable(QStringLiteral("Shift lamp left at %1 with the roles cleared").arg(lamp())));
}

void SurfaceSim_Test::theBoardLogSaysWhatTheBoardSentAndWasSent()
{
    const QString fp = QStringLiteral("PreSonus FaderPort 2");
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("PreSonus-FaderPort-2.qxi")) != nullptr);
    SimMidiDevice board(m_doc, m_stub, QStringLiteral("PreSonus FP2"), 0, fp);
    QVERIFY2(board.plug(), qPrintable(board.lastError()));
    SurfaceBoardLog *log = m_doc->surfaceSetup()->boardLog();
    log->clear(0);
    // The fader moved: three steps, each one (not one per frame).
    QVERIFY(board.raw(QByteArray::fromHex("e0005a")));
    QVERIFY(board.raw(QByteArray::fromHex("e0005b")));
    QVERIFY(board.raw(QByteArray::fromHex("e0405c")));
    // Shift held, then Stop.
    QVERIFY(board.raw(QByteArray::fromHex("90467f")));
    QVERIFY(board.raw(QByteArray::fromHex("905d7f")));
    settle();
    int bends = 0;
    for (const SurfaceBoardLog::Entry &e : log->entries(0))
        if (e.dir == SurfaceBoardLog::In && e.text.contains("Pitch bend") && e.text.contains("(Fader)"))
            ++bends;
    QCOMPARE(bends, 3);
    const QString text = log->text(0);
    QVERIFY2(text.contains("Input: PreSonus FP2"), qPrintable(text));
    QVERIFY2(text.contains("Profile: PreSonus FaderPort 2"), qPrintable(text));
    QVERIFY2(text.contains(QRegularExpression("IN +90 46 7F +Note 70 on, ch 1, velocity 127 \\(Shift\\)")), qPrintable(text));
    QVERIFY2(text.contains("Note 93 on, ch 1, velocity 127 (Stop)"), qPrintable(text));
    // A lamp out: its bytes as the plugin sends them.
    QVERIFY(m_doc->inputOutputMap()->sendFeedBack(0, 222, 255, QVariant()));
    QVERIFY2(log->text(0).contains(QRegularExpression("OUT +90 5E 7F +Note 94 on, ch 1, velocity 127 \\(Play\\)")),
             qPrintable(log->text(0)));
    // The motor fader sent to the Grand Master: an out line, and the why.
    QVERIFY(m_doc->inputOutputMap()->sendFeedBack(0, 513, 128, QVariant()));
    QVERIFY2(log->text(0).contains("Pitch bend, ch 1 = 8192 of 16383 (Fader)"), qPrintable(log->text(0)));
    // Timestamped "HH:mm:ss.zzz".
    QVERIFY(QRegularExpression("\\n\\d\\d:\\d\\d:\\d\\d\\.\\d\\d\\d  IN ").match(text).hasMatch());
    // The last 500 only.
    for (int i = 0; i < 700; ++i)
        log->note(0, QString::number(i));
    QCOMPARE(log->entries(0).size(), SurfaceBoardLog::kSize);
    QCOMPARE(log->entries(0).last().text, QString("699"));
}

void SurfaceSim_Test::theInitGoesAgainOnceThePortHasSettled()
{
    const QString apc = QStringLiteral("Akai APC40 mkII");
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("Akai-APC40-mkII.qxi")) != nullptr);
    m_doc->surfaceSetup()->setInitAgainDelay(10);
    m_stub->m_acceptShowControl = true;
    m_stub->m_showControlSent.clear();
    const QString ableton = QStringLiteral("f0 47 7f 29 60 00 04 41 09 00 05 f7");
    auto sends = [this, &ableton]() {
        int n = 0;
        for (const auto &m : std::as_const(m_stub->m_showControlSent))
            n += hex(m.second) == ableton ? 1 : 0;
        return n;
    };
    SimMidiDevice board(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, apc);
    QVERIFY2(board.plug(), qPrintable(board.lastError()));
    /* On the patch, then once more when the port has settled. The second may
       already be out by the time plug() returns (10 ms here, on a loaded
       machine): count both, never "one more than now". */
    QVERIFY(sends() >= 1);
    QTRY_VERIFY(sends() >= 2);
    // Never a third: one on the patch, one once settled (a double init is caught).
    QTest::qWait(100);
    QCOMPARE(sends(), 2);
    // Each went to its own port, and the log says so.
    for (const auto &m : std::as_const(m_stub->m_showControlSent))
        if (hex(m.second) == ableton)
            QCOMPARE(int(m.first), board.line());
    const QString log = m_doc->surfaceSetup()->boardLog()->text(0);
    QVERIFY2(log.contains("Init (Ableton mode), on patch") && log.contains("again, after its port opened"),
             qPrintable(log));
    m_doc->surfaceSetup()->setInitAgainDelay(600);
    m_stub->m_acceptShowControl = false;
}

void SurfaceSim_Test::theLampTestLightsEveryLampThenGivesThemBack()
{
    const QString maize = QStringLiteral("MaizeDMX Playback Controller");
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("MaizeDMX-Playback-Controller.qxi")) != nullptr);
    SimMidiDevice board(m_doc, m_stub, QStringLiteral("USB2.0-MIDI Port 1"), 0, maize);
    QVERIFY2(board.plug(), qPrintable(board.lastError()));
    SurfaceSetup *ss = m_doc->surfaceSetup();
    const QList<quint32> lamps = ss->lampChannels(0);
    QVERIFY(lamps.contains(128 + 14));      // GO's lamp
    QVERIFY(lamps.contains(173));           // LED 1
    ss->setLampTestStepMs(1);
    m_stub->m_feedback.clear();
    QSignalSpy released(m_doc->inputOutputMap(), &InputOutputMap::boardLampsReleased);
    QString why;
    QVERIFY2(ss->startLampTest(0, &why), qPrintable(why));
    QTRY_VERIFY(!ss->lampTestRunning());
    // Each lamp lit (the profile's 127, sent as 255), and all let go after.
    QSet<quint32> lit;
    for (const auto &f : std::as_const(m_stub->m_feedback))
        if (f.second == 255)
            lit.insert(f.first);
    for (quint32 ch : lamps)
        QVERIFY2(lit.contains(ch), qPrintable(QString::number(ch)));
    QVERIFY(released.count() >= 1);
    QVERIFY(!m_doc->inputOutputMap()->isSetupHeld(0));
    // No feedback line: said, nothing sent.
    QVERIFY(m_doc->inputOutputMap()->setOutputPatch(0, KOutputNone, QString(), 0, true));
    QVERIFY(!ss->startLampTest(0, &why));
    QVERIFY2(why.contains("no feedback line"), qPrintable(why));
    ss->setLampTestStepMs(250);
}

void SurfaceSim_Test::aBoardWithParenthesesKeepsItsRoles()
{
    QSettings().remove(DeskRecord::settingsGroup());
    // As the MIDI plugin: its identity is "midi:<port>".
    m_stub->m_nameOverride = QStringLiteral("MIDI");
    const QString name = QStringLiteral("APC64 DAW (APC64)");
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("Akai-APC64.qxi")) != nullptr);
    {
        SimMidiDevice board(m_doc, m_stub, name, 0, QStringLiteral("Akai APC64"));
        QVERIFY2(board.plug(), qPrintable(board.lastError()));
        DeskRecord *desk = m_doc->deskRecord();
        QTRY_VERIFY(desk->isSet(DeskRecord::Stop));
        QCOMPARE(desk->binding(DeskRecord::Stop).identity, QString("midi:APC64 DAW (APC64)"));
        QVERIFY(desk->isLive(DeskRecord::Stop));
        QVERIFY(desk->seededDevices().contains("midi:APC64 DAW (APC64)"));
        // Kept on disk percent-encoded (a settings key holds no '/'), as on dink.
        QSettings s;
        const QString stored = s.value(DeskRecord::settingsGroup() + "/stop/identity").toString();
        QVERIFY2(stored.isEmpty() || stored == "midi:APC64 DAW %28APC64%29", qPrintable(stored));
    }
    // A restart: read back raw, and the board's roles are live on it again.
    delete m_doc;
    m_doc = new Doc(this);
    QDir dir(QStringLiteral("../iopluginstub"));
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    m_doc->ioPluginCache()->load(dir);
    m_stub = static_cast<IOPluginStub *>(m_doc->ioPluginCache()->plugins().at(0));
    m_stub->m_nameOverride = QStringLiteral("MIDI");
    // Another device first: the board on line 1.
    m_stub->m_lineNames = QStringList() << QStringLiteral("Other Box");
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("Akai-APC64.qxi")) != nullptr);
    SimMidiDevice again(m_doc, m_stub, name, 0, QStringLiteral("Akai APC64"));
    QVERIFY2(again.plug(), qPrintable(again.lastError()));
    DeskRecord *desk = m_doc->deskRecord();
    QCOMPARE(desk->binding(DeskRecord::Stop).identity, QString("midi:APC64 DAW (APC64)"));
    QCOMPARE(desk->identityOfUniverse(0), QString("midi:APC64 DAW (APC64)"));
    QVERIFY(desk->isLive(DeskRecord::Stop));

    QCOMPARE(again.line(), 1);
    // Its line gone from under a patch (the list shrank): no identity, never "midi:None".
    m_stub->m_lineNames = QStringList() << QStringLiteral("Other Box");
    QCOMPARE(m_doc->inputOutputMap()->inputPatch(0)->inputName(), KInputNone);
    QCOMPARE(desk->identityOfUniverse(0), QString());
    desk->seedDefaults();
    QVERIFY(!desk->seededDevices().contains("midi:None"));
    QSettings().remove(DeskRecord::settingsGroup());
    m_stub->m_nameOverride.clear();
}

QTEST_MAIN(SurfaceSim_Test)

/* Board Q374 (S1): the APC mini mk2's Shift is a Shift. STOP is Shift + Scene
   8 (its printed "Stop All Clips"); the stop is released by Shift + Scene 1. */
void SurfaceSim_Test::theApcMiniMk2StopNeedsShiftAndScene8()
{
    m_doc->setMode(Doc::Operate);   // Q397 A: a bare STOP says its chord in Operate
    QLCInputProfile *miniProfile = mapProfile(m_doc, profileDir() + QStringLiteral("Akai-APCMini-mk2.qxi"));
    QVERIFY(miniProfile != nullptr);
    SimMidiDevice mini(m_doc, m_stub, QStringLiteral("APC mini mk2 Control"), 0);
    QVERIFY2(mini.plug(), qPrintable(mini.lastError()));
    settle();
    DeskRecord *desk = m_doc->deskRecord();
    OutputRuleKeeper *rules = m_doc->outputRuleKeeper();
    m_doc->controlMap()->setDumpWindowMs(0);
    m_doc->showControl()->setGoGuardMs(0);
    runList(m_doc);
    const QString shift = QStringLiteral("#250"), scene8 = QStringLiteral("#247"), scene1 = QStringLiteral("#240");
    QVERIFY(desk->isLive(DeskRecord::Stop));

    // The sweep: no single control of the board stops the show.
    QSignalSpy refused(desk, &DeskRecord::refused);
    int swept = 0;
    const QMap<quint32, QLCInputChannel *> miniChannels = miniProfile->channels();
    for (auto it = miniChannels.constBegin(); it != miniChannels.constEnd(); ++it)
    {
        const QString c = QStringLiteral("#%1").arg(it.key());
        QVERIFY2(mini.tap(c), qPrintable(mini.lastError()));
        settle();
        QVERIFY2(!rules->emergencyStopped(),
                 qPrintable(QStringLiteral("%1 (%2) stopped the show on one press").arg(it.value()->name(), c)));
        ++swept;
    }
    QVERIFY(swept > 50);
    QCOMPARE(desk->binding(DeskRecord::Stop).channel, quint32(247));

    // A bare Scene 8 does not stop, and the footer's word says how it does.
    refused.clear();
    QVERIFY(mini.tap(scene8));
    settle();
    QVERIFY(!rules->emergencyStopped());
    QCOMPARE(refused.count(), 1);
    QCOMPARE(refused.first().first().toString(), QStringLiteral("APC mini: Shift + Scene 8 stops."));

    // Shift + Scene 8 stops (Shift first).
    QVERIFY(mini.chord({ shift, scene8 }));
    settle();
    QVERIFY2(rules->emergencyStopped(), "Shift + Scene 8 did not stop");

    // Releasing the stop is guarded the same way: a bare Scene 1 does not.
    refused.clear();
    QVERIFY(mini.tap(scene1));
    settle();
    QVERIFY2(rules->emergencyStopped(), "a bare Scene 1 released the stop");
    QCOMPARE(refused.count(), 1);
    QVERIFY2(refused.first().first().toString().contains(QStringLiteral("Shift + Scene 1")),
             qPrintable(refused.first().first().toString()));
    QVERIFY(mini.chord({ shift, scene1 }));
    settle();
    QVERIFY2(!rules->emergencyStopped(), "Shift + Scene 1 did not release the stop");

    // A STOP can not be learned on the board's Shift.
    QVERIFY2(!desk->learnRefusal(DeskRecord::Stop, 0, 250).isEmpty(), "Shift was accepted as the STOP");

    // A stop an earlier build seeded on the bare Shift key (and one a locked show keeps):
    // a bare Shift stops nothing, and says how the stop is made.
    DeskRecord::Binding old = desk->binding(DeskRecord::Stop);
    old.channel = 250;
    old.control = QStringLiteral("Shift Button");
    QVERIFY(desk->setBinding(DeskRecord::Stop, old));
    QCOMPARE(desk->binding(DeskRecord::Stop).channel, quint32(250));
    refused.clear();
    QVERIFY(mini.tap(shift));
    settle();
    QVERIFY2(!rules->emergencyStopped(), "a bare Shift stopped the show");
    QCOMPARE(refused.count(), 1);
    QCOMPARE(refused.first().first().toString(), QStringLiteral("APC mini: Shift + Scene 8 stops."));
    // ... and it moves to Scene 8 when the board is next seen, said once.
    refused.clear();
    desk->seedDefaults();
    QCOMPARE(desk->binding(DeskRecord::Stop).channel, quint32(247));
    QCOMPARE(refused.count(), 1);
    QVERIFY2(refused.first().first().toString().contains(QStringLiteral("Shift + Scene 8")),
             qPrintable(refused.first().first().toString()));
    // A Scene 8 the show uses for something else is not taken from it: the STOP stays where it is.
    QVERIFY(desk->setBinding(DeskRecord::Stop, old));
    m_doc->controlMap()->setBinding(ControlMap::Binding(0, 247, ControlMap::job(ControlMap::BlackoutTarget), ControlMap::StartOnly));
    refused.clear();
    desk->seedDefaults();
    QCOMPARE(desk->binding(DeskRecord::Stop).channel, quint32(250));
    // The board has no stop now: the notice says so, and a bare Shift does not promise Shift + Scene 8.
    QVERIFY(!refused.isEmpty());
    QVERIFY2(refused.last().first().toString().contains(QStringLiteral("learn STOP on another key")),
             qPrintable(refused.last().first().toString()));
    refused.clear();
    QVERIFY(mini.tap(shift));
    settle();
    QVERIFY(!rules->emergencyStopped());
    QCOMPARE(refused.count(), 1);
    QVERIFY2(refused.first().first().toString().contains(QStringLiteral("is in use")) &&
                 !refused.first().first().toString().contains(QStringLiteral("stops.")),
             qPrintable(refused.first().first().toString()));
}

/* Board Q373 (S2's stop only): the P1-M's STOP is STOP + RECORD together, on
   whatever its screen shows. */
void SurfaceSim_Test::theP1mStopIsStopAndRecordTogether()
{
    const quint32 u = plugP1m(m_doc, m_stub, 3);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice p1m(m_doc, m_stub, kP1mPorts.first(), u, QStringLiteral("iCON P1-M"));
    DeskRecord *desk = m_doc->deskRecord();
    OutputRuleKeeper *rules = m_doc->outputRuleKeeper();
    m_doc->showControl()->setGoGuardMs(0);
    QVERIFY(desk->isLive(DeskRecord::Stop));
    QSignalSpy refused(desk, &DeskRecord::refused);

    // No single control stops: the sweep of every control the board has.
    int swept = 0;
    const QMap<quint32, QLCInputChannel *> p1mChannels = p1m.profile()->channels();
    for (auto it = p1mChannels.constBegin(); it != p1mChannels.constEnd(); ++it)
    {
        const QString c = QStringLiteral("#%1").arg(it.key());
        QVERIFY2(p1m.tap(c), qPrintable(p1m.lastError()));
        settle();
        QVERIFY2(!rules->emergencyStopped(),
                 qPrintable(QStringLiteral("%1 (%2) stopped the show on one press").arg(it.value()->name(), c)));
        ++swept;
    }
    QVERIFY(swept > 50);

    // A bare STOP says how it stops (in Operate, nothing running: Q397 A).
    refused.clear();
    m_doc->setMode(Doc::Operate);
    QVERIFY(p1m.tap(QStringLiteral("Stop")));
    settle();
    m_doc->setMode(Doc::Design);
    QVERIFY(!rules->emergencyStopped());
    QCOMPARE(refused.count(), 1);
    QCOMPARE(refused.first().first().toString(), QStringLiteral("P1-M: STOP + RECORD stops."));
    // Shift + STOP is no stop (the SHIFT panel is on its screen, not always up).
    QVERIFY(p1m.chord({ QStringLiteral("Latch"), QStringLiteral("Stop") }));
    settle();
    QVERIFY2(!rules->emergencyStopped(), "LATCH + STOP still stops the P1-M");
    // RECORD then STOP, and STOP then RECORD, each stop.
    QVERIFY(p1m.chord({ QStringLiteral("Record"), QStringLiteral("Stop") }));
    settle();
    QVERIFY2(rules->emergencyStopped(), "RECORD then STOP did not stop");
    rules->noteGo();
    QVERIFY(!rules->emergencyStopped());
    QVERIFY(p1m.chord({ QStringLiteral("Stop"), QStringLiteral("Record") }));
    settle();
    QVERIFY2(rules->emergencyStopped(), "STOP then RECORD did not stop");
    rules->noteGo();
    // STOP pressed again while RECORD is still held: a new stop each time.
    QVERIFY(p1m.press(QStringLiteral("Record")));
    QVERIFY(p1m.press(QStringLiteral("Stop")));
    settle();
    QVERIFY2(rules->emergencyStopped(), "STOP with RECORD held did not stop");
    rules->noteGo();
    QVERIFY(p1m.release(QStringLiteral("Stop")));
    QVERIFY(p1m.press(QStringLiteral("Stop")));
    settle();
    QVERIFY2(rules->emergencyStopped(), "STOP pressed again with RECORD held did not stop");
    rules->noteGo();
    QVERIFY(p1m.release(QStringLiteral("Stop")));
    QVERIFY(p1m.release(QStringLiteral("Record")));
    settle();
    // The board pulled with STOP held: the key's release never comes, and RECORD alone is no stop.
    QVERIFY(p1m.press(QStringLiteral("Stop")));
    QVERIFY(p1m.unplug());
    QVERIFY2(p1m.replug(), qPrintable(p1m.lastError()));
    settle(50);
    rules->noteGo();
    QVERIFY(p1m.press(QStringLiteral("Record")));
    settle();
    QVERIFY2(!rules->emergencyStopped(), "a STOP held across an unplug still made a chord with RECORD");
    QVERIFY(p1m.release(QStringLiteral("Record")));
    // A chord let go and one key pressed again is not a new stop until both are down.
    QVERIFY(p1m.press(QStringLiteral("Record")));
    QVERIFY(p1m.tap(QStringLiteral("Record")));
    QVERIFY(p1m.release(QStringLiteral("Record")));
    settle();
    QVERIFY(!rules->emergencyStopped());

    // In the Timeline's Operate hold: STOP then RECORD lets go of the Timeline's stop, and stops.
    BoardTransport *bt = m_doc->controlMap()->transport();
    FakeTimeline tl;
    tl.show = FakeTimeline::make(m_doc, 2);
    bt->setTimeline(tl.handler());
    const auto letGo = qScopeGuard([bt]() { bt->clearTimeline(); });
    QSignalSpy said(bt, &BoardTransport::said);
    QVERIFY(p1m.tap(QStringLiteral("Flip")));
    QCOMPARE(bt->mode(u), BoardTransport::Timeline);
    m_doc->setMode(Doc::Operate);
    tl.playing = true;
    QVERIFY(p1m.press(QStringLiteral("Stop")));
    QCOMPARE(tl.pauses, 1);         // the STOP paused it at once (the pause hook)
    QVERIFY2(said.last().first().toString().contains(QStringLiteral("STOP + RECORD")),
             qPrintable(said.last().first().toString()));
    QVERIFY2(!said.last().first().toString().contains(QStringLiteral("SHIFT")), "the footer names Shift");
    QVERIFY(p1m.press(QStringLiteral("Record")));
    settle();
    QVERIFY2(rules->emergencyStopped(), "STOP + RECORD in the Timeline did not stop");
    settle(1300);
    QCOMPARE(tl.stops, 0);
    QVERIFY(p1m.release(QStringLiteral("Record")));
    QVERIFY(p1m.release(QStringLiteral("Stop")));
    m_doc->setMode(Doc::Design);
    bt->clearTimeline();
    rules->noteGo();

    // A STOP learned on any other key of the board is no one-press stop either.
    QVERIFY(deskOn(m_doc, DeskRecord::Stop, u, kP1mPorts.first(), 150));
    refused.clear();
    m_doc->setMode(Doc::Operate);   // Q397 A: in Design with nothing running a bare STOP says nothing
    QVERIFY(p1m.tap(QStringLiteral("#150")));
    settle();
    m_doc->setMode(Doc::Design);
    QVERIFY2(!rules->emergencyStopped(), "a STOP learned on another key stopped on one press");
    QVERIFY(!refused.isEmpty());
    QCOMPARE(refused.last().first().toString(), QStringLiteral("P1-M: STOP + RECORD stops."));
}

/* Review of Q397 A (B1, S1): this computer's STOP on another board, a cue
   list running. The P1-M's STOP in its Timeline mode is the Timeline's: it
   never releases the cue list. Out of it, STOP + RECORD is the emergency
   stop and nothing says "cue list released" after it. */
void SurfaceSim_Test::theP1mStopWithTheStopElsewhereKeepsItsTimelineAndChord()
{
    const quint32 u = plugP1m(m_doc, m_stub, 3);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice p1m(m_doc, m_stub, kP1mPorts.first(), u, QStringLiteral("iCON P1-M"));
    DeskRecord *desk = m_doc->deskRecord();
    OutputRuleKeeper *rules = m_doc->outputRuleKeeper();
    m_doc->showControl()->setGoGuardMs(0);
    // This computer's STOP on another board (not plugged in now).
    DeskRecord::Binding other;
    other.identity = QStringLiteral("midi:Other Board");
    other.device = QStringLiteral("Other Board");
    other.plugin = QStringLiteral("MIDI");
    other.channel = 50;
    other.control = QStringLiteral("#50");
    QVERIFY(desk->setBinding(DeskRecord::Stop, other));
    QVERIFY(desk->universeOf(DeskRecord::Stop) != u);
    // A cue list running.
    ShowControl::Request go;
    go.command = ShowControl::Go;
    go.chaser = m_doc->showTree()->cueList(m_doc->controlMap()->runList())->chaser;
    QVERIFY(m_doc->showControl()->run(go, ShowControl::RouteRunTab));
    for (int i = 0; i < 3; ++i)
        m_doc->masterTimer()->timerTick();
    Function *chaser = m_doc->function(go.chaser);
    QVERIFY(chaser->isRunning());

    // TRACK: the Timeline mode. A bare STOP is the Timeline's.
    BoardTransport *bt = m_doc->controlMap()->transport();
    FakeTimeline tl;
    tl.show = FakeTimeline::make(m_doc, 2);
    bt->setTimeline(tl.handler());
    const auto letGo = qScopeGuard([bt]() { bt->clearTimeline(); });
    QVERIFY(p1m.tap(QStringLiteral("Flip")));
    QCOMPARE(bt->mode(u), BoardTransport::Timeline);
    tl.playing = true;
    QSignalSpy refused(desk, &DeskRecord::refused);
    QVERIFY(p1m.tap(QStringLiteral("Stop")));
    settle();
    for (int i = 0; i < 3; ++i)
        m_doc->masterTimer()->timerTick();
    QVERIFY2(chaser->isRunning(), "the P1-M's STOP in its Timeline mode released the cue list");
    QCOMPARE(tl.stops, 1);
    for (const QList<QVariant> &r : std::as_const(refused))
        QVERIFY2(!r.first().toString().contains(QStringLiteral("released")), qPrintable(r.first().toString()));
    QVERIFY(!rules->emergencyStopped());

    // Out of the Timeline: STOP + RECORD stops everything, and says nothing of a release.
    QVERIFY(p1m.tap(QStringLiteral("Flip")));
    QVERIFY(bt->mode(u) != BoardTransport::Timeline);
    refused.clear();
    QVERIFY(p1m.press(QStringLiteral("Record")));
    QVERIFY(p1m.press(QStringLiteral("Stop")));
    settle();
    QVERIFY(p1m.release(QStringLiteral("Stop")));
    QVERIFY(p1m.release(QStringLiteral("Record")));
    settle();
    QVERIFY2(rules->emergencyStopped(), "STOP + RECORD did not stop with this computer's STOP elsewhere");
    for (const QList<QVariant> &r : std::as_const(refused))
        QVERIFY2(!r.first().toString().contains(QStringLiteral("cue list released")),
                 qPrintable(QStringLiteral("said after the emergency stop: %1").arg(r.first().toString())));
}

/* Board Q375 (S4): the APC64's touch strip 8 jumps to the finger; the Grand
   Master takes a touch only near the lit dot. */
void SurfaceSim_Test::theApc64TouchStripPicksUpNearTheDot()
{
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("Akai-APC64.qxi")) != nullptr);
    SimMidiDevice apc64(m_doc, m_stub, QStringLiteral("APC64 DAW"), 0, QStringLiteral("Akai APC64"));
    QVERIFY2(apc64.plug(), qPrintable(apc64.lastError()));
    settle();
    DeskRecord *desk = m_doc->deskRecord();
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(desk->isLive(DeskRecord::GrandMaster));
    qint64 now = 10000;
    desk->setClock([&now]() { return now; });
    desk->rearmGrandMaster();
    now += 2000;                                // past the replug's dump window
    const QString strip = QStringLiteral("Touch strip 8"), touch = QStringLiteral("Strip 8 touch");

    // The master at 80 % (204); a first touch on the dot is taken and follows.
    iom->setGrandMasterValue(204);
    QVERIFY(apc64.press(touch));
    QVERIFY(apc64.set(strip, 102));             // 204 on the master's scale
    settle();
    QVERIFY(qAbs(int(iom->grandMasterValue()) - 204) <= 4);
    QVERIFY(apc64.set(strip, 60));
    settle();
    QVERIFY2(qAbs(int(iom->grandMasterValue()) - 120) <= 4, "a touch on the dot did not follow the finger");
    QVERIFY(apc64.release(touch));
    settle();

    // A touch far from the dot changes nothing, however it is dragged short of it: down to 0 too.
    iom->setGrandMasterValue(204);
    QVERIFY(apc64.press(touch));
    for (int v : { 5, 20, 0, 40, 10 })
    {
        QVERIFY(apc64.set(strip, v));
        settle();
        QVERIFY2(int(iom->grandMasterValue()) == 204,
                 qPrintable(QStringLiteral("a far touch at %1 moved the Grand Master to %2")
                                .arg(v).arg(iom->grandMasterValue())));
    }
    QVERIFY(apc64.release(touch));
    settle();

    // A value before its touch note (or with the note lost) is a touch too: nothing moves.
    iom->setGrandMasterValue(204);
    QVERIFY(apc64.set(strip, 5));
    settle();
    QCOMPARE(int(iom->grandMasterValue()), 204);
    QVERIFY(apc64.set(strip, 0));
    settle();
    QCOMPARE(int(iom->grandMasterValue()), 204);
    // The lit dot is the master: the strip is sent it once the hand has let go and the master moves.
    desk->setGrandMasterSettleMs(20);
    QTest::qWait(60);
    apc64.takeOutput();
    iom->setGrandMasterValue(100);
    QList<int> dot;
    QTRY_VERIFY2_WITH_TIMEOUT(
        [&]() { dot << sentTo(apc64, 29185); return !dot.isEmpty(); }(),
        "the master moved and the strip's dot was not sent it", 2000);

    // Sweep: where a touch lands decides it. Only within a tenth of the dot counts.
    for (int v = 0; v <= 127; ++v)
    {
        iom->setGrandMasterValue(204);
        QVERIFY(apc64.press(touch));
        QVERIFY(apc64.set(strip, v));
        settle();
        const int sent = v * 2;
        const int gm = int(iom->grandMasterValue());
        if (qAbs(sent - 204) <= 20)
            QVERIFY2(qAbs(gm - sent) <= 4, qPrintable(QStringLiteral("a touch near the dot at %1 was not taken (%2)").arg(v).arg(gm)));
        else if (qAbs(sent - 204) >= 32)
            QVERIFY2(gm == 204, qPrintable(QStringLiteral("a touch far from the dot at %1 moved the master to %2").arg(v).arg(gm)));
        QVERIFY(apc64.release(touch));
        settle();
    }
}

/* Board Q373-style rule for the APC64's own STOP (a bare one-press stop was against the
   rule that no stop is on one control): Shift + STOP ALL CLIPS. */
void SurfaceSim_Test::theApc64StopNeedsShift()
{
    m_doc->setMode(Doc::Operate);   // Q397 A: a bare STOP says its chord in Operate
    QLCInputProfile *prof = mapProfile(m_doc, profileDir() + QStringLiteral("Akai-APC64.qxi"));
    QVERIFY(prof != nullptr);
    SimMidiDevice apc64(m_doc, m_stub, QStringLiteral("APC64 DAW"), 0, QStringLiteral("Akai APC64"));
    QVERIFY2(apc64.plug(), qPrintable(apc64.lastError()));
    settle();
    DeskRecord *desk = m_doc->deskRecord();
    OutputRuleKeeper *rules = m_doc->outputRuleKeeper();
    QSignalSpy refused(desk, &DeskRecord::refused);
    QCOMPARE(desk->binding(DeskRecord::Stop).channel, quint32(128 + 119));
    const QString stop = QStringLiteral("#%1").arg(128 + 119), shift = QStringLiteral("#%1").arg(128 + 120);
    QVERIFY(apc64.tap(stop));
    settle();
    QVERIFY2(!rules->emergencyStopped(), "the APC64's STOP ALL CLIPS stopped on one press");
    QCOMPARE(refused.count(), 1);
    QVERIFY2(refused.first().first().toString().contains(QStringLiteral("Shift")), qPrintable(refused.first().first().toString()));
    QVERIFY(apc64.tap(shift));
    settle();
    QVERIFY(!rules->emergencyStopped());
    QVERIFY(apc64.chord({ shift, stop }));
    settle();
    QVERIFY2(rules->emergencyStopped(), "Shift + STOP ALL CLIPS did not stop");
}

/* Board Q391 (A): the APC40 mkII's STOP ALL CLIPS was still a one-key stop. As the
   APC64's: Shift + STOP ALL CLIPS stops, Shift + PLAY releases it. */
void SurfaceSim_Test::theApc40StopNeedsShift()
{
    m_doc->setMode(Doc::Operate);   // Q397 A: a bare STOP says its chord in Operate
    QLCInputProfile *prof = mapProfile(m_doc, apcFile());
    QVERIFY(prof != nullptr);
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc);
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    settle();
    DeskRecord *desk = m_doc->deskRecord();
    OutputRuleKeeper *rules = m_doc->outputRuleKeeper();
    m_doc->controlMap()->setDumpWindowMs(0);
    m_doc->showControl()->setGoGuardMs(0);
    runList(m_doc);
    QCOMPARE(desk->binding(DeskRecord::Stop).channel, kApcStopAll);
    const QString stop = QStringLiteral("#%1").arg(kApcStopAll), shift = QStringLiteral("#226"),
                  play = QStringLiteral("#%1").arg(kApcPlay);

    // The sweep: no single control of the board stops the show.
    int swept = 0;
    const QMap<quint32, QLCInputChannel *> channels = prof->channels();
    for (auto it = channels.constBegin(); it != channels.constEnd(); ++it)
    {
        const QString c = QStringLiteral("#%1").arg(it.key());
        QVERIFY2(apc.tap(c), qPrintable(apc.lastError()));
        settle();
        QVERIFY2(!rules->emergencyStopped(),
                 qPrintable(QStringLiteral("%1 (%2) stopped the show on one press").arg(it.value()->name(), c)));
        ++swept;
    }
    QVERIFY(swept > 50);

    // A bare STOP ALL CLIPS does not stop, and the footer's words say how it does.
    QSignalSpy refused(desk, &DeskRecord::refused);
    QVERIFY(apc.tap(stop));
    settle();
    QVERIFY2(!rules->emergencyStopped(), "the APC40's STOP ALL CLIPS stopped on one press");
    QCOMPARE(refused.count(), 1);
    QCOMPARE(refused.first().first().toString(), QStringLiteral("APC40: Shift + Stop All Clips stops."));
    // Done as the words said, they are answered: the footer lets go of them.
    QSignalSpy answered(desk, &DeskRecord::answered);
    QVERIFY(apc.chord({ shift, stop }));
    settle();
    QVERIFY2(rules->emergencyStopped(), "Shift + STOP ALL CLIPS did not stop");
    QCOMPARE(answered.count(), 1);
    QCOMPARE(answered.first().first(), refused.first().first());

    // The release is guarded the same way: a bare PLAY keeps the stop, Shift + PLAY lets it go.
    refused.clear();
    QVERIFY(apc.tap(play));
    settle();
    QVERIFY2(rules->emergencyStopped(), "a bare PLAY released the stop");
    QCOMPARE(refused.count(), 1);
    QCOMPARE(refused.first().first().toString(), QStringLiteral("APC40: stopped. Shift + Play releases the stop."));
    answered.clear();
    QVERIFY(apc.chord({ shift, play }));
    settle();
    QVERIFY2(!rules->emergencyStopped(), "Shift + PLAY did not release the stop");
    QTRY_COMPARE(answered.count(), 1);
    QCOMPARE(answered.first().first(), refused.first().first());

    // Shift is never the STOP; a STOP learned on a clip pad needs Shift too.
    QVERIFY2(!desk->learnRefusal(DeskRecord::Stop, 0, 226).isEmpty(), "Shift was accepted as the STOP");
    DeskRecord::Binding pad = desk->binding(DeskRecord::Stop);
    pad.channel = 128 + 32;
    pad.control = QStringLiteral("Clip 1-1");
    QVERIFY(desk->setBinding(DeskRecord::Stop, pad));
    refused.clear();
    QVERIFY(apc.tap(QStringLiteral("#%1").arg(128 + 32)));
    settle();
    QVERIFY2(!rules->emergencyStopped(), "a STOP learned on a pad stopped on one press");
    QCOMPARE(refused.count(), 1);
    QVERIFY2(refused.first().first().toString().contains(QStringLiteral("Shift")), qPrintable(refused.first().first().toString()));
    QVERIFY(apc.chord({ shift, QStringLiteral("#%1").arg(128 + 32) }));
    settle();
    QVERIFY2(rules->emergencyStopped(), "Shift + the learned pad did not stop");
}

/* Board Q391 (A): the MaizeDMX's X10 alone was its STOP. As the PMJ's Seq + O (Q381 B):
   X10 + X9 together, either first, and GO releases it with one press. X9 is the Move
   page's key: X9 then X10 is the stop, never a page switch. */
void SurfaceSim_Test::theMaizeStopIsX10AndX9Together()
{
    const QString name = QStringLiteral("MaizeDMX Playback Controller");
    QLCInputProfile *prof = mapProfile(m_doc, profileDir() + QStringLiteral("MaizeDMX-Playback-Controller.qxi"));
    QVERIFY(prof != nullptr);
    SimMidiDevice maize(m_doc, m_stub, QStringLiteral("USB2.0-MIDI Port 1"), 0, name);
    QVERIFY2(maize.plug(), qPrintable(maize.lastError()));
    settle();
    DeskRecord *desk = m_doc->deskRecord();
    OutputRuleKeeper *rules = m_doc->outputRuleKeeper();
    SurfacePages *pages = m_doc->controlMap()->surfacePages();
    m_doc->controlMap()->setDumpWindowMs(0);
    m_doc->showControl()->setGoGuardMs(0);
    runList(m_doc);
    const QString x10 = QStringLiteral("X10"), x9 = QStringLiteral("X9");

    // The sweep: no single control of the board stops the show.
    int swept = 0;
    const QMap<quint32, QLCInputChannel *> channels = prof->channels();
    for (auto it = channels.constBegin(); it != channels.constEnd(); ++it)
    {
        const QString c = QStringLiteral("#%1").arg(it.key());
        QVERIFY2(maize.tap(c), qPrintable(maize.lastError()));
        settle();
        QVERIFY2(!rules->emergencyStopped(),
                 qPrintable(QStringLiteral("%1 (%2) stopped the show on one press").arg(it.value()->name(), c)));
        ++swept;
    }
    QVERIFY(swept > 40);

    // X10 alone says how the board stops; X9 alone is the Move page, nothing about a stop.
    QVERIFY(maize.tap(QStringLiteral("X7")));
    settle();
    QCOMPARE(pages->pageName(0), QStringLiteral("Colour"));
    QSignalSpy refused(desk, &DeskRecord::refused);
    m_doc->setMode(Doc::Operate);   // Q397 A: in Design with nothing running a bare STOP says nothing
    QVERIFY(maize.tap(x10));
    settle();
    m_doc->setMode(Doc::Design);
    QVERIFY(!rules->emergencyStopped());
    QCOMPARE(refused.count(), 1);
    QCOMPARE(refused.first().first().toString(), QStringLiteral("MaizeDMX: X10 + X9 stops."));
    refused.clear();
    QVERIFY(maize.tap(x9));
    settle();
    QVERIFY(!rules->emergencyStopped());
    QCOMPARE(refused.count(), 0);
    QCOMPARE(pages->pageName(0), QStringLiteral("Move"));
    QVERIFY(maize.tap(QStringLiteral("X7")));
    settle();
    QCOMPARE(pages->pageName(0), QStringLiteral("Colour"));

    // X10 then X9 stops; GO, once, releases it.
    QVERIFY(maize.chord({ x10, x9 }));
    settle();
    QVERIFY2(rules->emergencyStopped(), "X10 + X9 did not stop");
    QCOMPARE(pages->pageName(0), QStringLiteral("Colour"));
    settle(600);     // the hand off the chord (DeskRecord::kChordReleaseMs)
    QVERIFY(maize.tap(QStringLiteral("GO")));
    settle();
    QVERIFY2(!rules->emergencyStopped(), "one GO did not release the stop");

    // X9 then X10 stops too, and the X9 press is the stop's: no switch to Move.
    QVERIFY(maize.chord({ x9, x10 }));
    settle();
    QVERIFY2(rules->emergencyStopped(), "X9 + X10 did not stop");
    QCOMPARE(pages->pageName(0), QStringLiteral("Colour"));
    settle(600);     // the hand off the chord (DeskRecord::kChordReleaseMs)
    QVERIFY(maize.tap(QStringLiteral("GO")));
    settle();
    QVERIFY(!rules->emergencyStopped());

    // A STOP learned on a lone key is refused alone, and names the chord.
    DeskRecord::Binding lone = desk->binding(DeskRecord::Stop);
    lone.channel = 139;
    lone.control = QStringLiteral("X1");
    QVERIFY(desk->setBinding(DeskRecord::Stop, lone));
    refused.clear();
    m_doc->setMode(Doc::Operate);   // Q397 A: in Design with nothing running a bare STOP says nothing
    QVERIFY(maize.tap(QStringLiteral("X1")));
    settle();
    m_doc->setMode(Doc::Design);
    QVERIFY2(!rules->emergencyStopped(), "a STOP learned on X1 stopped on one press");
    QCOMPARE(refused.count(), 1);
    QCOMPARE(refused.first().first().toString(), QStringLiteral("MaizeDMX: X10 + X9 stops."));
    QVERIFY(maize.chord({ x9, x10 }));
    settle();
    QVERIFY2(rules->emergencyStopped(), "X9 + X10 did not stop with the STOP learned elsewhere");
    QVERIFY2(desk->reviewLines().join(QLatin1Char('\n')).contains(QStringLiteral("X10 + X9")),
             qPrintable(desk->reviewLines().join(QLatin1Char('\n'))));
}

namespace
{
bool saidStarted(const QSignalSpy &fired)
{
    for (const QList<QVariant> &f : fired)
        if (f.first().toString().startsWith(QStringLiteral("Started")))
            return true;
    return false;
}
}

/* Q391 code review (1): ControlMap fired X9's own trigger when X9 completed the chord. */
void SurfaceSim_Test::theMaizeChordKeysTriggerNothing()
{
    const QString name = QStringLiteral("MaizeDMX Playback Controller");
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("MaizeDMX-Playback-Controller.qxi")) != nullptr);
    Fixture *fxi = new Fixture(m_doc);
    fxi->setAddress(0);
    fxi->setUniverse(0);
    fxi->setChannels(1);
    m_doc->addFixture(fxi);
    Scene *sc = new Scene(m_doc);
    sc->addFixture(fxi->id());
    sc->setValue(fxi->id(), 0, 255);
    m_doc->addFunction(sc);
    ControlMap *cm = m_doc->controlMap();
    cm->setDumpWindowMs(0);
    cm->setBinding({ 0, 172, ControlMap::function(sc->id()), ControlMap::Toggle });     // X9
    SimMidiDevice maize(m_doc, m_stub, QStringLiteral("USB2.0-MIDI Port 1"), 0, name);
    QVERIFY2(maize.plug(), qPrintable(maize.lastError()));
    settle();
    m_doc->showControl()->setGoGuardMs(0);
    m_doc->setMode(Doc::Operate);
    settle();
    OutputRuleKeeper *rules = m_doc->outputRuleKeeper();
    QSignalSpy fired(cm, &ControlMap::fired);

    // X10 then X9: the stop, and X9's scene never starts.
    QVERIFY(maize.chord({ QStringLiteral("X10"), QStringLiteral("X9") }));
    settle();
    QVERIFY2(rules->emergencyStopped(), "X10 + X9 did not stop");
    QVERIFY2(!saidStarted(fired), "X9's trigger fired as the chord's second key");
    rules->noteGo();
    // X9 then X10: the same.
    QVERIFY(maize.chord({ QStringLiteral("X9"), QStringLiteral("X10") }));
    settle();
    QVERIFY2(rules->emergencyStopped(), "X9 + X10 did not stop");
    QVERIFY2(!saidStarted(fired), "X9's trigger fired as the chord's first key");
    rules->noteGo();
    settle();

    /* X9 alone fires nothing either (ctlmap-3 A4): a show trigger on a key
       of the stop chord, from a file, is kept but never armed, and said. */
    QVERIFY(maize.press(QStringLiteral("X9")));
    settle();
    QVERIFY(maize.release(QStringLiteral("X9")));
    settle();
    QVERIFY2(!saidStarted(fired), "a trigger on the stop chord's X9 fired");
    QVERIFY(!rules->emergencyStopped());
    QVERIFY(!cm->boardKeyReason(cm->bindingsOn(0, 172).first()).isEmpty());
    m_doc->setMode(Doc::Design);
}

/* Q391 code review (2): the chord's keys had no timeout and were heard before the dump rule. */
void SurfaceSim_Test::theMaizeChordForgetsALostRelease()
{
    const QString name = QStringLiteral("MaizeDMX Playback Controller");
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("MaizeDMX-Playback-Controller.qxi")) != nullptr);
    SimMidiDevice maize(m_doc, m_stub, QStringLiteral("USB2.0-MIDI Port 1"), 0, name);
    QVERIFY2(maize.plug(), qPrintable(maize.lastError()));
    settle();
    DeskRecord *desk = m_doc->deskRecord();
    OutputRuleKeeper *rules = m_doc->outputRuleKeeper();
    ControlMap *cm = m_doc->controlMap();
    cm->setDumpWindowMs(0);
    qint64 t = 100000;
    desk->setClock([&t]() { return t; });
    const auto clockBack = qScopeGuard([desk]() { desk->setClock({}); });

    // X10 pressed, its release lost; past the hold X9 alone is no stop.
    QVERIFY(maize.press(QStringLiteral("X10")));
    settle();
    t += DeskRecord::kChordHoldMs + 500;
    QVERIFY(maize.tap(QStringLiteral("X9")));
    settle();
    QVERIFY2(!rules->emergencyStopped(), "X9 alone stopped with X10's release lost long ago");
    QVERIFY(maize.release(QStringLiteral("X10")));
    settle();
    // Within the hold both orders still stop.
    QVERIFY(maize.press(QStringLiteral("X10")));
    t += 1500;
    QVERIFY(maize.press(QStringLiteral("X9")));
    settle();
    QVERIFY2(rules->emergencyStopped(), "X10 held 1.5 s, then X9, did not stop");
    QVERIFY(maize.release(QStringLiteral("X9")));
    QVERIFY(maize.release(QStringLiteral("X10")));
    settle();
    rules->noteGo();
    QVERIFY(maize.chord({ QStringLiteral("X9"), QStringLiteral("X10") }));
    settle();
    QVERIFY2(rules->emergencyStopped(), "X9 + X10 did not stop");
    rules->noteGo();

    // The board pulled and back: its dump says X10 is down. X9 is no stop.
    cm->setDumpWindowMs(5000);
    QVERIFY(maize.unplug());
    QVERIFY2(maize.replug({ { QStringLiteral("X10"), 127 } }), qPrintable(maize.lastError()));
    settle();
    QVERIFY(maize.tap(QStringLiteral("X9")));
    settle();
    QVERIFY2(!rules->emergencyStopped(), "a dumped X10 made X9 alone a stop");
    // The dump over: a real chord stops.
    cm->setDumpWindowMs(0);
    QVERIFY(maize.release(QStringLiteral("X10")));
    settle();
    QVERIFY(maize.chord({ QStringLiteral("X10"), QStringLiteral("X9") }));
    settle();
    QVERIFY2(rules->emergencyStopped(), "X10 + X9 did not stop after the replug");
}

/* Q391 code review (3): a chord key held across an unplug kept its page key "down". */
void SurfaceSim_Test::theMaizeChordKeyPagesAfterAReplug()
{
    const QString name = QStringLiteral("MaizeDMX Playback Controller");
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("MaizeDMX-Playback-Controller.qxi")) != nullptr);
    SimMidiDevice maize(m_doc, m_stub, QStringLiteral("USB2.0-MIDI Port 1"), 0, name);
    QVERIFY2(maize.plug(), qPrintable(maize.lastError()));
    settle();
    m_doc->controlMap()->setDumpWindowMs(0);
    SurfacePages *pages = m_doc->controlMap()->surfacePages();
    OutputRuleKeeper *rules = m_doc->outputRuleKeeper();
    QCOMPARE(pages->pageName(0), QStringLiteral("Colour"));
    // X9 held, X10 pressed: the stop; then the board is pulled with both held.
    QVERIFY(maize.press(QStringLiteral("X9")));
    QVERIFY(maize.press(QStringLiteral("X10")));
    settle();
    QVERIFY(rules->emergencyStopped());
    QVERIFY(maize.unplug());
    QVERIFY2(maize.replug(), qPrintable(maize.lastError()));
    settle(50);
    rules->noteGo();
    QCOMPARE(pages->pageName(0), QStringLiteral("Colour"));
    // The next X9 tap is a tap: the Move page.
    QVERIFY(maize.tap(QStringLiteral("X9")));
    settle();
    QCOMPARE(pages->pageName(0), QStringLiteral("Move"));
    QVERIFY(!rules->emergencyStopped());
}

namespace
{
Scene *maizeScene(Doc *doc)
{
    Fixture *fxi = new Fixture(doc);
    fxi->setAddress(0);
    fxi->setUniverse(0);
    fxi->setChannels(1);
    doc->addFixture(fxi);
    Scene *sc = new Scene(doc);
    sc->addFixture(fxi->id());
    sc->setValue(fxi->id(), 0, 255);
    doc->addFunction(sc);
    return sc;
}

int startedCount(const QSignalSpy &fired)
{
    int n = 0;
    for (const QList<QVariant> &f : fired)
        n += f.first().toString().startsWith(QStringLiteral("Started")) ? 1 : 0;
    return n;
}
}

/* Q391 second review (1): a chord made slower than its 3 s fired X9's trigger instead of stopping. */
void SurfaceSim_Test::theMaizeSlowChordDoesNothingAndSaysSo()
{
    const QString name = QStringLiteral("MaizeDMX Playback Controller");
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("MaizeDMX-Playback-Controller.qxi")) != nullptr);
    Scene *sc = maizeScene(m_doc);
    Scene *sc10 = maizeScene(m_doc);
    ControlMap *cm = m_doc->controlMap();
    cm->setDumpWindowMs(0);
    cm->setBinding({ 0, 172, ControlMap::function(sc->id()), ControlMap::Toggle });     // X9
    cm->setBinding({ 0, 157, ControlMap::function(sc10->id()), ControlMap::Toggle });   // X10 (the desk's STOP: blocked)
    QVERIFY(!cm->bindingsOn(0, 172).isEmpty());
    SimMidiDevice maize(m_doc, m_stub, QStringLiteral("USB2.0-MIDI Port 1"), 0, name);
    QVERIFY2(maize.plug(), qPrintable(maize.lastError()));
    settle();
    DeskRecord *desk = m_doc->deskRecord();
    qint64 t = 100000;
    desk->setClock([&t]() { return t; });
    const auto clockBack = qScopeGuard([desk]() { desk->setClock({}); });
    m_doc->setMode(Doc::Operate);
    settle();
    OutputRuleKeeper *rules = m_doc->outputRuleKeeper();
    QSignalSpy fired(cm, &ControlMap::fired);
    QSignalSpy refused(desk, &DeskRecord::refused);
    const QString tooSlow = QStringLiteral("MaizeDMX: press X10 and X9 together to stop.");

    for (const QStringList &order : { QStringList{ QStringLiteral("X10"), QStringLiteral("X9") },
                                      QStringList{ QStringLiteral("X9"), QStringLiteral("X10") } })
    {
        const QString where = order.join(QStringLiteral(" then "));
        refused.clear();
        QVERIFY(maize.press(order.first()));
        settle();
        t += DeskRecord::kChordHoldMs + 1000;
        QVERIFY(maize.press(order.last()));
        settle();
        QVERIFY(maize.release(order.last()));
        QVERIFY(maize.release(order.first()));
        settle();
        QVERIFY2(!rules->emergencyStopped(), qPrintable(where + QStringLiteral(": a 4 s chord stopped")));
        QVERIFY2(startedCount(fired) == 0, qPrintable(where + QStringLiteral(": a key's trigger fired in a chord")));
        QStringList said;
        for (const QList<QVariant> &r : refused)
            said << r.first().toString();
        QVERIFY2(said.contains(tooSlow), qPrintable(where + QStringLiteral(": ") + said.join(QStringLiteral(" | "))));
        t += 100;
    }
    // Within the hold it still stops.
    QVERIFY(maize.chord({ QStringLiteral("X10"), QStringLiteral("X9") }));
    settle();
    QVERIFY(rules->emergencyStopped());
    QCOMPARE(startedCount(fired), 0);
    // X9 alone fires nothing too: a trigger on a chord key is kept, never armed (ctlmap-3 A4).
    rules->noteGo();
    m_doc->showControl()->setGoGuardMs(0);
    QVERIFY(maize.tap(QStringLiteral("X9")));
    settle();
    QCOMPARE(startedCount(fired), 0);
    QVERIFY(!cm->boardKeyReason(cm->bindingsOn(0, 172).first()).isEmpty());
    m_doc->setMode(Doc::Design);
}

/* Q391 second review (2): a stale wait or taken press made the key's next press "the held key resending". */
void SurfaceSim_Test::theMaizeChordKeyLostReleaseStillFires()
{
    const QString name = QStringLiteral("MaizeDMX Playback Controller");
    QVERIFY(mapProfile(m_doc, profileDir() + QStringLiteral("MaizeDMX-Playback-Controller.qxi")) != nullptr);
    Scene *sc = maizeScene(m_doc);
    ControlMap *cm = m_doc->controlMap();
    cm->setDumpWindowMs(0);
    cm->setBinding({ 0, 172, ControlMap::function(sc->id()), ControlMap::Toggle });     // X9
    SimMidiDevice maize(m_doc, m_stub, QStringLiteral("USB2.0-MIDI Port 1"), 0, name);
    QVERIFY2(maize.plug(), qPrintable(maize.lastError()));
    settle();
    m_doc->showControl()->setGoGuardMs(0);
    m_doc->setMode(Doc::Operate);
    settle();
    OutputRuleKeeper *rules = m_doc->outputRuleKeeper();
    QSignalSpy fired(cm, &ControlMap::fired);
    // X10 held, X9 pressed: the stop takes X9's press. X9's release is lost; X10 is let go.
    QVERIFY(maize.press(QStringLiteral("X10")));
    QVERIFY(maize.press(QStringLiteral("X9")));
    settle();
    QVERIFY(rules->emergencyStopped());
    QVERIFY(maize.release(QStringLiteral("X10")));
    settle();
    rules->noteGo();
    QCOMPARE(startedCount(fired), 0);
    /* A fresh X9 tap is a tap, not the stop -- and its trigger, on a key of
       the stop chord, is kept but never fires (ctlmap-3 A4). */
    QVERIFY(maize.tap(QStringLiteral("X9")));
    settle();
    QCOMPARE(startedCount(fired), 0);
    QVERIFY(!rules->emergencyStopped());
    // The chord still stops after it.
    QVERIFY(maize.chord({ QStringLiteral("X10"), QStringLiteral("X9") }));
    settle();
    QVERIFY(rules->emergencyStopped());
    rules->noteGo();
    m_doc->setMode(Doc::Design);
}

/* A PMJ with no role set and no overlay (Identify Lamps, a PMJ-only rig): the
   chord is the board's own and always on. */
void SurfaceSim_Test::thePmjChordStopsWithNoRoleSet()
{
    QVERIFY(mapProfile(m_doc, pmjFile()) != nullptr);
    SimMidiDevice pmj(m_doc, m_stub, kPmj, 0, kPmj);
    QVERIFY2(pmj.plug(), qPrintable(pmj.lastError()));
    settle();
    DeskRecord *desk = m_doc->deskRecord();
    OutputRuleKeeper *rules = m_doc->outputRuleKeeper();
    QVERIFY(!desk->isLive(DeskRecord::Stop));
    QVERIFY(pmj.tap(QStringLiteral("O")));
    QVERIFY(pmj.tap(QStringLiteral("Seq")));
    settle();
    QVERIFY(!rules->emergencyStopped());
    QVERIFY(pmj.chord({ QStringLiteral("Seq"), QStringLiteral("O") }));
    settle();
    QVERIFY2(rules->emergencyStopped(), "Seq + O did not stop a PMJ with no role set");
    rules->noteGo();
    QVERIFY(pmj.chord({ QStringLiteral("O"), QStringLiteral("Seq") }));
    settle();
    QVERIFY2(rules->emergencyStopped(), "O + Set did not stop a PMJ with no role set");
    QVERIFY2(desk->reviewLines().join(QLatin1Char('\n')).contains(QStringLiteral("Seq + O")),
             qPrintable(desk->reviewLines().join(QLatin1Char('\n'))));
}

/* 0.7 spare-keys plan, step 2 (owner 12-18: "recommend cheap joystick for
   positioning rather than wedging it into the channel"): with the X-Touch
   inside a layer (▼) a game pad's sticks aim the light picked there --
   pending, as a fader's ride -- A keeps it in the cue as that light's own,
   B lets it go; out of the layer, or in Operate, the sticks aim nothing
   here. Fails on e061f57dc (the sticks went nowhere while a board was in
   a layer). */
void SurfaceSim_Test::theXTouchsVPotsAimThePickedLightWithoutAPad()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    BoardCueEdit *bce = m_doc->programmer()->boardCueEdit();
    using Lv = BoardTransport::Level;

    // Two spots in All beside the dimmer: pan 540, tilt 270, 8-bit.
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer(QStringLiteral("Test"));
    def->setModel(QStringLiteral("VPot Spot"));
    def->setType(QLCFixtureDef::MovingHead);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName(QStringLiteral("3ch"));
    const QList<QPair<QString, QLCChannel::Group>> chans = {
        { QStringLiteral("Pan"), QLCChannel::Pan }, { QStringLiteral("Tilt"), QLCChannel::Tilt },
        { QStringLiteral("Dimmer"), QLCChannel::Intensity } };
    QLCFixtureHead head;
    for (int k = 0; k < chans.size(); ++k)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(chans.at(k).first);
        ch->setGroup(chans.at(k).second);
        ch->setControlByte(QLCChannel::MSB);
        def->addChannel(ch);
        mode->insertChannel(ch, k);
        head.addChannel(k);
    }
    QLCPhysical ph;
    ph.setFocusPanMax(540);
    ph.setFocusTiltMax(270);
    mode->setPhysical(ph);
    mode->insertHead(-1, head);
    def->addMode(mode);
    FixtureGroup *all = m_doc->fixtureGroups().first();
    QList<Fixture *> spots;
    for (int i = 0; i < 2; ++i)
    {
        Fixture *spot = new Fixture(m_doc);
        spot->setName(QStringLiteral("Spot %1").arg(i + 1));
        spot->setFixtureDefinition(def, mode);
        spot->setUniverse(0);
        spot->setAddress(10 + 3 * quint32(i));
        m_doc->addFixture(spot);
        all->assignFixture(spot->id());
        spots << spot;
    }
    QVERIFY(!m_doc->programmer()->focusController().present);     // no game pad
    auto pending = [bce](const Fixture *f, int ch) {
        const QHash<QPair<int, int>, uchar> w = bce->session()->pendingWrites();
        const QPair<int, int> k(int(f->universe()), int(f->address()) + ch);
        return w.contains(k) ? int(w.value(k)) : -1;
    };
    qint64 clock = 1000;
    bce->setClock([&clock]() { return clock; });
    const auto noClock = qScopeGuard([bce]() { bce->setClock(nullptr); });

    quint32 open = ShowTree::invalidId();
    BoardTransport::EditHandler h;
    h.showCue = [st](quint32 cueId) { st->pickCue(cueId); };
    h.openLayer = [&open, bce, st](quint32 cueId, quint32 layerId) {
        open = layerId;
        const ShowTree::Cue *c = st->cue(cueId);
        const ShowTree::Layer *l = c != nullptr ? c->layer(layerId) : nullptr;
        bce->setOpenLayer(cueId, l != nullptr ? l->target : ShowTree::Target());
    };
    h.openLayerId = [&open]() { return open; };
    bt->setEditHandler(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearEditHandler(); });
    const ShowTree::CueList *list = st->cueList(m_doc->controlMap()->runTabList());
    QVERIFY(list != nullptr && !list->cues.isEmpty());
    st->pickCue(list->cues.at(0).id);

    // Show Tree mode, ▶ opens the layer, ▼ goes into it, ▶ ▶ picks Spot 1.
    QVERIFY(xtKey(xt, kXtAudio));
    settle();
    QVERIFY(xtKey(xt, 99));
    QVERIFY(xtKey(xt, 97));
    settle();
    QCOMPARE(bt->level(u), Lv::Layer);
    QVERIFY(xtKey(xt, 99));
    QVERIFY(xtKey(xt, 99));
    QCOMPARE(bt->pickedLight(u), spots.at(0)->id());

    // Ten slow detents of Pan (a fifth of a second apart): a degree each, Spot 1 alone.
    for (int i = 0; i < 10; ++i)
    {
        clock += 200;
        bce->turn(EncoderBank::PositionBank, 0, 1, false);
    }
    const int slow = pending(spots.at(0), 0);
    QVERIFY2(slow > 0, qPrintable(QString::number(slow)));
    QCOMPARE(pending(spots.at(1), 0), -1);                 // the other spot is not aimed
    QVERIFY2(qAbs(slow - qRound(10 * 255.0 / 540.0)) <= 1, qPrintable(QString::number(slow)));
    // Ten quick ones (10 ms apart): faster, more than three times as far.
    for (int i = 0; i < 10; ++i)
    {
        clock += 10;
        bce->turn(EncoderBank::PositionBank, 0, 1, false);
    }
    const int fast = pending(spots.at(0), 0) - slow;
    QVERIFY2(fast > 3 * slow, qPrintable(QStringLiteral("slow %1, fast %2").arg(slow).arg(fast)));
    // Fine (the V-Pot pushed) never speeds up: a tenth of a degree a detent.
    const int before = pending(spots.at(0), 1);
    for (int i = 0; i < 20; ++i)
    {
        clock += 10;
        bce->turn(EncoderBank::PositionBank, 1, 1, true);
    }
    QVERIFY2(pending(spots.at(0), 1) - qMax(0, before) <= 2, qPrintable(QString::number(pending(spots.at(0), 1))));
    QCOMPARE(pending(spots.at(1), 1), -1);
    // ENTER keeps it as Spot 1's own position.
    QVERIFY(xtKey(xt, kXtEnter));
    settle();
    QVERIFY(!bce->hasPending());
}

/* Spare-keys plan step 3 (owner OK 12-18): inside a layer each strip's
   V-Pot is that light's attribute, position by default (push: pan / tilt);
   AUX makes it the light's colour part by part, BUSES its beam (zoom,
   focus), the key again position. At the cue's layers the key goes in
   first, as ▼ does. A turn is pending as a fader's is; ENTER keeps it. */
void SurfaceSim_Test::eachLightsVPotTurnsItsPositionColourOrBeam()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    BoardCueEdit *bce = m_doc->programmer()->boardCueEdit();
    using Lv = BoardTransport::Level;
    using VP = BoardTransport::VPots;

    // Two spots in All beside the dimmer: pan, tilt, dimmer, red, green, blue, zoom, focus.
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer(QStringLiteral("Test"));
    def->setModel(QStringLiteral("Attr Spot"));
    def->setType(QLCFixtureDef::MovingHead);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName(QStringLiteral("8ch"));
    const QList<QLCChannel::Preset> presets = {
        QLCChannel::PositionPan, QLCChannel::PositionTilt, QLCChannel::IntensityDimmer, QLCChannel::IntensityRed,
        QLCChannel::IntensityGreen, QLCChannel::IntensityBlue, QLCChannel::BeamZoomSmallBig,
        QLCChannel::BeamFocusNearFar };
    QLCFixtureHead head;
    for (int k = 0; k < presets.size(); ++k)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setPreset(presets.at(k));
        ch->setName(QStringLiteral("Ch %1").arg(k + 1));
        def->addChannel(ch);
        mode->insertChannel(ch, k);
        head.addChannel(k);
    }
    {
        // A gobo wheel: open, then a star.
        QLCChannel *gobo = new QLCChannel();
        gobo->setName(QStringLiteral("Gobo"));
        gobo->setGroup(QLCChannel::Gobo);
        gobo->setControlByte(QLCChannel::MSB);
        gobo->addCapability(new QLCCapability(0, 127, QStringLiteral("Open")));
        gobo->addCapability(new QLCCapability(128, 255, QStringLiteral("Star")));
        def->addChannel(gobo);
        mode->insertChannel(gobo, quint32(presets.size()));
        head.addChannel(quint32(presets.size()));
    }
    QLCPhysical ph;
    ph.setFocusPanMax(540);
    ph.setFocusTiltMax(270);
    ph.setLensDegreesMin(10);
    ph.setLensDegreesMax(40);
    mode->setPhysical(ph);
    mode->insertHead(-1, head);
    def->addMode(mode);
    FixtureGroup *all = m_doc->fixtureGroups().first();
    QList<Fixture *> spots;
    for (int i = 0; i < 2; ++i)
    {
        Fixture *spot = new Fixture(m_doc);
        spot->setName(QStringLiteral("Spot %1").arg(i + 1));
        spot->setFixtureDefinition(def, mode);
        // Universe 3, as the show's movers (show copy walk 12-23: a turn there never reached the stage).
        spot->setUniverse(2);
        spot->setAddress(20 + 9 * quint32(i));
        m_doc->addFixture(spot);
        all->assignFixture(spot->id());
        spots << spot;
    }
    QVERIFY(!m_doc->programmer()->focusController().present);     // no game pad
    auto pending = [bce](const Fixture *f, int ch) {
        const QHash<QPair<int, int>, uchar> w = bce->session()->pendingWrites();
        const QPair<int, int> k(int(f->universe()), int(f->address()) + ch);
        return w.contains(k) ? int(w.value(k)) : -1;
    };
    // A V-Pot turned clockwise @p n detents (Mackie: 1 a step), and its push.
    auto turn = [&xt](int strip, int n) {
        for (int i = 0; i < n; ++i)
            if (!xt.cc(1, 16 + strip, 1))
                return false;
        return true;
    };
    auto push = [&xt](int strip) { return xtKey(xt, 32 + strip); };
    const int kAux = 66, kBuses = 67;

    quint32 open = ShowTree::invalidId();
    BoardTransport::EditHandler h;
    h.showCue = [st](quint32 cueId) { st->pickCue(cueId); };
    h.openLayer = [&open, bce, st](quint32 cueId, quint32 layerId) {
        open = layerId;
        const ShowTree::Cue *c = st->cue(cueId);
        const ShowTree::Layer *l = c != nullptr ? c->layer(layerId) : nullptr;
        bce->setOpenLayer(cueId, l != nullptr ? l->target : ShowTree::Target());
    };
    h.openLayerId = [&open]() { return open; };
    bt->setEditHandler(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearEditHandler(); });
    const ShowTree::CueList *list = st->cueList(m_doc->controlMap()->runTabList());
    QVERIFY(list != nullptr && !list->cues.isEmpty());
    const quint32 c1 = list->cues.at(0).id;    // (the pointer goes with the next tree step)
    st->pickCue(c1);

    // Show Tree mode, ▶ opens the layer, ▼ goes into it: a fader a light.
    QVERIFY(xtKey(xt, kXtAudio));
    settle();
    QVERIFY(xtKey(xt, 99));
    QVERIFY(xtKey(xt, 97));
    settle();
    QCOMPARE(bt->level(u), Lv::Layer);
    int s1 = -1, s2 = -1;
    for (int i = 0; i < 8; ++i)
    {
        if (bt->stripFixture(u, i) == spots.at(0)->id())
            s1 = i;
        if (bt->stripFixture(u, i) == spots.at(1)->id())
            s2 = i;
    }
    QVERIFY2(s1 >= 0 && s2 >= 0, "the spots have no strips of their own");
    QCOMPARE(bt->vpotFamily(u), VP::Position);
    QCOMPARE(xt.lamp(128 + kAux), 127);         // lit: it has a job here

    // Position: Spot 2's V-Pot turns Spot 2's pan, Spot 1 stays where it is.
    /* A refresh reads the cue once, however many strips and lamps ask
       (show copy walk 12-23: on the February show each one resolved the
       whole list again, 760 ms a turn, and "P 51%" was gone before it
       was shown). */
    {
        const int lists = st->listsResolved(), levels = st->cueLevelsWorkedOut();
        bt->refresh(u);
        QVERIFY2(st->listsResolved() - lists <= 1, qPrintable(QString::number(st->listsResolved() - lists)));
        QVERIFY2(st->cueLevelsWorkedOut() - levels <= 1, qPrintable(QString::number(st->cueLevelsWorkedOut() - levels)));
    }
    QVERIFY(turn(s2, 5));
    settle();
    QVERIFY2(pending(spots.at(1), 0) > 0, qPrintable(QString::number(pending(spots.at(1), 0))));
    // ...and on the stage, in its own universe (show copy walk 12-23: on U3 it never got there).
    auto stage = [this](const Fixture *f, int ch) {
        QList<Universe *> us = m_doc->inputOutputMap()->claimUniverses();
        us.at(int(f->universe()))->processFaders();
        const int v = uchar(us.at(int(f->universe()))->preGMValues().at(int(f->address()) + ch));
        m_doc->inputOutputMap()->releaseUniverses(false);
        return v;
    };
    QCOMPARE(stage(spots.at(1), 0), pending(spots.at(1), 0));
    QCOMPARE(pending(spots.at(0), 0), -1);
    QVERIFY2(xtStripLine(m_stub, 1).value(s2).startsWith(QStringLiteral("P ")),
             qPrintable(xtStripLine(m_stub, 1).join(QLatin1Char('|'))));
    // Changed, not stored: green, as a ridden fader's (bench walk 12-22: it stayed white).
    QCOMPARE(bt->stripState(u, s2), BoardTransport::StripState::Changed);
    QCOMPARE(xtStripColours(m_stub).value(s2), 2);
    QCOMPARE(bt->stripState(u, s1), BoardTransport::StripState::Own);
    // Its push: tilt.
    QVERIFY(push(s2));
    QCOMPARE(bt->vpotPart(u, s2), int(BoardCueEdit::Tilt));
    QVERIFY(turn(s2, 3));
    settle();
    QVERIFY(pending(spots.at(1), 1) > 0);
    QCOMPARE(pending(spots.at(0), 1), -1);

    // AUX: the V-Pots are each light's colour, red first; its lamp engaged.
    QVERIFY(xtKey(xt, kAux));
    settle();
    QCOMPARE(bt->vpotFamily(u), VP::Colour);
    QCOMPARE(bt->level(u), Lv::Layer);           // the faders stay the lights' levels
    QCOMPARE(xt.lamp(128 + kAux), 1);
    QCOMPARE(bt->vpotPart(u, s1), int(BoardCueEdit::Red));
    QVERIFY2(xtStripLine(m_stub, 1).value(s1).startsWith(QStringLiteral("R ")),
             qPrintable(xtStripLine(m_stub, 1).join(QLatin1Char('|'))));
    const QByteArray cueLevels = st->cueLevels(c1).value(spots.at(0)->id());
    const int red = cueLevels.size() > 3 ? int(uchar(cueLevels.at(3))) : 0;
    QVERIFY(turn(s1, 3));
    settle();
    int v = -1;
    QVERIFY(bce->pendingColourPart(spots.at(0)->id(), 0, &v));
    QCOMPARE(v, qMin(255, red + 15));
    QVERIFY(!bce->pendingColourPart(spots.at(1)->id(), 0, nullptr));
    QVERIFY2(xtStripLine(m_stub, 1).value(s1) == QStringLiteral("R %1%").arg(qRound(v * 100.0 / 255.0)),
             qPrintable(xtStripLine(m_stub, 1).join(QLatin1Char('|'))));
    // A push: green, and its turn moves green alone.
    QVERIFY(push(s1));
    QCOMPARE(bt->vpotPart(u, s1), int(BoardCueEdit::Green));
    QVERIFY(turn(s1, 2));
    settle();
    int g = -1;
    QVERIFY(bce->pendingColourPart(spots.at(0)->id(), 1, &g));
    QVERIFY(bce->pendingColourPart(spots.at(0)->id(), 0, &v));
    QCOMPARE(v, qMin(255, red + 15));

    // BUSES: the beam, zoom first; a turn widens Spot 1's zoom alone.
    QVERIFY(xtKey(xt, kBuses));
    settle();
    QCOMPARE(bt->vpotFamily(u), VP::Beam);
    QCOMPARE(xt.lamp(128 + kAux), 127);
    QCOMPARE(xt.lamp(128 + kBuses), 1);
    // The gobo steps the show's gobo palettes: with none, it has no gobo part (bench walk 12-22).
    QCOMPARE(bt->vpotParts(spots.at(0)->id(), VP::Beam),
             QList<int>({ int(BoardCueEdit::Zoom), int(BoardCueEdit::Focus) }));
    {
        QLCPalette *star = new QLCPalette(QLCPalette::Gobo, m_doc);
        star->setName(QStringLiteral("Star"));
        QVERIFY(m_doc->addPalette(star));
        QCOMPARE(bt->vpotParts(spots.at(0)->id(), VP::Beam),
                 QList<int>({ int(BoardCueEdit::Zoom), int(BoardCueEdit::Focus), int(BoardCueEdit::Gobo) }));
        QVERIFY(m_doc->deletePalette(star->id()));
    }
    QVERIFY2(xtStripLine(m_stub, 1).value(s1).startsWith(QStringLiteral("Z ")),
             qPrintable(xtStripLine(m_stub, 1).join(QLatin1Char('|'))));
    // With no zoom look it starts at its widest: clockwise goes no further, and says so
    // (show copy walk 12-23: a silent turn on a spot at 18 of 12..18).
    QSignalSpy said(bt, &BoardTransport::said);
    QVERIFY(turn(s1, 4));
    settle();
    float deg = 0.0f;
    QVERIFY(bce->session()->pendingZoom(spots.at(0)->id(), deg));
    QCOMPARE(deg, 40.0f);
    QVERIFY2(lastSaid(said).contains(QStringLiteral("as far as it goes")), qPrintable(lastSaid(said)));
    QVERIFY(xt.cc(1, 16 + s1, 65));     // one detent back: narrower
    settle();
    QVERIFY(bce->session()->pendingZoom(spots.at(0)->id(), deg));
    QVERIFY2(deg < 40.0f, qPrintable(QString::number(deg)));
    QVERIFY2(!lastSaid(said).contains(QStringLiteral("as far as it goes")), qPrintable(lastSaid(said)));
    QVERIFY(!bce->session()->pendingZoom(spots.at(1)->id(), deg));
    QVERIFY(push(s1));
    QCOMPARE(bt->vpotPart(u, s1), int(BoardCueEdit::Focus));
    QVERIFY(turn(s1, 2));
    settle();
    int focus = -1;
    QVERIFY(bce->session()->pendingFocus(spots.at(0)->id(), focus));

    // BUSES again: position; nothing lit engaged.
    QVERIFY(xtKey(xt, kBuses));
    settle();
    QCOMPARE(bt->vpotFamily(u), VP::Position);
    QCOMPARE(xt.lamp(128 + kBuses), 127);
    // ENTER keeps it all.
    QVERIFY(bce->hasPending());
    QVERIFY(xtKey(xt, kXtEnter));
    settle();
    QVERIFY(!bce->hasPending());

    /* ▲ out to the cue's layers; AUX there stays there (owner 12-24): the
       V-Pots turn each layer's colour (layersVPotTurnsTheWholeLayer). */
    QVERIFY(xtKey(xt, 96));
    settle();
    QCOMPARE(bt->level(u), Lv::Cue);
    QVERIFY(xtKey(xt, kAux));
    settle();
    QCOMPARE(bt->level(u), Lv::Cue);
    QCOMPARE(bt->vpotFamily(u), VP::Colour);
    QCOMPARE(xt.lamp(128 + kAux), 1);
    // ▼ in: the lights' V-Pots on position, as always.
    QVERIFY(xtKey(xt, 97));
    settle();
    QCOMPARE(bt->level(u), Lv::Layer);
    QCOMPARE(bt->vpotFamily(u), VP::Position);
}

/* The owner, 12-24 (yes to: before a layer is opened, in Show Tree and
   Build, a strip's V-Pot acts on that strip's whole layer as it does on
   one light inside it: pan, push for tilt; colour after AUX; zoom, focus
   and gobo after BUSES). A turn moves every light of the layer by the same
   amount, so they keep their differences; the other layers stay as they
   are. A hazard's layer is never turned. Pending as a ride is: green,
   ENTER keeps it. Old code: the V-Pots were the Encoder bank's, on the
   open layer only, and AUX went into the open layer. */
void SurfaceSim_Test::layersVPotTurnsTheWholeLayer()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    BoardCueEdit *bce = m_doc->programmer()->boardCueEdit();
    using Lv = BoardTransport::Level;
    using VP = BoardTransport::VPots;
    using S = BoardTransport::StripState;

    // Two spots (pan, tilt, dimmer, red, green, blue, zoom) in their own group, a layer of cue 1.
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer(QStringLiteral("Test"));
    def->setModel(QStringLiteral("Layer Spot"));
    def->setType(QLCFixtureDef::MovingHead);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName(QStringLiteral("7ch"));
    const QList<QLCChannel::Preset> presets = {
        QLCChannel::PositionPan, QLCChannel::PositionTilt, QLCChannel::IntensityDimmer, QLCChannel::IntensityRed,
        QLCChannel::IntensityGreen, QLCChannel::IntensityBlue, QLCChannel::BeamZoomSmallBig };
    QLCFixtureHead head;
    for (int k = 0; k < presets.size(); ++k)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setPreset(presets.at(k));
        ch->setName(QStringLiteral("Ch %1").arg(k + 1));
        def->addChannel(ch);
        mode->insertChannel(ch, k);
        head.addChannel(k);
    }
    QLCPhysical ph;
    ph.setFocusPanMax(540);
    ph.setFocusTiltMax(270);
    ph.setLensDegreesMin(10);
    ph.setLensDegreesMax(40);
    mode->setPhysical(ph);
    mode->insertHead(-1, head);
    def->addMode(mode);
    FixtureGroup *movers = new FixtureGroup(m_doc);
    movers->setName(QStringLiteral("Movers"));
    m_doc->addFixtureGroup(movers);
    QList<Fixture *> spots;
    for (int i = 0; i < 2; ++i)
    {
        Fixture *spot = new Fixture(m_doc);
        spot->setName(QStringLiteral("Spot %1").arg(i + 1));
        spot->setFixtureDefinition(def, mode);
        spot->setUniverse(0);
        spot->setAddress(20 + 8 * quint32(i));
        m_doc->addFixture(spot);
        movers->assignFixture(spot->id());
        spots << spot;
    }
    const ShowTree::CueList *list = st->cueList(m_doc->controlMap()->runTabList());
    QVERIFY(list != nullptr && !list->cues.isEmpty());
    const quint32 c1 = list->cues.at(0).id;
    quint32 fullId = ShowTree::invalidId();
    for (const QLCPalette *p : m_doc->palettes())
        if (p->name() == QStringLiteral("Full"))
            fullId = p->id();
    QVERIFY(fullId != ShowTree::invalidId());
    ShowTree::Target t;
    t.groups << movers->id();
    const quint32 moversLayer = st->addLayer(c1, t);
    QVERIFY(moversLayer != ShowTree::invalidId());
    st->setLayerLook(c1, moversLayer, st->lookForPalette(fullId));

    auto pending = [bce](const Fixture *f, int ch) {
        const QHash<QPair<int, int>, uchar> w = bce->session()->pendingWrites();
        const QPair<int, int> k(int(f->universe()), int(f->address()) + ch);
        return w.contains(k) ? int(w.value(k)) : -1;
    };
    auto turn = [&xt](int strip, int n) {
        for (int i = 0; i < n; ++i)
            if (!xt.cc(1, 16 + strip, 1))
                return false;
        return true;
    };
    auto push = [&xt](int strip) { return xtKey(xt, 32 + strip); };
    const int kAux = 66, kBuses = 67;

    quint32 open = ShowTree::invalidId();
    BoardTransport::EditHandler h;
    h.showCue = [st](quint32 cueId) { st->pickCue(cueId); };
    h.openLayer = [&open, bce, st](quint32 cueId, quint32 layerId) {
        open = layerId;
        const ShowTree::Cue *c = st->cue(cueId);
        const ShowTree::Layer *l = c != nullptr ? c->layer(layerId) : nullptr;
        bce->setOpenLayer(cueId, l != nullptr ? l->target : ShowTree::Target());
    };
    h.openLayerId = [&open]() { return open; };
    bt->setEditHandler(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearEditHandler(); });
    QVERIFY(xtKey(xt, kXtAudio));
    st->pickCue(c1);
    settle();
    bt->refreshAll();
    settle();
    QCOMPARE(bt->level(u), Lv::Cue);
    int ms = -1;
    for (int i = 0; i < 8; ++i)
        if (bt->stripLayer(u, i) == moversLayer)
            ms = i;
    QVERIFY2(ms >= 0, "the Movers layer has no strip");
    QCOMPARE(open, ShowTree::invalidId());          // nothing opened
    QCOMPARE(bt->vpotFamily(u), VP::Position);
    QCOMPARE(bt->vpotPart(u, ms), int(BoardCueEdit::Pan));
    const QByteArray before1 = st->cueLevels(c1).value(spots.at(0)->id());
    const QByteArray before2 = st->cueLevels(c1).value(spots.at(1)->id());

    // Its V-Pot: both spots' pan, by the same amount; the board stays at the cue's layers.
    QVERIFY(turn(ms, 5));
    settle();
    QCOMPARE(bt->level(u), Lv::Cue);
    const int p1 = pending(spots.at(0), 0), p2 = pending(spots.at(1), 0);
    QVERIFY2(p1 > ((before1).size() > 0 ? int(uchar(before1.at(0))) : 0), qPrintable(QStringLiteral("%1 from %2").arg(p1).arg(((before1).size() > 0 ? int(uchar(before1.at(0))) : 0))));
    QCOMPARE(p2 - ((before2).size() > 0 ? int(uchar(before2.at(0))) : 0), p1 - ((before1).size() > 0 ? int(uchar(before1.at(0))) : 0));
    QVERIFY(pending(spots.at(0), 1) <= 0);          // tilt left where it was (0)
    QVERIFY2(xtStripLine(m_stub, 1).value(ms).startsWith(QStringLiteral("P ")),
             qPrintable(xtStripLine(m_stub, 1).join(QLatin1Char('|'))));
    // Not stored: green, as a ridden fader's; the Dim's layer is its own.
    QCOMPARE(bt->stripState(u, ms), S::Changed);
    QCOMPARE(xtStripColours(m_stub).value(ms), 2);
    QCOMPARE(bt->stripState(u, ms == 0 ? 1 : 0), S::Own);
    // Its push: tilt, both spots.
    QVERIFY(push(ms));
    QCOMPARE(bt->vpotPart(u, ms), int(BoardCueEdit::Tilt));
    QVERIFY(turn(ms, 3));
    settle();
    QVERIFY(pending(spots.at(0), 1) > 0);
    QCOMPARE(pending(spots.at(1), 1), pending(spots.at(0), 1));

    // AUX: each layer's colour, red first, both spots the same; still at the cue's layers.
    QVERIFY(xtKey(xt, kAux));
    settle();
    QCOMPARE(bt->level(u), Lv::Cue);
    QCOMPARE(bt->vpotFamily(u), VP::Colour);
    QCOMPARE(xt.lamp(128 + kAux), 1);
    QCOMPARE(bt->vpotPart(u, ms), int(BoardCueEdit::Red));
    QVERIFY2(xtStripLine(m_stub, 1).value(ms).startsWith(QStringLiteral("R ")),
             qPrintable(xtStripLine(m_stub, 1).join(QLatin1Char('|'))));
    const int red = before1.size() > 3 ? int(uchar(before1.at(3))) : 0;
    QVERIFY(turn(ms, 2));
    settle();
    int v1 = -1, v2 = -1;
    QVERIFY(bce->session()->pendingColourPart(spots.at(0)->id(), 0, v1));
    QVERIFY(bce->session()->pendingColourPart(spots.at(1)->id(), 0, v2));
    QCOMPARE(v1, qMin(255, red + 10));
    QCOMPARE(v2, v1);
    QVERIFY2(xtStripLine(m_stub, 1).value(ms) == QStringLiteral("R %1%").arg(qRound(v1 * 100.0 / 255.0)),
             qPrintable(xtStripLine(m_stub, 1).join(QLatin1Char('|'))));

    // BUSES: the beam, zoom; both spots' zoom narrower.
    QVERIFY(xtKey(xt, kBuses));
    settle();
    QCOMPARE(bt->vpotFamily(u), VP::Beam);
    QCOMPARE(xt.lamp(128 + kBuses), 1);
    QCOMPARE(bt->vpotPart(u, ms), int(BoardCueEdit::Zoom));
    QVERIFY(xt.cc(1, 16 + ms, 65));
    settle();
    float d1 = 0.0f, d2 = 0.0f;
    QVERIFY(bce->session()->pendingZoom(spots.at(0)->id(), d1));
    QVERIFY(bce->session()->pendingZoom(spots.at(1)->id(), d2));
    QVERIFY2(d1 < 40.0f, qPrintable(QString::number(d1)));
    QCOMPARE(d2, d1);
    // BUSES again: position.
    QVERIFY(xtKey(xt, kBuses));
    settle();
    QCOMPARE(bt->vpotFamily(u), VP::Position);

    // ENTER keeps it all in cue 1; nothing was opened.
    QVERIFY(bce->hasPending());
    QVERIFY(xtKey(xt, kXtEnter));
    settle();
    QVERIFY(!bce->hasPending());
    QCOMPARE(open, ShowTree::invalidId());
    const QByteArray after1 = st->cueLevels(c1).value(spots.at(0)->id());
    QCOMPARE(((after1).size() > 0 ? int(uchar(after1.at(0))) : 0), p1);

    // Two reds in the layer (Spot 2's its own, stored): a click moves each by the same 5.
    {
        bce->setOpenLayer(c1, t);
        QList<int> six;
        for (int i = 0; i < 6; ++i)
            six << qMax(0, bt->lightColourValueOf(u, spots.at(1)->id(), i, c1));
        QVERIFY(bce->setColourPart(spots.at(1)->id(), 0, 200, six));
        QString no;
        QVERIFY2(bce->record(&no), qPrintable(no));
        bce->clearOpenLayer();
        settle();
    }
    const int r1 = bt->lightColourValueOf(u, spots.at(0)->id(), 0, c1);
    const int r2 = bt->lightColourValueOf(u, spots.at(1)->id(), 0, c1);
    QCOMPARE(r2, 200);
    QVERIFY(r1 != r2);
    QVERIFY(xtKey(xt, kAux));
    settle();
    QCOMPARE(bt->vpotFamily(u), VP::Colour);
    QVERIFY(turn(ms, 1));
    settle();
    QVERIFY(bce->session()->pendingColourPart(spots.at(0)->id(), 0, v1));
    QVERIFY(bce->session()->pendingColourPart(spots.at(1)->id(), 0, v2));
    QCOMPARE(v1, r1 + 5);
    QCOMPARE(v2, r2 + 5);
    QVERIFY(xtKey(xt, kXtCancel));
    settle();
    QVERIFY(!bce->hasPending());
    QVERIFY(xtKey(xt, kAux));       // back on position
    settle();

    // A hazard's layer: its V-Pot turns nothing, and says why.
    for (Fixture *f : spots)
        f->setBehaviourSetting(Fixture::HazardRunningBehaviour);
    st->pickCue(c1);
    settle();
    bt->refreshAll();
    settle();
    for (int i = 0; i < 8; ++i)
        if (bt->stripLayer(u, i) == moversLayer)
            ms = i;
    QCOMPARE(bt->stripState(u, ms), S::Hazard);
    QSignalSpy said(bt, &BoardTransport::said);
    QVERIFY(turn(ms, 2));
    settle();
    QVERIFY(!bce->hasPending());
    QVERIFY2(lastSaid(said).contains(QStringLiteral("hazard")), qPrintable(lastSaid(said)));
}

namespace
{
/* A light of one channel (a plain dimmer) at @p address, in a group of its
   own, and the Show Tree target that is that group. */
ShowTree::Target oneLight(Doc *doc, const QString &name, quint32 address)
{
    Fixture *f = new Fixture(doc);
    f->setName(name);
    f->setUniverse(0);
    f->setAddress(address);
    f->setChannels(1);
    doc->addFixture(f);
    FixtureGroup *g = new FixtureGroup(doc);
    g->setName(name);
    doc->addFixtureGroup(g);
    g->assignFixture(f->id());
    ShowTree::Target t;
    t.groups << g->id();
    return t;
}

QLCPalette *fullPalette(Doc *doc)
{
    for (QLCPalette *p : doc->palettes())
        if (p->name() == QLatin1String("Full"))
            return p;
    return nullptr;
}
}

/* The owner on the real X-Touch, 2026-12-26: a hit's meter "doesn't appear
   to match timing". It went dark the moment the hit stopped, while its
   lights still faded out (a hit's looks keep their faders on the universe
   until they are dark). Frame by frame from the press to the end of its
   fade out, a hit's strip reads what its lights put out. */
void SurfaceSim_Test::aHitsMeterLastsAsLongAsItsLights()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    bt->holdMeterTimer(true);
    const auto meterTimer = qScopeGuard([bt]() { bt->holdMeterTimer(false); });
    QLCPalette *full = fullPalette(m_doc);
    QVERIFY(full != nullptr);
    // A spot cue 1 leaves dark, and a hit of cue 1 on it: up in 200 ms, held 300, out in 600.
    const ShowTree::Target spot = oneLight(m_doc, QStringLiteral("Spot"), 50);
    const ShowTree::CueList *list = st->cueList(m_doc->controlMap()->runTabList());
    QVERIFY(list != nullptr && !list->cues.isEmpty());
    const quint32 c1 = list->cues.at(0).id;
    const quint32 hit = st->addHit(ShowTree::HitScope::Cue, c1, QStringLiteral("Stab"));
    QVERIFY(hit != ShowTree::invalidId());
    QVERIFY(st->setLayerLook(hit, st->addLayer(hit, spot), st->lookForPalette(full->id())));
    ShowTree::Cue c = *st->cue(hit);
    c.fadeIn = 200;
    c.hold = 300;
    c.fadeOut = 600;
    QVERIFY(st->setCue(c));
    const Function *fn = m_doc->function(st->lookFunction(hit));
    QVERIFY(fn != nullptr);

    QVERIFY(xtKey(xt, kXtAudio));
    QCOMPARE(bt->mode(u), BoardTransport::ShowTree);
    st->pickCue(c1);
    settle();
    bt->refreshAll();
    settle();
    int hs = -1;
    for (int s = 0; s < 8 && hs < 0; ++s)
        if (bt->stripHit(u, s) == hit)
            hs = s;
    QVERIFY2(hs >= 0, "the hit has no strip");

    SteppedShow show(m_doc);
    Universe *uni = m_doc->inputOutputMap()->universe(0);
    QVERIFY(uni != nullptr);
    show.wait(200);
    bt->meterTick();
    QCOMPARE(bt->meterLevels(u).at(hs), 0);             // not fired: dark
    QCOMPARE(int(uchar(uni->preGMValues().at(50))), 0);

    QVERIFY(st->pressHit(hit));
    st->releaseHit(hit);
    int up = 0, tail = 0;
    bool stopped = false;
    QStringList wrong;
    for (int i = 0; i < 100; ++i)                       // 2 s: in, held, out, dark
    {
        show.step();
        bt->meterTick();
        const int out = int(uchar(uni->preGMValues().at(50)));
        const int meter = bt->meterLevels(u).at(hs);
        stopped = stopped || (up > 0 && !fn->isRunning());
        up += out > 0 ? 1 : 0;
        tail += stopped && out > 0 ? 1 : 0;
        if (meter != out)
            wrong << QStringLiteral("%1 ms: out %2, meter %3").arg((i + 1) * int(MasterTimer::tick())).arg(out).arg(meter);
    }
    QVERIFY2(stopped, "the hit never ended by itself");
    QVERIFY2(tail >= 10, qPrintable(QStringLiteral("only %1 frames of fade out after it stopped").arg(tail)));
    QVERIFY2(wrong.isEmpty(), qPrintable(wrong.mid(0, 6).join(QStringLiteral("; "))));
    QCOMPARE(bt->meterLevels(u).at(hs), 0);             // out: dark again
}

/* The owner, 2026-12-26: "we might need to hilight which it is about to go on
   next". A key with the Fire Hit job (the cue's hits in turn from H1, or the
   one picked) names the hit it fires next: on that hit's strip in place of
   its level, and on the display ("ALT H2"), whichever page the strips are on.
   A key light can't be dimmed in Mackie Control. With no key that has the
   job (the X-Touch's own MARKER to DROP are H1 to H4), nothing says "next". */
void SurfaceSim_Test::theHitFireHitTakesNextIsNamedOnItsStripAndTheDisplay()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    const int kCues = 62, kAlt = 201 - 128;
    QLCPalette *full = fullPalette(m_doc);
    QVERIFY(full != nullptr);
    const ShowTree::CueList *list = st->cueList(cm->runTabList());
    QVERIFY(list != nullptr && !list->cues.isEmpty());
    const quint32 c1 = list->cues.at(0).id;
    quint32 hits[2];
    int k = 0;
    for (const QString &name : { QStringLiteral("Stab"), QStringLiteral("Rise") })
    {
        hits[k] = st->addHit(ShowTree::HitScope::Cue, c1, name);
        QVERIFY(hits[k] != ShowTree::invalidId());
        const ShowTree::Target t = oneLight(m_doc, name, quint32(50 + k));
        QVERIFY(st->setLayerLook(hits[k], st->addLayer(hits[k], t), st->lookForPalette(full->id())));
        ++k;
    }
    QVERIFY(xtKey(xt, kXtAudio));
    st->pickCue(c1);
    settle();
    bt->refreshAll();
    settle();
    int strip[2] = { -1, -1 };
    for (int s = 0; s < 8; ++s)
        for (int i = 0; i < 2; ++i)
            if (bt->stripHit(u, s) == hits[i])
                strip[i] = s;
    QVERIFY(strip[0] >= 0 && strip[1] >= 0);
    auto shown = [&xt](const QString &text) {
        const QString want = text.leftJustified(10, QLatin1Char(' '), true);
        for (int i = 0; i < 10; ++i)
            if (xt.lamp(quint32(73 - i)) != int(BoardTransport::mcuSegment(want.at(i))))
                return false;
        return true;
    };

    // No key has Fire Hit: each hit's strip says its level, the display nothing.
    QVERIFY(cm->fireHitControls().isEmpty());
    QStringList lower = xtStripLine(m_stub, 1);
    QCOMPARE(lower.value(strip[0]), QStringLiteral("100%"));
    QCOMPARE(lower.value(strip[1]), QStringLiteral("100%"));
    QVERIFY(shown(QString()));

    // ALT given Fire Hit: H1 is next, by ALT's name, on its strip and the display.
    cm->setBinding(ControlMap::Binding(u, 201, ControlMap::job(ControlMap::FireHitTarget), ControlMap::Momentary));
    QCOMPARE(cm->fireHitControls().size(), 1);
    QCOMPARE(bt->fireHitFace(u), QStringLiteral("ALT"));
    QCOMPARE(st->nextHitToFire(), hits[0]);
    bt->refreshAll();
    settle();
    lower = xtStripLine(m_stub, 1);
    QCOMPARE(lower.value(strip[0]), QStringLiteral("ALT"));
    QCOMPARE(lower.value(strip[1]), QStringLiteral("100%"));
    QVERIFY2(shown(QStringLiteral("ALT H1")), "the display does not say ALT H1");

    // ALT pressed: H1 fires, H2 is next, at once (no refresh asked for).
    QVERIFY(xtKey(xt, kAlt));
    settle();
    QCOMPARE(st->nextHitToFire(), hits[1]);
    lower = xtStripLine(m_stub, 1);
    QCOMPARE(lower.value(strip[0]), QStringLiteral("100%"));
    QCOMPARE(lower.value(strip[1]), QStringLiteral("ALT"));
    QVERIFY2(shown(QStringLiteral("ALT H2")), "the display does not say ALT H2");
    QVERIFY(xtKey(xt, kAlt));
    settle();
    QCOMPARE(st->nextHitToFire(), hits[0]);             // round to H1 again
    QVERIFY(shown(QStringLiteral("ALT H1")));

    // A Fire Hit key on no board (it takes the job from ALT): "NEXT" on the strip, the display too.
    cm->setBinding(ControlMap::Binding(u + 50, 7, ControlMap::job(ControlMap::FireHitTarget), ControlMap::Momentary));
    QCOMPARE(cm->fireHitControls().size(), 1);
    QCOMPARE(bt->fireHitFace(u), QString());
    QCOMPARE(bt->fireHitKeyName(u), BoardTransport::tr("NEXT"));
    bt->refreshAll();
    settle();
    QCOMPARE(xtStripLine(m_stub, 1).value(strip[0]), BoardTransport::tr("NEXT"));
    QVERIFY(shown(BoardTransport::tr("NEXT") + QStringLiteral(" H1")));

    // Cues mode: no hits on the strips, the display blank.
    QVERIFY(xtKey(xt, kCues));
    QCOMPARE(bt->mode(u), BoardTransport::Cues);
    QVERIFY(shown(QString()));
}


/* Spare-keys plan step 4 (owner OK 12-18): OUTPUTS puts the open layer's
   effect on the faders straight from the cue's layers; the jog swaps the
   effect for the next of its kind, live; each swap undoes the one before
   (one step however far it spins); ENTER keeps it, UNDO puts the one it
   was back; OUTPUTS again goes back up. */
void SurfaceSim_Test::aStripsMeterIsWhatItsLayerPutsOutNow()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    InputOutputMap *iom = m_doc->inputOutputMap();
    const int kAux = 66, kCues = 62;
    QVERIFY(SurfaceLayout::forProfile(QStringLiteral("Behringer X-Touch")).strips().mcuMeters);
    qint64 now = 100000;
    bt->setClock([&now]() { return now; });
    const auto realClock = qScopeGuard([bt]() { bt->setClock(nullptr); });
    // The meters read here only when the test says (a busy machine fires their timer in a wait).
    bt->holdMeterTimer(true);
    const auto meterTimer = qScopeGuard([bt]() { bt->holdMeterTimer(false); });

    // A wash (dimmer, red, green, blue) in red, and a hazer: each its own layer of cue 1, after runList()'s Dim.
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer(QStringLiteral("Test"));
    def->setModel(QStringLiteral("Meter Wash"));
    def->setType(QLCFixtureDef::ColorChanger);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName(QStringLiteral("4ch"));
    const QList<QLCChannel::Preset> presets = { QLCChannel::IntensityDimmer, QLCChannel::IntensityRed,
                                                QLCChannel::IntensityGreen, QLCChannel::IntensityBlue };
    QLCFixtureHead head;
    for (int k = 0; k < presets.size(); ++k)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setPreset(presets.at(k));
        ch->setName(QStringLiteral("Ch %1").arg(k + 1));
        def->addChannel(ch);
        mode->insertChannel(ch, k);
        head.addChannel(k);
    }
    mode->insertHead(-1, head);
    def->addMode(mode);
    Fixture *wash = new Fixture(m_doc);
    wash->setName(QStringLiteral("Wash"));
    wash->setFixtureDefinition(def, mode);
    wash->setUniverse(0);
    wash->setAddress(10);
    m_doc->addFixture(wash);
    Fixture *haze = new Fixture(m_doc);
    haze->setName(QStringLiteral("Hazer"));
    haze->setUniverse(0);
    haze->setAddress(40);
    haze->setChannels(1);
    m_doc->addFixture(haze);
    haze->setBehaviourSetting(Fixture::HazardRunningBehaviour);
    QVERIFY(FixtureRest::isHazard(haze));
    QLCPalette *full = nullptr;
    for (QLCPalette *p : m_doc->palettes())
        if (p->name() == QLatin1String("Full"))
            full = p;
    QVERIFY(full != nullptr);
    QLCPalette *red = new QLCPalette(QLCPalette::Color, m_doc);
    red->setName(QStringLiteral("Red"));
    red->setValue(QColor(255, 0, 0));
    QVERIFY(m_doc->addPalette(red));
    const ShowTree::CueList *list = st->cueList(m_doc->controlMap()->runTabList());
    QVERIFY(list != nullptr && !list->cues.isEmpty());
    const quint32 c1 = list->cues.at(0).id;
    const quint32 dimLayer = list->cues.at(0).layers.first().id;
    // Copied now: adding the hit below adds a list, which can move the one this points into.
    const ShowTree::Target dimTarget = list->cues.at(0).layers.first().target;
    quint32 layerOf[2] = { ShowTree::invalidId(), ShowTree::invalidId() };
    int k = 0;
    for (Fixture *f : { wash, haze })
    {
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(f->name());
        m_doc->addFixtureGroup(g);
        g->assignFixture(f->id());
        ShowTree::Target t;
        t.groups << g->id();
        layerOf[k] = st->addLayer(c1, t, f->name());
        QVERIFY(layerOf[k] != ShowTree::invalidId());
        QVERIFY(st->setLayerLook(c1, layerOf[k], st->lookForPalette(full->id())));
        ++k;
    }
    QVERIFY(st->setLayerLook(c1, layerOf[0], st->lookForPalette(red->id())));
    // A hit of cue 1 on what its first layer lights (Dim): its strip after the layers.
    const quint32 hit = st->addHit(ShowTree::HitScope::Cue, c1, QStringLiteral("Stab"));
    QVERIFY(hit != ShowTree::invalidId());
    st->setLayerLook(hit, st->addLayer(hit, dimTarget), st->lookForPalette(full->id()));
    Function *hitFn = m_doc->function(st->lookFunction(hit));
    QVERIFY(hitFn != nullptr);
    BoardTransport::EditHandler h;
    h.showCue = [st](quint32 cueId) { st->pickCue(cueId); };
    bt->setEditHandler(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearEditHandler(); });

    /* The meters' messages since the last look: (strip, value), each two
       bytes on the wire (D0 on MIDI channel 1, strip << 4 | value). */
    auto meters = [&xt]() {
        QList<QPair<int, int>> out;
        for (const SimMidiDevice::Out &o : xt.takeMeters())
        {
            if (o.channel != SimMidiDevice::kMeterChannel)
                continue;
            if (o.midi.size() != 2 || uchar(o.midi.at(0)) != 0xD0)
                return QList<QPair<int, int>>() << qMakePair(-1, int(o.midi.size()));
            out << qMakePair(int(uchar(o.midi.at(1))) >> 4, int(uchar(o.midi.at(1))) & 0x0F);
        }
        return out;
    };
    auto sentTo = [](const QList<QPair<int, int>> &m, int strip) {
        QList<int> v;
        for (const auto &p : m)
            if (p.first == strip)
                v << p.second;
        return v;
    };

    // Cues mode: no meters, nothing sent.
    st->pickCue(c1);
    settle();
    bt->refreshAll();
    bt->meterTick();
    QVERIFY(!bt->showsMeters(u));
    QVERIFY(bt->meterLevels(u).isEmpty());
    QVERIFY(meters().isEmpty());

    // Show Tree mode: Dim, Wash and Hazer on strips 1-3.
    QVERIFY(xtKey(xt, kXtAudio));
    st->pickCue(c1);
    settle();
    bt->refreshAll();
    settle();
    const int ds = 0, ws = 1, hs = 2, hits = 3;
    QCOMPARE(bt->stripLayer(u, ds), dimLayer);
    QCOMPARE(bt->stripLayer(u, ws), layerOf[0]);
    QCOMPARE(bt->stripLayer(u, hs), layerOf[1]);
    QCOMPARE(bt->stripHit(u, hits), hit);
    QCOMPARE(dimLevel(m_doc), 255);
    QVERIFY(bt->showsMeters(u));
    meters();
    bt->meterTick();
    QList<int> lv = bt->meterLevels(u);
    QCOMPARE(lv.size(), 8);
    QCOMPARE(lv.at(ds), 255);
    QCOMPARE(lv.at(ws), 255);                   // its dimmer
    QCOMPARE(lv.at(hs), -1);                    // a hazard's layer: never a meter
    QCOMPARE(lv.at(hits), 0);                   // a hit not fired: dark, though the cue lights Dim
    QCOMPARE(lv.at(4), -1);                     // a spare strip
    QList<QPair<int, int>> m = meters();
    QVERIFY2(!m.contains(qMakePair(-1, 3)), "a meter went out as three bytes");
    QCOMPARE(sentTo(m, ds), QList<int>{ 12 });  // 0xC, 100 %: the top LED under the red one (0xD lit the red one)
    QCOMPARE(sentTo(m, ws), QList<int>{ 12 });
    QCOMPARE(sentTo(m, hs), QList<int>{ 0 });   // dark, once (whatever lit it before: Logic's)
    QCOMPARE(sentTo(m, hits), QList<int>{ 0 });
    QCOMPARE(sentTo(m, 4), QList<int>{ 0 });

    /* Held there: each lit one again on every tick, the dark ones not. The
       board lets a meter fall by itself: sent 200 ms apart, each held
       meter's top light blinked on the owner's X-Touch (2026-12-26). */
    QVERIFY(BoardTransport::kMeterTickMs <= 100);
    for (int tick = 0; tick < 3; ++tick)
    {
        now += BoardTransport::kMeterTickMs;
        bt->meterTick();
        m = meters();
        QCOMPARE(sentTo(m, ds), QList<int>{ 12 });
        QCOMPARE(sentTo(m, ws), QList<int>{ 12 });
        QCOMPARE(m.size(), 2);
    }
    // A level that reads 0 % on the strip is dark; any more lights the first LED.
    QCOMPARE(int(BoardTransport::mcuMeterValue(0)), 0);
    QCOMPARE(int(BoardTransport::mcuMeterValue(1)), 0);
    QCOMPARE(int(BoardTransport::mcuMeterValue(2)), 1);
    QCOMPARE(int(BoardTransport::mcuMeterValue(255)), 12);

    // The hit fired: its strip reads its lights while it plays; stopped, dark again.
    hitFn->start(m_doc->masterTimer(), FunctionParent::master());
    QCOMPARE(dimLevel(m_doc), 255);
    QVERIFY(hitFn->isRunning());
    bt->meterTick();
    QCOMPARE(bt->meterLevels(u).at(hits), 255);
    QCOMPARE(sentTo(meters(), hits), QList<int>{ 12 });
    hitFn->stop(FunctionParent::master());
    dimLevel(m_doc);
    QVERIFY(!hitFn->isRunning());
    bt->meterTick();
    QCOMPARE(bt->meterLevels(u).at(hits), 0);
    QCOMPARE(sentTo(meters(), hits), QList<int>{ 0 });

    /* The output moves under the cue (a chase, an effect: here a writer
       over it): the meter follows on its own tick, the fader holds still. */
    Universe *uni = iom->universe(0);
    QVERIFY(uni != nullptr);
    QSharedPointer<GenericFader> over = uni->requestFader(Universe::Override);
    {
        GenericFader::ChannelRef fc = over->getChannelFader(m_doc, uni, Fixture::invalidId(), 0);
        fc->addFlag(FadeChannel::Override);
        fc->setStart(64);
        fc->setCurrent(64);
        fc->setTarget(64);
    }
    const auto dropOver = qScopeGuard([uni, over]() { uni->dismissFader(over); });
    QCOMPARE(dimLevel(m_doc), 64);
    const int motorBefore = xt.lampMessages(513u + 4096u * ds);
    bt->meterTick();
    QCOMPARE(bt->meterLevels(u).at(ds), 64);
    QCOMPARE(int(BoardTransport::mcuMeterValue(64)), 3);
    m = meters();
    QCOMPARE(sentTo(m, ds), QList<int>{ 3 });
    QCOMPARE(sentTo(m, ws), QList<int>{ 12 });  // unchanged: again, as on every tick
    QCOMPARE(xt.lampMessages(513u + 4096u * ds), motorBefore);

    // AUX: the colour V-Pots; the wash's meter is its red now, the V-Pot's push: its green (none).
    QVERIFY(xtKey(xt, kAux));
    QCOMPARE(bt->vpotFamily(u), BoardTransport::VPots::Colour);
    QCOMPARE(bt->vpotPart(u, ws), int(BoardCueEdit::Red));
    dimLevel(m_doc);
    bt->meterTick();
    QCOMPARE(bt->meterLevels(u).at(ws), 255);
    QCOMPARE(bt->meterLevels(u).at(ds), 64);    // no colour: its level still
    QVERIFY(xtKey(xt, 32 + ws));
    QCOMPARE(bt->vpotPart(u, ws), int(BoardCueEdit::Green));
    meters();
    bt->meterTick();
    QCOMPARE(bt->meterLevels(u).at(ws), 0);
    QCOMPARE(sentTo(meters(), ws), QList<int>{ 0 });
    QVERIFY(xtKey(xt, kAux));
    QCOMPARE(bt->vpotFamily(u), BoardTransport::VPots::Position);
    bt->meterTick();
    QCOMPARE(bt->meterLevels(u).at(ws), 255);

    // MUTE on the wash: it plays nothing, its meter has nothing; again: back.
    QVERIFY(xtKey(xt, kXtMute1 + ws));
    QVERIFY(st->isPreviewMuted(c1, layerOf[0]));
    meters();
    bt->meterTick();
    QCOMPARE(bt->meterLevels(u).at(ws), -1);
    QCOMPARE(sentTo(meters(), ws), QList<int>{ 0 });
    QVERIFY(xtKey(xt, kXtMute1 + ws));
    dimLevel(m_doc);
    bt->meterTick();
    QCOMPARE(bt->meterLevels(u).at(ws), 255);

    /* The wash patched elsewhere: its meter reads it there, a turn later
       (each light's channels are kept until the patch changes). The cue
       still plays the old address until it starts again; the new one has
       a writer of its own. */
    wash->setAddress(5);
    {
        GenericFader::ChannelRef fc = over->getChannelFader(m_doc, uni, wash->id(), 0);
        fc->addFlag(FadeChannel::Override);
        fc->setStart(200);
        fc->setCurrent(200);
        fc->setTarget(200);
    }
    settle();
    dimLevel(m_doc);
    QCOMPARE(int(uchar(uni->preGMValues().at(5))), 200);
    QCOMPARE(int(uchar(uni->preGMValues().at(10))), 255);
    bt->meterTick();
    QCOMPARE(bt->meterLevels(u).at(ws), 200);

    /* A frame being built (the universe thread holding its frame) is never
       waited for: the tick keeps the last frame it read and goes on. */
    std::atomic<bool> held(false), release(false);
    QThread *frame = QThread::create([uni, &held, &release]() {
        uni->m_frameMutex.lock();
        held = true;
        while (!release)
            QThread::msleep(5);
        uni->m_frameMutex.unlock();
    });
    frame->start();
    // No event loop while the frame is held (QTRY_VERIFY runs one): a refresh waiting in it reads this frame, for good.
    QElapsedTimer waited;
    waited.start();
    while (!held && waited.elapsed() < 5000)
        QThread::msleep(1);
    if (!held)
    {
        release = true;
        frame->wait();
        delete frame;
        QFAIL("the frame thread never took the frame in 5 s");
    }
    QElapsedTimer took;
    took.start();
    bt->meterTick();
    const qint64 ms = took.elapsed();
    release = true;
    frame->wait();
    delete frame;
    QVERIFY2(ms < 500, qPrintable(QStringLiteral("the tick waited %1 ms for the frame").arg(ms)));
    QCOMPARE(bt->meterLevels(u).at(ds), 64);
    QVERIFY(bt->lastMeterTickNs() > 0);

    // None of it in the Board Log (tens a second): only that meters went on.
    const QList<SurfaceBoardLog::Entry> log = m_doc->surfaceSetup()->boardLog()->entries(u);
    for (const SurfaceBoardLog::Entry &e : log)
        QVERIFY2(e.bytes.isEmpty() || uchar(e.bytes.at(0)) != 0xD0, qPrintable(e.text));
    QVERIFY(m_doc->surfaceSetup()->boardLog()->text(u).contains(QStringLiteral("Meters on")));

    // Back to Cues: the lit meters dark at once, no more meters.
    QVERIFY(bt->meterMessages() > 0);
    meters();
    QVERIFY(xtKey(xt, kCues));
    QCOMPARE(bt->mode(u), BoardTransport::Cues);
    QVERIFY(!bt->showsMeters(u));
    m = meters();
    QCOMPARE(sentTo(m, ds), QList<int>{ 0 });
    QCOMPARE(sentTo(m, ws), QList<int>{ 0 });
    const int sent = bt->meterMessages();
    now += 1000;
    bt->meterTick();
    QCOMPARE(bt->meterMessages(), sent);
    QVERIFY(m_doc->surfaceSetup()->boardLog()->text(u).contains(QStringLiteral("Meters off")));
}

void SurfaceSim_Test::outputsPutsTheEffectOnTheFadersAndTheJogSwapsIt()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    using Lv = BoardTransport::Level;
    const ShowTree::CueList *list = st->cueList(m_doc->controlMap()->runTabList());
    QVERIFY(list != nullptr && !list->cues.isEmpty());
    const quint32 c1 = list->cues.at(0).id;
    const quint32 layer1 = list->cues.at(0).layers.first().id;
    const quint32 listId = list->id;      // (the pointer goes with the next tree step)
    // The UI's effect list, faked: three effects of a kind; a swap is a real Show Tree
    // step (here the cue's name, so the test reads which one plays).
    const QStringList names = { QStringLiteral("Alpha"), QStringLiteral("Beta"), QStringLiteral("Gamma") };
    QVERIFY(st->renameNode(c1, QStringLiteral("Alpha")));
    auto playing = [st, c1]() { return st->cue(c1)->name; };
    BoardTransport::EffectSetting speed;
    speed.key = QStringLiteral("Effect.Dimmer");
    speed.param = QStringLiteral("speed");
    speed.label = QStringLiteral("Speed");
    speed.text = QStringLiteral("5.0");
    speed.max = 10.0;
    speed.value = 5.0;
    quint32 open = ShowTree::invalidId();
    QList<int> chosen;
    BoardTransport::EditHandler h;
    h.openLayer = [&open](quint32, quint32 layerId) { open = layerId; };
    h.openLayerId = [&open]() { return open; };
    h.effectSettings = [&](quint32 cueId, quint32 layerId) {
        return cueId == c1 && layerId == layer1 ? QList<BoardTransport::EffectSetting>{ speed }
                                                : QList<BoardTransport::EffectSetting>();
    };
    h.effectChoices = [&](quint32 cueId, quint32 layerId, int *current) {
        if (current != nullptr)
            *current = int(names.indexOf(playing()));
        return cueId == c1 && layerId == layer1 ? names : QStringList();
    };
    h.effectName = [&](quint32, quint32) { return playing() + QStringLiteral(" look"); };
    h.chooseEffect = [&](quint32 cueId, quint32 layerId, int index) {
        chosen << index;
        return cueId == c1 && layerId == layer1 && st->renameNode(c1, names.value(index));
    };
    bt->setEditHandler(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearEditHandler(); });
    QSignalSpy said(bt, &BoardTransport::said);
    const int kOutputs = 68;
    auto jog = [&xt](int steps) {
        for (int i = 0; i < qAbs(steps); ++i)
            if (!xt.cc(1, 60, steps > 0 ? 1 : 65))
                return false;
        return true;
    };

    QVERIFY(xtKey(xt, kXtAudio));
    st->pickCue(c1);
    settle();
    QVERIFY(xtKey(xt, 99));             // ▶: All open
    settle();
    QCOMPARE(bt->level(u), Lv::Cue);
    QCOMPARE(xt.lamp(128 + kOutputs), 127);
    // OUTPUTS at the cue's layers: straight into All's effect.
    QVERIFY(xtKey(xt, kOutputs));
    settle();
    QCOMPARE(bt->level(u), Lv::Effect);
    QCOMPARE(xt.lamp(128 + kOutputs), 1);
    QCOMPARE(xtStripLine(m_stub, 0).value(0), QStringLiteral("Speed"));
    const int depth = st->undoDepth();

    // The jog: Beta on stage, pending; ENTER lit; said how to keep or undo it.
    QVERIFY(jog(1));
    settle();
    QCOMPARE(playing(), QStringLiteral("Beta"));
    QVERIFY(bt->effectPickPending(u));
    QCOMPARE(xt.lamp(128 + kXtEnter), 1);
    QVERIFY2(lastSaid(said).contains(QStringLiteral("ENTER keeps"))
                 && lastSaid(said).contains(QStringLiteral("puts Alpha look back")),
             qPrintable(lastSaid(said)));
    // On to Gamma: Beta's swap undone first, so it is one step whatever the spin.
    QVERIFY(jog(1));
    settle();
    QCOMPARE(playing(), QStringLiteral("Gamma"));
    QCOMPARE(st->undoDepth(), depth + 1);
    // UNDO: Alpha back, nothing pending, no step left.
    QVERIFY(xtKey(xt, kXtUndo));
    settle();
    QCOMPARE(playing(), QStringLiteral("Alpha"));
    QVERIFY(!bt->effectPickPending(u));
    QCOMPARE(st->undoDepth(), depth);
    // Back past the start (it wraps): Gamma; forward again to Alpha: no swap at all.
    chosen.clear();
    QVERIFY(jog(-1));
    settle();
    QCOMPARE(playing(), QStringLiteral("Gamma"));
    QVERIFY(jog(1));
    settle();
    QCOMPARE(playing(), QStringLiteral("Alpha"));
    QCOMPARE(chosen, QList<int>({ 2 }));
    QVERIFY(!bt->effectPickPending(u));
    QCOMPARE(st->undoDepth(), depth);
    // Two on and ENTER: Gamma kept, one step.
    QVERIFY(jog(2));
    settle();
    QVERIFY(xtKey(xt, kXtEnter));
    settle();
    QCOMPARE(playing(), QStringLiteral("Gamma"));
    QVERIFY(!bt->effectPickPending(u));
    QCOMPARE(st->undoDepth(), depth + 1);
    QVERIFY2(lastSaid(said).contains(QStringLiteral("kept")), qPrintable(lastSaid(said)));
    // The next jog starts from Gamma, and does not undo the kept one.
    QVERIFY(jog(1));
    settle();
    QCOMPARE(playing(), QStringLiteral("Alpha"));
    QCOMPARE(st->undoDepth(), depth + 2);
    // Something else done in the tree since the swap: the jog never undoes it.
    QVERIFY(st->renameNode(listId, QStringLiteral("Renamed by hand")));
    const int before = st->undoDepth();
    QVERIFY(jog(1));
    settle();
    QCOMPARE(st->undoDepth(), before + 1);
    QCOMPARE(st->cueList(listId)->name, QStringLiteral("Renamed by hand"));
    // OUTPUTS again: back to the lights, the swap kept.
    QVERIFY(xtKey(xt, kOutputs));
    settle();
    QCOMPARE(bt->level(u), Lv::Layer);
    QVERIFY(!bt->effectPickPending(u));
    QCOMPARE(xt.lamp(128 + kOutputs), 127);
}

void SurfaceSim_Test::aGamePadAimsTheLightPickedOnTheXTouch()
{
    const quint32 u = plugXTouch(m_doc, m_stub);
    QVERIFY(u != UINT_MAX);
    SimMidiDevice xt(m_doc, m_stub, kXTouchPort, u, QStringLiteral("Behringer X-Touch"));
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTreeController *st = m_doc->showTree();
    ProgrammerController *pc = m_doc->programmer();
    BoardCueEdit *bce = pc->boardCueEdit();
    using Lv = BoardTransport::Level;

    // A spot in All beside the dimmer: pan 540, tilt 270, 8-bit, then a dimmer.
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer(QStringLiteral("Test"));
    def->setModel(QStringLiteral("Aim Spot"));
    def->setType(QLCFixtureDef::MovingHead);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName(QStringLiteral("3ch"));
    const QList<QPair<QString, QLCChannel::Group>> chans = {
        { QStringLiteral("Pan"), QLCChannel::Pan }, { QStringLiteral("Tilt"), QLCChannel::Tilt },
        { QStringLiteral("Dimmer"), QLCChannel::Intensity } };
    QLCFixtureHead head;
    for (int k = 0; k < chans.size(); ++k)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(chans.at(k).first);
        ch->setGroup(chans.at(k).second);
        ch->setControlByte(QLCChannel::MSB);
        def->addChannel(ch);
        mode->insertChannel(ch, k);
        head.addChannel(k);
    }
    QLCPhysical ph;
    ph.setFocusPanMax(540);
    ph.setFocusTiltMax(270);
    mode->setPhysical(ph);
    mode->insertHead(-1, head);
    def->addMode(mode);
    Fixture *spot = new Fixture(m_doc);
    spot->setName(QStringLiteral("Spot"));
    spot->setFixtureDefinition(def, mode);
    spot->setUniverse(0);
    spot->setAddress(10);
    m_doc->addFixture(spot);
    FixtureGroup *all = m_doc->fixtureGroups().first();
    all->assignFixture(spot->id());
    const quint32 dim = all->fixtureList().first();

    // A DualShock 4 beside the board, set up by itself as a pad.
    SurfaceAutoPatch *ap = m_doc->surfaceSetup()->autoPatch();
    SurfaceAutoPatch::setDeclined(kDs4, false);
    QSettings().remove(QStringLiteral("surfaces/lastUniverse/") + kDs4.trimmed());
    QSignalSpy padPatched(ap, &SurfaceAutoPatch::padPatched);
    m_stub->m_lineChannelRoles[1] = { { 0, "lx" }, { 1, "ly" }, { 2, "rx" }, { 3, "ry" },
                                      { 4, "a" }, { 5, "b" }, { 6, "lb" }, { 7, "rb" } };
    m_stub->m_lineDeviceKind[1] = QStringLiteral("dualshock4");
    m_stub->m_lineNames << kDs4;
    emit m_stub->configurationChanged();
    QTRY_COMPARE(padPatched.count(), 1);
    const quint32 pad = padPatched.first().at(0).toUInt();
    QVERIFY(pc->isPadUniverse(pad));
    const auto letGoPad = qScopeGuard([this, ap]() {
        ap->setEnabled(false);
        m_stub->m_lineDeviceKind.clear();
        m_stub->m_lineChannelRoles.clear();
    });
    InputOutputMap *iom = m_doc->inputOutputMap();
    auto stick = [iom, pad](quint32 ch, uchar value) { emit iom->inputValueChanged(pad, ch, value, QString()); };
    auto press = [iom, pad](quint32 ch) {
        emit iom->inputValueChanged(pad, ch, 255, QString());
        emit iom->inputValueChanged(pad, ch, 0, QString());
    };
    // Half a second of the pad's tick (20 ms each), as the timer would.
    auto ticks = [pc](int n) {
        for (int i = 0; i < n; ++i)
            pc->applyDesignJoystick();
    };
    auto spotPan = [bce, spot]() {
        return int(bce->session()->pendingWrites().value(qMakePair(int(spot->universe()), int(spot->address())), 0));
    };

    quint32 open = ShowTree::invalidId();
    BoardTransport::EditHandler h;
    h.showCue = [st](quint32 cueId) { st->pickCue(cueId); };
    h.openLayer = [&open, bce, st](quint32 cueId, quint32 layerId) {
        open = layerId;
        const ShowTree::Cue *c = st->cue(cueId);
        const ShowTree::Layer *l = c != nullptr ? c->layer(layerId) : nullptr;
        bce->setOpenLayer(cueId, l != nullptr ? l->target : ShowTree::Target());
    };
    h.openLayerId = [&open]() { return open; };
    bt->setEditHandler(h);
    const auto letGo = qScopeGuard([bt]() { bt->clearEditHandler(); });
    const ShowTree::CueList *list = st->cueList(m_doc->controlMap()->runTabList());
    QVERIFY(list != nullptr && !list->cues.isEmpty());
    const quint32 c1 = list->cues.at(0).id;
    const quint32 layer1 = list->cues.at(0).layers.first().id;

    // Show Tree mode, cue 1, its layer open on the screen: the board is not inside it yet.
    QVERIFY(xtKey(xt, kXtAudio));
    st->pickCue(c1);
    settle();
    QVERIFY(xtKey(xt, 99));             // ▶: layer 1 opened
    QCOMPARE(open, layer1);
    settle();
    QVERIFY(!bt->aimTarget());
    // Not inside a layer: the sticks aim nothing from the board.
    stick(0, 255);
    ticks(25);
    stick(0, 128);
    QVERIFY(!bce->hasPending());

    // ▼, then ▶ ▶ to the spot: a pushed stick moves its pan, pending.
    QVERIFY(xtKey(xt, 97));
    settle();
    QCOMPARE(bt->level(u), Lv::Layer);
    QVERIFY(xtKey(xt, 99));
    QVERIFY(xtKey(xt, 99));
    QCOMPARE(bt->pickedLight(u), spot->id());
    quint32 aimed = ShowTree::invalidId();
    QVERIFY(bt->aimTarget(&aimed));
    QCOMPARE(aimed, spot->id());
    stick(0, 255);                      // the left stick, right
    ticks(50);
    QVERIFY2(bce->hasPending(), "the stick did not aim the picked light");
    const int first = spotPan();
    ticks(50);
    const int second = spotPan();
    QVERIFY2(second > first, qPrintable(QStringLiteral("%1 then %2").arg(first).arg(second)));
    stick(0, 128);                      // let go: it stays where it was put
    ticks(10);
    QCOMPARE(spotPan(), second);
    // The dimmer next to it is not aimed.
    QVERIFY(!bce->session()->pendingWrites().contains(qMakePair(0, 0)));

    // A: kept in cue 1 as the spot's own position, one step.
    const int steps = st->undoSteps().size();
    press(4);
    settle();
    QVERIFY(!bce->hasPending());
    QCOMPARE(st->undoSteps().size(), steps + 1);
    bool child = false;
    for (const ShowTree::Layer &l : st->cue(c1)->layers)
        if (l.parent == layer1 && l.target.fixtures == QList<quint32>({ spot->id() }))
            child = child || l.look(ShowTree::KeyPosition) != nullptr;
    QVERIFY2(child, "A did not keep the spot's aim as its own in the cue");

    // B: a new push let go, the cue as it was.
    stick(1, 0);                        // up
    ticks(25);
    stick(1, 128);
    QVERIFY(bce->hasPending());
    press(5);
    settle();
    QVERIFY(!bce->hasPending());
    QCOMPARE(st->undoSteps().size(), steps + 1);
    Q_UNUSED(dim)

    // Operate: the sticks aim nothing from the board.
    m_doc->setMode(Doc::Operate);
    stick(0, 255);
    ticks(25);
    stick(0, 128);
    QVERIFY(!bce->hasPending());
    m_doc->setMode(Doc::Design);

    // ▲ out of the layer: nothing either.
    QVERIFY(xtKey(xt, 96));
    settle();
    QCOMPARE(bt->level(u), Lv::Cue);
    QVERIFY(!bt->aimTarget());
    stick(0, 255);
    ticks(25);
    stick(0, 128);
    QVERIFY(!bce->hasPending());
}

