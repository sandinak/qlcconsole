/*
  Q Light Controller Plus - qlcconsole
  housearea.h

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

#ifndef HOUSEAREA_H
#define HOUSEAREA_H

#include <QString>
#include <QList>
#include <QVector3D>

#include "qlcengine_export.h"

class QXmlStreamReader;
class QXmlStreamWriter;

/** @addtogroup engine Engine
 * @{
 */

/**
 * A floor of the house that is not at the stage deck's height: the audience
 * floor in front of a raised stage, a raked house, an orchestra pit.
 *
 * Heights in the show are measured from the stage deck, the way a crew
 * measures trims (the deck at the plaster line and centre line is 0). The
 * deck is everywhere a house area is not; a house area replaces it over its
 * floor rectangle (stage metres, +X stage left, +Y downstage), at its own
 * height relative to the deck -- usually below it, so negative.
 *
 *  - Flat: one height over the whole area (a flat house floor).
 *  - Rake: @c height at its front edge (nearest the stage, its upstage edge)
 *    rising, or falling, in a straight line to @c backHeight at its back
 *    (downstage) edge. Rows of seats on a slope.
 *  - Pit: one height, like Flat, drawn and named as a pit.
 *
 * Where two areas overlap the one added later is on top (a pit cut into a
 * flat house floor is added after it). Saved with the show
 * (MonitorProperties), like the no-light zones. Decided (can change): not in
 * the venue file yet.
 */
struct QLC_ENGINE_EXPORT HouseArea
{
    enum Kind { Flat = 0, Rake = 1, Pit = 2 };

    quint32 id = 0;
    QString name;
    float x = 0.0f, y = 0.0f;           ///< the upstage-stage-right corner of the floor rectangle
    float width = 6.0f, depth = 6.0f;   ///< along X, along Y
    float height = -1.0f;               ///< floor height at the front edge, from the stage deck (+ up)
    float backHeight = -1.0f;           ///< a rake's floor height at the back edge; others ignore it
    int kind = Flat;

    static QString kindToString(int kind);
    static int stringToKind(const QString &s);
    static QString kindLabel(int kind);
    /** "House floor", "Rake", "Orchestra pit": a new area's name. */
    static QString defaultName(int kind);

    /** Whether the floor point (@a px, @a py) is over this area. */
    bool contains(float px, float py) const;
    /** The floor's height at (@a px, @a py), from the stage deck; clamped
     *  to the area's edges (callers ask inside it). */
    float surfaceAt(float px, float py) const;
    /** The highest and lowest points of its floor. */
    float topZ() const;
    float bottomZ() const;
    /** The floor's upward normal (a rake leans toward the stage). */
    QVector3D normal() const;

    bool operator==(const HouseArea &o) const;
    bool operator!=(const HouseArea &o) const { return !(*this == o); }

    void saveXML(QXmlStreamWriter *w) const;
    /** Reads one <HouseArea> element (leaves the reader at its end). */
    static bool loadXML(QXmlStreamReader &r, HouseArea &a);
};

/**
 * The ground under the rig: the stage deck at 0 wherever no house area is,
 * the house areas' floors where they are. Platforms stand on it, and a beam
 * coming down stops on it (or on the wall where a lower floor meets a higher
 * one: the front of the stage seen from the house, a pit's sides).
 *
 * @a areas in the order they stack (later on top): MonitorProperties hands
 * them over in id order. With no areas every answer is the old one: the
 * ground is the deck, z = 0.
 */
namespace HouseGround
{
    /** The area on top at (@a x, @a y), or nullptr where the ground is the deck. */
    QLC_ENGINE_EXPORT const HouseArea *areaAt(const QList<HouseArea> &areas, float x, float y);
    /** The ground's height at (@a x, @a y): 0 on the deck. */
    QLC_ENGINE_EXPORT float heightAt(const QList<HouseArea> &areas, float x, float y);
    /** The lowest ground anywhere: 0 with no area below the deck. */
    QLC_ENGINE_EXPORT float lowest(const QList<HouseArea> &areas);
    /** Where the ray from @a p along @a d (any length) first meets the
     *  ground, as a distance along @a d in its own units: true when it does
     *  within (@a minT, @a maxT]. @a normal, when given, is the face it hits
     *  (up for a floor, level for a wall), facing the ray. */
    QLC_ENGINE_EXPORT bool rayHit(const QList<HouseArea> &areas, const QVector3D &p, const QVector3D &d,
                                  double minT, double maxT, double &t, QVector3D *normal = nullptr);
}

/** @} */

#endif
