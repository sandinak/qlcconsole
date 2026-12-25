/*
  Q Light Controller Plus
  plotstack.h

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

#ifndef PLOTSTACK_H
#define PLOTSTACK_H

#include <QList>
#include <QHash>
#include <QString>
#include <QStringList>

class MonitorProperties;

/** \addtogroup ui_mon DMX Monitor
 * @{
 */

/** What draws over what on the plot, from the order of Plot Layers: the top of
 *  the list is on top. First the layers, then what is in a layer or a group,
 *  as they are listed. What is hung on a structure draws over it, as it is
 *  listed under it.
 *
 *  In one place, things nobody ordered go by kind, as the plot always drew
 *  them: targets, lights, power, trusses, stands, towers, scenery, decks,
 *  pictures. So does a thing added later among ones that were ordered. */
namespace PlotStack
{
    struct Thing
    {
        QString kind;           ///< "fixture", "truss", "platform"...
        quint32 id = 0;
        quint32 layerId = 0;
        quint32 groupId = 0;    ///< the group it is directly in, 0 for none
        QString on;             ///< key() of what it is mounted on, or empty
        double  height = 0;     ///< its kind's own z on the plot
    };

    /** "kind:id", as MonitorProperties::drawOrder() keeps it. */
    QString key(const QString &kind, quint32 id);

    /** The key of what @p kind / @p id is mounted on, or empty. */
    QString mountOf(const MonitorProperties *props, const QString &kind, quint32 id);

    /** The keys of @p things and of the groups they are in, top first. A
     *  group's key comes after everything in it. */
    QStringList topToBottom(const MonitorProperties *props, const QList<Thing> &things);
}

/** @} */

#endif
