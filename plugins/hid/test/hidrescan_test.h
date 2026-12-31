/*
  Q Light Controller Plus
  hidrescan_test.h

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

#ifndef HIDRESCAN_TEST_H
#define HIDRESCAN_TEST_H

#include <QObject>
#include <atomic>

class HIDPlugin;
class FakeHIDBackend;

/* A controller that stops answering while the HID plugin opens it (a USB
   pad switching mode, re-enumerating, held "busy" by macOS): the app, the
   other devices and the plugin's own teardown never wait on it. */
class HIDRescan_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    void aStuckOpenNeverHoldsTheGui();
    void anOpenThatTakesAWhileArrivesLate();
    void aPadThatGoesMidOpenIsNotAdded();
    void aPadReplugedAtTheSamePathOpens();
    void aPadBackAtTheSamePathReplacesTheOld();
    /** inputDeviceId(): the same while a device stays, whatever its line;
     *  another for another device on the line; never reused. */
    void aDevicesIdFollowsTheDevice();
    /** A value queued before its device moved lines arrives on its line
     *  now; a gone device's goes nowhere. */
    void aQueuedValueFollowsItsDevice();
    /** A pad patched to two universes is read until the last lets it go. */
    void aPadOnTwoUniversesOutlivesOneOfThem();
    /** inputDeviceReplacement() follows a chain of in-place
     *  re-enumerations to the device there now. */
    void aReplacementChainIsFollowed();
    void aPadListedTwiceIsOneDevice();
    /** Only a game controller's usage is a controller: a Mac's own HID
     *  devices (sensors on vendor pages with a joystick's usage number,
     *  the keyboard, the trackpad, the headset buttons) never are. */
    void aMacsOwnDevicesAreNotControllers();
    /** A button read on the pad's own thread is said at once, before the
     *  main thread hears of it; a stick is not (its rest is still to be
     *  corrected); nothing once the input is closed. */
    void aButtonIsSaidAtOnce();
    void oneOpenPerPathHoweverOftenItRescans();
    void oneScanAtATime();
    void thePluginGoesWithAnOpenStuck();
    /** A USB DMX interface that could not be opened (no permission, in use)
     *  takes a patch and frames without a word: it crashed the app. */
    void anInterfaceThatDoesNotOpenIsLeftAlone();
    /** A USB DMX interface's reports: the chunks that changed, its mode, and
     *  the closing frame before it is closed */
    void whatAnInterfaceIsSent();
    /** One that takes nothing (a hung USB hub) holds up no universe, and
     *  gets the last frame when it answers again */
    void aHungInterfaceHoldsNothingUp();
    /** A USB DMX interface unplugged while a universe's thread is writing a
     *  frame to it goes once that frame is done, not under it. */
    void anInterfaceUnpluggedMidFrameWaitsForIt();

public slots:
    /** inputReadAtOnce(), on the pad's own thread */
    void slotReadAtOnce(quint32 line, quint32 channel, uchar value);

private:
    /** Release the fake and wait for every call into it to return. */
    void releaseFake();

    HIDPlugin *m_plugin = nullptr;
    FakeHIDBackend *m_fake = nullptr;
    std::atomic<int> m_atOnce { 0 };
    std::atomic<quint32> m_atOnceChannel { 0 };
};

#endif
