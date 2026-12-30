/*
  Q Light Controller
  qlci18n.cpp

  Copyright (C) Heikki Junnila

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

#include <QCoreApplication>
#include <QTranslator>
#include <QLocale>
#include <QString>
#include <QDebug>
#include <QDir>
#include <QHash>
#include <QRegularExpression>
#include <cstring>

#include "qlcconfig.h"
#include "qlcfile.h"
#include "qlci18n.h"

QString QLCi18n::s_defaultLocale = QString();
QString QLCi18n::s_translationFilePath = QString();

void QLCi18n::init()
{
    // Set the default translation file path before parsing args
    QLCi18n::setTranslationFilePath(QLCFile::systemDirectory(TRANSLATIONDIR).absolutePath());
}

void QLCi18n::setDefaultLocale(const QString& locale)
{
    s_defaultLocale = locale;
}

QString QLCi18n::defaultLocale()
{
    return s_defaultLocale;
}

void QLCi18n::setTranslationFilePath(const QString& path)
{
    s_translationFilePath = path;
}

QString QLCi18n::translationFilePath()
{
    return s_translationFilePath;
}

bool QLCi18n::loadTranslation(const QString& component)
{
    QString lc;

    if (defaultLocale().isEmpty() == true)
        lc = QLocale::system().name();
    else
        lc = defaultLocale();

    QString file(QString("%1_%2").arg(component).arg(lc));
    QTranslator* translator = new QTranslator(QCoreApplication::instance());
    if (translator->load(file, translationFilePath()) == true)
    {
        QCoreApplication::installTranslator(translator);
        return true;
    }
    else
    {
        return false;
    }
}

/*****************************************************************************
 * English plurals
 *****************************************************************************/

namespace
{
class EnglishPlurals final : public QTranslator
{
public:
    explicit EnglishPlurals(QObject *parent) : QTranslator(parent) { }

    bool isEmpty() const override { return false; }

    QString translate(const char *context, const char *sourceText, const char *disambiguation,
                      int n) const override
    {
        Q_UNUSED(context)
        Q_UNUSED(disambiguation)
        // Not counted, or nothing to pick: Qt goes on to the text itself.
        if (n < 0 || sourceText == nullptr || strstr(sourceText, "s)") == nullptr)
            return QString();
        const QString text = QString::fromUtf8(sourceText);
        const QString said = QLCi18n::plural(text, n);
        return said == text ? QString() : said;
    }
};

/* One of them: "1 fixture have" → "1 fixture has". Anywhere in the clause for
   the verbs that are only verbs... */
const QHash<QString, QString> &sureVerbs()
{
    static const QHash<QString, QString> verbs = {
        { "are", "is" }, { "were", "was" }, { "have", "has" }, { "don't", "doesn't" },
        { "aren't", "isn't" }, { "weren't", "wasn't" }, { "haven't", "hasn't" } };
    return verbs;
}

/* ...right after the thing counted for the ones that could be something else. */
const QHash<QString, QString> &nextVerbs()
{
    static const QHash<QString, QString> verbs = {
        { "keep", "keeps" }, { "play", "plays" }, { "use", "uses" }, { "need", "needs" },
        { "follow", "follows" }, { "link", "links" }, { "refer", "refers" }, { "stay", "stays" },
        { "belong", "belongs" }, { "track", "tracks" }, { "point", "points" }, { "aim", "aims" },
        { "cover", "covers" }, { "listen", "listens" }, { "send", "sends" }, { "go", "goes" },
        { "differ", "differs" }, { "do", "does" }, { "work", "works" }, { "run", "runs" } };
    return verbs;
}
} // namespace

void QLCi18n::installPlurals()
{
    QCoreApplication::installTranslator(new EnglishPlurals(QCoreApplication::instance()));
}

QString QLCi18n::plural(const QString &text, int n)
{
    static const QRegularExpression mark(QStringLiteral("\\((s|es)\\)"));
    static const QRegularExpression number(QStringLiteral("%(n|L?[0-9]{1,2})"));
    static const QRegularExpression word(QStringLiteral("[A-Za-z']+"));

    QString out;
    int at = 0;             // what of text is in out
    for (QRegularExpressionMatch m = mark.match(text); m.hasMatch(); m = mark.match(text, m.capturedEnd()))
    {
        // Which number it counts: the last one before it in this sentence.
        const QString before = text.left(m.capturedStart());
        QString counts;
        for (QRegularExpressionMatchIterator it = number.globalMatch(before); it.hasNext();)
        {
            const QRegularExpressionMatch num = it.next();
            // "%1: 8 fixtures": the name before a break is not a count.
            const QString between = before.mid(num.capturedEnd());
            if (between.contains(QLatin1Char('.')) || between.contains(QLatin1Char(':'))
                || between.contains(QLatin1Char(',')))
                continue;
            counts = num.captured(1);
        }
        if (!counts.isEmpty() && counts != QLatin1String("n"))
            continue;

        out += text.mid(at, m.capturedStart() - at);
        at = int(m.capturedEnd());
        if (n != 1)
        {
            out += m.captured(1);
            continue;
        }

        // One: the verb after it, in the same clause.
        int end = int(text.indexOf(QRegularExpression(QStringLiteral("[,.;:()]")), at));
        const int nextMark = int(text.indexOf(mark, at));
        if (end < 0)
            end = int(text.size());
        if (nextMark >= 0)
            end = qMin(end, nextMark);
        QString clause = text.mid(at, end - at);
        bool first = true, done = false;
        for (QRegularExpressionMatch w = word.match(clause); w.hasMatch() && !done;
             w = word.match(clause, w.capturedEnd()))
        {
            const QString is = w.captured();
            QString one = sureVerbs().value(is);
            if (one.isEmpty() && first)
                one = nextVerbs().value(is);
            if (!one.isEmpty())
            {
                clause.replace(w.capturedStart(), w.capturedLength(), one);
                clause.replace(QRegularExpression(QStringLiteral("\\btheir\\b")), QStringLiteral("its"));
                done = true;
            }
            // "1 chaser that works", "1 cue now counts".
            first = first && (is == QLatin1String("that") || is == QLatin1String("now"));
        }
        out += clause;
        at = end;
    }
    return out + text.mid(at);
}
