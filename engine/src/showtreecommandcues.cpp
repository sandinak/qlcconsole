/*
  Q Light Controller Plus
  showtreecommandcues.cpp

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

/* The Show Tree command line on several cues at once: `cue 1.0.5 thru 1.0.8
   …`, or the same words with those cues selected in the tree, and `update`,
   which changes a value in the cue that set it. */

#include <QRegularExpression>
#include <QCoreApplication>

#include "showtreecontroller.h"
#include "showtreecommand.h"

using namespace ShowTree;

static QString tr(const char *text)
{
    return QCoreApplication::translate("ShowTreeCommand", text);
}

QString ShowTreeCommand::cueRunText(const QList<quint32> &cues) const
{
    // Neighbours of one list run together: "1.0.5 thru 1.0.8, 1.1.0".
    QStringList parts;
    for (int i = 0; i < cues.count();)
    {
        const CueList *list = m_st->listOfCue(cues.at(i));
        if (list == nullptr)
        {
            ++i;
            continue;
        }
        const int at = list->indexOf(cues.at(i));
        int n = 1;
        while (!list->looks && i + n < cues.count() && list->indexOf(cues.at(i + n)) == at + n)
            ++n;
        auto number = [&](int k) {
            return list->looks ? m_st->hitCode(list->cues.at(k).id) : m_st->cueNumber(*list, k);
        };
        parts << (n > 2 ? QStringLiteral("%1 thru %2").arg(number(at), number(at + n - 1))
                        : number(at));
        i += n > 2 ? n : 1;
    }
    return parts.join(QStringLiteral(", "));
}

/** The words that take the cues named before them, or those selected. */
static const QStringList &severalCuesWords()
{
    static const QStringList words {
        "track", "block", "cueonly", "cue-only", "default", "skip", "unskip", "hold", "follow", "subgo", "fade",
        "curve", "delete", "copy", "dup", "nomib", "allowmib", "textcolour", "textcolor", "needswork", "inline",
        "look", "layer"
    };
    return words;
}

/** A cue's number, or a hit's. */
static QString oneCue()
{
    return QStringLiteral("(?:\\d+(?:\\.\\d+)*(?:\\.h\\d+)?|h\\d+)");
}

/** `cue <cue> thru <cue> [, <cue>…]` and what follows. */
static const QRegularExpression &cueRun()
{
    static const QRegularExpression re(
        QStringLiteral("^cues?\\s+(%1(?:(?:\\s+thru\\s+|\\s*,\\s*)%1)+)(?:\\s+(.*))?$").arg(oneCue()),
        QRegularExpression::CaseInsensitiveOption);
    return re;
}

bool ShowTreeCommand::candidatesOfCues(const QString &head, const Context &context, QStringList *out,
                                       bool *reads) const
{
    const QString line = head.trimmed();
    const QString first = line.section(QLatin1Char(' '), 0, 0).toLower();
    if (first == QLatin1String("update"))
    {
        // Then as a line of a group's looks.
        const QString rest = line.section(QLatin1Char(' '), 1);
        if (rest.isEmpty())
            *out = targetNames() + attributeWords();
        *reads = rest.isEmpty() || candidates(attributeKey(rest.section(QLatin1Char(' '), 0, 0)).isEmpty()
                                                      || startsWithTarget(rest)
                                                  ? rest : QStringLiteral("cue look ") + rest, context, out);
        return true;
    }
    // cue 1.0.5 thru, cue 1.0.5 thru 1.0.8, … : another cue.
    static const QRegularExpression open(
        QStringLiteral("^cues?\\s+%1(?:(?:\\s+thru\\s+|\\s*,\\s*)%1)*(?:\\s+thru|\\s*,)$").arg(oneCue()),
        QRegularExpression::CaseInsensitiveOption);
    if (open.match(line).hasMatch())
    {
        *out = cueNumbers(context);
        *reads = true;
        return true;
    }
    const QRegularExpressionMatch m = cueRun().match(line);
    if (!m.hasMatch())
        return false;
    const QString rest = m.captured(2).trimmed();
    const QString word = rest.section(QLatin1Char(' '), 0, 0).toLower();
    if (rest.isEmpty())
    {
        *out = QStringList(QStringLiteral("thru")) + severalCuesWords() + attributeWords() + targetNames();
        *reads = true;
    }
    else if (word == QLatin1String("look"))
        *reads = candidates(QStringLiteral("cue ") + rest, context, out);
    else if (!attributeKey(word).isEmpty() && !startsWithTarget(rest))
        *reads = candidates(QStringLiteral("cue look ") + rest, context, out);
    else
        *reads = candidates(rest, context, out);
    return true;
}

bool ShowTreeCommand::runOnCues(const QString &line, const Context &context, Result *res)
{
    // cue 1.0.5 thru 1.0.8 …, cue 1.0.5, 1.0.7 …: two cues or more, so never
    // the one cue `cue 1.0.5 name` selects, makes or names.
    const QRegularExpressionMatch m = cueRun().match(line);
    if (!m.hasMatch())
        return false;
    res->context = context;
    const CueList *list = m_st->cueList(context.list);
    if (list == nullptr)
    {
        res->message = tr("Select or make a cue list first: list \"name\".");
        return true;
    }
    QList<quint32> cues;
    const QString why = cueRange(QStringLiteral("cue"), m.captured(1), list, context, &cues);
    if (!why.isEmpty())
    {
        res->message = why;
        return true;
    }
    Context on = context;
    on.cues = cues;
    on.cue = cues.first();
    on.list = m_st->listOfCue(on.cue)->id;
    on.layer = invalidId();
    on.layers.clear();
    QString rest = m.captured(2).trimmed();
    if (rest.isEmpty())
    {
        // On its own: those cues, selected.
        res->ok = true;
        res->context = on;
        res->message = QStringLiteral("✓ %1").arg(tr("%1 cues selected: %2").arg(cues.count()).arg(cueRunText(cues)));
        return true;
    }
    const QString first = rest.section(QLatin1Char(' '), 0, 0).toLower();
    if (first == QLatin1String("look"))
        rest.prepend(QStringLiteral("cue "));       // cue 1 thru 3 look colour Blue
    else if (!attributeKey(first).isEmpty() && !startsWithTarget(rest))
        rest.prepend(QStringLiteral("cue look "));  // cue 1 thru 3 colour Blue
    else if (word(first) != nullptr && !severalCuesWords().contains(first) && !startsWithTarget(rest))
    {
        res->message = tr("%1: one cue at a time, not %2. Select it, then type %1.").arg(first).arg(cues.count());
        return true;
    }
    *res = runParsed(rest, on);
    // Named, they were not selected: what was stays selected, as after
    // `block 1.0.5 thru 1.0.8`.
    if (!res->ok)
        res->context = context;
    else if (first != QLatin1String("dup") && m_st->cue(context.cue) != nullptr)
    {
        res->context = context;
        res->layer = invalidId();
        res->keepSelection = true;
    }
    return true;
}

QString ShowTreeCommand::onEachCue(const QList<quint32> &cues, Context *ctx, const std::function<QString()> &one,
                                   QString *said)
{
    const quint32 keepCue = ctx->cue, keepList = ctx->list;
    QList<quint32> set, tracked;
    auto resolvedAt = [this](quint32 cueId, int offset) -> ResolvedCue {
        const CueList *l = m_st->listOfCue(cueId);
        const int at = l == nullptr ? -1 : l->indexOf(cueId) + offset;
        const QList<ResolvedCue> all = l == nullptr ? QList<ResolvedCue>() : m_st->resolved(*l);
        return at >= 0 && at < all.count() ? all.at(at) : ResolvedCue();
    };
    auto valuesIn = [](const Cue &cue) {
        int n = int(cue.looks.count() + cue.layers.count());
        for (const Layer &l : cue.layers)
            n += int(l.looks.count());
        return n;
    };
    const Stage after = stageOf(resolvedAt(cues.last(), 1));
    QString error;
    for (quint32 id : cues)
    {
        const CueList *l = m_st->listOfCue(id);
        if (l == nullptr)
            continue;
        const Cue was = *m_st->cue(id);
        const Stage before = stageOf(resolvedAt(id, 0));
        ctx->cue = id;
        ctx->list = l->id;
        error = one();
        if (!error.isEmpty())
        {
            const CueList *in = m_st->listOfCue(id);
            if (id != cues.first() && in != nullptr)
                error = tr("Cue %1: %2 Nothing changed.").arg(m_st->cueLabel(*in, in->indexOf(id)), error);
            break;
        }
        // The cue before it tracks that in already: not set again here, so a
        // later change there still reaches this cue.
        if (valuesIn(*m_st->cue(id)) > valuesIn(was) && stageOf(resolvedAt(id, 0)) == before)
        {
            m_st->setCue(was);
            tracked << id;
        }
        else
            set << id;
    }
    ctx->cue = keepCue;
    ctx->list = keepList;
    if (!error.isEmpty())
        return error;
    QStringList parts { tr("in %1 cues, %2").arg(cues.count()).arg(cueRunText(cues)) };
    if (!tracked.isEmpty() && !set.isEmpty())
        parts << tr("set in %1, the others track it").arg(cueRunText(set));
    if (stageOf(resolvedAt(cues.last(), 1)) != after)
    {
        const CueList *l = m_st->listOfCue(cues.last());
        parts << tr("it tracks on into %1").arg(m_st->cueNumber(*l, l->indexOf(cues.last()) + 1));
    }
    *said = parts.join(QStringLiteral("; "));
    return QString();
}

QString ShowTreeCommand::updateValue(const Context &ctx, const QList<Target> &targets, const Look &look,
                                     QStringList *where)
{
    for (const Target &t : targets)
    {
        quint32 source = invalidId();
        if (m_st->valueSource(ctx.cue, t, look.key, &source))
            m_st->updateSource(ctx.cue, t, look);
        else
        {
            // This cue's own value: changed here. None at all: nothing to update.
            const Cue *c = m_st->cue(ctx.cue);
            bool own = false;
            for (const Layer &l : c->layers)
                own = own || (l.target == t && l.look(look.key) != nullptr);
            if (!own)
                return tr("Nothing sets the %1 of %2 up to this cue: type the line without update to set it here.")
                    .arg(ShowTree::keyLabel(look.key).toLower(), m_st->targetLabel(t));
            source = ctx.cue;
            m_st->setTargetLook(ctx.cue, t, look);
        }
        const CueList *l = m_st->listOfCue(source);
        const QString label = m_st->cueLabel(*l, l->indexOf(source));
        if (!where->contains(label))
            *where << label;
    }
    return QString();
}
