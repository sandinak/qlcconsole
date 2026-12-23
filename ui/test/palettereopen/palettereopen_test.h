/*
  Q Light Controller Plus - qlcconsole
  palettereopen_test.h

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

#ifndef PALETTEREOPEN_TEST_H
#define PALETTEREOPEN_TEST_H

#include <QObject>
#include <QString>

class App;

/* Show copy walk 12-23: palettes the show tree made for one show (inline
   ones, as Refine's keep makes) outlived File > Open of the next and took
   the place of its own palettes with the same ids. */
class PaletteReopen_Test : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void anotherShowOpensWithItsOwnPalettes();
    void aRefineKeepThenTheShowCopyOpensWithItsOwn();

private:
    void settle(int ms);
    QString showCopy() const;

    App *m_app = nullptr;
};

#endif
