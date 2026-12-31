/*
  Q Light Controller Plus - qlcconsole
  showstatusdialog.cpp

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

#include <QListWidget>
#include <QScrollBar>
#include <QStyle>
#include <QDialogButtonBox>
#include <QTreeWidget>
#include <QPushButton>
#include "showfeatures.h"
#include <QVBoxLayout>
#include <QLabel>
#include <QSet>
#include <QMap>

#include "showstatusdialog.h"
#include "messagelog.h"
#include "showstatus.h"
#include "showreview.h"
#include "showreviewpanel.h"
#include "wrappedrow.h"
#include "treefold.h"

namespace
{
    enum Roles
    {
        KeyRole = Qt::UserRole,     ///< the entry a row belongs to
        DataRole,                   ///< an item row's ShowStatus::Entry::itemData
        IsItemRole,                 ///< true on an item row (not summary or detail)
        PartRole                    ///< on a part's row: which part of which entry
    };
}

ShowStatusDialog::ShowStatusDialog(QWidget *parent)
    : QDialog(parent)
{
    setProperty("helpTopic", QStringLiteral("other-improvements.md#readiness-footer"));
    setWindowTitle(tr("Show readiness"));
    QVBoxLayout *lay = new QVBoxLayout(this);

    // An actual list, not a wall of prose: one top-level row per registered
    // source (its summary, bold), the one-sentence detail as an italic
    // child, then each individually affected thing (a universe, say) as its
    // own row underneath -- so "which ones, specifically" is a glance
    // rather than a re-read of a paragraph.
    m_tree = new QTreeWidget(this);
    m_tree->setHeaderHidden(true);
    m_tree->setColumnCount(1);
    m_tree->setSelectionMode(QAbstractItemView::ExtendedSelection);
    WrappedRow::on(m_tree, 0);          // the advice is a sentence: all of it, at any width
    lay->addWidget(m_tree);
    TreeFoldButtons::above(m_tree);

    m_hint = new QLabel(tr("Select rows (shift-click for a range) and fix them, "
                              "or double-click one."), this);
    m_hint->setStyleSheet("QLabel { color: #909090; }");
    lay->addWidget(m_hint);

    m_messagesBox = new QWidget(this);
    QVBoxLayout *recent = new QVBoxLayout(m_messagesBox);
    recent->setContentsMargins(0, 0, 0, 0);
    recent->addWidget(new QLabel(tr("<b>Recent messages</b>, newest first"), m_messagesBox));
    m_messages = new QListWidget(m_messagesBox);
    m_messages->setObjectName(QStringLiteral("recentMessages"));
    m_messages->setAccessibleName(tr("Recent messages, newest first"));
    m_messages->setWordWrap(true);
    m_messages->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_messages->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    recent->addWidget(m_messages);
    lay->addWidget(m_messagesBox, 1);

    m_box = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(m_box, &QDialogButtonBox::rejected, this, &QDialog::reject);
    // The design problems are Show Review's too (folded in by catalog id):
    // the whole review, with acceptance, is one click away.
    if (ShowReviewPanel::canOpenShared() && ShowFeatures::isOn(ShowFeatures::Review))   // Q293
    {
        QPushButton *review = m_box->addButton(tr("Show Review…"), QDialogButtonBox::ActionRole);
        review->setObjectName(QStringLiteral("showStatusReview"));
        review->setToolTip(tr("Everything Show Review finds in the show's design, with the place to "
                              "fix each and a way to accept what's on purpose"));
        connect(review, &QPushButton::clicked, this, [this]() {
            ShowReviewPanel::openShared();
            accept();
        });
    }
    lay->addWidget(m_box);

    connect(m_tree, &QTreeWidget::itemSelectionChanged, this, &ShowStatusDialog::updateActionButton);
    connect(m_tree, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *item) {
        if (item == nullptr || !item->data(0, IsItemRole).toBool())
            return;
        m_tree->clearSelection();
        item->setSelected(true);
        runAction(0);
    });
    // Fixing one thing changes the list: follow it.
    connect(ShowStatus::instance(), &ShowStatus::changed, this, &ShowStatusDialog::rebuild);

    connect(MessageLog::instance(), &MessageLog::changed, this, &ShowStatusDialog::rebuildMessages);

    rebuildMessages();
    rebuild();
    resize(560, m_messagesBox->isHidden() ? 400 : 560);
}

void ShowStatusDialog::rebuildMessages()
{
    const QList<MessageLog::Entry> entries = MessageLog::instance()->entries();
    m_messagesBox->setVisible(!entries.isEmpty());
    const QIcon warn = style()->standardIcon(QStyle::SP_MessageBoxWarning, nullptr, this);
    const int at = m_messages->verticalScrollBar()->value();
    m_messages->clear();
    for (int i = entries.size() - 1; i >= 0; --i)
    {
        const MessageLog::Entry &e = entries.at(i);
        QListWidgetItem *item = new QListWidgetItem(MessageLog::line(e), m_messages);
        if (e.problem)
        {
            item->setIcon(warn);
            item->setData(Qt::AccessibleTextRole, tr("Problem: %1").arg(MessageLog::line(e)));
        }
    }
    m_messages->verticalScrollBar()->setValue(at);
}

void ShowStatusDialog::rebuild()
{
    // What was selected, to select again where it is still listed.
    QSet<QString> wasSelected;
    foreach (QTreeWidgetItem *it, m_tree->selectedItems())
        wasSelected.insert(it->data(0, KeyRole).toString() + QLatin1Char('\n')
                           + it->data(0, DataRole).toString() + QLatin1Char('\n')
                           + it->text(0));

    // What counts first; one marked Not a Problem under it, and it says so.
    QList<ShowStatus::Entry> entries, answered;
    for (const ShowStatus::Entry &e : ShowStatus::instance()->allEntries())
        (ShowStatus::instance()->isAccepted(e) ? answered : entries) << e;
    const int counting = entries.count();
    entries << answered;
    if (entries.isEmpty() && isVisible() && m_messagesBox->isHidden())
    {
        accept();                   // nothing left to fix
        return;
    }
    // Opened for the messages alone: no empty list above them.
    m_tree->setVisible(!entries.isEmpty() || m_messagesBox->isHidden());
    m_hint->setVisible(m_tree->isVisibleTo(this));

    m_tree->blockSignals(true);
    const QSet<QString> shut = TreeFold::closed(m_tree);        // stay closed
    QSet<QString> opened;                                       // ...and the parts that were opened, open
    for (QTreeWidgetItemIterator was(m_tree); *was; ++was)
        if ((*was)->isExpanded() && !(*was)->data(0, PartRole).toString().isEmpty())
            opened.insert((*was)->data(0, PartRole).toString());
    m_tree->clear();
    for (int at = 0; at < entries.count(); ++at)
    {
        const ShowStatus::Entry &e = entries.at(at);
        const bool accepted = at >= counting;
        const bool actionable = !ShowStatus::instance()->actionLabel(e.key).isEmpty();
        QTreeWidgetItem *top = new QTreeWidgetItem(m_tree);
        top->setText(0, e.summary.isEmpty() ? e.key : e.summary);
        // A design problem shows its Show Review id (SHOW_REVIEW.md 2.1).
        const QString checkId = ShowReview::footerCheckId(e.key);
        if (!checkId.isEmpty())
        {
            top->setText(0, QStringLiteral("%1 · %2").arg(checkId, top->text(0)));
            top->setToolTip(0, tr("A design problem: Show Review lists it as %1.").arg(checkId));
        }
        if (accepted)
        {
            top->setText(0, tr("Not a Problem · %1").arg(top->text(0)));
            top->setToolTip(0, tr("Marked Not a Problem in Show Review (%1), so it doesn't count as not ready. "
                                  "To count it again: Show Review, the Not a Problem filter, Reopen.").arg(checkId));
        }
        top->setData(0, KeyRole, e.key);
        QFont boldFont = top->font(0);
        boldFont.setBold(!accepted);
        top->setFont(0, boldFont);
        if (!actionable)
            top->setFlags(top->flags() & ~Qt::ItemIsSelectable);

        if (e.detail.isEmpty() == false)
        {
            QTreeWidgetItem *d = new QTreeWidgetItem(top);
            d->setText(0, e.detail);
            d->setToolTip(0, e.detail);             // the whole of a long line
            QFont italicFont = d->font(0);
            italicFont.setItalic(true);
            d->setFont(0, italicFont);
            d->setFlags(d->flags() & ~Qt::ItemIsSelectable);
        }
        QMap<QString, QTreeWidgetItem *> groups;
        for (int i = 0; i < e.items.size(); ++i)
        {
            // Under its heading, if it has one ("Local", "Included").
            QTreeWidgetItem *under = top;
            const QString group = e.itemGroups.value(i);
            if (!group.isEmpty())
            {
                under = groups.value(group);
                if (under == nullptr)
                {
                    under = new QTreeWidgetItem(top, QStringList(group));
                    under->setData(0, KeyRole, e.key);
                    if (!actionable)
                        under->setFlags(under->flags() & ~Qt::ItemIsSelectable);
                    under->setExpanded(true);
                    groups.insert(group, under);
                }
            }
            QTreeWidgetItem *row = new QTreeWidgetItem(under, QStringList(e.items.at(i)));
            row->setToolTip(0, e.items.at(i));      // the whole of a long line
            row->setData(0, KeyRole, e.key);
            row->setData(0, DataRole, e.itemData.value(i));
            row->setData(0, IsItemRole, true);
            if (!actionable)
                row->setFlags(row->flags() & ~Qt::ItemIsSelectable);
        }
        /* What it explains, each shut under how many there are: with the
           cause gone they are, too, and what isn't is listed by itself. */
        for (const ShowStatus::Part &p : e.parts)
        {
            const bool fixable = !ShowStatus::instance()->actionLabel(p.key).isEmpty();
            QTreeWidgetItem *under = new QTreeWidgetItem(top, QStringList(p.title));
            under->setData(0, KeyRole, p.key);
            under->setData(0, PartRole, e.key + QLatin1Char('\n') + p.key);
            if (!fixable)
                under->setFlags(under->flags() & ~Qt::ItemIsSelectable);
            for (int i = 0; i < p.items.size(); ++i)
            {
                QTreeWidgetItem *row = new QTreeWidgetItem(under, QStringList(p.items.at(i)));
                row->setToolTip(0, p.items.at(i));
                row->setData(0, KeyRole, p.key);
                row->setData(0, DataRole, p.itemData.value(i));
                row->setData(0, IsItemRole, true);
                if (!fixable)
                    row->setFlags(row->flags() & ~Qt::ItemIsSelectable);
            }
        }
        top->setExpanded(!accepted);
        foreach (QTreeWidgetItem *g, groups)
            g->setExpanded(true);
    }
    TreeFold::closeAgain(m_tree, shut);
    foreach (const QString &part, opened)       // its name has the count, which changes
        for (QTreeWidgetItemIterator p(m_tree); *p; ++p)
            if ((*p)->data(0, PartRole).toString() == part)
                (*p)->setExpanded(true);

    QTreeWidgetItemIterator it(m_tree);
    while (*it)
    {
        const QString id = (*it)->data(0, KeyRole).toString() + QLatin1Char('\n')
                           + (*it)->data(0, DataRole).toString() + QLatin1Char('\n')
                           + (*it)->text(0);
        if (wasSelected.contains(id))
            (*it)->setSelected(true);
        ++it;
    }
    m_tree->blockSignals(false);
    updateActionButton();
}

QString ShowStatusDialog::selectionKey(QVariantList *items) const
{
    QString key;
    QVariantList data;
    QSet<QTreeWidgetItem *> taken;
    foreach (QTreeWidgetItem *it, m_tree->selectedItems())
    {
        const QString k = it->data(0, KeyRole).toString();
        if (k.isEmpty())
            continue;
        if (!key.isEmpty() && k != key)
            return QString();           // spans two problems: no one fix
        key = k;
        // An entry's own row, or a heading, stands for all the items under
        // it, but not for what it explains that has a fix of its own.
        QList<QTreeWidgetItem *> rows;
        if (it->data(0, IsItemRole).toBool())
            rows << it;
        else
        {
            QList<QTreeWidgetItem *> todo;
            for (int c = 0; c < it->childCount(); ++c)
                todo << it->child(c);
            while (!todo.isEmpty())
            {
                QTreeWidgetItem *x = todo.takeFirst();
                if (x->data(0, IsItemRole).toBool() && x->data(0, KeyRole).toString() == k)
                    rows << x;
                for (int c = 0; c < x->childCount(); ++c)
                    todo << x->child(c);
            }
        }
        foreach (QTreeWidgetItem *row, rows)
            if (!taken.contains(row))
            {
                taken.insert(row);
                data << row->data(0, DataRole);
            }
    }
    if (key.isEmpty() || data.isEmpty() || ShowStatus::instance()->actionLabel(key).isEmpty())
        return QString();
    if (items != nullptr)
        *items = data;
    return key;
}

void ShowStatusDialog::updateActionButton()
{
    QVariantList items;
    const QString key = selectionKey(&items);
    QStringList labels = key.isEmpty() ? QStringList() : ShowStatus::instance()->actionLabels(key);
    bool offered = !labels.isEmpty();
    if (labels.isEmpty())
    {
        // Still shows that fixes are on offer, greyed until something is picked.
        foreach (const ShowStatus::Entry &e, ShowStatus::instance()->allEntries())
            if (!ShowStatus::instance()->actionLabel(e.key).isEmpty())
            {
                labels << tr("Fix…");
                break;
            }
    }
    while (m_actions.size() < labels.size())
    {
        const int index = m_actions.size();
        QPushButton *b = m_box->addButton(QString(), QDialogButtonBox::ActionRole);
        connect(b, &QPushButton::clicked, this, [this, index]() { runAction(index); });
        m_actions << b;
    }
    for (int i = 0; i < m_actions.size(); ++i)
    {
        QPushButton *b = m_actions.at(i);
        if (i >= labels.size())
        {
            b->setVisible(false);
            continue;
        }
        QString label = labels.at(i);
        if (offered && items.size() > 1)
            label += QString(" (%1)").arg(items.size());
        b->setText(label);
        b->setVisible(true);
        b->setEnabled(offered);
        b->setToolTip(offered ? QString() : tr("Pick a problem in the list to fix it."));
    }
}

void ShowStatusDialog::runAction(int index)
{
    QVariantList items;
    const QString key = selectionKey(&items);
    if (key.isEmpty())
        return;
    ShowStatus::instance()->runAction(key, this, items, index);
}
