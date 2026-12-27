/*
  Q Light Controller Plus
  gellibrary.h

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

#ifndef GELLIBRARY_H
#define GELLIBRARY_H

#include <QColor>
#include <QList>
#include <QString>
#include <QStringList>
#include "qlcengine_export.h"

/** @addtogroup engine Engine
 * @{
 */

/**
 * The gel swatch books: Lee, Rosco (Roscolux, Cinegel, Roscolene, E-Colour+)
 * and GAM, each gel's colour as measured over a tungsten lamp (CIE x, y)
 * and its transmission. Built in (resources/colorfilters/gels.json, made
 * by tools/gels/make-gels.py from the MIT-licensed lighting_filters
 * dataset).
 */
class QLC_ENGINE_EXPORT GelLibrary
{
public:
    struct Gel
    {
        QString code;           ///< "L201", "R80", "G480", "E201"
        QString brand;          ///< "Lee", "Rosco", "GAM", "Rosco E-Colour+"
        QString name;           ///< "Full C.T. Blue"
        double x = 0.0, y = 0.0;
        double transmission = 0.0;  ///< percent

        bool isValid() const { return !code.isEmpty(); }
        /** "L201 Full C.T. Blue" */
        QString label() const { return code + QLatin1Char(' ') + name; }
        /** Its colour on a screen (ColourMatch::xyToRgb()). */
        QColor swatch() const;
    };

    /** Every gel, in book order (Lee, Rosco, GAM, E-Colour+; by number). */
    static const QList<Gel> &all();

    /** The books, in the order the picker shows them. */
    static QStringList brands();

    /** The gel @p text names: a code ("L201", "l 201", "R80"), a book
     *  and number ("Lee 201", "Rosco 80", "GAM 480", "E-Colour 201"). */
    static Gel find(const QString &text);

    /** Gels whose code, number or name has @p text (case-insensitive),
     *  codes that start with it first; at most @p limit. */
    static QList<Gel> search(const QString &text, int limit = 50);
};

/** @} */

#endif
