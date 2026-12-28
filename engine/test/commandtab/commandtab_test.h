/*
  Q Light Controller Plus
  commandtab_test.h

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

#ifndef COMMANDTAB_TEST_H
#define COMMANDTAB_TEST_H

#include <QObject>

#include "showtreecommand.h"

class Doc;

/** Tab on the command line: what may come next, likeliest first. */
class CommandTab_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    /** The text of a form says what comes next, with nothing else written
     *  for the command. */
    void aFormSaysWhatComesNext_data();
    void aFormSaysWhatComesNext();
    void onlyTheWaysThatStillFit();
    /** Every command in the table completes: each word of each example is
     *  offered where it stands, or is something a person types. */
    void everyCommandCompletes();
    /** The cue's own layers first, with what they play; everyday words
     *  before the rest; only the cue's layers where only they fit. */
    void theSelectedCueComesFirst();
    void attributesFollowLights();
    void palettesPickedLatelyComeFirst();
    void cuesInOrderWithTheirNames();
    /** `colour …` with layers selected, and in Build. */
    void aLookForWhatIsSelected();
    void aNameByAnyWordOrASlip();
    void tabGoesRoundBothWays();
    /** A click on a cue, a group, a palette: the line with it put in. */
    void aClickPutsItsNameIn();
    /** What there is to copy, move, swap or replace is listed whatever is
     *  selected -- nothing, a production, a hit -- and the line runs there. */
    void cuesWhateverIsSelected_data();
    void cuesWhateverIsSelected();
    /** Both sides of every copy: what there is, less what is copied. */
    void fromAndToOfACopy();
    void nothingToListSaysWhy();
    void aDeleteLeavesNoCueSelected();

private:
    QStringList names(const QString &line, int most = 100) const;
    QString meaning(const QString &line, const QString &name) const;
    quint32 palette(int type, const QString &name, const QString &value = QString());
    quint32 group(const QString &name, const QList<quint32> &fixtures);
    /** A show with two productions, a hit and a sub-cue, in @a doc. */
    void twoProductions(Doc *doc);

    Doc *m_doc = nullptr;
    ShowTreeCommand *m_cmd = nullptr;
    ShowTreeCommand::Context m_ctx;
    QList<quint32> m_dims, m_movers;
    quint32 m_towers = 0, m_steps = 0, m_blue = 0, m_navy = 0, m_red = 0;
    quint32 m_setup = 0, m_verse = 0, m_chorus = 0;
};

#endif
