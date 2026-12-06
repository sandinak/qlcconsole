/*
  qlcconsole
  uxeval_test.h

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

#ifndef UXEVAL_TEST_H
#define UXEVAL_TEST_H

#include <QObject>

class App;

/* The 2026-12-05 workflow evaluation: a show started from File > New and
   from the classroom template, written and run the way a person with a clear
   idea and little app knowledge does it -- the real widgets, clicked, typed
   and dragged offscreen. Each step is recorded (what was done, whether its
   control was on the screen, what came back) with a picture, into
   $QLC_SHOT_DIR/uxeval/steps.json. Report-only: the flows pass; the
   findings are in the record. */
class UxEval_Test : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    void f01_launchAndNewShow();
    void f02_rigFromNothing();
    void f03_startFromTemplate();
    void f04_writeSongs();
    void f05_valuePickers();
    void f06_effects();
    void f07_hit();
    void f08_runWithMouse();
    void f09_runWithBoard();

private:
    App *m_app = nullptr;
};

#endif
