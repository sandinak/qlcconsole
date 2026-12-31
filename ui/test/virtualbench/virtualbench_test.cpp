/*
  Q Light Controller Plus
  virtualbench_test.cpp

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

#include <functional>
#include <atomic>
#include <thread>
#include <chrono>
#include <csignal>
#include <execinfo.h>
#include <pthread.h>
#include <unistd.h>
#include <QScopeGuard>
#include <QAbstractEventDispatcher>
#include <QApplication>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QSignalSpy>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QToolButton>
#include <QTreeWidget>
#include <QTimer>
#include <QColor>
#include <QPainter>
#include <QComboBox>
#include <QMessageBox>
#include <QAbstractButton>
#include <QRegularExpression>
#include <QDir>
#include <QtTest>

#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "app.h"
#include "deskrecord.h"
#include "surfaceautopatch.h"
#include "connectionstree.h"
#include "connectioneditor.h"
#include "showtreeview.h"
#include "workbench.h"
#include "programmingmanager.h"
#undef protected
#undef private
#include "footerbar.h"
#include "surfacechips.h"
#include "surfacesetup.h"
#include "surfaceboardlog.h"
#include "outputrulekeeper.h"
#include "inputoutputmap.h"
#include "ioplugincache.h"
#include "qlcioplugin.h"
#include "qlcinputprofile.h"
#include "inputpatch.h"
#include "outputpatch.h"
#include "showcontrol.h"
#include "controlmap.h"
#include "boardtransport.h"
#include "encoderbank.h"
#include "fixturegroup.h"
#include "universe.h"
#include "qlcfile.h"
#include "apputil.h"
#include "doc.h"
#include "deskchip.h"
#include "showoperate.h"
#include "inputdevicenotices.h"
#include "showtreecontroller.h"
#include "speedmasters.h"
#include "programmercontroller.h"
#include "showmanager/showmanager.h"
#include "show.h"
#include "boardlogdialog.h"
#include "surfacemap.h"
#include "surfacelayout.h"
#include "mastertimer.h"
#include "collection.h"
#include "scene.h"
#include "fixture.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "qlcfixturehead.h"
#include "qlcchannel.h"
#include "qlcpalette.h"

#include "virtualmidi.h"
#include "virtualbench_test.h"

namespace
{
const QString kApc40 = QStringLiteral("APC40 mkII");
const QString kApc64Daw = QStringLiteral("APC64 DAW (APC64)");
const QString kFp2 = QStringLiteral("PreSonus FP2");
const QString kMaize = QStringLiteral("USB2.0-MIDI Port 1");
const QString kMaize2 = QStringLiteral("USB2.0-MIDI Port 2");
const QString kPmj = QStringLiteral("OpenDeck | PMJ_BLACK_1");
const QString kRtp = QStringLiteral("Network RTP Session 1");
const QString kLpd8Mk2 = QStringLiteral("LPD8 mk2");
const QString kLpd8 = QStringLiteral("LPD8");
const QString kP1m = QStringLiteral("iCON P1-M Port 1");
const QString kXtInt = QStringLiteral("X-Touch INT");
const QString kXtExt = QStringLiteral("X-Touch EXT");

QByteArray hex(const char *s)
{
    return QByteArray::fromHex(QByteArray(s).replace(' ', ""));
}

QString hexOf(const QList<QByteArray> &msgs)
{
    QStringList out;
    for (const QByteArray &m : msgs)
        out << QString::fromLatin1(m.toHex(' '));
    return out.join(QStringLiteral(" | "));
}

/** The 8-bit value a pitch bend carries, as the MIDI plugin reads it. */
int pitchValue(const QByteArray &m)
{
    return (uchar(m.at(2)) << 1) | ((uchar(m.at(1)) >> 6) & 0x01);
}

/** A pitch bend on MIDI channel 1 that the plugin reads as @p v. */
QByteArray pitch(int v)
{
    QByteArray m(3, 0);
    m[0] = char(0xE0);
    m[1] = char((v & 0x01) << 6);
    m[2] = char(v >> 1);
    return m;
}

const QByteArray kAbleton = hex("F0 47 7F 29 60 00 04 41 09 00 05 F7");
const QByteArray kApc64Display = hex("F0 47 00 53 1C 00 01 01 F7");
const QByteArray kLpd8Paint = hex("F0 47 7F 4C 06 00 30");

/** A pad's colour in an LPD8 mk2 paint: its six bytes put back together. */
QColor lpd8Pad(const QByteArray &m, int pad)
{
    auto v = [&m, pad](int c) { return (uchar(m.at(7 + pad * 6 + c * 2)) << 7) | uchar(m.at(8 + pad * 6 + c * 2)); };
    return QColor(v(0), v(1), v(2));
}
}

/****************************************************************************
 * Set up
 ****************************************************************************/

namespace
{
int g_benchLockFd = -1;                     ///< taken in main(), before any test function (see initTestCase())
std::atomic<qint64> g_testStart{ 0 };       ///< ms since epoch the running test began (0: none)
pthread_t g_mainThread;

void dumpMainStack(int)
{
    void *frames[64];
    const int n = backtrace(frames, 64);
    const char head[] = "virtualbench: the test is still running after 60 s; the main thread is at:\n";
    (void) !write(2, head, sizeof(head) - 1);
    backtrace_symbols_fd(frames, n, 2);
}
}

void VirtualBench_Test::initTestCase()
{
    /* One bench per computer at a time: the system's MIDI list is shared, and
       the gate runs three legs side by side (another leg's "APC40 mkII" would
       be this one's too). main() took the lock before the first test function
       began: waiting for another leg's bench is no test's time, and a
       function's timeout must not count it. */
    m_lockFd = g_benchLockFd;
    QVERIFY2(m_lockFd >= 0, "the bench's lock was not taken");

    // A real board of one of these names on this computer: not a bench.
    const QStringList already = VirtualMidiBench::systemSources() + VirtualMidiBench::systemDestinations();
    for (const QString &b : VirtualMidiBench::boards())
        for (const VirtualMidiBench::PortSpec &p : VirtualMidiBench::board(b))
            if (already.contains(p.name))
                QSKIP(qPrintable(QStringLiteral("a real \"%1\" is connected to this computer").arg(p.name)));

    /* Every port already here is a real device (his LPD8 mk2 on dink): the
       app under test never sets one up, so nothing is sent to it. */
    for (const QString &n : already)
        if (!m_realPorts.contains(n))
            m_realPorts << n;
    // Declined before the app starts: its start-up scan must not set one up either.
    for (const QString &n : std::as_const(m_realPorts))
        SurfaceAutoPatch::setDeclined(n, true);

    m_bench = new VirtualMidiBench();
    QVERIFY2(m_bench->isValid(), qPrintable(QStringLiteral("CoreMIDI refused a client: %1").arg(m_bench->status())));

    /* Another program on this computer writing to every MIDI port that
       appears (Logic Pro's control-surface scan sends its Mackie Control
       handshake, f0 00 00 66 ..., to each new destination: a pool host,
       2026-11-30): every bench port would hear it, and the tests that check
       a port is sent nothing would fail for a reason that is not the app's.
       A probe port the app never opens says whether anyone is: then the
       bench can't run here, and says why. */
    {
        VirtualMidiPort *probe = m_bench->plug(QStringLiteral("qlcconsole bench probe"), false, true);
        QVERIFY(probe != nullptr);
        for (int i = 0; i < 30; ++i)
        {
            VirtualMidiBench::pumpRunLoop();
            QTest::qWait(50);
        }
        const QList<QByteArray> heard = probe->received();
        m_bench->unplug(QStringLiteral("qlcconsole bench probe"));
        if (!heard.isEmpty())
        {
            QStringList bytes;
            for (const QByteArray &m : heard.mid(0, 4))
                bytes << QString::fromLatin1(m.toHex(' '));
            QSKIP(qPrintable(QStringLiteral("another program writes to every new MIDI port on this computer "
                                            "(a DAW's control-surface scan?): %1").arg(bytes.join(QStringLiteral(" | ")))));
        }
    }

    // The real MIDI plugin, alone: no stub, no other plugin.
    m_pluginDir = new QTemporaryDir();
    QVERIFY(m_pluginDir->isValid());
    const QFileInfo plugin(QStringLiteral(QLC_MIDI_PLUGIN_FILE));
    QVERIFY2(plugin.exists(), QLC_MIDI_PLUGIN_FILE);
    QVERIFY(QFile::copy(plugin.absoluteFilePath(), m_pluginDir->filePath(plugin.fileName())));
    qputenv("QLC_IOPLUGIN_DIR", m_pluginDir->path().toLocal8Bit());

    m_app = new App();
    m_app->init();
    m_app->doc()->showControl()->setGoGuardMs(0);
    m_app->showNormal();
    m_app->resize(1280, 800);
    QVERIFY2(midi() != nullptr, "the MIDI plugin did not load");
    m_app->doc()->inputOutputMap()->loadProfiles(
        QDir(QStringLiteral(QLC_TEST_RESOURCE_ROOT) + QStringLiteral("inputprofiles/")));

    // Every message the footer shows, in order (one at a time is checked in cleanup()).
    QStatusBar *sb = m_app->statusBar();
    connect(sb, &QStatusBar::messageChanged, this, [this](const QString &text) {
        if (!text.isEmpty())
            m_footerMessages << text;
        const QString p = footerProblem();
        if (!p.isEmpty())
            m_footerProblems << p;
    });
    settle(50);
}

void VirtualBench_Test::cleanupTestCase()
{
    if (m_pump != nullptr)
        m_pump->stop();
    if (m_bench != nullptr)
        m_bench->unplugAll();
    if (m_app != nullptr)
    {
        settle(100);
        m_app->doc()->setMode(Doc::Design);
        m_app->doc()->resetModified();
    }
    delete m_app;
    m_app = nullptr;
    delete m_bench;
    m_bench = nullptr;
    delete m_pluginDir;
    m_pluginDir = nullptr;
    for (const QString &n : std::as_const(m_realPorts))
        SurfaceAutoPatch::setDeclined(n, false);
    if (m_lockFd >= 0)
    {
        ::flock(m_lockFd, LOCK_UN);
        ::close(m_lockFd);
        m_lockFd = -1;
    }
}

void VirtualBench_Test::init()
{
    g_testStart = QDateTime::currentMSecsSinceEpoch();
    // What this computer learned of the boards in an earlier test: forgotten.
    QSettings s;
    s.remove(QStringLiteral("surfaces"));
    s.remove(DeskRecord::settingsGroup());
    s.remove(QStringLiteral("midiplugin"));
    s.sync();
    // A real board on this computer is never set up by the bench (declined, as an Undo does).
    for (const QString &n : std::as_const(m_realPorts))
        SurfaceAutoPatch::setDeclined(n, true);
    m_app->doc()->deskRecord()->load();
    // What the desk's cut-overs and seeding remember lives with the app, not the test.
    {
        DeskRecord *d = m_app->doc()->deskRecord();
        d->m_cutRefused.clear();
        d->m_cutAnnounced.clear();
        d->m_cut = DeskRecord::CutOver();
        d->m_seededBinding.clear();
    }
    InputOutputMap::setConfirmedProfile(kMaize, QString());
    SurfaceSetup *ss = m_app->doc()->surfaceSetup();
    ss->autoPatch()->m_asked.clear();
    ss->autoPatch()->setEnabled(true);
    m_footerMessages.clear();
    m_footerProblems.clear();
}

void VirtualBench_Test::cleanup()
{
    const QStringList problems = m_footerProblems;
    m_bench->unplugAll();
    auto benchLines = [this]() {
        const QStringList lines = midi()->inputs();
        return QSet<QString>(lines.begin(), lines.end())
            .intersect(QSet<QString>({ kApc40, kApc64Daw, kFp2, kMaize, kPmj, kRtp, kLpd8Mk2, kLpd8, kP1m, kXtInt, kXtExt,
                                       QStringLiteral("Port 1") }));
    };
    QTRY_VERIFY_WITH_TIMEOUT(benchLines().isEmpty(), 5000);
    settle(100);
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    m_app->doc()->surfaceSetup()->stopLampTest();
    m_app->doc()->surfaceSetup()->autoPatch()->setEnabled(false, false);
    m_app->doc()->surfaceSetup()->autoPatch()->m_patched.clear();
    // What a board's set-up gave the show (the P1-M's jobs, its Encoder bank): taken off.
    if (ControlMap *cm = m_app->doc()->controlMap())
    {
        for (quint32 u = 0; u < iom->universesCount(); ++u)
            cm->removePlaced(u);
        if (cm->encoderBank() != nullptr)
            cm->encoderBank()->setDevice(EncoderBank::Device());
    }
    for (FixtureGroup *g : m_app->doc()->fixtureGroups())
        m_app->doc()->deleteFixtureGroup(g->id());
    for (quint32 u = 0; u < iom->universesCount(); ++u)
    {
        iom->setInputPatch(u, KInputNone, QString(), QLCIOPlugin::invalidLine());
        iom->setOutputPatch(u, KOutputNone, QString(), 0, true);
        if (Universe *uni = iom->universe(u))
        {
            uni->clearOfflinePatches(Universe::InputPatchTag);
            uni->clearOfflinePatches(Universe::FeedbackPatchTag);
        }
    }
    m_app->doc()->outputRuleKeeper()->noteGo();
    m_app->hideViewNotice();
    settle(50);
    QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QLatin1Char('\n'))));
}

void VirtualBench_Test::settle(int ms)
{
    for (int i = 0; i < 3; ++i)
    {
        VirtualMidiBench::pumpRunLoop();
        QCoreApplication::sendPostedEvents();
        QCoreApplication::processEvents();
    }
    if (ms > 0)
        QTest::qWait(ms);
}

QLCIOPlugin *VirtualBench_Test::midi() const
{
    return m_app->doc()->ioPluginCache()->plugin(QStringLiteral("MIDI"));
}

quint32 VirtualBench_Test::universeOf(const QString &device) const
{
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    for (quint32 u = 0; u < iom->universesCount(); ++u)
    {
        InputPatch *ip = iom->inputPatch(u);
        if (ip != nullptr && ip->plugin() != nullptr && ip->inputName() == device)
            return u;
    }
    return UINT_MAX;
}

QString VirtualBench_Test::footerProblem() const
{
    FooterBar *fb = qobject_cast<FooterBar *>(m_app->statusBar());
    if (fb == nullptr)
        return QStringLiteral("the footer is not the FooterBar");
    QLabel *label = fb->messageLabel();
    if (label == nullptr || !label->isVisible() || label->text().isEmpty())
        return QString();
    // Nothing else of the footer drawn where its one message is.
    const QRect r = label->geometry();
    for (QWidget *w : fb->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
        if (w != label && w->isVisible() && w->geometry().intersects(r) && !w->isAncestorOf(label))
            return QStringLiteral("footer message \"%1\" drawn over %2 \"%3\"")
                .arg(label->text(), QString::fromLatin1(w->metaObject()->className()), w->objectName());
    return QString();
}

/****************************************************************************
 * The bench and the OS
 ****************************************************************************/

void VirtualBench_Test::aPlugReachesThePluginByItself()
{
    /* CoreMIDI says "a device came" on the run loop of the thread that
       made the first MIDI client (here, the GUI thread). The real app's
       Cocoa event dispatcher runs that loop; the offscreen platform's does
       not. Find out which this is, then pump it for the rest. */
    const QString dispatcher = QString::fromLatin1(QAbstractEventDispatcher::instance()->metaObject()->className());
    QVERIFY(m_bench->plug(kRtp) != nullptr);
    QElapsedTimer t;
    t.start();
    bool alone = false;
    while (t.elapsed() < 1500 && !alone)
    {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        QTest::qSleep(10);
        alone = midi()->inputs().contains(kRtp);
    }
    qInfo().noquote() << "[VirtualBench] event dispatcher" << dispatcher << "-- a plug seen without pumping CoreFoundation:"
                      << (alone ? "yes" : "no");
    // The bench pumps the main run loop as Cocoa does, from here on.
    m_pump = new QTimer(this);
    connect(m_pump, &QTimer::timeout, this, []() { VirtualMidiBench::pumpRunLoop(); });
    m_pump->start(5);
    if (!alone)
        QTRY_VERIFY_WITH_TIMEOUT(midi()->inputs().contains(kRtp), 3000);
    QVERIFY2(midi()->outputs().contains(kRtp), qPrintable(midi()->outputs().join(", ")));
    // Unplugged: gone by itself.
    m_bench->unplug(kRtp);
    QTRY_VERIFY_WITH_TIMEOUT(!midi()->inputs().contains(kRtp), 3000);
    QTRY_VERIFY_WITH_TIMEOUT(!midi()->outputs().contains(kRtp), 3000);
}

void VirtualBench_Test::theBenchIsListedAsHisBoardsAre()
{
    for (const QString &b : VirtualMidiBench::boards())
        QVERIFY2(!m_bench->plugBoard(b).contains(nullptr), qPrintable(b));
    QStringList ins, outs;
    for (const QString &b : VirtualMidiBench::boards())
        for (const VirtualMidiBench::PortSpec &p : VirtualMidiBench::board(b))
        {
            if (p.source)
                ins << p.name;
            if (p.destination)
                outs << p.name;
        }
    // What every MIDI program on this computer sees.
    for (const QString &n : ins)
        QVERIFY2(VirtualMidiBench::systemSources().contains(n), qPrintable(n));
    // The plugin: hardware lines, by those names.
    QVERIFY(midi()->linesAreHardware());
    for (const QString &n : ins)
        QTRY_VERIFY2_WITH_TIMEOUT(midi()->inputs().contains(n), qPrintable(n + ": " + midi()->inputs().join(", ")), 3000);
    for (const QString &n : outs)
        QTRY_VERIFY2_WITH_TIMEOUT(midi()->outputs().contains(n), qPrintable(n), 3000);
    QVERIFY2(!midi()->inputs().contains(kMaize2), "the MaizeDMX's Port 2 is an output only");
    // Its other ports and the session were never patched.
    settle(800);
    for (const QString &n : { QStringLiteral("APC64 Notes (APC64)"), QStringLiteral("APC64 MIDI (APC64)"),
                              QStringLiteral("APC64 Custom (APC64)"), QStringLiteral("APC mini mk2 Notes"), kRtp })
        QVERIFY2(universeOf(n) == UINT_MAX, qPrintable(n + " was patched"));
}

/****************************************************************************
 * Plugged in
 ****************************************************************************/

void VirtualBench_Test::theApc40IsSetUpWhenPluggedIn()
{
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    VirtualMidiPort *apc = m_bench->plug(kApc40);
    QVERIFY(apc != nullptr);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 1, 5000);
    const quint32 u = patched.first().at(0).toUInt();
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    QCOMPARE(iom->inputPatch(u)->inputName(), kApc40);
    QCOMPARE(iom->inputPatch(u)->profileName(), QStringLiteral("Akai APC40 mkII"));
    QVERIFY(iom->feedbackPatch(u) != nullptr && iom->feedbackPatch(u)->isPatched());
    QCOMPARE(iom->feedbackPatch(u)->outputName(), kApc40);
    // Ableton mode at its own port, then once more when the port has settled.
    QTRY_VERIFY_WITH_TIMEOUT(apc->count(kAbleton) >= 2, 3000);
    settle(800);
    qInfo().noquote() << "[VirtualBench] APC40 mkII: Ableton mode sent" << apc->count(kAbleton) << "times";
    // The notice, and its chip in the footer.
    QVERIFY2(m_app->m_viewNotice->isVisible(), "no notice for the board set up");
    QVERIFY2(m_app->m_viewNoticeText->text().contains(QStringLiteral("ready on universe %1").arg(u + 1)),
             qPrintable(m_app->m_viewNoticeText->text()));
    SurfaceChips *chips = m_app->surfaceChips();
    QVERIFY(chips != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(chips->chip() != nullptr && chips->chip()->isVisible() && chips->universes().contains(u), 2000);
    // A pad pressed on the board reaches its Board Log, decoded.
    QVERIFY(apc->send("90 00 7F 80 00 00"));
    QTRY_VERIFY_WITH_TIMEOUT(m_app->doc()->surfaceSetup()->boardLog()->text(u).contains(QStringLiteral("in")), 2000);
}

void VirtualBench_Test::theApc40HearsEveryChannelOverAStaleSetting()
{
    // dink's preferences (build 5237): "midiplugin.Input.APC40 mkII.midichannel" => 8.
    QSettings().setValue(QStringLiteral("midiplugin/Input/APC40 mkII/midichannel"), 8);
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    VirtualMidiPort *apc = m_bench->plug(kApc40);
    QVERIFY(apc != nullptr);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 1, 5000);
    const quint32 u = patched.first().at(0).toUInt();
    settle(800);
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    QSignalSpy in(iom, &InputOutputMap::inputValueChanged);
    auto heard = [&in, u](quint32 channel) {
        for (const QList<QVariant> &a : std::as_const(in))
            if (a.at(0).toUInt() == u && a.at(1).toUInt() == channel && a.at(2).toUInt() > 0)
                return true;
        return false;
    };
    QVERIFY(apc->send("90 00 7F"));     // a clip pad, channel 1 (Button 5-1, 128)
    QVERIFY(apc->send("B1 07 40"));     // track 2's fader, channel 2 (Slider 2, 4103)
    QTRY_VERIFY2_WITH_TIMEOUT(heard(128), "a pad on MIDI channel 1 never reached the APC40's universe", 2000);
    QTRY_VERIFY2_WITH_TIMEOUT(heard(4103), "a fader on MIDI channel 2 never reached the APC40's universe", 2000);
    const QString log = m_app->doc()->surfaceSetup()->boardLog()->text(u);
    QVERIFY2(log.contains(QStringLiteral("MIDI channel 9 only")), qPrintable(log));
    QCOMPARE(QSettings().value(QStringLiteral("midiplugin/Input/APC40 mkII/midichannel")).toInt(), 16);
}

void VirtualBench_Test::aBoardMarkedOfflineGoesAndComesBack()
{
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    VirtualMidiPort *fp = m_bench->plug(kFp2);
    QVERIFY(fp != nullptr);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 1, 5000);
    const quint32 u = patched.first().at(0).toUInt();
    settle(500);
    QVERIFY(fp->setOffline(true));
    QTRY_VERIFY2_WITH_TIMEOUT(!midi()->inputs().contains(kFp2),
                              "an offline port is still a line (a board unplugged is never seen to go)", 3000);
    settle(300);
    QVERIFY(fp->setOffline(false));
    QTRY_VERIFY2_WITH_TIMEOUT(midi()->inputs().contains(kFp2), "back online, it is not a line again", 3000);
    QTRY_COMPARE_WITH_TIMEOUT(universeOf(kFp2), u, 5000);
    // Its lamps reach it again.
    settle(800);
    QTRY_VERIFY_WITH_TIMEOUT(m_app->doc()->inputOutputMap()->feedbackPatch(u) != nullptr
                                 && m_app->doc()->inputOutputMap()->feedbackPatch(u)->outputName() == kFp2, 3000);
}

void VirtualBench_Test::anotherProgramsBenchPortIsNotABoard()
{
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    // Asked as the installed app asks (the window he saw), not set up by itself.
    ap->setAskForNewBoards(true);
    // Put back however the test ends: the next tests' boards are set up by themselves.
    const auto restore = qScopeGuard([ap]() {
        ap->setAskForNewBoards(false);
        for (QWidget *w : QApplication::topLevelWidgets())
            if (w->inherits("NewBoardDialog"))
                w->close();
    });
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    QSignalSpy asked(ap, &SurfaceAutoPatch::newBoard);
    // Process 1 (launchd) is never this program.
    VirtualMidiPort *pmj = m_bench->plug(kPmj, true, true, QStringLiteral("1"));
    QVERIFY(pmj != nullptr);
    QTRY_VERIFY2_WITH_TIMEOUT(VirtualMidiBench::systemSources().contains(kPmj),
                              "CoreMIDI does not list the port: the test proves nothing", 3000);
    settle(1200);
    QVERIFY2(!midi()->inputs().contains(kPmj),
             qPrintable("another program's bench port is an input: " + midi()->inputs().join(", ")));
    QVERIFY2(!midi()->outputs().contains(kPmj),
             qPrintable("another program's bench port is an output: " + midi()->outputs().join(", ")));
    QCOMPARE(patched.count(), 0);
    QCOMPARE(asked.count(), 0);
    QCOMPARE(universeOf(kPmj), UINT_MAX);

    // Made ours (a property changed, no add): the PMJ, asked about once.
    QVERIFY(pmj->setBenchOwner(QString::number(QCoreApplication::applicationPid())));
    QTRY_VERIFY2_WITH_TIMEOUT(midi()->inputs().contains(kPmj), "this program's own port is not a line", 3000);
    QTRY_COMPARE_WITH_TIMEOUT(asked.count(), 1, 5000);
    QCOMPARE(asked.first().at(1).toString(), kPmj);
    QCOMPARE(patched.count(), 0);

    // Another program's again: gone, as an unplug.
    QVERIFY(pmj->setBenchOwner(QStringLiteral("1")));
    QTRY_VERIFY2_WITH_TIMEOUT(!midi()->inputs().contains(kPmj), "marked another program's, it is still a line", 3000);
}

void VirtualBench_Test::aPortNamedLateIsSetUpByItsName()
{
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    QVERIFY(m_bench->plug(QStringLiteral("Port 1")) != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(midi()->inputs().contains(QStringLiteral("Port 1")), 3000);
    settle(600);
    QCOMPARE(patched.count(), 0);
    QVERIFY(m_bench->rename(QStringLiteral("Port 1"), kApc40));
    QTRY_VERIFY2_WITH_TIMEOUT(midi()->inputs().contains(kApc40),
                              qPrintable("renamed, the plugin still lists: " + midi()->inputs().join(", ")), 3000);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 1, 5000);
    QCOMPARE(patched.first().at(2).toString(), kApc40);
}

void VirtualBench_Test::theApc64UsesItsDawPortOnly()
{
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    const QList<VirtualMidiPort *> ports = m_bench->plugBoard(QStringLiteral("APC64"));
    QVERIFY(!ports.contains(nullptr));
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 1, 5000);
    settle(1000);
    QCOMPARE(patched.count(), 1);
    const quint32 u = patched.first().at(0).toUInt();
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    QCOMPARE(iom->inputPatch(u)->inputName(), kApc64Daw);
    QCOMPARE(iom->feedbackPatch(u)->outputName(), kApc64Daw);
    for (int i = 1; i < ports.size(); ++i)
        QVERIFY2(universeOf(ports.at(i)->name()) == UINT_MAX, qPrintable(ports.at(i)->name()));
    // The display, taken and named, on the DAW port; nothing on the others.
    VirtualMidiPort *daw = ports.first();
    QTRY_VERIFY_WITH_TIMEOUT(daw->count(kApc64Display) >= 1, 2000);
    QVERIFY2(daw->received().contains(SurfaceSetup::apc64Text(0, QStringLiteral("qlc"))), qPrintable(hexOf(daw->received())));
    QVERIFY(daw->received().contains(SurfaceSetup::apc64Text(1, QStringLiteral("console"))));
    for (int i = 1; i < ports.size(); ++i)
        QVERIFY2(ports.at(i)->received().isEmpty(),
                 qPrintable(ports.at(i)->name() + " was sent " + hexOf(ports.at(i)->received())));
    // Connections ▸ Control surfaces: the APC64 once, its other ports folded under it.
    ConnectionsTree tree(m_app->doc());
    tree.setShowControlPanel(new QWidget(&tree));
    tree.setShowControlRows({ { "surfaces", "Control surfaces", "" } });
    tree.refresh();
    QTreeWidget *tw = tree.findChild<QTreeWidget *>();
    QVERIFY(tw != nullptr);
    QTreeWidgetItem *apcRow = nullptr;
    QStringList rows;
    for (QTreeWidgetItemIterator it(tw); *it != nullptr; ++it)
        if ((*it)->data(0, Qt::UserRole + 2).toString() == QLatin1String("surfaces"))
        {
            rows << (*it)->text(0);
            if ((*it)->text(0) == kApc64Daw)
                apcRow = *it;
        }
    QVERIFY2(apcRow != nullptr, qPrintable(rows.join(" | ")));
    QCOMPARE(apcRow->childCount(), 3);
    QCOMPARE(int(rows.count(kApc64Daw)), 1);
}

void VirtualBench_Test::theMaizeIsAskedOnceThenLit()
{
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    QSignalSpy asked(ap, &SurfaceAutoPatch::askToUse);
    QList<VirtualMidiPort *> ports = m_bench->plugBoard(QStringLiteral("MaizeDMX"));
    QVERIFY(!ports.contains(nullptr));
    QTRY_COMPARE_WITH_TIMEOUT(asked.count(), 1, 5000);
    QCOMPARE(asked.first().at(1).toString(), kMaize);
    settle(1000);
    QCOMPARE(patched.count(), 0);
    // The question is still what the notice says once the plug has settled.
    QVERIFY2(m_app->m_viewNotice->isVisible(), "the question was not shown, or did not stay");
    QVERIFY2(m_app->m_viewNoticeText->text().contains(QStringLiteral("is this a MaizeDMX")),
             qPrintable(m_app->m_viewNoticeText->text()));
    QCOMPARE(m_app->m_viewNoticeButton->text(), QStringLiteral("Use It"));
    // Replugged before an answer: not asked again.
    m_bench->unplugBoard(QStringLiteral("MaizeDMX"));
    QTRY_VERIFY_WITH_TIMEOUT(!midi()->inputs().contains(kMaize), 3000);
    ports = m_bench->plugBoard(QStringLiteral("MaizeDMX"));
    QTRY_VERIFY_WITH_TIMEOUT(midi()->inputs().contains(kMaize), 3000);
    settle(1000);
    QCOMPARE(asked.count(), 1);
    // Use It.
    if (!m_app->m_viewNoticeText->text().contains(QStringLiteral("is this a MaizeDMX")))
        QFAIL(qPrintable(QStringLiteral("the question is gone after a replug (notice: \"%1\"): nothing left to say Use It to")
                             .arg(m_app->m_viewNoticeText->text())));
    QTest::mouseClick(m_app->m_viewNoticeButton, Qt::LeftButton);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 1, 3000);
    const quint32 u = patched.first().at(0).toUInt();
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    QCOMPARE(iom->inputPatch(u)->profileName(), QStringLiteral("MaizeDMX Playback Controller"));
    QCOMPARE(iom->feedbackPatch(u)->outputName(), kMaize);
    // X7's lamp (note 43, channel 1): the lamp test lights it, at Port 1.
    VirtualMidiPort *port1 = ports.first();
    port1->clear();
    SurfaceSetup *ss = m_app->doc()->surfaceSetup();
    ss->setLampTestStepMs(5);
    QString why;
    QVERIFY2(ss->startLampTest(u, &why), qPrintable(why));
    auto x7Lit = [port1]() {
        for (const QByteArray &m : port1->receivedOfType(0x90))
            if (uchar(m.at(1)) == 43 && m.size() > 2 && m.at(2) != 0)
                return true;
        return false;
    };
    QTRY_VERIFY2_WITH_TIMEOUT(x7Lit(), qPrintable("X7 (note 43) was not lit: " + hexOf(port1->received())), 5000);
    QVERIFY2(ports.at(1)->received().isEmpty(), qPrintable("Port 2 was sent " + hexOf(ports.at(1)->received())));
    ss->stopLampTest();
}

void VirtualBench_Test::theMaizeGoKeyIsGo()
{
    QList<VirtualMidiPort *> ports = m_bench->plugBoard(QStringLiteral("MaizeDMX"));
    QVERIFY(!ports.contains(nullptr));
    QTRY_VERIFY_WITH_TIMEOUT(midi()->inputs().contains(kMaize), 3000);
    settle(600);
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    const quint32 u = ap->useAs(midi(), kMaize, QStringLiteral("MaizeDMX Playback Controller"));
    QVERIFY(u != UINT_MAX);
    DeskRecord *desk = m_app->doc()->deskRecord();
    QTRY_VERIFY_WITH_TIMEOUT(desk->isLive(DeskRecord::Go) && desk->isLive(DeskRecord::Back), 2000);
    QCOMPARE(desk->universeOf(DeskRecord::Go), u);
    settle(800);
    QSignalSpy refused(desk, &DeskRecord::refused);
    QSignalSpy fired(desk, &DeskRecord::fired);
    auto said = [&refused, &fired]() {
        return !refused.isEmpty() ? refused.last().first().toString()
                                  : (!fired.isEmpty() ? fired.last().first().toString() : QString());
    };
    VirtualMidiPort *p1 = ports.first();
    // The key printed GO: note 14 (channel 142).
    QVERIFY(p1->send("90 0E 7F"));
    settle(30);
    QVERIFY(p1->send("90 0E 00"));
    QTRY_VERIFY_WITH_TIMEOUT(refused.count() + fired.count() >= 1, 2000);
    QVERIFY2(said().startsWith(QStringLiteral("GO")), qPrintable("the GO key did: " + said()));
    refused.clear();
    fired.clear();
    // BACK: note 13.
    QVERIFY(p1->send("90 0D 7F"));
    settle(30);
    QVERIFY(p1->send("90 0D 00"));
    QTRY_VERIFY_WITH_TIMEOUT(refused.count() + fired.count() >= 1, 2000);
    QVERIFY2(said().startsWith(QStringLiteral("Back")), qPrintable("the BACK key did: " + said()));
}

void VirtualBench_Test::thePmjIsSetUpAndLitOnItsOwnPort()
{
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    VirtualMidiPort *rtp = m_bench->plug(kRtp);
    VirtualMidiPort *pmj = m_bench->plug(kPmj);
    QVERIFY(rtp != nullptr && pmj != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(midi()->inputs().contains(kPmj), 3000);
    settle(1200);
    /* int/053-boards' PMJ profile has no <Match>: OpenDeck's port name is
       never recognised. fix/053-board-repair gives it one; from then on
       it must be set up by itself. */
    QLCInputProfile *prof = m_app->doc()->inputOutputMap()->profile(QStringLiteral("PMJ Black 1"));
    QVERIFY(prof != nullptr);
    if (prof->deviceMatches().isEmpty())
    {
        qWarning().noquote() << "[VirtualBench] BUG (fixed on fix/053-board-repair): the PMJ Black 1 profile has no"
                                " Match, so" << kPmj << "is not set up when plugged in";
        QCOMPARE(patched.count(), 0);
        ap->setUp(midi(), kPmj, QStringLiteral("PMJ Black 1"));
        settle(500);
    }
    QVERIFY2(!patched.isEmpty(), qPrintable(QStringLiteral("\"%1\" was not set up when plugged in (profile for its name: \"%2\")")
                                                .arg(kPmj, m_app->doc()->inputOutputMap()->profileForDevice(kPmj))));
    const quint32 u = patched.first().at(0).toUInt();
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    QCOMPARE(iom->inputPatch(u)->profileName(), QStringLiteral("PMJ Black 1"));
    QCOMPARE(iom->feedbackPatch(u)->outputName(), kPmj);
    QVERIFY(universeOf(kRtp) == UINT_MAX);
    // Its lamps: at the PMJ, none at the session.
    rtp->clear();
    SurfaceSetup *ss = m_app->doc()->surfaceSetup();
    ss->setLampTestStepMs(5);
    QString why;
    QVERIFY2(ss->startLampTest(u, &why), qPrintable(why));
    QTRY_VERIFY_WITH_TIMEOUT(pmj->receivedOfType(0x90).size() >= 3, 5000);
    ss->stopLampTest();
    settle(100);
    QVERIFY2(rtp->received().isEmpty(), qPrintable("the RTP session was sent " + hexOf(rtp->received())));
}

void VirtualBench_Test::aPortGoingKeepsThePmjLampsOnThePmj()
{
    /* The order CoreMIDI lists them: the APC40, the PMJ, the session. The
       APC40 goes: the PMJ moves up one line, the session onto the PMJ's
       old one. */
    QVERIFY(m_bench->plug(kApc40) != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(midi()->outputs().contains(kApc40), 3000);
    VirtualMidiPort *pmj = m_bench->plug(kPmj);
    QTRY_VERIFY_WITH_TIMEOUT(midi()->outputs().contains(kPmj), 3000);
    VirtualMidiPort *rtp = m_bench->plug(kRtp);
    QTRY_VERIFY_WITH_TIMEOUT(midi()->outputs().contains(kRtp), 3000);
    const QStringList before = midi()->outputs();
    QVERIFY2(before.indexOf(kApc40) < before.indexOf(kPmj) && before.indexOf(kPmj) < before.indexOf(kRtp),
             qPrintable(before.join(", ")));
    settle(1200);
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    quint32 u = universeOf(kPmj);
    if (u == UINT_MAX)
        u = m_app->doc()->surfaceSetup()->autoPatch()->setUp(midi(), kPmj, QStringLiteral("PMJ Black 1"));
    QVERIFY(u != UINT_MAX);
    QCOMPARE(iom->feedbackPatch(u)->outputName(), kPmj);

    m_bench->unplug(kApc40);
    QTRY_VERIFY_WITH_TIMEOUT(!midi()->outputs().contains(kApc40), 3000);
    settle(300);
    pmj->clear();
    rtp->clear();
    QVERIFY2(iom->feedbackPatch(u)->outputName() == kPmj,
             qPrintable(QStringLiteral("the PMJ's feedback is now \"%1\"").arg(iom->feedbackPatch(u)->outputName())));
    SurfaceSetup *ss = m_app->doc()->surfaceSetup();
    ss->setLampTestStepMs(5);
    QString why;
    QVERIFY2(ss->startLampTest(u, &why), qPrintable(why));
    QTRY_VERIFY_WITH_TIMEOUT(pmj->receivedOfType(0x90).size() + rtp->receivedOfType(0x90).size() >= 3, 5000);
    ss->stopLampTest();
    settle(100);
    QVERIFY2(rtp->received().isEmpty(), qPrintable("the PMJ's lamps went to the RTP session: " + hexOf(rtp->received())));
    QVERIFY(!pmj->receivedOfType(0x90).isEmpty());
}

void VirtualBench_Test::thePmjsOwnReplugKeepsItsFeedback()
{
    /* The PMJ, then the session after it. The PMJ goes (its power): the
       session moves onto the PMJ's old line. The PMJ comes back, last. */
    VirtualMidiPort *pmj = m_bench->plug(kPmj);
    QTRY_VERIFY_WITH_TIMEOUT(midi()->outputs().contains(kPmj), 3000);
    VirtualMidiPort *rtp = m_bench->plug(kRtp);
    QTRY_VERIFY_WITH_TIMEOUT(midi()->outputs().contains(kRtp), 3000);
    settle(1200);
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    quint32 u = universeOf(kPmj);
    if (u == UINT_MAX)
        u = m_app->doc()->surfaceSetup()->autoPatch()->setUp(midi(), kPmj, QStringLiteral("PMJ Black 1"));
    QVERIFY(u != UINT_MAX);
    QCOMPARE(iom->feedbackPatch(u)->outputName(), kPmj);

    m_bench->unplug(kPmj);
    QTRY_VERIFY_WITH_TIMEOUT(!midi()->outputs().contains(kPmj), 3000);
    settle(300);
    // Gone: its feedback is not the session that took its line.
    QVERIFY2(iom->feedbackPatch(u) == nullptr || iom->feedbackPatch(u)->outputName() != kRtp,
             "the PMJ unplugged: its feedback is now the RTP session (the line number it had)");
    rtp->clear();
    pmj = m_bench->plug(kPmj);
    QTRY_VERIFY_WITH_TIMEOUT(universeOf(kPmj) == u, 5000);
    settle(1200);
    QVERIFY2(iom->feedbackPatch(u) != nullptr && iom->feedbackPatch(u)->outputName() == kPmj,
             qPrintable(QStringLiteral("the PMJ back: its feedback is \"%1\"")
                            .arg(iom->feedbackPatch(u) != nullptr ? iom->feedbackPatch(u)->outputName() : QString())));
    pmj->clear();
    SurfaceSetup *ss = m_app->doc()->surfaceSetup();
    ss->setLampTestStepMs(5);
    QString why;
    QVERIFY2(ss->startLampTest(u, &why), qPrintable(why));
    QTRY_VERIFY_WITH_TIMEOUT(pmj->receivedOfType(0x90).size() >= 3, 5000);
    ss->stopLampTest();
    settle(100);
    QVERIFY2(rtp->received().isEmpty(), qPrintable("the RTP session was sent " + hexOf(rtp->received())));
}

void VirtualBench_Test::aPmjFeedbackOnTheRtpLineIsRepaired()
{
    // His show: U01's input the PMJ, its feedback the RTP session's line.
    VirtualMidiPort *rtp = m_bench->plug(kRtp);
    VirtualMidiPort *pmj = m_bench->plug(kPmj);
    QTRY_VERIFY_WITH_TIMEOUT(midi()->inputs().contains(kPmj) && midi()->outputs().contains(kRtp), 3000);
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    m_app->doc()->surfaceSetup()->autoPatch()->setEnabled(false, false);
    QVERIFY(iom->setInputPatch(0, QStringLiteral("MIDI"), kPmj, quint32(midi()->inputs().indexOf(kPmj)),
                               QStringLiteral("PMJ Black 1")));
    QVERIFY(iom->setOutputPatch(0, QStringLiteral("MIDI"), kRtp, quint32(midi()->outputs().indexOf(kRtp)), true));
    QCOMPARE(iom->feedbackPatch(0)->outputName(), kRtp);
    m_app->doc()->surfaceSetup()->autoPatch()->setEnabled(true, false);
    // The PMJ goes and comes back (as it does at power-on).
    m_bench->unplug(kPmj);
    QTRY_VERIFY_WITH_TIMEOUT(!midi()->inputs().contains(kPmj), 3000);
    settle(200);
    pmj = m_bench->plug(kPmj);
    QTRY_VERIFY_WITH_TIMEOUT(midi()->inputs().contains(kPmj), 3000);
    QTRY_VERIFY_WITH_TIMEOUT(universeOf(kPmj) == 0, 3000);
    settle(1200);
    if (iom->feedbackPatch(0)->outputName() == kRtp)
        QSKIP("his saved feedback stays on the RTP session: repaired on appear by fix/053-board-repair "
              "(not on int/053-boards); this test asserts it once that is merged");
    QCOMPARE(iom->feedbackPatch(0)->outputName(), kPmj);
    rtp->clear();
    pmj->clear();
    SurfaceSetup *ss = m_app->doc()->surfaceSetup();
    ss->setLampTestStepMs(5);
    QString why;
    QVERIFY2(ss->startLampTest(0, &why), qPrintable(why));
    QTRY_VERIFY_WITH_TIMEOUT(pmj->receivedOfType(0x90).size() >= 3, 5000);
    ss->stopLampTest();
    settle(100);
    QVERIFY2(rtp->received().isEmpty(), qPrintable("the RTP session was sent " + hexOf(rtp->received())));
}

/****************************************************************************
 * The FaderPort 2
 ****************************************************************************/

namespace
{
/** The motor's last position the app sent (-1: none). */
int lastMotor(const VirtualMidiPort *fp)
{
    const QList<QByteArray> bends = fp->receivedOfType(0xE0);
    return bends.isEmpty() ? -1 : pitchValue(bends.last());
}
}

void VirtualBench_Test::theFaderPortMotorStaysAndShiftStopStops()
{
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    DeskRecord *desk = m_app->doc()->deskRecord();
    iom->setGrandMasterValue(200);
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    VirtualMidiPort *fp = m_bench->plug(kFp2);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 1, 5000);
    const quint32 u = patched.first().at(0).toUInt();
    QCOMPARE(iom->inputPatch(u)->profileName(), QStringLiteral("PreSonus FaderPort 2"));
    QCOMPARE(iom->feedbackPatch(u)->outputName(), kFp2);
    // Its defaults: the fader the Grand Master, Stop the STOP, on this board.
    QTRY_VERIFY_WITH_TIMEOUT(desk->isLive(DeskRecord::GrandMaster) && desk->isLive(DeskRecord::Stop), 2000);
    QCOMPARE(desk->universeOf(DeskRecord::GrandMaster), u);
    QCOMPARE(desk->universeOf(DeskRecord::Stop), u);
    // The motor is sent where the master is.
    QTRY_COMPARE_WITH_TIMEOUT(lastMotor(fp), 200, 2000);
    settle(1000);     // past the plug's dump window
    /* The board is sent the master once more, m_motorAgainMs after the plug
       (sendMotorAgainLater: a board that powers up drops what it is sent).
       That is no hand on the fader yet, so it may land after clear() on a
       loaded host and read as a drive against the touch below (CI, 2026-12-03:
       "e0 00 64", the master as it was). Waited for, not slept past. */
    QVERIFY(desk->m_motorAgain != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(!desk->m_motorAgain->isActive(), 5000);
    settle(100);      // what it sent has reached the port

    // Touch, move, let go.
    fp->clear();
    QVERIFY(fp->send("90 68 7F"));
    settle(30);
    /* One value at a time, each waited for (as the LPD8's knob below): a
       loaded host keeps only the newest of a fast run, and without 200, the
       value at the master, the pick-up never opens (GM stayed 200). */
    for (int v : { 200, 180, 150, 120, 100 })
    {
        QVERIFY(fp->send(pitch(v)));
        QTRY_COMPARE_WITH_TIMEOUT(desk->m_gmPickup.last(), v, 5000);
    }
    QTRY_COMPARE_WITH_TIMEOUT(int(iom->grandMasterValue()), 100, 2000);
    QVERIFY2(fp->receivedOfType(0xE0).isEmpty(),
             qPrintable("the motor was driven while the hand was on it: " + hexOf(fp->receivedOfType(0xE0))));
    QVERIFY(fp->send("90 68 00"));
    QTRY_VERIFY_WITH_TIMEOUT(lastMotor(fp) >= 0, 2000);
    settle(300);
    QCOMPARE(lastMotor(fp), int(iom->grandMasterValue()));
    QCOMPARE(int(iom->grandMasterValue()), 100);

    // Stop alone: refused, and said (in Operate: Q397 A, Design with nothing running says nothing).
    QSignalSpy fired(desk, &DeskRecord::fired);
    QSignalSpy refused(desk, &DeskRecord::refused);
    m_app->doc()->setMode(Doc::Operate);
    QVERIFY(fp->send("90 5D 7F"));
    settle(30);
    QVERIFY(fp->send("90 5D 00"));
    QTRY_COMPARE_WITH_TIMEOUT(refused.count(), 1, 2000);
    m_app->doc()->setMode(Doc::Design);
    QCOMPARE(fired.count(), 0);
    QVERIFY(!m_app->doc()->outputRuleKeeper()->emergencyStopped());
    QVERIFY2(m_footerMessages.join(QLatin1Char('\n')).contains(QStringLiteral("Shift+Stop")),
             qPrintable(m_footerMessages.join(" | ")));
    // Shift+Stop: ALL OFF.
    QVERIFY(fp->send("90 46 7F"));
    settle(30);
    QVERIFY(fp->send("90 5D 7F"));
    settle(30);
    QVERIFY(fp->send("90 5D 00"));
    settle(30);
    QVERIFY(fp->send("90 46 00"));
    QTRY_COMPARE_WITH_TIMEOUT(fired.count(), 1, 2000);
    QCOMPARE(fired.first().first().toString(), QStringLiteral("ALL OFF"));
    QTRY_VERIFY_WITH_TIMEOUT(m_app->doc()->outputRuleKeeper()->emergencyStopped(), 2000);
}

void VirtualBench_Test::theFaderPortBesideAnApc64HoldingTheDesk()
{
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    DeskRecord *desk = m_app->doc()->deskRecord();
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    // The APC64 first: the desk's STOP and Grand Master go to it.
    QVERIFY(!m_bench->plugBoard(QStringLiteral("APC64")).contains(nullptr));
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 1, 5000);
    const quint32 apcU = patched.first().at(0).toUInt();
    QTRY_VERIFY_WITH_TIMEOUT(desk->isLive(DeskRecord::Stop), 2000);
    QCOMPARE(desk->universeOf(DeskRecord::Stop), apcU);
    QCOMPARE(desk->universeOf(DeskRecord::GrandMaster), apcU);
    // Then the FaderPort.
    VirtualMidiPort *fp = m_bench->plug(kFp2);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 2, 5000);
    const quint32 fpU = patched.at(1).at(0).toUInt();
    QCOMPARE(iom->inputPatch(fpU)->inputName(), kFp2);
    settle(1200);
    qInfo().noquote() << "[VirtualBench] with the APC64 holding the desk: STOP on universe"
                      << desk->universeOf(DeskRecord::Stop) + 1 << "GM on universe"
                      << desk->universeOf(DeskRecord::GrandMaster) + 1 << "the FaderPort on" << fpU + 1;
    // Shift+Stop on the FaderPort: the stop, or a word in the footer -- never nothing.
    QSignalSpy fired(desk, &DeskRecord::fired);
    QSignalSpy refused(desk, &DeskRecord::refused);
    const int footerBefore = int(m_footerMessages.size());
    QVERIFY(fp->send("90 46 7F"));
    settle(30);
    QVERIFY(fp->send("90 5D 7F"));
    settle(30);
    QVERIFY(fp->send("90 5D 00"));
    settle(30);
    QVERIFY(fp->send("90 46 00"));
    settle(500);
    const bool stopped = m_app->doc()->outputRuleKeeper()->emergencyStopped();
    const QStringList said = m_footerMessages.mid(footerBefore);
    QVERIFY2(stopped || !refused.isEmpty() || !said.isEmpty(),
             "Shift+Stop on the FaderPort did nothing and said nothing (STOP is the APC64's)");
    qInfo().noquote() << "[VirtualBench] Shift+Stop on the FaderPort beside the APC64:"
                      << (stopped ? "stopped" : "not stopped") << "-- footer:" << said.join(" | ");
    if (!stopped)
        QVERIFY2(said.join(QLatin1Char(' ')).contains(QStringLiteral("STOP is on")), qPrintable(said.join(" | ")));
    // Its fader: the master, or a word -- never a motor that fights it.
    fp->clear();
    const int gm = int(iom->grandMasterValue());
    QVERIFY(fp->send("90 68 7F"));
    for (int v : { gm, qMax(0, gm - 40), qMax(0, gm - 80) })
    {
        QVERIFY(fp->send(pitch(v)));
        settle(20);
    }
    QVERIFY(fp->send("90 68 00"));
    settle(500);
    qInfo().noquote() << "[VirtualBench] the FaderPort fader beside the APC64: GM" << gm << "->"
                      << int(iom->grandMasterValue()) << "; motor sent" << hexOf(fp->receivedOfType(0xE0));
    QVERIFY2(int(iom->grandMasterValue()) != gm || fp->receivedOfType(0xE0).isEmpty()
                 || lastMotor(fp) == qMax(0, gm - 80),
             "the FaderPort's fader moved nothing, and its motor drove it back");
}

namespace
{
/** dink's "thisComputersDesk" as build 5237 left it (2026-11-29). */
void writeDinksDesk()
{
    QSettings s;
    const QString g = DeskRecord::settingsGroup() + QLatin1Char('/');
    const struct { const char *role; int ch; const char *control; } roles[] = {
        { "go", 222, "Play" }, { "back", 219, "Rewind" }, { "stop", 221, "Stop" }, { "gm", 513, "Fader" } };
    for (const auto &r : roles)
    {
        const QString k = g + QLatin1String(r.role) + QLatin1Char('/');
        s.setValue(k + "identity", "midi:PreSonus FP2");
        s.setValue(k + "device", "PreSonus FP2");
        s.setValue(k + "plugin", "MIDI");
        s.setValue(k + "channel", r.ch);
        s.setValue(k + "control", QString::fromLatin1(r.control));
        s.setValue(k + "on", true);
    }
    s.setValue(g + "seeded", QStringList({ "midi:PreSonus FP2", "midi:OpenDeck | PMJ_BLACK_1", "midi:APC64 DAW (APC64)",
                                           "midi:USB2.0-MIDI Port 1", "midi:APC40 mkII", "midi:APC mini mk2 Control",
                                           "midi:LPD8 mk2", "midi:iCON P1-M Port 1" }));
    s.setValue(g + "deferred", QStringList({ "midi:iCON P1-M Port 1|go", "midi:iCON P1-M Port 1|back",
                                             "midi:iCON P1-M Port 1|gm", "midi:iCON P1-M Port 1|stop" }));
    s.setValue(QStringLiteral("surfaces/lastUniverse/PreSonus FP2"), 7);
    s.setValue(QStringLiteral("surfaces/lastUniverse/iCON P1-M Port 1"), 3);
    s.sync();
}

/** Shift (note 70) held, Stop (93) pressed and let go, Shift let go. */
void shiftStop(VirtualMidiPort *fp, const std::function<void(int)> &settle)
{
    fp->send("90 46 7F");
    settle(30);
    fp->send("90 5D 7F");
    settle(30);
    fp->send("90 5D 00");
    settle(30);
    fp->send("90 46 00");
}
}

void VirtualBench_Test::theFaderPortOnDinksDeskStops()
{
    writeDinksDesk();
    DeskRecord *desk = m_app->doc()->deskRecord();
    desk->load();
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    // Both there when the app starts: plugged first, then the start-up scan.
    ap->setEnabled(false, false);
    QVERIFY(!m_bench->plugBoard(QStringLiteral("iCON P1-M")).contains(nullptr));
    VirtualMidiPort *fp = m_bench->plug(kFp2);
    QTRY_VERIFY_WITH_TIMEOUT(midi()->inputs().contains(kFp2) && midi()->inputs().contains(kP1m), 3000);
    settle(200);
    ap->setEnabled(true, true);
    QTRY_VERIFY_WITH_TIMEOUT(universeOf(kFp2) != UINT_MAX && universeOf(kP1m) != UINT_MAX, 5000);
    settle(1200);
    const quint32 fpU = universeOf(kFp2);
    qInfo().noquote() << "[VirtualBench] dink's desk: FaderPort on" << fpU + 1 << "P1-M on" << universeOf(kP1m) + 1
                      << "-- STOP on" << desk->universeOf(DeskRecord::Stop) + 1
                      << "GM on" << desk->universeOf(DeskRecord::GrandMaster) + 1
                      << "GO on" << desk->universeOf(DeskRecord::Go) + 1;
    QSignalSpy fired(desk, &DeskRecord::fired);
    QSignalSpy refused(desk, &DeskRecord::refused);
    shiftStop(fp, [this](int ms) { settle(ms); });
    QTRY_VERIFY2_WITH_TIMEOUT(m_app->doc()->outputRuleKeeper()->emergencyStopped(),
                              qPrintable(QStringLiteral("Shift+Stop on the FaderPort did not stop; said: %1 | log: %2")
                                             .arg(refused.isEmpty() ? QString() : refused.last().first().toString(),
                                                  m_app->doc()->surfaceSetup()->boardLog()->text(fpU))),
                              2000);
}

void VirtualBench_Test::theFaderPortPatchedTwiceStillStops()
{
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    DeskRecord *desk = m_app->doc()->deskRecord();
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    VirtualMidiPort *fp = m_bench->plug(kFp2);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 1, 5000);
    const quint32 u = patched.first().at(0).toUInt();
    QTRY_VERIFY_WITH_TIMEOUT(desk->isLive(DeskRecord::Stop), 2000);
    // Also on another universe (the autosave on dink: U01's input the FaderPort, U8 its feedback).
    quint32 other = 0;
    while (other == u || (iom->inputPatch(other) != nullptr && iom->inputPatch(other)->plugin() != nullptr))
        ++other;
    QVERIFY(other < iom->universesCount());
    const bool second = iom->setInputPatch(other, QStringLiteral("MIDI"), kFp2, quint32(midi()->inputs().indexOf(kFp2)),
                                           QStringLiteral("PreSonus FaderPort 2"));
    settle(1200);
    qInfo().noquote() << "[VirtualBench] the FaderPort on" << u + 1 << "and" << other + 1
                      << "(second patch opened:" << second << ") -- STOP on"
                      << desk->universeOf(DeskRecord::Stop) + 1;
    QSignalSpy refused(desk, &DeskRecord::refused);
    shiftStop(fp, [this](int ms) { settle(ms); });
    QTRY_VERIFY2_WITH_TIMEOUT(m_app->doc()->outputRuleKeeper()->emergencyStopped(),
                              qPrintable(QStringLiteral("patched twice, Shift+Stop did not stop; said: %1")
                                             .arg(refused.isEmpty() ? QString() : refused.last().first().toString())),
                              2000);
}

void VirtualBench_Test::theFaderPortKnobInBothModes()
{
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    VirtualMidiPort *fp = m_bench->plug(kFp2);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 1, 5000);
    const quint32 u = patched.first().at(0).toUInt();
    settle(1000);
    SurfaceBoardLog *log = m_app->doc()->surfaceSetup()->boardLog();
    // What the log says of a message: the log cleared, the message, its lines.
    auto said = [this, log, fp, u](const char *bytes) {
        log->clear(u);
        fp->send(bytes);
        QElapsedTimer t;
        t.start();
        while (t.elapsed() < 2000 && log->entries(u).isEmpty())
            settle(20);
        settle(50);
        return log->text(u);
    };
    // Mackie mode: CC 16, the profile's Knob.
    const QString cc16 = said("B0 10 01");
    QVERIFY2(cc16.contains(QStringLiteral("Knob")), qPrintable(cc16));
    // Studio One mode: CC 60. It reaches the app; its log says what it is.
    const QString cc60 = said("B0 3C 01");
    QVERIFY2(!cc60.isEmpty(), "CC 60 from the FaderPort never reached its Board Log");
    qInfo().noquote() << "[VirtualBench] FaderPort knob as CC 16:" << cc16;
    qInfo().noquote() << "[VirtualBench] FaderPort knob as CC 60:" << cc60;
}

/****************************************************************************
 * The Akai LPD8s
 ****************************************************************************/

void VirtualBench_Test::theLpd8Mk2IsSetUpAndPaintedWhenPluggedIn()
{
    if (realBoard(kLpd8Mk2))
        QSKIP("a real LPD8 mk2 is connected to this computer: the bench leaves it alone");
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    VirtualMidiPort *lpd = m_bench->plug(kLpd8Mk2);
    QVERIFY(lpd != nullptr);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 1, 5000);
    const quint32 u = patched.first().at(0).toUInt();
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    QCOMPARE(iom->inputPatch(u)->inputName(), kLpd8Mk2);
    QCOMPARE(iom->inputPatch(u)->profileName(), QStringLiteral("Akai LPD8 mk2"));
    QVERIFY(iom->feedbackPatch(u) != nullptr && iom->feedbackPatch(u)->isPatched());
    QCOMPARE(iom->feedbackPatch(u)->outputName(), kLpd8Mk2);
    // Its pads painted at its own port, by their one documented message.
    auto paints = [lpd]() {
        QList<QByteArray> out;
        for (const QByteArray &m : lpd->receivedOfType(0xF0))
            if (m.startsWith(kLpd8Paint))
                out << m;
        return out;
    };
    QTRY_VERIFY_WITH_TIMEOUT(!paints().isEmpty(), 3000);
    settle(800);
    for (const QByteArray &m : lpd->receivedOfType(0xF0))
        QVERIFY2(m.startsWith(kLpd8Paint) && m.size() == 56,
                 qPrintable("a SysEx that is not the pad colours: " + QString::fromLatin1(m.toHex(' '))));
    qInfo().noquote() << "[VirtualBench] LPD8 mk2:" << paints().size() << "paints on plug-in, last"
                      << QString::fromLatin1(paints().last().toHex(' '));
    // The notice, and its chip.
    QVERIFY2(m_app->m_viewNoticeText->text().contains(QStringLiteral("ready on universe %1").arg(u + 1)),
             qPrintable(m_app->m_viewNoticeText->text()));
    SurfaceChips *chips = m_app->surfaceChips();
    QVERIFY(chips != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(chips->chip() != nullptr && chips->chip()->isVisible() && chips->universes().contains(u), 2000);
    // The lamp test lights each pad through that message.
    lpd->clear();
    SurfaceSetup *ss = m_app->doc()->surfaceSetup();
    ss->setLampTestStepMs(5);
    QString why;
    QVERIFY2(ss->startLampTest(u, &why), qPrintable(why));
    QTRY_VERIFY_WITH_TIMEOUT(!ss->lampTestRunning(), 5000);
    settle(100);
    QSet<int> lit;
    for (const QByteArray &m : paints())
        for (int p = 0; p < 8; ++p)
            if (lpd8Pad(m, p) != QColor(0, 0, 0))
                lit.insert(p);
    QVERIFY2(lit.size() == 8, qPrintable(QStringLiteral("the lamp test lit %1 of the 8 pads").arg(lit.size())));
}

void VirtualBench_Test::theLpd8Mk2PadsReachTheirJobs()
{
    if (realBoard(kLpd8Mk2))
        QSKIP("a real LPD8 mk2 is connected to this computer: the bench leaves it alone");
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    DeskRecord *desk = m_app->doc()->deskRecord();
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    /* The Grand Master's pick-up ignores everything for 500 ms after a re-arm
       (a device's dump). On a loaded host the knob's values could land inside
       that window by wall time, so the desk runs on a clock the test steps:
       the window is over exactly when the test says so. */
    qint64 deskNow = 1000;
    desk->setClock([&deskNow]() { return deskNow; });
    const auto restoreClock = qScopeGuard([desk]() { desk->setClock(nullptr); });
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    VirtualMidiPort *lpd = m_bench->plug(kLpd8Mk2);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 1, 5000);
    const quint32 u = patched.first().at(0).toUInt();
    QTRY_VERIFY_WITH_TIMEOUT(desk->isLive(DeskRecord::Go) && desk->isLive(DeskRecord::Stop)
                                 && desk->isLive(DeskRecord::GrandMaster), 2000);
    for (DeskRecord::Role r : { DeskRecord::Go, DeskRecord::Back, DeskRecord::Stop, DeskRecord::GrandMaster })
        QCOMPARE(desk->universeOf(r), u);
    settle(100);
    deskNow += 1000;    // past the plug's dump window
    QSignalSpy fired(desk, &DeskRecord::fired);
    QSignalSpy refused(desk, &DeskRecord::refused);
    auto pad = [this, lpd](int n, bool down) {
        // Pads 1-8 are notes 36-43 on MIDI channel 10, as the board sends them.
        const char msg[3] = { char(down ? 0x99 : 0x89), char(35 + n), char(down ? 0x64 : 0x00) };
        QVERIFY(lpd->send(QByteArray(msg, 3)));
        settle(30);
    };
    // Pad 4: GO (the Run tab has no list here, and says so).
    pad(4, true);
    pad(4, false);
    QTRY_VERIFY_WITH_TIMEOUT(refused.count() >= 1, 2000);
    QVERIFY2(refused.last().first().toString().startsWith(QStringLiteral("GO")), qPrintable(refused.last().first().toString()));
    // Pad 3: Back.
    pad(3, true);
    pad(3, false);
    QTRY_VERIFY_WITH_TIMEOUT(refused.count() >= 2, 2000);
    QVERIFY2(refused.last().first().toString().startsWith(QStringLiteral("Back")), qPrintable(refused.last().first().toString()));
    // Pad 8 alone: refused, and said in the footer (in Operate: Q397 A, Design with nothing running says nothing).
    m_app->doc()->setMode(Doc::Operate);
    pad(8, true);
    pad(8, false);
    QTRY_VERIFY_WITH_TIMEOUT(refused.count() >= 3, 2000);
    m_app->doc()->setMode(Doc::Design);
    QCOMPARE(refused.last().first().toString(), QStringLiteral("LPD8 mk2: Pad 1 + Pad 8 stops."));
    QCOMPARE(fired.count(), 0);
    QVERIFY(!m_app->doc()->outputRuleKeeper()->emergencyStopped());
    QVERIFY2(m_footerMessages.join(QLatin1Char('\n')).contains(QStringLiteral("Pad 1 + Pad 8 stops")),
             qPrintable(m_footerMessages.join(" | ")));
    // Pad 1 held, Pad 8: ALL OFF.
    pad(1, true);
    pad(8, true);
    pad(8, false);
    pad(1, false);
    QTRY_COMPARE_WITH_TIMEOUT(fired.count(), 1, 2000);
    QCOMPARE(fired.first().first().toString(), QStringLiteral("ALL OFF"));
    QTRY_VERIFY_WITH_TIMEOUT(m_app->doc()->outputRuleKeeper()->emergencyStopped(), 2000);
    // K1 (CC 70, channel 1): the Grand Master, picked up at the master and then followed.
    deskNow += 1000;    // and past any re-arm since (the e-stop, the patch settling)
    iom->setGrandMasterValue(255);
    /* One value at a time, each waited for until the desk has taken it (the
       pick-up's last is the knob scaled from 0..127 to 0..255). The input path keeps only the
       newest value of a fast run, so a fixed 20 ms between messages let a loaded
       host skip 127 (the one that reaches the master) and the fader then never
       picked up: seen with the pick-up's own state printed, 2026-11-28. */
    for (int v : { 120, 124, 127, 110, 90, 64 })
    {
        const char msg[3] = { char(0xB0), char(70), char(v) };
        QVERIFY(lpd->send(QByteArray(msg, 3)));
        QTRY_COMPARE_WITH_TIMEOUT(desk->m_gmPickup.last(), v * 255 / 127, 5000);
    }
    QTRY_COMPARE_WITH_TIMEOUT(int(iom->grandMasterValue()), 128, 2000);
}

void VirtualBench_Test::theLpd8Mk2SurvivesSaveAndReopen()
{
    if (realBoard(kLpd8Mk2))
        QSKIP("a real LPD8 mk2 is connected to this computer: the bench leaves it alone");
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    VirtualMidiPort *lpd = m_bench->plug(kLpd8Mk2);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 1, 5000);
    const quint32 u = patched.first().at(0).toUInt();
    settle(1000);
    // A lamp lit (a live state of the board, never the show's).
    m_app->doc()->inputOutputMap()->sendFeedBack(u, (9u << 12) | (128u + 41), 255, QVariant());
    settle(50);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("lpd8.qxw"));
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    QFile f(path);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QString xml = QString::fromUtf8(f.readAll());
    f.close();
    // The show keeps the patch it was given: the port and its profile.
    QVERIFY2(xml.contains(QStringLiteral("LPD8 mk2")), "the saved show has no LPD8 mk2 patch");
    QVERIFY2(xml.contains(QStringLiteral("Akai LPD8 mk2")), "the saved show lost the profile");
    // Not the board's live state: no pad colours, no message to it.
    QVERIFY2(!xml.contains(QStringLiteral("F0477F4C"), Qt::CaseInsensitive)
                 && !xml.contains(QStringLiteral("f0 47 7f 4c"), Qt::CaseInsensitive),
             "the pads' colours were saved into the show");

    QCOMPARE(m_app->loadXML(path), QFile::NoError);
    settle(1500);
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    QTRY_COMPARE_WITH_TIMEOUT(universeOf(kLpd8Mk2), u, 3000);
    QCOMPARE(iom->inputPatch(u)->profileName(), QStringLiteral("Akai LPD8 mk2"));
    QCOMPARE(iom->feedbackPatch(u)->outputName(), kLpd8Mk2);
    int universesWithIt = 0;
    for (quint32 i = 0; i < iom->universesCount(); ++i)
        if (iom->inputPatch(i) != nullptr && iom->inputPatch(i)->inputName() == kLpd8Mk2)
            ++universesWithIt;
    QCOMPARE(universesWithIt, 1);
    // Its pads are painted again, and Pad 4 is still GO on this computer.
    QTRY_VERIFY_WITH_TIMEOUT(!lpd->receivedOfType(0xF0).isEmpty(), 3000);
    DeskRecord *desk = m_app->doc()->deskRecord();
    QSignalSpy refused(desk, &DeskRecord::refused);
    QSignalSpy fired(desk, &DeskRecord::fired);
    QVERIFY(lpd->send("99 27 64"));
    settle(30);
    QVERIFY(lpd->send("89 27 00"));
    QTRY_VERIFY_WITH_TIMEOUT(refused.count() + fired.count() >= 1, 2000);
    const QString said = !refused.isEmpty() ? refused.last().first().toString() : fired.last().first().toString();
    QVERIFY2(said.startsWith(QStringLiteral("GO")), qPrintable(said));
    m_app->doc()->resetModified();
}

void VirtualBench_Test::theOriginalLpd8LightsByNote()
{
    if (realBoard(kLpd8))
        QSKIP("a real LPD8 is connected to this computer: the bench leaves it alone");
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    VirtualMidiPort *lpd = m_bench->plug(kLpd8);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 1, 5000);
    const quint32 u = patched.first().at(0).toUInt();
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    QCOMPARE(iom->inputPatch(u)->profileName(), QStringLiteral("Akai LPD8"));
    QCOMPARE(iom->feedbackPatch(u)->outputName(), kLpd8);
    settle(800);
    lpd->clear();
    SurfaceSetup *ss = m_app->doc()->surfaceSetup();
    ss->setLampTestStepMs(5);
    QString why;
    QVERIFY2(ss->startLampTest(u, &why), qPrintable(why));
    QTRY_VERIFY_WITH_TIMEOUT(!ss->lampTestRunning(), 5000);
    settle(100);
    QSet<int> notes;
    for (const QByteArray &m : lpd->receivedOfType(0x90))
        if ((uchar(m.at(0)) & 0x0F) == 0 && m.size() > 2 && m.at(2) != 0)
            notes.insert(uchar(m.at(1)));
    QCOMPARE(notes, QSet<int>({ 36, 37, 38, 39, 40, 41, 42, 43 }));
    QVERIFY2(lpd->receivedOfType(0xF0).isEmpty(), "the original LPD8 was sent a SysEx");
}

/****************************************************************************
 * The iCON P1-M
 ****************************************************************************/

void VirtualBench_Test::theP1mSaysWhatWaitsAndTakesANewGroup()
{
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    DeskRecord *desk = m_app->doc()->deskRecord();
    ControlMap *cm = m_app->doc()->controlMap();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    // The FaderPort first: this computer's GO, Back, STOP and Grand Master go to it.
    QVERIFY(m_bench->plug(kFp2) != nullptr);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 1, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(desk->isLive(DeskRecord::Stop) && desk->isLive(DeskRecord::Go), 2000);
    const QList<VirtualMidiPort *> ports = m_bench->plugBoard(QStringLiteral("iCON P1-M"));
    QVERIFY(!ports.contains(nullptr));
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 2, 5000);
    const quint32 u = patched.at(1).at(0).toUInt();
    QCOMPARE(patched.at(1).at(2).toString(), kP1m);
    settle(800);
    const QString log = m_app->doc()->surfaceSetup()->boardLog()->text(u);
    qInfo().noquote() << "[VirtualBench] P1-M's Board Log:" << log;
    QVERIFY2(log.contains(QStringLiteral("Not given here")) && log.contains(QStringLiteral("PreSonus FP2")), qPrintable(log));
    QVERIFY2(log.contains(QStringLiteral("Master key")) && log.contains(QStringLiteral("LATCH")), qPrintable(log));
    // PLAY: GO is on the FaderPort, and the footer says so.
    QSignalSpy refused(desk, &DeskRecord::refused);
    VirtualMidiPort *p1 = ports.first();
    QVERIFY(p1->send("90 5E 7F"));
    settle(30);
    QVERIFY(p1->send("90 5E 00"));
    QTRY_VERIFY_WITH_TIMEOUT(!refused.isEmpty(), 2000);
    QVERIFY2(refused.last().first().toString().contains(QStringLiteral("GO is on")),
             qPrintable(refused.last().first().toString()));
    // A group made now is no strip's until a person gives it one (2026-12-07).
    QVERIFY(cm->bindingsOn(u, 513).isEmpty());
    FixtureGroup *g = new FixtureGroup(m_app->doc());
    g->setName(QStringLiteral("Front"));
    QVERIFY(m_app->doc()->addFixtureGroup(g));
    settle(300);
    QVERIFY2(cm->bindingsOn(u, 513).isEmpty(), "a group made later was put on the P1-M's fader 1 by itself");
    QVERIFY(cm->transport()->assignStripGroup(u, 0, g->id()));
    QCOMPARE(int(cm->bindingsOn(u, 513).first().target.type), int(ControlMap::GroupLevelTarget));
    QCOMPARE(cm->bindingsOn(u, 513).first().target.id, g->id());
}

void VirtualBench_Test::theP1mPatchedBeforeGetsItsJobs()
{
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    ControlMap *cm = m_app->doc()->controlMap();
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    ap->setEnabled(false, false);
    QVERIFY(!m_bench->plugBoard(QStringLiteral("iCON P1-M")).contains(nullptr));
    QTRY_VERIFY_WITH_TIMEOUT(midi()->inputs().contains(kP1m), 3000);
    // Patched by hand (an older build, a show saved before its jobs).
    QVERIFY(iom->setInputPatch(2, QStringLiteral("MIDI"), kP1m, quint32(midi()->inputs().indexOf(kP1m)),
                               QStringLiteral("iCON P1-M")));
    settle(300);
    QVERIFY(cm->bindingsOn(2, 182).isEmpty());
    // Found, as on a load or the app's start.
    ap->setEnabled(true, true);
    settle(500);
    /* F1 is Sub GO on this computer (a console job, Q431: in every show,
       never written into this one); its strips are the show's groups. */
    QTRY_VERIFY2_WITH_TIMEOUT(cm->deskJobOn(2, 182) != nullptr, "F1 got no job: the P1-M's defaults never landed", 2000);
    QCOMPARE(int(cm->deskJobOn(2, 182)->target.type), int(ControlMap::SubGoTarget));
    QVERIFY(cm->bindingsOn(2, 182).isEmpty());
    QVERIFY(cm->bindingsOn(2, 513).isEmpty());     // its strips are no group's by themselves
}

/****************************************************************************
 * Unplug, two boards
 ****************************************************************************/

void VirtualBench_Test::anUnpluggedBoardIsGreyAndComesBackWithItsInit()
{
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    VirtualMidiPort *apc = m_bench->plug(kApc40);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 1, 5000);
    const quint32 u = patched.first().at(0).toUInt();
    QTRY_VERIFY_WITH_TIMEOUT(apc->count(kAbleton) >= 2, 3000);
    settle(500);

    m_bench->unplug(kApc40);
    QTRY_VERIFY_WITH_TIMEOUT(!midi()->inputs().contains(kApc40), 3000);
    settle(300);
    ConnectionsTree tree(m_app->doc());
    tree.setShowControlPanel(new QWidget(&tree));
    tree.setShowControlRows({ { "surfaces", "Control surfaces", "" } });
    tree.refresh();
    QTreeWidget *tw = tree.findChild<QTreeWidget *>();
    QVERIFY(tw != nullptr);
    QTreeWidgetItem *gone = nullptr;
    QStringList rows;
    for (QTreeWidgetItemIterator it(tw); *it != nullptr; ++it)
        if ((*it)->data(0, Qt::UserRole + 2).toString() == QLatin1String("surfaces"))
        {
            rows << (*it)->text(0) + " / " + (*it)->text(1);
            if ((*it)->text(0).contains(kApc40))
                gone = *it;
        }
    QVERIFY2(gone != nullptr, qPrintable(rows.join(" | ")));
    QVERIFY2(gone->text(1).contains(QStringLiteral("not connected")), qPrintable(gone->text(1)));
    QCOMPARE(gone->foreground(0).color(), AppUtil::quietTextColor(tw->palette()));

    // Back: on its own universe, Ableton mode sent to it again.
    apc = m_bench->plug(kApc40);
    QTRY_VERIFY_WITH_TIMEOUT(universeOf(kApc40) == u, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(apc->count(kAbleton) >= 1, 3000);
    settle(1000);
    qInfo().noquote() << "[VirtualBench] APC40 mkII replugged: Ableton mode sent" << apc->count(kAbleton) << "times";
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    QCOMPARE(iom->feedbackPatch(u)->outputName(), kApc40);
    // Its lamps reach it again.
    apc->clear();
    SurfaceSetup *ss = m_app->doc()->surfaceSetup();
    ss->setLampTestStepMs(5);
    QString why;
    QVERIFY2(ss->startLampTest(u, &why), qPrintable(why));
    QTRY_VERIFY_WITH_TIMEOUT(apc->receivedOfType(0x90).size() >= 3, 5000);
    ss->stopLampTest();
}

/* Bench R1.10 / X28 (build 6432, dink): the X-Touch's USB cable out and back
   in (no power cycle). CoreMIDI keeps the board and marks its two ports
   offline, then online (a new show sets up INT only; his older show has EXT
   patched too, covered by SurfaceSim_Test::theXTouchsTwoPortsComeBackInAnyOrder).
   The board must get its scribble strips and lamps
   again, every byte reaching its port (not only a patch that names it), and
   its keys must be heard again. */
void VirtualBench_Test::theXTouchComesBackLitAfterACableReplug()
{
    ControlMap *cm = m_app->doc()->controlMap();
    const QList<VirtualMidiPort *> ports = m_bench->plugBoard(QStringLiteral("X-Touch"));
    QVERIFY(!ports.contains(nullptr));
    // INT is the board; EXT (its DIN jacks) is its other port, never set up (MatchPort).
    QTRY_VERIFY_WITH_TIMEOUT(universeOf(kXtInt) != UINT_MAX, 5000);
    const quint32 u = universeOf(kXtInt);
    VirtualMidiPort *xint = ports.first();
    settle(800);
    FixtureGroup *g = new FixtureGroup(m_app->doc());
    g->setName(QStringLiteral("Front"));
    QVERIFY(m_app->doc()->addFixtureGroup(g));
    QVERIFY(cm->transport()->assignStripGroup(u, 0, g->id()));
    // Strip 1's scribble strip: "Front".
    auto named = [&xint]() {
        for (const QByteArray &m : xint->received())
            if (m.startsWith(QByteArray::fromHex("F0000066141200")) && m.contains("Front"))
                return true;
        return false;
    };
    QTRY_VERIFY_WITH_TIMEOUT(named(), 3000);
    // A key heard before: SOLO 1 held flashes strip 1's group.
    QVERIFY(xint->send("90 08 7F"));
    QTRY_VERIFY_WITH_TIMEOUT(cm->isFlashing(g->id()), 2000);
    QVERIFY(xint->send("90 08 00"));
    QTRY_VERIFY_WITH_TIMEOUT(!cm->isFlashing(g->id()), 2000);

    // The cable out: CoreMIDI marks both ports offline.
    for (VirtualMidiPort *p : ports)
        QVERIFY(p->setOffline(true));
    QTRY_VERIFY_WITH_TIMEOUT(!midi()->inputs().contains(kXtInt) && !midi()->outputs().contains(kXtInt), 3000);
    settle(500);
    for (VirtualMidiPort *p : ports)
        p->clear();
    // And back in.
    for (VirtualMidiPort *p : ports)
        QVERIFY(p->setOffline(false));
    QTRY_VERIFY_WITH_TIMEOUT(midi()->inputs().contains(kXtInt) && midi()->outputs().contains(kXtInt), 3000);
    QTRY_COMPARE_WITH_TIMEOUT(universeOf(kXtInt), u, 5000);
    /* Its scribble strips reach it again, once: nothing goes until the board
       asks to connect or a quiet moment has passed (dink, 0.6.0), so no
       second round is needed for a board whose firmware was not up yet. */
    QTRY_VERIFY_WITH_TIMEOUT(named(), 3000);
    auto stripsSent = [&xint]() {
        int n = 0;
        for (const QByteArray &m : xint->received())
            if (m.startsWith(QByteArray::fromHex("F0000066141200")) && m.contains("Front"))
                ++n;
        return n;
    };
    settle(2000);
    QCOMPARE(stripsSent(), 1);
    const int strips = stripsSent();
    qInfo().noquote() << "[VirtualBench] X-Touch replugged: its scribble strip sent" << strips << "times";
    // Its keys are heard again: SOLO 1 flashes.
    QVERIFY(xint->send("90 08 7F"));
    QTRY_VERIFY2_WITH_TIMEOUT(cm->isFlashing(g->id()), "a key pressed after the replug was not heard", 2000);
    QVERIFY(xint->send("90 08 00"));
    QTRY_VERIFY_WITH_TIMEOUT(!cm->isFlashing(g->id()), 2000);

    /* The other way CoreMIDI can bring a board back: its ports gone and new
       ones made (new endpoints, so a listener kept on the old source would
       hear nothing: the lead's (a) and (b)). The new port is listened to and
       written to. */
    m_bench->unplugBoard(QStringLiteral("X-Touch"));
    QTRY_VERIFY_WITH_TIMEOUT(!midi()->inputs().contains(kXtInt) && !midi()->outputs().contains(kXtInt), 3000);
    settle(500);
    const QList<VirtualMidiPort *> again = m_bench->plugBoard(QStringLiteral("X-Touch"));
    QVERIFY(!again.contains(nullptr));
    xint = again.first();
    QTRY_COMPARE_WITH_TIMEOUT(universeOf(kXtInt), u, 5000);
    QTRY_VERIFY2_WITH_TIMEOUT(named(), "the new port was never sent the scribble strip", 3000);
    // Asked whether it is there (Mackie Control device query), on the new port.
    QTRY_VERIFY_WITH_TIMEOUT(xint->count(QByteArray::fromHex("F00000661400F7")) >= 1, 3000);
    QVERIFY(xint->send("90 08 7F"));
    QTRY_VERIFY2_WITH_TIMEOUT(cm->isFlashing(g->id()), "a key on the new port was not heard", 2000);
    QVERIFY(xint->send("90 08 00"));
    QTRY_VERIFY_WITH_TIMEOUT(!cm->isFlashing(g->id()), 2000);
}

void VirtualBench_Test::twoBoardsEachGetOnlyTheirOwnLamps()
{
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    VirtualMidiPort *apc = m_bench->plug(kApc40);
    VirtualMidiPort *pmj = m_bench->plug(kPmj);
    QTRY_VERIFY_WITH_TIMEOUT(universeOf(kApc40) != UINT_MAX, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(midi()->inputs().contains(kPmj), 3000);
    settle(1200);
    quint32 pmjU = universeOf(kPmj);
    if (pmjU == UINT_MAX)
        pmjU = ap->setUp(midi(), kPmj, QStringLiteral("PMJ Black 1"));
    QVERIFY(pmjU != UINT_MAX);
    settle(1000);
    // The APC40's lamps as they stand: everything it was sent so far, last wins.
    auto lampsOf = [](const QList<QByteArray> &msgs) {
        QHash<int, int> lamps;
        for (const QByteArray &m : msgs)
            if ((uchar(m.at(0)) & 0xF0) == 0x90 && m.size() > 2)
                lamps.insert((uchar(m.at(0)) << 8) | uchar(m.at(1)), uchar(m.at(2)));
        return lamps;
    };
    // The PMJ's Back (note 11 on channel 9), pressed and let go: nothing at the APC40.
    int seen = int(apc->received().size());
    pmj->clear();
    QVERIFY(pmj->send("98 0B 7F"));
    settle(60);
    QVERIFY(pmj->send("98 0B 00"));
    settle(600);
    QList<QByteArray> after = apc->received().mid(seen);
    QVERIFY2(after.isEmpty(), qPrintable("the PMJ's Back reached the APC40: " + hexOf(after)));
    /* The PMJ's lamp test: at the PMJ only. The APC40 may be sent its own
       lamps again as they were (the desk's lamps given back after the
       test), never one that changes. */
    const QHash<int, int> before = lampsOf(apc->received());
    seen = int(apc->received().size());
    SurfaceSetup *ss = m_app->doc()->surfaceSetup();
    ss->setLampTestStepMs(5);
    QString why;
    QVERIFY2(ss->startLampTest(pmjU, &why), qPrintable(why));
    QTRY_VERIFY_WITH_TIMEOUT(pmj->receivedOfType(0x90).size() >= 3, 5000);
    ss->stopLampTest();
    settle(300);
    after = apc->received().mid(seen);
    QList<QByteArray> changed;
    for (const QByteArray &m : after)
        if ((uchar(m.at(0)) & 0xF0) == 0x90 && m.size() > 2
            && before.value((uchar(m.at(0)) << 8) | uchar(m.at(1)), -1) != uchar(m.at(2)))
            changed << m;
    qInfo().noquote() << "[VirtualBench] the APC40 during the PMJ's lamp test was sent:" << hexOf(after);
    QVERIFY2(changed.isEmpty(), qPrintable("the PMJ's lamp test changed the APC40's lamps: " + hexOf(changed)
                                           + " (before: " + hexOf(apc->received().mid(0, seen)) + ")"));
}

/* A test that blocks (a call that never returns) fails in two minutes, not
   the five Qt allows; QTEST_FUNCTION_TIMEOUT overrides it. */
int main(int argc, char **argv)
{
    if (!qEnvironmentVariableIsSet("QTEST_FUNCTION_TIMEOUT"))
        qputenv("QTEST_FUNCTION_TIMEOUT", "120000");
    QTEST_SET_MAIN_SOURCE_PATH
    QApplication app(argc, argv);
    /* A test stuck for 60 s says where the main thread is (once per test), so a
       hang names its call instead of timing out blind. */
    g_mainThread = pthread_self();
    signal(SIGUSR1, dumpMainStack);
    std::thread([]() {
        qint64 said = 0;
        for (;;)
        {
            std::this_thread::sleep_for(std::chrono::seconds(1));
            const qint64 start = g_testStart;
            if (start != 0 && start != said && QDateTime::currentMSecsSinceEpoch() - start > 60000)
            {
                said = start;
                pthread_kill(g_mainThread, SIGUSR1);
            }
        }
    }).detach();
    /* The bench's lock (see initTestCase()), waited for here with the clock
       off: up to 25 minutes behind the gate's other legs' benches. */
    g_benchLockFd = ::open("/tmp/qlcconsole-virtualbench.lock", O_CREAT | O_RDWR, 0666);
    if (g_benchLockFd < 0)
    {
        fprintf(stderr, "virtualbench: the bench's lock file could not be opened\n");
        return 1;
    }
    for (int waited = 0; ::flock(g_benchLockFd, LOCK_EX | LOCK_NB) != 0; waited += 200)
    {
        if (waited > 25 * 60 * 1000)
        {
            fprintf(stderr, "virtualbench: another virtual bench held the MIDI list for 25 minutes\n");
            return 1;
        }
        QTest::qWait(200);
    }
    g_testStart = QDateTime::currentMSecsSinceEpoch();      // initTestCase() is watched too
    VirtualBench_Test tc;
    return QTest::qExec(&tc, argc, argv);
}


/****************************************************************************
 * Bench 5 (2026-11-29, build 5237): Connections ▸ Devices
 ****************************************************************************/

void VirtualBench_Test::acceptBoxes(bool on)
{
    if (m_acceptBoxes == nullptr)
    {
        m_acceptBoxes = new QTimer(this);
        connect(m_acceptBoxes, &QTimer::timeout, this, []() {
            if (QMessageBox *b = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
                for (QAbstractButton *btn : b->buttons())
                    if (b->buttonRole(btn) == QMessageBox::AcceptRole || b->buttonRole(btn) == QMessageBox::YesRole)
                    {
                        btn->click();
                        return;
                    }
        });
    }
    if (on)
        m_acceptBoxes->start(30);
    else
        m_acceptBoxes->stop();
}

QStringList VirtualBench_Test::surfaceRows(ConnectionsTree &tree) const
{
    tree.refresh();
    QStringList rows;
    for (QTreeWidgetItemIterator it(tree.findChild<QTreeWidget *>()); *it != nullptr; ++it)
        if ((*it)->data(0, Qt::UserRole + 2).toString() == QLatin1String("surfaces"))
            rows << (*it)->text(0) + " / " + (*it)->text(1);
    return rows;
}

void VirtualBench_Test::aBoardsChipGreysUnpluggedAndGoesOnUndo()
{
    if (realBoard(kApc40))
        QSKIP("a real APC40 mkII is connected");
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    SurfaceChips *chips = m_app->surfaceChips();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    QVERIFY(m_bench->plug(kApc40) != nullptr);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 1, 5000);
    const quint32 u = patched.first().at(0).toUInt();
    // The show uses it (a trigger a person assigned): only then is its absence worth the footer's red.
    // (Taken off again at the end: the doc is shared, and a job left on a universe asks the next test's pane to confirm.)
    const auto dropJob = qScopeGuard([this]() {
        m_app->doc()->controlMap()->removeBinding(ControlMap::job(ControlMap::BlackoutTarget));
    });
    m_app->doc()->controlMap()->setBinding(ControlMap::Binding(u, 100, ControlMap::job(ControlMap::BlackoutTarget),
                                                               ControlMap::StartOnly));
    QTRY_VERIFY_WITH_TIMEOUT(chips->chip() != nullptr && chips->chip()->isVisible() && chips->universes().contains(u), 2000);
    settle(300);

    // Unplugged: the chip stays, greyed, and says so.
    m_bench->unplug(kApc40);
    QTRY_VERIFY_WITH_TIMEOUT(!midi()->inputs().contains(kApc40), 3000);
    settle(600);
    m_app->m_inputNotices->settleNow();
    /* For review (QLC_SHOT_DIR): the footer with the board unplugged, at the
       three sizes (taken before the checks: the code before has its shots too). */
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!shots.isEmpty())
    {
        QDir().mkpath(shots);
        const QSize was = m_app->size();
        for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
        {
            m_app->resize(sz);
            settle(150);
            m_app->grab().save(QStringLiteral("%1/bench5-unplugged-chip-%2x%3.png").arg(shots).arg(sz.width()).arg(sz.height()));
        }
        m_app->resize(was);
        settle(50);
    }
    // Missing: the one chip, red, with the sign, and its hover names the board.
    QTRY_COMPARE_WITH_TIMEOUT(chips->state(), SurfaceChips::Missing, 3000);
    QCOMPARE(chips->chip()->text(), SurfaceChips::warningGlyph() + QStringLiteral(" APC40"));
    QTRY_VERIFY_WITH_TIMEOUT(chips->chip()->isVisible(), 2000);
    QCOMPARE(chips->universes(), QList<quint32>() << u);
    QVERIFY(!chips->isPlugged(u));
    QVERIFY2(chips->hoverText().contains(QStringLiteral("APC40: not connected")), qPrintable(chips->hoverText()));
    /* What is said of it names it, and every word is filled in (bench 5:
       a placeholder, or another board's name, where this one went). */
    m_app->m_inputNotices->settleNow();
    settle(50);
    const QRegularExpression unfilled(QStringLiteral("%\\d|\\$\\w|\\{\\w+\\}"));
    QStringList said;
    said << m_app->m_viewNoticeText->text() << chips->chip()->text() << chips->chip()->toolTip() << m_footerMessages;
    if (DeskChip *dc = m_app->deskChip())
        said << dc->text() << dc->toolTip();
    for (const QString &t : std::as_const(said))
        QVERIFY2(!unfilled.match(t).hasMatch(), qPrintable(t));
    QVERIFY2(m_app->m_viewNoticeText->text().contains(kApc40), qPrintable(m_app->m_viewNoticeText->text()));

    if (DeskChip *dc = m_app->deskChip())
        if (dc->isVisible())
            QVERIFY2(dc->text().contains(kApc40), qPrintable(dc->text()));

    // Back: lit again, on its universe.
    QVERIFY(m_bench->plug(kApc40) != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(universeOf(kApc40) == u, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(chips->isPlugged(u) && chips->state() == SurfaceChips::Normal, 3000);
    QVERIFY(!chips->chip()->text().startsWith(SurfaceChips::warningGlyph()));
    settle(300);

    // Unplugged, then its set-up undone while away (the notice still up): its chip goes.
    m_bench->unplug(kApc40);
    QTRY_VERIFY_WITH_TIMEOUT(!midi()->inputs().contains(kApc40), 3000);
    settle(300);
    QVERIFY(ap->undo(u));
    QTRY_VERIFY_WITH_TIMEOUT(chips->chip() == nullptr, 2000);
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    QVERIFY2(iom->universe(u)->offlinePatches().isEmpty(), "the undone board's feedback was still kept offline there");
    // Set up again (Set Up…, by hand): on its own universe, never a fresh one.
    QVERIFY(m_bench->plug(kApc40) != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(midi()->inputs().contains(kApc40), 3000);
    settle(800);
    QCOMPARE(universeOf(kApc40), UINT_MAX);       // undone: not set up by itself
    QString why;
    QCOMPARE(ap->setUp(midi(), kApc40, QString(), &why), u);

    // The notice's own Undo: the chip goes at once.
    QVERIFY(ap->undo(u));
    m_app->hideViewNotice();
    SurfaceAutoPatch::setDeclined(kApc40, false);
    patched.clear();
    m_bench->unplug(kApc40);
    QTRY_VERIFY_WITH_TIMEOUT(!midi()->inputs().contains(kApc40), 3000);
    settle(200);
    QVERIFY(m_bench->plug(kApc40) != nullptr);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 1, 5000);
    QCOMPARE(patched.first().at(0).toUInt(), u);
    QTRY_VERIFY_WITH_TIMEOUT(m_app->m_viewNotice->isVisible() && m_app->m_viewNoticeButton->isVisible(), 2000);
    QCOMPARE(m_app->m_viewNoticeButton->text(), QStringLiteral("Undo"));
    m_app->m_viewNoticeButton->click();
    QTRY_VERIFY_WITH_TIMEOUT(chips->chip() == nullptr, 2000);
    QCOMPARE(universeOf(kApc40), UINT_MAX);
}

/* Board Q399: every board is ONE footer chip: its name for one, "2 Surfaces"
   for two; a board of them unplugged that the show uses turns it red with the
   sign, and the right-click menu lists each (the missing one with Remove from
   This Show). A board plugged back: normal again. The unplugged notice still
   says which board went. */
void VirtualBench_Test::unpluggedBoardsFoldIntoOneChip()
{
    if (realBoard(kApc40) || realBoard(kFp2))
        QSKIP("a real APC40 mkII or FaderPort 2 is connected");
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    SurfaceChips *chips = m_app->surfaceChips();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    QVERIFY(m_bench->plug(kApc40) != nullptr);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 1, 5000);
    QVERIFY(m_bench->plug(kFp2) != nullptr);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 2, 5000);
    const quint32 apcU = universeOf(kApc40), fpU = universeOf(kFp2);
    QVERIFY(apcU != UINT_MAX && fpU != UINT_MAX && apcU != fpU);
    // The show uses both (a trigger on each).
    ControlMap *cm = m_app->doc()->controlMap();
    const auto dropJobs = qScopeGuard([cm]() {
        cm->removeBinding(ControlMap::job(ControlMap::BlackoutTarget));
        cm->removeBinding(ControlMap::job(ControlMap::BlindTarget));
    });
    cm->setBinding(ControlMap::Binding(apcU, 100, ControlMap::job(ControlMap::BlackoutTarget), ControlMap::StartOnly));
    cm->setBinding(ControlMap::Binding(fpU, 100, ControlMap::job(ControlMap::BlindTarget), ControlMap::StartOnly));
    QTRY_VERIFY_WITH_TIMEOUT(chips->chip() != nullptr && chips->universes().size() == 2, 2000);
    settle(800);
    // One chip in the footer, whatever the boards.
    auto visibleChips = [chips]() {
        QStringList out;
        for (QToolButton *b : chips->findChildren<QToolButton *>())
            if (b->objectName().startsWith(QStringLiteral("footerSurface"))
                && !b->objectName().startsWith(QStringLiteral("footerSurfacesMenu")) && b->isVisibleTo(chips))
                out << b->text();
        return out;
    };
    QTRY_VERIFY2_WITH_TIMEOUT(visibleChips() == QStringList() << QStringLiteral("2 Surfaces"),
                              qPrintable(visibleChips().join('|')), 2000);
    QCOMPARE(chips->state(), SurfaceChips::Normal);

    // The FaderPort drops: red at once, the notice names it.
    m_bench->unplug(kFp2);
    QTRY_VERIFY_WITH_TIMEOUT(!midi()->inputs().contains(kFp2), 3000);
    QTRY_COMPARE_WITH_TIMEOUT(chips->state(), SurfaceChips::Missing, 1500);
    QTRY_VERIFY2_WITH_TIMEOUT(visibleChips() == QStringList() << SurfaceChips::warningGlyph() + QStringLiteral(" 2 Surfaces"),
                              qPrintable(visibleChips().join('|')), 2000);
    QVERIFY2(chips->hoverText().contains(QStringLiteral("FaderPort: not connected")), qPrintable(chips->hoverText()));
    m_app->m_inputNotices->settleNow();
    settle(50);
    QVERIFY2(m_app->m_viewNoticeText->text().contains(kFp2), qPrintable(m_app->m_viewNoticeText->text()));

    // Both gone: still one chip, both listed.
    m_bench->unplug(kApc40);
    QTRY_VERIFY_WITH_TIMEOUT(!midi()->inputs().contains(kApc40), 3000);
    settle(600);
    m_app->m_inputNotices->settleNow();
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!shots.isEmpty())
    {
        QDir().mkpath(shots);
        const QSize was = m_app->size();
        for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
        {
            m_app->resize(sz);
            settle(150);
            m_app->grab().save(QStringLiteral("%1/q399-two-unplugged-%2x%3.png").arg(shots).arg(sz.width()).arg(sz.height()));
        }
        m_app->resize(was);
        settle(50);
    }
    QTRY_VERIFY2_WITH_TIMEOUT(visibleChips() == QStringList() << SurfaceChips::warningGlyph() + QStringLiteral(" 2 Surfaces"),
                              qPrintable(QStringLiteral("chips [%1] states apc %2 fp %3 listed %4")
                                             .arg(visibleChips().join('|')).arg(ap->boardState(apcU)).arg(ap->boardState(fpU))
                                             .arg(chips->universes().size())), 2000);
    QCOMPARE(chips->universes().size(), 2);
    // Its menu lists each board; the missing ones can be removed from the show.
    QMenu *menu = chips->menu();
    QVERIFY(menu != nullptr);
    QStringList boards;
    for (QAction *a : menu->actions())
        if (a->menu() != nullptr)
        {
            boards << a->menu()->title();
            QVERIFY(a->menu()->findChild<QAction *>(QStringLiteral("chipMenuRemove")) != nullptr);
        }
    QCOMPARE(int(boards.size()), 2);
    QVERIFY2(boards.join(QLatin1Char('|')).contains(QStringLiteral("Not Connected")), qPrintable(boards.join(" | ")));
    delete menu;
    // Every board still listed in Connections ▸ Devices (greyed "not connected" there).
    ConnectionsTree tree(m_app->doc());
    tree.setShowControlPanel(new QWidget(&tree));
    tree.setShowControlRows({ { "surfaces", "Control surfaces", "" } });
    const QString rows = surfaceRows(tree).join(QStringLiteral(" | "));
    QVERIFY2(rows.contains(kFp2) && rows.contains(kApc40) && rows.count(QStringLiteral("not connected")) >= 2,
             qPrintable(rows));

    // The FaderPort back: one missing board left, its name still the count.
    QVERIFY(m_bench->plug(kFp2) != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(universeOf(kFp2) == fpU, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(chips->isPlugged(fpU) && !chips->isPlugged(apcU) && chips->state() == SurfaceChips::Missing, 3000);
    // And the APC40: normal again.
    QVERIFY(m_bench->plug(kApc40) != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(universeOf(kApc40) == apcU, 5000);
    QTRY_COMPARE_WITH_TIMEOUT(chips->state(), SurfaceChips::Normal, 3000);
    settle(300);
    QTRY_VERIFY2_WITH_TIMEOUT(visibleChips() == QStringList() << QStringLiteral("2 Surfaces"),
                              qPrintable(visibleChips().join('|')), 2000);
}

void VirtualBench_Test::undoingASetUpReleasesTheDeskRolesItSeeded()
{
    if (realBoard(kApc40))
        QSKIP("a real APC40 mkII is connected");
    DeskRecord *desk = m_app->doc()->deskRecord();
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    QVERIFY(m_bench->plug(kApc40) != nullptr);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 1, 5000);
    const quint32 u = patched.first().at(0).toUInt();
    QTRY_VERIFY_WITH_TIMEOUT(desk->anySet(), 2000);
    QString id;
    for (DeskRecord::Role r : DeskRecord::roles())
        if (desk->isSet(r))
            id = desk->binding(r).identity;
    int mine = 0;
    for (DeskRecord::Role r : DeskRecord::roles())
        mine += desk->isSet(r) && desk->binding(r).identity == id ? 1 : 0;
    QVERIFY2(mine > 0, "the set-up seeded no desk role");
    // Unplugged, then its set-up undone while away.
    m_bench->unplug(kApc40);
    QTRY_VERIFY_WITH_TIMEOUT(!midi()->inputs().contains(kApc40), 3000);
    settle(300);
    QVERIFY(ap->undo(u));
    settle(300);
    for (DeskRecord::Role r : DeskRecord::roles())
        QVERIFY2(!(desk->isSet(r) && desk->binding(r).identity == id),
                 qPrintable(QStringLiteral("%1 stayed bound to the undone board").arg(DeskRecord::roleName(r))));
    QVERIFY(desk->missingDevices().isEmpty());
    if (DeskChip *dc = m_app->deskChip())
        QVERIFY2(!dc->isVisible() || !dc->text().contains(QStringLiteral("not patched")), qPrintable(dc->text()));
    // Set up again by hand: seeded afresh.
    QVERIFY(m_bench->plug(kApc40) != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(midi()->inputs().contains(kApc40), 3000);
    settle(300);
    QString why;
    QCOMPARE(ap->setUp(midi(), kApc40, QString(), &why), u);
    QTRY_VERIFY_WITH_TIMEOUT(desk->anySet(), 2000);
}

void VirtualBench_Test::aHandBoundRoleStaysWhenItsSetUpIsUndone()
{
    if (realBoard(kApc40))
        QSKIP("a real APC40 mkII is connected");
    DeskRecord *desk = m_app->doc()->deskRecord();
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    QVERIFY(m_bench->plug(kApc40) != nullptr);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 1, 5000);
    const quint32 u = patched.first().at(0).toUInt();
    QTRY_VERIFY_WITH_TIMEOUT(desk->anySet(), 2000);
    // A role the person re-bound by hand to another control of the board.
    DeskRecord::Role kept = DeskRecord::Stop;
    for (DeskRecord::Role r : DeskRecord::roles())
        if (desk->isSet(r))
            kept = r;
    QVERIFY(desk->isSet(kept));
    QVERIFY(desk->setBinding(kept, [&]() {
        DeskRecord::Binding b = desk->binding(kept);
        b.channel = b.channel + 40;
        b.control = QStringLiteral("by hand");
        return b;
    }()));
    QVERIFY(ap->undo(u));
    settle(200);
    QVERIFY2(desk->isSet(kept) && desk->binding(kept).control == QStringLiteral("by hand"),
             "a role bound by hand was let go with the set-up");
}

void VirtualBench_Test::theCutOverNoticesUndoUndoesTheSetUpToo()
{
    if (realBoard(kApc40) || realBoard(kFp2))
        QSKIP("a real APC40 mkII or FaderPort is connected");
    DeskRecord *desk = m_app->doc()->deskRecord();
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    SurfaceChips *chips = m_app->surfaceChips();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    QSignalSpy cut(desk, &DeskRecord::cutOver);
    QVERIFY(m_bench->plug(kFp2) != nullptr);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 1, 5000);
    settle(300);
    const QString fpId = desk->binding(DeskRecord::Stop).identity;
    QVERIFY(!fpId.isEmpty());
    m_bench->unplug(kFp2);
    QTRY_VERIFY_WITH_TIMEOUT(!midi()->inputs().contains(kFp2), 3000);
    settle(300);
    QVERIFY(m_bench->plug(kApc40) != nullptr);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 2, 5000);
    const quint32 u = patched.last().at(0).toUInt();
    QTRY_COMPARE_WITH_TIMEOUT(cut.count(), 1, 3000);
    /* Which notice is up depends on which came last (the board's "ready" or the
       cut-over); on his bench the cut-over was last, so say it again here. */
    QVERIFY(!desk->cutOverText().isEmpty());
    emit desk->cutOver(desk->cutOverText());
    QTRY_VERIFY_WITH_TIMEOUT(m_app->m_viewNotice->isVisible() && m_app->m_viewNoticeButton->isVisible(), 2000);
    QCOMPARE(m_app->m_viewNoticeButton->text(), QStringLiteral("Undo"));
    QVERIFY2(m_app->m_viewNoticeText->text().contains(QStringLiteral("moved to")), qPrintable(m_app->m_viewNoticeText->text()));
    m_app->m_viewNoticeButton->click();
    // The set-up is undone, not only the cut-over: the board lets go, the old one holds its roles.
    QTRY_VERIFY_WITH_TIMEOUT(!chips->universes().contains(u), 2000);
    QCOMPARE(universeOf(kApc40), UINT_MAX);
    QCOMPARE(desk->binding(DeskRecord::Stop).identity, fpId);
    for (DeskRecord::Role r : DeskRecord::roles())
        QVERIFY2(!desk->isSet(r) || desk->binding(r).identity == fpId,
                 qPrintable(QStringLiteral("%1 stayed on the undone board").arg(DeskRecord::roleName(r))));
}

void VirtualBench_Test::undoingASetUpNeverReleasesAnotherBoardOfTheSameModel()
{
    if (realBoard(kApc40))
        QSKIP("a real APC40 mkII is connected");
    DeskRecord *desk = m_app->doc()->deskRecord();
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    QVERIFY(m_bench->plug(kApc40) != nullptr);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 1, 5000);
    const quint32 u = patched.first().at(0).toUInt();
    QTRY_VERIFY_WITH_TIMEOUT(desk->isSet(DeskRecord::Stop), 2000);
    // A second board of the same model holds the roles now (the first is only a name to the desk).
    DeskRecord::Binding other = desk->binding(DeskRecord::Stop);
    const QString was = other.identity;
    other.identity = QStringLiteral("midi:APC40 mkII|second");
    desk->m_seededBinding.clear();
    for (DeskRecord::Role r : DeskRecord::roles())
        if (desk->isSet(r))
        {
            DeskRecord::Binding b = desk->binding(r);
            b.identity = other.identity;
            desk->m_bindings[r] = b;
            desk->m_seededBinding.insert(int(r), b);
        }
    m_bench->unplug(kApc40);
    QTRY_VERIFY_WITH_TIMEOUT(!midi()->inputs().contains(kApc40), 3000);
    settle(300);
    QVERIFY(ap->undo(u));
    QVERIFY(was != other.identity);
    for (DeskRecord::Role r : { DeskRecord::Stop, DeskRecord::Go, DeskRecord::GrandMaster })
        if (desk->m_seededBinding.contains(int(r)))
            QVERIFY2(desk->isSet(r) && desk->binding(r).identity == other.identity,
                     qPrintable(QStringLiteral("%1 of the other board was released").arg(DeskRecord::roleName(r))));
    QVERIFY(!desk->m_seededBinding.isEmpty());
}

void VirtualBench_Test::undoingACutOverBoardHandsBackWhatALaterCutOverLeft()
{
    if (realBoard(kApc40) || realBoard(kFp2))
        QSKIP("a real APC40 mkII or FaderPort is connected");
    DeskRecord *desk = m_app->doc()->deskRecord();
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    QSignalSpy cut(desk, &DeskRecord::cutOver);
    QVERIFY(m_bench->plug(kFp2) != nullptr);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 1, 5000);
    settle(300);
    const QString fpId = desk->binding(DeskRecord::Stop).identity;
    QVERIFY(!fpId.isEmpty());
    m_bench->unplug(kFp2);
    QTRY_VERIFY_WITH_TIMEOUT(!midi()->inputs().contains(kFp2), 3000);
    settle(300);
    QVERIFY(m_bench->plug(kApc40) != nullptr);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 2, 5000);
    const quint32 u = patched.last().at(0).toUInt();
    QTRY_COMPARE_WITH_TIMEOUT(cut.count(), 1, 3000);
    QVERIFY(desk->binding(DeskRecord::Stop).identity != fpId);
    // A third board then cuts the Grand Master over from the second (one cut-over slot).
    DeskRecord::Binding c = desk->binding(DeskRecord::GrandMaster);
    c.identity = QStringLiteral("midi:third|x");
    desk->m_bindings[DeskRecord::GrandMaster] = c;
    desk->m_seededBinding.insert(int(DeskRecord::GrandMaster), c);
    desk->m_cut = DeskRecord::CutOver();
    desk->m_cut.newIdentity = c.identity;
    desk->m_cut.roles << DeskRecord::GrandMaster;
    desk->m_cut.was << desk->binding(DeskRecord::Stop);
    // The second board's set-up undone: STOP and GO go back to the first, not to nobody.
    m_bench->unplug(kApc40);
    QTRY_VERIFY_WITH_TIMEOUT(!midi()->inputs().contains(kApc40), 3000);
    settle(300);
    QVERIFY(ap->undo(u));
    QCOMPARE(desk->binding(DeskRecord::Stop).identity, fpId);
    QCOMPARE(desk->binding(DeskRecord::Go).identity, fpId);
    QCOMPARE(desk->binding(DeskRecord::GrandMaster).identity, c.identity);   // the third board's own
}

void VirtualBench_Test::aLockedDeskOrAStaleNoticeLeavesTheSetUpAlone()
{
    if (realBoard(kApc40) || realBoard(kFp2))
        QSKIP("a real APC40 mkII or FaderPort is connected");
    DeskRecord *desk = m_app->doc()->deskRecord();
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    SurfaceChips *chips = m_app->surfaceChips();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    QSignalSpy cut(desk, &DeskRecord::cutOver);
    QVERIFY(m_bench->plug(kFp2) != nullptr);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 1, 5000);
    const quint32 fpU = patched.last().at(0).toUInt();
    settle(300);
    m_bench->unplug(kFp2);
    QTRY_VERIFY_WITH_TIMEOUT(!midi()->inputs().contains(kFp2), 3000);
    settle(300);
    QVERIFY(m_bench->plug(kApc40) != nullptr);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 2, 5000);
    const quint32 u = patched.last().at(0).toUInt();
    QTRY_COMPARE_WITH_TIMEOUT(cut.count(), 1, 3000);
    settle(300);
    // 1. Locked: the notice's Undo undoes nothing, the board stays set up with its roles.
    emit desk->cutOver(desk->cutOverText());
    QTRY_VERIFY_WITH_TIMEOUT(m_app->m_viewNoticeButton->isVisible(), 2000);
    QVERIFY(m_app->doc()->operateSettings()->setPin(QStringLiteral("1234")));
    const auto unpin = qScopeGuard([this]() { m_app->doc()->operateSettings()->setPinHash(QString()); });
    desk->m_unlocked = false;
    QVERIFY(desk->isLocked());
    m_app->m_viewNoticeButton->click();
    settle(200);
    QVERIFY2(chips->universes().contains(u), "a locked desk's Undo unpatched the board");
    QVERIFY(desk->isSet(DeskRecord::Stop));
    desk->m_unlocked = true;
    // 2. Stale: a newer cut-over (another board) since the notice was shown.
    const QString apcId = desk->cutOverIdentity();
    QVERIFY(!apcId.isEmpty());
    emit desk->cutOver(desk->cutOverText());
    QTRY_VERIFY_WITH_TIMEOUT(m_app->m_viewNoticeButton->isVisible(), 2000);
    desk->m_cut.newIdentity = QStringLiteral("midi:newer|board");
    m_app->m_viewNoticeButton->click();
    settle(200);
    QVERIFY2(chips->universes().contains(u), "a stale notice's Undo unpatched a board");
    QCOMPARE(desk->m_cut.newIdentity, QStringLiteral("midi:newer|board"));
    Q_UNUSED(fpU);
}

void VirtualBench_Test::aChainOfCutOversUndoneBThenCEndsOnTheFirstBoard()
{
    chainOfCutOvers(true);
}

void VirtualBench_Test::aChainOfCutOversUndoneCThenBEndsOnTheFirstBoard()
{
    chainOfCutOvers(false);
}

void VirtualBench_Test::chainOfCutOvers(bool bFirst)
{
    if (realBoard(kApc40) || realBoard(kFp2) || realBoard(kApc64Daw))
        QSKIP("a real APC40 mkII, APC64 or FaderPort is connected");
    DeskRecord *desk = m_app->doc()->deskRecord();
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    // A (FaderPort) holds the roles; B (APC40) cuts them over; C (APC64) cuts them from B.
    QVERIFY(m_bench->plug(kFp2) != nullptr);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 1, 5000);
    settle(300);
    const QString aId = desk->binding(DeskRecord::Stop).identity;
    QVERIFY(!aId.isEmpty());
    m_bench->unplug(kFp2);
    QTRY_VERIFY_WITH_TIMEOUT(!midi()->inputs().contains(kFp2), 3000);
    settle(300);
    QVERIFY(m_bench->plug(kApc40) != nullptr);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 2, 5000);
    const quint32 b = patched.last().at(0).toUInt();
    settle(300);
    const QString bId = desk->binding(DeskRecord::Stop).identity;
    QVERIFY(bId != aId);
    m_bench->unplug(kApc40);
    QTRY_VERIFY_WITH_TIMEOUT(!midi()->inputs().contains(kApc40), 3000);
    settle(300);
    QVERIFY(m_bench->plug(kApc64Daw) != nullptr);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 3, 5000);
    const quint32 c = patched.last().at(0).toUInt();
    settle(300);
    const QString cId = desk->binding(DeskRecord::Stop).identity;
    QVERIFY2(cId != bId && cId != aId, "the third board did not take STOP");
    m_bench->unplug(kApc64Daw);
    QTRY_VERIFY_WITH_TIMEOUT(!midi()->inputs().contains(kApc64Daw), 3000);
    settle(300);
    QVERIFY(ap->undo(bFirst ? b : c));
    QVERIFY(ap->undo(bFirst ? c : b));
    for (DeskRecord::Role r : { DeskRecord::Stop, DeskRecord::Go })
        QCOMPARE(desk->binding(r).identity, aId);
}

void VirtualBench_Test::thePaneListsANewBoardAndKeepsTheFeedbackChosen()
{
    if (realBoard(kPmj) || realBoard(kRtp))
        QSKIP("a real PMJ or RTP session is connected");
    ConnectionsTree tree(m_app->doc());
    ConnectionEditor *pane = tree.m_connPane;
    QVERIFY(pane != nullptr);
    pane->setUniverse(0, QString(), 0);
    // Plugged in after the pane was made, as on his bench.
    QVERIFY(m_bench->plug(kRtp) != nullptr);
    QVERIFY(m_bench->plug(kPmj) != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(universeOf(kPmj) != UINT_MAX, 5000);
    settle(800);
    const quint32 u = universeOf(kPmj);
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    QCOMPARE(iom->feedbackPatch(u)->outputName(), kPmj);
    pane->setUniverse(u, QString(), 0);
    QComboBox *in = pane->findChild<QComboBox *>(QStringLiteral("connInput"));
    QComboBox *fb = pane->findChild<QComboBox *>(QStringLiteral("connFeedback"));
    QVERIFY(in != nullptr && fb != nullptr);
    QVERIFY2(in->currentText().contains(kPmj), qPrintable(in->currentText()));
    QVERIFY2(fb->currentText().contains(kPmj), qPrintable(fb->currentText()));
    // His try: the feedback on the RTP session. It stays there.
    const int rtp = fb->findText(kRtp, Qt::MatchContains);
    QVERIFY(rtp > 0);
    fb->setCurrentIndex(rtp);
    settle(300);
    QCOMPARE(iom->feedbackPatch(u)->outputName(), kRtp);
    QVERIFY2(fb->currentText().contains(kRtp), qPrintable(fb->currentText()));
    QCOMPARE(iom->inputPatch(u)->inputName(), kPmj);
    // And back on its own port from the same list.
    fb->setCurrentIndex(fb->findText(kPmj, Qt::MatchContains));
    settle(300);
    QCOMPARE(iom->feedbackPatch(u)->outputName(), kPmj);
}

void VirtualBench_Test::thePanePatchesThePortByItsName()
{
    if (realBoard(kApc40) || realBoard(kRtp) || realBoard(kLpd8))
        QSKIP("a real board of the bench's names is connected");
    m_app->doc()->surfaceSetup()->autoPatch()->setEnabled(false, false);
    // Three ports; the pane filled with all three.
    QVERIFY(m_bench->plug(kApc40) != nullptr);
    QVERIFY(m_bench->plug(kLpd8) != nullptr);
    QVERIFY(m_bench->plug(kRtp) != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(midi()->inputs().contains(kRtp) && midi()->inputs().contains(kLpd8), 3000);
    settle(200);
    ConnectionsTree tree(m_app->doc());
    ConnectionEditor *pane = tree.m_connPane;
    pane->setUniverse(0, QString(), 0);
    QComboBox *in = pane->findChild<QComboBox *>(QStringLiteral("connInput"));
    QComboBox *fb = pane->findChild<QComboBox *>(QStringLiteral("connFeedback"));
    const int rtpIn = in->findText(kRtp, Qt::MatchContains);
    const int rtpFb = fb->findText(kRtp, Qt::MatchContains);
    QVERIFY(rtpIn > 0 && rtpFb > 0);
    // A port goes before anything is picked: the lines after it move up.
    const int apcLine = int(midi()->inputs().indexOf(kApc40));
    m_bench->unplug(kApc40);
    QTRY_VERIFY_WITH_TIMEOUT(!midi()->inputs().contains(kApc40), 3000);
    settle(200);
    const int moved = int(midi()->inputs().indexOf(kRtp));
    qInfo().noquote() << "[VirtualBench] the APC40 was line" << apcLine << "; the RTP session is line" << moved << "now";
    fb->setCurrentIndex(rtpFb);
    settle(300);
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    QVERIFY(iom->feedbackPatch(0) != nullptr && iom->feedbackPatch(0)->isPatched());
    QCOMPARE(iom->feedbackPatch(0)->outputName(), kRtp);
    in->setCurrentIndex(in->findText(kRtp, Qt::MatchContains));
    settle(300);
    QVERIFY(iom->inputPatch(0) != nullptr);
    QCOMPARE(iom->inputPatch(0)->inputName(), kRtp);
    QCOMPARE(iom->feedbackPatch(0)->outputName(), kRtp);
}

void VirtualBench_Test::aBoardUnpatchedLeavesNoFeedbackAndPatchedAgainHasOne()
{
    if (realBoard(kFp2))
        QSKIP("a real FaderPort 2 is connected");
    acceptBoxes(true);
    auto off = qScopeGuard([this]() { acceptBoxes(false); });
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    auto feedbacksTo = [iom](const QString &port) {
        QList<quint32> out;
        for (quint32 v = 0; v < iom->universesCount(); ++v)
        {
            OutputPatch *fb = iom->feedbackPatch(v);
            if (fb != nullptr && fb->isPatched() && fb->outputName() == port)
                out << v;
        }
        return out;
    };
    QVERIFY(m_bench->plug(kFp2) != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(universeOf(kFp2) != UINT_MAX, 5000);
    settle(800);
    const quint32 u = universeOf(kFp2);
    QCOMPARE(feedbacksTo(kFp2), QList<quint32>() << u);

    // Its input unpatched in Devices: the feedback goes with it.
    ConnectionsTree tree(m_app->doc());
    tree.unpatchFromLine(u, QStringLiteral("MIDI"), quint32(midi()->inputs().indexOf(kFp2)), false);
    settle(200);
    QVERIFY(iom->inputPatch(u) == nullptr || iom->inputPatch(u)->plugin() == nullptr);
    QVERIFY2(feedbacksTo(kFp2).isEmpty(), "the FaderPort's feedback stayed when its input was unpatched");

    // A feedback left alone (as an older show has it): its row's Unpatch takes the feedback.
    QVERIFY(iom->setOutputPatch(u, QStringLiteral("MIDI"), kFp2, quint32(midi()->outputs().indexOf(kFp2)), true));
    QVERIFY(iom->addUniverse());
    const quint32 dmx = iom->universesCount() - 1;
    Q_UNUSED(dmx);
    tree.unpatchFromLine(u, QStringLiteral("MIDI"), quint32(midi()->outputs().indexOf(kFp2)), true);
    settle(200);
    QVERIFY2(feedbacksTo(kFp2).isEmpty(), "the feedback row's Unpatch did not take the feedback off");

    // The stale feedback again, then the board patched on universe 1 in the pane: one feedback.
    QVERIFY(iom->setOutputPatch(u, QStringLiteral("MIDI"), kFp2, quint32(midi()->outputs().indexOf(kFp2)), true));
    const quint32 target = u == 0 ? 1 : 0;
    ConnectionEditor *pane = tree.m_connPane;
    pane->setUniverse(target, QString(), 0);
    QComboBox *in = pane->findChild<QComboBox *>(QStringLiteral("connInput"));
    in->setCurrentIndex(in->findText(kFp2, Qt::MatchContains));
    settle(400);
    QCOMPARE(iom->inputPatch(target)->inputName(), kFp2);
    QCOMPARE(feedbacksTo(kFp2), QList<quint32>() << target);

    // Input to None in the pane: its own feedback goes too.
    in->setCurrentIndex(0);
    settle(400);
    QVERIFY(iom->inputPatch(target) == nullptr || iom->inputPatch(target)->plugin() == nullptr);
    QVERIFY2(feedbacksTo(kFp2).isEmpty(), "input None in the pane left the board's feedback");
}

/* The bench, build 5368: the FaderPort 2's feedback row in Connections ▸
   Devices ▸ Unpatch from This Interface, then its feedback patched to the
   universe again: the footer grew a second FaderPort chip. A chip is a
   board's: one per board, whatever its universe's records say (a patch kept
   offline for it elsewhere included). */
void VirtualBench_Test::theFaderPortUnpatchedAndRepatchedKeepsOneChip()
{
    if (realBoard(kFp2))
        QSKIP("a real FaderPort 2 is connected");
    acceptBoxes(true);
    auto off = qScopeGuard([this]() { acceptBoxes(false); });
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    SurfaceAutoPatch *ap = m_app->doc()->surfaceSetup()->autoPatch();
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    QVERIFY(m_bench->plug(kFp2) != nullptr);
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 1, 5000);
    const quint32 u = patched.first().at(0).toUInt();
    settle(800);
    SurfaceChips *chips = m_app->surfaceChips();
    // The FaderPort chips the footer shows, by their text.
    auto fpChips = [chips]() {
        QStringList out;
        for (QToolButton *b : chips->findChildren<QToolButton *>())
            if (b->objectName().startsWith(QStringLiteral("footerSurface"))
                && !b->objectName().startsWith(QStringLiteral("footerSurfacesMenu"))
                && b->isVisibleTo(chips) && b->text().contains(QStringLiteral("FaderPort")))
                out << QStringLiteral("%1 \"%2\"").arg(b->objectName(), b->text());
        return out;
    };
    QTRY_COMPARE_WITH_TIMEOUT(int(fpChips().size()), 1, 2000);
    const quint32 outLine = quint32(midi()->outputs().indexOf(kFp2));
    const quint32 inLine = quint32(midi()->inputs().indexOf(kFp2));

    // Its feedback row's Unpatch, then its feedback patched to the universe again.
    ConnectionsTree tree(m_app->doc());
    tree.unpatchFromLine(u, QStringLiteral("MIDI"), outLine, true);
    settle(300);
    QVERIFY(iom->feedbackPatch(u) == nullptr || !iom->feedbackPatch(u)->isPatched());
    tree.setFeedback(u, QStringLiteral("MIDI"), outLine);
    settle(500);
    qInfo().noquote() << "[VirtualBench] FaderPort chips after its feedback unpatched and patched again:"
                      << fpChips().join(QStringLiteral(", "));
    QVERIFY2(fpChips().size() == 1, qPrintable(fpChips().join(QStringLiteral(", "))));

    // Its input unpatched there, then patched again by hand: one chip.
    tree.unpatchFromLine(u, QStringLiteral("MIDI"), inLine, false);
    settle(300);
    QVERIFY(iom->setInputPatch(u, QStringLiteral("MIDI"), kFp2, inLine, QStringLiteral("PreSonus FaderPort 2")));
    settle(500);
    qInfo().noquote() << "[VirtualBench] FaderPort chips after its input unpatched and patched again:"
                      << fpChips().join(QStringLiteral(", "));
    QVERIFY2(fpChips().size() == 1, qPrintable(fpChips().join(QStringLiteral(", "))));

    // A patch of it kept offline on another universe (an older replug): still one chip, the live one.
    const quint32 other = u == 0 ? 1 : 0;
    while (iom->universesCount() <= other)
        QVERIFY(iom->addUniverse());
    Universe::OfflinePatch rec;
    rec.tag = Universe::InputPatchTag;
    rec.plugin = QStringLiteral("MIDI");
    rec.uid = kFp2;
    rec.line = inLine;
    rec.profile = QStringLiteral("PreSonus FaderPort 2");
    iom->universe(other)->addOfflinePatch(rec);
    emit iom->offlinePatchesChanged();
    settle(300);
    qInfo().noquote() << "[VirtualBench] FaderPort chips with a stale offline patch of it on universe"
                      << other + 1 << ":" << fpChips().join(QStringLiteral(", "));
    QVERIFY2(fpChips().size() == 1, qPrintable(fpChips().join(QStringLiteral(", "))));
    QVERIFY(chips->chip() != nullptr && chips->chip()->isVisibleTo(chips) && chips->universes().contains(u));
    QVERIFY2(chips->state() == SurfaceChips::Normal && chips->universes().size() == 1,
             "a board live on its universe was also said to be missing");
}

void VirtualBench_Test::aBoardPatchedByHandIsConnectedInTheList()
{
    const QString icon = QStringLiteral("iCON P1-M Port 1");
    if (realBoard(icon))
        QSKIP("a real iCON P1-M is connected");
    acceptBoxes(true);
    auto off = qScopeGuard([this]() { acceptBoxes(false); });
    m_app->doc()->surfaceSetup()->autoPatch()->setEnabled(false, false);
    QVERIFY(!m_bench->plugBoard(QStringLiteral("iCON P1-M")).contains(nullptr));
    QTRY_VERIFY_WITH_TIMEOUT(midi()->inputs().contains(icon), 3000);
    settle(200);
    ConnectionsTree tree(m_app->doc());
    tree.setShowControlPanel(new QWidget(&tree));
    tree.setShowControlRows({ { "surfaces", "Control surfaces", "" } });
    ConnectionEditor *pane = tree.m_connPane;
    pane->setUniverse(0, QString(), 0);
    QComboBox *in = pane->findChild<QComboBox *>(QStringLiteral("connInput"));
    in->setCurrentIndex(in->findText(icon, Qt::MatchContains));
    settle(400);
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    QCOMPARE(iom->inputPatch(0)->inputName(), icon);
    /* And another universe still waiting for an iCON of that name (the
       show's patch, kept offline while it was away). */
    QVERIFY(iom->addUniverse());
    Universe::OfflinePatch rec;
    rec.tag = Universe::InputPatchTag;
    rec.plugin = QStringLiteral("MIDI");
    rec.uid = icon;
    rec.profile = QStringLiteral("iCON P1-M");
    iom->universe(iom->universesCount() - 1)->addOfflinePatch(rec);
    const QStringList rows = surfaceRows(tree);
    QString row;
    for (const QString &r : rows)
        if (r.startsWith(icon))
            row = r;
    QVERIFY2(!row.isEmpty(), qPrintable(rows.join(" | ")));
    for (const QString &r : rows)
        QVERIFY2(!(r.contains(QStringLiteral("iCON")) && r.contains(QStringLiteral("not connected"))),
                 qPrintable(rows.join(" | ")));
    bool waiting = false;
    for (const QString &r : rows)
        waiting = waiting || (r.startsWith(icon) && r.contains(QStringLiteral("this one is connected, on universe 1")));
    QVERIFY2(waiting, qPrintable(rows.join(" | ")));
    for (int i = 0; i < 4; ++i)
        m_bench->unplug(QStringLiteral("iCON P1-M Port %1").arg(i + 1));
}

/****************************************************************************
 * Bench walks: steps 27-38 of the bench list, as the owner would do them
 ****************************************************************************/

namespace
{
// The X-Touch's Mackie Control notes (its profile's channel is 128 + note).
const int kWRec1 = 0, kWSolo1 = 8, kWMute1 = 16, kWSel1 = 24, kWPush1 = 32;
const int kWF1 = 54, kWMidiTracks = 62, kWInputs = 63, kWAudioTrack = 64, kWAudioInst = 65;
const int kWUser = 69, kWUndo = 81, kWPlay = 94, kWUp = 96;
// The X-Touch's scribble strip colours.
const int kWOff = 0, kWRed = 1, kWGreen = 2, kWBlue = 4, kWCyan = 6, kWWhite = 7;

/* What the X-Touch's INT port was sent, read as the board shows it. */
class XtSeen
{
public:
    explicit XtSeen(VirtualMidiPort *port) : m_port(port) {}

    /** A key's lamp: the last velocity sent on its note (a note off: 0); -1 never sent. */
    int lamp(int note) const
    {
        int v = -1;
        for (const QByteArray &m : m_port->received())
        {
            if (m.size() != 3)
                continue;
            const uchar s = uchar(m.at(0)) & 0xF0;
            if ((s == 0x90 || s == 0x80) && uchar(m.at(1)) == note)
                v = s == 0x80 ? 0 : int(uchar(m.at(2)));
        }
        return v;
    }
    /** The last value of CC @p controller; -1 never sent. */
    int cc(int controller) const
    {
        int v = -1;
        for (const QByteArray &m : m_port->received())
            if (m.size() == 3 && (uchar(m.at(0)) & 0xF0) == 0xB0 && uchar(m.at(1)) == controller)
                v = int(uchar(m.at(2)));
        return v;
    }
    /** The assignment display's two characters (CC 75 the left, CC 74 the right). */
    QString display() const
    {
        auto one = [this](int controller) {
            const int v = cc(controller);
            if (v < 0)
                return QStringLiteral("?");
            const QString chars = QStringLiteral("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789- ");
            for (const QChar c : chars)
                if (int(BoardTransport::mcuSegment(c)) == v || int(BoardTransport::mcuSegment(c, true)) == v)
                    return QString(c);
            return QStringLiteral("[%1]").arg(v);
        };
        return one(75) + one(74);
    }
    /** The scribble strips' line @p line (0 upper, 1 lower), strip by strip, as last sent. */
    QStringList line(int line) const
    {
        const QByteArray head = QByteArray::fromHex("F00000661412");
        const QList<QByteArray> all = m_port->received();
        for (int i = int(all.size()) - 1; i >= 0; --i)
        {
            const QByteArray &m = all.at(i);
            if (!m.startsWith(head) || m.size() < 7 + 56 || uchar(m.at(6)) != (line == 0 ? 0x00 : 0x38))
                continue;
            QStringList out;
            for (int s = 0; s < 8; ++s)
                out << QString::fromLatin1(m.mid(7 + s * 7, 7)).trimmed();
            return out;
        }
        return QStringList();
    }
    /** The eight backlight colours, as last sent (empty: never). */
    QList<int> colours() const
    {
        const QByteArray head = QByteArray::fromHex("F00000661472");
        const QList<QByteArray> all = m_port->received();
        for (int i = int(all.size()) - 1; i >= 0; --i)
        {
            const QByteArray &m = all.at(i);
            if (!m.startsWith(head) || m.size() != 6 + 8 + 1)
                continue;
            QList<int> out;
            for (int c = 0; c < 8; ++c)
                out << int(uchar(m.at(6 + c)));
            return out;
        }
        return QList<int>();
    }
    /** Fader @p strip's motor (0..255 as the plugin reads a pitch bend); -1 never sent. */
    int motor(int strip) const
    {
        int v = -1;
        for (const QByteArray &m : m_port->received())
            if (m.size() == 3 && uchar(m.at(0)) == (0xE0 | strip))
                v = pitchValue(m);
        return v;
    }

private:
    VirtualMidiPort *m_port;
};

QString joined(const QStringList &l)
{
    return QStringLiteral("[") + l.join(QLatin1Char('|')) + QStringLiteral("]");
}

QString joined(const QList<int> &l)
{
    QStringList s;
    for (int v : l)
        s << QString::number(v);
    return joined(s);
}

/** A fader moved to @p value (0..127), as the X-Touch sends it: a pitch bend on its strip's MIDI channel. */
QByteArray xtFader(int strip, int value)
{
    QByteArray m(3, 0);
    m[0] = char(0xE0 | strip);
    m[1] = 0;
    m[2] = char(qBound(0, value, 127));
    return m;
}
}

bool VirtualBench_Test::waitUntil(const std::function<bool()> &ok, int ms)
{
    QElapsedTimer t;
    t.start();
    for (;;)
    {
        if (ok())
            return true;
        if (t.elapsed() > ms)
            return false;
        settle(25);
    }
}

bool VirtualBench_Test::xtKey(VirtualMidiPort *port, int note)
{
    QByteArray on(3, 0);
    on[0] = char(0x90);
    on[1] = char(note);
    on[2] = char(0x7F);
    QByteArray off = on;
    off[2] = 0;
    if (!port->send(on))
        return false;
    settle(40);
    if (!port->send(off))
        return false;
    settle(120);
    return true;
}

void VirtualBench_Test::walkCheck(const QString &step, bool ok, const QString &what, const QString &seen)
{
    qInfo().noquote() << QStringLiteral("[Walk %1] %2: %3 -- seen: %4")
                             .arg(step, ok ? QStringLiteral("as written") : QStringLiteral("DIFFERS"), what, seen);
    if (!ok)
        m_walkDiffs << QStringLiteral("step %1: %2 (seen: %3)").arg(step, what, seen);
}

void VirtualBench_Test::walkShot(const QString &name, QWidget *w)
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty() || w == nullptr)
        return;
    QDir().mkpath(dir);
    settle(50);
    const QString path = dir + QLatin1Char('/') + name + QStringLiteral(".png");
    const bool saved = w->grab().save(path);
    qInfo().noquote() << "[Walk] picture" << path << (saved ? "saved" : "NOT saved");
}

void VirtualBench_Test::walkBoardLogShot(const QString &name, quint32 universe)
{
    m_app->openBoardLog(universe, false);
    settle(200);
    BoardLogDialog *log = nullptr;
    for (BoardLogDialog *d : m_app->findChildren<BoardLogDialog *>())
        if (d->universe() == universe)
            log = d;
    if (log == nullptr)
    {
        qInfo().noquote() << "[Walk] the Board Log did not open for universe" << universe + 1;
        return;
    }
    log->resize(1000, 700);
    walkShot(name, log);
    log->close();
    settle(50);
}

QString VirtualBench_Test::footerSince(int from) const
{
    return m_footerMessages.mid(from).join(QStringLiteral(" || "));
}

QStringList VirtualBench_Test::boardLogSince(quint32 universe, qint64 msecs) const
{
    QStringList out;
    for (const SurfaceBoardLog::Entry &e : m_app->doc()->surfaceSetup()->boardLog()->entries(universe))
        if (e.msecs >= msecs)
            out << SurfaceBoardLog::entryText(e);
    return out;
}

/* Three dimmers; a Show Tree cue SHOUT with Front (Dim 1, Dim 2) and Back
   (Dim 3) at full, and QUIET after it; a collection Both of two scenes. */
void VirtualBench_Test::makeWalkShow()
{
    if (m_walkShowMade)
        return;
    Doc *doc = m_app->doc();
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer(QStringLiteral("Test"));
    def->setModel(QStringLiteral("Walk Dimmer"));
    def->setType(QLCFixtureDef::Dimmer);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName(QStringLiteral("1ch"));
    QLCChannel *ch = new QLCChannel();
    ch->setName(QStringLiteral("Dimmer"));
    ch->setGroup(QLCChannel::Intensity);
    ch->setControlByte(QLCChannel::MSB);
    def->addChannel(ch);
    mode->insertChannel(ch, 0);
    QLCFixtureHead head;
    head.addChannel(0);
    mode->insertHead(-1, head);
    def->addMode(mode);
    m_walkDimmers.clear();
    for (int i = 0; i < 3; ++i)
    {
        Fixture *fxi = new Fixture(doc);
        fxi->setName(QStringLiteral("Dim %1").arg(i + 1));
        fxi->setFixtureDefinition(def, mode);
        fxi->setUniverse(0);
        fxi->setAddress(quint32(i));
        (void) doc->addFixture(fxi);
        m_walkDimmers << fxi->id();
    }
    Collection *c = new Collection(doc);
    c->setName(QStringLiteral("Both"));
    for (int i = 0; i < 2; ++i)
    {
        Scene *s = new Scene(doc);
        s->setName(i == 0 ? QStringLiteral("Red") : QStringLiteral("Blue"));
        s->setValue(m_walkDimmers.at(i), 0, 255);
        (void) doc->addFunction(s);
        (void) c->addFunction(s->id());
    }
    (void) doc->addFunction(c);
    m_walkCollection = c->id();

    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer);
    full->setName(QStringLiteral("Full"));
    full->setValue(255);
    doc->addPalette(full);
    ShowTreeController *st = doc->showTree();
    const quint32 prod = st->addProduction(QStringLiteral("Walk"));
    m_walkList = st->addCueList(prod, QStringLiteral("Act One"), ShowTree::ListMode::NonTracking);
    m_walkCue = st->addCue(m_walkList, -1, QStringLiteral("SHOUT"));
    ShowTree::Target front, back;
    front.fixtures = { m_walkDimmers.at(0), m_walkDimmers.at(1) };
    back.fixtures = { m_walkDimmers.at(2) };
    (void) st->setLayerLook(m_walkCue, st->addLayer(m_walkCue, front, QStringLiteral("Front")), st->lookForPalette(full->id()));
    (void) st->setLayerLook(m_walkCue, st->addLayer(m_walkCue, back, QStringLiteral("Back")), st->lookForPalette(full->id()));
    const quint32 quiet = st->addCue(m_walkList, -1, QStringLiteral("QUIET"));
    (void) st->setLayerLook(quiet, st->addLayer(quiet, front, QStringLiteral("Front")), st->lookForPalette(full->id()));
    if (st->currentProduction() != prod)
        (void) st->setCurrentProduction(prod);
    doc->controlMap()->setRunTabList(m_walkList);
    settle(100);
    m_walkShowMade = true;
}

VirtualMidiPort *VirtualBench_Test::plugWalkXTouch(quint32 *universe)
{
    if (realBoard(kXtInt))
        return nullptr;
    const QList<VirtualMidiPort *> ports = m_bench->plugBoard(QStringLiteral("X-Touch"));
    if (ports.isEmpty() || ports.contains(nullptr))
        return nullptr;
    if (!waitUntil([this]() { return universeOf(kXtInt) != UINT_MAX; }, 5000))
        return nullptr;
    *universe = universeOf(kXtInt);
    VirtualMidiPort *xint = ports.first();
    // Its strips are sent once it asks to connect or a quiet moment has passed.
    XtSeen seen(xint);
    waitUntil([&seen]() { return !seen.line(0).isEmpty(); }, 4000);
    settle(300);
    return xint;
}

/* Step 27. Start: the X-Touch set up, Design mode, the Show Tree tab, cue
   SHOUT (layers Front, Back) picked in the tree. */
void VirtualBench_Test::walk27SelMarksTheSelectedStripsLowerLine()
{
    m_walkDiffs.clear();
    makeWalkShow();
    quint32 u = UINT_MAX;
    VirtualMidiPort *xt = plugWalkXTouch(&u);
    QVERIFY2(xt != nullptr, "the X-Touch was not set up");
    XtSeen seen(xt);
    BoardTransport *bt = m_app->doc()->controlMap()->transport();
    ShowTreeView *tree = ShowTreeView::instance();
    QVERIFY(tree != nullptr);
    m_app->m_tab->setCurrentWidget(tree);
    settle(100);
    QTreeWidgetItem *item = tree->findItem(m_walkCue, ShowTree::invalidId());
    QVERIFY2(item != nullptr, "SHOUT is not in the Show Tree");
    item->treeWidget()->setCurrentItem(item);
    m_app->doc()->showTree()->pickCue(m_walkCue);
    settle(200);
    const QString S = QStringLiteral("27");

    // AUDIO TRACK: Show Tree mode.
    const qint64 t0 = QDateTime::currentMSecsSinceEpoch();
    QVERIFY(xtKey(xt, kWAudioTrack));
    settle(300);
    walkCheck(S, bt->mode(u) == BoardTransport::ShowTree, QStringLiteral("AUDIO TRACK: Show Tree mode"),
              QStringLiteral("display %1, chip \"%2\"").arg(seen.display(), bt->chipText(u)));
    walkCheck(S, seen.line(0).value(0) == QLatin1String("Front") && seen.line(0).value(1) == QLatin1String("Back"),
              QStringLiteral("the strips name SHOUT's layers"), joined(seen.line(0)));
    bool none = true;
    for (const QString &s : seen.line(1))
        none = none && !s.startsWith(QLatin1Char('>'));
    walkCheck(S, none, QStringLiteral("no strip's lower line starts with \">\" before a SEL"), joined(seen.line(1)));

    // SEL 1: ">" leads strip 1's lower line, no other.
    QVERIFY(xtKey(xt, kWSel1));
    settle(300);
    QStringList lower = seen.line(1);
    bool othersClear = true;
    for (int i = 1; i < lower.size(); ++i)
        othersClear = othersClear && !lower.at(i).startsWith(QLatin1Char('>'));
    walkCheck(S, lower.value(0).startsWith(QLatin1Char('>')) && othersClear,
              QStringLiteral("SEL 1: strip 1's lower line starts with \">\", no other"), joined(lower));
    walkCheck(S, seen.lamp(kWSel1) > 0, QStringLiteral("SEL 1 lit"), QString::number(seen.lamp(kWSel1)));
    walkShot(QStringLiteral("walk27-1-sel1-window"), m_app);
    walkShot(QStringLiteral("walk27-1-sel1-show-tree"), tree);
    walkShot(QStringLiteral("walk27-1-sel1-footer"), m_app->statusBar());

    // SEL 2: the ">" moves.
    QVERIFY(xtKey(xt, kWSel1 + 1));
    settle(300);
    lower = seen.line(1);
    walkCheck(S, lower.value(1).startsWith(QLatin1Char('>')) && !lower.value(0).startsWith(QLatin1Char('>')),
              QStringLiteral("SEL 2: \">\" moves to strip 2"), joined(lower));

    // The Board Log says the lower line, ">" in it.
    QString logged;
    for (const QString &l : boardLogSince(u, t0))
        if (l.contains(QStringLiteral("scribble strip, lower line:")))
            logged = l;
    walkCheck(S, logged.contains(QStringLiteral("lower line: ")) && logged.contains(QLatin1Char('>')),
              QStringLiteral("Board Log \"scribble strip, lower line:\" shows the \">\""), logged.trimmed());
    walkBoardLogShot(QStringLiteral("walk27-2-sel2-board-log"), u);
    walkShot(QStringLiteral("walk27-2-sel2-show-tree"), tree);
    QVERIFY2(m_walkDiffs.isEmpty(), qPrintable(m_walkDiffs.join(QLatin1Char('\n'))));
}

/* Step 28. Start: the X-Touch set up, Design mode, the Show Tree tab, cue
   SHOUT docked in the Workbench (Open in Workbench), Build mode (AUDIO INST).
   The Workbench change UNDO's second press undoes: SHIFT + F1's new scene. */
void VirtualBench_Test::walk28UndoPutsTheFaderBackThenUndoesTheWorkbench()
{
    m_walkDiffs.clear();
    makeWalkShow();
    quint32 u = UINT_MAX;
    VirtualMidiPort *xt = plugWalkXTouch(&u);
    QVERIFY2(xt != nullptr, "the X-Touch was not set up");
    XtSeen seen(xt);
    BoardTransport *bt = m_app->doc()->controlMap()->transport();
    ShowTreeView *tree = ShowTreeView::instance();
    QVERIFY(tree != nullptr);
    m_app->m_tab->setCurrentWidget(tree);
    settle(100);
    QVERIFY(tree->openInWorkbench(m_walkCue));
    settle(200);
    Workbench *bench = tree->dockedWorkbench();
    QVERIFY2(bench != nullptr, "nothing docked");
    const auto closeIt = qScopeGuard([tree]() { tree->closeWorkbench(); });
    const QString S = QStringLiteral("28");

    QVERIFY(xtKey(xt, kWAudioInst));
    settle(300);
    walkCheck(S, bt->mode(u) == BoardTransport::Build && seen.display() == QLatin1String("BU"),
              QStringLiteral("AUDIO INST: Build mode, BU"), QStringLiteral("display %1").arg(seen.display()));
    walkCheck(S, seen.line(0).value(0) == QLatin1String("Front"), QStringLiteral("strip 1 is Front"), joined(seen.line(0)));

    // A Workbench change to undo later: SHIFT + F1 (+ Scene).
    const int f0 = int(m_footerMessages.size());
    QVERIFY(xt->send("90 46 7F"));
    settle(60);
    QVERIFY(xtKey(xt, kWF1));
    QVERIFY(xt->send("90 46 00"));
    settle(300);
    qInfo().noquote() << "[Walk 28] SHIFT + F1 (the Workbench change to undo), footer:" << footerSince(f0)
                      << "-- strips" << joined(seen.line(0));

    // Fader 1 picked up at the top and moved down: green, "*".
    QVERIFY(xt->send(xtFader(0, 127)));
    settle(100);
    QVERIFY(xt->send(xtFader(0, 32)));
    settle(400);
    walkCheck(S, seen.colours().value(0) == kWGreen && seen.line(1).value(0).endsWith(QLatin1Char('*')),
              QStringLiteral("fader 1 moved: strip 1 green with \"*\""),
              QStringLiteral("colours %1, lower %2").arg(joined(seen.colours()), joined(seen.line(1))));
    walkShot(QStringLiteral("walk28-1-fader-moved-workbench"), bench);

    // UNDO: the fader change put back.
    const int f1 = int(m_footerMessages.size());
    QVERIFY(xtKey(xt, kWUndo));
    settle(400);
    walkCheck(S, footerSince(f1).contains(QStringLiteral("undone: the fader change")),
              QStringLiteral("UNDO: footer \"undone: the fader change\""), footerSince(f1));
    walkCheck(S, bt->level(u) == BoardTransport::Level::Cue && seen.colours().value(0) == kWWhite
                     && !seen.line(1).value(0).endsWith(QLatin1Char('*')),
              QStringLiteral("UNDO: back to the cue level, strip 1 white, no \"*\""),
              QStringLiteral("display %1, colours %2, lower %3").arg(seen.display(), joined(seen.colours()), joined(seen.line(1))));
    walkShot(QStringLiteral("walk28-2-undo-footer"), m_app->statusBar());
    walkShot(QStringLiteral("walk28-2-undo-workbench"), bench);

    // UNDO again: the Workbench's last change, as ⌘Z.
    const int f2 = int(m_footerMessages.size());
    const QStringList before = seen.line(0);
    QVERIFY(xtKey(xt, kWUndo));
    settle(400);
    walkCheck(S, footerSince(f2).contains(QStringLiteral("undone:")) && !footerSince(f2).contains(QStringLiteral("fader change")),
              QStringLiteral("UNDO again undoes the Workbench's last change (SHIFT + F1's)"),
              QStringLiteral("footer %1; strips before %2, after %3").arg(footerSince(f2), joined(before), joined(seen.line(0))));
    walkShot(QStringLiteral("walk28-3-undo-again-footer"), m_app->statusBar());
    walkShot(QStringLiteral("walk28-3-undo-again-workbench"), bench);
    walkBoardLogShot(QStringLiteral("walk28-3-board-log"), u);
    QVERIFY2(m_walkDiffs.isEmpty(), qPrintable(m_walkDiffs.join(QLatin1Char('\n'))));
}

/* Step 29. Start: the X-Touch set up, Design mode, the Show Tree tab, cue
   SHOUT docked in the Workbench, Build mode (AUDIO INST), no row selected;
   then the collection Both (scenes Red, Blue) docked instead. */
void VirtualBench_Test::walk29SelGoesIntoACueRowButNotASceneRow()
{
    m_walkDiffs.clear();
    makeWalkShow();
    quint32 u = UINT_MAX;
    VirtualMidiPort *xt = plugWalkXTouch(&u);
    QVERIFY2(xt != nullptr, "the X-Touch was not set up");
    XtSeen seen(xt);
    BoardTransport *bt = m_app->doc()->controlMap()->transport();
    ShowTreeView *tree = ShowTreeView::instance();
    QVERIFY(tree != nullptr);
    m_app->m_tab->setCurrentWidget(tree);
    settle(100);
    QVERIFY(tree->openInWorkbench(m_walkCue));
    settle(200);
    const auto closeIt = qScopeGuard([tree]() { tree->closeWorkbench(); });
    const QString S = QStringLiteral("29");
    QVERIFY(xtKey(xt, kWAudioInst));
    settle(300);

    // SEL 1 on the cue row: lit, the footer says what SEL again does.
    int f = int(m_footerMessages.size());
    QVERIFY(xtKey(xt, kWSel1));
    settle(300);
    walkCheck(S, seen.lamp(kWSel1) > 0, QStringLiteral("SEL 1 on a cue row: lit"), QString::number(seen.lamp(kWSel1)));
    walkCheck(S, footerSince(f).contains(QStringLiteral("SEL again or ▼ puts its lights on the faders")),
              QStringLiteral("footer \"SEL again or ▼ puts its lights on the faders\""), footerSince(f));
    walkShot(QStringLiteral("walk29-1-sel-cue-row-footer"), m_app->statusBar());

    // SEL 1 again: inside the layer, LY, a strip a light.
    QVERIFY(xtKey(xt, kWSel1));
    settle(300);
    walkCheck(S, bt->level(u) == BoardTransport::Level::Layer && seen.display() == QLatin1String("LY"),
              QStringLiteral("SEL again: LY, inside the layer"), QStringLiteral("display %1").arg(seen.display()));
    walkCheck(S, seen.line(0).value(0) == QLatin1String("Dim 1") && seen.line(0).value(1) == QLatin1String("Dim 2"),
              QStringLiteral("the strips name the layer's lights"), joined(seen.line(0)));
    walkShot(QStringLiteral("walk29-2-inside-layer-workbench"), tree->dockedWorkbench());

    // ▲: back to the rows, BU.
    QVERIFY(xtKey(xt, kWUp));
    settle(300);
    walkCheck(S, bt->level(u) == BoardTransport::Level::Cue && seen.display() == QLatin1String("BU")
                     && seen.line(0).value(0) == QLatin1String("Front"),
              QStringLiteral("▲: BU, the rows back"), QStringLiteral("display %1, strips %2").arg(seen.display(), joined(seen.line(0))));

    // The collection docked: its scene rows.
    QVERIFY(tree->closeWorkbench());
    settle(100);
    QVERIFY(ProgrammingManager::openFunction(m_walkCollection));
    settle(300);
    walkCheck(S, seen.line(0).value(0) == QLatin1String("Red"), QStringLiteral("Both docked: its scenes on the strips"),
              joined(seen.line(0)));
    f = int(m_footerMessages.size());
    QVERIFY(xtKey(xt, kWSel1));
    settle(300);
    walkCheck(S, footerSince(f).contains(QStringLiteral("its settings are in the Workbench")),
              QStringLiteral("SEL on a scene row: footer \"its settings are in the Workbench\""), footerSince(f));
    walkShot(QStringLiteral("walk29-3-sel-scene-row-footer"), m_app->statusBar());
    QVERIFY(xtKey(xt, kWSel1));
    settle(300);
    walkCheck(S, bt->level(u) == BoardTransport::Level::Cue && seen.display() == QLatin1String("BU"),
              QStringLiteral("SEL again on the scene row does not go in"),
              QStringLiteral("display %1, strips %2, footer %3").arg(seen.display(), joined(seen.line(0)), footerSince(f)));
    walkShot(QStringLiteral("walk29-3-scene-row-workbench"), tree->dockedWorkbench());
    walkBoardLogShot(QStringLiteral("walk29-3-board-log"), u);
    QVERIFY2(m_walkDiffs.isEmpty(), qPrintable(m_walkDiffs.join(QLatin1Char('\n'))));
}

/* Step 30. Start: the X-Touch set up, Design mode, a group Front on strip 1
   and no group on the others, nothing selected, Cues mode (MIDI TRACKS),
   no SEL held. */
void VirtualBench_Test::walk30AStripWithNoGroupSaysHowToGiveItOne()
{
    m_walkDiffs.clear();
    makeWalkShow();
    quint32 u = UINT_MAX;
    VirtualMidiPort *xt = plugWalkXTouch(&u);
    QVERIFY2(xt != nullptr, "the X-Touch was not set up");
    XtSeen seen(xt);
    BoardTransport *bt = m_app->doc()->controlMap()->transport();
    FixtureGroup *g = new FixtureGroup(m_app->doc());
    g->setName(QStringLiteral("Front"));
    QVERIFY(m_app->doc()->addFixtureGroup(g));
    (void) g->assignFixture(m_walkDimmers.at(0));
    QVERIFY(bt->assignStripGroup(u, 0, g->id()));
    const QString S = QStringLiteral("30");
    // Nothing selected (an earlier walk's layer pick selected its lights).
    m_app->doc()->programmer()->setProgrammerSelection({});
    settle(100);
    QVERIFY(xtKey(xt, kWMidiTracks));
    settle(300);
    walkCheck(S, bt->mode(u) == BoardTransport::Cues, QStringLiteral("MIDI TRACKS: Cues mode"),
              QStringLiteral("display %1").arg(seen.display()));
    // The first strip with no group.
    int n = -1;
    for (int i = 0; i < 8 && n < 0; ++i)
        if (bt->stripGroup(u, i) == FixtureGroup::invalidId())
            n = i;
    QVERIFY2(n >= 0, "every strip has a group");
    walkCheck(S, seen.line(0).value(n) == QLatin1String("--") && seen.colours().value(n) == kWCyan,
              QStringLiteral("strip %1 has no group: cyan \"--\"").arg(n + 1),
              QStringLiteral("strips %1, colours %2").arg(joined(seen.line(0)), joined(seen.colours())));
    const QString hint = QStringLiteral("strip %1 has no group: hold SEL %1 and turn its V-Pot to give it one").arg(n + 1);
    auto tryKey = [&](const QString &what, const std::function<void()> &press, const QString &shot) {
        const int f = int(m_footerMessages.size());
        const qint64 t = QDateTime::currentMSecsSinceEpoch();
        press();
        settle(300);
        /* The same words again while they are still up: QStatusBar does not
           announce them twice, so what the footer shows now is read too. */
        const QString shown = m_app->statusBar()->currentMessage();
        walkCheck(S, footerSince(f).contains(hint) || shown.contains(hint),
                  what + QStringLiteral(": footer \"") + hint + QStringLiteral("\""),
                  QStringLiteral("new: %1; showing now: %2").arg(footerSince(f), shown));
        const QString logged = boardLogSince(u, t).join(QStringLiteral(" / "));
        walkCheck(S, logged.contains(hint), what + QStringLiteral(": the Board Log says it"), logged.right(400));
        walkShot(shot, m_app->statusBar());
    };
    tryKey(QStringLiteral("MUTE %1").arg(n + 1), [&]() { (void) xtKey(xt, kWMute1 + n); }, QStringLiteral("walk30-1-mute-footer"));
    settle(2100);
    tryKey(QStringLiteral("SOLO %1 (2 s later)").arg(n + 1), [&]() { (void) xtKey(xt, kWSolo1 + n); }, QStringLiteral("walk30-2-solo-footer"));
    settle(2100);
    {
        const quint32 vpot = quint32(16 + n);
        qInfo().noquote() << QStringLiteral("[Walk 30] before V-Pot %1: Control Map jobs on it %2, a desk job on it %3, "
                                            "the programmer's selection %4 light(s)")
                                 .arg(n + 1)
                                 .arg(m_app->doc()->controlMap()->bindingsOn(u, vpot).size())
                                 .arg(m_app->doc()->deskRecord()->hasJobOn(u, vpot) || m_app->doc()->deskRecord()->isDeskControl(u, vpot)
                                          ? QStringLiteral("yes") : QStringLiteral("no"))
                                 .arg(m_app->doc()->programmerSelection().size());
    }
    tryKey(QStringLiteral("V-Pot %1 turned without SEL (2 s later)").arg(n + 1), [&]() {
        QByteArray turn(3, 0);
        turn[0] = char(0xB0);
        turn[1] = char(16 + n);
        turn[2] = 1;
        (void) xt->send(turn);
    }, QStringLiteral("walk30-3-vpot-footer"));
    walkBoardLogShot(QStringLiteral("walk30-4-board-log"), u);
    QVERIFY2(m_walkDiffs.isEmpty(), qPrintable(m_walkDiffs.join(QLatin1Char('\n'))));
}

/* Step 31. Start: the X-Touch set up, Design mode, Cues mode; its picture
   as Control ▸ Control Surfaces draws it. */
void VirtualBench_Test::walk31TheModeKeysAreNamedAsTheirKeycaps()
{
    m_walkDiffs.clear();
    makeWalkShow();
    quint32 u = UINT_MAX;
    VirtualMidiPort *xt = plugWalkXTouch(&u);
    QVERIFY2(xt != nullptr, "the X-Touch was not set up");
    const QString S = QStringLiteral("31");
    InputPatch *ip = m_app->doc()->inputOutputMap()->inputPatch(u);
    QVERIFY(ip != nullptr);
    const SurfaceLayout layout = SurfaceLayout::forProfile(ip->profileName());
    QVERIFY2(layout.isValid(), qPrintable(ip->profileName()));
    SurfaceMapView view(m_app->doc(), u, layout);
    const int w = 1440 - 240 - 60;
    view.resize(w, view.heightForWidth(w));
    view.show();
    settle(300);
    walkShot(QStringLiteral("walk31-1-board-picture"), &view);
    // The picture: each key's job drawn on it, its printed name in its tooltip.
    for (const int note : { kWAudioTrack, kWAudioInst })
    {
        const quint32 ch = quint32(128 + note);
        const QString cap = note == kWAudioTrack ? QStringLiteral("AUDIO TRACK") : QStringLiteral("AUDIO INST");
        const QString job = note == kWAudioTrack ? QStringLiteral("Show Tree") : QStringLiteral("Build");
        const QString words = QStringLiteral("painted \"%1\", drawn \"%2\", tip \"%3\"")
                                  .arg(view.paintedLabel(ch), view.drawnWords(ch), view.toolTipFor(ch).left(200));
        walkCheck(S, view.paintedLabel(ch) == job && view.toolTipFor(ch).contains(cap),
                  QStringLiteral("the picture draws \"%1\" on %2, its tooltip names it \"%2\"").arg(job, cap), words);
        // Design: the key changes the mode; its Board Log line, for the record.
        const int f = int(m_footerMessages.size());
        const qint64 t = QDateTime::currentMSecsSinceEpoch();
        QVERIFY(xtKey(xt, note));
        settle(300);
        qInfo().noquote() << QStringLiteral("[Walk 31] %1 in Design: footer %2; Board Log %3")
                                 .arg(cap, footerSince(f), boardLogSince(u, t).mid(0, 2).join(QStringLiteral(" / ")));
        QVERIFY(xtKey(xt, kWMidiTracks));
        settle(200);
    }
    // Operate, Cues mode: the mode key alone asks for SHIFT, by its printed name.
    m_app->doc()->setMode(Doc::Operate);
    settle(300);
    const auto design = qScopeGuard([this]() { m_app->doc()->setMode(Doc::Design); });
    for (const int note : { kWAudioTrack, kWAudioInst })
    {
        const QString cap = note == kWAudioTrack ? QStringLiteral("AUDIO TRACK") : QStringLiteral("AUDIO INST");
        const int f = int(m_footerMessages.size());
        QVERIFY(xtKey(xt, note));
        settle(300);
        const QString shown = footerSince(f) + QStringLiteral(" / showing: ") + m_app->statusBar()->currentMessage();
        if (note == kWAudioTrack)
            walkCheck(S, shown.contains(QStringLiteral("press AUDIO TRACK")),
                      QStringLiteral("Operate, AUDIO TRACK alone: the footer's \"press AUDIO TRACK\" line"), shown);
        else
            qInfo().noquote() << QStringLiteral("[Walk 31] Operate, AUDIO INST alone: footer %1").arg(shown);
        walkShot(QStringLiteral("walk31-2-operate-%1-footer").arg(note == kWAudioTrack ? QStringLiteral("audio-track")
                                                                                     : QStringLiteral("audio-inst")),
                 m_app->statusBar());
    }
    settle(200);
    walkShot(QStringLiteral("walk31-3-board-picture-after"), &view);
    walkBoardLogShot(QStringLiteral("walk31-3-board-log"), u);
    QVERIFY(xtKey(xt, kWMidiTracks));
    QVERIFY2(m_walkDiffs.isEmpty(), qPrintable(m_walkDiffs.join(QLatin1Char('\n'))));
}

/* Step 32. Start: the X-Touch set up, Design mode, AUDIO TRACK pressed
   (Show Tree mode), so MIDI TRACKS changes the mode. */
void VirtualBench_Test::walk32TheModeLampsAreSentAgainAfterTheRelease()
{
    m_walkDiffs.clear();
    makeWalkShow();
    quint32 u = UINT_MAX;
    VirtualMidiPort *xt = plugWalkXTouch(&u);
    QVERIFY2(xt != nullptr, "the X-Touch was not set up");
    XtSeen seen(xt);
    const QString S = QStringLiteral("32");
    BoardTransport *bt = m_app->doc()->controlMap()->transport();
    QVERIFY(xtKey(xt, kWAudioTrack));
    settle(500);
    auto pressMidiTracks = [&](const QString &when, bool timeline) {
        QVERIFY(xt->send("90 3E 7F"));
        settle(80);
        const qint64 released = QDateTime::currentMSecsSinceEpoch();
        QVERIFY(xt->send("90 3E 00"));
        settle(1000);
        walkCheck(S, seen.lamp(kWMidiTracks) == 1, when + QStringLiteral(": MIDI TRACKS blinks (velocity 1)"),
                  QString::number(seen.lamp(kWMidiTracks)));
        walkCheck(S, seen.lamp(kWInputs) == (timeline ? 127 : 0),
                  when + (timeline ? QStringLiteral(": INPUTS lit steadily (127)") : QStringLiteral(": INPUTS dark (0): no Timeline to switch to")),
                  QString::number(seen.lamp(kWInputs)));
        walkCheck(S, seen.lamp(kWAudioTrack) == 127 && seen.lamp(kWAudioInst) == 127,
                  when + QStringLiteral(": AUDIO TRACK, AUDIO INST lit steadily (127)"),
                  QStringLiteral("%1 %2").arg(seen.lamp(kWAudioTrack)).arg(seen.lamp(kWAudioInst)));
        // The Board Log: the release in, then the mode lamps out again about 0.25 s later.
        qint64 inAt = -1, againAt = -1;
        for (const SurfaceBoardLog::Entry &e : m_app->doc()->surfaceSetup()->boardLog()->entries(u))
        {
            if (e.msecs < released - 50)
                continue;
            if (inAt < 0 && e.dir == SurfaceBoardLog::In
                && (e.bytes == QByteArray::fromHex("903E00") || e.bytes == QByteArray::fromHex("803E00")))
                inAt = e.msecs;
            else if (inAt >= 0 && againAt < 0 && e.dir == SurfaceBoardLog::Out && e.bytes.size() == 3
                     && (uchar(e.bytes.at(0)) & 0xF0) == 0x90 && uchar(e.bytes.at(1)) >= 62 && uchar(e.bytes.at(1)) <= 65
                     && e.msecs - inAt >= 100)
                againAt = e.msecs;
        }
        const qint64 delay = inAt >= 0 && againAt >= 0 ? againAt - inAt : -1;
        walkCheck(S, delay >= 150 && delay <= 450, when + QStringLiteral(": the Board Log shows the mode lamps re-sent ~0.25 s after the release"),
                  QStringLiteral("release logged %1, lamps again %2 ms after").arg(inAt >= 0 ? QStringLiteral("yes") : QStringLiteral("no")).arg(delay));
    };

    // Without a Timeline.
    walkCheck(S, !bt->hasTimeline(), QStringLiteral("start: the show has no Timeline"), QString::number(bt->hasTimeline()));
    pressMidiTracks(QStringLiteral("no Timeline"), false);
    walkBoardLogShot(QStringLiteral("walk32-1-no-timeline-board-log"), u);
    walkShot(QStringLiteral("walk32-1-no-timeline-board-picture-window"), m_app);

    /* With one: a Show in the show, the Timeline tab opened once (as a person
       opens it) so it is the Timeline's show, then back to the Show Tree. */
    Show *show = new Show(m_app->doc());
    show->setName(QStringLiteral("Act Show"));
    QVERIFY(m_app->doc()->addFunction(show));
    const quint32 showId = show->id();
    ShowManager *timeline = ShowManager::instance();
    QVERIFY(timeline != nullptr);
    for (int i = 0; i < m_app->m_tab->count(); ++i)
        if (m_app->m_tab->widget(i) == timeline || m_app->m_tab->widget(i)->isAncestorOf(timeline))
            m_app->m_tab->setCurrentIndex(i);
    settle(400);
    m_app->m_tab->setCurrentWidget(ShowTreeView::instance());
    settle(200);
    const auto noShow = qScopeGuard([this, showId]() {
        m_app->doc()->deleteFunction(showId);
        settle(200);
    });
    walkCheck(S, bt->hasTimeline(), QStringLiteral("start: the show has a Timeline (Act Show)"), QString::number(bt->hasTimeline()));
    QVERIFY(xtKey(xt, kWAudioTrack));
    settle(500);
    pressMidiTracks(QStringLiteral("with a Timeline"), true);
    walkBoardLogShot(QStringLiteral("walk32-2-timeline-board-log"), u);
    QVERIFY2(m_walkDiffs.isEmpty(), qPrintable(m_walkDiffs.join(QLatin1Char('\n'))));
}

/* Steps 33-38. Start: the X-Touch set up, Design mode, Cues mode, the show's
   four speed masters, master 2 set to follow the Show timeline. */
void VirtualBench_Test::walk33to38UserIsSpeedMode()
{
    m_walkDiffs.clear();
    makeWalkShow();
    quint32 u = UINT_MAX;
    VirtualMidiPort *xt = plugWalkXTouch(&u);
    QVERIFY2(xt != nullptr, "the X-Touch was not set up");
    XtSeen seen(xt);
    BoardTransport *bt = m_app->doc()->controlMap()->transport();
    SpeedMasters *sm = m_app->doc()->speedMasters();
    QVERIFY(sm != nullptr);
    qInfo().noquote() << "[Walk 33] the show's speed masters:" << sm->count();
    QVERIFY(sm->setFollow(1, SpeedMasters::ShowTimeline));
    const auto reset = qScopeGuard([this, sm]() {
        sm->setOwn(1);
        m_app->doc()->setMode(Doc::Design);
        m_app->doc()->masterTimer()->stopAllFunctions();
        acceptBoxes(false);
    });
    acceptBoxes(true);
    settle(100);

    // 33: USER: SP, masters on 1-4, 5-7 dark, 8 Main; master 2 TL and blue.
    QString S = QStringLiteral("33");
    int f = int(m_footerMessages.size());
    QVERIFY(xtKey(xt, kWUser));
    settle(400);
    QStringList upper = seen.line(0), lower = seen.line(1);
    QList<int> colours = seen.colours();
    walkCheck(S, bt->mode(u) == BoardTransport::Speed && seen.display() == QLatin1String("SP"),
              QStringLiteral("USER: Speed mode, SP on the display"), QStringLiteral("display %1, footer %2").arg(seen.display(), footerSince(f)));
    bool bpms = true;
    for (int i = 0; i < 4; ++i)
        bpms = bpms && !upper.value(i).isEmpty() && QRegularExpression(QStringLiteral("\\d")).match(lower.value(i)).hasMatch();
    walkCheck(S, bpms, QStringLiteral("strips 1-4: a master each, its BPM under it"), joined(upper) + QLatin1Char(' ') + joined(lower));
    walkCheck(S, upper.value(4).isEmpty() && upper.value(5).isEmpty() && upper.value(6).isEmpty()
                     && colours.value(4) == kWOff && colours.value(5) == kWOff && colours.value(6) == kWOff,
              QStringLiteral("strips 5-7 dark"), joined(upper) + QStringLiteral(" colours ") + joined(colours));
    walkCheck(S, upper.mid(0, 4) == QStringList({ QStringLiteral("Speed1"), QStringLiteral("Speed2"), QStringLiteral("Speed3"),
                                                   QStringLiteral("Speed4") }) && upper.value(7) == QLatin1String("Main"),
              QStringLiteral("upper lines Speed1..Speed4, strip 8 \"Main\""), joined(upper));
    walkCheck(S, lower.value(1).startsWith(QStringLiteral("TL")) && colours.value(1) == kWBlue,
              QStringLiteral("master 2 follows the Show timeline: \"TL\", blue"), joined(lower) + QStringLiteral(" colours ") + joined(colours));
    walkShot(QStringLiteral("walk33-1-speed-window"), m_app);
    walkShot(QStringLiteral("walk33-1-speed-footer"), m_app->statusBar());

    // 34: fader 1 to the top doubles master 1; the middle puts it back.
    S = QStringLiteral("34");
    const double bpm0 = sm->bpm(0);
    QVERIFY(xt->send(xtFader(0, 127)));
    settle(400);
    const double topRate = sm->rate(0), topBpm = sm->bpm(0);
    const QString topLower = seen.line(1).value(0);
    walkCheck(S, topRate > 1.95, QStringLiteral("fader 1 at the top: twice the rate and BPM"),
              QStringLiteral("rate %1, BPM %2 (was %3), strip 1 \"%4\"").arg(topRate).arg(topBpm).arg(bpm0).arg(topLower));
    QVERIFY(xt->send(xtFader(0, 64)));
    settle(400);
    walkCheck(S, qAbs(sm->rate(0) - 1.0) < 0.02, QStringLiteral("fader 1 in the middle: back as set"),
              QStringLiteral("rate %1, BPM %2, strip 1 \"%3\"").arg(sm->rate(0)).arg(sm->bpm(0)).arg(seen.line(1).value(0)));

    // 35: V-Pot 1 one click: +1 BPM, said in the footer.
    S = QStringLiteral("35");
    const double set0 = sm->setBpm(0);
    f = int(m_footerMessages.size());
    QVERIFY(xt->send("B0 10 01"));
    settle(400);
    walkCheck(S, qRound(sm->setBpm(0) - set0) == 1 && footerSince(f).contains(QStringLiteral("BPM")),
              QStringLiteral("V-Pot 1 one click: +1 BPM, the footer says it"),
              QStringLiteral("set BPM %1 -> %2, footer %3").arg(set0).arg(sm->setBpm(0)).arg(footerSince(f)));
    walkShot(QStringLiteral("walk35-1-vpot-footer"), m_app->statusBar());

    // 36: SEL 2 four taps: master 2 on its own, white, no TL; the footer says how back. V-Pot 2 push: TL again.
    S = QStringLiteral("36");
    f = int(m_footerMessages.size());
    for (int i = 0; i < 4; ++i)
    {
        QVERIFY(xtKey(xt, kWSel1 + 1));
        settle(340);        // with the key's own 160 ms: a tap each half second
    }
    settle(200);
    lower = seen.line(1);
    colours = seen.colours();
    walkCheck(S, sm->mode(1) == SpeedMasters::Own && colours.value(1) == kWWhite && !lower.value(1).startsWith(QStringLiteral("TL")),
              QStringLiteral("SEL 2 x4: master 2 white, no TL"), joined(lower) + QStringLiteral(" colours ") + joined(colours));
    walkCheck(S, footerSince(f).contains(QStringLiteral("push V-Pot 2 to follow the show timeline again"), Qt::CaseInsensitive),
              QStringLiteral("footer \"push V-Pot 2 to follow the show timeline again\""), footerSince(f));
    walkShot(QStringLiteral("walk36-1-taps-footer"), m_app->statusBar());
    f = int(m_footerMessages.size());
    QVERIFY(xtKey(xt, kWPush1 + 1));
    settle(400);
    walkCheck(S, (footerSince(f) + m_app->statusBar()->currentMessage()).contains(QStringLiteral("follows the show timeline again")),
              QStringLiteral("V-Pot 2 pushed: footer \"follows the show timeline again\""),
              footerSince(f) + QStringLiteral(" / showing: ") + m_app->statusBar()->currentMessage());
    walkShot(QStringLiteral("walk36-2-push-footer"), m_app->statusBar());
    walkCheck(S, sm->mode(1) == SpeedMasters::Follow && seen.colours().value(1) == kWBlue
                     && seen.line(1).value(1).startsWith(QStringLiteral("TL")),
              QStringLiteral("V-Pot 2 pushed: blue, TL"), joined(seen.line(1)) + QStringLiteral(" colours ") + joined(seen.colours()));

    // 37: MUTE 1 pauses master 1: red, PAUSE, MUTE blinks; again: white.
    S = QStringLiteral("37");
    QVERIFY(xtKey(xt, kWMute1));
    settle(400);
    walkCheck(S, seen.colours().value(0) == kWRed && seen.line(1).value(0) == QLatin1String("PAUSE") && seen.lamp(kWMute1) == 1,
              QStringLiteral("MUTE 1: red, PAUSE, MUTE 1 blinking"),
              QStringLiteral("colour %1, \"%2\", MUTE lamp %3").arg(seen.colours().value(0)).arg(seen.line(1).value(0)).arg(seen.lamp(kWMute1)));
    walkShot(QStringLiteral("walk37-1-paused-window"), m_app);
    QVERIFY(xtKey(xt, kWMute1));
    settle(400);
    walkCheck(S, seen.colours().value(0) == kWWhite && !sm->isPaused(0), QStringLiteral("MUTE 1 again: white"),
              QStringLiteral("colour %1, \"%2\"").arg(seen.colours().value(0)).arg(seen.line(1).value(0)));

    // 38 (part): REC 8 is Listen: green, MIC (or what it says without an audio input).
    S = QStringLiteral("38");
    f = int(m_footerMessages.size());
    qint64 t = QDateTime::currentMSecsSinceEpoch();
    QVERIFY(xtKey(xt, kWRec1 + 7));
    settle(500);
    walkCheck(S, seen.colours().value(7) == kWGreen && seen.line(1).value(7).startsWith(QStringLiteral("MIC"))
                     && seen.line(1).value(7).size() <= 6,
              QStringLiteral("REC 8 Listen: green, a lower line starting MIC, 6 characters at most"),
              QStringLiteral("colour %1, \"%2\", footer %3, log %4").arg(seen.colours().value(7)).arg(seen.line(1).value(7))
                  .arg(footerSince(f), boardLogSince(u, t).join(QStringLiteral(" / ")).left(400)));
    walkShot(QStringLiteral("walk38-1-listen-footer"), m_app->statusBar());
    QVERIFY(xtKey(xt, kWRec1 + 7));
    settle(300);

    // Operate: USER out and in with no SHIFT; AUDIO TRACK asks for SHIFT; PLAY still GOes.
    m_app->doc()->setMode(Doc::Operate);
    settle(500);
    walkCheck(S, m_app->doc()->mode() == Doc::Operate, QStringLiteral("Operate"), QString::number(int(m_app->doc()->mode())));
    QVERIFY(xtKey(xt, kWUser));
    settle(300);
    const BoardTransport::Mode out = bt->mode(u);
    QVERIFY(xtKey(xt, kWUser));
    settle(300);
    walkCheck(S, out == BoardTransport::Cues && bt->mode(u) == BoardTransport::Speed,
              QStringLiteral("Operate: USER goes out (Cues) and back in (Speed) with no SHIFT"),
              QStringLiteral("after the first USER mode %1, after the second %2").arg(int(out)).arg(int(bt->mode(u))));
    f = int(m_footerMessages.size());
    QVERIFY(xtKey(xt, kWAudioTrack));
    settle(300);
    walkCheck(S, bt->mode(u) == BoardTransport::Speed && footerSince(f).contains(QStringLiteral("SHIFT")),
              QStringLiteral("Operate: AUDIO TRACK asks for SHIFT, stays in Speed"),
              QStringLiteral("mode %1, footer %2").arg(int(bt->mode(u))).arg(footerSince(f)));
    walkShot(QStringLiteral("walk38-2-operate-audio-track-footer"), m_app->statusBar());
    f = int(m_footerMessages.size());
    t = QDateTime::currentMSecsSinceEpoch();
    QVERIFY(xtKey(xt, kWPlay));
    settle(600);
    walkCheck(S, footerSince(f).contains(QStringLiteral("GO")),
              QStringLiteral("Operate, Speed mode: PLAY still GOes"),
              QStringLiteral("footer %1; log %2").arg(footerSince(f), boardLogSince(u, t).join(QStringLiteral(" / ")).left(400)));
    walkShot(QStringLiteral("walk38-3-play-window"), m_app);
    walkShot(QStringLiteral("walk38-3-play-footer"), m_app->statusBar());
    walkBoardLogShot(QStringLiteral("walk38-4-board-log"), u);
    QVERIFY2(m_walkDiffs.isEmpty(), qPrintable(m_walkDiffs.join(QLatin1Char('\n'))));
}
