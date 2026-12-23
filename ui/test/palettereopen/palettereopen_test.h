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

/* A proof, not a test of the suite: does a palette the show tree made
   for one show (an inline one, as Refine's keep makes) outlive File ▸
   Open of another show, and take the place of that show's own palette
   with the same id? */
class PaletteReopen_Test : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void anInlinePaletteThenOpenAnotherShow();
    void aRefineKeepThenOpenTheShowAgain();

private:
    void settle(int ms);
    void openAsAPerson(const QString &path);
    QString showCopy() const;
    void report(const QString &tag);

    App *m_app = nullptr;
};

#endif
