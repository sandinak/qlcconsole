/*
  Q Light Controller Plus - Unit test
  dmxusb_test.cpp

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

#include "writehealth.h"
#include "dmxinterface.h"
#include "enttecdmxusbopen.h"
#include "enttecdmxusbpro.h"
#include "dmxusb_test.h"

#include <QMutex>
#include <QElapsedTimer>
#include <QThread>

/* A USB DMX interface that records every write (the widget's thread sends
   on its own). */
class FakeDMXInterface final : public DMXInterface
{
public:
    FakeDMXInterface() : DMXInterface("FAKE0001", "Fake", "Test", 0x0403, 0x6001) {}
    Type type() const override { return libFTDI; }
    QString typeString() const override { return "fake"; }
    bool open() override { m_open = true; return true; }
    bool openByPID(const int) override { m_open = true; return true; }
    bool close() override { m_open = false; return true; }
    bool isOpen() const override { return m_open; }
    bool reset() override { return true; }
    bool setLineProperties() override { return true; }
    bool setBaudRate() override { return true; }
    bool setFlowControl() override { return true; }
    bool setLowLatency(bool) override { return true; }
    bool clearRts() override { return true; }
    bool purgeBuffers() override { return true; }
    bool setBreak(bool) override { return true; }
    bool write(const QByteArray &data) override
    {
        QMutexLocker l(&m_mutex);
        m_writes << data;
        return true;
    }
    QByteArray read(int) override
    {
        QMutexLocker l(&m_mutex);
        return m_reads.isEmpty() ? QByteArray() : m_reads.takeFirst();
    }
    uchar readByte(bool *ok = NULL) override { if (ok) *ok = false; return 0; }

    QList<QByteArray> writes() { QMutexLocker l(&m_mutex); return m_writes; }
    /** What the device sends, one read() each */
    void sends(const QByteArray &bytes) { QMutexLocker l(&m_mutex); m_reads << bytes; }
    bool allRead() { QMutexLocker l(&m_mutex); return m_reads.isEmpty(); }

private:
    bool m_open = false;
    QMutex m_mutex;
    QList<QByteArray> m_writes;
    QList<QByteArray> m_reads;
};

static const int Laser = 14;

/* The DMX value at @p address in the last DMX frame written, or -1.
   @p header: bytes before channel 1 (Open: the start code; Pro: the
   message header and the start code). @p label: the Pro's send-DMX label,
   0 for the Open (every write is a frame). */
static int lastSent(const QList<QByteArray> &writes, int header, char label, int address)
{
    for (int i = writes.size() - 1; i >= 0; --i)
    {
        const QByteArray &w = writes.at(i);
        if (label != 0 && (w.size() < 2 || w.at(1) != label))
            continue;
        if (w.size() <= header + address)
            continue;
        return uchar(w.at(header + address));
    }
    return -1;
}

static bool waitFor(const std::function<bool()> &cond, int ms = 2000)
{
    QElapsedTimer t;
    t.start();
    while (!cond() && t.elapsed() < ms)
        QThread::msleep(2);
    return cond();
}

void DMXUSB_Test::openDmxSendsTheClosingFrameBeforeClosing()
{
    int lost = 0;
    const int trials = 5;
    for (int trial = 0; trial < trials; ++trial)
    {
        FakeDMXInterface *iface = new FakeDMXInterface();
        EnttecDMXUSBOpen widget(iface, 0);
        QVERIFY(widget.open(0, false));

        // Mid-show: the laser on, the frame on the wire.
        QByteArray on(512, char(0));
        on[Laser] = char(255);
        widget.writeUniverse(0, 0, on, true);
        QVERIFY(waitFor([&]() { return lastSent(iface->writes(), 1, 0, Laser) == 255; }));

        // closeLine(): the closing frame, then closeOutput() at once.
        QByteArray closing(512, char(0));
        widget.writeUniverse(0, 0, closing, true);
        widget.close(0, false);

        const int last = lastSent(iface->writes(), 1, 0, Laser);
        if (last != 0)
            ++lost;
        qInfo("Open DMX trial %d: the last frame on the wire has the laser at %d", trial, last);
    }
    QVERIFY2(lost == 0, qPrintable(QString("Enttec Open DMX: the closing frame never reached the wire "
                                           "in %1 of %2 closes -- the laser stays where it was").arg(lost).arg(trials)));
}

void DMXUSB_Test::proSendsTheClosingFrameBeforeClosing()
{
    int lost = 0;
    const int trials = 5;
    for (int trial = 0; trial < trials; ++trial)
    {
        FakeDMXInterface *iface = new FakeDMXInterface();
        EnttecDMXUSBPro widget(iface, 0, 0);
        QVERIFY(widget.open(0, false));

        QByteArray on(512, char(0));
        on[Laser] = char(255);
        // writeUniverse() needs the line open (the thread opens it)
        QVERIFY(waitFor([&]() { return widget.isOpen(); }));
        widget.writeUniverse(0, 0, on, true);
        // Pro message: 0x7E, label 6, len LSB, len MSB, start code, data
        QVERIFY(waitFor([&]() { return lastSent(iface->writes(), 5, char(6), Laser) == 255; }));

        QByteArray closing(512, char(0));
        widget.writeUniverse(0, 0, closing, true);
        widget.close(0, false);

        const int last = lastSent(iface->writes(), 5, char(6), Laser);
        if (last != 0)
            ++lost;
        qInfo("Pro trial %d: the last frame on the wire has the laser at %d", trial, last);
    }
    QVERIFY2(lost == 0, qPrintable(QString("Enttec DMX USB Pro: the closing frame never reached the wire "
                                           "in %1 of %2 closes -- the Pro keeps sending the laser on").arg(lost).arg(trials)));
}

/* Review 12: DMXUSB::rescanWidgets() (any DMX USB hot-plug, the config
   dialog's Refresh) writes each Show-only universe's closing frame to its
   widget, then closes every open line in turn, then deletes the widgets.
   Review 11 took the wait out of the Pro's close() (moved to flush(), which
   only the engine's flushOutput() calls) -- the rescan never calls it. On
   a Pro with two output ports, the port closed first is marked closed at
   once and its thread skips it: the closing frame is never sent, and the
   Pro repeats the last frame it got for as long as it has power. */
void DMXUSB_Test::review12_aRescanSendsTheClosingFrameOnEveryPortOfAPro()
{
    int lost = 0;
    const int trials = 5;
    for (int trial = 0; trial < trials; ++trial)
    {
        FakeDMXInterface *iface = new FakeDMXInterface();
        EnttecDMXUSBPro widget(iface, 0, 0);
        widget.setPortsMapping(QList<int>() << (DMXUSBWidget::DMX | DMXUSBWidget::Output)
                                            << (DMXUSBWidget::DMX | DMXUSBWidget::Output));
        QVERIFY(widget.open(0, false));
        QVERIFY(waitFor([&]() { return widget.isOpen() && widget.openPortsCount() == 1; }));
        QVERIFY(widget.open(1, false));
        QVERIFY(waitFor([&]() { return widget.openPortsCount() == 2; }));

        // Port 1: the laser rig's universe, laser on. Port 2: another universe.
        QByteArray on(512, char(0));
        on[Laser] = char(255);
        QByteArray other(512, char(0));
        other[3] = char(100);
        widget.writeUniverse(0, 0, on, true);
        widget.writeUniverse(1, 1, other, true);
        QVERIFY(waitFor([&]() { return lastSent(iface->writes(), 5, char(6), Laser) == 255; }));

        // rescanWidgets(): the closing frames (Show-only universes only),
        // then every open line closed, in the plugin's universe order.
        QByteArray closing(512, char(0));
        widget.writeUniverse(0, 0, closing, true);
        widget.close(0, false);
        widget.close(1, false);

        const int last = lastSent(iface->writes(), 5, char(6), Laser);
        if (last != 0)
            ++lost;
        qInfo("Pro two ports, trial %d: the last frame on port 1 has the laser at %d", trial, last);
    }
    QVERIFY2(lost == 0, qPrintable(QString("Enttec Pro, two ports: a rescan's closing frame never reached "
                                           "port 1 in %1 of %2 rescans -- the laser stays on").arg(lost).arg(trials)));
}

/* A message from a Pro: 0x7E, label, length (LSB, MSB), data, 0xE7. */
static QByteArray fromPro(char label, const QByteArray &data)
{
    QByteArray m;
    m.append(char(0x7E)).append(label);
    m.append(char(data.size() & 0xFF)).append(char(data.size() >> 8));
    return m.append(data).append(char(0xE7));
}

/* Received DMX (label 5): the status byte, the start code, the slots. */
static QByteArray receivedFrame(char startCode, const QByteArray &slots_)
{
    return fromPro(char(5), QByteArray(1, char(0)) + QByteArray(1, startCode) + slots_);
}

void DMXUSB_Test::whatAPortReceivesIsNeverSentOnAnother()
{
    // An ultraDMX MAX with its first port out and its second in.
    const char port1 = char(100);       // its label for the first port's DMX
    FakeDMXInterface *iface = new FakeDMXInterface();
    EnttecDMXUSBPro widget(iface, 0, 0);
    widget.setPortsMapping(QList<int>() << (DMXUSBWidget::DMX | DMXUSBWidget::Output)
                                        << (DMXUSBWidget::DMX | DMXUSBWidget::Input));
    widget.setDMXKingMode();
    QSignalSpy spy(&widget, SIGNAL(valueChanged(quint32,quint32,quint32,uchar)));
    QVERIFY(widget.open(0, false));
    QVERIFY(waitFor([&]() { return widget.isOpen() && widget.openPortsCount() == 1; }));
    QVERIFY(widget.open(0, true));
    QVERIFY(waitFor([&]() { return widget.openPortsCount() == 2; }));

    // The console: channel 4 up, the laser off.
    QByteArray show(512, char(0));
    show[3] = char(100);
    widget.writeUniverse(0, 0, show, true);
    QVERIFY(waitFor([&]() { return lastSent(iface->writes(), 5, port1, 3) == 100; }));

    // The other desk on the input: the laser's channel up. Heard as input...
    QByteArray other(512, char(0));
    other[Laser] = char(255);
    iface->sends(receivedFrame(0, other));
    QTRY_COMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(2).toUInt(), quint32(Laser));
    QCOMPARE(spy.at(0).at(3).toUInt(), 255U);

    // ...and never sent: some more frames go out as the console has them.
    const int before = iface->writes().size();
    QVERIFY(waitFor([&]() { return iface->writes().size() > before + 3; }));
    QCOMPARE(lastSent(iface->writes(), 5, port1, Laser), 0);
    QCOMPARE(lastSent(iface->writes(), 5, port1, 3), 100);
    widget.close(0, true);
    widget.close(0, false);
}

void DMXUSB_Test::onlyChannelLevelsAreInput()
{
    FakeDMXInterface *iface = new FakeDMXInterface();
    EnttecDMXUSBPro widget(iface, 0, 0);
    QSignalSpy spy(&widget, SIGNAL(valueChanged(quint32,quint32,quint32,uchar)));
    QVERIFY(widget.open(0, true));
    QVERIFY(waitFor([&]() { return widget.openPortsCount() == 1; }));

    // An RDM message on the line (start code CC), and packets too short for DMX.
    iface->sends(receivedFrame(char(0xCC), QByteArray::fromHex("0118ffffffffffff454e00000001")));
    iface->sends(fromPro(char(5), QByteArray()));
    iface->sends(fromPro(char(5), QByteArray(1, char(0))));
    // Then a DMX frame: channel 2 at 7.
    iface->sends(receivedFrame(0, QByteArray::fromHex("0007")));
    QTRY_VERIFY(spy.count() > 0);
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(2).toUInt(), 1U);
    QCOMPARE(spy.at(0).at(3).toUInt(), 7U);
    widget.close(0, true);
}

void DMXUSB_Test::bytesThatAreNoMessageAreNotKept()
{
    FakeDMXInterface *iface = new FakeDMXInterface();
    EnttecDMXUSBPro widget(iface, 0, 0);
    QByteArray payload;
    bool midi = false;
    for (int i = 0; i < 100; ++i)
        iface->sends(QByteArray(600, char(0x41)));
    while (!iface->allRead())
        QCOMPARE(widget.readData(payload, midi), 0);
    QCOMPARE(int(widget.m_readBuffer.size()), 0);

    // Noise, then a frame cut in two: heard whole, the noise gone.
    const QByteArray frame = receivedFrame(0, QByteArray::fromHex("0102"));
    iface->sends(QByteArray(50, char(0x41)) + frame.left(4));
    QCOMPARE(widget.readData(payload, midi), 0);
    QCOMPARE(widget.m_readBuffer, frame.left(4));
    iface->sends(frame.mid(4));
    QCOMPARE(widget.readData(payload, midi), 2);
    QCOMPARE(payload, QByteArray::fromHex("0102"));
}

void DMXUSB_Test::midiIsHeardHoweverItIsCut()
{
    FakeDMXInterface *iface = new FakeDMXInterface();
    EnttecDMXUSBPro widget(iface, 0, 0);
    QSignalSpy spy(&widget, SIGNAL(valueChanged(quint32,quint32,quint32,uchar)));
    auto heard = [&](const QList<QByteArray> &packets) {
        spy.clear();
        for (const QByteArray &p : packets)
            widget.receiveMidi(p);
        QStringList out;
        for (const QList<QVariant> &v : spy)
            out << QStringLiteral("%1=%2").arg(v.at(2).toUInt()).arg(v.at(3).toUInt());
        return out.join(QLatin1Char(' '));
    };
    const QString notes = heard({ QByteArray::fromHex("903c7f"), QByteArray::fromHex("903e7f") });
    QCOMPARE(notes, QStringLiteral("188=255 190=255"));
    // The second note under the first one's status byte
    QCOMPARE(heard({ QByteArray::fromHex("903c7f3e7f") }), notes);
    // Cut at every byte
    QCOMPARE(heard({ QByteArray::fromHex("90"), QByteArray::fromHex("3c"), QByteArray::fromHex("7f3e"),
                     QByteArray::fromHex("7f") }), notes);
    // A SysEx before, one never ended
    QCOMPARE(heard({ QByteArray::fromHex("f0002033f7903c7f3e7f") }), notes);
    QCOMPARE(heard({ QByteArray::fromHex("f00020903c7f3e7f") }), notes);
    // A clock byte before a note and in its middle: both heard
    const QString clock = heard({ QByteArray::fromHex("f8") });
    QVERIFY(!clock.isEmpty());
    QCOMPARE(heard({ QByteArray::fromHex("f8903cf87f") }), clock + QLatin1Char(' ') + clock + QStringLiteral(" 188=255"));
    // Half a message at the end is no message
    QCOMPARE(heard({ QByteArray::fromHex("903c") }), QString());
}

/* 44 frames a second: one write every 23 ms. */
static const qint64 Frame = 23;

void DMXUSB_Test::aWidgetThatStopsTakingDataIsAProblem()
{
    WriteHealth h;
    qint64 t = 0;
    for (; t < 2000; t += Frame)
        QVERIFY(!h.record(true, t));
    QVERIFY(h.problem().isEmpty());

    // Unplugged: every write refused from here on.
    int changes = 0;
    const qint64 pulled = t;
    for (; t < pulled + 3000; t += Frame)
        changes += h.record(false, t) ? 1 : 0;
    QCOMPARE(changes, 1);
    QVERIFY(h.isFailing());
    QVERIFY2(h.problem().startsWith("not taking data since "), qPrintable(h.problem()));
}

void DMXUSB_Test::aFewLostFramesAreNot()
{
    WriteHealth h;
    qint64 t = 0;
    for (int i = 0; i < 200; i++, t += Frame)
        QVERIFY(!h.record(i % 50 != 7 && i % 50 != 8, t));    // two refused now and then
    QVERIFY(!h.isFailing());
    QVERIFY(h.problem().isEmpty());
}

void DMXUSB_Test::itClearsOnceWritesHaveGoneThroughAWhile()
{
    WriteHealth h;
    qint64 t = 0;
    for (; t <= WriteHealth::FailAfterMs + Frame; t += Frame)
        h.record(false, t);
    QVERIFY(h.isFailing());

    // Plugged back in: a moment of writes is not enough, a while is.
    const qint64 back = t;
    int changes = 0;
    for (; t < back + WriteHealth::RecoverAfterMs - Frame; t += Frame)
        changes += h.record(true, t) ? 1 : 0;
    QCOMPARE(changes, 0);
    QVERIFY(h.isFailing());
    // A refused write in that while starts it again.
    h.record(false, t);
    t += Frame;
    const qint64 again = t;
    for (; t < again + WriteHealth::RecoverAfterMs + Frame; t += Frame)
        changes += h.record(true, t) ? 1 : 0;
    QCOMPARE(changes, 1);
    QVERIFY(!h.isFailing());
    QVERIFY(h.problem().isEmpty());
}

/* A name of 128 bytes or more: its length has the top bit set. */
void DMXUSB_Test::aLongReplyIsReadWhole()
{
    const char label = 77;
    const QByteArray name(200, 'n');
    auto reply = [](char kind, const QByteArray &body) {
        QByteArray b;
        b.append(char(0x7E)).append(kind).append(char(body.size() & 0xFF)).append(char(body.size() >> 8));
        return b + body + char(0xE7);
    };
    FakeDMXInterface io;
    io.sends(reply(label, name).left(90));
    io.sends(reply(label, name).mid(90));
    QByteArray got;
    QVERIFY(EnttecDMXUSBPro::readResponse(&io, label, got));
    QCOMPARE(got, name);

    // Another reply first is passed over.
    io.sends(reply(5, name) + reply(label, "DMXking"));
    QVERIFY(EnttecDMXUSBPro::readResponse(&io, label, got));
    QCOMPARE(got, QByteArray("DMXking"));
}

QTEST_GUILESS_MAIN(DMXUSB_Test)
