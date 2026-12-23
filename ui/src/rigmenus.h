/*
  Q Light Controller Plus
  rigmenus.h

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

#ifndef RIGMENUS_H
#define RIGMENUS_H

#include <QCoreApplication>
#include <QString>
#include <QList>
#include <QPair>
#include <functional>

#include "qlcui_export.h"

class MonitorGraphicsView;
class QWidget;
class QMenu;
class Doc;

/** @addtogroup ui UI
 * @{
 */

/** Group ▸: both kinds of group, the same items in the same order wherever
 *  lights, fixture groups or things on the plot are right-clicked
 *  (docs/design/CONTEXT_MENUS.md). ContextMenus::rig() and the plot fill it
 *  through here; no place adds group items of its own. */
class QLC_UI_EXPORT GroupMenu final
{
    Q_DECLARE_TR_FUNCTIONS(GroupMenu)

public:
    typedef QPair<QString, quint32> Object;         ///< kind and id, as the plot has them

    /** What was right-clicked. */
    struct Pick
    {
        QList<quint32> groups;          ///< fixture groups: a block each in a new one
        QList<quint32> fixtures;        ///< lights picked on their own
        /** What a Stage Group would take. Empty: the lights, and those of
         *  the fixture groups. */
        QList<Object> objects;
    };

    /** What the place does its own way; either may be empty. */
    struct Hooks
    {
        std::function<void()> createGroup;  ///< New Fixture Group…: default, its window on the pick
        std::function<void()> changed;      ///< after something changed
        bool onPlot = false;                ///< Ctrl+G works here, and Plot layers names a new group
    };

    static QString title();
    static QString newFixtureGroupText();
    static QString newStageGroupText();

    static void fill(QMenu *menu, Doc *doc, const Pick &pick, const Hooks &hooks, QWidget *parent,
                     MonitorGraphicsView *plot = nullptr);

    /** Lights whole, each group a block, into fixture group @p groupId; says
     *  which cues got them (GroupEdits::Adding). */
    static void addToFixtureGroup(Doc *doc, quint32 groupId, const QList<quint32> &fixtures,
                                  const QList<quint32> &groups);

private:
    static void fillStageAdd(QMenu *menu, Doc *doc, MonitorGraphicsView *plot, const QList<Object> &objects,
                             const QString &blocked, const std::function<void()> &changed);
    static void fillStageOut(QMenu *menu, Doc *doc, MonitorGraphicsView *plot, const QList<Object> &objects,
                             const std::function<void()> &changed);
    static void fillMadeOfGroups(QMenu *menu, Doc *doc, quint32 groupId, const QString &blocked,
                                 const std::function<void()> &changed);
};

/** Fixture Type ▸: what model the lights are and how that model behaves,
 *  the same wherever a light is right-clicked. What needs one type for all
 *  of them is greyed, with the reason, on a mix. */
class QLC_UI_EXPORT FixtureTypeMenu final
{
    Q_DECLARE_TR_FUNCTIONS(FixtureTypeMenu)

public:
    static QString title();
    /** These lights, in this show: another model or mode. */
    static QString changeText();
    /** The model's own file, in the Fixture Editor. */
    static QString editText();

    /** @p blocked: why nothing here can change (Operate, a view that only
     *  looks), or empty. */
    static void fill(QMenu *menu, Doc *doc, const QList<quint32> &fixtures, const QString &blocked,
                     const std::function<void()> &changed, QWidget *parent);

    /** Change the model or mode of @p fixtures, all of one type: one light
     *  in its own window, several from a list. True when they changed. */
    static bool change(Doc *doc, const QList<quint32> &fixtures, QWidget *parent);
};

/** @} */

#endif
