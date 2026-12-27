/*
  Q Light Controller Plus
  spreadlayer_test.h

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

#ifndef SPREADLAYER_TEST_H
#define SPREADLAYER_TEST_H

#include <QObject>

class SpreadLayer_Test final : public QObject
{
    Q_OBJECT

private slots:
    void offIsAllTogether();
    void forwardAndReverseRunAcross();
    void fromTheCentreAndFromTheEnds();
    void wingsMirror();
    void blocksShare();
    void anAxisPutsThemInItsOwnOrder();
    void theSettingsComeFromTheEffect();
    void outFromAndAroundATarget();
    void thePreviewSeesWhatTheEffectGets();
    void everyScriptThatTakesItUsesIt();
    /** The Direction names are the way the wave is seen to run (they read
     *  backwards on most effects): turned() on every axis, and every shipped
     *  script played and watched. */
    void turnedNamesTheWayItRuns();
    void everyWaveRunsTheWayItsNameSays_data();
    void everyWaveRunsTheWayItsNameSays();
    void theHostSpreadReachesTheScript();
    /** A wave run Once or N times with the host's spread: the spread is
     *  each head's start delay, so every head plays whole cycles floor to
     *  floor, and the run ends when the last head is done. Loop keeps the
     *  phase offset. */
    void aSpreadWaveRunOnceDelaysEachHead_data();
    void aSpreadWaveRunOnceDelaysEachHead();
};

#endif
