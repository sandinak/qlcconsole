/*
  Q Light Controller Plus
  flightpath.h

  The way a thrown ball goes, drawn on the plot and in the rig view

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

#ifndef FLIGHTPATH_H
#define FLIGHTPATH_H

#include <QPolygonF>
#include <QVector3D>
#include <QVector>
#include <QList>

#include "../qlcui_export.h"

class QPainter;
class Doc;

/** @addtogroup ui_mon DMX Monitor
 * @{
 */

/**
 * The way a Throw's ball goes (Flight, docs/design/THROW.md), while the cue
 * or look with one is open in Design: a dashed line from who throws it to
 * where it lands, and a circle its Size at the middle of it. Worked out as it
 * is drawn, from where the two targets are now, so it moves as they are
 * dragged.
 */
namespace FlightPath
{
    struct Way
    {
        quint32 scene = 0xFFFFFFFF;
        quint32 effect = 0xFFFFFFFF;    ///< its palette
        QVector<QVector3D> points;      ///< metres, from one end to the other
        float size = 0.0f;              ///< metres: within this of it a light has all of it
    };
    /** The scenes of @p scenes (ids) that throw one: what the views keep. */
    QLC_UI_EXPORT QList<quint32> throwing(Doc *doc, const QList<quint32> &scenes);
    /** The ways the balls of @p scenes go; none outside Design. */
    QLC_UI_EXPORT QList<Way> ways(Doc *doc, const QList<quint32> &scenes);
    /** One of them, already on the paper: @p line its points, @p radius its
     *  size there. */
    void draw(QPainter &painter, const QPolygonF &line, double radius);
}

/** @} */

#endif
