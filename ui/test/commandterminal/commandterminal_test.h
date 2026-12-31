/*
  Q Light Controller Plus - qlcconsole
  commandterminal_test.h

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

#ifndef COMMANDTERMINAL_TEST_H
#define COMMANDTERMINAL_TEST_H

#include <QObject>

class ShowTreeController;
class CommandTerminal;
class ShowTreeView;
class QToolButton;
class QSplitter;
class Doc;

/* The Show Tree's command line opened to a terminal: where it goes, what it
   keeps, what this computer remembers of it, and that its colours read. */
class CommandTerminal_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    /** The arrow opens it under the Library and the tree, and folds it. */
    void theArrowOpensItUnderTheTree();
    /** The Library folded or lent, the page's place: it follows. */
    void itFollowsWhatIsOverIt();
    /** A low window: the panes over it keep what they need. */
    void overTheFoldedLibrary();
    void thePanesKeepTheirRoom();
    /** Dragged, the lines set, open or folded: on this computer. */
    void itIsRemembered();
    /** The page's or the Workbench's foot; neither there, the tree's. */
    void underThePageInstead();
    /** The same line there, with the keyboard and ⌘Z as in the tab; closed, it
     *  is in the tab again. */
    void inItsOwnWindow();
    void aClickInTheTreeAnswersTheWindow();
    void theRecordReadsAsATerminal();
    /** A click on an earlier line has it in the line, and runs nothing. */
    void anEarlierLineComesBackByAClick();
    void escTakesTheClickedLineAway();
    /** What was typed there is the line's, but what is copied. */
    void typingInTheRecordGoesToTheLine();
    /** AI Assist's, over the line at first: then under the question. */
    void aLongAnswerGoesInTheRecord();
    void clearEmptiesIt();
    /** A part of the title's path goes there. */
    void theTitleHasTheWholePath();
    void thePromptSaysTheLastPartOrAll();
    /** The kept lines outlive the view. */
    void earlierLinesAreKept();
    void inOperateTheKeysStayTheShows();
    /** Every theme and every look: 4.5:1; Red Shift keeps its own. */
    void itsColoursRead();

private:
    void open();
    QToolButton *button(const char *name) const;
    /** The line, typed and entered. */
    void run(const QString &line);
    /** The place @a at of its menu, picked. */
    void put(int at);
    void makeView();

    Doc *m_doc = nullptr;
    ShowTreeController *m_st = nullptr;
    ShowTreeView *m_view = nullptr;
    CommandTerminal *m_terminal = nullptr;
    QSplitter *m_split = nullptr;
};

#endif
