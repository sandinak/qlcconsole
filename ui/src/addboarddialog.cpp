/*
  Q Light Controller Plus
  addboarddialog.cpp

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
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

#include "addboarddialog.h"
#include "surfaceautopatch.h"
#include "surfacelayout.h"
#include "surfacesetup.h"
#include "doc.h"

AddBoardDialog::AddBoardDialog(Doc *doc, QWidget *parent)
    : QDialog(parent)
    , m_list(new QListWidget(this))
{
    setObjectName(QStringLiteral("addBoardDialog"));
    setWindowTitle(tr("Add a Board"));
    setProperty("helpTopic", QStringLiteral("control-surfaces.md#a-board-that-is-not-here"));
    QVBoxLayout *lay = new QVBoxLayout(this);
    QLabel *what = new QLabel(tr("Pick the kind of board. It is drawn at once, so you can give its keys their jobs "
                                 "without having it here. When one is plugged in, it is this board."), this);
    what->setWordWrap(true);
    lay->addWidget(what);
    QLineEdit *search = new QLineEdit(this);
    search->setObjectName(QStringLiteral("addBoardSearch"));
    search->setPlaceholderText(tr("Search"));
    search->setAccessibleName(tr("Search the boards"));
    search->setClearButtonEnabled(true);
    lay->addWidget(search);
    m_list->setObjectName(QStringLiteral("addBoardList"));
    m_list->setAccessibleName(tr("Boards"));
    if (SurfaceSetup *ss = doc->surfaceSetup())
        for (const QString &profile : ss->autoPatch()->boardTypes())
        {
            // Its own name, which is not always its profile's.
            const QString name = SurfaceLayout::forProfile(profile).name();
            QListWidgetItem *item = new QListWidgetItem(name.isEmpty() ? profile : name, m_list);
            item->setData(Qt::UserRole, profile);
        }
    lay->addWidget(m_list, 1);
    QLabel *pads = new QLabel(tr("A game controller (DualSense, DualShock 4, Xbox) needs no adding: it is under Game "
                                 "Controllers already."), this);
    pads->setObjectName(QStringLiteral("addBoardPads"));
    pads->setWordWrap(true);
    lay->addWidget(pads);
    connect(search, &QLineEdit::textChanged, this, [this](const QString &text) {
        for (int i = 0; i < m_list->count(); ++i)
        {
            const QListWidgetItem *item = m_list->item(i);
            m_list->item(i)->setHidden(!item->text().contains(text.trimmed(), Qt::CaseInsensitive)
                                       && !item->data(Qt::UserRole).toString().contains(text.trimmed(), Qt::CaseInsensitive));
        }
    });
    QDialogButtonBox *box = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    QPushButton *add = box->addButton(tr("Add"), QDialogButtonBox::AcceptRole);
    add->setObjectName(QStringLiteral("addBoardAdd"));
    add->setDefault(true);
    add->setEnabled(false);
    connect(m_list, &QListWidget::itemSelectionChanged, add, [this, add]() { add->setEnabled(!pickedType().isEmpty()); });
    connect(m_list, &QListWidget::itemDoubleClicked, this, &QDialog::accept);
    connect(box, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);
    lay->addWidget(box);
    resize(420, 420);
}

QString AddBoardDialog::pickedType() const
{
    const QList<QListWidgetItem *> picked = m_list->selectedItems();
    return picked.isEmpty() || picked.first()->isHidden() ? QString() : picked.first()->data(Qt::UserRole).toString();
}
