/*
  qlcconsole
  deletedrig.h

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

#ifndef DELETEDRIG_H
#define DELETEDRIG_H

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QMap>
#include <QPair>
#include <QString>
#include <QStringList>

#include "controlmap.h"
#include "fixturegroup.h"
#include "focusobservation.h"
#include "grouphead.h"
#include "monitorproperties.h"
#include "scenevalue.h"
#include "qlcengine_export.h"

class Doc;

/** @addtogroup engine Engine
 * @{
 */

/**
 * Fixtures and fixture groups deleted from a show, with all the show held
 * about them, so an undo puts them back as if they had never gone.
 *
 * Doc::deleteFixture() takes a light out of everything that names it: its
 * place on the plot, its aim, its glass, its circuit, its park, every group
 * and channel group, and the values scenes, sequences and EFXs hold for it.
 * What names it by number only (a cue's layer, a focus call, a spotter, a
 * curtain's driver) keeps the number, so it finds the light again once that
 * number is back: a light is always put back under its own.
 *
 * Put back by adding what is missing, never by laying an old copy over
 * something: a scene or a group changed in between keeps the change.
 */
class QLC_ENGINE_EXPORT DeletedRig
{
public:
    /** Delete @a groupIds and @a fixtureIds from @a doc, remembering them.
     *  Ids that aren't in the show are passed over. */
    static DeletedRig take(Doc *doc, const QList<quint32> &fixtureIds, const QList<quint32> &groupIds);

    /** Put it all back. The names of the lights that came back without their
     *  address, because something else is on it now. */
    QStringList putBack(Doc *doc) const;

    bool isEmpty() const { return m_fixtures.isEmpty() && m_groups.isEmpty(); }
    /** What take() deleted, in the order asked for */
    QList<quint32> fixtureIds() const;
    QList<quint32> groupIds() const;

private:
    struct Light
    {
        quint32 id = 0;
        QByteArray xml;
        bool onPlot = false;
        FixturePreviewItem item;
        bool hasRig = false;
        FixtureRigProps rig;
        bool hasTurn = false;
        int turn = 0;
        QMap<QPair<quint32, int>, QString> gobos;
        QMap<QPair<quint32, int>, QString> goboNames;
        QList<FocusObservation> focus;
        int powerSource = -1;
        int powerCircuit = -1;
        QHash<quint32, uchar> parked;
    };
    struct Group
    {
        quint32 id = 0;
        QByteArray xml;
        QList<ControlMap::Binding> strips;      ///< the board strips it was on
        QList<bool> placed;                     ///< put there by the board, not by hand
    };
    /** A group that stays: what it loses. */
    struct Member
    {
        quint32 id = 0;
        QMap<QLCPoint, GroupHead> heads;        ///< the deleted lights'
        QMap<QLCPoint, quint32> subGroups;
        QList<quint32> follows;                 ///< all it followed
    };
    struct Channels
    {
        quint32 id = 0;
        QList<SceneValue> before;
    };
    struct SceneLights
    {
        quint32 id = 0;
        QList<quint32> before;                  ///< its own lights, in order (a look fans out in it)
        QList<SceneValue> values;               ///< the deleted lights'
    };
    struct EfxLight
    {
        int index = 0;
        QByteArray xml;
    };
    struct EfxLights
    {
        quint32 id = 0;
        QList<EfxLight> lights;
    };
    struct SequenceValues
    {
        quint32 id = 0;
        QList<QList<SceneValue>> before;        ///< per step
    };

    void restoreGroups(Doc *doc) const;
    void restoreFunctions(Doc *doc) const;

    QList<Light> m_fixtures;
    QList<Group> m_groups;
    QList<Member> m_members;
    QList<Channels> m_channels;
    QList<SceneLights> m_scenes;
    QList<EfxLights> m_efxs;
    QList<SequenceValues> m_sequences;
};

/** @} */

#endif
