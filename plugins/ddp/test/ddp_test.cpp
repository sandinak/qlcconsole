/*
  Q Light Controller Plus
  ddp_test.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QUdpSocket>
#include <QNetworkDatagram>
#include <QHostAddress>
#include <QtTest>
#include <climits>
#include <QRegularExpression>
#include <functional>
#include "../../../engine/test/common/stdprelude.h"

#include "ddp_test.h"
#define private public
#include "ddpplugin.h"
#undef private

namespace
{
    /** A stand-in device: what arrived on its port. */
    struct Listener
    {
        QUdpSocket socket;
        QList<QByteArray> packets;

        Listener()
        {
            socket.bind(QHostAddress::LocalHost, 0);
            // Room for a long string's frame (Windows keeps 64 KB by default).
            socket.setSocketOption(QAbstractSocket::ReceiveBufferSizeSocketOption, 1 << 20);
        }
        int port() const { return socket.localPort(); }
        /** What arrived within @p ms: for "nothing was sent" (it waits
         *  the whole time). Always looks at least once, and once more at
         *  the end, so a test starved of the CPU past @p ms still reads what
         *  the kernel already holds. */
        QList<QByteArray> take(int ms)
        {
            return gather(INT_MAX, ms);
        }
        /** The @p n packets a frame is sent as: waited for until they have
         *  all come, or @p ms (a loaded gate host, nice'd, can keep this
         *  process off the CPU for far longer than a packet takes). */
        QList<QByteArray> takeFrame(int n = 1, int ms = 5000)
        {
            return gather(n, ms);
        }

    private:
        QList<QByteArray> gather(int n, int ms)
        {
            QElapsedTimer t;
            t.start();
            for (;;)
            {
                while (socket.hasPendingDatagrams())
                    packets << socket.receiveDatagram().data();
                if (packets.size() >= n || t.elapsed() >= ms)
                    break;
                socket.waitForReadyRead(qBound(1, int(ms - t.elapsed()), 50));
            }
            // Anything that came in the last moment -- and, for a frame, a
            // packet too many, which the test is there to see.
            if (n != INT_MAX && packets.size() >= n)
                socket.waitForReadyRead(30);
            while (socket.hasPendingDatagrams())
                packets << socket.receiveDatagram().data();
            QList<QByteArray> out = packets;
            packets.clear();
            return out;
        }
    };

    quint32 offsetOf(const QByteArray &p)
    {
        return (quint32(quint8(p[4])) << 24) | (quint32(quint8(p[5])) << 16)
               | (quint32(quint8(p[6])) << 8) | quint32(quint8(p[7]));
    }
    int lengthOf(const QByteArray &p) { return (quint8(p[8]) << 8) | quint8(p[9]); }
    bool pushed(const QByteArray &p) { return (quint8(p[0]) & 0x01) != 0; }

    QByteArray universeOf(int size, char base)
    {
        QByteArray d(size, char(0));
        for (int i = 0; i < size; ++i)
            d[i] = char(base + i);
        return d;
    }

    void aim(DdpPlugin &p, quint32 uni, const QString &ip, int offset, int channels = 0,
             int address = 1, int pixel = 3)
    {
        p.openOutput(0, uni);
        p.setParameter(uni, 0, QLCIOPlugin::Output, DDP_OUTPUTIP, ip);
        p.setParameter(uni, 0, QLCIOPlugin::Output, DDP_OFFSET, offset);
        if (channels > 0)
            p.setParameter(uni, 0, QLCIOPlugin::Output, DDP_CHANNELS, channels);
        if (address != 1)
            p.setParameter(uni, 0, QLCIOPlugin::Output, DDP_ADDRESS, address);
        if (pixel != 3)
            p.setParameter(uni, 0, QLCIOPlugin::Output, DDP_PIXEL, pixel);
    }

    /** The @p n packets of the frame @p send writes, sent as the engine
     *  sends a look: every frame. Loopback on a loaded gate host can drop a
     *  datagram the OS took (a full input queue; a refused one the plugin
     *  says itself), and the engine's next frame carries the same look: so
     *  at most twice more, each round said in the log. @p send is told the
     *  round (0 first) and writes changed data only in round 0; a later
     *  round goes as a keep-alive would. @p rounds: how many it took. What a
     *  test is about is how the frame is made, checked on the one that came. */
    QList<QByteArray> sentFrame(DdpPlugin &p, Listener &dev, const std::function<void(int round)> &send,
                                int n = 1, int *rounds = nullptr)
    {
        send(0);
        QList<QByteArray> got = dev.takeFrame(n);
        const int keepAlive = p.m_keepAliveMs;
        int round = 1;
        for (; got.size() < n && round <= 2; ++round)
        {
            qInfo().noquote() << QStringLiteral("frame round %1: %2 of %3 packets came, %4 sends refused")
                                     .arg(round).arg(got.size()).arg(n).arg(p.sendFailures("127.0.0.1"));
            p.setKeepAlive(1);                       // the same frame goes again
            QTest::qWait(5);
            send(round);
            got = dev.takeFrame(n);
        }
        p.m_keepAliveMs = keepAlive;
        if (rounds != nullptr)
            *rounds = round - 1;
        return got;
    }
}

void Ddp_Test::itIsANetworkOutputWithTargets()
{
    DdpPlugin p;
    p.init();
    QCOMPARE(p.name(), QString("DDP"));
    QVERIFY(p.capabilities() & QLCIOPlugin::Output);
    QVERIFY(p.supportsOutputTargets());
    QVERIFY(p.isNetworkDmxOutput());
    QCOMPARE(p.outputs().size(), 1);
    QVERIFY(p.openOutput(0, 0));
    QVERIFY(!p.openOutput(1, 0));
}

void Ddp_Test::thePacketHeaderIsDdps()
{
    const QByteArray data("\x01\x02\x03\x04\x05\x06", 6);
    QByteArray pk = DdpPlugin::packet(data, 0x01020304, 3, 7, true);
    QCOMPARE(pk.size(), 16);
    QCOMPARE(quint8(pk[0]), quint8(0x41));      // version 1, push
    QCOMPARE(quint8(pk[1]), quint8(7));
    QCOMPARE(quint8(pk[2]), quint8(0x0B));      // RGB, 8 bit
    QCOMPARE(quint8(pk[3]), quint8(1));         // the display
    QCOMPARE(offsetOf(pk), quint32(0x01020304));
    QCOMPARE(lengthOf(pk), 6);
    QCOMPARE(pk.mid(10), data);

    pk = DdpPlugin::packet(data, 0, 4, 1, false);
    QCOMPARE(quint8(pk[0]), quint8(0x40));
    QCOMPARE(quint8(pk[2]), quint8(0x1B));      // RGBW, 8 bit
}

void Ddp_Test::oneUniverseGoesAsOneFrameWithPush()
{
    Listener dev;
    DdpPlugin p;
    p.init();
    p.setPort(dev.port());
    // 10 LEDs from channel 4 of the universe.
    aim(p, 0, "127.0.0.1", 0, 30, 4);

    const QByteArray uni = universeOf(512, 1);
    int rounds = 0;
    const QList<QByteArray> got = sentFrame(p, dev, [&](int r) { p.writeUniverse(0, 0, uni, r == 0); }, 1, &rounds);
    QCOMPARE(got.size(), 1);
    QVERIFY(pushed(got.first()));
    QCOMPARE(offsetOf(got.first()), quint32(0));
    QCOMPARE(lengthOf(got.first()), 30);
    QCOMPARE(got.first().mid(10), uni.mid(3, 30));
    QCOMPARE(p.framesSent("127.0.0.1"), 1 + rounds);
}

void Ddp_Test::severalUniversesAreOneRunSentWhenAllHaveCome()
{
    Listener dev;
    DdpPlugin p;
    p.init();
    p.setPort(dev.port());
    // 1,000 RGB LEDs = 3,000 channels: five full universes and 440 bytes.
    for (int k = 0; k < 6; ++k)
        aim(p, quint32(10 + k), "127.0.0.1", k * 512, k == 5 ? 3000 - 5 * 512 : 0);

    QByteArray whole;
    for (int k = 0; k < 6; ++k)
    {
        const QByteArray u = universeOf(512, char(k * 7));
        whole += k == 5 ? u.left(3000 - 5 * 512) : u;
        p.writeUniverse(quint32(10 + k), 0, u, true);
        if (k < 5)
            QVERIFY2(dev.take(60).isEmpty(), "nothing before the last universe came");
    }
    // The last universe sent it; a lost packet's round writes them all again.
    const QList<QByteArray> got = sentFrame(p, dev, [&](int r) {
        for (int k = (r == 0 ? 6 : 0); k < 6; ++k)
            p.writeUniverse(quint32(10 + k), 0, universeOf(512, char(k * 7)), false);
    }, 3);
    // 3,000 bytes in 1,440-byte packets: 1,440 + 1,440 + 120.
    QCOMPARE(got.size(), 3);
    QByteArray joined;
    for (int i = 0; i < got.size(); ++i)
    {
        QCOMPARE(offsetOf(got.at(i)), quint32(i * 1440));
        QCOMPARE(lengthOf(got.at(i)) % 3, 0);      // whole LEDs in each
        QCOMPARE(pushed(got.at(i)), i == got.size() - 1);
        QCOMPARE(got.at(i).at(1), got.first().at(1));   // one sequence number a frame
        joined += got.at(i).mid(10);
    }
    QCOMPARE(joined, whole);
}

void Ddp_Test::rgbwIsSaidInTheDataType()
{
    Listener dev;
    DdpPlugin p;
    p.init();
    p.setPort(dev.port());
    aim(p, 0, "127.0.0.1", 0, 0, 1, 4);
    aim(p, 1, "127.0.0.1", 512, 0, 1, 4);
    aim(p, 2, "127.0.0.1", 1024, 0, 1, 4);
    aim(p, 3, "127.0.0.1", 1536, 64, 1, 4);   // 400 RGBW LEDs = 1,600 channels
    const QList<QByteArray> got = sentFrame(p, dev, [&](int r) {
        for (quint32 u = 0; u < 4; ++u)
            p.writeUniverse(u, 0, universeOf(512, char(u)), r == 0);
    }, 2);
    QCOMPARE(got.size(), 2);
    QCOMPARE(lengthOf(got.at(0)), 1440);        // 360 LEDs
    QCOMPARE(lengthOf(got.at(1)), 160);
    for (const QByteArray &pk : got)
        QCOMPARE(quint8(pk[2]), quint8(0x1B));
}

void Ddp_Test::anUnchangedFrameGoesOnlyAsAKeepAlive()
{
    Listener dev;
    DdpPlugin p;
    p.init();
    p.setPort(dev.port());
    p.setKeepAlive(1000);
    aim(p, 0, "127.0.0.1", 0, 30);
    const QByteArray uni = universeOf(512, 9);

    int rounds = 0;
    QCOMPARE(sentFrame(p, dev, [&](int r) { p.writeUniverse(0, 0, uni, r == 0); }, 1, &rounds).size(), 1);
    // The engine writes every frame; the look holds.
    for (int i = 0; i < 5; ++i)
        p.writeUniverse(0, 0, uni, false);
    QVERIFY(dev.take(60).isEmpty());
    QCOMPARE(p.framesSent("127.0.0.1"), 1 + rounds);

    // A channel past the device's window changing is not a change to it.
    QByteArray other = uni;
    other[200] = char(0x55);
    p.writeUniverse(0, 0, other, true);
    QVERIFY(dev.take(60).isEmpty());

    QTest::qWait(1050);
    QCOMPARE(sentFrame(p, dev, [&](int) { p.writeUniverse(0, 0, uni, false); }).size(), 1);   // the keep-alive

    QByteArray changed = uni;
    changed[5] = char(0x7F);
    const QList<QByteArray> got = sentFrame(p, dev, [&](int r) { p.writeUniverse(0, 0, changed, r == 0); });
    QCOMPARE(got.size(), 1);                // a change goes at once
    QCOMPARE(got.first().at(10 + 5), char(0x7F));
}

void Ddp_Test::theKeepAliveDoesNotReadTheWallClock()
{
    /* A Mac back on Wi-Fi has its time set, back as well as forward. Timed
       by the wall clock, a held look then went without its keep-alive for as
       long as the step back, and WLED went to its own effect after 2.5 s. */
    Listener dev;
    DdpPlugin p;
    p.init();
    p.setPort(dev.port());
    aim(p, 0, "127.0.0.1", 0, 30);
    QCOMPARE(sentFrame(p, dev, [&](int r) { p.writeUniverse(0, 0, universeOf(512, 9), r == 0); }).size(), 1);
    // Counted from when the plugin started: seconds, not since 1970.
    const qint64 at = p.m_devices.value(QStringLiteral("127.0.0.1")).sentAt;
    QVERIFY2(at >= 0 && at < 3600 * 1000, qPrintable(QString::number(at)));
}

void Ddp_Test::aLateUniverseDoesNotHoldUpTheFrame()
{
    Listener dev;
    DdpPlugin p;
    p.init();
    p.setPort(dev.port());
    aim(p, 0, "127.0.0.1", 0);
    aim(p, 1, "127.0.0.1", 512, 88);

    p.writeUniverse(0, 0, universeOf(512, 1), true);
    QVERIFY(dev.take(60).isEmpty());
    /* Universe 1 never comes: the next frame of universe 0 sends this one.
       Again if it was lost: each round's write sends the one before it. */
    int rounds = 0;
    const QList<QByteArray> got = sentFrame(p, dev, [&](int r) {
        p.writeUniverse(0, 0, universeOf(512, char(2 + r)), true);
    }, 1, &rounds);
    QCOMPARE(got.size(), 1);
    QCOMPARE(lengthOf(got.first()), 600);
    QCOMPARE(got.first().mid(10, 512), universeOf(512, char(1 + rounds)));
    QCOMPARE(got.first().mid(10 + 512), QByteArray(88, char(0)));
}

void Ddp_Test::twoDevicesAreSentApart()
{
    Listener dev;
    DdpPlugin p;
    p.init();
    p.setPort(dev.port());
    aim(p, 0, "127.0.0.1", 0, 30);
    aim(p, 1, "127.0.0.2", 0, 30);     // another device: never waited for by the first

    int rounds = 0;
    const QList<QByteArray> got = sentFrame(p, dev, [&](int r) { p.writeUniverse(0, 0, universeOf(512, 3), r == 0); },
                                            1, &rounds);
    QCOMPARE(got.size(), 1);
    QCOMPARE(got.first().mid(10), universeOf(512, 3).left(30));
    QCOMPARE(p.framesSent("127.0.0.1"), 1 + rounds);
    QCOMPARE(p.framesSent("127.0.0.2"), 0);
}

void Ddp_Test::aRefusedSendIsSaidAndGoesAgain()
{
    Listener dev;
    DdpPlugin p;
    p.init();
    p.setPort(dev.port());
    /* A datagram no OS will send: one packet of 65,512 data bytes, past
       UDP's 65,507 (a send to port 0 went out on Windows, and one to IPv6
       from the IPv4 socket on Linux). */
    aim(p, 0, "127.0.0.1", 65000, 512);
    p.m_packetData = 1 << 16;
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("^\\[DDP\\] a frame to 127\\.0\\.0\\.1:\\d+ was not sent \\(1 so far\\)"));
    p.writeUniverse(0, 0, universeOf(512, 4), true);
    QCOMPARE(p.sendFailures("127.0.0.1"), 1);
    QCOMPARE(p.framesSent("127.0.0.1"), 0);             // not taken as sent
    QVERIFY(dev.take(60).isEmpty());

    // The same look, nothing changed: it goes with the next write (not held
    // back as a keep-alive), and the refusal isn't said again every frame.
    p.m_packetData = DdpPlugin::maxDataPerPacket;
    int rounds = 0;
    const QList<QByteArray> got = sentFrame(p, dev, [&](int) { p.writeUniverse(0, 0, universeOf(512, 4), false); },
                                            46, &rounds);    // 65,512 bytes in 1,440s
    QCOMPARE(got.size(), 46);
    QCOMPARE(p.sendFailures("127.0.0.1"), 1);
    QCOMPARE(p.framesSent("127.0.0.1"), 1 + rounds);
    QCOMPARE(got.last().right(512), universeOf(512, 4));
}

void Ddp_Test::noIpSendsNothingAndSaysSo()
{
    Listener dev;
    DdpPlugin p;
    p.init();
    p.setPort(dev.port());
    p.openOutput(0, 0);
    QCOMPARE(p.outputProblems(0, 0).size(), 1);
    p.writeUniverse(0, 0, universeOf(512, 1), true);
    QVERIFY(dev.take(60).isEmpty());
    p.setParameter(0, 0, QLCIOPlugin::Output, DDP_OUTPUTIP, "127.0.0.1");
    QVERIFY(p.outputProblems(0, 0).isEmpty());
    QVERIFY(p.outputInfo(0).contains("127.0.0.1"));
}

QTEST_MAIN(Ddp_Test)
