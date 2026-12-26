/*
  Q Light Controller Plus - Test Unit
  ptouchwalk_test.h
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

#ifndef PTOUCHWALK_TEST_H
#define PTOUCHWALK_TEST_H

#include <QObject>

class App;

/* The bench's P-touch steps walked in the whole app: Fixtures ▸ Patch List…,
   a fixture right-clicked, Print Label…, the Brother stock and the tape, and
   Print, with a printer on USB, one paired over Bluetooth, and none. The
   printer is a stand-in that answers as a PT-P710BT does; a picture after
   each step and a notes file ($QLC_SHOT_DIR). The real one is the bench's. */
class PTouchWalk_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    void printALabel_data();
    void printALabel();

private:
    App *m_app = nullptr;
};

#endif
