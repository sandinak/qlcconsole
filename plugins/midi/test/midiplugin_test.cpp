/*
  Q Light Controller Plus
  midiplugin_test.cpp

  Copyright (c) qlcconsole contributors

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
#include <thread>

#include "midiplugin_test.h"
#include "midienumerator.h"
#include "midiinputdevice.h"
#include "midilocks.h"
#include "midioutputdevice.h"
#include "midiplugin.h"
#include "midiprotocol.h"

/****************************************************************************
 * Boards that are not there
 ****************************************************************************/

namespace
{
class FakeInput final : public MidiInputDevice
{
public:
    explicit FakeInput(const QString &name) : MidiInputDevice(name, name) {}
    bool open() override
    {
        opens++;
        m_open = !refuse;
        return m_open;
    }
    void close() override { m_open = false; }
    bool isOpen() const override { return m_open; }
    /** What the board sends: nothing is heard while it is closed. */
    void press(uint channel, uchar value)
    {
        if (m_open)
            emitValueChanged(channel, value);
    }
    void sysEx(const QByteArray &data)
    {
        if (m_open)
            feedSysEx(reinterpret_cast<const uchar *>(data.constData()), int(data.size()));
    }
    int opens = 0;
    bool refuse = false;
private:
    bool m_open = false;
};

class FakeOutput final : public MidiOutputDevice
{
public:
    explicit FakeOutput(const QString &name) : MidiOutputDevice(name, name) {}
    bool open() override { m_open = true; return true; }
    void close() override { m_open = false; }
    bool isOpen() const override { return m_open; }
    void writeChannel(ushort, uchar) override {}
    void writeUniverse(const QByteArray &universe) override
    {
        universes << universe;
        // Taken by the frame that writes: the list of boards waits for it
        std::thread([this]() {
            if (MidiOutputsLock::mutex()->tryLock())
                MidiOutputsLock::mutex()->unlock();
            else
                heldAsItWrote++;
        }).join();
    }
    void writeFeedback(uchar cmd, uchar data1, uchar data2) override
    {
        if (m_open)
            sent << QByteArray(1, char(cmd)) + char(data1) + char(data2);
    }
    void writeSysEx(QByteArray message) override
    {
        if (m_open)
            sent << message;
    }
    QList<QByteArray> sent, universes;
    int heldAsItWrote = 0;
private:
    bool m_open = false;
};

/** The boards plugged in, in the order the system lists them */
QList<MidiInputDevice *> s_inputs;
QList<MidiOutputDevice *> s_outputs;
MidiEnumerator *s_enumerator = nullptr;

FakeInput *input(int line) { return static_cast<FakeInput *>(s_inputs.at(line)); }
FakeOutput *output(int line) { return static_cast<FakeOutput *>(s_outputs.at(line)); }

void plug(const QString &name)
{
    s_inputs << new FakeInput(name);
    s_outputs << new FakeOutput(name);
}

void unplug(int line)
{
    delete s_inputs.takeAt(line);
    delete s_outputs.takeAt(line);
}
}

/* The seam: midienumerator.h, as each system's own file implements it. */
MidiEnumerator::MidiEnumerator(QObject *parent) : QObject(parent), d_ptr(nullptr) { s_enumerator = this; }
MidiEnumerator::~MidiEnumerator() { s_enumerator = nullptr; }
void MidiEnumerator::rescan() { emit configurationChanged(); }
QList<MidiOutputDevice *> MidiEnumerator::outputDevices() const { return s_outputs; }
QList<MidiInputDevice *> MidiEnumerator::inputDevices() const { return s_inputs; }

/****************************************************************************
 * Tests
 ****************************************************************************/

void MidiPlugin_Test::initTestCase()
{
    // Devices keep their settings: here, not in the user's.
    QVERIFY(m_home.isValid());
    qputenv("HOME", QFile::encodeName(m_home.path()));
    qputenv("USERPROFILE", QFile::encodeName(m_home.path()));
    QCoreApplication::setOrganizationName(QStringLiteral("qlctest"));
    QCoreApplication::setApplicationName(QStringLiteral("midiplugin_test"));
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_home.path());
}

void MidiPlugin_Test::init()
{
    QSettings().clear();
    plug(QStringLiteral("PMJ Black 1"));
    plug(QStringLiteral("X-Touch"));
    m_plugin = new MidiPlugin;
    m_plugin->init();
}

void MidiPlugin_Test::cleanup()
{
    delete m_plugin;
    m_plugin = nullptr;
    while (!s_inputs.isEmpty())
        unplug(0);
}

void MidiPlugin_Test::linesAreTheBoardsThatAreHere()
{
    QVERIFY(m_plugin->linesAreHardware());
    QCOMPARE(m_plugin->inputs(), QStringList({ "PMJ Black 1", "X-Touch" }));
    QCOMPARE(m_plugin->outputs(), QStringList({ "PMJ Black 1", "X-Touch" }));

    // Plugged and unplugged: said, so the patches follow.
    QSignalSpy changed(m_plugin, &QLCIOPlugin::configurationChanged);
    unplug(0);
    m_plugin->rescan();
    QCOMPARE(changed.count(), 1);
    QCOMPARE(m_plugin->inputs(), QStringList({ "X-Touch" }));
}

void MidiPlugin_Test::aPressComesInOnItsBoardsLine()
{
    QSignalSpy values(m_plugin, &QLCIOPlugin::valueChanged);
    input(1)->press(5, 255);
    QCOMPARE(values.count(), 0);            // not patched: nothing

    QVERIFY(m_plugin->openInput(0, 0));
    QVERIFY(m_plugin->openInput(1, 1));
    input(1)->press(5, 255);
    QCOMPARE(values.count(), 1);
    QCOMPARE(values.at(0).at(0).toUInt(), UINT_MAX);
    QCOMPARE(values.at(0).at(1).toUInt(), 1u);
    QCOMPARE(values.at(0).at(2).toUInt(), 5u);
    QCOMPARE(values.at(0).at(3).toUInt(), 255u);

    // The board's clock is a beat, by its key.
    input(0)->press(CHANNEL_OFFSET_MBC_BEAT, 127);
    QCOMPARE(values.count(), 2);
    QCOMPARE(values.at(1).at(1).toUInt(), 0u);
    QCOMPARE(values.at(1).at(4).toString(), QString("beat"));

    m_plugin->closeInput(1, 1);
    input(1)->press(5, 0);
    QCOMPARE(values.count(), 2);
    QVERIFY(!input(1)->isOpen());
    QVERIFY(input(0)->isOpen());
}

void MidiPlugin_Test::aBoardOnTwoUniversesOutlivesOneOfThem()
{
    QSignalSpy values(m_plugin, &QLCIOPlugin::valueChanged);
    QVERIFY(m_plugin->openInput(1, 0));
    QVERIFY2(m_plugin->openInput(1, 3), "patched to a second universe, it says it could not");
    QCOMPARE(input(1)->opens, 1);
    input(1)->press(7, 100);
    QCOMPARE(values.count(), 1);            // once from the plugin: each patch takes it

    // Moved: universe 1 let go, universe 4 keeps it.
    m_plugin->closeInput(1, 0);
    input(1)->press(7, 0);
    QVERIFY2(values.count() == 2, "unpatched from one universe, it is dead on the other");
    m_plugin->closeInput(1, 0);             // twice changes nothing
    QVERIFY(input(1)->isOpen());

    m_plugin->closeInput(1, 3);
    QVERIFY(!input(1)->isOpen());

    // Its lamps move with it.
    QVERIFY(m_plugin->openOutput(1, 0));
    QVERIFY(m_plugin->openOutput(1, 3));
    m_plugin->closeOutput(1, 0);
    m_plugin->sendFeedBack(3, 1, 7, 255, QVariant());
    QVERIFY2(output(1)->sent.size() == 1, "its lamps are dead on the universe it moved to");
    m_plugin->closeOutput(1, 3);
    QVERIFY(!output(1)->isOpen());
}

void MidiPlugin_Test::aBoardThatGoesNeverClosesAnother()
{
    QSignalSpy values(m_plugin, &QLCIOPlugin::valueChanged);
    // The X-Touch on universe 1, the PMJ on universe 2.
    QVERIFY(m_plugin->openInput(1, 0));
    QVERIFY(m_plugin->openInput(0, 1));

    // The PMJ goes: the X-Touch is line 0. Universe 1 follows it there...
    unplug(0);
    m_plugin->closeInput(1, 0);
    QVERIFY2(m_plugin->openInput(0, 0), "open already, on its new line");
    // ... then universe 2 lets go of the line its PMJ was on.
    m_plugin->closeInput(0, 1);
    input(0)->press(3, 255);
    QVERIFY2(values.count() == 1, "the PMJ's going closed the X-Touch");
    QCOMPARE(values.at(0).at(1).toUInt(), 0u);

    /* The last board pulled while patched, unpatched with no line left; one
       plugged in later takes its line and still closes when unpatched. */
    unplug(0);
    m_plugin->closeInput(0, 0);
    plug(QStringLiteral("APC mini"));
    QVERIFY(m_plugin->openInput(0, 2));
    m_plugin->closeInput(0, 2);
    QVERIFY(!input(0)->isOpen());
}

void MidiPlugin_Test::anOpenTriedAgainGivesEachMessageOnce()
{
    QSignalSpy values(m_plugin, &QLCIOPlugin::valueChanged);
    QSignalSpy sysEx(m_plugin, &QLCIOPlugin::sysExReceived);
    QSignalSpy timecode(m_plugin, &QLCIOPlugin::timeCodeChanged);
    input(0)->refuse = true;                // busy in another program
    QVERIFY(!m_plugin->openInput(0, 0));
    m_plugin->closeInput(0, 0);
    QVERIFY(!m_plugin->openInput(0, 0));
    m_plugin->closeInput(0, 0);
    input(0)->refuse = false;
    QVERIFY(m_plugin->openInput(0, 0));

    // MIDI Show Control: GO, to all devices.
    const QByteArray go = QByteArray::fromHex("f07f7f020101f7");
    input(0)->sysEx(go);
    QCOMPARE(sysEx.count(), 1);
    QCOMPARE(sysEx.at(0).at(1).toUInt(), 0u);
    QCOMPARE(sysEx.at(0).at(2).toByteArray(), go);
    // Timecode, 01:00:00:00 at 25.
    input(0)->sysEx(QByteArray::fromHex("f07f7f010121000000f7"));
    QCOMPARE(timecode.count(), 1);
    QCOMPARE(timecode.at(0).at(2).toUInt(), 3600000u);
    QCOMPARE(timecode.at(0).at(3).toUInt(), 25u);
    input(0)->press(1, 200);
    QCOMPARE(values.count(), 1);
}

void MidiPlugin_Test::lampsGoOutAsTheBoardWantsThem()
{
    QVERIFY(m_plugin->openOutput(1, 0));
    const quint32 note = CHANNEL_OFFSET_NOTE + 60;
    m_plugin->sendFeedBack(0, 1, note, 255, QVariant());
    m_plugin->sendFeedBack(0, 1, (4u << 12) | note, 255, QVariant());    // a control on MIDI channel 5
    m_plugin->sendFeedBack(0, 1, note, 255, 2);                          // its profile's channel
    m_plugin->sendFeedBack(0, 1, note, 0, QVariant());
    QCOMPARE(output(1)->sent, QList<QByteArray>({ QByteArray::fromHex("903c7f"), QByteArray::fromHex("943c7f"),
                                                  QByteArray::fromHex("923c7f"), QByteArray::fromHex("803c00") }));
    QVERIFY(output(0)->sent.isEmpty());

    output(1)->sent.clear();
    m_plugin->setParameter(0, 1, QLCIOPlugin::Output, QStringLiteral("MIDISendNoteOff"), false);
    m_plugin->sendFeedBack(0, 1, note, 0, QVariant());
    QCOMPARE(output(1)->sent, QList<QByteArray>({ QByteArray::fromHex("903c00") }));

    // Its own MIDI channel, as set for the line.
    output(1)->sent.clear();
    m_plugin->setParameter(0, 1, QLCIOPlugin::Output, QStringLiteral("midichannel"), 9);
    m_plugin->sendFeedBack(0, 1, 7, 255, QVariant());
    QCOMPARE(output(1)->sent, QList<QByteArray>({ QByteArray::fromHex("b9077f") }));
}

void MidiPlugin_Test::theInitMessageGoesOutAsTheBoardOpens()
{
    /* The board's own template by its name: the shipped one where this program
       finds the app's resources, else one made here. */
    const QString idle = QStringLiteral("PMJ Black 1 idle lights");
    if (m_plugin->midiTemplate(idle) == nullptr)
    {
        MidiTemplate *made = new MidiTemplate;
        made->setName(idle);
        made->setInitMessage(QByteArray::fromHex("98000f98010f"));
        QVERIFY(m_plugin->addMidiTemplate(made));
        QVERIFY(!m_plugin->addMidiTemplate(made));
    }
    MidiTemplate *lamps = m_plugin->midiTemplate(idle);
    QVERIFY(lamps != nullptr && !lamps->initMessage().isEmpty());

    // The board it is made for takes it with nothing set up; no other does.
    QVERIFY(m_plugin->openOutput(0, 0));
    QVERIFY(m_plugin->openOutput(1, 1));
    QCOMPARE(output(0)->sent, QList<QByteArray>({ lamps->initMessage() }));
    QVERIFY(output(1)->sent.isEmpty());

    // Chosen for the other: kept for that board, and sent when it is back.
    m_plugin->setParameter(1, 1, QLCIOPlugin::Output, QStringLiteral("initmessage"), lamps->name());
    unplug(1);
    plug(QStringLiteral("X-Touch"));
    QVERIFY(m_plugin->openOutput(1, 1));
    QCOMPARE(output(1)->sent, QList<QByteArray>({ lamps->initMessage() }));
}

void MidiPlugin_Test::showControlOpensItsPort()
{
    const QByteArray go = QByteArray::fromHex("f07f7f020101f7");
    QVERIFY(!output(0)->isOpen());
    QVERIFY(m_plugin->sendShowControl(0, go, QString(), 0));
    QCOMPARE(output(0)->sent, QList<QByteArray>({ go }));
    QVERIFY(!m_plugin->sendShowControl(0, QByteArray(), QString(), 0));
    QVERIFY(!m_plugin->sendShowControl(9, go, QString(), 0));
}

void MidiPlugin_Test::linesThatAreNotThere()
{
    QVERIFY(!m_plugin->openInput(2, 0));
    QVERIFY(!m_plugin->openOutput(2, 0));
    m_plugin->closeInput(2, 0);
    m_plugin->closeOutput(2, 0);
    m_plugin->sendFeedBack(0, 2, 1, 255, QVariant());
    m_plugin->writeUniverse(0, 2, QByteArray(512, 0), true);
    m_plugin->sendSysEx(2, QByteArray("x"));
    m_plugin->setParameter(0, 2, QLCIOPlugin::Input, QStringLiteral("midichannel"), 1);
    QCOMPARE(m_plugin->inputUsbId(2), QString());
    // A frame that did not change isn't sent again.
    QVERIFY(m_plugin->openOutput(0, 0));
    m_plugin->writeUniverse(0, 0, QByteArray(512, 1), false);
    QVERIFY(output(0)->universes.isEmpty());
    m_plugin->writeUniverse(0, 0, QByteArray(512, 1), true);
    QCOMPARE(output(0)->universes.size(), 1);
    // Under the lock a board that goes takes: its list never changes under a frame
    QCOMPARE(output(0)->heldAsItWrote, 1);
}

QTEST_MAIN(MidiPlugin_Test)
