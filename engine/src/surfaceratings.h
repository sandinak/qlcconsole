/*
  Q Light Controller Plus
  surfaceratings.h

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

#ifndef SURFACERATINGS_H
#define SURFACERATINGS_H

#include <QString>
#include <QList>
#include <QHash>

#include "qlcengine_export.h"

/** @addtogroup engine Engine
 * @{
 */

/**
 * How well each board does each job, 5 (the best way to do it) down to 0
 * (cannot), as docs/design/SURFACE_DEFAULTS.md section 5 defines it. Data:
 * each built-in layout (resources/inputprofiles/layouts/<board>.layout.json)
 * carries a "ratings" block ({"order": 1, "cells": {"go": [5, "reason"], ...}});
 * the pads, which have no layout, have Sony-Gamepads.ratings.json.
 * The help table in docs/features/control-surfaces.md is generated from
 * them (markdownTable(), held by surfaceratings_test), and the Control
 * surfaces map shows a board's ratings as a tooltip (tooltip()).
 */
class QLC_ENGINE_EXPORT SurfaceRatings
{
public:
    /** One job a board can be rated for ("go", "stop", "gm", "groups",
     *  "cues", "timeline", "build"), in the order the table has them. */
    struct Feature
    {
        QString key;
        QString label;
    };

    struct Cell
    {
        int score = -1;         //!< 0..5; -1 not rated
        QString why;
    };

    struct Board
    {
        QString name;           //!< "iCON P1-M"
        QString profile;        //!< the input profile's name; empty for the pads
        int order = 0;          //!< its row in the table
        QHash<QString, Cell> cells;

        bool isValid() const { return !name.isEmpty() && !cells.isEmpty(); }
    };

    static QList<Feature> features();
    /** Every rated board, in table order. */
    static QList<Board> all();
    /** The rated board of input profile @p profileName; invalid when it has none. */
    static Board forProfile(const QString &profileName);

    /** "GO / Back, GM, Group levels": the jobs the board scores 4 or 5 for. */
    static QString goodFor(const Board &board);
    /** The jobs it scores 0 or 1 for. */
    static QString notFor(const Board &board);
    /** The board's ratings as rich text, for a tooltip. */
    static QString tooltip(const Board &board);
    /** The table of the help (docs/features/control-surfaces.md, between
     *  its ratings markers), one row per board. */
    static QString markdownTable();
};

/** @} */

#endif
