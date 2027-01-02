/*
  Q Light Controller Plus - Unit test
  audioinput_test.h

  Licensed under the Apache License, Version 2.0 (the "License");
*/

#ifndef AUDIOINPUT_TEST_H
#define AUDIOINPUT_TEST_H

#include <QObject>
#include <QTemporaryDir>

/* The audio input: a thread of its own reads the device, and the beat,
   timecode, effects, an Audio Spectrum matrix and audio triggers listen.
   No device is opened here: a made up one stands in. */
class AudioInput_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();

    /** A device that won't do what was asked gives its own rate and channels:
     *  the buffers follow. */
    void whatTheDeviceGives_data();
    void whatTheDeviceGives();
    /** 8, 16 and 32 bits and floating point all read as the same tone. */
    void samplesOfEveryKind();
    /** A rate and channels in the settings that are none. */
    void settingsThatAreNone();
    /** Bands sent just before the one who asked for them lets go. */
    void bandsOutliveWhoAskedForThem();
    /** Nothing plugged in when the first one asked, then something is. */
    void theDeviceComesLater();
    /** Another input chosen: the beat, timecode and an audio effect go on. */
    void anotherInputChosen();
    /** The lights under an Audio Spectrum matrix change while it plays, and a
     *  group wider than the bands there are. */
    void theGroupChangesUnderTheSpectrum();

private:
    QTemporaryDir m_home;
};

#endif
