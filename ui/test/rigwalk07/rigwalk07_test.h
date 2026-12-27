/*
  Q Light Controller Plus - Test Unit
  rigwalk07_test.h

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

#ifndef RIGWALK07_TEST_H
#define RIGWALK07_TEST_H

#include <QObject>

class App;

/* The 0.7 rig day's effect steps walked the way a person walks them: the
   whole App offscreen, a small show with the rig's names opened with File ▸
   Open Recent, then the Show Tree's cue, the Library's groups, + Layer,
   ✎ Workbench, + Effect ▾ ▸ Effect Palette…, the effect browser's search and
   row, Keep on This Layer, ↩ Show Tree, Operate and GO. A picture after
   every step and a notes file ($QLC_SHOT_DIR), and the DMX the cue then
   sends sampled over time and described (which way, how fast, what
   colours), so the bench step's On stage line is written from what the app
   does. */
class RigWalk07_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void cleanupTestCase();

    /** Mirror Ball on the step bars, the FART fences and the tower bars. */
    void mirrorBallOnTheSet();
    /** Matrix Veins on a pixel matrix (eight tower bars as one group). */
    void matrixVeinsOnThePixelMatrix();

private:
    App *m_app = nullptr;
};

#endif
