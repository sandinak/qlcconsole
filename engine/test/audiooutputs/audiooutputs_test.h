/*
  Q Light Controller Plus
  audiooutputs_test.h

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef AUDIOOUTPUTS_TEST_H
#define AUDIOOUTPUTS_TEST_H

#include <QObject>

class AudioOutputs_Test : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    /** Every play of a song opens a sound card output: stopped, played to
     *  its end, faded out or restarted, each is deleted again. */
    void eachPlaysOutputIsDeleted_data();
    void eachPlaysOutputIsDeleted();

    /** A song with a fade out goes down to nothing at its own end, and
     *  still ends (the next step of a list waits for it). */
    void aSongFadesOutAtItsOwnEnd();
    /** Faded to nothing it stays there: no burst at full level after it */
    void aFadeOutEndsInSilence();
    void aSongWhoseOutputIsGoneStillEnds_data();
    void aSongWhoseOutputIsGoneStillEnds();

    /** A song given another file while it plays, and while it fades out
     *  after its stop: its output, which reads the old file, goes first. */
    void anotherFileWhileItSounds_data();
    void anotherFileWhileItSounds();
    /** Paused before the sound card is open. */
    void pausedAsItsOutputOpens();

private:
    class Doc *m_doc = nullptr;
};

#endif
