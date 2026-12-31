/*
  Q Light Controller Plus
  shadowcast_test.h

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

#ifndef SHADOWCAST_TEST_H
#define SHADOWCAST_TEST_H

#include <QObject>

class Doc;

class ShadowCast_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    /* The mark, and which light (ShadowCast). */
    void theMarkGivesTheHeightAskedFor();
    void theLightThatAsksForTheLeastWalking();
    void aRiserUnderTheirFeetCounts();
    void theShadowFallsOnWhatIsThere();
    void theBackOfADrapeIsNotSeen();
    void somethingInTheWay();
    void aLightWhoseBeamIsTooLow();
    void aLightOverTheirHead();
    void whenThereIsNoMark();
    void tallerThanTheCyc();
    void nobodyPickedIsSomeoneOfAUsualHeight();
    void whichLightsThrowOne();
    void threeLightsShareTheColour();
    void inTheShowsUnits();

    /* The effect (shadow.js). */
    void oneLightStaysTheRestGoDark();
    void thePartsAddUpToTheLayersColour();
    void aBarInTheLayerGoesDarkToo();
    void noLightThatCanLeavesTheLayerAlone();
    void theLightStaysWhileThePersonWalks();
    void aCurtainThatClosesPicksAgain();

    /* In the runner. */
    void aCueFadeNeverShowsTheOtherLights();
    void theRunnerSaysWhichShadowsPlay();
    void nothingIsWorkedOutWithoutOne();

private:
    Doc *m_doc = nullptr;
};

#endif
