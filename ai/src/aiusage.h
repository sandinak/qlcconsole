/*
  Q Light Controller Plus - qlcconsole
  aiusage.h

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

#ifndef AIUSAGE_H
#define AIUSAGE_H

#include <QByteArray>
#include <QDate>
#include <QString>

#include "aisettings.h"

/** @addtogroup ai AI Assist
 * @{
 */

/**
 * What AI Assist's questions to Claude have cost this month, worked out here
 * from the token counts in each reply and the prices this build knows. This
 * computer's questions only, and an estimate: the Claude Console has the
 * bill. Kept in QSettings group "ai/usage/", a month at a time.
 */
namespace AiUsage
{
struct Tokens
{
    qint64 input = 0;               //!< neither written to nor read from the cache
    qint64 cacheWrite = 0;
    qint64 cacheRead = 0;
    qint64 output = 0;              //!< thinking included
    bool isEmpty() const { return input + cacheWrite + cacheRead + output == 0; }
};

struct Month
{
    double usd = 0;
    int questions = 0;
    /** Some of it was a model whose price this build doesn't know, counted
     *  at the dearest it does. */
    QString guessedModel;
};

/** The counts in a reply of Anthropic's Messages API. */
Tokens fromReply(const QByteArray &reply);
/** What @a t costs on @a model, in US dollars. @a known: false when the
 *  model isn't in the price list and the dearest price was used. */
double cost(const QString &model, const Tokens &t, bool *known = nullptr);

void add(const QString &model, const Tokens &t);
/** One more question asked (several replies can answer it). */
void addQuestion();
Month month(const QDate &day = QDate::currentDate());

/** Whether @a s asks something this keeps count of (Claude). */
bool isCounted(const AiSettings &s);
/** The month's limit is set and used up: nothing more is sent. */
bool isOver(const AiSettings &s);
/** What to say of the limit: used up, or nearly (empty: neither). */
QString warning(const AiSettings &s);
/** The settings page's line: the month so far and what it leaves out. */
QString summary(const AiSettings &s);
}

/** @} */

#endif
