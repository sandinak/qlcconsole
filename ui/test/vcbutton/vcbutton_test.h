/*
  Q Light Controller
  vcbutton_test.h

  Copyright (C) Heikki Junnila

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

#ifndef VCBUTTON_TEST_H
#define VCBUTTON_TEST_H

#include <QObject>

class Doc;
class VCButton_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();

    void init();
    void cleanup();

    void initial();
    void function();
    void action();
    void intensity();
    void bgcolor();
    void fgcolor();
    void resetColors();
    void iconPath();
    void on();
    void keySequence();
    void reviewIndex();
    void copy();
    void load();
    void save();
    void customMenu();
    void toggle();
    void flash();
    /** The keyboard fuzz test (12-30): a Flash's key held down, and Shift let
     *  go first, Ctrl held with it, the keyboard gone elsewhere, another page
     *  in front, Design, its frame disabled: the light goes off every time. */
    void aHeldFlashKeyIsAlwaysLetGo_data();
    void aHeldFlashKeyIsAlwaysLetGo();
    /** The same for a pad on a board: Design, or its frame disabled. */
    void aHeldFlashPadIsAlwaysLetGo_data();
    void aHeldFlashPadIsAlwaysLetGo();
    /** The console's keys work while a cue list or a fader in it has the
     *  keyboard; keys it has no use for stay the list's, and a text field
     *  keeps them all. */
    void theConsolesKeysWorkFromAListInIt();
    /** 0.7: ⌘ (Ctrl) with a letter is the app's, never the widget's on it. */
    void commandAndALetterIsNotTheLetter();
    void stopAllIsTheOneAllOffPath();
    void stepButtonsOnATreeListGoThroughTheOneGoPath();
    void stepButtonsOnAPlainChaserStepDirectly();
    void flashPlaysAHit();
    void toggleRestartsAFinishedOneShot();
    void toggleWithoutAOneShotTurnsOff();
    void firesAHitByIdentity();
    void hitSavesAndLoads();
    void pickerHasAHitsSection();
    void severalHitsFireTheArmedOne();
    void severalHitsSaveLoadAndDrop();
    void hitButtonMapAsksAndChecks();
    void input();
    /** Q369 review: a Blackout key resending a value while held is one press. */
    void blackoutResentWhileHeldIsOnePress();
    /** Q369 review: the hold sets the direction decided at the press. */
    void blackoutHoldKeepsTheDirectionOfThePress();
    /** Q369 review: a Blackout button's own computer key is held in Operate. */
    void blackoutButtonsOwnKeyIsHeld();
    /** Q369 re-review A: a VC Blackout key's release is matched on the key
     *  alone (a modifier let go first, a stray Ctrl). */
    void blackoutKeyReleaseMatchesTheKeyAlone();
    /** Q369 re-review B: a release in Design still reaches the guard. */
    void blackoutReleaseInDesignIsNotLost();
    /** A replug's dump of "pressed" does not press the button (said once);
     *  a release then press inside the window does. */
    void aReplugDumpDoesNotPress();
    void paint();

    // https://github.com/mcallegari/qlcplus/issues/116
    void toggleAndFlash();

private:
    Doc* m_doc;
};

#endif
