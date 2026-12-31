/*
  Q Light Controller Plus
  menusections.cpp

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

#include <QCoreApplication>
#include <QPaintEvent>
#include <QSettings>
#include <QPalette>
#include <QPainter>
#include <QAction>
#include <QMenu>

#include "contextmenus.h"
#include "menusections.h"
#include "statecolours.h"

#define SETTINGS_COLOURED   QStringLiteral("workspace/colourMenuSections")

MenuSections *MenuSections::instance()
{
    static MenuSections *one = new MenuSections;
    return one;
}

bool MenuSections::coloured()
{
    return QSettings().value(SETTINGS_COLOURED, false).toBool();
}

void MenuSections::setColoured(bool on)
{
    QSettings().setValue(SETTINGS_COLOURED, on);
}

void MenuSections::paint(QMenu *menu)
{
    if (menu == nullptr)
        return;
    menu->removeEventFilter(instance());        // once
    menu->installEventFilter(instance());
    for (QAction *a : menu->actions())
        paint(a->menu());
}

MenuSections::Part MenuSections::part(const QMenu *menu, const QAction *action)
{
    if (menu == nullptr || action == nullptr)
        return Plain;
    if (ContextMenu::takesAway(action))
        return Removal;
    const QVariant section = action->property(ContextMenu::sectionProperty());
    if (section.isValid())
        return section.toInt() == ContextMenu::Header ? Plain : section.toInt() < ContextMenu::Open ? Own : Shared;
    // In a submenu: the part its own row is in.
    const QMenu *up = qobject_cast<const QMenu *>(menu->parentWidget());
    return up != nullptr ? part(up, menu->menuAction()) : Plain;
}

static QColor mixed(const QColor &a, const QColor &b, qreal t)
{
    return QColor::fromRgbF(float(a.redF() + (b.redF() - a.redF()) * t),
                            float(a.greenF() + (b.greenF() - a.greenF()) * t),
                            float(a.blueF() + (b.blueF() - a.blueF()) * t));
}

QColor MenuSections::background(Part part, const QPalette &page)
{
    const QColor base = page.color(QPalette::Active, QPalette::Base);
    switch (part)
    {
    case Own:     return mixed(base, page.color(QPalette::Active, QPalette::WindowText), 0.10);
    case Shared:  return mixed(base, page.color(QPalette::Active, QPalette::Highlight), 0.28);
    case Removal: return mixed(base, StateColours::text(StateColours::Risk, page), 0.20);
    case Plain:   break;
    }
    return QColor();
}

bool MenuSections::eventFilter(QObject *watched, QEvent *event)
{
    QMenu *menu = qobject_cast<QMenu *>(watched);
    if (menu == nullptr || event->type() != QEvent::Paint || m_painting)
        return QObject::eventFilter(watched, event);
    // The menu paints itself first; still inside its paint event, so are we.
    m_painting = true;
    QCoreApplication::sendEvent(menu, event);
    m_painting = false;
    paintParts(menu);
    return true;
}

void MenuSections::paintParts(QMenu *menu)
{
    const QPalette pal = menu->palette();
    const bool dark = pal.color(QPalette::Active, QPalette::Base).lightnessF() < 0.5;
    const bool tint = coloured();
    QPainter p(menu);
    const QList<QAction *> actions = menu->actions();
    for (int i = 0; i < actions.size(); ++i)
    {
        QAction *a = actions.at(i);
        if (!a->isVisible() || (a == menu->activeAction() && a->isEnabled()))
            continue;                           // the row under the pointer keeps its own colour
        const QRect at = menu->actionGeometry(a);
        const Part is = part(menu, a);
        if (is == Removal && !a->isSeparator())
        {
            // The ink only: light on dark is multiplied, black on light screened.
            QColor red = StateColours::text(StateColours::Risk, pal);
            if (dark)
                red = red.lighter(118);
            p.setCompositionMode(dark ? QPainter::CompositionMode_Multiply : QPainter::CompositionMode_Screen);
            if (!tint)
                p.fillRect(at, red);
            // Multiplying dims the page as well: put it back.
            p.setCompositionMode(dark ? QPainter::CompositionMode_Lighten : QPainter::CompositionMode_Darken);
            if (!tint)
                p.fillRect(at, pal.color(QPalette::Active, QPalette::Base));
        }
        if (!tint)
            continue;
        // A line between two parts belongs to neither; inside one, to it.
        Part ground = is;
        if (a->isSeparator())
        {
            const Part before = i > 0 ? part(menu, actions.at(i - 1)) : Plain;
            const Part after = i + 1 < actions.size() ? part(menu, actions.at(i + 1)) : Plain;
            ground = before == after ? before : Plain;
        }
        const QColor back = background(ground, pal);
        if (!back.isValid())
            continue;
        // Only the page: text is lighter than the tint on a dark page, darker on a light one.
        p.setCompositionMode(dark ? QPainter::CompositionMode_Lighten : QPainter::CompositionMode_Darken);
        p.fillRect(at, back);
    }
}
