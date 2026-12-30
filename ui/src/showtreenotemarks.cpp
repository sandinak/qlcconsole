/*
  Q Light Controller Plus
  showtreenotemarks.cpp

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

/* Notes beside the Show Tree (Q212): the pane under the page that follows
   the selection, the mark on rows with notes (open ones in the warning
   colour) with the newest note on hover, and All notes…. The notes
   themselves are the controller's (engine/src/showtreenotes.cpp). */

#include <QStyledItemDelegate>
#include <QApplication>
#include <QPainter>
#include <QTreeWidgetItemIterator>
#include <QStackedWidget>
#include <QTreeWidget>
#include <QSplitter>

#include "showtreeview.h"
#include "shownotespane.h"
#include "shownoteslist.h"
#include "showtreecontroller.h"
#include "showreview.h"
#include "doc.h"

using namespace ShowTree;

namespace
{
/* The note line a row's tooltips end with, so the next pass takes it off
   before it adds the new one (the rest of the tooltip is buildTree()'s, or
   the backwash mark's). */
const int NoteTipRole = Qt::UserRole + 52;

/* What a tree row takes notes as: false for a row that takes none (a
   section, a folder, a carried layer). */
bool rowNoteItem(const QTreeWidgetItem *item, NoteKind *kind, quint32 *target, quint32 *cue)
{
    *cue = 0xFFFFFFFF;
    *target = item->data(0, ShowTreeView::IdRole).toUInt();
    switch (item->data(0, ShowTreeView::KindRole).toInt())
    {
        case ShowTreeView::ProductionNode: *kind = NoteKind::Production; return true;
        case ShowTreeView::ListNode: *kind = NoteKind::List; return true;
        case ShowTreeView::CueNode: *kind = NoteKind::Cue; return true;
        case ShowTreeView::SectionNode:
            *kind = NoteKind::Section;
            *cue = *target;         // its list
            *target = sectionNoteTarget(*cue, item->data(0, ShowTreeView::SectionRole).toString());
            return true;
        case ShowTreeView::LayerNode:
            *kind = NoteKind::Layer;
            *cue = item->data(0, ShowTreeView::CueRole).toUInt();
            return true;
        default:
        break;
    }
    return false;
}

/* What a Library row takes notes as: a palette, a reusable layer or cue, a
   group set. False for the rest (folders, groups, fixtures, functions...). */
bool libraryNoteItem(const ShowTreeController *st, const Doc *doc, const QTreeWidgetItem *item, NoteKind *kind,
                     quint32 *target)
{
    *target = item->data(0, ShowTreeView::IdRole).toUInt();
    switch (item->data(0, ShowTreeView::KindRole).toInt())
    {
        case ShowTreeView::LibPalette: *kind = NoteKind::Palette; return doc->palette(*target) != nullptr;
        case ShowTreeView::LibSet: *kind = NoteKind::GroupSet; return st->groupSet(*target) != nullptr;
        case ShowTreeView::LibReusable:
            if (st->reusableLayer(*target) != nullptr)
            {
                *kind = NoteKind::ReusableLayer;
                return true;
            }
            *kind = NoteKind::ReusableCue;
            return st->reusableCue(*target) != nullptr;
        default:
        break;
    }
    return false;
}

/* The Library's rows draw the notes mark at the right edge, in the warning
   colour while a note is open (as the tree's flags column does). */
class LibraryNoteDelegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        const QString mark = index.data(ShowTreeView::NoteMarkRole).toString();
        if (mark.isEmpty())
        {
            QStyledItemDelegate::paint(painter, option, index);
            return;
        }
        QStyleOptionViewItem opt(option);
        initStyleOption(&opt, index);
        const int w = opt.fontMetrics.horizontalAdvance(mark) + 8;
        QStyleOptionViewItem textOpt(opt);
        textOpt.rect.setRight(opt.rect.right() - w);
        QStyle *style = opt.widget != nullptr ? opt.widget->style() : QApplication::style();
        // The row itself over the whole width, its text in what is left.
        QStyleOptionViewItem back(opt);
        back.text.clear();
        back.icon = QIcon();
        style->drawControl(QStyle::CE_ItemViewItem, &back, painter, opt.widget);
        textOpt.state &= ~QStyle::State_HasFocus;
        textOpt.backgroundBrush = Qt::NoBrush;
        style->drawControl(QStyle::CE_ItemViewItem, &textOpt, painter, opt.widget);
        painter->save();
        painter->setFont(opt.font);
        const bool selected = opt.state & QStyle::State_Selected;
        painter->setPen(index.data(ShowTreeView::NoteOpenRole).toBool() && !selected
                            ? ShowTreeView::warningColour()
                            : opt.palette.color(selected ? QPalette::HighlightedText : QPalette::Text));
        painter->drawText(QRect(opt.rect.right() - w + 2, opt.rect.top(), w - 4, opt.rect.height()),
                          Qt::AlignRight | Qt::AlignVCenter, mark);
        painter->restore();
    }
};

QString htmlSuffix(const QString &suffix)
{
    return QStringLiteral("<br><br>") + suffix.trimmed().toHtmlEscaped().replace(QLatin1Char('\n'), QStringLiteral("<br>"));
}

void setTipSuffix(QTreeWidgetItem *item, int column, const QString &oldSuffix, const QString &suffix)
{
    QString tip = item->toolTip(column);
    // A rich tooltip (the backwash mark's) takes the line as HTML.
    const bool rich = tip.startsWith(QLatin1String("<qt>"));
    if (!oldSuffix.isEmpty())
    {
        if (rich)
            tip.replace(htmlSuffix(oldSuffix) + QStringLiteral("</qt>"), QStringLiteral("</qt>"));
        else if (tip.endsWith(oldSuffix))
            tip.chop(oldSuffix.length());
    }
    if (!suffix.isEmpty())
    {
        if (rich)
            tip.replace(QStringLiteral("</qt>"), htmlSuffix(suffix) + QStringLiteral("</qt>"));
        else
            tip += suffix;
    }
    item->setToolTip(column, tip);
}
}

void ShowTreeView::setupNotes(QSplitter *pageSplit)
{
    m_notesPane = new ShowNotesPane(m_doc, pageSplit);
    pageSplit->addWidget(m_notesPane);
    pageSplit->setStretchFactor(pageSplit->indexOf(m_notesPane), 2);
    m_library->setItemDelegate(new LibraryNoteDelegate(m_library));
    m_notesPane->setCueRow(m_cueNoteRow);
    connect(m_pages, &QStackedWidget::currentChanged, this, &ShowTreeView::syncCueNoteRow);
    m_notesPane->selectCue = [this](quint32 cueId) { selectNode(cueId); };
    connect(m_notesPane, &ShowNotesPane::allNotesRequested, this, [this]() { showAllNotes(); });
    connect(m_tree, &QTreeWidget::itemSelectionChanged, this, [this]() { syncNotesPane(false); });
    connect(m_library, &QTreeWidget::itemSelectionChanged, this, [this]() { syncNotesPane(true); });
    if (m_st != nullptr)
        connect(m_st, &ShowTreeController::notesChanged, this, &ShowTreeView::applyNoteMarks);
    // After the backwash mark's pass (connected before), which rewrites
    // the flags tooltip of the cues it marks.
    if (m_doc->showReview() != nullptr)
    {
        connect(m_doc->showReview(), &ShowReview::reviewed, this, &ShowTreeView::applyNoteMarks);
        connect(m_doc->showReview(), &ShowReview::acceptancesChanged, this, &ShowTreeView::applyNoteMarks);
    }
}

void ShowTreeView::syncNotesPane(bool fromLibrary)
{
    if (m_notesPane == nullptr)
        return;
    if (fromLibrary)
    {
        // A palette, reusable or group set picked in the Library: its
        // notes. Anything else there leaves the pane on the tree's row.
        QTreeWidgetItem *item = m_library->currentItem();
        NoteKind kind;
        quint32 target;
        if (item != nullptr && item->isSelected() && m_st != nullptr
            && libraryNoteItem(m_st, m_doc, item, &kind, &target))
            m_notesPane->setItem(kind, target);
        syncCueNoteRow();
        return;
    }
    QTreeWidgetItem *item = m_tree->currentItem();
    NoteKind kind;
    quint32 target, cue;
    if (item != nullptr && rowNoteItem(item, &kind, &target, &cue))
        m_notesPane->setItem(kind, target, cue);
    else if (!m_reloading)
        m_notesPane->clearItem();
    syncCueNoteRow();
}

/* The cue's own note is a field of the cue's page: there while the pane is on
   that cue. Anything else's notes (a layer's, a palette's), or several cues
   together, have none. */
void ShowTreeView::syncCueNoteRow()
{
    if (m_notesPane == nullptr)
        return;
    m_notesPane->showCueRow(m_pageCue != invalidId() && m_pages->currentWidget() == m_cuePage
                            && m_notesPane->itemKind() == NoteKind::Cue && m_notesPane->itemTarget() == m_pageCue);
}

void ShowTreeView::applyNoteMarks()
{
    applyNoteMarksIn(nullptr);
}

void ShowTreeView::applyNoteMarksIn(QTreeWidgetItem *root)
{
    if (m_tree == nullptr || m_st == nullptr)
        return;
    // One row: its mark (✎, with the number of open notes) and tooltip line.
    auto mark = [this](QTreeWidgetItem *item, int markColumn, bool noted, NoteKind kind, quint32 target) {
        QString markText, suffix;
        bool open = false;
        if (noted)
        {
            int opened = 0;
            const int all = m_st->noteCount(kind, target, &opened);
            if (all > 0)
            {
                open = opened > 0;
                markText = open ? (opened > 1 ? QStringLiteral("✎ %1").arg(opened) : QStringLiteral("✎"))
                                : QStringLiteral("✎");
                if (const Note *n = m_st->latestNote(kind, target))
                {
                    QStringList meta { ShowNotesPane::whenText(n->when, n->kind) };
                    if (!n->author.isEmpty())
                        meta << n->author;
                    meta << (n->done ? tr("done") : tr("open"));
                    QString text = n->text.isEmpty() ? tr("(snapshot of the view)") : n->text;
                    if (text.length() > 280)
                        text = text.left(279) + QStringLiteral("…");
                    suffix = QStringLiteral("\n\n✎ %1: %2").arg(meta.join(QStringLiteral(" · ")), text);
                    if (all > 1)
                        suffix += QLatin1Char('\n') + (all == 2 ? tr("1 more note in the notes pane")
                                                       : tr("%1 more notes in the notes pane").arg(all - 1));
                }
            }
        }
        const QString oldSuffix = item->data(0, NoteTipRole).toString();
        if (oldSuffix.isEmpty() && suffix.isEmpty() && markText.isEmpty()
            && item->data(markColumn, NoteMarkRole).toString().isEmpty())
            return;
        item->setData(markColumn, NoteMarkRole, markText);
        item->setData(markColumn, NoteOpenRole, open);
        setTipSuffix(item, 0, oldSuffix, suffix);
        if (markColumn != 0)
            setTipSuffix(item, markColumn, oldSuffix, suffix);
        item->setData(0, NoteTipRole, suffix);
    };
    for (QTreeWidgetItem *row : treeRows(root))
    {
        NoteKind kind;
        quint32 target, cue;
        const bool noted = rowNoteItem(row, &kind, &target, &cue);
        mark(row, FlagsCol, noted, kind, target);
    }
    // The Library: a palette, a reusable layer or cue, a group set.
    if (m_library != nullptr)
        for (QTreeWidgetItemIterator it(m_library); *it; ++it)
        {
            NoteKind kind;
            quint32 target;
            const bool noted = libraryNoteItem(m_st, m_doc, *it, &kind, &target);
            mark(*it, 0, noted, kind, target);
        }
}

ShowNotesList *ShowTreeView::showAllNotes()
{
    if (m_notesList == nullptr)
    {
        m_notesList = new ShowNotesList(m_doc, this);
        m_notesList->setWindowFlag(Qt::Window, true);
        m_notesList->jump = [this](const Note &n) {
            switch (n.kind)
            {
                case NoteKind::Layer: selectNode(n.target, n.cue); break;
                case NoteKind::Section:
                    selectNode(n.cue);
                    for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
                        if ((*it)->data(0, KindRole).toInt() == SectionNode && (*it)->data(0, IdRole).toUInt() == n.cue
                            && sectionNoteTarget(n.cue, (*it)->data(0, SectionRole).toString()) == n.target)
                        {
                            m_tree->setCurrentItem(*it);
                            break;
                        }
                    break;
                case NoteKind::Palette: editPalette(n.target); m_notesPane->setItem(NoteKind::Palette, n.target); break;
                case NoteKind::ReusableLayer:
                case NoteKind::ReusableCue:
                case NoteKind::GroupSet:
                    // The Library row, and the pane on it.
                    openLibrary();
                    for (QTreeWidgetItemIterator it(m_library); *it; ++it)
                    {
                        NoteKind k;
                        quint32 t;
                        if (libraryNoteItem(m_st, m_doc, *it, &k, &t) && k == n.kind && t == n.target)
                        {
                            for (QTreeWidgetItem *p = (*it)->parent(); p != nullptr; p = p->parent())
                                p->setExpanded(true);
                            m_library->setCurrentItem(*it);
                            break;
                        }
                    }
                    m_notesPane->setItem(n.kind, n.target);
                    break;
                default: selectNode(n.target); break;
            }
        };
        connect(m_notesList, &QObject::destroyed, this, [this]() { m_notesList = nullptr; });
    }
    m_notesList->refresh();
    m_notesList->show();
    m_notesList->raise();
    return m_notesList;
}
