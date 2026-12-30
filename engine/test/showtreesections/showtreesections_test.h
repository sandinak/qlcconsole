/*
  Q Light Controller Plus
  showtreesections_test.h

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

#ifndef SHOWTREESECTIONS_TEST_H
#define SHOWTREESECTIONS_TEST_H

#include <QObject>
#include <QList>

class Doc;

class ShowTreeSections_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // The scheme (pure)
    void schemeKeysForEachPreset();
    void sectionsGroupByTheScheme();
    void manualSectionsBeginAtTheirCues();
    void aSchemeIsSuggestedFromTheNumbers();
    void aCueAddedInASectionStaysInIt();

    // Merge (pure)
    void mergeKeepsOrderNumbersAndTracking();
    void mergeRenumbersOnlyOnAClash();
    void mergeKeepsACueOnlyStart();

    // The controller
    void controllerSongsByDefault();
    void controllerSectionsAndBlock();
    void mergeInTheShowPlaysEveryList();
    void sectionsSaveAndLoad();
    void usageInASection();
    void renumberSongTidiesEachPart();
    void renumberSongUnderHundreds();

    // A new song's empty first cue
    void theFirstCueAddedToASongIsItsEmptyOne_data();
    void theFirstCueAddedToASongIsItsEmptyOne();
    void aFirstCueThatHoldsAnythingStays_data();
    void aFirstCueThatHoldsAnythingStays();
    void typedCuesStartANewSong();

    // Delete a song
    void deletingASongIsOneStep_data();
    void deletingASongIsOneStep();
    void typedDeleteSongAsksFirst();
    void whatGoesAndStaysWithASongIsSaid();

    // Tonight's running order (ro)
    void runningOrderPureRules();
    void runningOrderPlaysInTheChaser();
    void runningOrderSavesLoadsAndResets();

private:
    Doc *m_doc = nullptr;
    QList<quint32> m_fixtures;
};

#endif
