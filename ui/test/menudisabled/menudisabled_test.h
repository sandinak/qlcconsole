/*
  Q Light Controller Plus
  menudisabled_test.h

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

#ifndef MENUDISABLED_TEST_H
#define MENUDISABLED_TEST_H

#include <QObject>

/* A disabled item in a Qt-drawn menu inside the App window reads grey on
   every theme: the bundled chrome QSS (resources/qss/default.qss, as
   AppUtil::getStyleSheet("MAIN") gives it to App) set QMenu's colour for
   every state, so "Rig and Universes… (apply a venue first)" looked like
   any other item (bench, 2026-12-17). Measured from the drawn pixels. */
class MenuDisabled_Test final : public QObject
{
    Q_OBJECT

private slots:
    void disabledMenuItemsAreDrawnGreyOnEveryTheme();
    /** An empty tick box shows on a dark theme (Windows, Linux: Fusion): its
     *  edge was a shade of the page, so a setting that is off read as plain
     *  text. 3:1, as a control's edge has to be; ticked, it stays ticked. */
    void anEmptyTickBoxShowsOnEveryTheme();
};

#endif
