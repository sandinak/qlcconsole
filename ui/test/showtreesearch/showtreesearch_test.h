/*
  Q Light Controller Plus - Test Unit
  showtreesearch_test.h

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

#ifndef SHOWTREESEARCH_TEST_H
#define SHOWTREESEARCH_TEST_H

#include <QObject>
#include <QList>

class Doc;

/* Search this tree: the field above the Show Tree (ShowTreeView::treeSearchField). */
class ShowTreeSearch_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    /** Cue number, cue name, cue list, production, layer name and what a
     *  layer holds (group, palette) each find their row, case-insensitive. */
    void matchesNumberNameAndWhatLayersHold();
    /** A match's rows above it stay, open; the rest are hidden; the match is
     *  marked by more than colour (bold, underlined). */
    void ancestorsStayAndMatchesAreMarked();
    /** Up / Down move the mark; Return selects it (a click's path) and plays
     *  or GOes nothing; the show, the undo stack and the output are untouched. */
    void returnSelectsWithoutGo();
    /** Esc clears the field, shows every row and puts the open rows back, the
     *  selection kept. */
    void escPutsTheTreeBack();
    void aMatchShowsWhatItHolds();
    void clearingStaysOnTheSelection();
    /** No match: the tree says so. */
    void noMatchSays();
    /** A rebuild during a search (an edit elsewhere) keeps the search. */
    void aRebuildKeepsTheSearch();
    /** In Operate it works, read-only. */
    void worksInOperateAndChangesNothing();
    /** Cmd+F in the tree goes to the search, in the Library to its filter. */
    void findGoesToTheSearchFromTheTree();
    /** A show of 500 cues narrows in well under 100 ms, with the real debounce
     *  typed in from the field. */
    void aBigShowFiltersFast();
    /** Pictures at three sizes (QLC_SHOT_DIR). */
    void shots();

private:
    Doc *m_doc = nullptr;
};

#endif
