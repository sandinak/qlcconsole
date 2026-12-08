/*
  Q Light Controller Plus - qlcconsole
  menubutton.cpp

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

#include <QAbstractItemModel>
#include <QActionGroup>
#include <QComboBox>
#include <QEvent>
#include <QMenu>

#include "menubutton.h"

QToolButton *MenuButton::create(QWidget *parent, const QString &objectName,
                                const QString &label, const QString &tip)
{
    QToolButton *b = new QToolButton(parent);
    b->setObjectName(objectName);
    b->setText(label);
    b->setPopupMode(QToolButton::InstantPopup);
    b->setToolTip(tip);
    b->setMenu(new QMenu(b));
    return b;
}

void MenuButton::addComboChoices(QMenu *menu, QComboBox *combo)
{
    QActionGroup *group = new QActionGroup(menu);
    group->setExclusive(true);
    QPointer<QComboBox> cb(combo);
    for (int i = 0; i < combo->count(); ++i)
    {
        QAction *a = menu->addAction(combo->itemText(i));
        a->setCheckable(true);
        a->setActionGroup(group);
        a->setChecked(i == combo->currentIndex());
        QObject::connect(a, &QAction::triggered, menu, [cb, i]() {
            if (cb == nullptr)
                return;
            cb->setCurrentIndex(i);
            emit cb->activated(i);      // as a pick in the combo's own list
        });
    }
}

void MenuButton::hideModel(QComboBox *combo, QToolButton *btn, const QString &tip,
                           const std::function<void(QMenu *)> &build,
                           const std::function<void()> &before)
{
    combo->hide();
    QPointer<QComboBox> cb(combo);
    QMenu *menu = btn->menu();
    QObject::connect(menu, &QMenu::aboutToShow, menu, [menu, cb, before, build]() {
        if (cb == nullptr)
            return;
        if (before)
            before();
        menu->clear();
        build(menu);
    });
    auto say = [btn, cb, tip]() {
        if (cb != nullptr)
            btn->setToolTip(tip + QStringLiteral("\n") + QObject::tr("Now: %1").arg(cb->currentText()));
    };
    QObject::connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), btn, say);
    say();
}

/*****************************************************************************
 * ComboMenuButton
 *****************************************************************************/

ComboMenuButton::ComboMenuButton(QComboBox *combo, const QString &label, QWidget *parent)
    : QToolButton(parent)
    , m_combo(combo)
    , m_label(label)
{
    setPopupMode(QToolButton::InstantPopup);
    setToolButtonStyle(Qt::ToolButtonTextOnly);
    /* The ▾ is part of the words ("Snap: Beat ▾"): the style's own menu
       arrow sat over the value's last letters on a text-only button. */
    setStyleSheet(QStringLiteral("QToolButton::menu-indicator { image: none; width: 0px; }"));
    /* Its own width, never squeezed (Qt would cut "Count-in: Off" to
       "Count-... Off") nor stretched: a bar short of room folds the
       button away whole (the transport's ⋯) instead. */
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    QMenu *menu = new QMenu(this);
    setMenu(menu);
    combo->hide();
    combo->installEventFilter(this);
    connect(menu, &QMenu::aboutToShow, this, [this, menu]() {
        menu->clear();
        if (m_combo == nullptr)
            return;
        MenuButton::addComboChoices(menu, m_combo);
        if (m_combo->count() == 0 && !m_combo->placeholderText().isEmpty())   // says so
            menu->addAction(m_combo->placeholderText())->setEnabled(false);
    });
    connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ComboMenuButton::sync);
    // Items added, removed or renamed (a show renamed, the list refilled).
    QAbstractItemModel *model = combo->model();
    connect(model, &QAbstractItemModel::dataChanged, this, &ComboMenuButton::sync);
    connect(model, &QAbstractItemModel::rowsInserted, this, &ComboMenuButton::sync);
    connect(model, &QAbstractItemModel::rowsRemoved, this, &ComboMenuButton::sync);
    connect(model, &QAbstractItemModel::modelReset, this, &ComboMenuButton::sync);
    sync();
}

void ComboMenuButton::setLabel(const QString &label)
{
    if (label == m_label)
        return;
    m_label = label;
    sync();
}

void ComboMenuButton::setMaxValueWidth(int px)
{
    if (px == m_maxValueWidth)
        return;
    m_maxValueWidth = px;
    sync();
}

void ComboMenuButton::sync()
{
    if (m_combo == nullptr)
        return;
    QString value = m_combo->currentIndex() >= 0 ? m_combo->currentText() : m_combo->placeholderText();
    if (m_maxValueWidth > 0)
        value = fontMetrics().elidedText(value, Qt::ElideRight, m_maxValueWidth);
    const QString shown = m_label.isEmpty() ? value
                                            : tr("%1: %2", "a menu button: its label, then what is chosen")
                                                  .arg(m_label, value);
    const QString text = shown + QStringLiteral(" \u25BE");
    if (text != this->text())
        setText(text);
    setEnabled(m_combo->isEnabled());
    if (toolTip() != m_combo->toolTip())
        setToolTip(m_combo->toolTip());
}

void ComboMenuButton::changeEvent(QEvent *event)
{
    QToolButton::changeEvent(event);
    if (event->type() == QEvent::FontChange && m_maxValueWidth > 0)
        sync();         // the elided value, in the new font
}

bool ComboMenuButton::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_combo
        && (event->type() == QEvent::EnabledChange || event->type() == QEvent::ToolTipChange))
        sync();
    return QToolButton::eventFilter(watched, event);
}
