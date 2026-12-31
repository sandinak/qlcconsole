/*
  Q Light Controller Plus
  commandpaste.cpp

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

/* Several lines pasted in the Show Tree's command line: a cue list from an
   e-mail, or written elsewhere. They wait there, ↵ between them, until Enter;
   then they run in order as if each was typed, up to the first that doesn't. */

#include "showtreeview.h"

#include <QLabel>
#include <QLineEdit>
#include <QRegularExpression>
#include <QScopedValueRollback>

#include "doc.h"
#include "paletteops.h"
#include "showtreecommand.h"
#include "showtreecontroller.h"

static const QChar kLineEnd(0x21B5);        // ↵

static QStringList linesOf(const QString &text)
{
    static const QRegularExpression ends(QStringLiteral("[\\n\\r\\x{2028}\\x{2029}\\x{21B5}]"));
    QStringList out;
    for (const QString &line : text.split(ends))
        if (!line.trimmed().isEmpty())
            out << line.trimmed();
    return out;
}

static QString asOne(const QStringList &lines)
{
    return lines.join(QStringLiteral(" %1 ").arg(kLineEnd));
}

void ShowTreeView::countLines(const QString &text)
{
    static const QRegularExpression pasted(QStringLiteral("[\\n\\r\\x{2028}\\x{2029}]"));
    if (text.contains(pasted))
    {
        // The box shows an end of line as a space: one that can be seen. Typed
        // over it, so that ⌘Z still takes the paste back.
        const QStringList lines = linesOf(text);
        m_command->selectAll();
        m_command->insert(asOne(lines));    // here again, with none in it
        return;
    }
    const int count = text.contains(kLineEnd) ? int(linesOf(text).count()) : 0;
    if (count < 2)
    {
        if (!m_linesSaid.isEmpty() && m_commandMsg->text() == m_linesSaid)
            m_commandMsg->clear();
        m_linesSaid.clear();
        return;
    }
    clearCommandError();
    m_linesSaid = tr("%1 lines. Enter runs them in order, and stops at one that doesn't work.").arg(count);
    m_commandMsg->setText(m_linesSaid);
}

bool ShowTreeView::isSeveralLines(const QString &text)
{
    return linesOf(text).count() > 1;
}

void ShowTreeView::runLines(const QString &text)
{
    static const QRegularExpression answer(QStringLiteral("^(y|yes|n|no)$"), QRegularExpression::CaseInsensitiveOption);
    const QStringList lines = linesOf(text);
    const int count = int(lines.count());
    PaletteOps *ops = m_doc->paletteOps();
    const quint64 before = m_st->undoStamp(), palettes = ops == nullptr ? 0 : ops->undoStamp();
    m_linesSaid.clear();
    int done = 0;
    QString stopped;
    {
        const QScopedValueRollback<bool> several(m_runningLines, true);
        for (; done < count; ++done)
        {
            const bool ran = runCommand(lines.at(done));
            if (ran)
                continue;
            if (!isCommandAsking())
            {
                stopped = tr("Line %1 of %2, %3: %4").arg(done + 1).arg(count).arg(lines.at(done), m_commandMsg->text());
                break;
            }
            if (done + 1 < count && answer.match(lines.at(done + 1)).hasMatch())
                continue;                   // the next line answers it
            const QString question = m_commander->question();
            m_commander->dropQuestion();
            showCommandAsking();
            stopped = tr("Line %1 of %2, %3, asks first: %4 To do it, add a line with y after it.")
                          .arg(done + 1).arg(count).arg(lines.at(done), question);
            break;
        }
    }
    const bool one = m_st->groupStepsSince(before, tr("%1 lines").arg(done)) && (ops == nullptr || ops->undoStamp() == palettes);
    ShowTreeCommand::Result r;
    r.ok = stopped.isEmpty();
    r.message = r.ok ? QStringLiteral("✓ %1").arg(tr("%1 lines.").arg(count)) : stopped;
    if (!r.ok && done > 0)
        r.message += QLatin1Char(' ') + tr("Lines before it that ran: %1.").arg(done);
    if (one)
        r.message += QLatin1Char(' ') + tr("One Undo takes them back.");
    // What is left, to put right and run on from there.
    m_command->setText(r.ok ? QString() : asOne(lines.mid(done)));
    m_linesSaid.clear();
    showResult(r);
    if (m_commandMsgTimer != nullptr)
        m_commandMsgTimer->stop();          // long, and what is left is there: it stays
}
