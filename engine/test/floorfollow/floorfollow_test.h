/*
  Q Light Controller Plus
  floorfollow_test.h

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

#ifndef FLOORFOLLOW_TEST_H
#define FLOORFOLLOW_TEST_H

#include <QObject>

class Doc;

class FloorFollow_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    /* The arithmetic (FloorFollow). */
    void theLevelIsFullNearAndOutAtTwiceTheRadius();
    void withinRadiusTakesEachAndOffTakesNone();
    void theSettingsComeFromTheLook();
    void aSavedOneCellModeLoadsAsWithinRadius();
    void whatCountsAsAFloorLight();

    /* The follow spot (followspot.js through EffectInstance). */
    void theScriptDeclaresTheFloor();
    void theStepBarFollowsTheSubjectCellByCell();
    void theModeChangedWhileItPlays();
    void offLeavesTheFloorToTheScene();
    void aFloorLightEasesOverFloorFade();
    void anUplightDimsByItsDimmer();
    /* The trail behind the subject (Leaves a Trail). */
    void aTrailGoesOutOverTheTrailTime();
    void aTrailThatStaysPaintsTheStep();
    void theTrailChangedWhileItPlays();

    /* Phase 2: a target on a light, and what focusing to it keeps. */
    void aTargetOnALightStandsOnItsTop();
    void focusingToALightKeepsAnObservation();
    void observationsAreKeptWithTheShow();
    void aFitFindsTheOffsetsThePointsAgreeOn();
    void pointsThatDisagreeSayTheLightMoved();
    void theFocusReportListsTheMeasuredPoints();
    void takingTheFitIsAskedForAndGuarded();

private:
    Doc *m_doc = nullptr;
};

#endif
