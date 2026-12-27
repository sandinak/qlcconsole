/*
  Q Light Controller Plus - Test Unit
  showtreecopy_test.h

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

#ifndef SHOWTREECOPY_TEST_H
#define SHOWTREECOPY_TEST_H

#include <QObject>
#include <QHash>

#include "showtreecommand.h"

class Doc;

/* `copy … to …` and `replace … with …`: one thing onto another, typed. */
class ShowTreeCopy_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void aCueOntoACueAsksFirst();
    void theQuestionGoesWithAnyOtherLine();
    void whatChangedSinceIsAskedAgain();
    void anywayDoesNotAsk();
    void aNumberNotThereIsMade();
    void severalCuesAtOnce();
    void copyWithoutToIsStillForPaste();
    void aLayerIntoOtherCues();
    void aLayerFromAnotherCue();
    void aLayerThatOnlyTracksInIsSaid();
    void someLooksOfALayer();
    void aCueLook();
    void oneGroupLikeAnother();
    void aCueListOntoAnother();
    void aCueListIntoAnotherProduction();
    void aProductionOntoAnother();
    void aRunningListIsNotReplaced();
    void aPaletteReplaced();
    void whatDoesNotReadIsSaid();
    void tabOffersWhatFits();
    void onlyTheTimes();
    void aHitToAnotherCue();
    void aHitOntoAHit();
    void aSongOntoAnother();
    void aSongAsANewOne();
    void aSongIntoAnotherList();
    void aLayerMovedToAnotherCue();
    void twoCuesSwapped();
    void twoSongHeadsSwappedLeaveTheSongs();
    void twoGroupsSwapped();
    void dupWithAToIsCopy();
    void severalCuesSelected();
    void tabOffersTheSecondRound();

private:
    ShowTreeCommand::Result run(const QString &line);
    /** @a line runs, with no question. */
    bool runs(const QString &line);
    QStringList next(const QString &head) const;
    quint32 palette(int type, const QString &name, const QVariant &value);
    quint32 group(const QString &name, const QList<quint32> &fixtures);
    /** Cue @a number of the list, with a layer on each of @a layers: the
     *  group's name and its palette's. */
    quint32 cue(const QString &number, const QString &name,
                const QList<QPair<QString, QString>> &layers = {});
    const ShowTree::Cue *at(const QString &number, quint32 list = 0) const;
    /** "Towers: Blue, Full | Steps: Red" */
    QString inside(const QString &number, quint32 list = 0) const;

    Doc *m_doc = nullptr;
    ShowTreeCommand *m_cmd = nullptr;
    ShowTreeCommand::Context m_ctx;
    QHash<QString, quint32> m_groups, m_palettes;
    QList<quint32> m_fixtures;
};

#endif
