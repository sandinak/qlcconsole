/*
  Q Light Controller Plus - qlcconsole
  showtreelights.cpp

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

/* Lights picked on the plot or in the Rig Overview, in the Show Tree's command
   line: after the cue in its prompt ("1.2.1 · USTs>"), and what a line that
   starts with a look is about (ShowTreeCommand::Context::lights). */

#include <QScopedValueRollback>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QTreeWidget>

#include "programmercontroller.h"
#include "operationregistry.h"
#include "commandterminal.h"
#include "selectionshape.h"
#include "commandprompt.h"
#include "focussession.h"
#include "monitor/monitorgraphicsview.h"
#include "monitor/structurestudioview.h"
#include "commandkeys.h"
#include "showtreeview.h"
#include "paletteops.h"
#include "doc.h"

using namespace ShowTree;

void ShowTreeView::setupPickedLights()
{
    connect(m_doc, &Doc::programmerSelectionChanged, this, &ShowTreeView::showPickedLights);
    connect(m_doc, &Doc::modeChanged, this, &ShowTreeView::showPickedLights);
    // Their name is a group's: renamed, or other lights in it.
    auto named = [this]() {
        if (!m_lightsNamed.isEmpty())
            showPickedLights();
    };
    connect(m_doc, &Doc::fixtureGroupAdded, this, named);
    connect(m_doc, &Doc::fixtureGroupChanged, this, named);
    connect(m_doc, &Doc::fixtureGroupRemoved, this, named);
    connect(m_commandMsg, &QLabel::linkActivated, this, [this](const QString &link) {
        if (link == QLatin1String("lights:just"))
            useJustTheLights();
        else if (link.startsWith(QLatin1String("choice:")) && m_commander->isAsking())
            runCommand(link.mid(7));
    });
}

QList<quint32> ShowTreeView::pickedLights() const
{
    const ProgrammerController *pc = m_doc->programmer();
    // In a run the lights picked are whoever steers them's.
    if (pc == nullptr || m_doc->mode() != Doc::Design
        || (pc->pickPlace() != ProgrammerController::PickedOnPlot && pc->pickPlace() != ProgrammerController::PickedInRigView))
        return {};
    return pc->programmerSelection();
}

void ShowTreeView::showPickedLights()
{
    if (m_prompt == nullptr || m_commander == nullptr)
        return;
    const QList<quint32> lights = pickedLights();
    const QString words = SelectionShape::resolve(m_doc, lights).words(m_doc);
    const bool changed = words != m_lightsNamed;
    m_lightsNamed = words;
    // A layer's row is lights as well: the line is about those just picked,
    // in its cue. (The cue is the one it was: nothing plays again.)
    const NodeKind kind = currentKind();
    if (!lights.isEmpty() && (kind == LayerNode || kind == TrackedLayerNode || kind == MoveNode))
        selectNode(currentCueId());
    updatePrompt();
    if (changed)
        showCommandAsking();
}

bool ShowTreeView::letGoOfLights()
{
    if (pickedLights().isEmpty())
        return false;
    m_doc->programmer()->setProgrammerSelection({});
    return true;
}

bool ShowTreeView::takesLetters() const
{
    const ProgrammerController *pc = m_doc->programmer();
    return !pickedLights().isEmpty() && (pc->focusSession() == nullptr || !pc->focusSession()->isActive())
           && isVisible() && isCommandLineVisible();
}

bool ShowTreeView::takeLetter(QKeyEvent *ev)
{
    return takesLetters() && m_keys->listKey(ev);
}

bool ShowTreeView::wantsLetterOf(QWidget *from, QKeyEvent *ev) const
{
    return (qobject_cast<MonitorGraphicsView *>(from) != nullptr || qobject_cast<StructureStudioView *>(from) != nullptr)
           && takesLetters() && CommandKeys::letterGoesInLine(m_tree, ev);
}

/** The last thing done, in the tree or to a palette. */
quint64 ShowTreeView::lastStep() const
{
    const PaletteOps *ops = m_doc->paletteOps();
    return qMax(m_st->undoStamp(), ops == nullptr ? 0 : ops->undoStamp());
}

QString ShowTreeView::asGroupWords(const QString &line, const ShowTreeCommand::Context &ctx, const ShowTreeCommand::Result &r)
{
    m_asGroupLine = line;
    m_asGroupContext = ctx;
    m_asGroupStep = lastStep();
    const QString said = r.message.toHtmlEscaped(), link = QStringLiteral("<a href=\"lights:just\">%1</a>");
    if (m_saidAsGroup)
        return QStringLiteral("%1 · %2").arg(said, link.arg(tr("Just the %1 lights").arg(r.asGroupLights)));
    m_saidAsGroup = true;
    return QStringLiteral("%1. %2 %3").arg(said, tr("These %1 lights are that group, so changes to it will follow.").arg(r.asGroupLights),
                                          link.arg(tr("Use just the %1 lights").arg(r.asGroupLights)));
}

void ShowTreeView::useJustTheLights()
{
    ShowTreeCommand::Result r;
    // Undone already, or something else done since: that isn't taken back.
    if (m_asGroupLine.isEmpty() || lastStep() != m_asGroupStep || !m_st->undoShared())
        r.message = tr("Something has changed since then. Undo it, and type the line again.");
    else
    {
        const QScopedValueRollback<bool> typing(m_inCommand, true);
        ShowTreeCommand::Context ctx = m_asGroupContext;
        ctx.justLights = true;
        r = m_operations->runLine(m_asGroupLine, ctx);
    }
    m_asGroupLine.clear();
    showResult(r);
}

QString ShowTreeView::choiceWords(const ShowTreeCommand::Result &r)
{
    QStringList ways;
    for (int i = 0; i < r.choices.count(); ++i)
        ways << tr("%1 for %2").arg(QStringLiteral("<a href=\"choice:%1\">%1</a>").arg(i + 1), r.choices.at(i).toHtmlEscaped());
    return tr("%1 Type %2, n to leave it.").arg(r.question.toHtmlEscaped(), ways.join(QStringLiteral(", ")));
}
