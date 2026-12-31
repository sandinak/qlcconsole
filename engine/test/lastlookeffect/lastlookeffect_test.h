/*
  Q Light Controller Plus - Unit test
  lastlookeffect_test.h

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

#ifndef LASTLOOKEFFECT_TEST_H
#define LASTLOOKEFFECT_TEST_H

#include <QObject>

class Doc;
class LastLookEffect_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void init();
    void cleanup();

    void holdAssertsForceLTP();
    void holdIsABaseUnderTheShow();
    void aLaterCueTakesItsFixturesFromTheHold();
    void aShowTreeCueTakesItsLightsFromTheHold();
    void aTimelineOfGroupLooksHoldsItsLastLook_data();
    void aTimelineOfGroupLooksHoldsItsLastLook();
    void holdSurvivesTheUniverseFrame();
    void clearReleases();
    void emptyHoldIsInactive();
    void releaseFixtureYieldsOnlyThatFixture();
    void registrationCycle();
    void addHoldAccumulates();
    void concurrentStress();

private:
    Doc* m_doc;
};

#endif // LASTLOOKEFFECT_TEST_H
