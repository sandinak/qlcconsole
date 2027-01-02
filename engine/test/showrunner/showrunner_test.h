/*
  Q Light Controller Plus - Test Unit
  showrunner_test.h

  Copyright (c) Massimo Callegari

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

#ifndef SHOWRUNNER_TEST_H
#define SHOWRUNNER_TEST_H

#include <QObject>

class Doc;
class Show;
class Track;
class Scene;

class ShowRunner_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void initRunner();
    void intensity();
    void stopRunner();
    void timecodeFollow();
    void timecodeDriveAndFreeze();

    /** With a track soloed only it plays; another track is silent unless it
     *  is solo-safe, and un-soloing brings the others back mid-run. */
    void aSoloTrackPlaysAndTheOthersOnlyIfSoloSafe();
    /** Mute on a video track cuts its sound only: the picture keeps playing
     *  in step with the show, where the track's mode sends it (so a video
     *  used for cue timing or training still runs). Solo elsewhere does the
     *  same. Disable stops it entirely; re-enabled it comes back where the
     *  show is. A muted lighting track still stops (bench 12-15 M8: muting
     *  froze the video until the playhead stopped). */
    void videoTrackMuteCutsSoundAndDisableStopsIt();
    /** A disabled track of any kind plays nothing, solo-safe or not, and
     *  the flag is saved with the show. */
    void aDisabledTrackPlaysNothingAndIsSaved();
    /** Hold last look: a gap after a hold-last track's item keeps its look
     *  up; a track without the flag goes dark in the same gap. */
    void holdLastKeepsTheLookThroughAGap();
    /** Priority: an Override track wins a channel over a Normal one that
     *  started after it; a Background track yields to a Normal one. */
    void anOverrideTrackWinsAndABackgroundTrackYields();
    /** An Override track wins an intensity channel at a lower level than a
     *  Normal track at full; its submaster and the Grand Master still apply. */
    void anOverrideTrackPullsADimmerBelowANormalTrack();
    /** A parked fixture beats an Override track; unparked, the track again. */
    void aParkBeatsAnOverrideTrack();
    /** When an Override item ends (or the show stops), what plays under it
     *  comes back -- Normal and Background -- and nothing stays Override. */
    void theNormalTrackReturnsWhenTheOverrideItemEnds();
    /** Blackout takes an Override track's dimmer out on the wire. */
    void blackoutTakesAnOverrideTrackOut();
    /** An Override track beats a cue at full started outside the show
     *  (master parent), before the show or while it plays. */
    void anOverrideTrackBeatsACueOutsideTheShow();
    /** Highlight and a Flash beat an Override track; let go, the track. */
    void highlightAndFlashBeatAnOverrideTrack();
    /** A track's intensity submaster scales what it plays, set before the
     *  show starts and moved while it runs. */
    void aTrackAtHalfIntensityPlaysAtHalf();
    /** The track fader and the show's attribute for it are one value: the
     *  one set last plays. */
    void theTrackFaderAndItsAttributeAreOneValue();
    /** A track's intensity survives saving and loading the show. */
    void aTrackIntensityIsSavedAndPlaysAfterLoad();
    /** The show's configured length ends playback there, items running past
     *  it or not, and the look parks. */
    void theShowStopsAtItsConfiguredEnd();
    /** A Stop Here marker stops the show within a tick, its clock on the
     *  marker; started on it, it plays on; inside a running cycle the cycle
     *  wins. */
    void aStopHereMarkerStopsTheShowOnIt();
    /** A chase on a track: its cues change on the show's clock, a cue with
     *  no time of its own taking three seconds; started part way in, or
     *  jumped back, it is on the cue of that moment */
    void aChaseOnATrackFollowsTheShowsClock();
    /** ...and every one of its cues plays at the track's level */
    void aChaseOnAHalfTrackStaysAtHalf();
    /** Pause: the clock and a fade under way stop dead, Play carries on */
    void pauseStopsAFadeAndPlayCarriesOn();
    /** Handed to the console: the tracks let go; taken back, what belongs
     *  at that moment plays (on timecode the clock has run on) */
    void aSuspendedTimelineLetsGoAndComesBackInPlace();
    void clipsDeletedAsItPlays();
    /** A look deleted as its clip plays is let go of. The timeline tells its
     *  run: the run, made and deleted on the timer thread, listens to
     *  nothing of the show's by itself */
    void aLookDeletedAsItsClipPlays();

private:
    Doc *m_doc;
    Show *m_show;
    Track *m_track;
    Scene *m_scene;
};

#endif
