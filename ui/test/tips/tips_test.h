/*
  Q Light Controller Plus - Unit test
  tips_test.h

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

#ifndef TIPS_TEST_H
#define TIPS_TEST_H

#include <QObject>

class QStatusBar;
class TipChip;
class Doc;

/* Tips (docs/design/TIPS.md, UX-85): once, in Design only, with an off
   switch, per tip and for all, and a way to bring them back. */
class Tips_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void cleanupTestCase();

    /** Every tip has a unique id, a sentence of at most 90 characters, at
     *  least one level, and a Help page that exists. */
    void everyTipIsComplete();
    /** The Help's Tips section names every tip, so it can't drift. */
    void theHelpListsEveryTip();
    /** A trigger in Design shows the tip in the chip. */
    void aTriggerInDesignShowsTheTip();
    /** No tip in Operate. */
    void noTipInOperate();
    /** No tip while a rehearsal runs. */
    void noTipInARehearsal();
    /** A tip on screen goes the moment the show goes to Operate, unseen. */
    void aTipGoesWhenOperateStarts();
    /** Got It: never again, across a restart (the setting, not memory). */
    void gotItSticks();
    /** On screen 10 s with the window in front is seen; in the background
     *  it is not; after a minute it goes. */
    void tenSecondsInFrontIsSeen();
    /** Don't Show This Tip turns that one off; the others still show. */
    void dontShowThisTipTurnsOneOff();
    /** Turn Off Tips: none shows, and the chip says how to get them back. */
    void turnOffTipsStopsAll();
    /** Show Tips Again brings back the tips and the offers' Never answers,
     *  and leaves other settings alone. */
    void showTipsAgainBringsThemBack();
    /** A tip shows only at the levels it is for. */
    void aTipShowsOnlyAtItsLevels();
    /** No two tips within 10 minutes, none in the 2 minutes after a show opens. */
    void theGapAndTheQuietStartHold();
    /** No tip over a dialog or a notice, and none headless. */
    void noTipWhenBusyOrHeadless();
    /** A Teaching show's Tips for students wins over this computer's off
     *  switch, is saved with the show, hides Turn Off Tips, and keeps
     *  seen per show file. */
    void aTeachingShowCanTurnTipsOn();
    /** All Tips… lists every tip; unticking one turns it off. */
    void allTipsTurnsOneOff();

private:
    TipChip *showOne(const QString &id);

    Doc *m_doc = nullptr;
    QStatusBar *m_bar = nullptr;
    TipChip *m_chip = nullptr;
};

#endif
