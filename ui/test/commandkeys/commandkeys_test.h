/*
  Q Light Controller Plus - qlcconsole
  commandkeys_test.h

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

#ifndef COMMANDKEYS_TEST_H
#define COMMANDKEYS_TEST_H

#include <QObject>

#include "showtreecommand.h"

class CommandCompleter;
class CommandKeys;
class QLineEdit;
class QWidget;
class Doc;

/* A shell's editing keys in a command line (ui/src/commandkeys.h): the lines
   run before, the emacs keys, and vi. That the Show Tree's line and Build's
   have them is ui/test/typeorclick's. */
class CommandKeys_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void controlUClearsTheLine();
    void emacs_data();
    void emacs();
    void cutsAddUpAndLeaveTheClipboard();
    void arrowsBringBackEarlierLines();
    void aHalfTypedLineIsNotLost();
    void controlPAndN();
    void controlRFindsAnEarlierLine();
    void theLineHasItsKeysBeforeTheWindow();
    void arrowsMoveTheList();
    void ctrlLAsksToClear();
    void aLetterInTheListGoesInTheLine();
    void undoInAnEmptyLineIsTheShows();
    void standardIsAnyTextField();

    void vi_data();
    void vi();
    void viUndoesAndRepeats();
    void viEarlierLines();
    void viEscAndTabsList();
    void viStartsEachLineTyping();
    void viGoesOnTypingAfterAClick();
    void viSaysWhichMode();
    void theSettingIsForEveryLineAtOnce();
    void viWithoutTheEmacsKeys();

private:
    void type(const QString &text);
    void key(Qt::Key key, Qt::KeyboardModifiers mods = Qt::NoModifier);
    /** ⌃ and @a k: the key marked Ctrl, on this computer. */
    void control(Qt::Key k);
    /** The line as it reads, | where the cursor is. */
    QString line() const;
    /** Set it so. */
    void setLine(const QString &text);
    void run(const QString &text);

    Doc *m_doc = nullptr;
    ShowTreeCommand *m_cmd = nullptr;
    QWidget *m_window = nullptr;
    QLineEdit *m_line = nullptr;
    CommandCompleter *m_completer = nullptr;
    CommandKeys *m_keys = nullptr;
    QStringList m_ran;
    int m_escapes = 0;              //!< Esc nothing had a use for
};

#endif
