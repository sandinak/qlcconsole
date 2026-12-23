/*
  Q Light Controller Plus
  wledpixels_test.h

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef WLEDPIXELS_TEST_H
#define WLEDPIXELS_TEST_H

#include <QObject>

/* A WLED patched as its LEDs: one RGB (or RGBW) head per LED, over Art-Net
   or sACN, spanning universes as WLED takes them. */
class WledPixels_Test final : public QObject
{
    Q_OBJECT

private slots:
    void aWledOfFiftyLedsIsFiftyRgbHeadsInOneUniverse();
    void aWledOfFourHundredLedsSpansThreeUniversesAsWledLaysThemOut();
    void aWledFromALaterAddressStartsItsNextUniverseOnAnLed();
    void rgbwLedsTakeFourChannelsAndFillAUniverseExactly();
    void aPixelWledIsSavedAndLoadsBackAsItsLeds();
    void anotherFixtureGivenItsDefinitionGetsACopyOfItsOwn();
    void aPixelWledIsAStringNotAnAimedLight();
    void eachLedHeadSitsWhereThePixelPathDrawsIt();
    void fixOnDeviceAsksForMultiRgbAndStreamsOn();
    void fixOnDeviceForcesFullBrightnessOnlyWhenThisMachineSaysSo();
    void fixOnDeviceAsksForMultiRgbwForAnRgbwString();
    void oneDeviceDrivenBothWaysIsSaidAndNeverFlipped();
    void routingGivesASpanningWledItsOwnRunOfArtNetUniverses();
    void universesOutOfOrderOrThroughTheWledOutputAreFound();
    void addFixtureOffersPixelsAndReadsTheLedCountFromTheDevice();
    void aChaseGoesOutAsArtNetBytesPerLedAcrossTwoUniverses();

    /* DDP (Network (WLED pixels, DDP)): one run of LEDs, no universes. */
    /** No gaps: 400 LEDs are 1,200 channels, LED 171 straight after 170,
     *  and it saves and loads back as DDP. */
    void aDdpWledIsOneRunOfLedsWithNoGaps();
    /** Its universes go out through the DDP output, each at the place in
     *  its run it holds; a place that is not its own is found. One undo. */
    void routingGivesADdpWledItsUniversesThroughTheDdpOutput();
    /** Fix on Device asks only that it listens, and that its start address
     *  shifts nothing: never a protocol, universe or DMX mode. */
    void fixOnDeviceForDdpAsksOnlyThatItListens();
    /** Add Fixture: DDP for a WLED model only, its pixel modes only, and
     *  the fixture lands routed. */
    void addFixtureOffersDdpForAWledModelOnly();
    /** The real DDP output: a scene lighting LED 181 blue reaches the
     *  device at byte 542 of one frame, past the universe boundary with no
     *  gap, in a packet with PUSH. */
    void thePatchDialogGivesADdpWledItsOwnRunOfUniversesOutAsDdp();
    void aLookGoesOutAsOneDdpRunAcrossTwoUniverses();
    void aRealOlaProbeSeesTheChase();
    void shotsOfAddFixtureAndFixOnDevice();
};

#endif
