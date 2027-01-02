/*
  Q Light Controller Plus - qlcconsole fork
  scriptwatch_test.h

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

#ifndef SCRIPTWATCH_TEST_H
#define SCRIPTWATCH_TEST_H

#include <QObject>
#include <QTemporaryDir>

class Doc;

/* Scripts that never come to an end: stopped, said, and not run again,
   instead of holding the app (an effect's) or every RGB Matrix (one's). */
class ScriptWatch_Test final : public QObject
{
    Q_OBJECT

public:
    /** For a script: wait, as it does for its turn on a busy computer */
    Q_INVOKABLE void holdUp(int ms);

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void onlyWhatRunsTooLongIsStopped();
    void oneThatIsHeldUpIsNotStopped();
    void anEffectThatNeverReadsInIsRefused();
    void anEffectWhoseTickNeverEndsIsStoppedAndSaid();
    void anEffectWhoseTickThrowsIsSaidOnce();
    void aMatrixThatNeverEndsLetsTheOthersRun();
    void aMapFarBiggerThanTheMatrixIsNotTaken();

private:
    QString script(const QString &name, const QString &js);

    QTemporaryDir m_dir;
    Doc *m_doc = nullptr;
};

#endif
