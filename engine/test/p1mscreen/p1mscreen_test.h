/*
  Q Light Controller Plus
  p1mscreen_test.h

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

#ifndef P1MSCREEN_TEST_H
#define P1MSCREEN_TEST_H

#include <QObject>
#include <QTemporaryDir>

class Doc;
class IOPluginStub;

/* Hazard workflow H5 (board Q415 A): the iCON P1-M's Spotters page, its
   labels written over the board's Port 4 in iMap's own SysEx, driven
   through the surface simulator (a P1-M with its four ports and a screen
   that takes iMap's write, simp1mscreen.h). */
class P1mScreen_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    /** The write is iMap's, byte for byte, but for the labels asked for:
     *  centred, printable, at most 8 characters a line, the style byte
     *  two-line where a label has two lines. */
    void theWriteIsIMapsWithOnlyTheLabelsChanged();
    /** The Spotters page is the Green page: its 15 panels send notes the
     *  profile has, the drawing has, and nothing else uses; Green 13 (the
     *  old SHIFT panel's note) is the summary. Port 4 is found on macOS's
     *  and Windows' names. */
    void theSpottersPageIsTheGreenPage();
    /** Put the spotters on the P1-M: each panel says its spotter's name and
     *  state in the phone's words, the summary how many are ready; all of
     *  it on Port 4 at iMap's pace, nothing on Port 1 but the panel LEDs. */
    void theSpottersPageIsWrittenOnPort4();
    /** A state change or a rename is written again; at most two writes a
     *  second however fast the states change, ending on the last one. */
    void labelsFollowStateAndRenameRateLimited();
    /** No write without a P1-M attached: an APC with spotters, a P1-M
     *  without its Port 4, one unplugged (and written again on replug); a
     *  write cut short when it goes away. */
    void nothingIsWrittenWithoutAnAttachedP1m();
    /** A P1-M with no spotter job writes nothing at all. (Its own function,
     *  with a fresh Doc from init(): a cleanup() + init() inside the one
     *  above left that function's simulators on the deleted Doc's stub.) */
    void aP1mWithNoSpotterJobWritesNothing();
    /** A status panel stays lamp-only: a press holds nothing, the writer
     *  never sends input, a Hazard key is never taken, and a malformed
     *  reply from the board changes nothing. */
    void aStatusPanelIsLampOnlyAndTheWriterIsHarmless();
    /** A write cut short (the board's patch changed, the app quit) always
     *  gets iMap's end message; a patch change writes afresh. */
    void aWriteCutShortIsAlwaysEnded();
    /** Two P1-Ms whose ports share names: each writes its own Port 4. */
    void twoP1msEachWriteTheirOwnScreen();

private:
    Doc *m_doc = nullptr;
    IOPluginStub *m_stub = nullptr;
    QTemporaryDir m_settings;
};

#endif
