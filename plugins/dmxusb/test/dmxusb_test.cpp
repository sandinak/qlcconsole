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
#include "stageprofi.h"
#include "usbdmxlegacy.h"
#include "vinceusbdmx512.h"
#include "dmxusb_test.h"

#include <QMutex>
#include <QElapsedTimer>
#include <QThread>
#include <atomic>
#include <functional>
#include <memory>
#include <thread>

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

/* A USB Pro that answers Get Widget Parameters (label 3) with its firmware
   version, as a real one does: 7E 03 05 00 <fw LSB> <fw MSB> <break> <MAB>
   <rate> E7. Everything else gets no answer. */
class FakeProInterface final : public DMXInterface
{
public:
    FakeProInterface(const QString &name, const QString &vendor, quint16 firmware)
        : DMXInterface("EN000001", name, vendor, 0x0403, 0x6001), m_firmware(firmware) {}
    /** What was already waiting to be read when the question was asked */
    static QByteArray s_queuedBefore;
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
        if (data.size() > 1 && data.at(1) == char(3))
        {
            m_pending = s_queuedBefore + QByteArray::fromHex("7e030500");
            m_pending.append(char(m_firmware & 0xFF)).append(char(m_firmware >> 8));
            m_pending.append(QByteArray::fromHex("090128e7"));
        }
        return true;
    }
    QByteArray read(int) override { QMutexLocker l(&m_mutex); QByteArray r = m_pending; m_pending.clear(); return r; }
    uchar readByte(bool *ok = NULL) override { if (ok) *ok = false; return 0; }

private:
    bool m_open = false;
    quint16 m_firmware;
    QMutex m_mutex;
    QByteArray m_pending;
};

QByteArray FakeProInterface::s_queuedBefore;

/* A widget whose device misbehaves as hardware does: slow to open, pulled
   out mid-show, input arriving in pieces. What it reads is queued with
   feed(), one read at a time. */
class FakeUnrulyInterface final : public DMXInterface
{
public:
    FakeUnrulyInterface(Type type = libFTDI) : DMXInterface("FAKE0002", "Fake", "Test", 0x0403, 0x6001), m_type(type) {}
    Type type() const override { return m_type; }
    QString typeString() const override { return "fake"; }
    bool open() override { m_opening = true; QThread::msleep(m_openMs); m_open = true; return true; }
    bool openByPID(const int) override { return open(); }
    bool close() override { m_open = false; return true; }
    bool isOpen() const override { return m_open; }
    bool reset() override { return true; }
    bool setLineProperties() override { return true; }
    bool setBaudRate() override { return true; }
    bool setFlowControl() override { return true; }
    bool setLowLatency(bool) override { return true; }
    bool clearRts() override { return true; }
    bool purgeBuffers() override { return true; }
    bool setBreak(bool) override { return !m_pulled; }
    bool write(const QByteArray &data) override
    {
        if (m_pulled)
            return false;
        QMutexLocker l(&m_mutex);
        m_writes << data;
        return true;
    }
    QByteArray read(int) override
    {
        QMutexLocker l(&m_mutex);
        return m_input.isEmpty() ? QByteArray() : m_input.takeFirst();
    }
    uchar readByte(bool *ok = NULL) override { if (ok) *ok = false; return 0; }

    QList<QByteArray> writes() { QMutexLocker l(&m_mutex); return m_writes; }
    void feed(const QByteArray &data) { QMutexLocker l(&m_mutex); m_input << data; }
    bool allRead() { QMutexLocker l(&m_mutex); return m_input.isEmpty(); }

    std::atomic<int> m_openMs { 0 };
    std::atomic<bool> m_opening { false };
    std::atomic<bool> m_pulled { false };

private:
    const Type m_type;
    std::atomic<bool> m_open { false };
    QMutex m_mutex;
    QList<QByteArray> m_writes;
    QList<QByteArray> m_input;
};

/* A received DMX frame as the Pro hands it over: 7E 05 <len LSB> <len MSB>
   <status> <start code> <channels> E7. */
static QByteArray receivedDmx(const QByteArray &channels)
{
    const int len = channels.size() + 2;
    QByteArray p = QByteArray::fromHex("7e05");
    p.append(char(len & 0xFF)).append(char(len >> 8)).append(char(0)).append(char(0));
    return p.append(channels).append(char(0xE7));
}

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

/* Enttec's DMX-only firmware for the USB Pro (1.44 on the bench Pro,
   2026-12-22) takes every message but Send RDM (label 7) and Send RDM
   Discovery Request (label 11): a search gets no answer at all, not even
   the RDM timeout. The widget reads its firmware and says so. */
void DMXUSB_Test::aProOnDmxOnlyFirmwareSaysRdmCannotWork()
{
    EnttecDMXUSBPro pro(new FakeProInterface("DMX USB PRO", "ENTTEC", 0x012C), 0, 0);
    QCOMPARE(pro.firmwareVersion(), quint16(0x012C));
    QCOMPARE(EnttecDMXUSBPro::firmwareText(pro.firmwareVersion()), QString("1.44"));
    QVERIFY(pro.dmxOnlyFirmware());
    const QString why = static_cast<DMXUSBWidget &>(pro).rdmProblem();
    QVERIFY2(why.contains("DMX-only firmware (1.44)"), qPrintable(why));
    QVERIFY2(why.contains("EMU"), qPrintable(why));
}

/* The DMX/RDM firmware (2.4): nothing against RDM */
void DMXUSB_Test::aProOnDmxRdmFirmwareHasNothingAgainstRdm()
{
    EnttecDMXUSBPro pro(new FakeProInterface("DMX USB PRO", "ENTTEC", 0x0204), 0, 0);
    QCOMPARE(EnttecDMXUSBPro::firmwareText(pro.firmwareVersion()), QString("2.04"));
    QVERIFY(!pro.dmxOnlyFirmware());
    QVERIFY(static_cast<DMXUSBWidget &>(pro).rdmProblem().isEmpty());
}

/* Enttec's numbers are Enttec's: a Pro Mk2, a DMXKing, another maker's
   Pro-protocol widget, or a Pro that didn't say, are not judged by them */
void DMXUSB_Test::otherProStyleWidgetsAreNotJudgedByEnttecsNumbers()
{
    EnttecDMXUSBPro mk2(new FakeProInterface("DMX USB PRO MK2", "ENTTEC", 0x012C), 0, 0);
    QVERIFY(mk2.rdmProblem().isEmpty());
    EnttecDMXUSBPro king(new FakeProInterface("ultraDMX Micro", "DMXking.com", 0x012C), 0, 0);
    king.setDMXKingMode();
    QVERIFY(king.rdmProblem().isEmpty());
    EnttecDMXUSBPro other(new FakeProInterface("USB-DMX512 PRO", "Someone", 0x012C), 0, 0);
    QVERIFY(other.rdmProblem().isEmpty());
    EnttecDMXUSBPro silent(new FakeDMXInterface(), 0, 0);
    QCOMPARE(silent.firmwareVersion(), quint16(0));
    QVERIFY(silent.rdmProblem().isEmpty());
}

/* A Pro in use as an input has DMX packets waiting when it is asked for its
   firmware. One of 128-255 bytes has a length byte over 0x7F. */
void DMXUSB_Test::aProsAnswerIsFoundBehindQueuedInput()
{
    FakeProInterface::s_queuedBefore = receivedDmx(QByteArray(150, char(9)));
    EnttecDMXUSBPro pro(new FakeProInterface("DMX USB PRO", "ENTTEC", 0x012C), 0, 0);
    FakeProInterface::s_queuedBefore.clear();
    QCOMPARE(EnttecDMXUSBPro::firmwareText(pro.firmwareVersion()), QString("1.44"));

    // Only other packets, never the answer: that is no answer.
    FakeUnrulyInterface iface;
    for (int i = 0; i < 10; i++)
        iface.feed(receivedDmx(QByteArray(24, char(9))));
    QByteArray payload;
    QVERIFY(!EnttecDMXUSBPro::readResponse(&iface, char(3), payload));
}

void DMXUSB_Test::anUnpluggedOpenDmxIsAProblem()
{
    FakeUnrulyInterface *iface = new FakeUnrulyInterface();
    EnttecDMXUSBOpen widget(iface, 0);
    std::atomic<int> told { 0 };
    widget.setProblemNotifier([&told]() { told++; });
    QVERIFY(widget.open(0, false));
    QVERIFY(waitFor([&]() { return !iface->writes().isEmpty(); }));
    QVERIFY(widget.writeProblem().isEmpty());

    iface->m_pulled = true;
    QVERIFY2(waitFor([&]() { return told.load() > 0; }, 4 * WriteHealth::FailAfterMs),
             "an unplugged Open DMX never said it stopped sending");
    QVERIFY(!widget.writeProblem().isEmpty());
}

/* Closes line 0 of @p widget from a thread of its own: a close() that never
   returns fails the test instead of hanging it. Then @p widget is leaked:
   deleting it would hang as well. */
static bool closeReturns(DMXUSBWidget *widget)
{
    auto closed = std::make_shared<std::atomic<bool>>(false);
    std::thread([widget, closed]() { widget->close(0, false); *closed = true; }).detach();
    return waitFor([&]() { return closed->load(); }, 5000);
}

/* On the serial driver the Open DMX is opened by its own thread. A re-patch
   or a rescan closing it meanwhile waited for good: the app hung. */
void DMXUSB_Test::openDmxClosedWhileItOpensStops()
{
    FakeUnrulyInterface *iface = new FakeUnrulyInterface(DMXInterface::QtSerial);
    iface->m_openMs = 60;
    EnttecDMXUSBOpen *widget = new EnttecDMXUSBOpen(iface, 0);
    QVERIFY(widget->open(0, false));
    QVERIFY(waitFor([&]() { return iface->m_opening.load(); }));
    QVERIFY2(closeReturns(widget), "close() never returned");
    QVERIFY(widget->isFinished());
    QVERIFY(!widget->isOpen());
    delete widget;
}

struct WidgetKind
{
    const char *name;
    DMXInterface::Type driver;
    std::function<DMXUSBWidget *(DMXInterface *, quint32)> make;
};

/* Every output widget that talks through a DMXInterface but the Pro. */
static QList<WidgetKind> widgetKinds()
{
    return {
        { "Open DMX", DMXInterface::libFTDI, [](DMXInterface *i, quint32 l) { return new EnttecDMXUSBOpen(i, l); } },
        { "Open DMX, serial driver", DMXInterface::QtSerial, [](DMXInterface *i, quint32 l) { return new EnttecDMXUSBOpen(i, l); } },
        { "Vince USB-DMX512", DMXInterface::libFTDI, [](DMXInterface *i, quint32 l) { return new VinceUSBDMX512(i, l); } },
        { "DMX4ALL Stageprofi", DMXInterface::libFTDI, [](DMXInterface *i, quint32 l) { return new Stageprofi(i, l); } },
        { "usbdmx.com", DMXInterface::libFTDI, [](DMXInterface *i, quint32 l) { return new UsbdmxLegacy(i, l); } }
    };
}

void DMXUSB_Test::everyWidgetClosedRightAfterOpeningStops()
{
    for (const WidgetKind &kind : widgetKinds())
    {
        for (int i = 0; i < 20; i++)
        {
            FakeUnrulyInterface *iface = new FakeUnrulyInterface(kind.driver);
            DMXUSBWidget *widget = kind.make(iface, 0);
            QVERIFY2(widget->open(0, false), kind.name);
            QVERIFY2(closeReturns(widget), kind.name);
            QVERIFY2(!widget->isOpen(), kind.name);
            delete widget;
        }
    }
}

/* Two dongles: the second is on output line 2 (1 here). It opened line 0,
   which isn't its own, and so never sent. */
void DMXUSB_Test::everyWidgetSendsOnASecondLine()
{
    for (const WidgetKind &kind : widgetKinds())
    {
        FakeUnrulyInterface *iface = new FakeUnrulyInterface(kind.driver);
        std::unique_ptr<DMXUSBWidget> widget(kind.make(iface, 1));
        QVERIFY2(widget->open(1, false), kind.name);
        QVERIFY2(waitFor([&]() { return widget->isOpen(); }), kind.name);
        QByteArray on(512, char(0));
        on[Laser] = char(0xC5);
        QVERIFY2(widget->writeUniverse(1, 1, on, true), kind.name);
        QVERIFY2(waitFor([&]() {
            const QList<QByteArray> sent = iface->writes();
            return std::any_of(sent.begin(), sent.end(), [](const QByteArray &w) { return w.contains(char(0xC5)); });
        }), kind.name);
        QVERIFY2(widget->close(1, false), kind.name);
        QVERIFY2(!widget->isOpen(), kind.name);
    }
}

/* The Pro opens its device in its thread too. Closed before the thread got
   to it, the line was opened after all, and stayed so. */
void DMXUSB_Test::aProClosedWhileItOpensStops()
{
    for (int openMs : { 0, 60 })
    {
        FakeUnrulyInterface *iface = new FakeUnrulyInterface();
        std::unique_ptr<EnttecDMXUSBPro> widget(new EnttecDMXUSBPro(iface, 0, 0));
        iface->m_openMs = openMs;
        iface->m_opening = false;
        QVERIFY(widget->open(0, false));
        if (openMs > 0)
            QVERIFY(waitFor([&]() { return iface->m_opening.load(); }));
        widget->close(0, false);
        QVERIFY2(widget->isFinished(), qPrintable(QString("still running (open takes %1 ms)").arg(openMs)));
        QVERIFY(!widget->isOpen());
        QCOMPARE(widget->openPortsCount(), 0);
    }
}

/* Closed and opened again at once (a re-patch to the same line): it sends. */
void DMXUSB_Test::aProReopenedAtOnceSends()
{
    FakeUnrulyInterface *iface = new FakeUnrulyInterface();
    EnttecDMXUSBPro widget(iface, 0, 0);
    QVERIFY(widget.open(0, false));
    widget.close(0, false);
    QVERIFY(widget.open(0, false));
    QVERIFY(waitFor([&]() { return widget.isOpen(); }));
    QByteArray on(512, char(0));
    on[Laser] = char(200);
    widget.writeUniverse(0, 0, on, true);
    QVERIFY(waitFor([&]() { return lastSent(iface->writes(), 5, char(6), Laser) == 200; }));
}

void DMXUSB_Test::closingAnUnopenedInputKeepsAProsOutput()
{
    FakeUnrulyInterface *iface = new FakeUnrulyInterface();
    EnttecDMXUSBPro widget(iface, 0, 0);
    widget.setPortsMapping(QList<int>() << (DMXUSBWidget::DMX | DMXUSBWidget::Output)
                                        << (DMXUSBWidget::DMX | DMXUSBWidget::Input));
    QVERIFY(widget.open(0, false));
    QVERIFY(waitFor([&]() { return widget.isOpen(); }));
    widget.close(0, true);

    QByteArray on(512, char(0));
    on[Laser] = char(77);
    widget.writeUniverse(0, 0, on, true);
    QVERIFY2(waitFor([&]() { return lastSent(iface->writes(), 5, char(6), Laser) == 77; }),
             "the output stopped when an input that was never open was closed");
}

/* Enttec's API: 7E <label> <len LSB> <len MSB> <start code> <data> E7.
   Label 6 is port 1, 0xA9 port 2; on a DMXKing 0x64 and 0x65. A short
   universe is padded: every fixture past it goes to 0, not to noise. */
void DMXUSB_Test::eachProPortSendsItsOwnMessage()
{
    for (bool king : { false, true })
    {
        FakeUnrulyInterface *iface = new FakeUnrulyInterface();
        EnttecDMXUSBPro widget(iface, 0, 0);
        if (king)
            widget.setDMXKingMode();
        widget.setPortsMapping(QList<int>() << (DMXUSBWidget::DMX | DMXUSBWidget::Output)
                                            << (DMXUSBWidget::DMX | DMXUSBWidget::Output));
        QVERIFY(widget.open(0, false));
        QVERIFY(widget.open(1, false));
        QVERIFY(waitFor([&]() { return widget.isOpen() && widget.openPortsCount() == 2; }));
        const QByteArray one("\x01\x7e\xe7", 3);
        const QByteArray two(512, char(0x55));
        widget.writeUniverse(0, 0, one, true);
        widget.writeUniverse(1, 1, two, true);

        const QByteArray head = QByteArray::fromHex("010200");      // 513 bytes, start code 0
        const QByteArray end(1, char(0xE7));
        const QByteArray want1 = QByteArray(1, char(0x7E)).append(char(king ? 0x64 : 0x06))
                                 + head + one + QByteArray(509, char(0)) + end;
        const QByteArray want2 = QByteArray(1, char(0x7E)).append(char(king ? 0x65 : 0xA9)) + head + two + end;
        QVERIFY2(waitFor([&]() { return iface->writes().contains(want1); }), king ? "DMXKing port 1" : "Pro port 1");
        QVERIFY2(waitFor([&]() { return iface->writes().contains(want2); }), king ? "DMXKing port 2" : "Pro port 2");
    }
}

/* A fixture that never answers is asked five times, some 3 s: the lights
   went on only after the last, a blackout among them. */
void DMXUSB_Test::theLightsDontWaitForAnRdmAnswer()
{
    FakeUnrulyInterface *iface = new FakeUnrulyInterface();
    EnttecDMXUSBPro widget(iface, 0, 0);
    widget.setPortsMapping(QList<int>() << (DMXUSBWidget::DMX | DMXUSBWidget::Output));
    QVERIFY(widget.open(0, false));
    QVERIFY(waitFor([&]() { return widget.isOpen() && widget.openPortsCount() == 1; }));
    widget.writeUniverse(0, 0, QByteArray(512, char(255)), true);
    QVERIFY(waitFor([&]() { return lastSent(iface->writes(), 5, 6, Laser) == 255; }));

    auto asked = [&]() {
        int n = 0;
        const QList<QByteArray> writes = iface->writes();
        for (const QByteArray &w : writes)
            n += w.size() > 1 && w.at(1) == char(0x07);
        return n;
    };
    // GET DEVICE_INFO
    QVERIFY(widget.sendRDMCommand(0, 0, 0x20, QVariantList() << QString("454E12345678") << quint16(0x0060)));
    QVERIFY(waitFor([&]() { return asked() == 1; }));
    widget.writeUniverse(0, 0, QByteArray(512, char(0)), true);
    QVERIFY(waitFor([&]() { return lastSent(iface->writes(), 5, 6, Laser) == 0; }, 5000));
    QVERIFY2(asked() < 3, qPrintable(QString("only after it was asked %1 times").arg(asked())));
}

/* Two desks into two Pros. The bytes one is still receiving are its own:
   they were kept in one buffer for every Pro there is. */
void DMXUSB_Test::twoProsKeepTheirInputApart()
{
    struct Desk
    {
        Desk(quint32 line) : iface(new FakeUnrulyInterface()), pro(iface, line, line) {}
        FakeUnrulyInterface *iface;
        EnttecDMXUSBPro pro;
        std::atomic<int> channel1 { -1 };
    };
    Desk a(0), b(1);
    for (Desk *d : { &a, &b })
    {
        connect(&d->pro, &EnttecDMXUSBPro::valueChanged, &d->pro,
                [d](quint32, quint32, quint32 channel, uchar value) { if (channel == 0) d->channel1 = value; },
                Qt::DirectConnection);
    }
    QVERIFY(a.pro.open(0, true));
    QVERIFY(b.pro.open(1, true));
    QVERIFY(waitFor([&]() { return a.pro.isOpen() && b.pro.isOpen(); }));

    const QByteArray fromA = receivedDmx(QByteArray(200, char(11)));
    a.iface->feed(fromA.left(90));
    QVERIFY(waitFor([&]() { return a.iface->allRead(); }));
    b.iface->feed(receivedDmx(QByteArray(200, char(22))));
    QVERIFY2(waitFor([&]() { return b.channel1.load() == 22; }), "the second Pro's input was lost");
    a.iface->feed(fromA.mid(90));
    QVERIFY2(waitFor([&]() { return a.channel1.load() == 11; }), "the first Pro's input was lost");
    QCOMPARE(b.channel1.load(), 22);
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
