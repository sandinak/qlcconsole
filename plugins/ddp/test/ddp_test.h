/*
  Q Light Controller Plus
  ddp_test.h

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef DDP_TEST_H
#define DDP_TEST_H

#include <QObject>

class Ddp_Test final : public QObject
{
    Q_OBJECT

private slots:
    void itIsANetworkOutputWithTargets();
    /** The header WLED reads: version 1, push, sequence, RGB/RGBW type,
     *  display id 1, offset and length big-endian. */
    void thePacketHeaderIsDdps();
    /** One universe: its channels from its address, at its offset. */
    void oneUniverseGoesAsOneFrameWithPush();
    /** A long string over several universes: one run with no gaps, sent
     *  once every universe gave its part, whole LEDs per packet, PUSH on
     *  the last only. */
    void severalUniversesAreOneRunSentWhenAllHaveCome();
    /** RGBW: the RGBW data type, and 1,440-byte packets (360 LEDs). */
    void rgbwIsSaidInTheDataType();
    /** An unchanged frame goes only once a keep-alive, so the device does
     *  not time out, and Wi-Fi is spared. */
    void anUnchangedFrameGoesOnlyAsAKeepAlive();
    /** The computer's time set back never holds a keep-alive up */
    void theKeepAliveDoesNotReadTheWallClock();
    /** A universe that does not come round does not hold the others up. */
    void aLateUniverseDoesNotHoldUpTheFrame();
    /** Two devices on one output: each its own frame. */
    void twoDevicesAreSentApart();
    void aRefusedSendIsSaidAndGoesAgain();
    void noIpSendsNothingAndSaysSo();
};

#endif
