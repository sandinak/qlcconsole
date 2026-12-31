/*
  Q Light Controller Plus
  blocking_test.h

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef BLOCKING_TEST_H
#define BLOCKING_TEST_H

#include <QObject>

class Doc;

class Blocking_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void aTargetStandsWhereItsBlockingSays();
    void aBlockingIsAnOffsetSoAVenueMovesIt();
    void aCueTracksItsBlockingForward();
    void aimDmxFollowsTheCuesBlocking();
    void areaAndLineShapesChangePerBlocking();
    void theFollowSpotFollowsTheBlockedPosition();
    void theFollowSpotStickMovesTheLiveBlocking();
    /** A new show's follow-spot cue starts on its own subject, not where
     *  the last show's beam was left (Hold Last Position is per show). */
    void aNewShowsFollowSpotStartsOnItsOwnSubject();
    /** Flying a spot never writes where the show has its subject: not in
     *  the cue it is flown in, not in the ones after. */
    void aHeadGoesSteadilyWhereACueHasItsTarget();
    void flyingASpotNeverWritesTheShow_data();
    void flyingASpotNeverWritesTheShow();
    void aRecordedMoveOutlivesTheFollowSpotBefore_data();
    void aRecordedMoveOutlivesTheFollowSpotBefore();
    void aFlownSubjectGoesWhereTheNextCuePutsIt();
    void aFlownSubjectCarriesOnWhereNoCueMovesIt();
    void aFollowSpotStartsWhereItsCueSays_data();
    void aFollowSpotStartsWhereItsCueSays();
    void aPushedStickTakesOverFromACuesMove_data();
    void aPushedStickTakesOverFromACuesMove();
    void aCueThatPlacesTheSubjectAgainHasTheSay();
    void aFollowSpotGoneByLeavesNoOneFlown();
    void anEditOfItsPlaceEndsAFlight();
    void anUndoOnThePlotLeavesAFlight();
    void aDarkLightWaitsWhereTheFollowSpotWillStart_data();
    void aDarkLightWaitsWhereTheFollowSpotWillStart();
    void aDarkLightWaitsWhereTheNextCueHasItsTarget_data();
    void aDarkLightWaitsWhereTheNextCueHasItsTarget();
    void blockingSurvivesSaveAndLoad();
    void anOldShowLoadsWithDefaultAndPlaysTheSame();
    void showReviewSaysWhenABlockingIsOutOfReach();
    /** Moves in a cue: recorded for that cue on, never before it. */
    void aRecordedMoveChangesThatCueAndTheOnesAfter();
    void aSharedSetIsCopiedForTheCueRecorded();
    void sendingHomeAndDeletingAMove();
    /** Cues copied, moved, swapped and deleted: each keeps its own moves,
     *  and no other target moves for it. */
    void aCueTakesOnlyItsOwnMovesAlong_data();
    void aCueTakesOnlyItsOwnMovesAlong();
    void aSetNamedByCuesStaysWhole();
    void aMoveSaidAgainIsNotLost();
    /** A sub-cue's move comes with the cue that is copied, and no other. */
    void aSubCuesMoveComesWithItsCue();
    void inOperateWhatIsOnStageStays();
    void movingTheHomeLeavesRecordedPlaces();
    void recordingEndsWithItsCueAndDesign();
    void theStickInDesignMovesTheHomeUnlessRecording();
    /** A board's fader on a move: tried part way, never in the show. */
    void aMoveIsTriedPartWayInThePreviewOnly();
    void aHitOverACueKeepsItsRecordedMoves();
    void theLayersAimedAtATarget();
    /** The stage areas and the show's marks: a move goes to one by name. */
    void aMoveGoesToAPointByName();

private:
    Doc *m_doc = nullptr;
};

#endif
