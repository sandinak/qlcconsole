/*
  Q Light Controller Plus - Unit test
  xtouchone_test.cpp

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

#include <QSignalSpy>
#include <QSettings>
#include <QtTest>
#include <QDir>

#include "xtouchone_test.h"
#include "simmididevice.h"
#include "showtreecontroller.h"
#include "outputrulekeeper.h"
#include "surfaceautopatch.h"
#include "surfaceboardlog.h"
#include "qlcinputprofile.h"
#include "boardtransport.h"
#include "inputoutputmap.h"
#include "surfacelayout.h"
#include "ioplugincache.h"
#include "surfacesetup.h"
#include "fixturegroup.h"
#include "showcontrol.h"
#include "mastertimer.h"
#include "qlcpalette.h"
#include "hitbuttons.h"
#include "controlmap.h"
#include "deskrecord.h"
#include "cuescreen.h"
#include "qlcfile.h"
#include "fixture.h"
#include "chaser.h"
#include "doc.h"

using D = DeskRecord;

namespace
{
const QString kOne = QStringLiteral("Behringer X-Touch One");
const QString kPort = QStringLiteral("X-TOUCH ONE");
// Profile channels (a note is 128 + it).
const quint32 kFader = 513, kGo = 222, kBack = 219, kStop = 221, kFastForward = 220;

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

/* A Mackie fader message: pitch bend on MIDI channel @p strip (1-8 a strip,
   9 the master), @p v 0..127 as its high byte. */
QByteArray fader(int strip, int v)
{
    QByteArray m;
    m.append(char(0xE0 | (strip - 1)));
    m.append(char(0));
    m.append(char(v));
    return m;
}

QString hex(const QByteArray &b)
{
    return QString::fromLatin1(b.toHex(' '));
}

/* What the seven-segment code @p c shows ('.' after it: its point). */
QString digit(uchar c)
{
    const uchar code = c & 0x3F;
    return QString(QChar(code < 0x20 ? code + 0x40 : code)) + (c & 0x40 ? QStringLiteral(".") : QString());
}
}

/*****************************************************************************
 * The bench
 *****************************************************************************/

void XTouchOne_Test::initTestCase()
{
    // This computer's desk is kept in the settings: the test's own, never the user's.
    QVERIFY(m_settings.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settings.path());
}

void XTouchOne_Test::init()
{
    QSettings().clear();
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
    m_stub->m_acceptShowControl = true;
}

void XTouchOne_Test::cleanup()
{
    for (Function *f : m_doc->functions())
        f->stop(FunctionParent::master());
    tick();
    delete m_board;
    m_board = nullptr;
    m_stub->m_lineNames.clear();
    m_stub->m_linesAreHardware = false;
    m_stub->m_networkDmx = true;
    m_stub->m_hasFeedback = false;
    m_stub->m_acceptShowControl = false;
    m_stub->m_showControlSent.clear();
    delete m_doc;
    m_doc = nullptr;
    m_stub = nullptr;
}

void XTouchOne_Test::tick(int n)
{
    for (int i = 0; i < n; ++i)
        m_doc->masterTimer()->timerTick();
    settle();
}

quint32 XTouchOne_Test::cues(const QStringList &names)
{
    Fixture *fxi = new Fixture(m_doc);
    fxi->setName(QStringLiteral("Dim"));
    fxi->setChannels(1);
    m_doc->addFixture(fxi);
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName(QStringLiteral("All"));
    m_doc->addFixtureGroup(g);
    g->assignFixture(fxi->id());
    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer, m_doc);
    full->setName(QStringLiteral("Full"));
    full->setValue(255);
    m_doc->addPalette(full);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction(QStringLiteral("Show")), QStringLiteral("Main"));
    for (int i = 0; i < names.size(); ++i)
    {
        ShowTree::Target t;
        t.groups << g->id();
        const quint32 c = st->addCue(list, i - 1, names.at(i));
        st->setLayerLook(c, st->addLayer(c, t), st->lookForPalette(full->id()));
    }
    m_doc->controlMap()->setRunTabList(list);
    m_doc->showControl()->setGoGuardMs(0);
    return st->cueList(list)->chaser;
}

quint32 XTouchOne_Test::plug()
{
    m_doc->inputOutputMap()->loadProfiles(QDir(profileDir(), QStringLiteral("*.qxi"), QDir::Name, QDir::Files));
    m_doc->controlMap()->setDumpWindowMs(0);
    SurfaceAutoPatch *ap = m_doc->surfaceSetup()->autoPatch();
    SurfaceAutoPatch::setDeclined(kPort, false);
    ap->setDelay(0);
    ap->setEnabled(true, false);
    m_stub->m_linesAreHardware = true;
    m_stub->m_networkDmx = false;
    m_stub->m_hasFeedback = true;
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    m_stub->m_lineNames = QStringList() << kPort;
    emit m_stub->configurationChanged();
    if (!patched.wait(2000) && patched.isEmpty())
        return UINT_MAX;
    settle();
    const quint32 u = patched.first().at(0).toUInt();
    m_board = new SimMidiDevice(m_doc, m_stub, kPort, u, kOne);
    m_doc->controlMap()->cueScreen()->refresh();
    return u;
}

QList<QByteArray> XTouchOne_Test::sysEx(const QByteArray &prefix)
{
    QList<QByteArray> out;
    for (const auto &p : std::as_const(m_stub->m_showControlSent))
        if (p.second.startsWith(prefix))
            out << p.second;
    return out;
}

QString XTouchOne_Test::screen(int row) const
{
    const QByteArray head = QByteArray::fromHex(row == 1 ? "F0000066141238" : "F0000066141200");
    QString text = QStringLiteral("(nothing)");
    for (const auto &p : std::as_const(m_stub->m_showControlSent))
    {
        if (!p.second.startsWith(head))
            continue;
        const QByteArray cells = p.second.mid(head.size(), 56);
        // The board shows one strip of the eight and does not say which: all alike.
        for (int i = 1; i < 8; ++i)
            if (cells.mid(i * 7, 7) != cells.left(7))
                return QStringLiteral("(strip %1 differs)").arg(i + 1);
        text = QString::fromLatin1(cells.left(7)).trimmed();
    }
    return text;
}

QString XTouchOne_Test::digits()
{
    QString text;
    for (quint32 cc = 73; cc >= 64; --cc)
    {
        const int v = m_board->lamp(cc);
        text += v < 0 ? QStringLiteral("?") : digit(uchar(v));
    }
    return text.trimmed();
}

/*****************************************************************************
 * The type
 *****************************************************************************/

void XTouchOne_Test::itsPortIsFound()
{
    m_doc->inputOutputMap()->loadProfiles(QDir(profileDir(), QStringLiteral("*.qxi"), QDir::Name, QDir::Files));
    InputOutputMap *iom = m_doc->inputOutputMap();
    for (const char *name : { "X-TOUCH ONE", "X-Touch One", "X-Touch One MIDI 1", "2- X-TOUCH ONE",
                              "X-Touch One (X-Touch One)", "Behringer X-Touch One" })
        QCOMPARE(iom->profileForDevice(QString::fromLatin1(name)), kOne);
    for (const char *name : { "X-TOUCH", "X-Touch INT" })
        QCOMPARE(iom->profileForDevice(QString::fromLatin1(name)), QString("Behringer X-Touch"));
    for (const char *name : { "X-TOUCH COMPACT", "X-TOUCH MINI", "X-TOUCH EXTENDER", "X-Touch EXT" })
        QVERIFY2(iom->profileForDevice(QString::fromLatin1(name)) != kOne, name);
}

void XTouchOne_Test::theDrawingHoldsToTheBoard()
{
    const SurfaceLayout l = SurfaceLayout::forProfile(kOne);
    QVERIFY(l.isValid());
    QScopedPointer<QLCInputProfile> p(QLCInputProfile::loader(profileDir() + QStringLiteral("Behringer-X-Touch-One.qxi")));
    QVERIFY(!p.isNull());
    QVERIFY(p->isSurfaceType());
    QVERIFY2(p->roleProblems().isEmpty(), qPrintable(p->roleProblems().join('\n')));
    QVERIFY2(l.selfTest(p.data()).isEmpty(), qPrintable(l.selfTest(p.data()).join('\n')));
    // STOP is two keys that are not PLAY.
    QCOMPARE(l.stopChord().size(), 2);
    QVERIFY(l.stopChord().contains(kStop) && l.stopChord().contains(kFastForward));
    QCOMPARE(l.countOf(QStringLiteral("key")), 34);
    QCOMPARE(l.countOf(QStringLiteral("fader")), 1);
    QVERIFY(qAbs(l.size().width() * l.unitMm() - 196) < 0.5);
    QVERIFY(qAbs(l.size().height() * l.unitMm() - 233) < 0.5);

    /* Folded: every channel of a Mackie desk's eight strips and its master
       the big X-Touch has. One missed is a fader or a key that works on some
       of the board's strips only. */
    QScopedPointer<QLCInputProfile> big(QLCInputProfile::loader(profileDir() + QStringLiteral("Behringer-X-Touch.qxi")));
    QVERIFY(!big.isNull());
    QHash<quint32, quint32> to;
    for (const SurfaceLayout::Fold &f : l.folds())
        for (quint32 other : f.others)
            to.insert(other, f.channel);
    int strips = 0;
    const QMap<quint32, QLCInputChannel *> bigs = big->channels();
    for (auto it = bigs.begin(); it != bigs.end(); ++it)
    {
        const quint32 ch = it.key();
        const bool strip = (ch >= 16 && ch <= 23) || (ch >= 128 && ch <= 167) || (ch >= 232 && ch <= 240)
                           || (ch & 0xFFF) == 513;
        if (!strip)
            continue;
        ++strips;
        QVERIFY2(p->channel(ch) != nullptr || p->channel(to.value(ch, 0xFFFFFFFF)) != nullptr,
                 qPrintable(QStringLiteral("%1 (channel %2) goes nowhere").arg(it.value()->name()).arg(ch)));
    }
    QCOMPARE(strips, 8 + 40 + 9 + 9);
}

void XTouchOne_Test::pluggedInItRunsTheShow()
{
    const quint32 chaserId = cues({ QStringLiteral("Doors"), QStringLiteral("Chorus") });
    const quint32 u = plug();
    QVERIFY(u != UINT_MAX);
    D *desk = m_doc->deskRecord();
    const struct { D::Role role; quint32 channel; } roles[] = {
        { D::Go, kGo }, { D::Back, kBack }, { D::Stop, kStop }, { D::GrandMaster, kFader } };
    for (const auto &r : roles)
    {
        QVERIFY2(desk->isLive(r.role), qPrintable(D::roleName(r.role)));
        QCOMPARE(desk->universeOf(r.role), u);
        QCOMPARE(desk->binding(r.role).channel, r.channel);
    }
    // A hazard key is never given by itself.
    for (D::Role r : { D::HazardArm, D::HazardKill, D::HazardHold })
        QVERIFY(!desk->isSet(r));
    HitButtons *hits = m_doc->hitButtons();
    for (int n = 1; n <= 4; ++n)
        QCOMPARE(hits->job(kOne, quint32(211 + n)), HitButtons::cueHit(n));
    QCOMPARE(int(hits->controls(kOne).size()), 4);
    const QHash<QString, quint32> console = { { "SubGo", 182 }, { "PrevSong", 183 }, { "NextSong", 184 },
                                              { "Blind", 185 }, { "Blackout", 187 } };
    const SurfaceLayout l = SurfaceLayout::forProfile(kOne);
    QCOMPARE(int(l.consoleRoles().size()), int(console.size()));
    for (const SurfaceLayout::Role &r : l.consoleRoles())
        QCOMPARE(r.channel, console.value(r.role, 0));
    // Nothing on it stores or edits the show.
    for (const QLCInputChannel *ich : m_doc->inputOutputMap()->profile(kOne)->channels())
        QVERIFY2(ich->role() != QLatin1String("RecordCue") && ich->role() != QLatin1String("UpdateCue")
                 && ich->role() != QLatin1String("EditLiveStore"), qPrintable(ich->name()));

    // GO, GO, Back.
    m_doc->setMode(Doc::Operate);
    Chaser *list = qobject_cast<Chaser *>(m_doc->function(chaserId));
    QVERIFY(list != nullptr);
    QVERIFY(m_board->tap(QStringLiteral("Play")));
    tick();
    QCOMPARE(list->currentStepIndex(), 0);
    QVERIFY(m_board->tap(QStringLiteral("Play")));
    tick();
    QCOMPARE(list->currentStepIndex(), 1);
    QVERIFY(m_board->tap(QStringLiteral("Rewind")));
    tick();
    QCOMPARE(list->currentStepIndex(), 0);
}

/*****************************************************************************
 * The fader
 *****************************************************************************/

void XTouchOne_Test::itsFaderIsTheGrandMasterOnEveryStrip()
{
    const quint32 u = plug();
    QVERIFY(u != UINT_MAX);
    InputOutputMap *iom = m_doc->inputOutputMap();
    // Past what a board just plugged in says of itself, and the motor sent again after it.
    D *desk = m_doc->deskRecord();
    qint64 now = 50000;
    desk->setClock([&now]() { return now; });
    const auto clockBack = qScopeGuard([desk]() { desk->setClock(std::function<qint64()>()); });
    desk->rearmGrandMaster();
    now += 1000;
    settle(1300);
    for (int strip = 1; strip <= 9; ++strip)
    {
        const QByteArray where = QStringLiteral("strip %1").arg(strip).toUtf8();
        // Something else moves the master: every strip's motor position is sent, once.
        iom->setGrandMasterValue(200);
        settle();
        m_board->forgetLamps();
        iom->setGrandMasterValue(100);
        settle();
        for (int s = 0; s < 9; ++s)
        {
            QVERIFY2(m_board->lamp(kFader + 4096 * quint32(s)) == 50, where.constData());
            QCOMPARE(hex(m_board->lastMidi(kFader + 4096 * quint32(s))),
                     QStringLiteral("e%1 00 32").arg(s));
            QCOMPARE(m_board->lampMessages(kFader + 4096 * quint32(s)), 1);
        }
        // A hand on it, heard as this strip's touch and this strip's fader.
        QVERIFY(m_board->noteOn(1, 103 + strip, 127));
        QVERIFY2(m_doc->deskRecord()->grandMasterHandOn(), where.constData());
        m_board->forgetLamps();
        QVERIFY(m_board->raw(fader(strip, 50)));
        QVERIFY(m_board->raw(fader(strip, 45)));
        QVERIFY(m_board->raw(fader(strip, 40)));
        settle();
        QVERIFY2(qAbs(int(iom->grandMasterValue()) - 80) <= 1, qPrintable(QStringLiteral("strip %1: %2")
                                                                             .arg(strip).arg(iom->grandMasterValue())));
        // Never driven against the hand, on any strip.
        QCOMPARE(m_board->lampMessages(kFader), 0);
        QVERIFY(m_board->noteOn(1, 103 + strip, 0));
        settle();
        QVERIFY2(!m_doc->deskRecord()->grandMasterHandOn(), where.constData());
    }
}

/*****************************************************************************
 * The screens
 *****************************************************************************/

void XTouchOne_Test::itsScreensSayTheNextCueAndTheOnePlaying()
{
    const quint32 u = plug();
    QVERIFY(u != UINT_MAX);
    CueScreen *cs = m_doc->controlMap()->cueScreen();
    QVERIFY(cs->isCueScreen(u));
    // No show yet: what GO would say.
    QCOMPARE(screen(0) + QLatin1Char(' ') + screen(1), QStringLiteral("NO CUE LIST"));
    const quint32 chaserId = cues({ QStringLiteral("Doors"), QStringLiteral("Chorus"), QStringLiteral("Blackout") });
    const Chaser *list = qobject_cast<Chaser *>(m_doc->function(chaserId));
    QVERIFY(list != nullptr);
    m_doc->setMode(Doc::Operate);
    // By itself, within a moment: nobody tells it.
    QTRY_COMPARE_WITH_TIMEOUT(screen(1), QStringLiteral("Doors"), 2000);
    QCOMPARE(screen(0), list->stepCue(0));
    QCOMPARE(digits(), QString());
    QCOMPARE(sysEx(QByteArray::fromHex("F00000661472")).last(), QByteArray::fromHex("F000006614720707070707070707F7"));

    QVERIFY(m_board->tap(QStringLiteral("Play")));
    tick();
    cs->refresh();
    QCOMPARE(screen(0), list->stepCue(1));
    QCOMPARE(screen(1), QStringLiteral("Chorus"));
    QCOMPARE(digits(), list->stepCue(0));
    // Nothing changed: nothing sent.
    m_stub->m_showControlSent.clear();
    m_board->forgetLamps();
    cs->refresh();
    QVERIFY(m_stub->m_showControlSent.isEmpty());
    QCOMPARE(m_board->lampMessages(73), 0);

    // A cue renamed while it waits.
    ShowTreeController *st = m_doc->showTree();
    const quint32 next = st->cueOfStep(m_doc->controlMap()->runList(), 1);
    QVERIFY(st->renameNode(next, QStringLiteral("Bridge")));
    cs->refresh();
    QCOMPARE(screen(1), QStringLiteral("Bridge"));

    // The end of the list.
    QVERIFY(m_board->tap(QStringLiteral("Play")));
    tick();
    QVERIFY(m_board->tap(QStringLiteral("Play")));
    tick();
    cs->refresh();
    if (m_doc->showControl()->standbyStep(list) < 0)
        QCOMPARE(screen(0), QStringLiteral("END"));
    else
        QCOMPARE(screen(0), list->stepCue(m_doc->showControl()->standbyStep(list)));
    QCOMPARE(digits(), list->stepCue(2));
}

void XTouchOne_Test::whatDoesNotFitIsCut()
{
    QCOMPARE(CueScreen::line(QStringLiteral("José's solo, take two")), QByteArray("Jose's "));
    QCOMPARE(CueScreen::line(QStringLiteral("Act")), QByteArray("Act    "));
    QCOMPARE(CueScreen::line(QString::fromUtf8("\xE2\x96\xB6 Go")), QByteArray("Go     ").prepend(' ').left(7));
    QCOMPARE(CueScreen::line(QString()), QByteArray(7, ' '));
    auto shown = [](const QString &t) {
        QString s;
        for (const char c : CueScreen::digits(t))
            s += digit(uchar(c));
        return s;
    };
    QCOMPARE(CueScreen::digits(QStringLiteral("1.1.2")).size(), 10);
    QCOMPARE(shown(QStringLiteral("1.1.2")), QStringLiteral("       1.1.2"));
    QCOMPARE(shown(QStringLiteral("12")), QStringLiteral("        12"));
    QCOMPARE(shown(QStringLiteral("1.1.2.H1")), QStringLiteral("     1.1.2.H1"));
    QCOMPARE(shown(QString()), QString(10, QLatin1Char(' ')));
    QCOMPARE(CueScreen::digits(QStringLiteral("123456789012")).size(), 10);
}

void XTouchOne_Test::theBoardsOwnKeysHaveItsScreenSentAgain()
{
    const quint32 u = plug();
    QVERIFY(u != UINT_MAX);
    cues({ QStringLiteral("Doors"), QStringLiteral("Chorus") });
    m_doc->controlMap()->cueScreen()->refresh();
    QCOMPARE(screen(1), QStringLiteral("Doors"));
    for (const char *key : { "Bank left", "Bank right", "Channel left", "Channel right", "Channel select" })
    {
        m_stub->m_showControlSent.clear();
        QVERIFY(m_board->tap(QString::fromLatin1(key)));
        QTRY_VERIFY2_WITH_TIMEOUT(screen(1) == QStringLiteral("Doors"), key, 3000);
        QVERIFY(!digits().contains(QLatin1Char('?')));
    }
}

void XTouchOne_Test::aBuskingBoardSaysNothing()
{
    const quint32 u = plug();
    QVERIFY(u != UINT_MAX);
    cues({ QStringLiteral("Doors"), QStringLiteral("Chorus") });
    CueScreen *cs = m_doc->controlMap()->cueScreen();
    m_doc->setMode(Doc::Operate);
    QVERIFY(m_board->tap(QStringLiteral("Play")));
    tick();
    cs->refresh();
    QCOMPARE(screen(1), QStringLiteral("Chorus"));
    m_doc->hitButtons()->setBusking(kOne, true);
    settle();
    cs->refresh();
    QCOMPARE(screen(0) + screen(1), QString());
    QCOMPARE(digits(), QString());
    m_doc->hitButtons()->setBusking(kOne, false);
    settle();
    cs->refresh();
    QCOMPARE(screen(1), QStringLiteral("Chorus"));
}

/*****************************************************************************
 * Nothing by accident
 *****************************************************************************/

void XTouchOne_Test::theTwoStops()
{
    const quint32 u = plug();
    QVERIFY(u != UINT_MAX);
    const quint32 chaserId = cues({ QStringLiteral("Doors"), QStringLiteral("Chorus") });
    D *desk = m_doc->deskRecord();
    OutputRuleKeeper *keeper = m_doc->outputRuleKeeper();
    CueScreen *cs = m_doc->controlMap()->cueScreen();
    qint64 now = 50000;
    desk->setClock([&now]() { return now; });
    m_doc->setMode(Doc::Operate);
    QVERIFY(m_board->tap(QStringLiteral("Play")));
    tick();
    Function *list = m_doc->function(chaserId);
    QVERIFY(list->isRunning());

    // STOP alone: the cue list lets go, no emergency stop, and it says what stops everything.
    QSignalSpy refused(desk, &D::refused);
    QVERIFY(m_board->tap(QStringLiteral("Stop")));
    tick();
    QVERIFY(!list->isRunning());
    QVERIFY(!keeper->emergencyStopped());
    QVERIFY(!refused.isEmpty());
    QCOMPARE(refused.last().first().toString(),
             QString::fromUtf8("X-Touch One: cue list released. STOP + \xE2\x96\xB6\xE2\x96\xB6 stops everything."));
    // Fast Forward alone: nothing.
    QVERIFY(m_board->tap(QStringLiteral("Fast Forward")));
    QVERIFY(!keeper->emergencyStopped());

    // The two together, either first.
    now += 5000;
    QVERIFY(m_board->tap(QStringLiteral("Play")));
    tick();
    QVERIFY(list->isRunning());
    now += 5000;
    QVERIFY(m_board->press(QStringLiteral("Fast Forward")));
    QVERIFY(m_board->press(QStringLiteral("Stop")));
    tick();
    QVERIFY(keeper->emergencyStopped());
    QVERIFY(!list->isRunning());
    cs->refresh();
    QCOMPARE(screen(0), QStringLiteral("STOPPED"));
    QCOMPARE(sysEx(QByteArray::fromHex("F00000661472")).last(), QByteArray::fromHex("F000006614720101010101010101F7"));
    // PLAY is beside STOP: caught by the same hand it releases nothing.
    QVERIFY(m_board->tap(QStringLiteral("Play")));
    tick();
    QVERIFY(keeper->emergencyStopped());
    QVERIFY(!list->isRunning());
    QVERIFY(m_board->release(QStringLiteral("Stop")));
    QVERIFY(m_board->release(QStringLiteral("Fast Forward")));
    // The hand off both: one PLAY releases the stop and plays the cue the screen names.
    const Chaser *steps = qobject_cast<const Chaser *>(list);
    const QString next = screen(1);
    now += 1000;
    QVERIFY(m_board->tap(QStringLiteral("Play")));
    tick();
    QVERIFY(!keeper->emergencyStopped());
    QVERIFY(list->isRunning());
    QCOMPARE(steps->stepCue(steps->currentStepIndex()), next);
    cs->refresh();
    QVERIFY(screen(0) != QStringLiteral("STOPPED"));
    QCOMPARE(sysEx(QByteArray::fromHex("F00000661472")).last(), QByteArray::fromHex("F000006614720707070707070707F7"));
}

/* STOP goes down first and the double-GO guard holds it, right after a GO:
   "STOP held. Press it again." must not stand beside a stopped show. */
void XTouchOne_Test::aStopThatWorkedTakesItsWordsDown()
{
    const quint32 u = plug();
    QVERIFY(u != UINT_MAX);
    const quint32 chaserId = cues({ QStringLiteral("Doors"), QStringLiteral("Chorus"), QStringLiteral("Bows") });
    D *desk = m_doc->deskRecord();
    ShowControl *sc = m_doc->showControl();
    OutputRuleKeeper *keeper = m_doc->outputRuleKeeper();
    qint64 now = 50000;
    desk->setClock([&now]() { return now; });
    sc->setGuardClock([&now]() { return now; });
    const auto letGo = qScopeGuard([sc]() { sc->setGuardClock(ShowControl::GuardClock()); });
    sc->setGoGuardMs(ShowControl::defaultGoGuardMs());      // the app's own; a bare Doc has none
    m_doc->setMode(Doc::Operate);
    Function *list = m_doc->function(chaserId);
    QSignalSpy refused(desk, &D::refused);
    QSignalSpy answered(desk, &D::answered);
    const QString held = QStringLiteral("X-Touch One: STOP held by the double-GO guard. Press it again.");
    auto goThenHeldStop = [&]() {
        now += 5000;
        QVERIFY(m_board->tap(QStringLiteral("Play")));
        tick();
        QVERIFY(list->isRunning());
        now += 300;
        refused.clear();
        answered.clear();
        QVERIFY(m_board->press(QStringLiteral("Stop")));
        tick();
        QVERIFY(list->isRunning());
        QCOMPARE(refused.count(), 1);
        QCOMPARE(refused.first().first().toString(), held);
        QVERIFY(!sc->heldNotice().isEmpty());
        QCOMPARE(answered.count(), 0);          // it still has to be pressed again
    };

    // Its other key: everything stops, and nothing asks for STOP any more.
    goThenHeldStop();
    if (QTest::currentTestFailed())
        return;
    QVERIFY(m_board->press(QStringLiteral("Fast Forward")));
    tick();
    QVERIFY(keeper->emergencyStopped() && !list->isRunning());
    QCOMPARE(answered.count(), 1);
    QCOMPARE(answered.first().first().toString(), held);
    QCOMPARE(sc->heldNotice(), QString());      // the Run tab's, the phone's
    QVERIFY(m_board->release(QStringLiteral("Stop")));
    QVERIFY(m_board->release(QStringLiteral("Fast Forward")));

    // The keyboard's stop does as well.
    goThenHeldStop();
    if (QTest::currentTestFailed())
        return;
    QVERIFY(m_board->release(QStringLiteral("Stop")));
    QVERIFY(sc->allOff(ShowControl::RouteKey));
    tick();
    QVERIFY(keeper->emergencyStopped());
    QCOMPARE(answered.count(), 1);
    QCOMPARE(answered.first().first().toString(), held);

    // STOP pressed again, as it asked: the cue list is let go of, and only that stands.
    goThenHeldStop();
    if (QTest::currentTestFailed())
        return;
    QVERIFY(m_board->release(QStringLiteral("Stop")));
    now += 1500;
    QVERIFY(m_board->tap(QStringLiteral("Stop")));
    tick();
    QVERIFY(!list->isRunning() && !keeper->emergencyStopped());
    QCOMPARE(answered.count(), 1);
    QCOMPARE(answered.first().first().toString(), held);
    QCOMPARE(refused.count(), 2);
    QVERIFY(refused.last().first().toString().contains(QStringLiteral("cue list released")));
}

void XTouchOne_Test::whatHasNoJobDoesNothing()
{
    const quint32 u = plug();
    QVERIFY(u != UINT_MAX);
    const quint32 chaserId = cues({ QStringLiteral("Doors"), QStringLiteral("Chorus") });
    m_doc->setMode(Doc::Operate);
    QVERIFY(m_board->tap(QStringLiteral("Play")));
    tick();
    const Chaser *list = qobject_cast<Chaser *>(m_doc->function(chaserId));
    InputOutputMap *iom = m_doc->inputOutputMap();
    const int step = list->currentStepIndex();
    const uchar gm = iom->grandMasterValue();
    m_doc->resetModified();
    QList<int> commands;
    ShowControl *sc = m_doc->showControl();
    sc->setRunHandler([&commands](const ShowControl::Request &r, ShowControl::Route) {
        commands << int(r.command);
        return true;
    });
    const auto letGo = qScopeGuard([sc]() { sc->setRunHandler(ShowControl::RunHandler()); });
    QSignalSpy fired(m_doc->controlMap(), &ControlMap::fired);
    int tried = 0;
    // Every key no job is on, each strip's own of those the board has once, and a finger resting on the fader.
    for (int note = 0; note < 128; ++note)
    {
        const quint32 ch = 128 + quint32(note);
        const QLCInputChannel *ich = iom->profile(kOne)->channel(ch);
        if (ich != nullptr && !ich->role().isEmpty())
            continue;
        QVERIFY(m_board->noteOn(1, note, 127));
        QVERIFY(m_board->noteOn(1, note, 0));
        ++tried;
    }
    QCOMPARE(tried, 128 - 12);      // GO, Back, STOP, H1 to H4 and the five console keys
    // The wheel and the knob, both ways, on every strip.
    for (int cc : { 60, 16, 17, 18, 19, 20, 21, 22, 23 })
        for (int v : { 1, 65, 5, 70 })
            QVERIFY(m_board->cc(1, cc, v));
    settle();
    QVERIFY2(commands.isEmpty(), qPrintable(QString::number(commands.value(0))));
    QCOMPARE(fired.count(), 0);
    QCOMPARE(list->currentStepIndex(), step);
    QVERIFY(list->isRunning());
    QCOMPARE(iom->grandMasterValue(), gm);
    QVERIFY(!iom->blackout());
    QVERIFY(!m_doc->outputRuleKeeper()->emergencyStopped());
    QVERIFY(!m_doc->isModified());
}

void XTouchOne_Test::aKeyHeldDownIsOnePress()
{
    const quint32 u = plug();
    QVERIFY(u != UINT_MAX);
    const quint32 chaserId = cues({ QStringLiteral("One"), QStringLiteral("Two"), QStringLiteral("Three") });
    m_doc->setMode(Doc::Operate);
    const Chaser *list = qobject_cast<Chaser *>(m_doc->function(chaserId));
    // A book on PLAY: the press, sent again and again.
    for (int i = 0; i < 20; ++i)
    {
        QVERIFY(m_board->noteOn(1, 94, 127));
        tick(1);
    }
    QCOMPARE(list->currentStepIndex(), 0);
    // Under it the other keys still work: STOP.
    QVERIFY(m_board->tap(QStringLiteral("Stop")));
    tick();
    QVERIFY(!list->isRunning());
    QVERIFY(m_board->noteOn(1, 94, 127));
    tick();
    QVERIFY(!list->isRunning());
    QVERIFY(m_board->noteOn(1, 94, 0));
    QVERIFY(m_board->tap(QStringLiteral("Play")));
    tick();
    QVERIFY(list->isRunning());
}

void XTouchOne_Test::unpluggedInTheMiddleOfTheShow()
{
    const quint32 u = plug();
    QVERIFY(u != UINT_MAX);
    const quint32 chaserId = cues({ QStringLiteral("One"), QStringLiteral("Two"), QStringLiteral("Three"),
                                    QStringLiteral("Four") });
    InputOutputMap *iom = m_doc->inputOutputMap();
    ShowControl *sc = m_doc->showControl();
    D *desk = m_doc->deskRecord();
    m_doc->controlMap()->setDumpWindowMs(500);
    m_doc->setMode(Doc::Operate);
    const Chaser *list = qobject_cast<Chaser *>(m_doc->function(chaserId));
    QVERIFY(m_board->tap(QStringLiteral("Play")));
    tick();
    QCOMPARE(list->currentStepIndex(), 0);
    iom->setGrandMasterValue(180);
    settle();

    // Pulled with a hand on the fader, STOP and one hit key down.
    QVERIFY(m_board->noteOn(1, 104, 127));
    QVERIFY(m_board->press(QStringLiteral("Marker")));
    QVERIFY(m_board->unplug());
    tick();
    QVERIFY(!desk->isLive(D::Go));
    QCOMPARE(list->currentStepIndex(), 0);
    QVERIFY(list->isRunning());
    QCOMPARE(int(iom->grandMasterValue()), 180);
    QVERIFY(!iom->blackout());
    // The keyboard and the Run tab run the show on.
    ShowControl::Request r;
    r.chaser = chaserId;
    r.command = ShowControl::Go;
    QVERIFY(sc->run(r, ShowControl::RouteKey));
    tick();
    QCOMPARE(list->currentStepIndex(), 1);
    // ... and the Grand Master moves without it.
    iom->setGrandMasterValue(150);

    /* Put back. It dumps PLAY down and its fader at the bottom: no GO, and
       the master stays. */
    m_stub->m_showControlSent.clear();
    m_board->forgetLamps();
    QVERIFY(m_board->replug({ { QStringLiteral("Play"), 127 } }));
    QVERIFY(m_board->raw(fader(1, 0)));
    tick();
    QCOMPARE(list->currentStepIndex(), 1);
    QCOMPARE(int(iom->grandMasterValue()), 150);
    // Not spoken to before it is ready, then told everything: the next cue, the one on, the motor, PLAY's light.
    QVERIFY(iom->isFeedbackHeld(u));
    QTRY_COMPARE_WITH_TIMEOUT(screen(1), QStringLiteral("Three"), 6000);
    QTRY_VERIFY_WITH_TIMEOUT(m_board->lamp(kFader) == 75, 6000);
    // What was held for it goes out a few messages at a time (kReplugPerTick): each is waited for.
    QTRY_COMPARE_WITH_TIMEOUT(digits(), list->stepCue(1), 6000);
    QTRY_VERIFY_WITH_TIMEOUT(m_board->lamp(kGo) > 0, 6000);
    // PLAY let go and pressed: a GO again.
    QVERIFY(desk->isLive(D::Go));
    QVERIFY(m_board->release(QStringLiteral("Play")));
    QVERIFY(m_board->tap(QStringLiteral("Play")));
    tick();
    QCOMPARE(list->currentStepIndex(), 2);
    // Out once more: the keyboard's STOP is the emergency stop.
    QVERIFY(m_board->unplug());
    QVERIFY(sc->allOff(ShowControl::RouteKey));
    tick();
    QVERIFY(m_doc->outputRuleKeeper()->emergencyStopped());
    QVERIFY(!list->isRunning());
}

void XTouchOne_Test::theArrowKeysTakeTheHazards()
{
    const quint32 u = plug();
    QVERIFY(u != UINT_MAX);
    D *desk = m_doc->deskRecord();
    QVERIFY(desk->learn(D::HazardArm));
    QVERIFY(m_board->tap(QStringLiteral("Up")));
    QVERIFY(desk->learn(D::HazardKill));
    QVERIFY(m_board->tap(QStringLiteral("Zoom")));
    QVERIFY(desk->learn(D::HazardHold));
    QVERIFY(m_board->press(QStringLiteral("Down")));
    QTest::qWait(1300);
    QVERIFY(m_board->release(QStringLiteral("Down")));
    QCOMPARE(desk->binding(D::HazardArm).channel, 224u);
    QCOMPARE(desk->binding(D::HazardKill).channel, 228u);
    QCOMPARE(desk->binding(D::HazardHold).channel, 225u);
    for (D::Role r : { D::HazardArm, D::HazardKill, D::HazardHold })
        QVERIFY(desk->isLive(r));
}

/*****************************************************************************
 * The board itself
 *****************************************************************************/

void XTouchOne_Test::inAnotherModeItSaysSo()
{
    const quint32 u = plug();
    QVERIFY(u != UINT_MAX);
    D *desk = m_doc->deskRecord();
    QSignalSpy refused(desk, &D::refused);
    // Its MIDI mode, from Behringer's table: the fader is CC 70, the wheel CC 88.
    QVERIFY(m_board->cc(1, 70, 60));
    QCOMPARE(refused.count(), 1);
    const QString said = refused.first().first().toString();
    QVERIFY2(said.startsWith(QStringLiteral("X-Touch One: It is in its MIDI mode")) && said.contains(QStringLiteral("MC Std")),
             qPrintable(said));
    QVERIFY(m_doc->surfaceSetup()->boardLog()->text(u).contains(QStringLiteral("It is in its MIDI mode")));
    // Once, not on every value.
    for (int v = 1; v < 40; ++v)
        QVERIFY(m_board->cc(1, 88, 65));
    QCOMPARE(refused.count(), 1);
    // In MC Std its fader, its knob and its wheel say nothing.
    refused.clear();
    QVERIFY(m_board->raw(fader(1, 90)));
    QVERIFY(m_board->cc(1, 16, 1));
    QVERIFY(m_board->cc(1, 60, 1));
    QCOMPARE(refused.count(), 0);
}

void XTouchOne_Test::itIsAskedAndAnsweredInMackieControl()
{
    const quint32 u = plug();
    QVERIFY(u != UINT_MAX);
    cues({ QStringLiteral("Doors"), QStringLiteral("Chorus") });
    m_doc->controlMap()->cueScreen()->refresh();
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(!sysEx(QByteArray::fromHex("F00000661400F7")).isEmpty());
    const QByteArray serial = QByteArray::fromHex("01020304050607");
    const QByteArray challenge = QByteArray::fromHex("43384241");
    emit iom->inputSysExReceived(u, QByteArray::fromHex("F00000661401") + serial + challenge + QByteArray(1, char(0xF7)));
    settle();
    QCOMPARE(sysEx(QByteArray::fromHex("F00000661402")).last(),
             QByteArray::fromHex("F00000661402") + serial + QByteArray::fromHex("34004256F7"));
    m_stub->m_showControlSent.clear();
    m_board->forgetLamps();
    emit iom->inputSysExReceived(u, QByteArray::fromHex("F00000661403") + serial + QByteArray(1, char(0xF7)));
    settle();
    m_doc->controlMap()->cueScreen()->refresh();
    QCOMPARE(screen(1), QStringLiteral("Doors"));
    QVERIFY(m_board->lamp(kGo) > 0);
}

QTEST_MAIN(XTouchOne_Test)
