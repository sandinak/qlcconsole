/*
  Q Light Controller Plus
  fixturegroup.h

  Copyright (C) Heikki Junnila
                Massimo Callegari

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

#ifndef FIXTUREGROUP_H
#define FIXTUREGROUP_H

#include <QObject>
#include <QHash>
#include <QList>
#include <QSize>
#include <QMap>

#include "grouphead.h"
#include "qlcpoint.h"
#include "fixture.h"
#include "rigowner.h"
#include "houserole.h"
#include "qlcengine_export.h"

class QXmlStreamReader;
class Doc;

/** @addtogroup engine Engine
 * @{
 */

#define KXMLQLCFixtureGroup     QStringLiteral("FixtureGroup")
#define KXMLQLCFixtureGroupID   QStringLiteral("ID")

class QLC_ENGINE_EXPORT FixtureGroup final : public QObject
{
    Q_OBJECT

    Q_PROPERTY(quint32 id READ id CONSTANT)
    Q_PROPERTY(QString name READ name WRITE setName NOTIFY nameChanged)

    /************************************************************************
     * Initialization
     ************************************************************************/
public:
    FixtureGroup(Doc* parent);
    ~FixtureGroup();

    /** Copy properties from $grp to this */
    void copyFrom(const FixtureGroup* grp);

signals:
    /** Emitted whenever a fixture group's properties are changed */
    void changed(quint32 id);

private:
    Doc* doc() const;

    /************************************************************************
     * ID
     ************************************************************************/
public:
    /** Set a fixture group's id (only Doc is allowed to do this!) */
    void setId(quint32 id);

    /** Get a fixture group's unique id */
    quint32 id() const;

    /** Get an invalid fixture group id */
    static quint32 invalidId();

private:
    quint32 m_id;

    /************************************************************************
     * Name
     ************************************************************************/
public:
    /** Set the name of a fixture group */
    void setName(const QString& name);

    /** Get the name of a fixture group */
    QString name() const;

    /** Set/Get the folder path of this group (for organizing groups into
     *  folders in the UI; "Movers/Front" style, empty = root). */
    void setPath(const QString& path);
    QString path() const;

    /** Who the group's fixtures belong to (board Q137, docs/design/VENUES.md): set it
     *  and every fixture in it that does not say otherwise follows. Unset by
     *  default (its fixtures are Tour). Emits changed() when it differs. */
    void setOwner(RigOwner::Owner owner);
    RigOwner::Owner owner() const { return m_owner; }

    /** The house role this group is (docs/design/VENUE_ROLES_DATUM.md
     *  section 3): None for an ordinary group. Never changes the group's
     *  owner. A role group holds only House lights (board Q289): a tour
     *  or rental fixture is refused (assignFixture(), assignHead()).
     *  Saved as <Role> only when set (a word this build doesn't know is
     *  kept and written back); a duplicate has none. */
    void setRole(HouseRole::Role role);
    HouseRole::Role role() const { return m_role; }

signals:
    void nameChanged();

private:
    QString m_name;
    QString m_path;
    RigOwner::Owner m_owner = RigOwner::Unset;
    HouseRole::Role m_role = HouseRole::None;
    QString m_unknownRole;

    /************************************************************************
     * Fixtures
     ************************************************************************/
public:
    /**
     * Assign the given fixture $id to a FixtureGroup by placing all of its
     * heads in consecutive order, starting from point $pt.
     *
     * @param id The ID of the fixture to add
     * @param point The point to start from
     *
     * @return true if at least one fixture head was added, otherwise false
     */
    bool assignFixture(quint32 id, const QLCPoint& pt = QLCPoint());

    /**
     * Assign a fixture head to a group at the given point. If point is null,
     * then the fixture will be automatically placed to the next free slot.
     * If the fixture head is already present in the group, it is moved from its
     * current position to the new position. If another fixture head occupies the
     * new point, the two fixture heads will simply switch places.
     *
     * @param pt The point to assign to
     * @param head The fixture head to assign
     *
     * @return true if head was added, otherwise false
     */
    bool assignHead(const QLCPoint& pt, const GroupHead& head);

    /**
     * Resign a fixture, along with all of its heads from a group.
     *
     * @param id Fixture ID to remove
     */
    void resignFixture(quint32 id);

    /**
     * Remove the head assignment at the given point. If the point doesn't
     * exist in the group, nothing is done and this returns false.
     *
     * @param pt The point to clear
     * @return true if successful (cleared), otherwise false (no such point)
     */
    bool resignHead(const QLCPoint& pt);

    /**
     * Switch places with fixture heads at two points a and b.
     *
     * @param a First point
     * @param b Second point
     */
    void swap(const QLCPoint& a, const QLCPoint& b);

    /** Reset the whole group but preserve its size */
    void reset();

    /**
     * Get a fixture head by its position in the group. If nothing has been assigned
     * at the given point, returns an invalid GroupHead.
     *
     * @param pt Get the fixture head at this point
     * @return The fixture head at the given point or an invalid head
     */
    GroupHead head(const QLCPoint& pt) const;

    /** Get a list of fixtures assigned to a group */
    QList <GroupHead> headList() const;

    /** Get the fixture head hash */
    QMap <QLCPoint,GroupHead> headsMap() const;

    /** Get a list of fixture IDs assigned to the group */
    QList <quint32> fixtureList() const;

    /** Tag the head at $pt as belonging to a sub-group (e.g. the source
     *  fixture-group ID it was pasted from). 0 = no sub-group. Lets the UI
     *  colour and move sub-groups as a unit. */
    void setHeadSubGroup(const QLCPoint& pt, quint32 subGroupId);

    /** The tag for a block pasted from fixture group $groupId: its ID + 1,
     *  as 0 means "none" and group 0 is a real group. Tags are only compared,
     *  never read back as IDs, so older shows tagged with the bare ID still
     *  keep their blocks. */
    static quint32 subGroupTagFor(quint32 groupId) { return groupId + 1; }

    /** Sub-group tag for the head at $pt (0 if none). */
    quint32 headSubGroup(const QLCPoint& pt) const;

    /** Get the whole point -> sub-group tag map (for snapshot/undo). */
    QMap <QLCPoint,quint32> headSubGroupMap() const;

    /** Replace the group's entire layout in one shot (heads + sub-group tags
     *  + size) and emit a single changed() signal. Used for undo/restore so a
     *  bulk edit doesn't fire a storm of per-head notifications. */
    void restoreState(const QSize& sz,
                      const QMap<QLCPoint, GroupHead>& heads,
                      const QMap<QLCPoint, quint32>& subGroups);

    /** Another show's group, on its way into this one: the fixtures and
     *  groups it names go from the ids they had there to those they have
     *  here, all at once (one at a time, a light whose new id was another's
     *  old one was left out, and its place kept the old id: another light of
     *  this show). What has no new id is taken out. */
    void renumber(const QHash<quint32, quint32>& fixtures, const QHash<quint32, quint32>& groups);

    /** Emit a single changed() notification. Use after a batch of mutations
     *  performed with signals blocked, to refresh listeners just once. */
    void notifyChanged();

    /************************************************************************
     * Following other groups, and the plot
     ************************************************************************/
public:
    /** The fixture groups this one is made of: their heads arrive and leave
     *  here as they do there (syncFollowed()), each tagged with the group it
     *  came from. Heads with no such tag are this group's own and stay. A
     *  group can't follow itself or one that follows it: such an ID is left
     *  out. The heads are saved as in any group, so a build that doesn't
     *  know <Follow> plays the same lights. Emits changed() when it differs. */
    void setFollows(const QList<quint32> &groupIds);
    QList<quint32> follows() const { return m_follows; }

    /** The followed groups that bring @p fixtureId here. Taken out of this
     *  group alone it would come straight back: it has to leave these, or
     *  this group stop following them. Empty: this group's own. */
    QList<quint32> followedFrom(quint32 fixtureId) const;

    /** Take in what joined the followed groups and let go what left them.
     *  What stays keeps its place in the grid, so a layout made by hand
     *  holds; a new head goes where it is in its own group, beside the rest
     *  of that group's block, else on a new row. One changed() at most.
     *  Doc calls it when a group changes. */
    bool syncFollowed();

    /** Followed group @p groupId is going: its heads stay, as this group's own. */
    void stopFollowing(quint32 groupId);

    /** How the rig is looked at to lay heads out from the plot. Across is
     *  across the stage (as the audience sees it) in every one of them. */
    enum PlotView
    {
        NoPlotView,     //!< the head grid, as laid out by hand
        PlotAuto,       //!< up is height, or upstage when that spreads wider
        PlotFront,      //!< from the front: up is height
        PlotAbove       //!< from above: up is upstage
    };

    /** Effects run across this group as the rig stands on the plot, seen
     *  this way, not by its head grid. NoPlotView unless set. */
    void setPlotView(PlotView view);
    PlotView plotView() const { return m_plotView; }
    bool gridFollowsPlot() const { return m_plotView != NoPlotView; }
    /** The XML words ("Front", "Above", "Auto"); anything else is PlotAuto. */
    static QString plotViewToString(PlotView view);
    static PlotView stringToPlotView(const QString &str);

private:
    QList<quint32> m_follows;
    PlotView m_plotView = NoPlotView;

private slots:
    /** Listens to Doc fixture removals */
    void slotFixtureRemoved(quint32 id);

private:
    QMap <QLCPoint,GroupHead> m_heads;
    QMap <QLCPoint,quint32> m_headSubGroup; //!< point -> sub-group tag (0=none)

    /************************************************************************
     * Size
     ************************************************************************/
public:
    /** Set the group's matrix size */
    void setSize(const QSize& sz);

    /** Get the group's matrix size */
    QSize size() const;

private:
    QSize m_size;

    /************************************************************************
     * Group master (0.4)
     ************************************************************************/
public:
    /** A group master (GroupMasters): a fader that scales the intensity of
     *  this group's heads, as the Grand Master does everything's. Off by
     *  default; turning it on or off is an edit (changed()). */
    void setMaster(bool on);
    bool hasMaster() const { return m_master; }

    /** The master's level, 0..255 (255, the default, changes nothing).
     *  Only applies while hasMaster(). A move emits masterChanged(), not
     *  changed(): moving a fader is playing the show, not editing it. */
    void setMasterLevel(uchar level);
    uchar masterLevel() const { return m_masterLevel; }

signals:
    /** The master was turned on or off, or its level moved */
    void masterChanged(quint32 id);

private:
    bool m_master = false;
    uchar m_masterLevel = UCHAR_MAX;

    /************************************************************************
     * Load & Save
     ************************************************************************/
public:
    static bool loader(QXmlStreamReader &xmlDoc, Doc* doc);
    bool loadXML(QXmlStreamReader &xmlDoc);
    bool saveXML(QXmlStreamWriter *doc);
};

/** @} */

#endif
