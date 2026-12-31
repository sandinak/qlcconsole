/*
  Q Light Controller Plus
  showtreesearch.cpp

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

/* Search this tree: the field above the Show Tree. It only hides and shows
   rows that are already built (never a reload), so it cannot change the show,
   the undo stack or the output; selecting the match is the click's own path.
   Needs work, beside the field, narrows the same way to the cues tagged Needs
   work, alone or together with a search. */

#include <QTreeWidgetItemIterator>
#include <QItemSelectionModel>
#include <QSignalBlocker>
#include <QTreeWidget>
#include <QHBoxLayout>
#include <QToolButton>
#include <QVBoxLayout>
#include <QLineEdit>
#include <QTimer>
#include <QFrame>
#include <QLabel>
#include <QFont>
#include <functional>

#include "showtreecontroller.h"
#include "keyboardframe.h"
#include "statecolours.h"
#include "showtreeview.h"
#include "treefold.h"

namespace
{
/* Typing waits this long for the next letter before the tree narrows. */
const int kDebounceMs = 120;

bool isSource(int kind)
{
    switch (kind)
    {
    case ShowTreeView::ProductionNode:
    case ShowTreeView::ListNode:
    case ShowTreeView::CueNode:
    case ShowTreeView::LayerNode:
    case ShowTreeView::LookFolderNode:
    case ShowTreeView::SectionNode:
        return true;
    default:
        return false;      // carried-in layers repeat their source; a Hits heading is no name
    }
}
}

void ShowTreeView::setupTreeSearch()
{
    QVBoxLayout *v = new QVBoxLayout(m_treePane);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(2);
    m_treeSearch = new QLineEdit(m_treePane);
    m_treeSearch->setObjectName("stTreeSearch");
    m_treeSearch->setPlaceholderText(tr("Search this tree…"));
    m_treeSearch->setClearButtonEnabled(true);
    m_treeSearch->setToolTip(tr("Search this tree: cue numbers and names, cue lists, layers and what they hold. "
                                "↑ ↓ move through the matches, Return selects one, Esc puts the tree back. "
                                "It only looks: nothing is changed or played."));
    m_treeSearch->setAccessibleName(tr("Search this tree"));
    m_treeSearch->installEventFilter(this);
    m_needsWorkButton = new QToolButton(m_treePane);
    m_needsWorkButton->setObjectName("stNeedsWorkFilter");
    m_needsWorkButton->setCheckable(true);
    // Not a stop for the keyboard's focus on a click: the tree keeps its keys.
    m_needsWorkButton->setFocusPolicy(Qt::TabFocus);
    connect(m_needsWorkButton, &QToolButton::toggled, this, &ShowTreeView::setNeedsWorkOnly);
    // As a list's own ⊞ ⊟ do it: every cue and layer, or down to the songs,
    // with what is selected left in sight.
    TreeFoldButtons *fold = new TreeFoldButtons(m_tree, m_treePane, [this]() { foldAll(true); },
                                                [this]() { foldAll(false); });
    v->addWidget(new TreeSearchRow(m_treeSearch, fold, m_needsWorkButton, m_treePane));
    setupNeedsWorkBar(v);
    v->addWidget(new KeyboardFrame(m_tree, m_treePane), 1);

    m_treeSearchTimer = new QTimer(this);
    m_treeSearchTimer->setSingleShot(true);
    m_treeSearchTimer->setInterval(kDebounceMs);
    connect(m_treeSearchTimer, &QTimer::timeout, this, [this]() { applyTreeSearch(); });
    connect(m_treeSearch, &QLineEdit::textChanged, this, [this](const QString &text) {
        if (text.trimmed().isEmpty())
        {
            m_treeSearchTimer->stop();
            applyTreeSearch();          // the clear button: the tree is back at once
        }
        else
            m_treeSearchTimer->start();
    });

    m_treeSearchNone = new QLabel(m_tree->viewport());
    m_treeSearchNone->setObjectName("stTreeSearchNone");
    m_treeSearchNone->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
    m_treeSearchNone->setWordWrap(true);
    m_treeSearchNone->setEnabled(false);
    m_treeSearchNone->hide();
    updateNeedsWorkBar();
}

/* Says the tree is narrowed, for as long as it is: cues out of sight are
   never taken for lost ones. */
void ShowTreeView::setupNeedsWorkBar(QVBoxLayout *column)
{
    m_needsWorkBar = new QFrame(m_treePane);
    m_needsWorkBar->setObjectName("stNeedsWorkBar");
    // Outlined in the theme's warning colour, the words in its own text colour.
    auto style = [this]() {
        m_needsWorkBar->setStyleSheet(QStringLiteral("QFrame#stNeedsWorkBar { %1 border-radius: 3px; }")
                                      .arg(StateColours::outlineStyle(StateColours::Warn)));
    };
    style();
    connect(StateColours::instance(), &StateColours::changed, m_needsWorkBar, style);
    QHBoxLayout *h = new QHBoxLayout(m_needsWorkBar);
    h->setContentsMargins(6, 2, 2, 2);
    h->setSpacing(2);
    m_needsWorkLabel = new QLabel(m_needsWorkBar);
    m_needsWorkLabel->setObjectName("stNeedsWorkLabel");
    m_needsWorkLabel->setWordWrap(true);
    h->addWidget(m_needsWorkLabel, 1);
    auto button = [this, h](const QString &text, const QString &tip, const char *name) {
        QToolButton *b = new QToolButton(m_needsWorkBar);
        b->setObjectName(QLatin1String(name));
        b->setText(text);
        b->setToolTip(tip);
        b->setAutoRaise(true);
        b->setFocusPolicy(Qt::TabFocus);
        h->addWidget(b);
        return b;
    };
    m_needsWorkPrevious = button(QStringLiteral("▲"), tr("Select the previous cue that needs work"),
                                 "stNeedsWorkPrevious");
    m_needsWorkPrevious->setAccessibleName(m_needsWorkPrevious->toolTip());
    m_needsWorkNext = button(QStringLiteral("▼"), tr("Select the next cue that needs work"), "stNeedsWorkNext");
    m_needsWorkNext->setAccessibleName(m_needsWorkNext->toolTip());
    connect(m_needsWorkPrevious, &QToolButton::clicked, this, [this]() { needsWorkMove(-1); });
    connect(m_needsWorkNext, &QToolButton::clicked, this, [this]() { needsWorkMove(1); });
    QToolButton *all = button(tr("Show All"), tr("Show every cue again"), "stNeedsWorkShowAll");
    connect(all, &QToolButton::clicked, this, [this]() { setNeedsWorkOnly(false); });
    m_needsWorkBar->hide();
    column->addWidget(m_needsWorkBar);
}

QList<QTreeWidgetItem *> ShowTreeView::needsWorkRows() const
{
    const QList<quint32> ids = m_st->needsWorkCues();
    const QSet<quint32> open(ids.cbegin(), ids.cend());
    QList<QTreeWidgetItem *> out;
    if (open.isEmpty())
        return out;
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
        if ((*it)->data(0, KindRole).toInt() == CueNode && open.contains((*it)->data(0, IdRole).toUInt()))
            out << *it;
    return out;
}

void ShowTreeView::updateNeedsWorkBar()
{
    const QList<QTreeWidgetItem *> rows = needsWorkRows();
    const int left = int(rows.size());
    m_needsWorkButton->setText(left > 0 ? tr("Needs Work %1").arg(left) : tr("Needs Work"));
    m_needsWorkButton->setEnabled(left > 0 || m_needsWorkOnly);
    m_needsWorkButton->setToolTip(
        m_needsWorkOnly ? tr("Only the cues that need work are listed. Click to list every cue again.")
        : left > 0      ? tr("List only the cues that need work, under their songs. It only looks: nothing is "
                             "changed or played.")
                        : tr("No cue needs work. Tick Needs work under a cue's page to come back "
                             "to it later."));
    {
        QSignalBlocker block(m_needsWorkButton);
        m_needsWorkButton->setChecked(m_needsWorkOnly);
    }
    m_needsWorkLabel->setText(left == 0 ? tr("Only cues that need work: none left")
                                        : tr("Only cues that need work: %1 left").arg(left));
    bool reachable = false;
    for (const QTreeWidgetItem *item : rows)
        reachable |= !item->isHidden();
    m_needsWorkPrevious->setEnabled(reachable);
    m_needsWorkNext->setEnabled(reachable);
    m_needsWorkBar->setVisible(m_needsWorkOnly);
}

void ShowTreeView::setNeedsWorkOnly(bool on)
{
    if (on == m_needsWorkOnly)
        return;
    m_treeSearchTimer->stop();
    m_needsWorkOnly = on;
    m_needsWorkKept.clear();
    m_needsWorkShown.clear();
    m_needsWorkPassed = on ? selectedRowKeys() : QSet<QString>();
    applyTreeSearch();
    updateNeedsWorkBar();
}

QSet<QString> ShowTreeView::selectedRowKeys() const
{
    QSet<QString> keys;
    // Not selectedItems(): it leaves out the rows that are hidden.
    for (const QModelIndex &index : m_tree->selectionModel()->selectedRows())
    {
        QTreeWidgetItem *item = m_tree->itemFromIndex(index);
        // A layer is seen on its cue.
        while (item->parent() != nullptr && (item->data(0, KindRole).toInt() == LayerNode
                                             || item->data(0, KindRole).toInt() == TrackedLayerNode))
            item = item->parent();
        keys.insert(treeSearchKey(item));
    }
    return keys;
}

/* A row selected some other way than by a click on it (a cue just added, a
   note's Go to, a typed command) comes into view; what was selected when the
   filter went on does not. True: there is a new one. */
bool ShowTreeView::noteNeedsWorkSelection()
{
    const QSet<QString> now = selectedRowKeys();
    m_needsWorkPassed.intersect(now);
    const qsizetype was = m_needsWorkShown.size();
    m_needsWorkShown.unite(now - m_needsWorkPassed);
    return m_needsWorkShown.size() != was;
}

void ShowTreeView::needsWorkMove(int by)
{
    QTreeWidgetItem *from = m_tree->currentItem();
    while (from != nullptr && from->parent() != nullptr && from->data(0, KindRole).toInt() != CueNode
           && from->data(0, CueRole).isValid())
        from = from->parent();
    const QList<QTreeWidgetItem *> rows = needsWorkRows();
    const QSet<QTreeWidgetItem *> open(rows.cbegin(), rows.cend());
    QTreeWidgetItem *first = nullptr, *before = nullptr, *after = nullptr, *last = nullptr;
    bool passed = false;
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
    {
        if (*it == from)
        {
            passed = true;
            continue;
        }
        if (!open.contains(*it) || (*it)->isHidden())
            continue;
        if (first == nullptr)
            first = *it;
        if (!passed)
            before = *it;
        else if (after == nullptr)
            after = *it;
        last = *it;
    }
    // Round the end, as the search's own ↑ ↓.
    QTreeWidgetItem *to = by > 0 ? (passed && after != nullptr ? after : first)
                                 : (passed && before != nullptr ? before : last);
    if (to == nullptr)
        return;
    // Exactly a click's path: the selection. It never plays or GOes by itself.
    m_tree->setCurrentItem(to, 0, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    m_tree->scrollToItem(to);
}

/* After the search has hidden what it hides: the cues that need no work go
   too, and the rows left with nothing in them. */
void ShowTreeView::narrowToNeedsWork()
{
    for (const QTreeWidgetItem *item : needsWorkRows())
        m_needsWorkKept.insert(item->data(0, IdRole).toUInt());
    // True: a listed row is in it, or is it.
    std::function<bool(QTreeWidgetItem *, bool)> pass = [&](QTreeWidgetItem *item, bool inKept) {
        const bool cue = item->data(0, KindRole).toInt() == CueNode;
        const bool named = m_needsWorkShown.contains(treeSearchKey(item));
        const bool here = named || (cue && m_needsWorkKept.contains(item->data(0, IdRole).toUInt()));
        bool below = false;
        for (int i = 0; i < item->childCount(); ++i)
            below |= pass(item->child(i), inKept || (cue && here));
        // Open on the way to a listed cue (a sub-cue's cue too); a listed
        // cue's own layers stay open or shut as they are.
        if (below)
            item->setExpanded(true);
        if (!here && !inKept && !below)
            item->setHidden(true);
        else if (named)
            item->setHidden(false);
        return (here || below) && !item->isHidden();
    };
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
        pass(m_tree->topLevelItem(i), false);
}

void ShowTreeView::focusTreeSearch()
{
    m_treeSearch->setFocus(Qt::ShortcutFocusReason);
    m_treeSearch->selectAll();
}

void ShowTreeView::setTreeSearch(const QString &text)
{
    m_treeSearchTimer->stop();
    {
        QSignalBlocker block(m_treeSearch);
        m_treeSearch->setText(text);
    }
    applyTreeSearch();
}

/* A row's identity across a rebuild: what it is and where. */
QString ShowTreeView::treeSearchKey(const QTreeWidgetItem *item)
{
    QString key;
    for (int role : { int(KindRole), int(IdRole), int(CueRole), int(TargetRole), int(FolderRole),
                      int(SectionRole), int(ScopeRole), int(PlaceRole) })
    {
        key += item->data(0, role).toString();
        key += QLatin1Char('|');
    }
    return key;
}

void ShowTreeView::applyTreeSearch()
{
    const QString text = m_treeSearch->text().trimmed();
    if (text.isEmpty() && !m_needsWorkOnly)
    {
        clearTreeSearch();
        return;
    }
    if (m_needsWorkOnly)
        noteNeedsWorkSelection();
    if (!m_searching)
    {
        // The rows open now are what Esc puts back.
        m_searchOpen.clear();
        for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
            if ((*it)->isExpanded())
                m_searchOpen.insert(treeSearchKey(*it));
        m_searching = true;
    }
    // New text starts at its first match; a rebuild with the same text keeps the place.
    if (m_treeSearch->property("applied").toString() != text)
    {
        m_treeSearch->setProperty("applied", text);
        m_searchAt = 0;
    }
    const QStringList terms = text.split(QLatin1Char(' '), Qt::SkipEmptyParts);

    QSignalBlocker block(m_tree);       // no itemChanged / rename for marks, no expand signals
    m_tree->setUpdatesEnabled(false);
    m_searchHits.clear();
    auto mark = [](QTreeWidgetItem *item, int value) {
        if (item->data(0, SearchMarkRole).toInt() != value)
            item->setData(0, SearchMarkRole, value);
    };
    /* What is in a match shows too, unmarked: a song found by its name lists
       its cues. Not the production's: it holds the whole tree. */
    std::function<bool(QTreeWidgetItem *, bool)> pass = [&](QTreeWidgetItem *item, bool inMatch) {
        const int kind = item->data(0, KindRole).toInt();
        bool match = false;
        if (!terms.isEmpty() && isSource(kind))
        {
            match = true;
            const QString name = item->text(0);
            QString holds;
            for (const QString &t : terms)
                if (!name.contains(t, Qt::CaseInsensitive))
                {
                    if (kind != LayerNode)
                    {
                        match = false;
                        break;
                    }
                    if (holds.isNull())
                        holds = item->data(0, SearchHoldsRole).toString();
                    if (!holds.contains(t, Qt::CaseInsensitive))
                    {
                        match = false;
                        break;
                    }
                }
        }
        if (match)
            m_searchHits << item;
        bool any = false;
        for (int i = 0; i < item->childCount(); ++i)
            any |= pass(item->child(i), inMatch || (match && kind != ProductionNode));
        const bool show = match || any;
        item->setHidden(!terms.isEmpty() && !show && !inMatch);
        mark(item, match ? 1 : 0);
        // Open on what was found; a cue found by its own name stays shut.
        if (any || (match && (kind == ListNode || kind == SectionNode || kind == LookFolderNode)))
            item->setExpanded(true);
        return show;
    };
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
        pass(m_tree->topLevelItem(i), false);
    if (m_needsWorkOnly)
    {
        narrowToNeedsWork();
        for (qsizetype i = m_searchHits.size() - 1; i >= 0; --i)
            if (m_searchHits.at(i)->isHidden())
            {
                mark(m_searchHits.at(i), 0);
                m_searchHits.removeAt(i);
            }
    }

    m_searchAt = m_searchHits.isEmpty() ? -1 : qBound(0, m_searchAt, int(m_searchHits.size()) - 1);
    if (m_searchAt >= 0)
        mark(m_searchHits.at(m_searchAt), 2);
    m_tree->setUpdatesEnabled(true);

    const bool none = !text.isEmpty() && m_searchHits.isEmpty();
    m_treeSearchNone->setText(m_needsWorkOnly ? tr("No match for '%1' in the cues that need work").arg(text)
                                              : tr("No match for '%1'").arg(text));
    m_treeSearchNone->setGeometry(m_tree->viewport()->rect().adjusted(12, 12, -12, 0));
    m_treeSearchNone->setVisible(none);
    if (m_searchAt >= 0)
        m_tree->scrollToItem(m_searchHits.at(m_searchAt));
    if (m_needsWorkOnly)
        updateNeedsWorkBar();
}

void ShowTreeView::treeSearchMove(int by)
{
    if (!m_searching || m_searchHits.isEmpty())
        return;
    const int n = int(m_searchHits.size());
    QSignalBlocker block(m_tree);
    if (m_searchAt >= 0 && m_searchAt < n)
        m_searchHits.at(m_searchAt)->setData(0, SearchMarkRole, 1);
    m_searchAt = ((m_searchAt + by) % n + n) % n;
    QTreeWidgetItem *item = m_searchHits.at(m_searchAt);
    item->setData(0, SearchMarkRole, 2);
    m_tree->scrollToItem(item);
}

bool ShowTreeView::treeSearchOpen()
{
    if (!m_searching || m_searchAt < 0 || m_searchAt >= m_searchHits.size())
        return false;
    QTreeWidgetItem *item = m_searchHits.at(m_searchAt);
    // Exactly a click's path: the selection. It never plays or GOes by itself.
    m_tree->setCurrentItem(item, 0, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    m_tree->scrollToItem(item);
    m_tree->setFocus(Qt::OtherFocusReason);
    return true;
}

void ShowTreeView::clearTreeSearch()
{
    m_treeSearchTimer->stop();
    const bool hadFocus = m_treeSearch->hasFocus();
    {
        QSignalBlocker field(m_treeSearch);
        m_treeSearch->clear();
    }
    if (m_searching && m_needsWorkOnly)
    {
        // The search only: the tree stays on the cues that need work.
        m_treeSearch->setProperty("applied", QString());
        applyTreeSearch();
        if (hadFocus)
            m_tree->setFocus(Qt::OtherFocusReason);
        return;
    }
    if (m_searching)
    {
        QSignalBlocker block(m_tree);
        m_tree->setUpdatesEnabled(false);
        for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
        {
            QTreeWidgetItem *item = *it;
            item->setHidden(false);
            if (item->data(0, SearchMarkRole).toInt() != 0)
                item->setData(0, SearchMarkRole, 0);
            item->setExpanded(m_searchOpen.contains(treeSearchKey(item)));
        }
        // The selection stays, and stays in view.
        if (QTreeWidgetItem *cur = m_tree->currentItem())
        {
            for (QTreeWidgetItem *p = cur->parent(); p != nullptr; p = p->parent())
                p->setExpanded(true);
            m_tree->scrollToItem(cur);
        }
        m_tree->setUpdatesEnabled(true);
        m_searching = false;
        m_treeSearch->setProperty("applied", QString());
        m_searchHits.clear();
        m_searchAt = 0;
        m_searchOpen.clear();
        saveExpanded();
    }
    m_treeSearchNone->hide();
    if (hadFocus)
        m_tree->setFocus(Qt::OtherFocusReason);
}
