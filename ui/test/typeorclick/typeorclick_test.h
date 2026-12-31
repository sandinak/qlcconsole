/*
  Q Light Controller Plus - qlcconsole
  typeorclick_test.h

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

#ifndef TYPEORCLICK_TEST_H
#define TYPEORCLICK_TEST_H

#include <QObject>
#include <QStringList>

class QLabel;
class QWidget;
class Doc;
class ShowTreeView;
class SeveralCuesPage;
class QTreeWidgetItem;
class QTreeWidget;
class ShowTreeController;

/* Type it or click it (UX-92) in the Show Tree's window: the page for several
   cues, the line that could have been typed after what the mouse did, and
   clicks and a board's SELECT into a half-typed line.
   Which line says which change is engine/test/showtreecues's. */
class TypeOrClick_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void severalCuesShareOnePage();
    void aTimeGoesToAllOfThem();
    void aTimeTypedAndLeftIsNotLost();
    void escPutsTheirTimesBack();
    void modeSkipAndTheNextCue();
    void oneLookOnAGroupInAllOfThem();
    void severalHits();
    void studentHasFewerFields();

    void theLineShowsAfterAMenuAction();
    void theLineShowsAfterThePageAndTheKeys();
    void itsLinkPutsItInTheLine();
    void itGoesWithTheNextChange();
    void nothingWithTheCommandLineHidden();

    void anEditSaysHowManyOthersItReached();
    void theCountGoesByItself();
    void aTypedLinesAnswerHasTheCountToo();
    void theCountIsNeverOverAQuestion();

    void aClickGoesIntoAHalfTypedLine();
    void withNothingTypedAClickSelects();
    void clickAgainTakesItsPlace();
    void shiftIsThruAndCommandAdds();
    void aLayerAGroupAndAPalette();
    void whatDoesNotFitSaysWhatDoes();
    void dragsAndDoubleClicksAreAsTheyWere();
    void theJogStepsTheCue();
    void aDeleteWithNoCueSelected();
    void aStripsSelectGoesIn();
    void notInOperate();
    void inBuildToo();

    void aShellsKeysInBothLines();
    void undoInTheEmptyLineIsTheShows();
    void anUndoGoesBackToTheCueBefore();
    void theTreeAndTheLineShareTheKeyboard();
    void leftInTheLineStaysInTheCue();
    void returnInAFieldGivesTheKeyboardBack();
    void returnInEveryField();
    void aLayerIsKept();
    void aLineThatFailedIsNotInTheWay();
    void norIsItInBuild();
    void buildsListAndItsLineShareTheKeyboard();
    void clearEmptiesWhatTheLineShows();
    void viAndWhatEscIsForOnTheScreen();

private:
    /** The row of @a kind and @a id; a layer's or a Library row's as well. */
    QTreeWidgetItem *row(QTreeWidget *tree, int kind, quint32 id) const;
    void click(QTreeWidget *tree, QTreeWidgetItem *item, Qt::KeyboardModifiers mods = Qt::NoModifier);
    void clickCue(const QString &number, Qt::KeyboardModifiers mods = Qt::NoModifier);
    /** Type @a text in the command line, in place of what is there. */
    void type(const QString &text);
    QString line() const;
    quint32 cue(const QString &number) const;
    /** Select cues @a numbers, the last the current one. */
    void select(const QStringList &numbers);
    template<class T> T *find(const char *name) const;
    /** Type @a text over what field @a name has, and Return. */
    void enter(const char *name, const QString &text, bool leave = true);
    void choose(const char *box, const QString &text);
    /** "2 s" of cues @a numbers' fade in: their times, joined. */
    QString fadeIns(const QStringList &numbers) const;
    /** What the command line says, without its link. */
    QString said() const;
    /** Towers take palette @a colour in cue @a number, as a drop does it. */
    void colourTowers(const QString &number, const QString &colour);

    Doc *m_doc = nullptr;
    ShowTreeController *m_st = nullptr;
    ShowTreeView *m_view = nullptr;
    SeveralCuesPage *m_page = nullptr;
    quint32 m_list = 0;
    quint32 m_towers = 0, m_cyc = 0, m_blue = 0;
};

#endif
