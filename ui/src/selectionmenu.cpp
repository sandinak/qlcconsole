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

#include <memory>
#include <QMessageBox>
#include <QPushButton>
#include <QPointer>
#include <QAction>
#include <QMenu>
#include <QSet>

#include "programmercontroller.h"
#include "showtreecontroller.h"
#include "programmingmanager.h"
#include "workbenchstack.h"
#include "selectionshape.h"
#include "selectionmenu.h"
#include "lightsasgroup.h"
#include "treecuestack.h"
#include "showtreeview.h"
#include "fixturegroup.h"
#include "cuechooser.h"
#include "groupedits.h"
#include "paletteops.h"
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

/** The last thing done, in the tree or to a palette or a scene (undoShared()). */
static quint64 lastStep(const Doc *doc)
{
    const PaletteOps *ops = doc->paletteOps();
    return qMax(doc->showTree()->undoStamp(), ops != nullptr ? ops->undoStamp() : 0);
}

/** @a as in the command line's words, more than two groups by their names too. */
static QString namesOf(const Doc *doc, const SelectionShape &as)
{
    if (as.groups.size() <= 2)
        return as.words(doc);
    QStringList names;
    for (quint32 id : as.groups)
        if (const FixtureGroup *g = doc->fixtureGroup(id))
            names << g->name();
    SelectionShape rest;
    rest.fixtures = as.fixtures;
    if (!rest.isEmpty())
        names << rest.words(doc);
    return names.join(QStringLiteral(" + "));
}

/** "New layer in Cue 12: USTs" */
static QString newLayerWords(const Doc *doc, const QString &where, const SelectionShape &as)
{
    const bool one = as.groups.size() + (as.fixtures.isEmpty() ? 0 : 1) == 1;
    return (one ? SelectionMenu::tr("New layer in %1: %2") : SelectionMenu::tr("New layers in %1: %2"))
        .arg(where, namesOf(doc, as));
}

quint32 SelectionMenu::askWhichGroup(Doc *doc, const QList<quint32> &lights, QWidget *parent)
{
    const QList<quint32> groups = doc->programmer()->lightsAsGroup()->groups(lights);
    const int count = int(QSet<quint32>(lights.begin(), lights.end()).size());
    QMessageBox box(QMessageBox::Question, tr("Which Group?"), LightsAsGroup::question(count, int(groups.size())),
                    QMessageBox::NoButton, parent);
    box.setObjectName(QStringLiteral("useInCueWhichGroup"));
    box.setInformativeText(tr("They go in as the group you pick, so changes to it will follow. "
                              "Your pick is remembered until you quit."));
    QHash<QAbstractButton *, quint32> of;
    for (quint32 id : groups)
        of.insert(box.addButton(doc->fixtureGroup(id)->name().replace(QLatin1Char('&'), QStringLiteral("&&")),
                                QMessageBox::ActionRole), id);
    QPushButton *cancel = box.addButton(QMessageBox::Cancel);
    box.setDefaultButton(cancel);
    box.setEscapeButton(cancel);
    box.exec();
    return of.value(box.clickedButton(), FixtureGroup::invalidId());
}

bool SelectionMenu::put(Doc *doc, const QList<quint32> &lights, quint32 group, QWidget *parent, bool always, const Put &doIt)
{
    if (doc == nullptr || doc->showTree() == nullptr || doc->programmer() == nullptr || lights.isEmpty())
        return false;
    // Whole groups picked are those groups: a layer each.
    SelectionShape as;
    const bool asked = doc->fixtureGroup(group) != nullptr;
    if (asked)
        as.groups << group;
    else
        as = SelectionShape::resolve(doc, lights);
    LightsAsGroup *asGroup = doc->programmer()->lightsAsGroup();
    const bool one = !asked && as.groups.size() == 1 && as.fixtures.isEmpty();
    if (one)
    {
        group = asGroup->group(lights);
        if (group == FixtureGroup::invalidId())
        {
            group = askWhichGroup(doc, lights, parent);
            if (group == FixtureGroup::invalidId())
                return false;
            asGroup->mean(lights, group);
        }
        as.groups = { group };
    }
    const QString did = doIt(as);
    if (did.isEmpty())
        return false;
    if (!always && (asked || as.groups.isEmpty()))
        return true;

    // Only while it is still the last step.
    const QPointer<Doc> d(doc);
    const auto undoOf = [d](quint64 step) {
        return [d, step]() { return !d.isNull() && lastStep(d) == step && d->showTree()->undoShared(); };
    };
    const std::function<bool()> undo = undoOf(lastStep(doc));
    if (!one)
    {
        GroupEdits::tell(did, [undo]() { undo(); });
        return true;
    }
    const int count = int(QSet<quint32>(lights.begin(), lights.end()).size());
    const QString why = asGroup->whyOnce(count);
    GroupEdits::tell(why.isEmpty() ? did : QStringLiteral("%1. %2").arg(did, why), [undo]() { undo(); },
                     (why.isEmpty() ? tr("Just the %1 Lights") : tr("Use Just the %1 Lights")).arg(count),
                     [d, lights, doIt, undo, undoOf]() {
        SelectionShape just;
        just.fixtures = lights;
        // Undone already, or something else done since: that isn't taken back.
        const bool undone = undo();
        const QString now = undone ? doIt(just) : QString();
        if (now.isEmpty())
        {
            if (undone)
                d->showTree()->redoShared();
            GroupEdits::tell(tr("Something has changed since then. Undo it, and use the lights again."), nullptr);
            return;
        }
        const std::function<bool()> back = undoOf(lastStep(d));
        GroupEdits::tell(now, [back]() { back(); });
    });
    return true;
}

bool SelectionMenu::newLayerIn(Doc *doc, quint32 cueId, const QList<quint32> &fixtures, QWidget *parent, quint32 group)
{
    return put(doc, fixtures, group, parent, true, [doc, cueId](const SelectionShape &as) {
        if (TreeCueStack::addLayersOn(doc->showTree(), cueId, as.groups, as.fixtures) == ShowTree::invalidId())
            return QString();
        noteCue(doc, cueId);
        return newLayerWords(doc, cueText(doc, cueId), as);
    });
}

/** What is open in a Workbench, to act on it still once that shows another. */
class OpenNow
{
public:
    OpenNow(Workbench *wb) : m_wb(wb)
    {
        if (const TreeCueStack *cue = qobject_cast<const TreeCueStack *>(wb->stack()))
            m_cue = cue->cueId();
        else
            m_function = wb->stack()->previewFunction();
    }

    /** @a there in that Workbench while it shows it, else @a here. */
    bool act(Doc *doc, const std::function<bool(Workbench *)> &there,
             const std::function<bool(WorkbenchStack *)> &here) const
    {
        if (!m_wb.isNull() && m_wb->stack() != nullptr)
        {
            const OpenNow now(m_wb);
            if (now.m_cue == m_cue && now.m_function == m_function)
                return there(m_wb);
        }
        const std::unique_ptr<WorkbenchStack> stack(
            m_cue != ShowTree::invalidId()
                ? static_cast<WorkbenchStack *>(new TreeCueStack(doc, ShowTreeView::instance(), m_cue))
                : new FunctionStack(doc, m_function));
        return stack->readOnlyReason().isEmpty() && here(stack.get());
    }

private:
    QPointer<Workbench> m_wb;
    quint32 m_cue = ShowTree::invalidId();
    quint32 m_function = Function::invalidId();
};

QMenu *SelectionMenu::addTo(QMenu *menu, Doc *doc, const QList<quint32> &fixtures, Workbench *bench, quint32 group)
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

    // What each did, in words; one undo step.
    QWidget *page = menu->parentWidget();
    while (qobject_cast<QMenu *>(page) != nullptr)
        page = page->parentWidget();            // a question outlives the menu
    const QPointer<QWidget> parent(page);
    auto layerAction = [&](const QString &name, const QString &text, const QString &why, const QString &tip,
                           const std::function<Put(Workbench *)> &putIn) {
        QAction *a = sub->addAction(text);
        a->setObjectName(name);
        FocusMenu::setAvailable(a, why, tip);
        QObject::connect(a, &QAction::triggered, a, [wb, d, ids, group, putIn, parent]() {
            if (wb.isNull() || d.isNull() || wb->stack() == nullptr)
                return;
            // What is acted on is the selection too.
            d->setProgrammerSelection(ids);
            put(d, ids, group, parent, false, putIn(wb));
        });
    };
    const QString none = tr("Open a cue in the Show Tree first, or choose one below");
    const SelectionShape shape = SelectionShape::resolve(doc, ids);
    const FixtureGroup *asGroup = doc->fixtureGroup(group);
    const int count = asGroup != nullptr ? 1 : int(shape.groups.size()) + (shape.fixtures.isEmpty() ? 0 : 1);
    if (asGroup == nullptr && count == 1 && !shape.groups.isEmpty() && doc->programmer() != nullptr)
        asGroup = doc->fixtureGroup(doc->programmer()->lightsAsGroup()->group(ids));
    layerAction(QStringLiteral("useInCueNewLayer"), in.isEmpty() ? tr("New Cue Layer")
                                                                  : tr("New Cue Layer in %1").arg(in),
                stack == nullptr ? none : wb->newLayerBlocker(ids),
                count > 1 ? tr("%1 layers: one for each whole group, then one for the rest").arg(count)
                : asGroup != nullptr ? tr("One layer on the group “%1”, selected and ready to edit").arg(asGroup->name())
                                     : tr("One layer on them, selected and ready to edit"),
                [d, ids, open](Workbench *w) -> Put {
                    const OpenNow in(w);
                    const int after = w->selectedLayer();
                    return [d, ids, open, in, after](const SelectionShape &as) {
                        const bool ok = in.act(d, [&](Workbench *b) { return b->newLayerFromFixtures(ids, &as, after); },
                                               [&](WorkbenchStack *s) {
                                                   return s->addSelectionLayers(as.groups, as.fixtures, after) >= 0;
                                               });
                        return ok ? newLayerWords(d, open, as) : QString();
                    };
                });
    const QString layer = stack == nullptr ? QString() : wb->currentLayerName();
    layerAction(QStringLiteral("useInCueAddToLayer"), layer.isEmpty() ? tr("Add to the Selected Cue Layer")
                                                                      : tr("Add to Cue Layer “%1”").arg(layer),
                stack == nullptr ? none : wb->addToLayerBlocker(ids), tr("They get what that layer does"),
                [d, ids, layer](Workbench *w) -> Put {
                    const OpenNow in(w);
                    const int to = w->currentLayer();
                    return [d, ids, layer, in, to](const SelectionShape &as) {
                        const bool ok = in.act(d, [&](Workbench *b) { return b->addFixturesToCurrentLayer(ids, &as, to); },
                                               [&](WorkbenchStack *s) {
                                                   return s->addSelectionToLayer(to, as.groups, as.fixtures);
                                               });
                        return ok ? tr("Added to cue layer “%1”: %2").arg(layer, namesOf(d, as)) : QString();
                    };
                });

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
        QObject::connect(a, &QAction::triggered, a, [d, id, ids, group, parent]() { newLayerIn(d, id, ids, parent, group); });
    }
    FocusMenu::setAvailable(last->menuAction(), !blocked.isEmpty() ? blocked
                                                : recent.isEmpty() ? tr("No cue has been opened yet") : QString(),
                            QString());
    QAction *choose = sub->addAction(tr("Choose a Cue…"));
    choose->setObjectName(QStringLiteral("useInCueChoose"));
    FocusMenu::setAvailable(choose, blocked, tr("Find it by number or name, or by production and song: a new layer "
                                                "on them in it. You stay on this page"));
    QObject::connect(choose, &QAction::triggered, choose, [d, ids, group, parent]() {
        const quint32 id = CueChooser::choose(d, SelectionShape::label(d, ids), parent);
        if (id != ShowTree::invalidId())
            newLayerIn(d, id, ids, parent, group);
    });
    return sub;
}
