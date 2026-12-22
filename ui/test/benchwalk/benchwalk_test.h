/*
  Q Light Controller Plus - Test Unit
  benchwalk_test.h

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

#ifndef BENCHWALK_TEST_H
#define BENCHWALK_TEST_H

#include <QObject>

class App;

/* A bench step walked the way a person walks it: the whole App, the real
   menu actions, buttons, tab bar, filter and right-click menu, a picture
   of the window after every step (QLC_SHOT_DIR), and each thing the step
   says checked on the screen. A step that is wrong fails here first. */
class BenchWalk_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void cleanupTestCase();

    /** Bench D10: a show saved in the Everything view, View ▸ Workspace ▸
     *  qlcconsole, cue 0.0.3 Announcer clicked, Operate (the Show Tree
     *  stays in front), Wash-Red found with the Library's
     *  filter and opened from its right-click menu, Play Live, Record as a
     *  Cue: the wash never dips, the new cue lands after Announcer. */
    void d10RecordAsACueFromTheLibraryInOperate();

    /** Operate leaves the tab in front, so Space is tried on every one of
     *  them with the keyboard on the tab bar and on the Show Tree's cues:
     *  only the Run tab's Space is GO. */
    void spaceInOperateIsGoOnTheRunTabOnly();

    /** Bench steps for the 0.6.0 rig day, each walked in the qlcconsole
     *  view from a show just opened with File ▸ Open Recent. */
    /** 1: Art-Net output to two nodes, on the Connections page. */
    void s1ArtNetOnTheConnectionsPage();
    /** 2: ⌘↩ and the Run tab's Space held down 2 s: one GO each. */
    void s2GoHeldDownFiresOnce();
    /** 2b: Space typed in the Run tab's Cue # box is no GO (Design and
     *  Operate) and types nothing; Space on the cue list is one GO. */
    void s2bSpaceInTheCueBoxIsNoGo();
    void s2cSpaceNeverGoesFromAFieldOrTheCheck();
    /** 3: Operate, the Run tab's Stop: Press Again, then it stops. */
    void s3RunTabStopNeedsTwoPresses();
    /** 4: Operate, a click on a Run tab row picks it; Enter or Load: standby. */
    void s4AClickInOperateOnlyPicks();
    /** 5: a Blackout key held a second in Operate; a short press does nothing. */
    void s5aBlackoutKeyNeedsAHold();
    /** 5: the Grand Master fader waits to pick up after a show opens. */
    void s5bGrandMasterPicksUpAfterALoad();
    /** 7: ALL OFF (Stop All) and the fountains: Light to 0, a Switch held. */
    void s7AllOffAndTheFountainRelays();

private:
    App *m_app = nullptr;
};

#endif
