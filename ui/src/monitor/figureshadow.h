/*
  Q Light Controller Plus
  figureshadow.h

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

#ifndef FIGURESHADOW_H
#define FIGURESHADOW_H

#include <QVarLengthArray>
#include <QVector2D>
#include <QVector3D>
#include <QVector>
#include <QPointF>
#include <QList>
#include <functional>

#include "effectinstance.h"

class MonitorProperties;
class QPainter;
class QColor;
class Doc;

/**
 * How the rig view and the plot draw a Shadow that is playing
 * (docs/design/SHADOW.md): the person cut out of the light's pool, and the
 * mark to stand on with the line from the light to the top of the shadow.
 */
namespace FigureShadow
{
    /** Somebody the view draws (humanFigureLofts()). */
    struct Body
    {
        QVector3D foot;
        float tall = 1.75f;
        QVector2D facing;
    };

    /** A convex part of a body as light sees it: the planes through the
     *  light round it, their inner sides towards it. */
    struct Part
    {
        QVarLengthArray<QVector3D, 16> sides;
        float from = 0.0f;          ///< how far off it begins, metres
    };

    /** What of @p body a light at @p light with its field @p half radians to
     *  either side of @p dir has in it. */
    void add(const QVector3D &light, const QVector3D &dir, double half, const Body &body, QVector<Part> &out);

    /** A corner of a lit piece: where it lies, and how lit it is. */
    struct Corner
    {
        QVector3D q;
        double a = 0.0;
    };
    typedef QVarLengthArray<Corner, 12> Piece;

    /** What is left lit of the triangle @p a @p b @p c past @p parts. */
    QVector<Piece> cut(const Corner &a, const Corner &b, const Corner &c, const QVector3D &light,
                       const QVector<Part> &parts);

    /** The marks of the Shadows playing: a taped cross to stand on, the line
     *  from the light over their head there to the top of the shadow, and how
     *  tall that is. @p at: a place in the world, on the view. */
    void drawMarks(QPainter &p, Doc *doc, const QList<EffectInstance::Shadow> &shadows, const QColor &ink,
                   const std::function<QPointF(const QVector3D &)> &at);
}

#endif
