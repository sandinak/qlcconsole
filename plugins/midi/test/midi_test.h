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

#ifndef MIDI_TEST_H
#define MIDI_TEST_H

#include <QObject>

class Midi_Test final : public QObject
{
    Q_OBJECT

private slots:
    void midiToInput();
    /** Feedback for a control that names its MIDI channel goes out there,
     *  whatever the feedback line is set to (his PMJ, 2026-11-25). */
    void feedbackGoesOutOnTheControlsOwnChannel();
    /** Channel pressure (a Mackie meter: D0, strip and level) and a
     *  program change are two bytes; every other channel message three.
     *  The Mac's plugin wrote three for all (2026-12-25): the extra 0 is
     *  running status, a second message that cleared strip 1's meter. */
    void aMetersMessageIsTwoBytes();
    void mtcQuarterFrame();
    void mtcFullFrame();
    void mtcPartialIgnored();
    void mtcLostPiecesNameNoTime();
    void mtcTwiceAndBackwards();
    void sysExIsPutBackTogether();
    void aMessageAfterAnUnfinishedSysExIsHeard();
    void aChannelOutOfRangeIsHeldToOne();
    /** Which listed ports are boards that are here: not offline, not
     *  another program's test-bench port (MidiEndpointFilter). */
    void onlyBoardsThatAreHereAreLines();
    void usbIdText();
    /** The real plugin with boards that are not there: what one sends on the
     *  driver's thread is said at once, before the main thread hears of it,
     *  under the line the board is on now, and not after its input closed. */
    void aValueIsSaidAtOnceOnItsLine();
    void aDeviceClosesOnceTheDriversCallIsDone();
};

#endif
