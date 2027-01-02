/*
  Q Light Controller Plus
  commandpath_test.h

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

#ifndef COMMANDPATH_TEST_H
#define COMMANDPATH_TEST_H

#include <QObject>

#include "showtreecommand.h"

class Doc;

/** Where the command line is: the path of its production, cue list, song, cue
 *  and layer, cd, ls and pwd, and cue numbers read in the song. */
class CommandPath_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    /** The path is the selection's: a row's own place, a cue's song, a hit's
     *  cue. */
    void thePathIsWhatIsSelected();
    /** Down to the layer; and several cues or layers at once. */
    void layersAndSeveralRows();
    /** cd takes all the path shows: a cue by its number, as cue reads it. */
    void cdGoesToACue_data();
    void cdGoesToACue();
    void cdGoesThere_data();
    void cdGoesThere();
    /** A name that isn't there changes nothing, and says what was meant. */
    void aNameThatIsntThere_data();
    void aNameThatIsntThere();
    void cdBackToWhereItWas();
    void aTrackedLayerIsNoOtherList();
    void lsListsAndSelectsNothing();

    /** In a song, a number without the song's part is that song's cue. */
    void numbersInASong_data();
    void numbersInASong();
    /** What a typed delete takes: a cue of the song on the prompt, or
     *  nothing. */
    void aDeleteStaysInItsSong();
    /** "Or type: …" after a mouse action, typed at the prompt it leaves. */
    void theLineShownIsReadThere();
    void newCuesGoInTheSong();
    void aNewCueGoesWhereItSays_data();
    void aNewCueGoesWhereItSays();
    void aNewCueSaysWhyNot_data();
    void aNewCueSaysWhyNot();
    /** thru: the second number is of the same part as the first. */
    void aRangeInASong();
    /** A line reads all its numbers where it was typed. */
    void oneLineOnePlace();
    /** Songs by the hundred: 5 in song 200 is 205. */
    void hundreds();
    /** Lists numbered 1, 2, 3, or with no songs, read as they always did. */
    void plainListsReadAsBefore();

    /** `song` (and section) selects the song there is, and makes no second. */
    void songSelectsOrMakes();
    /** Tab after cd: what is in here, then beside it, then further down. */
    void tabListsPlaces();
    void tabListsTheSongsCuesFirst();
    void buildHasNoPath();
    void copyFromWhereItIs_data();
    void copyFromWhereItIs();
    void aCopyWithANewNameAsks();
    void tabWhereACopyGoes();
    /** `open`, `close` and `.`: which rows, where the line is after, and
     *  what it says. The rows themselves: CommandPrompt_Test. */
    void openAndClose_data();
    void openAndClose();
    void aDotIsNoNumber();
    void openIsNoStageWord();
    void tabAfterOpen();

    /** `cue 1.0.2 fade 3` does it in that cue, by its number or its name. */
    void aCommandForOneCue_data();
    void aCommandForOneCue();
    /** Only `rename`, or quotes, change the name a cue has. */
    void aCueKeepsItsName_data();
    void aCueKeepsItsName();
    void aCueByItsName();
    /** In Operate a delete, and what GO plays, ask; in Design they don't. */
    void operateAsksFirst_data();
    void operateAsksFirst();
    /** A new song, list, production or cue is said, and a slip asks. */
    void whatIsNewIsSaid();
    void aSlipOfANameAsks_data();
    void aSlipOfANameAsks();
    void renameAloneKeepsTheName();
    void undoSeveral();
    void twoTimesOrACue();
    /** A time that is no number, or longer than counts in milliseconds:
     *  said, and nothing changes */
    void aTimeHasAnEnd();
    /** The answer to a wrong line is about that line. */
    void whatIsWrongIsSaid_data();
    void whatIsWrongIsSaid();

    /** at 50, full, out, +10: as other desks have them. */
    void levelsAsOnOtherDesks_data();
    void levelsAsOnOtherDesks();
    void aNamedLevelWins();
    void levelsUpOverARange();
    void noLevelToChange_data();
    void noLevelToChange();
    void atInAName();
    /** fade 3/5: in 3, out 5. */
    void inAndOutWithASlash();
    void aNumberThatEndsACommand();
    void aPasteInOperateAsksOnce();
    void editsInOperateAskOnce_data();
    void editsInOperateAskOnce();
    void oneYesIsForAllOfOperate();
    /** time, rm, cp: our line is offered, and it runs. */
    void wordsOfOtherSystems_data();
    void wordsOfOtherSystems();
    /** go, stop: no command plays or stops the show. */
    void playIsNotTyped_data();
    void playIsNotTyped();
    void aNameBeforeAnotherSystemsWord();
    /** Each line that copies, with a cue selected that was deleted since. */
    void aSelectedCueThatIsGone_data();
    void aSelectedCueThatIsGone();

private:
    using Cmd = ShowTreeCommand;

    /** The line run where @a m_ctx is; it moves on as the tab does. */
    Cmd::Result go(const QString &line);
    /** `cd`, checked. */
    void at(const QString &path);
    QString here() const { return m_cmd->path(m_cmd->dirOf(m_ctx)); }
    /** The number of the cue selected; empty: none. */
    QString cueHere() const;
    /** The level @a group plays at in the cue, in percent; -1: none. */
    int levelOf(const QString &number, const QString &group) const;
    quint32 cueOf(const QString &number) const;
    /** A new layer of cue @a number on @a group. */
    void nameCues();
    quint32 layerOn(const QString &number, const QString &group, const QString &name = QString());
    /** The place alone, with no cue. */
    QString placeHere() const { return m_cmd->path(m_cmd->dirOf(m_ctx).place()); }
    /** The Show Tree as it is saved, to see that a line changed nothing. */
    QString tree() const;
    QStringList numbers() const;
    /** What Tab lists, and what it makes of the line. */
    QStringList names(const QString &line) const;
    QString completed(const QString &line);

    Doc *m_doc = nullptr;
    ShowTreeController *m_st = nullptr;
    ShowTreeCommand *m_cmd = nullptr;
    ShowTreeCommand::Context m_ctx;
    quint32 m_fall = 0, m_set1 = 0, m_set2 = 0;
};

#endif
