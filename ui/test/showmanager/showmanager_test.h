/*
  Q Light Controller Plus - Unit test
  showmanager_test.h

  The Shows timeline's undo: a coarse whole-timeline snapshot taken before
  each edit (ShowManager::pushUndoSnapshot) and put back by Undo.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef SHOWMANAGER_TEST_H
#define SHOWMANAGER_TEST_H

#include <QObject>

class ShowManager;
class Show;
class Doc;

class ShowManager_Test : public QObject
{
    Q_OBJECT

private slots:
    /** Songs one after another on a track: a trimmed song frees its tail,
     *  a drop on a song's visible part snaps after it. */
    void severalSongsInlineOnATrack();
    /** A song's left-edge trim skips that much of the file: it starts later
     *  and plays from there (Logic-style), and the offset is saved. */
    /** A place left of the timeline's 0 is time 0, never a wrapped
     *  unsigned (GCC on x86-64 turned -19940 ms into 4294947356 and a left
     *  trim dragged past the file's start kept that as its offset); past the
     *  end of quint32 is its largest. */
    void aPlaceLeftOfZeroIsTimeZero();
    void aLeftTrimSkipsTheFile();
    /** A song's waveform and its own bar lines share one time base (bench
     *  2026-12-04, "the waveform looks one beat off"): a file with one click
     *  3 s in, its clip at 5 s with 1 s trimmed off its left (the file's 0 at
     *  4 s) and bar 1 set on the click -- the click is drawn at 7 s, on the
     *  bar 1 line, within a pixel and a half (it was 2.5 px right: the
     *  item's own 2 px inset: half a second, a beat at 117 BPM, zoomed out
     *  to 200 ms a pixel); the same
     *  untrimmed at 4 s. */
    void aSongsWaveformSitsOnItsOwnBars();
    /** Pictures of songs one after another on a track (QLC_SHOT_DIR) */
    void songsInlineShots();
    /** Show only: Play in Operate on a show left running from Design is
     *  a GO -- it is the show (its gate opens), not a pause */
    void playInOperateClaimsAShowRunningFromDesign();
    void aJogSpinRestartsARunningShowOncePerWindow();
    void timecodeDrivesAShowOnlyFixtureOnlyWhenArmedInOperate();
    /** The transport (TIMELINE_TRANSPORT.md): the play chip is Play when
     *  stopped and Stop while it plays, and its Stop stops the song with the
     *  playhead -- the same stop as the ▾ menu's. It used to pause the show
     *  and leave the song playing. */
    void thePlayChipStopsTheSongToo();
    /** Space is the chip: play, then stop, song included; a text field
     *  keeps its Space. */
    void spacePlaysAndStopsTheSong();
    /** The chip follows the real state: a stop from elsewhere (a board, a
     *  cue, the ▾ menu) and the show's own end turn it back to Play. */
    void thePlayChipFollowsAStopFromElsewhere();
    /** A pause (a board's play/pause) pauses the song with the playhead. */
    void aPauseHoldsTheSongToo();
    /** Go to start: stopped, the playhead to 0; playing, nothing (no jump,
     *  bench 9.14, as Logic): its button is greyed and Return does nothing.
     *  Space plays and the playhead moves with the song. */
    void goToStartFromTheButtonAndReturn();
    void aBoardsStopOnlyStopsAndRewGoesToTheStart();
    /** Bench 9.16: the transport is on the bar in every timecode mode (not
     *  following; following, no timecode; following, timecode arriving) at
     *  1024x640, 1440x900 and 1920x1080, on the clock's row, never folded;
     *  greyed with the reason while following, working when not. */
    void theTransportStaysOnTheBarInEveryTimecodeMode();
    /** The transport's and the shows' choices are menu buttons (MenuButton,
     *  as the Rig Overview's footer): "Label: Current", the model's items
     *  ticked in the menu, greyed and tipped with the hidden model. */
    void everyChoiceOnTheBarIsAMenuButton();
    /** ⌥← / ⌥→ to the previous / next marker (back from just after one goes
     *  to the one before it); a double-click on a marker moves the playhead
     *  to it; a playing show jumps and plays on. */
    void theMarkerKeysAndADoubleClickMoveThePlayhead();
    /** A Stop Here marker (its menu, one undo step) stops playback with the
     *  playhead on it; Play carries on; a running cycle wins. */
    void aStopHereMarkerStopsThePlayheadOnIt();
    void markerDoubleClickRenamesInPlace();
    void markerDragSnapsAndShowsAGrabCursor();
    void markersFollowACueInTheTimeline();
    /** A typed start or a new first clip takes its followed markers, in one undo step. */
    void followedMarkersMoveWithEveryClipEdit();
    void theMarkerLaneMenuOffersOnlyWhatApplies();
    void aDragOnTheCycleStripSetsTheLoopAndItsEdgesMove();
    void aClickOnTheRulerSeeksAPlayingShow();
    /** In Operate (or locked) a click alone never jumps a running show; ⌥ + click does. */
    void aClickInOperateDoesNotJumpARunningShow();
    void aPasteWithNoRoomSaysWhatToDo();
    void theEmptyTimelineNamesTheShowMenu();
    void aShowCannotGoOnATimelineAndSaysWhy();
    void benchTheSidebarListsShowsAndADroppedShowSaysWhy();
    void aDropBelowTheLastTrackMakesANewTrack();
    void theClickSoundsForABoardsClickAndTheSetting();
    /** For the UX review: the bar with its menu buttons, each menu open, and
     *  a Stop Here marker beside a plain one, at the three sizes */
    /** ALL OFF during a count-in: the timeline never rolls */
    void allOffEndsACountIn();
    /** Fade and stop during one: the same */
    void fadeAndStopEndsACountIn();
    /** A timeline on Follow, after Stop All: timecode coming back doesn't
     *  start it until a GO by hand, and the page says so */
    void timecodeStartsNothingAfterAStopUntilAGo();
    void shootsTheMenusAndMarkersForReview();
    /** At 1024 wide nothing is in the toolbar's », the count-in and Snap
     *  are on the row and the show's name is read. */
    void theChoicesFitTheBarAt1024();
    void playStopIsTheLastTransportControlToFold();
    void aNarrowBarFoldsIntoTheMoreMenuNeverASecondRow();
    /** Bench 9.13: following MTC, Space (and Return, C, the chip) start
     *  nothing -- no song with a frozen playhead -- and the footer says why
     *  and how to turn Follow MTC off. */
    void followingMtcSpaceStartsNothingAndSaysWhy();
    /** Shots for the UX review (QLC_SHOT_DIR): dark theme, Cycle on / off,
     *  playing with To Start greyed */
    void shootsTheTransportForReview();
    /** Bench 9.15 + the Cycle button: a click toggles it, C toggles it both
     *  ways, a Shift-drag A-B turns it on; its face shows the mode; the
     *  board's CYCLE (the timeline handler) and the map's Cycle (Timeline)
     *  job toggle it, their lamp following. */
    void theCycleButtonShowsTheModeAndBoardsToggleIt();
    /** Cycle: A and B from the playhead, or Shift-drag on the ruler; on,
     *  playback loops A to B with the song running; the band shows on the
     *  ruler; C toggles it, but not while a marker's name is typed. */
    void theCycleLoopsTheSongBetweenAAndB();
    /** Count-in: the chosen bars of clicks at the tempo (the first of each
     *  bar accented, the position counting), then Play; a Stop cancels it. */
    void theCountInClicksThenPlays();
    /** Count-in then Play (bench 1.10b): the song at the playhead is primed
     *  while it counts -- its output opened and the song read ahead, nothing
     *  played; the count-in's beats keep their own time, so Play rolls at
     *  the count's end; the roll starts the primed output (no output opened
     *  then) and its first sample goes out at once. A Stop lets it go. */
    void theCountInPrimesTheSongSoItStartsAtOnce();
    /** Bench A9: with the playhead between bars, the count-in moves it to
     *  the next bar line and Play rolls from there; on a bar it stays. */
    void theCountInLandsOnTheNextBeat();
    /** Bench A4: a playing show keeps playing when its tab is left (Design
     *  and Operate) and when it is shown again; the playhead is not put back
     *  to 0. */
    void theShowKeepsPlayingWhenTheTabIsLeft();
    /** Bench A3: a song's silent lead-in found with its tempo is skipped --
     *  the left trim set to the first downbeat, the clip where it was, so
     *  bar 1 is at the clip's start; one Undo puts it back; not on a locked
     *  track or a clip already trimmed. */
    void aSilentLeadInIsSkippedSoBarOneIsFirst();
    /** A song in 3 (its own meter): the position counts bars of 3 inside
     *  it, the click accents every third beat, a count-in counts 3 a bar;
     *  the click is off until turned on. */
    void aSongInThreeCountsInThree();
    /** Click: one per beat while playing, the bar's first accented. */
    void theClickTicksEveryBeat();
    /** The position reads bar.beat with a tempo, else the time. */
    void thePositionReadsInBarsWithATempo();
    /** The transport bar at 1024x640, 1440x900, 1920x1080 (QLC_SHOT_DIR). */
    void shootsTheTransportBar();
    /** Q400: inside a song with its own tempo the position counts the
     *  song's bars from its first downbeat (the lead-in reads 0.x) and the
     *  count-in runs at its tempo; outside it the show's, as before; the
     *  item says its tempo. */
    void aSongCountsBarsInItsOwnTempo();
    /** The ruler's marks (pixels) are the song's beats inside it and the
     *  show's outside it. */
    void theRulerFollowsTheSongsTempo();
    /** The Snap menu on the bar: Bar / Beat / 1/2 / 1/4 / Off, each at the
     *  tempo where the item lands (the song's own inside it); Cmd+G turns
     *  it on and off; a Shift-drag places an item where it is dropped, and
     *  Shift held leaves a dropped time as it is. */
    void theSnapMenuSnapsToTheSongsBeats();
    /** A song's tempo map (Q400 tempo map): the ruler's lines, the
     *  position, Snap, the count-in and the click's beat follow it across a
     *  tempo change, the bars counted on through it; the item says its
     *  range; Undo puts a map back. */
    void theTimelineFollowsTheSongsTempoMap();
    /** Song Tempo... (the audio item's menu): the dialog sets it, one
     *  Undo puts it back; a tempo set by hand wins over a later detection,
     *  a detected one is replaced, no steady tempo says so on the item. */
    void aSongTempoIsOneUndoAndASetOneWins();
    /** Shots (QLC_SHOT_DIR): a song with its own tempo on the ruler at the
     *  three sizes, and the Song Tempo dialog */
    void shootsTheSongTempo();
    /** Follow: the playhead runs to the middle of the timeline, then the
     *  timeline scrolls under it (no page jumps); a hand scroll stops it,
     *  a play or a locate brings it back. Shots at the three sizes. */
    void theTimelineKeepsThePlayheadCentred();
    /** A wheel or scrollbar scroll while the show plays moves the view and
     *  holds it; ⌘←/⌘→ and ⌥-scroll zoom the one slider, the time under the
     *  pointer (or the playhead) staying put. */
    void aHandScrollWorksWhilePlayingAndTheKeysZoom();
    void init();
    void cleanup();

    /** A function dropped on a track is one Undo away from gone; the item
     *  that was there before stays where it was. */
    /** Delete show…: the page shows the timeline that is left, and Undo
     *  brings the deleted one back (review of 0.7, 2026-12-29). */
    void deletingTheSecondTimelineShowsTheFirst();
    void undoBringsADeletedTimelineBack();
    void undoTakesBackADrop();
    /** Undo of a marker edit puts the label back, and a marker linked to a
     *  cue list keeps its link. */
    void undoPutsAMarkerBack();
    /** Undo of one edit leaves every track as it was set: hold last look,
     *  solo-safe, priority, intensity and a locked item survive the rebuild. */
    void undoKeepsEveryTracksSettings();
    void aCueSnapsToAMarker();
    /** Shots (QLC_SHOT_DIR): several markers close together on the
     *  timeline, at the default zoom and zoomed out, at 1024x640,
     *  1440x900 and 1920x1080. */
    void closeMarkersShots();
    /** Close markers: at every zoom no two names (or a name and another
     *  marker's flag) overlap; a name with no room is hidden, its flag stays */
    void closeMarkerNamesNeverOverlap();
    /** Hovering a marker lights it and its tooltip gives its name and
     *  times; on the ruler next to a hidden name too; leaving clears it */
    void hoveringAMarkerNamesIt();
    /** The timeline paints with an audio clip whose file is missing */
    void drawsWithoutTheAudioFile();
    /** Undo keeps which track is soloed (and which isn't) */
    void undoKeepsATracksSolo();
    /** Undo history is the show's: another show or a new document starts
     *  it fresh (it used to restore one show's tracks into another) */
    void undoStartsFreshForAnotherShowOrDocument();
    /** A function deleted elsewhere leaves no item behind on the timeline
     *  (a stale one was read again on zoom and on the next drop) */
    void aDeletedFunctionLeavesNoItemBehind();
    /** Renaming a track renames its intensity attribute, which a VC slider
     *  names and removing the track unregisters */
    void renamingATrackRenamesItsAttribute();
    /** A plain click on a one-cue chase block selects it; it doesn't move
     *  it or touch the show (a stale press position made it a move) */
    void aClickOnAChaseBlockDoesntMoveIt();
    void aGeneratedCueListKeepsItsStepsOnATrack();
    /** M998: the item editor's function deleted elsewhere (Build, an undo):
     *  the editor goes with it, and Operate calls nothing on the freed one */
    void theItemEditorGoesWithItsFunction();

    /** Audio and video files dropped from the desktop land on the track and
     *  time under the drop, one after another in name order; a file that
     *  can't be used says why; the whole drop is one Undo. */
    void droppedAudioLandsOnTheTrack();
    void droppedAudioBelowTheTracksMakesATrack();
    /** No show yet (bench 1.1a): a song dropped on the empty timeline asks
     *  for a show's name (the song's filled in) and makes the show, a track
     *  and the clip; cancelled, nothing is made. */
    void aSongDroppedWithNoShowStartsOne();
    /** A song's clip (bench 1.1b): its right-click menu has the song's own
     *  entries and every item's, Delete Clip last, which takes it off the
     *  timeline; ⌫ on a selected clip does the same; Undo puts it back. */
    void aClipIsDeletedFromItsMenuOrWithTheDeleteKey();
    /** No Shows action shows a key another action has, nor an edit key
     *  (⌘D Duplicate, ⌘A Select all, ⌘C, ⌘V, ⌘X, ⌘Z, ⌘F) that isn't its
     *  verb: New video said ⌘D, New audio ⌘A. */
    void noShowsActionAdvertisesAnotherActionsKey();
    /** A real ⌘D with a clip selected duplicates it, on the focused
     *  timeline and from the Functions list beside it (that opened New
     *  video's file window): no video, no window; Edit ▸ Duplicate has ⌘D. */
    void theDuplicateKeyDuplicatesOnTheFocusedTimeline();
    /** No clip selected and no current track: Edit ▸ Duplicate is greyed
     *  and a real ⌘D changes nothing and opens nothing. */
    void duplicateIsDisabledWithNothingSelected();
    /** A real ⌘A selects every clip on the timeline, on the focused
     *  timeline and from the Functions list beside it; a text field on the
     *  page keeps its own Select All; Edit ▸ Select All has ⌘A. */
    void theSelectAllKeySelectsEveryClip();
    /** ⌘A then ⌫ on the timeline: one question with the count ("Delete 3
     *  clips"), every clip off, the tracks kept; one real ⌘Z brings all
     *  three back. */
    void deleteTakesEverySelectedClipInOneUndo();
    /** ⌘A then ⌘C copies nothing and the page says Copy takes one clip
     *  (3 are selected); with one clip selected ⌘C copies it. */
    void copyWithSeveralClipsSelectedSaysItTakesOne();
    void droppedVideoLandsOnTheTrack();
    /** Scrolled sideways and down: a drop on the pinned track-header column
     *  is refused, one beside it lands at the time shown, on the row under
     *  the pointer. */
    void aDropOnAScrolledTimelineLandsWhereItIsShown();
    void anUnsupportedDropSaysWhy();
    /** The sidebar's right-click menus offer what can act on the row. */
    void sidebarMenusOfferWhatCanAct();
    void aClipsMenuActsOnEveryClipPicked();
    void everyRightClickOffersTheEditMenusAddActions();
    void benchNewVideoIsOnAnEmptyTracksMenu();
    /** The Timeline embedded in Build takes the same drops. */
    void theEmbeddedTimelineTakesTheSameDrops();
    /** UX shots (QLC_SHOT_DIR): the drop ghost, the dropped items and the
     *  sidebar menu at three sizes. */
    void shootsTheTimelineDrop();
    void addTrackFromTheMenuIsOneUndo();
    void rightClickOnTheTimelineOpensItsMenus();
    void rightClickInTheFunctionsSidebarAdds();
    void renameInPlaceAndMoveUpDown();

private:
    /** @p seconds of 8 kHz mono 8-bit silence, with a loud 20 ms click
     *  @p clickAtMs in (-1: none) */
    QString makeWav(const QString &name, int seconds = 1, int clickAtMs = -1);
    bool loadAudioDecoders();
    class Audio *addSong(quint32 startMs, quint32 durationMs);
    void ticks(int n);
    void dropFiles(const QStringList &files, quint32 timeMs, int row, bool drop = true,
                   class MultiTrackView *view = nullptr);
    Doc *m_doc = nullptr;
    ShowManager *m_manager = nullptr;
    Show *m_show = nullptr;
    quint32 m_sceneA = 0;
    quint32 m_sceneB = 0;
};

#endif
