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
   the undo stack or the output; selecting the match is the click's own path. */

#include <QHBoxLayout>
#include <QTreeWidgetItemIterator>
#include <QItemSelectionModel>
#include <QSignalBlocker>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QLineEdit>
#include <QTimer>
#include <QLabel>
#include <QFont>
#include <functional>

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
    QHBoxLayout *top = new QHBoxLayout;
    top->setContentsMargins(0, 0, 0, 0);
    top->addWidget(m_treeSearch, 1);
    // As a list's own ⊞ ⊟ do it: every cue and layer, or down to the songs,
    // with what is selected left in sight.
    top->addWidget(new TreeFoldButtons(m_tree, m_treePane, [this]() { foldAll(true); }, [this]() { foldAll(false); }));
    v->addLayout(top);
    v->addWidget(m_tree, 1);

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
    if (text.isEmpty())
    {
        clearTreeSearch();
        return;
    }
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
        if (isSource(kind))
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
        item->setHidden(!show && !inMatch);
        mark(item, match ? 1 : 0);
        // Open on what was found; a cue found by its own name stays shut.
        if (any || (match && (kind == ListNode || kind == SectionNode || kind == LookFolderNode)))
            item->setExpanded(true);
        return show;
    };
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
        pass(m_tree->topLevelItem(i), false);

    m_searchAt = m_searchHits.isEmpty() ? -1 : qBound(0, m_searchAt, int(m_searchHits.size()) - 1);
    if (m_searchAt >= 0)
        mark(m_searchHits.at(m_searchAt), 2);
    m_tree->setUpdatesEnabled(true);

    const bool none = m_searchHits.isEmpty();
    m_treeSearchNone->setText(tr("No match for '%1'").arg(text));
    m_treeSearchNone->setGeometry(m_tree->viewport()->rect().adjusted(12, 12, -12, 0));
    m_treeSearchNone->setVisible(none);
    if (m_searchAt >= 0)
        m_tree->scrollToItem(m_searchHits.at(m_searchAt));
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
