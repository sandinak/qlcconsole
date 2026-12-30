/*
  Q Light Controller Plus
  subcuemigrate_test.h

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

#ifndef SUBCUEMIGRATE_TEST_H
#define SUBCUEMIGRATE_TEST_H

#include <QObject>

class Chaser;
class Doc;

/* 0.7, "a cue is a cue": shows from before it, where GO played a cue's first
   sub-cue, opened from their files (ShowTreeController::migrateSubCues()
   through Doc::loadXML). Offscreen, no hardware. */
class SubCueMigrate_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    /** test-workspaces/SubCues-0.6.qlcc: a stand-in is dropped, a first
     *  sub-cue with content is folded into its cue, one with a hit of its
     *  own keeps the old rule (marked, noted); every GO and Sub GO plays
     *  the cue it did. */
    void theOlderFixtureOpensAndPlaysAsBefore();
    /** A show 0.7 saved, then changed and saved in 0.6.1 (which drops what
     *  it doesn't know: Start= on <SubCues>, SubCueHead= on their chaser,
     *  and its step 0 when it bakes): GO still plays the cue's own look,
     *  and every sub-cue is there. */
    void savedAgainBy061KeepsEverySubCue_data();
    void savedAgainBy061KeepsEverySubCue();
    /** The bench show (SUBCUES_SHOW, through GATE_ENV; skipped where the
     *  host hasn't it): opens with nothing migrated, and each GO plays the
     *  cue it did -- its own Collection, in the list's order. */
    void theBenchShowPlaysTheSameAtEachGo();

private:
    bool open(const QString &path);
    void tick(int n = 3);
    void go(Chaser *c);

    Doc *m_doc = nullptr;
};

#endif
