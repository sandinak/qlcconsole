/*
  Q Light Controller Plus
  followspotcue_test.h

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

#ifndef FOLLOWSPOTCUE_TEST_H
#define FOLLOWSPOTCUE_TEST_H

#include <QObject>
#include <QString>

class App;
class QTemporaryDir;
class ShowTreeView;

class FollowSpotCue_Test : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    void aCueFollowSpotMovesFromEveryRoute();
    void theStickIsWhicheverPadIsPatched();
    /** A show in a folder called "followspot ...": its other effects are not
     *  follow spots (no "no stick" in the footer), its follow spot is. */
    void aFolderCalledFollowspotMakesNoFollowSpot();
    void everyCueSelectedShowsItsEffect();
    void hisShow();
    /** A worn DUALSHOCK 4 (and Xbox pad) whose sticks rest at +0.10 / -0.07:
     *  once connected nothing moves, full travel still reaches both ends,
     *  a held push is kept, a stick left off the middle is said once with
     *  Centre Sticks (the notice line, the Controller Test window, View +
     *  LS), and a remembered rest is used next time. */
    void aWornStickMovesNothing();
    void everyCueFiresItsEffects();
    void theDpadStepsTheSpeedAndTheRightStickIsFine();
    void theDpadSizesTheBeamAndSavePositionsKeepsIt();
    /** Where the operator stands: the Followspot editor's Operator row, the
     *  pad's LS-and-push recalibration, the footer's "from SL tower", the
     *  stick turned, and the Rig Overview's Operator views. */
    void theOperatorViewpointTurnsTheStick();
    /** A pad that stops answering while it is opened (the bench's clone
     *  after View + Menu): the footer names it, the app stays live. */
    void aControllerThatHangsIsNamedInTheFooter();
    /** Floor Lights changed in the Look Editor while its cue plays
     *  (bench NF3-NF5): only Off and Within Radius offered; Within
     *  Radius, the subject walking, then Off. */
    void floorLightsChangedWhileTheCuePlays_data();
    void floorLightsChangedWhileTheCuePlays();

private:
    bool open(const QString &path);
    ShowTreeView *showTree() const;

private:
    App *m_app = nullptr;
    QTemporaryDir *m_pluginDir = nullptr;
    QTemporaryDir *m_stickSettings = nullptr;
};

#endif
