/*
  Q Light Controller Plus - qlcconsole
  aiusage.cpp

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

#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QLocale>

#include "aiusage.h"

namespace
{
/** US dollars per million tokens. */
struct Price
{
    const char *model;              //!< the start of its id, longer ones first
    double input;
    double cacheWrite;              //!< the 5 minute cache, what AI Assist uses
    double cacheRead;
    double output;
};

// platform.claude.com/docs/en/about-claude/pricing (2026-12-30)
const Price kPrices[] = {
    { "claude-fable-5-2", 8, 10, 0.20, 40 },
    { "claude-mythos-5-2", 8, 10, 0.20, 40 },
    { "claude-fable-5-1", 10, 12.50, 0.25, 50 },
    { "claude-mythos-5-1", 10, 12.50, 0.25, 50 },
    { "claude-fable-5", 10, 12.50, 1, 50 },
    { "claude-mythos-5", 10, 12.50, 1, 50 },
    { "claude-opus-5-6", 4, 5, 0.20, 20 },
    { "claude-opus-5-5", 4, 5, 0.20, 20 },
    { "claude-opus-5", 5, 6.25, 0.50, 25 },
    { "claude-opus-4-8", 5, 6.25, 0.50, 25 },
    { "claude-opus-4-7", 5, 6.25, 0.50, 25 },
    { "claude-opus-4-6", 5, 6.25, 0.50, 25 },
    { "claude-opus-4-5", 5, 6.25, 0.50, 25 },
    { "claude-opus-4", 15, 18.75, 1.50, 75 },
    { "claude-sonnet-5-6", 2, 2.50, 0.10, 10 },
    { "claude-sonnet-5-5", 2, 2.50, 0.10, 10 },
    { "claude-sonnet-5", 2, 2.50, 0.20, 10 },
    { "claude-sonnet-4", 3, 3.75, 0.30, 15 },
    { "claude-haiku-4-5", 1, 1.25, 0.10, 5 },
};
const Price kHaiku55 { "claude-haiku-5-5", 0.10, 0.125, 0.01, 0.50 };
const Price kHaiku55Long { "claude-haiku-5-5", 0.50, 0.625, 0.05, 2.50 };
const Price kDearest { "", 15, 18.75, 1.50, 75 };

/** Is @a id @a model, with or without a date: "claude-opus-5" isn't
 *  "claude-opus-5-9", which this build has no price for. */
bool isModel(const QString &id, const char *model)
{
    const QString name = QLatin1String(model);
    if (!id.startsWith(name))
        return false;
    const QString rest = id.mid(name.size());
    return rest.isEmpty() || (rest.size() == 9 && rest.startsWith(QLatin1Char('-')));
}

QString key(const QDate &day, const char *what)
{
    return QStringLiteral("ai/usage/%1/%2").arg(day.toString(QStringLiteral("yyyy-MM")), QLatin1String(what));
}

QString dollars(double usd)
{
    if (usd > 0 && usd < 0.01)
        return AiSettings::tr("less than $0.01");
    return QStringLiteral("$%1").arg(QLocale().toString(usd, 'f', 2));
}
}

AiUsage::Tokens AiUsage::fromReply(const QByteArray &reply)
{
    const QJsonObject u = QJsonDocument::fromJson(reply).object().value(QStringLiteral("usage")).toObject();
    const auto count = [&u](const char *name) { return qMax<qint64>(0, u.value(QLatin1String(name)).toInteger()); };
    Tokens t;
    t.input = count("input_tokens");
    t.cacheWrite = count("cache_creation_input_tokens");
    t.cacheRead = count("cache_read_input_tokens");
    t.output = count("output_tokens");
    return t;
}

double AiUsage::cost(const QString &model, const Tokens &t, bool *known)
{
    Price price = kDearest;
    bool found = false;
    for (const Price &p : kPrices)
        if (!found && isModel(model, p.model))
        {
            price = p;
            found = true;
        }
    if (!found && isModel(model, kHaiku55.model))
    {
        // By the length of the question, each on its own.
        price = t.input + t.cacheWrite + t.cacheRead > 100000 ? kHaiku55Long : kHaiku55;
        found = true;
    }
    if (known != nullptr)
        *known = found;
    return (t.input * price.input + t.cacheWrite * price.cacheWrite + t.cacheRead * price.cacheRead
            + t.output * price.output) / 1e6;
}

void AiUsage::add(const QString &model, const Tokens &t)
{
    if (t.isEmpty())
        return;
    const QDate today = QDate::currentDate();
    bool known = true;
    const double usd = cost(model, t, &known);
    QSettings s;
    s.setValue(key(today, "usd"), s.value(key(today, "usd")).toDouble() + usd);
    if (!known)
        s.setValue(key(today, "guessed"), model);
}

void AiUsage::addQuestion()
{
    const QString k = key(QDate::currentDate(), "questions");
    QSettings s;
    s.setValue(k, s.value(k).toInt() + 1);
}

AiUsage::Month AiUsage::month(const QDate &day)
{
    const QSettings s;
    Month m;
    m.usd = s.value(key(day, "usd")).toDouble();
    m.questions = s.value(key(day, "questions")).toInt();
    m.guessedModel = s.value(key(day, "guessed")).toString();
    return m;
}

bool AiUsage::isCounted(const AiSettings &s)
{
    return s.provider == QLatin1String("anthropic");
}

bool AiUsage::isOver(const AiSettings &s)
{
    return isCounted(s) && s.monthlyLimit > 0 && month().usd >= s.monthlyLimit;
}

QString AiUsage::warning(const AiSettings &s)
{
    if (!isCounted(s) || s.monthlyLimit <= 0)
        return QString();
    const double usd = month().usd;
    if (usd >= s.monthlyLimit)
        return AiSettings::tr("This month's AI Assist limit of $%1 is used up: raise it in Settings ▸ AI Assist")
            .arg(s.monthlyLimit);
    if (usd >= s.monthlyLimit * 0.8)
        return AiSettings::tr("AI Assist has used about %1 of this month's $%2 limit")
            .arg(dollars(usd)).arg(s.monthlyLimit);
    return QString();
}

QString AiUsage::summary(const AiSettings &s)
{
    const Month m = month();
    QString text = QStringLiteral("<b>%1</b> ").arg(
        m.questions == 0 && m.usd <= 0
            ? AiSettings::tr("Nothing asked this month.")
        : m.questions == 1
            ? AiSettings::tr("This month: about %1, for 1 question.").arg(dollars(m.usd).toHtmlEscaped())
            : AiSettings::tr("This month: about %1, for %2 questions.").arg(dollars(m.usd).toHtmlEscaped()).arg(m.questions));
    if (isOver(s))
        text += AiSettings::tr("The limit is used up: nothing more is sent until you raise it, or next month.")
                + QLatin1Char(' ');
    text += AiSettings::tr("It counts what this computer asks, at the prices of December 2026. The total for your key "
                           "is in the <a href=\"https://platform.claude.com/\">Claude Console</a>.");
    if (!m.guessedModel.isEmpty())
        text += QLatin1Char(' ') + AiSettings::tr("The price of %1 isn't known here, so it is counted at the dearest "
                                                  "of the ones that are.").arg(m.guessedModel.toHtmlEscaped());
    return text;
}
