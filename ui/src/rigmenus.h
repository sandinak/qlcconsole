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
#include <QStringList>
#include <QHash>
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

/** Everything a menu does with groups, both kinds: the same items in the same
 *  order wherever lights, groups or things on the plot are right-clicked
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
        /** One Stage Group picked, alone: a new one goes around it, whole */
        quint32 stage = 0;
    };

    /** What the place does its own way; any may be empty. */
    struct Hooks
    {
        std::function<void()> createGroup;          ///< New Fixture Group…: default, its window on the pick
        std::function<void()> changed;              ///< after something changed
        std::function<void(quint32)> editLayout;    ///< Edit Head Layout…: default, its editor in a window
        std::function<void()> newInside;            ///< New Stage Group Inside: left out when empty
        std::function<void(const QList<quint32> &)> selectGroups;   ///< its fixture group rows; none: their lights
        std::function<void(const QList<quint32> &)> selectFixtures; ///< its lights; default, the show's selection
        bool onPlot = false;                ///< Ctrl+G works here, and Plot layers names a new group
    };

    /** A group that holds some of the lights asked about. */
    struct Held
    {
        bool stage = false;             ///< a Stage Group, not a Fixture Group
        quint32 id = 0;
        QString name;                   ///< a nested Stage Group's: "Band / Risers"
        int in = 0;                     ///< how many of them it holds
        int of = 0;                     ///< how many were asked about
    };
    /** The groups, of both kinds, that hold any of @p pick: Fixture Groups
     *  first, each kind by name. Those picked themselves are left out. A
     *  light on a truss is not in a group by that. */
    static QList<Held> groupsHolding(Doc *doc, const Pick &pick, const MonitorGraphicsView *plot = nullptr);
    /** The Stage Group a light is in, or 0; and its name with those around it */
    static quint32 stageGroupOf(Doc *doc, quint32 fixture);
    static QString stageGroupPath(Doc *doc, quint32 stageId);

    static QString title();
    static QString newFixtureGroupText();
    static QString newStageGroupText();

    /** Group ▸ for lights, or lights and groups: which they are in, a new one
     *  of either kind, into one there is, and last out of the ones they are in. */
    static void fill(QMenu *menu, Doc *doc, const Pick &pick, const Hooks &hooks, QWidget *parent,
                     MonitorGraphicsView *plot = nullptr);
    /** Only the two that make a new one. */
    static void fillNew(QMenu *menu, Doc *doc, const Pick &pick, const Hooks &hooks, QWidget *parent,
                        MonitorGraphicsView *plot);
    /** Fixture Group “DS1” ▸: what is done to that one group itself. */
    static void fillFixtureGroup(QMenu *menu, Doc *doc, quint32 groupId, const Hooks &hooks, QWidget *parent,
                                 MonitorGraphicsView *plot);
    /** Stage Group “Truss 1” ▸. */
    static void fillStageGroup(QMenu *menu, Doc *doc, quint32 stageId, const Hooks &hooks, QWidget *parent,
                               MonitorGraphicsView *plot);
    /** 3 Groups ▸: what is done to several. */
    static void fillSeveral(QMenu *menu, Doc *doc, const Pick &pick, const Hooks &hooks, QWidget *parent,
                            MonitorGraphicsView *plot);

    /** Lights whole, each group a block, into fixture group @p groupId; says
     *  which cues got them (GroupEdits::Adding). */
    static void addToFixtureGroup(Doc *doc, quint32 groupId, const QList<quint32> &fixtures,
                                  const QList<quint32> &groups);
    /** Under each greyed item of @p menu, why, in words: a tooltip is missed,
     *  and a touchscreen has none. One reason is said once. */
    static void sayWhyGreyed(QMenu *menu);
    /** Why no group changes now (Operate), or empty. */
    static QString operateBlocked(const Doc *doc);

private:
    static QString stageBlocked(MonitorGraphicsView *plot, const QList<Object> &objects);
    static void fillHolding(QMenu *menu, Doc *doc, const Pick &pick, const Hooks &hooks, MonitorGraphicsView *plot);
    static void fillFixtureAdd(QMenu *menu, Doc *doc, const Pick &pick, const QString &title, const Hooks &hooks);
    static void fillFixtureOut(QMenu *menu, Doc *doc, const QList<quint32> &fixtures, const QList<quint32> &groups,
                               const Hooks &hooks, QWidget *parent);
    static void fillSplit(QMenu *menu, Doc *doc, const QList<quint32> &lights, const QString &name,
                          const Hooks &hooks, QWidget *parent);
    static void fillFolders(QMenu *menu, Doc *doc, const QList<quint32> &groups, const Hooks &hooks, QWidget *parent);
    static void fillStageAdd(QMenu *menu, Doc *doc, MonitorGraphicsView *plot, const QList<Object> &objects,
                             const QString &blocked, const QString &title, const std::function<void()> &changed,
                             quint32 leaveOut = 0);
    static void fillStageEdit(QMenu *menu, Doc *doc, MonitorGraphicsView *plot, const QList<Object> &objects);
    static void fillStageOut(QMenu *menu, Doc *doc, MonitorGraphicsView *plot, const QList<Object> &objects,
                             const std::function<void()> &changed);
    static void fillMadeOfGroups(QMenu *menu, Doc *doc, quint32 groupId, const QString &blocked,
                                 const std::function<void()> &changed);
};

/** Which groups each light is in, of both kinds, for a list of lights: read
 *  once, then asked for every row. The words are the same in every list. */
class QLC_UI_EXPORT GroupMembership final
{
    Q_DECLARE_TR_FUNCTIONS(GroupMembership)

public:
    explicit GroupMembership(Doc *doc = nullptr);
    int count(quint32 fixture) const;
    /** "3", or a dash: the Groups column's */
    QString countText(quint32 fixture) const;
    /** "In 3 groups" and their names, a line each */
    QString names(quint32 fixture) const;

private:
    struct In
    {
        QStringList fixtureGroups;
        QString stageGroup;
    };
    QHash<quint32, In> m_in;
};

/** Fixture ▸ (6 Fixtures ▸, Its 12 Fixtures ▸): what the lights are and how
 *  that model behaves, the same wherever a light is right-clicked. What needs
 *  one type for all of them is greyed, with the reason, on a mix. */
class QLC_UI_EXPORT FixtureMenu final
{
    Q_DECLARE_TR_FUNCTIONS(FixtureMenu)

public:
    /** Whose lights they are, for the title. */
    enum Whose { Picked, OneGroups, SeveralGroups };
    static QString title(int count, Whose whose = Picked);
    static QString propertiesText(int count);
    /** What the lights are: "Chauvet Rogue R2, 24 channels", or "2 types:
     *  4 Rogue R2, 2 PAR". */
    static QString whatText(const Doc *doc, const QList<quint32> &fixtures);
    /** Another mode or model for these lights, in this show. */
    static QString modeText();
    /** The model's own file, in the Fixture Editor. */
    static QString definitionText();

    /** @p blocked: why nothing here can change (Operate, a view that only
     *  looks), or empty. @p number: Number… is offered (the plot, which has
     *  the order). */
    static void fill(QMenu *menu, Doc *doc, const QList<quint32> &fixtures, const QString &blocked,
                     const std::function<void()> &changed, QWidget *parent, bool number = false);

    /** Change the model or mode of @p fixtures, all of one type: one light
     *  in its own window, several from a list. True when they changed. */
    static bool change(Doc *doc, const QList<quint32> &fixtures, QWidget *parent);
};

/** Select ▸: only what changes the selection -- more like it, all on the
 *  same truss, all in the same group. */
class QLC_UI_EXPORT SelectMenu final
{
    Q_DECLARE_TR_FUNCTIONS(SelectMenu)

public:
    typedef std::function<void(const QList<quint32> &)> Select;

    static QString title();
    /** @p fixtures: the lights picked on their own (none with a group: those
     *  of @p groups and @p stages are offered whole). @p here: the lights
     *  this place can select (empty: every light of the show). */
    static void fill(QMenu *menu, Doc *doc, const QList<quint32> &fixtures, const QList<quint32> &groups,
                     const QList<quint32> &stages, const QList<quint32> &here, const Select &select,
                     MonitorGraphicsView *plot);
    /** More fixture groups like @p groups. */
    static void fillGroups(QMenu *menu, Doc *doc, const QList<quint32> &groups, const Select &select);
};

/** @} */

#endif
