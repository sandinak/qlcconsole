/*
  Q Light Controller Plus
  midiplugin_test.h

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

#ifndef MIDIPLUGIN_TEST_H
#define MIDIPLUGIN_TEST_H

#include <QObject>
#include <QTemporaryDir>

class MidiPlugin;

/** MidiPlugin over boards that are not there (docs/dev/TEST_MAP.md M105):
 *  this program is its MidiEnumerator, so nothing asks the system for MIDI. */
class MidiPlugin_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    void linesAreTheBoardsThatAreHere();
    /** A press reaches the show on the line its board is on, once. */
    void aPressComesInOnItsBoardsLine();
    /** A board patched to two universes: unpatching one, or moving it from
     *  one to the other, leaves it working on the one left. */
    void aBoardOnTwoUniversesOutlivesOneOfThem();
    /** One board going never takes another with it, whichever universe is
     *  put right first as the lines renumber. */
    void aBoardThatGoesNeverClosesAnother();
    /** An open that fails and is tried again gives each message once: a
     *  MIDI Show Control GO came twice. */
    void anOpenTriedAgainGivesEachMessageOnce();
    /** A lamp goes out on its control's own MIDI channel; a board told not
     *  to send Note Off gets a Note On at 0. */
    void lampsGoOutAsTheBoardWantsThem();
    /** The init message the board was set up with goes out as it opens,
     *  and again when it is plugged back in. */
    void theInitMessageGoesOutAsTheBoardOpens();
    void showControlOpensItsPort();
    /** Lines the plugin does not have: refused, no crash. */
    void linesThatAreNotThere();

private:
    QTemporaryDir m_home;
    MidiPlugin *m_plugin = nullptr;
};

#endif
