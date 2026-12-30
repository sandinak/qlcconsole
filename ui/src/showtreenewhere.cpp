/*
  Q Light Controller Plus
  showtreenewhere.cpp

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

#include <QApplication>
#include <QTreeWidget>
#include <QLineEdit>
#include <QLabel>
#include <QTimer>

#include "showtreeview.h"
#include "showtreecontroller.h"
#include "treecuestack.h"
#include "previewkeep.h"
#include "function.h"
#include "doc.h"
#include "workbench.h"

using namespace ShowTree;

/* ⌘N in the Show Tree: a new cue after the selected one (a hit in the Hits;
   a production or a cue list when there is no list to put a cue in). The
   plan is worked out once, for the Edit menu's text and for the doing. */

struct ShowTreeView::NewHerePlan
{
    enum What { Nothing, Production, CueList, Cue, Look, Bench };
    What what = Nothing;
    quint32 production = ShowTree::invalidId();
    quint32 list = ShowTree::invalidId();
    int after = -1;                     //!< Cue: after this index of the list
    QString label;
};

/* A name not yet taken among @a taken: @a base, else "@a base 2", "3"... */
static QString freeName(const QString &base, const QStringList &taken)
{
    if (!taken.contains(base))
        return base;
    for (int n = 2; ; ++n)
    {
        const QString name = QStringLiteral("%1 %2").arg(base).arg(n);
        if (!taken.contains(name))
            return name;
    }
}

ShowTreeView::NewHerePlan ShowTreeView::planNewHere() const
{
    NewHerePlan plan;
    if (m_st.isNull())
        return plan;
    QWidget *focus = QApplication::focusWidget();

    // Something other than a cue opened in the docked Workbench (▣ Open on
    // a collection layer): its own + Scene / + Step.
    if (Workbench *bench = dockedWorkbench())
        if (focus != nullptr && bench->isAncestorOf(focus)
            && qobject_cast<TreeCueStack *>(bench->stack()) == nullptr)
        {
            plan.label = bench->newHereLabel();
            if (!plan.label.isEmpty())
                plan.what = NewHerePlan::Bench;
            return plan;
        }

    const NodeKind kind = currentKind();
    const quint32 cueId = currentCueId();
    // In a new song its empty first cue is the one (emptySongCue()).
    auto labelAfter = [this](const CueList &l, int after) {
        return (m_st->emptySongCue(l.id, after) == invalidId() ? tr("New Cue After %1") : tr("New Cue %1"))
                   .arg(m_st->cueNumber(l, after));
    };

    if (selectionInLooks())
    {
        if (currentProductionId() != invalidId())
        {
            plan.what = NewHerePlan::Look;
            plan.label = tr("New Hit");
        }
        return plan;
    }

    switch (kind)
    {
    // A layer: the cue after its own, wherever in the cue you are.
    case LayerNode:
    case TrackedLayerNode:
    case CueNode:
    {
        // A sub-cue: the next main cue after its cue, as + Cue makes it.
        quint32 cue = cueId;
        m_st->isSubCue(cue, &cue);
        const CueList *l = m_st->listOfCue(cue);
        if (l == nullptr)
            return plan;
        plan.what = NewHerePlan::Cue;
        plan.list = l->id;
        plan.after = l->indexOf(cue);
        plan.label = labelAfter(*l, plan.after);
        return plan;
    }
    case SectionNode:
    {
        // A song section (Q190): a cue at its end, numbered in it.
        Section section;
        const CueList *l = m_st->cueList(currentId());
        if (l == nullptr || !currentSection(&section))
            return plan;
        plan.what = NewHerePlan::Cue;
        plan.list = l->id;
        plan.after = section.last;
        plan.label = labelAfter(*l, plan.after);
        return plan;
    }
    case ListNode:
        if (const CueList *l = m_st->cueList(currentId()))
        {
            plan.what = NewHerePlan::Cue;
            plan.list = l->id;
            plan.after = int(l->cues.count()) - 1;
            plan.label = plan.after < 0 ? tr("New Cue in %1").arg(l->name)
                                        : labelAfter(*l, plan.after);
        }
        return plan;
    default:
        break;
    }

    // Nothing selected, or a production: a cue list in it -- the first
    // production of the show, made when there is none.
    quint32 prod = kind == ProductionNode ? currentId() : invalidId();
    if (prod == invalidId())
        prod = m_st->currentProduction();
    if (m_st->production(prod) == nullptr)
        prod = m_st->productions().isEmpty() ? invalidId() : m_st->productions().first().id;
    if (prod == invalidId())
    {
        plan.what = NewHerePlan::Production;
        plan.label = tr("New Production");
        return plan;
    }
    plan.what = NewHerePlan::CueList;
    plan.production = prod;
    plan.label = tr("New Cue List in %1").arg(m_st->production(prod)->name);
    return plan;
}

QString ShowTreeView::newHereLabel() const
{
    return planNewHere().label;
}

quint32 ShowTreeView::newHere()
{
    if (m_renaming)
    {
        // The name being typed is kept (it lands a moment after its editor
        // closes), then the next one is made: ⌘N, a name, ⌘N, a name.
        m_tree->setFocus(Qt::ShortcutFocusReason);
        if (!m_renaming)
            QTimer::singleShot(0, this, [this]() { newHere(); });
        return invalidId();
    }
    NewHerePlan plan = planNewHere();
    if (plan.what == NewHerePlan::Cue || plan.what == NewHerePlan::Look)
    {
        // A field of the cue's page being typed in is taken first, for the
        // cue it is about; a new number may have moved that cue.
        m_tree->setFocus(Qt::ShortcutFocusReason);
        commitPendingCueEdits();
        plan = planNewHere();
    }
    quint32 made = invalidId(), empty = invalidId();     // empty: a new song's first cue
    switch (plan.what)
    {
    case NewHerePlan::Nothing:
        return invalidId();
    case NewHerePlan::Bench:
        return dockedWorkbench()->newHere();
    case NewHerePlan::Look:
        // In its name field, as + Look leaves it; where it lives (Q154).
        return newHit();
    case NewHerePlan::Production:
    {
        QStringList taken;
        for (const Production &p : m_st->productions())
            taken << p.name;
        made = m_st->addProduction(freeName(tr("Show"), taken), Numbering::ShowPartIteration);
        break;
    }
    case NewHerePlan::CueList:
    {
        QStringList taken;
        for (const CueList &l : m_st->production(plan.production)->lists)
            taken << l.name;
        // Tracking, as + Cue list makes one.
        made = m_st->addCueList(plan.production, freeName(tr("Cue list"), taken), ListMode::Tracking);
        break;
    }
    case NewHerePlan::Cue:
        empty = m_st->emptySongCue(plan.list, plan.after);
        made = m_st->addCue(plan.list, plan.after, QString());
        break;
    }
    if (made == invalidId())
        return invalidId();
    // Selected, its name in place to type (F2's editor).
    selectNode(made);
    if (made == empty)
        sayFirstOfSong(made);
    if (QTreeWidgetItem *item = m_tree->currentItem())
        m_tree->scrollToItem(item);
    m_tree->setFocus(Qt::ShortcutFocusReason);
    startRename();
    return made;
}

quint32 ShowTreeView::recordAsCue(quint32 functionId)
{
    const Function *f = m_doc->function(functionId);
    if (m_st.isNull() || !Workbench::whyNoCue(m_doc, f).isEmpty())
        return invalidId();

    // After the selected cue (a sub-cue: its main cue, as + Cue).
    quint32 listId = invalidId();
    int after = -1;
    quint32 cueId = currentCueId();
    if (cueId != invalidId())
        m_st->isSubCue(cueId, &cueId);
    const CueList *list = cueId == invalidId() ? nullptr : m_st->listOfCue(cueId);
    if (list != nullptr && !list->looks)
    {
        listId = list->id;
        after = list->indexOf(cueId);
    }
    // A cue list or a song section selected: at its end, as New (here).
    const NodeKind kind = currentKind();
    if (kind == ListNode || kind == SectionNode)
    {
        const CueList *l = m_st->cueList(currentId());
        Section section;
        if (l != nullptr && !l->looks && !l->isSubCues() && (kind == ListNode || currentSection(&section)))
        {
            listId = l->id;
            after = kind == ListNode ? int(l->cues.count()) - 1 : section.last;
        }
    }

    // None (or a hit): the end of the main list, else of the first one.
    quint32 prod = m_st->currentProduction();
    if (m_st->production(prod) == nullptr)
        prod = m_st->productions().isEmpty() ? invalidId() : m_st->productions().first().id;
    if (listId == invalidId())
        if (const Production *p = m_st->production(prod))
            for (const CueList &l : p->lists)
                if (!l.looks && !l.isSubCues() && (listId == invalidId() || l.id == p->mainList))
                {
                    listId = l.id;
                    after = int(l.cues.count()) - 1;
                }

    // All of it one step: the first production and list too, named as
    // newHere() names them.
    m_st->beginBatch(tr("Record “%1” as a cue").arg(f->name()));
    if (listId == invalidId() && prod == invalidId())
        prod = m_st->addProduction(tr("Show"), Numbering::ShowPartIteration);
    if (listId == invalidId())
        listId = m_st->addCueList(prod, tr("Cue list"), ListMode::Tracking);
    const quint32 made = m_st->addCue(listId, after, f->name());
    const bool ok = made != invalidId() && dropFunctions(made, { functionId });
    m_st->endBatch(ok);
    if (!ok)
        return invalidId();

    /* Making it changes nothing that runs: over a list running for real the
       new cue is selected and not previewed (Play does), and in Operate the
       Workbench's Play Live goes on as Build is left. Else Design previews
       it, as any cue selected. */
    const bool selected = showMadeCue(made);
    if (m_doc->mode() == Doc::Operate)
    {
        PreviewKeep keep;
        bringForward();
    }
    else
        bringForward();
    if (const CueList *l = m_st->listOfCue(made))
    {
        QString said = tr("New cue %1 plays “%2” itself: change it in Build and the cue follows. Undo takes the cue out")
                           .arg(m_st->cueLabel(*l, l->indexOf(made)), m_doc->function(functionId)->name());
        // The Workbench docked here stays on something else: said.
        const Workbench *bench = dockedWorkbench();
        const TreeCueStack *cs = bench == nullptr ? nullptr : qobject_cast<TreeCueStack *>(bench->stack());
        if (bench != nullptr && bench->stack() != nullptr && (cs == nullptr || cs->cueId() != made))
            said = (!selected ? tr("%1. Still on %2: select the new cue to open it")
                    : bench->playsLive() ? tr("%1. The Workbench is still on %2, live: opening a cue there stops it")
                                         : tr("%1. The Workbench is still on %2: double-click the new cue to open it"))
                       .arg(said, bench->stack()->title());
        m_hint->setText(said);
    }
    return made;
}
