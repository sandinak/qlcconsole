/*
  Q Light Controller Plus - Unit test
  throw_test.h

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

#ifndef THROW_TEST_H
#define THROW_TEST_H

#include <QObject>

class EffectInstance;
class Doc;

class Throw_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    /* Where the ball is (Flight). */
    void thePlaceAtAnyTime();
    void itsDefaultsAreTheScripts();
    void whereItIsThrownFrom();
    void theSlowestLightSetsHowFastItCanGo();

    /* How much of a light is on it (LightCatch::point()). */
    void aParAnswersInItsLightAndNotBesideIt();
    void theStepsAnswerUnderItHoweverHighItIs();
    void aBarInATrussAnswersAsTheHouseSeesIt();
    void aDrapeStopsIt();
    void onlyLights();

    /* The effect (throw.js). */
    void fromIsReadAsItLeavesAndToAllTheWay();
    void theParsComeUpInTurn();
    void theLayersColorsAndDimmerAreTheBalls();
    void theRingRunsOutFromWhereItLands();
    void eachWayItCanLand();
    void theNumbersAreTheObjects();

    /* In the runner, and in Blind. */
    void aHeadIsDarkUntilItsBeamIsOnIt();
    void leaveThemLeavesThem();
    void aCueFadeDoesNotDimIt();
    void aLitLightGoesOverAndComesBack();
    void aBarWithOneDimmerIsDarkButForItsCells();
    void itIsOverByItselfAndStaysIsNot();
    void theCuesTimeIsWhenItLands();
    void nothingIsWorkedOutWithoutOne();
    void blindReadsTheBlindLook();

private:
    /** Whether @p inst reads its script's answers as numbers, or as objects. */
    static void answerInNumbers(EffectInstance &inst, bool on);

    Doc *m_doc = nullptr;
};

#endif
