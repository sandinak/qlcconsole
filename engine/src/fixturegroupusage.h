/*
  Q Light Controller Plus
  fixturegroupusage.h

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

#ifndef FIXTUREGROUPUSAGE_H
#define FIXTUREGROUPUSAGE_H

#include <QPointer>
#include <QObject>
#include <QString>
#include <QList>
#include <QHash>
#include <QSet>
#include <functional>

#include "qlcengine_export.h"

class Doc;

/** @addtogroup engine Engine
 * @{
 */

/**
 * Where each fixture group is used in the show (the Fixtures tab's "Used"
 * column). One index of every reference to a group, built on demand and kept
 * until something that can change a reference is edited: asking costs
 * nothing once it is built, and an edit only marks it stale (changed() is
 * emitted once, then again after the next read), so nothing walks the
 * functions on a repaint.
 *
 * A use is one place, once: a scene (its groups or its look scope), an RGB
 * Matrix, a Show Tree layer (or a Looks section's look), a group set, a
 * group master, a control surface fader or flash button, a focus call, a
 * group that holds it as a sub-group, a stage group bound to it. Hidden
 * functions (the Show Tree's own layer scenes) are not counted: the layer
 * is. What lives in the UI (Virtual Console sliders) joins through
 * addSource().
 */
class QLC_ENGINE_EXPORT FixtureGroupUsage final : public QObject
{
    Q_OBJECT

public:
    /** In the order a tooltip lists them */
    enum Kind
    {
        SceneUse = 0,       //!< a scene's groups, or the group a look is scoped to
        EffectUse,          //!< an RGB Matrix on the group
        CueUse,             //!< a Show Tree cue's layer on it (or on a set it is in)
        LookUse,            //!< a Looks section's look's layer
        SetUse,             //!< a group set it is a member of
        MasterUse,          //!< its own intensity master
        SurfaceUse,         //!< a control surface fader or flash button
        VirtualConsoleUse,  //!< a Virtual Console slider (from a source)
        FocusUse,           //!< a focus call
        ParentUse,          //!< another group holding it as a sub-group
        StageUse,           //!< a stage group bound to it (Fixture Studio)
        KindCount
    };

    struct Use
    {
        Kind kind = SceneUse;
        quint32 id = 0xFFFFFFFF;    //!< the function, cue, set, call or group (by kind)
        quint32 list = 0xFFFFFFFF;  //!< CueUse / LookUse: the cue list
        QString name;               //!< as a person reads it
        QString plain;              //!< CueUse / LookUse: the cue alone, without its layers
    };

    explicit FixtureGroupUsage(Doc *doc);

    /** How many places use group @a groupId (0: nowhere) */
    int count(quint32 groupId) const;
    /** Where, by kind then name */
    QList<Use> uses(quint32 groupId) const;

    /** The Show Tree cues that light any of @a groupIds, by one of them or by
     *  a group that keeps up with one: each cue once, named without its
     *  layers. */
    QList<Use> cues(const QList<quint32> &groupIds) const;

    /** Whether anything names group @a groupId, there or deleted: a use as
     *  above, a hidden scene or a reusable layer. Its number is not free. */
    bool isNamed(quint32 groupId) const;

    /** The Show Tree cues that light any of @a fixtureIds, picked on their
     *  own in a layer (or a set), or in a group a layer is on: each cue
     *  once, named without its layers. */
    QList<Use> fixtureCues(const QList<quint32> &fixtureIds) const;

    /** The fixtures something names on their own, there or deleted: a cue's
     *  or a reusable layer, a set, a focus call, a scene, a curtain or a
     *  candle one drives. */
    QSet<quint32> namedFixtures() const;

    /** The kind in words: "Scenes", "Show Tree cues"... */
    static QString kindName(Kind kind);

    /** What the UI knows about, added to the index each time it is built:
     *  @a fn appends (group id, use) pairs. Dropped when @a owner goes. */
    using Source = std::function<void(QList<QPair<quint32, Use>> &)>;
    void addSource(QObject *owner, const Source &fn);

    /** Mark the index stale (emits changed() once, until it is read again).
     *  Done for you on every edit that can change a reference. */
    void invalidate();

    /** How many times the index was built: tests' proof it is cached. */
    int builds() const { return m_builds; }

signals:
    /** A reference may have changed: read count() again. */
    void changed();

private:
    void rebuild() const;

    Doc *m_doc;
    mutable bool m_dirty = true;
    mutable int m_builds = 0;
    mutable QHash<quint32, QList<Use>> m_uses;
    mutable QSet<quint32> m_named;
    /** Per fixture picked on its own: the cues that pick it, in show order. */
    mutable QHash<quint32, QList<Use>> m_fixtureCues;
    mutable QSet<quint32> m_namedFixtures;
    struct SourceEntry { QPointer<QObject> owner; Source fn; };
    QList<SourceEntry> m_sources;
};

/** @} */

#endif
