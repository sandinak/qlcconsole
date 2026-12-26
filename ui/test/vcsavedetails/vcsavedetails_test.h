/*
  Q Light Controller Plus - Unit test
  vcsavedetails_test.h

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

#ifndef VCSAVEDETAILS_TEST_H
#define VCSAVEDETAILS_TEST_H

#include <QObject>

class Doc;

/** Every key, input and option a Virtual Console control can save, opened
 *  from a show and saved again: nothing in the file is dropped or changed.
 *  Most of these are written only once somebody sets them, so a plain
 *  console never meets them. A pasted copy has them all too. */
class VCSaveDetails_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void comesBackAsSaved_data();
    void comesBackAsSaved();
    void aCopyIsTheSame_data();
    void aCopyIsTheSame();
    void aClockStartsEverythingOnTime();

private:
    Doc *m_doc = nullptr;
};

#endif
