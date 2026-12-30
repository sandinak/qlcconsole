/*
  Q Light Controller Plus
  songsections_test.h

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

#ifndef SHOWTREESECTIONS_UI_TEST_H
#define SHOWTREESECTIONS_UI_TEST_H

#include <QObject>
#include <QList>

class Doc;

class ShowTreeSectionsUi_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void sectionRowsFoldInTheTree();
    void theSectionPageNamesAndBlocks();
    void theCommandLineRenamesTheSelectedSong();
    void theProductionPageSuggestsAScheme();
    void theListPageSuggestsAScheme();
    void plusSectionSetsTheSchemeInOneStep();
    void mergeThenRunShowsEverySection();
    /** 0.7 review 2026-12-29: on a song's row ⌘C and ⌘D did nothing, so ⌘V
     *  pasted what was copied before; + Cue was grey. */
    void aSongsRowCopiesPastesAndDuplicates();
    void plusCueOnASongsRow();
    /** The owner's pick K, 2026-12-30. */
    void plusCueStartsANewSongWithItsEmptyCue();
    /** The owner's pick C, 2026-12-30: Delete on a song did nothing. */
    void deleteOnASongAsksAndIsOneStep();
    void deleteTakesSeveralSongsOrNone();
    void runningOrderReordersTheRun();
    void timecodeAnchorsOnThePages();

private:
    /** A production of two lists, a song each: {pre, song, cue ids...}. */
    QList<quint32> twoSongs();
    /** One list of songs Opener (1.0.1, 1.0.2), Ballad (2.0.1) and Finale
     *  (3.0.1 to 3.0.3) after a preset 0.0.1. The list. */
    quint32 songList();
    Doc *m_doc = nullptr;
    QList<quint32> m_fixtures;
    quint32 m_production = 0;
};

#endif
