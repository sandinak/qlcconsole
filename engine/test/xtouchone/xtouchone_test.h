/*
  Q Light Controller Plus - Unit test
  xtouchone_test.h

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

#ifndef XTOUCHONE_TEST_H
#define XTOUCHONE_TEST_H

#include <QTemporaryDir>
#include <QByteArray>
#include <QObject>
#include <QList>

class Doc;
class IOPluginStub;
class SimMidiDevice;

/* The Behringer X-Touch One as the board that runs the show: what it does
   out of the box, its one fader and its one screen whichever of a Mackie
   desk's strips the board thinks it is on, and what a stray touch, a held
   key and a pulled cable may not do. A simulated board in MC Std mode; what
   only a real one can say is in docs/features/control-surfaces.md, "The
   Behringer X-Touch One". */
class XTouchOne_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    /** Its port is its own: never the big X-Touch's, nor a sibling's. */
    void itsPortIsFound();
    /** The drawing holds to the board, and folds all of a Mackie desk's strips. */
    void theDrawingHoldsToTheBoard();
    /** Plugged in it sets itself up: GO, Back, STOP, the Grand Master, H1 to
     *  H4, the F-keys; no hazard key by itself. */
    void pluggedInItRunsTheShow();
    /** Its fader is the Grand Master whichever strip, or the master, the
     *  board sends it as; the motor is sent to every one of them, and to
     *  none while a hand is on it. */
    void itsFaderIsTheGrandMasterOnEveryStrip();
    /** The next cue's number and name on the screen, the one playing on the time display. */
    void itsScreensSayTheNextCueAndTheOnePlaying();
    /** Seven characters, accents off, points on the digits. */
    void whatDoesNotFitIsCut();
    /** The keys that move the board to another strip: its screen again after them. */
    void theBoardsOwnKeysHaveItsScreenSentAgain();
    /** Busking: both displays empty; back: the next cue. */
    void aBuskingBoardSaysNothing();
    /** STOP alone is the cue lists' stop; with Fast Forward it is ALL OFF,
     *  said on the screen; PLAY caught by the same hand releases nothing. */
    void theTwoStops();
    void aStopThatWorkedTakesItsWordsDown();
    /** Every key with no job, the wheel and the knob: nothing moves. */
    void whatHasNoJobDoesNothing();
    /** PLAY held down is one GO. */
    void aKeyHeldDownIsOnePress();
    /** The cable pulled in a cue: the look, the Grand Master and the
     *  keyboard's GO and STOP stay; put back, what it dumps fires nothing
     *  and it is told everything again. */
    void unpluggedInTheMiddleOfTheShow();
    /** The hazard keys the guide suggests can be learned, and only then do anything. */
    void theArrowKeysTakeTheHazards();
    /** In its MIDI mode: said, with how to put it right. */
    void inAnotherModeItSaysSo();
    /** Asked whether it is there, its connection query answered, its lights sent again. */
    void itIsAskedAndAnsweredInMackieControl();

private:
    /** The board plugged in with the profiles loaded: its universe, UINT_MAX: not patched. */
    quint32 plug();
    /** Three cues in the Run tab's list. */
    quint32 cues(const QStringList &names);
    void tick(int n = 3);
    /** The SysEx sent to the board since the last call that starts so. */
    QList<QByteArray> sysEx(const QByteArray &prefix);
    /** Line @p row (0, 1) of the strip as last written, trimmed. */
    QString screen(int row) const;
    /** The time display as last written, trimmed. */
    QString digits();

    Doc *m_doc = nullptr;
    IOPluginStub *m_stub = nullptr;
    SimMidiDevice *m_board = nullptr;
    QTemporaryDir m_settings;
};

#endif
