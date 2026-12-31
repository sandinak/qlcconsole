/*
  Q Light Controller Plus - Unit test
  copycues_test.h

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

#ifndef COPYCUES_TEST_H
#define COPYCUES_TEST_H

#include <QObject>
#include <QHash>

#include "showtreecommand.h"

class Doc;

/* Cues put in between others, typed: every way of naming them (one, a list,
   thru, a dash, by name, what is selected) with copy, dup, paste and move and
   every ending, and the numbers they and their neighbours get. */
class CopyCues_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void everyWayOfNamingThem_data();
    void everyWayOfNamingThem();
    void aLayerGoesInACue();
    void whereThereIsRoomNothingIsAsked();
    void yMakesRoomNTakesPointsEscDoesNothing();
    void onlyAsManyMoveAsNeeded();
    void neverIntoAnotherPart();
    void beforeTheFirstOfASong();
    void aPointCueFollowsItsCue();
    void pointsLeaveSubCuesTheirNumbers();
    /** 1.3.1.S1: copied out, put in between, moved among its own. */
    void subCuesByTheirS();
    void whatPointsAtThemFollows();
    void moveMakesRoomToo();
    void aMoveInOnePlaceTradesNumbers();
    void wholeNumbersAndHundreds();
    void inASongShortNumbersAreIts();
    void theQuestionIsAskedAgainIfItChanged();
    /** In Operate: the question about room, or none; never a second one. */
    void inOperateItAsksOnce();
    /** 0.7 review: what a copy takes along, and what it says it doesn't. */
    void aNewCueByItsNumberFades();
    void aCopyLeavesTheTimeAndTheTimeline();
    void whatIsLeftBehindIsSaid();
    /** `dup` where a new cue would track the same: the copy, and what cue +
     *  makes instead (owner 2026-12-30). */
    void dupSaysCuePlusTracks_data();
    void dupSaysCuePlusTracks();
    /** A copied cue brings its sub-cues and hits (owner 2026-12-29). */
    void aCopyBringsItsSubCuesAndHits_data();
    void aCopyBringsItsSubCuesAndHits();
    void ontoACueItsSubCuesAndHitsToo();
    void aCopiedSongOrListBringsItsCuesHits();
    void whatFiresACopiedHitIsItsOwn();
    void aCueWithItsOwnRowsIsOneCue();
    void aCopiedListDoesNotFollowTimecodeToo();
    void aLayersNoteGoesWithIt();
    void aDashIsThru_data();
    void aDashIsThru();
    void aDashInANameStays();
    void whatCannotBeSaysWhatToType_data();
    void whatCannotBeSaysWhatToType();
    void tabOffersWhereAndWhatEachWayDoes();
    void tabAfterADash();

private:
    ShowTreeCommand::Result run(const QString &line);
    void select(const QStringList &names);
    /** The cue called @a name. */
    quint32 id(const QString &name) const;
    /** Sub-cues One (with hit Zing) and Two, and hit Clap, at Alpha; Three at Bravo. */
    void dressAlpha();
    /** "One [H1 Zing], Two | H1 Clap": the sub-cues and hits of a cue. */
    QString under(quint32 cue) const;
    /** The cue numbered @a number in the list. */
    quint32 at(const QString &number) const;
    /** "1.2.1 Alpha, 1.2.2 Bravo, …" of the cue list, or its song @a from. */
    QString cues(const QString &from = QString()) const;
    QStringList next(const QString &head) const;

    Doc *m_doc = nullptr;
    ShowTreeCommand *m_cmd = nullptr;
    ShowTreeCommand::Context m_ctx;
    quint32 m_list = 0;
};

#endif
