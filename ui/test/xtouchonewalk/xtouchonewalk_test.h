/*
  Q Light Controller Plus - Unit test
  xtouchonewalk_test.h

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

#ifndef XTOUCHONEWALK_TEST_H
#define XTOUCHONEWALK_TEST_H

#include <QTemporaryDir>
#include <QObject>

/* The steps of docs/features/control-surfaces.md, "Checking your board" ▸
   "Behringer X-Touch One", walked press by press in the whole app with a
   simulated board: what the help tells a person to look for is on the
   window's footer and on the board. Its pictures go to QLC_SHOT_DIR. */
class XTouchOneWalk_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void theHelpsStepsWalked();

private:
    QTemporaryDir m_settings;
};

#endif
