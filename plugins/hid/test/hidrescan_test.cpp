/*
  Q Light Controller Plus
  hidrescan_test.cpp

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
#include <algorithm>
#include <atomic>
#include <thread>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTimer>
#ifdef Q_OS_LINUX
  #include <fcntl.h>
  #include <sys/stat.h>
  #include <unistd.h>
#endif

#include "hidrescan_test.h"
#include "fakehidbackend.h"
#include "hiddmxdevice.h"
#include "hidplugin.h"

namespace
{
/* The bench's pad after View + Menu: a DualSense clone that re-enumerated
   as an Xbox 360 pad, and that macOS then held "busy". */
const QString kClonePath = QStringLiteral("USB_045e_028e_2124000");
const QString kCloneName = QStringLiteral("Xbox 360 Controller for Windows");
const QString kOtherPath = QStringLiteral("USB_054c_0ce6_14200000");
const QString kOtherName = QStringLiteral("DualSense Wireless Controller");

/* The open limit here: short, so each test stays well under a second or
   two; the app's is 2 s. */
const int kLimitMs = 300;

/* Never deleted: a thread can still be on its way out of a call into one
   when a test ends, and the process is short. */
QList<FakeHIDBackend *> s_fakes;

int countOf(const QStringList &list, const QString &name)
{
    return int(std::count(list.begin(), list.end(), name));
}
}

void HIDRescan_Test::initTestCase()
{
    qputenv("QLC_HID_VIRTUAL_ONLY", "1");      // nothing of this machine's
    qputenv("QLC_HID_OPEN_LIMIT_MS", QByteArray::number(kLimitMs));
    qputenv("QLC_HID_PROFILE_DIR", QByteArray(QLC_TEST_RESOURCE_ROOT) + "hidprofiles");
}

void HIDRescan_Test::init()
{
    m_fake = new FakeHIDBackend();
    s_fakes << m_fake;
    m_plugin = new HIDPlugin();
    m_plugin->init();
    QCOMPARE(m_plugin->inputs(), QStringList());
}

void HIDRescan_Test::cleanup()
{
    releaseFake();
    delete m_plugin;
    m_plugin = nullptr;
    QTRY_COMPARE(m_fake->callsInProgress(), 0);
    // Every scan, open and dispose thread out, before the next test or exit.
    QTRY_COMPARE_WITH_TIMEOUT(HIDPlugin::workerThreads(), 0, 5000);
    m_fake = nullptr;
}

void HIDRescan_Test::releaseFake()
{
    m_fake->release();
    QTRY_COMPARE_WITH_TIMEOUT(m_fake->callsInProgress(), 0, 2000);
    if (m_plugin != nullptr)
        QTRY_COMPARE_WITH_TIMEOUT(m_plugin->openingCount(), 0, 2000);
}

/****************************************************************************
 * A pad that stops answering
 ****************************************************************************/

void HIDRescan_Test::aStuckOpenNeverHoldsTheGui()
{
    m_fake->list(kClonePath, 0x045e, 0x028e, kCloneName, FakeHIDBackend::Forever);
    m_fake->list(kOtherPath, 0x054c, 0x0ce6, kOtherName);
    QSignalSpy problems(m_plugin, SIGNAL(targetProblemsChanged()));

    /* A timer on the GUI thread, every 20 ms: how late it ever comes. */
    QElapsedTimer clock;
    clock.start();
    qint64 last = -1, worst = 0;
    QTimer beat;
    beat.setInterval(20);
    connect(&beat, &QTimer::timeout, this, [&]() {
        const qint64 now = clock.elapsed();
        if (last >= 0)
            worst = qMax(worst, now - last);
        last = now;
    });
    beat.start();

    QElapsedTimer call;
    call.start();
    m_plugin->setTestBackend(quintptr(m_fake));
    m_plugin->rescanDevices();
    m_plugin->rescanDevices();
    /* The fake never returns: a rescan that waited on it would not return
       at all. A loaded host's scheduling is not what is measured here. */
    QVERIFY2(call.elapsed() < 1000, qPrintable(QString("asking for a scan took %1 ms").arg(call.elapsed())));

    // The other pad is there, as if nothing were wrong.
    QTRY_VERIFY_WITH_TIMEOUT(m_plugin->inputs().contains(kOtherName), 2000);

    // Past the limit, the stuck one is named for the footer -- and only it.
    QTRY_COMPARE_WITH_TIMEOUT(m_plugin->targetProblems().count(), 1, 3000);
    const QString said = m_plugin->targetProblems().first();
    QVERIFY2(said.startsWith(kCloneName + " (USB 2124000)"), qPrintable(said));
    QVERIFY2(said.contains("not answering"), qPrintable(said));
    QVERIFY2(said.contains("the show keeps running"), qPrintable(said));
    QVERIFY(problems.count() >= 1);
    QVERIFY(m_plugin->inputs().contains(kCloneName) == false);
    QCOMPARE(m_plugin->openingCount(), 1);

    QTest::qWait(300);      // and stuck a while longer
    beat.stop();
    /* Held by the open, the GUI would be stalled for good (the fake never
       returns), at the least for the open limit: well under that. */
    QVERIFY2(worst < 1000, qPrintable(QString("the GUI thread stalled %1 ms").arg(worst)));

    // The system lets go: the pad comes after all, and is no longer named.
    releaseFake();
    QTRY_VERIFY_WITH_TIMEOUT(m_plugin->inputs().contains(kCloneName), 2000);
    QTRY_VERIFY(m_plugin->targetProblems().isEmpty());
    QCOMPARE(countOf(m_plugin->inputs(), kOtherName), 1);
}

void HIDRescan_Test::anOpenThatTakesAWhileArrivesLate()
{
    /* Past the limit, then the system answers (released, not timed). */
    m_fake->list(kClonePath, 0x045e, 0x028e, kCloneName, FakeHIDBackend::Forever);
    m_plugin->setTestBackend(quintptr(m_fake));
    QTRY_COMPARE_WITH_TIMEOUT(m_plugin->targetProblems().count(), 1, 3000);
    QVERIFY(m_plugin->inputs().isEmpty());
    m_fake->release();
    // It answers at last: listed, not named.
    QTRY_VERIFY_WITH_TIMEOUT(m_plugin->inputs().contains(kCloneName), 3000);
    QTRY_VERIFY(m_plugin->targetProblems().isEmpty());
    QCOMPARE(m_fake->opens(kClonePath), 1);
}

void HIDRescan_Test::aPadThatGoesMidOpenIsNotAdded()
{
    /* The clone dropping off USB while it is opened: the open comes back
       later with a device for an entry the system no longer lists. */
    m_fake->list(kClonePath, 0x045e, 0x028e, kCloneName, FakeHIDBackend::Forever);
    m_plugin->setTestBackend(quintptr(m_fake));
    QTRY_COMPARE_WITH_TIMEOUT(m_plugin->targetProblems().count(), 1, 2000);

    m_fake->unlist(kClonePath);
    m_plugin->rescanDevices();
    // Gone: nothing to name, nothing the operator can do about it.
    QTRY_VERIFY_WITH_TIMEOUT(m_plugin->targetProblems().isEmpty(), 2000);

    releaseFake();
    QTest::qWait(50);
    QVERIFY2(m_plugin->inputs().isEmpty(), qPrintable(m_plugin->inputs().join(", ")));
}

void HIDRescan_Test::aPadReplugedAtTheSamePathOpens()
{
    /* A pad whose open stuck leaves the list, then the system offers one
       at the same port again -- the same path (macOS: transport_vid_pid_
       location). The stuck open is given up once the pad leaves the list;
       the one back is opened afresh, while that one stays stuck. (On the
       bench the system never offered it again until a restart: this is
       for when it does, not the fix the footer promises.) */
    m_fake->list(kClonePath, 0x045e, 0x028e, kCloneName, FakeHIDBackend::Forever);
    m_plugin->setTestBackend(quintptr(m_fake));
    QTRY_COMPARE_WITH_TIMEOUT(m_plugin->targetProblems().count(), 1, 3000);

    m_fake->unlist(kClonePath);             // unplugged
    m_plugin->rescanDevices();
    QTRY_VERIFY_WITH_TIMEOUT(m_plugin->targetProblems().isEmpty(), 3000);
    QTRY_VERIFY(m_plugin->isScanning() == false);

    m_fake->list(kClonePath, 0x045e, 0x028e, kCloneName);   // back, answering
    m_plugin->rescanDevices();
    QTRY_VERIFY_WITH_TIMEOUT(m_plugin->inputs().contains(kCloneName), 3000);
    QCOMPARE(m_fake->opens(kClonePath), 2);
    QCOMPARE(m_fake->callsInProgress(), 1);     // the first, still stuck
    QVERIFY(m_plugin->targetProblems().isEmpty());

    // The first one returns at last: what it made is dropped.
    releaseFake();
    QTest::qWait(50);
    QCOMPARE(countOf(m_plugin->inputs(), kCloneName), 1);
    QVERIFY(m_plugin->targetProblems().isEmpty());
}

void HIDRescan_Test::aPadBackAtTheSamePathReplacesTheOld()
{
    /* Re-enumerated at the same port: another system entry at the same
       path, whose open hangs. The old one reads nothing: it goes once the
       new one is past the limit, not left patched and silent. */
    m_fake->list(kClonePath, 0x045e, 0x028e, kCloneName, 0, 1);
    m_plugin->setTestBackend(quintptr(m_fake));
    QTRY_VERIFY_WITH_TIMEOUT(m_plugin->inputs().contains(kCloneName), 2000);

    m_fake->unlist(kClonePath);
    m_fake->list(kClonePath, 0x045e, 0x028e, kCloneName, FakeHIDBackend::Forever, 2);
    QSignalSpy config(m_plugin, SIGNAL(configurationChanged()));
    m_plugin->rescanDevices();
    QTRY_COMPARE_WITH_TIMEOUT(m_fake->opens(kClonePath), 2, 2000);
    QTRY_VERIFY_WITH_TIMEOUT(m_plugin->inputs().contains(kCloneName) == false, 2000);
    QVERIFY(config.count() >= 1);
    QCOMPARE(m_plugin->targetProblems().count(), 1);

    releaseFake();
    QTRY_VERIFY_WITH_TIMEOUT(m_plugin->inputs().contains(kCloneName), 2000);
    QCOMPARE(countOf(m_plugin->inputs(), kCloneName), 1);
    QTRY_VERIFY(m_plugin->targetProblems().isEmpty());
}

void HIDRescan_Test::aDevicesIdFollowsTheDevice()
{
    /* inputDeviceId(line) (board Q253's fourth review): an id for each
       device, never given to another -- the same while it stays, whatever
       line it moves to when one before it goes (Linux pads with no
       location); another once a different device is on the line
       (re-enumerated at its path). */
    const QString a = QStringLiteral("/dev/input/js0"), b = QStringLiteral("/dev/input/js1"),
                  c = QStringLiteral("/dev/input/js2");
    const QString name = QStringLiteral("Xbox Wireless Controller");
    m_plugin->setTestBackend(quintptr(m_fake));
    auto settle = [&](int count) {
        m_plugin->rescanDevices();
        QTRY_VERIFY_WITH_TIMEOUT(m_plugin->isScanning() == false && m_plugin->openingCount() == 0
                                     && countOf(m_plugin->inputs(), name) == count, 3000);
        QTest::qWait(30);
    };
    auto idOf = [&](const QString &path) {
        const int line = m_plugin->inputForPath(path);
        return line < 0 ? quint64(0) : m_plugin->inputDeviceId(quint32(line));
    };
    m_fake->list(a, 0x045e, 0x0b13, name, 0, 1);
    settle(1);
    m_fake->list(b, 0x045e, 0x0b13, name, 0, 2);
    settle(2);
    m_fake->list(c, 0x045e, 0x0b13, name, 0, 3);
    settle(3);
    const quint64 idA = idOf(a), idB = idOf(b), idC = idOf(c);
    QVERIFY(idA != 0 && idB != 0 && idC != 0);
    QVERIFY(idA != idB && idB != idC && idA != idC);
    QCOMPARE(m_plugin->inputDeviceId(99), quint64(0));
    // The last goes: the others keep theirs.
    m_fake->unlist(c);
    settle(2);
    QCOMPARE(idOf(a), idA);
    QCOMPARE(idOf(b), idB);
    // The first goes: B moves onto line 0 with its own id -- not A's.
    m_fake->unlist(a);
    settle(1);
    QCOMPARE(m_plugin->inputForPath(b), 0);
    QCOMPARE(m_plugin->inputDeviceId(0), idB);
    // B re-enumerates where it is (another system entry, same path): a new id.
    m_fake->unlist(b);
    m_fake->list(b, 0x045e, 0x0b13, name, 0, 4);
    m_plugin->rescanDevices();
    QTRY_COMPARE_WITH_TIMEOUT(m_fake->opens(b), 2, 3000);
    QTRY_VERIFY_WITH_TIMEOUT(m_plugin->isScanning() == false && m_plugin->openingCount() == 0, 3000);
    QTest::qWait(30);
    QCOMPARE(countOf(m_plugin->inputs(), name), 1);
    const quint64 idB2 = m_plugin->inputDeviceId(0);
    QVERIFY(idB2 != 0 && idB2 != idB && idB2 != idA && idB2 != idC);
    // A rescan that changes nothing keeps it.
    settle(1);
    QCOMPARE(m_plugin->inputDeviceId(0), idB2);
}

void HIDRescan_Test::aReplacementChainIsFollowed()
{
    /* inputDeviceReplacement(): the device that replaced one where it was,
       through every re-enumeration since; 0 for a device never replaced,
       or one unplugged (round-7 review). */
    const QString a = QStringLiteral("/dev/input/js0"), b = QStringLiteral("/dev/input/js1");
    const QString name = QStringLiteral("Xbox Wireless Controller");
    m_plugin->setTestBackend(quintptr(m_fake));
    auto settle = [&](int count) {
        m_plugin->rescanDevices();
        QTRY_VERIFY_WITH_TIMEOUT(m_plugin->isScanning() == false && m_plugin->openingCount() == 0
                                     && countOf(m_plugin->inputs(), name) == count, 3000);
        QTest::qWait(30);
    };
    m_fake->list(a, 0x045e, 0x0b13, name, 0, 1);
    settle(1);
    m_fake->list(b, 0x045e, 0x0b13, name, 0, 2);
    settle(2);
    const quint64 idA = m_plugin->inputDeviceId(0), idB = m_plugin->inputDeviceId(1);
    QCOMPARE(m_plugin->inputDeviceReplacement(idA), quint64(0));
    QCOMPARE(m_plugin->inputDeviceReplacement(12345), quint64(0));
    QList<quint64> chain { idB };
    for (quint64 instance : { 3, 4, 5 })
    {
        m_fake->unlist(b);
        m_fake->list(b, 0x045e, 0x0b13, name, 0, instance);
        m_plugin->rescanDevices();
        QTRY_COMPARE_WITH_TIMEOUT(m_fake->opens(b), int(chain.size()) + 1, 3000);
        QTRY_VERIFY_WITH_TIMEOUT(m_plugin->isScanning() == false && m_plugin->openingCount() == 0, 3000);
        QTest::qWait(30);
        chain << m_plugin->inputDeviceId(1);
        QVERIFY(chain.last() != 0 && chain.last() != chain.at(chain.size() - 2));
    }
    // Every id in the chain leads to the device there now.
    for (int i = 0; i < chain.size() - 1; ++i)
        QCOMPARE(m_plugin->inputDeviceReplacement(chain.at(i)), chain.last());
    QCOMPARE(m_plugin->inputDeviceReplacement(chain.last()), quint64(0));
    // A unplugged: never replaced.
    m_fake->unlist(a);
    settle(1);
    QCOMPARE(m_plugin->inputDeviceReplacement(idA), quint64(0));
}

void HIDRescan_Test::aQueuedValueFollowsItsDevice()
{
    /* A value read on the device's thread and queued before another pad
       went (renumbering the lines): delivered on the line its device is
       on then -- never lost, never another pad's; a gone device's value
       goes nowhere (round-5 review). */
    const QString a = QStringLiteral("/dev/input/js0"), c = QStringLiteral("/dev/input/js1");
    const QString name = QStringLiteral("Xbox Wireless Controller");
    m_plugin->setTestBackend(quintptr(m_fake));
    auto settle = [&](int count) {
        m_plugin->rescanDevices();
        QTRY_VERIFY_WITH_TIMEOUT(m_plugin->isScanning() == false && m_plugin->openingCount() == 0
                                     && countOf(m_plugin->inputs(), name) == count, 3000);
        QTest::qWait(30);
    };
    m_fake->list(a, 0x045e, 0x0b13, name, 0, 1);
    settle(1);
    m_fake->list(c, 0x045e, 0x0b13, name, 0, 2);
    settle(2);
    const quint64 idA = m_plugin->inputDeviceId(0), idC = m_plugin->inputDeviceId(1);
    QVERIFY(idA != 0 && idC != 0);
    QVERIFY(m_plugin->openInput(1, 5));             // C patched (universe 5)
    QSignalSpy values(m_plugin, SIGNAL(valueChanged(quint32,quint32,quint32,uchar,QString)));
    // A goes: C is on line 0, and its patch with it (as the engine follows it).
    m_fake->unlist(a);
    settle(1);
    QCOMPARE(m_plugin->inputDeviceId(0), idC);
    m_plugin->closeInput(1, 5);
    QVERIFY(m_plugin->openInput(0, 5));
    // C's RT, read before the drop on line 1, delivered now.
    QVERIFY(QMetaObject::invokeMethod(m_plugin, "slotDeviceValue", Qt::DirectConnection,
                                      Q_ARG(quint64, idC), Q_ARG(quint32, 1), Q_ARG(quint32, 5),
                                      Q_ARG(uchar, uchar(255))));
    QCOMPARE(values.count(), 1);
    QCOMPARE(values.at(0).at(1).toUInt(), 0u);      // C's line now
    QCOMPARE(values.at(0).at(2).toUInt(), 5u);
    QCOMPARE(values.at(0).at(3).toUInt(), 255u);
    // A's, read before it went: nowhere.
    QVERIFY(QMetaObject::invokeMethod(m_plugin, "slotDeviceValue", Qt::DirectConnection,
                                      Q_ARG(quint64, idA), Q_ARG(quint32, 0), Q_ARG(quint32, 5),
                                      Q_ARG(uchar, uchar(255))));
    QCOMPARE(values.count(), 1);
    m_plugin->closeInput(0, 5);
}

void HIDRescan_Test::aPadOnTwoUniversesOutlivesOneOfThem()
{
    const QString a = QStringLiteral("/dev/input/js0");
    const QString name = QStringLiteral("Xbox Wireless Controller");
    m_plugin->setTestBackend(quintptr(m_fake));
    m_fake->list(a, 0x045e, 0x0b13, name, 0, 1, true);
    m_plugin->rescanDevices();
    QTRY_VERIFY_WITH_TIMEOUT(m_plugin->isScanning() == false && m_plugin->openingCount() == 0
                                 && countOf(m_plugin->inputs(), name) == 1, 3000);
    auto isRead = [&]() {
        const int before = m_fake->reads();
        return QTest::qWaitFor([&]() { return m_fake->reads() > before + 1; }, 500);
    };
    QVERIFY(m_plugin->openInput(0, 0));
    QVERIFY(m_plugin->openInput(0, 4));
    QVERIFY(isRead());
    m_plugin->closeInput(0, 0);
    QVERIFY2(isRead(), "unpatched from one universe, it is dead on the other");
    m_plugin->closeInput(0, 4);
    QVERIFY(!isRead());
}

void HIDRescan_Test::aMacsOwnDevicesAreNotControllers()
{
    /* What `hidutil list` showed on evoms (an Apple-silicon MacBook Air,
       nothing plugged in, 2026-12-04): page, usage, product. */
    struct Dev { unsigned short page; unsigned short usage; const char *name; };
    const Dev own[] = {
        { 0xFF00, 0x04, "als" },                    // a joystick's usage number, Apple's page
        { 0xFF00, 0x05, "als-temp" },               // a game pad's number
        { 0xFF0C, 0x05, "devmotion6" },
        { 0xFF00, 0x03, "accel" },
        { 0xFF00, 0x09, "gyro" },
        { 0xFF0C, 0x01, "cma" },
        { 0xFF00, 0x0B, "Apple Internal Keyboard / Trackpad" },
        { 0x01, 0x06, "Apple Internal Keyboard / Trackpad (keyboard)" },
        { 0x01, 0x02, "Apple Internal Keyboard / Trackpad (pointer)" },
        { 0x0D, 0x0C, "Apple Internal Keyboard / Trackpad (touch pad)" },
        { 0x0C, 0x01, "Headset" },
        { 0x20, 0x8A, "las" },
        { 0xFF00, 0x48, "BTM" },
        { 0xFF00, 0x0F, "Keyboard Backlight" },
    };
    for (const Dev &d : own)
        QVERIFY2(!hidIsControllerUsage(d.page, d.usage), d.name);

    // A pad, a joystick, a multi-axis controller (a 3D mouse), a hat: controllers.
    QVERIFY(hidIsControllerUsage(0x01, 0x05));
    QVERIFY(hidIsControllerUsage(0x01, 0x04));
    QVERIFY(hidIsControllerUsage(0x01, 0x08));
    QVERIFY(hidIsControllerUsage(0x01, 0x39));
}

void HIDRescan_Test::aPadListedTwiceIsOneDevice()
{
    m_fake->list(kOtherPath, 0x054c, 0x0ce6, kOtherName);
    m_fake->list(kOtherPath, 0x054c, 0x0ce6, kOtherName);
    m_plugin->setTestBackend(quintptr(m_fake));
    QTRY_VERIFY_WITH_TIMEOUT(m_plugin->inputs().contains(kOtherName), 2000);
    m_plugin->rescanDevices();
    QTRY_VERIFY(m_plugin->isScanning() == false);
    QTest::qWait(50);
    QCOMPARE(countOf(m_plugin->inputs(), kOtherName), 1);
    QCOMPARE(m_fake->opens(kOtherPath), 1);
}

void HIDRescan_Test::oneOpenPerPathHoweverOftenItRescans()
{
    m_fake->list(kClonePath, 0x045e, 0x028e, kCloneName, FakeHIDBackend::Forever);
    m_plugin->setTestBackend(quintptr(m_fake));
    for (int i = 0; i < 10; ++i)
    {
        m_plugin->rescanDevices();
        QTest::qWait(40);
    }
    QTRY_VERIFY(m_plugin->isScanning() == false);
    QTest::qWait(kLimitMs);
    QCOMPARE(m_fake->opens(kClonePath), 1);
    QCOMPARE(m_plugin->openingCount(), 1);
    QCOMPARE(m_fake->callsInProgress(), 1);
}

void HIDRescan_Test::oneScanAtATime()
{
    /* The system's list itself hangs: asked again and again, one scan --
       and it is named. */
    m_fake->list(kOtherPath, 0x054c, 0x0ce6, kOtherName);
    m_fake->setEnumerateBlocks(true);
    QElapsedTimer call;
    call.start();
    m_plugin->setTestBackend(quintptr(m_fake));
    for (int i = 0; i < 5; ++i)
        m_plugin->rescanDevices();
    QVERIFY2(call.elapsed() < 1000, qPrintable(QString("asking took %1 ms").arg(call.elapsed())));
    QTRY_COMPARE_WITH_TIMEOUT(m_plugin->targetProblems().count(), 1, 2000);
    QVERIFY2(m_plugin->targetProblems().first().contains("device list is not answering"),
             qPrintable(m_plugin->targetProblems().first()));
    QCOMPARE(m_fake->enumerations(), 1);
    QVERIFY(m_plugin->isScanning());

    releaseFake();
    QTRY_VERIFY_WITH_TIMEOUT(m_plugin->inputs().contains(kOtherName), 2000);
    QTRY_VERIFY(m_plugin->isScanning() == false);
    QTRY_VERIFY(m_plugin->targetProblems().isEmpty());
    // The ones asked meanwhile: one more scan after it, not five.
    QVERIFY2(m_fake->enumerations() <= 2, qPrintable(QString::number(m_fake->enumerations())));
    QCOMPARE(m_fake->maxConcurrentEnumerations(), 1);
}

void HIDRescan_Test::thePluginGoesWithAnOpenStuck()
{
    m_fake->list(kClonePath, 0x045e, 0x028e, kCloneName, FakeHIDBackend::Forever);
    m_fake->list(kOtherPath, 0x054c, 0x0ce6, kOtherName);
    m_plugin->setTestBackend(quintptr(m_fake));
    QTRY_VERIFY_WITH_TIMEOUT(m_plugin->inputs().contains(kOtherName), 2000);
    QVERIFY(m_plugin->openInput(0, 0));      // its reader running too
    QCOMPARE(m_fake->callsInProgress(), 1);

    QElapsedTimer t;
    t.start();
    delete m_plugin;    // closing the show, quitting the app
    m_plugin = nullptr;
    /* Waiting on the stuck open would never end (the fake never returns
       unreleased): any bound is the proof, not the host's speed. */
    QVERIFY2(t.elapsed() < 2000, qPrintable(QString("the plugin took %1 ms to go").arg(t.elapsed())));
    QVERIFY(HIDPlugin::workerThreads() > 0);    // the stuck one, left to it

    // Released: the stuck thread finds the plugin gone, drops its pad, ends.
    m_fake->release();
    QTRY_COMPARE_WITH_TIMEOUT(HIDPlugin::workerThreads(), 0, 5000);
}

namespace
{
std::atomic<bool> s_writing { false };
std::atomic<int> s_deletedMidFrame { 0 };

/** A USB DMX interface that takes its time over a frame */
class SlowInterface final : public HIDDevice
{
public:
    explicit SlowInterface(HIDPlugin *plugin)
        : HIDDevice(plugin, 0, QStringLiteral("USB DMX"), QStringLiteral("usb-dmx")) {}
    ~SlowInterface() override
    {
        if (s_writing)
            s_deletedMidFrame++;
    }
    bool hasOutput() const override { return true; }
    bool readEvent() override { return true; }
    void outputDMX(const QByteArray &, bool) override
    {
        s_writing = true;
        QThread::msleep(100);
        s_writing = false;
    }
};
}

void HIDRescan_Test::anInterfaceUnpluggedMidFrameWaitsForIt()
{
    s_deletedMidFrame = 0;
    HIDPlugin plugin;
    SlowInterface *iface = new SlowInterface(&plugin);
    plugin.addDevice(iface);
    std::thread universe([&plugin]() { plugin.writeUniverse(0, 0, QByteArray(512, char(9)), true); });
    QTRY_VERIFY_WITH_TIMEOUT(s_writing.load(), 2000);
    plugin.removeDevice(iface);
    universe.join();
    QCOMPARE(s_deletedMidFrame.load(), 0);
    // Gone: nothing to write to
    plugin.writeUniverse(0, 0, QByteArray(512, char(9)), true);
    QVERIFY(!s_writing);
}

void HIDRescan_Test::slotReadAtOnce(quint32 line, quint32 channel, uchar value)
{
    Q_UNUSED(value)
    if (line != 0)
        return;
    m_atOnceChannel = channel;
    m_atOnce++;
}

void HIDRescan_Test::aButtonIsSaidAtOnce()
{
    m_fake->list(kOtherPath, 0x054c, 0x0ce6, kOtherName);
    m_plugin->setTestBackend(quintptr(m_fake));
    m_plugin->rescanDevices();
    QTRY_COMPARE_WITH_TIMEOUT(int(m_plugin->inputs().size()), 1, 3000);
    QTRY_VERIFY(!m_plugin->isScanning() && m_plugin->openingCount() == 0);
    // The sticks' readout first, then the patch: still ahead of the queued one.
    m_plugin->setInputDiagnostics(true);
    QVERIFY(m_plugin->openInput(0, 0));
    QTest::qWait(50);
    const quint32 axes = quint32(m_plugin->inputStickAxes(0).size());
    QVERIFY(axes > 0);

    m_atOnce = 0;
    // By name: the plugin's DLL has its own QLCIOPlugin (dllsignals_test).
    QVERIFY(connect(m_plugin, SIGNAL(inputReadAtOnce(quint32,quint32,uchar)),
                    this, SLOT(slotReadAtOnce(quint32,quint32,uchar)), Qt::DirectConnection));
    QSignalSpy heard(m_plugin, SIGNAL(valueChanged(quint32,quint32,quint32,uchar,QString)));
    auto send = [this](quint32 ch, uint value) {
        std::thread([=]() { m_plugin->injectVirtualInput(0, ch, value); }).join();
    };
    const quint32 button = 8;           // past every stick and trigger axis
    send(button, 255);
    QCOMPARE(m_atOnce.load(), 1);         // no event handled since
    QCOMPARE(m_atOnceChannel.load(), button);
    QCOMPARE(heard.count(), 0);
    QCoreApplication::processEvents();
    QCOMPARE(heard.count(), 1);
    send(0, 200);                       // a stick: the slow way alone
    QCOMPARE(m_atOnce.load(), 1);
    m_plugin->setInputDiagnostics(false);
    m_plugin->closeInput(0, 0);
    send(button, 0);
    QCOMPARE(m_atOnce.load(), 1);
}

void HIDRescan_Test::anInterfaceThatDoesNotOpenIsLeftAlone()
{
    // No permission, or in use elsewhere: listed, patched, and never opened
    HIDDMXDevice iface(nullptr, 0, QStringLiteral("USB DMX"), QStringLiteral("/dev/no-such-interface"));
    QVERIFY(iface.openFailed());
    iface.openOutput();
    iface.outputDMX(QByteArray(512, char(200)));
    iface.closeOutput();
    iface.openInput();
    QTest::qWait(50);
    QVERIFY(!iface.isRunning());
    iface.closeInput();
}

#ifdef Q_OS_LINUX
namespace
{
/** A USB DMX interface that is a FIFO: what it is told can be read, and
 *  once it is full it takes nothing, as one on a hung USB hub. */
class FifoInterface
{
public:
    FifoInterface() : path(dir.filePath("usb-dmx"))
    {
        ::mkfifo(path.toLocal8Bit().constData(), 0600);
        fd = ::open(path.toLocal8Bit().constData(), O_RDWR | O_NONBLOCK);
    }
    ~FifoInterface() { ::close(fd); }
    /** The next report it is sent, empty when there is none within 2 s */
    QByteArray next(int ms = 2000)
    {
        QByteArray report(34, char(0));
        QElapsedTimer t;
        t.start();
        do
        {
            if (::read(fd, report.data(), size_t(report.size())) == report.size())
                return report;
            QThread::msleep(1);
        } while (t.elapsed() < ms);
        return QByteArray();
    }
    /** How many handles on it are open, this one included */
    int opened() const
    {
        int n = 0;
        const QString real = QFileInfo(path).canonicalFilePath();
        const QDir fds(QStringLiteral("/proc/self/fd"));
        for (const QString &name : fds.entryList(QDir::Files | QDir::System | QDir::NoDotAndDotDot))
            n += QFile::symLinkTarget(fds.filePath(name)) == real;
        return n;
    }
    QTemporaryDir dir;
    QString path;
    int fd = -1;
};
}
#endif

void HIDRescan_Test::whatAnInterfaceIsSent()
{
#ifdef Q_OS_LINUX
    FifoInterface fifo;
    QVERIFY(fifo.fd >= 0);
    {
        HIDDMXDevice iface(nullptr, 0, QStringLiteral("USB DMX"), fifo.path);
        QVERIFY(!iface.openFailed());
        // Opened: all sixteen chunks, at nought
        for (int i = 0; i < 16; i++)
            QCOMPARE(fifo.next(), QByteArray(1, char(0)) + QByteArray(1, char(i)) + QByteArray(32, char(0)));
        iface.openOutput();
        const QByteArray mode = fifo.next();
        QCOMPARE(int(mode.at(1)), 16);
        QCOMPARE(int(mode.at(2)), 2);
        // Only what changed
        QByteArray dmx(512, char(0));
        dmx[40] = char(200);
        iface.outputDMX(dmx);
        QByteArray chunk = fifo.next();
        QCOMPARE(int(chunk.at(1)), 1);
        QCOMPARE(uchar(chunk.at(2 + 8)), uchar(200));
        iface.outputDMX(dmx);
        QVERIFY(fifo.next(50).isEmpty());
        // The closing frame goes out before the interface is closed
        iface.outputDMX(QByteArray(512, char(0)));
        iface.closeOutput();
    }
    QCOMPARE(fifo.next(), QByteArray(1, char(0)) + QByteArray(1, char(1)) + QByteArray(32, char(0)));
    const QByteArray mode = fifo.next();
    QCOMPARE(int(mode.at(1)), 16);
    QCOMPARE(int(mode.at(2)), 0);
#else
    QSKIP("a FIFO for the interface: Linux only");
#endif
}

void HIDRescan_Test::aHungInterfaceHoldsNothingUp()
{
#ifdef Q_OS_LINUX
    FifoInterface fifo;
    QVERIFY(fifo.fd >= 0);
    std::atomic<bool> through { false };
    std::atomic<bool> closed { false };
    std::thread universe([&]() {
        HIDDMXDevice iface(nullptr, 0, QStringLiteral("USB DMX"), fifo.path);
        iface.openOutput();
        for (int i = 1; i <= 1000; i++)         // half a megabyte: more than it holds
            iface.outputDMX(QByteArray(512, char(i & 0x7f)));
        iface.closeOutput();
        through = true;
        while (!closed)
            QThread::msleep(5);
        // ...and closing it doesn't wait for ever either
    });
    const bool inTime = QTest::qWaitFor([&through]() { return through.load(); }, 3000);
    // It answers again: what it gets last is the last frame, whole
    QList<QByteArray> got;
    for (QByteArray report = fifo.next(); !report.isEmpty(); report = fifo.next(300))
        got << report;
    closed = true;
    universe.join();
    QVERIFY2(inTime, "a universe waited for the interface");
    QVERIFY(got.size() > 17);
    QCOMPARE(int(got.last().at(1)), 16);                       // the mode, after it
    for (int i = 0; i < 16; i++)
        QCOMPARE(got.at(got.size() - 17 + i),
                 QByteArray(1, char(0)) + QByteArray(1, char(i)) + QByteArray(32, char(1000 & 0x7f)));
    while (!fifo.next(300).isEmpty()) {}
    // Hung for good: gone in a moment all the same
    QElapsedTimer t;
    t.start();
    {
        HIDDMXDevice iface(nullptr, 0, QStringLiteral("USB DMX"), fifo.path);
        iface.openOutput();
        for (int i = 1; i <= 1000 && t.elapsed() < 1000; i++)
        {
            iface.outputDMX(QByteArray(512, char(i & 0x7f)));
            QThread::usleep(200);
        }
        iface.closeOutput();
        t.start();
    }
    QVERIFY2(t.elapsed() < 3000, qPrintable(QString("%1 ms").arg(t.elapsed())));
    /* It answers after all, when it may be another's already: what was left
       for it is not sent any more, "output off" least of all, and the handle
       is closed. */
    QCOMPARE(fifo.opened(), 2);
    int off = 0;
    for (QByteArray report = fifo.next(); !report.isEmpty(); report = fifo.next(300))
        off += report.at(1) == 16 && report.at(2) == 0;
    QCOMPARE(off, 0);
    QTRY_COMPARE_WITH_TIMEOUT(fifo.opened(), 1, 2000);
#else
    QSKIP("a FIFO for the interface: Linux only");
#endif
}

QTEST_MAIN(HIDRescan_Test)
