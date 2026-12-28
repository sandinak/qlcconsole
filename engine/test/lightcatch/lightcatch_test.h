/*
  Q Light Controller Plus
  lightcatch_test.h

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

#ifndef LIGHTCATCH_TEST_H
#define LIGHTCATCH_TEST_H

#include <QObject>

class EffectInstance;
class Doc;

class LightCatch_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    /* Where the beams are (StageBeams). */
    void howLitAHeadIsAndInWhatColour();
    void theGrandMasterIsNotCountedTwice();
    void aHeadIsWhereItCanHaveGotTo();
    void aClosedDrapeStopsTheBeam();
    void whatHasABeam();

    /* What each light has caught (LightCatch). */
    void theShareIsFullInTheMiddleAndNoneApart();
    void aParCatchesABeamThatLandsInItsLight();
    void aParCatchesABeamThatCrossesItAtHeadHeight();
    void halfABeamBringsHalf();
    void aStepBarCatchesCellByCell();
    void aWideLightCountsFromItsMiddle();
    void aLightInATrussAnswersOverTheFloorUnderIt();
    void aParkedWashIsNotAMovingBeam();
    void aLightBehindTheDrapeDoesNotCatch();
    void twoBeamsMixTheirColours();
    void aPersonBringsUpWhatTheyWalkThrough();

    /* The effects (catch.js, catch-color.js). */
    void whichLightsCatch();
    void theParComesUpAsTheSweepPassesAndTrailsOff();
    void duckGoesTheOtherWay();
    void neverBrighterThanTheLayer();
    void aLayerWithNoMoversCatchesAny();
    void theParTakesTheBeamsColour();
    void theNumbersAreTheObjects();

    /* In the runner, and in Blind. */
    void onStageFromTheOutput();
    void aSnapIsFollowedFromWhereTheHeadWas();
    void aCueFadeNeverShowsALightWithNoBeam();
    void aLightThatWasUpEasesIntoItAndOut();
    void nothingIsWorkedOutWithoutACatch();
    void blindReadsTheBlindLook();

private:
    /** Whether @p inst reads its script's answers as numbers, or as objects. */
    static void answerInNumbers(EffectInstance &inst, bool on);

    Doc *m_doc = nullptr;
};

#endif
