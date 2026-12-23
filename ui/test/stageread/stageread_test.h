/*
  Q Light Controller Plus - qlcconsole
  stageread_test.h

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

#ifndef STAGEREAD_TEST_H
#define STAGEREAD_TEST_H

#include <QObject>

class App;

/* A proof, not a test of the suite: what a copy of a real show puts on
   the stage in Design, with no board and no plugin, after it is opened
   and after its first cue is clicked in the Show Tree. */
class StageRead_Test : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void theShowCopysStage();

private:
    void settle(int ms);
    QString stage(quint32 uni, int addr, int n) const;

    App *m_app = nullptr;
};

#endif
