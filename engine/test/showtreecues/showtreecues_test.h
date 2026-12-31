/*
  Q Light Controller Plus - Test Unit
  showtreecues_test.h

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

#ifndef SHOWTREECUES_TEST_H
#define SHOWTREECUES_TEST_H

#include <QObject>
#include <QHash>

#include "showtreecommand.h"

class Doc;

/* The command line on several cues, or several layers, at once: what is
   selected in the tree, or a run of cues named (`cue 1 thru 4 …`). */
class ShowTreeCues_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    void bareWordsActOnEveryCueSelected_data();
    void bareWordsActOnEveryCueSelected();
    void oneCueWordsSaySo();
    void deleteTakesCuesAndLayers();
    void copyTakesWhatIsSelectedAndDupItsCues();
    void pasteGoesAfterTheLayerSelected();
    void aRunOfCuesIsSelected();
    void aRunOfCuesTakesACommand();
    void aLookOnARunOfCues();
    void aLookOnARunTracksOn();
    void aLookOnARunFailsWhole();
    void aLookOnTheCuesSelected();
    void updateChangesItWhereItWasSet();
    void updateSaysWhatItCannotDo();
    void tabGoesOnAfterThem();
    void pageSettingsTyped_data();
    void pageSettingsTyped();
    void pageSettingsSayWhatTheyCannotDo();
    void crewCallsTyped();
    void hitSettingsTyped();
    void bringAndStartHereTyped();
    void aNumberIsNeverPutRight();
    void aRowThatIsNotTheCues();
    void releaseSaysWhichWay();
    void nothingDroppedFromTheLine();
    void layerWordsActOnEveryCueSelected();
    void oneCueWordsRefuseSeveral_data();
    void oneCueWordsRefuseSeveral();
    void renumberAsksWhileListening();
    void aCueByItsNameInEveryCommand();
    void anEffectOfTheLibrary();
    void splitAndMergeTyped();
    void cutTidyAndReplayTyped();
    void listAndProductionSettingsTyped();
    void levelsAndHitsRenumberedTyped();
    void hitFoldersTyped();
    void tabOffersThePageSettings();
    void whatTheMouseDidHasItsLine_data();
    void whatTheMouseDidHasItsLine();
    void whatTheMouseDidToSongsAndHits_data();
    void whatTheMouseDidToSongsAndHits();
    void noLineWhereNoneSaysItAll_data();
    void noLineWhereNoneSaysItAll();
    void whatAnEditReachedIsNotWhatItWasMadeOn();

private:
    /** What the mouse did, on the show aShow() makes. */
    typedef std::function<bool(ShowTreeCues_Test &t, ShowTreeController *st)> Does;
    void aShow();
    /** @a does it, with cues @a numbers selected after it: typedChange(). */
    QString lineFor(const Does &does, const QStringList &numbers, bool *done);
    /** aShow() is up: @a does, with @a selected, says @a line, and undone and
     *  typed it is the same show in one undo step. */
    void sameByItsLine(const Does &does, const QStringList &selected, const QString &line);
    /** The tree as it would be saved, but for the numbers it is known by. */
    QString saved() const;
    ShowTreeCommand::Result run(const QString &line);
    /** @a line runs; the context goes on from it. */
    bool runs(const QString &line);
    quint32 palette(int type, const QString &name, const QVariant &value);
    quint32 group(const QString &name, const QList<quint32> &fixtures);
    quint32 cue(const QString &number, const QStringList &lines = {});
    /** What cue @a number has of its own: "Towers: Blue, Full | Steps: Red" */
    QString inside(const QString &number) const;
    /** What it plays: the same, tracked values too. */
    QString plays(const QString &number) const;
    /** The cues' numbers, "1 2 4". */
    QString numbers() const;
    /** Cues by number; "hit Stab": that one of m_hits. */
    void select(const QStringList &numbers);
    const ShowTree::Cue *at(const QString &number) const;

    Doc *m_doc = nullptr;
    ShowTreeCommand *m_cmd = nullptr;
    ShowTreeCommand::Context m_ctx;
    QHash<QString, quint32> m_groups;
    QHash<QString, quint32> m_hits;
    QList<quint32> m_fixtures;
};

#endif
