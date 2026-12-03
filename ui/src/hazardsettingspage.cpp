/*
  Q Light Controller Plus
  hazardsettingspage.cpp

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

#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QScrollArea>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>

#include "hazardsettingspage.h"
#include "showtreecontroller.h"
#include "flowlayout.h"
#include "fixture.h"
#include "doc.h"

HazardSettingsPage::HazardSettingsPage(Doc *doc, QWidget *parent)
    : QWidget(parent)
    , m_doc(doc)
{
    setObjectName(QStringLiteral("hazardSettingsPage"));
    if (OutputRuleKeeper *k = m_doc->outputRuleKeeper())
        m_plan = k->spotterPlan();

    QVBoxLayout *root = new QVBoxLayout(this);
    QLabel *intro = new QLabel(tr("Who must hold each hazard before it fires. A Burst (flame, CO2, confetti) fires "
                                  "only while every spotter ticked on its row holds; a Running one (haze, a "
                                  "laser) only once every one of them has armed it. The Board operator holds "
                                  "and arms with this computer's keys (Desk Set-Up ▸ Hazards); everyone else "
                                  "from their phone (web access, then /spotter). Saved with the show."), this);
    intro->setObjectName(QStringLiteral("hazardSettingsIntro"));
    intro->setWordWrap(true);
    root->addWidget(intro);

    m_readOnlyLine = new QLabel(tr("Running the show (Operate): spotters change in Design. A change disarms "
                                   "every hazard."), this);
    m_readOnlyLine->setObjectName(QStringLiteral("hazardSettingsReadOnly"));
    m_readOnlyLine->setWordWrap(true);
    m_readOnlyLine->setStyleSheet(QStringLiteral("color: #a06000;"));
    m_readOnlyLine->hide();
    root->addWidget(m_readOnlyLine);

    QHBoxLayout *top = new QHBoxLayout();
    // The spotters: the Board operator and the named people.
    QGroupBox *people = new QGroupBox(tr("Spotters"), this);
    QVBoxLayout *pl = new QVBoxLayout(people);
    m_list = new QListWidget(people);
    m_list->setObjectName(QStringLiteral("hazardSpotterList"));
    m_list->setAccessibleName(tr("The show's spotters"));
    m_list->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
    pl->addWidget(m_list, 1);
    QHBoxLayout *addRow = new QHBoxLayout();
    m_name = new QLineEdit(people);
    m_name->setObjectName(QStringLiteral("hazardSpotterName"));
    m_name->setPlaceholderText(tr("Name (SL pyro, LSO…)"));
    m_name->setAccessibleName(tr("New spotter's name"));
    addRow->addWidget(m_name, 1);
    m_add = new QPushButton(tr("Add"), people);
    m_add->setObjectName(QStringLiteral("hazardSpotterAdd"));
    m_add->setToolTip(tr("Add a spotter with the name typed: they hold from their phone."));
    addRow->addWidget(m_add);
    pl->addLayout(addRow);
    QHBoxLayout *editRow = new QHBoxLayout();
    m_rename = new QPushButton(tr("Rename"), people);
    m_rename->setObjectName(QStringLiteral("hazardSpotterRename"));
    m_rename->setToolTip(tr("Rename the spotter picked: their hazards and their phone stay theirs."));
    m_remove = new QPushButton(tr("Remove"), people);
    m_remove->setObjectName(QStringLiteral("hazardSpotterRemove"));
    m_remove->setToolTip(tr("Take the spotter picked out of the show and off every hazard's list. A hazard "
                            "left with nobody never fires."));
    editRow->addWidget(m_rename);
    editRow->addWidget(m_remove);
    editRow->addStretch(1);
    pl->addLayout(editRow);
    top->addWidget(people, 1);

    // Each hazard and its spotters, as chips.
    QGroupBox *hazards = new QGroupBox(tr("Who holds each hazard"), this);
    QVBoxLayout *hl = new QVBoxLayout(hazards);
    m_noHazards = new QLabel(tr("This show has no hazard yet. Set a fixture's Behaves as to Hazard (Burst or "
                                "Running) in Fixture Properties; it starts on the Board operator."), hazards);
    m_noHazards->setObjectName(QStringLiteral("hazardSettingsNone"));
    m_noHazards->setWordWrap(true);
    hl->addWidget(m_noHazards);
    QScrollArea *scroll = new QScrollArea(hazards);
    scroll->setObjectName(QStringLiteral("hazardRowsScroll"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    m_rowsHost = new QWidget(scroll);
    m_rows = new QGridLayout(m_rowsHost);
    scroll->setWidget(m_rowsHost);
    hl->addWidget(scroll, 1);
    top->addWidget(hazards, 2);
    root->addLayout(top, 3);

    // The cues that fire hazards, and whom each needs (derived, never typed).
    QGroupBox *cues = new QGroupBox(tr("Cues that fire hazards, and whom they need"), this);
    QVBoxLayout *cl = new QVBoxLayout(cues);
    m_cues = new QListWidget(cues);
    m_cues->setObjectName(QStringLiteral("hazardCueNeeds"));
    m_cues->setAccessibleName(tr("Cues that fire hazards and the spotters each needs"));
    m_cues->setSelectionMode(QAbstractItemView::NoSelection);
    m_cues->setMinimumHeight(m_cues->fontMetrics().height() * 4);
    cl->addWidget(m_cues);
    root->addWidget(cues, 1);

    m_problems = new QLabel(this);
    m_problems->setObjectName(QStringLiteral("hazardSettingsProblems"));
    m_problems->setWordWrap(true);
    m_problems->setStyleSheet(QStringLiteral("color: #c62828; font-weight: bold;"));
    root->addWidget(m_problems);
    m_message = new QLabel(this);
    m_message->setObjectName(QStringLiteral("hazardSettingsMessage"));
    m_message->setWordWrap(true);
    m_message->setStyleSheet(QStringLiteral("color: #a06000;"));
    m_message->hide();
    root->addWidget(m_message);

    connect(m_add, &QPushButton::clicked, this, [this]() {
        if (addSpotter(m_name->text()))
            m_name->clear();
    });
    connect(m_name, &QLineEdit::returnPressed, m_add, &QPushButton::click);
    connect(m_name, &QLineEdit::textChanged, this, &HazardSettingsPage::updateButtons);
    connect(m_rename, &QPushButton::clicked, this, [this]() {
        if (QListWidgetItem *item = m_list->currentItem())
            if (item->flags() & Qt::ItemIsEditable)
                m_list->editItem(item);
    });
    connect(m_remove, &QPushButton::clicked, this, [this]() {
        if (QListWidgetItem *item = m_list->currentItem())
            removeSpotter(item->data(Qt::UserRole).toUInt());
    });
    connect(m_list, &QListWidget::currentItemChanged, this, &HazardSettingsPage::updateButtons);
    connect(m_list, &QListWidget::itemChanged, this, [this](QListWidgetItem *item) {
        const quint32 id = item->data(Qt::UserRole).toUInt();
        const QString text = item->text();
        if (id == OutputRuleKeeper::kBoardOperator || text == nameOf(id))
            return;
        /* Once the edit is done with (the list is laid out again, this
           item with it); refused, back to the name it had (said why). */
        QMetaObject::invokeMethod(this, [this, id, text]() {
            if (!renameSpotter(id, text))
                rebuildList();
        }, Qt::QueuedConnection);
    });
    rebuild();
}

bool HazardSettingsPage::changed() const
{
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    if (k == nullptr)
        return false;
    const OutputRuleKeeper::SpotterPlan now = k->spotterPlan();
    return now.people != m_plan.people || now.lists != m_plan.lists;
}

void HazardSettingsPage::setReadOnly(bool readOnly)
{
    m_readOnly = readOnly;
    m_readOnlyLine->setVisible(readOnly);
    m_name->setEnabled(!readOnly);
    m_list->setEditTriggers(readOnly ? QAbstractItemView::NoEditTriggers
                                     : QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
    for (QToolButton *b : std::as_const(m_chips))
        b->setEnabled(!readOnly);
    updateButtons();
}

QString HazardSettingsPage::nameOf(quint32 id) const
{
    return m_plan.nameOf(id);
}

QString HazardSettingsPage::namesOf(const QList<quint32> &ids) const
{
    QStringList names;
    for (quint32 id : ids)
    {
        const QString n = nameOf(id);
        names << (n.isEmpty() ? tr("a spotter no longer in the show") : n);
    }
    if (names.size() <= 1)
        return names.value(0);
    const QString last = names.takeLast();
    return tr("%1 and %2").arg(names.join(QStringLiteral(", ")), last);
}

void HazardSettingsPage::say(const QString &text)
{
    m_message->setText(text);
    m_message->setVisible(!text.isEmpty());
}

bool HazardSettingsPage::addSpotter(const QString &name)
{
    if (m_readOnly)
        return false;
    const QString n = name.simplified();
    if (n.isEmpty())
    {
        say(tr("Type the spotter's name first."));
        return false;
    }
    if (m_plan.people.size() >= OutputRuleKeeper::kMaxSpotters)
    {
        say(tr("A show has at most %1 spotters besides the Board operator.").arg(OutputRuleKeeper::kMaxSpotters));
        return false;
    }
    const quint32 id = m_plan.add(n);
    if (id == OutputRuleKeeper::kNoSpotter)
    {
        say(tr("“%1” is taken: give each spotter their own name.").arg(n));
        return false;
    }
    say(tr("%1 added. Tick them on the hazards they hold.").arg(n));
    rebuild();
    for (int i = 0; i < m_list->count(); ++i)
        if (m_list->item(i)->data(Qt::UserRole).toUInt() == id)
            m_list->setCurrentRow(i);
    return true;
}

bool HazardSettingsPage::renameSpotter(quint32 id, const QString &name)
{
    if (m_readOnly)
        return false;
    const int i = m_plan.indexOf(id);
    if (i < 0)
        return false;
    const QString n = name.simplified();
    if (n.isEmpty() || n.compare(OutputRuleKeeper::boardOperatorName(), Qt::CaseInsensitive) == 0)
    {
        say(tr("A spotter needs a name of their own."));
        return false;
    }
    for (const OutputRuleKeeper::Spotter &p : std::as_const(m_plan.people))
        if (p.id != id && p.name.compare(n, Qt::CaseInsensitive) == 0)
        {
            say(tr("“%1” is taken: give each spotter their own name.").arg(n));
            return false;
        }
    const QString was = m_plan.people.at(i).name;
    m_plan.people[i].name = n;
    say(tr("%1 is now %2: their hazards and phone stay theirs.").arg(was, n));
    rebuild();
    return true;
}

void HazardSettingsPage::removeSpotter(quint32 id)
{
    if (m_readOnly || id == OutputRuleKeeper::kBoardOperator)
        return;
    const int i = m_plan.indexOf(id);
    if (i < 0)
        return;
    const QString name = m_plan.people.at(i).name;
    m_plan.people.removeAt(i);
    QStringList alone;
    for (auto it = m_plan.lists.begin(); it != m_plan.lists.end(); ++it)
        if (it.value().removeAll(id) > 0 && it.value().isEmpty())
            if (const Fixture *fx = m_doc->fixture(it.key()))
                alone << fx->name();
    say(alone.isEmpty() ? tr("%1 removed.").arg(name)
                        : tr("%1 removed: %2 now has no spotter and never fires until you tick someone.")
                              .arg(name, alone.join(QStringLiteral(", "))));
    rebuild();
}

void HazardSettingsPage::setOnList(quint32 fixtureId, quint32 id, bool on)
{
    if (m_readOnly)
        return;
    QList<quint32> list = m_plan.listOf(fixtureId);
    if (on && !list.contains(id))
        list << id;
    else if (!on)
        list.removeAll(id);
    // In the show's order: the Board operator first, then the people.
    QList<quint32> ordered;
    if (list.contains(OutputRuleKeeper::kBoardOperator))
        ordered << OutputRuleKeeper::kBoardOperator;
    for (const OutputRuleKeeper::Spotter &p : std::as_const(m_plan.people))
        if (list.contains(p.id))
            ordered << p.id;
    for (quint32 s : std::as_const(list))
        if (!ordered.contains(s))
            ordered << s;
    if (ordered == QList<quint32>({ OutputRuleKeeper::kBoardOperator }))
        m_plan.lists.remove(fixtureId);
    else
        m_plan.lists.insert(fixtureId, ordered);
    rebuild();
}

QToolButton *HazardSettingsPage::chip(quint32 fixtureId, quint32 id) const
{
    return m_chips.value(qMakePair(fixtureId, id), nullptr);
}

QLabel *HazardSettingsPage::needsLabel(quint32 fixtureId) const
{
    return m_needs.value(fixtureId, nullptr);
}

void HazardSettingsPage::rebuild()
{
    rebuildList();
    rebuildRows();
    rebuildCues();
    updateButtons();
}

void HazardSettingsPage::rebuildList()
{
    const quint32 current = m_list->currentItem() != nullptr ? m_list->currentItem()->data(Qt::UserRole).toUInt()
                                                             : OutputRuleKeeper::kNoSpotter;
    const QSignalBlocker block(m_list);
    m_list->clear();
    QListWidgetItem *board = new QListWidgetItem(tr("%1 — this computer's Hazard hold, arm and kill keys")
                                                     .arg(OutputRuleKeeper::boardOperatorName()));
    board->setData(Qt::UserRole, OutputRuleKeeper::kBoardOperator);
    board->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    board->setToolTip(tr("Built in: whoever runs this computer. Holds with its Hazard hold key and arms with "
                         "its Hazard arm key (Desk Set-Up ▸ Hazards). Cannot be renamed or removed."));
    m_list->addItem(board);
    for (int i = 0; i < m_plan.people.size(); ++i)
    {
        const OutputRuleKeeper::Spotter &p = m_plan.people.at(i);
        QListWidgetItem *item = new QListWidgetItem(p.name);
        item->setData(Qt::UserRole, p.id);
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable);
        item->setToolTip(i < OutputRuleKeeper::kMaxSpotters
                             ? tr("Holds and arms from their phone. Double-click to rename.")
                             : tr("No hold: a show has at most %1 spotters besides the Board operator, so "
                                  "their hazards never fire. Remove one above.").arg(OutputRuleKeeper::kMaxSpotters));
        m_list->addItem(item);
        if (p.id == current)
            m_list->setCurrentItem(item);
    }
    if (m_list->currentItem() == nullptr && current == OutputRuleKeeper::kBoardOperator)
        m_list->setCurrentItem(board);
}

void HazardSettingsPage::rebuildRows()
{
    // A new host each time: the old rows (and their chips) go with it.
    QScrollArea *scroll = findChild<QScrollArea *>(QStringLiteral("hazardRowsScroll"));
    m_chips.clear();
    m_needs.clear();
    m_rowsHost = new QWidget();
    m_rowsHost->setObjectName(QStringLiteral("hazardRows"));
    m_rows = new QGridLayout(m_rowsHost);
    m_rows->setColumnStretch(1, 1);
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const QList<quint32> hazards = k != nullptr ? k->hazards() : QList<quint32>();
    QList<quint32> everyone { OutputRuleKeeper::kBoardOperator };
    for (const OutputRuleKeeper::Spotter &p : std::as_const(m_plan.people))
        everyone << p.id;
    int row = 0;
    for (quint32 fid : hazards)
    {
        const Fixture *fx = m_doc->fixture(fid);
        if (fx == nullptr)
            continue;
        const bool burst = k->isBurstHazard(fid);
        QWidget *head = new QWidget(m_rowsHost);
        QVBoxLayout *hv = new QVBoxLayout(head);
        hv->setContentsMargins(0, 0, 0, 0);
        QLabel *name = new QLabel(QStringLiteral("<b>%1</b> · %2").arg(fx->name().toHtmlEscaped(),
                                                                      burst ? tr("Burst") : tr("Running")),
                                  head);
        name->setTextFormat(Qt::RichText);
        hv->addWidget(name);
        const QList<quint32> list = m_plan.listOf(fid);
        QLabel *needs = new QLabel(head);
        needs->setObjectName(QStringLiteral("hazardNeeds%1").arg(fid));
        needs->setWordWrap(true);
        if (list.isEmpty())
        {
            needs->setText(tr("No spotter: never fires"));
            needs->setStyleSheet(QStringLiteral("color: #c62828; font-weight: bold;"));
        }
        else
            needs->setText(burst ? tr("Fires while all hold: %1").arg(namesOf(list))
                                 : tr("On once all have armed: %1").arg(namesOf(list)));
        hv->addWidget(needs);
        m_needs.insert(fid, needs);
        m_rows->addWidget(head, row, 0, Qt::AlignTop);

        QWidget *chips = new QWidget(m_rowsHost);
        FlowLayout *flow = new FlowLayout(chips, 0);
        for (quint32 s : std::as_const(everyone))
        {
            const QString who = nameOf(s);
            const bool on = list.contains(s);
            QToolButton *b = new QToolButton(chips);
            b->setObjectName(QStringLiteral("hazardChip_%1_%2").arg(fid).arg(s));
            b->setCheckable(true);
            b->setChecked(on);
            // The word says it, never the colour alone.
            b->setText(on ? QStringLiteral("✓ %1").arg(who) : who);
            b->setAccessibleName(tr("%1 on %2's list").arg(who, fx->name()));
            b->setToolTip(on ? tr("%1 must %2 %3. Click to take them off its list.")
                                   .arg(who, burst ? tr("hold") : tr("arm"), fx->name())
                             : tr("Click: %1 must %2 %3 too.").arg(who, burst ? tr("hold") : tr("arm"), fx->name()));
            b->setStyleSheet(on ? QStringLiteral("QToolButton { border: 2px solid #43a047; border-radius: 10px; "
                                                 "padding: 2px 8px; font-weight: bold; }")
                                : QStringLiteral("QToolButton { border: 1px dashed #8a8a8a; border-radius: 10px; "
                                                 "padding: 2px 8px; }"));
            b->setEnabled(!m_readOnly);
            connect(b, &QToolButton::toggled, this, [this, fid, s](bool checked) {
                // Laid out again once this chip is done with (it is deleted).
                QMetaObject::invokeMethod(this, [this, fid, s, checked]() { setOnList(fid, s, checked); },
                                          Qt::QueuedConnection);
            });
            flow->addWidget(b);
            m_chips.insert(qMakePair(fid, s), b);
        }
        m_rows->addWidget(chips, row, 1);
        ++row;
    }
    m_rows->setRowStretch(row, 1);
    m_noHazards->setVisible(row == 0);
    if (scroll != nullptr)
        scroll->setWidget(m_rowsHost);      // the old host deleted
}

void HazardSettingsPage::rebuildCues()
{
    m_cues->clear();
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    ShowTreeController *st = m_doc->showTree();
    QStringList problems;
    if (k != nullptr && st != nullptr)
    {
        const QList<quint32> hazards = k->hazards();
        for (const ShowTree::Production &p : st->productions())
            for (const ShowTree::CueList &l : p.lists)
            {
                if (l.looks)
                    continue;
                for (int i = 0; i < l.cues.size(); ++i)
                {
                    const QHash<quint32, QByteArray> levels = st->cueLevels(l.cues.at(i).id);
                    QStringList fires;
                    QList<quint32> need;
                    bool never = false;
                    for (quint32 fid : hazards)
                    {
                        const QByteArray v = levels.value(fid);
                        if (!std::any_of(v.cbegin(), v.cend(), [](char ch) { return ch != 0; }))
                            continue;
                        if (const Fixture *fx = m_doc->fixture(fid))
                            fires << fx->name();
                        const QList<quint32> list = m_plan.listOf(fid);
                        never = never || list.isEmpty();
                        for (quint32 s : list)
                            if (!need.contains(s))
                                need << s;
                    }
                    if (fires.isEmpty())
                        continue;
                    // In the show's order: the Board operator, then the people.
                    QList<quint32> ordered;
                    if (need.contains(OutputRuleKeeper::kBoardOperator))
                        ordered << OutputRuleKeeper::kBoardOperator;
                    for (const OutputRuleKeeper::Spotter &sp : std::as_const(m_plan.people))
                        if (need.contains(sp.id))
                            ordered << sp.id;
                    QString text = tr("%1 — %2 — needs %3").arg(st->cueLabel(l, i), fires.join(QStringLiteral(", ")),
                                                                ordered.isEmpty() ? tr("nobody") : namesOf(ordered));
                    if (never)
                        text += tr(" (one never fires: no spotter)");
                    QListWidgetItem *item = new QListWidgetItem(text, m_cues);
                    item->setData(Qt::UserRole, l.cues.at(i).id);
                }
            }
        for (quint32 fid : hazards)
            if (m_plan.listOf(fid).isEmpty())
                if (const Fixture *fx = m_doc->fixture(fid))
                    problems << tr("%1 has no spotter: it never fires.").arg(fx->name());
    }
    for (int i = OutputRuleKeeper::kMaxSpotters; i < m_plan.people.size(); ++i)
        problems << tr("%1 has no hold (a show has at most %2 spotters): their hazards never fire.")
                        .arg(m_plan.people.at(i).name).arg(OutputRuleKeeper::kMaxSpotters);
    if (m_cues->count() == 0)
    {
        QListWidgetItem *none = new QListWidgetItem(tr("No cue fires a hazard yet."), m_cues);
        none->setFlags(Qt::ItemIsEnabled);
    }
    m_problems->setText(problems.join(QLatin1Char(' ')));
    m_problems->setVisible(!problems.isEmpty());
}

void HazardSettingsPage::updateButtons()
{
    const QListWidgetItem *item = m_list->currentItem();
    const bool person = item != nullptr && item->data(Qt::UserRole).toUInt() != OutputRuleKeeper::kBoardOperator;
    m_add->setEnabled(!m_readOnly && !m_name->text().simplified().isEmpty());
    m_rename->setEnabled(!m_readOnly && person);
    m_remove->setEnabled(!m_readOnly && person);
}
