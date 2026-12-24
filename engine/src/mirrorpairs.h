/*
  Q Light Controller Plus
  mirrorpairs.h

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

#ifndef MIRRORPAIRS_H
#define MIRRORPAIRS_H

#include <QVector3D>
#include <QVector>

/** @addtogroup engine Engine
 * @{
 */

/**
 * Which heads mirror each other, left and right of a line running up- and
 * downstage: for an effect whose ragged front matches both sides (Fire
 * Spread's Edge Match). A rig is never hung to the millimetre, so a head's
 * partner is the head nearest its mirrored place, within REACH.
 */
class MirrorPairs
{
public:
    struct Head
    {
        QVector3D pos;      //!< where it stands, metres
        int kind = 0;       //!< only heads of one kind are paired
        bool placed = true; //!< false: never paired
    };

    /** How far from its mirrored place a head's partner may stand (metres). */
    static constexpr double REACH = 1.0;

    /** Each head's partner across x = @p lineX (an index into @p heads), -1
     *  without one. Partners are on opposite sides of the line, nearest
     *  first, and always each other's. */
    static QVector<int> find(const QVector<Head> &heads, double lineX);
};

/** @} */

#endif
