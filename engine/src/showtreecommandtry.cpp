/*
  Q Light Controller Plus
  showtreecommandtry.cpp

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

/* `try`: a line's change to the selected cue, shown and not recorded, and
   `keep`, which records it. The line is the grammar's own, run on the tree
   and put back (ShowTreeController::tryChange()); what is kept is the lines,
   so `keep` is those lines run for good. */

#include <QCoreApplication>
#include <QScopedValueRollback>

#include "showtreecommand.h"
#include "paletteops.h"
#include "doc.h"

using namespace ShowTree;

static QString tr(const char *text)
{
    return QCoreApplication::translate("ShowTreeCommand", text);
}

static QString wordAt(const QString &line, int index)
{
    return line.simplified().section(QLatin1Char(' '), index, index).toLower();
}

QString ShowTreeCommand::triedLine(const QString &head) const
{
    const QString line = head.trimmed();
    if (wordAt(line, 0) != QLatin1String("try") || startsWithTarget(line))
        return QString();
    const QString rest = line.mid(3).trimmed();
    return rest.compare(QLatin1String("off"), Qt::CaseInsensitive) == 0 ? QString() : rest;
}

QString ShowTreeCommand::whyNotTried(const QString &line, const Context &context) const
{
    const QString w = wordAt(line, 0), second = wordAt(line, 1);
    static const QStringList seen { "add", "remove", "untrack", "update", "include", "function", "fn", "track", "block",
                                    "cueonly", "cue-only", "default", "layer", "at", "full", "out" };
    // Lights first, or a look for the layers selected; and a name the
    // grammar doesn't know is a layer's own, or for the line to answer.
    if (startsWithTarget(line) || !attributeKey(w).isEmpty() || isLevelStep(w) || seen.contains(w) || word(w) == nullptr
        || (w == QLatin1String("cue") && second == QLatin1String("look"))
        || (w == QLatin1String("delete")
            && (second == QLatin1String("layer") || (second.isEmpty() && context.layer != invalidId()))))
        return QString();
    if (w == QLatin1String("cue"))
        return tr("try shows a change to the cue you are in. Go to the other one first (cd 1.0.5), then try it there.");
    return tr("“%1” changes nothing you would see in this cue, so there is nothing to try. Without try it is recorded.")
               .arg(w);
}

bool ShowTreeCommand::runTry(const QString &line, const Context &context, Result *res)
{
    const QString w = wordAt(line, 0);
    const bool trying = w == QLatin1String("try");
    const bool keeping = w == QLatin1String("keep") && wordAt(line, 1).isEmpty();
    const bool recording = w == QLatin1String("record") && hasTried();
    if (context.build != nullptr || (!trying && !keeping && !recording) || startsWithTarget(line))
        return false;
    res->context = context;
    res->keepSelection = true;

    if (recording)
    {
        // Record is a new cue, from the cue as it is recorded: not what is on stage now.
        res->message = tr("You are trying %1. keep records it in this cue. For a new cue from this one as it was, let it "
                          "go first: Esc.").arg(triedText());
        return true;
    }
    if (keeping)
    {
        if (!hasTried())
        {
            res->message = tr("You are not trying anything. try Towers colour Blue shows a change without recording it.");
            return true;
        }
        const Tried tried = m_tried;
        const QString text = triedText();
        PaletteOps *ops = m_doc->paletteOps();
        const quint64 before = m_st->undoStamp(), palettes = ops == nullptr ? 0 : ops->undoStamp();
        const QScopedValueRollback<bool> sure(m_sure, true);
        Result last;
        for (int i = 0; i < tried.lines.count(); ++i)
        {
            last = run(tried.lines.at(i), tried.at.at(i));
            if (last.ok)
                continue;
            // The cue is as it was when they were tried, so they all ran then.
            while (m_st->undoStamp() > before && m_st->undo())
                ;
            m_st->clearRedo();
            res->message = tr("Not recorded: %1").arg(last.message);
            return true;
        }
        m_st->groupStepsSince(before, text);
        const bool one = ops == nullptr || ops->undoStamp() == palettes;
        *res = last;
        res->message = tr("✓ Recorded: %1").arg(text) + (one && tried.lines.count() > 1
                                                             ? QStringLiteral(". ") + tr("One Undo takes them back.") : QString());
        return true;
    }

    QString rest = line.trimmed().mid(3).trimmed();
    // Lights picked: their layer. The cue itself is never tried, so it needn't ask which.
    if (!context.lights.isEmpty() && rest.compare(QLatin1String("delete"), Qt::CaseInsensitive) == 0)
        rest += QStringLiteral(" layer");
    if (rest.compare(QLatin1String("off"), Qt::CaseInsensitive) == 0)
    {
        res->ok = m_st->isTrying();
        res->message = res->ok ? tr("Let go: the cue plays as recorded.") : tr("You are not trying anything.");
        m_st->dropTry();
        return true;
    }
    if (rest.isEmpty())
        res->message = tr("try, then a change to this cue: try Towers colour Blue. It shows, and nothing is recorded.");
    else if (m_doc->isLocked())
        res->message = tr("try is for Design: in Operate the stage is the show's, and an edit shows on the next GO.");
    else if (m_st->cue(context.cue) == nullptr)
        res->message = tr("Select a cue first: try shows a change to it.");
    else if (m_st->isLook(context.cue))
        res->message = tr("A hit shows only when it is fired, so nothing can be tried on it. Select a cue.");
    else if (selectedCues(context).count() > 1)
        res->message = tr("Several cues are selected: try shows a change to one. Select that one.");
    else
        res->message = whyNotTried(rest, context);
    if (!res->message.isEmpty())
        return true;

    Tried next = hasTried() && m_st->triedCue() == context.cue ? m_tried : Tried();
    Context here = context;
    here.typedIn = Dir();
    here.hasTypedIn = false;
    Result last;
    bool moved = false, same = false;
    const bool shows = m_st->tryChange(context.cue, [&]() {
        {
            const QScopedValueRollback<bool> sure(m_sure, true);
            for (int i = 0; i < next.lines.count(); ++i)
                if (const Result r = run(next.lines.at(i), next.at.at(i)); !r.ok)
                {
                    last = r;
                    return false;
                }
        }
        last = run(rest, here);
        moved = last.ok && last.context.cue != context.cue;
        return last.ok && !moved;
    }, &same);
    m_asked = Asked();          // run() asks for the whole line, `try` too
    if (!shows)
    {
        if (moved)
            res->message = whyNotTried(QStringLiteral("cue"), context);
        else if (last.ok && same)
            res->message = next.lines.isEmpty() ? tr("That changes nothing in this cue: it plays so already.")
                                                : tr("That puts the cue back as it is recorded: try off lets go of the rest.");
        else if (last.ok)
            res->message = tr("That can't be tried now.");
        else
        {
            *res = last;
            res->context = context;
            res->keepSelection = true;
            if (!res->offer.isEmpty())
                res->offer.prepend(QStringLiteral("try "));
        }
        res->ok = false;
        return true;
    }
    next.lines << rest;
    next.at << here;
    next.stamp = m_st->tryStamp();
    m_tried = next;
    res->ok = true;
    res->tried = true;
    res->message = tr("Not recorded: keep records it, Esc lets it go.");
    return true;
}
