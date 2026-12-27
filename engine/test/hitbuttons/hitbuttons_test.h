/*
  Q Light Controller Plus - Unit test
  hitbuttons_test.h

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

#ifndef HITBUTTONS_TEST_H
#define HITBUTTONS_TEST_H

#include <QObject>

/** The show's hit buttons: the
 *  defaults, what a show saves of them, and the button each hit keeps. */
class HitButtons_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    /** RT + A B X Y are H1 to H4 and the D-pad the show's; the X-Touch's
     *  four, the MaizeDMX's 1-10 and the nanoKONTROL2's S keys H1 up. */
    void theDefaults();
    /** Only what differs is saved; an unknown board's stays; Busking too. */
    void theShowSavesWhatItChanged();
    /** Any key can take a hit: the one that had it lets go; a board goes back to its default alone. */
    void aHitMovesToAnotherKey();
    /** A show with a wrong or newer entry loads the rest. */
    void aDamagedEntryIsSkipped();
    /** A show's hit keeps its button when another is added, deleted, moved
     *  or brought back by undo; hits never live together may share one. */
    void aShowHitKeepsItsButton();
    /** ... and through the file. */
    void theButtonIsInTheFile();
    /** H numbers play the cue in preview's own hits, by number. */
    void aButtonNeverPlaysAnotherHit();

private:
    class Doc *m_doc = nullptr;
};

#endif
