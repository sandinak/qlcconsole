/*
  Q Light Controller Plus
  fixturegroup.cpp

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

#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QDebug>
#include <QHash>
#include <QSet>
#include <climits>

#include "fixturegroup.h"
#include "betweenframes.h"
#include "qlcpoint.h"
#include "fixture.h"
#include "doc.h"

#define KXMLQLCFixtureGroupHead QStringLiteral("Head")
#define KXMLQLCFixtureGroupSize QStringLiteral("Size")
#define KXMLQLCFixtureGroupName QStringLiteral("Name")
#define KXMLQLCFixtureGroupPath QStringLiteral("Path")
#define KXMLQLCFixtureGroupOwner QStringLiteral("Owner")
#define KXMLQLCFixtureGroupRole QStringLiteral("Role")
#define KXMLQLCFixtureGroupMaster QStringLiteral("Master")
#define KXMLQLCFixtureGroupMasterLevel QStringLiteral("Level")
#define KXMLQLCFixtureGroupFollow QStringLiteral("Follow")
#define KXMLQLCFixtureGroupFollowGroup QStringLiteral("Group")
#define KXMLQLCFixtureGroupGridFollowsPlot QStringLiteral("GridFollowsPlot")
#define KXMLQLCFixtureGroupPlotView QStringLiteral("View")

/****************************************************************************
 * Initialization
 ****************************************************************************/

FixtureGroup::FixtureGroup(Doc* parent)
    : QObject(parent)
    , m_id(FixtureGroup::invalidId())
{
    Q_ASSERT(parent != NULL);

    // Listen to fixture removals
    connect(parent, SIGNAL(fixtureRemoved(quint32)),
            this, SLOT(slotFixtureRemoved(quint32)));
}

FixtureGroup::~FixtureGroup()
{
}

void FixtureGroup::copyFrom(const FixtureGroup* grp)
{
    // Don't copy ID
    m_name = grp->name();
    m_owner = grp->owner();
    m_size = grp->size();
    m_heads = grp->headsMap();
    m_headSubGroup = grp->headSubGroupMap();
    m_follows = grp->follows();
    m_plotView = grp->plotView();
    m_master = grp->hasMaster();
    m_masterLevel = grp->masterLevel();
}

Doc* FixtureGroup::doc() const
{
    return qobject_cast<Doc*> (parent());
}

/****************************************************************************
 * ID
 ****************************************************************************/

void FixtureGroup::setId(quint32 id)
{
    m_id = id;
}

quint32 FixtureGroup::id() const
{
    return m_id;
}

quint32 FixtureGroup::invalidId()
{
    return UINT_MAX;
}

/****************************************************************************
 * Name
 ****************************************************************************/

void FixtureGroup::setName(const QString& name)
{
    if (m_name == name)
        return;

    m_name = name;
    emit nameChanged();
    emit changed(this->id());
}

QString FixtureGroup::name() const
{
    return m_name;
}

void FixtureGroup::setPath(const QString& path)
{
    if (m_path == path)
        return;
    m_path = path;
    emit changed(this->id());
}

void FixtureGroup::setOwner(RigOwner::Owner owner)
{
    if (m_owner == owner)
        return;
    m_owner = owner;
    emit changed(this->id());
}

void FixtureGroup::setRole(HouseRole::Role role)
{
    if (m_role == role)
        return;
    m_role = role;
    m_unknownRole.clear();
    emit changed(this->id());
}

QString FixtureGroup::path() const
{
    return m_path;
}

/****************************************************************************
 * Fixtures
 ****************************************************************************/

bool FixtureGroup::assignFixture(quint32 id, const QLCPoint& pt)
{
    Fixture* fxi = doc()->fixture(id);
    Q_ASSERT(fxi != NULL);
    QLCPoint tmp = pt;
    int headAddedcount = 0;

    for (int i = 0; i < fxi->heads(); i++)
    {
        if (pt.isNull())
        {
            if (assignHead(pt, GroupHead(fxi->id(), i)) == true)
                headAddedcount++;
        }
        else
        {
            if (assignHead(tmp, GroupHead(fxi->id(), i)) == true)
                headAddedcount++;

            tmp.setX(tmp.x() + 1);
            if (tmp.x() >= size().width())
            {
                tmp.setX(0);
                tmp.setY(tmp.y() + 1);
            }
        }
    }

    return headAddedcount ? true : false;
}

bool FixtureGroup::assignHead(const QLCPoint& pt, const GroupHead& head)
{
    // The grid starts at 0,0: there is no cell to the left of it or above it.
    if (pt.x() < 0 || pt.y() < 0)
        return false;

    /* Looked for in place: values() copied every head of the group for
       each one added, which made a 6,000-pixel group quadratic in copies
       (seconds to build; ui/test/showscale). */
    for (auto it = m_heads.cbegin(); it != m_heads.cend(); ++it)
        if (it.value() == head)
            return false;

    /* A house role holds the venue's lights only (board Q289): a standard
       cue on it must never drive a tour or rental light. */
    if (m_role != HouseRole::None && doc() != nullptr
        && RigOwner::effective(doc(), head.fxi) != RigOwner::House)
        return false;

    if (size().isValid() == false)
        setSize(QSize(1, 1));

    BetweenFrames hold(doc());
    if (pt.isNull() == false)
    {
        m_heads[pt] = head;
    }
    else
    {
        int y = 0;
        int x = 0;
        int xmax = size().width();
        int ymax = size().height();

        while (1)
        {
            for (; y < ymax; y++)
            {
                for (x = 0; x < xmax; x++)
                {
                    QLCPoint tmp(x, y);
                    if (m_heads.contains(tmp) == false)
                    {
                        m_heads[tmp] = head;
                        hold.done();
                        emit changed(this->id());
                        return true;
                    }
                }
            }

            ymax++;
        }
    }
    hold.done();

    emit changed(this->id());
    return true;
}

void FixtureGroup::setHeadSubGroup(const QLCPoint& pt, quint32 subGroupId)
{
    BetweenFrames hold(doc());
    if (subGroupId == 0)
        m_headSubGroup.remove(pt);
    else
        m_headSubGroup[pt] = subGroupId;
    hold.done();
    emit changed(this->id());
}

quint32 FixtureGroup::headSubGroup(const QLCPoint& pt) const
{
    return m_headSubGroup.value(pt, 0);
}

QMap <QLCPoint,quint32> FixtureGroup::headSubGroupMap() const
{
    return m_headSubGroup;
}

void FixtureGroup::restoreState(const QSize& sz,
                                const QMap<QLCPoint, GroupHead>& heads,
                                const QMap<QLCPoint, quint32>& subGroups)
{
    BetweenFrames hold(doc());
    m_size = sz;
    m_heads = heads;
    m_headSubGroup = subGroups;
    hold.done();
    emit changed(this->id());
}

void FixtureGroup::notifyChanged()
{
    emit changed(this->id());
}

void FixtureGroup::resignFixture(quint32 id)
{
    BetweenFrames hold(doc());
    QMap <QLCPoint,GroupHead>::iterator it = m_heads.begin();
    while(it != m_heads.end())
    {
        if (it.value().fxi == id)
        {
            m_headSubGroup.remove(it.key());
            it = m_heads.erase(it);
        }
        else
            it++;
    }

    hold.done();
    emit changed(this->id());
}

bool FixtureGroup::resignHead(const QLCPoint& pt)
{
    BetweenFrames hold(doc());
    const int removed = m_heads.remove(pt);
    m_headSubGroup.remove(pt);
    hold.done();
    if (removed)
        emit changed(this->id());

    return removed;
}

void FixtureGroup::swap(const QLCPoint& a, const QLCPoint& b)
{
    if (a.x() < 0 || a.y() < 0 || b.x() < 0 || b.y() < 0)
        return;
    BetweenFrames hold(doc());
    GroupHead ah = m_heads.value(a);
    GroupHead bh = m_heads.value(b);

    if (ah.isValid() == true)
        m_heads[b] = ah;
    else
        m_heads.remove(b);

    if (bh.isValid() == true)
        m_heads[a] = bh;
    else
        m_heads.remove(a);

    // Keep sub-group tags following their heads.
    const quint32 asg = m_headSubGroup.value(a, 0);
    const quint32 bsg = m_headSubGroup.value(b, 0);
    if (bsg != 0) m_headSubGroup[a] = bsg; else m_headSubGroup.remove(a);
    if (asg != 0) m_headSubGroup[b] = asg; else m_headSubGroup.remove(b);

    hold.done();
    emit changed(this->id());
}

void FixtureGroup::reset()
{
    BetweenFrames hold(doc());
    m_heads.clear();
    hold.done();
    emit changed(this->id());
}

GroupHead FixtureGroup::head(const QLCPoint& pt) const
{
    return m_heads.value(pt);
}

QList <GroupHead> FixtureGroup::headList() const
{
    return m_heads.values();
}

QMap<QLCPoint, GroupHead> FixtureGroup::headsMap() const
{
    return m_heads;
}

QList <quint32> FixtureGroup::fixtureList() const
{
    QList <quint32> list;
    /* Seen in a set, not by searching the list: a stage-wide pixel group
       (hundreds of heads) made this quadratic, and the Show Tree asks for
       it per target per cue on every bake. */
    QSet <quint32> seen;
    seen.reserve(m_heads.size());

    for (const GroupHead &head : m_heads)
    {
        if (seen.contains(head.fxi) == false)
        {
            seen.insert(head.fxi);
            list << head.fxi;
        }
    }
    return list;
}

void FixtureGroup::slotFixtureRemoved(quint32 id)
{
    // Remove the fixture from group records since it's no longer there
    resignFixture(id);
}

/****************************************************************************
 * Following other groups, and the plot
 ****************************************************************************/

/** True if @p from is @p target, or follows it at any remove. */
static bool followsAtAll(const Doc *doc, quint32 from, quint32 target, QSet<quint32> &seen)
{
    if (from == target)
        return true;
    if (seen.contains(from))
        return false;
    seen.insert(from);
    if (const FixtureGroup *grp = doc->fixtureGroup(from))
        for (quint32 next : grp->follows())
            if (followsAtAll(doc, next, target, seen))
                return true;
    return false;
}

void FixtureGroup::renumber(const QHash<quint32, quint32>& fixtures, const QHash<quint32, quint32>& groups)
{
    QMap<QLCPoint, GroupHead> heads;
    QMap<QLCPoint, quint32> tags;
    for (auto it = m_heads.constBegin(); it != m_heads.constEnd(); ++it)
    {
        const auto fixture = fixtures.constFind(it.value().fxi);
        if (fixture == fixtures.constEnd())
            continue;
        heads.insert(it.key(), GroupHead(fixture.value(), it.value().head));
        const quint32 tag = m_headSubGroup.value(it.key(), 0);
        if (tag == 0)
            continue;
        // A block from a group that didn't come along is still a block, with
        // the number of no group here.
        const quint32 group = tag - 1;
        tags.insert(it.key(), groups.contains(group) ? subGroupTagFor(groups.value(group)) : (tag | 0x80000000u));
    }
    QList<quint32> follows;
    for (quint32 gid : std::as_const(m_follows))
        if (groups.contains(gid))
            follows << groups.value(gid);
    m_heads = heads;
    m_headSubGroup = tags;
    m_follows = follows;
    emit changed(this->id());
}

void FixtureGroup::setFollows(const QList<quint32> &groupIds)
{
    const Doc *d = doc();
    QList<quint32> ids;
    for (quint32 gid : groupIds)
    {
        QSet<quint32> seen;
        if (d == nullptr || d->fixtureGroup(gid) == nullptr || ids.contains(gid)
            || (m_id != invalidId() && followsAtAll(d, gid, m_id, seen)))
            continue;
        ids << gid;
    }
    if (ids == m_follows)
        return;
    const QList<quint32> before = m_follows;
    m_follows = ids;

    // What is already here from a group newly followed is that group's now.
    for (quint32 gid : ids)
    {
        if (before.contains(gid))
            continue;
        const QList<GroupHead> theirs = d->fixtureGroup(gid)->headList();
        QSet<quint64> keys;
        for (const GroupHead &gh : theirs)
            keys.insert((quint64(gh.fxi) << 32) | quint32(gh.head));
        BetweenFrames hold(d);
        for (auto it = m_heads.constBegin(); it != m_heads.constEnd(); ++it)
            if (keys.contains((quint64(it.value().fxi) << 32) | quint32(it.value().head))
                && !m_headSubGroup.contains(it.key()))
                m_headSubGroup.insert(it.key(), subGroupTagFor(gid));
    }
    if (!syncFollowed())
        emit changed(this->id());
}

bool FixtureGroup::syncFollowed()
{
    const Doc *d = doc();
    if (d == nullptr || m_follows.isEmpty())
        return false;

    auto keyOf = [](const GroupHead &gh) { return (quint64(gh.fxi) << 32) | quint32(gh.head); };

    // Every head the followed groups hold now, and the first that holds it.
    QHash<quint64, quint32> wanted;
    QSet<quint32> tags;
    for (quint32 gid : std::as_const(m_follows))
    {
        const FixtureGroup *src = d->fixtureGroup(gid);
        if (src == nullptr)
            continue;
        tags.insert(subGroupTagFor(gid));
        const QMap<QLCPoint, GroupHead> heads = src->headsMap();
        for (auto it = heads.constBegin(); it != heads.constEnd(); ++it)
            if (d->fixture(it.value().fxi) != nullptr && !wanted.contains(keyOf(it.value())))
                wanted.insert(keyOf(it.value()), gid);
    }

    BetweenFrames hold(d);
    // Gone from the group it came from: gone here, or another's it is also in.
    bool differs = false;
    QHash<quint64, QLCPoint> here;
    for (auto it = m_heads.begin(); it != m_heads.end();)
    {
        const quint64 key = keyOf(it.value());
        const quint32 tag = m_headSubGroup.value(it.key(), 0);
        if (tag != 0 && tags.contains(tag))
        {
            const FixtureGroup *src = d->fixtureGroup(tag - 1);
            if (!wanted.contains(key))
            {
                m_headSubGroup.remove(it.key());
                it = m_heads.erase(it);
                differs = true;
                continue;
            }
            if (wanted.value(key) != tag - 1 && !src->headList().contains(it.value()))
            {
                m_headSubGroup[it.key()] = subGroupTagFor(wanted.value(key));
                differs = true;
            }
        }
        here.insert(key, it.key());
        ++it;
    }

    // Joined one of them: beside that group's block, as it is laid out there.
    for (quint32 gid : std::as_const(m_follows))
    {
        const FixtureGroup *src = d->fixtureGroup(gid);
        if (src == nullptr)
            continue;
        const QMap<QLCPoint, GroupHead> heads = src->headsMap();
        QList<QPair<QLCPoint, GroupHead> > joined;
        bool anchored = false;
        int dx = 0, dy = 0, minX = INT_MAX, minY = INT_MAX;
        for (auto it = heads.constBegin(); it != heads.constEnd(); ++it)
        {
            const quint64 key = keyOf(it.value());
            minX = qMin(minX, it.key().x());
            minY = qMin(minY, it.key().y());
            if (here.contains(key))
            {
                const QLCPoint at = here.value(key);
                if (!anchored && m_headSubGroup.value(at, 0) == subGroupTagFor(gid))
                {
                    dx = at.x() - it.key().x();
                    dy = at.y() - it.key().y();
                    anchored = true;
                }
            }
            else if (wanted.value(key, invalidId()) == gid
                     // A house role holds the venue's lights only, as in assignHead().
                     && (m_role == HouseRole::None
                         || RigOwner::effective(d, it.value().fxi) == RigOwner::House))
                joined << qMakePair(it.key(), it.value());
        }
        if (joined.isEmpty())
            continue;
        // The first free row, for a new block and what has no room beside its own.
        int rows = qMax(0, m_size.height()), cols = qMax(1, m_size.width());
        for (auto it = m_heads.constBegin(); it != m_heads.constEnd(); ++it)
            rows = qMax(rows, it.key().y() + 1);
        if (m_heads.isEmpty())
            rows = 0;
        if (!anchored)
        {
            dx = -minX;
            dy = rows - minY;
        }
        int spareX = 0;
        const int spareY = rows;
        for (const auto &j : std::as_const(joined))
        {
            QLCPoint at(j.first.x() + dx, j.first.y() + dy);
            if (at.x() < 0 || at.y() < 0 || m_heads.contains(at))
            {
                while (m_heads.contains(QLCPoint(spareX, spareY)))
                    ++spareX;
                at = QLCPoint(spareX, spareY);
            }
            m_heads.insert(at, j.second);
            m_headSubGroup.insert(at, subGroupTagFor(gid));
            here.insert(keyOf(j.second), at);
            cols = qMax(cols, at.x() + 1);
            rows = qMax(rows, at.y() + 1);
        }
        m_size = QSize(cols, qMax(rows, m_size.height()));
        differs = true;
    }

    hold.done();

    if (differs)
        emit changed(this->id());
    return differs;
}

void FixtureGroup::stopFollowing(quint32 groupId)
{
    if (m_follows.removeAll(groupId) == 0)
        return;
    emit changed(this->id());
}

QList<quint32> FixtureGroup::followedFrom(quint32 fixtureId) const
{
    QList<quint32> out;
    const Doc *d = doc();
    for (quint32 gid : m_follows)
        if (const FixtureGroup *src = d == nullptr ? nullptr : d->fixtureGroup(gid))
            if (src->fixtureList().contains(fixtureId))
                out << gid;
    return out;
}

QString FixtureGroup::plotViewToString(PlotView view)
{
    switch (view)
    {
        case PlotFront: return QStringLiteral("Front");
        case PlotAbove: return QStringLiteral("Above");
        case PlotAuto:  return QStringLiteral("Auto");
        case NoPlotView: break;
    }
    return QString();
}

FixtureGroup::PlotView FixtureGroup::stringToPlotView(const QString &str)
{
    return str == QLatin1String("Front") ? PlotFront
         : str == QLatin1String("Above") ? PlotAbove : PlotAuto;
}

void FixtureGroup::setPlotView(PlotView view)
{
    if (m_plotView == view)
        return;
    m_plotView = view;
    emit changed(this->id());
}

/****************************************************************************
 * Size
 ****************************************************************************/

void FixtureGroup::setSize(const QSize& sz)
{
    BetweenFrames hold(doc());
    m_size = sz;
    hold.done();
    emit changed(this->id());
}

QSize FixtureGroup::size() const
{
    return m_size;
}

/****************************************************************************
 * Load & Save
 ****************************************************************************/

/****************************************************************************
 * Group master
 ****************************************************************************/

void FixtureGroup::setMaster(bool on)
{
    if (on == m_master)
        return;
    m_master = on;
    emit masterChanged(m_id);
    emit changed(m_id);
}

void FixtureGroup::setMasterLevel(uchar level)
{
    if (level == m_masterLevel)
        return;
    m_masterLevel = level;
    emit masterChanged(m_id);
}

bool FixtureGroup::loader(QXmlStreamReader &xmlDoc, Doc* doc)
{
    bool result = false;

    FixtureGroup* grp = new FixtureGroup(doc);
    Q_ASSERT(grp != NULL);

    if (grp->loadXML(xmlDoc) == true)
    {
        doc->addFixtureGroup(grp, grp->id());
        result = true;
    }
    else
    {
        qWarning() << Q_FUNC_INFO << "FixtureGroup" << grp->name() << "cannot be loaded.";
        delete grp;
        result = false;
    }

    return result;
}

bool FixtureGroup::loadXML(QXmlStreamReader &xmlDoc)
{
    if (xmlDoc.name() != KXMLQLCFixtureGroup)
    {
        qWarning() << Q_FUNC_INFO << "Fixture group node not found";
        return false;
    }

    bool ok = false;
    quint32 id = xmlDoc.attributes().value(KXMLQLCFixtureGroupID).toString().toUInt(&ok);
    if (ok == false)
    {
        qWarning() << "Invalid FixtureGroup ID:" << xmlDoc.attributes().value(KXMLQLCFixtureGroupID).toString();
        return false;
    }

    // Assign the ID to myself
    m_id = id;
    QList<QPair<GroupHead, quint32> > offTheGrid;     // and their sub-groups

    while (xmlDoc.readNextStartElement())
    {
        QXmlStreamAttributes attrs = xmlDoc.attributes();
        if (xmlDoc.name() == KXMLQLCFixtureGroupHead)
        {
            bool xok = false, yok = false, idok = false, headok = false;
            int x = attrs.value("X").toString().toInt(&xok);
            int y = attrs.value("Y").toString().toInt(&yok);
            quint32 id = attrs.value("Fixture").toString().toUInt(&idok);
            quint32 subGroup = attrs.value("SubGroup").toString().toUInt();
            int head = xmlDoc.readElementText().toInt(&headok);

            // Don't use assignFixture() here because it assigns complete fixtures at once
            if (xok && yok && idok && headok && (x < 0 || y < 0))
            {
                // Off the grid, in a damaged file: it takes a free cell below
                offTheGrid << qMakePair(GroupHead(id, head), subGroup);
            }
            else if (xok == true && yok == true && idok == true && headok == true)
            {
                m_heads[QLCPoint(x, y)] = GroupHead(id, head);
                if (subGroup != 0)
                    m_headSubGroup[QLCPoint(x, y)] = subGroup;
            }
        }
        else if (xmlDoc.name() == KXMLQLCFixtureGroupSize)
        {
            bool xok = false, yok = false;
            int x = attrs.value("X").toString().toInt(&xok);
            int y = attrs.value("Y").toString().toInt(&yok);

            if (xok == true && yok == true)
                m_size = QSize(x, y);
            xmlDoc.skipCurrentElement();
        }
        else if (xmlDoc.name() == KXMLQLCFixtureGroupName)
        {
            m_name = xmlDoc.readElementText();
        }
        else if (xmlDoc.name() == KXMLQLCFixtureGroupPath)
        {
            m_path = xmlDoc.readElementText();
        }
        else if (xmlDoc.name() == KXMLQLCFixtureGroupOwner)
        {
            m_owner = RigOwner::fromXmlName(xmlDoc.readElementText());
        }
        else if (xmlDoc.name() == KXMLQLCFixtureGroupRole)
        {
            const QString text = xmlDoc.readElementText();
            m_role = HouseRole::fromXmlName(text);
            // A newer build's role: kept, written back.
            m_unknownRole = m_role == HouseRole::None ? text.trimmed() : QString();
        }
        else if (xmlDoc.name() == KXMLQLCFixtureGroupMaster)
        {
            m_master = true;
            bool ok = false;
            const int level = attrs.value(KXMLQLCFixtureGroupMasterLevel).toInt(&ok);
            m_masterLevel = ok ? uchar(qBound(0, level, 255)) : uchar(UCHAR_MAX);
            xmlDoc.skipCurrentElement();
        }
        else if (xmlDoc.name() == KXMLQLCFixtureGroupFollow)
        {
            bool gok = false;
            const quint32 gid = attrs.value(KXMLQLCFixtureGroupFollowGroup).toUInt(&gok);
            if (gok && gid != m_id && !m_follows.contains(gid))
                m_follows << gid;
            xmlDoc.skipCurrentElement();
        }
        else if (xmlDoc.name() == KXMLQLCFixtureGroupGridFollowsPlot)
        {
            m_plotView = stringToPlotView(attrs.value(KXMLQLCFixtureGroupPlotView).toString());
            xmlDoc.skipCurrentElement();
        }
        else
        {
            qWarning() << Q_FUNC_INFO << "Unknown fixture group tag:" << xmlDoc.name();
            xmlDoc.skipCurrentElement();
        }
    }

    // Lights saved off the grid stay in the group, in its first free cells
    int cell = 0;
    const int wide = qMax(1, m_size.width());
    for (const auto &off : std::as_const(offTheGrid))
    {
        while (m_heads.contains(QLCPoint(cell % wide, cell / wide)))
            ++cell;
        const QLCPoint at(cell % wide, cell / wide);
        m_heads[at] = off.first;
        if (off.second != 0)
            m_headSubGroup[at] = off.second;
        m_size = QSize(wide, qMax(m_size.height(), at.y() + 1));
    }

    return true;
}

bool FixtureGroup::saveXML(QXmlStreamWriter *doc)
{
    Q_ASSERT(doc != NULL);

    /* Fixture Group entry */
    doc->writeStartElement(KXMLQLCFixtureGroup);
    doc->writeAttribute(KXMLQLCFixtureGroupID, QString::number(this->id()));

    /* Name */
    doc->writeTextElement(KXMLQLCFixtureGroupName, name());

    if (m_path.isEmpty() == false)
        doc->writeTextElement(KXMLQLCFixtureGroupPath, m_path);

    // Only when set: a show that never says is byte-identical.
    if (m_owner != RigOwner::Unset)
        doc->writeTextElement(KXMLQLCFixtureGroupOwner, RigOwner::xmlName(m_owner));
    if (m_role != HouseRole::None)
        doc->writeTextElement(KXMLQLCFixtureGroupRole, HouseRole::xmlName(m_role));
    else if (!m_unknownRole.isEmpty())
        doc->writeTextElement(KXMLQLCFixtureGroupRole, m_unknownRole);

    /* Group master: only when there is one (QLC+ 4 skips the tag) */
    if (m_master)
    {
        doc->writeStartElement(KXMLQLCFixtureGroupMaster);
        doc->writeAttribute(KXMLQLCFixtureGroupMasterLevel, QString::number(m_masterLevel));
        doc->writeEndElement();
    }

    /* What it follows: only when it does (0.6 and QLC+ 4 skip the tags) */
    for (quint32 gid : std::as_const(m_follows))
    {
        doc->writeStartElement(KXMLQLCFixtureGroupFollow);
        doc->writeAttribute(KXMLQLCFixtureGroupFollowGroup, QString::number(gid));
        doc->writeEndElement();
    }
    if (m_plotView != NoPlotView)
    {
        doc->writeStartElement(KXMLQLCFixtureGroupGridFollowsPlot);
        if (m_plotView != PlotAuto)
            doc->writeAttribute(KXMLQLCFixtureGroupPlotView, plotViewToString(m_plotView));
        doc->writeEndElement();
    }

    /* Matrix size */
    doc->writeStartElement(KXMLQLCFixtureGroupSize);
    doc->writeAttribute("X", QString::number(size().width()));
    doc->writeAttribute("Y", QString::number(size().height()));
    doc->writeEndElement();

    /* Fixture heads (const iteration: read-only, avoids detaching a map that
     *  may be implicitly shared with an editor undo snapshot) */
    QMap <QLCPoint,GroupHead>::const_iterator it = m_heads.constBegin();
    for (; it != m_heads.constEnd(); ++it)
    {
        QLCPoint pt = it.key();
        GroupHead head = it.value();
        /* A venue's house fixture fills the group only in that venue: its
           head is in the venue's file, not the show's (docs/design/VENUES.md section 4). */
        if (this->doc() != NULL && this->doc()->isVenueFixture(head.fxi))
            continue;
        doc->writeStartElement(KXMLQLCFixtureGroupHead);
        doc->writeAttribute("X", QString::number(pt.x()));
        doc->writeAttribute("Y", QString::number(pt.y()));
        doc->writeAttribute("Fixture", QString::number(head.fxi));
        const quint32 sg = m_headSubGroup.value(pt, 0);
        if (sg != 0)
            doc->writeAttribute("SubGroup", QString::number(sg));
        doc->writeCharacters(QString::number(head.head));
        doc->writeEndElement();
    }

    doc->writeEndElement();

    return true;
}
