/*
  Q Light Controller Plus - Unit test
  markplanner_test.h

  Licensed under the Apache License, Version 2.0 (the "License");
*/

#ifndef MARKPLANNER_TEST_H
#define MARKPLANNER_TEST_H

#include <QObject>

class Doc;
class MarkEffect;
class Fixture;
class MarkPlanner;

class MarkPlanner_Test : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    /** A marked fixture that the upcoming cue also lights is not dangling. */
    void markedFixtureInUpcomingCueIsNotDangling();
    /** A marked fixture the upcoming cue never lights is dangling. */
    void markedFixtureNotInUpcomingCueIsDangling();
    /** Nothing marked -> never dangling, regardless of upcoming cues. */
    void noMarksIsNeverDangling();
    /** Marked, but nothing is currently driving cues -> dangling (no cue
     *  is ever going to reveal it). */
    void noUpcomingCueMeansMarkedIsDangling();
    /** dangleFixturesChanged() fires on change, not on every tick. */
    void signalFiresOnlyOnChange();
    void aDarkFixtureIsPresetButAStagedOneIsNot();
    /** Show only: move-in-black never pre-sets a Show-only fixture */
    void aShowOnlyFixtureIsNeverPreset();
    /** Through the show's ProgrammerController: one switch + lead time,
     *  every change signalled (the lead time too, so every view follows),
     *  saved and loaded with the show, and a new show starts it off. */
    void theShowsMoveInBlackSavesLoadsAndResets();
    /** "Move in black no longer carries over to the next show": after a
     *  show with it on is opened, opening one saved without the setting
     *  starts it off, at the default lead time. */
    void openingAShowWithoutMoveInBlackStartsItOff();
    /** A lit fixture read while its frame is being built (its dimmer at 0
     *  until the faders are written) is not taken for dark. */
    void aHalfBuiltFrameIsNotDark();
    /** The "pre-positioning N heads" count follows the planner's pre-sets. */
    void thePresetCountFollowsThePlanner();
    /** STOP ALL's rest lets go of the pre-sets itself: still held when it
     *  wrote the rest, they wrote the next cue's colour back over it. */
    void aStopLetsGoOfThePresets();
    /** Q38: a Show Tree list set On pre-positions with the show's setting
     *  off; a list set Off, or a cue flagged "Don't move in black into this
     *  cue", never does (and releases what was pre-set). */
    void perListAndPerCueMoveInBlack();
    /** The lead time: a cue firing sooner than it is not moved into in
     *  black, one firing at least that far off is, and a pre-set already
     *  made is left be when the cue draws nearer. */
    void aCueTooSoonIsNotMovedInBlack();
    /** CueLookahead (coverage campaign): a running Show timeline is asked
     *  first, its nearest item on an unmuted track after the playhead,
     *  within the horizon */
    void theLookaheadAsksARunningShowFirst();
    /** A chaser step that holds for GO is always ahead; a show-clocked
     *  chaser is the Show's to answer for; past the horizon is nothing */
    void theLookaheadOfAChaser();
    /** M992: a Show Tree cue that waits for GO holds for
     *  Function::infiniteSpeed(); its next cue is ahead without end
     *  (INT_MAX), not "now", so a dark head is moved in black at the
     *  show's own lead time. A timed hold longer than INT_MAX ms does not
     *  wrap round to "now" either. */
    void aCueThatWaitsForGoIsMovedInBlack();
    /** UX-73: a dark WLED's next look -- its effect, speed, palette and
     *  colours, which come from the WLED look, not the scene -- is moved
     *  in black like a mover's position, so the GO sends its brightness
     *  alone. The looks are kept from tick to tick and let go of. */
    void aDarkWledIsMovedInBlackToItsNextLook();
    /** A cue jumped past: what was moved in black for it goes back. */
    void aPresetIsPutBackWhenItsCueIsJumpedPast();
    /** A GO into the cue a fixture was moved in black for: a re-plan
     *  before that cue's first frame lights it leaves the pre-set be. */
    void aGoKeepsThePresetUntilItsCueLightsIt();
    /** A cue running already elsewhere when its pre-set was made, then
     *  jumped past: put back, not held. */
    void aPresetForACueRunningElsewhereIsPutBackWhenJumpedPast();
    /** A GO, and another before the first lit the fixture: the fixture,
     *  lit by the second, keeps the first's look (never moved lit). */
    void aSecondGoBeforeTheFirstLightsItLeavesItsLook();
    /** A cue running elsewhere when planned, stopped there, then GO'd
     *  into: handed over like any GO. */
    void aCueStoppedElsewhereThenGoneIntoIsHandedOver();
    /** A jump past the pre-set's cue to one that lights the fixture:
     *  lit, it is not put back -- left as it is. */
    void aJumpToACueThatLightsItLeavesItAsItIs_data();
    void aJumpToACueThatLightsItLeavesItAsItIs();
    /** The cue started by something else (a button) is not this list's
     *  GO: jumped past, its dark fixture is put back. */
    void aCueStartedByAnotherIsNotThisListsGo();
    /** A fixture that can't be told dark (its mode changed to one with no
     *  dimmer or shutter) is not written to when let go of. */
    void aFixtureThatCannotBeToldDarkIsNotPutBack();

    /* A shutter is a dimmer too (2026-11-12) */
    /** "Closed" is the definition's close capabilities (a ShutterClose
     *  preset, or one named so), never a strobe or a "No function". */
    void closedIsTheDefinitionsCloseCapability();
    /** The dimmer down keeps it dark whatever the shutter: pre-set as
     *  before, the next cue's shutter (open) with the rest -- the dimmer
     *  is what keeps it dark, the GO brings the level. */
    void aDarkDimmerPresetsTheShutterToo();
    /** The dimmer up behind a closed shutter is dark: pre-set, the shutter
     *  left closed (not held open), not handed off while it stays closed,
     *  handed off when the cue opens it. */
    void aClosedShutterIsDarkAndStaysClosed();
    /** A fixture with a shutter and no dimmer: pre-set, the shutter left
     *  closed, released on reveal (the shutter opens). */
    void aShutterOnlyFixtureIsMovedInBlack();
    /** No dimmer, and no shutter that can close (a strobe channel): never
     *  pre-set, and never lit by a cue as far as the planner can tell. */
    void aFixtureWithNeitherIsSkipped();
    /** A shutter auto-open opens (the dimmer up, nothing sets the shutter)
     *  is open on stage: not dark, so not pre-set. */
    void anAutoOpenedShutterIsNotDark();
    /** A manual mark on a fixture dark by its shutter is not the planner's. */
    void aManualMarkIsLeftAlone();
    /** A next cue that closes the shutter does not light the fixture: not
     *  pre-set, and a mark on it dangles. */
    void aCueThatClosesTheShutterDoesNotLightIt();

    /* A dimmer inside the head (2026-12-23) */
    /** Definitions that put the Dimmer in the head (no master dimmer), as
     *  the show's LED Movinghead+Circle spots and 36LED Moving Heads: dark,
     *  the pan is sent ahead, the level is not, and the GO finds it there. */
    void aDimmerInsideTheHeadIsMovedInBlack_data();
    void aDimmerInsideTheHeadIsMovedInBlack();
    /** The same heads lit: never moved. */
    void aLitHeadWithItsDimmerInsideIsNotMoved_data();
    void aLitHeadWithItsDimmerInsideIsNotMoved();
    /** A colour ring no dimmer dims: on, the head is not dark; off, it is
     *  moved with the next cue's ring colour left for the GO. */
    void aColourRingIsLight_data();
    void aColourRingIsLight();
    /** Marked by hand with its ring on: the mark holds the ring, so it is
     *  not taken for a cue lighting the head; the dimmer still is. */
    void aMarkByHandKeepsItsRing();
    /** Several heads: dark only when every one is, one that mixes its light
     *  from colours with no dimmer included; any of them lights it. */
    void severalHeadsAreDarkOnlyTogether();
    /** Colours alone, no dimmer anywhere: not moved, as before. */
    void aFixtureThatOnlyMixesColoursIsNotMoved();
    /** An effect dips the level to nothing for a moment: the head stays
     *  where its cue has it (a mark is under every cue). */
    void aDipToDarkLeavesTheHeadWhereItsCueHasIt();

private:
    Doc *m_doc = nullptr;
    MarkEffect *m_mark = nullptr;
    quint32 m_fixtureA = 0;   //!< will be lit by the upcoming cue
    quint32 m_fixtureB = 0;   //!< will NOT be lit by the upcoming cue

    /** Adds a fixture: Pan, then a Dimmer (@p dimmer), then a Shutter
     *  (closed 0-7, open 8-255) when @p shutter, else a strobe-only
     *  Shutter channel. Returns its id; its channel numbers in order. */
    quint32 addShutterFixture(quint32 address, bool dimmer, bool shutter);
    /** Adds a fixture of @p mode of the definition file @p file; null when
     *  it does not load. */
    Fixture *addFromFile(const QString &file, const QString &mode, quint32 address);
};

#endif // MARKPLANNER_TEST_H
