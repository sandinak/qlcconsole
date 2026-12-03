/*
  Q Light Controller Plus - Unit test
  tempodetect_test.h

  A song's tempo found in its audio (board Q400): click tracks and simple
  beats synthesised at known tempos, with a lead-in, through the same
  decoder path the timeline uses.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef TEMPODETECT_TEST_H
#define TEMPODETECT_TEST_H

#include <QObject>

class TempoDetect_Test final : public QObject
{
    Q_OBJECT

private slots:
    /** Click tracks (accented downbeat) and kick/snare/hat beats at 92, 120,
     *  128 and 140 BPM after a 0.37 s lead-in: the tempo within 1 BPM (an
     *  exact half or double is flagged, and fails), the first downbeat
     *  within 30 ms. Prints the table. */
    void findsTheTempoAndTheFirstDownbeat_data();
    void findsTheTempoAndTheFirstDownbeat();
    /** Clicks at random intervals, a silent file and a too-short one: no
     *  steady tempo. */
    void rubatoAndSilenceHaveNoSteadyTempo();
    /** A cancelled detection stops early and finds nothing. */
    void aCancelledDetectionFindsNothing();
    /** The service runs off the GUI thread, once per file; asked again it
     *  answers from what it found. */
    void theServiceRunsOnceAndRemembers();
    /** The Song Tempo dialog: Tap (four taps at 500 ms is 120), half and
     *  double, typed -- each one set by hand, and the line says so; Find in
     *  the Audio replaces it with what the song says. */
    void theDialogTapsHalvesDoublesAndFinds();
};

#endif
