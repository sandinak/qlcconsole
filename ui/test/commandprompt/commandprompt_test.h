/*
  Q Light Controller Plus - qlcconsole
  commandprompt_test.h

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
#ifndef COMMANDPROMPT_TEST_H
#define COMMANDPROMPT_TEST_H

#include <QObject>

class QTreeWidgetItem;
class Doc;
class ShowTreeView;
class CommandPrompt;
class ShowTreeController;

/* The prompt before the Show Tree's command line: the production, the cue
   list, the song and the cue it is in, which are the ones selected in the tree.
   What cd, ls and a short cue number do is engine/test/commandpath's. */
class CommandPrompt_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    void itSaysWhatIsSelected();
    void aClickInTheTreeMovesIt();
    /** Down to the layer; several rows at once. */
    void layersHitsAndSeveralCues();
    /** "Or type: …" and the prompt after a mouse action. */
    void theMouseAndItsLineAgree();
    void cdSelectsTheRow();
    void whatIsDoneThereStaysThere();
    void aNewNameShowsAtOnce();
    void theLineKeepsItsRoom();
    void itFitsItsWindow();
    void itIsReadOut();
    void aRowClickedIntoACd();
    /** "copy to X" copies the row clicked; a row clicked is where a copy goes. */
    void aCopyFromTheRowClicked();
    /** ⌘V and ⌘D with a cue right after: which of them gives way is asked. */
    void aPasteAsksWhenOthersMustMove();
    void theRoomDialog();
    /** `copy … after …`: y, n and Esc; and a dash for thru. */
    void theLineAsksTheSame();
    /** `.` and `open` open the row, one level; `close` folds it. */
    void openShowsWhatIsBelow();
    /** A cue's layers, in the tree and on its page: for that cue only. */
    void openShowsACuesLayers();
    void whatIsGoneToIsInTheMiddle();
    void openAfterStopAllPlaysNothing();
    /** Typed or with ⌫: the same question, and no changes nothing. */
    void aDeleteInOperateAsks();
    void deleteOnAGreyLayer();
    void editsInOperateAskOnceEveryWay_data();
    void editsInOperateAskOnceEveryWay();
    void aLetterStartsACommandNotAHit();
    /** An answer that has the line for it puts it in; Esc brings back what
     *  was typed. */
    void theLineMeantIsPutIn();
    /** Several lines pasted: in order, one Undo, up to one that fails or asks. */
    void severalLinesPasted();
    void aPastedLineThatFails();
    void aPastedLineThatAsks();
    void shots();

private:
    /** The row of @a kind that reads @a name. */
    QTreeWidgetItem *row(int kind, const QString &name) const;
    void click(QTreeWidgetItem *item, Qt::KeyboardModifiers mods = Qt::NoModifier);
    /** The line, typed and entered; what it said. */
    QString run(const QString &line);
    QString said() const;
    /** What the prompt reads, and the kind of row that is selected. */
    QString prompt() const;
    int kind() const;
    quint32 cue(const QString &number) const;
    /** The cues of Set 1 whose number starts with @a part: "1.0.1 Door opens, …". */
    QString cues(const QString &part) const;

private:
    Doc *m_doc = nullptr;
    ShowTreeController *m_st = nullptr;
    ShowTreeView *m_view = nullptr;
    CommandPrompt *m_prompt = nullptr;
    quint32 m_fall = 0;
    quint32 m_set1 = 0;
};

#endif
