/*
  Q Light Controller Plus
  layerreach.h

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

#ifndef LAYERREACH_H
#define LAYERREACH_H

#include <QStringList>
#include <QString>
#include <QList>

#include "showtreemodel.h"
#include "qlcui_export.h"

class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * What a layer's lights can and can't do, in words, for its page: the rows
 * nothing in the layer has fold into one line, a mixed layer says which of
 * its lights a row is for, and lights that can't move say where they point
 * (docs/design/LAYER_PAGE_ROWS.md).
 */
namespace LayerReach
{
    /** What a light with an attribute of @p key has, as a list ends: "gobo",
     *  "focus, frost or iris". */
    QLC_UI_EXPORT QString words(const QStringList &keys);

    /** The one sentence for rows nothing here has: "These lights have no gobo
     *  or zoom." Empty with no @p keys. */
    QLC_UI_EXPORT QString noneOfThese(const QStringList &keys, int lights);

    /** @p target's lights whose definition isn't on this computer: they stand
     *  in as dimmers, and nobody can say what they have. */
    QLC_UI_EXPORT QList<quint32> unknown(Doc *doc, const ShowTree::Target &target);

    /** After noneOfThese(), about them: "Not counting Lanterns: their
     *  definition is missing." Empty with none. */
    QLC_UI_EXPORT QString notCounting(Doc *doc, const ShowTree::Target &target, const QList<quint32> &unknown);

    /** The same as a short line for the page: "Definitions missing: Lanterns". */
    QLC_UI_EXPORT QString missing(Doc *doc, const ShowTree::Target &target, const QList<quint32> &unknown);

    /** Beside a value none of the lights can play: "no gobo". */
    QLC_UI_EXPORT QString noneHere(const QString &key);

    /** Beside a row only some of @p target's lights have (@p misses don't):
     *  "Spots only", or "all but Front Pars", or "8 of 12 lights" where neither
     *  has a short name. */
    QLC_UI_EXPORT QString onlySome(Doc *doc, const ShowTree::Target &target, const QList<quint32> &misses);

    /** Where @p target's fixed lights (@p misses: no pan or tilt) point:
     *  "Fixed: all 4 point centre stage." for a layer of nothing else, or
     *  "Front Pars are fixed: centre stage." beside lights that move. Empty
     *  when no one can say (none is on the plot, or none is a light with a
     *  beam). @p lights: the ones it is about. */
    QLC_UI_EXPORT QString whereFixed(Doc *doc, const ShowTree::Target &target, const QList<quint32> &misses,
                                     QList<quint32> *lights = nullptr);
}

/** @} */

#endif
