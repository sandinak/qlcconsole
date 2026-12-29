/*
  Q Light Controller Plus
  pickmark.h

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

#ifndef PICKMARK_H
#define PICKMARK_H

#include <QCoreApplication>
#include <QPolygonF>
#include <QString>
#include <QColor>
#include <QRectF>
#include <QHash>
#include <QList>
#include <QSet>

class QPainter;
class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * How a picked light looks on the plot and in the rig view while designing
 * (UX-43): an outline and its group's name once, the same in both. The
 * outline is a neutral line round the light and never touches it, so a pick
 * can't be read as a change of the lighting. In Operate neither view draws
 * it.
 */
namespace PickMark
{
    /** The line, and the darker one under it that shows it on a light
     *  background. */
    QColor line();
    QColor underLine();

    /** Round the light that covers @a points (pixels): their hull, a little
     *  larger, never smaller than can be seen. */
    void drawOutline(QPainter &p, const QPolygonF &points);
    /** Round a blue count of radius @a r at @a centre that hides picked
     *  lights. */
    void drawRing(QPainter &p, const QPointF &centre, qreal r);
    qreal ringReach();      //!< How far outside the count its ring goes.
}

/** The names written beside the picked lights. Worked out when the pick
 *  changes (whole groups are looked up in the show), placed every frame. */
class PickNames final
{
    Q_DECLARE_TR_FUNCTIONS(PickNames)

public:
    struct Plate
    {
        QRectF around;      //!< The lights it names, in pixels.
        QString text;
    };

    void set(const Doc *doc, const QList<quint32> &fixtureIds);

    /** The names for the lights at @a at (pixels; only what is on the
     *  picture). One whole group: "T-Spots · 8", and where it stands
     *  apart on the picture, one for each part: "3 of 6". A few loose lights:
     *  each its own name. Anything mixed: one name for all of it, in the
     *  command line's words (SelectionShape::words()). */
    QList<Plate> plates(const QHash<quint32, QRectF> &at) const;

    /** The lights that get a name each. */
    bool namesAlone(quint32 fid) const { return m_alone.contains(fid); }

private:
    QString m_words;                    //!< A mixed pick's one name.
    QString m_group;                    //!< One whole group: its name...
    QList<quint32> m_members;           //!< ...and its lights.
    QList<quint32> m_loose;             //!< A few lights, in their order...
    QHash<quint32, QString> m_alone;    //!< ...and what each is called.
};

/** @} */

#endif
