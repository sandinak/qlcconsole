/*
  Q Light Controller Plus - qlcconsole fork
  roundtrip_test.h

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

#ifndef ROUNDTRIP_TEST_H
#define ROUNDTRIP_TEST_H

#include <QObject>
#include <QTemporaryDir>

class App;

/* Open, save, open again: every show in the repo, through the app itself.
   Nothing the first file has is lost, and the second save says the same as
   the first. */
class RoundTrip_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void nothingIsLost_data();
    void nothingIsLost();
    /** A stage whose every length, angle and size is no number, or has no
     *  end: it opens, and none of it is there after a save */
    void numbersNoStageHas_data();
    void numbersNoStageHas();
    /** Not in the gate: ROUNDTRIP_DAMAGED=100,250 opens, plays and saves the
     *  shows damaged in the ways 100 to 249 (tools/showfuzz) */
    void damagedShowsNeverStopTheApp();
    /** Not in the gate, Linux only: with tools/showfuzz/cutshort.c preloaded,
     *  each file call of a Save (then of the recovery copy) fails, or is
     *  where the app is killed, in turn */
    void aSaveCutAnywhereKeepsAWholeShow_data();
    void aSaveCutAnywhereKeepsAWholeShow();

private:
    QTemporaryDir m_home;
    QByteArray m_realHome, m_realProfile;
    App *m_app = nullptr;
};

#endif
