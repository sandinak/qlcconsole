/*
  Q Light Controller Plus
  lightsasgroup.h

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

#ifndef LIGHTSASGROUP_H
#define LIGHTSASGROUP_H

#include <QCoreApplication>
#include <QHash>
#include <QList>

#include "qlcengine_export.h"

class Doc;

/** @addtogroup engine Engine
 * @{
 */

/**
 * Lights picked or named one by one that are all of a group's go on a cue as
 * that group, so what the group gets later follows (the owner, 2026-12-29).
 * What has been said and asked about it, once for the command line and for
 * Use in Cue between them (ProgrammerController::lightsAsGroup()): the reason
 * in full the first time, and which group it is when several have just those
 * lights. Both hold till the app quits; another show has groups of its own.
 */
class QLC_ENGINE_EXPORT LightsAsGroup final
{
    Q_DECLARE_TR_FUNCTIONS(LightsAsGroup)

public:
    explicit LightsAsGroup(const Doc *doc) : m_doc(doc) { }

    /** The groups that have just @a lights, by name. */
    QList<quint32> groups(const QList<quint32> &lights) const;
    /** The one they go on as: the only one, or of several the one mean() was
     *  told. FixtureGroup::invalidId(): none, or it has to be asked. */
    quint32 group(const QList<quint32> &lights) const;
    /** @a lights are @a group, of the several that have them. */
    void mean(const QList<quint32> &lights, quint32 group);
    /** "These 6 lights are 2 groups. Which one?" */
    static QString question(int lights, int groups);

    /** "These 6 lights are that group, so changes to it will follow.", and
     *  "" once it has been said. */
    QString whyOnce(int lights);

    /** Another show. */
    void forget() { m_meant.clear(); }

private:
    const Doc *m_doc;
    QHash<QList<quint32>, quint32> m_meant;     //!< the lights, in order
    bool m_said = false;
};

/** @} */

#endif
