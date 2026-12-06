/*
  Q Light Controller Plus
  firststeps.cpp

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

#include <QApplication>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QVBoxLayout>

#include "app.h"
#include "firststeps.h"

FirstSteps::FirstSteps(const QString &title, const QString &lead, QWidget *parent)
    : QFrame(parent)
    , m_steps(nullptr)
{
    setObjectName(QStringLiteral("firstSteps"));
    QVBoxLayout *outer = new QVBoxLayout(this);
    outer->setContentsMargins(24, 24, 24, 24);
    outer->setSpacing(10);

    QLabel *head = new QLabel(title, this);
    QFont f = head->font();
    f.setBold(true);
    f.setPointSizeF(f.pointSizeF() * 1.4);
    head->setFont(f);
    head->setObjectName(QStringLiteral("firstStepsTitle"));
    outer->addWidget(head);

    QLabel *text = new QLabel(lead, this);
    text->setWordWrap(true);
    text->setObjectName(QStringLiteral("firstStepsLead"));
    outer->addWidget(text);

    m_steps = new QVBoxLayout();
    m_steps->setSpacing(8);
    outer->addLayout(m_steps);
    outer->addStretch(1);
}

QPushButton *FirstSteps::addStep(const QString &objectName, const QString &text, const QString &why)
{
    QPushButton *button = new QPushButton(text, this);
    button->setObjectName(objectName);
    button->setToolTip(why);
    button->setMinimumHeight(30);
    m_steps->addWidget(button);
    QLabel *line = new QLabel(why, this);
    line->setWordWrap(true);
    line->setEnabled(false);        // the quiet colour: the button is the thing
    line->setContentsMargins(4, 0, 0, 6);
    m_steps->addWidget(line);
    return button;
}

QPushButton *FirstSteps::addTemplateStep(const QString &objectName)
{
    QPushButton *button = addStep(objectName, tr("New from Template…"),
                                  tr("Start from a ready-made stage and rig instead of an empty show."));
    connect(button, &QPushButton::clicked, this, [button]() {
        QMenu *menu = nullptr;
        for (QWidget *w : QApplication::topLevelWidgets())
            if (qobject_cast<App *>(w) != nullptr)
            {
                menu = w->findChild<QMenu *>(QStringLiteral("fileNewFromTemplate"));
                break;
            }
        if (menu != nullptr)
            menu->popup(button->mapToGlobal(QPoint(0, button->height())));
    });
    return button;
}
