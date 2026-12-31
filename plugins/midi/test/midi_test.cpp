/*
  Q Light Controller Plus
  midi_test.cpp

  Copyright (c) Jano Svitok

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

#include <QTest>
#include <QCoreApplication>
#include <QSemaphore>
#include <QSignalSpy>
#include <QThread>
#include <atomic>
#include <memory>
#include <mutex>
#include <thread>

#include "midiendpointfilter.h"
#include "midiplugin.h"
#include "midiinputdevice.h"
#include "fakemidienumerator.h"

#define private public
#include "midi_test.h"
#include "midilocks.h"
#include "midiprotocol.h"
#include "midiusbid.h"
#include "midimtcdecoder.h"
#include "midisysexassembler.h"

#undef private

/** Build the 8 quarter-frame data bytes encoding hh:mm:ss:ff at rateCode. */
static void buildQuarterFrames(int hh, int mm, int ss, int ff, int rateCode, uchar out[8])
{
    out[0] = (0 << 4) | (ff & 0x0F);
    out[1] = (1 << 4) | ((ff >> 4) & 0x01);
    out[2] = (2 << 4) | (ss & 0x0F);
    out[3] = (3 << 4) | ((ss >> 4) & 0x03);
    out[4] = (4 << 4) | (mm & 0x0F);
    out[5] = (5 << 4) | ((mm >> 4) & 0x03);
    out[6] = (6 << 4) | (hh & 0x0F);
    out[7] = (7 << 4) | (((rateCode & 0x03) << 1) | ((hh >> 4) & 0x01));
}

/****************************************************************************
 * MIDI tests
 ****************************************************************************/

void Midi_Test::midiToInput()
{
    quint32 channel = 0;
    uchar value = 0;

    uchar midiChannel = 7;
    uchar cmd = MIDI_NOTE_ON | midiChannel;
    uchar data1 = 10;
    uchar data2 = 127;

    QLCMIDIProtocol::midiToInput(cmd, data1, data2, midiChannel, &channel, &value);

    QCOMPARE(channel, 138U);
    QCOMPARE(value, uchar(255U));
}

void Midi_Test::feedbackGoesOutOnTheControlsOwnChannel()
{
    // The PMJ's Go: note 0 on MIDI channel 9, learned with the input on any channel.
    const quint32 go = (8U << 12) | 128U;
    uchar cmd = 0, d1 = 0, d2 = 0;
    // The feedback line on channel 1 (an output's default), on any, on 5.
    for (int line : { 0, int(MAX_MIDI_CHANNELS), 4 })
    {
        const int ch = QLCMIDIProtocol::feedbackMidiChannel(go, line, -1);
        QVERIFY(QLCMIDIProtocol::feedbackToMidi(go, 255, uchar(ch), true, &cmd, &d1, &d2));
        QCOMPARE(int(cmd), 0x98);
        QCOMPARE(int(d1), 0);
        QCOMPARE(int(d2), 127);
    }
    // A plain channel (MIDI channel 1, or a pinned line) keeps the line's channel.
    QCOMPARE(QLCMIDIProtocol::feedbackMidiChannel(128U, 4, -1), 4);
    QCOMPARE(QLCMIDIProtocol::feedbackMidiChannel(128U, int(MAX_MIDI_CHANNELS), -1), int(MAX_MIDI_CHANNELS));
    // A profile's own MidiChannel is added to the line's, as ever.
    QCOMPARE(QLCMIDIProtocol::feedbackMidiChannel(go, 0, 2), 2);
}

void Midi_Test::aMetersMessageIsTwoBytes()
{
    for (int ch = 0; ch < 16; ++ch)
    {
        QCOMPARE(QLCMIDIProtocol::channelMessageLength(uchar(MIDI_CHANNEL_AFTERTOUCH | ch)), 2);
        QCOMPARE(QLCMIDIProtocol::channelMessageLength(uchar(MIDI_PROGRAM_CHANGE | ch)), 2);
        for (uchar cmd : { uchar(MIDI_NOTE_OFF), uchar(MIDI_NOTE_ON), uchar(MIDI_NOTE_AFTERTOUCH),
                           uchar(MIDI_CONTROL_CHANGE), uchar(MIDI_PITCH_WHEEL) })
            QCOMPARE(QLCMIDIProtocol::channelMessageLength(uchar(cmd | ch)), 3);
    }
    // Strip 4's meter at 0xB, as BoardTransport sends it (channel 512, the data byte twice).
    uchar cmd = 0, d1 = 0, d2 = 0;
    QVERIFY(QLCMIDIProtocol::feedbackToMidi(512, uchar(((3 << 4) | 0x0B) << 1), 0, true, &cmd, &d1, &d2));
    QCOMPARE(int(cmd), 0xD0);
    QCOMPARE(int(d1), 0x3B);
    QCOMPARE(QLCMIDIProtocol::channelMessageLength(cmd), 2);
}

void Midi_Test::mtcQuarterFrame()
{
    MidiMtcDecoder dec;
    uchar qf[8];
    // 01:02:03:04 @ 25 fps (rate code 1)
    buildQuarterFrames(1, 2, 3, 4, 1, qf);

    // Only the final piece (7) completes a time.
    for (int i = 0; i < 7; i++)
        QCOMPARE(dec.feedQuarterFrame(qf[i]), false);
    QCOMPARE(dec.feedQuarterFrame(qf[7]), true);

    QCOMPARE(dec.hours(), 1);
    QCOMPARE(dec.minutes(), 2);
    QCOMPARE(dec.seconds(), 3);
    QCOMPARE(dec.frames(), 4);
    QCOMPARE(dec.fps(), 25);
    // (3723 s * 25 + 4 frames + 2 assembly frames) / 25 * 1000 = 3,723,240 ms
    QCOMPARE(dec.milliseconds(), quint32(3723240));
}

void Midi_Test::mtcFullFrame()
{
    MidiMtcDecoder dec;
    // Full-frame SysEx for 02:00:00:00 @ 30 fps (rate code 3).
    QByteArray sysex;
    sysex.append(char(0xF0));
    sysex.append(char(0x7F));
    sysex.append(char(0x7F)); // device id
    sysex.append(char(0x01)); // sub-id 1
    sysex.append(char(0x01)); // sub-id 2 (full-frame)
    sysex.append(char(((3 & 0x03) << 5) | 2)); // rate<<5 | hours
    sysex.append(char(0x00)); // minutes
    sysex.append(char(0x00)); // seconds
    sysex.append(char(0x00)); // frames
    sysex.append(char(0xF7));

    QCOMPARE(dec.feedFullFrame(sysex), true);
    QCOMPARE(dec.fps(), 30);
    // Exact locate, no assembly offset: 2 h = 7,200,000 ms
    QCOMPARE(dec.milliseconds(), quint32(7200000));
}

void Midi_Test::mtcPartialIgnored()
{
    MidiMtcDecoder dec;
    uchar qf[8];
    buildQuarterFrames(0, 0, 10, 0, 3, qf);
    // A stream that begins mid-group (piece 7 before piece 0) must not
    // assemble a bogus time.
    QCOMPARE(dec.feedQuarterFrame(qf[7]), false);
    QCOMPARE(dec.feedQuarterFrame(qf[3]), false);
    // A full clean group then completes.
    for (int i = 0; i < 7; i++)
        dec.feedQuarterFrame(qf[i]);
    QCOMPARE(dec.feedQuarterFrame(qf[7]), true);
    QCOMPARE(dec.seconds(), 10);
}

/* A flaky cable, or MIDI over a busy Wi-Fi: some quarter frames never come.
   Whichever they are, no time is ever read that the source is not at (a cue
   between here and there would fire by itself). */
void Midi_Test::mtcLostPiecesNameNoTime()
{
    // 30 fps, a time every two frames, from 00:00:58:00 to 00:01:20:00: a
    // minute and every ten's worth of seconds turn on the way.
    QList<uchar> stream;
    QList<int> at;                      // the frame each quarter frame was sent at
    for (int frame = 58 * 30; frame < 80 * 30; frame += 2)
    {
        uchar qf[8];
        buildQuarterFrames(0, frame / 1800, (frame / 30) % 60, frame % 30, 3, qf);
        for (int i = 0; i < 8; ++i)
        {
            stream << qf[i];
            at << frame + i / 4;
        }
    }
    int read = 0, off = 0;
    quint32 seed = 7;
    auto roll = [&seed](int of) { seed = seed * 1103515245u + 12345u; return int((seed >> 16) % quint32(of)); };
    // One piece lost at every place there is, then runs of losses at random.
    for (int run = 0; run < stream.size() + 400; ++run)
    {
        MidiMtcDecoder dec;
        for (int i = 0; i < stream.size(); ++i)
        {
            const bool lost = run < stream.size() ? i == run : roll(12) == 0;
            if (lost || !dec.feedQuarterFrame(stream.at(i)))
                continue;
            ++read;
            const qint64 now = qint64(at.at(i)) * 1000 / 30;
            if (qAbs(qint64(dec.milliseconds()) - now) > 150)
                ++off;
        }
    }
    QVERIFY(read > 100000);             // it still reads the whole ones
    QCOMPARE(off, 0);
}

/* A piece handed over twice is one piece; and played backwards (7 to 0) a
   time is whole at its first piece, which is the moment it names. */
void Midi_Test::mtcTwiceAndBackwards()
{
    MidiMtcDecoder dec;
    uchar qf[8];
    buildQuarterFrames(0, 0, 10, 0, 3, qf);
    int times = 0;
    for (int i = 0; i < 8; ++i)
        for (int k = 0; k < 2; ++k)
            times += dec.feedQuarterFrame(qf[i]) ? 1 : 0;
    QCOMPARE(times, 1);
    QCOMPARE(dec.milliseconds(), quint32(10067));

    dec.reset();
    for (int i = 7; i > 0; --i)
        QVERIFY(!dec.feedQuarterFrame(qf[i]));
    QVERIFY(dec.feedQuarterFrame(qf[0]));
    QCOMPARE(dec.milliseconds(), quint32(10000));
}

/* MIDI Show Control arrives as SysEx, and a driver can hand one message
   over in pieces: it's put back together whole, F0 to F7. */
void Midi_Test::sysExIsPutBackTogether()
{
    auto feed = [](MidiSysExAssembler &a, const QByteArray &bytes) {
        return a.feed(reinterpret_cast<const uchar *>(bytes.constData()), bytes.size());
    };
    // MSC GO cue 12.5, lighting, device 1.
    const QByteArray go("\xF0\x7F\x01\x02\x01\x01" "12.5" "\xF7", 11);

    MidiSysExAssembler a;
    QList<QByteArray> got = feed(a, go);
    QCOMPARE(got.count(), 1);
    QCOMPARE(got.first(), go);
    QVERIFY(!a.inProgress());

    // In two packets, the second with no status byte of its own.
    got = feed(a, go.left(5));
    QVERIFY(got.isEmpty());
    QVERIFY(a.inProgress());
    got = feed(a, go.mid(5));
    QCOMPARE(got.count(), 1);
    QCOMPARE(got.first(), go);

    // A clock tick in the middle is let through, not kept.
    QByteArray ticked = go;
    ticked.insert(7, char(0xF8));
    got = feed(a, ticked);
    QCOMPARE(got.count(), 1);
    QCOMPARE(got.first(), go);

    // Another status byte ends one that never finished; the next is whole.
    got = feed(a, go.left(6) + QByteArray("\x90\x40\x7F", 3) + go);
    QCOMPARE(got.count(), 1);
    QCOMPARE(got.first(), go);

    // Two in one feed; bytes before the first F0 are not part of anything.
    got = feed(a, QByteArray("\x40\x41", 2) + go + go);
    QCOMPARE(got.count(), 2);

    // Too long to be show control: dropped.
    got = feed(a, QByteArray(1, char(0xF0)) + QByteArray(MidiSysExAssembler::MaxLength + 10, 0x01)
                  + QByteArray(1, char(0xF7)));
    QVERIFY(got.isEmpty());
    QVERIFY(!a.inProgress());
}

/* A board unplugged in the middle of a SysEx message leaves it open: its next
   key press must be a key press, not more of that message. */
void Midi_Test::aMessageAfterAnUnfinishedSysExIsHeard()
{
    FakeMidi::list({ QStringLiteral("Board") });
    MidiPlugin plugin;
    plugin.init();
    MidiInputDevice *dev = FakeMidi::input(QStringLiteral("Board"));
    QVERIFY(dev != nullptr);
    QSignalSpy whole(dev, &MidiInputDevice::sysExReceived);
    auto packet = [dev](const QByteArray &b) {
        const uchar *d = reinterpret_cast<const uchar *>(b.constData());
        const bool sysEx = dev->isSysExPacket(d, int(b.size()));
        if (sysEx)
            dev->feedSysEx(d, int(b.size()));
        return sysEx;
    };
    const QByteArray note = QByteArray::fromHex("903c7f"), start = QByteArray::fromHex("f07f0102"),
                     rest = QByteArray::fromHex("010131f7");
    QVERIFY(!packet(note));
    QVERIFY(packet(start));
    QVERIFY(packet(rest));
    QCOMPARE(whole.count(), 1);

    // The clock may tick in between.
    QVERIFY(packet(start));
    QVERIFY(!packet(QByteArray::fromHex("f8")));
    QVERIFY(packet(rest));
    QCOMPARE(whole.count(), 2);

    // Cut off: the note is a note, and so is all that follows.
    QVERIFY(packet(start));
    QVERIFY(!packet(note));
    QVERIFY(!dev->inSysEx());
    QVERIFY(!packet(note));
    QVERIFY(!packet(rest));
    QCOMPARE(whole.count(), 2);
}

void Midi_Test::aChannelOutOfRangeIsHeldToOne()
{
    FakeMidi::list({ QStringLiteral("Board") });
    MidiPlugin plugin;
    plugin.init();
    MidiInputDevice *dev = FakeMidi::input(QStringLiteral("Board"));
    QVERIFY(dev != nullptr);
    dev->setMidiChannel(5);
    QCOMPARE(dev->midiChannel(), 5);
    dev->setMidiChannel(-7);
    QCOMPARE(dev->midiChannel(), 0);
    dev->setMidiChannel(1000000);
    QCOMPARE(dev->midiChannel(), MAX_MIDI_CHANNELS);
}

void Midi_Test::onlyBoardsThatAreHereAreLines()
{
    using MidiEndpointFilter::Endpoint;
    const qint64 me = 4242;
    auto port = [](const char *name, bool offline, const char *owner) {
        Endpoint e;
        e.name = QString::fromUtf8(name);
        e.offline = offline;
        e.benchOwner = QString::fromUtf8(owner);
        return e;
    };
    /* evoms, 2026-12-04, nothing plugged in, a gate running there: the IAC
       bus offline, a gate's bench boards by real names, made by another
       program (its process id on each). */
    const QList<Endpoint> listed = {
        port("IAC Driver Bus 1", true, ""),             // offline: kept, not here
        port("APC40 mkII", false, "51234"),             // another program's bench
        port("OpenDeck | PMJ_BLACK_1", false, "51234"),
        port("Network RTP Session 1", false, ""),       // a session that is up: here
        port("LPD8 mk2", false, ""),                    // a real board: here
        port("LPD8", false, "4242"),                    // this program's own bench port
        port("PreSonus FP2", false, "not a number"),    // a mark that can't be read: not a board
        port("iCON P1-M Port 1", true, "4242"),         // ours, but offline
    };
    QCOMPARE(MidiEndpointFilter::presentNames(listed, me),
             QStringList({ "Network RTP Session 1", "LPD8 mk2", "LPD8" }));

    // The PMJ he was asked to set up: present only to the bench that made it.
    const Endpoint pmj = port("OpenDeck | PMJ_BLACK_1", false, "51234");
    QVERIFY(!MidiEndpointFilter::isPresent(pmj, me));
    QVERIFY(MidiEndpointFilter::isPresent(pmj, 51234));
    // The real PMJ (no mark): present, whoever looks.
    QVERIFY(MidiEndpointFilter::isPresent(port("OpenDeck | PMJ_BLACK_1", false, ""), me));
    // The key the bench and the plugin share.
    QCOMPARE(QString::fromLatin1(MidiEndpointFilter::testBenchOwnerKey()),
             QStringLiteral("org.qlcconsole.testBenchOwner"));
}

/* A port's USB vendor:product ID, as the Mac and Linux readers give it and
   as Windows' device interface path names it (PORTABLE_DESKS.md phase 2). */
void Midi_Test::usbIdText()
{
    QCOMPARE(MidiUsbId::text(0x09E8, 0x0028), QString("09e8:0028"));
    QCOMPARE(MidiUsbId::text(0x1a86, 0x752d), QString("1a86:752d"));
    QCOMPARE(MidiUsbId::text(0, 0), QString());
    QCOMPARE(MidiUsbId::fromDevicePath("\\\\?\\USB#VID_09E8&PID_0028&MI_01#7&2a1b&0&0001#{6994ad04-93ef-11d0-a3cc-00a0c9223196}\\GLOBAL"),
             QString("09e8:0028"));
    QCOMPARE(MidiUsbId::fromDevicePath("\\\\?\\swd#mmdevapi#{0.0.1.00000000}"), QString());
    QCOMPARE(MidiUsbId::fromDevicePath("vid_zzzz&pid_0028"), QString());
}

void Midi_Test::aValueIsSaidAtOnceOnItsLine()
{
    FakeMidi::list({ QStringLiteral("One"), QStringLiteral("Two") });
    MidiPlugin plugin;
    plugin.init();
    QCOMPARE(plugin.inputs(), QStringList({ QStringLiteral("One"), QStringLiteral("Two") }));
    QVERIFY(plugin.openInput(1, 0));

    struct Said { quint32 line; quint32 channel; uchar value; };
    std::mutex lock;
    QList<Said> said;
    connect(&plugin, &QLCIOPlugin::inputReadAtOnce, this, [&](quint32 line, quint32 channel, uchar value) {
        std::lock_guard<std::mutex> l(lock);
        said << Said { line, channel, value };
    }, Qt::DirectConnection);
    QSignalSpy heard(&plugin, SIGNAL(valueChanged(quint32,quint32,quint32,uchar,QString)));
    auto send = [](const QString &board, uint channel, uchar value) {
        MidiInputDevice *dev = FakeMidi::input(board);
        std::thread([=]() { dev->emitValueChanged(channel, value); }).join();
    };

    // No event handled since: only what is said at once is out.
    send(QStringLiteral("Two"), 130, 255);
    QCOMPARE(said.size(), 1);
    QCOMPARE(said.at(0).line, 1u);
    QCOMPARE(said.at(0).channel, 130u);
    QCOMPARE(said.at(0).value, uchar(255));
    QCOMPARE(heard.count(), 0);
    QCoreApplication::processEvents();
    QCOMPARE(heard.count(), 1);

    // The first board goes: the second is on its line, still open.
    FakeMidi::list({ QStringLiteral("Two") });
    plugin.rescan();
    send(QStringLiteral("Two"), 130, 0);
    QCOMPARE(said.size(), 2);
    QCOMPARE(said.at(1).line, 0u);

    // Closed and opened again: once each, not twice; closed: nothing.
    plugin.closeInput(0, 0);
    QVERIFY(plugin.openInput(0, 0));
    send(QStringLiteral("Two"), 131, 255);
    QCOMPARE(said.size(), 3);
    plugin.closeInput(0, 0);
    send(QStringLiteral("Two"), 131, 0);
    QCOMPARE(said.size(), 3);
}

/* CoreMIDI calls on its own thread and may still be in a call as the port is
   closed: a board pulled out mid-message freed the device under it. The close
   waits for that call, and one that comes later finds nobody. */
void Midi_Test::aDeviceClosesOnceTheDriversCallIsDone()
{
    int device = 0;             // whatever the driver was given
    QVERIFY(!MidiLiveInputs::read(&device, []() { QFAIL("never opened"); }));

    MidiLiveInputs::add(&device);
    QSemaphore inside, goOn;
    std::atomic<bool> done(false);
    std::unique_ptr<QThread> driver(QThread::create([&]() {
        MidiLiveInputs::read(&device, [&]() {
            inside.release();
            goOn.tryAcquire(1, 5000);
            QThread::msleep(50);
            done = true;
        });
    }));
    driver->start();
    QVERIFY(inside.tryAcquire(1, 5000));
    goOn.release();
    MidiLiveInputs::remove(&device);
    QVERIFY(done);
    QVERIFY(!MidiLiveInputs::read(&device, []() { QFAIL("closed"); }));
    QVERIFY(driver->wait(5000));
}

QTEST_MAIN(Midi_Test)
