/*
  Q Light Controller Plus
  cuechooser.cpp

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

#include <QTreeWidgetItemIterator>
#include <QDialogButtonBox>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QPushButton>
#include <QLineEdit>
#include <QKeyEvent>
#include <QLabel>

#include "showtreecontroller.h"
#include "showtreeview.h"
#include "cuechooser.h"
#include "treefold.h"
#include "doc.h"

static const int kCueRole = Qt::UserRole;
/** What the search looks in: the cue's number and name, or a heading's name. */
static const int kTextRole = Qt::UserRole + 1;

/* The lists whose cues a layer can go in. */
static bool isCueList(const ShowTree::CueList &list)
{
    return !list.looks && list.subOf == ShowTree::invalidId();
}

CueChooser::CueChooser(Doc *doc, const QString &what, QWidget *parent)
    : QDialog(parent)
    , m_search(new QLineEdit(this))
    , m_tree(new QTreeWidget(this))
    , m_buttons(new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this))
{
    setWindowTitle(tr("Choose a Cue"));
    QVBoxLayout *lay = new QVBoxLayout(this);
    QLabel *about = new QLabel(tr("New layer on %1 in:").arg(what), this);
    about->setWordWrap(true);
    lay->addWidget(about);
    m_search->setObjectName(QStringLiteral("cueChooserSearch"));
    m_search->setPlaceholderText(tr("Cue number or part of a name"));
    m_search->setAccessibleName(tr("Find a cue"));
    m_search->setClearButtonEnabled(true);
    m_search->installEventFilter(this);
    QHBoxLayout *top = new QHBoxLayout;
    top->addWidget(m_search, 1);
    top->addWidget(new TreeFoldButtons(m_tree, this));
    lay->addLayout(top);
    m_tree->setObjectName(QStringLiteral("cueChooserTree"));
    m_tree->setHeaderHidden(true);
    m_tree->setAccessibleName(tr("Cues"));
    lay->addWidget(m_tree, 1);
    lay->addWidget(m_buttons);
    m_buttons->button(QDialogButtonBox::Ok)->setText(tr("Add Layer"));
    resize(420, 480);

    connect(m_buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(m_buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_search, &QLineEdit::textChanged, this, &CueChooser::narrow);
    connect(m_tree, &QTreeWidget::itemSelectionChanged, this, [this]() {
        m_buttons->button(QDialogButtonBox::Ok)->setEnabled(cueId() != ShowTree::invalidId());
    });
    connect(m_tree, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *row) {
        if (row->data(0, kCueRole).isValid())
            accept();
    });
    m_buttons->button(QDialogButtonBox::Ok)->setEnabled(false);
    fill(doc);
    m_search->setFocus();
}

quint32 CueChooser::choose(Doc *doc, const QString &what, QWidget *parent)
{
    CueChooser dlg(doc, what, parent);
    return dlg.exec() == QDialog::Accepted ? dlg.cueId() : ShowTree::invalidId();
}

int CueChooser::cueCount(const Doc *doc)
{
    int n = 0;
    if (doc != nullptr && doc->showTree() != nullptr)
        for (const ShowTree::Production &p : doc->showTree()->productions())
            for (const ShowTree::CueList &l : p.lists)
                if (isCueList(l))
                    n += int(l.cues.size());
    return n;
}

quint32 CueChooser::cueId() const
{
    const QList<QTreeWidgetItem *> picked = m_tree->selectedItems();
    if (picked.isEmpty() || !picked.first()->data(0, kCueRole).isValid())
        return ShowTree::invalidId();
    return picked.first()->data(0, kCueRole).toUInt();
}

void CueChooser::fill(Doc *doc)
{
    const ShowTreeController *st = doc != nullptr ? doc->showTree() : nullptr;
    if (st == nullptr)
        return;
    // The cue the Show Tree is on: where the list opens.
    const ShowTreeView *view = ShowTreeView::instance();
    const quint32 now = view != nullptr ? view->currentCueId() : ShowTree::invalidId();
    QTreeWidgetItem *start = nullptr;

    auto heading = [](QTreeWidgetItem *row, const QString &text) {
        row->setText(0, text);
        row->setData(0, kTextRole, text);
        row->setFlags(Qt::ItemIsEnabled);       // opened, never the answer
        return row;
    };
    for (const ShowTree::Production &p : st->productions())
    {
        QList<const ShowTree::CueList *> lists;
        for (const ShowTree::CueList &l : p.lists)
            if (isCueList(l) && !l.cues.isEmpty())
                lists << &l;
        if (lists.isEmpty())
            continue;
        QTreeWidgetItem *production = heading(new QTreeWidgetItem(m_tree), p.name);
        for (const ShowTree::CueList *l : std::as_const(lists))
        {
            // One list is the production: no row of its own to open.
            QTreeWidgetItem *in = lists.size() == 1 ? production : heading(new QTreeWidgetItem(production), l->name);
            const QList<ShowTree::Section> sections = st->sections(l->id);
            QHash<int, QTreeWidgetItem *> songs;
            for (int i = 0; i < l->cues.size(); ++i)
            {
                QTreeWidgetItem *under = in;
                const int song = ShowTree::sectionOfIndex(sections, i);
                if (song >= 0)
                {
                    if (!songs.contains(song))
                        songs.insert(song, heading(new QTreeWidgetItem(in), ShowTree::sectionTitle(sections.at(song))));
                    under = songs.value(song);
                }
                QTreeWidgetItem *row = new QTreeWidgetItem(under);
                row->setText(0, st->cueLabel(*l, i));
                row->setData(0, kTextRole, row->text(0));
                row->setData(0, kCueRole, l->cues.at(i).id);
                if (l->cues.at(i).id == now)
                    start = row;
            }
        }
    }
    // Open to the one the Show Tree is on, else to the songs.
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
        m_tree->topLevelItem(i)->setExpanded(true);
    if (start != nullptr)
    {
        m_tree->setCurrentItem(start);
        m_tree->scrollToItem(start, QAbstractItemView::PositionAtCenter);
    }
}

QList<QTreeWidgetItem *> CueChooser::cueRows() const
{
    QList<QTreeWidgetItem *> out;
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
        if ((*it)->data(0, kCueRole).isValid() && !(*it)->isHidden())
            out << *it;
    return out;
}

void CueChooser::narrow(const QString &text)
{
    const QString want = text.simplified();
    /* A row shows when it matches, when something in it does, or when it is
       in a heading that does ("Finale" shows the song's cues). */
    std::function<bool(QTreeWidgetItem *, bool)> show = [&](QTreeWidgetItem *row, bool all) {
        const bool own = all || want.isEmpty() || row->data(0, kTextRole).toString().contains(want, Qt::CaseInsensitive);
        bool any = own && row->data(0, kCueRole).isValid();
        for (int i = 0; i < row->childCount(); ++i)
            any = show(row->child(i), own && !want.isEmpty()) || any;
        row->setHidden(!any && !want.isEmpty());
        if (row->childCount() > 0 && !want.isEmpty())
            row->setExpanded(any);
        return any;
    };
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
        show(m_tree->topLevelItem(i), false);
    if (want.isEmpty())
        return;
    // The best of them picked: the cue with that number, else the first.
    const QList<QTreeWidgetItem *> rows = cueRows();
    QTreeWidgetItem *best = rows.isEmpty() ? nullptr : rows.first();
    for (QTreeWidgetItem *row : rows)
    {
        const QString label = row->text(0);
        if (label.compare(want, Qt::CaseInsensitive) == 0
            || label.startsWith(want + QLatin1Char(' '), Qt::CaseInsensitive))
        {
            best = row;
            break;
        }
    }
    m_tree->setCurrentItem(best);
    if (best == nullptr)
        m_tree->clearSelection();
    else
        m_tree->scrollToItem(best);
}

void CueChooser::moveBy(int step)
{
    const QList<QTreeWidgetItem *> rows = cueRows();
    if (rows.isEmpty())
        return;
    const int at = int(rows.indexOf(m_tree->currentItem()));
    const int to = at < 0 ? 0 : qBound(0, at + step, int(rows.size()) - 1);
    m_tree->setCurrentItem(rows.at(to));
    m_tree->scrollToItem(rows.at(to));
}

bool CueChooser::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_search && event->type() == QEvent::KeyPress)
    {
        const int key = static_cast<QKeyEvent *>(event)->key();
        if (key == Qt::Key_Down || key == Qt::Key_Up)
        {
            moveBy(key == Qt::Key_Down ? 1 : -1);
            return true;
        }
    }
    return QDialog::eventFilter(watched, event);
}
