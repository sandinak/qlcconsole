/*
  Q Light Controller Plus
  p1mscreen_test.cpp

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
#include <QSettings>
#include <QSignalSpy>
#include <QElapsedTimer>
#include <QDir>
#include <QCryptographicHash>

#include "p1mscreen_test.h"
#include "simmididevice.h"
#include "simp1mscreen.h"
#include "iopluginstub.h"
#include "p1mscreen.h"
#include "controlmap.h"
#include "deskrecord.h"
#include "doc.h"
#include "inputoutputmap.h"
#include "outputrulekeeper.h"
#include "qlcfile.h"
#include "qlcinputprofile.h"
#include "spotterstatus.h"
#include "surfacelayout.h"

namespace
{
/* The iCON P1-M's four ports, as CoreMIDI names his unit's (dink,
   2026-11-28); Port 1 is its DAW port, Port 4 iMap's. */
const QStringList kP1mPorts = { QStringLiteral("iCON P1-M Port 1"), QStringLiteral("iCON P1-M Port 2"),
                                QStringLiteral("iCON P1-M Port 3"), QStringLiteral("iCON P1-M Port 4") };
const QString kP1m = QStringLiteral("iCON P1-M");
/* Green 1, 2 and 3 (notes 62, 63, 64 on MIDI channel 1) */
const quint32 kGreen1 = 190, kGreen2 = 191, kGreen3 = 192;

QString profileDir()
{
    return QStringLiteral(QLC_TEST_RESOURCE_ROOT) + QStringLiteral("inputprofiles/");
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

QString hex(const QByteArray &b)
{
    return QString::fromLatin1(b.toHex());
}

/* The screen-write messages (iMap's SysEx and its pitch bends) the app sent
   a line, by the line's name now; a board's own init on Port 1 is not one. */
int sentOn(IOPluginStub *stub, const QString &port)
{
    const int line = int(stub->m_lineNames.indexOf(port));
    int n = 0;
    for (const auto &s : std::as_const(stub->m_showControlSent))
        n += int(s.first) == line && (s.second.startsWith(QByteArray::fromHex("F01D031007"))
                                      || (s.second.size() == 3 && (uchar(s.second.at(0)) & 0xF0) == 0xE0));
    return n;
}

/* Any of iMap's P1-M SysEx sent anywhere */
int p1mSysEx(IOPluginStub *stub)
{
    int n = 0;
    for (const auto &s : std::as_const(stub->m_showControlSent))
        n += s.second.startsWith(QByteArray::fromHex("F01D031007"));
    return n;
}

/* What the app sent the P1-M's Port 1 for @p channel (its LED), last first. */
int lastLamp(IOPluginStub *stub, quint32 channel)
{
    for (int i = stub->m_feedback.size() - 1; i >= 0; --i)
        if (stub->m_feedback.at(i).first == channel)
            return int(stub->m_feedback.at(i).second);
    return -1;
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
    return desk->setBinding(role, b);
}
}

void P1mScreen_Test::initTestCase()
{
    // This computer's desk is kept in the settings: the test's own, never the user's.
    QVERIFY(m_settings.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settings.path());
}

void P1mScreen_Test::init()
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
    m_stub->m_showControlSent.clear();
    m_stub->m_lineNames.clear();
    m_stub->m_linesAreHardware = true;
    m_stub->m_networkDmx = false;
    m_stub->m_hasFeedback = true;
    m_doc->inputOutputMap()->loadProfiles(QDir(profileDir()));
    // A phone said "there" stays there for the test's length (the web layer would say it every 250 ms).
    m_doc->outputRuleKeeper()->setPhoneLapseMs(60000);
    // Fast for the test; the real pace is checked by itself.
    m_doc->controlMap()->p1mScreen()->setPacing(1, 40);
}

void P1mScreen_Test::cleanup()
{
    m_stub->m_onShowControl = nullptr;
    m_stub->m_showControlSent.clear();
    m_stub->m_lineNames.clear();
    m_stub->m_linesAreHardware = false;
    m_stub->m_networkDmx = true;
    m_stub->m_hasFeedback = false;
    delete m_doc;
    m_doc = nullptr;
}

/*****************************************************************************
 * The protocol
 *****************************************************************************/

void P1mScreen_Test::theWriteIsIMapsWithOnlyTheLabelsChanged()
{
    typedef P1mScreen::Label L;
    const QList<QByteArray> factory = P1mScreen::layoutWrite();
    // iMap's write: begin, nine assignment packets, eight label packets, two pitch bends, end.
    QCOMPARE(int(factory.size()), 21);
    QCOMPARE(hex(factory.first()), QStringLiteral("f01d031007216c667e55293f0e4a22f7"));
    QCOMPARE(hex(factory.last()), QStringLiteral("f01d031007246c667e55293f0e4a22f7"));
    int assigns = 0, labels = 0;
    for (const QByteArray &m : factory)
    {
        if (uchar(m.at(0)) != 0xF0)
        {
            QCOMPARE(int(m.size()), 3);         // the two pitch bends
            QCOMPARE(uchar(m.at(0)) & 0xF0, 0xE0);
            continue;
        }
        QVERIFY(m.startsWith(QByteArray::fromHex("F01D031007")));
        QCOMPARE(uchar(m.at(m.size() - 1)), uchar(0xF7));
        assigns += uchar(m.at(5)) == 0x25;
        labels += uchar(m.at(5)) == 0x26;
    }
    QCOMPARE(assigns, 9);
    QCOMPARE(labels, 8);
    // Pinned: the 21 messages as captured from iMap 1.23 (icon-p1m-labels.ts), so a typo in the table fails.
    QByteArray all;
    for (const QByteArray &m : factory)
        all += m;
    QCOMPARE(int(all.size()), 3584);
    QCOMPARE(QString::fromLatin1(QCryptographicHash::hash(all, QCryptographicHash::Sha1).toHex()),
             QStringLiteral("568ca54300f7cf311db1829b4a47330e4c97d6fd"));
    // iMap's own labels where Logic mode puts them.
    QCOMPARE(P1mScreen::labelAt(factory, 0), L(QStringLiteral(" Track  "), QStringLiteral("        ")));
    QCOMPARE(P1mScreen::labelAt(factory, 17), L(QStringLiteral(" Inputs "), QStringLiteral("        ")));
    QCOMPARE(P1mScreen::labelAt(factory, 24), L(QStringLiteral(" Global "), QStringLiteral("  View  ")));
    QCOMPARE(P1mScreen::labelAt(factory, 32), L(QStringLiteral("   F1   "), QStringLiteral("        ")));

    // Two labels asked for: centred, the rest untouched.
    QHash<int, L> want;
    want.insert(17, L(QStringLiteral("Desk"), QStringLiteral("Inputs")));
    want.insert(24, L(QStringLiteral("Logic"), QString()));
    const QList<QByteArray> desk = P1mScreen::layoutWrite(want);
    QCOMPARE(P1mScreen::labelAt(desk, 17), L(QStringLiteral("  Desk  "), QStringLiteral(" Inputs ")));
    QCOMPARE(P1mScreen::labelAt(desk, 24), L(QStringLiteral(" Logic  "), QStringLiteral("        ")));
    QCOMPARE(P1mScreen::labelAt(desk, 16), P1mScreen::labelAt(factory, 16));
    // A one-line panel given two lines gets a two-line style (the P1-M showed only "Desk" without it), and back.
    QCOMPARE(P1mScreen::styleAt(factory, 17), 3);
    QVERIFY(P1mScreen::styleAt(desk, 17) >= 4);
    QCOMPARE(P1mScreen::styleAt(factory, 24), 7);
    QVERIFY(P1mScreen::styleAt(desk, 24) < 4);
    QCOMPARE(P1mScreen::styleAt(desk, 0), P1mScreen::styleAt(factory, 0));
    // Nothing else changed: every length the same, at most 17 bytes a label.
    QCOMPARE(desk.size(), factory.size());
    int changed = 0;
    for (int i = 0; i < factory.size(); ++i)
    {
        QCOMPARE(desk.at(i).size(), factory.at(i).size());
        for (int k = 0; k < factory.at(i).size(); ++k)
            changed += desk.at(i).at(k) != factory.at(i).at(k);
    }
    QVERIFY2(changed > 0 && changed <= 2 * 17, qPrintable(QString::number(changed)));

    // Printable, accents dropped, 8 characters a line.
    QCOMPARE(P1mScreen::line(QStringLiteral("Much too long")), QStringLiteral("Much too"));
    QCOMPARE(P1mScreen::line(QStringLiteral("José")), QStringLiteral("  Jose  "));
    QCOMPARE(P1mScreen::line(QStringLiteral("a\u0001☃b")), QStringLiteral("   ab   "));
    QCOMPARE(P1mScreen::line(QString()), QStringLiteral("        "));
    const QList<QByteArray> odd = P1mScreen::layoutWrite({ { 0, L(QStringLiteral("ÿÿÿ"), QStringLiteral("中")) } });
    for (const QByteArray &m : odd)
        if (uchar(m.at(0)) == 0xF0 && uchar(m.at(5)) == 0x26)
            for (int k = 9; k < m.size() - 1; ++k)
                if ((k - 9) % 17 != 0)
                    QVERIFY2(m.at(k) >= ' ' && m.at(k) <= '~', "a label byte the screen cannot show");
    // Out of range asks nothing.
    bool ok = true;
    P1mScreen::labelAt(factory, 80, &ok);
    QVERIFY(!ok);
    QCOMPARE(P1mScreen::styleAt(factory, -1), -1);
    QCOMPARE(P1mScreen::noteAt(80), -1);
}

void P1mScreen_Test::theSpottersPageIsTheGreenPage()
{
    // iMap's Logic mode: Green 1 sends note 62 (Mackie's MIDI Tracks), F1 note 54; Orange 9-16 send nothing.
    QCOMPARE(P1mScreen::noteAt(16), 0x3E);
    QCOMPARE(P1mScreen::noteAt(32), 0x36);
    QCOMPARE(P1mScreen::noteAt(40), -1);
    QCOMPARE(P1mScreen::noteAt(P1mScreen::SummaryPosition), 70);     // the old SHIFT panel: moved to LATCH
    QCOMPARE(P1mScreen::panelName(16), QStringLiteral("Green 1"));
    QCOMPARE(P1mScreen::panelName(P1mScreen::SummaryPosition), QStringLiteral("Green 13"));
    QCOMPARE(P1mScreen::panelName(32), QStringLiteral("Orange 1"));

    const QList<quint32> chs = P1mScreen::spotterChannels();
    QCOMPARE(int(chs.size()), OutputRuleKeeper::kMaxSpotters);
    QCOMPARE(chs.first(), kGreen1);
    QVERIFY(!chs.contains(198u) && !chs.contains(168u));    // the old SHIFT and TRACK notes stay the keys'
    QCOMPARE(P1mScreen::spotterPosition(kGreen1), 16);
    QCOMPARE(P1mScreen::spotterPosition(182), -1);          // F1

    // Every one is a button of the profile and a control of the drawing, and nothing else uses it.
    QLCInputProfile *prof = m_doc->inputOutputMap()->profile(kP1m);
    QVERIFY(prof != nullptr);
    const SurfaceLayout layout = SurfaceLayout::forProfile(kP1m);
    QVERIFY(layout.isValid());
    QVERIFY2(layout.selfTest(prof).isEmpty(), qPrintable(layout.selfTest(prof).join(QStringLiteral("; "))));
    for (quint32 ch : chs)
    {
        QVERIFY2(prof->channel(ch) != nullptr, qPrintable(QString::number(ch)));
        QCOMPARE(prof->channel(ch)->name(), P1mScreen::panelName(P1mScreen::spotterPosition(ch)));
        QVERIFY2(layout.indexOf(ch) >= 0, qPrintable(QString::number(ch)));
        QVERIFY(ch != layout.shiftChannel());
        for (const QString &name : layout.transportKeys())
            QVERIFY(ch != layout.transportKey(name));
        for (const SurfaceLayout::JobSeed &j : layout.jobSeeds())
            QVERIFY(ch != j.channel);
        for (const SurfaceLayout::Role &r : layout.roles())
            QVERIFY(ch != r.channel);
    }

    // Port 4 by the names the systems give it.
    QCOMPARE(P1mScreen::portFour(kP1mPorts.first(), kP1mPorts), kP1mPorts.last());
    QCOMPARE(P1mScreen::portFour(QStringLiteral("iCON P1-M V1.02 Port 1"),
                                 { QStringLiteral("iCON P1-M V1.02 Port 1"), QStringLiteral("iCON P1-M V1.02 Port 4") }),
             QStringLiteral("iCON P1-M V1.02 Port 4"));
    QCOMPARE(P1mScreen::portFour(QStringLiteral("P1-M V1.02"),
                                 { QStringLiteral("P1-M V1.02"), QStringLiteral("MIDIOUT2 (P1-M V1.02)"),
                                   QStringLiteral("MIDIOUT4 (P1-M V1.02)") }),
             QStringLiteral("MIDIOUT4 (P1-M V1.02)"));
    QCOMPARE(P1mScreen::portFour(kP1mPorts.first(), { kP1mPorts.first(), kP1mPorts.at(1) }), QString());
    QCOMPARE(P1mScreen::portFour(QStringLiteral("APC mini mk2 Control"), kP1mPorts), QString());
}

/*****************************************************************************
 * The writer
 *****************************************************************************/

void P1mScreen_Test::theSpottersPageIsWrittenOnPort4()
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const quint32 ana = k->addSpotter(QStringLiteral("Ana"));
    QVERIFY(k->addSpotter(QStringLiteral("SR pyro")) != OutputRuleKeeper::kNoSpotter);
    m_stub->m_lineNames = kP1mPorts;
    SimMidiDevice p1m(m_doc, m_stub, kP1mPorts.first(), 0, kP1m);
    SimP1mScreen screen(m_stub, kP1mPorts.last());
    QVERIFY2(p1m.plug(), qPrintable(p1m.lastError()));
    settle(100);
    // Nothing of ours on it yet: no spotter is on the board, iMap's labels stay.
    QCOMPARE(screen.messages(), 0);

    ControlMap *cm = m_doc->controlMap();
    QString said;
    QVERIFY2(cm->putSpottersOn(0, &said), qPrintable(said));
    QVERIFY2(said.contains(QStringLiteral("Green 1")), qPrintable(said));
    QCOMPARE(cm->bindingOn(0, kGreen1)->target, ControlMap::spotterStatus(k->spotterPeople().at(0).id));
    QCOMPARE(cm->bindingOn(0, kGreen2)->target, ControlMap::spotterStatus(k->spotterPeople().at(1).id));
    QTRY_COMPARE(screen.writes(), 1);
    QCOMPARE(screen.malformed(), 0);
    QCOMPARE(screen.label(16), SimP1mScreen::Label(QStringLiteral("Ana"), QStringLiteral("NO PHONE")));
    QCOMPARE(screen.label(17), SimP1mScreen::Label(QStringLiteral("SR pyro"), QStringLiteral("NO PHONE")));
    QVERIFY(screen.style(16) >= 4);                         // two lines shown
    QCOMPARE(screen.label(18), SimP1mScreen::Label());      // a bare Spotters panel is blank
    QCOMPARE(screen.label(P1mScreen::SummaryPosition), SimP1mScreen::Label(QStringLiteral("READY"), QStringLiteral("0 of 2")));
    // The other pages are iMap's: F1-F8 where the layout has them, every assignment as iMap writes it.
    QCOMPARE(screen.label(32), SimP1mScreen::Label(QStringLiteral("F1"), QString()));
    QCOMPARE(screen.label(0), SimP1mScreen::Label(QStringLiteral("Track"), QString()));
    QByteArray factoryAssign;
    for (const QByteArray &m : P1mScreen::layoutWrite())
        if (uchar(m.at(0)) == 0xF0 && uchar(m.at(5)) == 0x25)
            factoryAssign += m.mid(9, 28 * 8);
    QCOMPARE(screen.assignments(), factoryAssign);

    // Every message on Port 4 (the 21 of one write); none of it on Port 1, 2 or 3.
    QCOMPARE(sentOn(m_stub, kP1mPorts.last()), 21);
    for (int i = 0; i < 3; ++i)
        QCOMPARE(sentOn(m_stub, kP1mPorts.at(i)), 0);
    // The panels' lights on Port 1: NO PHONE (not called) is dark.
    QCOMPARE(lastLamp(m_stub, kGreen1), 0);
    // A phone answers for Ana: SAFE, still dark (nothing needed).
    k->setSpotterPhones({ ana });
    QTRY_COMPARE(screen.label(16).second, QStringLiteral("SAFE"));
    QCOMPARE(screen.label(17).second, QStringLiteral("NO PHONE"));
    QCOMPARE(lastLamp(m_stub, kGreen1), 0);
    QCOMPARE(screen.malformed(), 0);

    // After a write every light of the board is sent again (a write may reset them): Blind on F1 too.
    cm->setBinding({ 0, 182, ControlMap::job(ControlMap::BlindTarget, 0), ControlMap::Toggle });
    settle(100);
    auto sentTo = [this](quint32 ch) {
        int n = 0;
        for (const auto &f : std::as_const(m_stub->m_feedback))
            n += f.first == ch;
        return n;
    };
    const int blindBefore = sentTo(182);
    const int writesBefore = screen.writes();

    // iMap's pace: 10 ms a message, at most two writes a second.
    QCOMPARE(int(P1mScreen::GapMs), 10);
    QCOMPARE(int(P1mScreen::MinIntervalMs), 500);
    cm->p1mScreen()->setPacing(P1mScreen::GapMs, P1mScreen::MinIntervalMs);
    SimP1mScreen paced(m_stub, kP1mPorts.last());
    k->setSpotterPhones({});
    QTRY_COMPARE_WITH_TIMEOUT(paced.writes(), 1, 3000);
    QVERIFY2(paced.minGapMs() >= 9, qPrintable(QString::number(paced.minGapMs())));
    QCOMPARE(screen.writes(), writesBefore);        // the new screen took it
    QTRY_VERIFY(sentTo(182) > blindBefore);
    QCOMPARE(paced.label(16).second, QStringLiteral("NO PHONE"));

    // Every spotter taken off the board: iMap's own labels put back, once.
    QVERIFY(cm->removeBinding(ControlMap::spotterStatus(k->spotterPeople().at(0).id)));
    QVERIFY(cm->removeBinding(ControlMap::spotterStatus(k->spotterPeople().at(1).id)));
    QTRY_COMPARE_WITH_TIMEOUT(paced.writes(), 2, 3000);
    QCOMPARE(paced.label(16), SimP1mScreen::Label(QStringLiteral("MIDI"), QStringLiteral("Tracks")));
    QCOMPARE(paced.label(17), SimP1mScreen::Label(QStringLiteral("Inputs"), QString()));
    settle(700);
    QCOMPARE(paced.writes(), 2);
}

void P1mScreen_Test::labelsFollowStateAndRenameRateLimited()
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const quint32 ana = k->addSpotter(QStringLiteral("Ana"));
    m_stub->m_lineNames = kP1mPorts;
    SimMidiDevice p1m(m_doc, m_stub, kP1mPorts.first(), 0, kP1m);
    SimP1mScreen screen(m_stub, kP1mPorts.last());
    QVERIFY2(p1m.plug(), qPrintable(p1m.lastError()));
    ControlMap *cm = m_doc->controlMap();
    QVERIFY(cm->putSpottersOn(0, nullptr));
    QTRY_COMPARE(screen.label(16).first, QStringLiteral("Ana"));

    // A rename (Show Settings ▸ Hazards): the panel says the new name.
    OutputRuleKeeper::SpotterPlan plan = k->spotterPlan();
    plan.people[0].name = QStringLiteral("Anna B");
    QVERIFY(k->setSpotterPlan(plan));
    QTRY_COMPARE(screen.label(16).first, QStringLiteral("Anna B"));
    QCOMPARE(cm->bindingOn(0, kGreen1)->target, ControlMap::spotterStatus(k->spotterPeople().at(0).id));     // the job stays

    // The phone comes and goes 20 times in a burst: at most two writes a second, the last state shown.
    const int interval = 200;
    cm->p1mScreen()->setPacing(1, interval);
    settle(interval + 50);
    const int before = screen.writes();
    const int startsBefore = int(screen.writeStarts().size());
    QElapsedTimer burst;
    burst.start();
    for (int i = 0; i < 20; ++i)
    {
        k->setSpotterPhones(i % 2 == 0 ? QSet<quint32>({ ana }) : QSet<quint32>());
        settle(10);
    }
    k->setSpotterPhones({ ana });
    /* Until the board is current, a SAFE shown is an earlier write's: the
       burst's last write (NO PHONE) may still be under way or waiting its
       turn, and the final one comes after it (on a loaded machine, later
       than any fixed wait). */
    QTRY_VERIFY_WITH_TIMEOUT(cm->p1mScreen()->isCurrent(0), 5000);
    const qint64 took = burst.elapsed();
    QCOMPARE(screen.label(16).second, QStringLiteral("SAFE"));
    settle(interval * 2);
    QCOMPARE(screen.label(16).second, QStringLiteral("SAFE"));
    // At most one write an interval (two besides: the one under way, the last).
    QVERIFY2(screen.writes() - before <= 2 + took / interval,
             qPrintable(QStringLiteral("%1 writes in %2 ms").arg(screen.writes() - before).arg(took)));
    const QList<qint64> starts = screen.writeStarts();
    for (int i = qMax(1, startsBefore); i < starts.size(); ++i)
        QVERIFY2(starts.at(i) - starts.at(i - 1) >= interval - 15,
                 qPrintable(QStringLiteral("writes %1 ms apart").arg(starts.at(i) - starts.at(i - 1))));
    QCOMPARE(screen.malformed(), 0);
}

void P1mScreen_Test::nothingIsWrittenWithoutAnAttachedP1m()
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const quint32 ana = k->addSpotter(QStringLiteral("Ana"));
    ControlMap *cm = m_doc->controlMap();

    // An APC mini mk2 with the spotters on it: its pads light, nobody's screen is written.
    {
        m_stub->m_lineNames = { QStringLiteral("APC mini mk2 Control") };
        SimMidiDevice mini(m_doc, m_stub, QStringLiteral("APC mini mk2 Control"), 0, QStringLiteral("Akai APC Mini mk2"));
        QVERIFY2(mini.plug(), qPrintable(mini.lastError()));
        QVERIFY(cm->putSpottersOn(0, nullptr));
        k->setSpotterPhones({ ana });
        settle(150);
        QCOMPARE(p1mSysEx(m_stub), 0);
        QVERIFY(cm->removeBinding(ControlMap::spotterStatus(k->spotterPeople().at(0).id)));
    }

    // A P1-M whose Port 4 is not listed: nothing (its Port 1 alone is no screen).
    m_stub->m_lineNames = { kP1mPorts.first() };
    m_stub->m_showControlSent.clear();
    SimMidiDevice p1m(m_doc, m_stub, kP1mPorts.first(), 1, kP1m);
    QVERIFY2(p1m.plug(), qPrintable(p1m.lastError()));
    QVERIFY(cm->putSpottersOn(1, nullptr));
    k->setSpotterPhones({});
    settle(150);
    QCOMPARE(p1mSysEx(m_stub), 0);

    // Its Port 4 appears (the system lists it): written.
    SimP1mScreen screen(m_stub, kP1mPorts.last());
    m_stub->m_lineNames << kP1mPorts.at(1) << kP1mPorts.at(2) << kP1mPorts.at(3);
    emit m_stub->configurationChanged();
    m_doc->controlMap()->p1mScreen()->refreshSoon();
    QTRY_COMPARE(screen.writes(), 1);
    QCOMPARE(screen.label(16).first, QStringLiteral("Ana"));

    // Unplugged (all four ports gone): a state change writes nothing anywhere.
    m_stub->m_showControlSent.clear();
    m_stub->m_lineNames = { QStringLiteral("(no device)") };
    emit m_stub->configurationChanged();
    settle(50);
    k->setSpotterPhones({ ana });
    settle(150);
    QCOMPARE(int(m_stub->m_showControlSent.size()), 0);
    // Powered off, it forgot; plugged in again, it is written again (the state it is in now).
    screen.powerCycle();
    m_stub->m_lineNames = kP1mPorts;
    emit m_stub->configurationChanged();
    QVERIFY(p1m.replug());
    QTRY_COMPARE(screen.writes(), 2);
    QCOMPARE(screen.label(16), SimP1mScreen::Label(QStringLiteral("Ana"), QStringLiteral("SAFE")));

    // It goes away mid-write: the rest is not sent, and nothing is left half done on our side.
    cm->p1mScreen()->setPacing(30, 40);
    k->setSpotterPhones({});
    QTRY_VERIFY(screen.midWrite());
    const int sentBefore = screen.messages();
    m_stub->m_lineNames = { QStringLiteral("(no device)") };
    emit m_stub->configurationChanged();
    settle(200);
    QVERIFY(!cm->p1mScreen()->isWriting(1));
    QVERIFY2(screen.messages() - sentBefore <= 1, qPrintable(QString::number(screen.messages() - sentBefore)));
    QCOMPARE(screen.writes(), 2);
    QCOMPARE(screen.malformed(), 0);
    QVERIFY(screen.attached());
}

void P1mScreen_Test::aP1mWithNoSpotterJobWritesNothing()
{
    // A screen that outlives its Doc lets go of the stub that went with it
    // (writing into the deleted stub crashed Windows, 2026-12-05).
    {
        SimP1mScreen stale(m_stub, kP1mPorts.last());
        QVERIFY(stale.attached());
        cleanup();
        init();
        QVERIFY(!stale.attached());
        QCOMPARE(stale.line(), -1);
    }

    m_stub->m_lineNames = kP1mPorts;
    SimMidiDevice bare(m_doc, m_stub, kP1mPorts.first(), 0, kP1m);
    QVERIFY2(bare.plug(), qPrintable(bare.lastError()));
    m_doc->outputRuleKeeper()->addSpotter(QStringLiteral("Ana"));
    settle(150);
    QCOMPARE(p1mSysEx(m_stub), 0);
    QVERIFY(m_doc->controlMap()->p1mScreen()->labelsFor(0).isEmpty());
}

void P1mScreen_Test::aStatusPanelIsLampOnlyAndTheWriterIsHarmless()
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const quint32 ana = k->addSpotter(QStringLiteral("Ana"));
    QVERIFY(k->addSpotter(QStringLiteral("Bo")) != OutputRuleKeeper::kNoSpotter);
    m_stub->m_lineNames = kP1mPorts;
    SimMidiDevice p1m(m_doc, m_stub, kP1mPorts.first(), 0, kP1m);
    SimP1mScreen screen(m_stub, kP1mPorts.last());
    QVERIFY2(p1m.plug(), qPrintable(p1m.lastError()));
    ControlMap *cm = m_doc->controlMap();

    // This computer's Hazard kill is on Green 1: the spotters go round it, and never onto it.
    QVERIFY(deskOn(m_doc, DeskRecord::HazardKill, 0, kP1mPorts.first(), kGreen1));
    QVERIFY(!cm->statusJobRefusal(0, kGreen1).isEmpty());
    QVERIFY(cm->putSpottersOn(0, nullptr));
    QVERIFY(cm->bindingsOn(0, kGreen1).isEmpty());
    QCOMPARE(cm->bindingOn(0, kGreen2)->target, ControlMap::spotterStatus(k->spotterPeople().at(0).id));
    QCOMPARE(cm->bindingOn(0, kGreen3)->target, ControlMap::spotterStatus(k->spotterPeople().at(1).id));
    // Only the Spotters page takes a status job on the P1-M (F1, a strip key: no words there).
    QVERIFY(cm->statusJobRefusal(0, 182).contains(QStringLiteral("Spotters page")));
    QVERIFY(!cm->statusJobRefusal(0, 128).isEmpty());
    QVERIFY(cm->statusJobRefusal(0, kGreen3).isEmpty());
    QCOMPARE(cm->statusDialect(0, kGreen3), SpotterStatus::LabelledPanel);
    QTRY_COMPARE(screen.writes(), 1);
    QCOMPARE(screen.label(16), SimP1mScreen::Label());      // the kill's panel says nothing of ours
    QCOMPARE(screen.label(17).first, QStringLiteral("Ana"));
    QCOMPARE(m_doc->deskRecord()->binding(DeskRecord::HazardKill).channel, kGreen1);
    // ... and no Hazard key is learned onto a spotter's panel: a lamp has one source.
    for (DeskRecord::Role role : { DeskRecord::HazardHold, DeskRecord::HazardArm, DeskRecord::HazardKill })
    {
        const QString why = m_doc->deskRecord()->learnRefusal(role, 0, kGreen2);
        QVERIFY2(why.contains(QStringLiteral("spotter")), qPrintable(why));
    }

    // The writer sends nothing in: no value arrives while it writes.
    QSignalSpy heard(m_doc->inputOutputMap(), &InputOutputMap::inputValueChanged);
    QSignalSpy fired(cm, &ControlMap::fired);
    cm->p1mScreen()->setPacing(2, 10);
    k->setSpotterPhones({ ana });
    QTRY_COMPARE(screen.label(17).second, QStringLiteral("SAFE"));
    QCOMPARE(heard.count(), 0);
    QCOMPARE(fired.count(), 0);

    // A press on Ana's panel names her and holds nothing (Green 2: note 63).
    for (Doc::Mode mode : { Doc::Design, Doc::Operate })
    {
        m_doc->setMode(mode);
        fired.clear();
        QVERIFY(p1m.noteOn(1, 63, 127));
        QVERIFY(p1m.noteOff(1, 63));
        settle();
        QTRY_VERIFY(fired.count() >= 1);
        QCOMPARE(fired.last().at(0).toString(), QStringLiteral("Ana: SAFE"));
        QVERIFY(!k->spotterHeld(QStringLiteral("Ana")));
        QVERIFY(!k->isSpotterArmed(ana));
        QVERIFY(!k->hazardHeld());
        QVERIFY(!k->hazardsArmed());
    }

    // Garbage from the board, on its own port and on Port 4: nothing happens, nothing is written.
    const int writes = screen.writes();
    const int sent = int(m_stub->m_showControlSent.size());
    for (const QByteArray &junk : { QByteArray::fromHex("F01D031007"), QByteArray::fromHex("F01D03100726FFF7"),
                                    QByteArray::fromHex("F0"), QByteArray(), QByteArray::fromHex("F7F7F7") })
    {
        m_stub->emitSysEx(quint32(m_stub->m_lineNames.indexOf(kP1mPorts.first())), junk);
        m_stub->emitSysEx(quint32(m_stub->m_lineNames.indexOf(kP1mPorts.last())), junk);
    }
    settle(100);
    QCOMPARE(screen.writes(), writes);
    QCOMPARE(int(m_stub->m_showControlSent.size()), sent);
    QVERIFY(!k->hazardHeld());
    QCOMPARE(screen.malformed(), 0);

    // Ana removed from the show: her panel says gone; Bo's stays Bo's (bound by id, not place).
    QVERIFY(k->removeSpotter(ana));
    QTRY_COMPARE(screen.label(17), SimP1mScreen::Label(QStringLiteral("Spotter"), QStringLiteral("GONE")));
    QCOMPARE(screen.label(18).first, QStringLiteral("Bo"));
    QCOMPARE(screen.label(P1mScreen::SummaryPosition).second, QStringLiteral("0 of 1"));
}

void P1mScreen_Test::aWriteCutShortIsAlwaysEnded()
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const quint32 ana = k->addSpotter(QStringLiteral("Ana"));
    m_stub->m_lineNames = kP1mPorts;
    SimMidiDevice p1m(m_doc, m_stub, kP1mPorts.first(), 0, kP1m);
    SimP1mScreen screen(m_stub, kP1mPorts.last());
    QVERIFY2(p1m.plug(), qPrintable(p1m.lastError()));
    ControlMap *cm = m_doc->controlMap();
    QVERIFY(cm->putSpottersOn(0, nullptr));
    QTRY_COMPARE(screen.writes(), 1);

    // The board's profile set again mid-write: that write is ended, then written afresh.
    cm->p1mScreen()->setPacing(30, 40);
    k->setSpotterPhones({ ana });
    QTRY_VERIFY(screen.midWrite());
    emit m_doc->inputOutputMap()->profileChanged(0, kP1m);
    QVERIFY(!screen.midWrite());                    // ended at once, never left open
    QCOMPARE(screen.writes(), 2);
    QTRY_COMPARE_WITH_TIMEOUT(screen.writes(), 3, 3000);
    QCOMPARE(screen.label(16), SimP1mScreen::Label(QStringLiteral("Ana"), QStringLiteral("SAFE")));
    QCOMPARE(screen.malformed(), 0);

    // The app quits mid-write (the writer goes with the show): the screen is told it is over.
    k->setSpotterPhones({});
    QTRY_VERIFY(screen.midWrite());
    delete cm->p1mScreen();
    QVERIFY(!screen.midWrite());
    QCOMPARE(screen.malformed(), 0);
}

void P1mScreen_Test::twoP1msEachWriteTheirOwnScreen()
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->addSpotter(QStringLiteral("Ana"));
    k->addSpotter(QStringLiteral("Bo"));
    // Two P1-Ms whose ports have the same names (CoreMIDI lists both).
    m_stub->m_lineNames = kP1mPorts + kP1mPorts;
    SimMidiDevice first(m_doc, m_stub, kP1mPorts.first(), 0, kP1m);
    SimMidiDevice second(m_doc, m_stub, kP1mPorts.first(), 1, kP1m, QString(), 1);
    SimP1mScreen one(m_stub, kP1mPorts.last());
    SimP1mScreen two(m_stub, kP1mPorts.last(), 1);
    QVERIFY2(first.plug(), qPrintable(first.lastError()));
    QVERIFY2(second.plug(), qPrintable(second.lastError()));
    QCOMPARE(first.line(), 0);
    QCOMPARE(second.line(), 4);
    int at = -1;
    QCOMPARE(P1mScreen::portFour(kP1mPorts.first(), m_stub->m_lineNames, 1, &at), kP1mPorts.last());
    QCOMPARE(at, 7);
    // The spotters on the second only: its screen is written, the first's never.
    QVERIFY(m_doc->controlMap()->putSpottersOn(1, nullptr));
    QTRY_COMPARE(two.writes(), 1);
    QCOMPARE(two.label(16).first, QStringLiteral("Ana"));
    settle(100);
    QCOMPARE(one.messages(), 0);
}

QTEST_MAIN(P1mScreen_Test)
