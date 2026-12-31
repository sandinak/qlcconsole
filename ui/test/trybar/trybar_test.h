/*
  Q Light Controller Plus - qlcconsole
  trybar_test.h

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

#ifndef TRYBAR_TEST_H
#define TRYBAR_TEST_H

#include <QObject>

class ShowTreeController;
class ShowTreeView;
class QPushButton;
class QLabel;
class Doc;

/** A change tried on the Show Tree's command line: the page says it isn't
 *  recorded, and Keep, Let Go and Esc end it. */
class TryBar_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void theStripSaysWhatIsTried();
    void keepAndLetGo();
    /** Esc: what is typed first, then the try; from the tree too. */
    void escLetsGo();
    void anotherCueLetsGo();
    /** Let go of by anything but Esc, Let Go, keep or undo: said, once, after
     *  the answer of the line that did it. */
    void lettingGoIsSaid_data();
    void lettingGoIsSaid();
    /** With what else the row says of the change that did it: the line for it,
     *  and the cues it reached. */
    void lettingGoAndWhatChanged_data();
    void lettingGoAndWhatChanged();
    /** Screens only: tried on the screens, and the stage isn't touched. */
    void screensOnly();
    /** Stop on the page was for before: a try is seen. */
    void afterStopOnThePage();
    /** An effect's setting is a copy, never the show's own palette. */
    void anEffectSetting();
    /** With the line opened as a terminal, wherever that is; and with lights picked. */
    void inTheTerminal();
    /** What it reached is said once it is kept, not while it is tried. */
    void theOthersAreCountedOnceItIsKept();
    /** QLC_SHOT_DIR=…: the page while trying. */
    void shots();

private:
    QString run(const QString &line);
    QPushButton *button(const char *name) const;
    bool barShown() const;
    QString barText() const;
    QString badge() const;
    void tick(int times);
    QString towers() const;

    Doc *m_doc = nullptr;
    ShowTreeController *m_st = nullptr;
    ShowTreeView *m_view = nullptr;
    quint32 m_one = 0, m_two = 0;
};

#endif
