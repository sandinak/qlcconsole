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
    /** Pop (bench 1.1c): a kick on 1 and 3, a snare louder than it on 2
     *  and 4, hats on every sixteenth, at 96, 100, 105 and 126 BPM: the
     *  tempo within 0.5 BPM, never twice it (the eighths heard as beats,
     *  what the whole-song detector found), and bar 1 on the kick, not on
     *  the louder snare, within 30 ms; the grid within 10 ms of the beats. */
    void aPopSongIsHeardAtItsTempo_data();
    void aPopSongIsHeardAtItsTempo();
    /** A band a little ahead and behind the beat (each hit up to ~8 ms off)
     *  at 96, 105 and 124 BPM: steady, the tempo within 0.5 BPM and bar 1
     *  on its first beat within 30 ms (the first beat missed by 10 ms used
     *  to put bar 1 on the second). */
    void aLooseBandIsSteadyFromItsFirstBeat();
    /** A count-in of clicks before the song, "1 . 3 . | 1 2 3 4 | {Start}"
     *  (his bench song, 02-LetsDance-clickin) at 100, 116.5 and 126 BPM, one
     *  after a quarter second of silence, and a one-bar "1 2 3 4": bar 1 on
     *  the music's first downbeat ({Start}) within 10 ms, the count-in found
     *  at its first click and counted back from bar 1 as pickup bars (its
     *  first click on beat -8: bar -1), no silent lead-in. */
    void aCountInIsPickupBarsBeforeBarOne_data();
    void aCountInIsPickupBarsBeforeBarOne();
    /** Pop after one beat (half a second) of silence: no count-in, and bar
     *  1 on its first beat, not on the silent beat at the file's start (it
     *  was, a beat early). */
    void aSongWithNoCountInHasNone();
    /** A bench probe (skipped unless QLC_TEMPO_SONGS names files, "|"
     *  between them): each song through every audio decoder plugin of the
     *  build, as the app reads it -- the tempo found, bar 1 (and where it was
     *  with no count-in looked for), the count-in, the first onsets on its
     *  beats. The report goes to QLC_SHOT_DIR/tempo-probe.txt. */
    void theBenchSongsProbe();
    /** A waltz (a kick on 1, a lighter chord on 2 and 3) at 90, 120, 150
     *  and 180 BPM: the tempo, 3 beats in its bar, bar 1 on the kick; pop in
     *  4 is never heard in 3 (bench question: 3/4). */
    void aWaltzIsHeardInThree();
    /** Silence before the first downbeat is a lead-in to skip; a pad
     *  sounding from the start is not (bench A3). */
    void aSilentLeadInIsFound();
    /** Clicks at random intervals, a silent file and a too-short one: no
     *  steady tempo. */
    void rubatoAndSilenceHaveNoSteadyTempo();
    /** A song that speeds up (100 to 112 BPM) after a pad: a tempo map
     *  with the two tempos, every beat of it within 30 ms (median 6), the
     *  steady beat and bar 1 where the drums come in (Q400 tempo map). */
    void aSongThatDriftsGetsATempoMap();
    /** An intro of notes at random (no drums), then 120 BPM: one tempo
     *  point where the beat starts (the intro free before it, counted back
     *  on its tempo), bar 1 there. */
    void anIntroWithNoBeatIsFree();
    /** A cancelled detection stops early and finds nothing. */
    void aCancelledDetectionFindsNothing();
    /** The service runs off the GUI thread, once per file; asked again it
     *  answers from what it found. */
    void theServiceRunsOnceAndRemembers();
    /** The Song Tempo dialog: Tap (four taps at 500 ms is 120), half and
     *  double, typed -- each one set by hand, and the line says so; Find in
     *  the Audio replaces it with what the song says, and says where the
     *  beat grid starts and how close it lands on the song's beats (1.1d). */
    void theDialogTapsHalvesDoublesAndFinds();
    /** Its tempo map: the free intro and each point listed; a picked point's
     *  tempo typed (set by hand, bar 1's unchanged), Add at Playhead, Remove,
     *  Find in the Audio keeping the point set by hand, Half the whole map,
     *  no tempo no map. */
    void theDialogShowsAndEditsTheTempoMap();
};

#endif
