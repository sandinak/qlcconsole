/*
  Q Light Controller Plus
  tipsdialog.cpp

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

#include <QDialogButtonBox>
#include <QHeaderView>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QLabel>

#include "tipsdialog.h"
#include "tips.h"

TipsDialog::TipsDialog(QWidget *parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("tipsDialog"));
    setWindowTitle(tr("All Tips"));
    QVBoxLayout *lay = new QVBoxLayout(this);

    QLabel *lead = new QLabel(tr("Untick a tip to stop it showing. Tips appear in the footer in Design, "
                                 "never in Operate, each one once."), this);
    lead->setWordWrap(true);
    lay->addWidget(lead);

    m_list = new QTreeWidget(this);
    m_list->setObjectName(QStringLiteral("tipsList"));
    m_list->setRootIsDecorated(false);
    m_list->setHeaderLabels({ tr("Tip"), tr("Levels"), tr("Seen"), QString() });
    m_list->header()->setSectionResizeMode(TipColumn, QHeaderView::Stretch);
    m_list->header()->setSectionResizeMode(LevelsColumn, QHeaderView::ResizeToContents);
    m_list->header()->setSectionResizeMode(SeenColumn, QHeaderView::ResizeToContents);
    m_list->header()->setSectionResizeMode(ShowMeColumn, QHeaderView::ResizeToContents);
    m_list->header()->setStretchLastSection(false);
    lay->addWidget(m_list);

    QDialogButtonBox *box = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);
    lay->addWidget(box);

    fill();
    connect(m_list, &QTreeWidget::itemChanged, this, [](QTreeWidgetItem *item, int column) {
        if (column == TipColumn)
            Tips::instance()->setOff(item->data(TipColumn, Qt::UserRole).toString(),
                                     item->checkState(TipColumn) != Qt::Checked);
    });
    resize(640, 320);
}

void TipsDialog::fill()
{
    const QSignalBlocker block(m_list);
    m_list->clear();
    for (const Tips::Tip &t : Tips::rows())
    {
        QTreeWidgetItem *item = new QTreeWidgetItem(m_list);
        item->setData(TipColumn, Qt::UserRole, t.id);
        item->setText(TipColumn, t.text);
        item->setToolTip(TipColumn, t.text);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(TipColumn, Tips::isOff(t.id) ? Qt::Unchecked : Qt::Checked);
        QStringList levels;
        for (ShowLevel::Level l : t.levels)
            levels << ShowLevel::name(l);
        item->setText(LevelsColumn, levels.join(QStringLiteral(", ")));
        item->setText(SeenColumn, Tips::instance()->isSeen(t.id) ? tr("Seen") : tr("Not yet"));
        QPushButton *show = new QPushButton(tr("Show Me"), m_list);
        show->setObjectName(QStringLiteral("tipsShowMe_") + t.id);
        const QString id = t.id;
        connect(show, &QPushButton::clicked, this, [id]() { Tips::instance()->showMe(id); });
        m_list->setItemWidget(item, ShowMeColumn, show);
    }
}
