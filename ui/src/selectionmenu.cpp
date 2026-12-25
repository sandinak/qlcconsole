/*
  Q Light Controller Plus
  selectionmenu.cpp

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

#include <QPointer>
#include <QAction>
#include <QMenu>

#include "showtreecontroller.h"
#include "programmingmanager.h"
#include "workbenchstack.h"
#include "selectionshape.h"
#include "selectionmenu.h"
#include "treecuestack.h"
#include "showtreeview.h"
#include "cuechooser.h"
#include "groupedits.h"
#include "focusmenu.h"
#include "workbench.h"
#include "doc.h"

/* The cues last opened or used, latest first, of the show that is open. */
static QPointer<Doc> s_recentDoc;
static QList<quint32> s_recent;
static const int kMaxRecent = 8;

QString SelectionMenu::title()
{
    return tr("Use in Cue");
}

Workbench *SelectionMenu::currentWorkbench()
{
    // The Show Tree's, while a cue is open in it and it shows...
    if (ShowTreeView *tree = ShowTreeView::instance())
    {
        Workbench *docked = tree->dockedWorkbench();
        if (docked != nullptr && docked->isVisible())
            return docked;
    }
    // ...else Build's, in front or not.
    if (ProgrammingManager *pm = ProgrammingManager::instance())
        return pm->workbench();
    return nullptr;
}

void SelectionMenu::noteCue(Doc *doc, quint32 cueId)
{
    if (s_recentDoc != doc)
    {
        s_recentDoc = doc;
        s_recent.clear();
    }
    s_recent.removeAll(cueId);
    s_recent.prepend(cueId);
    while (s_recent.size() > kMaxRecent)
        s_recent.removeLast();
}

QList<quint32> SelectionMenu::recentCues(Doc *doc)
{
    QList<quint32> out;
    if (doc == nullptr || s_recentDoc != doc || doc->showTree() == nullptr)
        return out;
    for (quint32 id : std::as_const(s_recent))
        if (doc->showTree()->cue(id) != nullptr)
            out << id;
    return out;
}

QString SelectionMenu::cueText(Doc *doc, quint32 cueId)
{
    const ShowTreeController *st = doc != nullptr ? doc->showTree() : nullptr;
    const ShowTree::CueList *list = st != nullptr ? st->listOfCue(cueId) : nullptr;
    if (list == nullptr)
        return QString();
    const int at = list->indexOf(cueId);
    const QString name = list->cues.at(at).name;
    if (list->looks)
        return st->cueLabel(*list, at);
    const QString number = tr("Cue %1").arg(st->cueNumber(*list, at));
    return name.isEmpty() ? number : QStringLiteral("%1 “%2”").arg(number, name);
}

bool SelectionMenu::newLayerIn(Doc *doc, quint32 cueId, const QList<quint32> &fixtures)
{
    ShowTreeController *st = doc != nullptr ? doc->showTree() : nullptr;
    if (st == nullptr || fixtures.isEmpty())
        return false;
    // Whole groups picked are those groups: a layer each.
    const SelectionShape shape = SelectionShape::resolve(doc, fixtures);
    if (TreeCueStack::addLayersOn(st, cueId, shape.groups, shape.fixtures) == ShowTree::invalidId())
        return false;
    noteCue(doc, cueId);
    QPointer<ShowTreeController> tree(st);
    const quint64 stamp = st->undoSteps().isEmpty() ? 0 : quint64(st->undoSteps().last().stamp);
    GroupEdits::tell(tr("New layer in %1: %2").arg(cueText(doc, cueId), SelectionShape::label(doc, fixtures)),
                     [tree, stamp]() {
                         // Only while it is still the last step.
                         if (!tree.isNull() && !tree->undoSteps().isEmpty()
                             && quint64(tree->undoSteps().last().stamp) == stamp)
                             tree->undo();
                     });
    return true;
}

QMenu *SelectionMenu::addTo(QMenu *menu, Doc *doc, const QList<quint32> &fixtures, Workbench *bench)
{
    if (menu == nullptr || doc == nullptr)
        return nullptr;
    QMenu *sub = menu->addMenu(title());
    sub->setObjectName(QStringLiteral("useInCueMenu"));
    sub->setToolTipsVisible(true);
    const QList<quint32> ids = fixtures.isEmpty() ? doc->programmerSelection() : fixtures;
    QPointer<Workbench> wb(bench != nullptr ? bench : currentWorkbench());
    QPointer<Doc> d(doc);

    // What is open now, by name: the two items under it act on that.
    const WorkbenchStack *stack = wb.isNull() ? nullptr : wb->stack();
    const TreeCueStack *cue = qobject_cast<const TreeCueStack *>(stack);
    QString open, in;
    if (cue != nullptr)
    {
        open = cueText(doc, cue->cueId());
        in = open.section(QStringLiteral(" “"), 0, 0);
    }
    else if (stack != nullptr)
        open = in = QStringLiteral("%1 “%2”").arg(stack->kindText(), stack->title());
    QAction *what = sub->addAction(open.isEmpty() ? tr("No Cue Is Open") : tr("Now Open: %1").arg(open));
    what->setObjectName(QStringLiteral("useInCueOpen"));
    what->setEnabled(false);
    sub->addSeparator();

    auto layerAction = [&](const QString &name, const QString &text, const QString &why, const QString &tip,
                           const std::function<bool(Workbench *)> &run) {
        QAction *a = sub->addAction(text);
        a->setObjectName(name);
        FocusMenu::setAvailable(a, why, tip);
        QObject::connect(a, &QAction::triggered, a, [wb, d, ids, run]() {
            if (wb.isNull())
                return;
            // What is acted on is the selection too.
            if (!d.isNull())
                d->setProgrammerSelection(ids);
            run(wb.data());
        });
    };
    const QString none = tr("Open a cue in the Show Tree first, or choose one below");
    const SelectionShape shape = SelectionShape::resolve(doc, ids);
    const int count = int(shape.groups.size()) + (shape.fixtures.isEmpty() ? 0 : 1);
    layerAction(QStringLiteral("useInCueNewLayer"), in.isEmpty() ? tr("New Cue Layer")
                                                                  : tr("New Cue Layer in %1").arg(in),
                stack == nullptr ? none : wb->newLayerBlocker(ids),
                count > 1 ? tr("%1 layers: one for each whole group, then one for the rest").arg(count)
                          : tr("One layer on them, selected and ready to edit"),
                [ids](Workbench *w) { return w->newLayerFromFixtures(ids); });
    const QString layer = stack == nullptr ? QString() : wb->currentLayerName();
    layerAction(QStringLiteral("useInCueAddToLayer"), layer.isEmpty() ? tr("Add to the Selected Cue Layer")
                                                                      : tr("Add to Cue Layer “%1”").arg(layer),
                stack == nullptr ? none : wb->addToLayerBlocker(ids), tr("They get what that layer does"),
                [ids](Workbench *w) { return w->addFixturesToCurrentLayer(ids); });

    /* ---- Another cue: a new layer in it ---- */
    sub->addSeparator();
    const QString blocked = ids.isEmpty() ? tr("Select fixtures first")
                          : CueChooser::cueCount(doc) == 0 ? tr("The Show Tree has no cues yet") : QString();
    QList<quint32> recent = recentCues(doc);
    if (const ShowTreeView *tree = ShowTreeView::instance())
        if (const quint32 at = tree->currentCueId(); doc->showTree() != nullptr && doc->showTree()->cue(at) != nullptr
            && !recent.contains(at))
            recent.prepend(at);                 // the one selected in the tree
    QMenu *last = sub->addMenu(tr("Recent Cues"));
    last->setObjectName(QStringLiteral("useInCueRecent"));
    last->setToolTipsVisible(true);
    for (quint32 id : std::as_const(recent))
    {
        QAction *a = last->addAction(cueText(doc, id));
        a->setData(id);
        a->setToolTip(tr("A new layer on them in this cue. You stay on this page"));
        QObject::connect(a, &QAction::triggered, a, [d, id, ids]() { newLayerIn(d, id, ids); });
    }
    FocusMenu::setAvailable(last->menuAction(), !blocked.isEmpty() ? blocked
                                                : recent.isEmpty() ? tr("No cue has been opened yet") : QString(),
                            QString());
    QAction *choose = sub->addAction(tr("Choose a Cue…"));
    choose->setObjectName(QStringLiteral("useInCueChoose"));
    FocusMenu::setAvailable(choose, blocked, tr("Find it by number or name, or by production and song: a new layer "
                                                "on them in it. You stay on this page"));
    QPointer<QWidget> parent(menu->parentWidget());
    QObject::connect(choose, &QAction::triggered, choose, [d, ids, parent]() {
        const quint32 id = CueChooser::choose(d, SelectionShape::label(d, ids), parent);
        if (id != ShowTree::invalidId())
            newLayerIn(d, id, ids);
    });
    return sub;
}
