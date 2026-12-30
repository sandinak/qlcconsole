/*
  Q Light Controller Plus
  cuelink_test.h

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

#ifndef CUELINK_TEST_H
#define CUELINK_TEST_H

#include <QObject>
#include <QString>
#include <QList>

class FixtureGroup;
class Chaser;
class Doc;

/** Link and Loop of a Show Tree cue (docs/design/CUE_LINK_LOOP.md). */
class CueLink_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void aLinkGoesOnToItsCue();
    void autoFollowTakesTheLink();
    void backGoesToWhereTheLinkCameFrom();
    void aLinkToASkippedCuePlaysTheNextOne();
    void aSkippedCuesLinkIsNotTaken();
    void aCountedLoopPlaysItsTimesThenGoesOn();
    void aCountedLoopGoesRoundOnGoToo();
    void aLoopUntilGoGoesRoundUntilGo();
    void goAnywhereInTheLoopLeavesIt();
    void goLeavesALoopAtTheEndOfTheList();
    void aJumpCountsTheLoopFromTheStart();
    void backUndoesTheCount();
    void backIntoALoopThatIsOverStaysOver();
    void aLoopWithOneCueLeftHoldsIt();
    void goingRoundByItselfIsNoPress();
    void aLoopedCueLooksAsFromTheTop();
    void loopingTheListItselfStillWorks();
    void theStepsAheadFollowLinks();
    void editingAroundALoopKeepsIt();
    void aLinkToADeletedCueGoesToTheNext();
    void duplicatePasteAndSubCues();
    void refusedLinks();
    void savedReadBackAndUndone();
    void typed_data();
    void typed();
    void typedMistakes();
    void loopOffOnAnyCueOfTheLoopEndsIt();
    void aCueSheetNamesTheLink();

private:
    /** A list of cues, cue i setting dimmer 0 to 10 * (i + 1), no fades;
     *  each waits for GO, or (@a hold >= 0) follows on after that many ms. */
    quint32 list(int cues, int hold = -1);
    void hold(int cue, int ms);
    Chaser *chaser() const;
    void go();
    void back();
    void tick(int n = 1);
    /** The cue on stage by its place, from 1 (0: none), after a few ticks. */
    int at(int ticks = 3);
    /** The cues the list goes through by itself in @a ticks, as "1 2 3". */
    QString run(int ticks);
    int level(int channel = 0) const;

    Doc *m_doc = nullptr;
    FixtureGroup *m_group = nullptr;
    quint32 m_list = 0xFFFFFFFF;
    QList<quint32> m_cues;
};

#endif
