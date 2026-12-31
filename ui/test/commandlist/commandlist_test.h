/*
  Q Light Controller Plus - qlcconsole
  commandlist_test.h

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

#ifndef COMMANDLIST_TEST_H
#define COMMANDLIST_TEST_H

#include <QObject>

#include "showtreecommand.h"

class CommandCompleter;
class QTreeWidget;
class QLineEdit;
class QWidget;
class Doc;

/* Tab in a command line and the list it opens over the line
   (ui/src/commandcompleter.h): what the keys and the mouse do. What the list
   has in it is engine/test/commandtab's. */
class CommandList_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void tabOpensTheListOverTheLine();
    void theListGoesOnWithTheLine();
    void tabStepsAndShiftTabStepsBack();
    void arrowsMarkAndTabTakes();
    void escPutsBackWhatWasTyped();
    void enterRunsTheLineAsItStands();
    void aClickPutsOneIn();
    void aWordInTheMiddle();
    void itSaysWhenNothingFits();
    void cuesWithNothingSelected();
    void theLineKeepsTheKeyboard();
    void goesUnderALineAtTheTop();

private:
    void type(const QString &text);
    void key(Qt::Key key, Qt::KeyboardModifiers mods = Qt::NoModifier);
    QStringList rows() const;
    /** The words marked in the list; empty: none. */
    QString marked() const;
    quint32 group(const QString &name, int fixture);
    quint32 colour(const QString &name, const QString &rgb);

    Doc *m_doc = nullptr;
    ShowTreeCommand *m_cmd = nullptr;
    ShowTreeCommand::Context m_ctx;
    QWidget *m_window = nullptr;
    QLineEdit *m_line = nullptr;
    CommandCompleter *m_completer = nullptr;
    QTreeWidget *m_list = nullptr;
    QStringList m_ran;
};

#endif
