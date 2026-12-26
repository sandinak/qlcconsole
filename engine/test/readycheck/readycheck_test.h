/*
  Q Light Controller Plus - Unit test
  readycheck_test.h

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

#ifndef READYCHECK_TEST_H
#define READYCHECK_TEST_H

#include <QObject>

class Doc;

/* The ready check: every crew station and named spotter asked at once, an
   answer from a phone only as good as that phone, a tick by hand kept. */
class ReadyCheck_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void everyoneIsAskedAndTheLineSaysWhoIsMissing();
    /** The phone goes: Left at once; back in a blink, still in place; back
     *  later, asked again */
    void anAnswerLastsOnlyWhileThePhoneIsThere();
    void aTickByHandNeedsNoPhoneAndStays();
    /** A tap for the check before, or after it ended, answers nothing */
    void aLateTapAnswersNothing();
    void askingAgainStartsOver();
    /** Saying they're in place arms and holds nothing */
    void aSpottersAnswerArmsNothing();
    void anotherShowEndsIt();

private:
    Doc *m_doc = nullptr;
    quint32 m_house = 0, m_fly = 0, m_spotter = 0;
};

#endif
