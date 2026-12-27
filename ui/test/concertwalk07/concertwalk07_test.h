/*
  Q Light Controller Plus - Test Unit
  concertwalk07_test.h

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

#ifndef CONCERTWALK07_TEST_H
#define CONCERTWALK07_TEST_H

#include <QObject>

class App;

/* The four 0.7 concert effects (Matrix Zips, Beam Shapes, Laser Pattern
   Chase, Step Climb) and the effect browser's tabs, walked the way a person
   walks them: the whole App offscreen, a small show with DanceHysteria-0.1's
   names opened with File ▸ Open Recent, then the Show Tree's cue, the
   Library's group, + Layer, ✎ Workbench, + Effect ▾ ▸ Effect Palette…, the
   tab the effect is filed under, its row, its settings, Keep on This Layer,
   ↩ Show Tree, Operate and GO. A picture after every step and a notes file
   ($QLC_SHOT_DIR), and the DMX the cue then sends sampled and described. */
class ConcertWalk07_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void cleanupTestCase();

    /** Matrix Zips, back and forth, upward, on the trusses' pixel bars. */
    void matrixZipsOnTrussInt();
    /** Step Climb on the three step rows. */
    void stepClimbOnTheSteps();
    /** Beam Shapes, a fan snapping to a curtain, on the two-arm beams. */
    void beamShapesOnTheUpstageBeams();
    /** Laser Pattern Chase on the show's own lasers. */
    void laserPatternChaseOnTheShowsLasers();
    /** Laser Pattern Chase on a laser with a pattern channel. */
    void laserPatternChaseOnAPatternLaser();
    /** Every effect once, on the tab it is filed under. */
    void theTabsHoldEveryEffectOnce();

private:
    App *m_app = nullptr;
};

#endif
