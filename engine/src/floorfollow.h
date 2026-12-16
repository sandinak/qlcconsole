/*
  Q Light Controller Plus
  floorfollow.h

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

#ifndef FLOORFOLLOW_H
#define FLOORFOLLOW_H

#include <QPointF>
#include <QVector3D>
#include <QString>
#include <QVector>

#include "qlcengine_export.h"

class Doc;
class Fixture;

/** @addtogroup engine Engine
 * @{
 */

/**
 * The follow spot's floor lights: the lights in the floor under the
 * subject come up as they walk over them (docs/design/FLOOR_FOLLOW.md).
 *
 * A FLOOR LIGHT is a light that cannot point (no pan or tilt) rigged in or
 * on what people walk on: on a riser or a step (its face or its top, inside
 * a clear-topped step too), standing on a deck, or placed free on the
 * floor (no higher than kFloorBand). The LED bars in the steps are the case
 * it was made for; an uplight on the deck is another. A light on a truss,
 * a pipe, a tower or a hanger never is, however low it hangs.
 *
 * A bar is followed CELL BY CELL: each head where the rig view draws it
 * (RigHeads::headPositions()), so the part of the bar the subject stands
 * by lights and the rest stays down. A one-head light by its centre
 * (RigHeads::fixtureCentre()).
 *
 * The level is a share (0..1) of what the scene gives the light: the
 * followspot effect turns it into a dimmer (or a head's level) multiplier,
 * so the look's colour and level stay the scene's. Distances are on the
 * floor plan (the subject's height does not count: "under" them).
 *
 * Pure arithmetic over a list of distances, no allocation beyond the
 * answer: worked out again only when the subject moves.
 */
namespace FloorFollow
{
    /** 18 in (0.4572 m): "a foot or two" around the subject. */
    constexpr double kDefaultRadiusM = 0.4572;
    /** The least radius the level is worked out with (5 cm): none would
     *  divide by zero. */
    constexpr double kLeastRadiusM = 0.05;
    /** A free-placed light no higher than this (metres) is on the floor. */
    constexpr double kFloorBand = 0.5;

    /** Which floor lights come up. Off is every older show. */
    enum Mode
    {
        Off = 0,        ///< none: the follow spot leaves them to the scene
        WithinRadius    ///< every floor cell close to the subject, by its distance
    };

    /** The value a 0.7 pre-release saved for its third mode, "Nearest"
     *  (dropped): such a look reads as Within Radius. */
    constexpr int kDroppedOneCellMode = 2;

    /** The look's settings (its effect parameters). */
    struct Settings
    {
        int mode = Off;
        double radiusM = kDefaultRadiusM;   ///< full level within, out at twice it
    };

    /** The parameter names, as followspot.js declares them. */
    QLC_ENGINE_EXPORT QString modeKey();
    QLC_ENGINE_EXPORT QString radiusKey();     ///< centimetres, like the look's other lengths
    QLC_ENGINE_EXPORT QString fadeKey();       ///< milliseconds (the script's own)

    /** The settings from parameter values (QMap or QHash of name -> value). */
    template <typename Map>
    Settings fromParams(const Map &values)
    {
        Settings s;
        s.mode = int(values.value(modeKey(), 0.0) + 0.5);
        if (s.mode == kDroppedOneCellMode)
            s.mode = WithinRadius;
        else if (s.mode < Off || s.mode > WithinRadius)
            s.mode = Off;
        const double cm = values.value(radiusKey(), kDefaultRadiusM * 100.0);
        s.radiusM = cm > 0.0 ? cm / 100.0 : kDefaultRadiusM;
        return s;
    }

    /** A light that cannot point: no pan or tilt channel in its mode. */
    QLC_ENGINE_EXPORT bool cannotPoint(const Fixture *fx);

    /** @p fid is a floor light (see above). False for an unknown fixture,
     *  one with no mode, or one with nowhere on the plot. */
    QLC_ENGINE_EXPORT bool isFloorLight(Doc *doc, quint32 fid);

    /** Where each of @p fid's heads stands on the floor plan (metres), by
     *  head: its cell along a bar, or the light's centre for a one-head
     *  light. Empty for an unknown fixture. */
    QLC_ENGINE_EXPORT QVector<QPointF> cellPoints(Doc *doc, quint32 fid);

    /** Where a target on light @p fid stands (a target bound to a fixture,
     *  docs/design/FLOOR_FOLLOW.md phase 2: an uplight as a focus point):
     *  the middle of the top of its body, where a beam aimed at it lands on
     *  it -- its centre, raised by half its height (the definition's, 0.1 m
     *  when it gives none) unless it hangs. False for an unknown fixture or
     *  one the plot does not have. */
    QLC_ENGINE_EXPORT bool markPoint(Doc *doc, quint32 fid, QVector3D &at);

    /** The level for a cell @p distM from the subject: 1 within the radius,
     *  falling evenly to 0 at twice it. */
    QLC_ENGINE_EXPORT double level(double distM, double radiusM);

    /** The level of each cell, @p distM its distance from the subject (a
     *  negative one: not a floor cell, level 0). Off: all 0. */
    QLC_ENGINE_EXPORT QVector<double> levels(const Settings &s, const QVector<double> &distM);

    /** "Off", "Within radius" (the editor's names). */
    QLC_ENGINE_EXPORT QString modeName(int mode);
}

/** @} */

#endif
