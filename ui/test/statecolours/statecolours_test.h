/*
  Q Light Controller Plus
  statecolours_test.h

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

#ifndef STATECOLOURS_TEST_H
#define STATECOLOURS_TEST_H

#include <QObject>

/* The state colours (docs/dev/STATE_COLOURS.md): every role reads in every
   theme, Red Shift keeps blue off, and no file adds a hex colour to a
   stylesheet -- a ratchet on the ones still there, which only goes down.
   With them the two small pure pieces the 0.7 redesigns paint with: the
   ready light's verdict (R2) and the value popover's steps (B). */
class StateColours_Test final : public QObject
{
    Q_OBJECT

private slots:
    void cleanup();

    void everyRoleReadsInEveryTheme_data();
    void everyRoleReadsInEveryTheme();
    void everyFillCarriesItsOwnText();
    void redShiftKeepsBlueOff();
    void liveAndRiskNeverLookAlike();
    void aThemeChangeIsHeard();
    void stylesHoldTheRolesColours();

    void noNewHexColourInAStylesheet();
    /** The colour of a switched-off control is not one to say something in:
     *  a cue already played, a name with no cue number and an empty row's
     *  line were 1.9:1 on a light page. AppUtil::quietTextColor() is for
     *  that. A source scan. */
    void noInformationInTheDisabledInk();

    // R2: the one ready light's verdict.
    void theVerdictIsTheWorstLine();
    void aDropInOperatePulsesAndSaysItOnce();
    void aDropInDesignStaysQuiet();

    // B: the value popover's steps.
    void warmerAndCoolerMoveAlongTheBlackBodyLine();
    void palerAndDeeperKeepTheHue();
    void levelsStayInRange();
};

#endif
