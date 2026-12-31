/*
  Q Light Controller Plus
  timelineviewer_test.h

  Copyright (C) Branson Matheson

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

#ifndef TIMELINEVIEWER_TEST_H
#define TIMELINEVIEWER_TEST_H

#include <QObject>
#include <QString>

class App;
class Show;
class Track;
class Video;
class ShowFunction;

/** The Shows tab's Viewer (board Q442 C; docs/features/shows.md, "The
 *  viewer"): the frame under the playhead, docked or in its own window. */
class TimelineViewer_Test : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void init();

    /** A show that is opened calls on no other computer for its clips until
     *  Operate, or until one is played. */
    void aStreamWaitsForOperateOrPlay();
    /** Hidden on a show with no video; the first video placed on the
     *  timeline opens it, above the tracks */
    void theFirstVideoOpensTheViewer();
    /** Stopped, the frame under the playhead is on show (no Play) */
    void aStoppedPlayheadShowsItsFrame();
    /** A jump of the playhead shows the frame there */
    void aSeekShowsTheFrameThere();
    /** Dragging the playhead shows frames as it goes, and lands on the
     *  frame where it stops */
    void aScrubShowsFramesAsItGoes();
    /** A time past the clip's end shows its last frame and leaves the
     *  player paused; small moves after it still show new frames */
    void pastItsEndThenALittleOn();
    void playedOnPastItsEndKeepsItsPicture();
    void aCreepStoppedLateComesBack();
    /** No video under the playhead: no picture, and it says so */
    void noVideoUnderThePlayheadSaysSo();
    /** Two videos at once: the top track's, and the title says which */
    void severalVideosShowTheTopTracksAndSaySo();
    /** Show in Viewer on a clip's right-click opens it on that clip */
    void showInViewerOnAClipsRightClick();
    /** On show and its height are saved in the show, and read back */
    void itsVisibilityAndSizeAreSaved();
    /** Window ▸ Move to Its Own Window with the viewer clicked moves it to
     *  a window of its own; Put Back in Main Window puts it back; the
     *  window's place and size are kept, and saved with the show */
    void itMovesToItsOwnWindowAndBack();
    /** The audience's picture is as it was: the clip still opens on its
     *  chosen screen, full screen, and plays; the viewer copies its frames
     *  (no second decode), on a worker thread (GUI time measured) */
    void playbackOutputIsUnchanged();
    /** Play pressed while the clip under the playhead is still loading:
     *  the viewer's own player never plays, and no seek is left pending
     *  (its loading finishing sends none) */
    void playWhileItsClipLoads();
    /** An outside hold() keeps the fallback decode off (review 060a, 5) */
    void anOutsideHoldNeverFallsBackToDecoding();
    void thePictureMovesWhileTheShowPlays();
    /** An output that hands out its one picture again and again (stalled
     *  on its first frame while the playhead runs on) counts as stale: the
     *  viewer decodes the time itself, and the stuck picture stays off */
    void aStuckOutputFallsBack();
    /** Rehearse (Q445): the clip plays inline in the viewer and never
     *  opens on the audience screen; after it, Play opens it as before */
    void rehearseKeepsVideoOffTheAudienceScreen();
    /** A Build track (a new one's mode, Q444 B): adding the clip, a
     *  preview, the playhead reaching it and Play never open the audience
     *  window nor take the focus; the viewer shows it playing. A Test play
     *  of it shows in the viewer too. */
    void aBuildTrackPlaysInTheViewerOnly();
    /** Build, Train, Operate: the window only for Operate, the focus never
     *  taken; a mode changed while it plays moves the picture */
    void eachModesRouting();
    /** The header's mode picker and the track's right-click Play Mode:
     *  Build / Train / Operate, Train's tooltip says Rehearse; no new menu
     *  bar item */
    void theModePickerOnTheTrack();
    /** Bench 12-15 M8: Mute on a video track froze its picture until the
     *  playhead stopped. Mute now cuts its sound only (the picture keeps
     *  moving, where its mode sends it); the track's Disable stops it and
     *  the viewer lets go of it. */
    void videoMuteCutsSoundAndDisableClearsTheViewer();
    /** Going to Operate with a video track in Build says so, naming it */
    void operateWarnsOfAVideoTrackInBuild();
    /** Operate locks the Timeline (bench R2, 6432): a clip dragged, a
     *  marker dragged or double-clicked and the marker lane's right-click,
     *  each by mouse events at the main window's own coordinates, leave the
     *  show as it was and the footer says why, once per attempt; the
     *  pointer is the forbidden one over them. Back in Design the same
     *  drag moves the clip and the marker. */
    void operateLockSaysWhy();
    /** Bench R2.1 (6432): a video added as the app adds one (what Edit ▸ New
     *  video does with the file its window gives: its length unknown till it loads) and played
     *  with the transport's Play: the clip's own player plays and the
     *  viewer's picture goes on through the clip's colours */
    void aNewVideoPlaysThroughTheAppsPath();
    /** Bench R2.4 (6432): a marker double-clicked at the window's own
     *  coordinates opens its name box, and the box is on the screen, not
     *  painted over by the marker lane */
    void aMarkerDoubleClickShowsItsNameBox();
    /** Bench R2.10 (6432): New Show makes the new show the one on the
     *  timeline at once, also when it sorts just before the one shown */
    void newShowIsTheOneOnTheTimeline();
    /** A video clip on the track shows thumbnails along it (the test
     *  clip's red, green, blue), built off the GUI thread and kept */
    void aVideoClipShowsAFilmstrip();
    /** The Window menu has as many items as before (Q442: no new one) */
    void noNewMenuItem();

    /** 0.7 ("can we show both the video and the rig view?"): the Rig on
     *  the viewer's bar puts the Rig Overview's live picture right of the
     *  viewer, both above the tracks, side by side; its × hides it and
     *  the viewer stays; no new menu bar item */
    void theRigSitsBesideTheViewer();
    /** A show with no video: the track area's right-click Show Rig Above
     *  the Tracks puts the rig there alone; with the viewer in its own
     *  window the rig stays in the tab, and both share it when it is back */
    void theRigWithoutTheViewer();
    /** On show and its width are saved with the show and read back; a new
     *  show has none; a show saved without it opens without it */
    void theRigIsSavedWithTheShow();
    /** The toolbar's View ▾ (his ask 2026-12-22: "a view menu on the
     *  timeline that lets you pick video, rig, etc."): Video, Rig and
     *  Functions List, each ticked as the page is and turning its part on
     *  and off, a show with no video included; no new menu bar item */
    void theViewMenuTurnsEachPartOnAndOff();

    /** On show, it folds away on a timeline with no video and comes back by
     *  itself with one: another timeline, a clip added or taken off, the show
     *  opened again. Asked for by hand, it stays */
    void itFoldsAwayWhereThereIsNoVideo();
    /** A clip set to a screen that isn't there (the projector unplugged)
     *  plays in a small window, never full screen or on top of the console */
    void aClipWhoseScreenIsMissingStaysOffTheConsole();

    /** Shots: the Shows tab at 1024x640, 1280x800, 1470x956 with a video
     *  under the playhead, docked and in its own window (QLC_SHOT_DIR) */
    void viewerShots();
    /** Shots: the viewer and the rig side by side, and the rig alone */
    void rigShots();

private:
    /** A show with a track "Picture" and the test clip on it at 1 s for 3 s,
     *  made the Shows tab's current one */
    ShowFunction *makeShowWithClip(const QString &trackName = QStringLiteral("Picture"),
                                   quint32 start = 1000, const QString &source = QString());
    /** The playhead to @p ms, as a click on the ruler puts it */
    void moveTo(quint32 ms);
    /** Wait for the viewer's own frame near @p clipMs (within @p slackMs) */
    bool waitForFrameAt(qint64 clipMs, int slackMs = 120, int timeoutMs = 8000);
    /** The main window active (the focus the audience window must not take) */
    bool activateMain();
    void bringShowsForward();

    App *m_app = nullptr;
    Show *m_show = nullptr;
    Video *m_video = nullptr;
    bool m_canDecode = false;
    QString m_whyNot;
};

#endif
