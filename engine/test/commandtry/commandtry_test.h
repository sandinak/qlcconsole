/*
  Q Light Controller Plus
  commandtry_test.h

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

#ifndef COMMANDTRY_TEST_H
#define COMMANDTRY_TEST_H

#include <QObject>

#include "showtreecommand.h"

class Doc;

/** `try` and `keep`: a change to the cue in edit, seen and not recorded. */
class CommandTry_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    /** What plays is the try; the tree, the file, Undo and what GO plays are
     *  as they were, while it is tried and after. */
    void shownAndNotRecorded_data();
    void shownAndNotRecorded();
    /** It goes with the next thing done: nothing of it is left on or in the
     *  show. */
    void letGoBy_data();
    void letGoBy();
    /** keep is the line typed without try, and one Undo. */
    void keepRecordsIt();
    /** A second try adds to the first, and Blind draws both. */
    void triesAddUp();
    /** A refused line leaves what was tried before. */
    void refused_data();
    void refused();
    void aLightCalledTry();
    void recordWhileTrying();
    void aQuestionInATry();
    /** Lights picked on the plot: their layer is what goes, never the cue. */
    void withLightsPicked();
    /** Tab goes on in the line after try. */
    void tab();
    /** The show saved while something is tried has none of it. */
    void openedAgain();

private:
    using Cmd = ShowTreeCommand;
    Cmd::Result go(const QString &line);
    void tick(int times);
    /** The red, green and blue Towers are sent; as hex. */
    QString towers() const;
    /** The whole show as it would be saved. */
    QString saved() const;
    /** Functions and palettes the show holds. */
    QStringList held() const;
    /** After what was let go of has faded and gone. */
    void settle();

    Doc *m_doc = nullptr;
    ShowTreeController *m_st = nullptr;
    ShowTreeCommand *m_cmd = nullptr;
    ShowTreeCommand::Context m_ctx;
    quint32 m_list = 0, m_one = 0, m_two = 0;
};

#endif
