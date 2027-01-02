/*
  Q Light Controller Plus
  alsamidi_test.cpp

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

#include <alsa/asoundlib.h>
#include <QSignalSpy>
#include <QMutex>
#include <QTest>
#include <cerrno>
#include <unistd.h>

#include "alsamidi_test.h"
#include "alsamidiinputdevice.h"
#include "alsamidiinputthread.h"
#include "midiprotocol.h"

/****************************************************************************
 * ALSA, as the reader sees it: a pipe to poll, and a list of what comes in
 ****************************************************************************/

namespace
{
    struct Incoming
    {
        int error;              // what snd_seq_event_input() says, and no event
        snd_seq_event_t event;
    };

    QMutex s_mutex;
    QList<Incoming> s_incoming;
    snd_seq_event_t s_event;
    int s_pipe[2] = { -1, -1 };

    snd_seq_t *alsa() { return reinterpret_cast<snd_seq_t *>(s_pipe); }
    const snd_seq_addr_t kUs = { 128, 0 };
    const snd_seq_addr_t kBoard = { 20, 0 };
    const uint kBoardUid = 20 << 8;

    void arrives(const QList<Incoming> &incoming)
    {
        QMutexLocker locker(&s_mutex);
        if (s_incoming.isEmpty() && !incoming.isEmpty())
            QCOMPARE(int(write(s_pipe[1], "x", 1)), 1);
        s_incoming << incoming;
    }

    Incoming message(int type)
    {
        Incoming in;
        in.error = 0;
        snd_seq_ev_clear(&in.event);
        in.event.type = snd_seq_event_type_t(type);
        in.event.source = kBoard;
        return in;
    }

    Incoming note(int type, int key, int velocity)
    {
        Incoming in = message(type);
        in.event.data.note.note = uchar(key);
        in.event.data.note.velocity = uchar(velocity);
        return in;
    }
}

extern "C"
{
int snd_seq_subscribe_port(snd_seq_t *, snd_seq_port_subscribe_t *) { return 0; }
int snd_seq_unsubscribe_port(snd_seq_t *, snd_seq_port_subscribe_t *) { return 0; }
int snd_seq_poll_descriptors_count(snd_seq_t *, short) { return 1; }

int snd_seq_poll_descriptors(snd_seq_t *, struct pollfd *pfds, unsigned int, short)
{
    pfds[0].fd = s_pipe[0];
    pfds[0].events = POLLIN;
    pfds[0].revents = 0;
    return 1;
}

int snd_seq_event_input(snd_seq_t *, snd_seq_event_t **ev)
{
    QMutexLocker locker(&s_mutex);
    if (s_incoming.isEmpty())
        return -EAGAIN;
    const Incoming in = s_incoming.takeFirst();
    char c;
    if (s_incoming.isEmpty() && read(s_pipe[0], &c, 1) != 1)
        return -EIO;
    if (in.error != 0)
        return in.error;        // and *ev as it was, as ALSA does
    s_event = in.event;
    *ev = &s_event;
    return 1;
}

int snd_seq_event_input_pending(snd_seq_t *, int)
{
    QMutexLocker locker(&s_mutex);
    return s_incoming.size();
}

int snd_seq_free_event(snd_seq_event_t *) { return 0; }
}

/****************************************************************************
 * Tests
 ****************************************************************************/

void AlsaMidi_Test::init()
{
    s_incoming.clear();
    if (s_pipe[0] < 0)
        QCOMPARE(pipe(s_pipe), 0);
}

/* A board (or a loop between two) that sends faster than the app reads: ALSA
   drops what it held and answers "no space" with no event, and the reader
   followed the event that wasn't there. */
void AlsaMidi_Test::aFloodThatAlsaDropsIsSkipped()
{
    AlsaMidiInputThread thread(alsa(), &kUs);
    AlsaMidiInputDevice board(kBoardUid, "Board", &kBoard, alsa(), &thread, nullptr);
    QSignalSpy values(&board, SIGNAL(valueChanged(QVariant,ushort,uchar)));
    QVERIFY(board.open());

    Incoming dropped = message(SND_SEQ_EVENT_NOTEON);
    dropped.error = -ENOSPC;
    arrives({ note(SND_SEQ_EVENT_NOTEON, 60, 127), dropped, dropped, note(SND_SEQ_EVENT_NOTEON, 61, 127) });
    QTRY_COMPARE(values.size(), 2);
    QCOMPARE(values.at(0).at(1).toInt(), CHANNEL_OFFSET_NOTE + 60);
    QCOMPARE(values.at(1).at(1).toInt(), CHANNEL_OFFSET_NOTE + 61);
    board.close();
}

/* ALSA counts a key's pressure among the notes, and MIDI Time Code and SysEx
   (MIDI Show Control) in no class: the pressure came in as another press, or
   a let go at 0, and the others not at all. */
void AlsaMidi_Test::everyKindOfMessageIsReadByItsType()
{
    AlsaMidiInputThread thread(alsa(), &kUs);
    AlsaMidiInputDevice board(kBoardUid, "Board", &kBoard, alsa(), &thread, nullptr);
    QSignalSpy values(&board, SIGNAL(valueChanged(QVariant,ushort,uchar)));
    QSignalSpy timecode(&board, SIGNAL(mtcTimeChanged(QVariant,quint32,uchar)));
    QSignalSpy sysex(&board, SIGNAL(sysExReceived(QVariant,QByteArray)));
    QVERIFY(board.open());

    Incoming control = message(SND_SEQ_EVENT_CONTROLLER);
    control.event.data.control.param = 7;
    control.event.data.control.value = 127;
    arrives({ note(SND_SEQ_EVENT_NOTEON, 60, 127), note(SND_SEQ_EVENT_KEYPRESS, 60, 0),
              note(SND_SEQ_EVENT_NOTEOFF, 60, 0), control, message(SND_SEQ_EVENT_START) });
    QTRY_COMPARE(values.size(), 6);
    const QList<QPair<int, int>> want {
        { CHANNEL_OFFSET_NOTE + 60, 255 }, { CHANNEL_OFFSET_NOTE_AFTERTOUCH + 60, 0 },
        { CHANNEL_OFFSET_NOTE + 60, 0 }, { CHANNEL_OFFSET_CONTROL_CHANGE + 7, 255 },
        { CHANNEL_OFFSET_MBC_PLAYBACK, 127 }, { CHANNEL_OFFSET_MBC_PLAYBACK, 0 } };
    for (int i = 0; i < want.size(); i++)
    {
        QCOMPARE(values.at(i).at(1).toInt(), want.at(i).first);
        if (i < 4)
            QCOMPARE(values.at(i).at(2).toInt(), want.at(i).second);
    }

    // 01:02:03:04, in its eight quarter frames
    QList<Incoming> quarters;
    const int data[8] = { 0x04, 0x10, 0x23, 0x30, 0x42, 0x50, 0x61, 0x72 };
    for (int d : data)
    {
        Incoming q = message(SND_SEQ_EVENT_QFRAME);
        q.event.data.control.value = d;
        quarters << q;
    }
    arrives(quarters);
    QTRY_VERIFY(timecode.size() >= 1);

    // A GO of MIDI Show Control, in two pieces as ALSA hands a long one over
    QByteArray go("\xF0\x7F\x7F\x02\x01\x01\xF7", 7);
    Incoming first = message(SND_SEQ_EVENT_SYSEX), rest = first;
    snd_seq_ev_set_variable(&first.event, 4, go.data());
    snd_seq_ev_set_variable(&rest.event, 3, go.data() + 4);
    arrives({ first, rest });
    QTRY_COMPARE(sysex.size(), 1);
    QCOMPARE(sysex.first().at(1).toByteArray(), go);
    QCOMPARE(values.size(), 6);
    board.close();
}

/* Unpatched the moment it was patched (a show opened, then another): the
   reader had not begun, forgot it was told to stop, and the app waited for it
   for good. */
void AlsaMidi_Test::aBoardClosedAsItOpensLetsGo()
{
    AlsaMidiInputThread thread(alsa(), &kUs);
    AlsaMidiInputDevice board(kBoardUid, "Board", &kBoard, alsa(), &thread, nullptr);
    for (int i = 0; i < 5; i++)
    {
        QVERIFY(board.open());
        board.close();
    }
    QVERIFY(!thread.isRunning());
}

QTEST_GUILESS_MAIN(AlsaMidi_Test)
