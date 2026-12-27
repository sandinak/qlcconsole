/*
  Q Light Controller Plus - Test Unit
  modifierwalk_test.h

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

#ifndef MODIFIERWALK_TEST_H
#define MODIFIERWALK_TEST_H

#include <QTemporaryDir>
#include <QObject>

class App;

/* The whole App on a computer set up like one that ran QLC+: the user's
   channel modifiers in QLC+'s folder, linked into qlcconsole's at start.
   An older show that only names one is opened and saved: the saved show must
   carry it.

   With QLC_WALK_MODIFIERS=<folder of .qxmt files> and QLC_WALK_SHOW=<show>
   the same walk runs on copies of real files (every test program gets a HOME
   of its own, common/testsettings.cpp, so files in the caller's HOME are
   never seen). */
class ModifierWalk_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    /** Open the show, save it: every modifier of the user's that a light
     *  uses is in the saved file, whole, and works from that file alone. */
    void aLinkedModifierGoesIntoTheShow();

private:
    QTemporaryDir m_home;
    App *m_app = nullptr;
};

#endif
