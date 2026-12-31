/*
  Q Light Controller Plus - Test Unit
  powerdistribution_test.h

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

#ifndef POWERDISTRIBUTION_TEST_H
#define POWERDISTRIBUTION_TEST_H

#include <QObject>

class PowerDistribution_Test final : public QObject
{
    Q_OBJECT

private slots:
    void defaults();
    void sourcesAndCircuits();
    void assignUnassignFixture();
    void reassignMovesFixture();
    void directSourceAutoCreatesCircuit();
    void xmlRoundTrip();

    void aPixelBarWithNoPowerIsGuessedPerFixtureNotPerChannel();
    void guessesForMoversDimmerPacksAndUnlitFixtures();
    void aRatedFixtureScalesWithItsLevel();
    void theLoadGroupsByTypeBiggestFirst();

    /* The .venue file (Venue::exportToFile/importFromFile/sectionsInFile):
       the circuits travel, this show's fixture assignments don't. */
    void venueFileCarriesCircuitsNotFixtures();
    void venueFileRefusesWhatIsNotAVenue();
    /** Cut off anywhere: the show keeps the power it has */
    void aCutOffVenueFileReplacesNothing();
};

#endif
