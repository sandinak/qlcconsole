/*
  qlcconsole
  webpageshere.h

  Copyright (c) qlcconsole contributors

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

#ifndef WEBPAGESHERE_H
#define WEBPAGESHERE_H

#include <QString>

#include "qlcui_export.h"

/** @addtogroup ui UI
 * @{
 */

/**
 * The shows this computer has served web pages for: opened here with them on,
 * or saved here so. A show saves whether opening it starts its web pages, so
 * one from somebody else starts them on a computer whose user never chose to:
 * the first time, the footer says so (App::sayWebPagesStarted()).
 *
 * Kept on this computer, by the show's file: moved, or saved under another
 * name elsewhere, it is said once more, which does no harm.
 */
struct QLC_UI_EXPORT WebPagesHere
{
    /** How many shows are remembered, the last ones served */
    static constexpr int kShows = 100;

    static bool servedFor(const QString &showFile);
    static void remember(const QString &showFile);
    static void forget(const QString &showFile);

    static QString settingKey() { return QStringLiteral("webaccess/showsServedHere"); }
};

/** @} */

#endif
