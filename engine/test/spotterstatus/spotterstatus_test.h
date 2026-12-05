/*
  Q Light Controller Plus - Unit test
  spotterstatus_test.h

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

#ifndef SPOTTERSTATUS_TEST_H
#define SPOTTERSTATUS_TEST_H

#include <QObject>

/* Hazard workflow H4 (board Q414 A): each state has a word, a colour and a
   blink; every state is a distinct lamp on each board's dialect; the
   boards' own patterns are used where the board has them. */
class SpotterStatus_Test final : public QObject
{
    Q_OBJECT

private slots:
    void everyStateHasAWordAColourAndABlink();
    void everyStateIsADistinctLampOnTheColourBoards();
    void aPlainLampSharesFewLooksAndSaysWhich();
    void theBoardsDoTheirOwnPatternsWhereTheyCan();
    void theBoardsAreRecognised();
    /** H5: the P1-M's panel light is off, the board's flash or on; its
     *  words are on its screen (P1mScreen). */
    void theP1mPanelLightIsOffFlashOrOn();
    void theColoursAreTheBoardsPalette();
};

#endif
