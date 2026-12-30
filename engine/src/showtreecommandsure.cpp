/*
  Q Light Controller Plus
  showtreecommandsure.cpp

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

/* What the Show Tree command line asks before it does it: in Operate, a
   delete and what GO plays (the tree's own keys and menus ask the same); a
   new song, list or production whose name is nearly one there is. And `cue
   1.0.5 fade 3`: a command for one cue, never a new name for it. */

#include <QRegularExpression>
#include <QCoreApplication>

#include "showtreecontroller.h"
#include "showtreecommand.h"
#include "doc.h"

using namespace ShowTree;

static QString tr(const char *text)
{
    return QCoreApplication::translate("ShowTreeCommand", text);
}

/****************************************************************************
 * Asking first
 ****************************************************************************/

bool ShowTreeCommand::askFirst(const QString &question, bool anyway, Result *res) const
{
    if (question.isEmpty() || m_sure)
        return false;
    if (anyway || question == m_answered)
    {
        // Answered: nothing else asks about this line, nor the next.
        m_st->allowOperateEdits();
        return false;
    }
    res->ok = false;
    res->question = question;
    res->message = question;
    res->keepSelection = true;
    return true;
}

QString ShowTreeCommand::listeningQuestion(int cues) const
{
    return !m_showControlListens || !m_showControlListens()
               ? QString()
               : tr("Show control (OSC / MSC) is listening, and fires cues by number: whatever sends the old numbers will fire "
                    "other cues. Change %1 numbers?").arg(cues);
}

QString ShowTreeCommand::notAfter(const QString &what, const QString &more) const
{
    return isCueCode(more) ? tr("“%1” ends there. In another cue: cue %2 %1.").arg(what, more)
                           : tr("“%1” ends there: don't know “%2”.").arg(what, more);
}

QString ShowTreeCommand::oneAtATimeText(const QString &word, int count)
{
    return tr("%1: one cue at a time, not %2. Name it, or select just one.").arg(word).arg(count);
}

QString ShowTreeCommand::editQuestion()
{
    return ShowTreeController::operateEditQuestion() + QLatin1Char(' ') + ShowTreeController::operateEditDetails();
}

QString ShowTreeCommand::operateQuestion(const QString &what) const
{
    // In Rehearsal editing is open, as in Design.
    return m_doc->isLocked() ? tr("In Operate: %1?").arg(what) : QString();
}

QString ShowTreeCommand::deleteQuestion(const QList<quint32> &cues, const QList<QPair<quint32, quint32>> &layers) const
{
    QStringList what;
    if (layers.count() == 1)
        what << tr("the layer %1 of %2").arg(dirName(dirOfRows(QList<quint32>(), layers)), cueWords(layers.first().first));
    else if (!layers.isEmpty())
        what << tr("%1 layers").arg(layers.count());
    bool hits = !cues.isEmpty();
    for (quint32 id : cues)
        hits = hits && m_st->isLook(id);
    if (cues.count() == 1)
        what << (hits ? tr("the hit %1") : tr("cue %1")).arg(cueWords(cues.first()));
    else if (!cues.isEmpty())
        what << (hits ? tr("%1 hits, %2") : tr("%1 cues, %2")).arg(cues.count()).arg(cueRunText(cues));
    return what.isEmpty() ? QString() : operateQuestion(tr("delete %1").arg(what.join(tr(" and "))));
}

QString ShowTreeCommand::mainListQuestion(quint32 listId) const
{
    quint32 production = invalidId();
    const CueList *list = m_st->cueList(listId, &production);
    // Another production's: GO goes on playing the current one's.
    if (list == nullptr || m_st->mainList(production) == listId
        || (m_st->currentProduction() != production && m_st->productions().count() > 1))
        return QString();
    return operateQuestion(tr("make %1 the main cue list, which GO plays").arg(list->name));
}

QString ShowTreeCommand::currentProductionQuestion(quint32 productionId) const
{
    if (productionId == m_st->currentProduction())
        return QString();
    const Production *p = m_st->production(productionId);
    return operateQuestion(p == nullptr ? tr("have no current production, so GO plays the show's main cue list")
                                        : tr("make %1 the current production, which GO plays").arg(p->name));
}

QString ShowTreeCommand::nearQuestion(const QString &kind, const QString &name, const QStringList &names)
{
    // Song 1 and Song 2, Part A and Part B, Act I and Act II are two names;
    // Set1 and Set 1, Thriler and Thriller are one, slipped.
    static const QRegularExpression digits(QStringLiteral("\\D+")), counter(QStringLiteral("^([a-z]|[ivx]+|\\d+)$"));
    const QString typed = name.simplified().toLower();
    if (typed.length() < 3)
        return QString();
    const QStringList words = typed.split(QLatin1Char(' '));
    QString best;
    int least = 99;
    for (const QString &n : names)
    {
        const QString there = n.simplified().toLower();
        if (there.isEmpty() || typed.split(digits, Qt::SkipEmptyParts) != there.split(digits, Qt::SkipEmptyParts))
            continue;
        const QStringList others = there.split(QLatin1Char(' '));
        bool counts = false;
        for (int i = 0; words.count() == others.count() && i < words.count(); ++i)
            counts = counts || (words.at(i) != others.at(i) && counter.match(words.at(i)).hasMatch()
                                && counter.match(others.at(i)).hasMatch());
        const int d = typoDistance(typed, there);
        if (!counts && d < least && d <= (typed.length() >= 8 ? 2 : 1))
        {
            least = d;
            best = n;
        }
    }
    return best.isEmpty() ? QString()
                          : tr("There is a %1 %2. Make a new one called %3?").arg(kind, best, name.simplified());
}

/****************************************************************************
 * What a shell or another desk calls it
 ****************************************************************************/

bool ShowTreeCommand::otherWord(const QString &line, const Context &context, Result *res) const
{
    QString text = line.simplified(), before;
    // cue 1.0.5 time 3, cue 1.0.5 label Verse
    static const QRegularExpression ofCue(QStringLiteral("^(cue\\s+\\S+\\s+)((?:time|label)\\s.*)$"),
                                          QRegularExpression::CaseInsensitiveOption);
    if (const QRegularExpressionMatch m = ofCue.match(text); m.hasMatch() && isCueCode(m.captured(1).section(QLatin1Char(' '), 1, 1)))
    {
        // A number no cue has: a new cue called "Time after time".
        QList<quint32> there;
        const CueList *list = m_st->cueList(context.list);
        if (list == nullptr
            || !cueRange(QStringLiteral("cue"), m.captured(1).section(QLatin1Char(' '), 1, 1), list, context, &there).isEmpty())
            return false;
        before = m.captured(1);
        text = m.captured(2);
    }
    const QString w = text.section(QLatin1Char(' '), 0, 0).toLower();
    QString rest = text.section(QLatin1Char(' '), 1);
    auto say = [&](const QString &message) {
        res->context = context;
        res->keepSelection = true;
        res->needsQuotes = true;            // the answer is whole: no spell-check, no AI
        res->message = message;
        return true;
    };
    auto offer = [&](const QString &ours, const QString &more) {
        res->context = context;
        res->keepSelection = true;
        res->offer = (before + ours + QLatin1Char(' ') + more).trimmed();
        res->message = tr("Here %1 is %2.").arg(w, ours);
        return true;
    };
    static const QStringList known { "time", "label", "rm", "del", "erase", "cp", "mv", "dir", "goto", "jump", "go", "back",
                                     "stop", "stopall", "blackout" };
    if (!known.contains(w) || startsWithTarget(text))
        return false;
    // More than three words of it: "stop the haze after the bow" is AI Assist's.
    const QStringList args = lineWords(rest);
    const bool number = args.count() == 1 && isCueCode(args.first());
    if (w == QLatin1String("go") || w == QLatin1String("back") || w == QLatin1String("stop") || w == QLatin1String("stopall")
        || w == QLatin1String("blackout"))
    {
        if (w == QLatin1String("go") && number)
            return offer(QStringLiteral("cue"), rest);
        if (!args.isEmpty() && rest.compare(QLatin1String("all"), Qt::CaseInsensitive) != 0)
            return false;
        return say(tr("What plays is run with its button or key, never typed: GO, Back and Stop are on the Run tab and in "
                      "the footer."));
    }
    if (w == QLatin1String("time"))
        return !rest.isEmpty() && (rest.at(0).isDigit() || QStringList({ "in", "out" }).contains(args.first().toLower()))
                   ? offer(QStringLiteral("fade"), rest) : false;
    if (w == QLatin1String("label"))
    {
        if (before.isEmpty() && args.count() > 2 && args.first().compare(QLatin1String("cue"), Qt::CaseInsensitive) == 0
            && isCueCode(args.at(1)))
        {
            before = QStringLiteral("cue %1 ").arg(args.at(1));
            rest = rest.section(QLatin1Char(' '), 2);
        }
        return rest.isEmpty() ? say(tr("Here label is rename: rename \"New name\"."))
                              : offer(QStringLiteral("rename"), rest);
    }
    if (w == QLatin1String("rm") || w == QLatin1String("del") || w == QLatin1String("erase"))
    {
        static const QRegularExpression flags(QStringLiteral("^(-[a-z]+\\s*)+"));
        return offer(QStringLiteral("delete"), rest.remove(flags));
    }
    if (w == QLatin1String("cp"))
        return offer(QStringLiteral("copy"), args.count() == 2 && !rest.contains(QLatin1Char('"'))
                                                 ? QStringLiteral("%1 to %2").arg(args.first(), args.last()) : rest);
    if (w == QLatin1String("mv"))
        return args.count() == 2 && isCueCode(args.first()) && isCueCode(args.last())
                   ? offer(QStringLiteral("move"), QStringLiteral("%1 after %2").arg(args.first(), args.last()))
                   : say(tr("Here mv is move for another place (move 1.0.2 after 1.0.5), or rename for another name."));
    if (w == QLatin1String("dir"))
        return offer(QStringLiteral("ls"), rest);
    // goto, jump
    return rest.isEmpty() ? say(tr("Here %1 is cd: cd 1.0.2, cd Thriller.").arg(w))
                          : offer(number ? QStringLiteral("cue") : QStringLiteral("cd"), rest);
}

/****************************************************************************
 * One cue, and a command for it
 ****************************************************************************/

QList<quint32> ShowTreeCommand::cuesCalled(const QString &text, const Context &context, QString *rest) const
{
    const Dir here = dirOf(context);
    QList<quint32> all, ours;
    int longest = 0;
    const bool quoted = text.startsWith(QLatin1Char('"'));
    const int close = quoted ? int(text.indexOf(QLatin1Char('"'), 1)) : -1;
    for (const Numbered &n : numberedCues(context))
    {
        const Cue &c = n.list->cues.at(n.index);
        const int length = int(c.name.length());
        const bool starts = quoted ? close > 0 && c.name.compare(text.mid(1, close - 1), Qt::CaseInsensitive) == 0
                                   : text.startsWith(c.name, Qt::CaseInsensitive)
                                         && (text.length() == length || text.at(length) == QLatin1Char(' '));
        if (length == 0 || !starts || length < longest)
            continue;
        if (length > longest)
        {
            all.clear();
            ours.clear();
        }
        longest = length;
        all << c.id;
        if (!here.song.isEmpty() && dirOfCue(c.id).place() == here.place())
            ours << c.id;
    }
    *rest = text.mid(quoted ? close + 1 : longest).trimmed();
    return ours.isEmpty() ? all : ours;
}

bool ShowTreeCommand::runOnCue(const QString &line, const Context &context, Result *res)
{
    static const QRegularExpression form(QStringLiteral("^cue\\s+(\\S+)(?:\\s+(.*))?$"),
                                         QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch m = form.match(line);
    const CueList *list = m_st->cueList(context.list);
    const QString first = m.captured(1);
    if (!m.hasMatch() || list == nullptr || ShowTreeController::isHitCode(first)
        || QStringList({ "+", "new", "look" }).contains(first.toLower()))
        return false;

    if (!isCueCode(first))
    {
        // cue Verse, cue Verse fade 3: as with its number.
        QString rest;
        const QList<quint32> called = cuesCalled(line.section(QLatin1Char(' '), 1, -1, QString::SectionSkipEmpty).trimmed(),
                                                 context, &rest);
        QStringList numbers;
        for (quint32 id : called)
            numbers << numbersOf(*m_st->listOfCue(id), { id });
        if (called.isEmpty() || numbers.contains(QString()))
            return false;
        res->context = context;
        if (called.count() > 1)
        {
            const int most = 4;
            res->message = tr("%1 cues are called %2: use the number, cue %3%4")
                               .arg(called.count()).arg(m_st->cue(called.first())->name,
                                                        numbers.mid(0, most).join(tr(" or ")),
                                                        numbers.count() > most ? QStringLiteral("…") : QStringLiteral("."));
            return true;
        }
        *res = runParsed(QStringLiteral("cue %1 %2").arg(numbers.first(), rest).trimmed(), context);
        if (res->ok && rest.isEmpty())
            res->message = QStringLiteral("✓ cue %1").arg(cueWords(called.first()));
        return true;
    }

    const QString rest = m.captured(2).trimmed();
    QList<quint32> cues;
    if (rest.isEmpty() || rest.startsWith(QLatin1Char('"')) || !cueRange(QStringLiteral("cue"), first, list, context, &cues).isEmpty()
        || cues.count() != 1)
        return false;
    const quint32 id = cues.first();
    const QString number = numbersOf(*m_st->listOfCue(id), cues), name = m_st->cue(id)->name;
    const QString w = rest.section(QLatin1Char(' '), 0, 0).toLower();
    // The words that act on the selected cue. (Its modes go on being read
    // after the number; `rename` is its name's.)
    static const QStringList acts {
        "fade", "curve", "hold", "follow", "subgo", "link", "loop", "skip", "unskip", "include", "delete", "copy", "dup",
        "move", "swap", "replace", "note", "needswork", "textcolour", "textcolor", "nomib", "allowmib", "release", "untrack",
        "update", "layer", "look", "add", "remove", "function", "fn", "sub", "record", "renumber", "timecode", "called",
        "target", "timeline", "use", "reusable", "replay", "wb", "workbench", "paste"
    };
    static const QStringList modes { "track", "block", "cueonly", "cue-only", "default", "base" };
    if (w == QLatin1String("rename") || modes.contains(w))
        return false;
    // cue 1.0.9 after 1.0.4 is no name: runParsed() says how to put it there.
    if ((w == QLatin1String("after") || w == QLatin1String("before")) && readsAsCues(rest.section(QLatin1Char(' '), 1)))
        return false;
    static const QStringList joins { "to", "before", "after", "with", "from", "off", "none", "anyway" };
    const bool sure = readsAsCommand(rest) || w == QLatin1String("note") || isLevelStep(w)
                      || (acts.contains(w) && (joins.contains(rest.section(QLatin1Char(' '), 1, 1).toLower())
                                               || isCueCode(rest.section(QLatin1Char(' '), -1))));
    const bool acting = acts.contains(w) || isLevelStep(w) || !attributeKey(w).isEmpty() || startsWithTarget(rest) || isPageSetting(w);
    QString bare = rest;            // "Verse block": its name, then a mode
    while (modes.contains(bare.section(QLatin1Char(' '), -1).toLower()))
        bare = bare.section(QLatin1Char(' '), 0, -2).trimmed();
    if (bare.compare(name, Qt::CaseInsensitive) == 0)
        return bare != name ? (*res = runParsed(QStringLiteral("cue %1 %2").arg(number, rest.mid(bare.length())).trimmed(), context), true)
                            : false;
    // A cue with no name takes one, unless the words are clearly a command.
    if (acting && (sure || !name.isEmpty()))
    {
        Context on = context;
        on.lights.clear();      // the line names a cue: it is about that
        on.cue = id;
        on.cues.clear();
        on.list = m_st->listOfCue(id)->id;
        on.section.clear();
        on.layer = invalidId();
        on.layers.clear();
        QString command = rest;
        if (w == QLatin1String("look"))
            command.prepend(QStringLiteral("cue "));
        else if ((!attributeKey(w).isEmpty() || isLevelStep(w)) && !startsWithTarget(rest))
            command.prepend(QStringLiteral("cue look "));
        *res = runParsed(command, on);
        if (!res->ok)
        {
            res->context = context;
            // "Main theme", "Fade to black": no command, so a name after all.
            const bool words = !readsAsCommand(rest) && w != QLatin1String("note") && !isCueCode(rest.section(QLatin1Char(' '), -1));
            if (words && res->question.isEmpty() && res->offer.isEmpty())
                res->message += QLatin1Char(' ') + tr("To rename it: cue %1 rename \"%2\".").arg(number, rest);
            return true;
        }
        if (res->message == QStringLiteral("✓ %1").arg(command))
            res->message = QStringLiteral("✓ %1").arg(line);
        // As with `cue 1.0.5` alone, that cue is the one selected.
        if (res->keepSelection && !res->openWorkbench && m_st->cue(id) != nullptr)
        {
            res->context = on;
            res->layer = invalidId();
            res->keepSelection = false;
        }
        return true;
    }
    if (name.isEmpty() || sure)
        return false;
    res->context = context;
    res->offer = QStringLiteral("cue %1 rename %2").arg(number, rest);
    res->message = tr("Cue %1 is called %2.").arg(number, name);
    return true;
}
