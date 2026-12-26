/*
  Q Light Controller Plus - Test Unit
  inputdevicenotices_test.h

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

#ifndef INPUTDEVICENOTICES_TEST_H
#define INPUTDEVICENOTICES_TEST_H

#include <QObject>
#include <QTemporaryDir>

class IOPluginStub;
class Doc;

class InputDeviceNotices_Test final : public QObject
{
    Q_OBJECT

private slots:
    void aPadOfTheSameNameIsNotTakenOverSilently_data();
    void aPadOfTheSameNameIsNotTakenOverSilently();
    /** Two universes wait for one name, one spare is free: only the first
     *  (where a replugged spare goes) is told to replug it. */
    void onlyTheFirstWaitingUniverseIsToldToReplug();
    void initTestCase();
    void init();
    void cleanup();

    void aDisconnectIsSaidOnceSettled();
    void aPadAsleepWhileIdleIsSaidAndRepatchedWhenWoken();
    void aReconnectIsSaidAndClearsTheFooter();
    void aFlapIsNotSaid();
    void absentWhenTheShowOpensIsSaid();
    void anotherDesksDeviceIsNotSaid();
    void aDeviceNotUsedHereIsNotSaid();
    void theRunTabsRemotesSayWhatDropped();
    void onlyDeviceInputsCount();
    void theDefaultSettleIsTwoAndAHalfSeconds();
    void aControllerSlotSaysWhichIsInUse();
    void anotherPadIsOfferedAndAdopted();
    // Phase R (CONTROL_SURFACES_EVAL §7)
    /** An unplug names what stops working with the device. */
    void namesLostJobs();
    /** A repatch says what moves first; Cancel leaves the patch. */
    void repatchWarnsAndLists();
    /** After a sleep: "Slept 40 s, finding devices…", once. */
    void wakeNoticeSaysSlept();
    /** A device missing before the sleep is said again, in amber, once the
     *  wake settles: the wake line never leaves the lost stop unsaid. */
    void aDeviceStillMissingAfterAWakeIsSaidAgain();
    /** The stop's first value after a replug, ignored as the desk's state
     *  dump, is said in the notices; a double tap after it is not ignored. */
    void anIgnoredStopDumpIsSaid();
    /** Another app on a board (SurfaceSetup::boardTaken()): amber when it is
     *  known, plain when not, and plain when the board is ours again. */
    void anotherAppOnABoardIsSaid();
    /** This computer's STOP on the unplugged device is named, though the
     *  unplug made it not live before the notice; again after a wake. */
    void namesThisComputersStopWhenItsDeviceGoes();
    /** A repatch says the desk roles stay with their device, not move. */
    void repatchSaysTheDeskStaysWithItsDevice();
    /** Two drops are a cable or a hub: "dropped off USB twice in 2 minutes",
     *  amber, even when it is back; the first drop alone is as before. */
    void aSecondDropIsCountedAndNamesTheHub();
    /** Two devices that go together: the hub they share. */
    void devicesThatDropTogetherShareAHub();
    /** A computer's sleep takes every USB device: no drop. */
    void aSleepIsNoDrop();
    /** A board back but silent stands in the readiness footer until it
     *  sends something. */
    void aBoardBackButSilentStaysUntilItSpeaks();
    /** One missing as the show opened, and connected since: nobody need see it. */
    void aLateDeviceResolvesItsWarning();
    /** A missing DualSense: the notice carries the pad for its How to
     *  Connect… button, and the footer's fixes offer it, at every level. A
     *  missing MIDI board has none. */
    void aMissingPadOffersHowToConnect();
    /** Which pad, from its name or its profile; its steps name its own
     *  buttons, for each computer. */
    void pairingStepsNameThePadsButtons();
    /** The window says, live, when the pad is here; a different pad here
     *  can be used with one click. Pictures into QLC_SHOT_DIR. */
    void thePairingWindowFollowsThePad();

private:
    Doc *m_doc = nullptr;
    IOPluginStub *m_stub = nullptr;
    QTemporaryDir m_settings;
};

#endif
