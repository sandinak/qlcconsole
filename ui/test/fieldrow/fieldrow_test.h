/*
  Q Light Controller Plus
  fieldrow_test.h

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

#ifndef FIELDROW_TEST_H
#define FIELDROW_TEST_H

#include <QObject>

/* FieldRow (docs/design/CUE_PAGE_ROWS.md): the fields of one area of a page,
   side by side and wrapping whole, and the teal mark of an Advanced one. The
   cue page made of them is in ui/test/showtreeview. */
class FieldRow_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void fieldsWrapWholeAndInOrder();
    void aHiddenFieldLeavesNoGap();
    void oneGrowsAndOneTakesALine();
    void aSentenceIsNeverCutOff();
    void rightToLeftIsMirrored();
    void aNameSaysWhatItsFieldSays();
    void aSetFieldWearsADot();
    void theHeadingIsLevelWithTheFirstLine();
    void anAdvancedNameIsTealInEveryTheme();
    void anAdvancedNameIsPlainInClassic();
    void aListIsAsWideAsItsLongestItem();
};

#endif
